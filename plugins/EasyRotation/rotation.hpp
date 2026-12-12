// SPDX-License-Identifier: AGPL-3.0-only
// Easy Rotation by Cabbird / Compeador. Numeric decision logic adapted from
// Compeador's easy_rotation.lua (Cabbird PR #155).
#pragma once

#include <cstdint>
#include <optional>
#include <set>

namespace easy_rotation {

inline constexpr std::int32_t kFarantaHero = 111001;
inline constexpr std::int32_t kFollowUpSkill = 11100105;
inline constexpr std::int64_t kPendingFrames = 30;

struct Snapshot {
    std::int64_t frame{-1};
    std::int32_t hero{};
    std::uint64_t entity{};
    std::int32_t attackSkill{}, cur{}, curSub{-1}, contGroup{}, nextId{}, nextIndex{-1};
};

struct FollowUp {
    std::int32_t id{}, index{};
};

class Rotation {
public:
    enum class Confirmation { None, Started, Expired };
    [[nodiscard]] Confirmation LastConfirmation() const noexcept { return confirmation_; }

    std::optional<FollowUp> Tick(const Snapshot& current, bool enabled = true, bool fresh = false) {
        confirmation_ = Confirmation::None;
        if (!enabled || current.hero != kFarantaHero || !current.entity) {
            Reset();
            return {};
        }
        if (fresh || previous_.entity != current.entity) Reset();
        const auto before = previous_;
        previous_ = current;

        // A buffered click can consume a continuation on the very frame
        // its group first appears, with no separate continuous-attack flag.
        if (current.attackSkill > 0) normals_.insert(current.attackSkill);
        if (current.contGroup > 0) normals_.insert(current.contGroup);
        if (pending_) {
            const auto& hit = pending_->hit;
            if (current.cur == hit.id && current.curSub == hit.index)
                confirmation_ = Confirmation::Started;
            else if (current.frame < 0 || current.frame - pending_->frame > kPendingFrames)
                confirmation_ = Confirmation::Expired;
            if (confirmation_ != Confirmation::None) pending_.reset();
        }
        if (pending_ || before.cur <= 0) return {};

        const bool queued = current.nextId > 0 &&
            (current.nextId != before.nextId || current.nextIndex != before.nextIndex) &&
            normals_.contains(current.nextId);
        const bool started = current.cur != before.cur && normals_.contains(current.cur);
        if (!queued && !started) return {};
        if ((queued ? current.nextId : current.cur) == kFollowUpSkill) return {};

        if (queued && before.cur == before.attackSkill) return FollowUp{kFollowUpSkill, 0};
        if (before.cur == kFollowUpSkill && before.curSub >= 0 && before.curSub < 2)
            return FollowUp{kFollowUpSkill, before.curSub + 1};
        return {};
    }

    // Only an accepted request blocks another click while awaiting its start.
    void Requested(const FollowUp& hit, std::int64_t frame) noexcept {
        if (frame >= 0) pending_ = Pending{hit, frame};
    }

    void Reset() noexcept {
        previous_ = {};
        confirmation_ = Confirmation::None;
        pending_.reset();
    }

private:
    struct Pending {
        FollowUp hit;
        std::int64_t frame;
    };
    Snapshot previous_;
    Confirmation confirmation_{};
    std::optional<Pending> pending_;
    // Only Faranta is sampled, so her known normal IDs survive hero changes.
    std::set<std::int32_t> normals_;
};

} // namespace easy_rotation
