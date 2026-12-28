#pragma once

#include "community_http.hpp"
#include <cabbird/sdk/base.h>

namespace skd_share {

inline constexpr std::array<int, 3> Periods{1, 7, 30};
inline constexpr std::array<int, 12> Sources{3, -2, 10, -5, 8, 9, 11, -6, -7, 12, 13, 14};

struct SummaryKey {
    std::string region, today;
    int period{}, source{};
    auto operator<=>(const SummaryKey&) const = default;

    bool Valid() const {
        return KnownClient(region) && Date(today) &&
            std::ranges::find(Periods, period) != Periods.end() &&
            std::ranges::find(Sources, source) != Sources.end();
    }

    // Only the public region leaves the client. This
    // request never sees the account, local date, outbox or daily token.
    std::wstring Path() const {
        if (!Valid()) return {};
        return L"/v2/brief?region="+std::wstring(region.begin(),region.end());
    }
    bool HasOrdinary() const { return source == 10 || source == -5 || source == -6 || source == -7; }
};

struct Summary {
    std::string through;
    std::uint64_t reports{}, active{};
    std::array<std::uint64_t, 6> counts{};
    bool published{};
    std::uint64_t expires{};
    std::array<std::optional<std::uint64_t>,30> trend{};
    bool lowerBound{};
    std::array<std::uint64_t,12> terms{};
    std::array<std::uint64_t,6> reasons{};
    std::array<std::uint64_t,8> enabled{}, used{}, received{};
    std::array<std::uint64_t,3> contexts{};
    std::array<std::uint64_t,9> starts{};
    std::uint64_t participation{};
};

inline std::optional<Summary> ParseSummary(const SummaryKey& key, std::string_view body) noexcept {
    try {
        if (body.empty() || body.size() > 2048 || !key.Valid()) return {};
        unsigned keys{};
        const auto object = nlohmann::json::parse(body, [&](int depth, auto event, const auto&) {
            if (depth > 2) throw std::invalid_argument("Nested summary");
            if (event == nlohmann::json::parse_event_t::key) ++keys;
            return true;
        });
        if (!object.is_object() || object.size() != 9 || keys != 9 ||
            !object.at("v").is_number_integer() || object.at("v") != 1 ||
            object.at("region") != key.region ||
            !object.at("period").is_number_integer() || object.at("period") != key.period ||
            !object.at("source").is_number_integer() || object.at("source") != key.source ||
            !object.at("published").is_boolean()) return {};
        Summary result;
        object.at("through").get_to(result.through);
        const auto day = Date(result.through);
        if (!day || *Date(key.today) - *day != std::chrono::days(1)) return {};
        object.at("published").get_to(result.published);
        const auto& counts = object.at("counts");
        if (!counts.is_array() || counts.size() != result.counts.size() ||
            !object.at("reports").is_number_unsigned() || !object.at("active").is_number_unsigned()) return {};
        object.at("reports").get_to(result.reports);
        object.at("active").get_to(result.active);
        if (result.active > result.reports || result.active > UINT64_MAX / MaxCount / 1001) return {};
        auto remaining = result.active * MaxCount;
        for (std::size_t i{}; i < counts.size(); ++i) {
            if (!counts[i].is_number_unsigned()) return {};
            counts[i].get_to(result.counts[i]);
            if (result.counts[i] > remaining) return {};
            remaining -= result.counts[i];
        }
        if ((!key.HasOrdinary() && result.counts.front()) || (result.published != (result.reports > 0))) return {};
        result.expires = GetTickCount64() + 600000;
        return result;
    } catch (...) { return {}; }
}

struct Bulletin {
    std::map<SummaryKey,Summary> cache;
    std::int64_t advisoryUntil{};
};

inline std::optional<Bulletin> ParseBrief(const SummaryKey& key,std::string_view body) noexcept {
    using namespace std::chrono;
    try {
        if (body.empty() || body.size()>65536 || !key.Valid()) return {};
        const auto j=nlohmann::json::parse(body,[](int depth,auto,const auto&){
            if (depth>5) throw std::invalid_argument("Invalid public digest");
            return true;
        });
        if (j.at("v")!=1 || j.at("region")!=key.region) return {};
        const auto game=j.at("game").get<std::string>(), civil=j.at("civil").get<std::string>();
        const auto today=j.at("today").get<std::string>();
        if (!Date(game) || !Date(civil) || !Date(today) || *Date(today)-*Date(civil)!=days(1) ||
            *Date(civil)<*Date(game) || *Date(civil)-*Date(game)>days(1) ||
            std::abs((*Date(key.today)-*Date(game)).count()-1)>1) return {};
        const auto& rows=j.at("days");
        if (!rows.is_array() || rows.size()>330 || j.at("notices").size()>30 || j.at("detail").size()>3) return {};
        Bulletin result;
        result.advisoryUntil=j.at("until").get<std::int64_t>();
        const auto expires=GetTickCount64()+600000;
        for (auto p:Periods) for (auto s:Sources) {
            auto& item=result.cache[{key.region,key.today,p,s}];
            item.through=s==14 ? today : s>=12 ? civil : game;
            item.expires=expires;
        }
        auto number=[](const auto& v) {
            if (!v.is_number_unsigned() || v.template get<std::uint64_t>()>100000000000000ULL)
                throw std::invalid_argument("Invalid public count");
            return v.template get<std::uint64_t>();
        };
        for (const auto& r:rows) {
            if (!r.is_array() || r.size()!=6 || !r.at(4).is_array() || r.at(4).size()!=6) return {};
            const int source=r.at(0).get<int>(), age=r.at(1).get<int>();
            const auto reports=number(r.at(2)), active=number(r.at(3));
            if (age<0 || age>=30 || !reports || reports<active || source==14) return {};
            for (int p:Periods) if (age<p) {
                auto& a=result.cache.at({key.region,key.today,p,source});
                if (a.trend[age]) return {};
                a.reports+=reports;
                a.active+=active;
                a.published=true;
                a.lowerBound|=r.at(5).get<bool>();
                std::uint64_t sum{};
                for (std::size_t k=0;k<6;++k) {
                    const auto n=number(r.at(4).at(k));
                    if (!k && source<12 && !SummaryKey{key.region,key.today,p,source}.HasOrdinary()) continue;
                    sum+=n; a.counts[k]+=n;
                }
                a.trend[age]=sum;
            }
        }
        for (const auto& r:j.at("notices")) {
            const auto date=Date(r.at(0).get<std::string>());
            if (!date) return {};
            const auto age=(*Date(today)-*date).count();
            if (age<0 || age>=30) return {};
            for (int p:Periods) if (age<p) {
                auto& a=result.cache.at({key.region,key.today,p,14});
                if (a.trend[age]) return {};
                const auto n=number(r.at(1));
                a.trend[age]=n;
                a.reports+=n;
                a.published=true;
            }
        }
        for (const auto& r:j.at("detail")) {
            auto& a=result.cache.at({key.region,key.today,r.at(0).get<int>(),14});
            if (r.size()!=10 || number(r.at(1))!=a.reports) return {};
            auto read=[&](int pos,auto& values) {
                if (r.at(pos).size()!=values.size()) throw std::invalid_argument("Invalid summary length");
                for (std::size_t k=0;k<values.size();++k) values[k]=number(r.at(pos).at(k));
            };
            read(2,a.terms); read(3,a.reasons); read(4,a.contexts); read(5,a.received); read(6,a.starts);
            a.participation=number(r.at(7)); read(8,a.enabled); read(9,a.used);
        }
        return result;
    } catch (...) { return {}; }
}

struct SummaryQuery {
    std::string civilDay;
    std::int64_t advisoryUntil{};
    std::map<SummaryKey, Summary> cache;
    std::optional<SummaryKey> pending, failed;
    std::atomic<std::uint64_t> epoch{1};
    std::uint64_t armed{}, retry{};
    CabbirdGenerationHandleV1 task{};
    // Network handles and buffers are used only by the Worker and drained
    // before the plugin is unloaded.
    std::unique_ptr<Exchange> request;
    std::optional<unsigned> completed;
};

} // namespace skd_share
