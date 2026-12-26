#pragma once

#include <cstddef>
#include <cstdint>
#include <exception>
#include <utility>
#include <limits>

namespace cabbird::plugins::home_pacing {

// Traverse the existing preparation list one cold operation per Game update.
// Every item still gets a turn after a failure. Never retain any callback or
// borrowed runtime object across updates.
class PreparationBatch {
public:
    bool Pending() const noexcept { return next_ != 0; }
    void Reset() noexcept { next_ = 0; first_ = nullptr; }

    template<class Visit, class Prepare>
    void Step(Visit visit, Prepare prepare) {
        std::size_t position{};
        bool attempted{};
        visit([&](auto& item) {
            if (position++ < next_ || attempted) return;
            ++next_;
            attempted = !item.Live();
            try { prepare(item); }
            catch (...) { if (!first_) first_ = std::current_exception(); }
        });
        if (next_ == position) {
            next_ = 0;
            if (auto error = std::exchange(first_, nullptr)) std::rethrow_exception(error);
        }
    }

private:
    std::size_t next_{};
    std::exception_ptr first_;
};

// Crops and ranch rewards accumulate over minutes. Batch automatic claims once a minute
// instead of sending another small group whenever the 400 ms home tick comes around.
constexpr std::uint64_t kAutoHarvestPeriodMs = 60'000;
constexpr std::uint64_t kAutoRanchPeriodMs = 60'000;
constexpr std::uint64_t kAutoRanchInitialDelayMs = 5'000;
constexpr std::uint64_t kOverflowRetryMs = 250;
constexpr std::size_t kAutoHarvestWave = 24;
constexpr std::size_t kAutoRanchWave = 16;

// The manual buttons bypass the timer, but still postpone the next automatic wave.
// A capped wave defers only briefly until its remaining items have been sent. Disabling an
// automatic action deliberately retains its cooldown, so toggling it cannot flush extra waves.
class WaveTimer {
public:
    [[nodiscard]] bool Due(std::uint64_t now) const noexcept { return !scheduled_ || now >= next_; }
    [[nodiscard]] bool Due(std::uint64_t now, bool manual) const noexcept { return manual || Due(now); }
    [[nodiscard]] bool Scheduled() const noexcept { return scheduled_; }
    void Sent(std::uint64_t now, std::uint64_t periodMs) noexcept { Schedule(now, periodMs); }
    void Defer(std::uint64_t now, std::uint64_t delayMs) noexcept { Schedule(now, delayMs); }
    void Finish(std::uint64_t now, std::uint64_t periodMs, bool overflow) noexcept {
        Schedule(now, overflow ? kOverflowRetryMs : periodMs);
    }
    void Reset() noexcept { next_ = 0; scheduled_ = false; }

private:
    static constexpr std::uint64_t SaturatingAdd(std::uint64_t a, std::uint64_t b) noexcept {
        return a > std::numeric_limits<std::uint64_t>::max() - b
            ? std::numeric_limits<std::uint64_t>::max() : a + b;
    }
    void Schedule(std::uint64_t now, std::uint64_t delayMs) noexcept {
        next_ = SaturatingAdd(now, delayMs);
        scheduled_ = true;
    }
    std::uint64_t next_{};
    bool scheduled_{};
};

} // namespace cabbird::plugins::home_pacing
