#pragma once

#include "atlas_fieldnotes.hpp"
#include "atlas_planner.hpp"
#include <cmath>

namespace kibo::web::walk {
using sources::facts::Guide;
using sources::Number;
using sources::Text;

struct Stop {
    int id{},slot{};
    double x{},y{},h{};
    bool site() const {return slot==0;}
};
struct Leg {
    Text warp;
    std::vector<Stop> path;
    int part{},low{},high{};
    double metres{};
};
struct Path {
    int plane{},total{},filled{},visited{};
    Stop origin;
    Text departure;
    bool here{};
    double scale{},metres{};
    std::vector<Leg> legs;
    double Distance(const Stop& a,const Stop& b) const {
        auto flat=scale*std::hypot(a.x-b.x,a.y-b.y);
        return a.site() || b.site() ? flat : std::hypot(flat,a.h-b.h);
    }
    void Add(const Stop& site) {
        // A station has no reliable altitude. Insert where the map-plane
        // detour is shortest, without visiting a disabled leg.
        Leg* attach=nullptr;
        std::size_t position=0;
        double best=0;
        auto a=origin;
        for (auto& leg:legs) {
            for (std::size_t i=0;i<=leg.path.size();++i) {
                auto extra=Distance(a,site);
                if (i<leg.path.size()) {
                    auto& b=leg.path[i];
                    extra+=Distance(site,b)-scale*std::hypot(a.x-b.x,a.y-b.y);
                    a=b;
                }
                if (!attach || extra<best) {attach=&leg;position=i;best=extra;}
            }
        }
        if (attach) attach->path.insert(attach->path.begin()+position,site);
    }
    void First(int& id) {
        if (!id) return;
        for (auto it=legs.begin();it!=legs.end();++it) {
            auto& path=it->path;
            auto first=std::find_if(path.begin(),path.end(),[&](auto& b){return b.id==id;});
            if (first==path.end()) continue;
            std::rotate(path.begin(),first,path.end());
            here=true;
            std::rotate(legs.begin(),it,legs.end());
            return;
        }
        id=0;
    }
    void Closest() {
        double nearest=-1;
        int id=0;
        for (auto& leg:legs) for (auto& p:leg.path) {
            auto d=Distance(origin,p);
            if (nearest<0 || d<nearest) {nearest=d;id=p.id;}
        }
        First(id);
        here=false;
    }
    void Measure() {
        auto last=here?legs.front().path.front():origin;
        for (auto& leg:legs) {
            for (auto& p:leg.path) {
                leg.metres+=Distance(last,p);
                if (!p.site()) ++visited;
                last=p;
            }
            metres+=leg.metres;
        }
    }
    double Expected(double rate,int laps) const {return double(visited)*filled/total*rate*laps;}
    double AtLeastOne(double rate,int laps) const {
        // P(no target and h occupied spots after i draws). Locations are
        // sampled without replacement. Only the egg type draws are independent.
        if (visited==0 || rate<=0 || laps<=0) return 0;
        std::vector<double> miss(filled+1),next(filled+1);
        miss[0]=1;
        for (int i=0;i<visited;++i) {
            std::fill(next.begin(),next.end(),0.);
            for (int h=0;h<=std::min(filled,i);++h) {
                double p=miss[h]/(total-i);
                if (h<filled) next[h+1]+=p*(filled-h)*(1-rate);
                next[h]+=p*std::max(0,total-filled-i+h);
            }
            next.swap(miss);
        }
        double z=0;
        for (auto p:miss) z+=p;
        return std::clamp(1-std::pow(z,laps),0.,1.);
    }
};

// Only receives validated EggShape sheets. Warp transfers do not count
// towards walking distance. A chosen point means the player is already there.
inline Path Plan(const Guide& g,planner::Values& v) {
    auto rows=[&](int i)->const auto& {return g.sheets[i].rows;};
    auto zone=std::to_string(v[0]);
    auto w=std::find_if(rows(0).begin(),rows(0).end(),[&](auto& r){return r[0]==zone;});
    if (w==rows(0).end()) {w=rows(0).begin();zone=w->at(0);v[0]=Number(zone);}
    Path plan;
    plan.plane=v[0];plan.filled=Number(w->at(2));plan.scale=Number(w->at(3))*.00001;
    auto axis=[](const auto& val){return Number(val)*.1;};
    int warp=0;
    for (auto& a:rows(1)) if (a[0]==zone) {
        if (++warp==v[26] || a[1]==w->at(4)) {
            plan.origin={0,0,axis(a[2]),axis(a[3]),0};
            plan.departure=a[1];
            if (warp==v[26]) break;
        }
    }
    if (v[26]>warp) v[26]=0;
    std::vector<Stop> stops;
    for (auto& p:rows(2)) if (p[0]==zone)
        stops.push_back({Number(p[1]),++plan.total,axis(p[2]),axis(p[3]),axis(p[4])});
    int index=0;
    for (auto& s:rows(3)) if (s[0]==zone && ++index<=20 && !v[5+index]) {
        Leg leg;
        leg.part=index;leg.low=Number(s[1]);leg.high=Number(s[2]);leg.warp=s[3];
        if (leg.low<1 || leg.high<leg.low || leg.high>plan.total) continue;
        leg.path.assign(stops.begin()+leg.low-1,stops.begin()+leg.high);
        plan.legs.push_back(std::move(leg));
    }
    if (v[26]) plan.Closest();
    if (v[3]) for (auto& s:rows(5)) if (s[0]==zone)
        plan.Add({Number(s[1]),0,axis(s[3]),axis(s[4]),0});
    plan.First(v[4]);
    plan.Measure();
    return plan;
}
} // namespace kibo::web::walk
