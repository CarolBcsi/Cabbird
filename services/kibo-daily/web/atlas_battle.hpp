#pragma once

#include "atlas_heroes.hpp"
#include "atlas_tactics.hpp"

#include <set>
#include <charconv>

namespace kibo::web::battle {
using library::Text;
using library::Json;
using library::View;
using Codes=std::vector<int>;
using Labels=std::map<int,Text>;
using Factors=std::map<int,std::map<int,int>>;
enum Group {Element,Profession,Weapon,Role,Arena,Count};

// One regional revision. Battle roles and Kibo Fight roles have different
// namespaces. The two elemental matrices must never be interchanged.
struct Unit {
    int career{},weapon{},cost{};
    Codes elements,roles,arena;
};
struct Archive {
    std::array<Labels,Count> names;
    Labels roleNotes,arenaNotes;
    std::map<int,Unit> heroes,pets;
    std::map<int,int> spirits;
    Factors world,duel;
};
using Shelf=std::shared_ptr<const Archive>;
using Book=std::array<Shelf,2>;

inline void to_json(Json& j,const Unit& x) {
    j=Json::array({x.career,x.weapon,x.cost,x.elements,x.roles,x.arena});
}
inline void from_json(const Json& j,Unit& x) {
    j.at(0).get_to(x.career);j.at(1).get_to(x.weapon);j.at(2).get_to(x.cost);
    j.at(3).get_to(x.elements);j.at(4).get_to(x.roles);j.at(5).get_to(x.arena);
}
inline bool Valid(const Archive& b) {
    if (b.heroes.size()<10 || b.heroes.size()>400 || b.pets.size()<180 || b.pets.size()>4096 ||
        b.spirits.size()<40 || b.spirits.size()>4096 || b.names[Element].size()<9 ||
        b.names[Element].size()>64 || b.world.size()!=b.names[Element].size() ||
        b.duel.size()!=b.world.size()) return false;
    for (const auto& labels:b.names) {
        if (labels.empty() || labels.size()>256) return false;
        for (auto& [id,s]:labels) if (id<0 || id>100000 || s.empty() || !library::detail::Plain(s,144)) return false;
    }
    for (auto& [id,s]:b.roleNotes) if (!b.names[Role].contains(id) || !library::detail::Plain(s,720)) return false;
    for (auto& [id,s]:b.arenaNotes) if (!b.names[Arena].contains(id) || !library::detail::Plain(s,720)) return false;
    auto tags=[&](const Codes& codes,Group field) {
        std::set<int> seen;
        if (codes.empty() || codes.size()>16) return false;
        for (auto n:codes) if (!b.names[field].contains(n) || !seen.insert(n).second) return false;
        return true;
    };
    for (auto& [id,x]:b.heroes)
        if (!tactics::Hero(id) || !b.names[Profession].contains(x.career) || !b.names[Weapon].contains(x.weapon) ||
            !tags(x.elements,Element) || !tags(x.roles,Role) || x.cost || !x.arena.empty()) return false;
    for (auto& [id,x]:b.pets)
        if (!tactics::Kibo(id) || x.career || x.weapon || x.cost<1 || x.cost>99 ||
            !tags(x.elements,Element) || !tags(x.roles,Role) || !tags(x.arena,Arena)) return false;
    for (auto& [id,career]:b.spirits)
        if (!heroes::detail::Anima(id) || (career && !b.names[Profession].contains(career))) return false;
    for (auto* matrix:{&b.world,&b.duel}) for (auto& [src,row]:*matrix) {
        if (!b.names[Element].contains(src) || row.size()!=matrix->size()) return false;
        for (auto [dest,n]:row) if (!matrix->contains(dest) || n < -10000 || n>100000) return false;
    }
    return true;
}
inline Json Save(const Book& all) {
    auto j=Json::array();
    for (auto& p:all) {
        if (!p) {j.push_back(nullptr);continue;}
        j.push_back(Json::array({1,p->names,p->roleNotes,p->arenaNotes,p->heroes,p->pets,p->spirits,p->world,p->duel}));
    }
    return j;
}
inline void Restore(Book& all,const Json& j) {
    for (int i=0;i<2;++i) try {
        const auto& row=j.at(i);
        if (!row.is_array() || row.size()!=9 || row.at(0)!=1) continue;
        auto b=std::make_shared<Archive>();
        row.at(1).get_to(b->names);row.at(2).get_to(b->roleNotes);
        row.at(3).get_to(b->arenaNotes);row.at(4).get_to(b->heroes);
        row.at(5).get_to(b->pets);row.at(6).get_to(b->spirits);
        row.at(7).get_to(b->world);row.at(8).get_to(b->duel);
        if (Valid(*b)) all[i]=std::move(b);
    } catch (const Json::exception&) {}
}
} // namespace kibo::web::battle
