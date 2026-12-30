#pragma once

#include "atlas_sources.hpp"

#include <charconv>
#include <chrono>
#include <set>
#include <nlohmann/json.hpp>

namespace kibo::web::sources {
using Json=nlohmann::json;

inline bool Starts(View& text,View prefix) {
    if (!text.starts_with(prefix)) return false;
    text.remove_prefix(prefix.size());
    return true;
}
inline bool One(View text,std::initializer_list<View> values) {
    return std::find(values.begin(),values.end(),text)!=values.end();
}
inline int Number(View text) {
    int n{};
    if (text.empty() || text.size()>9) return 0;
    auto [end,status]=std::from_chars(text.data(),text.data()+text.size(),n);
    return status==std::errc{} && end==text.data()+text.size() && n>0 ? n : 0;
}
inline bool ValidDay(int value) {
    if (value<20200101 || value>20991231) return false;
    return std::chrono::year_month_day{std::chrono::year{value/10000},
        std::chrono::month{unsigned(value/100%100)},std::chrono::day{unsigned(value%100)}}.ok();
}
// An event is an absolute instant, independent of the 04:00 game reset.
// Reject timestamps without an explicit offset, including invalid dates.
inline std::int64_t EventTime(View text) {
    using namespace std::chrono;
    if (text.size()!=25 || text[4]!='-' || text[7]!='-' || text[10]!='T' ||
        text[13]!=':' || text[16]!=':' || (text[19]!='+' && text[19]!='-') || text[22]!=':') return 0;
    auto read=[&](int start,int length=2) {
        auto part=text.substr(start,length);
        return part.find_first_not_of("0123456789")==View::npos?Number(part):10000;
    };
    int date=read(0,4)*10000+read(5)*100+read(8);
    if (!ValidDay(date) || read(5)>12 || read(8)>31 || read(11)>23 || read(14)>59 ||
        read(17)>59 || read(20)>14 || read(23)>59 || (read(20)==14 && read(23))) return 0;
    auto local=sys_days{year{date/10000}/unsigned(date/100%100)/unsigned(date%100)}+
        hours(read(11))+minutes(read(14))+seconds(read(17));
    auto offset=minutes(60*read(20)+read(23))*(text[19]=='+'?1:-1);
    return duration_cast<seconds>((local-offset).time_since_epoch()).count();
}
inline int Hex(unsigned char c) {
    if (c>='0' && c<='9') return c-'0';
    if (c>='A' && c<='F') return c-'A'+10;
    if (c>='a' && c<='f') return c-'a'+10;
    return -1;
}
// Some publishers supply escaped CJK slugs. Accept complete, printable
// UTF-8 only. No escapes for ASCII (including delimiters or path traversal).
inline Text Unescape(View path) {
    Text out;
    out.reserve(path.size());
    for (std::size_t at=0;at<path.size();++at) {
        if (path[at]!='%') { out+=path[at];continue; }
        if (at+2>=path.size()) return {};
        int a=Hex(path[at+1]),b=Hex(path[at+2]);
        if (a<8 || b<0) return {};
        out+=char(a*16+b);
        at+=2;
    }
    if (path.find('%')!=View::npos) {
        for (std::size_t i=0;i<out.size();) {
            const unsigned first=static_cast<unsigned char>(out[i++]);
            if (first<128) continue;
            if (first<0xc2 || first>0xf4) return {};
            int more=first<0xe0 ? 1 : first<0xf0 ? 2 : 3;
            unsigned cp=first & (0x7fu>>(more+1));
            for (int k=0;k<more;++k) {
                if (i==out.size() || (out[i]&0xc0)!=0x80) return {};
                cp=cp*64+(out[i++]&0x3f);
            }
            if ((more==2 && cp<0x800) || (more==3 && cp<0x10000) || cp>0x10ffff ||
                (cp>=0xd800 && cp<=0xdfff) || cp<0xa0 || (cp>=0x200b && cp<=0x206f) ||
                cp==0xfeff) return {};
        }
    }
    return out;
}
inline bool SafePath(View key,View path) {
    if (path.empty() || path.size()>512 || path.front()=='/' || path.front()=='.' ||
        path.find("/.")!=View::npos || path.find("//")!=View::npos || path.find("..")!=View::npos ||
        path.find_first_not_of("0123456789abcdefghijklmnopqrstuvwxyzABCDEFGHIJKLMNOPQRSTUVWXYZ/-_.%")!=View::npos)
        return false;
    return path.find('%')==View::npos || (One(key,{"ale","meta","bwiki","wikiru"}) && !Unescape(path).empty());
}
inline View StripLanguage(View& path,View fallback) {
    if (Starts(path,"zh-cn/")) return "zh";
    if (Starts(path,"zh-tw/")) return "tw";
    if (path.size()>2 && path[2]=='/') {
        for (const auto language:languages) if (path.substr(0,2)==language) {
            path.remove_prefix(3);
            return language;
        }
    }
    return fallback;
}
// Strip only known game namespaces. A publisher with several games must not
// leak unrelated pages, ads, login links or redirects into the reading list.
inline View Subject(const Site& site,View path,View& language) {
    const View key=site.key;
    if (key=="yuan" && !Starts(path,"azur-promilia-wiki/")) return {};
    language=StripLanguage(path,(key=="owl" || key=="apdb")?View{"en"}:site.language);
    if (One(key,{"hideout","eog","owl"})) {
        if (!Starts(path,"games/azur-promilia/")) return {};
    } else if (One(key,{"ale","nod","piglife","gamerch","huginn"})) {
        if (!Starts(path,"azur-promilia/")) return {};
    } else if (key=="hohzuki") {
        if (!Starts(path,"azurpromilia-")) return {};
    } else if (key=="ldplayer") {
        if (!Starts(path,"blog/azur-promilia-")) return {};
    } else if (key=="meta" && !Starts(path,"azurpromilia/")) return {};
    if (key=="handbook") Starts(path,"reference/");
    if (key=="kibosoku") Starts(path,"db/");
    if (path.ends_with('/')) path.remove_suffix(1);
    if (path.ends_with(".html")) path.remove_suffix(5);
    return path;
}
inline View Topic(View path) {
    auto group=path.substr(0,path.find('/'));
    auto has=[&](View s){return path.find(s)!=View::npos;};
    if (One(group,{"k","kibo","kibos","chipo","mounts","rare-kibo","kibo-duel","best-kibo-for"})) return "kibo";
    if (One(group,{"c","chars","characters","character-information","character"})) return has("/kibo-") ? "kibo" : "hero";
    if (One(group,{"anima","reison","lingzi","spirits"})) return "anima";
    if (One(group,{"eggs","egg-planner"})) return "egg";
    if (One(group,{"gear","equip","equipment","gear-sets"})) return "gear";
    if (One(group,{"factors","aptitude-roller"})) return "factor";
    if (One(group,{"library","readings","letters"})) return "reading";
    if (One(group,{"materials","items","items-extra","sell-goods"})) {
        if (has("/kibo-egg-")) return "egg";
        if (has("/accessory-") || has("/forge-")) return "gear";
        if (has("/crop-")) return "home";
        if (has("/soulessence-")) return "anima";
        if (has("/food-") || has("/cookbook-")) return "food";
        return "item";
    }
    if (One(group,{"dungeons","stages","abyss","endgame"})) return "stage";
    if (One(group,{"farm","work","stations","ranch","homestead","home"})) return "home";
    if (One(group,{"food","cuisine"})) return "food";
    if (One(group,{"map","places","explore","routes","encounters"})) return "field";
    if (One(group,{"tools","planner","iv","capture","calculators","rotation"})) return "tools";
    if (One(group,{"news","events","patch-notes","updates","banners","calendar"})) return "news";
    if (has("achievement")) return "achieve";
    if (has("team") || has("party-") || has("formation")) return "team";
    if (has("coupon") || has("redeem") || has("-code") || group=="codes") return "codes";
    if (has("world-book-")) return "reading";
    if (has("home-") || has("homestead") || has("housing") || has("farm-")) return "home";
    if (has("egg-") || has("-egg") || has("hatch")) return "egg";
    if (has("kibo-gene") || has("factor") || has("talent") || has("potential")) return "factor";
    if (has("kibo-") || has("-kibo")) return "kibo";
    if (has("equipment") || has("gear") || has("build")) return "gear";
    if (has("map") || has("world-") || has("collectible")) return "field";
    if (has("calculator") || has("-planner") || has("simulator")) return "tools";
    return "guides";
}

inline bool Classify(const Site& site,Page& page) {
    if (!SafePath(site.key,page.path)) return false;
    auto subject=Subject(site,page.path,page.language);
    if (subject.empty() || subject=="community/friend-codes" || subject=="ja") return false;
    auto group=subject.substr(0,subject.find('/'));
    if (site.key=="gamerch") {
        if (!Number(subject)) return false;
    } else if (!One(site.key,{"hohzuki","ldplayer"}) && !One(group,{
        "anima","changelog","characters","eggs","exp-calculator","factors","field-exp","food","gear","items",
        "kibo","kibo-optimizer","library","map","ranch","requests","sell-goods","star-blessings","stations",
        "talent-planner","work","k","c","elements","equip","gacha","gallery","plan","spirits","stages","world",
        "cuisine","equipment","guides","homestead","lingzi","news","tools","codes","patch-notes","systems",
        "abyss","achievements","aptitude-roller","beginner-guide","character-information","community",
        "damage-calculator","database","dungeons","egg-planner","egg-route","general-info","homestead-guide",
        "homestead-optimizer","interactive-map","kibo-duel-damage","kibo-duel-ranked","kibo-duel-roles",
        "kibo-hunt","kibo-locations","letters","quests","readings","rotation-simulator","tutorials",
        "cbt","combat-guide","damage-formula","events","farm","gacha-costs","getting-started","kibos",
        "materials","multiplayer","progression","release","verification","what-is-azur-promilia","mechanics",
        "updates","f2p-builds","kibo-calculator","mounts","release-date","reroll-guide","standard-5-star-builds",
        "teams","tier-list","archives","category","topic","banners","character","reroll","tier-lists","endgame",
        "bundles","encounters","extras","places","pools","requirements","rewards","skills","styles","chars",
        "chipo","codex","explore","items-extra","planner","reison","tierlist","calendar","capture","glossary",
        "history","hunt","iv","kibo-duel","market","tier","builder","contents","coupons","ascension-calculator",
        "best-kibo-for","daily-planner","evolution-calculator","gacha-planner","gear-sets","homestead-planner",
        "kibo-finder","recipes","team-synergy","trade-calculator","builds","faq","growth","guide","probability",
        "rotation","types","regions","sigils","taiwan","routes","topics","story"})) return false;
    page.topic=Topic(subject);
    return true;
}
// A roster row may be an in-page record. Its key is a local reference,
// never a URL to be fetched. Check the same namespace on disk and on import.
inline bool ClassifyFeed(const Feed& feed,Page& page) {
    const auto& site=*Find(feed.site);
    if (feed.kind==Kind::Shelf) {
        View tail=page.path;
        if (site.key!="archive" || !SafePath(site.key,tail) || !Starts(tail,feed.path) ||
            !Starts(tail,"/") || tail.empty() || tail.size()>64 ||
            tail.find_first_not_of("0123456789abcdefghijklmnopqrstuvwxyzABCDEFGHIJKLMNOPQRSTUVWXYZ_-")!=View::npos) return false;
        page.language=site.language;
        page.topic=feed.path=="items" && tail.starts_with("egg-")?"egg":feed.topic;
        return !page.topic.empty();
    }
    if (feed.kind!=Kind::Roster && feed.kind!=Kind::Feature) return Classify(site,page);
    page.topic=feed.topic;
    page.language=site.language;
    if (int tool=RoutineTool(feed);tool>=0 && tool<routine::Planner) page.language=routine::editions[tool].language;
    if (int tool=MarkTool(feed);tool>=0 && tool<4) page.language=languages[tool];
    if (int tool=PetTool(feed);tool>=0) page.language=tool%3==2?"tw":tool%3==1?"ja":"en";
    if (page.topic.empty()) return false;
    if (feed.kind==Kind::Feature) return page.path==feed.path;
    if (!SafePath(site.key,page.path)) return false;
    View path=page.path;
    const auto prefix=!feed.section.empty()?feed.section:(feed.site=="bwiki"?feed.topic:feed.path);
    if (!Starts(path,prefix) || !Starts(path,"/") || path.empty() || path.find('/')!=View::npos) return false;
    return site.key!="archive" || feed.path=="task" || Number(path)>0;
}

inline View Trim(View s) {
    auto a=s.find_first_not_of(" \t\n\r");
    if (a==s.npos) return {};
    s=s.substr(a,s.find_last_not_of(" \t\n\r")-a+1);
    if (s.starts_with("<![CDATA[") && s.ends_with("]]>")) s=s.substr(9,s.size()-12);
    return s;
}
// Each position is an explicit roster ID plus the short published name.
// The producer lists the two support Kibo as interchangeable. Keep them in
// their own columns until the reader chooses the order.
struct LabParty {
    std::array<int,9> ids{};
    std::array<View,9> names{};
};
inline bool ReadParty(View source,LabParty& plan) {
    for (std::size_t i=0;i<plan.ids.size();++i) {
        auto bar=source.find('|');
        if ((bar==View::npos)!=(i==8)) return false;
        auto item=source.substr(0,bar);
        auto pos=item.find('=');
        if (pos==View::npos) return false;
        auto id=Number(item.substr(0,pos));
        plan.names[i]=item.substr(pos+1);
        if (!id || plan.names[i].empty() || plan.names[i].size()>96 ||
            plan.names[i].find_first_of("<>|=\n\r")!=View::npos) return false;
        if (i<3 ? id<100000 || id>199999 : i<6 ? id<500000 || id>599999 : id<=10000 || id>10999) return false;
        for (std::size_t j=0;j<i;++j) if (plan.ids[j]==id) return false;
        plan.ids[i]=id;
        if (bar!=View::npos) source.remove_prefix(bar+1);
    }
    return true;
}
inline int Published(View stamp) {
    if (stamp.size()<10 || stamp[4]!='-' || stamp[7]!='-') return 0;
    const auto n=Number(stamp.substr(0,4))*10000+Number(stamp.substr(5,2))*100+Number(stamp.substr(8,2));
    return ValidDay(n) ? n : 0;
}
// A deliberately narrow subset of the Sitemap format. Skip alternate and
// image links. No entities, DTDs, scripts, XPath or recursive fetches.
inline bool Parse(const Feed& feed,View xml,Edition& out) {
    const auto& site=*Find(feed.site);
    if (xml.size()>4*1024*1024 || xml.find("<!DOCTYPE")!=View::npos || xml.find("<!ENTITY")!=View::npos)
        return false;
    const auto begin=xml.find("<urlset");
    if (begin==View::npos || begin>4096 || !Trim(xml).ends_with("</urlset>")) return false;
    xml=Trim(xml.substr(begin));
    xml.remove_suffix(9);
    std::set<View> seen;
    unsigned total{};
    auto rest=xml;
    for (;;) {
        auto row=rest.find("<url>");
        if (row==View::npos) break;
        if (++total>30000) return false;
        rest.remove_prefix(row+5);
        auto close=rest.find("</url>");
        if (close==View::npos) return false;
        auto fields=rest.substr(0,close);
        rest.remove_prefix(close+6);
        auto start=fields.find("<loc>"),end=fields.find("</loc>");
        if (start==View::npos || end==View::npos || end<start+5 || fields.find("<url>")!=View::npos ||
            fields.find("<loc>",start+5)!=View::npos) return false;
        auto address=Trim(fields.substr(start+5,end-(start+5)));
        if (!Starts(address,site.origin) || address.empty()) continue;
        Page page{Text(address),{},{}};
        if (!Classify(site,page) || !seen.insert(address).second) continue;
        auto date=fields.find("<lastmod>"),dateEnd=fields.find("</lastmod>");
        if (date!=View::npos && dateEnd!=View::npos && dateEnd>date+9)
            page.day=Published(Trim(fields.substr(date+9,dateEnd-date-9)));
        if (out.pages.size()>=12000) return false;
        out.pages.push_back(std::move(page));
    }
    if (out.pages.size()<feed.minimum) return false;
    std::sort(out.pages.begin(),out.pages.end(),[](auto& a,auto& b){return a.path<b.path;});
    return true;
}

} // namespace kibo::web::sources
