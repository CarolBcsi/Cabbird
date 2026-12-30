#pragma once
#include <algorithm>
#include <array>
#include <string_view>
#include "atlas_quantity.hpp"

namespace kibo::web::farmplan {
using V=std::string_view;
inline constexpr V path="azur-promilia/farm/kibo-roster";
struct Unit { int id; V jp; int role; };
inline constexpr std::array<Unit,16> units{{
    {500714,"サピーラス",2},{500098,"シーロック",8},{500517,"リンディ",0},
    {500117,"キラミィ",6},{500082,"ライカウモ",1},{500214,"モーニャ",9},
    {500181,"チェシャバット",11},{500024,"キャバード",5},{500044,"ハルシィ",5},
    {500067,"フライリー",5},{500035,"カメレウス",5},{500134,"ガヤック",5},
    {500139,"ルビートル",5},{500213,"グルル",5},{500470,"オータミット",5},
    {500006,"ファイエル",5}
}};
constexpr std::size_t staff=7;
inline constexpr std::array<V,9> goods{"卵","ハチミツ","鱗","ミルク","角・綿毛","火の原石","苔むした土","コア・部品","元素の砂"};
inline constexpr int Index(int id) {
    for (int i=0;i<int(units.size());++i) if (id==units[i].id) return i;
    return -1;
}
using Count=std::array<int,16>;
inline constexpr std::array<int,3> spaces{12,18,36};
inline constexpr Count sample{5,3,2,2,1,1,1,2,2,2,1,1,1,1,1,1};
struct Profile {
    Count base=sample;
    Count x{},y{};
    std::array<int,2> levels{25,100};
};
template<class Guide>
inline bool Decode(const Guide& g,Profile& target) {
    if (g.sheets.size()!=1 || g.sheets.front().rows.size()!=units.size() ||
        g.sheets.front().columns.size()!=7) return false;
    Profile data;
    int pasture=0;
    auto number=[](V text) {
        if (text.empty() || text.size()>3 || text.front()=='0') return -1;
        int v=0;
        for (auto c:text) {if(c<'0' || c>'9')return -1; v=v*10+c-'0';}
        return v;
    };
    for(std::size_t i=0;i<units.size();++i) {
        auto& r=g.sheets.front().rows[i];
        if (r.size()!=7 || r[0]!=units[i].jp || (i>=staff && r[1]!=goods[i-staff]) ||
            (i<staff && r[1]!="作業")) return false;
        data.x[i]=fixed::Score(r[5]);data.y[i]=fixed::Score(r[6]);
        if (data.x[i]<1 || data.x[i]>=10000 || data.y[i]<1 || data.y[i]>=10000) return false;
        data.base[i]=number(r[2]);
        if (data.base[i]<=0 || data.base[i]>12) return false;
        if (i>=staff) pasture+=data.base[i];
        for (int j=0;j<2;++j) {
            int level=number(r[3+j]);
            if (level<1 || level>300 || (i && level!=data.levels[j])) return false;
            data.levels[j]=level;
        }
    }
    if (pasture!=12 || data.levels[0]>=data.levels[1]) return false;
    target=data;
    return true;
}
enum { Size,Focus,Forge,Water,Zone,Start,IndexOwned };
struct Plan {
    Count need{},extra{},gap{};
    int workers{},total{},ready{},available{},missing{};
};
template<class Values>
inline Plan Make(const Profile& p,const Values& v) {
    Plan x;
    x.need=p.base;
    x.need[6]+=v[Forge];
    x.need[1]-=v[Water];
    for (int i=0;i<int(units.size());++i) {
        int& n=x.need[i];
        if (i>=int(staff)) {
            if (v[Focus]) n=(v[Focus]==i-int(staff)+1?spaces[v[Size]]-8:1);
            else if (v[Size]) n=spaces[v[Size]]/9;
        } else x.workers+=n;
        int own=v[IndexOwned+i];
        x.gap[i]=std::max(0,n-own);
        x.extra[i]=std::max(0,own-n);
        x.total+=n; x.available+=own; x.ready+=std::min(n,own); x.missing+=x.gap[i];
    }
    return x;
}
} // namespace kibo::web::farmplan
