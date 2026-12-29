#pragma once
#include "atlas_battle.hpp"

namespace kibo::web::battle {
namespace detail {
using heroes::detail::Split;
using heroes::detail::Number;
using atlas::detail::String;

inline Codes List(const Json& value) {
    Codes out;
    for (auto v:Split(String(value),'|')) out.push_back(Number(v));
    return out;
}
inline bool Matchups(const Json& value,std::map<int,int>& out) {
    for (auto v:Split(String(value),'|')) {
        const auto k=v.find('#');
        if (k==View::npos || k+1==v.size()) return false;
        int key=Number(v.substr(0,k)),amount{};
        auto [end,err]=std::from_chars(v.data()+k+1,v.data()+v.size(),amount);
        if (key<0 || err!=std::errc{} || end!=v.data()+v.size() || !out.emplace(key,amount).second) return false;
    }
    return !out.empty();
}
// Arena roster cost belongs to the form's referenced template. Deployment
// points and ordinary rarity are unrelated. Do not infer it from evolution.
inline int RosterCost(View data) {
    while (!data.empty()) {
        auto end=data.find('|');
        auto part=data.substr(0,end);
        if (part.starts_with("304#")) return Number(part.substr(4));
        if (end==View::npos) break;
        data.remove_prefix(end+1);
    }
    return 0;
}
} // namespace detail

template<class Load> inline bool Update(Book& book,bool japanese,Load& load) {
    const auto* lang=japanese ? "ja-JP":"zh-CN";
    auto next=std::make_shared<Archive>();
    auto& b=*next;
    auto get=[&](View key){return atlas::detail::Table(load(key),key);};
    auto names=[&](Group type,View key,const char* label,const char* desc=nullptr) {
        const Json doc=get(key);
        const auto& labels=doc.at("texts").at(lang);
        for (const auto& r:doc.at("rows")) {
            int id=r.at("id").get<int>();
            if (!b.names[type].emplace(id,library::detail::LabelAt(labels,r.at(label))).second) return false;
            if (desc) (type==Arena?b.arenaNotes:b.roleNotes)[id]=library::detail::LabelAt(labels,r.at(desc));
            if (type==Element && (!detail::Matchups(r.at("restraint"),b.world[id]) ||
                !detail::Matchups(r.at("kiboRestraint"),b.duel[id]))) return false;
        }
        return true;
    };
    try {
        if (!names(Element,"element_type","name") || !names(Profession,"profession","name") ||
            !names(Weapon,"weapon_type","typeName") || !names(Role,"battle_tag","title","desc") ||
            !names(Arena,"kibo_duel_tag","tagName","tagDesc")) return false;
        {
            const Json rows=get("hero");
            for (const auto& r:rows.at("rows")) {
                if (r.at("isUsable")!=1) continue;
                Unit u;
                u.career=r.at("position").get<int>();u.weapon=r.at("weaponType").get<int>();
                u.elements.push_back(r.at("element").get<int>());
                int secondary=r.at("subElement").get<int>();
                if (secondary && secondary!=u.elements.front()) u.elements.push_back(secondary);
                u.roles=detail::List(r.at("battleTag"));
                if (!b.heroes.emplace(r.at("id").get<int>(),std::move(u)).second) return false;
            }
        }
        {
            const Json rows=get("soulessence");
            for (const auto& r:rows.at("rows"))
                if (!b.spirits.emplace(r.at("id").get<int>(),r.at("validProfession").get<int>()).second) return false;
        }
        std::map<int,int> costs;
        {
            const Json rows=get("pet");
            for (const auto& r:rows.at("rows")) {
                if (r.at("iconographyNum")==0 || r.at("isBattle")!=true) continue;
                const auto id=r.at("id").get<int>();
                Unit u;
                u.elements=detail::List(r.at("element"));
                u.roles=detail::List(r.at("battleTag"));
                u.arena=detail::List(r.at("kiboDuelTag"));
                if (!b.pets.emplace(id,std::move(u)).second) return false;
                costs.emplace(id,r.at("kiboArenaBaseTemplateID").get<int>());
            }
        }
        const Json templates=get("template_value");
        std::map<int,int> values;
        for (const auto& r:templates.at("rows")) {
            int id=r.at("id").get<int>();
            if (!values.emplace(id,detail::RosterCost(detail::String(r.at("baseAttribute")))).second) return false;
        }
        for (auto [id,key]:costs) {
            if (!values.contains(key)) return false;
            b.pets.at(id).cost=values.at(key);
        }
        if (!Valid(b)) return false;
        book[japanese]=std::move(next);
        return true;
    } catch (const Json::exception&) {return false;}
}
} // namespace kibo::web::battle
