#pragma once

#include <nlohmann/json.hpp>

#include <algorithm>
#include <array>
#include <charconv>
#include <chrono>
#include <cstdint>
#include <map>
#include <memory>
#include <set>
#include <stop_token>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

namespace kibo::web::heroes {

struct Item {
    int id{};
    std::string name, icon;
};

namespace detail {
using View = std::string_view;
using Json = nlohmann::json;
using Text = std::string;

struct Skill {
    int id{};
    Text name, labels, icon;
    std::vector<Text> values, effects;
    std::vector<int> gold, cooldown, energy;
};
struct Stage {
    int step{}, level{}, coins{}, condition{};
    Text name, items;
};
struct Page {
    Text name, role, primary, secondary;
    int rarity{};
    std::vector<int> recommend, alternative;
    std::vector<Skill> skills;
    std::vector<Stage> grades, ranks;
};
struct Sheet {
    std::map<int,Page> rows;
    std::map<int,std::vector<int>> exp; // Hero level rows (0) and Anima cumulative XP by rarity.
    std::int64_t read{};
};
struct Guide {
    Text name, slug, art, role, element, extra;
    bool useIcon{};
};
struct Source {
    std::map<int,Guide> rows;
    std::vector<Text> unlinked;
    std::int64_t read{};
    int build{};
};
struct English {
    Text slug;
    int build{};
    std::int64_t read{};
    Json skills=Json::array(), stats=Json::array(), breaks=Json::array();
};

inline std::int64_t Now() {
    return std::chrono::duration_cast<std::chrono::seconds>(
        std::chrono::system_clock::now().time_since_epoch()).count();
}
inline int Number(View s) {
    if (s.empty() || s.size()>9) return -1;
    int n{};
    auto [last,error]=std::from_chars(s.data(),s.data()+s.size(),n);
    return error==std::errc{} && last==s.data()+s.size() && n>=0 ? n : -1;
}
inline bool Anima(int id) { return id>=10000 && id<100000; }
inline bool Id(int id) { return id>=10000 && id<1000000; }
inline bool Label(View s, std::size_t limit=144) {
    return s.size()<=limit && s.find_first_of("<>\\")==View::npos &&
        std::none_of(s.begin(),s.end(),[](unsigned char c){return c<32;});
}
inline Text Find(const std::map<int,Text>& names,int id) {
    auto it=names.find(id);
    return it==names.end() ? Text{} : it->second;
}
inline std::vector<View> Split(View s,char sep) {
    std::vector<View> parts;
    if (s.empty() || s.size()>2048) return parts;
    for (;;) {
        auto end=s.find(sep);
        parts.push_back(s.substr(0,end));
        if (end==View::npos || parts.size()>=64) break;
        s.remove_prefix(end+1);
    }
    return parts;
}
inline void Append(Text& out,View part,View separator=" · ") {
    if (part.empty()) return;
    if (!out.empty()) out+=separator;
    out+=part;
}
inline bool Art(int id,View key) {
    if (!Anima(id)) return key==std::to_string(id);
    auto sep=key.find('_');
    return sep!=View::npos && key.size()<=16 && key.find_first_not_of("0123456789_")==View::npos &&
        Number(key.substr(0,sep))>=0 && Number(key.substr(sep+1))>=0;
}
inline bool Slug(View s) {
    return !s.empty() && s.size()<=96 && s.find_first_not_of("abcdefghijklmnopqrstuvwxyz0123456789-")==View::npos;
}
inline Text SkillAsset(bool anima,View key) {
    if (key.empty() || key.size()>16 || key.find_first_not_of("0123456789_")!=View::npos) return {};
    return Text("https://promilia.ennead.cc/images/ui/icon/")+
        (anima ? "buffs/tex_icon_status_skill_entry_" : "skillicon/tex_icon_skill_")+Text(key)+".webp";
}
inline Text Asset(int id,View art,bool large,bool useIcon=false) {
    if (!Art(id,art)) return {};
    const bool pair=id==199001 || id==199002;
    Text prefix=Anima(id) ? (large ? "texture/soulessence/soulessencegacham/tex_icon_soulessence_gacha_"
                                  : "icon/soulessences/tex_icon_soulessences_") :
        (large ? (pair ? "texture/herol/tex_icon_hero_l_grade_" : "texture/herol/tex_icon_hero_l_")
               : "icon/heros/tex_icon_hero_s_");
    if (large && Anima(id) && useIcon) prefix="icon/soulessenceb/tex_icon_soulessenceb_";
    return "https://promilia.ennead.cc/images/ui/"+prefix+Text(art)+(pair && !large ? "_1" : "")+".webp";
}
} // namespace detail

// Immutable snapshots keep the news worker's copies of Directory cheap.
struct Book {
    std::shared_ptr<const detail::Sheet> cn, jp;
    // Ennead EN/JA followed by the CN/TW/JA/EN Wiki character and spirit lists.
    std::array<std::shared_ptr<const detail::Source>,12> sources{};
    std::map<int,std::shared_ptr<const detail::English>> english;
    std::int64_t checkedEnglish{};
    int cursor{};
};

} // namespace kibo::web::heroes

#include "atlas_heroes_data.hpp"
#include "atlas_heroes_tables.hpp"
#include "atlas_heroes_english.hpp"
#include "atlas_heroes_guides.hpp"
#include "atlas_heroes_view.hpp"
