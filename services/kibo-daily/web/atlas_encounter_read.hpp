#pragma once
#include "atlas_encounter.hpp"
#include "atlas_evidence.hpp"
#include <filesystem>
#include <fstream>
#include <source_location>

namespace kibo::web::encounter::feed {
struct Invalid {unsigned line;};
inline void Check(bool condition,std::source_location where=std::source_location::current()) {
    if (!condition) throw Invalid{where.line()};
}
inline int Number(const Json& n,int low=0,int high=999999999) {
    Check(n.is_number_integer() && n>=low && n<=high);
    return n.get<int>();
}
inline void List(const Json& arr,std::size_t low,std::size_t high) {
    Check(arr.is_array() && arr.size()>=low && arr.size()<=high);
}
inline void Integers(const Json& arr,int low,int high,std::size_t min,std::size_t max) {
    List(arr,min,max);
    for (auto& value:arr) Number(value,low,high);
}
inline void Sheet(const Json& row,std::size_t low,std::size_t high) {
    Check(row.is_object() && row.size()>=low && row.size()<=high);
}
inline void Name(View s) {
    Check(!s.empty() && s.size()<=144 && s.find_first_of("<>\r\n\t")==View::npos &&
        s.find("://")==View::npos);
}
inline void Keep(Json& obj,std::initializer_list<View> keys) {
    Check(obj.is_object());
    for (auto it=obj.begin();it!=obj.end();) {
        if (std::find(keys.begin(),keys.end(),it.key())==keys.end()) it=obj.erase(it);
        else ++it;
    }
}
// Keep numeric mechanics, game labels and identifiers. Omit article text,
// descriptions, HTML, URLs, presentation assets and unrelated root objects.
inline void Clean(Json& value,int depth=0) {
    Check(depth<22);
    if (value.is_array()) {
        Check(value.size()<=5000);
        for (auto& item:value) Clean(item,depth+1);
    } else if (value.is_object()) {
        Check(value.size()<=5000);
        for (auto it=value.begin();it!=value.end();) {
            const auto& key=it.key();
            if (key=="img" || key=="art" || key=="portrait" || key=="icon" || key=="desc" ||
                key=="texts" || key=="clause" || key=="effect" || key=="text" || key=="color" || key=="note" ||
                key=="description" || key=="url") it=value.erase(it);
            else {
                Name(key);Clean(*it,depth+1);++it;
            }
        }
    } else if (value.is_number()) {
        auto n=value.get<double>();
        Check(std::isfinite(n) && std::abs(n)<=4294967296.);
    } else if (value.is_string()) {
        auto& word=value.get_ref<const Text&>();
        Check(word.size()<=180 && word.find_first_of("<>\r\n\t")==Text::npos && word.find("://")==Text::npos);
    } else Check(value.is_boolean() || value.is_null());
}
inline void Register(Source& s,View table,std::size_t min,std::size_t max) {
    auto& list=s.doc.at(table);
    auto& index=s.ordered[Text(table)];
    List(list,min,max);
    for (std::size_t i=0;i<list.size();++i) {
        auto& entry=list[i];
        Name(Label(entry));
        Check(index.emplace(Number(entry.at("id")),i).second);
    }
}
inline void Stats(const Json& set) {
    Sheet(set,0,128);
    for (auto& [k,v]:set.items()) {
        Check(AsId(k)>=0);
        Number(v,-10000000,999999999);
    }
}
inline void Catalog(Source& s) {
    auto& x=s.doc;
    Keep(x,{"meta","stats","curve","roster","absent","elements","slots","classes","rarities","quality",
        "gear","sets","essenceGroups","essences","foods","enemies","enemyCurves","dungeons","pressure",
        "sigils","echoes","consts","setFx","essenceFx","affixFx","kiboBond","gradeCost","abyssEchoes","abyssFx",
        "eliteAffixes","worldTiers","sneakFx"});
    const auto& meta=x.at("meta");
    Check(Int(meta,"schema")==1);
    // "version" here is the publisher's cache key, not an ordered game build.
    Check(evidence::Parse(Label(meta,"game")).has_value());
    Name(Label(meta,"version"));
    if (meta.contains("channel")) Check(Label(meta,"channel")=="public" || Label(meta,"channel")=="live");
    for (auto key:{"test","preview","beta","isTest","isBeta","isPreview"})
        Check(!meta.contains(key) || Group(meta,key)==false);
    Register(s,"roster",18,200);Register(s,"gear",105,1500);Register(s,"sets",5,200);
    Register(s,"essences",55,1000);Register(s,"foods",130,2500);
    Register(s,"enemies",280,4000);Register(s,"dungeons",168,2000);Register(s,"elements",10,32);
    Sheet(x.at("stats"),45,400);
    for (auto& [id,row]:x.at("stats").items()) {
        Check(AsId(id)>0 && row.at("ratio").is_boolean());
        Name(Label(row));
    }
    for (int i=0;i<10;++i) {
        auto* elm=s.Find("elements",i);Check(elm!=nullptr);
        Stats(elm->at("counter"));
    }
    for (int id:attributes) Integers(x.at("curve").at(std::to_string(id)),1,5000000,100,240);
    std::set<Text> slugs;
    for (auto& row:x.at("roster")) {
        auto slug=Label(row,"slug");Name(Label(row,"role"));Name(Label(row,"rarity"));
        Check(Slug(slug) && slugs.emplace(slug).second);
        Number(row.at("id"),100000,199999);Number(row.at("element"),0,9);
    }
    const auto& curves=x.at("enemyCurves");
    Sheet(curves,4,150);
    for (auto& [id,row]:curves.items()) {
        Check(AsId(id)>0);
        for (auto key:{"1","3","5","201"}) Integers(row.at(key),0,999999999,110,240);
    }
    for (auto& row:x.at("enemies")) {
        Check(curves.contains(std::to_string(Number(row.at("tpl"),1))));
        Number(row.at("type"),1,20);
        auto& stats=row.at("base");Stats(stats);
        for (auto key:{"1","3","5","201","202","221"}) Number(stats.at(key),0,1000000);
        Integers(row.at("elements"),0,9,0,6);
        if (row.contains("tiers")) {
            List(row.at("tiers"),1,16);
            for (auto& span:row.at("tiers")) if (!span.is_null()) Integers(span,0,240,2,2);
        }
    }
    for (auto& row:x.at("dungeons")) {
        Name(Label(row,"family"));
        Number(row.at("level"),1,110);
        List(row.at("lineup"),1,100);
        for (auto& e:row.at("lineup")) {
            Check(s.Find("enemies",Number(e.at("id"),1))!=nullptr);
            Number(e.at("n"),1,9999);
        }
        if (row.contains("scale")) Stats(row.at("scale"));
        if (row.contains("time")) Number(row.at("time"),0,86400);
    }
    List(x.at("pressure"),100,300);
    for (auto& row:x.at("pressure")) {
        List(row,2,2);
        for (auto& n:row) Check(n.is_number() && n>=0 && n<=1);
    }
    for (auto& g:x.at("gear")) {
        Number(g.at("slot"),1,5);Number(g.at("cls"),0,99);Number(g.at("grades"),1,50);
        for (auto key:{"main","elem"}) {
            List(g.at(key),0,25);
            for (auto& z:g.at(key)) {
                Number(z.at("attr"),1,100000);Integers(z.at("v"),0,10000000,1,100);
            }
        }
        List(g.at("affixes"),0,12);
        for (auto& piece:g.at("affixes")) {
            List(piece.at("steps"),1,100);
            for (auto& step:piece.at("steps")) Stats(step.at("stats"));
        }
    }
    for (auto& e:x.at("essences")) {
        e.erase("effects");
        auto& shape=x.at("essenceGroups").at(std::to_string(Number(e.at("group"),1)));
        for (auto key:{"1","3","5"}) Integers(shape.at(key),0,10000000,1,300);
    }
    for (auto& food:x.at("foods")) List(food.at("buffs"),0,50);
    Integers(x.at("kiboBond"),0,1000000,1,100);
    Sheet(x.at("sigils"),9,15);
    std::set<int> marks;
    for (auto& [key,info]:x.at("sigils").items()) {
        Check(AsId(key)>=1 && AsId(key)<=15);
        Check(marks.insert(Number(info.at("stack"),1)).second);
        Number(info.at("max"),1,25);
        List(info.at("buffs"),0,20);
        for (auto& gain:info.at("buffs")) {
            Number(gain.at("attr"),1,9999);
            Number(gain.at("calc"),1,2);
            Number(gain.at("per"),-10000,10000);
        }
        List(info.at("od"),0,12);
        for (auto& extra:info.at("od")) {
            Number(extra.at("id"),1);
            Number(extra.at("dt"),1,1000);
            Number(extra.at("el"),0,9);
            Number(extra.at("per"),1,1000000);
            Number(extra.at("wr"),0,1000000);
            Integers(extra.at("tags"),0,99999,0,100);
        }
    }
}
inline void Timing(Source& s) {
    auto& x=s.doc;
    Keep(x,{"breaks","heroes"});
    Sheet(x.at("heroes"),18,200);
    Sheet(x.at("breaks"),250,4000);
    for (auto& [key,a]:x.at("breaks").items()) {
        Check(AsId(key)>0);
        Integers(a,-1,10000000,4,4);
    }
    for (auto& [slug,kit]:x.at("heroes").items()) {
        Check(Slug(slug));Number(kit.at("kit"),1);
        Stats(kit.at("slots"));
        Sheet(kit.at("freeze"),0,2000);
        for (auto& [key,f]:kit.at("freeze").items()) {
            Check(AsId(key)>0);
            List(f,2,2);
            Check(f[0].is_number() && f[0]>=0 && f[0]<=1000);
            Number(f[1],0,1000);
        }
        if (kit.contains("packs")) {
            Sheet(kit.at("packs"),0,512);
            for (auto& [key,pack]:kit.at("packs").items()) {
                Check(AsId(key)>0);
                List(pack,7,7);
                Integers(pack[0],1,9,1,9);
                Number(pack[1],1,3);
                for (int i:{2,3}) Integers(pack[i],0,999999999,0,100);
                Number(pack[4],0,1);Number(pack[5],0,25);
                Sheet(pack[6],0,9);
                for (auto& effects:pack[6]) Integers(effects,0,999999999,0,100);
            }
        }
        Sheet(kit.at("skills"),4,500);
        Sheet(kit.at("kinds"),1,500);
        for (auto& [code,move]:kit.at("skills").items()) {
            Check(AsId(code)>0);
            for (auto name:{"cd","charges","hint","sp","trigger","hold"}) Number(move.at(name),0,9999999);
            List(move.at("forms"),1,150);
            for (auto& part:move.at("forms")) {
                Number(part.at("len"),1,100000);
                if (part.contains("ind")) Number(part.at("ind"),0,100000);
                List(part.at("hits"),0,2000);
                for (auto& hit:part.at("hits")) {
                    List(hit,4,10);
                    Number(hit.at(0),0,100000);
                    Number(hit.at(3),0,1000);
                    if (hit.size()>4) Number(hit.at(4),0,100000);
                    if (hit.size()>5) Number(hit.at(5),0,999999999);
                    Integers(hit.at(1),0,999999999,0,300);
                }
                List(part.at("win"),0,2000);
                for (auto& w:part.at("win")) Integers(w,0,999999999,6,6);
            }
        }
        Sheet(kit.at("energy"),0,2000);
        for (auto& [key,e]:kit.at("energy").items()) {
            Check(AsId(key)>0);
            Integers(e,-1,10000000,2,2);
        }
    }
}
inline void Character(Source& s,View slug) {
    auto& x=s.doc;
    Keep(x,{"id","slug","name","element","role","rarity","coef","starbless","constellation","friendship",
            "skills","hits","effects","unstated"});
    Check(Slug(slug) && Label(x,"slug")==slug);
    Name(Label(x));Name(Label(x,"role"));
    Number(x.at("id"),100000,199999);
    Number(x.at("element"),0,9);
    for (int k:attributes) Number(x.at("coef").at(std::to_string(k)),0,1000000);
    List(x.at("starbless"),1,80);
    for (auto& star:x.at("starbless")) {
        Number(star.at("level"),1,240);
        Stats(star.at("stats"));
    }
    List(x.at("friendship"),0,100);
    for (auto& item:x.at("friendship")) Stats(item);
    List(x.at("constellation"),0,32);
    for (auto& item:x.at("constellation")) Keep(item,{"title"});
    List(x.at("skills"),4,50);
    for (auto& ability:x.at("skills")) {
        Keep(ability,{"id","kind","kindLabel","name","levels","cost","cd","sp","parts"});
        Number(ability.at("id"),1);Name(Label(ability,"kind"));Name(Label(ability));
        Number(ability.at("levels"),1,64);
        auto& parts=ability.at("parts");
        List(parts,0,64);
        std::set<int> seen;
        for (auto& p:parts) {
            Keep(p,{"i","sec","dmg","scale","el","v","hits","dt","pen","ef","tags","cons","sg"});
            if (!p.contains("dmg") || p.at("dmg")!=true) continue;
            Check(seen.insert(Number(p.at("i"),0,100)).second);
            Name(Label(p,"sec"));
            auto stat=Number(p.at("scale"),1,5);
            Check(stat==1 || stat==3 || stat==5);
            Number(p.at("el"),0,9);
            Number(p.at("dt"),1,2);
            Integers(p.at("v"),0,10000000,12,64);
            if (p.contains("hits")) {
                List(p.at("hits"),1,96);
                for (auto& pair:p.at("hits")) {
                    List(pair,2,2);Number(pair.at(0),1);Number(pair.at(1),1,1000);
                }
            }
        }
        if (ability.contains("cost") && !ability.at("cost").is_null()) Integers(ability.at("cost"),0,99999999,0,64);
    }
    Sheet(x.at("hits"),1,100);
    int groups=0;
    for (auto& [group,list]:x.at("hits").items()) {
        Name(group);
        List(list,0,1000);
        if (!list.empty()) ++groups;
        for (auto& hit:list) {
            Number(hit.at("id"),1);Number(hit.at("sub"),1);Number(hit.at("el"),0,9);
            Number(hit.at("stage"),0,30);Number(hit.at("dt"),0,1000);Number(hit.at("f"),0,1000);
            Number(hit.at("wr"),0,1000000);Number(hit.at("pen"),-1,10000);
            auto scale=Number(hit.at("scale"),1);
            Check(scale==1 || scale==3 || scale==5);
            Integers(hit.at("a"),0,10000000,12,64);
            if (hit.contains("n")) Number(hit.at("n"),1,1000);
        }
    }
    Check(groups>=2);
    std::map<int,const Json*> definitions;
    for (auto& list:x.at("hits")) for (auto& hit:list) {
        auto [it,added]=definitions.emplace(Int(hit,"id"),&hit);
        if (!added) for (auto prop:{"el","scale","a","wr","pen","tags","dt"})
            Check(Group(*it->second,prop)==Group(hit,prop));
    }
    for (auto& ability:x.at("skills")) for (auto& part:ability.at("parts"))
        if (Group(part,"dmg")==true) for (auto& pair:Group(part,"hits"))
            Check(definitions.contains(Number(pair.at(0),1)));
    List(x.at("effects"),0,300);
}
inline Json Parse(View raw) {
    return Json::parse(raw,[](int depth,Json::parse_event_t,Json&){Check(depth<30);return true;});
}
inline Part Decode(View key,Json obj) {
    auto s=std::make_shared<Source>();
    s->doc=std::move(obj);
    if (key=="@base") Catalog(*s);
    else if (key=="@time") Timing(*s);
    else Character(*s,key);
    Clean(s->doc);
    return s;
}
inline bool Linked(const Source& base,const Source& clock) {
    for (auto& fighter:base.doc.at("roster")) {
        auto& kit=Group(clock.doc.at("heroes"),Label(fighter,"slug"));
        if (!kit.is_object() || Int(kit,"kit")/100!=Int(fighter,"id")) return false;
    }
    for (auto& foe:base.doc.at("enemies"))
        if (!Index(clock.doc.at("breaks"),Int(foe,"id")).is_array()) return false;
    return true;
}
inline bool Belongs(const Json& row,const Source& part) {
    auto& sheet=part.doc;
    return Int(row,"id")==Int(sheet,"id") && Label(row,"slug")==Label(sheet,"slug") &&
        Label(row,"name")==Label(sheet,"name") && Label(row,"role")==Label(sheet,"role") &&
        Int(row,"element")==Int(sheet,"element");
}
} // namespace kibo::web::encounter::feed
