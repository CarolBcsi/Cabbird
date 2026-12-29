#pragma once

#include "atlas_explore.hpp"
#include <charconv>
#include <stop_token>

namespace kibo::web::explore::read {
using std::to_string;

// The map publishes an Astro data island. Only its bounded, typed values
// are read. Scripts, free-form descriptions, and destination URLs are not kept.
inline bool Unbox(Json& value,int depth=0) {
    if (depth>16 || !value.is_array() || value.size()!=2 || !value[0].is_number_integer()) return false;
    int kind=value[0].get<int>();
    Json node=std::move(value[1]);
    if (kind==0) {
        if (node.is_object()) for (auto& child:node) {if (!Unbox(child,depth+1)) return false;}
        if (node.is_array()) return false;
    } else if (kind==1 && node.is_array()) {
        for (auto& child:node) if (!Unbox(child,depth+1)) return false;
    } else return false;
    value=std::move(node);
    return true;
}
inline Json ReadIsland(View html) {
    constexpr View head="props=\"{&quot;maps&quot;:";
    auto i=html.find(head);
    if (i==html.npos || html.size()>5*1024*1024) return nullptr;
    i+=7;
    auto end=html.find('"',i);
    if (end==html.npos) return nullptr;
    auto tree=Json::parse(atlas::detail::Decode(html.substr(i,end-i)),nullptr,false);
    if (!tree.is_object()) return nullptr;
    for (auto key:{"maps","places","regions","kibo","chests","pois","collectibles","gatherables","eggs","footnote","locale"})
        if (!tree.contains(key) || !Unbox(tree.at(key))) return nullptr;
    return tree;
}
inline int Num(View s) {
    int n=0;
    auto r=std::from_chars(s.data(),s.data()+s.size(),n);
    return r.ec==std::errc{} && Number(n) ? n : 0;
}
inline int N(const Json& a) {
    if (a.is_string()) return Num(a.get_ref<const Text&>());
    if (!a.is_number_integer()) return 0;
    const auto n=a.get<std::int64_t>();
    return n>0 && n<=999999999?int(n):0;
}
inline int ID(const Json& v,const char* field="id") {return v.contains(field)?N(v.at(field)):0;}
inline Text S(const Json& a) {
    if (a.is_string()) {
        const auto& s=a.get_ref<const Text&>();
        return Plain(s)?s:Text{};
    }
    return a.is_number()?a.dump():Text{};
}
inline Text Field(const Json& a,const char* key="name") {return a.contains(key)?S(a.at(key)):Text{};}
inline const Json& Part(const Json& a,const char* key) {
    static const Json empty=nullptr;
    return a.contains(key)?a.at(key):empty;
}
inline bool Yes(const Json& a,const char* key) {return Part(a,key)==true;}
inline void Add(Facts& out,View key,const Text& detail,int id=0) {
    if ((!detail.empty() || id) && Plain(detail)) out.push_back({Text(key),detail,id});
}
inline int Plane(int id) {return id==701?701001:(id>0 && id<100000)?id*1000:0;}
inline int Axis(const Json& node) {
    if (!node.is_number()) return -1;
    auto x=node.get<double>();
    return x>=0 && x<=1 ? int(std::llround(10000*x)) : -1;
}
inline Pin At(const Json& o,int layer,Text kind) {
    Pin p;
    p.plane=Plane(ID(o,"map"));p.layer=layer;p.x=Axis(o.at("x"));p.y=Axis(o.at("y"));
    p.region=ID(o,"region");p.nearby=ID(o,"near");
    p.key=Field(o,"id");p.name=Field(o);p.kind=std::move(kind);
    return p;
}
inline void Gates(Facts& out,const Json& gates,int depth=0) {
    if (!gates.is_array() || depth>3) return;
    for (auto& gate:gates) {
        Add(out,"quest",Field(gate,"quest"));
        Add(out,"unlock",Field(gate));
        Add(out,"level",Field(gate,"level"));
        Gates(out,Part(gate,"unlock"),depth+1);
    }
}
inline void Items(Facts& facts,const Json& items,View tag) {
    if (!items.is_array()) return;
    for (auto& v:items) {
        Text label=Field(v);
        int number=ID(v);
        if (ID(v,"count")) label+=" × "+Field(v,"count");
        if (ID(v,"level")) label+=" · Lv."+Field(v,"level");
        if (v.contains("min") && v.contains("max")) {
            label+=" × "+Field(v,"min");
            if (v.at("min")!=v.at("max")) label+="–"+Field(v,"max");
        }
        if (Field(v,"kind")=="currency" || (v.contains("type") && ID(v,"type")!=3)) number=0;
        if (!Field(v).empty()) Add(facts,tag,label,number);
        if (Part(v,"items").is_array()) for (auto& opt:v.at("items"))
            if (!Field(opt).empty()) Add(facts,"choice",Field(opt));
    }
}
inline void Wild(Sheet& s,const Json& pets) {
    for (auto& pet:pets) {
        int id=ID(pet);
        auto group=[&](const Json& list,bool roaming) {
            for (auto& [map,area]:list.items()) {
                for (auto& raw:roaming ? area.at("points") : area) {
                    Pin p;
                    p.plane=Plane(Num(map));p.layer=Kibo;p.object=id;p.name=Field(pet);
                    p.x=Axis(raw.at(0));p.y=Axis(raw.at(1));
                    p.kind=roaming ? "roam" : S(raw.at(2));
                    p.nearby=N(raw.at(roaming?2:3));
                    if (roaming) Add(p.facts,"quota",Field(area,"count")+" / "+to_string(area.at("points").size()));
                    else {
                        p.region=N(raw.at(4));
                        if (raw.size()>5) {
                            auto& more=raw[5];
                            Add(p.facts,"condition",Field(more,"cond"));
                            Add(p.facts,"phase",Field(more,"condPhase"));
                            Add(p.facts,"random",Field(more,"random"));
                            Add(p.facts,"slot",Field(more,"slot"));
                            if (Yes(more,"timeInferred") || Yes(more,"idInferred")) Add(p.facts,"inferred","~");
                            if (Yes(more,"boss")) Add(p.facts,"boss",p.name);
                            Add(p.facts,"respawn",Field(more,"reborn"));
                        }
                    }
                    s.pins.emplace_back(std::move(p));
                }
            }
        };
        group(pet.at("spawns"),false);
        group(pet.at("roaming"),true);
    }
}
inline void Harvest(Sheet& s,const Json& nodes) {
    std::map<int,Text> title;
    for (auto& v:nodes.at("kinds")) {
        int id=ID(v);
        title[id]=Field(v);
        auto& facts=s.materials[id];
        Items(facts,v.at("items"),"item");
        if (Yes(v,"itemsInferred")) Add(facts,"inferred","~");
        Gates(facts,Part(v,"unlock"));
    }
    for (auto& row:nodes.at("points")) {
        int section=ID(row,"kind");
        auto p=At(row,Gather,to_string(section));p.section=section;p.name=title[section];
        s.pins.emplace_back(std::move(p));
    }
}
inline void EggsAt(Sheet& s,const Json& eggs) {
    auto append=[](Facts& facts,const Json& options) {
        if (!options.is_array()) return;
        for (auto& opt:options) {
            const auto& egg=opt.at("egg");
            auto chance=Field(opt,"chance");
            Add(facts,"egg",Field(egg)+(chance.empty() ? "" : " · "+chance+"%"),ID(egg));
        }
    };
    for (auto& pool:eggs.at("pools")) {
        auto& f=s.pools[ID(pool,"pool")];
        Add(f,"quota",Field(pool,"quantity")+" / "+Field(pool,"candidates"));
        append(f,pool.at("eggs"));
        for (auto& lv:Part(pool,"byDifficulty")) {
            Add(f,"difficulty",Field(lv,"difficulty"));
            append(f,Part(lv,"eggs"));
        }
    }
    for (auto mode:{"pairs","challenge","random","pickups"}) for (auto& v:eggs.at(mode)) {
        auto p=At(v,Eggs,mode);
        p.section=ID(v,"pool");
        p.object=ID(Part(v,"egg"));
        p.name=Field(Part(v,"egg"));
        if (p.name.empty()) p.name=Field(v,"container");
        if (Part(v,"near").is_string()) Add(p.facts,"near",Field(v,"near"));
        if (v.contains("kibo")) Add(p.facts,"kibo",Field(v.at("kibo")),ID(v.at("kibo")));
        if (v.contains("challenge")) Add(p.facts,"event",Field(v.at("challenge")));
        Add(p.facts,"seconds",Field(eggs.at("cooldowns"),mode));
        Add(p.facts,"container",Field(v,"container"));
        s.pins.emplace_back(std::move(p));
    }
}

inline void Treasures(Sheet& s,const Json& dir,bool chest) {
    for (auto& [id,drops]:dir.at("drops").items()) {
        auto& facts=s.drops[Num(id)];
        if (facts.empty()) Items(facts,drops,"drop");
    }
    if (chest) for (auto& [id,rotation]:dir.at("rotations").items())
        Add(s.rotations[Num(id)],"quota",Field(rotation,"active")+" / "+Field(rotation,"sites"));
    for (auto& row:dir.at(chest?"chests":"collectibles")) {
        auto p=At(row,chest ? Chest : Discovery,Field(row,"kind"));
        if (chest) {
            p.section=ID(row,"group");
            Add(p.facts,"boss",Field(row,"boss"));
            Add(p.facts,"tier",Field(row,"tier"));
            Add(p.facts,"mimic",Field(row,"mimicChance"));
            for (auto& [k,v]:Part(row,"mimicChanceByDifficulty").items()) Add(p.facts,"mimic",S(v),Num(k));
            for (auto& t:Part(row,"tiers")) Add(p.facts,"tier",Field(t,"tier"),ID(t,"drop"));
            auto& unlocks=dir.at("unlocks");
            if (unlocks.contains(p.key)) Gates(p.facts,unlocks.at(p.key));
            for (auto& v:Part(row,"mimicDrops")) if (int drop=N(v)) Add(p.facts,"mimicDrop","",drop);
        } else {
            Add(p.facts,"element",Field(Part(row,"element")));
            Add(p.facts,"stage",Field(row,"playable"));
            auto& read=Part(row,"reading");
            auto href=Field(read,"href");
            if (auto start=href.find("/library/");start!=Text::npos)
                Add(p.facts,"reading",Field(read,"title"),Num(View(href).substr(start+9)));
            if (Yes(row,"hiddenOnMap")) Add(p.facts,"hidden","~");
            Gates(p.facts,Part(row,"unlock"));
            Items(p.facts,Part(row,"cost"),"cost");Items(p.facts,Part(row,"rewards"),"reward");
            auto photo=Field(row,"photo");
            if (photo.starts_with("/images/ui/texture/explore/tex_explore_icon_photo") && photo.ends_with(".webp") &&
                photo.find_first_not_of("/abcdefghijklmnopqrstuvwxyzABCDEFGHIJKLMNOPQRSTUVWXYZ0123456789_.")==Text::npos &&
                photo.find("..")==Text::npos) Add(p.facts,"photo",photo);
        }
        for (auto& v:Part(row,"drops")) if (int drop=N(v)) Add(p.facts,"box","",drop);
        s.pins.emplace_back(std::move(p));
    }
}
inline void Stops(Sheet& s,const Json& dir) {
    std::map<int,Text> categories;
    for (auto& what:dir.at("kinds")) categories[ID(what)]=Field(what);
    for (auto& row:dir.at("pois")) {
        int kind=ID(row,"kind");
        auto p=At(row,Service,to_string(kind));
        Add(p.facts,"type",categories[kind]);
        Gates(p.facts,Part(row,"unlock"));
        Items(p.facts,Part(row,"produces"),"made");
        for (auto& pet:Part(row,"kibo")) {
            auto href=Field(pet,"href");
            if (auto start=href.find("/kibo/");start!=Text::npos)
                Add(p.facts,"kibo",Field(pet),Num(View(href).substr(start+6)));
        }
        auto& warp=Part(row,"teleport");
        if (Yes(warp,"needsActivation")) Add(p.facts,"activate","~");
        Add(p.facts,"target",Field(warp,"targetName"),Plane(ID(warp,"targetMap")));
        s.pins.emplace_back(std::move(p));
    }
}
inline bool Parse(Sheet& s,View html,bool japanese) {
    auto tree=ReadIsland(html);
    if (tree.is_null() || tree.at("locale")!=(japanese?"ja":"en")) return false;
    auto footer=Field(tree,"footnote");
    auto i=footer.find_first_of("123456789");
    if (i==footer.npos || !(s.version=Num(View(footer).substr(i)))) return false;
    for (auto& row:tree.at("maps")) {
        int key=Plane(ID(row));
        if (Field(row,"image")!="/images/ui/texture/minimap/tex_minimap_"+to_string(key)+".webp") return false;
        s.names[key]=Field(row);
    }
    for (auto& row:tree.at("places")) s.places[ID(row)]=Field(row);
    for (auto& row:tree.at("regions")) s.regions[ID(row)]=Field(row);
    s.pins.reserve(9400);
    Wild(s,tree.at("kibo"));
    Harvest(s,tree.at("gatherables"));
    EggsAt(s,tree.at("eggs"));
    Treasures(s,tree.at("chests"),true);
    Treasures(s,tree.at("collectibles"),false);
    Stops(s,tree.at("pois"));
    return Valid(s);
}
inline bool Update(Book& b,std::size_t lang,View html,std::int64_t now) {
    if (lang>=b.editions.size()) return false;
    try {
        auto s=std::make_shared<Sheet>();
        if (!Parse(*s,html,lang!=0)) return false;
        const auto& old=b.editions[lang];
        if (old && (s->version<old->version || s->pins.size()*5<old->pins.size()*4)) return false;
        s->fetched=now;
        b.editions[lang]=std::move(s);
        return true;
    } catch (const Json::exception&) {return false;}
}
} // namespace kibo::web::explore::read
