// SPDX-License-Identifier: AGPL-3.0-only
#pragma once

#include <cstdint>

namespace easy_rotation {

struct EvadeSample {
    std::uint64_t entity{};
    std::int64_t tick{};
    bool warning{}, witchTime{}, skillBusy{}, evading{};
};

class EvadePolicy {
public:
    bool ShouldCast(const EvadeSample& sample) noexcept {
        if (sample.entity != entity_) {
            entity_ = sample.entity;
            requested_ = false;
            lastCast_ = -20;
        }
        if (!sample.warning) {
            requested_ = false;
            return false;
        }
        return !requested_ && !sample.witchTime && !sample.skillBusy && !sample.evading &&
            sample.tick - lastCast_ >= 20;
    }

    void Requested(std::int64_t tick) noexcept {
        requested_ = true;
        lastCast_ = tick;
    }

    void Reset() noexcept {
        entity_ = 0;
        requested_ = false;
        lastCast_ = -20;
    }

private:
    std::uint64_t entity_{};
    std::int64_t lastCast_{-20};
    bool requested_{};
};

} // namespace easy_rotation
