#pragma once

#include "atlas_library.hpp"
#include <chrono>

namespace kibo::web::exchange {
using library::Json;
using library::Text;
using library::detail::Plain;
using Quantities=std::map<int,int>;
using Labels=std::map<int,Text>;
using Ids=std::vector<int>;
using Money=std::int64_t;
struct Product {
    int price{},group{},seconds{},output{1};
    Text station;
    Ids tags;
    Quantities recipe;
    // Each parent must run before its inputs. A shared input is charged
    // once after all branches have requested their share of the same bag.
    Ids order;
};
struct Board {
    int percent{},first{};
    Labels groups,tags;
    std::map<int,Ids> events;
    Quantities opening;
    std::map<int,Product> goods;
};
using Publication=std::shared_ptr<const Board>;
// Daily purchase offers are realm- and date-specific. Only dated listings
// may override the reference table. A forecast is a list of goods, not prices.
struct DayPrice {
    int base{},percent{},sold{};
    bool operator==(const DayPrice&) const = default;
};
struct Market {
    Text region,theme,preview;
    int date{},version{};
    std::int64_t timestamp{};
    std::map<int,DayPrice> today;
    Quantities tomorrow;
    bool operator==(const Market&) const = default;
};
inline int RealmCode(std::string_view realm) {return realm=="cn"?1:realm=="jp"?2:realm=="global"?3:0;}
inline int SaleDay(std::string_view realm,std::int64_t stamp) {
    using namespace std::chrono;
    // At the Japanese exchange, a trading day turns over at 01:00 JST.
    // Key the day by the date of its start. This does not share any quotes.
    const auto opening=realm=="jp"?hours{9}-hours{1}:hours{8};
    auto local=sys_seconds{seconds(stamp)}+opening;
    year_month_day ymd{floor<days>(local)};
    return int(ymd.year())*10000+int(unsigned(ymd.month()))*100+int(unsigned(ymd.day()));
}
inline bool Current(const Market* record,std::string_view region,std::int64_t stamp) {
    return record && record->region==region && record->date==SaleDay(region,stamp) &&
        record->timestamp<=stamp && SaleDay(region,record->timestamp)==record->date;
}
struct Offer {
    int event{},tag{},rate{}; // a single tag overrides the event
    bool up{};
    const Market* daily{};
    Quantities overrides{};
    Ids selected{};
};
inline bool Listed(const Offer& sale,int id) {
    return sale.daily && sale.daily->today.contains(id);
}
inline Money Base(const Board& book,int id,const Offer& sale) {
    return Listed(sale,id)?sale.daily->today.at(id).base:book.goods.at(id).price;
}
inline int Rate(const Board& book,int id,const Offer& sale) {
    if (sale.overrides.contains(id)) return 0;
    if (sale.daily) return Listed(sale,id)?sale.daily->today.at(id).percent:0;
    const auto& tags=book.goods.at(id).tags;
    auto has=[&](int key){return std::find(tags.begin(),tags.end(),key)!=tags.end();};
    if (!sale.selected.empty()) return std::any_of(sale.selected.begin(),sale.selected.end(),has)?sale.rate:0;
    if (sale.tag) return has(sale.tag)?sale.rate:0;
    auto it=book.events.find(sale.event);
    if (it==book.events.end() || !std::any_of(it->second.begin(),it->second.end(),has)) return 0;
    auto extra=book.opening.find(id);
    return sale.event==book.first && extra!=book.opening.end()?extra->second:sale.rate;
}
inline Money Price(const Board& book,int id,const Offer& sale) {
    if (sale.overrides.contains(id)) return sale.overrides.at(id);
    if (Listed(sale,id)) return sale.daily->today.at(id).sold;
    return (Money(book.goods.at(id).price)*(100+Rate(book,id,sale))+(sale.up?99:50))/100;
}
inline Money Value(const Board& b,const Quantities& items,const Offer& offer) {
    Money result=0;
    for (auto [id,n]:items) result+=Price(b,id,offer)*n;
    return result;
}

struct Batch {
    Quantities demand,used,missing,runs,surplus;
    std::map<Text,std::int64_t> stations;
    std::int64_t seconds{};
};
// Inputs are bounded at publication. Per-unit demand <= 10,000, target
// <= 10,000 and price <= 1,000,000. Do not round money at the batch level.
inline Batch Fulfil(const Board& b,const Ids& order,Quantities goals,const Quantities& bag) {
    Batch out;
    out.demand=std::move(goals);
    for (int id:order) {
        auto it=out.demand.find(id);
        if (it==out.demand.end()) continue;
        int required=it->second;
        if (auto have=bag.find(id);have!=bag.end() && have->second>0) {
            out.used[id]=std::min(required,have->second);
            required-=out.used[id];
        }
        if (!required) continue;
        const auto& p=b.goods.at(id);
        if (p.recipe.empty()) {
            out.missing[id]=required;
            continue;
        }
        int times=(required+p.output-1)/p.output;
        if (times*p.output>required) out.surplus[id]=times*p.output-required;
        out.runs[id]=times;
        auto work=std::int64_t(p.seconds)*times;
        out.stations[p.station]+=work;
        out.seconds+=work;
        for (auto [part,count]:p.recipe) out.demand[part]+=count*times;
    }
    return out;
}
inline Batch Make(const Board& b,int target,int amount,const Quantities& bag={}) {
    return Fulfil(b,b.goods.at(target).order,{{target,amount}},bag);
}
// A parent's transitive closure strictly contains each child's. Visit larger
// closures first so all orders and subassemblies consume a single stock pool.
inline Ids DeliveryOrder(const Board& b,const Quantities& goals) {
    int total=0;
    std::set<int> seen;
    for (auto [id,n]:goals) {
        if (n<1 || n>10000 || (total+=n)>100000 || !b.goods.contains(id)) return {};
        auto& path=b.goods.at(id).order;
        seen.insert(path.begin(),path.end());
    }
    Ids order(seen.begin(),seen.end());
    std::stable_sort(order.begin(),order.end(),[&](int x,int y){
        return b.goods.at(x).order.size()>b.goods.at(y).order.size();
    });
    return order;
}
struct FinishValue {
    Money extra{},work{};
    double ratio{},speed{};
};
struct Quote {
    Money each{},gross{},direct{},raw{},reserved{},missing{};
    Money Margin() const {return gross-reserved-missing;}
};
inline Quote Compare(const Board& b,int id,int amount,const Offer& offer,const Batch& full,const Batch& plan) {
    auto unit=Price(b,id,offer);
    const auto& p=b.goods.at(id);
    auto step=p.recipe.empty()?unit*amount:Value(b,p.recipe,offer)*((amount+p.output-1)/p.output);
    return {unit,unit*amount,step,Value(b,full.missing,offer),Value(b,plan.used,offer),Value(b,plan.missing,offer)};
}

// Compare just the final step against selling its immediate inputs.
inline FinishValue FinishStep(const Product& p,const Quote& q,int count) {
    if (p.recipe.empty()) return {};
    auto extra=q.gross-q.direct;
    auto times=(Money(count)+p.output-1)/p.output;
    auto work=times*p.seconds;
    return {extra,work,q.direct?double(q.gross)/double(q.direct):0,work?double(extra)/double(work):0};
}

// Compact immutable source data. The web catalogue also uses the unmodified
// item, group and station labels. No article bodies or remote HTML in cache.
inline Json Extract(const Json& doc) {
    auto groups=Json::array(),tags=Json::array(),events=Json::array(),items=Json::array();
    for (const auto& g:doc.at("groups")) groups.push_back({g.at("id"),g.at("name")});
    for (const auto& t:doc.at("tags")) tags.push_back({t.at("id"),t.at("name")});
    for (const auto& e:doc.at("events")) events.push_back({e.at("id"),e.at("first"),e.at("tags")});
    for (const auto& p:doc.at("items")) {
        Json item=Json::array({p.at("itemId"),p.at("price"),p.at("group"),p.at("tags")});
        const auto& r=p.at("recipe");
        if (!r.is_null()) {
            auto inputs=Json::array();
            for (const auto& a:r.at("ingredients")) inputs.push_back({a.at("itemId"),a.at("count")});
            item.push_back({r.at("station"),r.at("seconds"),r.at("output"),std::move(inputs)});
        }
        items.push_back(std::move(item));
    }
    return Json::array({doc.at("percent"),doc.at("firstIncrease"),std::move(groups),
                        std::move(tags),std::move(events),std::move(items)});
}
inline Json Save(const Board& b) {
    auto opening=Json::object(),events=Json::array(),items=Json::array();
    for (auto [id,percent]:b.opening) opening[std::to_string(id)]=percent;
    for (auto& [id,tags]:b.events) events.push_back({id,id==b.first,tags});
    for (auto& [id,p]:b.goods) {
        Json item=Json::array({id,p.price,p.group,p.tags});
        if (!p.recipe.empty()) item.push_back({p.station,p.seconds,p.output,p.recipe});
        items.push_back(std::move(item));
    }
    return Json::array({b.percent,std::move(opening),b.groups,b.tags,std::move(events),std::move(items)});
}

namespace detail {
inline int Number(const Json& j,int upper=999999999) {
    if (!j.is_number_integer() || j<1 || j>upper) return 0;
    return j.get<int>();
}
inline bool Names(Labels& out,const Json& rows) {
    if (!rows.is_array() || rows.empty() || rows.size()>128) return false;
    for (const auto& r:rows) {
        int id=Number(r.at(0));
        auto name=r.at(1).get<Text>();
        if (!id || name.empty() || !Plain(name,120) || !out.emplace(id,std::move(name)).second) return false;
    }
    return true;
}
inline bool Tags(Ids& ids,const Json& rows,const Labels& known) {
    if (!rows.is_array() || rows.size()>32) return false;
    for (const auto& r:rows) {
        int key=Number(r);
        if (!known.contains(key) || std::find(ids.begin(),ids.end(),key)!=ids.end()) return false;
        ids.push_back(key);
    }
    return true;
}
inline bool Visit(const Board& b,int id,int depth,std::map<int,bool>& seen,Ids& order) {
    if (depth>16 || !b.goods.contains(id) || seen.size()>96) return false;
    auto [it,fresh]=seen.emplace(id,false);
    if (!fresh) return it->second;
    for (const auto& pair:b.goods.at(id).recipe)
        if (!Visit(b,pair.first,depth+1,seen,order)) return false;
    it->second=true;
    order.push_back(id);
    return true;
}
inline bool Arrange(Board& b) {
    for (auto& [id,p]:b.goods) {
        std::map<int,bool> seen;
        if (!Visit(b,id,0,seen,p.order)) return false;
        std::reverse(p.order.begin(),p.order.end());
        Quantities demand{{id,1}};
        int total=1;
        for (int item:p.order) {
            const auto& r=b.goods.at(item);
            int times=(demand.at(item)+r.output-1)/r.output;
            for (auto [key,n]:r.recipe) {
                if ((total+=n*times)>10000) return false;
                demand[key]+=n*times;
            }
        }
    }
    return true;
}
} // namespace detail

inline Publication Restore(const Json& doc) try {
    using detail::Number;
    auto b=std::make_shared<Board>();
    b->percent=Number(doc.at(0),500);
    if (!b->percent || !detail::Names(b->groups,doc.at(2)) || !detail::Names(b->tags,doc.at(3))) return {};
    if (!doc.at(4).is_array() || doc.at(4).size()<7 || doc.at(4).size()>128 ||
        !doc.at(5).is_array() || doc.at(5).size()<360 || doc.at(5).size()>4096) return {};
    for (const auto& e:doc.at(4)) {
        int id=Number(e.at(0));
        if (!id || b->events.contains(id) || !detail::Tags(b->events[id],e.at(2),b->tags) ||
            b->events.at(id).empty()) return {};
        if (e.at(1).get<bool>()) {
            if (b->first) return {};
            b->first=id;
        }
    }
    int recipes=0;
    for (const auto& a:doc.at(5)) {
        int id=Number(a.at(0));
        Product p;
        p.price=Number(a.at(1),1000000);
        p.group=Number(a.at(2));
        if (!id || !p.price || !b->groups.contains(p.group) || !detail::Tags(p.tags,a.at(3),b->tags)) return {};
        if (a.size()==5) {
            ++recipes;
            const auto& r=a.at(4);
            p.station=r.at(0).get<Text>();
            p.seconds=Number(r.at(1),86400);
            p.output=Number(r.at(2),1000);
            if (p.station.empty() || !Plain(p.station,180) || !p.seconds || !p.output || !r.at(3).is_array() ||
                r.at(3).empty() || r.at(3).size()>32) return {};
            for (const auto& i:r.at(3)) {
                int key=Number(i.at(0)),amount=Number(i.at(1),1000);
                if (!key || !amount || !p.recipe.emplace(key,amount).second) return {};
            }
        } else if (a.size()!=4) return {};
        if (!b->goods.emplace(id,std::move(p)).second) return {};
    }
    if (recipes<250 || !b->first || !doc.at(1).is_object() || doc.at(1).empty()) return {};
    for (auto& [key,rate]:doc.at(1).items()) {
        int id=library::detail::Positive(key),percent=Number(rate,500);
        if (!percent || !b->goods.contains(id) || key!=std::to_string(id)) return {};
        b->opening[id]=percent;
    }
    if (!detail::Arrange(*b)) return {};
    return b;
} catch (const Json::exception&) {return {};}
} // namespace kibo::web::exchange
