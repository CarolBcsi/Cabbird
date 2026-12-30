#pragma once
#include <algorithm>
#include <array>
#include <cstdint>
#include <string>
#include <string_view>

namespace kibo::web::island {
using V=std::string_view;
enum Topic {
    Tasks=1,Encounters,Places,Rewards,Extras,Events,Pools,Banners,Spirits,Characters,Skills,Creatures,
    Styles,Bundles,Updates,Count
};
struct Label {V key,cn,tw,ja,link;};
inline constexpr std::array<Label,Count> topics{{
    {"","","","",""},
    {"requirements","任务交付","任務交付","納品リスト","item"},
    {"encounters","任务遭遇","任務遭遇","任務の遭遇","enemy"},
    {"places","文明与地点","文明與地點","文明・地域","map"},
    {"rewards","公测奖励","公測獎勵","リリース報酬","pull"},
    {"extras","重复观测","重複觀測","重複報酬","drawlog"},
    {"events","活动与赠礼","活動與贈禮","イベント","routine"},
    {"pools","观测概率","觀測機率","ガチャ確率","observe"},
    {"banners","限定观测","限定觀測","期間限定","pull"},
    {"spirits","灵子","靈子","アニマ","soul"},
    {"characters","角色","角色","キャラクター","hero"},
    {"skills","技能与定弦","技能與定弦","スキル","train"},
    {"kibo","奇波","奇波","キボ","kibo"},
    {"styles","装扮与宿舍","裝扮與宿舍","衣装・宿舎","hero"},
    {"bundles","限时礼包","限時禮包","期間限定パック","shops"},
    {"updates","玩法更新","玩法更新","変更点","routine"}
}};
inline constexpr int Section(V path) {
    if (!path.starts_with("azur-promilia/")) return 0;
    path.remove_prefix(V("azur-promilia/").size());
    auto key=path.substr(0,path.find('/'));
    for (int i=1;i<Count;++i) if (topics[i].key==key) return i;
    return 0;
}
inline constexpr std::array<V,4> currencies{"秘虹晶總計","純粹憶痕總計","璀璨憶痕總計","析光憶痕總計"};
inline constexpr std::array<V,7> groups{"","永久可取","限時獎勵","登入就送","三星","四星","五星"};
inline constexpr int Amount(V part) {
    if (part.ends_with(" 個")) part.remove_suffix(V(" 個").size());
    if (part.empty() || part.size()>11) return -1;
    int n=0,width=0;
    bool separated=false;
    for (char c:part) {
        if (c==',') {
            if (!width || width>3 || (separated && width!=3)) return -1;
            width=0;separated=true;
        } else {
            if (c<'0' || c>'9' || n>9999999) return -1;
            n=10*n+c-'0';++width;
        }
    }
    return separated && width!=3?-1:n;
}
template<class Note>
inline V Field(const Note& note,V name) {
    for (auto& [key,value]:note.fields) if (key==name) return value;
    return {};
}
inline int Middle(int n) {return std::clamp(n-1,0,6);}
struct Extra {
    std::int64_t total{};
    int first{},middle{},last{};
    bool valid{};
};
template<class Note>
inline Extra Gain(const Note& n,int before,int more) {
    int first=Amount(Field(n,"首次取得")),middle=Amount(Field(n,"第 2～7 次每次")),last=Amount(Field(n,"第 8 次起每次"));
    if (first<0 || middle<0 || last<0 || before<0 || more<0 || before>999999 || more>999999) return {};
    int a=(before==0 && more>0),b=Middle(before+more)-Middle(before),c=more-a-b;
    return {std::int64_t(a)*first+std::int64_t(b)*middle+std::int64_t(c)*last,a,b,c,true};
}
} // namespace kibo::web::island
