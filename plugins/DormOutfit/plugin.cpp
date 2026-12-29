// Dorm outfit: heroes wear the look their dorm shows them in (TDHomeDormScene.PajamasItemId2SpawnerIdDic
// for the hero's current dorm item) outside the dorm too. TDUnit.get_model is detoured so the world unit
// of a chosen hero loads the dorm unit's prefab; the unit id, and with it the world animation timeline,
// stays the game's own. Nothing is sent to the server, other players keep seeing the real outfit.
#include "../shared/appearance_layout.hpp"
#include "../shared/activity_provider.hpp"
#ifdef CABBIRD_COMBINED_APPEARANCE
#include "cabbird/plugin_support/ui_prefix.hpp"
#include "../AppearanceSuite/dorm_outfit_ui.hpp"
inline constexpr auto kAppearanceUiBytes = cabbird::plugins::kUiPrefixBytes;
#else
inline constexpr auto kAppearanceUiBytes = sizeof(CabbirdUiServiceV1);
#endif
#include "../AppearanceTools/extra_components.hpp"
#include "cabbird/plugin_support/automation.hpp"
#include "cabbird/plugin_support/native_runtime.hpp"
#include "cabbird/sdk/services/game_lifecycle.h"
#include "../shared/appearance_model_hook.hpp"

#include <algorithm>
#include <atomic>
#include <chrono>
#include <cctype>
#include <cstring>
#include <map>
#include <memory>
#include <mutex>
#include <set>
#include <filesystem>
#include <fstream>
#include <string>
#include <unordered_map>
#include <vector>

namespace {
using namespace cabbird::plugins;
using namespace cabbird::plugins::automation;
using cabbird::plugins::native::Object;
using cabbird::sdk::Localizer;
using cabbird::sdk::Ok;
using Clock = std::chrono::steady_clock;
using UnitMap = std::map<std::int32_t, std::int32_t>;  // world unit -> dorm unit

constexpr auto kWorld = "Lens.Gameplay.Modules.Azur.AzurWorld";
constexpr auto kTable = "Azur.Gameplay.Table.";
constexpr auto kRefreshEvery = std::chrono::seconds(2);

struct Settings {
    bool enabled{};
    std::vector<int> heroes;  // hero config ids that wear their dorm look
};
NLOHMANN_DEFINE_TYPE_NON_INTRUSIVE_WITH_DEFAULT(Settings, enabled, heroes)

struct HeroRow {
    int hero{}, worldUnit{}, dormUnit{};
    std::string name;
};

using appearance::ModelHook;
using appearance::Swap;

struct Context : AppearancePanel {
    using AppearancePanel::AppearancePanel;
#ifdef CABBIRD_COMBINED_APPEARANCE
    cabbird::plugins::appearance_ui::Lookup heroes;
#endif
    ConfigStore config;
    // Hero config id -> default dorm pajama unit, from the shipped table snapshot; the live
    // TDHomeDormScene table is only parsed while the home is loaded.
    std::unordered_map<int, int> shipped;
    native::Cache metadata;
    ModelHook hook;
    const CabbirdCoreServiceV1* core{};
    const CabbirdIl2CppServiceV2* il2cpp{};
    const CabbirdGameLifecycleServiceV1* lifecycle{};
    CabbirdGenerationHandleV1 cleanup{};
    std::atomic_bool dirty{true};
    std::mutex mutex;
    Settings settings;            // guarded by mutex
    std::vector<HeroRow> rows;    // guarded by mutex
    std::string error;            // guarded by mutex
    std::string inspectionError;  // game thread: diagnostics must not interrupt outfit switching
    UnitMap applied;              // game thread
    std::set<int> inspectedModels; // game thread: one diagnostic per instantiated formation model
    bool reload{};                // game thread: the formation still has to reload
    Clock::time_point next;       // game thread
};

Object* Call(native::Runtime& r, Object* object, const char* method, const char* result,
             std::initializer_list<std::string_view> parameters = {}, std::initializer_list<void*> args = {}) {
    native::Require(object != nullptr, std::string(method) + " receiver is unavailable");
    return r.Invoke(r.Method(r.Api().v1.il2cpp_object_get_class(object), method, result, parameters), object, args);
}
Object* Row(native::Runtime& r, const std::string& table, std::int32_t id) {
    if (id <= 0) return nullptr;
    bool errors{};
    auto* row = r.Invoke(r.Method(kTable + table + "Table", "GetData", kTable + table, {"System.Int32", "System.Boolean"}, true),
        nullptr, {&id, &errors});
    return row && r.Read<std::int32_t>(row, "rowOffset", "System.Int32") > 0 ? row : nullptr;
}
int Int(native::Runtime& r, Object* object, const char* getter) {
    return object ? r.Value<std::int32_t>(Call(r, object, getter, "System.Int32")) : 0;
}

// The hero's dorm look: the pajama of the exclusive dorm item the hero uses, else the default pajama.
// Outside the home the dorm scene table has no rows; the shipped snapshot covers the default pajama.
// background may be null when the dorm manager is not set up yet: the default pajama is used then.
int DormUnit(native::Runtime& r, const std::unordered_map<int, int>& shipped, Object* background,
             std::uint64_t guid, int hero) {
    int unit{};
    if (auto* scene = Row(r, "TDHomeDormScene", hero)) {
        auto* spawners = Call(r, scene, "get_PajamasItemId2SpawnerIdDic",
            "System.Collections.ObjectModel.ReadOnlyDictionary<System.Int32,System.Int32>");
        std::map<int, int> byItem;
        for (auto* key : r.Keys(spawners, 64)) {
            auto item = r.Value<std::int32_t>(key);
            byItem[item] = r.Value<std::int32_t>(Call(r, spawners, "get_Item", "System.Int32", {"System.Int32"}, {&item}));
        }
        auto id = guid;
        const auto item = background ? static_cast<int>(r.Value<std::uint32_t>(
            Call(r, background, "GetHeroDormSceneItemId", "System.UInt32", {"System.UInt64"}, {&id}))) : 0;
        const auto found = item ? byItem.find(item) : byItem.end();
        const int spawner = found != byItem.end() ? found->second : Int(r, scene, "get_heroDefaultPajamaSpawnerId");
        unit = Int(r, Row(r, "TDWorldSpawner", spawner), "get_resourceId");
    }
    if (unit) return unit;
    const auto found = shipped.find(hero);
    return found != shipped.end() ? found->second : 0;
}

std::vector<HeroRow> ReadHeroes(native::Runtime& r, const std::unordered_map<int, int>& shipped) {
    auto* players = r.Invoke(r.Method(kWorld, "get_playerMgr", "Azur.Gameplay.PlayerModule.PlayerManager", {}, true));
    auto* mine = players ? Call(r, players, "get_myPlayerData", "Azur.Gameplay.PlayerModule.MyPlayerData") : nullptr;
    native::Require(mine != nullptr, "Player data is not ready");
    auto* store = r.Read<Object*>(mine, "heroData", "Azur.Gameplay.PlayerModule.HeroStore");
    auto* dorm = r.Invoke(r.Method(kWorld, "get_HomeDormMgr", "Gameplay.Modules.HomeDorm.HomeDormManager", {}, true));
    auto* dormStore = dorm ? Call(r, dorm, "GetHomeDormStore", "Lens.Gameplay.UI.Home.HomeDormStore") : nullptr;
    auto* background = dormStore ? Call(r, dormStore, "get_homeDormHeroBackGroundData",
        "Lens.Gameplay.UI.Home.HomeDormHeroBackGroundData") : nullptr;
    auto* heroes = r.Invoke(r.Method(kWorld, "get_heroMgr", "Azur.Gameplay.PlayerModule.HeroManager", {}, true));
    auto* all = Call(r, store, "GetAllHero",
        "System.Collections.Generic.Dictionary<System.UInt64,Azur.Gameplay.PlayerModule.HeroData>");
    std::vector<HeroRow> rows;
    std::set<int> seen;
    for (auto* hero : r.Items(Call(r, all, "get_Values", "@ref"), 256)) {
        HeroRow row;
        row.hero = r.Read<std::int32_t>(hero, "configId", "System.Int32");
        if (!seen.insert(row.hero).second) continue;
        auto guid = r.Read<std::uint64_t>(hero, "guid", "System.UInt64");
        row.dormUnit = DormUnit(r, shipped, background, guid, row.hero);
        if (!row.dormUnit) continue;
        auto clothing = r.Read<std::int32_t>(hero, "clothingId", "System.Int32");
        auto* data = r.Invoke(r.Method(std::string(kTable) + "TDHeroClothingTable", "GetHeroClothingData",
            std::string(kTable) + "TDHeroClothing", {"System.Int32"}, true), nullptr, {&clothing});
        row.worldUnit = Int(r, data, "get_unitId");
        if (!row.worldUnit || row.worldUnit == row.dormUnit) continue;
        auto config = row.hero;
        auto* name = Call(r, heroes, "GetHeroNameWithDefault", "System.String", {"System.UInt64", "System.Int32"}, {&guid, &config});
        row.name = name ? r.View().ReadString(name).value_or(std::string{}) : std::string{};
        rows.push_back(std::move(row));
    }
    std::sort(rows.begin(), rows.end(), [](const HeroRow& a, const HeroRow& b) { return a.hero < b.hero; });
    return rows;
}

// Rebuilds the formation's hero entities the way an outfit change does; waits while riding or while a
// formation entity is still being created, as the game itself refuses to rebuild then.
bool ReloadFormation(native::Runtime& r) {
    auto* players = r.Invoke(r.Method(kWorld, "get_playerMgr", "Azur.Gameplay.PlayerModule.PlayerManager", {}, true));
    auto* mine = Call(r, players, "get_myPlayerData", "Azur.Gameplay.PlayerModule.MyPlayerData");
    if (r.Value<bool>(Call(r, mine, "get_isMountMainControl", "System.Boolean"))) return false;
    constexpr auto status = "Azur.Gameplay.PlayerModule.EntityCreateStatus";
    for (auto* formation : r.Items(r.Read<Object*>(mine, "formationHeroes",
             "System.Collections.Generic.Dictionary<System.Int32,Azur.Gameplay.PlayerModule.FormationHero>"), 16))
        if (r.Read<std::int32_t>(formation, "heroEntityCreateStatus", status) ||
            r.Read<std::int32_t>(formation, "petEntityCreateStatus", status)) return false;
    bool force = true;
    Call(r, Call(r, players, "get_myPlayerUnitAdapter", "Azur.Gameplay.PlayerModule.PlayerUnitAdapter"),
        "RefreshFormation", "System.Void", {"System.Action", "System.Boolean"}, {nullptr, &force});
    return true;
}

std::shared_ptr<const Swap> BuildSwap(native::Runtime& r, const CabbirdIl2CppServiceV2* service, ModelHook& hook,
                                      const UnitMap& wanted) {
    if (wanted.empty()) return nullptr;
    auto swap = std::make_shared<Swap>(service);
    for (const auto& [world, dorm] : wanted) {
        auto* worldRow = Row(r, "TDUnit", world);
        auto* dormRow = Row(r, "TDUnit", dorm);
        if (!worldRow || !dormRow) continue;
        hook.Install(r, worldRow);
        auto* model = hook.ReadOriginal(r, dormRow);
        if (!model) continue;
        const auto handle = r.Api().v1.il2cpp_gchandle_new(model, false);
        native::Require(handle != nullptr, "GC handle for the dorm model is unavailable");
        swap->Add(r.Read<std::int32_t>(worldRow, "rowOffset", "System.Int32"), model, handle);
    }
    return swap;
}

void Log(Context& c, std::uint32_t level, const std::string& line) {
    c.core->log(c.core->user, level, cabbird::sdk::StringView(line));
}

// Read the actual, completed formation model. Registered cloth maps alone cannot distinguish a
// missing simulation asset from a prefab with embedded components that were never registered.
// Keep this bounded to our formation, once per instance, without changing bones or cloth state.
void InspectModels(Context& c, native::Runtime& r) {
    constexpr auto avatarTypes = "Lens.Gameplay.Managers.CostumeChangeManager.";
    auto* players = r.Invoke(r.Method(kWorld, "get_playerMgr", "Azur.Gameplay.PlayerModule.PlayerManager", {}, true));
    auto* mine = players ? Call(r, players, "get_myPlayerData", "Azur.Gameplay.PlayerModule.MyPlayerData") : nullptr;
    if (!mine) return;
    for (auto* formation : r.Items(r.Ref(mine, "formationHeroes",
             "System.Collections.Generic.Dictionary<System.Int32,Azur.Gameplay.PlayerModule.FormationHero>"), 16)) {
        auto* handle = Call(r, formation, "GetHeroEntity", "Lens.Gameplay.Modules.BigWorld.EntityHandle");
        if (!handle || !r.Value<bool>(Call(r, handle, "IsValid", "System.Boolean"))) continue;
        auto* entity = Call(r, handle, "get_entity", "Lens.Gameplay.Modules.BigWorld.Entity");
        if (!entity || !r.Value<bool>(Call(r, entity, "get_isReady", "System.Boolean"))) continue;
        auto* avatar = Call(r, entity, "get_biologyAvatar", (std::string(avatarTypes) + "BiologyAvatar").c_str());
        if (!avatar) continue;
        const auto instance = Int(r, avatar, "GetInstanceID");
        if (c.inspectedModels.contains(instance)) continue;
        auto* parts = Call(r, avatar, "get_part", (std::string(avatarTypes) + "PartSerializeData").c_str());
        if (!parts || !r.Value<bool>(Call(r, parts, "IsAllLoaded", "System.Boolean"))) continue;
        auto* cloth = Call(r, avatar, "get_magicaCloth2", (std::string(avatarTypes) + "MagicaCloth2SerializeData").c_str());
        if (!cloth || r.Value<bool>(Call(r, cloth, "get_IsAssembling", "System.Boolean"))) continue;
        c.inspectedModels.insert(instance);
        try {
            auto emit = [&](const char* kind, Json data) {
                data["modelInstance"] = instance;
                Log(c, CABBIRD_CORE_LOG_LEVEL_V1_INFO, std::string("Dorm outfit ") + kind + ": " + data.dump());
            };
            auto entries = [&](Object* hashList, std::size_t limit) {
                // HashList.Values is a value type; enumerating HashList itself yields key/value
                // pairs. Its existing list getter gives the actual part/component objects.
                return r.Items(Call(r, hashList, "get_luaList", "@ref"), limit);
            };
            auto* bone = Call(r, avatar, "get_bone", (std::string(avatarTypes) + "BoneSerializeData").c_str());
            auto* go = Call(r, avatar, "get_gameObject", "UnityEngine.GameObject");
            bool includeInactive = true;
            const auto* children = r.Method("UnityEngine.GameObject", "GetComponentsInChildren", "UnityEngine.Component[]",
                {"System.Type", "System.Boolean"});
            auto* oldCloth = Call(r, avatar, "get_magicaCloth", (std::string(avatarTypes) + "MagicaClothSerializeData").c_str());
            emit("model", {{"entity", r.Read<std::int32_t>(formation, "heroEntityId", "System.Int32")},
                {"unit", Int(r, entity, "get_unitId")},
                {"registeredCloth2", entries(r.Ref(cloth, "clothMap"), 1024).size()},
                {"registeredCloth1", oldCloth ? entries(r.Ref(oldCloth, "clothMap"), 1024).size() : 0},
                {"clothActive", r.Read<bool>(cloth, "isActive", "System.Boolean")},
                {"clothWeight", r.Value<float>(Call(r, cloth, "get_blendWeight", "System.Single"))}});
            for (const auto type : {"MagicaCloth2.MagicaCloth", "Lens.Gameplay.Tools.MagicaCloth.BaseCloth", "UnityEngine.Cloth"}) {
                const auto components = r.Items(r.Invoke(children, go, {r.SystemType(type), &includeInactive}), 1024);
                emit("components", {{"type", type}, {"count", components.size()}});
                for (auto* component : components) {
                    Json data{{"type", type}, {"name", r.View().ReadString(Call(r, component, "get_name", "System.String")).value_or("")},
                        {"enabled", r.Value<bool>(Call(r, component, "get_enabled", "System.Boolean"))}};
                    if (std::string_view(type) == "MagicaCloth2.MagicaCloth") {
                        data["weight"] = r.Read<float>(component, "blendWeightProperty", "System.Single");
                        // Read the field: get_Process lazily constructs a process in some builds.
                        auto* process = r.Ref(component, "process", "MagicaCloth2.ClothProcess");
                        if (process) {
                            data["team"] = Int(r, process, "get_TeamId");
                            data["running"] = r.Value<bool>(Call(r, process, "IsRunning", "System.Boolean"));
                            data["result"] = r.View().ReadString(Call(r,
                                Call(r, process, "get_InitDataResult", "MagicaCloth2.ResultCode"),
                                "ToString", "System.String")).value_or("");
                        } else data["process"] = nullptr;
                    }
                    emit("component", std::move(data));
                }
            }
            struct Vector3 { float x, y, z; };
            auto vector = [](Vector3 value) { return Json::array({value.x, value.y, value.z}); };
            for (auto* part : entries(r.Ref(parts, "avatarPartMap"), 256)) {
                const auto name = r.View().ReadString(r.Ref(part, "partName", "System.String")).value_or("");
                const auto path = "Character/MagicaCloth2/ast_" + name + ".asset";
                const auto available = r.Value<bool>(r.Invoke(r.Method("Lens.Framework.AzurAssets", "CheckLocationValid",
                    "System.Boolean", {"System.String"}, true), nullptr, {r.String(path)}));
                emit("part", {{"name", name}, {"cloth2Resource", available}});
                for (auto* mesh : r.Items(Call(r, part, "get_meshDatas", (std::string(avatarTypes) + "MeshData[]").c_str()), 128)) {
                    for (auto* rest : r.Items(r.Ref(mesh, "bones", (std::string(avatarTypes) + "BoneData[]")), 2048)) {
                        const auto boneName = r.View().ReadString(r.Ref(rest, "boneName", "System.String")).value_or("");
                        auto lower = boneName;
                        std::transform(lower.begin(), lower.end(), lower.begin(), [](unsigned char ch) { return static_cast<char>(std::tolower(ch)); });
                        if (lower.find("foot") == std::string::npos && lower.find("toe") == std::string::npos &&
                            lower.find("ankle") == std::string::npos && lower.find("heel") == std::string::npos) continue;
                        auto hash = r.Read<std::int32_t>(rest, "boneHash", "System.Int32");
                        auto* transform = Call(r, bone, "GetBone", "UnityEngine.Transform", {"System.Int32"}, {&hash});
                        Json data{{"part", name}, {"bone", boneName}, {"bound", transform != nullptr},
                            {"restPosition", vector(r.Read<Vector3>(rest, "localPosition", "UnityEngine.Vector3"))},
                            {"restEuler", vector(r.Read<Vector3>(rest, "localEulerAngles", "UnityEngine.Vector3"))},
                            {"restScale", vector(r.Read<Vector3>(rest, "localScale", "UnityEngine.Vector3"))}};
                        if (transform) {
                            data["position"] = vector(r.Value<Vector3>(Call(r, transform, "get_localPosition", "UnityEngine.Vector3"), "UnityEngine.Vector3"));
                            data["euler"] = vector(r.Value<Vector3>(Call(r, transform, "get_localEulerAngles", "UnityEngine.Vector3"), "UnityEngine.Vector3"));
                            data["scale"] = vector(r.Value<Vector3>(Call(r, transform, "get_localScale", "UnityEngine.Vector3"), "UnityEngine.Vector3"));
                        }
                        emit("foot", std::move(data));
                    }
                }
            }
        } catch (const std::exception& e) {
            Log(c, CABBIRD_CORE_LOG_LEVEL_V1_WARNING, "Dorm outfit model inspection: " + std::string(e.what()));
        }
    }
}

void Fail(Context& c, std::string message) {
    {
        std::scoped_lock lock(c.mutex);
        if (message == c.error) return;
        c.error = message;
    }
    Log(c, CABBIRD_CORE_LOG_LEVEL_V1_WARNING, message);
}

CabbirdStatusV1 CABBIRD_CALL Work(void* raw, const CabbirdIl2CppApiV2* api) noexcept {
    auto& c = *static_cast<Context*>(raw);
    try {
        native::Require(api != nullptr, "The IL2CPP invocation API is unavailable");
        native::Runtime r(*api, &c.metadata);
        Settings settings;
        { std::scoped_lock lock(c.mutex); settings = c.settings; }
        UnitMap wanted;
        if (settings.enabled) {
            auto rows = ReadHeroes(r, c.shipped);
            for (const auto& row : rows)
                if (std::find(settings.heroes.begin(), settings.heroes.end(), row.hero) != settings.heroes.end())
                    wanted[row.worldUnit] = row.dormUnit;
            const auto count = rows.size();
            bool changed{};
            {
                std::scoped_lock lock(c.mutex);
                changed = count != c.rows.size();
                c.rows = std::move(rows);
                c.error.clear();
            }
            if (changed) Log(c, CABBIRD_CORE_LOG_LEVEL_V1_INFO, "Dorm outfit: " + std::to_string(count) + " heroes have a dorm look");
        }
        if (wanted != c.applied) {
            c.hook.Publish(BuildSwap(r, c.il2cpp, c.hook, wanted));
            c.applied = std::move(wanted);
            c.reload = true;
        }
        // Reclaim the hook after the other plugin unloads, even with unchanged settings.
        if (!c.applied.empty()) c.hook.Install(r, Row(r, "TDUnit", c.applied.begin()->first));
        if (c.hook.CompositionChanged()) c.reload = true;
        if (c.reload && ReloadFormation(r)) {
            c.reload = false;
            if (!c.applied.empty()) cabbird::plugins::usage::Used(64);
        }
        if (settings.enabled && !c.reload) {
            try { InspectModels(c, r); }
            catch (const std::exception& e) {
                if (c.inspectionError != e.what()) {
                    c.inspectionError = e.what();
                    Log(c, CABBIRD_CORE_LOG_LEVEL_V1_WARNING, "Dorm outfit model inspection: " + c.inspectionError);
                }
            }
        }
        else if (!settings.enabled) c.inspectedModels.clear();
        return Ok();
    } catch (const std::exception& e) {
        Fail(c, e.what());
        return Status(CABBIRD_STATUS_V1_UNAVAILABLE);
    } catch (...) {
        Fail(c, "Dorm outfit update failed");
        return Status(CABBIRD_STATUS_V1_FAILED);
    }
}

void CABBIRD_CALL Update(void* raw, double) noexcept {
    auto& c = *static_cast<Context*>(raw);
    try {
        if (!c.running.load()) return;
        const auto now = Clock::now();
        if (!c.dirty.exchange(false) && now < c.next) return;
        c.next = now + kRefreshEvery;
        const auto status = c.il2cpp->with_runtime_v2(c.il2cpp->user, Work, &c);
        if (!Succeeded(status) && status.code != CABBIRD_STATUS_V1_UNAVAILABLE && status.code != CABBIRD_STATUS_V1_FAILED)
            Fail(c, "IL2CPP runtime is unavailable (" + std::to_string(status.code) + ")");
    } catch (...) {}
}

void Save(Context& c) {
    c.config.Queue(Json(c.settings));
    c.dirty.store(true);
}

void CABBIRD_CALL Draw(void* raw, const CabbirdUiServiceV1* ui) noexcept {
    auto& c = *static_cast<Context*>(raw);
    try {
        if (!ui || ui->struct_size < kAppearanceUiBytes || !ui->checkbox || !ui->text) return;
        const WindowFrame frame(c.windows, c.window);
        if (!frame || !c.DrawNavigation(ui)) return;
        using cabbird::sdk::StringView;
        Settings settings;
        std::vector<HeroRow> rows;
        std::string error;
        {
            std::scoped_lock lock(c.mutex);
            settings = c.settings;
            rows = c.rows;
            error = c.error;
        }
        bool changed{};
        int enabled = settings.enabled;
        if (ui->checkbox(ui->user, StringView(c.text.Text("dorm-outfit.enabled", "Wear the dorm look outside the dorm")), &enabled)) {
            settings.enabled = enabled != 0;
            changed = true;
        }
        if (!error.empty()) {
            const std::string_view arguments[]{error};
            cabbird::plugins::appearance_ui::Wrapped(ui, StringView(c.text.Format("dorm-outfit.error", "Error: {0}", arguments)));
        }
        if (settings.enabled) {
#ifdef CABBIRD_COMBINED_APPEARANCE
            if (cabbird::plugins::appearance_ui::DrawDormOutfits(ui, c.text, c.heroes, rows, settings.heroes))
                changed = true;
#else
            auto& heroes = settings.heroes;
            for (const auto& row : rows) {
                const auto at = std::find(heroes.begin(), heroes.end(), row.hero);
                int on = at != heroes.end();
                if (ui->checkbox(ui->user, StringView(row.name + "##hero-" + std::to_string(row.hero)), &on)) {
                    if (on) heroes.push_back(row.hero);
                    else heroes.erase(at);
                    changed = true;
                }
            }
#endif
        }
        if (!changed) return;
        std::scoped_lock lock(c.mutex);
        c.settings = std::move(settings);
        cabbird::plugins::usage::Enabled(c.settings.enabled, 64);
        Save(c);
    } catch (...) {}
}

// Best effort: puts the game's own outfit back on the field; a failure is logged and does not hold the stop.
CabbirdStatusV1 CABBIRD_CALL RestoreFormation(void* raw, const CabbirdIl2CppApiV2* api) noexcept {
    auto& c = *static_cast<Context*>(raw);
    try {
        native::Require(api != nullptr, "The IL2CPP invocation API is unavailable");
        native::Runtime r(*api, &c.metadata);
        if (!ReloadFormation(r)) Log(c, CABBIRD_CORE_LOG_LEVEL_V1_WARNING, "Dorm outfit: the formation reloads with the next outfit change");
    } catch (const std::exception& e) {
        Log(c, CABBIRD_CORE_LOG_LEVEL_V1_WARNING, std::string("Dorm outfit: formation restore failed: ") + e.what());
    } catch (...) {}
    return Ok();
}

CabbirdStatusV1 CABBIRD_CALL Cleanup(void* raw) noexcept {
    try {
        auto& c = *static_cast<Context*>(raw);
        const bool worn = !c.applied.empty();
        if (!c.hook.Release()) return Status(CABBIRD_STATUS_V1_FAILED);
        c.applied.clear();
        c.reload = false;
        if (worn) static_cast<void>(c.il2cpp->with_runtime_v2(c.il2cpp->user, RestoreFormation, &c));
        return Ok();
    } catch (...) { return Status(CABBIRD_STATUS_V1_FAILED); }
}

CabbirdStatusV1 LoadInternal(const CabbirdHostApiV1* host, void** output, AppearanceNavigation* shared) noexcept {
    if (!host || !output) return Status(CABBIRD_STATUS_V1_INVALID_ARGUMENT);
    *output = nullptr;
    try {
        auto c = std::make_unique<Context>(host, shared);
        c->core = Query<CabbirdCoreServiceV1>(host, CABBIRD_CORE_SERVICE_V1_ID);
        const auto invocation = cabbird::sdk::Host(host).Query<CabbirdIl2CppServiceV2>(CABBIRD_IL2CPP_SERVICE_V2_ID, 2);
        c->il2cpp = invocation && invocation.get()->struct_size >= sizeof(CabbirdIl2CppServiceV2) ? invocation.get() : nullptr;
        c->windows = Query<CabbirdWindowServiceV1>(host, CABBIRD_WINDOW_SERVICE_V1_ID);
        c->lifecycle = Query<CabbirdGameLifecycleServiceV1>(host, CABBIRD_GAME_LIFECYCLE_SERVICE_V1_ID);
        const auto* hooks = Query<CabbirdUnityMethodHookServiceV1>(host, CABBIRD_UNITY_METHOD_HOOK_SERVICE_V1_ID);
        if (!c->core || !c->core->log || !c->core->plugin_directory || !c->il2cpp || !c->il2cpp->with_runtime_v2 || !c->il2cpp->release_handles || !c->windows || !c->windows->register_window ||
            !c->windows->release_window || !c->windows->begin || !c->windows->end || !c->lifecycle ||
            !c->lifecycle->register_stop_cleanup || !c->lifecycle->unregister_stop_cleanup || !hooks || !hooks->create ||
            !hooks->refresh || !hooks->release || !hooks->begin_callback || !hooks->end_callback)
            return Status(CABBIRD_STATUS_V1_UNAVAILABLE);
        c->hook.Bind(hooks, ModelHook::Layer::Dorm);
        std::size_t size{};
        auto status = c->core->plugin_directory(c->core->user, nullptr, &size);
        if (!Succeeded(status) && status.code != CABBIRD_STATUS_V1_BUFFER_TOO_SMALL) return status;
        std::string directory(size, '\0');
        status = c->core->plugin_directory(c->core->user, directory.data(), &size);
        if (!Succeeded(status)) return status;
        while (!directory.empty() && directory.back() == '\0') directory.pop_back();
        std::ifstream looks(std::filesystem::path(std::u8string_view(
            reinterpret_cast<const char8_t*>(directory.data()), directory.size())) / "assets" / "dorm-looks.json");
        if (!looks) return Status(CABBIRD_STATUS_V1_UNAVAILABLE);
        const auto shipped = Json::parse(looks);
        for (const auto& [hero, unit] : shipped.items()) c->shipped[std::stoi(hero)] = unit.get<int>();
        status = c->config.Bind(host, "dorm-outfit-settings", ObjectSchema({
            {"enabled", Json{{"type", "boolean"}}},
            {"heroes", Json{{"type", "array"}, {"maxItems", 256}, {"items", Json{{"type", "integer"}}}}}}));
        if (!Succeeded(status)) return status;
        try { if (const auto saved = c->config.Read()) c->settings = saved->get<Settings>(); } catch (...) {}
        cabbird::plugins::usage::Enabled(c->settings.enabled, 64);
        status = c->lifecycle->register_stop_cleanup(c->lifecycle->user, Cleanup, c.get(), &c->cleanup);
        if (!Succeeded(status)) return status;
        *output = c.release();
        return Ok();
    } catch (...) { return Status(CABBIRD_STATUS_V1_FAILED); }
}

CabbirdStatusV1 CABBIRD_CALL Load(const CabbirdHostApiV1* host, void** output) noexcept {
    return LoadInternal(host, output, nullptr);
}

CabbirdStatusV1 CABBIRD_CALL Start(void* raw) noexcept {
    try {
        auto& c = *static_cast<Context*>(raw);
        const auto title = c.text.Text("dorm-outfit.window.title", "Dorm Outfit");
        CabbirdWindowSpecV1 spec{sizeof(spec)};
        spec.id = cabbird::sdk::StringView("dorm-outfit");
        spec.title = cabbird::sdk::StringView(title);
        spec.initial_width = 360; spec.initial_height = 420;
        spec.minimum_width = 320; spec.minimum_height = 180;
        spec.maximum_width = 8192; spec.maximum_height = 8192; spec.default_open = 1;
        const auto status = c.RegisterWindow(AppearancePage::Dorm, spec);
        if (Succeeded(status)) c.running.store(true);
        return status;
    } catch (...) { return Status(CABBIRD_STATUS_V1_FAILED); }
}

CabbirdStatusV1 CABBIRD_CALL Stop(void* raw, std::uint32_t) noexcept {
    try {
        auto& c = *static_cast<Context*>(raw);
        if (!c.BeginStop()) return Ok();
        const bool saved = c.config.Stop();
        if (!c.applied.empty() || !c.hook.Released() || !saved) return Status(CABBIRD_STATUS_V1_FAILED);
        if (c.cleanup.id) {
            const auto status = c.lifecycle->unregister_stop_cleanup(c.lifecycle->user, c.cleanup);
            if (!Succeeded(status) && status.code != CABBIRD_STATUS_V1_NOT_FOUND) return status;
            c.cleanup = {};
        }
        if (c.window.id) {
            const auto status = c.windows->release_window(c.windows->user, c.window);
            if (!Succeeded(status) && status.code != CABBIRD_STATUS_V1_NOT_FOUND) return status;
            c.window = {};
        }
        return Ok();
    } catch (...) { return Status(CABBIRD_STATUS_V1_FAILED); }
}

void CABBIRD_CALL Unload(void* raw) noexcept { try { delete static_cast<Context*>(raw); } catch (...) {} }
} // namespace

#ifdef CABBIRD_COMBINED_APPEARANCE
CabbirdStatusV1 DormOutfitComponentLoad(const CabbirdHostApiV1* host, void** output, AppearanceNavigation& shared) noexcept {
    return LoadInternal(host, output, &shared);
}

extern "C" CabbirdStatusV1 CABBIRD_CALL DormOutfitComponentEntry(CabbirdPluginDescriptorV1* descriptor) {
#else
CABBIRD_SDK_EXPORT CabbirdStatusV1 CABBIRD_CALL CabbirdPluginEntryV1(CabbirdPluginDescriptorV1* descriptor) {
#endif
    if (!descriptor || descriptor->struct_size < sizeof(*descriptor) ||
        descriptor->api_major != CABBIRD_PLUGIN_API_V1_MAJOR) return Status(CABBIRD_STATUS_V1_INVALID_ARGUMENT);
    *descriptor = {sizeof(*descriptor), CABBIRD_PLUGIN_API_V1_MAJOR, CABBIRD_PLUGIN_API_V1_MINOR,
        cabbird::sdk::StringView("cabbird.dorm-outfit"), cabbird::sdk::StringView("Dorm Outfit"),
        cabbird::sdk::StringView("Sakuya, CarolBicsi"), cabbird::sdk::StringView("0.1.6"), Load, Start, Stop, Unload, Update, Draw};
    return Ok();
}
