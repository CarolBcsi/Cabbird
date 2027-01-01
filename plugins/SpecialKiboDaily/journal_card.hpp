// SPDX-License-Identifier: AGPL-3.0-only
#pragma once
#include <array>
#include <filesystem>
#include <cstdint>
#include <memory>
#include <utility>
#include <vector>
#include <string>
#include <string_view>

namespace skd_export {
struct Portrait {
    unsigned width{},height{};
    std::vector<std::uint32_t> pixels;
};
struct Card {
    std::string title, date, variants, battle, note;
    std::array<std::string,6> stats, labels;
    std::array<std::string,5> names, amounts;
    std::shared_ptr<const Portrait> portrait;
    bool ranking{};
    std::vector<std::pair<std::string,std::string>> additional;
};
bool SaveDailyCard(const std::filesystem::path&, const Card&, std::string_view) noexcept;
} // namespace skd_export
