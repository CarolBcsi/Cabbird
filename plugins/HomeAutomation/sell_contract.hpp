#pragma once

#include <span>

namespace cabbird::plugins::home {
struct SellRequest {
    int itemId{}, guid{}, num{};
};

struct SellBoxItem {
    int exchangeItemId{}, guid{}, num{};
};

inline bool MatchesSellRequest(std::span<const SellBoxItem> items, SellRequest expected) noexcept {
    return expected.itemId > 0 && expected.num > 0 && items.size() == 1 &&
        items.front().exchangeItemId == expected.itemId && items.front().guid == expected.guid &&
        items.front().num == expected.num;
}
} // namespace cabbird::plugins::home
