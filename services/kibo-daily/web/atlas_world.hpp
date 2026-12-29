#pragma once

#include "atlas_library.hpp"
#include <cmath>
#include <compare>
#include <set>

namespace kibo::web::world {
using library::Json;
using library::Text;
using library::View;
using library::detail::Positive;
using atlas::detail::Number;
using atlas::detail::String;

using Name=std::array<Text,2>;
using Labels=std::map<int,Name>;
struct Plane {
    Name name;
    int x{},z{},width{},height{},rotation{};
    Text art;
};
enum Kind { Wild=1, Combat, Boss, Egg, Gather, Landmark };
struct Mark {
    int plane{},region{},kind{},x{},z{},y{};
    bool conditional{};
    auto operator<=>(const Mark&) const=default;
};
using Sites=std::map<int,std::vector<Mark>>;
struct Survey {
    Text version,digest;
    std::map<int,Plane> planes;
    Labels regions;
    Sites pets,eggs,items,sites;
};
using Book=std::shared_ptr<const Survey>;

inline constexpr std::array<View,12> topics{"boss","chest","challenge","astraxiom","wumi",
    "readable","portal","kibo_puzzle","spirit_puzzle","creature_puzzle","star_node","collection_building"};

inline Name Names(const Json& row) {
    Name names;
    for (int i=0;i<2;++i) {
        auto& name=row.at("name");
        const auto code=i ? "ja-JP" : "zh-CN";
        if (name.contains(code) && name.at(code).is_string() && atlas::detail::Label(String(name.at(code))))
            names[i]=String(name.at(code));
    }
    return names;
}

inline void to_json(Json& j,const Plane& p) {
    j=Json::array({p.name,p.x,p.z,p.width,p.height,p.rotation,p.art});
}
inline void from_json(const Json& j,Plane& p) {
    j.at(0).get_to(p.name);j.at(1).get_to(p.x);j.at(2).get_to(p.z);j.at(3).get_to(p.width);
    j.at(4).get_to(p.height);j.at(5).get_to(p.rotation);j.at(6).get_to(p.art);
}
inline void to_json(Json& j,const Mark& p) {
    j=Json::array({p.plane,p.region,p.kind,p.x,p.z,p.y,p.conditional});
}
inline void from_json(const Json& j,Mark& p) {
    j.at(0).get_to(p.plane);j.at(1).get_to(p.region);j.at(2).get_to(p.kind);j.at(3).get_to(p.x);
    j.at(4).get_to(p.z);j.at(5).get_to(p.y);j.at(6).get_to(p.conditional);
}

inline bool Key(View key) {
    return key.size()==64 && key.find_first_not_of("0123456789abcdef")==key.npos;
}
inline bool Sane(const Survey& s) {
    if (!Key(s.digest) || !library::detail::Plain(s.version,80) || s.version.empty() ||
        s.planes.size()<2 || s.planes.size()>200 || s.regions.size()>4096 ||
        s.pets.size()<100 || s.eggs.empty() || s.items.size()<10 || s.sites.size()>topics.size()) return false;
    auto names=[](const Name& name) {
        return std::all_of(name.begin(),name.end(),[](const auto& n){return n.empty() || atlas::detail::Label(n);});
    };
    auto coord=[](int x){return x>=-100000000 && x<=100000000;};
    for (auto& [id,p]:s.planes)
        if (id<1 || !names(p.name) || !Key(p.art) || !coord(p.x) || !coord(p.z) ||
            p.width<1 || p.height<1 || !coord(p.width) || !coord(p.height) ||
            p.rotation<0 || p.rotation>360) return false;
    for (auto& [id,n]:s.regions) if (id<1 || !names(n)) return false;
    std::size_t total{};
    for (auto* group:{&s.pets,&s.eggs,&s.items,&s.sites}) {
        for (auto& [id,rows]:*group) {
            if (id<=0 || id>999999999 || rows.empty() || (total+=rows.size())>65000 ||
                (group==&s.sites && id>static_cast<int>(topics.size()))) return false;
            for (const auto& m:rows)
                if (m.plane<=0 || m.region<0 || !coord(m.x) || !coord(m.z) || !coord(m.y) ||
                    m.kind<Wild || m.kind>Landmark) return false;
        }
    }
    return true;
}

inline Json Save(const Book& book) {
    if (!book) return nullptr;
    auto& b=*book;
    return Json::array({b.version,b.digest,b.planes,b.regions,b.pets,b.eggs,b.items,b.sites});
}
inline bool Restore(Book& book,const Json& j) {
    if (!j.is_array() || j.size()!=8) return false;
    auto s=std::make_shared<Survey>();
    try {
        j.at(0).get_to(s->version);j.at(1).get_to(s->digest);j.at(2).get_to(s->planes);
        j.at(3).get_to(s->regions);j.at(4).get_to(s->pets);j.at(5).get_to(s->eggs);
        j.at(6).get_to(s->items);j.at(7).get_to(s->sites);
        if (!Sane(*s)) return false;
        book=std::move(s);
        return true;
    } catch (const Json::exception&) { return false; }
}

// Keep source precision to 1/1000 of a world unit. Geometry on the web uses
// x and z; the third coordinate is elevation, never a screen coordinate.
inline int Millis(const Json& value) {
    const double x=value.get<double>();
    if (!std::isfinite(x) || x>100000 || x< -100000) return 100000001;
    return static_cast<int>(std::round(x*1000));
}
inline Mark Location(const Json& r,int kind) {
    auto& p=r.at("position");
    const bool boss=kind==Boss; // Boss records are XYZ. Kibo and egg sources are XZY.
    return {Number(r.at("plane")),r.at("region").is_null()?0:Number(r.at("region")),kind,
        Millis(p.at(0)),Millis(p.at(boss?2:1)),Millis(p.at(boss?1:2)),!r.at("appear").is_null()};
}

inline bool Geography(Survey& s,const Json& planes,const Json& textures,const Json& regions) {
    if (!planes.is_array() || !textures.is_array() || !regions.is_array()) return false;
    for (const auto& r:regions) s.regions.emplace(Positive(String(r.at("id"))),Names(r));
    for (const auto& image:textures) {
        if ((image.at("kind")!="overview" && image.at("kind")!="map") ||
            image.at("status")!="exported") continue;
        int id=Number(image.at("plane"));
        auto r=std::find_if(planes.begin(),planes.end(),[&](const auto& row) {
            return id==Positive(String(row.at("id")));
        });
        if (r==planes.end() || !r->at("scene_size").is_array() || !r->at("map_offset").is_array()) continue;
        const auto name=Names(*r);
        if (name[0].empty() && name[1].empty()) continue;
        auto& offset=r->at("map_offset");
        auto& size=r->at("scene_size");
        auto art=String(image.at("sha256"));
        if (!Key(art) || image.at("file")!="map_textures/"+Text(art)+".webp") continue;
        const auto rotation=r->at("rotation").get<double>();
        if (rotation!=0 && rotation!=90 && rotation!=180 && rotation!=270) continue;
        Plane p{name,Millis(offset.at(0)),Millis(offset.at(1)),Millis(size.at(0)),Millis(size.at(1)),
                static_cast<int>(rotation),Text(art)};
        s.planes.emplace(id,std::move(p));
    }
    return s.planes.contains(100000) && s.planes.contains(101000);
}

inline bool Habitats(Survey& s,const Json& sources,const Json& bosses) {
    if (!sources.is_array() || !bosses.is_array()) return false;
    std::map<int,Mark> spawn;
    for (const auto& r:bosses) spawn.emplace(Positive(String(r.at("id"))),Location(r,Boss));
    for (const auto& pet:sources) {
        auto id=Positive(String(pet.at("id")));
        auto add=[](Sites& group,int who,const Json& records,int kind) {
            for (const auto& r:records)
                if (r.at("off")==false) group[who].push_back(Location(r,kind));
        };
        add(s.pets,id,pet.at("wild"),Wild);
        add(s.pets,id,pet.at("fights"),Combat);
        for (auto& boss:pet.at("bosses"))
            if (auto it=spawn.find(Number(boss));it!=spawn.end()) s.pets[id].push_back(it->second);
        for (auto& egg:pet.at("eggs")) add(s.eggs,Number(egg.at("egg")),egg.at("wild"),Egg);
    }
    return true;
}

inline bool Resources(Survey& s,const Json& objects) {
    if (!objects.is_array()) return false;
    static constexpr std::array<View,16> expected{"id","category","spawner","x","z","y","area","region",
        "items","pet","egg","group","marker","appear","reborn","off"};
    for (const auto& map:objects) {
        if (map.at("columns")!=Json(expected)) return false;
        int plane=Number(map.at("plane"));
        for (auto& row:map.at("rows")) {
            if (row.at(15)!=false) continue;
            Mark m{plane,row.at(7).is_null()?0:Number(row.at(7)),Gather,Millis(row.at(3)),Millis(row.at(4)),
                   Millis(row.at(5)),!row.at(13).is_null()};
            for (const auto& item:row.at(8)) s.items[Number(item)].push_back(m);
            auto at=std::find(topics.begin(),topics.end(),String(row.at(1)));
            if (at==topics.end()) continue;
            m.kind=Landmark;
            s.sites[static_cast<int>(at-topics.begin()+1)].push_back(m);
        }
    }
    return true;
}

template<class Source>
bool Update(Book& book,Source& get) {
    static constexpr std::array<View,6> keys{"world_planes","map_textures","world_regions",
                                            "kibo_sources","world_bosses","world_objects"};
    try {
        auto digest=get.Revision(keys,"field-v1");
        if (digest.empty()) return false;
        if (book && digest==book->digest) return true;
        auto next=std::make_shared<Survey>();
        next->digest=std::move(digest);
        next->version=get.version;
        if (!Geography(*next,get(keys[0]),get(keys[1]),get(keys[2])) ||
            !Habitats(*next,get(keys[3]),get(keys[4])) || !Resources(*next,get(keys[5]))) return false;
        for (auto* group:{&next->pets,&next->eggs,&next->items,&next->sites}) {
            for (auto& entry:*group) {
                auto& rows=entry.second;
                std::sort(rows.begin(),rows.end());
                rows.erase(std::unique(rows.begin(),rows.end()),rows.end());
            }
        }
        if (!Sane(*next)) return false;
        book=std::move(next);
        return true;
    } catch (const Json::exception&) { return false; }
}

} // namespace kibo::web::world
