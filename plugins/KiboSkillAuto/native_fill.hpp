// SPDX-License-Identifier: AGPL-3.0-only
// PR #353: z1364525045 | Native C++ port: CarolBicsi
#pragma once
#include "fill.hpp"
#include "native_sources.hpp"
#include "../RouteCapture/native_transfer.hpp"
#include "cabbird/plugin_support/native_capture.hpp"
#include "cabbird/plugin_support/native_aura.hpp"
#include "cabbird/sdk/cpp.hpp"
#include "cabbird/sdk/services/player_motion.h"
#include "cabbird/sdk/services/unity.h"

namespace ksa {
// PR #372. Catchability can be true while the target still has high HP.
// Stop weakening at the threshold even if the catch flag arrives later.
enum class CaptureStep { Weaken, Wait, Capture };
inline CaptureStep NextCaptureStep(bool catchable,std::optional<float> health) {
    if (health && *health > 15.f && *health <= 100.f) return CaptureStep::Weaken;
    if (catchable) return CaptureStep::Capture;
    n::Require(health && *health >= 0.f && *health <= 15.f,"Capture health unavailable");
    return CaptureStep::Wait;
}

struct Route {
    const CabbirdUnityPlayerServiceV1* player{};
    const CabbirdUnityPlayerTeleportServiceV1* teleport{};
    const CabbirdUnityPlayerMotionServiceV1* motion{};
    CabbirdGenerationHandleV1 hold{};
    std::uint64_t entity{}, generation{}, token{};
    std::uint32_t baseline{};
    std::array<double,3> destination{};
    Account owner{};
    n::NativeCapture capture;
    cabbird::plugins::native_aura::Aura aura;

    bool Release() {
        if (!hold.id) return true;
        const auto status = motion->release(motion->user,hold);
        if (!cabbird::sdk::Succeeded(status) && status.code != CABBIRD_STATUS_V1_NOT_FOUND) return false;
        hold = {};
        return true;
    }
    bool Active() const { return hold.id || capture.Owned() || aura.Owned(); }
    bool Cancel(n::Runtime& r,Account current) {
        const bool released = Release();
        if (aura.Owned()) aura.Stop(r.Api());
        // A new login must never settle or refund an old account's card.
        if (capture.Owned() && (!current || owner != current || !capture.Stop(r))) return false;
        return released;
    }
};

class Game : public Inventory {
    Route& route;
    CabbirdUnityPlayerSnapshotV1 PlayerSnapshot() {
        CabbirdUnityPlayerSnapshotV1 snap{sizeof(snap)};
        n::Require(cabbird::sdk::Succeeded(route.player->snapshot(route.player->user,&snap)) &&
                   (snap.flags & CABBIRD_UNITY_PLAYER_V1_VALID) && snap.entity_id &&
                   !(snap.flags & CABBIRD_UNITY_PLAYER_V1_IDENTITY_PROXIMITY),"Controlled player is unavailable");
        return snap;
    }
public:
    Game(n::Runtime& runtime,CatalogSync& catalog,std::map<int,TaskRow>& taskRows,double& lastPopup,
         std::unique_ptr<const SourceBook>& sourceBook,Route& state)
        : Inventory(runtime,catalog,taskRows,lastPopup,sourceBook),route(state) {}

    int WorldId() { return n::CaptureWorldId(r); }
    void RequestMap(int city) { route_capture::RequestMap(r,city); }
    void Move(const CapturePoint& point) {
        const auto player = PlayerSnapshot();
        CabbirdUnityPlayerWriteResultV1 previous{sizeof(previous)};
        const auto status = route.teleport->state(route.teleport->user,&previous);
        n::Require(cabbird::sdk::Succeeded(status) || status.code == CABBIRD_STATUS_V1_NOT_FOUND,
                   "Player teleport result service unavailable");
        route.entity = player.entity_id;
        route.generation = player.generation;
        route.baseline = previous.request_sequence;
        route.destination = {point.x,point.y,point.z};
        CabbirdUnityPlayerMotionRequestV1 hold{sizeof(hold)};
        hold.mode = CABBIRD_UNITY_PLAYER_MOTION_V1_HOLD_POSITION;
        hold.entity_id = route.entity;
        n::Require(cabbird::sdk::Succeeded(route.motion->acquire(route.motion->user,&hold,&route.hold)) &&
                   route.hold.id,"Could not hold player position for capture");
        CabbirdUnityPlayerWriteRequestV1 request{sizeof(request)};
        request.entity_id = route.entity;
        std::copy(route.destination.begin(),route.destination.end(),request.position);
        n::Require(cabbird::sdk::Succeeded(route.teleport->teleport(route.teleport->user,&request)),
                   "Capture movement request failed");
    }
    bool Arrived() {
        const auto player = PlayerSnapshot();
        n::Require(player.entity_id==route.entity && player.generation==route.generation,
                   "Controlled player changed during capture");
        CabbirdUnityPlayerWriteResultV1 state{sizeof(state)};
        if (!cabbird::sdk::Succeeded(route.teleport->state(route.teleport->user,&state)) ||
            state.request_sequence==route.baseline || state.result_code==CABBIRD_UNITY_PLAYER_WRITE_V1_RESULT_PENDING)
            return false;
        n::Require(state.entity_id==route.entity &&
                   std::equal(route.destination.begin(),route.destination.end(),state.applied_position) &&
                   state.result_code==CABBIRD_UNITY_PLAYER_WRITE_V1_RESULT_OK,"Capture movement was not confirmed");
        return true;
    }
    void Release() { n::Require(route.Release(),"Could not release capture movement hold"); }

    std::optional<n::CaptureCreature> Nearby(const Acquisition& targets,const std::array<float,3>& pos,
                                             const std::set<int>& attempted,int* count=nullptr) {
        auto* monsters = r.Invoke(r.Method(n::kCaptureEntities,"GetAllMonsters",
            "System.Collections.Generic.List<Lens.Gameplay.Modules.BigWorld.EntityHandle>",{},true));
        n::Require(monsters,"Live capture targets are unavailable");
        std::optional<n::CaptureCreature> result;
        double closest = 25.*25.;
        for (auto* handle : r.Items(monsters)) {
            auto row = n::ReadCaptureCreature(r,handle);
            if (!row || (!row->catchable && (!row->boss || row->specialType != 0)) || !(row->hp>0) || attempted.contains(row->petId)) continue;
            const auto* target = targets.Find(row->petId);
            if (!target || !target->world || Manual(target->kind)) continue;
            const double x = row->position.x-pos[0], y = row->position.y-pos[1], z = row->position.z-pos[2];
            const double d = x*x+y*y+z*z;
            if (d > 25.*25.) continue;
            if (count) ++*count;
            if (d <= closest) { closest = d; result = std::move(*row); }
        }
        return result;
    }
    std::uint32_t ChooseCard(const CaptureCards& cards) {
        // Read again at the point of use. Never spend a substitute for a fixed or forbidden card.
        auto* manager = n::CaptureManager(r);
        const auto current = manager && !cards.fixed ? Number<std::uint32_t>(r,manager,"GetCurrentCatchBallId") : 0u;
        const auto card = cards.Pick(current,ReadCards());
        n::Require(card,"Select a capture card");
        return card;
    }
    bool TryCapture(int entity,std::uint64_t uuid,int species,const std::array<float,3>& pos,
                    const CaptureCards& cards,bool first) {
        auto* handle = n::CaptureHandleOf(r,entity);
        const auto row = n::ReadCaptureCreature(r,handle);
        n::Require(row && row->entityId == entity && row->uuid == uuid && uuid && row->petId == species &&
            (row->catchable || (row->boss && row->specialType == 0)) && row->hp > 0,"Capture target changed");
        const double x = row->position.x-pos[0], y = row->position.y-pos[1], z = row->position.z-pos[2];
        n::Require(x*x+y*y+z*z <= 25.*25.,"Capture target moved away");
        const auto health = cabbird::plugins::native_aura::Aura::RemainingPercent(r,n::CaptureData(r,handle));
        const auto step = NextCaptureStep(row->catchable,health);
        if (step == CaptureStep::Wait) return false;
        if (step == CaptureStep::Capture) {
            route.aura.Stop(r.Api());
            // CaptureNearby already checked the inventory on the first pass.
            if (!first) n::Require(MissingNow(species),"Capture target already acquired");
            Capture(*row,cards);
            return true;
        }
        ChooseCard(cards);
        // Reuse the protected single-target path and release it on capture or cancellation.
        const auto result = route.aura.HitTarget(r.Api(),entity,uuid,true,1,true);
        n::Require(result.error.empty(),result.error);
        return false;
    }
    void Capture(const n::CaptureCreature& target,const CaptureCards& cards) {
        const auto card = ChooseCard(cards);
        route.owner = Owner();
        n::Require(bool(route.owner),"No current capture account");
        route.capture.Begin(r,{++route.token,target.petId,target.specialType,WorldId(),target.entityId,target.uuid,
            {target.position.x,target.position.y,target.position.z},25,card,12,true});
    }
    Guid CaptureResult() {
        const auto result = route.capture.Poll(r,route.token);
        if (!result.Terminal()) {
            n::Require(!result.timedOut && !result.cancelled,"Capture result not confirmed");
            return 0;
        }
        n::Require(route.capture.Forget(r,route.token),"Capture settlement pending");
        if (!result.success && !result.cancelled && !result.timedOut) throw RejectedCapture{};
        n::Require(result.success && result.guid && !result.cancelled && !result.timedOut,
                   "Capture failed: "+result.error);
        return result.guid;
    }
};
} // namespace ksa
