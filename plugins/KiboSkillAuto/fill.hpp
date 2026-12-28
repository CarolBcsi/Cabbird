// SPDX-License-Identifier: AGPL-3.0-only
// PR #353: z1364525045 | Native C++ port: CarolBicsi
#pragma once
#include "engine.hpp"
#include <chrono>

namespace ksa {
// One run starts at the user's Start button. A return to farming does not
// clear the set of spent targets or turn an unconfirmed request into a retry.
struct RejectedCapture {};
class Fill {
    using Clock = std::chrono::steady_clock;
    enum class Stage { Choose, Evolution, Transfer, Travel, Settle, Spawn, Weaken, Capture, Inventory, Hatch, Capacity, Rescan };
    Stage stage{Stage::Choose};
    std::set<int> attempted, visited;
    std::map<int,int> failures;
    int travelPoint{-1};
    double noControl{};
    std::set<std::uint32_t> submitted;
    int species{}, misses{}, world{}, entity{};
    std::uint64_t uuid{};
    bool closeRequested{};
    std::string name;
    Guid guid{};
    std::uint32_t stake{}, egg{};
    double elapsed{}, poll{};
    int destination{}, requests{};
    Clock::time_point nextRequest{}, deadline{}, readyAt{};
    void Advance(Stage next) { stage = next; elapsed = poll = 0; }
    void Target(const Gap& gap) {
        species = gap.species;
        name = gap.name;
        attempted.insert(species);
    }
    template<class Game> bool CaptureNearby(Engine& e,Game& b) {
        if (b.WorldId()==200) return false;
        const auto target = b.Nearby(*e.acquisition,e.scene.position,attempted);
        if (!target) return false;
        Target(*e.acquisition->Find(target->petId));
        if (!b.MissingNow(species)) { Advance(Stage::Rescan); return true; }
        e.Notify(Event::Catching,0,name);
        world = b.WorldId();
        entity = target->entityId;
        uuid = target->uuid;
        Advance(b.TryCapture(entity,uuid,species,e.scene.position,e.options.cards,true)
            ? Stage::Capture : Stage::Weaken);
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
    template<class Game> void Transfer(Engine& e,Game& b,Clock::time_point now) {
        using namespace std::chrono_literals;
        if (!e.options.autoCapture) { Advance(Stage::Choose); return; }
        int here{};
        try {
            e.scene = b.SceneStatus();
            if (e.scene.controlled && e.scene.loaded && e.scene.proxyReady &&
                !e.scene.dungeon && !e.scene.abyss) here = b.WorldId();
        } catch (const std::runtime_error&) {
            // A map transition can temporarily remove the world and controller.
            if (now >= deadline) throw;
        }
        if (here == destination) {
            if (readyAt == Clock::time_point{}) {
                readyAt = now + 10s;
                e.Notify(Event::Arrived);
            }
            if (now >= readyAt) {
                misses = 0;
                Advance(Stage::Rescan);
            }
            return;
        }
        readyAt = {};
        if (now >= deadline) throw std::runtime_error("Capture map transfer timed out");
        if (!here) return;
        if (here != world) throw std::runtime_error("Capture map changed unexpectedly");
        if (requests >= 3 || now < nextRequest) return;
        ++requests;
        nextRequest = now + 15s;
        try { b.RequestMap(destination); }
        catch (const std::runtime_error&) { if (requests >= 3) throw; }
    }
    template<class Game> void Choose(Engine& e,Game& b,Clock::time_point now) {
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
        // Each valid point is visited at most once, even on a cross-map run.
        // A successful move is progress, not a failed capture attempt.
        if (e.options.autoCapture && plan.capturable) {
            if (CaptureNearby(e,b)) return;
            world = b.WorldId();
            if (auto* next = NextPoint(plan,world,e.scene.position,attempted,visited)) {
                travelPoint=static_cast<int>(next-kCapturePoints);
                name = plan.Find(next->petId)->name;
                e.Notify(Event::Moving,0,name);
                b.Move(*next);
                Advance(Stage::Travel);
                return;
            }
            if (world > 0) {
                if (const auto* other = NextPoint(plan,world,e.scene.position,attempted,visited,true)) {
                    destination = other->scene;
                    requests = 0;
                    nextRequest = readyAt = {};
                    deadline = now + std::chrono::seconds(90);
                    e.Notify(Event::Transfer,0,plan.Find(other->petId)->name);
                    Advance(Stage::Transfer);
                    return;
                }
            }
        }
        if (e.single != Action::Acquire && !e.plan.preview.empty()) e.Resume(b);
        else if (e.options.autoHatch && plan.withEggs) HatchNext(e,b);
        else e.Finish();
    }
public:
    const std::set<int>& Visited() const { return visited; }
    void ResumePoints(const std::set<int>& points) { visited=points; }
    template<class Game> void Tick(Engine& e,Game& b,double dt,Clock::time_point now = Clock::now()) {
        if (!e.running || e.phase != Phase::Fill) return;
        dt = std::isfinite(dt) ? std::clamp(dt,0.,.5) : 0;
        elapsed += dt;
        e.clock += dt;
        if (elapsed < poll) return;
        poll = elapsed + .2;
        if (stage == Stage::Transfer) { Transfer(e,b,now); return; }
        e.scene = b.SceneStatus();
        if (e.scene.dungeon || e.scene.abyss) throw std::runtime_error("Acquisition needs the overworld");
        if (!e.scene.controlled || !e.scene.loaded || !e.scene.proxyReady) {
            noControl+=dt;
            if (noControl>=15.) throw std::runtime_error("Acquisition player unavailable");
            elapsed-=dt;
            poll=elapsed;
            return;
        }
        noControl=0;
        switch (stage) {
        case Stage::Transfer: break; // Handled before the loaded-scene gate above.
        case Stage::Choose:
            Choose(e,b,now);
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
            if (b.Arrived()) Advance(Stage::Settle);
            else if (elapsed >= 5) throw std::runtime_error("Capture movement timed out");
            break;
        case Stage::Settle:
            if (elapsed < 3) return;
            b.Release();
            // Preserve the original movement hold. The extra load time must
            // not prevent the player from moving or stopping the workflow.
            Advance(Stage::Spawn);
            break;
        case Stage::Spawn:
            if (elapsed < e.options.spotWaitSeconds) return;
            if (travelPoint>=0) visited.insert(travelPoint);
            if (world != b.WorldId()) throw std::runtime_error("Capture scene changed");
            if (!CaptureNearby(e,b)) {
                if (misses == 0 || misses == 3) b.CloseResult("pageGetPet");
                e.Notify(Event::NoSpawn,++misses,name);
                Advance(Stage::Choose);
            }
            break;
        case Stage::Weaken:
            if (world != b.WorldId() || elapsed >= 20) throw std::runtime_error("Capture timed out or scene changed");
            if (b.TryCapture(entity,uuid,species,e.scene.position,e.options.cards,false)) Advance(Stage::Capture);
            break;
        case Stage::Capture:
            try {
                guid = b.CaptureResult();
                if (guid) Advance(Stage::Inventory);
            } catch (const RejectedCapture&) {
                // Only a settled negative result permits a new attempt.
                // Unknown, cancelled and timed-out submissions still stop.
                const auto count=++failures[species];
                if (count<2) attempted.erase(species);
                e.Notify(Event::CaptureSkipped,count,name);
                Advance(Stage::Rescan);
            }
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
