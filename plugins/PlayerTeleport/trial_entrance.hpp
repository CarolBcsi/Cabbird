#pragma once

#include <cmath>
#include <cstdint>
#include <optional>

namespace player_teleport {

// JP task / task_step / worldmap_100 / world_interact. Object ids are local
// to a scene. A similar-looking portal is not evidence about this trial.
struct TrialEntrance {
    static constexpr std::int32_t taskId = 400201;
    static constexpr std::int32_t dungeonId = 31710; // JP quest graph, node 3
    static constexpr std::int32_t mapId = 100;
    static constexpr std::int32_t objectId = 1500137;
    static constexpr std::int32_t spawnerId = 25019;
    static constexpr double interactionRange = 2.0;
    static constexpr bool Matches(int task, int map, int object) {
        return task == taskId && map == mapId && object == objectId;
    }
    int level{}, node{-1}, world{};
    std::optional<bool> shared;
    std::optional<bool> finished, active, model, logic;
    std::optional<bool> sceneReady, mapDone, recordActive, recordDone;
    std::optional<bool> localActive, hasMapRecord;
    std::optional<bool> beforeDone, blockedByTask, goalDone;
    // JP system_unlock 311 has an extra requirement for the map selector.
    // It is not a condition for spawning the portal in worldmap_100.
    std::optional<bool> worldStepDone;
    std::optional<bool> dungeonSuccess;
    enum class State {
        Unknown, Level, NotStarted, Approach, Loading, Shared, OtherScene, OtherQuest,
        Preparation, GoalDone, Uncredited, ServerInactive, Conflict, Missing, Inactive, Unloaded, Center, Interact, Complete
    };

    State Describe(double distance) const {
        if (finished == true) return State::Complete;
        if (level > 0 && level < 25) return State::Level;
        if (node == 0) return State::NotStarted;
        if (finished != false || node != 3 || !std::isfinite(distance)) return State::Unknown;
        if (sceneReady == false) return State::Loading;
        if (shared == true) return State::Shared;
        if (world > 0 && world != mapId) return State::OtherScene;
        if (goalDone == true) return State::GoalDone;
        if (goalDone == false && dungeonSuccess == true) return State::Uncredited;
        if (blockedByTask == true) return State::OtherQuest;
        if (beforeDone == false) return State::Preparation;
        if (world == mapId && sceneReady == true && shared == false && goalDone == false &&
            localActive == true && active == false && hasMapRecord == true &&
            recordActive == false && recordDone == true && mapDone == true)
            return State::ServerInactive;
        if (mapDone == true || recordDone == true) return State::Conflict;
        if (distance > interactionRange) return State::Approach;
        if (model == false && (active == true || recordActive == true)) return State::Unloaded;
        if (model == false && active == false) return State::Missing;
        if (active == false || logic == false) return State::Inactive;
        if (model == false) return State::Unloaded;
        if (model != true || logic != true) return State::Unknown;
        // Face the object from a short distance, rather than standing on its origin.
        return distance < 0.25 ? State::Center : State::Interact;
    }
};
} // namespace player_teleport
