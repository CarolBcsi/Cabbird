#pragma once

#include "atlas_life.hpp"
#include "atlas_library.hpp"
#include <charconv>

namespace kibo::web::life {
using Json=library::Json;
using library::detail::LabelAt;
using library::detail::Plain;
using atlas::detail::Number;
using atlas::detail::String;

inline bool Output(View s,int& type,int& id,int& amount) {
    type=ReadInt(Take(s,'#'));
    id=ReadInt(Take(s,'#'));
    amount=ReadInt(s);
    return type>0 && id>0 && amount>0 && amount<=10000000;
}
inline bool Costs(View text,std::map<int,int>& items,std::map<int,int>* coins=nullptr) {
    if (!text.empty() && text.back()=='|') return false;
    while (!text.empty()) {
        int kind{},id{},quantity{};
        if (!Output(Take(text,'|'),kind,id,quantity)) return false;
        if (kind==3) {
            if (!items.emplace(id,quantity).second) return false;
        } else if (kind!=10 || !coins || !coins->emplace(id,quantity).second) return false;
    }
    return true;
}
inline void Fact(Row& r,View label,Text value) {
    if (!value.empty() && value.size()<=540) r.facts.emplace_back(label,std::move(value));
}

struct Reader {
    Volume& v;
    View lang;
    std::map<int,Text> names;
    std::map<int,int> cards;
    std::map<int,Key> types;

    bool Common(const Json& doc) {
        auto& strings=doc.at("texts").at(lang);
        for (const auto& r:doc.at("rows")) {
            int id=Number(r.at("id"));
            auto name=LabelAt(strings,r.at("name"));
            if (id<1 || name.empty() || !names.emplace(id,name).second) return false;
            if (Number(r.at("type"))==410 && !cards.emplace(Number(r.at("subId")),id).second) return false;
        }
        return names.size()>800 && cards.size()>=9;
    }
    bool Base(Kind kind,const Json& doc) {
        auto& words=doc.at("texts").at(lang);
        for (const auto& r:doc.at("rows")) {
            int id=Number(r.at("id"));
            if (id<=0) return false;
            // The effect list also contains unpublished grades. A separate
            // named inventory entry must exist before exposing a dish.
            if (kind==Food && !names.contains(id)) continue;
            auto [it,ok]=v.records.try_emplace({kind,id});
            if (!ok) return false;
            auto& a=it->second;
            auto word=[&](View key){return LabelAt(words,r.at(key));};
            auto n=[&](View key){return Number(r.at(key));};
            if (kind==Food) {
                a.name=names.at(id);
                a.item=id;
            } else a.name=word(kind==Tech?"objName":"name");
            if (a.name.empty()) return false;
            if (r.contains("desc")) a.description=word("desc");
            if (r.contains("specialDesc")) a.summary=word("specialDesc");
            if (a.summary==a.description || a.summary==a.name) a.summary.clear();
            if (kind==Quest || kind==Saddle || kind==Tool) {
                if (n("rarity")>0) Fact(a,"rarity",std::to_string(n("rarity")));
                if (kind==Quest && n("maxNum")>0) Fact(a,"max",std::to_string(n("maxNum")));
            }
            if (kind==Tool) {
                Fact(a,"toolPower",std::to_string(n("damage")));
                Fact(a,"toolEndurance",std::to_string(n("endurance")));
                Fact(a,"toolCost",std::to_string(n("enduranceCost")));
                a.summary=word("wayDesc");
            }
            if (kind==Food && n("satietyScore")>0) Fact(a,"satiety",std::to_string(n("satietyScore")));
            if (kind==Building) {
                a.level=n("level");
                if (n("slotNumber")>0) Fact(a,"slots",std::to_string(n("slotNumber")));
            }
            if (kind==Tech) {
                int type=n("type");
                if (type<1 || !types.emplace(type,it->first).second) return false;
                a.description=word("effectDescription");
                if (a.description.find("测试配置")!=Text::npos || a.description.find("テスト")!=Text::npos)
                    a.description.clear();
                a.level=n("level");
                a.points=n("point");
            }
            if (kind==Collect && n("itemType")==3 && names.contains(n("itemId"))) a.item=n("itemId");
            if (kind==Set) {
                auto list=String(r.at("skill"));
                while (!list.empty()) {
                    auto pair=Take(list,'|');
                    int count=ReadInt(Take(pair,'#'));
                    if (count>0 && ReadInt(pair)>0) Fact(a,"setSize",std::to_string(count));
                }
            }
        }
        return true;
    }
    bool Prerequisites(const Json& doc) {
        std::set<int> seen;
        for (const auto& r:doc.at("rows")) {
            int type=Number(r.at("id"));
            if (!types.contains(type) || !seen.insert(type).second) return false;
            auto& entry=v.records.at(types.at(type));
            View s=String(r.at("pretechnologyTypeId"));
            while (!s.empty()) {
                int before=ReadInt(Take(s,'|'));
                auto pos=types.find(before);
                if (pos==types.end() || type==before) return false;
                entry.links.push_back(pos->second);
            }
        }
        return seen.size()==types.size();
    }
    bool Seeds(const Json& doc,const Json& drops) {
        std::map<int,int> yields;
        for (auto& d:drops.at("rows")) {
            if (Number(d.at("itemType"))!=3) continue;
            int item=ReadInt(String(d.at("itemId")));
            if (names.contains(item)) yields.emplace(Number(d.at("id"),2000000000),item);
        }
        const auto& text=doc.at("texts").at(lang);
        std::set<std::pair<int,int>> steps;
        for (const auto& r:doc.at("rows")) {
            int id=Number(r.at("cropID")),stars=Number(r.at("cropStar"));
            if (id<=0 || stars<0 || !steps.emplace(id,stars).second) return false;
            auto& a=v.records[{Crop,id}];
            auto name=LabelAt(text,r.at("cropName"));
            if (a.name.empty()) a.name=name;
            if (a.name!=name || name.empty()) return false;
            View s=String(r.at("growParam"));
            int total=0;
            while (!s.empty()) {
                auto stage=Take(s,'|');
                if (ReadInt(Take(stage,'#'))<1) return false;
                int seconds=ReadInt(stage);
                if (seconds<0 || seconds>31536000-total) return false;
                total+=seconds;
            }
            View list=String(r.at("homeDropId"));
            while (!list.empty()) {
                auto found=yields.find(ReadInt(Take(list,'|')));
                if (found!=yields.end()) Fact(a,"cropItem",std::to_string(stars)+"|"+std::to_string(found->second));
            }
            auto amount=LabelAt(text,r.at("numShow"));
            Fact(a,"seed",std::to_string(stars)+"|"+std::to_string(total)+"|"+amount);
        }
        return true;
    }
    bool CatchCards(const Json& doc) {
        for (const auto& r:doc.at("rows")) {
            int type=Number(r.at("type"));
            auto card=cards.find(type);
            if (card==cards.end()) return false;
            auto [it,ok]=v.records.try_emplace({Card,type});
            if (!ok) return false;
            auto& row=it->second;
            row.item=card->second;
            row.name=names.at(row.item);
            if (r.at("isFixed").get<bool>()) Fact(row,"fixed","1");
            else if (int factor=Number(r.at("catchModulus"));factor>0 && factor<9999)
                Fact(row,"capture",std::to_string(factor));
            else return false;
        }
        return true;
    }
    bool Gathering(const Json& doc) {
        for (const auto& r:doc.at("rows")) {
            int id=Number(r.at("id"),2000000000);
            if (id<1) continue;
            int family{},item{},qty{};
            if (!Output(String(r.at("dropShow")),family,item,qty)) continue;
            Row row;
            if (family==3 && names.contains(item)) {row.name=names.at(item);row.item=item;}
            else if (family==10 && v.Find({Coin,item})) {
                row.name=v.Find({Coin,item})->name;
                row.links.emplace_back(Coin,item);
            } else continue;
            int level=Number(r.at("dropUnlockLevelShow"));
            if (level>0) row.level=level;
            Fact(row,"yield",std::to_string(qty));
            if (!v.records.emplace(Key{Gather,id},std::move(row)).second) return false;
        }
        return true;
    }
    bool Gear(const Json& doc) {
        for (const auto& r:doc.at("rows")) {
            int id=Number(r.at("id")),set=Number(r.at("setId"));
            if (id>0 && set>0 && v.Find({Set,set})) v.gearSet.emplace(id,set);
        }
        return true;
    }
    bool Souls(const Json& pets,const Json& doc) {
        for (const auto& r:doc.at("rows")) {
            int id=Number(r.at("templateId"));
            if (id<1) return false;
            auto& a=v.records[{Star,id}];
            a.name=(lang=="ja-JP"?"星魂 ":"星魂方案 ")+std::to_string(id);
            StarCost cost;
            cost.branch=Number(r.at("group"));
            cost.node=Number(r.at("node"));
            cost.level=Number(r.at("unlocklevel"));
            cost.sameKind=Number(r.at("kiboItemNum"));
            if (!Costs(String(r.at("item")),cost.inputs,&cost.coins)) return false;
            v.stars[id].push_back(std::move(cost));
        }
        for (const auto& r:pets.at("rows")) {
            auto id=Number(r.at("id")),plan=Number(r.at("starsoulId"));
            if (plan<=0) continue;
            if (id<=0 || !v.stars.contains(plan) || !v.planForPet.emplace(id,plan).second) return false;
        }
        return true;
    }
    std::map<int,Key> stations;
    bool Facilities(const Json& work,const Json& farms,const Json& plans) {
        for (const auto& r:work.at("rows")) {
            Key k{Building,Number(r.at("id"))};
            const auto group=Number(r.at("groupId"));
            if (!group) continue; // Unassigned, not a production station.
            if (!v.Find(k) || !stations.emplace(group,k).second) return false;
            int count=Number(r.at("productionQueueNum"));
            if (count>0) Fact(v.records.at(k),"queue",std::to_string(count));
        }
        std::map<int,Key> sites;
        for (const auto& r:farms.at("rows")) {
            Key k{Building,Number(r.at("id"))};
            if (!v.Find(k) || !sites.emplace(Number(r.at("groupId")),k).second) return false;
        }
        for (const auto& r:plans.at("rows")) {
            auto location=sites.find(Number(r.at("groupId")));
            if (location==sites.end()) continue;
            View list=String(r.at("products"));
            while (!list.empty()) {
                int id=ReadInt(Take(list,'|'));
                auto article=v.records.find({Gather,id});
                if (article==v.records.end()) continue;
                auto& links=article->second.links;
                if (std::find(links.begin(),links.end(),location->second)==links.end()) links.push_back(location->second);
            }
        }
        return stations.size()>=14 && sites.size()>=6;
    }
    void Workplaces(Key k,const Json& production) {
        auto& links=v.records.at(k).links;
        auto add=[&](Key ref) {
            if (k!=ref && std::find(links.begin(),links.end(),ref)==links.end()) links.push_back(ref);
        };
        View list=String(production.at("group"));
        while (!list.empty()) {
            int id=ReadInt(Take(list,'|'));
            if (auto it=stations.find(id);it!=stations.end()) add(it->second);
        }
        View cond=String(production.at("unlockCondition"));
        if (Take(cond,'#')=="11012") {
            auto tech=types.find(ReadInt(Take(cond,'#')));
            if (tech!=types.end() && cond=="1") add(tech->second);
        }
    }
    // The food group and the multi-quality recipe IDs are not interchangeable.
    // Match unique localised names. Retain independently published recipes
    // under a separate key when a corresponding food group is absent.
    bool Cooking(const Json& variations,const Json& products,const Json& materials) {
        std::map<Text,Key,std::less<>> kitchen;
        for (auto& [key,row]:v.records) if (key.first==Meal && !kitchen.emplace(row.name,key).second) return false;
        std::map<int,std::map<int,int>> groups;
        for (auto& r:materials.at("rows")) {
            int group=Number(r.at("id"));
            if (group<=0 || groups.contains(group)) return false;
            View items=String(r.at("includeItems"));
            while (!items.empty()) {
                auto pair=Take(items,'|');
                int id=ReadInt(Take(pair,'#')),rank=ReadInt(pair);
                if (id<=0 || rank<0 || !groups[group].emplace(rank,id).second) return false;
            }
        }
        auto& labels=variations.at("texts").at(lang);
        std::map<int,const Json*> rows;
        for (const auto& r:products.at("rows")) if (!rows.emplace(Number(r.at("id")),&r).second) return false;
        std::size_t count=0;
        for (const auto& r:variations.at("rows")) {
            auto name=LabelAt(labels,r.at("name"));
            if (name.empty()) return false;
            auto pos=kitchen.find(name);
            Key key{Meal,mealOffset+Number(r.at("id"),999999)};
            if (pos==kitchen.end()) {
                if (v.Find(key)) return false;
                v.records[key].name=name;
            } else key=pos->second;
            auto& entry=v.records.at(key);
            if (v.formulas.contains(key)) return false;
            auto& f=v.formulas[key];
            View steps=String(r.at("productId"));
            const Json* base=nullptr;
            while (!steps.empty()) {
                auto step=Take(steps,'|');
                Take(step,'#');
                auto it=rows.find(ReadInt(step));
                if (it==rows.end()) return false;
                const auto& product=*it->second;
                int type{},id{},amount{};
                if (!Output(String(product.at("rewardId")),type,id,amount) || type!=3 || !names.contains(id)) return false;
                if (base) {
                    if (amount!=f.output || base->at("group")!=product.at("group") ||
                        base->at("unlockCondition")!=product.at("unlockCondition")) return false;
                } else {
                    base=&product;
                    f.output=amount;
                }
                if (v.Find({Food,id})) entry.links.emplace_back(Food,id);
                Fact(entry,"product",std::to_string(id));
            }
            if (!base) return false;
            Workplaces(key,*base);
            for (auto field:{"calculateNeedMaterial","uncalculateNeedMaterial"}) {
                View list=String(r.at(field));
                while (!list.empty()) {
                    auto pair=Take(list,'|');
                    auto group=groups.find(ReadInt(Take(pair,'#')));
                    int quantity=ReadInt(pair);
                    if (group==groups.end() || group->second.empty() || quantity<=0) return false;
                    auto& items=group->second;
                    if (items.size()==1) {
                        int id=items.begin()->second;
                        if (!names.contains(id) || !f.inputs.emplace(id,quantity).second) return false;
                    } else {
                        auto& choices=f.choices.emplace_back();
                        for (auto [rank,id]:items) {
                            if (!names.contains(id)) return false;
                            choices.push_back({3,id,quantity});
                        }
                    }
                }
            }
            ++count;
        }
        return count>=45;
    }
    bool Recipes(const Json& products,const Json& forge,const Json& matrix) {
        std::map<int,std::vector<Option>> groups;
        for (const auto& r:matrix.at("rows")) {
            int group=Number(r.at("materialGroupId"));
            Option opt{};
            if (group<=0 || !Output(String(r.at("material")),opt[0],opt[1],opt[2])) return false;
            groups[group].push_back(opt);
        }
        // Some editions contain a second manufacturing key for exactly
        // the same saddle. Compare costs, unlock and output before merging.
        std::map<Key,const Json*> origins;
        auto fill=[&](Key key,const Json& r,int amount,bool gear) {
            auto [first,added]=origins.emplace(key,&r);
            if (!added) {
                if (gear) return false;
                for (auto field:{"rewardId","time","material","materialSelect","unlockCondition","group","numberLimit","maxLimit"})
                    if (r.at(field)!=first->second->at(field)) return false;
                return true;
            }
            auto [it,ok]=v.formulas.try_emplace(key);
            if (!ok) return false;
            auto& formula=it->second;
            formula.output=amount;
            formula.time=Number(r.at("time"),525600);
            // Forge time is documented in minutes. Keep it separate from
            // the normal production schedule.
            if (!Costs(String(r.at("material")),formula.inputs,&formula.coins)) return false;
            if (gear && !Costs(String(r.at("locateCost")),formula.locate)) return false;
            View list=String(r.at("materialSelect"));
            while (!list.empty()) {
                auto group=groups.find(ReadInt(Take(list,'|')));
                if (group==groups.end()) return false;
                formula.choices.push_back(group->second);
            }
            if (!gear) Workplaces(key,r);
            return true;
        };
        for (const auto& r:products.at("rows")) {
            if (String(r.at("material")).empty() && String(r.at("materialSelect")).empty()) continue;
            int type{},id{},amount{};
            if (!Output(String(r.at("rewardId")),type,id,amount)) return false;
            auto kind=type==3 ? Make:type==13 ? Building:type==25 ? Saddle:type==10 ? Coin:Count;
            if (kind==Count) continue;
            if (kind==Make && names.contains(id)) {
                auto& a=v.records[{Make,id}];
                a.item=id;a.name=names.at(id);
            }
            if (!v.Find({kind,id}) || !fill({kind,id},r,amount,false)) return false;
        }
        const auto& labels=forge.at("texts").at(lang);
        for (const auto& r:forge.at("rows")) {
            int id=Number(r.at("id"));
            auto& a=v.records[{Forge,id}];
            a.name=LabelAt(labels,r.at("name"));
            a.level=Number(r.at("difficulty"));
            if (id<=0 || a.name.empty() || !fill({Forge,id},r,1,true)) return false;
        }
        return true;
    }
};
inline bool Valid(const Volume& v,Key key) {
    return key.first>=Tech && key.first<Count && key.second>0 && v.records.contains(key);
}
inline bool Index(Volume& v) {
    if (v.version<1 || v.downloaded<1 || v.records.size()>24000 || v.formulas.size()<160 ||
        v.formulas.size()>8000 || v.planForPet.size()<180 || v.gearSet.size()<70) return false;
    v.next.clear();v.uses.clear();v.mentions.clear();v.dishes.clear();v.totals.fill(0);
    std::set<Key> goals;
    for (auto& [key,row]:v.records) {
        if (!Valid(v,key) || row.name.empty() || !Plain(row.name,256) || !Plain(row.description,720) ||
            !Plain(row.summary,720) || row.item<0 || row.facts.size()>64 || row.links.size()>64 ||
            row.level<0 || row.level>10000 || row.points<0 || row.points>1000000) return false;
        ++v.totals[key.first];
        if (key.first==Tech) goals.insert(key);
        if (row.item) v.mentions[row.item].insert(key);
        for (auto& [tag,text]:row.facts) {
            if (tag.empty() || !Plain(tag,24) || text.empty() || !Plain(text,540)) return false;
            if (tag=="product" || tag=="cropItem") {
                View token=text;
                if (tag=="cropItem" && (key.first!=Crop || ReadInt(Take(token,'|'))<0)) return false;
                int item=ReadInt(token);
                if (item<=0 || item>=coinBase) return false;
                v.mentions[item].insert(key);
                if (tag=="product" && (key.first!=Meal || !v.dishes.emplace(item,key).second)) return false;
            }
        }
        for (auto linked:row.links) {
            if (!Valid(v,linked) || linked==key) return false;
            v.next[linked].push_back(key);
        }
    }
    Path path;
    if (!Research(v,goals,{},path)) return false;
    constexpr std::array<int,Count> minimum{90,60,12,320,45,235,60,9,5,40,40,260,8,5,40,18};
    for (int i=0;i<Count;++i) if (v.totals[i]<minimum[i]) return false;
    auto costs=[&](Key key,const auto& entries,bool coin=false) {
        if (entries.size()>48) return false;
        for (const auto& [id,count]:entries) {
            if (id<1 || id>=coinBase || count<1 || count>10000000) return false;
            if (coin) {
                if (!v.Find({Coin,id})) return false;
            } else v.uses[id].insert(key);
        }
        return true;
    };
    for (auto& [key,f]:v.formulas) {
        if (!Valid(v,key) || f.time<0 || f.time>525600 || f.output<=0 || f.output>1000000 ||
            (f.inputs.empty() && f.coins.empty() && f.choices.empty()) ||
            !costs(key,f.inputs) || !costs(key,f.coins,true) || !costs(key,f.locate) || f.choices.size()>8) return false;
        for (const auto& group:f.choices) {
            if (group.empty() || group.size()>64) return false;
            for (auto [type,id,amount]:group) {
                if ((type!=3 && type!=10) || id<1 || id>=coinBase || amount<1 || amount>10000000) return false;
                if (type==3) v.uses[id].insert(key);
                if (type==10 && !v.Find({Coin,id})) return false;
            }
        }
    }
    if (v.dishes.size()<180 || v.stars.size()!=std::size_t(v.totals[Star])) return false;
    for (auto& [id,cost]:v.stars) {
        Key k{Star,id};
        if (!Valid(v,k) || cost.empty() || cost.size()>240) return false;
        std::set<std::pair<int,int>> seen;
        for (auto& c:cost) {
            if (c.branch<1 || c.node<1 || c.branch>100 || c.node>100 || c.sameKind<0 || c.sameKind>999 ||
                c.level<0 || c.level>500 || !seen.emplace(c.branch,c.node).second ||
                !costs(k,c.inputs) || !costs(k,c.coins,true)) return false;
        }
        std::sort(cost.begin(),cost.end(),[](auto& x,auto& y){
            return x.branch==y.branch ? x.node<y.node : x.branch<y.branch;
        });
    }
    for (auto [pet,id]:v.planForPet) if (pet<1 || !v.Find({Star,id})) return false;
    for (auto [gear,id]:v.gearSet) if (gear<1 || !v.Find({Set,id})) return false;
    return true;
}

template<class Fetch>
inline bool Update(Editions& books,bool jp,int version,std::int64_t now,Fetch& fetch) {
    try {
        auto read=[&](View key){return atlas::detail::Table(fetch(key),key);};
        auto next=std::make_shared<Volume>();
        next->version=version;
        next->downloaded=now;
        Reader reader{*next,jp ? "ja-JP":"zh-CN",{},{},{},{}};
        if (!reader.Common(read("common_item"))) return false;
        constexpr std::pair<Kind,View> types[]{
            {Coin,"currency"},{Quest,"task_item"},{Building,"home_building"},{Tech,"home_technology"},
            {Meal,"food_group"},{Food,"food"},{Tool,"collection_tool"},{Collect,"world_collecting"},
            {Set,"accessory_set"},{Saddle,"mount_saddle"}};
        for (auto [kind,table]:types) if (!reader.Base(kind,read(table))) return false;
        if (!reader.Seeds(read("home_seeds"),read("home_drop")) || !reader.Prerequisites(read("home_technology_tree")) ||
            !reader.CatchCards(read("pet_catchitem")) || !reader.Gathering(read("products_collection")) ||
            !reader.Souls(read("pet"),read("pet_starsoul")) || !reader.Gear(read("accessory"))) return false;
        const auto products=read("products");
        if (!reader.Facilities(read("home_building_production"),read("home_building_homecollection"),
                               read("home_building_collectionplan")) ||
            !reader.Cooking(read("products_multi_quality"),products,read("food_material_group")) ||
            !reader.Recipes(products,read("accessory_product"),read("products_material_group")) || !Index(*next)) return false;
        if (const auto& old=books[jp]) {
            for (int i=0;i<Count;++i) if (next->totals[i]*4<old->totals[i]*3) return false;
            if (next->formulas.size()*4<old->formulas.size()*3) return false;
        }
        books[jp]=std::move(next);
        return true;
    } catch (const Json::exception&) {return false;}
}
inline Json Save(const Editions& books) {
    auto result=Json::array();
    for (auto& book:books) {
        if (!book) {result.emplace_back(nullptr);continue;}
        auto rows=Json::array(),crafts=Json::array(),stars=Json::array();
        for (auto& [key,row]:book->records)
            rows.push_back(Json::array({key,row.name,row.description,row.summary,row.item,row.level,row.points,row.facts,row.links}));
        for (auto& [key,f]:book->formulas)
            crafts.push_back(Json::array({key,f.output,f.time,f.inputs,f.coins,f.locate,f.choices}));
        for (auto& [plan,steps]:book->stars)
            for (auto& c:steps)
                stars.push_back(Json::array({plan,c.branch,c.node,c.level,c.sameKind,c.inputs,c.coins}));
        result.push_back(Json::array({1,book->version,book->downloaded,std::move(rows),std::move(crafts),
                                     std::move(stars),book->planForPet,book->gearSet}));
    }
    return result;
}
inline Key ReadKey(const Json& key) {
    if (!key.is_array() || key.size()!=2) return {Count,0};
    int kind=Number(key.at(0),Count-1),id=Number(key.at(1),2000000000);
    if (kind<0 || id<1) return {Count,0};
    return {Kind(kind),id};
}
inline bool RestoreOne(std::shared_ptr<const Volume>& current,const Json& doc) {
    if (!doc.is_array() || doc.size()!=8 || doc.at(0)!=1) return false;
    auto next=std::make_shared<Volume>();
    next->version=Number(doc.at(1));
    if (!doc.at(2).is_number_integer()) return false;
    next->downloaded=doc.at(2).get<std::int64_t>();
    auto& rows=doc.at(3);
    auto& crafts=doc.at(4);
    auto& stars=doc.at(5);
    if (!rows.is_array() || rows.size()>24000 || !crafts.is_array() || crafts.size()>8000 ||
        !stars.is_array() || stars.size()>12000) return false;
    for (auto& entry:rows) {
        if (!entry.is_array() || entry.size()!=9 || !entry.at(8).is_array()) return false;
        auto key=ReadKey(entry.at(0));
        if (key.first==Count) return false;
        auto [it,ok]=next->records.try_emplace(key);
        if (!ok) return false;
        auto& r=it->second;
        entry.at(1).get_to(r.name);entry.at(2).get_to(r.description);entry.at(3).get_to(r.summary);
        r.item=Number(entry.at(4));r.level=Number(entry.at(5));r.points=Number(entry.at(6));
        entry.at(7).get_to(r.facts);
        for (auto& link:entry.at(8)) r.links.push_back(ReadKey(link));
    }
    for (auto& entry:crafts) {
        if (!entry.is_array() || entry.size()!=7) return false;
        auto [it,ok]=next->formulas.try_emplace(ReadKey(entry.at(0)));
        if (!ok) return false;
        auto& f=it->second;
        f.output=Number(entry.at(1));f.time=Number(entry.at(2));
        entry.at(3).get_to(f.inputs);entry.at(4).get_to(f.coins);
        entry.at(5).get_to(f.locate);entry.at(6).get_to(f.choices);
    }
    for (auto& row:stars) {
        if (!row.is_array() || row.size()!=7) return false;
        StarCost c;
        c.branch=Number(row.at(1));c.node=Number(row.at(2));c.level=Number(row.at(3));c.sameKind=Number(row.at(4));
        row.at(5).get_to(c.inputs);row.at(6).get_to(c.coins);
        next->stars[Number(row.at(0))].push_back(std::move(c));
    }
    doc.at(6).get_to(next->planForPet);doc.at(7).get_to(next->gearSet);
    if (!Index(*next)) return false;
    current=std::move(next);
    return true;
}
inline void Restore(Editions& books,const Json& cache) {
    if (!cache.is_array() || cache.size()!=books.size()) return;
    for (std::size_t i=0;i<books.size();++i) {
        try {RestoreOne(books[i],cache.at(i));}
        catch (const Json::exception&) {continue;}
    }
}
} // namespace kibo::web::life
