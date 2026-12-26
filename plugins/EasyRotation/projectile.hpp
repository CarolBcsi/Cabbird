// SPDX-License-Identifier: AGPL-3.0-only
// Native projectile timing and collision rules from Compeador's Easy Rotation #226.
#pragma once
#include "defense.hpp"
#include <vector>

namespace easy_rotation {

enum class ColliderKind { Box, Sphere, Capsule, Other };

struct ColliderBounds {
    double radius{}, low{}, high{};
    void Include(ColliderKind kind, Position size, Position offset, double r, double height) noexcept {
        double half = height * 0.5;
        if (kind == ColliderKind::Box) {
            r = std::max(size.x, size.z) * 0.5;
            half = size.y * 0.5;
        } else if (kind == ColliderKind::Sphere) half = 0;
        else if (kind == ColliderKind::Capsule) half = std::max(0.0, half - r);
        if (!(r > 0)) return;
        low = radius > 0 ? std::min(low, offset.y - half) : offset.y - half;
        high = radius > 0 ? std::max(high, offset.y + half) : offset.y + half;
        radius = std::max(radius, r + std::hypot(offset.x, offset.z));
    }
    // #226 measures from the projectile's vertical axis to a two-metre body.
    double HeightGap(double y) const noexcept {
        if (radius <= 0) return y;
        if (y + low > 2) return y + low - 2;
        return std::min(y + high, 0.0);
    }
};

struct ProjectileSample {
    Position position, hero;
    std::int64_t tick{};
    double reach{};
    int lead{};
    std::optional<bool> collision;
    std::optional<double> life;
    bool warned{};
    double lineSpeed{};
};

struct BulletTrack {
    Position position;
    std::int64_t tick{-1}, threat{-1};
    double arrival{-1};
    bool parryable{}, course{}, answered{}, stationary{}, early{};
    std::optional<bool> wasOn;
    ColliderBounds bounds;
    std::vector<double> enabledAt;
    std::optional<double> ReadyIn(const ProjectileSample& sample) const noexcept {
        if (sample.collision != false) return 0;
        if (sample.life) {
            for (const double at : enabledAt)
                if (at > *sample.life) return (at - *sample.life) * 60;
        }
        return {};
    }
    bool Due(const ProjectileSample& sample) noexcept {
        const auto now = sample.tick;
        const auto ready = ReadyIn(sample);
        const bool soon = ready && *ready <= sample.lead;
        const double reach = sample.reach + bounds.radius;
        auto target = sample.hero;
        target.y = sample.position.y - bounds.HeightGap(sample.position.y - sample.hero.y);
        const double distance = Distance(sample.position, target);
        if (threat >= 0 && now - threat > 30 && distance > reach) {
            threat = -1;
            arrival = -1;
            answered = false;
            early = false;
        }
        if (tick < 0 && parryable && soon && distance <= 6) threat = now;
        if (tick >= 0 && now > tick) {
            const double dt = static_cast<double>(now - tick);
            auto previous = position;
            if (bounds.radius > 0 && target.y == sample.position.y) previous.y = sample.position.y;
            const double speed = Distance(previous, sample.position) / dt;
            if (speed > 0.001) {
                course = true;
                if (ready && threat < 0) {
                    const auto eta = ApproachTicks(previous, sample.position, target, dt, reach);
                    if (eta && soon && *eta <= sample.lead) {
                        threat = now;
                        arrival = now + *eta;
                    } else if (eta && sample.warned && !parryable && sample.lineSpeed > 0 &&
                            std::max(*eta * speed * 60 / sample.lineSpeed, *ready) <= 24) {
                        // Only a straight shot with a real warning uses its own speed.
                        threat = now;
                        early = true;
                    }
                }
            }
        }
        if (threat < 0 && soon && ((!course && !stationary && distance <= reach + 1) ||
            (distance <= reach && sample.collision && (!*sample.collision || wasOn == false))))
            threat = now;
        if (sample.collision) wasOn = sample.collision;
        position = sample.position;
        tick = now;
        if (arrival >= 0 && now > arrival + 3) answered = true;
        return !answered && threat >= 0 && now - threat <= 30 && (soon || (early && ready && *ready <= 24));
    }
};

} // namespace easy_rotation
