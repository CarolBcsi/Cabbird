#pragma once

#include <algorithm>
#include <chrono>
#include <cstdint>
#include <optional>

namespace cabbird {

// One instance per game-thread callback. Count skipped non-blocking lock
// attempts separately from a period when no callback reached the host.
class PlatformTickTiming {
    using Time = std::chrono::steady_clock::time_point;
    using Duration = std::chrono::steady_clock::duration;

public:
    struct Stall {
        std::int64_t idle_ms, arrival_gap_ms, update_ms;
        std::uint64_t skipped;
    };

    void Skipped(Time arrival) noexcept {
        Arrive(arrival);
        ++skipped_;
    }

    std::optional<Stall> Finished(Time arrival, Time end) noexcept {
        using namespace std::chrono;
        Arrive(arrival);
        const auto idle = last_end_ ? arrival - *last_end_ : Duration{};
        const auto update = end - arrival;
        const auto longest = longest_;
        const auto skips = skipped_;
        // Callback execution is charged to this update, never to the next gap.
        last_end_ = last_seen_ = end;
        skipped_ = 0;
        longest_ = {};
        // A slow frame must not hide a subsequent pause in the frame source.
        const bool gap = idle >= milliseconds(250);
        const bool slow = update >= milliseconds(50);
        const bool report_gap = gap && (!last_gap_ || end - *last_gap_ >= seconds(3));
        const bool report_slow = slow && (!last_slow_ || end - *last_slow_ >= seconds(3));
        // Keep an isolated multi-second freeze visible even if a short
        // hitch has just consumed the normal reporting interval.
        const bool severe = (idle >= seconds(1) || update >= seconds(1)) &&
            (!last_severe_ || end - *last_severe_ >= seconds(3));
        if (!report_gap && !report_slow && !severe) return {};
        if (severe) last_severe_ = end;
        if (gap) last_gap_ = end;
        if (slow) last_slow_ = end;
        return Stall{duration_cast<milliseconds>(idle).count(),
                     duration_cast<milliseconds>(longest).count(),
                     duration_cast<milliseconds>(update).count(), skips};
    }

private:
    void Arrive(Time now) noexcept {
        if (last_seen_) longest_ = (std::max)(longest_, now - *last_seen_);
        last_seen_ = now;
    }

    std::optional<Time> last_end_, last_seen_, last_gap_, last_slow_, last_severe_;
    Duration longest_{};
    std::uint64_t skipped_{};
};

} // namespace cabbird
