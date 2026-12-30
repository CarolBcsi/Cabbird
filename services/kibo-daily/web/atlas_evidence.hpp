#pragma once

#include <algorithm>
#include <array>
#include <charconv>
#include <map>
#include <optional>
#include <set>
#include <string>
#include <string_view>
#include <tuple>
#include <vector>

// Compare one field in one context (same object/form, mode, unit, level and
// upgrades). Never use a crawl date, locale, asset hash or page revision as
// a client version. Release is the channel of the data, not the publisher.
namespace kibo::web::evidence {
using View=std::string_view;
using Text=std::string;
enum class Channel { Unknown, Public, Test };
struct Edition {
    Text region,client;
    int resource{};
    Channel channel{};
    bool operator==(const Edition&) const = default;
};
using Version=std::array<int,4>;
inline std::optional<Version> Parse(View v) {
    if (v.starts_with('v')) v.remove_prefix(1);
    Version result{};
    for (int i=0;i<4;++i) {
        auto pos=v.find('.');
        auto token=v.substr(0,pos);
        if (token.empty() || token.size()>6 || token.find_first_not_of("0123456789")!=View::npos) return {};
        std::from_chars(token.data(),token.data()+token.size(),result[i]);
        if (pos==View::npos) {
            if (i<1 || result==Version{}) return {};
            return result;
        }
        v.remove_prefix(pos+1);
    }
    return {};
}
inline bool Valid(const Edition& e) {
    return (e.region.empty() || e.region=="cn" || e.region=="jp" || e.region=="global") &&
        (!e.resource || !e.region.empty()) && e.resource>=0 && e.resource<=999999999 &&
        (e.client.empty() || Parse(e.client)) &&
        (e.channel==Channel::Unknown || e.channel==Channel::Public || e.channel==Channel::Test);
}
// A resource number and a baseline client version are separate clocks.
// For a shared resource use that build, otherwise compare two client versions.
inline bool Earlier(const Edition& a,const Edition& b) {
    if (a.region.empty() || a.region!=b.region || a.channel!=b.channel) return false;
    if (a.resource && b.resource) return a.resource<b.resource;
    if (a.resource || b.resource) return false;
    auto x=Parse(a.client),y=Parse(b.client);
    return x && y && *x<*y;
}
inline bool Retain(const Edition& old,const Edition& next) {
    if (!Valid(next) || (!old.region.empty() && old.region!=next.region)) return false;
    if (old.channel!=Channel::Test && next.channel==Channel::Test) return false;
    if (old.channel==Channel::Public && next.channel!=Channel::Public) return false;
    if (old.channel==Channel::Test && next.channel==Channel::Public) return true;
    if ((old.resource && next.resource<old.resource) || (!old.client.empty() && next.client.empty())) return false;
    if (!old.client.empty() && Parse(next.client)<Parse(old.client)) return false;
    return true;
}
struct Observation {
    int value{};              // local identity of the exact normalized value
    View family;              // translations and known mirrors share a vote
    Edition edition;
    bool primarySource{};     // only a verified first-party statement
};
enum class Reason { None, Only, Agreed, Regional, Public, FirstParty, Newer, Supported, Unsettled };
struct Choice {
    int value{-1};
    Reason reason{Reason::None};
    bool reference{};         // never present foreign/test evidence as local
};
inline Choice Select(View region,const std::vector<Observation>& all) {
    using Ch=Channel;
    std::vector<const Observation*> pool;
    for (auto& row:all) if (row.value>=0 && !row.family.empty() && Valid(row.edition)) pool.push_back(&row);
    if (pool.empty()) return {};
    auto different=[](auto& a) {
        return !a.empty() && std::any_of(a.begin(),a.end(),[&](auto p){return p->value!=a.front()->value;});
    };
    const bool conflicts=different(pool);
    const bool multiple=std::any_of(pool.begin(),pool.end(),[&](auto p){return p->family!=pool.front()->family;});
    Reason decisive=Reason::None;
    auto keep=[&](Reason why,auto filter) {
        std::vector<const Observation*> next;
        for (auto p:pool) if (filter(*p)) next.push_back(p);
        if (next.empty()) return;
        if (different(pool) && !different(next)) decisive=why;
        pool.swap(next);
    };
    keep(Reason::Public,[](auto& a){return a.edition.channel!=Ch::Test;});
    keep(Reason::Regional,[&](auto& a){return a.edition.region==region;});
    // In the absence of local data only offer a reference. Other servers
    // cannot outvote a local value or establish a current local revision.
    keep(Reason::Public,[](auto& a){return a.edition.channel==Ch::Public;});
    keep(Reason::Newer,[&](auto& a) {
        return std::none_of(pool.begin(),pool.end(),[&](auto p){return Earlier(a.edition,p->edition);});
    });
    keep(Reason::FirstParty,[](auto& a){return a.primarySource;});
    std::map<View,std::set<int>> byFamily;
    std::set<View> realms;
    for (auto p:pool) {
        byFamily[p->family].insert(p->value);
        if (!p->edition.region.empty()) realms.insert(p->edition.region);
    }
    bool reference=pool.front()->edition.channel==Ch::Test || realms.size()!=1 || *realms.begin()!=region;
    if (!different(pool)) {
        if (!conflicts) decisive=multiple?Reason::Agreed:Reason::Only;
        return {pool.front()->value,decisive,reference};
    }
    // Split language copies, incompatible foreign regions, ties and small
    // pluralities must not silently decide an unresolved numeric dispute.
    if (realms.size()<=1) {
        std::map<int,std::size_t> count;
        for (auto& [_,values]:byFamily) if (values.size()==1 && ++count[*values.begin()]*2>byFamily.size())
            return {*values.begin(),Reason::Supported,reference};
    }
    return {-1,Reason::Unsettled,true};
}
} // namespace kibo::web::evidence
