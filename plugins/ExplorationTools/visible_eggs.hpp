#pragma once

#include "cabbird/plugin_support/world_hud.hpp"

namespace exploration_farm {
namespace hud = cabbird::plugins::world_hud;

// Use the same bounded, current-scene observation as EggHud. The farm only
// needs visible units, not a predicted spawn location or a distant map pin.
struct VisibleEggs {
    static constexpr std::array kinds{"KiboEgg"};
    static constexpr auto interval = std::chrono::milliseconds(650);
    hud::Scan scan;
    hud::Clock::time_point nextUnits{};

    bool Refresh(hud::Runtime& r, hud::Scene scene, hud::Clock::time_point now) {
        return hud::Step(r, scene, scan, *this, now);
    }

    static std::optional<hud::Point> Current(hud::Runtime& r, hud::Object* map, std::int32_t city, std::int32_t id) {
        auto* manager = hud::Static(r, hud::kWorld, "get_WorldMapMgr", "Azur.Gameplay.World.WorldMapMgr");
        if (!manager) return {};
        hud::Scene scene{city, map, manager};
        scene.units = r.Ref(manager, "m_AllWorldMapUnits",
                            "System.Collections.Generic.Dictionary<System.Int32,Azur.Gameplay.Units.World.WorldUnit>");
        const auto egg = hud::ReadWorldEgg(r, scene, id, r.Enum(hud::kObjectKind, kinds.front()), false);
        if (!egg || !egg->visible) return {};
        return egg->position;
    }

    std::vector<std::int32_t> LoadedIds(hud::Runtime& r, const hud::Scene& scene, hud::Clock::time_point now) {
        // A unit can be visible before it has a map record. Between full
        // snapshots keep checking those IDs along with the typed map lists.
        if (scene.units && now >= nextUnits) {
            nextUnits = now + std::chrono::milliseconds(2700);
            return hud::CopyIds(r, hud::Ref(r, scene.units, "get_Keys", "@ref"));
        }
        std::vector<std::int32_t> ids;
        for (const auto& egg : scan.ready) ids.push_back(egg.id);
        return ids;
    }

    bool ReadLoaded(hud::Runtime& r, const hud::Scene& scene, std::vector<hud::Mark>& rows,
                    std::int32_t id, std::int32_t kind, bool /*mapListed*/) const {
        // Do not fall back to bornPosition or a map row if the model is gone.
        const auto egg = hud::ReadWorldEgg(r, scene, id, kind, false);
        if (!egg || !egg->visible) return false;
        rows.push_back({id, egg->position});
        return true;
    }
    void OnScanComplete() const {}
};
} // namespace exploration_farm
