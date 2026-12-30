#pragma once
#include "atlas_planner.hpp"
#include "atlas_rotation.hpp"

namespace kibo::web::encounter {
using Values=planner::Values;
inline constexpr int FirstGear=17, FirstPanel=32, FirstAdjustment=39, Focus=46, Revision=48;
inline constexpr int Mode=52,HitPage=53;
static_assert(planner::strike.size()==HitPage+2);

// Limits are part of the GET schema. Bind conditional stacks to the source
// version and the chosen equipment so replacing one piece cannot transfer a
// trigger to a different item. This is a form discriminator, never an ID.
inline int OptionScope(const Book& book,const Values& v) {
    std::int64_t token=1;
    auto absorb=[&](int n){token=(token*1009+n+1)%999999937;};
    for (unsigned char c:Label(book.base->doc.at("meta"),"version")) absorb(c);
    for (int i:{0,5,11,12,13,15,16}) absorb(v[i]);
    for (int i=FirstGear;i<FirstPanel;i+=3) {absorb(v[i]);absorb(v[i+2]);}
    return int(token)+1;
}
inline Setting Settings(const Book& book,const Values& values,const std::map<int,int>& choices) {
    Setting in;
    auto& v=values;
    in.actor=v[0];in.level=v[1];in.stars=v[2];in.bond=v[3];in.skill=v[4];in.constellation=v[5];
    in.raid=v[6];in.enemy=v[7];in.foeLevel=v[8];in.open=v[9];in.broken=v[10];
    in.team1=v[11];in.team2=v[12];in.spirit=v[13];in.spiritLevel=v[14];in.resonance=v[15];in.meal=v[16];
    for(int i=0;i<5;++i) {
        int index=FirstGear+3*i;
        in.gear[i]=v[index];in.gearLevel[i]=v[index+1];in.gearStar[i]=v[index+2];
    }
    in.power=v[32];in.defense=v[33];in.health=v[34];in.crit=v[35];in.critical=v[36];in.overload=v[37];in.poise=v[38];
    in.penetration=v[39];in.bonus=v[40];in.reduction=v[41];in.boost=v[42];in.resist=v[43];in.efficiency=v[44];
    in.forcedElement=v[45]-1;
    in.sigils=v[49];in.energy=v[50];in.engaged=v[51];
    if (v[Revision]==OptionScope(book,v)) in.enabled=choices;
    return in;
}
inline int Readiness(const Book& book,const Values& v) {
    if (!book.base || !book.clock || book.heroes.empty()) return 1;
    if (!book.Actor(v[0])) return 2;
    if (v[6] && !book.Find("dungeons",v[6])) return 3;
    if (!v[6] && !book.Find("enemies",v[7])) return 4;
    return 0;
}
} // namespace kibo::web::encounter
