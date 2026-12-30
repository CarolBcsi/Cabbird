#pragma once

#include <array>
#include <string_view>
#include <set>

namespace kibo::web::ratings {
using V=std::string_view;
struct Source {V site,path;int start,count,minRows;};
inline constexpr std::array<Source,5> sources{{
    {"yuan","azur-promilia-wiki/community/tier-list/",1,7,24},
    {"tools","ja/tier-list/",8,2,23},
    {"ale","azur-promilia/characters/tier",10,1,22},
    {"apdb","ja/tier-list",11,1,24},
    {"apcodes","tier-list",12,1,24}
}};
inline constexpr std::array<V,12> authors{
    "叫我棉被","春風滿馬","丸子","帶俠虎","樹池來了","白星去塵","絕不是dd",
    "Promilia Tools · 综合","Promilia Tools · 首领","Project ALE","Azur Promilia DB","Azur Promilia Codes"
};
inline constexpr std::array<V,7> films{"BV1A4ymzKEmY","BV11R17ztEXK","BV1qwySzcEkk",
    "BV13216zAEq2","BV1BgyyzJEmC","BV1QKkYziE1E","BV1REm9z1E1m"};
inline constexpr const Source* Find(V site,V path) {
    for (auto& data:sources) if (site==data.site && path==data.path) return &data;
    return nullptr;
}
inline constexpr const Source& SourceOf(int board) {
    for (auto& data:sources) if (board>=data.start && board<data.start+data.count) return data;
    return sources.front();
}
inline constexpr std::array<V,20> tiers{"T0","T0.5","T1","T1.5","T2","T2.5","T3","T4","SS","S","A","B","C","D",
    "夯","頂級","人上人","NPC","拉完了","—"};
inline constexpr int Level(V mark) {
    for(int i=0;i<int(tiers.size());++i) if (tiers[i]==mark) return i;
    return -1;
}
template<class Guide>
inline bool Valid(const Source& data,const Guide& g) {
    if (int(g.sheets.size())!=data.count) return false;
    for (int i=0;i<data.count;++i) {
        const auto& s=g.sheets[i];
        if (s.name!=authors[data.start-1+i] || s.columns.size()!=3 || s.rows.size()>110 || int(s.rows.size())<data.minRows)
            return false;
        std::set<V> seen,marks;
        int filled=0;
        for (auto& row:s.rows) {
            if (row.size()!=3 || row[0].empty() || row[0].size()>80 || !seen.insert(row[0]).second || Level(row[1])<0) return false;
            if (row[1]!="—") {++filled;marks.insert(row[1]);}
        }
        if (filled<16 || marks.size()<2) return false;
    }
    return true;
}
} // namespace kibo::web::ratings
