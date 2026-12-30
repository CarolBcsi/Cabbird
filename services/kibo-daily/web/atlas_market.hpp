#pragma once
#include "atlas_exchange.hpp"
#include "atlas_sources_read.hpp"

#include <filesystem>
#include <fstream>

namespace kibo::web::exchange::quotes {
using Stamp=std::int64_t;
using Snapshot=std::shared_ptr<const Market>;
constexpr auto endpoint="https://promilia.wiki/api/home/v1/market";
constexpr std::size_t limit=420*1024;
inline bool Good(const Market& m,Stamp now) {
    if (m.region!="cn" || !Current(&m,"cn",now) || m.version<1 || m.version>999999999 ||
        m.today.empty() || m.today.size()>3000 || m.tomorrow.size()>3000 ||
        m.theme.empty() || !Plain(m.theme,240) || (!m.tomorrow.empty() && m.preview.empty()) ||
        (!m.preview.empty() && !Plain(m.preview,240))) return false;
    for (auto& [id,q]:m.today) {
        if (id<=0 || id>999999999 || q.base<=0 || q.base>10000000 || q.percent<=0 || q.percent>500 ||
            q.sold!=(Money(q.base)*(100+q.percent)+99)/100) return false;
    }
    for (auto [id,base]:m.tomorrow)
        if (id<=0 || id>999999999 || base<=0 || base>10000000) return false;
    return true;
}
inline Snapshot Read(const Text& content,Stamp now) try {
    if (content.empty() || content.size()>limit) return {};
    auto root=Json::parse(content);
    auto& j=root.at("snapshot");
    if (root.at("status")!="current" || j.at("schemaVersion")!="azpr-home-market/1" ||
        j.at("source")!="cn_pc_market_export") return {};
    auto m=std::make_shared<Market>();
    m->region="cn";
    auto day=j.at("date").get<Text>();
    auto timestamp=j.at("fetchedAtUtc").get<Text>();
    if (timestamp.size()==24 && timestamp[19]=='.' && timestamp[23]=='Z' &&
        timestamp.find_first_not_of("0123456789",20)==23) timestamp.erase(19,4);
    if (timestamp.size()!=20 || timestamp.back()!='Z' || day.size()!=10 || day[4]!='-' || day[7]!='-') return {};
    m->timestamp=sources::EventTime(timestamp.substr(0,19)+"+00:00");
    m->date=sources::Number(day.substr(0,4)+day.substr(5,2)+day.substr(8,2));
    m->version=sources::Number(j.at("packageVersion").get<Text>());
    j.at("todayEvent").get_to(m->theme);
    j.at("tomorrowEvent").get_to(m->preview);
    for (bool preview:{false,true}) {
        auto& lines=j.at(preview?"tomorrowItems":"prices");
        if (!lines.is_array() || lines.size()>3000) return {};
        for (auto& line:lines) {
            auto key=line.at("itemId").get<Text>();
            int id=sources::Number(key);
            int base=detail::Number(line.at("basePrice"),10000000);
            if (!id || !base || std::to_string(id)!=key) return {};
            if (preview) {
                if (!m->tomorrow.emplace(id,base).second) return {};
            } else {
                DayPrice p{base,detail::Number(line.at("marketPercent"),500),detail::Number(line.at("calculatedPrice"),60000000)};
                if (!m->today.emplace(id,p).second) return {};
            }
        }
    }
    if (!Good(*m,now)) return {};
    return m;
} catch (const Json::exception&) {return {};}

inline auto CacheFile(std::filesystem::path p) {p+=".market-cn.json";return p;}
inline bool Write(const std::filesystem::path& path,const Market& m) {
    auto file=CacheFile(path),temp=file;
    temp+=".part";
    auto entries=Json::array();
    for (auto& [id,q]:m.today) entries.push_back({id,q.base,q.percent,q.sold});
    Json doc=Json::array({1,m.region,m.date,m.version,m.timestamp,m.theme,m.preview,entries,m.tomorrow});
    std::ofstream save(temp,std::ios::binary|std::ios::trunc);
    save<<doc.dump();save.close();
    if (!save) return false;
    std::error_code ec;
    std::filesystem::rename(temp,file,ec);
    return !ec;
}
inline Snapshot LoadFile(const std::filesystem::path& file,Stamp now) try {
    std::ifstream input(file,std::ios::binary|std::ios::ate);
    if (!input || input.tellg()<1 || input.tellg()>std::streamoff(limit)) return {};
    input.seekg(0);
    auto j=Json::parse(input);
    if (!j.is_array() || j.size()!=9 || j.at(0)!=1) return {};
    auto m=std::make_shared<Market>();
    j.at(1).get_to(m->region);j.at(2).get_to(m->date);j.at(3).get_to(m->version);
    j.at(4).get_to(m->timestamp);j.at(5).get_to(m->theme);j.at(6).get_to(m->preview);
    for (auto& r:j.at(7)) {
        if (!r.is_array() || r.size()!=4 || !m->today.emplace(r.at(0).get<int>(),
                DayPrice{r.at(1).get<int>(),r.at(2).get<int>(),r.at(3).get<int>()}).second) return {};
    }
    j.at(8).get_to(m->tomorrow);
    if (!Good(*m,now)) return {};
    return m;
} catch (const Json::exception&) {return {};}
inline Snapshot Load(const std::filesystem::path& path,Stamp now) {
    return LoadFile(CacheFile(path),now);
}
struct Feed {
    Stamp due{},blocked{};
    int failures{};
    static Stamp Next(Stamp now) {
        const Stamp midnight=((now+8*3600)/86400+1)*86400-8*3600;
        return std::min<Stamp>(now+3600,midnight+90);
    }
    bool Accept(Snapshot& current,int status,const Text& content,Stamp now) {
        auto candidate=status==200?Read(content,now):nullptr;
        if (candidate && (!current || (candidate->version>=current->version && candidate->timestamp>=current->timestamp &&
            (candidate->date!=current->date || candidate->today.size()>=current->today.size())))) {
            failures=0;blocked=0;due=Next(now);
            if (current && *current==*candidate) return false;
            current=std::move(candidate);
            return true;
        }
        if (status==429 || status==403) blocked=now+3600;
        failures=std::min(5,failures+1);
        due=std::max(blocked,std::min(Next(now),now+(Stamp(60)<<failures)));
        return false;
    }
};
} // namespace kibo::web::exchange::quotes
