#pragma once
#include "atlas_evidence.hpp"

#include <algorithm>
#include <array>
#include <cstdint>
#include <map>
#include <set>
#include <string>
#include <string_view>
#include <vector>

namespace kibo::web::vitals {
using View=std::string_view;
using Text=std::string;
constexpr int Trainable=6,Stats=7,Ranks=9,Critical=4;
inline constexpr std::array<int,Stats> keys{5,1,3,230,7,229,8};
inline constexpr std::array<View,Ranks> grades{"F","E","D","C","B","A","S","SS","SSS"};
using Numbers=std::array<int,Stats>;
using Series=std::array<int,Ranks>;
using Scale=std::array<Series,Trainable>;
struct Record {
    Numbers base{};
    Text name;
    bool operator==(const Record&) const = default;
};
struct Data {
    Text revision,stamp,snapshot;
    std::map<int,Record> units;
    std::set<int> pending;
    std::vector<Numbers> curve;
    Scale rates{};
    bool operator==(const Data&) const = default;
};
inline bool Covers(const Data& next,const Data& old) {
    if (next.stamp<old.stamp || next.curve.size()<old.curve.size() ||
        evidence::Parse(next.revision)<evidence::Parse(old.revision)) return false;
    for (const auto& [id,_]:old.units) if (!next.units.contains(id)) return false;
    for (auto id:old.pending) if (!next.pending.contains(id) && !next.units.contains(id)) return false;
    return true;
}
// Work in integer millionths to round 0.5 to even regardless of the host
// rounding mode. The critical rate is additive and measured in basis points.
inline int Points(int raw,int growth,int rate,bool critical) {
    if (critical) return raw*growth+rate;
    auto n=std::int64_t(raw)*growth*rate;
    auto whole=n/1000000,rem=n%1000000;
    return int(whole+(rem>500000 || (rem==500000 && whole%2)));
}
inline Series Values(const Numbers& raw,const Numbers& growth,const Scale& rates,int attr) {
    Series result{};
    for (int k=0;k<Ranks;++k) result[k]=Points(raw[attr],growth[attr],rates[attr][k],attr==Critical);
    return result;
}
struct Match {
    int distance{};
    std::vector<int> ranks;
};
inline Match Nearest(const Series& computed,int actual) {
    Match m;
    for (int i=0;i<Ranks;++i) {
        auto a=computed[i];
        int difference=actual>a?actual-a:a-actual;
        if (m.ranks.empty() || difference<m.distance) {
            m.ranks.clear();
            m.distance=difference;
        }
        if (difference==m.distance) m.ranks.push_back(i);
    }
    return m;
}
inline Text Print(int n,bool percent) {
    if (!percent) return std::to_string(n);
    return std::to_string(n/100)+"."+char('0'+n/10%10)+char('0'+n%10)+"%";
}
} // namespace kibo::web::vitals
