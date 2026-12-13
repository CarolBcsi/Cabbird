#pragma once

#include <algorithm>
#include <cstdint>
#include <vector>

namespace player_teleport {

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

// Only main tasks have a cross-map transfer path. A map alone never identifies a task.
inline bool AcceptTaskPlace(std::int32_t requested, std::int32_t owner, std::int32_t currentScene,
                            std::int32_t targetScene, bool side) {
    return requested > 0 && requested == owner && currentScene > 0 && targetScene > 0 &&
           (!side || currentScene == targetScene);
}
} // namespace player_teleport
