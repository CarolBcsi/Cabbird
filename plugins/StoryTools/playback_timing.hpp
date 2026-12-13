#pragma once

#include <cstdint>
#include <optional>

namespace story_extension {
// Game-thread timing for automatic actions. A paused section must settle again on resume.
class PlaybackTiming final {
public:
    void Playing() noexcept {
        playing_ = true;
        ended_.reset();
    }
    void Interrupt() noexcept { ready_.reset(); }
    bool SectionReady(std::uint64_t now, bool changed) noexcept {
        if (changed || !ready_) ready_ = now;
        return now - *ready_ >= 250;
    }
    bool Outside(std::uint64_t now) noexcept {
        Interrupt();
        if (playing_) {
            playing_ = false;
            ended_ = now;
        }
        return !ended_ || now - *ended_ >= 500;
    }
    static bool AllowFallback(std::uint64_t now, std::uint64_t manual_until, bool bulk, bool ready) noexcept {
        return now < manual_until || (bulk && ready);
    }
private:
    bool playing_{};
    std::optional<std::uint64_t> ready_, ended_;
};
} // namespace story_extension
