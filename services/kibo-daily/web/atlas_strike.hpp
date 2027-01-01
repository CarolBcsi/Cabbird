#pragma once
#include "atlas_encounter.hpp"
#include <optional>

namespace kibo::web::encounter {
struct Target {
    int id{},stage{},level{};
    const Json* foe{};
    const Json* room{};
    std::vector<int> elements;
    double armor{},hp{},stance{},broken{},breakSeconds{};
    int fallback{};
};
inline double Curve(const Json& curves,int key,int level,double fallback=0) {
    const auto& arr=Index(curves,key);
    return level>0 && arr.is_array() && std::size_t(level)<=arr.size() && arr[level-1].is_number()?
        arr[level-1].get<double>():fallback;
}
inline const Json* Seat(const Json& room,int id) {
    for (auto& seat:Group(room,"lineup")) if (Int(seat,"id")==id) return &seat;
    return nullptr;
}
inline Target Opponent(const Book& book,int stage,int id,int level) {
    Target t;
    if (!book.base || !book.clock) return t;
    auto& data=book.base->doc;
    if (stage) {
        auto* row=book.Find("dungeons",stage);
        if (!row) return {};
        t.stage=stage;t.room=row;
        if (!Seat(*row,id)) {
            t.fallback=id;id=Int(row->at("lineup").at(0),"id");
        }
        level=Int(*row,"level");
    }
    auto* foe=book.Find("enemies",id);
    if (!foe || level<1 || level>110) return {};
    t.id=id;t.foe=foe;t.level=level;
    auto& base=foe->at("base");
    auto& curve=Index(data.at("enemyCurves"),Int(*foe,"tpl"));
    for (auto& q:foe->at("elements")) t.elements.push_back(q.get<int>());
    auto stat=[&](int key) {
        int scale=t.room?At(Group(*t.room,"scale"),key,10000):10000;
        return Curve(curve,key,t.level)*At(base,key)/10000.*scale/10000.;
    };
    t.armor=stat(3);t.hp=stat(5);t.stance=stat(201);
    t.broken=std::max(0.,1+At(base,221)/10000.);
    const auto& times=Index(book.clock->doc.at("breaks"),id);
    if (times.is_array() && !times.empty()) t.breakSeconds=times[0].get<double>()/1000.;
    return t;
}
struct Setting {
    int actor{101003},level{100},stars{12},bond{10},skill{12},constellation{};
    int raid{400106},enemy{400106},foeLevel{90},open{},broken{};
    int team1{},team2{},spirit{},spiritLevel{100},resonance{1},meal{};
    std::array<int,5> gear{},gearLevel{},gearStar{};
    int power{},defense{},health{},crit{-1},critical{-1},overload{-1},poise{-1};
    int penetration{},bonus{},reduction{},boost{},resist{},efficiency{};
    int stageBuff{},forcedElement{-1},compare{1},sigils{},echo{},allyBond{};
    int energy{100},engaged{1};
    std::map<int,int> enabled;
};
struct Buff {
    int key{},amount{},calc{1};
    bool enemy{};
    std::vector<int> tags;
};
struct Trigger {
    int id{},max{},count{};
    Text name;
    std::vector<Buff> values;
    int seconds{};
    bool active{};
};
struct Build {
    int level{},baseStars{},bond{},skill{},hero{},element{};
    const Json* actor{};
    std::map<int,double> base,flat,scale,foe;
    std::vector<Trigger> options;
    std::vector<Buff> conditional;
    std::vector<int> skipped;
    std::set<int> party;
    bool open{};
    double Stat(int key) const {
        auto found=[key](auto& row) {auto i=row.find(key);return i==row.end()?0.:i->second;};
        return found(base)*(1.+found(scale)/10000.)+found(flat);
    }
    double Bonus(int key) const {
        return foe.contains(key)?foe.at(key):0.;
    }
    void Apply(int id,double n,int method=1,bool target=false) {
        if (target) {foe[id]+=n;return;}
        if (id>=2000 && id<3000) flat[id-2000]+=n;
        else if (id>=1000 && id<2000) scale[id-1000]+=n;
        else if (method==2) scale[id]+=n;
        else flat[id]+=n;
    }
    void Stats(const Json& entries) {
        if (entries.is_object()) for (auto& [key,n]:entries.items())
            if (n.is_number()) Apply(AsId(key),n.get<double>());
    }
    void Replace(int key,int n) {
        if (n<0) return;
        flat[key]=n;
        scale[key]=base[key]=0;
    }
};
inline int Tier(const Json& value,int step,int fallback=0) {
    auto& node=value.is_array() && step>=0 && std::size_t(step)<value.size()?value[step]:value;
    return node.is_number_integer() && node>=-10000000 && node<=10000000?node.get<int>():fallback;
}
inline std::optional<Buff> Value(const Json& b,int step=0) {
    int key=Int(b,"attr"),calc=Int(b,"calc");
    int amount=Tier(Group(b,"v"),step);
    if (!key || !amount || (calc!=1 && calc!=2)) return std::nullopt;
    Buff v{key,amount,calc,Group(b,"foe")==true,{}};
    for (auto& t:Group(b,"tags")) if (t.is_number_integer()) v.tags.push_back(t.get<int>());
    return v;
}
inline void Conditions(Build& b,const Setting& input,const Json& fx,int slot,View title,int tier=0,bool ally=false) {
    if (!fx.is_array()) return;
    int order=0;
    for (auto& entry:fx) {
        ++order;
        if (order>=100 || (ally && Label(entry,"who")!="team") ||
            Int(entry,"node")>(ally?0:input.constellation)) continue;
        Trigger effect;
        effect.id=slot*100+order;
        effect.name=Text(title);
        if (!Label(entry,"buff").empty()) effect.name+=" · "+Text(Label(entry,"buff"));
        effect.max=std::clamp(Int(entry,"stacks",1),1,99);
        effect.active=Group(entry,"always")==true;
        effect.seconds=Int(entry,"secs");
        effect.count=effect.active?1:0;
        if (input.enabled.contains(effect.id)) effect.count=std::clamp(input.enabled.at(effect.id),0,effect.max);
        for (auto& row:Group(entry,"buffs")) if (auto buff=Value(row,tier)) {
            effect.values.push_back(*buff);
            if (!effect.count) continue;
            if (buff->tags.empty()) b.Apply(buff->key,double(buff->amount)*effect.count,buff->calc,buff->enemy);
            else {
                buff->amount=int(std::int64_t(buff->amount)*effect.count);
                b.conditional.push_back(*buff);
            }
        }
        if (!effect.values.empty()) b.options.push_back(std::move(effect));
    }
}
inline void Equipment(Build& b,const Book& refs,const Setting& input,bool bare) {
    const auto& d=refs.base->doc;
    if (bare) return;
    std::map<int,int> sets;
    for (int i=0;i<5;++i) {
        int id=input.gear[i];
        if (!id) continue;
        auto* item=refs.Find("gear",id);
        if (!item || Int(*item,"slot")!=i+1 || (Int(*item,"cls") &&
            Index(d.at("classes"),Int(*item,"cls"))!=Text(Label(*b.actor,"role")))) {
            b.skipped.push_back(id);continue;
        }
        if (int set=Int(*item,"set")) ++sets[set];
        for (auto key:{"main","elem"}) for (auto& stat:item->at(key)) {
            auto& values=stat.at("v");
            int top=int(values.size())-1;
            int at=input.gearLevel[i]>0?std::min(input.gearLevel[i]-1,top):top;
            b.Apply(Int(stat,"attr"),Tier(values,at));
        }
        for (auto& aff:item->at("affixes")) {
            const Json* use=nullptr;
            auto rarity=input.gearStar[i];
            for (auto& entry:aff.at("steps")) if (Int(entry,"star")<=rarity &&
                (!use || Int(*use,"star")<Int(entry,"star"))) use=&entry;
            if (!use) continue;
            b.Stats(use->at("stats"));
            Conditions(b,input,Index(Group(d,"affixFx"),Int(*use,"entry")),20+i*12+Int(aff,"slot"),
                Label(*use),std::max(0,Int(*use,"lv")-1));
        }
    }
    for (auto [id,n]:sets) {
        if (auto* item=refs.Find("sets",id)) {
            for (auto& effect:Group(*item,"bonus")) if (Int(effect,"n")<=n) b.Stats(Group(effect,"stats"));
            if (n>=4) Conditions(b,input,Index(Group(d,"setFx"),id),6,Label(*item));
        }
    }
    if (input.spirit) {
        auto* spirit=refs.Find("essences",input.spirit);
        if (!spirit) b.skipped.push_back(input.spirit);
        else {
            auto& group=refs.AnimaData(*spirit);
            for (auto& [key,values]:group.items()) b.Apply(AsId(key),Tier(values,input.spiritLevel-1));
            if (CanEquip(*spirit,*b.actor))
                Conditions(b,input,refs.AnimaData(*spirit,true),5,Label(*spirit),input.resonance-1);
            else b.skipped.push_back(input.spirit);
        }
    }
    if (input.meal) {
        auto* food=refs.Find("foods",input.meal);
        if (food) {
            for (auto& row:food->at("buffs")) if (auto v=Value(row)) b.Apply(v->key,v->amount,v->calc,v->enemy);
        } else b.skipped.push_back(input.meal);
    }
}

inline Build Make(const Book& book,const Setting& in,bool bare=false) {
    Build b;
    const auto* actor=book.Actor(in.actor);
    if (!actor || !book.base || !book.clock || in.level<1 || in.level>100 || in.skill<1 || in.skill>12) return b;
    auto& data=book.base->doc;
    b.hero=in.actor;b.actor=actor;b.level=in.level;b.skill=in.skill;b.open=in.open!=0;
    b.element=Int(*actor,"element");b.party.insert(b.hero);
    for (int key:attributes) {
        auto raw=At(actor->at("coef"),key);
        // Both curves keep their internal precision until each individual
        // hit. Rounding the LV panel first changes even a single-hit result.
        b.base[key]=Curve(data.at("curve"),key,in.level)*raw/((key==7 || key==8 || key==222)?1.:10000.);
    }
    for (auto& step:actor->at("starbless")) {
        if (in.stars<=b.baseStars || Int(step,"level")>in.level) break;
        for (auto& [k,n]:step.at("stats").items()) b.base[AsId(k)]+=n.get<double>();
        ++b.baseStars;
    }
    for (auto& benefit:actor->at("friendship")) {
        if (in.bond<=b.bond) break;
        b.Stats(benefit);
        ++b.bond;
    }
    Conditions(b,in,actor->at("effects"),1,Label(*actor));
    Equipment(b,book,in,bare);
    if (!bare) {
        int slot=1;
        for (auto id:{in.team1,in.team2}) {
            ++slot;
            if (!id) continue;
            auto* who=book.Actor(id);
            if (!who || !b.party.insert(id).second) {b.skipped.push_back(id);continue;}
            Conditions(b,in,who->at("effects"),slot,Label(*who),0,true);
        }
        b.Apply(29,in.penetration);
        b.Apply(21,in.bonus);
        b.Apply(222,in.efficiency);
        b.Apply(3,-in.reduction,2,true);
        b.Apply(22,-in.boost,1,true);
        if (in.power>0) b.Replace(1,in.power);
        if (in.defense>0) b.Replace(3,in.defense);
        if (in.health>0) b.Replace(5,in.health);
        b.Replace(7,in.crit);
        b.Replace(8,in.critical);
        b.Replace(229,in.overload);
        b.Replace(230,in.poise);
    }
    // The starting field affects everyone once per distinct element. A
    // percentage sigil applies to the panel including flat equipment/bond.
    // Subsequent spend/gain affects extra hits, never rewrites that panel.
    if (in.sigils>0) {
        std::set<int> granted;
        for (int id:b.party) {
            auto* member=book.Actor(id);
            int element=member?Int(*member,"element"):0;
            if (!element || !granted.insert(element).second) continue;
            auto& mark=Index(data.at("sigils"),element);
            for (auto& f:Group(mark,"buffs")) {
                int key=Int(f,"attr");
                double gain=Int(f,"per")*std::min(Int(mark,"max"),in.sigils);
                if (Int(f,"calc")==2) gain*=b.Stat(key)/10000.;
                b.Apply(key,gain);
            }
        }
    }
    return b;
}
inline bool Tagged(const Json& part,const Buff& fx) {
    auto& tags=Group(part,"tags");
    return std::any_of(fx.tags.begin(),fx.tags.end(),[&](int t){
        return std::find(tags.begin(),tags.end(),t)!=tags.end();
    });
}
struct Impact {
    int id{},scale{},element{},rate{},times{},wr{};
    double raw{},guard{},elemental{},counter{},bonus{},pressure{},critical{},chance{},fracture{};
    double normal{},crit{},broken{},brokenCrit{},stance{},unrounded{},uncappedStance{};
    bool measured{};
    double Average(bool cracked) const {
        return cracked?broken*(1.-chance)+brokenCrit*chance:normal*(1.-chance)+crit*chance;
    }
};
inline double Ratio(double value) {return std::max(0.,1.+value/10000.);}
// Read JSON once for a hit whose coefficients are shared across loadouts.
struct HitTerms {
    Impact hit;
    int pen{},kind{};
    double k{},armorBonus{},resist{},weaken{},gauge{1};
    bool extra{};
};
inline HitTerms PrepareHit(const Book& book,const Setting& input,const Build& b,const Target& t,
                           const Json& row,int n,bool multi,bool bare=false) {
    HitTerms fixed;
    auto& x=fixed.hit;
    x.id=Int(row,"id");x.times=n;x.scale=Int(row,"scale");
    x.element=!bare && input.forcedElement>=0?input.forcedElement:Int(row,"el");
    bool extra=row.contains("per") && !row.contains("scale");
    int kind=Int(row,"dt");
    if (extra) x.scale=1;
    x.rate=extra?Int(row,"per"):Tier(Group(row,multi?"a":"v"),b.skill-1);
    x.wr=Int(row,"wr");x.measured=multi && row.contains("wr");
    auto& base=t.foe->at("base");
    double coefficient=0;
    if (auto* element=book.Find("elements",x.element)) {
        for (auto target:t.elements) coefficient+=At(element->at("counter"),target);
    }
    x.counter=Ratio(coefficient);
    x.pressure=1;
    if (b.open && !t.stage && t.level>b.level) {
        auto& table=book.base->doc.at("pressure");
        auto& pair=table.at(std::min(std::size_t(t.level-b.level-1),table.size()-1));
        x.pressure=pair[0].get<double>();fixed.gauge=pair[1].get<double>();
    }
    fixed.k=5.*(b.level+100);
    fixed.extra=extra;fixed.kind=kind;fixed.pen=Int(row,"pen");
    fixed.armorBonus=At(base,22);fixed.resist=At(base,61+x.element);
    fixed.weaken=bare?0:input.resist;
    return fixed;
}
template<class Stats,class Enemy>
inline Impact ComputeImpact(const HitTerms& fixed,const Target& t,Stats stat,Enemy foe) {
    auto x=fixed.hit;
    auto k=fixed.k;
    double defense=t.armor*Ratio(foe(3));
    double pen=std::clamp(std::max(stat(29),double(fixed.pen))/10000.,0.,1.);
    x.guard=k/(k+defense*(1.-pen));
    x.raw=stat(x.scale)*(x.rate/10000.);
    x.bonus=Ratio(stat(21)-fixed.armorBonus-foe(22));
    x.elemental=Ratio(stat(51+x.element)-fixed.resist-foe(61+x.element)+fixed.weaken);
    x.chance=std::clamp(stat(7)/10000.,0.,1.);
    x.critical=std::max(1.,stat(8)/10000.);
    x.fracture=std::max(0.,t.broken+foe(221)/10000.);
    double amount=x.raw*x.guard*x.elemental*x.bonus*x.counter*x.pressure;
    if (fixed.extra) {
        x.chance=fixed.kind==6?0.:std::clamp(stat(231)/10000.,0.,1.);
        x.critical=fixed.kind==6?1.:std::max(1.,2.+stat(232)/10000.);
        amount=fixed.kind==6?x.raw:amount*std::max(0.,1.+stat(229)/100.);
    }
    x.unrounded=amount;
    x.normal=std::round(amount);x.crit=std::round(amount*x.critical);
    x.broken=std::round(amount*x.fracture);x.brokenCrit=std::round(amount*x.fracture*x.critical);
    return x;
}
inline Impact Strike(const Book& book,const Setting& input,const Build& b,const Target& t,
                     const Json& row,int n,bool multi,bool bare=false) {
    if (!t.foe || !b.actor || n<1) return {};
    auto fixed=PrepareHit(book,input,b,t,row,n,multi,bare);
    auto& base=t.foe->at("base");
    auto added=[&](int key,bool foe=false,bool scale=false) {
        double value=0;
        for (auto& fx:b.conditional)
            if (fx.key==key && fx.enemy==foe && (fx.calc==2)==scale && Tagged(row,fx)) value+=fx.amount;
        return value;
    };
    auto stat=[&](int key) {return b.Stat(key)*Ratio(added(key,false,true))+added(key);};
    auto foe=[&](int key) {return b.Bonus(key)+added(key,true);};
    auto x=ComputeImpact(fixed,t,stat,foe);
    if (x.measured && x.wr) {
        double weight=stat(230)*(x.wr/10000.)*stat(222)/10000.*fixed.gauge;
        for (int key:{202,205+x.element}) weight*=std::max(0.,(At(base,key,10000)+foe(key))/10000.);
        x.uncappedStance=weight;
        if (At(base,215,-1)>=0) weight=std::max(weight,double(At(base,215)));
        if (At(base,216,-1)>=0) weight=std::min(weight,double(At(base,216)));
        x.stance=std::nearbyint(weight);
    }
    return x;
}
struct Result {
    int count{};
    bool measured{true};
    double normal{},crit{},average{},broken{},brokenCrit{},brokenAverage{},stance{};
    void Add(const Impact& hit) {
        normal+=hit.normal*hit.times;crit+=hit.crit*hit.times;
        broken+=hit.broken*hit.times;brokenCrit+=hit.brokenCrit*hit.times;
        average+=hit.Average(false)*hit.times;brokenAverage+=hit.Average(true)*hit.times;
        measured&=hit.measured;stance+=hit.stance*hit.times;count+=hit.times;
    }
};
struct Technique {
    int id{},index{},scale{},element{};
    View name,section,kind;
    std::vector<Impact> hits;
    Result total;
    bool expanded{};
};
inline std::vector<Technique> Kit(const Book& book,const Setting& in,const Build& b,const Target& t,bool bare=false) {
    std::vector<Technique> out;
    if (!b.actor || !t.foe) return out;
    std::map<int,const Json*> hits;
    for (auto& group:b.actor->at("hits")) for (auto& h:group) hits.emplace(Int(h,"id"),&h);
    for (auto& skill:b.actor->at("skills")) for (auto& p:skill.at("parts")) {
        if (Group(p,"dmg")!=true) continue;
        Technique k;
        k.id=Int(skill,"id");k.index=Int(p,"i");k.kind=Label(skill,"kind");
        k.scale=Int(p,"scale");k.element=Int(p,"el");k.name=Label(skill);k.section=Label(p,"sec");
        for (auto& pair:Group(p,"hits")) {
            int id=pair[0].get<int>();
            auto row=hits.at(id);
            k.hits.push_back(Strike(book,in,b,t,*row,pair[1].get<int>(),true,bare));
        }
        k.expanded=!k.hits.empty();
        if (!k.expanded) k.hits.push_back(Strike(book,in,b,t,p,1,false,bare));
        for (auto& hit:k.hits) k.total.Add(hit);
        out.push_back(std::move(k));
    }
    return out;
}
} // namespace kibo::web::encounter
