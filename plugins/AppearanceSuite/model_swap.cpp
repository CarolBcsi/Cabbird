// ModelSwap: replace a hero's local model with another game-owned unit model.
// The target keeps its own unit, animation, skills and gameplay identity. Only the
// local TDUnit model path is changed; no request is sent to the server.
#include "list_ui.hpp"
#include "../shared/activity_provider.hpp"
#include "../AppearanceTools/extra_components.hpp"
#include "cabbird/plugin_support/automation.hpp"
#include "cabbird/plugin_support/native_runtime.hpp"
#include "cabbird/sdk/services/game_lifecycle.h"
#include "../shared/appearance_model_hook.hpp"

#include <algorithm>
#include <array>
#include <atomic>
#include <chrono>
#include <cctype>
#include <cstring>
#include <map>
#include <memory>
#include <mutex>
#include <set>
#include <stdexcept>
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
using UnitMap = std::map<std::int32_t, std::int32_t>; // target unit -> source unit

constexpr auto kWorld = "Lens.Gameplay.Modules.Azur.AzurWorld";
constexpr auto kTable = "Azur.Gameplay.Table.";
constexpr auto kRefreshEvery = std::chrono::seconds(2);

struct Settings {
    bool enabled{};
    int sourceCategory{};
    int sourceUnit{};
    int targetUnit{};
};
NLOHMANN_DEFINE_TYPE_NON_INTRUSIVE_WITH_DEFAULT(Settings, enabled, sourceCategory, sourceUnit, targetUnit)

enum class ModelCategory : int { Character, Kibo, Npc, Other };

struct ModelRow {
    int unit{};
    std::string name;
    ModelCategory category{ModelCategory::Other};
};

using appearance::ModelHook;
using appearance::Swap;

struct Context : AppearancePanel {
    using AppearancePanel::AppearancePanel;
    ConfigStore config;
    native::Cache metadata;
    ModelHook hook;
    const CabbirdCoreServiceV1* core{};
    const CabbirdIl2CppServiceV2* il2cpp{};
    const CabbirdUnityPlayerServiceV1* player{};
    const CabbirdGameLifecycleServiceV1* lifecycle{};
    CabbirdGenerationHandleV1 cleanup{};
    std::atomic_bool dirty{true};
    std::atomic_bool restoreRequested{};
    std::mutex mutex;
    Settings settings;
    appearance_ui::Lookup sourceSearch, targetSearch;
    bool pickingTarget{}, restorePending{};
    std::vector<ModelRow> rows;
    std::string error;
    UnitMap applied;
    bool reload{};
    bool settledIdle{};
    Clock::time_point next;
};

Object* Call(native::Runtime& r, Object* object, const char* method, const char* result,
             std::initializer_list<std::string_view> parameters = {}, std::initializer_list<void*> args = {}) {
    native::Require(object != nullptr, std::string(method) + " receiver is unavailable");
    return r.Invoke(r.Method(r.Api().v1.il2cpp_object_get_class(object), method, result, parameters), object, args);
}
Object* Row(native::Runtime& r, std::int32_t id) {
    if (id <= 0) return nullptr;
    bool errors{};
    auto* row = r.Invoke(r.Method(std::string(kTable) + "TDUnitTable", "GetData", std::string(kTable) + "TDUnit", {"System.Int32", "System.Boolean"}, true),
        nullptr, {&id, &errors});
    return row && r.Read<std::int32_t>(row, "rowOffset", "System.Int32") > 0 ? row : nullptr;
}
int Int(native::Runtime& r, Object* object, const char* getter) {
    return object ? r.Value<std::int32_t>(Call(r, object, getter, "System.Int32")) : 0;
}
std::string LocalizedName(native::Runtime& r, Object* row) {
    if (!row) return {};
    auto* klass = r.Api().v1.il2cpp_object_get_class(row);
    for (const char* getter : {"get_name", "get_unitName", "get_displayName"}) {
        const auto* method = r.TryMethod(klass, getter, "@ref");
        if (!method) continue;
        auto* value = r.Invoke(method, row);
        if (!value) continue;
        if (r.TypeName(value) == "System.String") {
            auto text = r.View().ReadString(value).value_or(std::string{});
            if (!text.empty()) return text;
            continue;
        }
        auto* value_class = r.Api().v1.il2cpp_object_get_class(value);
        if (const auto* read = r.TryMethod(value_class, "get_value", "System.String")) {
            auto* text = r.Invoke(read, value);
            if (text) {
                auto name = r.View().ReadString(text).value_or(std::string{});
                if (!name.empty()) return name;
            }
        }
    }
    return {};
}

std::vector<ModelRow> ReadModels(native::Runtime& r, ModelHook& hook, std::string_view select_label, std::string_view unnamed_label) {
    const auto enumerate = [&](std::string_view table_name, std::string_view row_type, auto&& visit) {
        const std::string table_type = std::string(kTable) + std::string(table_name);
        const auto* get_instance = r.TryMethod(table_type, "GetInstance", table_type, {"System.Boolean"}, true);
        native::Require(get_instance != nullptr, std::string(table_name) + ".GetInstance(Boolean) is unavailable");
        bool force = false;
        auto* table = r.Invoke(get_instance, nullptr, {&force});
        native::Require(table != nullptr, std::string(table_name) + " instance is not initialized");
        auto* table_class = r.Api().v1.il2cpp_object_get_class(table);
        const auto* get_count = r.TryMethod(table_class, "get_Count", "System.Int32");
        std::size_t expected{};
        if (get_count) {
            const auto count = r.Value<std::int32_t>(r.Invoke(get_count, table));
            native::Require(count >= 0, std::string(table_name) + ".Count is invalid");
            expected = static_cast<std::size_t>(count);
        }
        const auto* get_enumerator = r.TryMethod(table_class, "GetEnumerator", "@value");
        if (!get_enumerator) get_enumerator = r.TryMethod(table_class, "GetEnumerator", "@ref");
        native::Require(get_enumerator != nullptr, std::string(table_name) + ".GetEnumerator is unavailable");
        auto* enumerator = r.Invoke(get_enumerator, table);
        native::Require(enumerator != nullptr, std::string(table_name) + ".GetEnumerator returned null");
        auto* enumerator_class = r.Api().v1.il2cpp_object_get_class(enumerator);
        const auto* move_next = r.TryMethod(enumerator_class, "MoveNext", "System.Boolean");
        const auto* current = r.TryMethod(enumerator_class, "get_Current", "@value");
        if (!current) current = r.TryMethod(enumerator_class, "get_Current", "@ref");
        native::Require(move_next && current, std::string(table_name) + " enumerator shape is unavailable");
        std::size_t visited{};
        while (r.Value<bool>(r.Invoke(move_next, enumerator))) {
            native::Require(!get_count || visited < expected,
                std::string(table_name) + " enumerator exceeded its reported Count");
            ++visited;
            auto* pair = r.Invoke(current, enumerator);
            native::Require(pair != nullptr, std::string(table_name) + " enumerator returned a null row");
            auto* pair_class = r.Api().v1.il2cpp_object_get_class(pair);
            const auto* key_method = r.TryMethod(pair_class, "get_Key", "System.Int32");
            const auto* value_method = r.TryMethod(pair_class, "get_Value", row_type);
            native::Require(key_method && value_method, std::string(table_name) + " KeyValuePair shape is unavailable");
            const int key = r.Value<std::int32_t>(r.Invoke(key_method, pair));
            auto* value = r.Invoke(value_method, pair);
            if (key > 0 && value) visit(key, value);
        }
        native::Require(!get_count || visited == expected,
            std::string(table_name) + " enumerator did not match its reported Count");
    };
    std::map<int, std::string> character_names;
    try {
        enumerate("TDHeroClothingTable", "Azur.Gameplay.Table.TDHeroClothing", [&](int, Object* clothing) {
            int hero_id = Int(r, clothing, "get_hero");
            const int unit = Int(r, clothing, "get_unitId");
            if (hero_id <= 0 || unit <= 0) return;
            bool errors{};
            auto* hero = r.Invoke(r.Method(std::string(kTable) + "TDHeroTable", "GetData",
                std::string(kTable) + "TDHero", {"System.Int32", "System.Boolean"}, true), nullptr, {&hero_id, &errors});
            auto name = LocalizedName(r, hero);
            if (name.empty()) name = LocalizedName(r, clothing);
            if (!name.empty()) character_names.try_emplace(unit, std::move(name));
        });
    } catch (...) { character_names.clear(); }

    std::map<int, std::string> pet_names;
    try {
        enumerate("TDPetTable", "Azur.Gameplay.Table.TDPet", [&](int pet_id, Object* pet) {
            auto name = LocalizedName(r, pet);
            if (!name.empty()) pet_names.try_emplace(pet_id, std::move(name));
        });
    } catch (...) { pet_names.clear(); }

    std::map<int, std::string> kibo_names, npc_names;
    try {
        enumerate("TDEnemyTable", "Azur.Gameplay.Table.TDEnemy", [&](int, Object* enemy) {
            const int unit = Int(r, enemy, "get_unitId");
            if (unit <= 0) return;
            const int pet_id = Int(r, enemy, "GetBasePetId");
            if (pet_id > 0) {
                auto pet = pet_names.find(pet_id);
                if (pet != pet_names.end()) { kibo_names.try_emplace(unit, pet->second); return; }
            }
            auto name = LocalizedName(r, enemy);
            if (!name.empty()) npc_names.try_emplace(unit, std::move(name));
        });
    } catch (...) { kibo_names.clear(); npc_names.clear(); }

    std::vector<ModelRow> rows;
    std::set<int> seen;
    enumerate("TDUnitTable", "Azur.Gameplay.Table.TDUnit", [&](int key, Object* row) {
        const int row_offset = r.Read<std::int32_t>(row, "rowOffset", "System.Int32");
        if (key <= 0 || row_offset <= 0 || !seen.insert(key).second) return;
        const int unit = key;
        // JP TDUnit.model normally contains both prefab and instance paths.
        // Runtime::Items validates the full array length, not a requested prefix.
        const auto paths = r.Items(hook.ReadOriginal(r, row), 64);
        if (paths.empty()) return;
        const auto character = character_names.find(unit);
        const auto kibo = kibo_names.find(unit);
        const auto npc = npc_names.find(unit);
        const auto category = character != character_names.end() ? ModelCategory::Character
            : kibo != kibo_names.end() ? ModelCategory::Kibo
            : npc != npc_names.end() ? ModelCategory::Npc : ModelCategory::Other;
        auto name = LocalizedName(r, row);
        if (name.empty() && category == ModelCategory::Character) name = character->second;
        if (name.empty() && category == ModelCategory::Kibo) name = kibo->second;
        if (name.empty() && category == ModelCategory::Npc) name = npc->second;
        if (name.empty()) {
            for (auto* path : paths) {
                name = r.View().ReadString(path).value_or(std::string{});
                if (!name.empty()) break;
            }
        }
        if (name.empty()) name = std::string(unnamed_label) + " #" + std::to_string(unit);
        rows.push_back({unit, std::move(name), category});
    });
    std::sort(rows.begin(), rows.end(), [](const ModelRow& a, const ModelRow& b) {
        if (a.category != b.category) return a.category < b.category;
        return a.name == b.name ? a.unit < b.unit : a.name < b.name;
    });
    native::Require(!rows.empty(), "TDUnitTable has no model-backed rows");
    rows.insert(rows.begin(), ModelRow{0, std::string(select_label), ModelCategory::Other});
    return rows;
}

// The player snapshot blocks login; these game-owned flags also block map transitions
// while the host may still have the preceding player snapshot.
bool WorldReady(native::Runtime& r) {
    if (r.Value<bool>(r.Invoke(r.Method("Azur.Gameplay.Flows.GameFlow",
            "get_inLoading", "System.Boolean", {}, true)))) return false;
    auto* proxy = r.Invoke(r.Method(kWorld, "get_proxyCenter", "Azur.Gameplay.World.Proxy.ProxyManager", {}, true));
    return proxy && r.Value<bool>(Call(r, proxy, "get_worldStarted", "System.Boolean"));
}

bool ReloadFormation(native::Runtime& r) {
    auto* players = r.Invoke(r.Method(kWorld, "get_playerMgr", "Azur.Gameplay.PlayerModule.PlayerManager", {}, true));
    if (!players) return false;
    auto* mine = Call(r, players, "get_myPlayerData", "Azur.Gameplay.PlayerModule.MyPlayerData");
    if (!mine) return false;
    if (r.Value<bool>(Call(r, mine, "get_isMountMainControl", "System.Boolean"))) return false;
    constexpr auto status = "Azur.Gameplay.PlayerModule.EntityCreateStatus";
    const auto formations = r.Items(r.Read<Object*>(mine, "formationHeroes",
        "System.Collections.Generic.Dictionary<System.Int32,Azur.Gameplay.PlayerModule.FormationHero>"), 16);
    if (formations.empty()) return false;
    for (auto* formation : formations)
        if (r.Read<std::int32_t>(formation, "heroEntityCreateStatus", status) ||
            r.Read<std::int32_t>(formation, "petEntityCreateStatus", status)) return false;
    auto* adapter = Call(r, players, "get_myPlayerUnitAdapter", "Azur.Gameplay.PlayerModule.PlayerUnitAdapter");
    if (!adapter) return false;
    auto* formation_manager = [&]() -> Object* {
        constexpr auto manager_type = "Azur.Gameplay.PlayerModule.FormationManager";
        auto* world_class = r.Class(kWorld);
        if (auto* field = r.TryField(world_class, "<formationMgr>k__BackingField", manager_type, true))
            return r.Static<Object*>(field);
        const auto* getter = r.TryMethod(kWorld, "get_formationMgr", manager_type, {}, true);
        return getter ? r.Invoke(getter) : nullptr;
    }();
    if (formation_manager) {
        auto* manager_class = r.Api().v1.il2cpp_object_get_class(formation_manager);
        if (const auto* refresh = r.TryMethod(manager_class, "RefreshMyPlayerFormationData", "System.Void"))
            static_cast<void>(r.Invoke(refresh, formation_manager));
        if (const auto* dispatch = r.TryMethod(manager_class, "TempDispatchSwitchToFormation", "System.Void", {"System.Boolean"})) {
            bool immediate = true;
            static_cast<void>(r.Invoke(dispatch, formation_manager, {&immediate}));
        }
    }
    bool force = true;
    Call(r, adapter, "RefreshFormation", "System.Void", {"System.Action", "System.Boolean"}, {nullptr, &force});
    return true;
}

std::shared_ptr<const Swap> BuildSwap(native::Runtime& r, const CabbirdIl2CppServiceV2* service, ModelHook& hook,
                                      const UnitMap& wanted) {
    if (wanted.empty()) return nullptr;
    auto swap = std::make_shared<Swap>(service);
    swap->handles.reserve(wanted.size());
    for (const auto& [target, source] : wanted) {
        auto* targetRow = Row(r, target);
        auto* sourceRow = Row(r, source);
        if (!targetRow || !sourceRow) continue;
        hook.Install(r, targetRow);
        const auto row_offset = r.Read<std::int32_t>(targetRow, "rowOffset", "System.Int32");
        auto* model = hook.ReadOriginal(r, sourceRow);
        if (!model) continue;
        const auto handle = r.Api().v1.il2cpp_gchandle_new(model, false);
        native::Require(handle != nullptr, "GC handle for the source model is unavailable");
        swap->Add(row_offset, model, handle);
    }
    return swap;
}

void Log(Context& c, std::uint32_t level, const std::string& line) {
    c.core->log(c.core->user, level, cabbird::sdk::StringView(line));
}
void Fail(Context& c, std::string message) {
    {
        std::scoped_lock lock(c.mutex);
        if (message == c.error) return;
        c.error = message;
    }
    Log(c, CABBIRD_CORE_LOG_LEVEL_V1_WARNING, "Model swap: " + message);
}

void Suspend(Context& c) {
    // Let the game create its own formation during loading. Reapply only after
    // the world is usable again, never carry a forced refresh into that phase.
    if (!c.applied.empty()) {
        c.hook.Publish(nullptr);
        c.applied.clear();
        c.dirty.store(true);
    }
    c.reload = false;
    c.settledIdle = false;
}

CabbirdStatusV1 CABBIRD_CALL Work(void* raw, const CabbirdIl2CppApiV2* api) noexcept {
    auto& c = *static_cast<Context*>(raw);
    try {
        native::Require(api != nullptr, "The IL2CPP invocation API is unavailable");
        native::Runtime r(*api, &c.metadata);
        if (!WorldReady(r)) {
            Suspend(c);
            return Ok();
        }
        const auto now = Clock::now();
        if (!c.dirty.exchange(false) && !c.restoreRequested.load() && now < c.next) return Ok();
        c.next = now + kRefreshEvery;
        Settings settings;
        { std::scoped_lock lock(c.mutex); settings = c.settings; }
        if (c.restoreRequested.exchange(false)) {
            settings.enabled = false;
            settings.sourceUnit = 0;
            settings.targetUnit = 0;
            c.hook.Publish(nullptr);
            c.applied.clear();
            c.reload = true;
        }
        std::vector<ModelRow> rows;
        { std::scoped_lock lock(c.mutex); rows = c.rows; }
        const bool read_catalog = rows.empty();
        if (read_catalog)
            rows = ReadModels(r, c.hook, c.text.Text("model-swap.select.none", "Select model"), c.text.Text("model-swap.unnamed.model", "Unnamed model"));
        UnitMap wanted;
        if (settings.enabled && settings.sourceUnit > 0 && settings.targetUnit > 0 && settings.sourceUnit != settings.targetUnit &&
            settings.sourceCategory >= 0 && settings.sourceCategory <= static_cast<int>(ModelCategory::Other)) {
            const auto source = std::find_if(rows.begin(), rows.end(), [&](const ModelRow& row) {
                return row.unit == settings.sourceUnit && static_cast<int>(row.category) == settings.sourceCategory;
            });
            const auto target = std::find_if(rows.begin(), rows.end(), [&](const ModelRow& row) {
                return row.unit == settings.targetUnit && row.category == ModelCategory::Character;
            });
            if (source != rows.end() && target != rows.end()) wanted[target->unit] = source->unit;
        }
        {
            std::scoped_lock lock(c.mutex);
            if (read_catalog) c.rows = std::move(rows);
            c.error.clear();
        }
        if (read_catalog) Log(c, CABBIRD_CORE_LOG_LEVEL_V1_INFO, "Model swap: unit catalog refreshed");
        if (wanted != c.applied) {
            c.hook.Publish(BuildSwap(r, c.il2cpp, c.hook, wanted));
            c.applied = std::move(wanted);
            c.reload = true;
        }
        // Reclaim the hook after the other plugin unloads, even with unchanged settings.
        if (!c.applied.empty()) c.hook.Install(r, Row(r, c.applied.begin()->first));
        if (c.hook.CompositionChanged()) c.reload = true;
        if (c.reload && ReloadFormation(r)) {
            c.reload = false;
            if (!c.applied.empty()) cabbird::plugins::usage::Used(1);
        }
        c.settledIdle = c.applied.empty() && !c.reload;
        return Ok();
    } catch (const std::exception& e) {
        Suspend(c);
        Fail(c, e.what());
        return Status(CABBIRD_STATUS_V1_UNAVAILABLE);
    } catch (...) {
        Suspend(c);
        Fail(c, "Model swap update failed");
        return Status(CABBIRD_STATUS_V1_FAILED);
    }
}

void CABBIRD_CALL Update(void* raw, double) noexcept {
    auto& c = *static_cast<Context*>(raw);
    try {
        if (!c.running.load()) return;
        if (!PlayerValid(ReadPlayer(c.player))) {
            Suspend(c);
            return;
        }
        // An active swap or pending formation refresh needs a per-frame world
        // probe. With neither present, probe on the existing refresh deadline.
        if (c.settledIdle && !c.dirty.load() && !c.restoreRequested.load() && Clock::now() < c.next) return;
        const auto status = c.il2cpp->with_runtime_v2(c.il2cpp->user, Work, &c);
        if (!Succeeded(status)) {
            c.settledIdle = false;
            if (status.code != CABBIRD_STATUS_V1_UNAVAILABLE && status.code != CABBIRD_STATUS_V1_FAILED)
                Fail(c, "IL2CPP runtime is unavailable (" + std::to_string(status.code) + ")");
        }
    } catch (...) {}
}

void Save(Context& c) {
    c.config.Queue(Json(c.settings));
    c.dirty.store(true);
}

void CABBIRD_CALL Draw(void* raw, const CabbirdUiServiceV1* ui) noexcept {
    auto& c = *static_cast<Context*>(raw);
    try {
        if (!ui || ui->struct_size < offsetof(CabbirdUiServiceV1, combo) + sizeof(ui->combo) ||
            !ui->combo || !ui->checkbox || !ui->button || !ui->text || !ui->input_text) return;
        const WindowFrame frame(c.windows, c.window);
        if (!frame || !c.DrawNavigation(ui)) return;
        using cabbird::sdk::StringView;
        Settings settings;
        std::vector<ModelRow> rows;
        std::string error;
        {
            std::scoped_lock lock(c.mutex);
            settings = c.settings;
            rows = c.rows;
            error = c.error;
        }
        bool changed{};
        int enabled = settings.enabled;
        if (ui->checkbox(ui->user, StringView(c.text.Text("model-swap.enabled", "Enable local model replacement")), &enabled)) {
            settings.enabled = enabled != 0;
            changed = true;
        }
        namespace picker = cabbird::plugins::appearance_ui;
        if (changed) c.restorePending = false;
        if (!error.empty()) {
            const std::string_view arguments[]{error};
            picker::Wrapped(ui, StringView(c.text.Format("model-swap.error", "Error: {0}", arguments)));
        }
        if (ui->button(ui->user, StringView(c.text.Text("model-swap.restore", "Restore original models")), 0, 0))
            c.restorePending = true;
        if (c.restorePending) {
            const auto answer = picker::Confirm(ui, c.text,
                c.text.Text("model-swap.reset", "Turn off replacement and clear both model choices?"),
                c.text.Text("model-swap.confirm", "Restore models"));
            if (answer == picker::Decision::Confirm) {
                settings.enabled = false;
                settings.sourceUnit = settings.targetUnit = 0;
                c.restoreRequested.store(true);
                c.pickingTarget = false;
                c.sourceSearch = c.targetSearch = {};
                changed = true;
            }
            c.restorePending = answer == picker::Decision::Pending;
        }

        std::vector<const ModelRow*> sources, targets;
        for (const auto& row : rows) {
            if (!row.unit) continue;
            if (static_cast<int>(row.category) == settings.sourceCategory) sources.push_back(&row);
            if (row.category == ModelCategory::Character) targets.push_back(&row);
        }
        if (sources.empty() && targets.empty() && std::none_of(rows.begin(), rows.end(),
                [](const auto& row) { return row.unit > 0; })) {
            picker::Wrapped(ui, StringView(c.text.Text("model-swap.empty", "No game models are available")));
        } else {
            const auto name = [&](const auto& choices, const ModelRow* row) {
                return picker::Distinguish(c.text, choices, row,
                    [](const auto* item) -> std::string_view { return item->name; },
                    [](const auto* item) { return item->unit; });
            };
            const auto switchList = [&](bool target, const auto& choices, int unit) {
                const auto at = std::find_if(choices.begin(), choices.end(),
                    [&](const auto* row) { return row->unit == unit; });
                const auto current = !unit ? c.text.Text("model-swap.select.none", "Select model")
                    : at == choices.end() ? c.text.Text("model-swap.missing", "Selection unavailable") : name(choices, *at);
                const std::string_view args[]{current};
                const auto label = target
                    ? c.text.Format("model-swap.current.target", "Character to change · {0}", args) + "###model-swap.target"
                    : c.text.Format("model-swap.current.source", "Use this model · {0}", args) + "###model-swap.source";
                if (picker::Choose(ui, label, c.pickingTarget == target)) {
                    c.pickingTarget = target;
                    c.restorePending = false;
                    auto& search = target ? c.targetSearch : c.sourceSearch;
                    search = {};
                    if (at != choices.end()) search.page = static_cast<std::size_t>(at - choices.begin()) / picker::pageSize;
                }
            };
            switchList(false, sources, settings.sourceUnit);
            switchList(true, targets, settings.targetUnit);
            if (settings.sourceUnit == settings.targetUnit && settings.sourceUnit != 0)
                picker::Wrapped(ui, StringView(c.text.Text("model-swap.same", "Source and target must be different")));

            if (!c.pickingTarget) {
                const std::array categories{
                    c.text.Text("model-swap.category.character", "Character"),
                    c.text.Text("model-swap.category.kibo", "Kibo"),
                    c.text.Text("model-swap.category.npc", "NPC"),
                    c.text.Text("model-swap.category.other", "Other")};
                std::array<CabbirdStringViewV1, 4> items{};
                for (std::size_t i = 0; i < categories.size(); ++i) items[i] = StringView(categories[i]);
                auto category = static_cast<std::size_t>(std::clamp(settings.sourceCategory, 0, 3));
                if (ui->combo(ui->user, StringView(picker::Field(ui,
                        c.text.Text("model-swap.source.category", "Source category"), "##model-swap.source.category")),
                        items.data(), items.size(), &category) && static_cast<int>(category) != settings.sourceCategory) {
                    settings.sourceCategory = static_cast<int>(category);
                    settings.sourceUnit = 0;
                    c.sourceSearch = {};
                    c.restorePending = false;
                    sources.clear();
                    for (const auto& row : rows)
                        if (row.unit && static_cast<int>(row.category) == settings.sourceCategory) sources.push_back(&row);
                    changed = true;
                }
            }
            const bool target = c.pickingTarget;
            auto& search = target ? c.targetSearch : c.sourceSearch;
            auto& selected = target ? settings.targetUnit : settings.sourceUnit;
            const auto& choices = target ? targets : sources;
            const auto caption = target ? c.text.Text("model-swap.target.search", "Search target characters")
                                        : c.text.Text("model-swap.source.search", "Search source models");
            if (search.Search(ui, c.text, caption, target ? "##model-swap.target.search" : "##model-swap.source.search"))
                c.restorePending = false;
            const auto clear = target ? c.text.Text("model-swap.clear.target", "Clear target")
                                      : c.text.Text("model-swap.clear.source", "Clear source");
            if (selected && ui->button(ui->user, StringView(clear), 0, 0)) {
                selected = 0;
                c.restorePending = false;
                changed = true;
            }
            std::vector<const ModelRow*> matches;
            for (const auto* row : choices) if (search.Matches(row->name)) matches.push_back(row);
            if (choices.empty()) picker::Wrapped(ui, StringView(c.text.Text("model-swap.category.empty", "No models in this category")));
            else if (matches.empty()) picker::NoMatch(ui, c.text);
            picker::Page(ui, c.text, matches, search.page, target ? "target" : "source", [&](const auto* row) {
                const auto label = name(choices, row) + (target ? "###target-" : "###source-") + std::to_string(row->unit);
                if (picker::Choose(ui, label, row->unit == selected)) {
                    selected = row->unit;
                    c.restorePending = false;
                    changed = true;
                }
            });
        }
        if (!changed) return;
        std::scoped_lock lock(c.mutex);
        c.settings = std::move(settings);
        cabbird::plugins::usage::Enabled(c.settings.enabled, 1);
        Save(c);
    } catch (...) {}
}

CabbirdStatusV1 CABBIRD_CALL RestoreFormation(void* raw, const CabbirdIl2CppApiV2* api) noexcept {
    auto& c = *static_cast<Context*>(raw);
    try {
        native::Require(api != nullptr, "The IL2CPP invocation API is unavailable");
        native::Runtime r(*api, &c.metadata);
        if (!PlayerValid(ReadPlayer(c.player)) || !WorldReady(r)) return Ok();
        if (!ReloadFormation(r)) Log(c, CABBIRD_CORE_LOG_LEVEL_V1_WARNING, "Model swap: formation restores with the next outfit change");
    } catch (const std::exception& e) {
        Log(c, CABBIRD_CORE_LOG_LEVEL_V1_WARNING, std::string("Model swap: formation restore failed: ") + e.what());
    } catch (...) {}
    return Ok();
}
CabbirdStatusV1 CABBIRD_CALL Cleanup(void* raw) noexcept {
    try {
        auto& c = *static_cast<Context*>(raw);
        const bool swapped = !c.applied.empty();
        if (!c.hook.Release()) return Status(CABBIRD_STATUS_V1_FAILED);
        c.applied.clear();
        c.reload = false;
        c.settledIdle = false;
        if (swapped) static_cast<void>(c.il2cpp->with_runtime_v2(c.il2cpp->user, RestoreFormation, &c));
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
        c->player = Query<CabbirdUnityPlayerServiceV1>(host, CABBIRD_UNITY_PLAYER_SERVICE_V1_ID);
        c->lifecycle = Query<CabbirdGameLifecycleServiceV1>(host, CABBIRD_GAME_LIFECYCLE_SERVICE_V1_ID);
        const auto* hooks = Query<CabbirdUnityMethodHookServiceV1>(host, CABBIRD_UNITY_METHOD_HOOK_SERVICE_V1_ID);
        if (!c->core || !c->core->log || !c->il2cpp || !c->il2cpp->with_runtime_v2 || !c->il2cpp->release_handles ||
            !c->windows || !c->windows->register_window || !c->windows->release_window || !c->windows->begin || !c->windows->end ||
            !c->player || !c->player->snapshot ||
            !c->lifecycle || !c->lifecycle->register_stop_cleanup || !c->lifecycle->unregister_stop_cleanup || !hooks ||
            !hooks->create || !hooks->refresh || !hooks->release || !hooks->begin_callback || !hooks->end_callback)
            return Status(CABBIRD_STATUS_V1_UNAVAILABLE);
        c->hook.Bind(hooks, ModelHook::Layer::ModelSwap);
        auto status = c->config.Bind(host, "model-swap-categories-settings", ObjectSchema(Json{
            {"enabled", Json{{"type", "boolean"}}},
            {"sourceCategory", Json{{"type", "integer"}, {"minimum", 0}, {"maximum", 3}}},
            {"sourceUnit", Json{{"type", "integer"}, {"minimum", 0}}},
            {"targetUnit", Json{{"type", "integer"}, {"minimum", 0}}}}));
        if (!Succeeded(status)) return status;
        try { if (const auto saved = c->config.Read()) c->settings = saved->get<Settings>(); } catch (...) {}
        cabbird::plugins::usage::Enabled(c->settings.enabled, 1);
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
        const auto title = c.text.Text("model-swap.window.title", "Model Swap");
        CabbirdWindowSpecV1 spec{sizeof(spec)};
        spec.id = cabbird::sdk::StringView("model-swap");
        spec.title = cabbird::sdk::StringView(title);
        spec.initial_width = 420; spec.initial_height = 640;
        spec.minimum_width = 320; spec.minimum_height = 200;
        spec.maximum_width = 8192; spec.maximum_height = 8192; spec.default_open = 1;
        const auto status = c.RegisterWindow(AppearancePage::Model, spec);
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

CabbirdStatusV1 ModelSwapComponentLoad(const CabbirdHostApiV1* host, void** output, AppearanceNavigation& shared) noexcept {
    return LoadInternal(host, output, &shared);
}

extern "C" CabbirdStatusV1 CABBIRD_CALL ModelSwapComponentEntry(CabbirdPluginDescriptorV1* descriptor) {
    if (!descriptor || descriptor->struct_size < sizeof(*descriptor) || descriptor->api_major != CABBIRD_PLUGIN_API_V1_MAJOR)
        return Status(CABBIRD_STATUS_V1_INVALID_ARGUMENT);
    *descriptor = {sizeof(*descriptor), CABBIRD_PLUGIN_API_V1_MAJOR, CABBIRD_PLUGIN_API_V1_MINOR,
        cabbird::sdk::StringView("cabbird.model-swap"), cabbird::sdk::StringView("Model Swap"),
        cabbird::sdk::StringView("Cabbird / CarolBicsi"), cabbird::sdk::StringView("0.2.5"), Load, Start, Stop, Unload, Update, Draw};
    return Ok();
}
