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
    int testRound{};
    bool historical{};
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
// Only read explicit edition tags. A wiki's own "beta" badge, a patch
// article's publication date or a media path cannot establish the game build.
inline Edition Mark(View tag,const Edition& fallback={}) {
    auto test=[&](int n){return Edition{{},{},0,Channel::Test,n};};
    constexpr std::array<std::array<View,6>,4> tests{{
        {"CBT1","一测","一測","1차 테스트","第1回CBT","CBT 1"},
        {"CBT2","二测","二測","2차 테스트","第2回CBT","CBT 2"},
        {"CBT3","三测","三測","3차 테스트","第3回CBT","CBT 3"},
        {"CBT4","四测","四測","4차 테스트","第4回CBT","CBT 4"}
    }};
    for (int i=0;i<int(tests.size());++i)
        if (std::find(tests[i].begin(),tests[i].end(),tag)!=tests[i].end()) return test(i+1);
    for (View label:{"CBT","测试服","測試服","テスト版","Test Server","Closed Beta","封闭测试","封閉測試"})
        if (label==tag) return test(0);
    for (View label:{"国服公测","国服正式服","國服公測","國服正式服"})
        if (label==tag) return {"cn",{},0,Channel::Public};
    for (View prefix:{"日本版 / APAC ","日本版 ","日服 ","国服 ","國服 ","APAC ","Global "}) {
        if (!tag.starts_with(prefix)) continue;
        auto rest=tag.substr(prefix.size());
        auto token=rest.substr(0,rest.find(' '));
        if (!Parse(token)) break;
        auto region=prefix.starts_with("日")?"jp":prefix=="APAC "?"":prefix=="Global "?"global":"cn";
        auto suffix=rest.substr(token.size());
        if (suffix.find("CBT")!=View::npos || suffix.find("Closed Beta")!=View::npos ||
            suffix.find("测试服")!=View::npos || suffix.find("測試服")!=View::npos || suffix.find("テスト版")!=View::npos)
            return {region,Text(token),0,Channel::Test};
        bool historical=suffix.find("Pre-patch")!=View::npos || suffix.find("旧版")!=View::npos ||
            suffix.find("舊版")!=View::npos || suffix.find("更新前")!=View::npos;
        return {region,Text(token),0,Channel::Unknown,0,historical};
    }
    return fallback;
}
template<class Fields>
inline Edition Marked(const Fields& fields,const Edition& base={}) {
    for (auto& [k,tag]:fields) if (k=="archiveVersion") return Mark(tag,base);
    return base;
}
inline bool Valid(const Edition& e) {
    return (!e.testRound || (e.testRound>0 && e.testRound<=99 && e.channel==Channel::Test)) &&
        (e.region.empty() || e.region=="cn" || e.region=="jp" || e.region=="global") &&
        (!e.resource || !e.region.empty()) && e.resource>=0 && e.resource<=999999999 &&
        (e.client.empty() || Parse(e.client)) &&
        (e.channel==Channel::Unknown || e.channel==Channel::Public || e.channel==Channel::Test);
}
// A resource number and a baseline client version are separate clocks.
// For a shared resource use that build, otherwise compare two client versions.
inline bool Earlier(const Edition& a,const Edition& b) {
    if (a.region!=b.region || a.channel!=b.channel) return false;
    if (a.channel==Channel::Test && a.testRound && b.testRound) return a.testRound<b.testRound;
    if (a.region.empty()) return false;
    if (a.resource && b.resource) return a.resource<b.resource;
    if (a.resource || b.resource) return false;
    auto x=Parse(a.client),y=Parse(b.client);
    return x && y && *x<*y;
}
inline bool Retain(const Edition& old,const Edition& next) {
    if (!Valid(next) || (!old.region.empty() && old.region!=next.region)) return false;
    if (old.channel!=Channel::Test && next.channel==Channel::Test) return false;
    if (!old.historical && next.historical && old.channel!=Channel::Test) return false;
    if (old.channel==Channel::Test && next.channel==Channel::Test && old.testRound>next.testRound) return false;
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
    keep(Reason::Newer,[](auto& a){return !a.edition.historical;});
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
    bool reference=pool.front()->edition.channel==Ch::Test || pool.front()->edition.historical || realms.size()!=1 || *realms.begin()!=region;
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
