// SPDX-License-Identifier: AGPL-3.0-only
// PR #353: z1364525045 | Native C++ port: CarolBicsi
#pragma once
#include "engine.hpp"

namespace ksa {
// One run starts at the user's Start button. A return to farming does not
// clear the set of spent targets or turn an unconfirmed request into a retry.
class Fill {
    enum class Stage { Choose, Evolution, Travel, Spawn, Weaken, Capture, Inventory, Hatch, Capacity, Rescan };
    Stage stage{Stage::Choose};
    std::set<int> attempted, visited;
    std::set<std::uint32_t> submitted;
    int species{}, misses{}, world{}, entity{};
    std::uint64_t uuid{};
    bool closeRequested{};
    std::string name;
    Guid guid{};
    std::uint32_t stake{}, egg{};
    double elapsed{}, poll{};
    void Advance(Stage next) { stage = next; elapsed = poll = 0; }
    void Target(const Gap& gap) {
        species = gap.species;
        name = gap.name;
        attempted.insert(species);
    }
    template<class Game> bool CaptureNearby(Engine& e,Game& b) {
        const auto target = b.Nearby(*e.acquisition,e.scene.position,attempted);
        if (!target) return false;
        Target(*e.acquisition->Find(target->petId));
        if (!b.MissingNow(species)) { Advance(Stage::Rescan); return true; }
        e.Notify(Event::Catching,0,name);
        if (!target->catchable) {
            world = b.WorldId();
            entity = target->entityId;
            uuid = target->uuid;
            Advance(Stage::Weaken);
            return true;
        }
        b.Capture(*target,e.options.cards);
        Advance(Stage::Capture);
        return true;
    }
    template<class Game> void HatchNext(Engine& e,Game& b) {
        const auto eggs = b.Eggs();
        const Egg* chosen{};
        const Gap* target{};
        double best{};
        bool shortage{};
        for (const auto& [id,gap] : e.acquisition->missing) {
            if (attempted.contains(id) || !gap.idleEggs || !gap.base.empty() || Manual(gap.kind)) continue;
            for (const auto& hint : gap.hints) {
                if (!hint.idle || hint.fraction <= best) continue;
                for (const auto& item : eggs) {
                    if (item.id != static_cast<std::uint32_t>(hint.id) || !item.idle || submitted.contains(item.guid)) continue;
                    if (!b.HasCard(item.card)) { shortage = true; continue; }
                    best = hint.fraction;
                    chosen = &item;
                    target = &gap;
                    break;
                }
            }
        }
        if (!chosen) {
            if (shortage) e.Notify(Event::MissingCard);
            e.Finish();
            return;
        }
        stake = b.FreeStake(eggs);
        if (!stake) {
            if (e.notices.empty() || e.notices.back().event != Event::Full) e.Notify(Event::Full);
            Advance(Stage::Capacity);
            return;
        }
        Target(*target);
        if (!b.MissingNow(species)) { Advance(Stage::Rescan); return; }
        egg = chosen->guid;
        submitted.insert(egg);
        e.Notify(Event::Hatch,0,name);
        b.Hatch(stake,egg);
        Advance(Stage::Hatch);
    }
    template<class Game> void Choose(Engine& e,Game& b) {
        const auto& plan = *e.acquisition;
        if (e.options.autoEvolve) {
            for (const auto& [id,gap] : plan.missing) {
                if (gap.sources.empty() || attempted.contains(id)) continue;
                Target(gap);
                guid = gap.sources.front();
                if (!b.MissingNow(id)) { Advance(Stage::Rescan); return; }
                e.Notify(Event::Evolving,0,name);
                b.Evolve(guid,id);
                closeRequested = false;
                Advance(Stage::Evolution);
                return;
            }
        }
        if (e.options.autoCapture && plan.capturable && misses < 20) {
            if (CaptureNearby(e,b)) return;
            world = b.WorldId();
            if (auto* next = NextPoint(plan,world,e.scene.position,attempted,visited)) {
                visited.insert(static_cast<int>(next - kCapturePoints));
                name = plan.Find(next->petId)->name;
                e.Notify(Event::Moving,0,name);
                b.Move(*next);
                Advance(Stage::Travel);
                return;
            }
        }
        if (e.single != Action::Acquire && !e.plan.preview.empty()) e.Resume(b);
        else if (e.options.autoHatch && plan.withEggs) HatchNext(e,b);
        else e.Finish();
    }
public:
    template<class Game> void Tick(Engine& e,Game& b,double dt) {
        if (!e.running || e.phase != Phase::Fill) return;
        dt = std::isfinite(dt) ? std::clamp(dt,0.,.5) : 0;
        elapsed += dt;
        e.clock += dt;
        if (elapsed < poll) return;
        poll = elapsed + .2;
        e.scene = b.SceneStatus();
        if (e.scene.dungeon || e.scene.abyss || !e.scene.controlled || !e.scene.loaded || !e.scene.proxyReady)
            throw std::runtime_error("Acquisition needs a loaded overworld");
        switch (stage) {
        case Stage::Choose:
            Choose(e,b);
            break;
        case Stage::Evolution:
            if (b.Owns(guid,species)) {
                if (!closeRequested) closeRequested = b.CloseEvolution();
                if (elapsed >= 5) {
                    e.Notify(Event::Evolved,0,name);
                    Advance(Stage::Rescan);
                }
            } else if (elapsed >= 15) throw std::runtime_error("Evolution result not confirmed");
            break;
        case Stage::Travel:
            if (world != b.WorldId()) throw std::runtime_error("Capture scene changed");
            if (b.Arrived()) Advance(Stage::Spawn);
            else if (elapsed >= 5) throw std::runtime_error("Capture movement timed out");
            break;
        case Stage::Spawn:
            if (elapsed < 3) return;
            b.Release();
            if (world != b.WorldId()) throw std::runtime_error("Capture scene changed");
            if (!CaptureNearby(e,b)) {
                if (misses == 0 || misses == 3) b.CloseResult("pageGetPet");
                e.Notify(Event::NoSpawn,++misses,name);
                Advance(Stage::Choose);
            }
            break;
        case Stage::Weaken:
            if (world != b.WorldId() || elapsed >= 20) throw std::runtime_error("Boss capture timed out or scene changed");
            if (b.Weaken(entity,uuid,species,e.scene.position,e.options.cards)) Advance(Stage::Capture);
            break;
        case Stage::Capture:
            guid = b.CaptureResult();
            if (guid) Advance(Stage::Inventory);
            break;
        case Stage::Inventory:
            if (b.Owns(guid,species)) {
                misses = 0;
                e.Notify(Event::Caught,0,name);
                Advance(Stage::Rescan);
            } else if (elapsed >= 15) throw std::runtime_error("Captured Kibo inventory not confirmed");
            break;
        case Stage::Hatch:
            if (b.Queued(stake,egg)) {
                e.Notify(Event::Queued,0,name);
                Advance(Stage::Rescan);
            } else if (elapsed >= 15) throw std::runtime_error("Egg assignment not confirmed");
            break;
        case Stage::Capacity:
            if (elapsed >= 30) Advance(Stage::Rescan);
            break;
        case Stage::Rescan:
            e.Scan(b);
            Advance(Stage::Choose);
            if (e.single != Action::Acquire && !e.plan.preview.empty() &&
                (!e.acquisition || e.acquisition->missing.empty())) e.Resume(b);
            else if (!e.acquisition || e.acquisition->missing.empty()) e.Finish();
            break;
        }
    }
};
} // namespace ksa
