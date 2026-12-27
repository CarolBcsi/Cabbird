// SPDX-License-Identifier: AGPL-3.0-only
// Star-knot card selection from PR #353, native JP inventory integration by CarolBicsi
#pragma once
#include <algorithm>
#include <array>
#include <charconv>
#include <cstdint>
#include <string>
#include <string_view>

namespace ksa {
// JP common_item, type 410. The bit order is the upstream allowedBalls setting.
inline constexpr std::array<std::uint32_t,10> CardIds{
    1000001,1000002,1000003,1000004,1000005,1000006,1000007,1000008,1000009,1000091};
inline constexpr auto AllCards = (1u << CardIds.size()) - 1;
using CardStock = std::array<int,CardIds.size()>;

struct CaptureCards {
    std::uint32_t fixed{}, allowed{};
    std::string list;

    // An invalid or half-typed list must never turn into permission to use every card.
    std::uint32_t Mask() const {
        if (list.empty()) return allowed ? allowed : AllCards;
        std::string_view rest(list);
        std::uint32_t mask{};
        constexpr std::string_view separators = ",; \t\r\n";
        while (!rest.empty()) {
            const auto start = rest.find_first_not_of(separators);
            if (start == rest.npos) break;
            rest.remove_prefix(start);
            const auto token = rest.substr(0,rest.find_first_of(separators));
            std::uint32_t id{};
            const auto end = token.data() + token.size();
            const auto parsed = std::from_chars(token.data(),end,id);
            const auto it = std::find(CardIds.begin(),CardIds.end(),id);
            if (parsed.ec != std::errc{} || parsed.ptr != end || it == CardIds.end()) return 0;
            mask |= 1u << (it-CardIds.begin());
            rest.remove_prefix(token.size());
        }
        return mask;
    }
    std::uint32_t Pick(std::uint32_t current,const CardStock& stock) const {
        const auto mask = fixed ? AllCards : Mask();
        std::uint32_t best{};
        int count{};
        for (std::size_t i=0; i<CardIds.size(); ++i) {
            if (!(mask & (1u<<i)) || stock[i]<=0) continue;
            if (fixed && CardIds[i]!=fixed) continue;
            if (CardIds[i]==current) return current;
            if (stock[i]>count) { best=CardIds[i]; count=stock[i]; }
        }
        return best;
    }
};
} // namespace ksa
