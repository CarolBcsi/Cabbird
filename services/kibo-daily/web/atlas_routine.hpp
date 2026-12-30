#pragma once
#include <algorithm>
#include <array>
#include <chrono>
#include <cstdint>
#include <map>
#include <string>
#include <string_view>
#include <vector>

namespace kibo::web::routine {
using View=std::string_view;
using Text=std::string;
struct Edition {View dir,language,html,name;};
inline constexpr std::array editions{
    Edition{"zh-tw/","tw","zh-Hant","繁體中文"}, Edition{"ja/","ja","ja","日本語"},
    Edition{"","en","en","English"}, Edition{"ko/","ko","ko","한국어"},
    Edition{"fr/","fr","fr","Français"}, Edition{"es/","es","es","Español"},
    Edition{"pt/","pt","pt-BR","Português"}, Edition{"id/","id","id","Indonesia"},
    Edition{"vi/","vi","vi","Tiếng Việt"}
};
inline constexpr int Planner=9,Checker=10;
inline constexpr View article="guides/daily-weekly-checklist/";
inline constexpr View weekly="azur-promilia/tools/daily-weekly-checker";
inline constexpr int Index(View site,View path) {
    if (site=="ale" && path==weekly) return Checker;
    if (site=="tools" && (path=="daily-planner/" || path=="zh-tw/daily-planner/" ||
        path=="ja/daily-planner/" || path=="ko/daily-planner/")) return Planner;
    if (site=="dex" && path.ends_with(article)) {
        auto prefix=path.substr(0,path.size()-article.size());
        for (int i=0;i<Planner;++i) if (prefix==editions[i].dir) return i;
    }
    return -1;
}
// Time is measured from the current minute. A known partial tick is
// accounted for only if there is space to regenerate after spending.
struct Tide {
    int targetMinutes{},fullMinutes{},gain{},wasted{},returned{},leave{},spend{},ticks{};
};
inline constexpr Tide Recover(int have,int cap,int rate,int goal,int away,int residual) {
    auto gap=rate-std::clamp(residual,0,rate-1);
    auto wait=[&](int n){return n<=have ? 0 : n>cap ? -1 : (n-have-1)*rate+gap;};
    int ticks=away<gap?0:1+(away-gap)/rate;
    int gain=std::min(ticks,std::max(0,cap-have));
    int leave=std::max(0,cap-ticks);
    return {wait(goal),wait(cap),gain,ticks-gain,have+gain,leave,std::max(0,have-leave),ticks};
}
struct Reset {
    std::int64_t day,week;
    int today,weekday,toDaily,toWeekly;
};
inline constexpr Reset Calendar(std::int64_t utcSeconds,int zone,int refresh) {
    using namespace std::chrono;
    auto local=sys_seconds{seconds{utcSeconds}}+hours{zone};
    auto midnight=floor<days>(local);
    auto date=floor<days>(local-hours{refresh});
    int dow=int(weekday{date}.iso_encoding());
    int tod=int(duration_cast<minutes>(local-midnight).count());
    auto monday=date-days{dow-1};
    auto remaining=[&](auto next){return int(ceil<minutes>(next+hours{refresh}-local).count());};
    return {date.time_since_epoch().count(),monday.time_since_epoch().count(),tod,dow,
        remaining(date+days{1}),remaining(monday+days{7})};
}
// A stable table key is shared by every language. Numeric separators
// differ between publishers. Accept only complete integer groups.
inline int Units(View raw) {
    int value=0,width=0;
    char grouping=0;
    for (char c:raw) {
        if (c>='0' && c<='9') {
            if (value>9999999) return -1;
            value=value*10+(c-'0');++width;
        } else if ((c==',' || c=='.' || c==' ') && width>=1 && width<=3 &&
            (!grouping || (grouping==c && width==3))) {
            grouping=c;width=0;
        } else return -1;
    }
    return width && (!grouping || width==3)?value:-1;
}
using Row=std::vector<Text>;
using Table=std::vector<Row>;
struct Guide {
    std::array<Table,11> sections;
};
struct Rules {
    int cap=300,rate=6,daily=40,weekly=140,keyLimit=10,keyGain=5,visits=3,fee=40,
        weekLimit=12000,dayXp=550,weekXp=1200,resetJst=5,resetCn=4;
    bool ale{},tools{};
};
struct Book {
    std::map<int,Guide> sheets;
    Rules rules;
    int altCap{},altRate{};
};
inline constexpr int columns[]{3,3,5,2,2,2,2,5,2,2,2};
inline constexpr int minimum[]{3,5,3,11,5,9,5,6,11,1,1};
static_assert(Recover(210,300,6,240,720,0).spend==30);
static_assert(Recover(210,300,6,240,720,4).targetMinutes==176);
static_assert(Recover(400,300,6,440,720,0).returned==400);
static_assert(Calendar(0,8,4).today==480);
// Store only structured task and reward cells. The first two publisher
// tables overlap the regional clock and the detailed task register.
inline Row Cells(View row) {
    Row result;
    while (true) {
        auto n=row.find('|');
        auto item=row.substr(0,n);
        if (item.empty() || result.size()>=5) return {};
        result.emplace_back(item);
        if (n==View::npos) return result;
        row.remove_prefix(n+1);
    }
}
inline bool Decode(int section,const std::vector<std::pair<Text,Text>>& fields,Guide& out) {
    if (section<0 || section>=Planner || fields.size()>180) return false;
    std::size_t i=0;
    for (int group=2;group<=10;++group) {
        auto& t=out.sections[group];
        int previous=0;
        while (i<fields.size() && fields[i].first==std::to_string(group)+"."+std::to_string(t.size())) {
            auto row=Cells(fields[i++].second);
            if (int(row.size())!=columns[group] || t.size()>60) return false;
            if (!t.empty()) {
                if (group==2 || group==3 || group==5 || group>=8) {
                    auto n=Units(row[group==2?2:1]);
                    if (n<1 || n>(group<8?2000:100000)) return false;
                } else {
                    auto threshold=Units(row[0]);
                    if (threshold<=previous || threshold>1000) return false;
                    previous=threshold;
                    if (group==7 && (Units(row[1])<1 || Units(row[2])<0 || Units(row[4])<0)) return false;
                }
            }
            t.push_back(std::move(row));
        }
        if (t.size()<=std::size_t(minimum[group]) || ((group==4 || group==6) && previous<100)) return false;
    }
    return i==fields.size();
}
inline bool Parameters(int section,const std::vector<std::pair<Text,Text>>& values,Rules& rules) {
    if (section!=Checker && section!=Planner) return false;
    int* targets[]={&rules.cap,&rules.rate,&rules.resetCn};
    int* weeklyRules[]={&rules.cap,&rules.rate,&rules.daily,&rules.weekly,&rules.keyLimit,
        &rules.keyGain,&rules.visits,&rules.fee,&rules.weekLimit,&rules.dayXp,&rules.weekXp,&rules.resetJst};
    constexpr int maximum[]{2000,60,1000,5000,500,500,100,1000,1000000,90000,90000,23};
    constexpr View keys[]{"cap","step","daily","weekly","limit","gain","visits","fee","weekXpLimit","dayXp","weekXp","reset"};
    const bool simple=section==Planner;
    if (values.size()!=(simple?std::size(targets):std::size(weeklyRules))) return false;
    for (std::size_t i=0;i<values.size();++i) {
        auto index=simple && i==2?11:i;
        int n=Units(values[i].second);
        if (values[i].first!=keys[index] || n<(index==11?0:1) || n>maximum[index]) return false;
        *(simple?targets[i]:weeklyRules[i])=n;
    }
    return simple || (rules.keyGain<=rules.keyLimit && rules.weekXp<=rules.weekLimit);
}
} // namespace kibo::web::routine
