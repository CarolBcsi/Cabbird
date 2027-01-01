#pragma once
#include "atlas_strike_model.hpp"

namespace kibo::web::encounter::fitting {
using Outfit=std::array<int,5>;
using Omitted=std::map<int,int>;
inline constexpr int FirstPin=12,FirstCast=20;
static_assert(planner::fitting.size()==FirstCast+24);

inline Values Trial(const Values& v,const Outfit& pieces={}) {
    auto d=planner::Initial(planner::strike);
    d[0]=v[0];d[1]=v[1];d[4]=v[5];d[6]=0;d[7]=v[6];d[8]=v[7];d[10]=v[8];
    d[13]=v[2];d[14]=v[3];d[15]=v[4];
    for (int i=0;i<5;++i) {
        auto k=FirstGear+3*i;
        d[k]=pieces[i];d[k+1]=v[17];d[k+2]=v[18];
    }
    return d;
}
inline bool Same(const Buff& a,const Buff& b) {
    return a.key==b.key && a.amount==b.amount && a.calc==b.calc && a.enemy==b.enemy && a.tags==b.tags;
}
// Do not count an effect twice when a spirit has both single-effect
// records and an equivalent combined record.
inline void Enable(const Build& b,int mode,Setting& input) {
    if (!mode) return;
    auto& selected=input.enabled;
    for (const auto& e:b.options) {
        if (e.id<500 || e.active) continue;
        bool duplicate=false;
        for (const auto& other:b.options) {
            if (e.id/100!=other.id/100 || other.id==e.id) continue;
            if (!other.active && (other.values.size()<e.values.size() ||
                (other.values.size()==e.values.size() && other.id>e.id))) continue;
            if (std::all_of(e.values.begin(),e.values.end(),[&](auto& a) {
                return std::any_of(other.values.begin(),other.values.end(),[&](auto& x){return Same(a,x);});
            })) {duplicate=true;break;}
        }
        if (!duplicate) selected[e.id]=mode==1?1:e.max;
    }
}
inline Setting Scenario(const Book& book,const Values& v,const Outfit& items={}) {
    auto in=Settings(book,Trial(v,items),{});
    if (v[9]) Enable(Make(book,in),v[9],in);
    return in;
}
struct Pick {
    double damage{};
    Outfit ids{};
    std::array<int,2> sets{};
    bool four{};
    bool operator<(const Pick& x) const {
        return damage!=x.damage?damage>x.damage:ids<x.ids;
    }
};
struct Hit {
    HitTerms terms;
    const Json* row{};
    int count{};
};
struct Report {
    std::vector<Pick> top,distinct;
    // Retain the best evaluated alternative containing each individual item.
    // Otherwise all five displayed builds can compete for the same piece.
    std::map<int,Pick> withItem;
    std::array<std::optional<Pick>,3> styles; // four, two pairs, other
    std::array<std::vector<int>,5> allowed;
    std::vector<int> casts;
    std::vector<Technique> moves;
    std::set<int> elements;
    std::size_t tested{};
    bool limit{},zero{},newActor{},unfit{};
};
inline std::vector<Hit> Actions(const Book& b,const Target& target,const Setting& in,
                                const Build& base,const Values& v,Report& out) {
    out.moves=Kit(b,in,base,target);
    out.newActor=v[19] && v[19]!=in.actor;
    if (out.moves.size()>planner::fitting.size()-FirstCast) {out.limit=true;return {};}
    std::map<int,const Json*> hits;
    for (auto& group:base.actor->at("hits")) for (auto& h:group) hits.emplace(Int(h,"id"),&h);
    std::vector<Hit> used;
    for (auto& skill:base.actor->at("skills")) for (auto& part:skill.at("parts")) {
        if (Group(part,"dmg")!=true) continue;
        auto ix=out.casts.size();
        auto& move=out.moves[ix];
        auto label=move.section;
        auto n=v[FirstCast+ix];
        if (n<0 || out.newActor) {
            n=label=="Heavy Attack"?3:label=="Normal Attack" || label=="Starcall Art"?2:
                label=="Stardecree Art" || label=="Starlink Art"?1:0;
        }
        out.casts.push_back(n);
        out.elements.insert(move.element);
        auto add=[&](const Json& row,int times,bool details) {
            auto term=PrepareHit(b,in,base,target,row,times,details);
            out.elements.insert(term.hit.element);
            if (n) used.push_back({term,&row,n});
        };
        if (move.expanded) {
            for (auto& x:Group(part,"hits")) add(*hits.at(x[0].get<int>()),x[1].get<int>(),true);
        } else add(part,1,false);
    }
    out.zero=used.empty();
    if (used.size()>160) out.limit=true;
    return used;
}

// Only the final damage varies. Prepare all tag matches, affix grades,
// hit coefficients and set deltas outside the combinatorial search.
struct Change {int key{},kind{};double amount{};};
struct Delta {
    int id{},set{};
    std::vector<Change> changes;
    std::vector<std::pair<std::size_t,Change>> scoped;
    void Read(const Build& source,const std::vector<Hit>& hits) {
        auto simple=[&](auto& map,int kind) {
            for (auto [k,value]:map) if (k>=0 && k<256) changes.push_back({k,kind,value});
        };
        simple(source.flat,0);simple(source.scale,1);simple(source.foe,2);
        for (auto& fx:source.conditional) {
            if (fx.key<0 || fx.key>=256 || (fx.enemy && fx.calc==2)) continue;
            for (std::size_t i=0;i<hits.size();++i) if (Tagged(*hits[i].row,fx))
                scoped.emplace_back(i,Change{fx.key,fx.enemy?2:fx.calc==2?1:0,double(fx.amount)});
        }
    }
};
struct Stats {
    using Line=std::array<double,256>;
    std::array<Line,3> value{};
    double Get(int kind,int key) const {return key>=0 && key<256?value[kind][key]:0.;}
};
struct Panel {
    Stats::Line base{};
    Stats item;
    std::vector<Stats> tags;
    void Apply(const Delta& itemDelta,int sign) {
        for (auto& x:itemDelta.changes) item.value[x.kind][x.key]+=sign*x.amount;
        for (auto& [index,x]:itemDelta.scoped) tags[index].value[x.kind][x.key]+=sign*x.amount;
    }
    double Total(const std::vector<Hit>& hits,const Target& t,bool cracked) const {
        double score=0;
        for (std::size_t i=0;i<hits.size();++i) {
            auto& hit=hits[i];auto& tag=tags[i];
            auto stat=[&](int k) {
                if (k<0 || k>=256) return 0.;
                auto amount=base[k]*(1.+item.value[1][k]/10000.)+item.value[0][k];
                return amount*Ratio(tag.value[1][k])+tag.value[0][k];
            };
            auto foe=[&](int k) {return item.Get(2,k)+tag.Get(2,k);};
            auto x=ComputeImpact(hit.terms,t,stat,foe);
            score+=x.Average(cracked)*x.times*hit.count;
        }
        return score;
    }
};
inline Delta PartValues(const Book& book,const Setting& in,const Json& gear,int mode,const std::vector<Hit>& hits) {
    Delta delta;
    delta.id=Int(gear,"id");delta.set=Int(gear,"set");
    Setting one;
    one.actor=in.actor;one.gearLevel=in.gearLevel;one.gearStar=in.gearStar;
    one.gear[Int(gear,"slot")-1]=delta.id;
    auto calc=[&] {
        Build cell;
        cell.actor=book.Actor(one.actor);
        Equipment(cell,book,one,false);
        return cell;
    };
    auto cell=calc();
    if (mode) {Enable(cell,mode,one);cell=calc();}
    delta.Read(cell,hits);
    return delta;
}
inline Delta Bonus(const Book& b,const Json& set,int count,int mode,const std::vector<Hit>& hits) {
    Delta delta;
    Setting unused;
    delta.id=Int(set,"id");
    auto calc=[&] {
        Build cell;
        for (auto& row:Group(set,"bonus")) if (Int(row,"n")==count) cell.Stats(Group(row,"stats"));
        if (count==4) Conditions(cell,unused,Index(Group(b.base->doc,"setFx"),delta.id),6,Label(set));
        return cell;
    };
    auto cell=calc();
    if (mode && count==4) {Enable(cell,mode,unused);cell=calc();}
    delta.Read(cell,hits);
    return delta;
}
inline Report Rank(const Book& book,const Values& v,const Omitted& removed={}) {
    Report out;
    if (Readiness(book,Trial(v))) return out;
    auto in=Scenario(book,v);
    auto unit=Make(book,in);
    auto t=Opponent(book,0,in.enemy,in.foeLevel);
    if (!unit.actor || !t.foe) return out;
    out.unfit=!unit.skipped.empty();
    auto hits=Actions(book,t,in,unit,v,out);
    if (out.limit) return out;
    auto& doc=book.base->doc;
    std::array<std::vector<Delta>,5> slots;
    for (auto& item:doc.at("gear")) {
        auto id=Int(item,"id"),slot=Int(item,"slot")-1;
        if (slot<0 || slot>4) continue;
        if (Int(item,"cls") && Index(doc.at("classes"),Int(item,"cls"))!=Text(Label(*unit.actor,"role"))) continue;
        auto pin=out.newActor?0:v[FirstPin+slot];
        auto& elements=item.at("elem");
        bool ok=elements.empty() || std::any_of(elements.begin(),elements.end(),[&](auto& stat) {
            return out.elements.contains(Int(stat,"attr")-51);
        });
        if (!ok || Int(item,"rarity")!=v[11]) {
            // Fixed pieces may be off-element or from a different rarity.
            if (pin!=id) continue;
        }
        out.allowed[slot].push_back(id);
        if (removed.contains(id) || (pin && id!=pin)) continue;
        slots[slot].push_back(PartValues(book,in,item,v[9],hits));
    }
    std::size_t size=1;
    for (auto& s:slots) {
        if (s.empty() || out.zero) return out;
        if (size>60000/s.size()) {out.limit=true;return out;}
        size*=s.size();
    }
    struct Progress {int count{};std::map<int,Delta> at;};
    std::map<int,Progress> sets;
    for (auto& set:doc.at("sets")) {
        auto& stages=sets[Int(set,"id")].at;
        for (auto& row:Group(set,"bonus")) {
            auto count=Int(row,"n");
            stages.try_emplace(count,Bonus(book,set,count,v[9],hits));
        }
        if (!stages.contains(4)) stages.emplace(4,Bonus(book,set,4,v[9],hits));
    }
    Panel state;
    state.tags.resize(hits.size());
    for (auto [key,base]:unit.base) if (key>=0 && key<256) state.base[key]=base;
    Delta basic;basic.Read(unit,hits);state.Apply(basic,1);
    Pick pick;
    std::vector<Pick> evaluated;
    evaluated.reserve(size);
    out.top.reserve(6);
    std::array<Pick*,5> alternatives{};
    auto walk=[&](auto&& self,int slot)->void {
        if (slot==5) {
            ++out.tested;
            pick.damage=state.Total(hits,t,in.broken!=0);
            pick.sets={};pick.four=false;
            int count=0;
            for (auto& [key,step]:sets) if (step.count>=2 && count<2) {
                pick.sets[count++]=key;
                pick.four|=step.count>=4;
            }
            auto& best=out.styles[pick.four?0:count==2?1:2];
            if (!best || pick<*best) best=pick;
            evaluated.push_back(pick);
            for(auto* option:alternatives)
                if (!option->ids[0] || pick<*option) *option=pick;
            if (out.top.size()<5 || pick<out.top.back()) {
                out.top.insert(std::lower_bound(out.top.begin(),out.top.end(),pick),pick);
                if (out.top.size()>5) out.top.pop_back();
            }
            return;
        }
        for (auto& piece:slots[slot]) {
            alternatives[slot]=&out.withItem[piece.id];
            pick.ids[slot]=piece.id;
            state.Apply(piece,1);
            const Delta* bonus=nullptr;
            if (piece.set) {
                auto& set=sets[piece.set];
                auto it=set.at.find(++set.count);
                if (it!=set.at.end()) {bonus=&it->second;state.Apply(*bonus,1);}
            }
            self(self,slot+1);
            if (bonus) state.Apply(*bonus,-1);
            if (piece.set) --sets[piece.set].count;
            state.Apply(piece,-1);
        }
    };
    walk(walk,0);
    // A top-five list can share every accessory. Keep the strongest
    // progressively disjoint outfits as well. Each alternative is one
    // complete original calculation, not a sum of item contributions.
    for (std::size_t n=0;n<3&&!evaluated.empty();++n) {
        const Pick* next=nullptr;
        int least=100;
        for(const auto& option:evaluated) {
            int clashes=0;
            for(const auto& prior:out.distinct){
                if(prior.ids==option.ids){clashes=100;break;}
                for(int k=0;k<5;++k) clashes+=option.ids[k]==prior.ids[k];
            }
            if (clashes<least || (clashes==least&&next&&option<*next)) {
                least=clashes;
                next=&option;
            }
        }
        if(!next)break;
        out.distinct.push_back(*next);
    }
    return out;
}
} // namespace kibo::web::encounter::fitting
