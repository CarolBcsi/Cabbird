#pragma once

#include <chrono>
#include <cstdint>
#include <span>
#include <vector>

namespace cabbird::plugins::home {
// An intercepted OnOpen may leave an empty reward page in the UI stack.
// Only a confirmed settlement can authorize closing a page from its request interval.
struct SellRewardPage {
    using Clock = std::chrono::steady_clock;
    const char* name;
    std::uint64_t before{};
    bool eligible{};
    Clock::time_point until{};

    void Begin(std::uint64_t suppressed, bool alreadyOpen) {
        before = suppressed;
        eligible = !alreadyOpen;
        until = {};
    }
    void Confirm(std::uint64_t suppressed, Clock::time_point now) {
        if (eligible && suppressed != before) {
            before = suppressed;
            until = now + std::chrono::seconds(5);
        }
        eligible = false;
    }
    bool Pending(Clock::time_point now) const { return now < until; }
    bool ShouldClose(std::uint64_t suppressed, Clock::time_point now, bool showing, bool opening) {
        if (!Pending(now)) return false;
        if (suppressed == before && !showing && opening) return false;
        until = {};
        return suppressed == before && showing;
    }
};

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

inline bool MatchesSellBatch(std::span<const SellBoxItem> items,
                             std::span<const SellRequest> expected) {
    if (items.size() != expected.size()) return false;
    std::vector<bool> matched(items.size());
    for (const auto& request : expected) {
        bool found{};
        for (std::size_t i = 0; i < items.size(); ++i) {
            if (matched[i]) continue;
            const auto& item = items[i];
            if (item.exchangeItemId == request.itemId && item.guid == request.guid && item.num == request.num) {
                matched[i] = true;
                found = true;
                break;
            }
        }
        if (!found) return false;
    }
    return true;
}
} // namespace cabbird::plugins::home
