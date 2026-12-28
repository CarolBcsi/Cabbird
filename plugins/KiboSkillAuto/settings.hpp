// SPDX-License-Identifier: AGPL-3.0-only
// Original: mayuzumi (#281, 3df2634) | Native C++ port: CarolBicsi
#pragma once
#include "engine.hpp"
#include <nlohmann/json.hpp>
namespace ksa {
inline constexpr auto ConfigId = "kibo-skill-auto-settings";
inline constexpr unsigned ConfigVersion = 1;
struct Settings : Options {
    bool showDebugTab{}, showGuide{};
    int view{};
    std::string filter;
};
inline nlohmann::json Document(const Settings& s) {
    return {{"farmMode",s.farmMode},{"enterMode",s.enterMode},{"dungeonKeyword",s.dungeonKeyword},
        {"dungeonIdOverride",s.dungeonIdOverride},{"excludeWorking",int(s.excludeWorking)},
        {"autoCapture",int(s.autoCapture)},{"autoEvolve",int(s.autoEvolve)},{"autoHatch",int(s.autoHatch)},
        {"captureBall",s.cards.fixed},{"allowedBalls",s.cards.allowed},{"ballList",s.cards.list},
        {"allowDuplicateSpecies",int(s.allowDuplicateSpecies)},{"swapDelay",s.swapDelay},{"spotWaitSeconds",s.spotWaitSeconds},
        {"enterWait",s.enterWait},{"castDelay",s.castDelay},{"exitWait",s.exitWait},
        {"stallLimit",s.stallLimit},{"showDebugTab",int(s.showDebugTab)},{"showGuide",int(s.showGuide)},{"view",s.view},{"filter",s.filter}};
}
inline Settings ParseSettings(std::string_view text) {
    Settings s; const auto j = nlohmann::json::parse(text);
    if (!j.is_object()) throw std::runtime_error("Settings document is not an object");
    auto number = [&](const char* k, auto& v, double lo, double hi) {
        const auto it = j.find(k); if (it == j.end()) return;
        if (!it->is_number() && !it->is_boolean()) throw std::runtime_error("Invalid numeric setting");
        const double n = it->is_boolean() ? (it->get<bool>() ? 1 : 0) : it->get<double>();
        if (!std::isfinite(n)) throw std::runtime_error("Nonfinite setting");
        v = static_cast<std::remove_reference_t<decltype(v)>>(std::clamp(n,lo,hi));
    };
    number("farmMode",s.farmMode,0,1); number("enterMode",s.enterMode,0,3);
    number("dungeonIdOverride",s.dungeonIdOverride,0,2000000000);
    number("excludeWorking",s.excludeWorking,0,1); number("allowDuplicateSpecies",s.allowDuplicateSpecies,0,1);
    for (auto [name,flag] : {std::pair{"autoCapture",&s.autoCapture},{"autoEvolve",&s.autoEvolve},{"autoHatch",&s.autoHatch}}) {
        const auto it = j.find(name);
        *flag = it != j.end() && (it->is_boolean() ? it->get<bool>() : it->is_number_integer() && *it == 1);
    }
    const auto cardNumber = [&](const char* key,std::uint32_t max) {
        const auto it = j.find(key);
        if (it==j.end()) return 0u;
        if (!it->is_number_integer() || *it<0 || *it>max) throw std::runtime_error("Invalid capture card setting");
        return it->get<std::uint32_t>();
    };
    s.cards.fixed = cardNumber("captureBall",99999999);
    s.cards.allowed = cardNumber("allowedBalls",AllCards);
    if (j.contains("ballList")) s.cards.list = j.at("ballList").get<std::string>();
    if (s.cards.list.size()>512) throw std::runtime_error("Capture card list is too long");
    number("spotWaitSeconds",s.spotWaitSeconds,1,60);
    number("swapDelay",s.swapDelay,.05,10); number("enterWait",s.enterWait,.1,20);
    number("castDelay",s.castDelay,.02,10); number("exitWait",s.exitWait,.2,20);
    number("stallLimit",s.stallLimit,1,20); number("showDebugTab",s.showDebugTab,0,1); number("showGuide",s.showGuide,0,1); number("view",s.view,0,4);
    if (j.contains("dungeonKeyword")) s.dungeonKeyword = j.at("dungeonKeyword").get<std::string>();
    if (j.contains("filter")) s.filter = j.at("filter").get<std::string>();
    if (s.dungeonKeyword.size() > 480 || s.filter.size() > 480) throw std::runtime_error("Setting text is too long");
    return s;
}
inline std::string SettingsSchema() {
    nlohmann::json p;
    for (const auto* key : {"farmMode","enterMode","dungeonIdOverride","excludeWorking","allowDuplicateSpecies","stallLimit","showDebugTab","view"})
        p[key] = {{"type","integer"},{"minimum",0},{"maximum",2000000000}};
    for (const auto* key : {"autoCapture","autoEvolve","autoHatch","showGuide"})
        p[key] = {{"type","integer"},{"minimum",0},{"maximum",1}};
    for (const auto* key : {"swapDelay","enterWait","castDelay","exitWait"}) p[key] = {{"type","number"},{"minimum",0},{"maximum",20}};
    for (const auto* key : {"dungeonKeyword","filter"}) p[key] = {{"type","string"},{"maxLength",480}};
    p["spotWaitSeconds"] = {{"type","number"},{"minimum",1},{"maximum",60}};
    p["captureBall"] = {{"type","integer"},{"minimum",0},{"maximum",99999999}};
    p["allowedBalls"] = {{"type","integer"},{"minimum",0},{"maximum",AllCards}};
    p["ballList"] = {{"type","string"},{"maxLength",512}};
    return nlohmann::json{{"type","object"},{"additionalProperties",false},{"properties",p}}.dump();
}
}
