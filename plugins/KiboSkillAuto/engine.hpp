// SPDX-License-Identifier: AGPL-3.0-only
// Original: mayuzumi (#281, 3df2634) | Native C++ port: CarolBicsi
#pragma once
#include "acquisition.hpp"
#include "capture_cards.hpp"
#include <deque>
#include <stdexcept>
namespace ksa {
struct Options {
    int farmMode{}, enterMode{}, stallLimit{3};
    std::uint32_t dungeonIdOverride{};
    bool excludeWorking{true}, allowDuplicateSpecies{};
    bool autoCapture{}, autoEvolve{}, autoHatch{};
    CaptureCards cards;
    bool FillEnabled() const { return autoCapture || autoEvolve || autoHatch; }
    double spotWaitSeconds{15}, swapDelay{.35}, enterWait{.8}, castDelay{.15}, exitWait{1};
    // Game table text, not UI copy; matches upstream's default search term
    std::string dungeonKeyword{"\u94f6\u5149\u95ea\u95ea"};
};
struct ScanResult {
    std::vector<Entry> entries;
    std::vector<Pet> pets;
    int incomplete{};
    bool observedOnly{};
    std::shared_ptr<const Acquisition> acquisition;
    std::string sourceError;
    int unverified{};
};
enum class Phase { Idle, Swap, Enter, WaitDungeon, Cast, Exit, WaitWorld, AbyssEnter, AbyssReady,
    Activate, Check, Retry, WaitRetry, Quit, AbyssWorld, Fill };
enum class Action { None, Scan, Search, Start, Stop, StepSwap, StepEnter, StepCast, StepExit, StepActivate, StepRetry, Rebind, Probe, Acquire, ResetPoints };
enum class Event { Stopped, Complete, Swapped, Entered, Cast, Unconfirmed, Progress, Stalled, SingleDone, ModeChanged,
    Evolving, Evolved, Moving, Transfer, Arrived, NoSpawn, CaptureSkipped, Catching, Caught, Hatch, Queued, Full, MissingCard, Remaining, Nearby };
struct Notice { Event event{}; int value{}; std::string name; };
class Engine {
public:
    std::optional<CardStock> stock;
    Options options; Phase phase{Phase::Idle}; Action single{Action::None};
    Scene scene; Skill beforeSkill; Plan plan; std::vector<Entry> catalog; std::vector<Pet> pets;
    std::vector<Dungeon> dungeons; std::optional<Batch> batch;
    std::shared_ptr<const Acquisition> acquisition;
    std::string sourceError;
    std::vector<Guid> heroes; std::deque<Notice> notices;
    int runs{}, casts{}, stalls{}, workingMode{}, slot{}, castStep{}, retries{}, switchAttempts{};
    bool running{}, pendingCheck{}, resetSeen{}, observedOnly{}, settling{};
    int incomplete{}, unverified{};
    double timer{}, clock{}; std::string error, dungeonReport;
    int resolvedId{}, resolvedEntrust{}, resolvedMode{1}; std::string resolvedName, resolvedKind;

    void SetPhase(Phase value) { phase = value; timer = nextPoll = 0; sent = fallback = false; activation = 0; triggerGone = -1; }
    bool usedSkill{},usedCapture{},usedEvolve{},usedIncubation{};
    void Notify(Event e, int n = 0, std::string name = {}) {
        usedSkill |= e==Event::Cast;
        usedCapture |= e==Event::Caught || e==Event::CaptureSkipped;
        usedEvolve |= e==Event::Evolved;
        usedIncubation |= e==Event::Queued;
        if (notices.size() == 80) notices.pop_front();
        notices.push_back({e,n,std::move(name)});
    }
    void Finish() {
        single = Action::None;
        running = false;
        SetPhase(Phase::Idle);
        const auto pending = std::count_if(catalog.begin(),catalog.end(),[](const Entry& e){return !e.done;});
        if (pending) Notify(Event::Remaining,static_cast<int>(pending));
        else if (!unverified) Notify(Event::Complete);
    }
    void Exhausted() {
        if ((single == Action::None || single == Action::Acquire) && options.FillEnabled() && acquisition && !acquisition->missing.empty()) {
            if (scene.dungeon || scene.abyss) throw std::runtime_error("Acquisition requires the overworld");
            running = true;
            SetPhase(Phase::Fill);
        } else Finish();
    }
    void Stop() { running = false; single = Action::None; SetPhase(Phase::Idle); Notify(Event::Stopped); }
    void Fail(std::string reason) { error = std::move(reason); Stop(); }
    void Done() { single = Action::None; running = false; SetPhase(Phase::Idle); Notify(Event::SingleDone); }
    void Configure(Options value) {
        if (options.farmMode != value.farmMode) {
            Stop(); heroes.clear(); pendingCheck = false; workingMode = 0; batch.reset(); Notify(Event::ModeChanged);
        }
        if (value.dungeonKeyword != options.dungeonKeyword || value.dungeonIdOverride != options.dungeonIdOverride) {
            resolvedId = resolvedEntrust = workingMode = 0;
            resolvedKind.clear(); resolvedName.clear(); dungeons.clear();
            if (running && !value.farmMode) Stop();
        }
        if (running && (options.excludeWorking != value.excludeWorking ||
                        options.allowDuplicateSpecies != value.allowDuplicateSpecies ||
                        options.autoCapture != value.autoCapture || options.autoEvolve != value.autoEvolve ||
                        options.autoHatch != value.autoHatch)) Stop();
        options = std::move(value); plan = BuildPlan(catalog, options.allowDuplicateSpecies);
    }
    int Target() const { return options.dungeonIdOverride ? static_cast<int>(options.dungeonIdOverride) : resolvedId; }
    template<class Backend> void Scan(Backend& b, bool preview = false) {
        auto scanned = b.Scan(options.excludeWorking,preview);
        catalog = std::move(scanned.entries);
        pets = std::move(scanned.pets);
        observedOnly = scanned.observedOnly;
        incomplete = scanned.incomplete;
        unverified = scanned.unverified;
        acquisition = std::move(scanned.acquisition);
        sourceError = std::move(scanned.sourceError);
        plan = BuildPlan(catalog,options.allowDuplicateSpecies);
        if (!preview && (observedOnly || incomplete || catalog.empty()))
            throw std::runtime_error("Incomplete live catalog for eligible Kibo");
    }
    template<class Backend> void Search(Backend& b) {
        workingMode = 0;
        auto found = b.Search(options.dungeonKeyword, dungeonReport); SortDungeons(found); dungeons = std::move(found);
        resolvedId = resolvedEntrust = 0; resolvedName.clear(); resolvedKind.clear();
        if (!dungeons.empty()) SelectDungeon(dungeons.front());
    }
    void SelectDungeon(const Dungeon& d) { resolvedId = d.dungeon; resolvedEntrust = d.id; resolvedName = d.name; resolvedKind = d.kind; resolvedMode = d.mode; }
    template<class Backend> bool Prepare(Backend& b) {
        Scan(b); if (plan.preview.empty()) { batch.reset(); return false; }
        batch = plan.preview.front(); slot = castStep = retries = 0; return true;
    }
    template<class Backend> void PrepareHeroes(Backend& b) {
        heroes = b.AbyssHeroes();
        if (heroes.empty()) throw std::runtime_error("No Abyss heroes available");
        if (batch->slots.size() > heroes.size()) batch->slots.resize(heroes.size());
    }
    template<class Backend> void Validate(Backend& b) {
        if (!batch || batch->slots.empty()) throw std::runtime_error("No catalog batch");
        const auto live = b.Refresh(*batch,options.excludeWorking);
        for (const auto& sl : batch->slots) {
            auto it = std::find_if(live.begin(),live.end(),[&](const Entry& e){return sl.species == e.species;});
            if (it == live.end() || it->done || it->count < sl.count)
                throw std::runtime_error("Batch catalog changed; rescan");
        }
    }
    void Snapshot() {
        counts.clear();
        for (const auto& sl : batch->slots) counts.emplace(sl.species,sl.count);
    }
    template<class Backend> std::pair<int,bool> Progress(Backend& b) {
        const auto entries = b.Refresh(*batch,options.excludeWorking);
        int gained{}; bool done{};
        for (const auto& e : entries) {
            auto& previous = counts.at(e.species);
            if (e.count < previous) throw std::runtime_error("Batch catalog count regressed");
            gained += e.count - previous; previous = e.count; done |= e.done;
            for (auto& sl : batch->slots) if (e.species == sl.species) sl.count = e.count;
            for (auto& row : catalog) if (e.species == row.species) {
                row.count = e.count; row.done = e.done; row.remaining = e.remaining; row.task = e.task;
            }
        }
        if (done || gained) plan = BuildPlan(catalog,options.allowDuplicateSpecies);
        return {gained,done};
    }
    bool AccountProgress(int gained, bool done) {
        ++runs; Notify(Event::Progress, gained);
        if (done || gained > 0) stalls = 0; else { ++stalls; Notify(Event::Stalled, stalls); }
        if (stalls >= options.stallLimit) { Fail("Catalog progress did not increase within the configured stall limit"); return false; }
        return true;
    }
    void EnterSetup() { modes = EnterModes(options.enterMode, workingMode, resolvedKind); modeIndex = 0; SetPhase(Phase::Enter); }
    void CastSetup() { slot = 0; castStep = 0; retries = 0; SetPhase(Phase::Cast); }
    // Return to the normal Daily / Abyss state machine after an acquisition.
    // The caller has just refreshed the live tasks and owned Kibo.
    template<class Backend> void Resume(Backend& b) {
        batch = plan.preview.front();
        slot = castStep = retries = stalls = 0;
        counts.clear(); pendingCheck = false;
        if (options.farmMode) {
            if (!b.Unlocked()) throw std::runtime_error("The target Abyss mode or level is locked");
            PrepareHeroes(b); Snapshot(); SetPhase(Phase::AbyssEnter);
        } else {
            if (!Target()) Search(b);
            if (!Target()) throw std::runtime_error("Search for a dungeon or enter a valid dungeon ID");
            SetPhase(Phase::Swap);
        }
    }
    template<class Backend> void Command(Action action, Backend& b) {
        if (action == Action::Stop) { Stop(); return; }
        if (running) return;
        if (action == Action::Scan) { Scan(b,true); notices.clear(); error.clear(); return; }
        if (action == Action::Search) { Search(b); error.clear(); return; }
        if (action == Action::None || action == Action::Rebind) return;
        error.clear(); notices.clear(); scene = b.SceneStatus();
        single = action == Action::Start ? Action::None : action;
        counts.clear(); batch.reset(); heroes.clear();
        if (action == Action::Acquire) {
            Scan(b);
            Exhausted();
            return;
        }
        if (action == Action::StepSwap && (scene.abyss || scene.dungeon))
            throw std::runtime_error("Swap requires the overworld");
        if ((action == Action::StepActivate || action == Action::StepRetry) && !scene.abyss)
            throw std::runtime_error("Abyss step requires an active Abyss scene");
        if (action == Action::StepCast || action == Action::StepRetry || action == Action::StepActivate) {
            if (scene.abyss && scene.dungeonId != 34760) throw std::runtime_error("Wrong Abyss dungeon");
            Scan(b);
            batch = b.ActiveBatch(catalog);
            if (batch->slots.empty()) throw std::runtime_error("No active catalog slot");
        }
        if (action == Action::Start || action == Action::StepSwap || action == Action::StepEnter) {
            if (!Prepare(b)) { Exhausted(); return; }
        }
        if (action == Action::Start || action == Action::StepEnter) {
            if (options.farmMode) {
                if (scene.abyss && scene.dungeonId != 34760) throw std::runtime_error("Wrong Abyss dungeon");
                if (scene.dungeon && !scene.abyss) throw std::runtime_error("Exit Daily before starting Abyss");
                if (!b.Unlocked()) throw std::runtime_error("The target Abyss mode or level is locked");
                PrepareHeroes(b);
            } else {
                if (scene.abyss) throw std::runtime_error("Exit Abyss before starting Daily Entrust");
                if (!Target()) Search(b);
                if (!Target()) throw std::runtime_error("Search for a dungeon or enter a valid dungeon ID");
            }
        }
        running = true; stalls = 0; pendingCheck = false;
        switch (action) {
        case Action::Start:
            if (options.farmMode) { Snapshot(); SetPhase(scene.abyss ? Phase::Quit : Phase::AbyssEnter); }
            else SetPhase(scene.dungeon ? Phase::Exit : Phase::Swap);
            break;
        case Action::StepSwap: SetPhase(Phase::Swap); break;
        case Action::StepEnter: if (options.farmMode) SetPhase(Phase::AbyssEnter); else EnterSetup(); break;
        case Action::StepCast: CastSetup(); break;
        case Action::StepExit: SetPhase(scene.abyss ? Phase::Quit : Phase::Exit); break;
        case Action::StepActivate: SetPhase(Phase::Activate); break;
        case Action::StepRetry: SetPhase(Phase::Retry); break;
        default: Stop(); break;
        }
    }
    template<class Backend> void Tick(double dt, Backend& b) {
        dt = std::isfinite(dt) ? std::clamp(dt, 0.0, .5) : 0; clock += dt;
        if (!running) return;
        timer += dt; scene = b.SceneStatus();
        switch (phase) {
        case Phase::Swap: {
            if (!batch && !Prepare(b)) { Exhausted(); break; }
            auto current = b.Formation();
            if (current.empty()) throw std::runtime_error("The active formation has no hero slots");
            // Do not silently skip a requested pet in an empty hero slot
            if (current.size() < batch->slots.size()) throw std::runtime_error("The formation has fewer heroes than the planned batch");
            for (std::size_t i{}; i < batch->slots.size(); ++i) if (!current[i].hero) throw std::runtime_error("A planned formation slot has no hero");
            bool matched = true;
            for (std::size_t i{}; i < batch->slots.size(); ++i) matched &= current[i].pet == batch->slots[i].guid;
            if (matched && (!sent || timer >= options.swapDelay)) {
                Notify(Event::Swapped); if (single == Action::StepSwap) Done(); else { Snapshot(); EnterSetup(); } break;
            }
            if (sent && timer >= 3.5) { if (++retries >= 3) throw std::runtime_error("Formation replacement timed out"); sent = false; timer = 0; }
            if (!sent) {
                Validate(b);
                sent = true; timer = 0;
                // A submitted request is verified from actual formation state
                b.Swap(WearPets(std::move(current), *batch));
            }
            break;
        }
        case Phase::Enter:
            if (scene.dungeon) {
                if (sent) workingMode = resolvedMode;
                SetPhase(Phase::WaitDungeon); break;
            }
            if (!sent) {
                // Other slots can finish between the first progress sample
                // and this dispatch. Rotate without counting the same run twice.
                if (single != Action::None) Validate(b);
                else if (Progress(b).second) {
                    if (!Prepare(b)) { Exhausted(); break; }
                    SetPhase(Phase::Swap);
                    break;
                }
                resolvedMode = modes.at(modeIndex); sent = true; timer = 0;
                if (!b.Enter(resolvedMode, Target(), options.dungeonIdOverride || resolvedKind != "entrust" ? Target() : resolvedEntrust)) {
                    if (++modeIndex >= modes.size()) throw std::runtime_error("Dungeon entry route unavailable");
                    sent = false;
                }
            } else if (timer >= 5) {
                if (++modeIndex >= modes.size()) throw std::runtime_error("Dungeon entry timed out for all selected modes");
                sent = false; timer = 0;
            }
            break;
        case Phase::WaitDungeon:
            if (scene.dungeon && !scene.abyss && scene.dungeonId == Target() && Ready() && timer >= options.enterWait) {
                Notify(Event::Entered); if (single == Action::StepEnter) Done(); else CastSetup();
            } else Timeout(25, "Dungeon loading timed out");
            break;
        case Phase::Cast: CastTick(b); break;
        case Phase::Exit:
        case Phase::Quit: {
            const bool abyss = phase == Phase::Quit; const bool inside = abyss ? scene.abyss : scene.dungeon;
            if (!inside) { SetPhase(abyss ? Phase::AbyssWorld : Phase::WaitWorld); break; }
            if (!sent) { sent = true; timer = 0; b.Exit(abyss, false, workingMode == 1); }
            else if (!fallback && scene.loaded && !scene.exiting && timer >= 4.5) { fallback = true; b.Exit(abyss, true, workingMode == 1); }
            else Timeout(20, "Dungeon exit timed out");
            break;
        }
        case Phase::WaitWorld:
        case Phase::AbyssWorld: {
            const bool abyss = phase == Phase::AbyssWorld;
            if (!scene.dungeon && !scene.abyss && Ready() && timer >= options.exitWait) {
                if (single == Action::StepExit) { Done(); break; }
                if (abyss) {
                    if (!Prepare(b)) { Exhausted(); break; }
                    PrepareHeroes(b); Snapshot(); SetPhase(Phase::AbyssEnter);
                } else {
                    // Initial exit is preparation, not a completed farming run
                    if (counts.empty()) { SetPhase(Phase::Swap); break; }
                    const auto [gained, done] = Progress(b); if (!AccountProgress(gained, done)) break;
                    if (done) {
                        if (!Prepare(b)) { Exhausted(); break; } SetPhase(Phase::Swap);
                    } else EnterSetup();
                }
            } else Timeout(25, "Overworld loading timed out");
            break;
        }
        case Phase::AbyssEnter:
            if (scene.abyss) { SetPhase(Phase::AbyssReady); break; }
            if (!sent) { sent = true; timer = 0; if (!batch) throw std::runtime_error("No Abyss batch is available"); Validate(b); b.EnterAbyss(*batch, heroes); }
            else Timeout(20, "Abyss entry timed out");
            break;
        case Phase::AbyssReady:
            b.DismissPopup(clock);
            if (scene.abyss && scene.dungeonId == 34760 && Ready() && scene.proxyReady && timer >= options.enterWait && (!scene.popup || timer >= 3.5)) {
                if (single == Action::StepEnter) Done(); else { Snapshot(); SetPhase(Phase::Activate); }
            } else Timeout(25, "Abyss loading timed out");
            break;
        case Phase::Activate:
            if (!scene.abyss || scene.dungeonId != 34760) throw std::runtime_error("Left Abyss during combat activation");
            b.DismissPopup(clock); if (scene.popup && timer < 2) break;
            if (!scene.trigger) {
                if (triggerGone < 0) triggerGone = timer;
                if (timer - triggerGone >= .1) { if (single == Action::StepActivate) Done(); else CastSetup(); }
                break;
            }
            triggerGone = -1;
            if (activation == 0 && batch) Validate(b);
            if (activation == 0) { ++activation; b.Activate(scene.trigger, false); }
            else if (activation == 1 && timer >= .8) { ++activation; b.Activate(scene.trigger, true); }
            else if (activation == 2 && timer >= 1.8) { ++activation; b.Activate(scene.trigger, false); }
            else Timeout(9, "Abyss combat trigger did not activate");
            break;
        case Phase::Check: {
            if (!scene.abyss) throw std::runtime_error("Left Abyss before progress confirmation");
            if (timer < .25 || (timer < nextPoll && timer < 1.2)) break;
            nextPoll = timer + .25;
            const auto [gained, done] = Progress(b);
            if (done || gained > 0) { AccountProgress(gained, done); pendingCheck = false; SetPhase(done ? Phase::Quit : Phase::Retry); }
            else if (timer >= 1.2) { pendingCheck = true; SetPhase(Phase::Retry); }
            break;
        }
        case Phase::Retry:
            if (!scene.abyss || scene.dungeonId != 34760) throw std::runtime_error("Left Abyss before retry");
            if (pendingCheck) {
                const auto [gained,done] = Progress(b);
                if (done || gained) {
                    pendingCheck = false;
                    AccountProgress(gained,done);
                    if (done) { SetPhase(Phase::Quit); break; }
                }
            } else if (single == Action::StepRetry) Validate(b);
            else if (Progress(b).second) { SetPhase(Phase::Quit); break; }
            retryPosition = scene.position; resetSeen = false; b.Retry(); SetPhase(Phase::WaitRetry); break;
        case Phase::WaitRetry: {
            b.DismissPopup(clock); double distance{};
            for (int i{}; i < 3; ++i) distance += std::pow(scene.position[i] - retryPosition[i], 2);
            resetSeen |= !scene.loaded || !scene.controlled || !scene.abyss || (timer >= .45 && (scene.trigger || distance >= 9));
            const double wait = scene.trigger ? std::min(.4, options.enterWait) : std::max(.6, options.enterWait);
            if (resetSeen && scene.abyss && Ready() && scene.proxyReady && timer >= wait && (scene.trigger || timer >= 2.2)) {
                if (single == Action::StepRetry) { Done(); break; }
                const auto [gained, done] = Progress(b);
                if (pendingCheck) { pendingCheck = false; if (!AccountProgress(gained, done)) break; }

                SetPhase(done ? Phase::Quit : Phase::Activate);
            } else Timeout(25, "Abyss retry did not reset the scene");
            break;
        }
        default: break;
        }
    }
private:
    std::map<int,int> counts; std::vector<int> modes; std::size_t modeIndex{};
    bool sent{}, fallback{}; int activation{};
    double nextPoll{}, triggerGone{-1}, lastSwitch{}, lastFire{}; std::array<float,3> retryPosition{};
    bool Ready() const { return scene.loaded && scene.controlled; }
    void Timeout(double seconds, const char* reason) const { if (timer >= seconds) throw std::runtime_error(reason); }
    template<class Backend> bool Pending(Backend& b,const Slot& expected) {
        const auto live = b.Refresh(Batch{0,0,{expected}},options.excludeWorking);
        if (live.size() != 1 || live.front().species != expected.species || live.front().count < expected.count)
            throw std::runtime_error("Active Kibo catalog changed");
        return !live.front().done;
    }
    template<class Backend> void CastTick(Backend& b) {
        if (single != Action::StepCast && !(options.farmMode ? scene.abyss : scene.dungeon && !scene.abyss)) throw std::runtime_error("Left the dungeon during skill casting");
        if (single != Action::StepCast && scene.dungeonId != (options.farmMode ? 34760 : Target()))
            throw std::runtime_error("Dungeon changed during casting");
        const int maximum = static_cast<int>(batch->slots.size());
        if (slot >= maximum) {
            if (single == Action::StepCast) Done(); else SetPhase(options.farmMode ? Phase::Check : Phase::Exit); return;
        }
        if (scene.abyss) b.DismissPopup(clock);
        const auto& expected = batch->slots.at(slot);
        const bool controlled = scene.loaded && scene.controlled && scene.controlIndex == slot &&
            scene.pet == expected.guid && scene.hero && (heroes.empty() || heroes.at(slot) == scene.hero);
        if ((castStep == 2 || castStep == 3) && !controlled)
            throw std::runtime_error("Active Kibo changed during cast");
        if (castStep == 0) {
            if (controlled) { castStep = 2; timer = 0; return; }
            b.Switch(slot, false); switchAttempts = 1; lastSwitch = 0; castStep = 1; timer = 0;
        } else if (castStep == 1) {
            if (controlled) { castStep = 2; timer = 0; }
            else if (timer >= 3.5) throw std::runtime_error("Formation control switch was not confirmed");
            else if (timer - lastSwitch >= .2) { b.Switch(slot, switchAttempts % 2 == 0); ++switchAttempts; lastSwitch = timer; }
        } else if (castStep == 2) {
            // An earlier slot can finish a species while this batch is casting.
            // Skip only that species, then reconcile once after all slots.
            if (!Pending(b,expected)) { ++slot; castStep = 0; timer = 0; return; }
            beforeSkill = b.SkillStatus();
            if (!beforeSkill.id) throw std::runtime_error("Active Kibo skill unavailable");
            b.Fire(); retries = 1; lastFire = 0; castStep = 3; timer = 0;
        } else if (castStep == 3) {
            const auto current = b.SkillStatus();
            if (current.id != beforeSkill.id) throw std::runtime_error("Active Kibo skill changed");
            if (CastConfirmed(current, beforeSkill)) { ++casts; Notify(Event::Cast); castStep = 4; timer = 0; }
            else if (timer >= 1.8) { Notify(Event::Unconfirmed, slot + 1); castStep = 4; timer = 0; }
            else if (timer - lastFire >= .12) {
                if (!Pending(b,expected)) { castStep = 4; timer = 0; return; }
                b.Fire(); lastFire = timer; ++retries;
            }
        } else if (timer >= options.castDelay) { ++slot; castStep = 0; retries = 0; timer = 0; }
    }
};
} // namespace ksa
