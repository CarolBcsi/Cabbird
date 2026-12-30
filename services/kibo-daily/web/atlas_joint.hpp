#pragma once

#include "atlas_exchange.hpp"
#include <limits>

namespace kibo::web::exchange::joint {
using Wide=std::map<int,Money>;
struct Options {
    Money cap{std::numeric_limits<Money>::max()/4},pieces{100000000},seconds{1000000000000LL};
    int category{},stars{},keep{};
    bool raw{true};
};
struct Ticket {
    int item{};
    Money count{},unit{},source{},work{};
    bool crafted{};
};
struct Plan {
    int method{};
    Money cash{},items{},work{},inputs{};
    std::vector<Ticket> sold;
    Wide used,runs;
    Quantities left;
    std::map<Text,Money> stations;
    Money Gain() const {return cash-inputs;}
};
struct Study {
    std::array<Plan,5> results;
    std::size_t best{};
    Money held{};
    Quantities reserved;
};
inline void Transfer(Wide& sums,const Quantities& parts) {
    for (auto [item,number]:parts) sums[item]+=number;
}
inline void Apply(Plan& p,int id,int n,Money unit,Money cost,const Batch& batch) {
    for (auto [key,count]:batch.used) {
        auto found=p.left.find(key);
        if (found!=p.left.end() && (found->second-=count)==0) p.left.erase(found);
    }
    for (auto [key,count]:batch.surplus) p.left[key]+=count;
    Transfer(p.runs,batch.runs);
    Transfer(p.used,batch.used);
    for (auto& [name,t]:batch.stations) p.stations[name]+=t;
    p.cash+=unit*n;p.items+=n;p.work+=batch.seconds;p.inputs+=cost;
    bool made=!batch.runs.empty();
    p.sold.push_back({id,n,unit,cost,batch.seconds,made});
}
inline Money Room(const Plan& p,const Options& limits,Money price) {
    if (price<=0 || p.cash>=limits.cap || p.items>=limits.pieces) return 0;
    return std::min((limits.cap-p.cash)/price,limits.pieces-p.items);
}
struct Priority {
    int id{};
    Money price{},cost{},seconds{};
    Money gain() const {return price-cost;}
    double weight(int method) const {
        if (method==1) return double(gain());
        if (method==2) return double(gain())/double(std::max<Money>(1,seconds));
        if (method==3) return double(gain())/double(std::max<Money>(1,cost));
        return double(price);
    }
};
inline int Quality(const Board& b,int id) {
    // Five variants of a dish form one quality family. Single-recipe
    // dishes and incomplete/new families stay ungraded.
    int tier=id%10;
    if (tier<1 || tier>5) return 0;
    for (int level=1;level<=5;++level) {
        auto it=b.goods.find(id-tier+level);
        if (it==b.goods.end() || it->second.group!=1) return 0;
    }
    return tier;
}
inline void Finish(Plan& p,const Board& b,const Offer& prices,const Options& limits) {
    std::vector<std::pair<Money,int>> ordered;
    for (auto [id,amount]:p.left) {
        const auto& prod=b.goods.at(id);
        if (!amount || (!limits.raw && (prod.recipe.empty() || (limits.category && prod.group!=limits.category)))) continue;
        if (prod.group==1 && limits.stars && Quality(b,id)<limits.stars) continue;
        ordered.emplace_back(Price(b,id,prices),id);
    }
    std::sort(ordered.begin(),ordered.end(),std::greater<>{});
    for (auto [price,id]:ordered) {
        int n=int(std::min<Money>(p.left.at(id),Room(p,limits,price)));
        if (!n) continue;
        Batch batch;batch.used[id]=n;
        Apply(p,id,n,price,price*n,batch);
    }
}
inline void Process(Plan& p,const Board& b,const Offer& prices,const Options& limits,
                    std::vector<Priority> choices,int method) {
    p.method=method;
    std::sort(choices.begin(),choices.end(),[=](const Priority& a,const Priority& c) {
        if (a.weight(method)!=c.weight(method)) return a.weight(method)>c.weight(method);
        if (a.price!=c.price) return a.price>c.price;
        return a.id<c.id;
    });
    for (const auto& row:choices) {
        if (p.work>limits.seconds || p.left.empty() || p.cash>=limits.cap || p.items>=limits.pieces) break;
        // Remove stock of the output when planning a new run. Existing
        // finished goods can still be sold directly, or used by another recipe.
        auto owned=p.left.extract(row.id);
        auto one=Make(b,row.id,1,p.left);
        auto room=Room(p,limits,row.price);
        // Demand for N outputs is bounded above by N independent runs.
        // Keep every input below the signed quantity bound used by Make.
        if (room>10000)
            for (const auto& part:Make(b,row.id,1).demand)
                room=std::min<Money>(room,1000000000/part.second);
        int maximum=int(room);
        if (maximum && one.missing.empty() && one.seconds<=limits.seconds-p.work) {
            int lo=1,hi=maximum;
            while (lo<hi) {
                int n=lo+(hi-lo+1)/2;
                auto test=Make(b,row.id,n,p.left);
                if (!test.missing.empty() || test.seconds>limits.seconds-p.work) hi=n-1;
                else lo=n;
            }
            auto batch=lo==1?std::move(one):Make(b,row.id,lo,p.left);
            // Charge the whole batch. Neither surplus nor unsold stock is revenue.
            auto in=Value(b,batch.used,prices);
            if (method==4 || in<row.price*lo)
                Apply(p,row.id,lo,row.price,in,batch);
        }
        if (owned) p.left.insert(std::move(owned));
    }
    Finish(p,b,prices,limits);
}
inline Study Simulate(const Board& b,const Offer& prices,const Options& limits,const Quantities& stock) {
    Study report;
    Quantities available;
    for (auto [id,count]:stock) {
        if (!b.goods.contains(id) || count<=0) continue;
        auto hold=int((Money(count)*limits.keep+99)/100);
        if (hold) report.reserved[id]=hold;
        if (count>hold) available[id]=count-hold;
    }
    report.held=Value(b,report.reserved,prices);
    if (available.empty() || limits.cap<=0 || limits.pieces<=0) {
        for (auto& plan:report.results) plan.left=available;
        return report;
    }
    std::vector<Priority> options;
    for (const auto& [id,prod]:b.goods) {
        if (prod.recipe.empty() || (limits.category && prod.group!=limits.category) ||
            (prod.group==1 && limits.stars && Quality(b,id)<limits.stars)) continue;
        auto owned=available.extract(id);
        auto one=Make(b,id,1,available);
        if (owned) available.insert(std::move(owned));
        if (!one.missing.empty() || one.seconds>limits.seconds) continue;
        options.push_back({id,Price(b,id,prices),Value(b,one.used,prices),one.seconds});
    }
    for (std::size_t i=0;i<report.results.size();++i) {
        auto& plan=report.results[i];
        plan.left=available;
        if (!i) Finish(plan,b,prices,limits);
        else Process(plan,b,prices,limits,options,int(i));
        const auto& best=report.results[report.best];
        if (plan.cash>best.cash || (plan.cash==best.cash &&
            (plan.Gain()>best.Gain() || (plan.Gain()==best.Gain() && plan.work<best.work))))
            report.best=i;
    }
    return report;
}
} // namespace kibo::web::exchange::joint
