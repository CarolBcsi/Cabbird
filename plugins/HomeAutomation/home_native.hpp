#pragma once
#include "../shared/activity_provider.hpp"

// Native home requests and snapshots from CarolBcsi/Kibo world.cpp
// BindHomeMetadata, Farm, Ranch, Collect and Snapshot, AGPL-3.0-only
#include "home_runtime.hpp"
#include "action_pacing.hpp"
#include "reward_mute.hpp"
#include "harvest_voice_mute.hpp"
#include "cabbird/plugin_support/home_names.hpp"

#include <algorithm>
#include <array>
#include <cstdint>
#include <exception>
#include <map>
#include <optional>
#include <set>
#include <string>
#include <tuple>
#include <vector>

namespace cabbird::plugins::home {
using native::Object;
using native::Runtime;

struct SellEntry {
    int id{}, guid{}, itemId{}, num{}, change{}, price{};
    std::string name, quality;
};
struct Settings {
    bool water{}, harvest{}, replant{}, ranch{}, collect{};
    bool autoSell{};
    int sellChange{};
    std::vector<int> sellGoods;
    std::vector<int> replantSeeds;
    std::vector<int> replantCounts;
    bool replantFromBag{};
    std::vector<int> preferredSeeds;
    bool Active() const { return water || harvest || replant || ranch || collect || autoSell; }
};
struct SeedOption {
    int itemId{}, count{}, cropId{}, quality{};
    std::string name, cropName;
};
struct Reading {
    struct Production {
        std::string name;
        std::uint64_t amount{}, total{}, finish{};
        bool claimable{};
    };
    bool valid{}, failed{}, deferred{};
    std::string notice;  // a warning for the log, given once
    std::array<std::uint64_t, 4> crops{};
    std::uint64_t nextCrop{}, ranchDrops{}, eggs{};
    std::vector<Production> production;
};

constexpr auto World = "Lens.Gameplay.Modules.Azur.AzurWorld";
constexpr auto Build = "Lens.Gameplay.UI.Home.HomeBuildData";
constexpr auto Crop = "Lens.Gameplay.UI.Home.HomeBuildCropData";
constexpr auto Ranch = "Lens.Gameplay.UI.Home.HomeRanchData";

// Only native deadlines and the account identity survive a Game callback
struct State {
    std::uint32_t owner{};
    std::map<std::uint32_t, std::uint64_t> water, harvest, plant, ranch, collected;
    std::map<std::tuple<std::uint32_t, std::uint32_t, bool>, std::uint64_t> drops;
    std::uint64_t buildings{}, collect{}, inventory{};
    bool loudCollect{};  // per-building collection is unavailable on this client
    // A manual pass can span multiple ticks and a loading screen. Keep its
    // already submitted IDs even after the automatic cooldowns expire.
    struct Manual {
        bool active{}, centerSent{}, allSent{}, retry{};
        std::set<std::uint32_t> buildings, ranches;
        std::set<std::tuple<std::uint32_t, std::uint32_t, bool>> drops;
    } manual;
    home_pacing::WaveTimer harvestWave, ranchWave;
    std::vector<int> replantPlanSeeds, replantPlanCounts;
    std::map<int, int> replantUsed;

    // Void requests have no acknowledgement. Only consume evidence when an
    // existing read sees the same plot or reward change before the deadline.
    // A slot collision can discard a pending observation, never match another ID.
    struct Pending {
        std::uint64_t until{};
        std::uint32_t id{};
        std::uint16_t bit{};

        void Observe(std::uint32_t key, std::uint64_t now, std::uint16_t confirmed) noexcept {
            if (!bit || id != key) return;
            if (now <= until && !(bit & confirmed)) return;
            if (now <= until) cabbird::plugins::usage::Used(bit);
            bit = 0;
        }
    };
    std::array<Pending, 64> plots{};
    std::array<Pending, 16> stores{};
    Pending centerReward{}, workshopReward{};

    static bool HasReward(Pending& pending, std::uint32_t key, std::uint64_t now, bool ready) noexcept {
        pending.Observe(key, now, ready ? 0 : 24);
        return ready;
    }

    void Clear() { *this = {}; }
};

inline Object* Static(Runtime& r, const char* owner, const char* method, const char* result) {
    return r.Invoke(r.Method(owner, method, result, {}, true));
}
inline Object* Call(Runtime& r, Object* object, const char* method, const char* result,
                    std::initializer_list<std::string_view> parameters = {},
                    std::initializer_list<void*> args = {}) {
    native::Require(object != nullptr, std::string(method) + " receiver is unavailable");
    return r.Invoke(r.Method(r.Api().v1.il2cpp_object_get_class(object), method, result, parameters), object, args);
}
inline bool Predicate(Runtime& r, Object* object, const char* method) {
    return r.Value<bool>(Call(r, object, method, "System.Boolean"));
}
template<class K> bool Due(const std::map<K, std::uint64_t>& timers, const K& key, std::uint64_t now) {
    const auto it = timers.find(key);
    return it == timers.end() || now >= it->second;
}
inline std::uint32_t Owner(Runtime& r) {
    auto* player = Static(r, World, "get_playerMgr", "Azur.Gameplay.PlayerModule.PlayerManager");
    return player ? r.Value<std::uint32_t>(Call(r, player, "get_myPlayerId", "System.UInt32")) : 0;
}
inline std::uint32_t SeedConfig(Runtime& r, std::int32_t item) {
    if (item <= 0) return 0;
    auto* config = r.Invoke(r.Method("Azur.Gameplay.Table.TDHomeSeedsTable", "GetConfigByItemId",
        "Azur.Gameplay.Table.TDHomeSeeds", {"System.Int32"}, true), nullptr, {&item});
    if (!config) return 0;
    const auto id = r.Value<std::int32_t>(Call(r, config, "get_id", "System.Int32"));
    return id > 0 ? static_cast<std::uint32_t>(id) : 0;
}
inline std::uint32_t InventorySeed(Runtime& r) {
    auto* bag = Static(r, World, "get_BagMgr", "Azur.Gameplay.PlayerModule.BagManager");
    native::Require(bag != nullptr, "Inventory is not active");
    auto* dictionary = Call(r, bag, "getAllItem",
        "System.Collections.Generic.Dictionary<System.Int32,Azur.Gameplay.PlayerModule.BagManager.BagItemData>");
    const auto* seed = r.Method("Azur.Gameplay.Table.TDHomeSeedsTable", "IsSeed", "System.Boolean", {"System.Int32"}, true);
    std::int32_t best{}, amount{};
    for (auto* key : r.Keys(dictionary, 4096)) {
        auto id = r.Value<std::int32_t>(key);
        if (id <= 0 || !r.Value<bool>(r.Invoke(seed, nullptr, {&id}))) continue;
        const auto count = r.Value<std::int32_t>(Call(r, bag, "getItemNumByItemId", "System.Int32", {"System.Int32"}, {&id}));
        if (count > amount) { best = id; amount = count; }
    }
    return static_cast<std::uint32_t>(best);
}
// Seed config id for the most abundant chosen seed that is actually in the bag.
inline std::uint32_t ChosenSeed(Runtime& r, const std::vector<int>& wanted) {
    if (wanted.empty()) return 0;
    auto* bag = Static(r, World, "get_BagMgr", "Azur.Gameplay.PlayerModule.BagManager");
    native::Require(bag != nullptr, "Inventory is not active");
    const auto* seed = r.Method("Azur.Gameplay.Table.TDHomeSeedsTable", "IsSeed", "System.Boolean", {"System.Int32"}, true);
    std::int32_t best{}, bestCount{};
    for (auto id : wanted) {
        if (id <= 0 || !r.Value<bool>(r.Invoke(seed, nullptr, {&id}))) continue;
        const auto count = r.Value<std::int32_t>(Call(r, bag, "getItemNumByItemId", "System.Int32", {"System.Int32"}, {&id}));
        if (count <= bestCount) continue;
        const auto config = SeedConfig(r, id);
        if (!config) continue;
        best = static_cast<std::int32_t>(config);
        bestCount = count;
    }
    return static_cast<std::uint32_t>(best);
}
inline SeedOption DescribeSeed(Runtime& r, std::int32_t item, int count, bool valid) {
    SeedOption option;
    option.itemId = item;
    option.count = count;
    if (const auto* name = home_names::Shared().Find(home_names::Item, item)) option.name = *name;
    if (!valid) return option;  // Keep stale saved IDs removable without asking a table for an invalid row.
    auto* config = r.Invoke(r.Method("Azur.Gameplay.Table.TDHomeSeedsTable", "GetConfigByItemId",
        "Azur.Gameplay.Table.TDHomeSeeds", {"System.Int32"}, true), nullptr, {&item});
    if (config && r.Read<std::int32_t>(config, "rowOffset", "System.Int32") > 0) {
        option.cropId = r.Value<std::int32_t>(Call(r, config, "get_cropID", "System.Int32"));
        option.quality = r.Value<std::int32_t>(Call(r, config, "get_cropStar", "System.Int32"));
        auto* name = Call(r, config, "get_cropName", "Lens.Gameplay.Modules.BigWorld.Config.LangString");
        option.cropName = r.View().ReadString(Call(r, name, "get_value", "System.String")).value_or(std::string{});
    }
    if (option.name.empty()) {
        bool errors{};
        auto* row = r.Invoke(r.Method("Azur.Gameplay.Table.TDCommonItemTable", "GetData",
            "Azur.Gameplay.Table.TDCommonItem", {"System.Int32", "System.Boolean"}, true), nullptr, {&item, &errors});
        if (row && r.Read<std::int32_t>(row, "rowOffset", "System.Int32") > 0) {
            auto* name = Call(r, row, "get_name", "Lens.Gameplay.Modules.BigWorld.Config.LangString");
            option.name = r.View().ReadString(Call(r, name, "get_value", "System.String")).value_or(std::string{});
        }
    }
    return option;
}
inline std::vector<SeedOption> ListSeeds(Runtime& r, const std::vector<int>& selected) {
    auto* bag = Static(r, World, "get_BagMgr", "Azur.Gameplay.PlayerModule.BagManager");
    native::Require(bag != nullptr, "Inventory is not active");
    auto* dictionary = Call(r, bag, "getAllItem",
        "System.Collections.Generic.Dictionary<System.Int32,Azur.Gameplay.PlayerModule.BagManager.BagItemData>");
    std::set<int> ids(selected.begin(), selected.end());
    for (auto* key : r.Keys(dictionary, 4096)) ids.insert(r.Value<std::int32_t>(key));
    const auto* seed = r.Method("Azur.Gameplay.Table.TDHomeSeedsTable", "IsSeed", "System.Boolean", {"System.Int32"}, true);
    std::vector<SeedOption> result;
    for (auto id : ids) {
        if (id <= 0) continue;
        const bool valid = r.Value<bool>(r.Invoke(seed, nullptr, {&id}));
        const bool saved = std::find(selected.begin(), selected.end(), id) != selected.end();
        if (!valid && !saved) continue;
        const auto count = valid ? std::max(0, r.Value<std::int32_t>(Call(r, bag, "getItemNumByItemId",
            "System.Int32", {"System.Int32"}, {&id}))) : 0;
        if (count > 0 || saved) result.push_back(DescribeSeed(r, id, count, valid));
    }
    std::stable_sort(result.begin(), result.end(), [](const auto& a, const auto& b) {
        return std::tie(a.cropId, a.quality, a.itemId) < std::tie(b.cropId, b.quality, b.itemId);
    });
    return result;
}

constexpr int kSeedWarehouseSlots = 12;
struct WarehouseSlot {
    int item{}, count{};
    std::uint64_t guid{};
    bool operator==(const WarehouseSlot&) const = default;
};
struct CabinLogEntry { int item{}, actual{}, configured{}; };

// The list points to Lens.Gameplay.UI.CommonItem in this JP build, not the
// similarly named protocol model. An unreadable cell invalidates the snapshot.
// autoData is borrowed only for the current Game callback.
struct WarehouseView {
    Object* autoData{};
    std::uint32_t owner{}, cabin{};
    std::vector<WarehouseSlot> cells;
};
inline std::optional<WarehouseView> SeedWarehouse(Runtime& r) noexcept {
    try {
        WarehouseView view;
        view.owner = Owner(r);
        if (!view.owner) return std::nullopt;
        auto* store = Static(r, HomeStore, "GetStore", HomeStore);
        auto* builds = Call(r, store, "GetBuildDatas",
            "System.Collections.Generic.Dictionary<System.UInt32,Lens.Gameplay.UI.Home.HomeBuildData>");
        for (auto* build : r.Items(builds, 4096)) {
            if (!build) continue;
            auto* data = r.Ref(build, "auto", "Lens.Gameplay.UI.Home.HomeBuildAutoData");
            if (!data) continue;
            auto* seeds = r.Ref(data, "seeds", "System.Collections.Generic.List<Lens.Gameplay.UI.CommonItem>");
            if (!seeds) continue;
            view.autoData = data;
            view.cabin = r.Read<std::uint32_t>(build, "guid", "System.UInt32");
            if (!view.cabin) return std::nullopt;
            for (auto* cell : r.Items(seeds, kSeedWarehouseSlots)) {
                if (!cell) return std::nullopt;
                const auto item = r.Read<std::uint32_t>(cell, "itemId", "System.UInt32");
                const auto count = r.Read<std::uint32_t>(cell, "itemNum", "System.UInt32");
                if (!item || !count || item > INT32_MAX || count > INT32_MAX) return std::nullopt;
                view.cells.push_back({static_cast<int>(item), static_cast<int>(count),
                    r.Read<std::uint64_t>(cell, "guid", "System.UInt64")});
            }
            return view;
        }
    } catch (...) {}
    return std::nullopt;
}

inline void OperateSeed(Runtime& r, Object* data, const WarehouseSlot& stack, bool add) {
    auto operation = r.Enum("Protocal.Cs.HomeOperateAutoWorkType", add ? "HoawtAdd" : "HoawtDel");
    auto item = static_cast<std::uint32_t>(stack.item);
    auto amount = static_cast<std::uint32_t>(stack.count);
    auto guid = stack.guid;
    Call(r, data, "Req_OperateSeed", "System.Void",
        {"Protocal.Cs.HomeOperateAutoWorkType", "System.UInt32", "System.UInt32", "System.UInt64",
         "Azur.Gameplay.Core.Net.OnNetMsgCallback"}, {&operation, &item, &amount, &guid, nullptr});
}

inline WarehouseSlot BagSeed(Runtime& r, int item, int wanted) {
    auto* bag = Static(r, World, "get_BagMgr", "Azur.Gameplay.PlayerModule.BagManager");
    auto* dictionary = Call(r, bag, "getAllItem",
        "System.Collections.Generic.Dictionary<System.Int32,Azur.Gameplay.PlayerModule.BagManager.BagItemData>");
    if (!r.Value<bool>(Call(r, dictionary, "ContainsKey", "System.Boolean", {"System.Int32"}, {&item}))) return {};
    auto* entry = Call(r, dictionary, "get_Item", "Azur.Gameplay.PlayerModule.BagManager.BagItemData",
                       {"System.Int32"}, {&item});
    const auto count = r.Read<std::int32_t>(entry, "itemNum", "System.Int32");
    if (count <= 0 || !SeedConfig(r, item)) return {};
    return {item, std::min(wanted, count), r.Read<std::uint64_t>(entry, "guid", "System.UInt64")};
}

inline Object* Manager(Runtime& r) {
    return Static(r, World, "get_HomeMgr", "Lens.Gameplay.Home.HomeManager");
}
inline void PlantInventory(Runtime& r, std::uint32_t item) {
    native::Require(item != 0, "No inventory seed is available for planting");
    Call(r, Manager(r), "FastPlantForGm", "System.Void", {"System.UInt32"}, {&item});
}
inline std::uint32_t SelectedSeed(Runtime& r, Object* store, State& state,
                                  std::uint64_t now, bool& planted) {
    if (auto* manager = Manager(r)) {
        auto* interact = Call(r, manager, "get_InteractModule", "Lens.Gameplay.Home.HomeModule_Interact");
        if (interact) {
            const auto selected = r.Value<std::uint32_t>(Call(r, interact, "get_selectSeedItemId", "System.UInt32"));
            if (selected) return SeedConfig(r, static_cast<std::int32_t>(selected));
        }
    }
    if (now >= state.inventory) {
        state.inventory = now + 2500;
        const auto seed = InventorySeed(r);
        if (seed) {
            if (Manager(r)) { PlantInventory(r, seed); planted = true; return 0; }
            return SeedConfig(r, static_cast<std::int32_t>(seed));
        }
    }
    auto kind = r.Enum("Protocal.Cs.HomeShortcutBarType", "HsbtCrop");
    auto* belt = Call(r, store, "GetBeltItems", "System.Int32[]", {"Protocal.Cs.HomeShortcutBarType"}, {&kind});
    const auto items = r.Items(belt, 64);
    for (auto* value : items) {
        const auto item = r.Value<std::int32_t>(value);
        if (item > 0) return SeedConfig(r, item);
    }
    return 0;
}
inline std::string BuildingName(Runtime& r, Object* build, std::uint32_t id) {
    try {
        auto* config = Call(r, build, "GetBuildConfig", "Azur.Gameplay.Table.TDHomeBuilding");
        auto* name = Call(r, config, "get_name", "Lens.Gameplay.Modules.BigWorld.Config.LangString");
        const auto value = r.View().ReadString(Call(r, name, "get_value", "System.String"));
        if (value && !value->empty()) return *value;
    } catch (const std::exception&) {}
    return std::to_string(id);
}

// Collection buildings, with independent control of reward windows and hero voice.
template<class Claim>
bool CollectAwaitingReplies(Runtime& r, Object* module, State& state, std::uint64_t now, bool force,
                            bool showRewards, bool muteVoice, const Claim& claim, bool& deferred) {
    auto* type = r.Api().v1.il2cpp_object_get_class(module);
    const auto* collections = r.TryMethod(type, "GetAllCollection",
        "System.Collections.Generic.Dictionary<System.UInt32,Lens.Gameplay.UI.Home.HomeCollectBuildData>");
    const auto* canCollect = r.TryMethod(type, "IsCanCollectCommonItemReward", "System.Boolean", {"System.UInt32"});
    constexpr auto currencyState = "Lens.Gameplay.UI.Home.ECurrencyExceedState";
    const auto* exceedsLimit = r.TryMethod(type, "CheckCollectCurrencyExceedState", currencyState, {"System.UInt32"});
    const auto* collect = r.TryMethod(type, muteVoice ? "DoReqCollect" : "ReqCollectTarget", "System.Void",
        {"System.UInt32", "Azur.Gameplay.Core.Net.OnNetMsgCallback", "System.Boolean"});
    // Fall back only when method shape validation fails before any claim is sent.
    if (!collections || !canCollect || !exceedsLimit || !collect) return false;

    unsigned sent{};
    for (auto* key : r.Keys(r.Invoke(collections, module), 256)) {
        auto guid = r.Value<std::uint32_t>(key);
        if (force && state.manual.buildings.contains(guid)) continue;
        if (!force && !Due(state.collected, guid, now)) continue;
        if (!r.Value<bool>(r.Invoke(canCollect, module, {&guid}))) continue;
        // Leave currency limit confirmations to the player.
        if (r.Value<std::int32_t>(r.Invoke(exceedsLimit, module, {&guid}), currencyState) != 0) continue;
        if (sent >= 8) { deferred = force; break; }
        state.collected[guid] = now + 60000;
        claim();
        // A throwing invocation may already have reached the game.
        if (force) state.manual.buildings.insert(guid);
        r.Invoke(collect, module, {&guid, nullptr, &showRewards});
        state.workshopReward = {now + 12000, 0, 16};
        ++sent;
    }
    return true;
}

inline void ReadProduction(Runtime& r, const std::vector<Object*>& builds, Reading& result) {
    for (auto* build : builds) {
        if (!build) continue;
        const auto claim = Predicate(r, build, "CanReward");
        const auto products = r.Items(r.Ref(build, "products", "System.Collections.Generic.List<Lens.Gameplay.UI.Home.HomeBuildProductData>"), 256);
        if (products.empty() && !claim) continue;
        const auto name = BuildingName(r, build, r.Read<std::uint32_t>(build, "guid", "System.UInt32"));
        const auto before = result.production.size();
        for (auto* product : products) {
            if (!product) continue;
            const auto id = r.Read<std::uint32_t>(product, "productId", "System.UInt32");
            const auto total = r.Read<std::uint32_t>(product, "totalCount", "System.UInt32");
            if (!id && !total && !claim) continue;
            const auto amount = r.Read<std::uint32_t>(product, "finishCount", "System.UInt32");
            auto finish = r.Read<std::uint32_t>(product, "totalFinishTime", "System.UInt32");
            if (!finish) finish = r.Read<std::uint32_t>(product, "finishTime", "System.UInt32");
            result.production.push_back({name, amount, total, finish, claim || (total && amount >= total)});
        }
        if (claim && result.production.size() == before) result.production.push_back({name, 0, 0, 0, true});
    }
    std::stable_sort(result.production.begin(), result.production.end(), [](const auto& a, const auto& b) {
        return a.claimable != b.claimable ? a.claimable > b.claimable : a.finish < b.finish;
    });
}

inline Reading Tick(Runtime& r, State& state, Settings settings, std::uint64_t now,
                    bool farm, bool force, bool inventory, bool inspect, bool muteRewards, bool muteVoice) {
    Reading result;
    result.deferred = force;
    if (r.Value<bool>(Static(r, "Azur.Gameplay.Flows.GameFlow", "get_inLoading", "System.Boolean"))) return result;
    const auto owner = Owner(r);
    if (!owner) return result;
    auto* store = Static(r, HomeStore, "GetStore", HomeStore);
    if (!store) return result;
    if (state.owner != owner) {
        if (state.manual.active) force = false;  // never continue a batch on another character
        state.Clear();
        state.owner = owner;
    }
    if (force) state.manual.active = true;
    const bool autoRanch = settings.ranch;
    // Stagger only the first automatic ranch wave. A manual collect bypasses it below.
    if (autoRanch && !force && !state.ranchWave.Scheduled()) {
        state.ranchWave.Defer(now, home_pacing::kAutoRanchInitialDelayMs);
    }
    if (farm) settings.water = settings.harvest = settings.replant = true;
    if (force) settings.ranch = true;
    auto* buildsObject = Call(r, store, "GetBuildDatas", "System.Collections.Generic.Dictionary<System.UInt32,Lens.Gameplay.UI.Home.HomeBuildData>");
    const auto builds = r.Items(buildsObject, 4096);
    result.deferred = false;
    result.valid = true;
    // Before the request: the window stays closed even if this tick fails after sending it.
    const auto claiming = [&] {
        if (muteRewards) MuteWindow::Claim();
        if (muteVoice) static_cast<void>(VoiceMuteWindow::Claim(VoiceMuteWindow::Capture()));
    };
    const bool harvestWaveOpen = settings.harvest && state.harvestWave.Due(now, farm);
    std::uint32_t seed{};
    bool seedLoaded{}, inventoryPlanted{};
    if (inventory) {
        PlantInventory(r, InventorySeed(r));
        seedLoaded = inventoryPlanted = true;
    }
    if (state.replantPlanSeeds != settings.replantSeeds || state.replantPlanCounts != settings.replantCounts) {
        state.replantPlanSeeds = settings.replantSeeds;
        state.replantPlanCounts = settings.replantCounts;
        state.replantUsed.clear();
    }
    const bool quota = !settings.replantFromBag && !settings.replantSeeds.empty();
    const bool preferred = settings.replantFromBag && !settings.preferredSeeds.empty();
    unsigned harvestSent{}, careSent{};
    const unsigned careLimit = farm ? home_pacing::kAutoHarvestWave : 2u;
    bool harvestOverflow{};
    for (auto* build : builds) {
        if (!build) continue;
        auto* crop = r.Ref(build, "crop", Crop);
        if (!crop) continue;
        const auto current = r.Value<std::int32_t>(Call(r, crop, "GetStateInt", "System.Int32"));
        native::Require(current >= 0 && current <= 4, "Crop state is unavailable");
        const bool thirsty = current >= 1 && current <= 3 && Predicate(r, crop, "GetIsNeedWater");
        if (!current) ++result.crops[3];
        else if (current == 4) ++result.crops[2];
        else {
            ++result.crops[0];
            if (thirsty) ++result.crops[1];
            const auto finish = r.Read<std::uint32_t>(crop, "finishTime", "System.UInt32");
            if (finish && (!result.nextCrop || finish < result.nextCrop)) result.nextCrop = finish;
        }
        const auto id = r.Read<std::uint32_t>(build, "guid", "System.UInt32");
        auto& pending = state.plots[id % state.plots.size()];
        const bool growing = current >= 1 && current <= 3;
        pending.Observe(id, now, static_cast<std::uint16_t>(
            (growing && !thirsty ? 1 : 0) | (current == 0 ? 2 : 0) | (growing ? 4 : 0)));
        bool quiet = false;
        if (settings.harvest && harvestWaveOpen && current == 4 && Due(state.harvest, id, now)) {
            if (harvestSent >= home_pacing::kAutoHarvestWave) { harvestOverflow = true; continue; }
            state.harvest[id] = now + 5000;
            claiming();
            Call(r, crop, "Req_Harvest", "System.Void", {"Azur.Gameplay.Core.Net.OnNetMsgCallback", "System.Boolean"}, {nullptr, &quiet}); ++harvestSent;
            pending = {now + 10000, id, 2};
        } else if (settings.water && thirsty && Due(state.water, id, now)) {
            if (careSent >= careLimit) continue;
            state.water[id] = now + 5000;
            Call(r, crop, "Req_Water", "System.Void", {"System.Boolean"}, {&quiet}); ++careSent;
            pending = {now + 10000, id, 1};
        } else if (settings.replant && current == 0 && Due(state.plant, id, now)) {
            if (careSent >= careLimit) continue;
            if (inventoryPlanted) continue;
            if (quota) {
                // Quotas apply to individual planting requests, including two
                // plots in the same tick. Cabin seeds need no bag inventory.
                for (std::size_t i{}; i < settings.replantSeeds.size() && i < settings.replantCounts.size(); ++i) {
                    const int item = settings.replantSeeds[i];
                    if (state.replantUsed[item] >= settings.replantCounts[i]) continue;
                    auto config = SeedConfig(r, item);
                    if (!config) continue;
                    state.plant[id] = now + 6000;
                    Call(r, crop, "Req_Plant", "System.Void",
                        {"System.UInt32", "System.Boolean", "System.Collections.Generic.List<System.UInt32>"},
                        {&config, &quiet, nullptr});
                    ++state.replantUsed[item];
                    pending = {now + 10000, id, 4};
                    ++careSent;
                    break;
                }
                continue;
            }
            if (!seedLoaded) {
                seed = preferred ? ChosenSeed(r, settings.preferredSeeds) : SelectedSeed(r, store, state, now, inventoryPlanted);
                seedLoaded = true;
            }
            if (inventoryPlanted) continue;
            if (!seed && !preferred) for (auto* candidate : builds) {
                if (!candidate) continue;
                auto* other = r.Ref(candidate, "crop", Crop);
                if (!other) continue;
                seed = r.Read<std::uint32_t>(other, "seedId", "System.UInt32");
                if (!seed) seed = r.Read<std::uint32_t>(other, "oldSeedId", "System.UInt32");
                if (seed) break;
            }
            if (seed) {
                state.plant[id] = now + 6000;
                Call(r, crop, "Req_Plant", "System.Void", {"System.UInt32", "System.Boolean", "System.Collections.Generic.List<System.UInt32>"}, {&seed, &quiet, nullptr}); ++careSent;
                pending = {now + 10000, id, 4};
            }
        }
    }
    // Only a fully drained wave earns the minute of quiet. A capped scan retries shortly so its
    // tail cannot starve behind the harvest cap. Care work has its own quota and never holds it up.
    if (harvestWaveOpen) state.harvestWave.Finish(now, home_pacing::kAutoHarvestPeriodMs, harvestOverflow);
    if (settings.ranch || inspect) {
        const auto ranches = r.Items(Call(r, store, "get_HomeRanchDataDic", "System.Collections.Generic.Dictionary<System.UInt32,Lens.Gameplay.UI.Home.HomeRanchData>"), 4096);
        unsigned ranchSent{};
        const bool ranchWaveOpen = settings.ranch && (force || state.ranchWave.Due(now));
        bool ranchOverflow{};
        for (auto* ranch : ranches) {
            if (!ranch) continue;
            auto id = r.Read<std::uint32_t>(ranch, "blockId", "System.UInt32");
            auto& stored = state.stores[id % state.stores.size()];
            if (ranchWaveOpen && !(force && state.manual.ranches.contains(id)) &&
                Due(state.ranch, id, now) && State::HasReward(stored, id, now, Predicate(r, ranch, "CanReward"))) {
                if (ranchSent >= home_pacing::kAutoRanchWave) ranchOverflow = true;
                else {
                    state.ranch[id] = now + 6000;
                    if (force) state.manual.ranches.insert(id);
                    claiming();
                    Call(r, store, "ReqRanchStoredRewards", "System.Void", {"System.UInt32", "Azur.Gameplay.Core.Net.OnNetMsgCallback"}, {&id, nullptr}); ++ranchSent;
                    stored = {now + home_pacing::kAutoRanchPeriodMs + 10000, id, 8};
                }
            }
            for (bool egg : {false, true}) {
                auto* dict = r.Ref(ranch, egg ? "eggs" : "drops", egg
                    ? "System.Collections.Generic.Dictionary<System.UInt32,Lens.Gameplay.UI.PetEggData>"
                    : "System.Collections.Generic.Dictionary<System.UInt32,Lens.Gameplay.UI.Home.HomeRanchDropReward>");
                if (!dict) continue;
                const auto drops = r.Items(dict, 4096);
                (egg ? result.eggs : result.ranchDrops) += drops.size();
                for (auto* drop : drops) {
                    if (!ranchWaveOpen || !drop) continue;
                    auto guid = r.Read<std::uint32_t>(drop, "guid", "System.UInt32");
                    const auto key = std::make_tuple(id, guid, egg);
                    if ((force && state.manual.drops.contains(key)) || !Due(state.drops, key, now)) continue;
                    if (ranchSent >= home_pacing::kAutoRanchWave) { ranchOverflow = true; continue; }
                    state.drops[key] = now + 5000;
                    if (force) state.manual.drops.insert(key);
                    claiming();
                    Call(r, store, "Req_PickRanchDrop", "System.Void", {"System.UInt32", "System.UInt32", "System.Boolean", "System.Action"}, {&id, &guid, &egg, nullptr}); ++ranchSent;
                }
            }
        }
        if (ranchWaveOpen) state.ranchWave.Finish(now, home_pacing::kAutoRanchPeriodMs, ranchOverflow);
        if (force && ranchOverflow) result.deferred = true;
    }
    if (settings.collect || force) {
        if (!(force && state.manual.centerSent) && (force || now >= state.buildings) &&
            State::HasReward(state.centerReward, 0, now, Predicate(r, store, "QueryCanReceiveAnyRewardInHomeCenter"))) {
            state.buildings = now + 8000;
            claiming();
            if (force) state.manual.centerSent = true;
            Call(r, store, "ReqReceiveAllBuildingDataInHomeCenter", "System.Void", {"System.Action"}, {nullptr});
            state.centerReward = {now + 12000, 0, 16};
            // Let the reply arrive first, so the same building is not asked for twice.
            if (muteRewards && !force) state.collect = std::max(state.collect, now + 3000);
        }
        auto* module = Call(r, store, "get_HomeCollectModule", "Lens.Gameplay.UI.Home.HomeStoreModule_HomeCollect");
        if (module && !(force && state.manual.allSent) &&
            (force || now >= state.collect) && State::HasReward(state.workshopReward, 0, now,
                Predicate(r, module, "OnHadCanReceiveReward"))) {
            state.collect = now + 8000;
            // Finish a partial manual batch per building even if both mute settings changed.
            const bool perBuilding = (muteRewards || muteVoice || (force && !state.manual.buildings.empty())) && !state.loudCollect;
            if (perBuilding) {
                try {
                    if (!CollectAwaitingReplies(r, module, state, now, force, !muteRewards, muteVoice, claiming, result.deferred)) {
                        native::Require(!force || state.manual.buildings.empty(), "Cannot resume per-building collection: methods are unavailable");
                        state.loudCollect = true;
                        result.notice = "per-building collection methods are unavailable, collecting all at once";
                    }
                    if (force) state.manual.retry = false;
                } catch (const std::exception& error) {
                    if (!force) throw;
                    // Retry only the remaining entries once. A failed invocation
                    // may already have reached the game, so never switch to collect-all.
                    result.failed = true;
                    result.deferred = !state.manual.retry;
                    state.manual.retry = result.deferred;
                    result.notice = std::string(result.deferred ? "resuming manual collection: " :
                                                "manual collection paused, click Collect to continue: ") + error.what();
                    return result;
                }
            }
            if (!perBuilding || state.loudCollect) {
                claiming();
                Call(r, module, "ReqCollectAll", "System.Void");
                state.workshopReward = {now + 12000, 0, 16};
                if (force) state.manual.allSent = true;
            }
        }
    }
    if (force && !result.deferred) state.manual = {};
    // A failed read-only preview must not discard a pending manual batch.
    if (inspect) {
        try { ReadProduction(r, builds, result); }
        catch (const std::exception& error) {
            result.failed = true;
            if (result.notice.empty()) result.notice = std::string("home preview unavailable: ") + error.what();
        }
    }
    return result;
}
} // namespace cabbird::plugins::home
