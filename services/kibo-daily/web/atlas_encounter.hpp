#pragma once

#include <nlohmann/json.hpp>
#include <algorithm>
#include <array>
#include <charconv>
#include <cmath>
#include <cstdint>
#include <map>
#include <memory>
#include <set>
#include <string>
#include <string_view>
#include <vector>

namespace kibo::web::encounter {
using Json=nlohmann::json;
using Text=std::string;
using View=std::string_view;
using Stamp=std::int64_t;
constexpr View Base="https://www.hideoutgacha.com/games/azur-promilia/damage-calculator/";
constexpr View Damage="games/azur-promilia/damage-calculator";
constexpr View Rotation="games/azur-promilia/rotation-simulator";
constexpr std::array<int,8> attributes{1,3,5,7,8,222,229,230};

inline bool Slug(View key) {
    return !key.empty() && key.size()<=72 && key.front()!='-' && key.back()!='-' &&
        key.find_first_not_of("abcdefghijklmnopqrstuvwxyz0123456789-")==View::npos;
}
inline Text Path(View slug) {
    if (slug=="@base") return Text(Base)+"data.json";
    if (slug=="@time") return Text(Base)+"timing.json";
    return Slug(slug)?Text(Base)+"heroes/"+Text(slug):Text{};
}
inline int AsId(View key) {
    int n=0;
    if (key.empty() || key.size()>9) return -1;
    auto [p,err]=std::from_chars(key.data(),key.data()+key.size(),n);
    return err==std::errc{} && p==key.data()+key.size() && n>=0?n:-1;
}
inline int Int(const Json& j,View key,int fallback=0) {
    if (!j.is_object()) return fallback;
    auto it=j.find(key);
    return it!=j.end() && it->is_number_integer() && *it>=-1000000000 && *it<=1000000000 ? it->get<int>():fallback;
}
inline int At(const Json& row,int key,int fallback=0) {return Int(row,std::to_string(key),fallback);}
inline View Label(const Json& row,View key="name") {
    if (!row.is_object()) return {};
    auto p=row.find(key);
    return p!=row.end() && p->is_string()?View(p->get_ref<const Text&>()):View{};
}
inline const Json& Group(const Json& row,View key) {
    static const Json empty;
    if (!row.is_object()) return empty;
    auto p=row.find(key);
    return p==row.end()?empty:*p;
}
inline const Json& Index(const Json& row,int key) {return Group(row,std::to_string(key));}

struct Source {
    Json doc;
    std::map<Text,std::map<int,std::size_t>,std::less<>> ordered;
    const Json* Find(View group,int id) const {
        auto it=ordered.find(group);
        if (it==ordered.end()) return nullptr;
        auto row=it->second.find(id);
        return row==it->second.end()?nullptr:&doc.at(group).at(row->second);
    }
};
using Part=std::shared_ptr<const Source>;
struct ExtraAnima {Json item,stats,effects;};
inline bool CanEquip(const Json& spirit,const Json& actor) {
    auto role=Label(spirit,"role");
    return role=="Any Role" || (!role.empty() && role==Label(actor,"role"));
}
struct Book {
    Part base,clock;
    std::map<int,ExtraAnima> additional;
    std::map<int,Part> heroes;
    Stamp checked{};
    bool complete() const {
        return base && clock && heroes.size()==base->doc.at("roster").size();
    }
    const Json* Find(View group,int id) const {
        if (group=="essences") if (auto it=additional.find(id);it!=additional.end()) return &it->second.item;
        return base?base->Find(group,id):nullptr;
    }
    const Json& AnimaData(const Json& item,bool effects=false) const {
        auto id=Int(item,"id");
        if (auto it=additional.find(id);it!=additional.end()) return effects?it->second.effects:it->second.stats;
        return Index(Group(base->doc,effects?"essenceFx":"essenceGroups"),effects?id:Int(item,"group"));
    }
    const Json* Actor(int id) const {
        auto i=heroes.find(id);
        return i==heroes.end()?nullptr:&i->second->doc;
    }
    const Json& Times(int id) const {
        auto* head=Find("roster",id);
        static const Json blank;
        return clock && head?Group(clock->doc.at("heroes"),Label(*head,"slug")):blank;
    }
};
using Edition=std::shared_ptr<const Book>;
} // namespace kibo::web::encounter
