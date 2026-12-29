#pragma once

#include "atlas_battle.hpp"

namespace kibo::web::fieldbook {
using battle::Codes;
using battle::Json;
using battle::Labels;
using battle::Text;
using battle::View;
enum Table { Movement,Place,Family,Factor,Size,Job,Element,Count };
using Range=std::array<int,3>; // base, lower, upper
using Work=std::map<int,std::array<int,2>>;

struct Entry {
    Text number,name;
    int fee{},race{},branch{},rarity{},size{};
    bool recommended{},fixedWork{},fixedSpeed{},skin{},special{},variant{};
    Codes elements,movement,maps,inborn,shining;
    Range base{},shown{};
    Work work;
};
struct Album {
    std::array<Labels,Count> terms;
    std::map<int,Entry> pets;
};
using Book=std::array<std::shared_ptr<const Album>,2>; // English, Japanese

inline void to_json(Json& j,const Entry& x) {
    j=Json::array({x.number,x.name,x.fee,x.race,x.branch,x.rarity,x.size,x.recommended,x.fixedWork,
        x.fixedSpeed,x.skin,x.special,x.variant,x.elements,x.movement,x.maps,x.inborn,x.shining,
        x.base,x.shown,x.work});
}
inline void from_json(const Json& j,Entry& x) {
    std::size_t i=0;
    auto read=[&](auto&... fields) { (j.at(i++).get_to(fields),...); };
    read(x.number,x.name,x.fee,x.race,x.branch,x.rarity,x.size,x.recommended,x.fixedWork,
        x.fixedSpeed,x.skin,x.special,x.variant,x.elements,x.movement,x.maps,x.inborn,x.shining,
        x.base,x.shown,x.work);
}
inline bool Within(Range r,bool fixed) {
    return r[1]>0 && r[1]<=r[0] && r[0]<=r[2] && r[2]<=100000 && (!fixed || r[1]==r[2]);
}
inline bool Valid(const Album& a) {
    if (a.pets.size()<180 || a.pets.size()>4096) return false;
    for (const auto& names:a.terms) {
        if (names.empty() || names.size()>4096) return false;
        for (auto& [id,s]:names)
            if (id<0 || id>99999999 || s.empty() || !library::detail::Plain(s,170)) return false;
    }
    auto ids=[&](const Codes& fields,Table table) {
        if (fields.size()>64) return false;
        std::set<int> listed;
        for (int n:fields) if (!a.terms[table].contains(n) || !listed.insert(n).second) return false;
        return true;
    };
    std::size_t mounts=0;
    std::set<View> labels;
    for (auto& [id,p]:a.pets) {
        if (!tactics::Kibo(id) || p.fee<1 || p.fee>99 || p.name.empty() || !library::detail::Plain(p.name,160) ||
            p.number.empty() || !library::detail::Plain(p.number,20) || !labels.insert(p.number).second ||
            p.rarity<0 || p.rarity>99 || !a.terms[Family].contains(p.race) ||
            (p.branch && !a.terms[Family].contains(p.branch)) || !a.terms[Size].contains(p.size) ||
            p.elements.empty() || !ids(p.elements,Element) || !ids(p.movement,Movement) || !ids(p.maps,Place) ||
            !ids(p.inborn,Factor) || !ids(p.shining,Factor) || p.work.empty() || p.work.size()>64) return false;
        for (auto& [job,span]:p.work)
            if (!a.terms[Job].contains(job) || span[0]<0 || span[1]>100000 || span[0]>span[1]) return false;
        if (p.movement.empty()) {
            if (p.fixedSpeed || p.base!=Range{} || p.shown!=Range{}) return false;
        } else {
            if (!Within(p.base,p.fixedSpeed) || !Within(p.shown,p.fixedSpeed)) return false;
            ++mounts;
        }
    }
    return mounts>=30;
}
inline Json Save(const Book& all) {
    auto out=Json::array();
    for (auto& a:all) {
        if (!a) out.push_back(nullptr);
        else out.push_back(Json::array({1,a->terms,a->pets}));
    }
    return out;
}
inline void Restore(Book& all,const Json& doc) {
    for (int i=0;i<2;++i) try {
        const auto& row=doc.at(i);
        if (row.is_array() && row.size()==3 && row[0]==1) {
            auto a=std::make_shared<Album>();
            row[1].get_to(a->terms);row[2].get_to(a->pets);
            if (Valid(*a)) all[i]=std::move(a);
        }
    } catch (const Json::exception&) {}
}
} // namespace kibo::web::fieldbook
