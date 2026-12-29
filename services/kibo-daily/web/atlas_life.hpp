#pragma once

#include <algorithm>
#include <array>
#include <cstdint>
#include <charconv>
#include <map>
#include <memory>
#include <set>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

namespace kibo::web::life {

using Text=std::string;
using View=std::string_view;
// IDs are scoped by the article type. 110001 is both a gathering yield and
// a completely unrelated piece of furniture in the common item catalogue.
enum Kind { Tech,Building,Crop,Gather,Meal,Food,Make,Card,Tool,Collect,
            Coin,Quest,Set,Star,Saddle,Forge,Count };
using Key=std::pair<Kind,int>;
inline constexpr std::array<View,Count> slugs{"tech","building","crop","gather","meal","food","make",
    "card","tool","collect","coin","quest","set","star","saddle","forge"};
inline constexpr std::array<View,Count> references{
    "mechanics/home-tech-","mechanics/home-building-","items/crop-","items/production-","items/cookbook-",
    "items/food-","","items/starlink-card-","items/gather-tool-","items/world-collectible-",
    "items/currency-","items/quest-item-","items/accessory-set-","mechanics/kibo-starsoul-","","items/forge-"};
inline Kind Section(View slug) {
    for (int i=0;i<Count;++i) if (slug==slugs[i]) return Kind(i);
    return Count;
}

inline int ReadInt(View s) {
    if (s.empty() || s.size()>10) return -1;
    int value=-1;
    auto end=s.data()+s.size();
    auto r=std::from_chars(s.data(),end,value);
    return r.ptr==end && r.ec==std::errc{} && value>=0 ? value:-1;
}
inline View Take(View& s,char delimiter) {
    auto stop=s.find(delimiter);
    auto value=s.substr(0,stop);
    s.remove_prefix(stop==View::npos ? s.size():stop+1);
    return value;
}
inline Key Lookup(View suffix) {
    for (int i=0;i<Count;++i) {
        if (references[i].empty() || !suffix.starts_with(references[i])) continue;
        int id=ReadInt(suffix.substr(references[i].size()));
        if (id>0) return {Kind(i),id};
    }
    return {Count,0};
}
inline constexpr int mealOffset=10000000;
struct Row {
    Text name,description,summary;
    int item{},level{},points{};
    std::vector<std::pair<Text,Text>> facts;
    std::vector<Key> links;
};
using Option=std::array<int,3>; // reward category, key, quantity
struct Formula {
    int output{},time{};
    std::map<int,int> inputs,coins,locate;
    std::vector<std::vector<Option>> choices;
};
struct StarCost {
    int branch{},node{},level{},sameKind{};
    std::map<int,int> inputs,coins;
};
struct Volume {
    int version{};
    std::int64_t downloaded{};
    std::map<Key,Row> records;
    std::map<Key,Formula> formulas;
    std::map<int,std::vector<StarCost>> stars;
    std::map<int,int> planForPet,gearSet;
    // Derived from forward edges. Always rebuilt after restoring a snapshot.
    std::map<Key,std::vector<Key>> next;
    std::map<int,std::set<Key>> uses,mentions;
    std::map<int,Key> dishes;
    std::array<int,Count> totals{};
    const Row* Find(Key key) const {
        auto it=records.find(key);
        return it==records.end()?nullptr:&it->second;
    }
};
using Editions=std::array<std::shared_ptr<const Volume>,2>;

struct Path {
    std::vector<Key> sequence;
    std::int64_t points{};
};
// Different branches can share earlier research. Include it once in the
// topological order even if the player selects several goals.
inline bool Research(const Volume& v,const std::set<Key>& goals,const std::set<Key>& learned,Path& output) {
    Path result;
    std::set<Key> done=learned,visiting;
    auto visit=[&](auto& self,Key k)->bool {
        auto* node=v.Find(k);
        if (!node || k.first!=Tech) return false;
        if (done.contains(k)) return true;
        if (visiting.size()>=256 || !visiting.insert(k).second) return false;
        for (auto id:node->links) if (id.first==Tech && !self(self,id)) return false;
        visiting.erase(k);
        result.points+=node->points;
        result.sequence.push_back(k);
        done.insert(k);
        return true;
    };
    for (auto k:goals) if (!visit(visit,k)) return false;
    output=std::move(result);
    return true;
}
// Bag keys use a separate range for currencies. World items and a currency
// with the same inventory number must never spend the same stock.
inline constexpr int coinBase=500000000;
struct Bill {
    using Qty=std::int64_t;
    struct Line {Qty requested{},used{},crafts{},shortfall{};};
    std::map<int,Line> lines;
    std::vector<int> order;
    std::set<int> stop;
    Qty batches{},output{};
    bool valid{},incomplete{};
};
inline Bill Estimate(const Volume& book,Key key,int target,const std::map<int,int>& stock,
                     const std::array<int,8>& choice,bool directed,bool expand) {
    using Qty=Bill::Qty;
    auto pos=book.formulas.find(key);
    if (pos==book.formulas.end() || target<1 || target>1000000) return {};
    auto& recipe=pos->second;
    if (recipe.output<=0 || recipe.choices.size()>choice.size()) return {};
    Bill bill;
    bill.batches=(target+recipe.output-1)/recipe.output;
    bill.output=bill.batches*recipe.output;
    std::set<int> active;
    std::map<int,Qty> extra;
    constexpr Qty ceiling=1000000000000000LL;
    int visits=0;
    auto need=[&](auto& self,int id,Qty count)->bool {
        if (id<=0 || count<=0 || count>ceiling || active.contains(id) || ++visits>2048 || active.size()>=32) return false;
        auto [it,first]=bill.lines.try_emplace(id);
        if (first) bill.order.push_back(id);
        auto& line=it->second;
        if (line.requested>ceiling-count) return false;
        line.requested+=count;
        Qty have=stock.contains(id)?stock.at(id):0;
        Qty use=std::min(count,have-line.used);
        if (use<0) return false;
        line.used+=use;
        count-=use;
        auto spare=std::min(extra[id],count);
        extra[id]-=spare;count-=spare;
        if (!count) return true;
        auto part=book.formulas.find({Make,id});
        if (!expand || part==book.formulas.end() || !part->second.choices.empty()) {
            line.shortfall+=count;
            if (expand && (part!=book.formulas.end() || book.dishes.contains(id))) bill.stop.insert(id);
            return true;
        }
        const auto& sub=part->second;
        if (sub.output<=0) return false;
        auto rounds=(count+sub.output-1)/sub.output;
        line.crafts+=rounds;
        extra[id]+=rounds*sub.output-count;
        active.insert(id);
        for (auto [child,n]:sub.inputs)
            if (n<=0 || rounds>ceiling/n || !self(self,child,rounds*n)) return false;
        for (auto [coin,n]:sub.coins)
            if (n<=0 || rounds>ceiling/n || !self(self,coinBase+coin,rounds*n)) return false;
        active.erase(id);
        return true;
    };
    if (key.first==Make) active.insert(key.second);
    for (auto [id,n]:recipe.inputs) if (!need(need,id,n*bill.batches)) return {};
    for (auto [id,n]:recipe.coins) if (!need(need,coinBase+id,n*bill.batches)) return {};
    if (directed) for (auto [id,n]:recipe.locate) if (!need(need,id,n*bill.batches)) return {};
    for (std::size_t i=0;i<recipe.choices.size();++i) {
        auto& options=recipe.choices[i];
        if (!choice[i]) {bill.incomplete=true;continue;}
        if (choice[i]<1 || std::size_t(choice[i])>options.size()) return {};
        auto [kind,id,n]=options[choice[i]-1];
        if (!need(need,kind==10?coinBase+id:id,n*bill.batches)) return {};
    }
    bill.valid=true;
    return bill;
}
} // namespace kibo::web::life
