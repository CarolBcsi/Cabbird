// SPDX-License-Identifier: AGPL-3.0-only
#pragma once

#include <cstdint>
#include <algorithm>
#include <cmath>
#include <optional>
#include <span>

namespace easy_rotation {

struct Position { double x{}, y{}, z{}; };

struct TimelineHit { int from{}, to{}; bool red{}, yellow{}; };

inline bool NextHitCanBeBlocked(std::span<const TimelineHit> hits, int frame, int castAt) noexcept {
    if (frame < 0) return false;
    for (const auto& hit : hits) {
        if (frame > std::max(hit.from, hit.to)) continue;
        if (hit.red) return false;
        return frame < hit.from || (castAt >= 0 && hit.from <= castAt + 30);
    }
    return false;
}

inline double Distance(Position a, Position b) noexcept {
    const auto x = a.x - b.x, y = a.y - b.y, z = a.z - b.z;
    return std::sqrt(x * x + y * y + z * z);
}

inline std::optional<double> ApproachTicks(Position before, Position now, Position hero,
    double elapsed, double reach) noexcept {
    if (!(elapsed > 0) || !(reach > 0)) return std::nullopt;
    const Position velocity{(now.x - before.x) / elapsed, (now.y - before.y) / elapsed,
        (now.z - before.z) / elapsed};
    const Position relative{now.x - hero.x, now.y - hero.y, now.z - hero.z};
    const double speed2 = velocity.x * velocity.x + velocity.y * velocity.y + velocity.z * velocity.z;
    if (speed2 <= 1e-6) return std::nullopt;
    const double closest = -(relative.x * velocity.x + relative.y * velocity.y + relative.z * velocity.z) / speed2;
    if (closest <= 0) return std::nullopt;
    const Position point{now.x + velocity.x * closest, now.y + velocity.y * closest,
        now.z + velocity.z * closest};
    const double miss = Distance(point, hero);
    if (miss > reach) return std::nullopt;
    return std::max(0.0, closest - std::sqrt(reach * reach - miss * miss) / std::sqrt(speed2));
}

enum class MarkerKind { Circle, Rectangle, Unknown };
struct MarkerShape {
    MarkerKind kind{MarkerKind::Unknown};
    Position center, forward;
    double radius{}, angle{}, width{}, height{};
};

inline bool Covers(const MarkerShape& shape, Position hero) noexcept {
    const double dx = hero.x - shape.center.x, dz = hero.z - shape.center.z;
    const double distance = std::hypot(dx, dz);
    const double length = std::hypot(shape.forward.x, shape.forward.z);
    const double fx = length > 1e-4 ? shape.forward.x / length : 0;
    const double fz = length > 1e-4 ? shape.forward.z / length : 1;
    const double along = dx * fx + dz * fz;
    const double across = dx * fz - dz * fx;
    if (shape.kind == MarkerKind::Circle) {
        if (shape.radius <= 0 || distance > shape.radius + 0.5) return false;
        if (shape.angle <= 0 || shape.angle >= 360 || distance < 0.5) return true;
        return std::atan2(std::abs(across), along) * 180.0 / 3.14159265358979323846 <= shape.angle + 10;
    }
    if (shape.kind == MarkerKind::Rectangle) {
        if (shape.width <= 0 || shape.height <= 0) return true;
        return std::abs(along) <= shape.height + 0.5 && std::abs(across) <= shape.width / 2 + 0.5;
    }
    return true;
}

struct EvadeSample {
    std::uint64_t entity{};
    std::int64_t tick{};
    bool warning{}, witchTime{}, skillBusy{}, evading{};
    int perfectWindow{};
};

class EvadePolicy {
public:
    bool ShouldCast(const EvadeSample& sample) noexcept {
        if (sample.entity != entity_) {
            entity_ = sample.entity;
            requested_ = false;
            observedWitchTime_ = false;
            lastCast_ = -20;
            areaActive_ = false;
            heldAreaUntil_ = -1;
            hasCast_ = false;
        }
        if (areaActive_ && !sample.warning) {
            if (observedWitchTime_ && !requested_) heldAreaUntil_ = sample.tick + 15;
            requested_ = false;
            observedWitchTime_ = false;
        }
        if (sample.warning && !areaActive_) {
            requested_ = hasCast_ && sample.tick - lastCast_ <= sample.perfectWindow;
            heldAreaUntil_ = -1;
        }
        areaActive_ = sample.warning;
        if (sample.warning && sample.witchTime) observedWitchTime_ = true;
        else if (sample.warning && observedWitchTime_) {
            observedWitchTime_ = false;
        }
        if (heldAreaUntil_ >= 0 && sample.tick > heldAreaUntil_) heldAreaUntil_ = -1;
        const bool due = sample.warning || heldAreaUntil_ >= sample.tick;
        const int gap = sample.warning ? sample.perfectWindow + 1 : 20;
        return due && !requested_ && !sample.witchTime && !sample.skillBusy && !sample.evading &&
            sample.tick - lastCast_ >= gap;
    }

    void Requested(std::int64_t tick) noexcept {
        requested_ = true;
        lastCast_ = tick;
        hasCast_ = true;
        heldAreaUntil_ = -1;
    }

    void Reset() noexcept {
        entity_ = 0;
        requested_ = false;
        observedWitchTime_ = false;
        lastCast_ = -20;
        areaActive_ = false;
        heldAreaUntil_ = -1;
        hasCast_ = false;
    }

private:
    std::uint64_t entity_{};
    std::int64_t lastCast_{-20};
    std::int64_t heldAreaUntil_{-1};
    bool requested_{};
    bool observedWitchTime_{};
    bool areaActive_{};
    bool hasCast_{};
};

} // namespace easy_rotation
