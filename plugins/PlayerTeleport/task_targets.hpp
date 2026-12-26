#pragma once

#include <algorithm>
#include <array>
#include <cstdint>
#include <optional>
#include <vector>

namespace player_teleport {

// A trace can be absent while the game's task node refreshes. Cache only a
// position belonging to the same task, scene and player generation.
struct TaskPosition {
    std::array<float, 3> position{};
    std::int32_t worldMap{};
};
class TaskPositionCache final {
public:
    void Store(std::int32_t task, std::int32_t scene, std::uint64_t generation,
               std::uint64_t now, TaskPosition value) {
        task_ = task; scene_ = scene; generation_ = generation; sampled_ = now; value_ = value;
    }
    std::optional<TaskPosition> Read(std::int32_t task, std::int32_t scene,
                                    std::uint64_t generation, std::uint64_t now) const {
        if (task <= 0 || scene <= 0 || task != task_ || scene != scene_ || generation != generation_ ||
            now < sampled_ || now - sampled_ >= 3000) return {};
        return value_;
    }
private:
    std::int32_t task_{}, scene_{};
    std::uint64_t generation_{}, sampled_{};
    TaskPosition value_{};
};

// ETaskTabType is the journal tab. TDTask.type is not unique to a tab.
template <class Lookup>
std::vector<std::int32_t> TaskCandidates(std::int32_t priority, const std::vector<std::int32_t>& tracked,
                                         bool side, Lookup tabOf) {
    constexpr int mainTab = 1, branchTab = 2;
    std::vector<std::int32_t> result;
    const auto add = [&](std::int32_t task) {
        if (task > 0 && std::find(result.begin(), result.end(), task) == result.end() &&
            tabOf(task) == (side ? branchTab : mainTab))
            result.push_back(task);
    };
    add(priority);
    if (side) {
        for (auto it = tracked.rbegin(); it != tracked.rend(); ++it) add(*it);
    } else {
        for (auto task : tracked) add(task);
    }
    return result;
}

// Only a successful task request owns a pending automatic map jump.
struct TaskTransfer {
    std::int32_t task{}, source{}, destination{};
    bool Valid() const { return task > 0 && source > 0 && destination > 0 && destination != source; }
    bool Matches(std::int32_t pageTask, std::int32_t scene) const {
        return Valid() && task == pageTask && destination == scene;
    }
};

// Only main tasks have a cross-map transfer path. A map alone never identifies a task.
inline bool AcceptTaskPlace(std::int32_t requested, std::int32_t owner, std::int32_t currentScene,
                            std::int32_t targetScene, bool side) {
    return requested > 0 && requested == owner && currentScene > 0 && targetScene > 0 &&
           (!side || currentScene == targetScene);
}
} // namespace player_teleport
