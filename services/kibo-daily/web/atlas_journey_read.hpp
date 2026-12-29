#pragma once
#include <iostream>
#include <cmath>
#include <stop_token>
#include "atlas_journey.hpp"
#include "atlas_tactics_read.hpp"

namespace kibo::web::journey::read {
using library::detail::Between;
using library::detail::Positive;
using library::detail::Decode;
using tactics::read::Pieces;
using tactics::read::Split;
using tactics::read::Trim;

inline Text Clean(View html) {
    return Trim(honors::TextOnly(html));
}
inline Text Inner(View html,View opening,View closing) {
    const auto start=html.find(opening);
    if (start==html.npos) return {};
    html.remove_prefix(start+opening.size());
    const auto end=html.find(closing);
    return end==html.npos ? Text{} : Clean(html.substr(0,end));
}
inline void Add(Entry& e,Text section,Text name,Text value={},int role=Note,int id=0) {
    if (!name.empty() || !value.empty())
        e.details.push_back({std::move(section),std::move(name),std::move(value),role,id});
}
inline void Join(Text& s,View term) {
    if (term.empty()) return;
    if (!s.empty()) s+=" · ";
    s+=term;
}
inline Text Number(double n) {
    Text s=std::to_string(n);
    if (s.find('.')!=s.npos) {
        while (s.ends_with('0')) s.pop_back();
        if (s.ends_with('.')) s.pop_back();
    }
    return s;
}

// The live headings supply the actual tiers. Do not derive tier numbers
// from link order: several gear challenges start at II or IV.
// Cross-checked unlock and recommendation pairs on each public tier selector.
inline Text Threshold(int section,int tier) {
    constexpr int unlock[][6]={{1,15,25,35,45,55},{10,20,40,50,60,70},{15,20,30,40,50,0}};
    constexpr int levels[][6]={{15,35,45,55,65,75},{20,40,60,70,80,90},{30,50,60,70,80,0}};
    if (section<1 || section>3 || tier<1 || tier>6 || !unlock[section-1][tier-1]) return {};
    return "Lv"+std::to_string(unlock[section-1][tier-1])+" → Lv"+std::to_string(levels[section-1][tier-1]);
}
inline void Chips(Entry& e,View html,Text heading,bool monsters) {
    while (true) {
        auto pos=html.find("class=\"ichip\"");
        if (pos==html.npos) break;
        html.remove_prefix(pos+13);
        const auto start=html.find('>');
        if (start==html.npos) break;
        const auto finish=html.find("</b>",start);
        if (finish==html.npos) break;
        auto chip=html.substr(0,finish+4);
        auto label=Inner(chip,"<span>","</span>");
        auto value=Inner(chip,"<b>","</b>");
        if (value.empty()) value=Inner(chip,"<b title=\""+Between(chip,"<b title=\"","\"")+"\">","</b>");
        if (label.empty()) label=Between(chip,"data-item=\"","\"");
        int id=monsters ? Positive(Between(chip,"/k/","/")) : Positive(Between(chip,"data-eq=\"","\""));
        if (!label.empty()) Add(e,heading,label,value,monsters?Enemy:id?Equipment:Material,id);
        html.remove_prefix(finish+4);
    }
}
inline bool Stages(Chapter& c,View html) {
    auto groups=Split(html,"<div class=\"stp\"");
    if (groups.size()<7) return false;
    for (std::size_t i=1;i<groups.size();++i) {
        auto panel=groups[i];
        auto group=Inner(panel,"<h2 class=\"pth\">","</h2>");
        if (group.empty()) return false;
        const bool tiers=panel.find("<article class=\"box sts\"")!=panel.npos;
        auto cards=tiers ? Pieces(panel,"<article class=\"box sts\"","</article>") :
                           Pieces(panel,"<details class=\"box std\"","</details>",512);
        if (cards.empty()) return false;
        for (auto raw:cards) {
            Entry e;
            e.group=group;
            if (tiers) {
                e.title=Inner(raw,"<h3>","</h3>");
                e.key=Between(raw,"data-sts=\"","\"");
                if (e.key.empty()) return false;
                for (auto btn:Pieces(raw,"<button class=\"chip\" data-sts=","</button>")) {
                    auto tick=Clean(btn);
                    auto value=Positive(Between(btn,"data-v=\"","\""));
                    if (tick.empty() || !value) return false;
                    const bool selected=btn.find("aria-pressed=\"true\"")!=btn.npos;
                    if (selected) e.tag=tick;
                    Add(e,"@tier",tick,Threshold(static_cast<int>(i),value));
                }
                if (e.tag.empty()) return false;
            } else {
                e.title=Inner(raw,"<b>","</b>");
                e.tag=Inner(raw,"<span class=\"stn\">","</span>");
                auto heading=panel.substr(0,static_cast<std::size_t>(raw.data()-panel.data()));
                auto mark=heading.rfind("<h2 class=\"sth\">");
                if (mark!=heading.npos) Join(e.group,Inner(heading.substr(mark),"<h2 class=\"sth\">","</h2>"));
                e.key=e.group+" "+e.tag+" "+e.title;
            }
            if (e.title.empty()) return false;
            const auto metrics=Between(raw,"<div class=\"stm\">","</div>");
            for (auto v:Pieces(metrics,"<span>","</span>")) {
                if (v.find("<b>")==v.npos) continue;
                Add(e,"@cost",Clean(v.substr(0,v.find("<b>"))),Inner(v,"<b>","</b>"));
            }
            Chips(e,metrics,"@cost",false);
            for (auto note:Pieces(raw,"<p class=\"muted stg\">","</p>")) Add(e,"@goal",Clean(note));
            auto blocks=Split(raw,"<div class=\"stl\">");
            for (std::size_t j=1;j<blocks.size();++j) {
                const auto piece=blocks[j];
                auto title=Clean(piece.substr(0,piece.find("</div>")));
                auto waves=Split(piece,"<div class=\"stw\">");
                if (waves.size()==1) Chips(e,piece,title,false);
                for (std::size_t k=1;k<waves.size();++k) {
                    auto label=title;
                    Join(label,Inner(waves[k],"<small>","</small>"));
                    Chips(e,waves[k],label,true);
                }
            }
            Add(e,"@multi",Inner(raw,"<p class=\"muted stmp\">","</p>"));
            if (std::none_of(e.details.begin(),e.details.end(),[](auto& f){return f.role==Material || f.role==Equipment;})) return false;
            c.rows.push_back(std::move(e));
        }
    }
    return true;
}

inline bool RoutesPage(Chapter& c,View doc) {
    for (auto raw:Pieces(doc,"<article ","</article>",512)) {
        if (raw.find("data-stage-entry")==raw.npos) continue;
        Entry e;
        e.key=e.slug=Between(raw,"id=\"","\"");
        e.title=Inner(raw,"<h2>","</h2>");
        e.group=Between(raw,"data-category=\"","\"");
        for (auto metric:Pieces(raw,"<dt>","</dd>"))
            Add(e,"@cost",Inner(metric,"<dt>","</dt>"),metric.find("<dd>")==metric.npos?Text{}:Clean(metric.substr(metric.find("<dd>"))));
        auto parts=Split(raw,"<h3>");
        for (std::size_t i=1;i<parts.size();++i) {
            auto h=Clean(parts[i].substr(0,parts[i].find("</h3>")));
            for (auto line:Pieces(parts[i],"<li>","</li>")) {
                auto anchor=Between(line,"<a ","</a>");
                auto name=anchor.empty() ? Inner(line,"<li>","<span") : Clean("<a "+anchor+"</a>");
                Add(e,h,name,Inner(line,"<span>","</span>"),Material);
            }
        }
        c.rows.push_back(std::move(e));
    }
    return true;
}

// Astro islands already contain the facts displayed by the article. Read
// inert JSON only, accepting just the primitive and array encodings used there.
inline Json Unwrap(const Json& part,int depth=0) {
    if (depth>18 || !part.is_array() || part.size()<2 || !part.at(0).is_number_integer()) return nullptr;
    const auto& value=part.at(1);
    if (part.at(0)==1 && value.is_array()) {
        auto list=Json::array();
        for (const auto& x:value) list.push_back(Unwrap(x,depth+1));
        return list;
    }
    if (part.at(0)!=0) return nullptr;
    if (!value.is_object()) return value;
    auto item=Json::object();
    for (auto& [k,v]:value.items()) item[k]=Unwrap(v,depth+1);
    return item;
}
inline Text S(const Json& v) {
    if (v.is_string()) return library::detail::Fact(v.get_ref<const Text&>());
    return v.is_number() ? Number(v.get<double>()) : Text{};
}
inline Text Name(const Json& obj,const char* key="name") {
    return obj.contains(key) ? S(obj.at(key)) : Text{};
}
inline int Id(const Json& obj,const char* key="id") {
    if (!obj.contains(key) || !obj.at(key).is_number_integer()) return 0;
    const auto n=obj.at(key).get<std::int64_t>();
    return n>0 && n<1000000000 ? static_cast<int>(n) : 0;
}
inline Text ItemSlug(const Json& obj) {
    auto path=Name(obj,"href");
    auto i=path.rfind('/');
    if (i==path.npos || !View(path).substr(0,i).ends_with("/items")) return {};
    return path.substr(i+1);
}
inline Text Picture(const Json& obj) {
    auto path=Name(obj,"icon");
    return library::detail::Icon(path) ? path : Text{};
}
inline bool HubKitchen(Chapter& c,View doc) {
    constexpr View key="<script data-rc-data type=\"application/json\">";
    auto begin=doc.find(key);
    if (begin==doc.npos) return false;
    doc.remove_prefix(begin+key.size());
    auto stop=doc.find("</script>");
    if (stop==doc.npos) return false;
    auto body=Json::parse(doc.substr(0,stop),nullptr,false);
    if (!body.is_object() || !body.at("rows").is_array()) return false;
    for (const auto& r:body.at("rows")) {
        Entry e;
        e.key=e.slug=Name(r,"id");
        if (r.contains("image")) {
            auto url=Name(r.at("image"),"src");
            constexpr View base="https://img.azuprohub.com";
            if (url.starts_with(base) && KitchenPhoto(View(url).substr(base.size()))) e.icon=url.substr(base.size());
        }
        e.title=Name(r);
        for (const auto& label:r.at("tags")) Join(e.group,S(label));
        e.tag=std::to_string(r.at("variants").size());
        for (const auto& option:r.at("variants")) {
            auto name=Name(option);
            auto stars=Name(option,"stars");
            auto label=Name(option,"quality");
            if (label.empty()) label=name;
            if (!stars.empty()) label+=" · "+stars+"★";
            for (auto& [key1,value]:option.at("fields").items())
                if (!S(value).empty()) Add(e,label,key1,S(value));
        }
        c.rows.push_back(std::move(e));
    }
    return true;
}
inline Text Buffs(const Json& data) {
    Text result;
    for (const auto& modifier:data.at("modifiers")) {
        auto stat=Name(modifier,"stat");
        if (stat.empty() || !modifier.at("value").is_number()) continue;
        double n=modifier.at("value").get<double>();
        if (modifier.at("isPercent")==true) n*=100;
        Join(result,stat+(n>=0 ? " +" : " ")+Number(n)+(modifier.at("isPercent")==true ? "%" : ""));
    }
    return result;
}
inline void Kitchen(Chapter& c,const Json& view) {
    for (const auto& r:view.at("items")) {
        Entry e;
        e.title=Name(r);
        e.group=Name(r,"typeName");
        e.icon=Picture(r);
        const auto& grades=r.at("qualities");
        e.key=Name(grades.at(0),"item");
        e.tag=std::to_string(grades.size());
        e.slug=ItemSlug(grades.at(0));
        for (const auto& w:r.at("stations")) {
            auto time=Name(r,"baseSeconds");
            Add(e,"@work",Name(w),time.empty()?Text{}:time+" s");
        }
        for (const auto& v:r.at("unlockSummary")) {
            auto level=Name(v,"starSenseLevel");
            Add(e,"@unlock",Name(v),level.empty()?Text{}:"Lv"+level);
        }
        for (const auto& a:grades) {
            auto title=Name(a,"qualityName");
            if (title.empty()) title=e.title;
            auto value=Buffs(a);
            if (value.empty() && grades.size()==1) value=Name(r.at("effect"),"text");
            auto duration=Name(a,"durationSeconds");
            if (!duration.empty()) Join(value,duration+" s");
            Add(e,title,e.title,value,Meal,Id(a,"item"));
            if (auto hunger=Name(a,"kiboFullness");!hunger.empty()) Add(e,title,"@full",hunger);
        }
        c.rows.push_back(std::move(e));
    }
}
inline void Stacks(Chapter& c,const Json& data) {
    std::map<int,Text> shelves,tags;
    for (const auto& a:data.at("shelves")) shelves[a.at("id").get<int>()]=Name(a);
    for (const auto& a:data.at("categories")) tags[a.at("id").get<int>()]=Name(a);
    for (const auto& b:data.at("books")) {
        Entry e;
        e.title=Name(b);
        e.slug=Name(b,"slug");
        e.key=e.slug.substr(0,e.slug.find('-'));
        e.icon=Picture(b);
        e.group=shelves[b.at("shelf").get<int>()];
        e.tag=Name(b,"where");
        Add(e,"@place",e.tag,Name(b,"source"));
        Add(e,"@volume","@parts",Name(b,"parts"));
        for (const auto& n:b.at("categories")) Add(e,"@theme",tags[n.get<int>()]);
        c.rows.push_back(std::move(e));
    }
}
inline void Blessings(Chapter& c,const Json& data) {
    std::map<int,Text> heroes;
    for (const auto& a:data.at("characters")) heroes[Id(a)]=Name(a);
    for (const auto& b:data.at("blessings")) {
        Entry e;
        e.title=Name(b);
        e.key=e.slug=Name(b,"slug");
        e.icon=Picture(b);
        e.group=Name(b,"rarityName");
        e.tag=Name(b,"skill");
        for (const auto& n:b.at("stats")) Add(e,"@stats",S(n));
        if (!e.tag.empty()) Add(e,"@skill",e.tag);
        for (const auto& val:b.at("heroes")) {
            int id=val.get<int>();
            if (tactics::Hero(id) && heroes.contains(id)) Add(e,"@cast",heroes[id],{},Character,id);
        }
        c.rows.push_back(std::move(e));
    }
}
inline bool Market(Chapter& c,const Json& data) {
    c.market=exchange::Restore(exchange::Extract(data));
    if (!c.market) return false;
    std::map<int,Text> groups;
    for (const auto& g:data.at("groups")) groups[Id(g)]=Name(g);
    for (const auto& a:data.at("items")) {
        Entry e;
        e.key=Name(a,"itemId");
        e.title=Name(a);
        e.icon=Picture(a);
        e.slug=ItemSlug(a);
        e.group=groups[Id(a,"group")];
        e.tag=Name(a,"price");
        Add(e,"@price",e.title,e.tag,Stock,Id(a,"itemId"));
        const auto& recipe=a.at("recipe");
        if (recipe.is_object()) {
            Add(e,"@work",Name(recipe,"station"),Name(recipe,"seconds")+" s · ×"+Name(recipe,"output"));
            for (auto& raw:recipe.at("ingredients"))
                Add(e,"@recipe",Name(raw),"×"+Name(raw,"count"),Material,Id(raw,"itemId"));
        }
        c.rows.push_back(std::move(e));
    }
    return SameGoods(c);
}
inline void Ranch(Chapter& c,const Json& data) {
    for (auto& item:data.at("items")) {
        Entry e;
        e.key=Name(item,"id");
        e.title=Name(item);
        e.icon=Picture(item);
        for (const auto& row:data.at("profiles")) {
            for (const auto& p:row.at("products")) {
                if (Id(p,"item")!=Id(item)) continue;
                const int every=Id(p,"every");
                if (!every) continue;
                Text detail=Number(every/60.)+" min · ×"+Name(p,"min");
                if (p.at("min")!=p.at("max")) detail+="–"+Name(p,"max");
                for (auto& k:row.at("kibo")) {
                    if (!tactics::Kibo(k.get<int>())) continue;
                    Add(e,"@pasture",Name(data.at("kibo").at(S(k))),detail,Partner,k.get<int>());
                }
            }
        }
        e.tag=std::to_string(e.details.size());
        c.rows.push_back(std::move(e));
    }
}
inline bool Guide(Chapter& c,std::size_t channel,View html) {
    static constexpr std::array<View,5> fields{"view","books","blessings","percent","locale"};
    auto group=(channel-FoodJP)/2;
    auto marker="props=\"{&quot;"+Text(fields.at(group))+"&quot;:";
    auto pos=group==4 ? html.rfind(marker) : html.find(marker);
    if (pos==html.npos) return false;
    auto content=Between(html.substr(pos),"props=\"","\"");
    auto parsed=Json::parse(content,nullptr,false);
    if (!parsed.is_object()) return false;
    auto doc=Json::object();
    for (auto& [k,v]:parsed.items()) doc[k]=Unwrap(v);
    if (doc.at("locale")!=(sources.at(channel).locale=="ja-JP"?"ja":"en")) return false;
    switch (group) {
        case 0:Kitchen(c,doc.at("view"));break;
        case 1:Stacks(c,doc);break;
        case 2:Blessings(c,doc);break;
        case 3:return Market(c,doc);
        case 4:Ranch(c,doc);break;
        default:return false;
    }
    return true;
}

inline bool WikiMeals(Chapter& c,View doc) {
    // One Wiki row describes a single quality. Join only the named
    // qualities of the same dish, never item IDs guessed from an icon.
    std::map<Text,std::size_t> index;
    for (auto row:Pieces(doc,"data-param0=","</tr>",1024)) {
        auto cells=Pieces(row,"<td","</td>",8);
        if (cells.size()!=5) return false;
        Text name=Inner(cells.front(),"class=\"common_item-name\">","</span>");
        if (name.empty()) return false;
        auto image=Between(cells.front(),"src=\"https://patchwiki.biligame.com","\"");
        if (!WikiPhoto(image)) image.clear();
        auto title=name;
        for (View q:{"普通","优质","卓越","完美","臻品"})
            if (name.starts_with(q) && name.size()>q.size()) {
                title.erase(0,q.size());
                break;
            }
        auto [it,inserted]=index.emplace(title,c.rows.size());
        if (inserted) {
            Entry meal;
            meal.key="bw-"+title;
            meal.title=title;
            meal.group=Between(row,"data-param2=\"","\"");
            meal.icon=image;
            c.rows.push_back(std::move(meal));
        }
        auto& e=c.rows.at(it->second);
        if (!image.empty() && e.icon!=image) return false;
        auto section=name+" · "+Between(row,"data-param1=\"","\"");
        auto points=Between(row,"data-param3=\"","\"");
        if (Positive(points)) Add(e,section,"@full",points);
        auto effect=Inner(cells[2],">","<br");
        auto extra=cells[2].find("<br");
        auto contents=[](View cell) {return Clean(cell.substr(cell.find('>')+1));};
        if (extra!=View::npos && effect.starts_with("奇波饱腹值") && !points.empty())
            effect=contents(cells[2].substr(extra));
        else effect=contents(cells[2]);
        if (!effect.empty()) Add(e,section,"食用效果",effect);
        if (auto place=contents(cells[4]);!place.empty()) Add(e,section,"获取方式",place);
        e.tag=std::to_string(Positive(e.tag)+1);
    }
    return true;
}
// One article per dungeon. The visible level selector contains separate
// reward sets. Never expand the last tier across the other difficulties.
inline std::set<Text> DungeonLinks(View doc,bool jp) {
    std::set<Text> out;
    const View head=jp?"href=\"/ja/requests/":"href=\"/requests/";
    for (auto a:Pieces(doc,head,"\"",120)) {
        a.remove_prefix(head.size());
        if (a=="crisis-hunts" || a=="abyss" || !library::detail::Slug(a)) continue;
        out.emplace(a);
    }
    if (out.size()<15 || out.size()>40) return {};
    return out;
}
inline Text DungeonArt(View index,bool jp,const Text& slug) {
    const auto link=(jp?"href=\"/ja/requests/":"href=\"/requests/")+slug+"\"";
    const auto start=index.find(link);
    auto end=index.find("</a>",start);
    if (end==index.npos) return {};
    auto images=Pieces(index.substr(start,end-start),"<img src=\"","\"",24);
    if (images.size()<2) return {};
    View image=images[1];
    image.remove_prefix(View("<img src=\"").size());
    if (image.starts_with("/images/ui/icon/currency/tex_icon_currency_stamina")) return {};
    return library::detail::Icon(image) || StageArt(image)?Text(image):Text{};
}
inline bool Reward(Entry& e,const Json& q,const Text& section,bool rates=false) {
    const auto kind=Name(q,"kind");
    const auto role=kind=="item"?Material:kind=="gear"?Equipment:kind=="currency"?Ticket:Note;
    auto id=Id(q);
    auto n=Name(q);
    if (role==Note || !id || n.empty()) return false;
    auto lo=Id(q,"min"),hi=Id(q,"max");
    if (lo<1 || hi<lo) return false;
    auto quantity="×"+std::to_string(lo);
    if (hi!=lo) quantity+="–"+std::to_string(hi);
    if (rates && q.at("chance").is_number()) {
        auto chance=q.at("chance").get<double>();
        if (!(chance>=0 && chance<=1)) return false;
        quantity+=" · "+Number(chance*100)+"%";
    }
    Add(e,section,n,quantity,role,id);
    return true;
}
inline bool TierFact(Entry& e,const Json& t) {
    const auto& scene=t.at("scene");
    auto sceneId=Id(scene);
    e.tag=Name(t,"label");
    int tier=Id(t,"tier"),level=Id(t,"level");
    if (!sceneId || tier<=0 || tier!=Id(scene,"tier") || !level ||
        e.tag.empty() || Name(scene,"tierName")!=e.tag ||
        (TierNumber(e.tag) && TierNumber(e.tag)!=tier)) return false;
    e.key="rank-"+std::to_string(sceneId);
    Add(e,"@cost","@level","Lv"+std::to_string(level));
    for (const auto& r:scene.at("unlock")) {
        auto kind=Name(r,"kind");
        if (kind=="starSense") Add(e,"@cost","@sense","Lv"+Name(r,"level"));
        else if (kind=="story") Add(e,"@cost","@story",Name(r,"quest"));
        else if (kind=="quest" || kind=="weekly") Add(e,"@cost",Name(r),"",Prerequisite,Id(r));
    }
    for (const auto& q:scene.at("cost")) if (!Reward(e,q,"@chest")) return false;
    if (scene.value("firstClearFree",false)) Add(e,"@chest","@free");
    std::set<Text> drops;
    for (const auto& q:scene.at("drops")) {
        if (!Reward(e,q,"@loot",true)) return false;
        drops.insert(Name(q,"key"));
    }
    if (drops.empty()) return false;
    for (const auto& q:scene.at("preview"))
        if (!drops.contains(Name(q,"key")) && !Reward(e,q,"@clear")) return false;
    const auto& goals=scene.at("starConditions");
    const auto& rewards=scene.at("starRewards");
    if (goals.size()!=rewards.size() || goals.empty() || goals.size()>5) return false;
    Text star;
    for (std::size_t n=0;n<goals.size();++n) {
        star+="★";
        Add(e,star,S(goals.at(n)));
        for (const auto& q:rewards.at(n)) if (!Reward(e,q,star)) return false;
    }
    for (const auto& m:scene.at("enemies")) {
        int pet=Id(m,"kibo");
        if (!Id(m,"count") || Name(m).empty()) return false;
        Add(e,"@foes",Name(m),"×"+Name(m,"count"),pet?Enemy:Boss,pet?pet:Id(m));
    }
    return !scene.at("enemies").empty();
}

// Some independent editions use different translations. Match the full
// published enemy set and a common equipment pool, never the list position.
inline Text StageKey(const Chapter& c,const Entry& last) {
    std::set<int> foes,gear;
    for (const auto& d:last.details) {
        if (d.role==Enemy) foes.insert(d.id);
        if (d.role==Equipment) gear.insert(d.id);
    }
    Text found;
    for (const auto& r:c.rows) {
        if (r.details.empty() || r.details.front().section!="@tier" || r.tag!=last.tag) continue;
        if (r.title==last.title) return r.key;
        if (foes.size()<3 || gear.size()<5) continue;
        std::set<int> pets,common;
        for (const auto& d:r.details) {
            if (d.role==Enemy) pets.insert(d.id);
            if (d.role==Equipment && gear.contains(d.id)) common.insert(d.id);
        }
        if (foes==pets && common.size()>=5) {
            if (!found.empty()) return {};
            found=r.key;
        }
    }
    return found;
}
inline bool Dungeon(Chapter& c,const Part& wiki,bool jp,const Text& slug,View html) {
    auto mark=html.find("props=\"{&quot;tiers&quot;:");
    if (mark==html.npos || html.find("</html>")==html.npos) return false;
    auto body=Json::parse(Between(html.substr(mark),"props=\"","\""),nullptr,false);
    if (!body.is_object() || Unwrap(body.at("locale"))!=(jp?"ja":"en")) return false;
    auto tiers=Unwrap(body.at("tiers"));
    if (!tiers.is_array() || tiers.empty() || tiers.size()>20) return false;
    auto start=html.find("<h1");
    if (start==html.npos) return false;
    start=html.find('>',start);
    auto end=html.find("</h1>",start);
    if (end==html.npos) return false;
    auto title=Clean(html.substr(start+1,end-start-1));
    if (title.empty()) return false;
    std::vector<Entry> rows;
    int previous=0;
    for (const auto& t:tiers) {
        Entry e;
        e.title=title;e.slug=slug;
        if (Id(t,"tier")<=previous || !TierFact(e,t) || !Safe(e)) return false;
        previous=Id(t,"tier");
        rows.push_back(std::move(e));
    }
    auto key=wiki?StageKey(*wiki,rows.back()):Text{};
    for (auto& r:rows) {
        r.group=key;
        c.rows.push_back(std::move(r));
    }
    return true;
}
template<class Fetcher>
bool Challenges(Chapter& c,const Book& b,std::size_t i,View index,Fetcher& fetch,std::stop_token stop) {
    bool jp=i==TierJP;
    auto links=DungeonLinks(index,jp);
    if (links.empty()) return false;
    for (const auto& slug:links) {
        if (stop.stop_requested()) return false;
        auto url=Text(sources[i].url)+"/"+slug;
        auto html=fetch(url.c_str(),6000L,1500*1024);
        auto before=c.rows.size();
        if (!Dungeon(c,b.shelf[jp?StageJP:StageEN],jp,slug,html)) return false;
        const auto image=DungeonArt(index,jp,slug);
        for (std::size_t j=before;j<c.rows.size();++j) c.rows[j].icon=image;
        // Titles sometimes differ between the two wikis. Ennead's own
        // editions share stable article slugs and per-tier scene IDs.
        if (const auto& other=b.shelf[jp?TierEN:TierJP]) {
            for (std::size_t j=before;j<c.rows.size();++j) {
                auto& t=c.rows[j];
                if (!t.group.empty()) continue;
                for (const auto& v:other->rows)
                    if (v.key==t.key && v.slug==t.slug && v.tag==t.tag) {t.group=v.group;break;}
            }
        }
    }
    return true;
}
#include "atlas_farm_read.inc"

inline bool Parse(Chapter& c,std::size_t i,View html) {
    if (html.empty() || html.size()>5*1024*1024) return false;
    if (html.find("</html>")==html.npos && (i>StageEN || html.find("</footer>")==html.npos)) return false;
    if (i<=StageEN) return Stages(c,html);
    if (i==Routes) return RoutesPage(c,html);
    if (i==FoodCN) return HubKitchen(c,html);
    if (i==FoodBW) return WikiMeals(c,html);
    if (StudySource(i)) return Study(c,i,html);
    return Guide(c,i,html);
}
struct NoCheckpoint { void operator()() const {} };
template<class Fetcher,class Publish=NoCheckpoint>
void Refresh(Book& b,Fetcher& fetch,std::stop_token stop,std::int64_t now,Publish checkpoint={},bool pricesOnly=false) {
    for (std::size_t i=0;i<Count;++i) {
        if (stop.stop_requested()) break;
        auto& saved=b.shelf[i];
        const bool missing=GoodsSource(i) && (!saved || !saved->market);
        if (!missing && (pricesOnly || (saved && saved->checked<=now && now-saved->checked<20*3600))) continue;
        const auto& source=sources.at(i);
        auto html=fetch(source.url.data(),8000L,5*1024*1024);
        auto part=std::make_shared<Chapter>();
        part->checked=now;
        try {
            bool ok=TierSource(i)?Challenges(*part,b,i,html,fetch,stop):
                    EstateSource(i)?Estate(*part,i,html,fetch,stop):
                    StaffSource(i)?Staff(*part,i,html,fetch,stop):Parse(*part,i,html);
            if (ok && Complete(i,*part,saved)) {
                saved=std::move(part);
                if (!stop.stop_requested() && (TierSource(i) || EstateSource(i) || StaffSource(i) ||
                        i==FoodEN || i==StudyEN)) checkpoint();
                continue;
            }
        } catch (const std::exception&) {}
        if (!stop.stop_requested()) std::cerr<<"Guide: retaining "<<source.book<<" "<<source.locale<<".\n";
    }
}

} // namespace kibo::web::journey::read
