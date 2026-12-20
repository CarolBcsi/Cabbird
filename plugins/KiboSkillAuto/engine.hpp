// SPDX-License-Identifier: AGPL-3.0-only
#pragma once
#include "model.hpp"
#include <deque>
#include <stdexcept>
namespace ksa {
struct Options {
    int farmMode{}, enterMode{}, stallLimit{3};
    std::uint32_t dungeonIdOverride{};
    bool excludeWorking{true}, allowDuplicateSpecies{true};
    double swapDelay{.35}, enterWait{.8}, castDelay{.15}, exitWait{1};
    // Game table text, not UI copy; matches upstream's default search term
    std::string dungeonKeyword{"\u94f6\u5149\u95ea\u95ea"};
};
enum class Phase { Idle, Swap, Enter, WaitDungeon, Cast, Exit, WaitWorld, AbyssEnter, AbyssReady,
    Activate, Check, Retry, WaitRetry, Quit, AbyssWorld };
enum class Action { None, Scan, Search, Start, Stop, StepSwap, StepEnter, StepCast, StepExit, StepActivate, StepRetry, Rebind };
enum class Event { Stopped, Complete, Swapped, Entered, Cast, Unconfirmed, Progress, Stalled, SingleDone, ModeChanged };
struct Notice { Event event{}; int value{}; };
class Engine {
public:
    Options options; Phase phase{Phase::Idle}; Action single{Action::None};
    Scene scene; Skill beforeSkill; Plan plan; std::vector<Entry> catalog; std::vector<Pet> pets;
    std::vector<Dungeon> dungeons; std::optional<Batch> batch;
    std::vector<Guid> heroes; std::deque<Notice> notices;
    int runs{}, casts{}, stalls{}, workingMode{}, slot{}, castStep{}, retries{}, switchAttempts{};
    bool running{}, pendingCheck{}, resetSeen{};
    double timer{}, clock{}; std::string error, dungeonReport;
    int resolvedId{}, resolvedEntrust{}, resolvedMode{1}; std::string resolvedName, resolvedKind;

    void SetPhase(Phase value) { phase = value; timer = 0; sent = fallback = false; activation = 0; triggerGone = -1; }
    void Notify(Event e, int n = 0) { if (notices.size() == 80) notices.pop_front(); notices.push_back({e,n}); }
    void Stop() { running = false; single = Action::None; SetPhase(Phase::Idle); Notify(Event::Stopped); }
    void Fail(std::string reason) { error = std::move(reason); Stop(); }
    void Done() { single = Action::None; running = false; SetPhase(Phase::Idle); Notify(Event::SingleDone); }
    void Configure(Options value) {
        if (options.farmMode != value.farmMode) {
            Stop(); heroes.clear(); pendingCheck = false; workingMode = 0; batch.reset(); Notify(Event::ModeChanged);
        }
        options = std::move(value); plan = BuildPlan(catalog, options.allowDuplicateSpecies);
    }
    int Target() const { return options.dungeonIdOverride ? static_cast<int>(options.dungeonIdOverride) : resolvedId; }
    template<class Backend> void Scan(Backend& b) {
        // Preview is independent of dungeon availability. Verify unlock on entry.
        auto scanned = b.Scan(options.excludeWorking);
        auto nextPlan = BuildPlan(scanned.first, options.allowDuplicateSpecies);
        catalog = std::move(scanned.first);
        pets = std::move(scanned.second);
        plan = std::move(nextPlan);
    }
    template<class Backend> void Search(Backend& b) {
        auto found = b.Search(options.dungeonKeyword, dungeonReport); SortDungeons(found); dungeons = std::move(found);
        resolvedId = resolvedEntrust = 0; resolvedName.clear(); resolvedKind.clear();
        if (!dungeons.empty()) SelectDungeon(dungeons.front());
    }
    void SelectDungeon(const Dungeon& d) { resolvedId = d.dungeon; resolvedEntrust = d.id; resolvedName = d.name; resolvedKind = d.kind; resolvedMode = d.mode; }
    template<class Backend> bool Prepare(Backend& b) {
        Scan(b); if (plan.preview.empty()) { batch.reset(); return false; }
        batch = plan.preview.front(); slot = castStep = retries = 0; return true;
    }
    template<class Backend> void Snapshot(Backend& b) {
        Scan(b); counts.clear();
        if (batch) for (auto& sl : batch->slots) for (auto& e : catalog) if (e.species == sl.species) { counts[e.species] = e.count; sl.count = e.count; }
    }
    template<class Backend> std::pair<int,bool> Progress(Backend& b, bool update) {
        Scan(b); int gained{}; bool done{}; std::set<int> seen;
        if (batch) for (auto& sl : batch->slots) {
            if (!seen.insert(sl.species).second) continue;
            for (auto& e : catalog) if (e.species == sl.species) {
                const auto it = counts.find(e.species);
                gained += std::max(0, e.count - (it == counts.end() ? e.count : it->second)); done |= e.done;
                if (update) counts[e.species] = e.count;
            }
        }
        if (update && batch) for (auto& sl : batch->slots) for (const auto& e : catalog) if (e.species == sl.species) sl.count = e.count;
        return {gained, done};
    }
    bool AccountProgress(int gained, bool done) {
        ++runs; Notify(Event::Progress, gained);
        if (done || gained > 0) stalls = 0; else { ++stalls; Notify(Event::Stalled, stalls); }
        if (stalls >= options.stallLimit) { Fail("Catalog progress did not increase within the configured stall limit"); return false; }
        return true;
    }
    void EnterSetup() { modes = EnterModes(options.enterMode, workingMode, resolvedKind); modeIndex = 0; SetPhase(Phase::Enter); }
    void CastSetup(bool fireFirst = false) { slot = 0; castStep = fireFirst ? 2 : 0; retries = 0; SetPhase(Phase::Cast); }
    template<class Backend> void Command(Action action, Backend& b) {
        if (action == Action::Stop) { Stop(); return; }
        if (action == Action::Scan) { Scan(b); error.clear(); return; }
        if (action == Action::Search) { Search(b); return; }
        if (running || action == Action::None || action == Action::Rebind) return;
        // Every command below can operate the game, including debug single steps.
        b.RequireCatalogSnapshot();
        error.clear(); scene = b.SceneStatus(); single = action == Action::Start ? Action::None : action;
        if (action == Action::Start || action == Action::StepSwap || (action == Action::StepEnter && options.farmMode)) {
            if (!Prepare(b)) { single = Action::None; Notify(Event::Complete); return; }
        }
        if (action == Action::Start || action == Action::StepEnter) {
            if (options.farmMode) {
                if (!b.Unlocked()) throw std::runtime_error("The target Abyss mode or level is locked");
                heroes = b.AbyssHeroes();
            } else {
                if (scene.abyss) throw std::runtime_error("Exit Abyss before starting Daily Entrust");
                if (!Target()) Search(b);
                if (!Target()) throw std::runtime_error("Search for a dungeon or enter a valid dungeon ID");
            }
        }
        running = true; stalls = 0; pendingCheck = false;
        switch (action) {
        case Action::Start:
            if (options.farmMode) { Snapshot(b); SetPhase(scene.abyss ? Phase::Quit : Phase::AbyssEnter); }
            else SetPhase(scene.dungeon ? Phase::Exit : Phase::Swap);
            break;
        case Action::StepSwap: SetPhase(Phase::Swap); break;
        case Action::StepEnter: if (options.farmMode) SetPhase(Phase::AbyssEnter); else EnterSetup(); break;
        case Action::StepCast: if (options.farmMode) heroes = b.AbyssHeroes(); CastSetup(); break;
        case Action::StepExit: SetPhase(options.farmMode || scene.abyss ? Phase::Quit : Phase::Exit); break;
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
            if (!batch && !Prepare(b)) { Notify(Event::Complete); Stop(); break; }
            auto current = b.Formation();
            if (current.empty()) throw std::runtime_error("The active formation has no hero slots");
            // Do not silently skip a requested pet in an empty hero slot
            if (current.size() < batch->slots.size()) throw std::runtime_error("The formation has fewer heroes than the planned batch");
            for (std::size_t i{}; i < batch->slots.size(); ++i) if (!current[i].hero) throw std::runtime_error("A planned formation slot has no hero");
            bool matched = true;
            for (std::size_t i{}; i < batch->slots.size(); ++i) matched &= current[i].pet == batch->slots[i].guid;
            if (matched && (!sent || timer >= options.swapDelay)) {
                Notify(Event::Swapped); if (single == Action::StepSwap) Done(); else { Snapshot(b); EnterSetup(); } break;
            }
            if (sent && timer >= 3.5) { if (++retries >= 3) throw std::runtime_error("Formation replacement timed out"); sent = false; timer = 0; }
            if (!sent) {
                sent = true; timer = 0;
                // A submitted request is verified from actual formation state
                b.Swap(WearPets(std::move(current), *batch));
            }
            break;
        }
        case Phase::Enter:
            if (scene.dungeon) { workingMode = resolvedMode; SetPhase(Phase::WaitDungeon); break; }
            if (!sent) {
                resolvedMode = modes.at(modeIndex); sent = true; timer = 0;
                b.Enter(resolvedMode, Target(), options.dungeonIdOverride ? Target() : resolvedEntrust);
            } else if (timer >= 5) {
                if (++modeIndex >= modes.size()) throw std::runtime_error("Dungeon entry timed out for all selected modes");
                sent = false; timer = 0;
            }
            break;
        case Phase::WaitDungeon:
            if (scene.dungeon && Ready() && timer >= options.enterWait) {
                Notify(Event::Entered); if (single == Action::StepEnter) Done(); else CastSetup();
            } else Timeout(25, "Dungeon loading timed out");
            break;
        case Phase::Cast: CastTick(b); break;
        case Phase::Exit:
        case Phase::Quit: {
            const bool abyss = phase == Phase::Quit; const bool inside = abyss ? scene.abyss : scene.dungeon;
            if (!inside) { SetPhase(abyss ? Phase::AbyssWorld : Phase::WaitWorld); break; }
            if (!sent) { sent = true; timer = 0; b.Exit(abyss, false); }
            else if (!fallback && scene.loaded && !scene.exiting && timer >= 4.5) { fallback = true; b.Exit(abyss, true); }
            else Timeout(20, "Dungeon exit timed out");
            break;
        }
        case Phase::WaitWorld:
        case Phase::AbyssWorld: {
            const bool abyss = phase == Phase::AbyssWorld;
            if (!scene.dungeon && !scene.abyss && Ready() && timer >= options.exitWait) {
                if (single == Action::StepExit) { Done(); break; }
                if (abyss) {
                    if (!Prepare(b)) { Notify(Event::Complete); Stop(); break; }
                    heroes = b.AbyssHeroes(); Snapshot(b); SetPhase(Phase::AbyssEnter);
                } else {
                    // Initial exit is preparation, not a completed farming run
                    if (counts.empty()) { SetPhase(Phase::Swap); break; }
                    const auto [gained, done] = Progress(b, true); if (!AccountProgress(gained, done)) break;
                    if (done) {
                        if (!Prepare(b)) { Notify(Event::Complete); Stop(); break; } SetPhase(Phase::Swap);
                    } else EnterSetup();
                }
            } else Timeout(25, "Overworld loading timed out");
            break;
        }
        case Phase::AbyssEnter:
            if (scene.abyss) { SetPhase(Phase::AbyssReady); break; }
            if (!sent) { sent = true; timer = 0; if (!batch) throw std::runtime_error("No Abyss batch is available"); b.EnterAbyss(*batch, heroes); }
            else Timeout(20, "Abyss entry timed out");
            break;
        case Phase::AbyssReady:
            b.DismissPopup(clock);
            if (scene.abyss && Ready() && scene.proxyReady && timer >= options.enterWait && (!scene.popup || timer >= 3.5)) {
                if (single == Action::StepEnter) Done(); else { Snapshot(b); SetPhase(Phase::Activate); }
            } else Timeout(25, "Abyss loading timed out");
            break;
        case Phase::Activate:
            if (!scene.abyss && single != Action::StepActivate) throw std::runtime_error("Left Abyss during combat activation");
            b.DismissPopup(clock); if (scene.popup && timer < 2) break;
            if (!scene.trigger) {
                if (triggerGone < 0) triggerGone = timer;
                if (timer - triggerGone >= .1) { if (single == Action::StepActivate) Done(); else CastSetup(true); }
                break;
            }
            triggerGone = -1;
            if (activation == 0) { ++activation; b.Activate(scene.trigger, false); }
            else if (activation == 1 && timer >= .8) { ++activation; b.Activate(scene.trigger, true); }
            else if (activation == 2 && timer >= 1.8) { ++activation; b.Activate(scene.trigger, false); }
            else Timeout(9, "Abyss combat trigger did not activate");
            break;
        case Phase::Check: {
            if (!scene.abyss) throw std::runtime_error("Left Abyss before progress confirmation");
            if (timer < .25) break;
            const auto [gained, done] = Progress(b, false);
            if (done || gained > 0) { Progress(b, true); AccountProgress(gained, done); pendingCheck = false; SetPhase(done ? Phase::Quit : Phase::Retry); }
            else if (timer >= 1.2) { pendingCheck = true; SetPhase(Phase::Retry); }
            break;
        }
        case Phase::Retry:
            if (!scene.abyss) { SetPhase(Phase::AbyssWorld); break; }
            retryPosition = scene.position; resetSeen = false; b.Retry(); SetPhase(Phase::WaitRetry); break;
        case Phase::WaitRetry: {
            b.DismissPopup(clock); double distance{};
            for (int i{}; i < 3; ++i) distance += std::pow(scene.position[i] - retryPosition[i], 2);
            resetSeen |= !scene.loaded || !scene.controlled || !scene.abyss || (timer >= .45 && (scene.trigger || distance >= 9));
            const double wait = scene.trigger ? std::min(.4, options.enterWait) : std::max(.6, options.enterWait);
            if (resetSeen && scene.abyss && Ready() && scene.proxyReady && timer >= wait && (scene.trigger || timer >= 2.2)) {
                if (single == Action::StepRetry) { Done(); break; }
                const auto [gained, done] = Progress(b, pendingCheck);
                if (pendingCheck) { pendingCheck = false; if (!AccountProgress(gained, done)) break; }
                else Snapshot(b);
                SetPhase(done ? Phase::Quit : Phase::Activate);
            } else Timeout(25, "Abyss retry did not reset the scene");
            break;
        }
        default: break;
        }
    }
private:
    std::map<int,int> counts; std::vector<int> modes; std::size_t modeIndex{};
    bool sent{}, fallback{}; int activation{}, preEntity{}; Guid preHero{};
    double triggerGone{-1}, lastSwitch{}, lastFire{}; std::array<float,3> retryPosition{};
    bool Ready() const { return scene.loaded && scene.controlled; }
    void Timeout(double seconds, const char* reason) const { if (timer >= seconds) throw std::runtime_error(reason); }
    template<class Backend> void CastTick(Backend& b) {
        if (!(options.farmMode || scene.abyss ? scene.abyss : scene.dungeon) && single != Action::StepCast) throw std::runtime_error("Left the dungeon during skill casting");
        const int maximum = batch ? static_cast<int>(batch->slots.size()) : 3;
        if (slot >= maximum) {
            if (single == Action::StepCast) Done(); else SetPhase(options.farmMode ? Phase::Check : Phase::Exit); return;
        }
        if (options.farmMode || scene.abyss) b.DismissPopup(clock);
        if (castStep == 0) {
            preHero = scene.hero; preEntity = scene.entity;
            if (scene.controlIndex == slot && scene.controlled) { castStep = 2; timer = 0; return; }
            b.Switch(slot, false); switchAttempts = 1; lastSwitch = 0; castStep = 1; timer = 0;
        } else if (castStep == 1) {
            const bool changed = (scene.entity && preEntity && scene.entity != preEntity) || (scene.hero && preHero && scene.hero != preHero);
            if (scene.controlled && (scene.controlIndex == slot || changed || (slot == 0 && timer >= .35))) { castStep = 2; timer = 0; }
            else if (timer >= 3.5) { castStep = 2; timer = 0; }
            else if (timer - lastSwitch >= .2) { b.Switch(slot, switchAttempts % 2 == 0); ++switchAttempts; lastSwitch = timer; }
        } else if (castStep == 2) {
            beforeSkill = b.SkillStatus(); b.Fire(); retries = 1; lastFire = 0; castStep = 3; timer = 0;
        } else if (castStep == 3) {
            const auto current = b.SkillStatus();
            if (CastConfirmed(current, beforeSkill)) { ++casts; Notify(Event::Cast); castStep = 4; timer = 0; }
            else if (timer >= 1.8) { Notify(Event::Unconfirmed, slot + 1); castStep = 4; timer = 0; }
            else if (timer - lastFire >= .12) { b.Fire(); lastFire = timer; ++retries; }
        } else if (timer >= options.castDelay) { ++slot; castStep = 0; retries = 0; timer = 0; }
    }
};
} // namespace ksa
