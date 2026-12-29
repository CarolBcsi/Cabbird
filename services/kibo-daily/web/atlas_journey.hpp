#pragma once

#include "atlas_tactics.hpp"

namespace kibo::web::journey {
using library::Json;
using library::Text;
using library::View;
using library::detail::Plain;

// Public reference pages, in the language in which their names are printed.
// Indexes are cache keys. Append a feed instead of renumbering a saved feed.
enum Feed { StageCN,StageTW,StageJP,StageEN,Routes,FoodCN,FoodJP,FoodEN,
            LibraryJP,LibraryEN,StarsJP,StarsEN,GoodsJP,GoodsEN,RanchJP,RanchEN,FoodBW,TierJP,TierEN,
            EstateCN,EstateJP,StaffJP,StaffEN,StudyJP,StudyEN,Count };
struct Source {
    View book,locale,url;
    std::size_t minimum;
};
inline constexpr std::array<Source,Count> sources{{
    {"stage","zh-CN","https://azurpromiliawiki.net/zh-cn/stages/",95},
    {"stage","zh-TW","https://azurpromiliawiki.net/zh-tw/stages/",95},
    {"stage","ja-JP","https://azurpromiliawiki.net/ja/stages/",95},
    {"stage","en-US","https://azurpromiliawiki.net/en/stages/",95},
    {"stage","zh-CN","https://azuprohub.com/zh-cn/stages/",9},
    {"food","zh-CN","https://azuprohub.com/zh-cn/cuisine/",60},
    {"food","ja-JP","https://promilia.ennead.cc/ja/food",68},
    {"food","en-US","https://promilia.ennead.cc/food",68},
    {"reading","ja-JP","https://promilia.ennead.cc/ja/library",80},
    {"reading","en-US","https://promilia.ennead.cc/library",80},
    {"blessing","ja-JP","https://promilia.ennead.cc/ja/star-blessings",66},
    {"blessing","en-US","https://promilia.ennead.cc/star-blessings",66},
    {"trade","ja-JP","https://promilia.ennead.cc/ja/sell-goods",360},
    {"trade","en-US","https://promilia.ennead.cc/sell-goods",360},
    {"ranch","ja-JP","https://promilia.ennead.cc/ja/ranch",18},
    {"ranch","en-US","https://promilia.ennead.cc/ranch",18},
    {"food","zh-CN","https://wiki.biligame.com/ap/%E6%96%99%E7%90%86%E5%9B%BE%E9%89%B4",65},
    {"stage","ja-JP","https://promilia.ennead.cc/ja/requests",76},
    {"stage","en-US","https://promilia.ennead.cc/requests",76},
    {"farm","zh-CN","https://azuprohub.com/zh-cn/homestead/",78},
    {"farm","ja-JP","https://azuprohub.com/ja/homestead/",78},
    {"work","ja-JP","https://promilia.ennead.cc/ja/stations",32},
    {"work","en-US","https://promilia.ennead.cc/stations",32},
    {"study","ja-JP","https://promilia.ennead.cc/ja/field-exp",2},
    {"study","en-US","https://promilia.ennead.cc/field-exp",2}
}};

inline bool EstateSource(std::size_t i) {return i==EstateCN || i==EstateJP;}
inline bool StaffSource(std::size_t i) {return i==StaffJP || i==StaffEN;}
inline bool StudySource(std::size_t i) {return i==StudyJP || i==StudyEN;}
struct Assignment {
    int job{},size{},baseMin{},baseMax{};
    bool recommended{};
    std::array<Text,4> best,speed;
};
inline bool WorkerSafe(const Assignment& w) {
    if (w.job<=0 || w.job>1000 || w.size<1 || w.size>8 ||
        w.baseMin<0 || w.baseMax<w.baseMin || w.baseMax>10000) return false;
    for (std::size_t i=0;i<w.best.size();++i) {
        if (!Plain(w.best[i],30) || !Plain(w.speed[i],60)) return false;
    }
    return true;
}
inline bool TierSource(std::size_t i) {return i==TierJP || i==TierEN;}
inline bool Available(std::size_t i,View edition) {
    if ((i==TierJP || i==StaffJP || i==StudyJP || i==EstateCN) && edition.starts_with("zh-")) return true;
    return sources.at(i).locale==edition || (edition=="zh-TW" && (i==Routes || i==FoodCN || i==FoodBW));
}
inline bool Supports(View book) {
    return std::any_of(sources.begin(),sources.end(),[&](const auto& f){return f.book==book;});
}

// No external markup, open-ended URLs, client identifiers or private game
// inputs are stored here. A reference is a public article key, never a UID.
enum Role { Note,Material,Equipment,Enemy,Partner,Character,Meal,Volume,Stock,Ticket,Prerequisite,Boss };
struct Detail {
    Text section,label,value;
    int role{},id{};
    std::shared_ptr<const Assignment> work{};
};
struct Entry {
    Text key,title,group,tag,icon,slug;
    std::vector<Detail> details;
};
struct Chapter {
    std::vector<Entry> rows;
    std::int64_t checked{};
};
using Part=std::shared_ptr<const Chapter>;
struct Book { std::array<Part,Count> shelf; };
inline bool KitchenPhoto(View icon) {
    return icon.starts_with("/s_") && icon.find("/reference-")!=icon.npos && icon.ends_with(".webp") &&
        icon.size()<=130 && icon.find("..")==icon.npos && std::count(icon.begin(),icon.end(),'/')==2 &&
        icon.find_first_not_of("abcdefghijklmnopqrstuvwxyz0123456789/_-.")==icon.npos;
}
inline bool WikiPhoto(View s) {
    return s.starts_with("/images/ap/") && s.ends_with(".png") && s.size()<100 &&
        s.find("..")==s.npos && std::count(s.begin(),s.end(),'/')==5 &&
        s.find_first_not_of("abcdefghijklmnopqrstuvwxyz0123456789/_.-")==s.npos;
}
inline bool StageArt(View s) {
    return (s.starts_with("/images/ui/atlas/dungeonmaterial/tex_dungeonmaterial_boss_icon") ||
            s.starts_with("/images/ui/texture/nestteamup/tex_nestcoopteamup_material_") ||
            s.starts_with("/images/ui/texture/nestteamup/tex_nestcoopteamup_boss_")) &&
        s.size()<155 && s.ends_with(".webp") && s.find("..")==s.npos &&
        s.find_first_not_of("abcdefghijklmnopqrstuvwxyz0123456789_/.")==s.npos;
}
inline bool Safe(const Entry& e) {
    if (e.key.empty() || e.title.empty() || !Plain(e.key,150) || !Plain(e.title,220) ||
        !Plain(e.group,210) || !Plain(e.tag,320) || (!library::detail::Icon(e.icon) && !KitchenPhoto(e.icon) && !WikiPhoto(e.icon) && !StageArt(e.icon)) ||
        (!e.slug.empty() && !library::detail::Slug(e.slug)) || e.details.empty() || e.details.size()>256) return false;
    for (const auto& r:e.details)
        if ((r.work && (r.role!=Partner || !WorkerSafe(*r.work))) || !Plain(r.section,180) || !Plain(r.label,320) || !Plain(r.value,620) ||
            (r.label.empty() && r.value.empty()) || r.role<Note || r.role>Boss ||
            r.id<0 || r.id>999999999) return false;
    return true;
}
inline bool Complete(std::size_t i,const Chapter& c,const Part& previous={}) {
    if (c.rows.size()<sources.at(i).minimum || c.rows.size()>4096 || c.checked<=0 ||
        (previous && c.rows.size()*10<previous->rows.size()*9)) return false;
    std::set<View> unique;
    for (const auto& e:c.rows)
        if (!Safe(e) || !unique.insert(e.key).second) return false;
    return true;
}
inline int TierNumber(View label) {
    constexpr std::array<View,10> labels{"Ⅰ","Ⅱ","Ⅲ","Ⅳ","Ⅴ","Ⅵ","Ⅶ","Ⅷ","Ⅸ","Ⅹ"};
    auto it=std::find(labels.begin(),labels.end(),label);
    return it==labels.end()?0:static_cast<int>(it-labels.begin()+1);
}
inline Text ReadLink(std::size_t i,const Entry& e) {
    Text url(sources.at(i).url);
    if (e.slug.empty()) return url;
    if (TierSource(i)) {
        url+="/"+e.slug;
        if (auto n=TierNumber(e.tag)) url+="?tier="+std::to_string(n);
        return url;
    }
    if (StaffSource(i)) {
        if (e.key.starts_with("job-")) {url.erase(url.rfind('/'));url+="/work";}
        return url+"/"+e.slug;
    }
    if (EstateSource(i)) {
        if (e.slug=="more") url+="product/page/2/";
        else if (e.slug!="index") url+=e.slug+"/";
        return url+"#"+e.key;
    }
    if (i==Routes) return url+"#"+e.slug;
    if (i==FoodCN) return url+"#catalog-"+e.slug;
    if (i==LibraryJP || i==LibraryEN || i==StarsJP || i==StarsEN) return url+"/"+e.slug;
    if (i==GoodsJP || i==GoodsEN || i==FoodJP || i==FoodEN) {
        url.erase(url.rfind('/'));
        return url+"/items/"+e.slug;
    }
    return url;
}

inline void to_json(Json& j,const Detail& r) {
    j=Json::array({r.section,r.label,r.value,r.role,r.id});
    if (r.work) {
        const auto& w=*r.work;
        j.push_back(Json::array({w.job,w.size,w.baseMin,w.baseMax,w.recommended,w.best,w.speed}));
    }
}
inline void from_json(const Json& j,Detail& r) {
    j.at(0).get_to(r.section);j.at(1).get_to(r.label);j.at(2).get_to(r.value);
    j.at(3).get_to(r.role);j.at(4).get_to(r.id);
    if (j.size()>5) {
        const auto& v=j.at(5);
        auto w=std::make_shared<Assignment>();
        v.at(0).get_to(w->job);v.at(1).get_to(w->size);
        v.at(2).get_to(w->baseMin);v.at(3).get_to(w->baseMax);
        v.at(4).get_to(w->recommended);v.at(5).get_to(w->best);v.at(6).get_to(w->speed);
        r.work=std::move(w);
    }
}
inline void to_json(Json& j,const Entry& e) {
    j=Json::array({e.key,e.title,e.group,e.tag,e.icon,e.slug,e.details});
}
inline void from_json(const Json& j,Entry& e) {
    j.at(0).get_to(e.key);j.at(1).get_to(e.title);j.at(2).get_to(e.group);
    j.at(3).get_to(e.tag);j.at(4).get_to(e.icon);j.at(5).get_to(e.slug);
    j.at(6).get_to(e.details);
}
inline Json Save(const Book& book) {
    Json out=Json::array();
    for (const auto& s:book.shelf)
        out.push_back(s ? Json::array({s->checked,s->rows}) : Json(nullptr));
    return out;
}
inline bool Restore(Book& book,const Json& data,std::int64_t now) {
    if (!data.is_array()) return false;
    bool fresh=true;
    for (std::size_t i=0;i<Count;++i) try {
        const auto& section=data.at(i);
        auto part=std::make_shared<Chapter>();
        section.at(0).get_to(part->checked);
        section.at(1).get_to(part->rows);
        if (part->checked>now || !Complete(i,*part)) {fresh=false;continue;}
        book.shelf[i]=std::move(part);
    } catch (const Json::exception&) {fresh=false;}
    return fresh;
}
} // namespace kibo::web::journey
