#pragma once

#include "atlas_journey.hpp"

namespace kibo::web::workshop {

using library::Json;
using library::Text;
using library::View;
using library::Item;
using library::Gear;
inline constexpr auto gearUrl="https://azuprohub.com/zh-cn/equipment/";
inline constexpr auto supplyUrl="https://azuprohub.com/zh-cn/items/";
inline constexpr auto media="https://img.azuprohub.com";
inline constexpr std::array<View,5> ranks{"传奇","史诗","精良","进阶","新手"};

// Each equipment record points to one of the published progressions. Keep
// the exact printed values, including variable caps and decimal precision.
using Levels=std::vector<std::vector<Text>>;
struct Track {
    std::array<Levels,ranks.size()> grade;
};
struct GearDetail {
    Text set,art;
    std::vector<Text> labels;
    std::size_t track{};
};
struct Bench {
    std::vector<Track> tracks;
    std::map<int,GearDetail> gear;
    std::map<Text,std::vector<Text>,std::less<>> bonuses;
};
struct Stock {
    library::Shelf pages;
    std::map<Text,std::set<Text>,std::less<>> tags;
    std::shared_ptr<const Bench> bench;
    // Save only public fields needed to reconstruct the joins after a
    // reference update. A cached name match is never an enduring game ID.
    std::array<std::shared_ptr<const Json>,2> cache;
    bool Ready() const {return pages[Gear] && pages[Item] && bench;}
};
inline Text Article(bool gear,View key) {
    return Text(gear?gearUrl:supplyUrl)+"#catalog-"+Text(key);
}
} // namespace kibo::web::workshop
