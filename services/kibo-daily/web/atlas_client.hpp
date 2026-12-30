#pragma once

#include <array>
#include <algorithm>
#include <string_view>

namespace kibo::web::client {
enum Device { PC=1, Android, Phone, Console };
enum Realm { Mainland=1, Japan, Korea, Traditional, SouthEast, America, Europe, Other };
enum Field { Publisher, Hardware, Operating, Processor, Graphics, Memory, Space, Direct, Submit };
enum Rating { Unset, Below, Minimum, Recommended };
struct Requirements {
    int disk, ram, preferred, graphicsApi;
    bool operator==(const Requirements&) const = default;
};
inline constexpr Requirements Reference(int realm,int device) {
    if (device==Console || realm>Traditional) return {};
    if (device==PC) return {realm==Korea?160:realm==Japan?120:121,16,16,realm==Korea?110:111};
    if (device==Phone && realm!=Korea) return {realm==Japan?55:56,0,0,0};
    return {realm==Japan || realm==Korea?55:56,6,8,0};
}
inline constexpr auto Article="news/azur-promilia-pre-download-system-requirements/";
inline constexpr auto Specifications="tools/pc-spec-check";
inline constexpr auto Korean="azurpromilia/guides/pc-guide/";
inline constexpr bool Known(std::string_view host,std::string_view path) {
    return (host=="dex" && path==Article) || (host=="apcodes" && path==Specifications) ||
        (host=="meta" && path==Korean);
}
inline constexpr int Server(std::string_view host) {
    return host=="meta"?Korea:host=="dex"?Japan:Mainland;
}
inline constexpr std::array<std::string_view,3> Names{"Windows","Android","iOS"};
template<class Sheet>
inline constexpr Requirements Read(const Sheet& sheet,int i) {
    auto number=[](const auto& s) {
        int n=0;
        if (s=="—") return 0;
        if (s.size()>4) return -1;
        for (char c:s) {
            if (c<'0' || c>'9') return -1;
            n=n*10+(c-'0');
        }
        return n;
    };
    if (i<1 || i>3 || sheet.rows.size()!=3 || sheet.rows[i-1].size()!=4 ||
        sheet.rows[i-1][0]!=Names[i-1]) return {};
    const auto& row=sheet.rows[i-1];
    return {number(row[1]),number(row[2]),number(row[3]),0};
}
template<class Guide>
inline constexpr bool Shape(int realm,const Guide& g) {
    if (g.sheets.size()!=1 || g.sheets[0].name!="安装条件" || g.sheets[0].columns.size()!=4) return false;
    for (int i=1;i<=3;++i) {
        auto r=Read(g.sheets.front(),i);
        int low=i==PC?60:20,high=i==PC?500:200;
        if (r.disk<low || r.disk>high || r.preferred<r.ram ||
            ((i==Phone && realm!=Korea)?(r.preferred || r.ram):(r.ram<4 || r.preferred>128))) return false;
    }
    return true;
}
struct Assessment {
    std::array<Rating,Submit> checks{};
    Rating overall=Unset;
    int extraSpace=0,extraMemory=0;
};
// User-specified hardware tiers are independent of measured performance. No
// benchmark, agent string or device identifier is collected.
template<class Values>
inline constexpr Assessment Check(Requirements r,const Values& v) {
    Assessment a;
    if (!r.disk || v[Publisher]>Traditional || v[Hardware]==Console) return a;
    auto mark=[&](int at,int low,int better) {
        int n=v[at];
        a.checks[at]=!n?Unset:n<low?Below:n<better?Minimum:Recommended;
    };
    mark(Operating,2,2);
    mark(Processor,2,3);
    if (v[Hardware]==PC) {
        mark(Graphics,2,3);
        mark(Direct,r.graphicsApi>=111?3:2,r.graphicsApi>=111?3:2);
    }
    if (r.ram) {
        mark(Memory,r.ram,r.preferred);
        if (v[Memory]) a.extraMemory=std::max(0,r.ram-v[Memory]);
    }
    mark(Space,r.disk,r.disk);
    if (v[Space]) a.extraSpace=std::max(0,r.disk-v[Space]);
    a.overall=Recommended;
    for (int i=Operating;i<Submit;++i) {
        if ((i==Graphics || i==Direct) && v[Hardware]!=PC) continue;
        if (i==Memory && !r.ram) continue;
        auto grade=a.checks[i];
        if (grade==Below) {a.overall=Below;break;}
        a.overall=std::min(a.overall,grade);
    }
    return a;
}
} // namespace kibo::web::client
