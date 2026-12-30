#pragma once
#include "atlas_odds.hpp"
#include <algorithm>
#include <array>
#include <cmath>
#include <random>
#include <string_view>
#include <vector>

namespace kibo::web::observation {
using std::string;
using std::string_view;
enum Pool { Character=1, Essence, Standard, Choice, Beginner };
enum Field { Channel, Built, Lower, Plan, Tickets, Crystals, Goal, Previous, Pick, Count, Seed, Page, Order, Step };
inline bool Anima(int pool) {return pool==Essence || pool==Choice;}
inline int Ceiling(int pool) {return pool==Beginner?30:Anima(pool)?80:90;}
inline int Bonus(int total) {return total<50?0:1+(total-50)/200;}
// Ordinal is one-based. The increased odds apply after the 70th (60th)
// consecutive miss. The fixed beginner guarantee is a separate rule.
inline int Chance(int pool,int ordinal) {
    const int cap=Ceiling(pool);
    if (ordinal>=cap) return 10000;
    if (pool==Beginner) return 80;
    const int d=std::max(0,ordinal-(cap-20));
    return (Anima(pool)?120:80)+200*std::min(10,d)+800*std::max(0,d-10);
}
struct Forecast {
    int min{},max{};
    double expected{};
    std::vector<double> cumulative;
    double Within(int budget) const {
        if (budget<min) return 0;
        if (budget>=max) return 1;
        return std::clamp(cumulative[budget],0.,1.);
    }
    int Quantile(double probability) const {
        for (int n=min;n<max;++n) if (Within(n)+1e-12>=probability) return n;
        return max;
    }
};
// Convolve the waiting times, resetting after each five-star result. This
// calculation is exact for the chosen rule and does not use simulated draws.
inline Forecast Chances(int pool,int built,int goal) {
    Forecast answer;
    int cap=Ceiling(pool);
    if (built<0 || built>=cap || goal<1 || goal>10 || (pool==Beginner && goal!=1)) return answer;
    std::vector<double> p(1,1.);
    for (int copy=0;copy<goal;++copy) {
        int head=copy?0:built;
        std::vector<double> next(p.size()+cap-head,0.);
        double miss=1.;
        for (int n=1;n<=cap-head;++n) {
            auto success=miss*Chance(pool,head+n)/10000.;
            for (std::size_t i=0;i<p.size();++i) next[i+n]+=p[i]*success;
            miss-=success;
        }
        p=std::move(next);
    }
    answer.min=goal;
    answer.max=int(p.size())-1;
    for (int i=1;i<=answer.max;++i) {
        answer.expected+=p[i]*i;
        p[i]+=p[i-1];
    }
    answer.cumulative=std::move(p);
    return answer;
}

struct Log {
    std::array<int,6> count{};
    int total{},groups{},sinceFive{},sinceFour{},first{},last{},longest{},sum{};
    bool seenFive{},seenFour{};
    int mostMissed{},mostThree{};
    std::vector<int> intervals;
    double Average() const {return intervals.empty()?0.:double(sum)/intervals.size();}
};
inline bool Valid(string_view text) {
    if (text.empty() || text.size()>24000) return false;
    int count=0,segments=1,tail=0;
    for (char c:text) {
        if (c>='3' && c<='5') {if (++count>10000) return false;++tail;}
        else if (c=='|') {if (!tail || ++segments>200) return false;tail=0;}
        else if (c!=' ' && c!=',' && c!='\t' && c!='\n' && c!='\r') return false;
    }
    return tail>0;
}
inline Log Evaluate(string_view text,bool latestFirst=false) {
    Log log;
    int previous=0;
    for (std::size_t i=0;i<text.size();++i) {
        char c=text[latestFirst?text.size()-1-i:i];
        if (c=='|') {
            ++log.groups;
            log.seenFive=log.seenFour=false;
            log.sinceFive=log.sinceFour=previous=0;
            continue;
        }
        if (c<'3' || c>'5') continue;
        ++log.count[c-'0'];++log.total;
        if (c=='5') {
            if (!log.first) log.first=log.total;
            log.last=log.total;
            log.seenFive=true;
            if (previous) {
                auto length=log.total-previous;
                log.intervals.push_back(length);
                log.longest=std::max(log.longest,length);
                log.sum+=length;
            }
            previous=log.total;
            log.sinceFive=0;
        } else ++log.sinceFive;
        if (c=='3') ++log.sinceFour;
        else {log.sinceFour=0;log.seenFour=true;}
        log.mostMissed=std::max(log.mostMissed,log.sinceFive);
        log.mostThree=std::max(log.mostThree,log.sinceFour);
    }
    if (log.total) ++log.groups;
    return log;
}
struct Prize {
    string name;
    int rarity{};
    bool character{};
    double weight{},guaranteed{};
};
struct Roster {
    int index{-1};
    string title;
    std::vector<Prize> prizes;
    std::vector<string> choices;
    bool Available() const {return index>=0 && !prizes.empty();}
};
inline double Weight(string_view v) {
    if (v.empty()) return 0.;
    if (v.back()!='%') return -1.;
    return odds::Decimal(v.substr(0,v.size()-1));
}
inline Roster Read(const odds::Page* source,int pool) {
    Roster out;
    if (!source || source->sheets.size()!=source->tables.size() || pool<1 || pool>5) return out;
    const std::array<string_view,5> names{"限定角色观测","限定灵子观测","恒常观测","恒序观测","始源观测"};
    for (std::size_t i=0;i<source->sheets.size();++i) {
        auto& title=source->sheets[i].first;
        auto& table=source->tables[i];
        if (title.find("往期")!=string::npos || title.find(names[pool-1])==string::npos) continue;
        if (pool==Choice && title.ends_with("可选的五星灵子")) {
            for (auto& row:table.rows) if (row.size()==1 && !row[0].empty()) out.choices.push_back(row[0]);
            continue;
        }
        if (table.columns.size()!=5 || table.columns[0]!="可获得条目") continue;
        if (out.index>=0) return {};
        out.index=static_cast<int>(i);
        out.title=title.substr(0,title.find(" · "));
        double total=0,force=0,rare=0,silver=0,rareForce=0;
        for (auto& line:table.rows) {
            if (line.size()!=5 || line[0].empty() || line[1].size()<1 ||
                (line[2]!="角色" && line[2]!="灵子")) return {};
            Prize p{line[0],line[1][0]-'0',line[2]=="角色",Weight(line[3]),Weight(line[4])};
            if (p.rarity<3 || p.rarity>5 || p.weight<0 || p.guaranteed<0 || (p.rarity==3 && p.guaranteed>0)) return {};
            total+=p.weight;force+=p.guaranteed;
            if (p.rarity==5) {rare+=p.weight;rareForce+=p.guaranteed;}
            if (p.rarity==4) silver+=p.weight;
            out.prizes.push_back(std::move(p));
        }
        if (std::abs(total-100)>.002 || std::abs(force-100)>.002 || std::abs(rare-rareForce)>.002 ||
            std::abs(rare-Chance(pool,1)/100.)>.002 || std::abs(silver-6.)>.002) return {};
    }
    if (pool==Choice && out.choices.empty()) return {};
    return out;
}
struct Draw {
    int at{},built{};
    bool floor{};
    Prize prize;
};
struct Batch {
    std::vector<Draw> draws;
    string ranks;
    int built{},lower{};
};
// One stream for the simulated run. Extending a run does not reroll its
// prefix. No game credentials, player data or persistent server sessions.
inline Batch Roll(const Roster& roster,int pool,int built,int lower,int count,int pick,unsigned seed) {
    Batch b;
    if (!roster.Available() || count<0 || count>900 || lower<0 || lower>9 ||
        built<0 || built>=Ceiling(pool) || (pool==Beginner && count>30-built) ||
        (pool==Choice && (pick<1 || pick>int(roster.choices.size())))) return b;
    b.built=built;b.lower=lower;
    std::mt19937 rng(seed);
    auto random=[&]{return double(rng())/4294967296.;};
    for (int i=1;i<=count;++i) {
        const bool force=b.lower>=9;
        int next=b.built+1;
        double roll=random()*10000;
        double p=Chance(pool,next);
        int tier=roll<p?5:(force || roll<p+600)?4:3;
        auto weight=[&](const Prize& x){return x.rarity!=tier?0.:force?x.guaranteed:x.weight;};
        double sum=0;
        for (auto& x:roster.prizes) sum+=weight(x);
        if (sum<=0) return {};
        double n=random()*sum;
        const Prize* result=nullptr;
        for (auto& x:roster.prizes) {
            n-=weight(x);
            if (n<0) {result=&x;break;}
        }
        if (!result) return {};
        b.draws.push_back({i,next,force,*result});
        if (tier==5 && pool==Choice) b.draws.back().prize.name=roster.choices[pick-1];
        b.ranks+=char('0'+tier);
        b.built=tier==5?0:next;
        b.lower=tier==3?b.lower+1:0;
    }
    return b;
}
} // namespace kibo::web::observation
