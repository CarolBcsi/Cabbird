#pragma once

#include <array>
#include <string>
#include <string_view>

namespace kibo::web::explore {
enum Layer { All, Kibo, Eggs, Gather, Chest, Discovery, Service, Land };
inline constexpr std::array<std::string_view,8> layers{"all","kibo","egg","item","chest","find","poi","place"};
inline constexpr std::array<std::string_view,7> windows{"any","day","night","roam","boss","fixed","random"};
struct Choice {
    std::string base,layer,kind,when,tile;
    int plane{},area{},start{};
    bool route{};
};
} // namespace kibo::web::explore
