#pragma once

#include <array>
#include <string>
#include <string_view>

namespace kibo::web::explore {
enum Layer { All, Kibo, Eggs, Gather, Chest, Discovery, Service, Land };
inline constexpr std::array<std::string_view,8> layers{"all","kibo","egg","item","chest","find","poi","place"};
inline constexpr std::array<std::string_view,7> windows{"any","day","night","roam","boss","fixed","random"};
inline bool TripId(std::string_view name) {
    return !name.empty() && name.size()<=60 &&
        name.find_first_not_of("abcdefghijklmnopqrstuvwxyz0123456789-")==name.npos;
}
struct Choice {
    std::string base,layer,kind,when,tile,course;
    int plane{},area{},start{};
    bool route{};
};
} // namespace kibo::web::explore
