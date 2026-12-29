#pragma once

#include "atlas_honors.hpp"
#include "atlas_heroes.hpp"

namespace kibo::web::tactics {
using library::Json;
using library::Text;
using library::View;
using library::detail::Positive;
using library::detail::Plain;
using library::detail::Between;
using honors::TextOnly;
using Ids=std::vector<int>;

enum Topic { Squad, Outfit, Staff, Job, Breeding, Evolve, Facility, Affiliate };
struct Page {
    // A slot can contain alternatives. Unassigned Kibo stay in the shared
    // collection; never zip a list of suggested pets with three characters.
    int topic{};
    Text article,credit,video,condition;
    std::array<Ids,3> people,pets;
    Ids shared;
    std::array<Text,6> fields;
};
struct Chapter {
    std::vector<Page> pages;
    std::map<int,Text> characters,kibo;
    std::map<Text,Text> articles,hub;
};
using Shelf=std::shared_ptr<const Chapter>;
struct Book { std::array<Shelf,5> shelves; };

inline constexpr std::array<View,5> base{
    "https://yuanaruru.com/azur-promilia-wiki/zh-cn/",
    "https://yuanaruru.com/azur-promilia-wiki/",
    "https://promiliadex.com/ja/",
    "https://promiliadex.com/",
    "https://promiliadex.com/zh-tw/"
};
inline Text Hub(std::size_t edition) {
    return "https://azuprohub.com/"+Text(library::editions.at(edition))+"/guides/";
}
inline constexpr std::array<View,6> squadGuides{"team-comps-guide","minamoto-chiyo-teams",
    "morwyn-teams","tushan-xiaoyu-teams","lan-xiangzi-teams","ruby-teams"};
inline Text Article(int lang,View key) {
    Text url(base.at(lang));
    if (lang<2) {
        if (key=="work") return url+"kibo/work/";
        if (key=="teams" || key=="builds" || key=="housing" || key=="tier-list" ||
            key=="theory" || key=="damage") return url+"community/"+Text(key)+"/";
        return url+"systems/"+Text(key)+"/";
    }
    return url+"guides/"+Text(key)+"/";
}
inline bool Slug(View s) {
    return !s.empty() && s.size()<=90 &&
        s.find_first_not_of("abcdefghijklmnopqrstuvwxyz0123456789-")==View::npos;
}
inline bool Video(View s) {
    return s.size()==12 && s.starts_with("BV") &&
        s.find_first_not_of("ABCDEFGHIJKLMNOPQRSTUVWXYZabcdefghijklmnopqrstuvwxyz0123456789")==View::npos;
}
inline bool Hero(int n) {return n>=100000 && n<200000;}
inline bool Kibo(int n) {return n>=500000 && n<600000;}
inline bool Sane(const Page& p) {
    if (p.topic<Squad || p.topic>Affiliate || !Slug(p.article) ||
        !Plain(p.credit,110) || !Plain(p.condition,240) || (!p.video.empty() && !Video(p.video))) return false;
    if ((p.topic==Squad || p.topic==Outfit || p.topic==Affiliate) && p.people[0].empty()) return false;
    for (const auto& f:p.fields) if (!Plain(f,520)) return false;
    for (auto& a:p.people) if (a.size()>20 || !std::all_of(a.begin(),a.end(),Hero)) return false;
    for (auto& a:p.pets) if (a.size()>24 || !std::all_of(a.begin(),a.end(),Kibo)) return false;
    return p.shared.size()<=32 && std::all_of(p.shared.begin(),p.shared.end(),Kibo);
}
inline bool Sane(const Chapter& c) {
    if (c.pages.size()>4096 || c.characters.size()>512 || c.kibo.size()>4096 || c.articles.size()>640) return false;
    for (auto& [i,k]:c.characters) if (!Hero(i) || !Slug(k)) return false;
    for (auto& [i,k]:c.kibo) if (!Kibo(i) || !Slug(k)) return false;
    for (auto list:{&c.articles,&c.hub}) {
        if (list->size()>640) return false;
        for (auto& [k,title]:*list) if (!Slug(k) || title.empty() || !Plain(title,310)) return false;
    }
    return std::all_of(c.pages.begin(),c.pages.end(),[](auto& p){return Sane(p);});
}
inline void to_json(Json& j,const Page& p) {
    j=Json::array({p.topic,p.article,p.credit,p.video,p.condition,p.people,p.pets,p.shared,p.fields});
}
inline void from_json(const Json& j,Page& p) {
    j.at(0).get_to(p.topic); j.at(1).get_to(p.article); j.at(2).get_to(p.credit); j.at(3).get_to(p.video);
    j.at(4).get_to(p.condition); j.at(5).get_to(p.people); j.at(6).get_to(p.pets);
    j.at(7).get_to(p.shared); j.at(8).get_to(p.fields);
}
inline Json Save(const Book& b) {
    auto j=Json::array();
    for (auto& c:b.shelves) j.push_back(!c?Json(nullptr):Json::array({c->pages,c->characters,c->kibo,c->articles,c->hub}));
    return j;
}
inline bool Restore(Book& b,const Json& j) {
    if (!j.is_array() || j.size()!=b.shelves.size()) return false;
    bool complete=true;
    for (int i=0;i<5;++i) try {
        auto& value=j.at(i);
        auto c=std::make_shared<Chapter>();
        value.at(0).get_to(c->pages);value.at(1).get_to(c->characters);value.at(2).get_to(c->kibo);
        value.at(3).get_to(c->articles);
        if (value.size()>4) value.at(4).get_to(c->hub);
        if (i<4 && c->hub.empty()) complete=false;
        if (Sane(*c) && (!c->pages.empty() || !c->articles.empty() || !c->hub.empty())) b.shelves[i]=std::move(c);
        else complete=false;
    } catch (const Json::exception&) {complete=false;}
    return complete;
}
inline bool Has(const Page& p,int id) {
    auto in=[&](const Ids& list){return std::find(list.begin(),list.end(),id)!=list.end();};
    if (Hero(id)) return std::any_of(p.people.begin(),p.people.end(),in);
    return in(p.shared) || std::any_of(p.pets.begin(),p.pets.end(),in);
}
} // namespace kibo::web::tactics
