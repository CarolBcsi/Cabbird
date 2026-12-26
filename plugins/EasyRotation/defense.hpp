// SPDX-License-Identifier: AGPL-3.0-only
#pragma once

#include <cstdint>
#include <algorithm>
#include <cmath>
#include <optional>
#include <span>
#include <vector>

namespace easy_rotation {

struct Position { double x{}, y{}, z{}; };

enum class HitShape { Box, Sphere, Other, Spawn };
struct HitKey {
    int frame{};
    Position origin, size;
};
struct HitArea {
    HitShape kind{};
    int step{}, from{}, to{};
    std::vector<HitKey> keys;
    std::optional<int> Frame(int at) const noexcept {
        if (keys.size() < 2) return {};
        if (keys.back().frame <= to - from) return std::max(at - from, 0);
        if (keys.front().frame >= from) return std::max(at, from);
        return {};
    }
    bool Contains(const HitKey& sample) const noexcept {
        for (auto field : {&HitKey::origin, &HitKey::size}) {
            for (auto axis : {&Position::x, &Position::y, &Position::z}) {
                const auto value = [=](const HitKey& key) { return (key.*field).*axis; };
                const auto [lo, hi] = std::minmax_element(keys.begin(), keys.end(),
                    [=](const auto& a, const auto& b) { return value(a) < value(b); });
                if (lo == keys.end() || value(sample) < value(*lo) - 0.01 || value(sample) > value(*hi) + 0.01)
                    return false;
            }
        }
        return true;
    }
};

// #226 uses the attacker's frame, a two-metre body and the measured
// contact margins. Unknown areas retain the authored hit timing.
inline double ContactGap(HitShape shape, const HitKey& key, Position delta, double fx, double fz) noexcept {
    const auto [x, y, z] = key.origin;
    const auto [w, h, d] = key.size;
    const double right = delta.x * fz - delta.z * fx;
    const double forward = delta.x * fx + delta.z * fz;
    double out{}, half{};
    if (shape == HitShape::Box) {
        out = std::max(std::abs(forward - z) - d / 2, std::abs(right) - std::abs(x) - w / 2);
        half = h / 2;
    } else if (shape == HitShape::Spawn) {
        out = std::hypot(right - x, forward - z) - w;
        half = h / 2;
    } else {
        half = shape == HitShape::Sphere ? w : std::max(w, d);
        out = std::hypot(delta.x, delta.z) - std::hypot(x, z) - half;
    }
    const auto high = std::max(y - half - delta.y - 2, delta.y - y - half) - 1;
    return std::max({out - 0.75, high, 0.0});
}

struct ContactProgress {
    std::int64_t tick{-1};
    int hit{-1};
    double gap{};
    bool Outside(int index, double distance, std::int64_t now, int lead, bool parry) noexcept {
        const double closing = hit == index && now > tick ? (gap - distance) / (now - tick) : 0;
        tick = now;
        hit = index;
        gap = distance;
        return distance > std::max(closing, 0.0) * (lead + (parry ? 8 : 3));
    }
};

struct TimelineHit {
    int from{}, to{};
    bool red{}, yellow{};
    std::optional<bool> counter;
    bool spawn{}, unknownArea{};
    std::vector<HitArea> areas;
    bool CanParry() const noexcept { return counter.value_or(yellow); }
    void MergeCounter(std::optional<bool> value) noexcept {
        if (value && counter != true) counter = *value;
    }
};

inline bool NextHitCanBeBlocked(std::span<const TimelineHit> hits, int frame, int castAt) noexcept {
    if (frame < 0) return false;
    for (const auto& hit : hits) {
        if (hit.spawn) continue;
        if (frame > std::max(hit.from, hit.to)) continue;
        if (!hit.CanParry()) return false;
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

// The warning's linked damage window owns its lifetime, even when it is
// longer than the fallback used for warnings without a damage behavior.
struct MarkerWindow { int hitFrom{}, untilFrame{}; };
inline MarkerWindow DamageWindow(int warningEnd, std::span<const TimelineHit> hits) noexcept {
    for (const auto& hit : hits)
        if (!hit.spawn && hit.from >= warningEnd - 5 && hit.from <= warningEnd + 15)
            return {hit.from, hit.to + 4};
    return {warningEnd, warningEnd + 30};
}

class MarkerRequest {
public:
    bool Pending(bool imminent, std::int64_t tick, std::int64_t lastEvade) noexcept {
        if (asked_ < 0 && imminent) asked_ = tick;
        return asked_ >= 0 && lastEvade < asked_;
    }
private:
    std::int64_t asked_{-1};
};

class WitchTime {
public:
    void Observe(std::int64_t tick, bool active, float seconds) noexcept {
        active_ = active;
        if (active && std::isfinite(seconds) && seconds > 0) until_ = tick + seconds * 60.0;
    }
    bool Active(std::int64_t tick) const noexcept { return active_ || tick < until_; }
private:
    double until_{-1};
    bool active_{};
};

struct EvadeSample {
    std::uint64_t entity{};
    std::int64_t tick{};
    bool warning{}, witchTime{}, skillBusy{}, evading{};
    int perfectWindow{};
    std::int64_t lastEvade{-20};
};

class EvadePolicy {
public:
    bool ShouldCast(const EvadeSample& sample) noexcept {
        if (sample.entity != entity_) {
            Reset();
            entity_ = sample.entity;
        }
        const auto last = std::max(lastCast_, sample.lastEvade);
        const bool hasCast = hasCast_ || sample.lastEvade >= 0;
        if (areaActive_ && hasCast && last >= areaFrom_) requested_ = true;
        if (areaActive_ && !sample.warning) {
            if (observedWitchTime_ && !requested_) heldAreaUntil_ = sample.tick + 15;
            requested_ = false;
            observedWitchTime_ = false;
        }
        if (sample.warning && !areaActive_) {
            areaFrom_ = sample.tick;
            requested_ = hasCast && sample.tick - last <= sample.perfectWindow;
            heldAreaUntil_ = -1;
        }
        areaActive_ = sample.warning;
        if (sample.warning && sample.witchTime && !requested_) observedWitchTime_ = true;
        if (heldAreaUntil_ >= 0 && (sample.tick > heldAreaUntil_ || (hasCast && last >= areaFrom_)))
            heldAreaUntil_ = -1;
        const bool due = sample.warning || heldAreaUntil_ >= sample.tick;
        const int gap = sample.warning ? sample.perfectWindow + 1 : 20;
        return due && !requested_ && !sample.witchTime && !sample.skillBusy && !sample.evading &&
            sample.tick - last >= gap;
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
        areaFrom_ = -1;
        hasCast_ = false;
    }

private:
    std::uint64_t entity_{};
    std::int64_t lastCast_{-20};
    std::int64_t heldAreaUntil_{-1};
    std::int64_t areaFrom_{-1};
    bool requested_{};
    bool observedWitchTime_{};
    bool areaActive_{};
    bool hasCast_{};
};

} // namespace easy_rotation
