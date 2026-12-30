#pragma once

#include "atlas_life.hpp"
#include <algorithm>
#include <array>
#include <cstdint>
#include <cmath>
#include <numeric>
#include <tuple>

namespace kibo::web::work {
inline constexpr int first=700,count=9;
using Stock=std::array<int,count>;
struct Mix {
    Stock rate{},used{},left{};
    int ready{},converted{},possible{},missing{};
};
// A recipe consumes one kind of particle per conversion. Never pool fractions
// of different recipes or send the same stock around an exchange cycle.
inline Mix Blend(const life::Formula& recipe,int goal,int amount,const Stock& stock,
                 const Stock& reserve,int priority) {
    Mix m;
    m.left=stock;
    m.missing=amount;
    if (goal<0 || goal>=count || amount<=0 || recipe.output!=1 ||
        recipe.choices.size()!=1 || !recipe.inputs.empty() || !recipe.coins.empty()) return m;
    for (auto [kind,key,n]:recipe.choices.front()) {
        if (kind!=life::Coin || key<first || key>=first+count || key==first+goal || n<=0) continue;
        m.rate[key-first]=n;
    }
    std::array<int,count> index{};
    std::iota(index.begin(),index.end(),0);
    auto free=[&](int i){return std::max(stock[i]-reserve[i],0);};
    auto order=[&](int i) {
        // Preserve light and dark on the default setting. The economical
        // setting uses the lowest actual cost irrespective of the element.
        int group=priority==1 ? 1 : priority==0 ? (i>=7?2:1) : (priority==first+i?0:(i>=7?2:1));
        return std::tuple{group,m.rate[i],-free(i),i};
    };
    std::sort(index.begin(),index.end(),[&](int x,int y){return order(x)<order(y);});
    m.ready=std::min(amount,free(goal));
    m.used[goal]=m.ready;
    m.left[goal]-=m.ready;
    m.missing-=m.ready;
    m.possible=free(goal);
    for (int i:index) if (m.rate[i]) {
        const int limit=free(i)/m.rate[i];
        m.possible+=limit;
        const int n=std::min(limit,m.missing);
        m.used[i]=n*m.rate[i];
        m.left[i]-=m.used[i];
        m.converted+=n;
        m.missing-=n;
    }
    return m;
}

// Blueprint quality weights, independently checked against MetaHub's public
// equipment calculator for both caps and all 101 states (including no worker).
using Odds=std::array<int,5>;
inline Odds Weights(int cap,int score) {
    if ((cap!=4 && cap!=5) || score<0 || score>100) return {};
    Odds w=cap==4 ? Odds{15,20,30,20,0} : Odds{250,325,300,100,25};
    if (score) {
        w[0]=std::max(1,w[0]-10-score*3);
        w[1]+=10+score;
        w[2]+=11+score;
        w[3]+=score-1;
        if (cap==5) w[4]+=score-1;
    }
    return w;
}
inline double Fraction(const Odds& w,int firstGrade,int lastGrade) {
    const int full=std::accumulate(w.begin(),w.end(),0);
    return full<=0 || firstGrade>lastGrade || firstGrade<1 || lastGrade>5 ? 0. :
        double(std::accumulate(w.begin()+firstGrade-1,w.begin()+lastGrade,0))/full;
}
inline double Once(double rate,int runs) {
    if (rate<=0. || runs<1) return 0.;
    if (rate>=1.) return 1.;
    return -std::expm1(runs*std::log1p(-rate));
}
}
