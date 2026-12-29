#pragma once

#include "atlas_explore.hpp"
#include <algorithm>
#include <string_view>

namespace kibo::web::explore {

using XY=std::pair<int,int>;
inline int Area(const Pin& p) {return p.nearby ? p.nearby : p.region;}
inline int LayerIndex(View key) {
    auto i=std::find(layers.begin(),layers.end(),key);
    return i==layers.end()?0:int(i-layers.begin());
}
inline bool Flag(const Pin& p,View label) {
    return std::any_of(p.facts.begin(),p.facts.end(),[&](auto& fact){return fact.tag==label;});
}
inline bool Window(const Pin& p,View when) {
    if (when.empty() || when=="any") return true;
    if (when=="random") return p.kind=="random" || p.kind=="roam" || p.kind=="rotating" || Flag(p,"random");
    if (when=="boss") return p.kind=="boss" || Flag(p,"boss");
    if (when=="fixed") return !Window(p,"random");
    return p.layer==Kibo && (p.kind=="any" || p.kind==when);
}
inline View RelatedTag(int layer) {
    if (layer==Kibo) return "kibo";
    if (layer==Eggs) return "egg";
    if (layer==Gather) return "item";
    return {};
}
inline const Facts& Group(const Sheet* series,const Pin& pin) {
    static const Facts empty;
    if (!series || !pin.section) return empty;
    const auto* fields=pin.layer==Gather ? &series->materials : pin.layer==Eggs ?
        &series->pools : pin.layer==Chest ? &series->rotations : nullptr;
    if (!fields) return empty;
    auto it=fields->find(pin.section);
    return it==fields->end()?empty:it->second;
}
inline bool Associated(const Sheet* s,const Pin& p,int id) {
    if (!id || id==p.object) return true;
    auto tag=RelatedTag(p.layer);
    if (tag.empty()) return false;
    for (auto& fact:Group(s,p)) if (fact.tag==tag && fact.id==id) return true;
    return false;
}
inline Text Address(const Pin& p) {
    // Stable point identity, independent of the original language, node
    // ordering, source page and route. The same coordinates can be shared
    // by several distinct objects, challenges, and conditional spawns.
    auto n=[](int v){return std::to_string(v)+".";};
    return n(p.plane)+n(p.x)+n(p.y)+n(p.layer)+n(p.object)+n(p.section)+p.kind+"."+p.key;
}
struct Frame {
    int x{},y{},side=10000;
    // Fixed-point bounds are stored in 1/256 of a pin unit, so the last
    // tile always contains the outer edge without rounding seams.
    Frame(): side(10000*256) {}
    explicit Frame(View path):Frame() {
        for (char letter:path) {
            int cell=letter<='9'?letter-'0':letter-'a'+10;
            side/=4;
            x+=side*(cell%4);
            y+=side*(cell/4);
        }
    }
    bool Has(XY pos) const {
        auto within=[&](int n,int v){return n*256>=v && (n*256<v+side || (n==10000 && v+side==10000*256));};
        return within(pos.first,x)&&within(pos.second,y);
    }
    int Cell(XY pos) const {
        auto sub=[&](int n,int v){return std::clamp((n*256-v)*4/side,0,3);};
        return sub(pos.first,x)+4*sub(pos.second,y);
    }
};
struct Stop {
    XY pos;
    std::vector<const Pin*> pins;
    int node{};
};
using Set=std::map<XY,Stop>;
inline void Include(Set& spots,const Pin& p) {
    auto pos=XY{p.x,p.y};
    auto& spot=spots[pos];
    spot.pos=pos;
    spot.node=p.x*10001+p.y+1;
    spot.pins.push_back(&p);
}
// Fit the selected path to the window, including without JavaScript.
inline Frame Fit(const Set& points) {
    Frame out;
    if (points.size()<2) return out;
    int left=10000,top=10000,right=0,bottom=0;
    for (auto& [pos,_]:points) {
        left=std::min(left,pos.first);
        right=std::max(right,pos.first);
        top=std::min(top,pos.second);
        bottom=std::max(bottom,pos.second);
    }
    out.side=std::clamp(std::max(right-left,bottom-top)*4/3,850,10000)*256;
    auto centre=[&](int a,int b){return std::clamp((a+b)*128-out.side/2,0,10000*256-out.side);};
    out.x=centre(left,right);
    out.y=centre(top,bottom);
    return out;
}
inline double Squared(XY a,XY b,double aspect) {
    auto dx=a.first-b.first,dy=a.second-b.second;
    return dx*dx+dy*dy*aspect*aspect;
}
// A bounded nearest-neighbour walk is a reference order on the current
// floor. It cannot know elevations, blocked roads, or the player's position.
inline std::vector<const Stop*> Order(const Set& spots,bool route,int start,double aspect=1.0) {
    std::vector<const Stop*> order;
    for (auto& [key,spot]:spots) order.push_back(&spot);
    if (route && !order.empty() && order.size()<=80) {
        auto anchor=std::find_if(order.begin(),order.end(),[&](auto* stop){return stop->node==start;});
        if (anchor!=order.end()) std::iter_swap(order.begin(),anchor);
        for (std::size_t i=1;i+1<order.size();++i) {
            auto pos=order[i-1]->pos;
            auto next=std::min_element(order.begin()+i,order.end(),[&](auto* a,auto* b){
                double da=Squared(pos,a->pos,aspect),db=Squared(pos,b->pos,aspect);
                return da<db || (da==db && a->pos<b->pos);
            });
            std::iter_swap(order.begin()+i,next);
        }
    }
    return order;
}
struct Cell {
    std::size_t places{},entries{};
};
inline std::array<Cell,16> Cluster(const Set& spots,const Frame& area) {
    std::array<Cell,16> cells{};
    for (auto& [pos,spot]:spots) {
        auto& c=cells[area.Cell(pos)];
        ++c.places;
        c.entries+=spot.pins.size();
    }
    return cells;
}

} // namespace kibo::web::explore
