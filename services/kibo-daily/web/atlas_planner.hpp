#pragma once

#include <algorithm>
#include <array>
#include <cstdint>
#include <string>
#include <string_view>

namespace kibo::web::planner {
struct Input { const char* key;int initial,minimum,maximum; };
inline constexpr std::array budget{
    Input{"copies",1,0,20},Input{"count",0,0,999},Input{"tickets",0,0,999999},Input{"limit",90,1,999},
    Input{"animas",0,0,20},Input{"built",0,0,999},Input{"passes",0,0,999999},Input{"ceiling",80,1,999},
    Input{"wallet",0,0,999999999},Input{"unit",160,1,99999},Input{"daily",0,0,999999},Input{"days",0,0,366}
};
using Values=std::array<int,12>;
struct Model {
    std::string mode;
    Values values{};
    bool calculated{};
};
inline constexpr Values Initial() {
    Values result{};
    for (std::size_t i=0;i<budget.size();++i) result[i]=budget[i].initial;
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
static_assert(Initial()[3]==90 && Initial()[7]==80);
} // namespace kibo::web::planner
