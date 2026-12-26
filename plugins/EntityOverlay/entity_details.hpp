#pragma once

#include "cabbird/plugin_support/automation.hpp"
#include "cabbird/plugin_support/camera_projection.hpp"

#include <chrono>
#include <map>
#include <memory>
#include <set>

namespace entity_overlay {
using namespace cabbird::plugins::automation;

enum class DetailKind : std::uint32_t { Other, Chest, Collectible, Teleport, Puzzle, Egg, Oculus };
constexpr DetailKind MapKind(int group) {
    switch (group) {
        case 1: return DetailKind::Chest;
        case 2: return DetailKind::Puzzle;
        case 3: case 7: return DetailKind::Collectible;
        case 4: return DetailKind::Egg;
        case 6: return DetailKind::Teleport;
        case 8: return DetailKind::Oculus;
        default: return DetailKind::Other;
    }
}
struct MapFilter {
    bool world{}, monsters{}, chests{}, items{}, teleport{}, puzzles{}, eggs{}, oculi{};
    bool operator==(const MapFilter&) const = default;
    bool Allows(DetailKind kind) const {
        switch (kind) {
            case DetailKind::Chest: return chests;
            case DetailKind::Collectible: return items;
            case DetailKind::Teleport: return teleport;
            case DetailKind::Puzzle: return puzzles;
            case DetailKind::Egg: return eggs;
            case DetailKind::Oculus: return oculi;
            default: return true;
        }
    }
    bool Includes(int group) const { return group == 5 ? monsters : world && Allows(MapKind(group)); }
};
struct Detail {
    float hp{}, weakness{};
    bool hasHp{}, hasWeakness{}, shiny{};
    DetailKind kind{};
};
struct MapMark {
    Vec3 position;
    std::int32_t id{}, group{};
    std::uint32_t playable{};
    std::string label;
    bool active{}, complete{};
};
inline bool HasMapPosition(const Vec3& p) {
    return std::isfinite(p.x) && std::isfinite(p.y) && std::isfinite(p.z) &&
           (p.x != 0 || p.y != 0 || p.z != 0);
}
struct EggRecord {
    std::int32_t id{}, world{};
    bool active{}, complete{};
    Vec3 born{};
};
inline bool ApplyEggRecord(MapMark& mark, std::int32_t world, const EggRecord& record) {
    mark.complete = record.complete;
    mark.active = record.active && !record.complete && (!record.id || record.id == mark.id) &&
                  (!record.world || record.world == world);
    if (mark.active && HasMapPosition(record.born)) mark.position = record.born;
    return mark.active;
}
struct ProjectedMark {
    const MapMark* mark{};
    Vec3 screen;
    float screenHeight{};
};
struct MapCandidate {
    const MapMark* mark{};
    double squared{};
    std::size_t order{};
};
using cabbird::plugins::camera_projection::Matrix4;
using cabbird::plugins::camera_projection::ProjectPoint;
static_assert(sizeof(Vec3) == 12);

// All methods run inside with_runtime. Only numbers and native strings escape
// a callback; metadata identities are runtime-owned and are never engine objects
class Details final {
public:
    Detail Inspect(const Runtime& runtime, Object* data, bool health, bool toughness, bool flash) {
        Detail result;
        const auto name = metadata_.Name(runtime, data);
        if (name == "Lens.Gameplay.Modules.BigWorld.WorldItemData") {
            // WorldItemData is shared by multiple categories. WorldEntityData
            // carries the same object type that the map service indexes.
            const auto type = metadata_.Value<std::int32_t>(runtime, data, "get_worldType", kWorldType);
            if (worldKinds_.empty()) {
                std::map<std::int32_t, DetailKind> resolved;
                for (const auto& entry : kinds) {
                    if (entry.reborn || entry.group == 5) continue;
                    const auto id = metadata_.StaticField<std::int32_t>(runtime, kWorldType, entry.name, kWorldType);
                    resolved.emplace(id, MapKind(entry.group));
                }
                worldKinds_ = std::move(resolved);
            }
            if (const auto found = worldKinds_.find(type); found != worldKinds_.end())
                result.kind = found->second;
        } else if (name.find("Chest") != std::string::npos) result.kind = DetailKind::Chest;
        else if (name.find("KiboEgg") != std::string::npos) result.kind = DetailKind::Egg;
        else if (name.find("Oculus") != std::string::npos) result.kind = DetailKind::Oculus;
        else if (name.find("Puzzle") != std::string::npos || name.find("RepairItem") != std::string::npos)
            result.kind = DetailKind::Puzzle;
        else if (name.find("Transfer") != std::string::npos) result.kind = DetailKind::Teleport;
        else if (name.find("ItemData") != std::string::npos) result.kind = DetailKind::Collectible;
        if (flash) {
            auto* cls = runtime.Functions().il2cpp_object_get_class(data);
            if (runtime.FindMethod(cls, "get_IsFlash", 0))
                result.shiny = metadata_.Value<bool>(runtime, data, "get_IsFlash", "System.Boolean");
        }
        if (health || toughness) {
            auto* cls = runtime.Functions().il2cpp_object_get_class(data);
            auto* field = runtime.FindField(cls, "<aliveProperty>k__BackingField");
            if (field) {
                Root alive(runtime, metadata_.Field<Object*>(runtime, data, "<aliveProperty>k__BackingField",
                    "Lens.Gameplay.Modules.BigWorld.AliveProperty"));
                if (alive.get()) {
                    if (health) result.hasHp = Number(runtime, alive.get(), "get_hp", result.hp);
                    if (toughness) result.hasWeakness = Number(runtime, alive.get(), "get_weaknessPoint", result.weakness);
                }
            }
        }
        return result;
    }

    // Keep the recovered per-frame budget. Reacquire the live collections each
    // frame instead of retaining managed objects or a borrowed runtime API table
    void ScanMap(const Runtime& runtime, const MapFilter& filter) {
        Root world(runtime, metadata_.Invoke(runtime, metadata_.Resolve(runtime,
            metadata_.Find(runtime, "Lens.Gameplay.Modules.Azur.AzurWorld"), "get_Instance",
            "Lens.Gameplay.Modules.Azur.AzurWorld", {}, true)));
        if (!world.get()) { ResetMap(); return; }
        const auto city = metadata_.Value<std::int32_t>(runtime, world.get(), "get_CurWorldId", "System.Int32");
        Root service(runtime, metadata_.Invoke(runtime, metadata_.Resolve(runtime,
            metadata_.Find(runtime, "Lens.Gameplay.Modules.Azur.AzurWorld"), "get_service",
            "Azur.Gameplay.World.Service.SceneService", {}, true)));
        if (!service.get()) { ResetMap(); return; }
        Root map(runtime, metadata_.Field<Object*>(runtime, service.get(), "map",
            "Azur.Gameplay.World.Service.Map.MapService"));
        if (!map.get()) { ResetMap(); return; }
        const auto identity = reinterpret_cast<std::uintptr_t>(map.get());
        if (city != world_ || identity != mapIdentity_ || filter != filter_) {
            ResetMap(); world_ = city; mapIdentity_ = identity; filter_ = filter;
        }
        const auto now = std::chrono::steady_clock::now();
        const bool review = now >= nextReview_ && !candidates_.empty();
        if (now < nextScan_ && !review) return;
        const auto deadline = now + std::chrono::microseconds(750);
        Root manager(runtime, filter.world && (filter.chests || filter.puzzles || filter.oculi)
            ? metadata_.Invoke(runtime, metadata_.Resolve(runtime,
                metadata_.Find(runtime, "Lens.Gameplay.Modules.Azur.AzurWorld"), "get_MapMgr",
                "Azur.Gameplay.MapManager.MapManager", {}, true)) : nullptr);
        if (review) {
            const auto end = now + std::chrono::microseconds(250);
            const auto count = std::min<std::size_t>(candidates_.size(), 256);
            for (std::size_t i{}; i < std::min<std::size_t>(count, 8); ++i) {
                if (i && std::chrono::steady_clock::now() >= end) break;
                auto& mark = marks_[candidates_[review_++ % count].order];
                if (mark.group == 5 || mark.group == 6 || mark.group == 7) continue;
                if (!RefreshMark(runtime, map.get(), manager.get(), mark))
                    std::erase_if(pending_, [&](const auto& row) { return row.id == mark.id; });
            }
            nextReview_ = now + std::chrono::milliseconds(25);
        }
        if (now < nextScan_) return;
        std::size_t work = 24;
        while (category_ < std::size(kinds) && work && std::chrono::steady_clock::now() < deadline) {
            const auto [name, group, reborn] = kinds[category_];
            if (!filter.Includes(group)) { ++category_; index_ = 0; continue; }
            const auto type = metadata_.StaticField<std::int32_t>(runtime, kWorldType, name, kWorldType);
            void* args[]{const_cast<std::int32_t*>(&city), const_cast<std::int32_t*>(&type)};
            constexpr auto listType = "System.Collections.Generic.List<System.Int32>";
            const auto* method = reborn ? metadata_.Member(runtime, map.get(), "GetObjectsIdByTypeFromRebornPos",
                listType, {"Lens.Gameplay.Modules.Azur.EWorldObjectType"}) :
                metadata_.Member(runtime, map.get(), "GetObjectsIdByType", listType,
                    {"System.Int32", "Lens.Gameplay.Modules.Azur.EWorldObjectType"});
            Root ids(runtime, metadata_.Invoke(runtime, method, map.get(), args + (reborn ? 1 : 0)));
            if (!ids.get()) { ++category_; index_ = 0; --work; continue; }
            const auto count = metadata_.Value<std::int32_t>(runtime, ids.get(), "get_Count", "System.Int32");
            Require(count >= 0 && count <= 100000, "Map ID collection size is invalid");
            if (index_ >= count) { ++category_; index_ = 0; --work; continue; }
            while (index_ < count && work && std::chrono::steady_clock::now() < deadline) {
                --work;
                auto index = index_++;
                void* itemArgs[]{&index};
                const auto id = metadata_.Value<std::int32_t>(runtime, ids.get(), "get_Item", "System.Int32",
                    {"System.Int32"}, itemArgs);
                if (id <= 0 || !seen_.insert(id).second) continue;
                auto mark = ReadMapMark(runtime, map.get(), manager.get(), city, id, group, std::string_view(name) == "Playable");
                if (mark) pending_.push_back(std::move(*mark));
            }
        }
        if (category_ == std::size(kinds)) {
            Require(metadata_.Value<std::int32_t>(runtime, world.get(), "get_CurWorldId", "System.Int32") == city,
                "World changed during map scanning");
            candidates_.clear();
            marks_.swap(pending_);
            pending_.clear(); seen_.clear(); category_ = 0; index_ = 0;
            nextScan_ = std::chrono::steady_clock::now() + std::chrono::seconds(3);
        }
    }

    // Returned pointers remain valid until the next ScanMap or ResetMap call.
    const std::vector<ProjectedMark>& ProjectMap(const Runtime& runtime, const double origin[3], float maximumDistance) {
        projected_.clear();
        if (marks_.empty()) return projected_;
        Root camera(runtime, metadata_.Invoke(runtime, metadata_.Resolve(runtime,
            metadata_.Find(runtime, "UnityEngine.Camera"), "get_main", "UnityEngine.Camera", {}, true)));
        if (!camera.get()) return projected_;
        const auto width = metadata_.Value<std::int32_t>(runtime, camera.get(), "get_pixelWidth", "System.Int32");
        const auto height = metadata_.Value<std::int32_t>(runtime, camera.get(), "get_pixelHeight", "System.Int32");
        const auto view = metadata_.Value<Matrix4>(runtime, camera.get(), "get_worldToCameraMatrix", "UnityEngine.Matrix4x4");
        const auto projection = metadata_.Value<Matrix4>(runtime, camera.get(), "get_projectionMatrix", "UnityEngine.Matrix4x4");
        Require(width > 0 && height > 0, "Camera viewport is unavailable");
        const auto squared = [&](const MapMark& mark) {
            const double dx = mark.position.x - origin[0], dy = mark.position.y - origin[1], dz = mark.position.z - origin[2];
            return dx * dx + dy * dy + dz * dz;
        };
        candidates_.clear();
        if (candidates_.capacity() < marks_.size()) candidates_.reserve(marks_.size());
        const double maximumSquared = static_cast<double>(maximumDistance) * maximumDistance;
        for (std::size_t index{}; index < marks_.size(); ++index) {
            const auto& mark = marks_[index];
            if (mark.group != 6 && (!mark.active || mark.complete)) continue;
            const auto distanceSquared = squared(mark);
            if (!std::isfinite(distanceSquared) || (maximumDistance > 0 && distanceSquared > maximumSquared)) continue;
            candidates_.push_back({&mark, distanceSquared, index});
        }
        const auto nearer = [](const MapCandidate& first, const MapCandidate& second) {
            return first.squared != second.squared ? first.squared < second.squared : first.order < second.order;
        };
        const auto count = std::min<std::size_t>(candidates_.size(), 256);
        if (candidates_.size() > count)
            std::partial_sort(candidates_.begin(), candidates_.begin() + count, candidates_.end(), nearer);
        else
            std::sort(candidates_.begin(), candidates_.end(), nearer);
        if (projected_.capacity() < 256) projected_.reserve(256);
        bool projectionValidated{};
        const auto appendProjected = [&](std::size_t index) {
            const auto& entry = candidates_[index];
            const auto& mark = *entry.mark;
            const auto screen = ProjectPoint(mark.position, view, projection, static_cast<float>(width), static_cast<float>(height));
            if (!std::isfinite(screen.x) || !std::isfinite(screen.y) || !std::isfinite(screen.z)) return;
            if (screen.z > 0 && !projectionValidated) {
                auto point = mark.position;
                void* args[]{&point};
                const auto native = metadata_.Value<Vec3>(runtime, camera.get(), "WorldToScreenPoint", "UnityEngine.Vector3",
                    {"UnityEngine.Vector3"}, args);
                Require(std::isfinite(native.x) && std::isfinite(native.y) && std::isfinite(native.z) &&
                    std::abs(native.x - screen.x) < 0.5f && std::abs(native.y - screen.y) < 0.5f &&
                    std::abs(native.z - screen.z) < 0.01f, "Map projection does not match the active camera");
                projectionValidated = true;
            }
            projected_.push_back({&mark, screen, static_cast<float>(height)});
        };
        for (std::size_t index{}; index < count; ++index) {
            appendProjected(index);
            if (projected_.size() >= 256) break;
        }
        if (projected_.size() < 256 && count < candidates_.size()) {
            std::sort(candidates_.begin() + count, candidates_.end(), nearer);
            for (std::size_t index = count; index < candidates_.size() && projected_.size() < 256; ++index)
                appendProjected(index);
        }
        return projected_;
    }
    void ResetMap() {
        marks_.clear(); pending_.clear(); seen_.clear(); category_ = 0; index_ = 0;
        world_ = 0; mapIdentity_ = 0; nextScan_ = {}; nextReview_ = {};
        review_ = 0; candidates_.clear(); projected_.clear();
    }

private:
    static constexpr auto kWorldType = "Lens.Gameplay.Modules.Azur.EWorldObjectType";
    struct ObjectGroup { const char* name; int group; bool reborn{}; };
    static constexpr ObjectGroup kinds[]{
        {"ChestGold",1},{"ChestSilver",1},{"ChestIron",1},{"ChestWooden",1},{"Chest",1},
        {"PuzzleChestItem",1},{"ChestEnemies",1},{"Oculus",8},{"Wumi",2},{"GuideNavigator",2},
        {"PuzzleItem",2},{"RepairItem",2},{"PetPuzzleAttrItem",2},{"PetPuzzleTalkItem",2},{"Playable",2},
        {"KiboEgg",4},{"KiboEgg",4,true},{"Item",3},{"BreakableItem",3},{"PlayableBreakableItem",3},
        {"AffixBoss",5},{"KiboArea",5},{"FixedEnemies",5},{"RandomEnemies",5},
        {"TransferPointSmall",6},{"TransferPointSecondary",6},{"STP",6},
        {"FishingPoint",7},{"WildBuffPoint",7},{"NestCoopPoint",7}};
    std::map<std::int32_t, DetailKind> worldKinds_;
    bool Number(const Runtime& runtime, Object* owner, const char* getter, float& value) {
        const auto& api = runtime.Functions();
        auto* cls = api.il2cpp_object_get_class(owner);
        const auto* candidate = runtime.FindMethod(cls, getter, 0);
        if (!candidate) return false;
        const auto type = runtime.TypeName(api.il2cpp_method_get_return_type(candidate));
        if (type != "System.Single" && type != "Lens.Gameplay.Modules.BigWorld.MyFloat") return false;
        Root boxed(runtime, metadata_.Invoke(runtime, metadata_.Member(runtime, owner, getter, type.c_str()), owner));
        if (!boxed.get()) return false;
        if (type == "System.Single") value = metadata_.Unbox<float>(runtime, boxed.get(), "System.Single");
        else {
            // Pass the runtime-owned unboxed value, never a copied MyFloat layout
            const auto* convert = metadata_.Resolve(runtime,
                metadata_.Find(runtime, "Lens.Gameplay.Modules.BigWorld.MyFloat"), "op_Implicit", "System.Single",
                {"Lens.Gameplay.Modules.BigWorld.MyFloat"}, true);
            void* storage = api.il2cpp_object_unbox(boxed.get());
            Require(storage != nullptr, "MyFloat storage is unavailable");
            void* args[]{storage};
            Root converted(runtime, metadata_.Invoke(runtime, convert, nullptr, args));
            value = metadata_.Unbox<float>(runtime, converted.get(), "System.Single");
        }
        return std::isfinite(value);
    }
    bool PlayableDone(const Runtime& runtime, Object* manager, std::uint32_t id) {
        void* args[]{&id};
        return manager && id && metadata_.Value<bool>(runtime, manager, "CheckMapPlayableIdFinish",
            "System.Boolean", {"System.UInt32"}, args);
    }
    bool RefreshMark(const Runtime& runtime, Object* map, Object* manager, MapMark& mark) {
        if (mark.group == 6) return true;
        void* idArgs[]{&mark.id};
        const auto kind = MapKind(mark.group);
        if (kind == DetailKind::Egg) {
            // The ID came from a typed egg list. A placement alone does not
            // prove the existence of a still-available egg.
            Root data(runtime, metadata_.Invoke(runtime, metadata_.Member(runtime, map, "GetServerData",
                "Azur.Gameplay.World.Service.Map.ObjectServerData", {"System.Int32"}), map, idArgs));
            EggRecord record;
            if (data.get()) {
                record.id = metadata_.Field<std::int32_t>(runtime, data.get(), "objectId", "System.Int32");
                record.world = metadata_.Field<std::int32_t>(runtime, data.get(), "mapId", "System.Int32");
                record.active = metadata_.Field<bool>(runtime, data.get(), "active", "System.Boolean");
                record.complete = metadata_.Field<bool>(runtime, data.get(), "complete", "System.Boolean");
                if (metadata_.Field<bool>(runtime, data.get(), "hasBornPositionSet", "System.Boolean"))
                    record.born = metadata_.Field<Vec3>(runtime, data.get(), "bornPosition", "UnityEngine.Vector3");
            }
            return ApplyEggRecord(mark, world_, record);
        }
        mark.active = metadata_.Value<bool>(runtime, map, "IsObjectActive", "System.Boolean", {"System.Int32"}, idArgs);
        if (!mark.active) return false;
        mark.complete = metadata_.Value<bool>(runtime, map, "IsObjectComplete", "System.Boolean",
            {"System.Int32"}, idArgs);
        if (!mark.complete && manager && (kind == DetailKind::Puzzle || kind == DetailKind::Oculus || kind == DetailKind::Chest))
            mark.complete = metadata_.Value<bool>(runtime, manager, "CheckMapObjectComplete",
                "System.Boolean", {"System.Int32"}, idArgs);
        if (!mark.complete && kind == DetailKind::Puzzle) {
            // A puzzle model can remain active after solving it. Do not infer
            // unfinished from an unknown state or an active prop.
            constexpr auto state = "Azur.Gameplay.World.Service.Map.EObjectCompleteState";
            mark.active = metadata_.Value<std::int32_t>(runtime, map, "GetObjectCompleteState", state,
                {"System.Int32"}, idArgs) == metadata_.StaticField<std::int32_t>(runtime, state, "UnComplete", state);
            if (mark.playable) mark.complete = PlayableDone(runtime, manager, mark.playable);
        }
        return mark.active && !mark.complete;
    }
    std::optional<MapMark> ReadMapMark(const Runtime& runtime, Object* map, Object* manager, std::int32_t city,
                                     std::int32_t id, int group, bool playable) {
        MapMark mark; mark.id = id; mark.group = group;
        if (!RefreshMark(runtime, map, manager, mark)) return {};
        void* idArgs[]{&id};
        void* rowArgs[]{&id, &city};
        Root row(runtime, metadata_.Invoke(runtime, metadata_.Resolve(runtime,
            metadata_.Find(runtime, "Azur.Gameplay.Table.TDWorldmapTable"), "GetData", "Azur.Gameplay.Table.TDWorldmap",
            {"System.Int32", "System.Int32"}, true), nullptr, rowArgs));
        std::int32_t spawner{};
        if (row.get() && metadata_.Value<std::int32_t>(runtime, row.get(), "get_id", "System.Int32") == id &&
            metadata_.Value<std::int32_t>(runtime, row.get(), "get_cityId", "System.Int32") == city) {
            if (playable) {
                const auto expand = metadata_.Value<std::int32_t>(runtime, row.get(), "get_expandId", "System.Int32");
                if (expand > 0) mark.playable = static_cast<std::uint32_t>(expand);
                if (PlayableDone(runtime, manager, mark.playable)) return {};
            }
            if (!HasMapPosition(mark.position))
                mark.position = metadata_.Value<Vec3>(runtime, row.get(), "get_Position", "UnityEngine.Vector3");
            spawner = metadata_.Value<std::int32_t>(runtime, row.get(), "get_spawnerId", "System.Int32");
        } else {
            Root dynamic(runtime, metadata_.Invoke(runtime, metadata_.Member(runtime, map, "GetDynamicData",
                "Azur.Gameplay.Table.WorldMapObjCfgData", {"System.Int32"}), map, idArgs));
            if (dynamic.get()) {
                const auto world = metadata_.Field<std::int32_t>(runtime, dynamic.get(), "mapId", "System.Int32");
                if (metadata_.Field<std::int32_t>(runtime, dynamic.get(), "worldMapId", "System.Int32") != id ||
                    (world != city && (group != 4 || world != 0))) return {};
                if (!HasMapPosition(mark.position))
                    mark.position = metadata_.Field<Vec3>(runtime, dynamic.get(), "pos", "UnityEngine.Vector3");
                spawner = metadata_.Field<std::int32_t>(runtime, dynamic.get(), "spawnerId", "System.Int32");
            }
        }
        if (!HasMapPosition(mark.position)) return {};
        if (spawner > 0) {
            bool printError{};
            void* spawnerArgs[]{&spawner, &printError};
            Root config(runtime, metadata_.Invoke(runtime, metadata_.Resolve(runtime,
                metadata_.Find(runtime, "Azur.Gameplay.Table.TDWorldSpawnerTable"), "GetData", "Azur.Gameplay.Table.TDWorldSpawner",
                {"System.Int32", "System.Boolean"}, true), nullptr, spawnerArgs));
            if (config.get()) {
                Root localized(runtime, metadata_.Invoke(runtime, metadata_.Member(runtime, config.get(), "get_name",
                    "Lens.Gameplay.Modules.BigWorld.Config.LangString"), config.get()));
                if (localized.get()) {
                    Root text(runtime, metadata_.Invoke(runtime, metadata_.Member(runtime, localized.get(), "get_value",
                        "System.String"), localized.get()));
                    mark.label = runtime.ReadString(text.get()).value_or(std::string{});
                }
            }
        }
        return mark;
    }
    Metadata metadata_;
    std::vector<MapMark> marks_, pending_;
    std::set<std::int32_t> seen_;
    std::int32_t world_{}, index_{};
    std::uintptr_t mapIdentity_{}; // Compared for scene identity; never dereferenced
    std::size_t category_{}, review_{};
    MapFilter filter_;
    std::chrono::steady_clock::time_point nextScan_, nextReview_;
    std::vector<MapCandidate> candidates_;
    std::vector<ProjectedMark> projected_;
};
} // namespace entity_overlay
