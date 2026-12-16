// SPDX-License-Identifier: AGPL-3.0-only
#pragma once
#include <cstdint>

namespace damage_stats {
constexpr bool IsAlternate(unsigned form) { return form==1 || form==3; }
constexpr bool IsShiny(unsigned form) { return form==2 || form==3 || form==5; }
constexpr bool IsStarlit(unsigned form) { return form==4 || form==5; }

// The protocol reports a single special type. The illustration index and
// rainbow material are independent fields, not two ranges of a shared ID.
// Keep the raw special type in the archive and combine only for display.
struct KiboColors {
    unsigned alternate{}, material{};
    bool operator==(const KiboColors&) const = default;

    static constexpr KiboColors From(unsigned special,std::uint64_t color,std::uint64_t star) {
        if (!IsAlternate(special) && !IsStarlit(special)) return {};
        return {color>=1 && color<=3 ? static_cast<unsigned>(color) : 0,
                star>=1001 && star<=1015 ? static_cast<unsigned>(star) : 0};
    }
    constexpr bool Alternate(unsigned special) const {
        return IsAlternate(special) || (IsStarlit(special) && alternate!=0);
    }
    constexpr bool Combined(unsigned special) const {
        return Alternate(special) && (IsStarlit(special) || material!=0);
    }
    constexpr unsigned Effects(unsigned special) const {
        return IsAlternate(special) && material ? (IsShiny(special) ? 5u : 4u) : special;
    }
};
}
