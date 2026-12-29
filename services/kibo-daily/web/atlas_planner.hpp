#pragma once

#include <algorithm>
#include <array>
#include <cstdint>
#include <span>
#include <map>
#include <cmath>
#include <string>
#include <string_view>

namespace kibo::web::planner {
struct Input { const char* key;int initial,minimum,maximum; };
inline constexpr std::array budget{
    Input{"copies",1,0,20},Input{"count",0,0,999},Input{"tickets",0,0,999999},Input{"limit",90,1,999},
    Input{"animas",0,0,20},Input{"built",0,0,999},Input{"passes",0,0,999999},Input{"ceiling",80,1,999},
    Input{"wallet",0,0,999999999},Input{"unit",160,1,99999},Input{"daily",0,0,999999},Input{"days",0,0,366}
};
inline constexpr std::array hatch{
    Input{"pet",0,0,999999999},Input{"shell",0,0,999999999},Input{"tries",12,1,10000},
    Input{"slots",1,1,100},Input{"minutes",0,0,525600},Input{"aim",90,1,99},
    Input{"pet2",0,0,999999999},Input{"pet3",0,0,999999999}
};
inline constexpr std::array squad{
    Input{"h1",0,0,199999},Input{"k1",0,0,599999},Input{"a1",0,0,99999},
    Input{"h2",0,0,199999},Input{"k2",0,0,599999},Input{"a2",0,0,99999},
    Input{"h3",0,0,199999},Input{"k3",0,0,599999},Input{"a3",0,0,99999},
    Input{"h4",0,0,199999},Input{"k4",0,0,599999},Input{"a4",0,0,99999},
    Input{"h5",0,0,199999},Input{"k5",0,0,599999},Input{"a5",0,0,99999},
    Input{"seat",1,1,5},Input{"kind",0,0,2},Input{"element",0,0,999},Input{"role",0,0,99999},
    Input{"job",0,0,9999},Input{"weapon",0,0,9999},Input{"foe",0,0,999},Input{"lookup",0,0,1},Input{"foe2",0,0,999}
};
inline constexpr std::array duel{
    Input{"d1",0,0,599999},Input{"d2",0,0,599999},Input{"d3",0,0,599999},Input{"d4",0,0,599999},
    Input{"d5",0,0,599999},Input{"d6",0,0,599999},Input{"d7",0,0,599999},Input{"d8",0,0,599999},
    Input{"cap",30,1,999},Input{"lead",1,1,8},Input{"seat",1,1,8},Input{"element",0,0,999},
    Input{"style",0,0,9999},Input{"ability",0,0,9999},Input{"price",0,0,99},Input{"foe",0,0,999},
    Input{"lookup",0,0,1},Input{"fees",0,0,2}
};
inline constexpr std::array market{
    Input{"goods",0,0,999999999},Input{"units",1,1,10000},Input{"offer",0,0,999999999},
    Input{"tag",0,0,999999999},Input{"bonus",501,0,501},Input{"round",0,0,1},
    Input{"family",0,0,999999999},Input{"sort",0,0,5},Input{"only",0,0,4},
    Input{"uses",0,0,999999999},Input{"quota",0,0,999999999},Input{"minutes",0,0,525600},
    Input{"factory",0,0,999999999},Input{"income",0,0,999999999}
};
inline constexpr std::array mounts{
    Input{"ride",0,0,599999},Input{"other",0,0,599999},Input{"move",0,0,999},
    Input{"order",0,0,3},Input{"fixed",0,0,2},Input{"area",0,0,99999},Input{"basis",0,0,2},
    Input{"fullness",100,0,100},Input{"observed",0,0,150000}
};
using Values=std::array<int,24>;
using Inputs=std::span<const Input>;
inline constexpr Inputs Fields(std::string_view mode) {
    if (mode=="pull") return budget;
    if (mode=="hatch") return hatch;
    if (mode=="squad") return squad;
    if (mode=="duel") return duel;
    if (mode=="mount") return mounts;
    if (mode=="sell") return market;
    return {};
}
struct Model {
    std::string mode;
    Values values{};
    bool calculated{};
    std::map<int,int> stock;
};
inline constexpr Values Initial(Inputs fields=budget) {
    Values result{};
    for (std::size_t i=0;i<fields.size();++i) result[i]=fields[i].initial;
    return result;
}
struct Pool {
    int remaining{},uncovered{},unused{};
    bool valid{};
};
inline Pool Gap(int copies,int counter,int tickets,int ceiling) {
    if (copies && counter>=ceiling) return {};
    const int remaining=copies ? copies*ceiling-counter : 0;
    return {remaining,std::max(0,remaining-tickets),std::max(0,tickets-remaining),true};
}
struct Estimate {
    Pool hero,anima;
    std::int64_t available{},cost{},shortfall{},balance{};
};
inline Estimate Pulls(const Values& n) {
    const auto hero=Gap(n[0],n[1],n[2],n[3]);
    const auto anima=Gap(n[4],n[5],n[6],n[7]);
    // Independent counters and tickets. Only unspent shared currency can
    // move between pools. Round after combining, never spend the wallet twice.
    auto owned=std::int64_t(n[8])+std::int64_t(n[10])*n[11];
    auto cost=std::int64_t(hero.uncovered+anima.uncovered)*n[9];
    return {hero,anima,owned,cost,std::max<std::int64_t>(0,cost-owned),std::max<std::int64_t>(0,owned-cost)};
}
struct Hatch {
    std::int64_t batches{},seconds{};
    double single{},any{};
    std::int64_t forGoal{};
};
inline Hatch Attempts(const Values& v,int seconds,double single) {
    Hatch result;
    if (!(single>0 && single<=1) || v[2]<1 || v[3]<1 || v[5]<1 || v[5]>=100) return result;
    result.batches=(std::int64_t(v[2])+v[3]-1)/v[3];
    result.seconds=result.batches*(v[4]?v[4]*60:seconds);
    result.single=single;
    if (single==1) {result.any=1;result.forGoal=1;return result;}
    const double miss=std::log1p(-result.single);
    result.any=-std::expm1(miss*v[2]);
    auto n=std::max<std::int64_t>(1,static_cast<std::int64_t>(std::ceil(std::log1p(-.01*v[5])/miss)));
    // At exact boundaries, avoid taking the next integer because of roundoff.
    if (n>1 && -std::expm1(miss*(n-1))>=v[5]*.01-1e-14) --n;
    result.forGoal=n;
    return result;
}
static_assert(Initial()[3]==90 && Initial()[7]==80);
} // namespace kibo::web::planner
