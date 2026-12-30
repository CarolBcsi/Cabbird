#pragma once
#include <array>
#include <map>
#include <set>
#include <string>
#include <string_view>

namespace kibo::web::marks {
using View=std::string_view;
using Text=std::string;
struct Element {
    View key,cn,ja;
    int id,lesson;
};
inline constexpr std::array<Element,9> list{{
    {"fire","火","火",1,6001},{"water","水","水",6,6101},{"ice","冰","氷",5,6201},
    {"wind","风","風",2,6301},{"wood","木","木",4,6401},{"earth","地","地",3,6501},
    {"lightning","雷","雷",7,6601},{"light","光","光",8,6701},{"dark","暗","闇",9,6801}
}};
inline constexpr const Element* Find(int id) {
    for (auto& e:list) if (e.id==id) return &e;
    return nullptr;
}
inline constexpr std::array<View,4> locales{"zh-CN","zh-TW","ja","en"};
inline constexpr int Section(View path) {
    if (path=="zh-cn/tools/element-matchups/") return 4;
    if (path=="zh-cn/tools/elemental-marks/") return 0;
    if (path=="zh-tw/tools/elemental-marks/") return 1;
    if (path=="ja/tools/elemental-marks/") return 2;
    if (path=="en/tools/elemental-marks/") return 3;
    return -1;
}
struct Index {
    std::array<std::map<int,Text>,4> terms{};
    std::map<int,std::map<int,int>> relations;
    std::map<int,std::set<int>> providers,consumers,companions,spenders;
    std::map<int,std::set<int>> marksByMember;
    std::map<int,Text> caveats;
    std::set<int> repeated;
};
} // namespace kibo::web::marks
