// SPDX-License-Identifier: AGPL-3.0-only
#pragma once

#include <chrono>
#include <cstdint>
#include <map>
#include <tuple>

namespace cabbird::plugins::extermination {

// The game may publish the special flags after the entity itself. An absent
// read is unknown. A positive mark remains protective for this incarnation.
// Only the game thread observes the table. No live objects are retained.
struct ProtectionCounts {
    int checking{}, missing{}, excluded{};
};

class RarityGuard {
public:
    using Clock = std::chrono::steady_clock;
    using Key = std::tuple<std::uint64_t, std::int32_t, std::int32_t, std::uint32_t, std::int32_t>;

    bool Protect(const Key& key, bool complete, bool marked, Clock::time_point now,
                 float seconds = 1.f, bool* waiting = nullptr) {
        if (waiting) *waiting = false;
        using namespace std::chrono_literals;
        if (now >= nextSweep_) {
            std::erase_if(observed_, [&](const auto& slot) { return now - slot.second.last > 30s; });
            nextSweep_ = now + 5s;
        }
        if (observed_.size() >= 16384 && !observed_.contains(key)) return true;
        auto& state = observed_[key];
        if (now < state.last || now - state.last > 3s) state.readable = false;
        state.last = now;
        state.marked |= marked;
        if (!complete) state.readable = false;
        if (!complete || state.marked) return true;
        if (!state.readable) {
            state.readable = true;
            state.first = now;
        }
        const bool settling = now - state.first < std::chrono::duration<float>{seconds};
        if (waiting) *waiting = settling;
        return settling;
    }

private:
    struct Observation {
        Clock::time_point first{}, last{};
        bool readable{}, marked{};
    };
    std::map<Key, Observation> observed_;
    Clock::time_point nextSweep_{};
};

} // namespace cabbird::plugins::extermination
