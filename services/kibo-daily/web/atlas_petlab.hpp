#pragma once
#include "atlas_evidence.hpp"

#include <algorithm>
#include <array>
#include <cstdint>
#include <map>
#include <string>
#include <string_view>
#include <vector>

namespace kibo::web::petlab {
using Text=std::string;
using View=std::string_view;
using Pairs=std::vector<std::pair<int,int>>;
using Ids=std::vector<int>;
using Bill=std::map<std::pair<int,int>,std::int64_t>;
struct Grade { int lo{},hi{}; double scale{}; Text label; };
struct Step {
    int group{},node{},kind{},level{},bond{},skills{};
    Bill prices;
    Pairs extra,total;
};
struct Trait { int attr{}; std::vector<std::array<int,5>> tiers; };
struct Pet {
    int id{},rarity{},stage{},level{},next{},soul{},bond{},rarityForTraining{},colors{};
    Text name,slug,group,size,star;
    Pairs growth,base,templateValues;
    Bill costs;
    Ids attrs,innate,extra,recommended,eggs,aura,work;
    std::vector<std::array<int,3>> home;
    std::vector<std::array<int,4>> drops;
};
struct DNA {
    int kind{},rarity{},type{},score{},element{},upgrade{};
    Text name;
    std::vector<Text> fruit;
    std::vector<std::pair<Text,std::pair<int,bool>>> stats;
};
struct Rule {
    int pool{},elite{},mutation{};
    Ids talent,span;
    std::array<Pairs,5> odds;
};
struct Egg {
    int rarity{},time{},rule{},prob{};
    Text name;
    Ids pets,aura;
    Pairs variant,affix,count;
};
struct Basis { Text stat,channel,destination; int adjustment{}; };
struct Affix { Text label,amount; int type{}; };
struct World { Text label; int low{},high{},tier{},size{}; };
struct Source {
    std::vector<Basis> inherit;
    std::vector<Affix> affixes;
    std::vector<World> worlds;
    std::vector<std::pair<Ids,std::vector<Text>>> chains;
    std::vector<std::pair<Text,int>> sizes;
    std::vector<Text> appearance;
    Text language,revision,snapshot;
    evidence::Edition game;
    std::map<int,Pet> pets;
    std::map<int,Text> attribute,item,coin,dnaType,element;
    std::map<int,bool> percent;
    std::vector<std::array<int,3>> levels;
    std::map<Text,std::vector<Grade>,std::less<>> bands;
    std::map<int,std::vector<Step>> trees;
    std::map<int,std::vector<Ids>> training;
    std::map<int,std::array<Bill,2>> trainingCost;
    std::vector<Trait> talent;
    std::vector<std::pair<double,double>> pressure;
    std::map<int,DNA> factors;
    std::map<int,Egg> eggs;
    std::map<int,Rule> rules;
    std::map<int,std::array<int,9>> rates;
    std::map<int,std::array<int,4>> pools;
    std::map<int,std::vector<Text>> work;
    std::map<int,Text> home;
    std::map<int,Ids> inheritable,special,suggested;
    std::map<Text,int,std::less<>> slugs;
};
inline bool Complete(const Source& old,const Source& next) {
    // Fail closed for lost entities. A missing parent would silently break the
    // reverse lookup even when unrelated rows grow enough to hide the loss.
    auto includes=[](const auto& before,const auto& after) {
        return std::all_of(before.begin(),before.end(),[&](auto& row){return after.contains(row.first);});
    };
    for (auto& [id,row]:old.pets) {
        auto it=next.pets.find(id);
        if (it==next.pets.end()) return false;
        for (auto [attr,n]:row.templateValues)
            if (std::none_of(it->second.templateValues.begin(),it->second.templateValues.end(),
                    [attr,n](auto a){return a.first==attr && (n<=0 || a.second>0);})) return false;
    }
    return old.language==next.language && evidence::Retain(old.game,next.game) &&
        includes(old.eggs,next.eggs) && includes(old.factors,next.factors) &&
        includes(old.rules,next.rules) && includes(old.rates,next.rates) &&
        includes(old.trees,next.trees) && includes(old.home,next.home) &&
        old.levels.size()<=next.levels.size() && old.bands.size()<=next.bands.size();
}
inline int Tool(View path) {
    for (auto prefix:{View("ja/"),View("zh-tw/"),View{}}) {
        if (!path.starts_with(prefix)) continue;
        auto tail=path.substr(prefix.size());
        int locale=prefix=="ja/"?1:prefix=="zh-tw/"?2:0;
        if (tail=="tools/kibo-stats/") return locale;
        if (tail=="tools/breeding/") return locale+3;
    }
    return -1;
}
inline void Combine(Bill& dst,const Bill& src) {
    for (auto& [key,count]:src) dst[key]+=count;
}
inline Ids MatchScore(const std::vector<Grade>& grades,int score) {
    Ids matches;
    for (int i=0;i<int(grades.size());++i)
        if (score>=grades[i].lo && score<=grades[i].hi) matches.push_back(i+1);
    return matches;
}
inline bool MatchesChain(const Ids& selected,const Ids& pattern) {
    if (pattern.empty() || pattern.size()>selected.size()) return false;
    for (int family:pattern)
        if (std::count(pattern.begin(),pattern.end(),family)>std::count(selected.begin(),selected.end(),family))
            return false;
    return true;
}
struct Plan {
    int level{},experience{},player{},reachable{},skills{};
    Bill costs;
    Pairs bonuses;
    bool valid{};
};
inline Plan Calculate(const Source& s,const Pet& p,int from,int to,int earned,int begin,int end) {
    Plan plan;
    if (from<1 || from>to || to>int(s.levels.size()) || earned<0 || earned>=std::max(1,s.levels[from-1][0]) ||
        begin<0 || end<0 || !s.trees.contains(p.soul)) return plan;
    const auto& tree=s.trees.at(p.soul);
    while (plan.reachable<int(tree.size()) && tree[plan.reachable].level<=to) ++plan.reachable;
    if (begin>int(tree.size()) || end>int(tree.size())) return plan;
    if (begin>end) return plan;
    plan.level=to;
    for (int pos=0;pos<begin;++pos) if (tree[pos].level>from) return plan;
    for (int pos=begin;pos<end;++pos) {
        auto& node=tree[pos];
        Combine(plan.costs,node.prices);
        if (node.bond) plan.costs[{3,p.bond}]+=node.bond;
        plan.level=std::max(node.level,plan.level);
    }
    if (plan.level>int(s.levels.size())) return plan;
    plan.experience=std::max(0,s.levels[plan.level-1][1]-s.levels[from-1][1]-earned);
    plan.player=s.levels[plan.level-1][2];
    if (end) {
        plan.skills=tree[end-1].skills;
        plan.bonuses=tree[end-1].total;
    }
    plan.valid=true;
    return plan;
}
} // namespace kibo::web::petlab
