// SPDX-License-Identifier: AGPL-3.0-only
// Native Chiyo dodge-cancel timing policy from upstream PR #226.
#pragma once
#include "rotation.hpp"

namespace easy_rotation {
inline constexpr std::int32_t kChiyoHero = 104001;
struct CancelStep { int open{}, window{}; FollowUp next; };
class ChiyoCancel {
public:
    enum class Action { BackDodge, DodgeAttack };
    bool NeedsStep(const Snapshot& s) const noexcept {
        return (s.cur == s.attackSkill && s.curSub == 0) ||
            (second_ && s.cur == second_->id && s.curSub == second_->index);
    }
    std::optional<Action> Tick(const Snapshot& s, int frame, std::int64_t tick,
        const std::optional<CancelStep>& step, bool enabled) {
        if (!enabled || s.hero != kChiyoHero || !s.entity || tick < 0) { Reset(); return {}; }
        if (entity_ != s.entity || (lastTick_ >= 0 && tick < lastTick_)) Reset();
        entity_ = s.entity; lastTick_ = tick;
        if (dodge_) {
            if (s.cur == dodge_->next.id && s.curSub == dodge_->next.index) dodge_.reset();
            else if (tick - dodge_->cast > kPendingFrames) dodge_.reset();
            else if (s.cur == dodge_->skill) {
                if (!dodge_->started) dodge_->started = tick;
                if (!dodge_->asked && tick - *dodge_->started >= 3) {
                    dodge_->asked = true; return Action::DodgeAttack;
                }
            }
        }
        if (s.cur <= 0 || s.curSub < 0) { run_.reset(); return {}; }
        if (!run_ || run_->skill != s.cur || run_->sub != s.curSub || frame < run_->frame)
            run_ = Run{s.cur, s.curSub, frame};
        run_->frame = frame;
        if (!NeedsStep(s) || !step) return {};
        if (s.cur == s.attackSkill && s.curSub == 0) second_ = step->next;
        if (run_->done || dodge_ || frame < step->open || step->window - frame <= 6) return {};
        run_->done = true; return Action::BackDodge;
    }
    void Requested(int skill, std::int64_t tick, const CancelStep& step) {
        dodge_ = Dodge{skill, tick, step.next};
    }
    void Reset() noexcept {
        entity_ = 0; lastTick_ = -1; run_.reset(); dodge_.reset(); second_.reset();
    }
private:
    struct Run { int skill{}, sub{}, frame{}; bool done{}; };
    struct Dodge {
        int skill{}; std::int64_t cast{}; FollowUp next;
        std::optional<std::int64_t> started; bool asked{};
    };
    std::uint64_t entity_{};
    std::int64_t lastTick_{-1};
    std::optional<Run> run_;
    std::optional<Dodge> dodge_;
    std::optional<FollowUp> second_;
};
} // namespace easy_rotation
