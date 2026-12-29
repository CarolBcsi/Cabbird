// SPDX-License-Identifier: AGPL-3.0-only
// Native C++ adaptation of qingsiweisan's EasyRotation #288 (6c98fa3).
// The ordinary flash chain remains Compeador's #226. No borrowed game objects
// are retained here; skill frames and 60 Hz game ticks are different clocks.
#pragma once
#include "cancel.hpp"
#include <algorithm>

namespace easy_rotation::chiyo {
using TickId = std::int64_t;
inline constexpr int Z = 10400110, E = 10400112, Counter = 10400148;
// JP hero_battle_info rows 10400100 and 10400101 use parent/variant IDs.
inline bool ManualR(int id) noexcept { return id == 10400113 || id == 1040010113; }
inline bool Dodge(int id) noexcept { return id == Back || id == DodgeAttack; }
inline bool RefillSub(int sub) noexcept { return sub == 0 || sub == 3; }

class StarGate {
public:
    template<class Warn> bool Paused(bool enabled, std::optional<int> star, Warn warn) {
        const bool pause = enabled && star != 0;
        if (pause && !paused_) warn();
        paused_ = pause;
        return pause;
    }
private:
    bool paused_{};
};

// A missing collection is not a readable collection without this element.
// _accElementId and _heroEntityHandleId are paired in the JP combat UI.
inline constexpr int FireElement = 104001132;
class FireGauge {
public:
    void Add(int id, int layers) noexcept {
        if (id != FireElement || !value_) return;
        if (layers < 0 || layers > 6) value_.reset();
        else *value_ = std::max(*value_, layers);
    }
    std::optional<int> Value() const noexcept { return value_; }
private:
    std::optional<int> value_{0};
};

struct ChiyoFrame {
    Snapshot s;
    int frame{-1};
    TickId tick{-1};
};

struct StepTiming {
    int hit{-1}, open{-1}, window{-1}, end{-1}, ready{};
    FollowUp next{};
    void Hit(int from, int to) noexcept {
        if (from >= 0) hit = std::max(hit, std::max(from, to));
    }
    void Open(int from) noexcept {
        if (from >= 0 && (open < 0 || from < open)) open = from;
    }
    void Bridge(int from, int to, FollowUp target) noexcept {
        if (from < 0) return;
        if (window < 0 || from < window) {
            window = from;
            end = -1;
            next = target;
        }
        if (from == window && to >= from) end = std::max(end, to);
    }
    std::optional<CancelStep> Cancel() const noexcept {
        if (open < 0 || window < 0 || next.id <= 0 || next.index < 0) return {};
        return CancelStep{std::max(open, ready), window, next};
    }
    bool Cacheable(int id) const noexcept {
        if (id == E) return hit >= 0 && window >= 0;
        if (id == Z) return hit >= 0;
        if (id == A4) return hit >= 0 && open >= 0;
        return Cancel().has_value();
    }
};

enum class Slot { Skill1, Skill2, Ultimate, EvadeBack, EvadeAttack };
enum class Readiness { Unknown, Blocked, Ready };
struct SlotState {
    int id{};
    std::optional<bool> release, ready, coolReady, inCooldown;
    std::optional<int> charges;

    Readiness Status(Slot slot) const noexcept {
        if (id <= 0 || !release) return Readiness::Unknown;
        // CanReleaseState is false while another skill is active even when this
        // skill itself reports Ready(). CastNextSkill intentionally interrupts
        // that active skill, so only an unreadable or non-ready skill blocks.
        if (ready == false || (!*release && ready != true)) return Readiness::Blocked;
        if (slot == Slot::EvadeBack) {
            if (id != Back || charges.value_or(0) <= 0) return Readiness::Unknown;
            // One charge may be available while another is recharging.
            if (ready == true || (coolReady == true && inCooldown == false)) return Readiness::Ready;
            return Readiness::Unknown;
        }
        if (slot == Slot::Ultimate && ready != true) return Readiness::Unknown;
        if (coolReady == false || inCooldown == true) return Readiness::Blocked;
        // Skill2 can be available with zero charges. Never infer ready from a timer.
        return ready == true || coolReady == true ? Readiness::Ready : Readiness::Unknown;
    }
};

enum class ChargeMode { Normal, AutoZ, Skip };
enum class Observation { None, EStarted, ZStarted, ZResumed, ZManualR, ZExited, ZTimeout };

// Observe the full-fire 4-4-3 route without ever submitting an ultimate.
// Leaving the route restores ordinary S0 decisions, not a fabricated refill.
class Axis443 {
public:
    enum class Phase { Idle, First, WaitR, InR, Second, WaitE, InE, Finish, Done };
    Phase Stage() const noexcept { return phase_; }
    int Spent() const noexcept { return spent_; }
    void Observe(const ChiyoFrame& f, std::optional<int> fire) noexcept {
        const auto id = f.s.cur;
        const auto tick = f.tick;
        if (phase_ != Phase::Idle && tick - start_ > 1800) phase_ = Phase::Idle;
        if (phase_ == Phase::Idle) {
            if (id >= A1 && id <= A3 && fire == 6) {
                start_ = tick;
                idle_ = -1;
                lastFire_ = 6;
                spent_ = 0;
                Set(Phase::First, tick);
                seenA3_ = id == A3;
            }
            return;
        }
        if (id <= 0) {
            if (idle_ < 0) idle_ = tick;
            if (tick - idle_ > 90) phase_ = Phase::Idle;
            return;
        }
        idle_ = -1;
        if (!fire) return;
        if (id >= A3 && id <= A5 && *fire < lastFire_) spent_ += lastFire_ - *fire;
        lastFire_ = *fire;
        const bool normal = id >= A1 && id <= A5;
        if (id == Z || id == Counter) { phase_ = Phase::Idle; return; }
        if (id == A3) seenA3_ = true;
        switch (phase_) {
        case Phase::First:
            if (ManualR(id) && seenA3_ && (*fire == 1 || *fire == 5))
                Set(*fire == 5 ? Phase::Second : Phase::InR, tick);
            else if (((id == A4 && f.s.curSub == 0) || id == A5) && seenA3_ && *fire == 1)
                Set(Phase::WaitR, tick);
            else if (id == A5 || (!normal && !Dodge(id))) phase_ = Phase::Idle;
            break;
        case Phase::WaitR:
            if (ManualR(id)) Set(*fire == 5 ? Phase::Second : Phase::InR, tick);
            else if (tick - since_ > 180 || (id != A4 && id != A5 && !Dodge(id))) phase_ = Phase::Idle;
            break;
        case Phase::InR:
            if (*fire == 5) Set(Phase::Second, tick);
            else if (!ManualR(id)) phase_ = Phase::Idle;
            break;
        case Phase::Second:
            if (ManualR(id)) break;
            if ((id == A4 || id == A5) && f.s.curSub == 0 && seenA3_ && *fire == 0)
                Set(Phase::WaitE, tick);
            else if (id == E && seenA3_ && (*fire == 0 || *fire == 3))
                Set(*fire == 3 ? Phase::Finish : Phase::InE, tick);
            else if (!normal && !Dodge(id)) phase_ = Phase::Idle;
            break;
        case Phase::WaitE:
            if (id == E) Set(*fire == 3 ? Phase::Finish : Phase::InE, tick);
            else if (tick - since_ > 180 || (id != A4 && id != A5)) phase_ = Phase::Idle;
            break;
        case Phase::InE:
            if (*fire == 3) Set(Phase::Finish, tick);
            else if (id != E) phase_ = Phase::Idle;
            break;
        case Phase::Finish:
            if (id == E) break;
            if (seenA3_ && *fire == 0) Set(Phase::Done, tick);
            else if (!normal && !Dodge(id)) phase_ = Phase::Idle;
            break;
        case Phase::Done:
            if (id < A3 || id > A5) phase_ = Phase::Idle;
            break;
        case Phase::Idle: break;
        }
    }
    template<class Port> bool AllowsRefill(int fire, Port& port) {
        if (phase_ == Phase::Done) return false;
        if ((phase_ == Phase::First || phase_ == Phase::WaitR) && fire == 1) {
            const auto r = port.ReadSlot(Slot::Ultimate);
            if (ManualR(r.id) && r.Status(Slot::Ultimate) == Readiness::Ready) return false;
        }
        if (phase_ != Phase::WaitE || fire != 0) phase_ = Phase::Idle;
        return true;
    }
    bool WaitingE() const noexcept { return phase_ == Phase::WaitE; }
private:
    void Set(Phase phase, TickId tick) noexcept {
        phase_ = phase;
        since_ = tick;
        seenA3_ = false;
    }
    Phase phase_{};
    TickId start_{}, since_{}, idle_{-1};
    int lastFire_{}, spent_{};
    bool seenA3_{};
};

// Port is a frame-local view of the existing skill, element and battle services.
// Only the final submission re-samples identity, sub-step, frame and queue.
class ChiyoRotation {
public:
    void Reset() noexcept { *this = {}; }
    Observation LastObservation() const noexcept { return observation_; }
    const Axis443& Route() const noexcept { return cycle_.axis; }

    template<class Port>
    ChargeMode Tick(const ChiyoFrame& f, bool cancel, bool skill, Port& port) {
        const auto& s = f.s;
        if ((!cancel && !skill) || s.hero != kChiyoHero || !s.entity || f.tick < 0) {
            Reset();
            return ChargeMode::Normal;
        }
        if (entity_ != s.entity || f.tick < tick_) Reset();
        observation_ = Observation::None;
        entity_ = s.entity;
        tick_ = f.tick;
        if (skill != enabled_) {
            cycle_ = {};
            enabled_ = skill;
        }

        auto& c = cycle_;
        if (skill && s.cur > 0 && s.cur != A1 && s.cur != A2 && !Dodge(s.cur)) opener_.DropDodge();
        if (s.cur == A1 || s.cur == A2) { c.mid.reset(); c.dodge.reset(); }
        if (cancel && !c.dodge && !c.mid) Opener(f, port);
        else opener_.Reset();
        if (!skill) return ChargeMode::Normal;

        // Avoid enumerating elements on unrelated skills or before A4's cut.
        // Only route-sensitive submissions require a second, live read.
        const bool needFire = c.axis.Stage() != Axis443::Phase::Idle || c.z || c.mid ||
            (s.cur >= A1 && s.cur <= A3) || (s.cur == A4 && f.frame >= 26) ||
            (s.cur == A5 && f.frame <= 6) || (c.lastA3 >= 0 && (s.cur == E || s.cur == Z));
        const auto fire = s.cur > 0 && needFire ? port.Fire() : std::optional<int>{};
        ConfirmE(f);
        c.axis.Observe(f, fire);
        ObserveA3(f, fire);
        if (s.cur == E && s.curSub == 0 && c.before && c.before->cur != E &&
            !c.mid && !c.dodge && !c.tail && s.nextId <= 0) c.tail.emplace();
        if (s.nextId > 0) c.tail.reset();
        UpdateDodge(f, port);
        UpdateMid(f, fire, port);
        if (c.tail) ETail(f, port);
        const auto mode = c.z ? UpdateZ(f, fire, port) : ChargeMode::Normal;
        if (!c.z) AutoE(f, fire, port);
        c.before = s;
        return mode;
    }

private:
    enum class Result { Skipped, Failed, Sent };
    struct Attempts {
        int count{};
        TickId again{};
        bool Due(TickId now) const noexcept { return count < 3 && now >= again; }
        bool Finished(Result result, TickId now, int delay = 2) noexcept {
            if (result == Result::Skipped) return false;
            again = now + delay;
            return result == Result::Sent || ++count >= 3;
        }
    };
    struct Tail {
        Attempts attempts;
        int frame{-1};
        TickId gap{-1};
    };
    struct Refill {
        TickId tick{};
        int fire{}, sub{-1};
        bool yielded{};
        Tail tail;
    };
    struct Mid {
        int skill{}, fire{};
        TickId tick{}, gap{-1};
        Attempts attempts;
    };
    struct MidDodge {
        int source{};
        TickId tick{}, started{-1};
        Attempts attempts;
        bool asked{};
    };
    struct Run {
        int skill{}, frame{}, attempts{};
        TickId lastTry{-1};
        bool triedZ{};
    };
    struct Cycle {
        Axis443 axis;
        std::optional<Snapshot> before;
        std::optional<Run> run;
        std::optional<Mid> mid;
        std::optional<MidDodge> dodge;
        std::optional<Tail> tail;
        std::optional<Refill> z;
        TickId pending{-1}, confirmed{-1}, lastA3{-1}, lastZ{-1};
    };
    Cycle cycle_;
    Observation observation_{};
    ChiyoCancel opener_;
    std::uint64_t entity_{};
    TickId tick_{-1}, lastAction_{-1};
    bool enabled_{};

    template<class Port>
    Result Submit(const ChiyoFrame& f, Port& port, int id, FollowUp allowed = {}) {
        if (id <= 0 || ManualR(id) || lastAction_ == tick_ || f.frame < 0) return Result::Skipped;
        const auto live = port.Live();
        if (!live || live->s.entity != f.s.entity || live->s.hero != f.s.hero ||
            live->s.cur != f.s.cur || live->s.curSub != f.s.curSub || live->frame < f.frame)
            return Result::Skipped;
        if (live->s.nextId > 0 && !(allowed.id == A5 ? live->s.nextId == A5 :
            CancelQueue(live->s, allowed))) return Result::Skipped;
        lastAction_ = tick_;
        return port.Cast(id) ? Result::Sent : Result::Failed;
    }

    template<class Port> void Opener(const ChiyoFrame& f, Port& port) {
        std::optional<CancelStep> step;
        if (f.s.cur > 0 && f.s.curSub >= 0 && opener_.NeedsStep(f.s)) step = port.Timing().Cancel();
        const auto action = opener_.Tick(f.s, f.frame, tick_, step, true, lastAction_ == tick_);
        if (!action) return;
        if (*action == ChiyoCancel::Action::BackDodge) {
            const auto back = port.ReadSlot(Slot::EvadeBack);
            if (step && back.Status(Slot::EvadeBack) == Readiness::Ready &&
                Submit(f, port, Back, step->next) == Result::Sent) {
                    opener_.Requested(Back, tick_, *step);
                    if constexpr (requires { port.ObserveCancel(Back); }) port.ObserveCancel(Back);
                }
        } else if (port.ReadSlot(Slot::EvadeAttack).id == DodgeAttack) {
            if (Submit(f, port, DodgeAttack) == Result::Sent) {
                if constexpr (requires { port.ObserveCancel(DodgeAttack); }) port.ObserveCancel(DodgeAttack);
            }
        }
    }

    void ConfirmE(const ChiyoFrame& f) noexcept {
        auto& c = cycle_;
        if (c.pending < 0) return;
        const auto& s = f.s;
        const auto age = tick_ - c.pending;
        if (s.cur == E) {
            observation_ = Observation::EStarted;
            c.confirmed = tick_;
            c.mid.reset();
            c.lastA3 = -1;
            c.tail.emplace();
        } else if (s.nextId == E) {
            if (age < 12) return;
        } else if ((s.nextId <= 0 || s.nextId == A5) &&
                   (s.cur <= 0 || s.cur == A4 || s.cur == A5) && age < 4) return;
        c.pending = -1;
    }

    void ObserveA3(const ChiyoFrame& f, std::optional<int> fire) noexcept {
        auto& c = cycle_;
        const auto& s = f.s;
        if (s.cur == A3) { c.lastA3 = tick_; return; }
        if (c.lastA3 < 0) return;
        const bool recent = tick_ - c.lastA3 <= 4;
        if (recent && s.cur == -1 && (s.nextId <= 0 || s.nextId == E || s.nextId == Z || s.nextId == A3)) return;
        c.lastA3 = -1;
        if (!recent || (s.cur != E && s.cur != Z) || !fire || *fire > 3 ||
            c.tail || c.pending >= 0 || c.dodge || opener_.Pending()) return;
        if (c.before && (c.before->cur == s.cur || (c.before->cur == -1 &&
            c.before->nextId > 0 && c.before->nextId != s.cur))) return;
        c.mid = Mid{s.cur, *fire, tick_};
    }

    template<class Port>
    void UpdateDodge(const ChiyoFrame& f, Port& port) {
        auto& dodge = cycle_.dodge;
        if (!dodge) return;
        auto& d = *dodge;
        const auto& s = f.s;
        if (tick_ - d.tick > kPendingFrames || opener_.Pending()) { dodge.reset(); return; }
        if (s.cur != Back) {
            if ((s.cur > 0 && (d.started >= 0 || s.cur != d.source)) ||
                (d.started < 0 && s.nextId > 0 && s.nextId != Back)) dodge.reset();
            return;
        }
        if (d.started < 0) d.started = tick_;
        if (d.asked) return;
        if (s.nextId > 0) { dodge.reset(); return; }
        if (tick_ - d.started < 3 || !d.attempts.Due(tick_) || tick_ == lastAction_) return;
        const auto result = port.ReadSlot(Slot::EvadeAttack).id == DodgeAttack ?
            Submit(f, port, DodgeAttack) : Result::Failed;
        if (result == Result::Sent) d.asked = true;
        else if (d.attempts.Finished(result, tick_)) dodge.reset();
    }

    template<class Port>
    void UpdateMid(const ChiyoFrame& f, std::optional<int> fire, Port& port) {
        auto& c = cycle_;
        if (!c.mid) return;
        auto& m = *c.mid;
        const auto& s = f.s;
        if (tick_ - m.tick > 180 || (s.cur > 0 && s.cur != m.skill)) { c.mid.reset(); return; }
        if (s.cur <= 0) {
            if (m.gap < 0) m.gap = tick_;
            if ((s.nextId > 0 && s.nextId != m.skill) || tick_ - m.gap > 4) c.mid.reset();
            return;
        }
        m.gap = -1;
        if (s.nextId > 0) { c.mid.reset(); return; }
        if (!fire || *fire <= m.fire || !m.attempts.Due(tick_) || c.dodge || opener_.Pending() ||
            tick_ == lastAction_ || f.frame < 0) return;
        if (s.cur == E) {
            if (s.curSub != 0) return;
        } else {
            if (s.cur != Z || !RefillSub(s.curSub) || *fire - m.fire < 3) return;
        }
        const auto& timing = port.Timing();
        if (timing.hit < 0 || f.frame <= timing.hit ||
            (timing.open >= 0 && f.frame < timing.open)) return;
        const auto back = port.ReadSlot(Slot::EvadeBack);
        if (back.charges == 0) { c.mid.reset(); return; }
        if (back.Status(Slot::EvadeBack) != Readiness::Ready) return;
        const auto result = Submit(f, port, Back);
        if (result == Result::Sent) c.dodge = MidDodge{s.cur, tick_};
        if (m.attempts.Finished(result, tick_, 3)) c.mid.reset();
    }

    template<class Port>
    bool TryTail(const ChiyoFrame& f, Port& port, Tail& tail, int end) {
        if ((end >= 0 && f.frame > end) || f.s.nextId > 0) return true;
        if (cycle_.mid || cycle_.dodge || opener_.Pending() || lastAction_ == tick_ ||
            !tail.attempts.Due(tick_)) return false;
        const auto battle = port.Battle();
        if (!battle) return false;
        if (!*battle) return true;
        if (f.s.attackSkill <= 0) return false;
        return tail.attempts.Finished(Submit(f, port, f.s.attackSkill), tick_);
    }

    template<class Port> void ETail(const ChiyoFrame& f, Port& port) {
        auto& tail = cycle_.tail;
        auto& t = *tail;
        if (f.s.cur != E) {
            if (t.gap < 0) t.gap = tick_;
            if (f.s.cur >= 0 || tick_ - t.gap > 4) tail.reset();
            return;
        }
        t.gap = -1;
        if (f.s.curSub != 0 || f.frame < 0) return;
        if (f.frame < t.frame) { tail.reset(); return; }
        t.frame = f.frame;
        const auto& info = port.Timing();
        if (info.window < 0) return;
        if (info.end >= 0 && f.frame > info.end) { tail.reset(); return; }
        if (f.frame < info.window) return;
        if (TryTail(f, port, t, info.end)) tail.reset();
    }

    template<class Port>
    ChargeMode UpdateZ(const ChiyoFrame& f, std::optional<int> fire, Port& port) {
        auto& c = cycle_;
        auto& z = *c.z;
        const auto& s = f.s;
        const bool started = z.sub >= 0;
        if (!port.CanCharge()) {
            c.z.reset();
            return ChargeMode::Normal;
        }
        if (tick_ - z.tick > (started ? 180 : kPendingFrames)) {
            observation_ = Observation::ZTimeout;
            c.z.reset();
            return ChargeMode::Normal;
        }
        if (s.cur != Z) {
            if (started && s.cur == -1) {
                if (z.tail.gap < 0) z.tail.gap = tick_;
                if (s.nextId > 0 && s.nextId != Z) z.yielded = true;
                if (tick_ - z.tail.gap <= 4) return ChargeMode::Normal;
            }
            // Native A1 resumption and a manual R both end the observation.
            // Neither is a reason to submit another attack.
            if (started || (s.nextId > 0 && s.nextId != Z && s.nextId != A5) ||
                (s.cur > 0 && s.cur != A4 && s.cur != A5)) {
                if (started && ManualR(s.cur)) observation_ = Observation::ZManualR;
                else if (started && s.cur == A1 && fire && *fire - z.fire == 3)
                    observation_ = Observation::ZResumed;
                else observation_ = Observation::ZExited;
                c.z.reset();
            }
            return ChargeMode::Normal;
        }
        if (!RefillSub(s.curSub)) {
            observation_ = Observation::ZExited;
            c.z.reset();
            return ChargeMode::Skip;
        }
        z.tail.gap = -1;
        if ((started && z.sub != s.curSub) || f.frame < z.tail.frame) {
            observation_ = Observation::ZExited;
            c.z.reset();
            return ChargeMode::Skip;
        }
        if (!started) {
            observation_ = Observation::ZStarted;
            c.run.reset();
            z.sub = s.curSub;
        }
        z.tail.frame = f.frame;
        if (s.nextId > 0) z.yielded = true;
        if (z.yielded) return ChargeMode::Skip;
        const auto& info = port.Timing();
        if (info.hit < 0 || f.frame <= info.hit || !fire || *fire - z.fire != 3)
            return started ? ChargeMode::Skip : ChargeMode::AutoZ;
        if (info.hit >= 0 && f.frame > info.hit && f.frame >= info.open && f.frame >= info.window &&
            TryTail(f, port, z.tail, info.end)) c.z.reset();
        return ChargeMode::Skip;
    }

    template<class Port>
    void AutoE(const ChiyoFrame& f, std::optional<int> fire, Port& port) {
        auto& c = cycle_;
        const auto& s = f.s;
        const bool lateNormal = s.cur == A4 || (s.cur == A5 && f.frame >= 0 && f.frame <= 6);
        if (!lateNormal || s.curSub != 0) {
            if (s.cur >= 0) c.run.reset();
            return;
        }
        // The first six frames of A5 share the previous A4's two attempts.
        if (!c.run || (c.run->skill == s.cur ? f.frame < c.run->frame : s.cur != A5))
            c.run = Run{s.cur, f.frame};
        auto& run = *c.run;
        run.skill = s.cur;
        run.frame = f.frame;
        if (c.pending >= 0 || run.attempts >= 2 || (run.lastTry >= 0 && tick_ - run.lastTry < 4) ||
            (c.confirmed >= 0 && tick_ - c.confirmed < 30) || c.mid || c.dodge || opener_.Pending() ||
            lastAction_ == tick_ || (s.nextId > 0 && s.nextId != A5) || !fire) return;
        if (s.cur == A4) {
            if (f.frame < 26) return;
            const auto& info = port.Timing();
            if (f.frame < info.open || f.frame <= info.hit) return;
        }
        if (!c.axis.AllowsRefill(*fire, port) || *fire > 3) return;
        const auto e = port.ReadSlot(Slot::Skill2);
        if (e.id != E) return;
        const auto ready = e.Status(Slot::Skill2);
        if (ready == Readiness::Ready) {
            if (c.axis.WaitingE() && port.Fire() != 0) return;
            const auto result = Submit(f, port, E, {A5, 0});
            if (result == Result::Skipped) return;
            ++run.attempts;
            run.lastTry = tick_;
            if (result == Result::Sent) c.pending = tick_;
            return;
        }
        if (ready != Readiness::Blocked || run.triedZ || run.attempts ||
            (c.lastZ >= 0 && tick_ - c.lastZ < kPendingFrames) || !port.CanCharge()) return;
        const auto z = port.ReadSlot(Slot::Skill1);
        if (z.id != Z || z.Status(Slot::Skill1) != Readiness::Ready) return;
        const auto liveE = port.ReadSlot(Slot::Skill2);
        if (liveE.id != E || liveE.Status(Slot::Skill2) != Readiness::Blocked || port.Fire() != fire) return;
        const auto result = Submit(f, port, Z, {A5, 0});
        if (result == Result::Skipped) return;
        run.triedZ = true;
        c.lastZ = tick_;
        if (result == Result::Sent) c.z = Refill{tick_, *fire};
    }
};
} // namespace easy_rotation::chiyo
