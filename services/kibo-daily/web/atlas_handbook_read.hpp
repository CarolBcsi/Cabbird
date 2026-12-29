#pragma once

#include "atlas_handbook.hpp"
#include "atlas_library.hpp"

#include <algorithm>
#include <charconv>
#include <set>

namespace kibo::web::handbook {
using library::Text;
using library::View;
using library::Json;
using library::detail::LabelAt;
using library::detail::Fact;
using library::detail::Plain;
using atlas::detail::Number;
using atlas::detail::String;

inline int Index(View s) {
    int n{};
    if (s.empty() || s.size()>9) return -1;
    const auto [p,ec]=std::from_chars(s.data(),s.data()+s.size(),n);
    return p==s.data()+s.size() && ec==std::errc{} && n>=0 ? n : -1;
}
template<class Each>
inline bool Values(View s,Each each) {
    while (!s.empty()) {
        auto end=s.find('|');
        auto id=Index(s.substr(0,end));
        if (id<0 || !each(id)) return false;
        if (end==View::npos) return true;
        s.remove_prefix(end+1);
    }
    return false;
}

inline bool Abilities(Volume& v,const Json& enemies,const Json& skills,const char* locale) {
    std::map<int,Text> names;
    const auto& words=skills.at("texts").at(locale);
    for (auto& row:skills.at("rows")) {
        auto name=LabelAt(words,row.at("name"));
        if (!name.empty()) names.emplace(Number(row.at("id")),std::move(name));
    }
    for (const auto& row:enemies.at("rows")) {
        auto it=v.enemies.find(Number(row.at("id")));
        if (it==v.enemies.end()) continue;
        auto& a=it->second;
        if (Number(row.at("hpBarWeakness"))==1) {
            a.threshold=Number(row.at("breakPoint"));
            auto raw=String(row.at("kinsAtkPoint"));
            if (!raw.empty()) a.counter=Index(raw);
        }
        int type=0;
        for (auto field:{"skillList","passiveSkillList","changeSkillList"}) {
            auto raw=String(row.at(field));
            while (!raw.empty()) {
                auto split=raw.find('|');
                auto item=raw.substr(0,split);
                // Some public lists have empty slots (e.g. 310392).
                // They are neither extra abilities nor a reason to lose the remaining entries.
                if (item.empty()) { raw.remove_prefix(1);continue; }
                int n=Index(item.substr(item.rfind('#')+1));
                if (n<1) return false;
                auto label=names.find(n);
                a.actions.push_back({n,type,label==names.end()?Text{}:label->second});
                if (split==View::npos) break;
                raw.remove_prefix(split+1);
            }
            ++type;
        }
    }
    return true;
}

inline bool Rewards(Volume& v,const Json& packs,const Json& drops,const Json& currencies,const char* locale) {
    // Enemy, species, encounter pack, drop table and item are independent
    // namespaces. Two packs of the same enemy can have different candidates.
    std::map<int,Text> coins;
    auto& words=currencies.at("texts").at(locale);
    for (const auto& row:currencies.at("rows"))
        coins.emplace(Number(row.at("id")),LabelAt(words,row.at("name")));
    std::map<int,std::vector<Drop>> pools;
    for (const auto& row:drops.at("rows")) {
        Drop d{Number(row.at("type")),Number(row.at("itemId")),Number(row.at("minValue")),
            Number(row.at("maxValue")),Number(row.at("dropGroupId")),Number(row.at("weight")),{}};
        if (d.family==10 && coins.contains(d.item)) d.name=coins.at(d.item);
        pools[Number(row.at("dropId"))].push_back(std::move(d));
    }
    auto attach=[&](int id) {
        auto it=pools.find(id);
        if (it==pools.end() || id<=0) return false;
        v.pools.try_emplace(id,it->second);
        for (auto& child:it->second) if (child.family==27) {
            auto sub=pools.find(child.item);
            if (sub==pools.end() || child.item==id) return false;
            v.pools.try_emplace(child.item,sub->second);
        }
        return true;
    };
    for (const auto& row:packs.at("rows")) {
        auto it=v.enemies.find(Number(row.at("enemyId")));
        if (it==v.enemies.end()) continue;
        auto raw=String(row.at("dropId")),steps=String(row.at("levelStepDrop"));
        if (raw.empty() && steps.empty()) continue;
        DropList part;
        if (!raw.empty() && !Values(raw,[&](int pool) {
            part.pools.push_back(pool);
            return attach(pool);
        })) return false;
        while (!steps.empty()) {
            auto split=steps.find('|');
            auto entry=steps.substr(0,split);
            if (!entry.starts_with("27#")) return false;
            entry.remove_prefix(3);
            auto hash=entry.find('#');
            if (hash==View::npos) return false;
            const auto id=Index(entry.substr(0,hash)),n=Index(entry.substr(hash+1));
            if (n<0 || !attach(id)) return false;
            part.steps.emplace_back(id,n);
            if (split==View::npos) break;
            steps.remove_prefix(split+1);
        }
        auto& options=it->second.variants;
        if (std::find(options.begin(),options.end(),part)==options.end()) options.push_back(std::move(part));
    }
    return true;
}

inline bool GoodPools(const Volume& v) {
    if (v.pools.size()<50 || v.pools.size()>3000) return false;
    for (const auto& [id,rows]:v.pools) {
        if (id<1 || id>999999999 || rows.empty() || rows.size()>1024) return false;
        for (const auto& d:rows) {
            if (d.group<0 || d.item<0 || d.weight<0 || d.low<0 || d.low>d.high ||
                !Plain(d.name,192) || (d.family && d.item==0)) return false;
            if (d.family==27 && (!v.pools.contains(d.item) || id==d.item)) return false;
            if (d.family!=0 && d.family!=3 && d.family!=10 && d.family!=27) return false;
        }
    }
    std::size_t count=0;
    for (const auto& [id,a]:v.enemies) {
        if (a.counter<0 || a.threshold<0 || a.actions.size()>256 || a.variants.size()>128) return false;
        if (!a.variants.empty()) ++count;
        for (const auto& action:a.actions) {
            if (action.id<1 || action.type<0 || action.type>2 || !Plain(action.name,192)) return false;
        }
        for (const auto& item:a.variants) {
            if (item.pools.size()>128 || item.steps.size()>256) return false;
            for (int pool:item.pools) if (!v.pools.contains(pool)) return false;
            for (auto [pool,n]:item.steps) if (!v.pools.contains(pool) || n<0 || n>999999) return false;
        }
    }
    return count>=200;
}

inline bool Valid(const Volume& v) {
    if (!GoodPools(v)) return false;
    auto key=[](int x) {return x>0 && x<=999999999;};
    auto name=[&](int id,View s) { return key(id) && !s.empty() && Plain(s,192); };
    if (v.lessons.size()<350 || v.lessons.size()>3000 || v.enemies.size()<360 || v.enemies.size()>4000 ||
        v.vehicles.size()<15 || v.vehicles.size()>512 || v.headings.size()<4 || v.headings.size()>40) return false;
    std::set<std::pair<int,int>> order;
    for (auto& [k,title]:v.headings) if (!name(k,title)) return false;
    for (auto& [id,a]:v.lessons) {
        if (!name(id,a.name) || a.steps[0].empty() || !Plain(a.topic,192) || (a.placeholder && a.demonstration)) return false;
        if (a.course) {
            if (!key(a.course) || !v.headings.contains(a.section) || a.position<=0 || a.position>500 ||
                a.topic.empty() || !order.emplace(a.course,a.position).second) return false;
        } else if (a.section || a.position || !a.topic.empty()) return false;
        for (auto& s:a.steps)
            if (!Plain(s,2048) || s.find("MainInput/")!=s.npos || s.find("UI/Submit")!=s.npos) return false;
    }
    for (auto& [id,a]:v.enemies) {
        if (!name(id,a.name) || !Plain(a.overview,1024) || a.elements.empty() || a.elements.size()>10 ||
            a.family<1 || a.family>9 || a.species<0 || a.species>999999999) return false;
        for (int e:a.elements) if (e<0 || e>9) return false;
    }
    for (auto& [id,a]:v.vehicles)
        if (!name(id,a.name) || !Plain(a.overview,1024) || !Plain(a.kind,192) || !Plain(a.travel,160) ||
            !Plain(a.features,768) || a.rank<1 || a.rank>10) return false;
    return true;
}

// Public instructions contain action identifiers, not key bindings. The
// latter can be different for every player and input device.
inline Text Instructions(const Json& labels,const Json& key,bool jp) {
    auto it=labels.find(String(key));
    if (it==labels.end() || !it->is_string()) return {};
    auto text=it->get<Text>();
    if (text.size()>4096) return {};
    struct Action {View id,zh,ja;};
    constexpr Action actions[]{
        {"MainAttack","普通攻击","通常攻撃"},{"MainJump","跳跃","ジャンプ"},
        {"MainSkill","技能键","スキル"},{"MainEvade","闪避","回避"},
        {"MainCountermeasures","反制","カウンター"},{"MainLockTarget","锁定目标","ロックオン"},
        {"MainScanning","集中精神","スキャン"},{"MainUltimateSkill","星决技","必殺技"},
        {"MainSwitchHero1","切换至第一位","キャラ切替 1"},{"MainSwitchHero2","切换至第二位","キャラ切替 2"},
        {"MainSwitchHero3","切换至第三位","キャラ切替 3"},{"MainMovement","移动","移動"},
        {"MainMouseScroll","鼠标滚轮","マウスホイール"},{"MainSwitchLockTarget","切换锁定","対象切替"},
        {"MainPetSkillRoulette","奇波技能轮盘","キボスキル選択"},
        {"MainPetSkillRouletteHold","奇波技能轮盘","キボスキル選択"},{"UI/Submit","确定","決定"}};
    for (bool hold:{false,true}) {
        const View start=hold?"<actionkeyhold>":"<actionkey>";
        const View end=hold?"</actionkeyhold>":"</actionkey>";
        for (auto p=text.find(start);p!=Text::npos;p=text.find(start,p)) {
            auto close=text.find(end,p+start.size());
            if (close==Text::npos) return {};
            View id=View(text).substr(p+start.size(),close-p-start.size());
            if (id.starts_with("MainInput/")) id.remove_prefix(10);
            auto found=std::find_if(std::begin(actions),std::end(actions),[&](auto& a){return a.id==id;});
            if (found==std::end(actions)) return {};
            auto mark=Text("【")+Text(jp?found->ja:found->zh)+"】";
            text.replace(p,close+end.size()-p,mark);
        }
    }
    return Fact(text);
}

inline bool Lessons(Volume& v,const Json& chapters,const Json& courses,const Json& pictures,const char* locale,bool jp) {
    const auto& names=chapters.at("texts").at(locale);
    for (const auto& row:chapters.at("rows"))
        if (!v.headings.emplace(Number(row.at("id")),LabelAt(names,row.at("name"))).second) return false;
    const auto& words=pictures.at("texts").at(locale);
    std::set<int> seen;
    for (const auto& row:pictures.at("rows")) {
        int id=Number(row.at("id"));
        if (id<1 || !seen.insert(id).second) return false;
        Lesson a;
        a.name=LabelAt(words,row.at("title"));
        if (a.name.empty() || Number(row.at("type"))==0) continue;
        auto label=String(row.at("desc"));
        if (label.empty() || label=="0" || !words.contains(label) || words.at(label)=="") continue;
        int n=0;
        for (auto column:{"desc","phoneDesc","gameDesc"}) {
            auto step=Instructions(words,row.at(column),jp);
            if (step.empty()) return false;
            if (!n || a.steps[0]!=step) a.steps[n]=std::move(step);
            ++n;
        }
        a.demonstration=!String(row.at("video")).empty();
        a.placeholder=!a.demonstration && String(row.at("icon")).ends_with("/tex_guide_test.png");
        if (!v.lessons.emplace(id,std::move(a)).second) return false;
    }
    const auto& titles=courses.at("texts").at(locale);
    for (const auto& row:courses.at("rows")) {
        int n=0;
        if (!Values(String(row.at("guidePicId")),[&](int id) {
            auto it=v.lessons.find(id);
            if (it==v.lessons.end() || it->second.course) return false;
            auto& a=it->second;
            a.course=Number(row.at("id"));
            a.section=Number(row.at("tutorialTypeId"));
            a.topic=LabelAt(titles,row.at("tutorialName"));
            a.position=++n;
            return true;
        })) return false;
    }
    return true;
}

inline bool Enemies(Volume& v,const Json& enemies,const char* locale) {
    const auto& words=enemies.at("texts").at(locale);
    for (const auto& row:enemies.at("rows")) {
        if (Number(row.at("isUsable"))!=1) continue;
        Opponent a;
        a.name=LabelAt(words,row.at("name"));
        a.overview=LabelAt(words,row.at("desc"));
        a.family=Number(row.at("enemyType"));
        a.species=Number(row.at("petId"));
        if (!Values(String(row.at("element")),[&](int i) {
            if (i>9) return false;
            if (std::find(a.elements.begin(),a.elements.end(),i)==a.elements.end()) a.elements.push_back(i);
            return true;
        })) return false;
        if (!v.enemies.emplace(Number(row.at("id")),std::move(a)).second) return false;
    }
    return true;
}
inline bool Vehicles(Volume& v,const Json& vehicles,const char* locale) {
    const auto& words=vehicles.at("texts").at(locale);
    for (const auto& row:vehicles.at("rows")) {
        Ride a{LabelAt(words,row.at("name")),LabelAt(words,row.at("desc")),LabelAt(words,row.at("shopdesc")),
            LabelAt(words,row.at("moveDesc")),LabelAt(words,row.at("vehicleshoptag")),Number(row.at("rarity"))};
        if (!v.vehicles.emplace(Number(row.at("id")),std::move(a)).second) return false;
    }
    return true;
}

template<class Load>
inline bool Update(Editions& editions,bool jp,Load& load) {
    try {
        auto table=[&](View name) {return atlas::detail::Table(load(name),name);};
        auto next=std::make_shared<Volume>();
        auto locale=jp?"ja-JP":"zh-CN";
        const auto enemies=table("enemy");
        if (!Lessons(*next,table("tutorial_type"),table("tutorial"),table("guide_pic"),locale,jp) ||
            !Enemies(*next,enemies,locale) || !Vehicles(*next,table("vehicle"),locale) ||
            !Abilities(*next,enemies,table("skill"),locale) ||
            !Rewards(*next,table("enemy_pack"),table("drop"),table("currency"),locale) ||
            !Valid(*next)) return false;
        editions[jp]=std::move(next);
        return true;
    } catch (const Json::exception&) {return false;}
}

inline Json Save(const Editions& books) {
    Json result=Json::array();
    for (const auto& b:books) {
        if (!b) {result.push_back(nullptr);continue;}
        Json lessons=Json::array(),foes=Json::array(),rides=Json::array();
        for (const auto& [id,a]:b->lessons)
            lessons.push_back({id,a.name,a.topic,a.steps,a.section,a.course,a.position,a.demonstration,a.placeholder});
        Json pools=Json::array();
        for (auto& [id,items]:b->pools) {
            Json rows=Json::array();
            for (auto& d:items) rows.push_back({d.family,d.item,d.low,d.high,d.group,d.weight,d.name});
            pools.push_back({id,std::move(rows)});
        }
        for (const auto& [id,a]:b->enemies) {
            Json actions=Json::array(),options=Json::array();
            for (auto& r:a.actions) actions.push_back({r.id,r.type,r.name});
            for (auto& p:a.variants) options.push_back({p.pools,p.steps});
            foes.push_back({id,a.name,a.overview,a.elements,a.family,a.species,a.threshold,a.counter,
                            std::move(actions),std::move(options)});
        }
        for (const auto& [id,a]:b->vehicles)
            rides.push_back({id,a.name,a.overview,a.kind,a.travel,a.features,a.rank});
        result.push_back(Json::array({b->headings,std::move(lessons),std::move(foes),std::move(rides),std::move(pools)}));
    }
    return result;
}
inline bool Read(Volume& v,const Json& doc) {
    if (!doc.is_array() || doc.size()!=5) return false;
    for (const auto& set:doc) if (!set.is_array() || set.size()>4000) return false;
    for (auto& r:doc[0]) {
        if (!r.is_array() || r.size()!=2 || !v.headings.emplace(Number(r[0]),r[1].get<Text>()).second) return false;
    }
    for (auto& r:doc[1]) {
        if (!r.is_array() || r.size()!=9 || !r[3].is_array() || r[3].size()!=3) return false;
        Lesson a{r[1].get<Text>(),r[2].get<Text>(),{},Number(r[4]),Number(r[5]),Number(r[6]),r[7].get<bool>(),r[8].get<bool>()};
        r[3].get_to(a.steps);
        if (!v.lessons.emplace(Number(r[0]),std::move(a)).second) return false;
    }
    for (auto& r:doc[4]) {
        if (!r.is_array() || r.size()!=2 || !r[1].is_array() || r[1].size()>1024) return false;
        auto [where,ok]=v.pools.try_emplace(Number(r[0]));
        if (!ok) return false;
        for (const auto& d:r[1]) {
            if (!d.is_array() || d.size()!=7) return false;
            where->second.push_back({Number(d[0]),Number(d[1]),Number(d[2]),Number(d[3]),Number(d[4]),Number(d[5]),d[6].get<Text>()});
        }
    }
    for (auto& r:doc[2]) {
        if (!r.is_array() || r.size()!=10 || !r[3].is_array() || r[3].size()>10 ||
            !r[8].is_array() || r[8].size()>256 || !r[9].is_array() || r[9].size()>128) return false;
        Opponent a{r[1].get<Text>(),r[2].get<Text>(),{},Number(r[4]),Number(r[5]),Number(r[6]),Number(r[7]),{},{}};
        for (const auto& item:r[8]) {
            if (!item.is_array() || item.size()!=3) return false;
            a.actions.push_back({Number(item[0]),Number(item[1]),item[2].get<Text>()});
        }
        for (const auto& item:r[9]) {
            if (!item.is_array() || item.size()!=2 || !item[0].is_array() || !item[1].is_array() ||
                item[0].size()>128 || item[1].size()>256) return false;
            auto& part=a.variants.emplace_back();
            for (auto& pool:item[0]) part.pools.push_back(Number(pool));
            for (auto& x:item[1]) {
                if (!x.is_array() || x.size()!=2) return false;
                part.steps.emplace_back(Number(x[0]),Number(x[1]));
            }
        }
        for (auto& n:r[3]) a.elements.push_back(Number(n,9));
        if (!v.enemies.emplace(Number(r[0]),std::move(a)).second) return false;
    }
    for (auto& r:doc[3]) {
        if (!r.is_array() || r.size()!=7) return false;
        Ride a{r[1].get<Text>(),r[2].get<Text>(),r[3].get<Text>(),r[4].get<Text>(),r[5].get<Text>(),Number(r[6])};
        if (!v.vehicles.emplace(Number(r[0]),std::move(a)).second) return false;
    }
    return Valid(v);
}
inline void Restore(Editions& books,const Json& input) {
    if (!input.is_array() || input.size()!=2) return;
    for (std::size_t i=0;i<2;++i) {
        if (input[i].is_null()) continue;
        auto next=std::make_shared<Volume>();
        try {
            if (Read(*next,input[i])) books[i]=std::move(next);
        } catch (const Json::exception&) {}
    }
}
} // namespace kibo::web::handbook
