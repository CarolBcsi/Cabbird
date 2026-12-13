#pragma once

#include <algorithm>
#include <chrono>
#include <cstdint>

namespace route_capture {

// Count and time limits are independent. The first operation may still start
// after an expensive frame setup so a slow client can make forward progress.
class ScanBudget final {
public:
    using Clock = std::chrono::steady_clock;
    ScanBudget(Clock::time_point start, float milliseconds)
        : deadline_(start + std::chrono::duration_cast<Clock::duration>(
              std::chrono::duration<double, std::milli>(milliseconds))) {}
    bool StartNext(Clock::time_point now) noexcept {
        if (started_ && now >= deadline_) return false;
        started_ = true;
        return true;
    }
private:
    Clock::time_point deadline_;
    bool started_{};
};

// The existing quick-production call has no receipt. Keep its requested
// quantity separate from the increase observed in subsequent bag snapshots.
class CraftTotals final {
public:
    using Clock = std::chrono::steady_clock;
    void Record(std::uint32_t card, int before, int amount, Clock::time_point until) noexcept {
        requested += amount;
        pending_ = {card, before, amount, 0, until};
    }
    void Observe(std::uint32_t card, int have, Clock::time_point now) noexcept {
        if (!pending_.card) return;
        if (now > pending_.until) { CancelObservation(); return; }
        if (card != pending_.card || have <= pending_.before) return;
        const auto gained = std::min(have - pending_.before, pending_.amount);
        if (gained <= pending_.credited) return;
        observed += gained - pending_.credited;
        pending_.credited = gained;
        if (gained == pending_.amount) CancelObservation();
    }
    void CancelObservation() noexcept { pending_ = {}; }
    std::uint64_t requested{}, observed{};
private:
    struct Observation {
        std::uint32_t card{};
        int before{}, amount{}, credited{};
        Clock::time_point until{};
    } pending_;
};

} // namespace route_capture
