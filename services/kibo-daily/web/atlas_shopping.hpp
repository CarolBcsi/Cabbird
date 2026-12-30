#pragma once

#include <chrono>
#include <cstdint>
#include <memory>
#include <string>
#include <vector>

namespace kibo::web::shopping {
using Text=std::string;
using Stamp=std::int64_t;
struct Batch {
    int shop{},count{};
    Text title;
};
struct Slot {
    int cycle{},id{},pack{},limit{},level{},price{};
    Text key,path,name,store,currency;
};
struct Catalogue {
    int edition{},hour{},weekday{},monthday{};
    Stamp firstSkip{},checked{};
    Text bundle,bonusPath,bonusName;
    int bonusStock{};
    std::vector<Batch> daily;
    std::vector<Slot> offers;
};
using Snapshot=std::shared_ptr<const Catalogue>;
struct Period {
    int next{}; // date of the next reset in the publication's time zone
    Stamp seconds{};
};
inline Period Boundary(const Catalogue& book,int cycle,Stamp now) {
    using namespace std::chrono;
    // Public CN schedule only. Use the reset instant as the identity of each list.
    const auto offset=hours{8}-hours{book.hour};
    auto local=sys_seconds{seconds{now}}+offset;
    auto start=floor<days>(local);
    auto next=start+days{1};
    if (cycle==1) {
        auto d=weekday{start}.iso_encoding();
        next=start+days{(int(book.weekday)+6-int(d))%7+1};
    } else if (cycle==2) {
        year_month_day ymd{start};
        auto mark=ymd.year()/ymd.month()/day{unsigned(book.monthday)};
        if (sys_days(mark)<=start) mark+=months{1};
        if (book.firstSkip && sys_days(mark)==floor<days>(sys_seconds{seconds{book.firstSkip}}+offset))
            mark+=months{1};
        next=sys_days{mark};
    }
    year_month_day end{next};
    return {int(end.year())*10000+int(unsigned(end.month()))*100+int(unsigned(end.day())),(next-local).count()};
}
} // namespace kibo::web::shopping
