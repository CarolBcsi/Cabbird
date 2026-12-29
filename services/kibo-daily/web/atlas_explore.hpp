#pragma once

#include "atlas_world.hpp"
#include "atlas_explore_filter.hpp"

#include <cstdint>
#include <string>
#include <vector>

namespace kibo::web::explore {
using world::Json;
using world::Text;
using world::View;

struct Fact {
    Text tag,value;
    int id{};
};
using Facts=std::vector<Fact>;
struct Pin {
    int plane{},layer{},x{},y{},region{},nearby{},object{},section{};
    Text kind,name,key;
    Facts facts;
};
struct Sheet {
    int version{};
    std::int64_t fetched{};
    std::map<int,Text> names,places,regions;
    std::map<int,Facts> materials,rotations,drops,pools;
    std::vector<Pin> pins;
};
struct Trail {
    Text name;
    int plane{};
    std::vector<std::size_t> stops;
};
struct Overseas {
    Sheet sheet;
    std::map<Text,Trail,std::less<>> paths;
    std::map<int,Text> images;
};
struct Book {
    std::shared_ptr<const Overseas> korea;
    // Same projection, independent original-language publications. Do not
    // combine coordinates from different server versions.
    std::array<std::shared_ptr<const Sheet>,2> editions;
};

inline void to_json(Json& j,const Fact& f) { j=Json::array({f.tag,f.value,f.id}); }
inline void from_json(const Json& j,Fact& f) {
    j.at(0).get_to(f.tag);j.at(1).get_to(f.value);j.at(2).get_to(f.id);
}
inline void to_json(Json& j,const Pin& p) {
    j=Json::array({p.plane,p.layer,p.x,p.y,p.region,p.nearby,p.object,p.section,p.kind,p.name,p.key,p.facts});
}
inline void from_json(const Json& j,Pin& p) {
    j.at(0).get_to(p.plane);j.at(1).get_to(p.layer);j.at(2).get_to(p.x);j.at(3).get_to(p.y);
    j.at(4).get_to(p.region);j.at(5).get_to(p.nearby);j.at(6).get_to(p.object);j.at(7).get_to(p.section);
    j.at(8).get_to(p.kind);j.at(9).get_to(p.name);j.at(10).get_to(p.key);j.at(11).get_to(p.facts);
}
inline bool Number(int id) {return id>=0 && id<=999999999;}
inline bool Plain(View s) {return s.size()<=300 && s.find_first_of("<>\r\n\t")==s.npos;}
inline bool Valid(const Facts& facts) {
    if (facts.size()>400) return false;
    for (auto& f:facts) if (!Number(f.id) || !Plain(f.value) || f.tag.empty() || f.tag.size()>32 ||
        f.tag.find_first_not_of("abcdefghijklmnopqrstuvwxyzABCDEFGHIJKLMNOPQRSTUVWXYZ")!=f.tag.npos) return false;
    return true;
}
inline bool Valid(const Sheet& s) {
    if (s.version<1 || s.version>999999999 || s.names.size()<2 || s.pins.size()<5000 || s.pins.size()>60000) return false;
    for (auto* entries:{&s.names,&s.regions,&s.places}) {
        if (entries->size()>2048) return false;
        for (auto& [k,v]:*entries) if (!Number(k) || !Plain(v)) return false;
    }
    for (auto* entries:{&s.materials,&s.rotations,&s.drops,&s.pools}) {
        if (entries->size()>8192) return false;
        for (auto& [id,fs]:*entries) if (!Number(id) || !Valid(fs)) return false;
    }
    std::array<int,8> counts{};
    for (auto& p:s.pins) {
        if (!s.names.contains(p.plane) || p.layer<Kibo || p.layer>Service ||
            p.x<0 || p.x>10000 || p.y<0 || p.y>10000 || !Number(p.object) || !Number(p.nearby) ||
            !Number(p.region) || !Number(p.section) || !Plain(p.name) || p.kind.empty() ||
            p.kind.size()>48 || p.kind.find_first_not_of("abcdefghijklmnopqrstuvwxyzABCDEFGHIJKLMNOPQRSTUVWXYZ0123456789-")!=p.kind.npos ||
            !Plain(p.key) || !Valid(p.facts)) return false;
        ++counts[p.layer];
    }
    return counts[Kibo]>=800 && counts[Gather]>=3000 && counts[Eggs]>=50 &&
           counts[Chest]>=250 && counts[Discovery]>=500 && counts[Service]>=60;
}
inline Json Save(const Book& b) {
    auto out=Json::array();
    for (auto& ptr:b.editions) {
        if (!ptr) {out.push_back(nullptr);continue;}
        const auto& s=*ptr;
        out.push_back(Json::array({s.version,s.fetched,s.names,s.places,s.regions,s.materials,
                                   s.rotations,s.drops,s.pools,s.pins}));
    }
    return out;
}
inline void Restore(Book& b,const Json& body,std::int64_t now) {
    if (!body.is_array() || body.size()!=2) return;
    for (std::size_t n=0;n<2;++n) try {
        auto& j=body[n];
        if (j.is_null()) continue;
        auto s=std::make_shared<Sheet>();
        j.at(0).get_to(s->version);j.at(1).get_to(s->fetched);
        j.at(2).get_to(s->names);j.at(3).get_to(s->places);j.at(4).get_to(s->regions);
        j.at(5).get_to(s->materials);j.at(6).get_to(s->rotations);j.at(7).get_to(s->drops);
        j.at(8).get_to(s->pools);j.at(9).get_to(s->pins);
        if (s->fetched>0 && s->fetched<=now && Valid(*s)) b.editions[n]=std::move(s);
    } catch (const Json::exception&) {}
}

} // namespace kibo::web::explore
