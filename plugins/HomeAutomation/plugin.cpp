// Home actions ported from CabbirdAP/Kibo and the CarolBcsi maintenance branch
// The host owns scheduling, configuration, windows and the game-thread runtime
#include "../shared/activity_provider.hpp"
#include "cabbird/plugin_support/automation.hpp"
#include "cabbird/plugin_support/ui_prefix.hpp"
#include "cabbird/plugin_support/feature_hotkeys.hpp"
#include "cabbird/plugin_support/home_names.hpp"
#include "home_native.hpp"
#include "seed_warehouse.hpp"
#include "sell_contract.hpp"
#include "reward_mute.hpp"
#include "harvest_voice_mute.hpp"
#include "mill_panel.hpp"
#include "workshop_panel.hpp"
#include "care_panel.hpp"
#include "cabbird/sdk/services/game_lifecycle.h"

#include <atomic>
#include <algorithm>
#include <charconv>
#include <chrono>
#include <cstdio>
#include <cstring>
#include <limits>
#include <memory>
#include <mutex>
#include <optional>
#include <set>

namespace cabbird::plugins::home {
NLOHMANN_DEFINE_TYPE_NON_INTRUSIVE_WITH_DEFAULT(Settings, water, harvest, replant, ranch, collect, autoSell, sellChange, sellGoods, replantSeeds, replantCounts, replantFromBag, preferredSeeds)
}

namespace {
using namespace cabbird::plugins;
using namespace cabbird::plugins::automation;
using cabbird::sdk::Host;
using cabbird::sdk::Localizer;
using cabbird::sdk::Ok;

using Settings = cabbird::plugins::home::Settings;
using Reading = cabbird::plugins::home::Reading;
using SeedOption = cabbird::plugins::home::SeedOption;
using SellRequest = cabbird::plugins::home::SellRequest;
using SellBoxItem = cabbird::plugins::home::SellBoxItem;
struct SellCallback {
    CabbirdIl2CppGCHandleV1 signal{}, callback{};

    void Create(cabbird::plugins::native::Runtime& r) {
        cabbird::plugins::native::Require(!signal && !callback, "A sell callback is already pending");
        auto* event = r.New("System.Threading.ManualResetEventSlim", false);
        bool initiallySet{};
        r.Invoke(r.Method("System.Threading.ManualResetEventSlim", ".ctor", "System.Void", {"System.Boolean"}),
            event, {&initiallySet});
        auto* action = r.Invoke(r.Method("System.Delegate", "CreateDelegate", "System.Delegate",
            {"System.Type", "System.Object", "System.String"}, true), nullptr,
            {r.SystemType("System.Action"), event, r.String("Set")});
        cabbird::plugins::native::Require(action && r.Is(action, r.Class("System.Action")),
            "A managed sell callback is unavailable");
        auto signalHandle = r.Api().v1.il2cpp_gchandle_new(event, false);
        cabbird::plugins::native::Require(signalHandle != nullptr, "Sell callback signal could not be retained");
        auto callbackHandle = r.Api().v1.il2cpp_gchandle_new(action, false);
        if (!callbackHandle) {
            r.Api().v1.il2cpp_gchandle_free(signalHandle);
            throw std::runtime_error("Sell callback could not be retained");
        }
        signal = signalHandle;
        callback = callbackHandle;
    }

    cabbird::plugins::native::Object* Target(const CabbirdIl2CppApiV1& api) const {
        auto* value = callback ? api.il2cpp_gchandle_get_target(callback) : nullptr;
        cabbird::plugins::native::Require(value != nullptr, "Sell callback target is unavailable");
        return value;
    }

    bool IsSet(cabbird::plugins::native::Runtime& r) const {
        auto* event = signal ? r.Api().v1.il2cpp_gchandle_get_target(signal) : nullptr;
        cabbird::plugins::native::Require(event != nullptr, "Sell callback signal is unavailable");
        return r.Value<bool>(r.Invoke(r.Method("System.Threading.ManualResetEventSlim", "get_IsSet", "System.Boolean"), event));
    }

    bool Live() const noexcept { return signal || callback; }
    void Release(const CabbirdIl2CppApiV1& api) noexcept {
        if (callback) api.il2cpp_gchandle_free(callback);
        if (signal) api.il2cpp_gchandle_free(signal);
        callback = signal = nullptr;
    }
};
struct SellCommand {
    std::uint64_t revision{};
    std::vector<int> goods;
    int threshold{};
    bool automatic{};

    bool Matches(const Settings& settings) const {
        return automatic == settings.autoSell && (!automatic || threshold == settings.sellChange) &&
            goods == settings.sellGoods;
    }
};

struct Context {
    explicit Context(const CabbirdHostApiV1* host) : text(host) {}
    Localizer text;
    ConfigStore config;
    ConfigStore muteConfig;  // its own file: an older version would reject a new key in the settings above
    ConfigStore voiceConfig;
    FeatureHotkeys hotkeys;
    cabbird::plugins::native::Cache metadata;
    cabbird::plugins::home::State native;
    cabbird::plugins::home::RewardMute mute;
    cabbird::plugins::home::HarvestVoiceMute voiceMute;
    ui_items::Icons icons;
    cabbird::plugins::mill::Panel mill;
    cabbird::plugins::workshop::Panel workshop;
    kibo_care_embed::Panel care;
    const CabbirdCoreServiceV1* core{};
    const CabbirdIl2CppServiceV2* il2cpp{};
    const CabbirdWindowServiceV1* windows{};
    const CabbirdGameLifecycleServiceV1* lifecycle{};
    CabbirdGenerationHandleV1 window{}, cleanup{};
    std::atomic_bool muteSetting{}, muteRewards{}, muteFailed{};  // saved, in effect (hotkey holds), hook error
    std::atomic_bool voiceSetting{}, harvestVoice{}, voiceFailed{};
    std::atomic_bool running{}, visible{}, collectRequested{}, farmRequested{}, inventoryRequested{};
    std::atomic<std::shared_ptr<const SellCommand>> sellRequest;
    std::atomic_bool sellScanRequest{}, sellResumeRequest{}, sellRunning{}, sellCanCancel{};
    SellCommand sellCommand;
    std::uint64_t sellRevision{};
    std::uint32_t sellOwner{};
    std::atomic_bool sellReview{};
    std::atomic_bool sellBoxMatched{};
    std::mutex mutex;
    Settings settings, effective;
    home::WarehouseRun warehouse; // Game only
    home::WarehouseDisplay cabin; // Render reads this copy under mutex
    std::atomic<std::shared_ptr<const home::WarehouseCommand>> cabinRequest;
    std::atomic_bool cabinBusy{}, cabinCancel{}, cabinVisible{};
    std::chrono::steady_clock::time_point cabinNext{};
    std::chrono::steady_clock::duration warehouseTime{};
    Reading reading;
    std::vector<SeedOption> seedOptions;
    bool replantSeedsExpanded{};
    std::size_t seedPage_{}, salePage_{}, saleReviewPage_{}, productionPage_{};
    std::shared_ptr<const home::WarehouseCommand> cabinDraft; // Render only, submitted after confirmation.
    std::optional<SellCommand> saleDraft;
    bool cabinDraftChanged{}, saleDraftChanged{};
    std::set<std::pair<int, int>> openSeedGroups;  // Render-owned navigation state.
    std::chrono::steady_clock::time_point seedRefreshNext{};
    std::vector<cabbird::plugins::home::SellEntry> sellItems;
    std::string sellNotice;
    std::atomic_bool sellValid{};
    SellCallback sellCallback;
    std::vector<SellRequest> sellBatch;
    std::size_t sellIndex{};
    int sellPhase{};
    home::SellRewardPage sellReward{"pageReward"}, sellTip{"pageCommonRewardsTip"};
    std::chrono::steady_clock::time_point sellNext{}, sellScanNext{}, sellDeadline{};
    std::chrono::steady_clock::time_point next, startupRetry, nextTimingLog;
    bool enteredScene{};
    std::chrono::steady_clock::time_point nextSceneCheck{};
    std::chrono::steady_clock::duration muteTime{}, rewardMuteTime{}, voiceMuteTime{};
    bool initialized{};
    std::string lastError, muteError, voiceError, muteDiag;
    std::chrono::steady_clock::time_point muteCheck{};  // when the hooks are looked at again
    std::chrono::steady_clock::time_point voiceCheck{};
};

Json HomeSettingsSchema() {
    const auto boolean = Json{{"type", "boolean"}};
    auto schema = ObjectSchema({
        {"water", boolean}, {"harvest", boolean}, {"replant", boolean},
        {"ranch", boolean}, {"collect", boolean}, {"autoSell", boolean},
        {"sellChange", {{"type", "integer"}, {"minimum", 0}, {"maximum", 100}}},
        {"sellGoods", {{"type", "array"}, {"maxItems", 2000}, {"uniqueItems", true},
            {"items", {{"type", "integer"}, {"minimum", 1}}}}},
        {"replantFromBag", boolean},
        {"preferredSeeds", {{"type", "array"}, {"maxItems", 2000}, {"uniqueItems", true},
            {"items", {{"type", "integer"}, {"minimum", 1}}}}},
        {"replantSeeds", {{"type", "array"}, {"maxItems", 2000}, {"uniqueItems", true},
            {"items", {{"type", "integer"}, {"minimum", 1}}}}},
        {"replantCounts", {{"type", "array"}, {"maxItems", 2000},
            {"items", {{"type", "integer"}, {"minimum", 0}, {"maximum", 999999999}}}}}});
    // Only the original farming flags exist in all supported settings files.
    schema["required"] = Json::array({"water", "harvest", "replant", "ranch", "collect"});
    return schema;
}

Settings ReadSettings(const Json& saved, bool& migrated) {
    auto settings = saved.get<Settings>();
    auto& seeds = settings.replantSeeds;
    auto& counts = settings.replantCounts;
    // The previous local UI wrote a checkbox list, sometimes with an empty
    // counts array. Retain its inventory-based behavior as a separate mode.
    migrated = !seeds.empty() && counts.empty() && !saved.contains("replantFromBag");
    if (migrated) {
        settings.preferredSeeds = std::move(seeds);
        settings.replantFromBag = true;
        seeds.clear();
    }
    std::size_t kept{};
    for (std::size_t i{}; i < seeds.size() && i < counts.size(); ++i) {
        if (seeds[i] <= 0 || counts[i] <= 0) continue;
        seeds[kept] = seeds[i];
        counts[kept++] = counts[i];
    }
    counts.resize(kept);
    seeds.resize(kept);
    return settings;
}

void SetReplantSeed(Context& c, int id, bool selected) {
    std::scoped_lock lock(c.mutex);
    auto& values = c.settings.preferredSeeds;
    const auto at = std::find(values.begin(), values.end(), id);
    if (selected && at == values.end()) values.push_back(id);
    else if (!selected && at != values.end()) values.erase(at);
    c.effective.preferredSeeds = values;
    c.config.Queue(Json(c.settings));
}

void SetReplantQuantity(Context& c, int item, int count) {
    std::scoped_lock lock(c.mutex);
    auto& seeds = c.settings.replantSeeds;
    auto& counts = c.settings.replantCounts;
    const auto at = std::find(seeds.begin(), seeds.end(), item);
    if (at == seeds.end()) {
        if (!count) return;
        seeds.push_back(item);
        counts.push_back(count);
    } else {
        const auto index = at - seeds.begin();
        if (count) counts[static_cast<std::size_t>(index)] = count;
        else {
            seeds.erase(at);
            counts.erase(counts.begin() + index);
        }
    }
    c.effective.replantSeeds = seeds;
    c.effective.replantCounts = counts;
    c.config.Queue(Json(c.settings));
}

void SetToggle(Context& c, bool Settings::* member, bool value, bool transient) {
    std::scoped_lock lock(c.mutex);
    c.effective.*member = value;
    if (!transient) {
        c.settings.*member = value;
        c.config.Queue(Json(c.settings));
    }
}

void SetMute(Context& c, bool value, bool transient) {
    c.muteRewards.store(value);
    if (!value) cabbird::plugins::home::MuteWindow::Close();
    if (transient) return;
    c.muteSetting.store(value);
    if (!value) c.muteFailed.store(false);
    c.muteConfig.Queue(Json{{"mute", value}});
}

void SetHarvestVoice(Context& c, bool value) {
    c.voiceSetting.store(value);
    if (!value) {
        c.voiceFailed.store(false);
        c.voiceMute.Disable();
    }
    c.voiceConfig.Queue(Json{{"mute", value}});
}

CabbirdStatusV1 BindHotkeys(Context& c, const CabbirdHostApiV1* host) {
    std::vector<FeatureHotkeys::Entry> entries;
    const auto toggle = [&](const char* id, const char* label, const char* english, bool Settings::* member) {
        entries.push_back({id, label, english,
            [&c, member] { std::scoped_lock lock(c.mutex); return c.settings.*member; },
            [&c, member](bool value, bool transient) { SetToggle(c, member, value, transient); }});
    };
    toggle("water", "settings.water", "Auto water", &Settings::water);
    toggle("harvest", "settings.harvest", "Auto harvest", &Settings::harvest);
    toggle("replant", "settings.replant", "Auto replant", &Settings::replant);
    toggle("ranch", "settings.ranch", "Auto collect ranch", &Settings::ranch);
    toggle("collect", "settings.collect", "Auto collect home rewards", &Settings::collect);
    entries.push_back({"mute-rewards", "settings.mute", "No reward or EXP popups when claiming",
        [&c] { return c.muteSetting.load(); },
        [&c](bool value, bool transient) { SetMute(c, value, transient); }});
    entries.push_back({"farm-now", "action.farm", "Water, harvest and replant", {}, {},
        [&c] { c.farmRequested.store(true); }});
    entries.push_back({"collect-now", "action.collect", "Collect home rewards", {}, {},
        [&c] { c.collectRequested.store(true); }});
    entries.push_back({"plant-inventory", "action.inventory", "Plant the most abundant inventory seed", {}, {},
        [&c] { c.inventoryRequested.store(true); }});
    return c.hotkeys.Bind(host, c.text, std::move(entries));
}

void Failure(Context& c, std::string_view detail) noexcept {
    try {
        {
            std::scoped_lock lock(c.mutex);
            c.reading = {};
            c.reading.failed = true;
        }
        if (detail != c.lastError) {
            c.lastError = detail;
            const auto message = std::string("HomeAutomation: ") + c.lastError;
            c.core->log(c.core->user, CABBIRD_CORE_LOG_LEVEL_V1_WARNING, StringView(message));
        }
    } catch (...) {}
}

void ReportMuteStatus(Context& c) {
    const auto status = c.mute.Status();
    if (status == c.muteDiag) return;
    c.muteDiag = status;
    const auto message = "HomeAutomation: mute hooks " + status;
    c.core->log(c.core->user, CABBIRD_CORE_LOG_LEVEL_V1_INFO, StringView(message));
}

// A hook that cannot be set only costs that popup route; the claiming goes on.
// The hooks are set before anything is claimed, and released again once the setting is off.
void PrepareMute(Context& c, cabbird::plugins::native::Runtime& runtime, bool mute) noexcept {
    try {
        if (!mute) {
            if (c.mute.Live() || c.mute.Pending()) static_cast<void>(c.mute.Stop());
            c.muteCheck = {};
            return;
        }
        // Not every tick: a method missing on this client is looked up again after a while only.
        const auto now = std::chrono::steady_clock::now();
        if (now < c.muteCheck) return;
        c.muteCheck = now + std::chrono::seconds(5);
        try {
            c.mute.Install(runtime);
            if (c.mute.Pending()) { c.muteCheck = {}; return; }
            c.muteFailed.store(false);
            c.muteError.clear();
            ReportMuteStatus(c);
        } catch (const std::exception& e) {
            c.muteCheck = now + std::chrono::seconds(30);
            c.muteFailed.store(true);
            ReportMuteStatus(c);
            if (c.muteError == e.what()) return;
            c.muteError = e.what();
            const auto message = "HomeAutomation: reward or home experience popups cannot be muted: " + c.muteError;
            c.core->log(c.core->user, CABBIRD_CORE_LOG_LEVEL_V1_WARNING, StringView(message));
        }
    } catch (...) {}
}

void PrepareHarvestVoice(Context& c, cabbird::plugins::native::Runtime& runtime, bool mute) noexcept {
    try {
        if (!mute) {
            if (c.voiceMute.Live() || c.voiceMute.Pending()) static_cast<void>(c.voiceMute.Stop());
            c.voiceCheck = {};
            return;
        }
        const auto now = std::chrono::steady_clock::now();
        if (now < c.voiceCheck) return;
        c.voiceCheck = now + std::chrono::seconds(5);
        try {
            c.voiceMute.Install(runtime);
            if (c.voiceMute.Pending()) { c.voiceCheck = {}; return; }
            c.voiceFailed.store(false);
            c.voiceError.clear();
        } catch (const std::exception& e) {
            c.voiceCheck = now + std::chrono::seconds(30);
            c.voiceFailed.store(true);
            if (c.voiceError == e.what()) return;
            c.voiceError = e.what();
            const auto message = "HomeAutomation: automatic harvest voice cannot be muted: " + c.voiceError;
            c.core->log(c.core->user, CABBIRD_CORE_LOG_LEVEL_V1_WARNING, StringView(message));
        }
    } catch (...) {}
}

void SellDetails(native::Runtime& r, native::Object* item, home::SellEntry& entry) {
    auto* boxed = r.New("Azur.Gameplay.Table.TDHomeExchangeItem", false);
    auto* field = r.Field("Lens.Gameplay.UI.Home.HomeExchangeBagItemData", "config",
        "Azur.Gameplay.Table.TDHomeExchangeItem");
    r.Api().v1.il2cpp_field_get_value(item, field, r.Api().v1.il2cpp_object_unbox(boxed));
    entry.itemId = r.Value<int>(r.Invoke(r.Method("Azur.Gameplay.Table.TDHomeExchangeItem", "get_itemId", "System.Int32"), boxed));
    entry.price = r.Value<int>(r.Invoke(r.Method("Azur.Gameplay.Table.TDHomeExchangeItem", "get_price", "System.Int32"), boxed));
}

std::vector<cabbird::plugins::home::SellEntry> ReadSellEntries(cabbird::plugins::native::Runtime& r, Localizer& text, std::string& notice) {
    using namespace cabbird::plugins::home;
    std::vector<SellEntry> result;
    auto* store = Static(r, "Lens.Gameplay.UI.Home.HomeStore", "GetStore",
        "Lens.Gameplay.UI.Home.HomeStore");
    if (!store) { notice = text.Text("sell.not_ready", "Open the home screen and scan again"); return result; }
    auto* exchange = Call(r, store, "get_ExchangeModule", "Lens.Gameplay.UI.Home.HomeStoreModule_Exchange");
    auto* list = Call(r, exchange, "GetAllExchangeItem",
        "System.Collections.Generic.List<Lens.Gameplay.UI.Home.HomeExchangeBagItemData>");
    if (!list) throw std::runtime_error("Sellable goods are unavailable");
    for (auto* item : r.Items(list, 500)) {
        if (!item) throw std::runtime_error("A sellable item is unavailable");
        SellEntry entry;
        entry.id = r.Read<int>(item, "id", "System.Int32");
        entry.guid = r.Read<int>(item, "guid", "System.Int32");
        entry.num = r.Read<int>(item, "num", "System.Int32");
        entry.change = r.Read<int>(item, "finalPriceChangePercent", "System.Int32");
        if (entry.id <= 0) throw std::runtime_error("A sellable item ID is invalid");
        if (entry.num <= 0) continue;
        SellDetails(r, item, entry);
        try { entry.name = mill::ItemName(r, entry.itemId); } catch (...) {}
        if (entry.name.empty()) {
            const auto id = std::to_string(entry.itemId);
            const std::string_view args[]{id};
            entry.name = text.Format("sell.item_fallback", "Item #{0}", args);
        }
        result.push_back(std::move(entry));
    }
    std::sort(result.begin(), result.end(), [](const auto& a, const auto& b) {
        return a.change != b.change ? a.change > b.change : a.id < b.id;
    });
    return result;
}

void PollSell(cabbird::plugins::native::Runtime& r, Context& c) {
    try {
        std::string notice;
        const auto owner = home::Owner(r);
        Require(owner != 0, "No player is active");
        auto entries = ReadSellEntries(r, c.text, notice);
        std::scoped_lock lock(c.mutex);
        ++c.sellRevision;
        c.sellOwner = owner;
        c.sellItems = std::move(entries);
        c.sellNotice = std::move(notice);
        c.sellValid.store(c.sellNotice.empty() && !c.sellItems.empty());
    } catch (const std::exception& e) {
        c.core->log(c.core->user, CABBIRD_CORE_LOG_LEVEL_V1_WARNING, StringView(e.what()));
        std::scoped_lock lock(c.mutex);
        c.sellValid.store(false);
        c.sellNotice = c.text.Text("sell.read_failed", "Cannot scan sellable goods");
    } catch (...) {
        std::scoped_lock lock(c.mutex);
        c.sellValid.store(false);
        c.sellNotice = c.text.Text("sell.read_failed", "Cannot scan sellable goods");
    }
}

std::vector<SellBoxItem> ReadSellBox(cabbird::plugins::native::Runtime& r, cabbird::plugins::native::Object* exchange) {
    auto* box = r.Invoke(r.Method("Lens.Gameplay.UI.Home.HomeStoreModule_Exchange", "get_ExchangeBoxData",
        "Lens.Gameplay.UI.Home.HomeExchangeBoxData"), exchange);
    if (!box || !r.Read<bool>(box, "IsValid", "System.Boolean"))
        throw std::runtime_error("Sell box is unavailable");
    auto* list = r.Ref(box, "itemList",
        "System.Collections.Generic.List<Lens.Gameplay.UI.Home.HomeExchangeBoxItemData>");
    if (!list) throw std::runtime_error("Sell box contents are unavailable");
    std::vector<SellBoxItem> result;
    for (auto* item : r.Items(list, 500)) {
        result.push_back({r.Read<int>(item, "exchangeItemId", "System.Int32"),
            r.Value<int>(r.Invoke(r.Method("Lens.Gameplay.UI.Home.HomeExchangeBoxItemData", "get_guid", "System.Int32"), item)),
            r.Read<int>(item, "num", "System.Int32")});
    }
    return result;
}

void PauseSell(Context& c, std::string notice, bool matched = false) {
    c.sellPhase = 3;
    c.sellCanCancel.store(false);
    c.sellRequest.store(nullptr);
    c.sellRunning.store(false);
    c.sellReview.store(true);
    c.sellBoxMatched.store(matched);
    c.sellValid.store(false);
    std::scoped_lock lock(c.mutex);
    c.sellNotice = std::move(notice);
}

void SendSellAdd(cabbird::plugins::native::Runtime& r, Context& c,
                 cabbird::plugins::native::Object* exchange, SellRequest request,
                 std::chrono::steady_clock::time_point now) {
    const auto* add = r.Method("Lens.Gameplay.UI.Home.HomeStoreModule_Exchange",
        "ReqAddExchangeBoxItem", "System.Void",
        {"System.Int32", "System.Int32", "System.Int32", "System.Action"});
    c.sellCallback.Create(r);
    auto* callback = c.sellCallback.Target(r.Api().v1);
    c.sellPhase = 1;
    {
        const auto step = std::to_string(c.sellIndex + 1), size = std::to_string(c.sellBatch.size());
        const std::string_view args[]{step, size};
        std::scoped_lock lock(c.mutex);
        c.sellNotice = c.text.Format("sell.progress", "Adding to sell box {0}/{1}", args);
    }
    c.sellRunning.store(true);
    c.sellNext = now + std::chrono::milliseconds(150);
    c.sellDeadline = now + std::chrono::seconds(8);
    // The game may already have accepted a request that throws. Keep its roots
    // until callback confirmation or Game cleanup to avoid losing that evidence.
    r.Invoke(add, exchange, {&request.itemId, &request.num, &request.guid, callback});
}

void SendSellSettlement(cabbird::plugins::native::Runtime& r, Context& c,
                        cabbird::plugins::native::Object* exchange,
                        std::chrono::steady_clock::time_point now) {
    const auto* settle = r.Method("Lens.Gameplay.UI.Home.HomeStoreModule_Exchange",
        "ReqSettleImmediately", "System.Void", {"System.Action"});
    c.sellCallback.Create(r);
    auto* callback = c.sellCallback.Target(r.Api().v1);
    c.sellPhase = 2;
    {
        std::scoped_lock lock(c.mutex);
        c.sellNotice = c.text.Text("sell.submitted", "Settlement submitted. It can no longer be cancelled.");
    }
    c.sellNext = now + std::chrono::milliseconds(150);
    c.sellDeadline = now + std::chrono::seconds(8);
    const bool muted = c.muteRewards.load();
    const auto remember = [&](home::SellRewardPage& page, std::uint64_t count) {
        bool occupied = true;
        if (muted) {
            try {
                occupied = r.Value<bool>(r.Invoke(r.Method("Azur.Gameplay.UI.UIManager", "IsPageOpeningOrOpened",
                    "System.Boolean", {"System.String"}, true), nullptr, {r.String(page.name)}));
            } catch (...) {}  // Unknown occupancy never grants permission to close.
        }
        page.Begin(count, occupied);
    };
    remember(c.sellReward, home::PageRewardOpenWindow::suppressed.load());
    remember(c.sellTip, home::CommonRewardsTipWindow::suppressed.load());
    if (muted) home::MuteWindow::Open(std::chrono::seconds(15));
    // A thrown invocation does not prove that settlement was not sent. Retain
    // its callback roots until confirmation or Game cleanup.
    r.Invoke(settle, exchange, {callback});
}

void DismissSellReward(native::Runtime& r, home::SellRewardPage& page, std::uint64_t count, bool muted,
                       std::chrono::steady_clock::time_point now) {
    if (!page.Pending(now)) return;
    if (!muted || !home::MuteWindow::Active()) { page.until = {}; return; }
    try {
        auto* name = r.String(page.name);
        const auto check = [&](const char* method) {
            return r.Value<bool>(r.Invoke(r.Method("Azur.Gameplay.UI.UIManager", method, "System.Boolean",
                {"System.String"}, true), nullptr, {name}));
        };
        const bool shown = check("IsPageShowed");
        if (!page.ShouldClose(count, now, shown, !shown && check("IsPageOpeningOrOpened"))) return;
        bool immediate = true;
        r.Invoke(r.Method("Azur.Gameplay.UI.UIManager", "Close", "System.Void",
            {"System.String", "Azur.Gameplay.UI.UIOptions", "System.Action", "System.Boolean"}, true),
            nullptr, {name, nullptr, nullptr, &immediate});
    } catch (...) {
        page.until = {};  // Presentation failure must never retry a completed sale.
    }
}

bool SellSelectionCurrent(Context& c) {
    std::scoped_lock lock(c.mutex);
    return c.sellCommand.Matches(c.settings);
}

// Resolve a previewed stack again immediately before adding it. A changed
// quantity, price or guid requires another preview, not a larger sale.
bool ReadSellBatch(native::Runtime& r, Context& c, native::Object* exchange, const SellRequest* next = nullptr) {
    using namespace cabbird::plugins::home;
    auto* all = Call(r, exchange, "GetAllExchangeItem",
        "System.Collections.Generic.List<Lens.Gameplay.UI.Home.HomeExchangeBagItemData>");
    if (!all) throw std::runtime_error("Sellable goods are unavailable");
    const auto& command = c.sellCommand;
    const auto wanted = [&](int id, int guid, int change) {
        if (next) return id == next->itemId && guid == next->guid;
        return (!command.automatic || change >= command.threshold) &&
            std::find(command.goods.begin(), command.goods.end(), id) != command.goods.end();
    };
    std::vector<SellBoxItem> preview;
    for (const auto& row : c.sellItems)
        if (wanted(row.id, row.guid, row.change)) preview.push_back({row.id, row.guid, row.num});
    std::vector<SellRequest> current;
    for (auto* item : r.Items(all, 500)) {
        const int id = r.Read<int>(item, "id", "System.Int32");
        const int guid = r.Read<int>(item, "guid", "System.Int32");
        const int change = r.Read<int>(item, "finalPriceChangePercent", "System.Int32");
        const int have = r.Read<int>(item, "num", "System.Int32");
        if (have <= 0 || !wanted(id, guid, change)) continue;
        const auto quote = std::find_if(c.sellItems.begin(), c.sellItems.end(), [&](const auto& row) {
            return row.id == id && row.guid == guid && row.change == change && row.num == have;
        });
        if (quote == c.sellItems.end()) return false;
        current.push_back({id, guid, have});
        const int maximum = r.Value<int>(r.Invoke(r.Method("Lens.Gameplay.UI.Home.HomeStoreModule_Exchange",
            "GetMaxAddableNum", "System.Int32", {"Lens.Gameplay.UI.Home.HomeExchangeBagItemData"}), exchange,
            {r.Api().v1.il2cpp_object_unbox(item)}));
        const int amount = std::min(have, maximum);
        if (next) {
            if (amount < next->num) return false;
        } else if (amount > 0) c.sellBatch.push_back({id, guid, amount});
    }
    return current.empty() ? (preview.empty() && !next) : MatchesSellBatch(preview, current);
}

void ProcessSell(cabbird::plugins::native::Runtime& r, Context& c, const Settings& settings) {
    using namespace cabbird::plugins::home;
    const auto now = std::chrono::steady_clock::now();
    if (c.sellReview.load()) {
        c.sellRequest.store(nullptr);
        if (!c.sellResumeRequest.exchange(false)) return;
        try {
            if (c.sellCallback.Live()) {
                if (!c.sellCallback.IsSet(r)) {
                    PauseSell(c, c.text.Text("sell.unconfirmed", "The add request is still unconfirmed, check the sell box before resuming"));
                    return;
                }
                c.sellCallback.Release(r.Api().v1);
            }
            auto* store = Static(r, "Lens.Gameplay.UI.Home.HomeStore", "GetStore",
                "Lens.Gameplay.UI.Home.HomeStore");
            auto* exchange = Call(r, store, "get_ExchangeModule",
                "Lens.Gameplay.UI.Home.HomeStoreModule_Exchange");
            if (!ReadSellBox(r, exchange).empty()) {
                PauseSell(c, c.text.Text("sell.clear_first", "Check and settle or remove the sell box contents before resuming"));
                return;
            }
            c.sellBatch.clear();
            c.sellIndex = 0;
            c.sellPhase = 0;
            c.sellReview.store(false);
            c.sellBoxMatched.store(false);
            c.sellNext = now + std::chrono::seconds(3);
            PollSell(r, c);
        } catch (const std::exception& e) {
            c.core->log(c.core->user, CABBIRD_CORE_LOG_LEVEL_V1_WARNING, StringView(e.what()));
            PauseSell(c, c.text.Text("sell.check_box", "Check the sell box before resuming"));
        }
        return;
    }
    if (c.sellPhase == 0) {
        const auto request = c.sellRequest.exchange(nullptr);
        if (!c.sellValid.load() || (!request && (!settings.autoSell || settings.sellGoods.empty() || now < c.sellNext))) return;
        try {
            c.sellCommand = request ? *request : SellCommand{c.sellRevision, settings.sellGoods, settings.sellChange, true};
            if (!SellSelectionCurrent(c) || c.sellCommand.revision != c.sellRevision ||
                c.sellOwner != Owner(r)) {
                c.sellValid.store(false);
                std::scoped_lock lock(c.mutex);
                c.sellNotice = c.text.Text("sell.changed", "Sale details changed. Scan the goods again.");
                return;
            }
            auto* store = Static(r, "Lens.Gameplay.UI.Home.HomeStore", "GetStore",
                "Lens.Gameplay.UI.Home.HomeStore");
            auto* exchange = Call(r, store, "get_ExchangeModule",
                "Lens.Gameplay.UI.Home.HomeStoreModule_Exchange");
            if (!ReadSellBox(r, exchange).empty()) {
                PauseSell(c, c.text.Text("sell.clear_first", "Check and settle or remove the sell box contents before resuming"));
                return;
            }
            c.sellBatch.clear();
            c.sellIndex = 0;
            if (!ReadSellBatch(r, c, exchange) || !SellSelectionCurrent(c)) {
                c.sellValid.store(false);
                std::scoped_lock lock(c.mutex);
                c.sellNotice = c.text.Text("sell.changed", "Sale details changed. Scan the goods again.");
                return;
            }
            if (!c.sellBatch.empty()) {
                c.sellBoxMatched.store(false);
                c.sellCanCancel.store(true);
                SendSellAdd(r, c, exchange, c.sellBatch.front(), now);
                return;
            }
            std::scoped_lock lock(c.mutex);
            c.sellNotice = c.text.Text("sell.no_goods", "No selected goods can be added to the sell box");
            c.sellValid.store(false);
            c.sellNext = now + std::chrono::seconds(3);
        } catch (const std::exception& e) {
            c.core->log(c.core->user, CABBIRD_CORE_LOG_LEVEL_V1_WARNING, StringView(e.what()));
            PauseSell(c, c.text.Text("sell.check_box", "Check the sell box before resuming"));
        }
        return;
    }
    if (now < c.sellNext) return;
    try {
        if (!c.sellCallback.IsSet(r)) {
            if (now >= c.sellDeadline)
                PauseSell(c, c.text.Text("sell.timeout", "The sell request timed out, check the sell box before resuming"));
            else c.sellNext = now + std::chrono::milliseconds(150);
            return;
        }
        if (!c.sellOwner || c.sellOwner != Owner(r)) {
            c.sellCallback.Release(r.Api().v1);
            PauseSell(c, c.text.Text("sell.account", "Character changed. Check the sell box before resuming."));
            return;
        }
        auto* store = Static(r, "Lens.Gameplay.UI.Home.HomeStore", "GetStore",
            "Lens.Gameplay.UI.Home.HomeStore");
        auto* exchange = Call(r, store, "get_ExchangeModule",
            "Lens.Gameplay.UI.Home.HomeStoreModule_Exchange");
        if (c.sellPhase == 1) {
            const auto expected = std::span<const SellRequest>(c.sellBatch.data(), c.sellIndex + 1);
            if (!MatchesSellBatch(ReadSellBox(r, exchange), expected)) {
                c.sellCallback.Release(r.Api().v1);
                PauseSell(c, c.text.Text("sell.mismatch", "Sell box contents do not match the request, check them before resuming"));
                return;
            }
            c.sellCallback.Release(r.Api().v1);
            ++c.sellIndex;
            const bool settle = c.sellIndex == c.sellBatch.size();
            if (!settle && c.sellCanCancel.load() && !ReadSellBatch(r, c, exchange, &c.sellBatch[c.sellIndex])) {
                PauseSell(c, c.text.Text("sell.partial_changed", "Goods changed. Review the items already added to the sell box."), true);
                return;
            }
            // An accepted add cannot be revoked by dropping the callback.
            // The cancel button and settlement compete for this one decision.
            if (!SellSelectionCurrent(c) || !(settle ? c.sellCanCancel.exchange(false) : c.sellCanCancel.load())) {
                PauseSell(c, c.text.Text("sell.cancelled", "Stopped before settlement. Check the items in the sell box."), true);
                return;
            }
            if (settle) SendSellSettlement(r, c, exchange, now);
            else SendSellAdd(r, c, exchange, c.sellBatch[c.sellIndex], now);
            return;
        }
        if (c.sellPhase != 2) {
            c.sellCallback.Release(r.Api().v1);
            PauseSell(c, c.text.Text("sell.mismatch", "Sell operation entered an invalid state, check the sell box before resuming"));
            return;
        }
        if (!ReadSellBox(r, exchange).empty()) {
            if (now < c.sellDeadline) {
                c.sellNext = now + std::chrono::milliseconds(150);
                return;
            }
            c.sellCallback.Release(r.Api().v1);
            PauseSell(c, c.text.Text("sell.unconfirmed", "Settlement returned but the sell box is not empty, check it before resuming"));
            return;
        }
        c.sellCallback.Release(r.Api().v1);
        cabbird::plugins::usage::Used(32);
        c.sellBatch.clear();
        c.sellIndex = 0;
        c.sellRequest.store(nullptr);
        c.sellPhase = 0;
        c.sellRunning.store(false);
        c.sellValid.store(false);
        c.sellNext = now + std::chrono::seconds(30);
        c.sellScanNext = c.sellNext;
        c.sellReward.Confirm(PageRewardOpenWindow::suppressed.load(), now);
        c.sellTip.Confirm(CommonRewardsTipWindow::suppressed.load(), now);
        c.sellBoxMatched.store(false);
        { std::scoped_lock lock(c.mutex); c.sellNotice = c.text.Text("sell.completed", "Selected goods sold"); }
    } catch (const std::exception& e) {
        c.core->log(c.core->user, CABBIRD_CORE_LOG_LEVEL_V1_WARNING, StringView(e.what()));
        PauseSell(c, c.text.Text("sell.check_box", "Check the sell box before resuming"));
    }
}

void PublishCabin(Context& c) {
    std::scoped_lock lock(c.mutex);
    c.cabin = c.warehouse.display;
    c.cabinBusy.store(c.warehouse.Busy());
}

CabbirdStatusV1 CABBIRD_CALL CabinWork(void* raw, const CabbirdIl2CppApiV2* api) noexcept {
    auto& c = *static_cast<Context*>(raw);
    try {
        Require(api && api->struct_size >= sizeof(*api) && api->api_version == 2, "The IL2CPP invocation API is unavailable");
        const auto view = home::LookupApi(*api, c.metadata);
        native::Runtime runtime(view, &c.metadata);
        const auto now = std::chrono::steady_clock::now();
        const auto ms = std::chrono::duration_cast<std::chrono::milliseconds>(now.time_since_epoch()).count();
        auto& run = c.warehouse;
        auto& out = run.display;
        std::shared_ptr<const home::WarehouseCommand> request;
        {
            std::scoped_lock lock(c.mutex);
            request = c.cabinRequest.exchange(nullptr);
            if (request) c.cabinBusy.store(true);
        }
        const auto snap = home::SeedWarehouse(runtime);
        out.readable = snap.has_value();
        if (snap) {
            if (out.current.owner != snap->owner || out.current.cabin != snap->cabin) {
                out.added.clear();
                out.skipped.clear();
                if (!run.Busy()) out.result = home::WarehouseResult::Idle;
                c.seedRefreshNext = {};
            }
            out.current = {snap->owner, snap->cabin, snap->cells};
            out.readable = true;
        }
        if (c.cabinCancel.exchange(false)) out.result = home::WarehouseResult::Cancelled;
        else {
            if (request) {
                run.Begin(*request, ms);
                if (!snap) out.result = home::WarehouseResult::Unavailable;
            }
            run.Tick(ms,
                [&](int item, int count) { return home::BagSeed(runtime, item, count); },
                [&](const auto& stack, bool add) { home::OperateSeed(runtime, snap->autoData, stack, add); });
        }
        PublishCabin(c);
        // An unavailable bag must not interrupt a pending warehouse confirmation.
        if (c.cabinVisible.load() && !run.Busy() && now >= c.seedRefreshNext) {
            c.seedRefreshNext = now + std::chrono::seconds(3);
            try {
                std::vector<int> selected;
                {
                    std::scoped_lock lock(c.mutex);
                    selected = c.effective.replantSeeds;
                    const auto& legacy = c.effective.preferredSeeds;
                    selected.insert(selected.end(), legacy.begin(), legacy.end());
                }
                for (const auto& cell : out.current.cells) selected.push_back(cell.item);
                for (const auto& entry : out.added) selected.push_back(entry.item);
                for (const auto& entry : out.skipped) selected.push_back(entry.item);
                auto options = home::ListSeeds(runtime, selected);
                std::scoped_lock lock(c.mutex);
                c.seedOptions.swap(options);
            } catch (...) {
                std::scoped_lock lock(c.mutex);
                c.seedOptions.clear();
            }
        }
        return Ok();
    } catch (const std::exception& e) {
        Failure(c, e.what());
    } catch (...) { Failure(c, "Warehouse action failed"); }
    return Status(CABBIRD_STATUS_V1_UNAVAILABLE);
}

// Keep the existing reward and voice setup on Game, but perform just one
// cold preparation per update. Submitting a manual claim waits for both.
struct PreparationRequest { Context& context; bool rewards; };
CabbirdStatusV1 CABBIRD_CALL PrepareWork(void* raw, const CabbirdIl2CppApiV2* api) noexcept {
    auto& [c, rewards] = *static_cast<PreparationRequest*>(raw);
    try {
        Require(api && api->struct_size >= sizeof(*api) && api->api_version == 2, "The IL2CPP invocation API is unavailable");
        const auto view = home::LookupApi(*api, c.metadata);
        native::Runtime runtime(view, &c.metadata);
        const auto start = std::chrono::steady_clock::now();
        if (rewards) {
            PrepareMute(c, runtime, c.muteRewards.load());
            c.rewardMuteTime = std::chrono::steady_clock::now() - start;
        } else {
            PrepareHarvestVoice(c, runtime, c.harvestVoice.load());
            c.voiceMuteTime = std::chrono::steady_clock::now() - start;
        }
        return Ok();
    } catch (...) { return Status(CABBIRD_STATUS_V1_UNAVAILABLE); }
}

CabbirdStatusV1 CABBIRD_CALL GameWork(void* raw, const CabbirdIl2CppApiV2* api) noexcept {
    auto& c = *static_cast<Context*>(raw);
    try {
        Require(api && api->struct_size >= sizeof(*api) && api->api_version == 2, "The IL2CPP invocation API is unavailable");
        const auto view = home::LookupApi(*api, c.metadata);
        cabbird::plugins::native::Runtime runtime(view, &c.metadata);
        const auto wallNow = std::chrono::steady_clock::now();
        Settings settings;
        { std::scoped_lock lock(c.mutex); settings = c.effective; }
        const bool collect = c.collectRequested.exchange(false);
        const bool writing = c.cabinBusy.load() || c.cabinRequest.load();
        if (writing) settings.replant = false;
        const bool farm = !writing && c.farmRequested.exchange(false);
        const bool inventory = !writing && c.inventoryRequested.exchange(false);
        if (!c.sellReview.load() && !c.sellRunning.load() && !c.sellRequest.load() &&
            (c.sellScanRequest.exchange(false) || (settings.autoSell && wallNow >= c.sellScanNext))) {
            PollSell(runtime, c);
            c.sellScanNext = wallNow + std::chrono::seconds(30);
        }
        ProcessSell(runtime, c, settings);
        DismissSellReward(runtime, c.sellReward, home::PageRewardOpenWindow::suppressed.load(), c.muteRewards.load(), wallNow);
        DismissSellReward(runtime, c.sellTip, home::CommonRewardsTipWindow::suppressed.load(), c.muteRewards.load(), wallNow);
        const auto now = std::chrono::duration_cast<std::chrono::milliseconds>(wallNow.time_since_epoch()).count();
        const bool muteRewards = c.muteRewards.load();
        const bool muteHarvestVoice = c.harvestVoice.load();
        const auto reading = cabbird::plugins::home::Tick(runtime, c.native, settings,
            static_cast<std::uint64_t>(now), farm, collect, inventory, c.visible.load(), muteRewards, muteHarvestVoice);
        if (collect && reading.deferred) c.collectRequested.store(true);
        if (!reading.notice.empty()) {
            const auto message = "HomeAutomation: " + reading.notice;
            c.core->log(c.core->user, CABBIRD_CORE_LOG_LEVEL_V1_WARNING, StringView(message));
        }
        c.initialized = c.native.owner != 0;
        c.lastError.clear();
        { std::scoped_lock lock(c.mutex); c.reading = reading; }
        return Ok();
    } catch (const std::exception& e) {
        Failure(c, e.what());
        return Status(CABBIRD_STATUS_V1_UNAVAILABLE);
    } catch (...) {
        Failure(c, "Home action failed");
        return Status(CABBIRD_STATUS_V1_FAILED);
    }
}

// Restoring mill and hatch jobs can create HomeStore before its tables exist.
// Wait for the first playable scene before dispatching any home subsystem.
CabbirdStatusV1 CABBIRD_CALL CheckFirstScene(void* raw, const CabbirdIl2CppApiV2* api) noexcept {
    auto& c = *static_cast<Context*>(raw);
    try {
        if (!api || api->struct_size < sizeof(*api) || api->api_version != 2)
            return Status(CABBIRD_STATUS_V1_UNAVAILABLE);
        const auto view = home::LookupApi(*api, c.metadata);
        native::Runtime r(view, &c.metadata);
        if (r.Value<bool>(home::Static(r, "Azur.Gameplay.Flows.GameFlow", "get_inLoading", "System.Boolean")))
            return Ok();
        auto* world = home::Static(r, home::World, "get_Instance", home::World);
        if (!world || !home::Predicate(r, world, "get_inGame")) return Ok();
        auto* scene = home::Static(r, home::World, "get_service", "Azur.Gameplay.World.Service.SceneService");
        c.enteredScene = scene && home::Predicate(r, scene, "get_inScene") && home::Owner(r) != 0;
        return Ok();
    } catch (...) {
        return Status(CABBIRD_STATUS_V1_UNAVAILABLE);
    }
}

void CABBIRD_CALL Update(void* raw, double) noexcept {
    auto& c = *static_cast<Context*>(raw);
    try {
        if (!c.running.load()) return;
        const auto started = std::chrono::steady_clock::now();
        if (started >= c.nextSceneCheck) {
            const bool wasReady = c.enteredScene;
            c.enteredScene = false;
            c.nextSceneCheck = started + std::chrono::milliseconds(500);
            c.il2cpp->with_runtime_v2(c.il2cpp->user, CheckFirstScene, &c);
            if (c.enteredScene && !wasReady)
                c.core->log(c.core->user, CABBIRD_CORE_LOG_LEVEL_V1_INFO,
                    StringView("HomeAutomation: player scene ready, starting home updates"));
        }
        if (!c.enteredScene) return;
        c.mill.Update(c.il2cpp);
        const auto afterMill = std::chrono::steady_clock::now();
        c.workshop.Update(c.il2cpp);
        const auto afterWorkshop = std::chrono::steady_clock::now();
        c.care.Update(c.il2cpp);
        const auto afterCare = std::chrono::steady_clock::now();
        CabbirdWindowStateV1 state{sizeof(state)};
        if (c.windows->state && Succeeded(c.windows->state(c.windows->user, c.window, &state)) && !state.open) {
            c.visible.store(false);
            c.cabinVisible.store(false);
            c.hotkeys.CancelCapture();
            c.care.WindowHidden();
        }
        { std::scoped_lock lock(c.mutex); c.effective = c.settings; }
        c.muteRewards.store(c.muteSetting.load());
        c.harvestVoice.store(c.voiceSetting.load());
        if (!c.voiceSetting.load()) c.voiceMute.Disable();
        c.hotkeys.Update();
        bool active;
        {
            std::scoped_lock lock(c.mutex);
            const auto& s = c.effective;
            active = s.Active();
            const auto mask = (s.water ? 1 : 0) | (s.harvest ? 2 : 0) | (s.replant ? 4 : 0) |
                (s.ranch ? 8 : 0) | (s.collect ? 16 : 0) | (s.autoSell ? 32 : 0) |
                (c.muteRewards.load() ? 64 : 0) | (c.harvestVoice.load() ? 128 : 0);
            cabbird::plugins::usage::EnabledMask(255, static_cast<std::uint16_t>(mask));
        }
        const auto now = std::chrono::steady_clock::now();
        c.warehouseTime = {};
        if (c.cabinRequest.load() || c.cabinCancel.load() || ((c.cabinBusy.load() || c.cabinVisible.load()) && now >= c.cabinNext)) {
            const auto status = c.il2cpp->with_runtime_v2(c.il2cpp->user, CabinWork, &c);
            if (!Succeeded(status)) {
                c.cabinRequest.store(nullptr);
                c.warehouse.display.readable = false;
                c.warehouse.display.result = home::WarehouseResult::Unavailable;
                PublishCabin(c);
            }
            c.cabinNext = now + (c.cabinBusy.load() ? std::chrono::milliseconds(150) : std::chrono::milliseconds(400));
            c.warehouseTime = std::chrono::steady_clock::now() - now;
        }
        const bool requested = c.collectRequested.load() || c.farmRequested.load() || c.inventoryRequested.load() ||
                               c.sellReward.Pending(now) || c.sellTip.Pending(now) ||
                               c.sellRequest.load() || c.sellScanRequest.load() || c.sellResumeRequest.load() || c.sellRunning.load() ||
                               c.mute.Pending() || c.voiceMute.Pending();
        c.muteTime = {};
        c.rewardMuteTime = c.voiceMuteTime = {};
        const bool ready = active || c.visible.load() || requested;
        const auto rewardDue = [&] {
            return c.muteRewards.load() ? (ready && now >= c.muteCheck)
                : c.mute.Live() || c.mute.Pending() || c.muteCheck.time_since_epoch().count();
        };
        const auto voiceDue = [&] {
            return c.harvestVoice.load() ? (ready && now >= c.voiceCheck)
                : c.voiceMute.Live() || c.voiceMute.Pending() || c.voiceCheck.time_since_epoch().count();
        };
        bool preparing{};
        if (rewardDue() || voiceDue()) {
            const auto start = std::chrono::steady_clock::now();
            PreparationRequest request{c, rewardDue()};
            const auto status = c.il2cpp->with_runtime_v2(c.il2cpp->user, PrepareWork, &request);
            c.muteTime = std::chrono::steady_clock::now() - start;
            preparing = Succeeded(status) && (rewardDue() || voiceDue());
        }
        if (ready && (!preparing || c.sellRunning.load()) && now >= c.next && (requested || now >= c.startupRetry)) {
            c.next = now + (c.sellRunning.load() ? std::chrono::milliseconds(100) : std::chrono::milliseconds(400));
            const auto status = c.il2cpp->with_runtime_v2(c.il2cpp->user, GameWork, &c);
            if (status.code == CABBIRD_STATUS_V1_UNAVAILABLE && !c.metadata.classes.contains(home::HomeStore))
                c.startupRetry = now + std::chrono::seconds(3);
            else c.startupRetry = {};
        }
        const auto end = std::chrono::steady_clock::now();
        if (end - started >= std::chrono::milliseconds(16) && end >= c.nextTimingLog) {
            c.nextTimingLog = end + std::chrono::seconds(3);
            const auto us = [](auto d) { return std::chrono::duration_cast<std::chrono::microseconds>(d).count(); };
            char message[320]{};
            std::snprintf(message, sizeof(message),
                "HomeAutomation: update_us=%lld mill_us=%lld workshop_us=%lld care_us=%lld controls_us=%lld warehouse_us=%lld mute_us=%lld reward_mute_us=%lld voice_mute_us=%lld home_us=%lld",
                us(end - started), us(afterMill - started), us(afterWorkshop - afterMill), us(afterCare - afterWorkshop),
                us(now - afterCare), us(c.warehouseTime),
                us(c.muteTime), us(c.rewardMuteTime), us(c.voiceMuteTime), us(end - now - c.muteTime - c.warehouseTime));
            c.core->log(c.core->user, CABBIRD_CORE_LOG_LEVEL_V1_INFO, StringView(message));
        }
    } catch (...) { Failure(c, "Home update failed"); }
}

CabbirdStatusV1 CABBIRD_CALL ReleaseSellCallback(void* raw, const CabbirdIl2CppApiV2* api) noexcept {
    if (!api || api->struct_size < sizeof(*api) || api->api_version != 2 || !api->v1.il2cpp_gchandle_free)
        return Status(CABBIRD_STATUS_V1_UNAVAILABLE);
    static_cast<Context*>(raw)->sellCallback.Release(api->v1);
    return Ok();
}

CabbirdStatusV1 CABBIRD_CALL Cleanup(void* raw) noexcept {
    try {
        auto& c = *static_cast<Context*>(raw);
        c.running.store(false);
        // Every part is cleaned up, even after one of them failed.
        const bool holds = c.hotkeys.ReleaseHolds();
        c.collectRequested.store(false); c.farmRequested.store(false); c.inventoryRequested.store(false);
        c.cabinRequest.store(nullptr);
        c.cabinCancel.store(false);
        c.cabinVisible.store(false);
        c.cabinBusy.store(false);
        c.warehouse = {};
        c.cabin = {};
        c.cabinNext = c.seedRefreshNext = {};
        c.seedOptions.clear();
        c.openSeedGroups.clear();
        c.replantSeedsExpanded = false;
        c.sellRequest.store(nullptr); c.sellScanRequest.store(false); c.sellResumeRequest.store(false);
        c.sellCanCancel.store(false);
        c.sellValid.store(false);
        c.sellCommand = {};
        c.sellItems.clear();
        c.sellOwner = 0;
        c.sellNext = c.sellScanNext = c.sellDeadline = {};
        c.sellReward = {"pageReward"};
        c.sellTip = {"pageCommonRewardsTip"};
        c.sellNotice.clear();
        c.sellRunning.store(false); c.sellReview.store(false); c.sellBoxMatched.store(false); c.sellPhase = 0;
        const bool hooks = c.mute.Stop();
        const bool voiceHooks = c.voiceMute.Stop();
        c.muteCheck = c.voiceCheck = {};
        c.next = c.startupRetry = c.nextTimingLog = {};
        c.enteredScene = false;
        c.nextSceneCheck = {};
        c.harvestVoice.store(false);
        bool parts = true;
        const auto clean = [&](auto&& step) { try { step(); } catch (...) { parts = false; } };
        clean([&] {
            if (c.sellCallback.Live()) {
                const auto status = c.il2cpp->with_runtime_v2(c.il2cpp->user, ReleaseSellCallback, &c);
                parts = Succeeded(status) && !c.sellCallback.Live() && parts;
            }
            if (!c.sellCallback.Live()) { c.sellBatch.clear(); c.sellIndex = 0; }
        });
        clean([&] { c.native.Clear(); });
        clean([&] { c.mill.Cleanup(); });
        clean([&] { c.workshop.Cleanup(); });
        c.initialized = false;
        const auto care = c.care.Cleanup();
        return holds && hooks && voiceHooks && parts && Succeeded(care) ? Ok() : Status(CABBIRD_STATUS_V1_FAILED);
    } catch (...) { return Status(CABBIRD_STATUS_V1_FAILED); }
}

void DrawReplantSeeds(Context& c, const CabbirdUiServiceV1* ui, const Settings& settings,
                      const std::vector<SeedOption>& seeds) {
    const auto foldLabel = c.replantSeedsExpanded
        ? c.text.Text("settings.replant_seeds_collapse", "Collapse seed settings")
        : c.text.Text("settings.replant_seeds_expand", "Expand seed settings");
    if (ui->button_enabled(ui->user, StringView(foldLabel), 0, 0, 1))
        c.replantSeedsExpanded = !c.replantSeedsExpanded;
    if (!c.replantSeedsExpanded) return;
    std::int32_t fromBag = settings.replantFromBag;
    if (ui->checkbox(ui->user, StringView(c.text.Text("replant.from_bag", "Use preferred seeds from the bag")), &fromBag))
        SetToggle(c, &Settings::replantFromBag, fromBag != 0, false);
    const auto write = ui->text_wrapped ? ui->text_wrapped : ui->text;
    if (seeds.empty()) {
        write(ui->user, StringView(c.text.Text("replant.empty", "No seeds in the bag")));
        return;
    }
    write(ui->user, StringView(fromBag
        ? c.text.Text("replant.hint", "Choose seeds to use from the bag. Leave all unchecked for automatic selection.")
        : c.text.Text("replant.quantity", "Enter quantities in planting order. Empty or zero skips a seed. All empty uses automatic selection.")));
    const auto& selectedIds = fromBag ? settings.preferredSeeds : settings.replantSeeds;
    const auto groupKey = [](const SeedOption& seed) {
        return std::pair{seed.cropId, seed.cropId > 0 ? 0 : seed.itemId};
    };
    const auto isSelected = [&](const SeedOption& seed) {
        return std::find(selectedIds.begin(), selectedIds.end(), seed.itemId) != selectedIds.end();
    };
    // ListSeeds sorts by crop ID and then by quality and item ID.
    std::vector<std::pair<std::size_t, std::size_t>> groups;
    for (std::size_t i{}; i < seeds.size();) {
        const auto start = i++;
        while (i < seeds.size() && groupKey(seeds[start]) == groupKey(seeds[i])) ++i;
        groups.emplace_back(start, i);
    }
    for (const auto& [start, endIndex] : ui_items::Page(ui, c.text, groups, 8, c.seedPage_, "home-seeds")) {
        const auto first = seeds.begin() + start, last = seeds.begin() + endIndex;
        const auto key = groupKey(*first);
        bool open = c.openSeedGroups.contains(key);
        const auto id = std::to_string(key.first > 0 ? key.first : key.second);
        const std::string_view cropArgs[]{id};
        const auto cropName = !first->cropName.empty()
            ? first->cropName : c.text.Format("replant.crop_unknown", "Crop #{0}", cropArgs);
        const auto picked = std::to_string(std::count_if(first, last, isSelected));
        const auto total = std::to_string(last - first);
        const std::string_view groupArgs[]{cropName, picked, total};
        const auto heading = (open ? "- " : "+ ") +
            c.text.Format("replant.crop_group", "{0} ({1}/{2})", groupArgs) +
            "###home-replant-" + (key.first > 0 ? "crop-" : "item-") + id;
        if (ui->button_enabled(ui->user, StringView(heading), 0, 0, 1)) {
            open = !open;
            if (open) c.openSeedGroups.insert(key);
            else c.openSeedGroups.erase(key);
        }
        if (open) for (auto it = first; it != last; ++it) {
            const auto& seed = *it;
            const auto itemId = std::to_string(seed.itemId);
            const std::string_view seedArgs[]{itemId};
            const auto name = seed.name.empty()
                ? c.text.Format("replant.seed_unknown", "Seed #{0}", seedArgs) : seed.name;
            const auto quality = std::to_string(seed.quality);
            const auto count = std::to_string(seed.count);
            const std::string_view args[]{name, quality, count};
            const auto label = c.text.Format("replant.seed", "{0} · {1} ★ · x{2}", args) +
                "###home-replant-seed-" + itemId;
            if (fromBag) {
                std::int32_t selected = isSelected(seed);
                if (ui->checkbox(ui->user, StringView(label), &selected))
                    SetReplantSeed(c, seed.itemId, selected != 0);
                continue;
            }
            const auto at = std::find(selectedIds.begin(), selectedIds.end(), seed.itemId);
            const auto index = static_cast<std::size_t>(at - selectedIds.begin());
            const int countSet = index < settings.replantCounts.size() ? settings.replantCounts[index] : 0;
            if (ui->input_text) {
                char buffer[16]{};
                if (countSet) std::snprintf(buffer, sizeof(buffer), "%d", countSet);
                if (ui->set_next_item_width) ui->set_next_item_width(ui->user, 104);
                if (ui->input_text(ui->user, StringView(label), buffer, sizeof(buffer), CABBIRD_UI_TEXT_INPUT_V1_DIGITS)) {
                    std::uint64_t amount{};
                    const auto end = buffer + std::strlen(buffer);
                    if (end != buffer && std::from_chars(buffer, end, amount).ptr != end) continue;
                    SetReplantQuantity(c, seed.itemId, static_cast<int>(std::min<std::uint64_t>(amount, 999999999)));
                }
            } else if (ui->input_uint32) {
                auto amount = static_cast<std::uint32_t>(countSet);
                if (ui->input_uint32(ui->user, StringView(label), &amount, 1, 10))
                    SetReplantQuantity(c, seed.itemId, static_cast<int>(std::min(amount, 999999999u)));
            }
        }
    }
}

void DrawCabin(Context& c, const CabbirdUiServiceV1* ui, const Settings& settings, const std::vector<SeedOption>& seeds) {
    home::WarehouseDisplay display;
    bool busy;
    {
        std::scoped_lock lock(c.mutex);
        display = c.cabin;
        busy = c.cabinBusy.load() || c.cabinRequest.load();
    }
    const auto write = ui->text_wrapped ? ui->text_wrapped : ui->text;
    const auto& text = c.text;
    const auto describe = [&](int item) {
        const auto at = std::find_if(seeds.begin(), seeds.end(), [&](const auto& seed) { return seed.itemId == item; });
        if (at == seeds.end() || at->name.empty()) {
            const auto id = std::to_string(item);
            const std::string_view args[]{id};
            return text.Format("replant.seed_unknown", "Seed #{0}", args);
        }
        if (!at->quality) return at->name;
        const auto stars = std::to_string(at->quality);
        const std::string_view args[]{at->name, stars};
        return text.Format("cabin.stars", "{0} · {1} ★", args);
    };
    const auto& snapshot = display.current;
    if (display.readable) {
        const auto used = std::to_string(snapshot.cells.size()), total = std::to_string(home::kSeedWarehouseSlots);
        const std::string_view capacityArgs[]{used, total};
        write(ui->user, StringView(text.Format("cabin.occupancy", "Seed warehouse {0}/{1}", capacityArgs)));
        const auto columns = std::min(6, ui_items::Columns(ui, 190.f));
        const bool table = ui->begin_table && ui->end_table && ui->table_next_row && ui->table_next_column &&
            ui->begin_table(ui->user, StringView("home-warehouse"), columns, 0, 0, 0);
        struct EndGrid {
            const CabbirdUiServiceV1* ui;
            ~EndGrid() { if (ui) ui->end_table(ui->user); }
        } end{table ? ui : nullptr};
        for (std::size_t i = 0; i < home::kSeedWarehouseSlots; ++i) {
            if (table) {
                if (!(i % columns)) ui->table_next_row(ui->user);
                if (!ui->table_next_column(ui->user)) continue;
            }
            const auto number = std::to_string(i + 1);
            if (i < snapshot.cells.size()) {
                const auto& slot = snapshot.cells[i];
                const auto label = describe(slot.item), amount = std::to_string(slot.count);
                const std::string_view args[]{number, label, amount};
                write(ui->user, StringView(text.Format("cabin.slot", "{0}. {1} ×{2}", args)));
            } else {
                const std::string_view args[]{number};
                write(ui->user, StringView(text.Format("cabin.empty", "{0}. Empty", args)));
            }
        }
    }
    const bool configured = !settings.replantSeeds.empty() && !settings.replantFromBag &&
        settings.replantCounts.size() == settings.replantSeeds.size();
    const bool canFill = display.readable && configured && !busy;
    const bool canClear = display.readable && !snapshot.cells.empty() && !busy;
    const auto refill = [&] {
        std::vector<home::WarehouseSlot> target;
        const auto count = std::min<std::size_t>(home::kSeedWarehouseSlots, settings.replantSeeds.size());
        for (std::size_t i{}; i < count; ++i) target.push_back({settings.replantSeeds[i], settings.replantCounts[i]});
        return target;
    };
    auto& review = c.cabinDraft;
    if (review && (review->seen != snapshot || (review->target.empty() ? !canClear : !canFill || review->target != refill()))) {
        review.reset();
        c.cabinDraftChanged = true;
    }
    if (review) {
        c.cabinDraftChanged = false;
        const bool clear = review->target.empty();
        const auto sum = [](const auto& slots) {
            std::int64_t count{};
            for (const auto& slot : slots) count += slot.count;
            return std::to_string(count);
        };
        const bool append = review->AppendOnly();
        const auto oldSlots = std::to_string(snapshot.cells.size()), oldCount = sum(snapshot.cells);
        const std::string_view before[]{oldSlots, oldCount};
        write(ui->user, StringView(append
            ? text.Format("cabin.review_keep", "Keep {0} stacks, {1} seeds. Append missing stacks only", before)
            : text.Format("cabin.review_empty", "Remove {0} stacks, {1} seeds", before)));
        if (!clear) {
            const auto kinds = std::to_string(review->target.size()), amount = sum(review->target);
            const std::string_view args[]{kinds, amount};
            write(ui->user, StringView(text.Format("cabin.review_fill", "Refill up to {0} kinds, {1} seeds, subject to bag stock", args)));
            std::size_t i{};
            for (const auto& slot : review->target) {
                const auto number = std::to_string(++i), label = describe(slot.item), count = std::to_string(slot.count);
                const std::string_view row[]{number, label, count};
                write(ui->user, StringView(text.Format("cabin.slot", "{0}. {1} ×{2}", row)));
            }
        }
        const auto confirm = clear ? text.Text("cabin.confirm_clear", "Confirm emptying")
            : append ? text.Text("cabin.confirm_append", "Confirm refill without emptying")
                                   : text.Text("cabin.confirm_refill", "Confirm emptying and refilling");
        if (ui->button_enabled(ui->user, StringView(confirm), 0, 0, 1)) {
            c.cabinRequest.store(std::move(review));
            busy = true;
        }
        if (ui->same_line) ui->same_line(ui->user, 0, -1);
        if (ui->button_enabled(ui->user, StringView(text.Text("action.cancel", "Cancel") + "##warehouse"), 0, 0, 1))
            review.reset();
    } else if (!busy) {
        if (ui->button_enabled(ui->user, StringView(text.Text("action.seed-warehouse", "Review refill")), 0, 0, canFill))
            review = std::make_shared<home::WarehouseCommand>(snapshot, refill());
        if (ui->same_line) ui->same_line(ui->user, 0, -1);
        if (ui->button_enabled(ui->user, StringView(text.Text("action.seed-warehouse-clear", "Review emptying")), 0, 0, canClear))
            review = std::make_shared<home::WarehouseCommand>(snapshot);
        if (display.readable && !configured)
            write(ui->user, StringView(text.Text("cabin.configure", "Set seed quantities above to refill from your bag")));
    }
    if (busy && ui->button_enabled(ui->user, StringView(text.Text("cabin.cancel", "Stop warehouse changes")), 0, 0,
            !c.cabinCancel.load())) c.cabinCancel.store(true);
    if (configured && settings.replantSeeds.size() > home::kSeedWarehouseSlots)
        write(ui->user, StringView(text.Text("cabin.limit", "The warehouse accepts only the first 12 configured seeds")));
    using Result = home::WarehouseResult;
    if (c.cabinDraftChanged && !busy && !review)
        write(ui->user, StringView(text.Text("cabin.review_changed", "Contents or quantities changed. Review the updated plan")));
    else if (display.result == Result::Done && !busy && !review)
        write(ui->user, StringView(text.Text("cabin.done", "Warehouse update complete")));
    else if (display.result == Result::Timeout)
        write(ui->user, StringView(text.Text("cabin.timeout", "No confirmation. Check the warehouse before trying again.")));
    else if (display.result == Result::Changed)
        write(ui->user, StringView(text.Text("cabin.changed", "Warehouse changed. Review the new contents before continuing.")));
    else if (display.result == Result::Cancelled)
        write(ui->user, StringView(text.Text("cabin.cancelled", "Stopped. The last request may still take effect.")));
    else if (display.result == Result::Unavailable || !display.readable)
        write(ui->user, StringView(text.Text("cabin.unavailable", "Cannot read the seed warehouse. Check your home and warehouse.")));
    for (const auto& entry : display.added) {
        const auto name = describe(entry.item), actual = std::to_string(entry.actual);
        const auto wanted = std::to_string(entry.configured);
        const std::string_view args[]{name, actual, wanted};
        write(ui->user, StringView(entry.actual < entry.configured
            ? text.Format("cabin.capped", "Added {0} ×{1} of {2} requested. Bag stock ran out.", args)
            : text.Format("cabin.added", "Added {0} ×{1}", args)));
    }
    for (const auto& entry : display.skipped) {
        const auto name = describe(entry.item), wanted = std::to_string(entry.configured);
        const std::string_view args[]{name, wanted};
        write(ui->user, StringView(text.Format("cabin.missing", "Skipped {0} ×{1}. No usable stock in the bag.", args)));
    }
}

void DrawSales(Context& c, const CabbirdUiServiceV1* ui, Settings& settings) {
    const auto write = ui->text_wrapped ? ui->text_wrapped : ui->text;
    std::int32_t autoSell = settings.autoSell;
    if (ui->checkbox(ui->user, StringView(c.text.Text("settings.auto-sell", "Automatically sell selected goods")), &autoSell))
        SetToggle(c, &Settings::autoSell, autoSell != 0, false);
    settings.autoSell = autoSell != 0;
    if (ui->slider_float) {
        float threshold = static_cast<float>(settings.sellChange);
        if (ui->slider_float(ui->user, StringView(c.text.Text("sell.threshold", "Minimum price increase (%)")), &threshold, 0.0f, 100.0f)) {
            const auto value = std::clamp(static_cast<int>(threshold), 0, 100);
            std::scoped_lock lock(c.mutex);
            settings.sellChange = value;
            c.settings.sellChange = value;
            c.config.Queue(Json(c.settings));
        }
    }
    std::vector<home::SellEntry> sellItems;
    std::string notice;
    std::uint64_t revision;
    bool valid;
    {
        std::scoped_lock lock(c.mutex);
        sellItems = c.sellItems;
        revision = c.sellRevision;
        notice = c.sellNotice;
        valid = c.sellValid.load();
    }
    const bool review = c.sellReview.load();
    const bool pending = c.sellRunning.load() || c.sellRequest.load();
    if (ui->button_enabled(ui->user, StringView(c.text.Text("sell.scan", "Scan sellable goods")), 0, 0, !pending && !review && !c.saleDraft)) {
        c.saleDraftChanged = false;
        c.sellScanRequest.store(true);
    }
    const auto chosen = [&](const auto& item) {
        return std::find(settings.sellGoods.begin(), settings.sellGoods.end(), item.id) != settings.sellGoods.end();
    };
    const auto labelFor = [&](const auto& item) {
        const std::string sign = item.change > 0 ? "+" : "";
        const std::string change = sign + std::to_string(item.change);
        const std::string count = std::to_string(item.num);
        const std::string_view args[]{item.name, count, change};
        auto label = c.text.Format("sell.item", "{0} x{1} ({2}%)", args);
        const auto estimate = home::EstimateSell(item.price, item.change, item.num);
        if (estimate.unit > 0 || (item.price > 0 && item.change == -100)) {
            const auto unit = std::to_string(estimate.unit), total = std::to_string(estimate.total);
            const std::string_view priceArgs[]{unit, total};
            label += "  " + c.text.Format("sell.prices", "Unit price {0}  Estimated total {1}", priceArgs);
        }
        return label;
    };
    std::vector<const home::SellEntry*> eligible;
    for (const auto& item : sellItems)
        if (chosen(item) && (!settings.autoSell || item.change >= settings.sellChange)) eligible.push_back(&item);
    auto& draft = c.saleDraft;
    if (draft && (review || pending || !valid || revision != draft->revision || !draft->Matches(settings) || eligible.empty())) {
        draft.reset();
        c.saleDraftChanged = !pending && !review;
    }
    if (c.saleDraftChanged && notice.empty() && !pending && !review)
        notice = c.text.Text("sell.review_changed", "Sale details changed. Review again before selling");
    const bool haveGoods = !settings.sellGoods.empty();
    if (!notice.empty()) write(ui->user, StringView(notice));
    if (draft) {
        if (settings.autoSell)
            write(ui->user, StringView(c.text.Text("sell.auto_active", "Automatic sales stay enabled even if you cancel this manual sale")));
        bool priced = true;
        std::int64_t units{}, total{};
        for (const auto* row : eligible) {
            units += row->num;
            const auto estimate = home::EstimateSell(row->price, row->change, row->num);
            if ((estimate.unit <= 0 && !(row->price > 0 && row->change == -100)) ||
                estimate.total > std::numeric_limits<std::int64_t>::max() - total) priced = false;
            else total += estimate.total;
        }
        const auto quantity = std::to_string(units);
        const auto value = priced ? std::to_string(total) : c.text.Text("sell.unpriced", "Price unknown");
        const std::string_view args[]{quantity, value};
        write(ui->user, StringView(c.text.Format("sell.preview", "Up to {0} items, estimated proceeds {1}. Sell box capacity applies", args)));
        const auto page = ui_items::Page(ui, c.text, eligible, 8, c.saleReviewPage_, "sale-confirm");
        for (const auto* row : page) write(ui->user, StringView(labelFor(*row)));
        if (ui->button_enabled(ui->user, StringView(c.text.Text("sell.confirm", "Confirm sale")), 0, 0, 1)) {
            c.sellRequest.store(std::make_shared<SellCommand>(*draft));
            draft.reset();
        }
        if (ui->same_line) ui->same_line(ui->user, 0, -1);
        if (ui->button_enabled(ui->user, StringView(c.text.Text("action.cancel", "Cancel") + "##sale"), 0, 0, 1))
            draft.reset();
        return;
    }
    if (ui->same_line && notice.empty()) ui->same_line(ui->user, 0, -1);
    if (ui->button_enabled(ui->user, StringView(c.text.Text("sell.action", "Review sale")), 0, 0,
            valid && !eligible.empty() && !pending && !review)) {
        c.saleDraftChanged = false;
        c.saleReviewPage_ = 0;
        draft.emplace(revision, settings.sellGoods, settings.sellChange, settings.autoSell);
    }
    if (pending && c.sellCanCancel.load() &&
        ui->button_enabled(ui->user, StringView(c.text.Text("sell.cancel", "Stop before settlement")), 0, 0, 1))
        c.sellCanCancel.store(false);
    if (review && ui->button_enabled(ui->user, StringView(c.text.Text("sell.resume", "Resume after checking and emptying the sell box")), 0, 0, !pending))
        c.sellResumeRequest.store(true);
    if (haveGoods && ui->button_enabled(ui->user, StringView(c.text.Text("sell.unselect", "Clear sell selection")), 0, 0, !pending)) {
        std::scoped_lock lock(c.mutex);
        c.settings.sellGoods.clear();
        c.config.Queue(Json(c.settings));
    }
    if (valid && haveGoods && eligible.empty()) write(ui->user, StringView(c.text.Text("sell.no_goods", "No selected goods can be sold")));
    if (sellItems.empty()) {
        if (revision && notice.empty()) write(ui->user, StringView(c.text.Text("sell.empty", "No sellable goods found")));
        return;
    }
    const auto page = ui_items::WindowPage(ui, c.text, sellItems, 20, c.salePage_, "home-sale", 30);
    const bool child = !sellItems.empty() && ui->begin_child && ui->end_child;
    const bool open = !child || BeginResponsiveList(ui, "home-sale-list");
    struct EndSellList {
        const CabbirdUiServiceV1* ui;
        ~EndSellList() { if (ui) ui->end_child(ui->user); }
    } end{child ? ui : nullptr};
    if (open) for (const auto& item : page) {
        std::int32_t selected = chosen(item);
        auto label = labelFor(item);
        label += "###home-sell-" + std::to_string(item.id) + "-" + std::to_string(item.guid);
        if (ui->checkbox(ui->user, StringView(label), &selected)) {
            std::scoped_lock lock(c.mutex);
            auto& selectedGoods = c.settings.sellGoods;
            auto at = std::find(selectedGoods.begin(), selectedGoods.end(), item.id);
            if (selected && at == selectedGoods.end()) selectedGoods.push_back(item.id);
            else if (!selected && at != selectedGoods.end()) selectedGoods.erase(at);
            c.config.Queue(Json(c.settings));
        }
    }
}

void DrawFarm(Context& c, const CabbirdUiServiceV1* ui, const Settings& settings, const Reading& reading) {
    const auto write = ui->text_wrapped ? ui->text_wrapped : ui->text;
    const auto toggle = [&](const char* key, const char* fallback, bool Settings::* member) {
        std::int32_t selected = settings.*member;
        if (ui->checkbox(ui->user, StringView(c.text.Text(key, fallback)), &selected)) {
            SetToggle(c, member, selected != 0, false);
        }
    };
    toggle("settings.water", "Auto water", &Settings::water);
    toggle("settings.harvest", "Auto harvest", &Settings::harvest);
    toggle("settings.replant", "Auto replant", &Settings::replant);
    toggle("settings.ranch", "Auto collect ranch", &Settings::ranch);
    toggle("settings.collect", "Auto collect home rewards", &Settings::collect);
    std::int32_t mute = c.muteSetting.load();
    if (ui->checkbox(ui->user, StringView(c.text.Text("settings.mute", "No reward or EXP popups when claiming")), &mute))
        SetMute(c, mute != 0, false);
    if (mute && c.muteFailed.load()) {
        write(ui->user, StringView(c.text.Text("mute.failed", "Reward or EXP popups cannot be muted; check the log")));
    } else if (mute) {
        const auto blocked = std::to_string(cabbird::plugins::home::MuteWindow::Blocked());
        const std::string_view argument[]{blocked};
        write(ui->user, StringView(c.text.Format("mute.count", "Reward windows muted: {0}", argument)));
        const auto experience = std::to_string(cabbird::plugins::home::MuteWindow::ExperienceBlocked());
        const std::string_view experienceArgument[]{experience};
        write(ui->user, StringView(c.text.Format("mute.exp_count", "Home EXP popups muted: {0}", experienceArgument)));
    }
    std::int32_t voice = c.voiceSetting.load();
    if (ui->checkbox(ui->user, StringView(c.text.Text("settings.harvest-voice", "Mute automatic harvest voices")), &voice))
        SetHarvestVoice(c, voice != 0);
    if (voice && c.voiceFailed.load())
        write(ui->user, StringView(c.text.Text("voice.failed", "Automatic harvest voices cannot be muted; check the log")));
    if (ui->button_enabled(ui->user, StringView(c.text.Text("action.farm", "Water, harvest and replant")), 0, 0, reading.valid))
        c.farmRequested.store(true);
    if (ui->same_line) ui->same_line(ui->user, 0, -1);
    if (ui->button_enabled(ui->user, StringView(c.text.Text("action.collect", "Collect home rewards")), 0, 0, reading.valid))
        c.collectRequested.store(true);
    if (ui->same_line) ui->same_line(ui->user, 0, -1);
    if (ui->button_enabled(ui->user, StringView(c.text.Text("action.inventory", "Plant the most abundant inventory seed")), 0, 0, reading.valid))
        c.inventoryRequested.store(true);
}

void DrawProgress(Context& c, const CabbirdUiServiceV1* ui, const Reading& reading, bool production) {
    const auto write = ui->text_wrapped ? ui->text_wrapped : ui->text;
    if (!reading.valid) {
        write(ui->user, StringView(c.text.Text("farm.unavailable", "Enter your home to see progress and use manual actions")));
        return;
    }
    const auto now = std::chrono::duration_cast<std::chrono::seconds>(
        std::chrono::system_clock::now().time_since_epoch()).count();
    const auto countdown = [&](std::uint64_t finish) {
        const auto remaining = finish > static_cast<std::uint64_t>(now) ? finish - now : 0;
        char display[48]{};
        std::snprintf(display, sizeof(display), "%llu:%02llu:%02llu", remaining / 3600,
            (remaining / 60) % 60, remaining % 60);
        return std::string(display);
    };
    if (!production) {
        std::array<std::string, 4> counts;
        std::array<std::string_view, 4> countArguments;
        for (std::size_t i{}; i < counts.size(); ++i) {
            counts[i] = std::to_string(reading.crops[i]);
            countArguments[i] = counts[i];
        }
        write(ui->user, StringView(c.text.Format("farm.counts",
            "Growing {0} / Dry {1} / Ready {2} / Empty {3}", countArguments)));
        if (reading.nextCrop) {
            const auto time = countdown(reading.nextCrop);
            const std::string_view argument[]{time};
            write(ui->user, StringView(c.text.Format("farm.next", "Next crop: {0}", argument)));
        }
        if (reading.ranchDrops || reading.eggs) {
            const auto drops = std::to_string(reading.ranchDrops), eggs = std::to_string(reading.eggs);
            const std::string_view arguments[]{drops, eggs};
            write(ui->user, StringView(c.text.Format("ranch.counts", "Ranch drops {0} / Eggs {1}", arguments)));
        }
        return;
    }
    if (reading.production.empty()) {
        write(ui->user, StringView(c.text.Text("production.empty", "No active production found")));
        return;
    }
    for (const auto& product : ui_items::WindowPage(ui, c.text, reading.production, 16, c.productionPage_, "home-progress", 19)) {
        const auto amount = std::to_string(product.amount), total = std::to_string(product.total);
        const auto status = product.claimable || (product.finish && product.finish <= static_cast<std::uint64_t>(now))
            ? c.text.Text("production.claimable", "Ready to collect") : product.finish
            ? countdown(product.finish) : c.text.Text("production.active", "Producing");
        const std::string_view arguments[]{product.name, amount, total, status};
        write(ui->user, StringView(c.text.Format("production.row", "{0} / {1} of {2} / {3}", arguments)));
    }
}

void CABBIRD_CALL Draw(void* raw, const CabbirdUiServiceV1* ui) noexcept {
    auto& c = *static_cast<Context*>(raw);
    try {
        c.cabinVisible.store(false);
        if (!ui || ui->struct_size < cabbird::plugins::kUiPrefixBytes || !ui->checkbox || !ui->button_enabled || !ui->text) {
            c.care.WindowHidden();
            return;
        }
        const WindowFrame frame(c.windows, c.window);
        c.visible.store(static_cast<bool>(frame));
        if (!frame) {
            c.cabinDraft.reset();
            c.saleDraft.reset();
            c.cabinDraftChanged = c.saleDraftChanged = false;
            c.hotkeys.CancelCapture();
            c.care.WindowHidden();
            return;
        }
        bool careTabDrawn{}, seedTabDrawn{}, saleTabDrawn{};
        c.hotkeys.DrawTabbed(ui, c.text.Text("tab.features", "Features"), [&] {
            if (!ui->begin_tab_bar || !ui->end_tab_bar || !ui->begin_tab_item || !ui->end_tab_item) return;
            if (!ui->begin_tab_bar(ui->user, StringView("home-automation-tabs"), 0)) return;
            struct EndHomeTabs { const CabbirdUiServiceV1* ui; ~EndHomeTabs() { ui->end_tab_bar(ui->user); } } homeTabs{ui};
            const auto tab = [&](const std::string& title, auto&& draw) {
                if (!ui->begin_tab_item(ui->user, StringView(title), nullptr, 0, 1)) return;
                struct EndTab { const CabbirdUiServiceV1* ui; ~EndTab() { ui->end_tab_item(ui->user); } } end{ui};
                draw();
            };
            tab(c.text.Label("tab.home", "Farm and ranch", "home-automation.home"), [&] {
                Settings settings;
                Reading reading;
                { std::scoped_lock lock(c.mutex); settings = c.settings; reading = c.reading; }
                DrawProgress(c, ui, reading, false);
                DrawFarm(c, ui, settings, reading);
                if (reading.failed) ui->text(ui->user, StringView(c.text.Text("action.failed", "Cannot run home actions. Check the log")));
            });
            tab(c.text.Label("tab.seeds", "Seed warehouse", "home-automation.seeds"), [&] {
                seedTabDrawn = true;
                Settings settings;
                std::vector<SeedOption> seeds;
                { std::scoped_lock lock(c.mutex); settings = c.settings; seeds = c.seedOptions; }
                DrawReplantSeeds(c, ui, settings, seeds);
                if (ui->separator) ui->separator(ui->user);
                DrawCabin(c, ui, settings, seeds);
            });
            tab(c.text.Label("tab.sale", "Sell goods", "home-automation.sale"), [&] {
                saleTabDrawn = true;
                Settings settings;
                { std::scoped_lock lock(c.mutex); settings = c.settings; }
                DrawSales(c, ui, settings);
            });
            tab(c.text.Label("tab.progress", "Production progress", "home-automation.progress"), [&] {
                Reading reading;
                { std::scoped_lock lock(c.mutex); reading = c.reading; }
                DrawProgress(c, ui, reading, true);
            });
            tab(c.text.Label("care.tab", "Kibo Care", "home-automation.care"), [&] {
                careTabDrawn = true;
                c.care.DrawTab(ui);
            });
            c.cabinVisible.store(!careTabDrawn);
        }, c.text.Text("mill.title", "Stone mill"), [&] { c.mill.Draw(ui); },
           c.text.Text("workshop.title", "Workshop"), [&] { c.workshop.Draw(ui); });
        if (!seedTabDrawn) { c.cabinDraft.reset(); c.cabinDraftChanged = false; }
        if (!saleTabDrawn) { c.saleDraft.reset(); c.saleDraftChanged = false; }
        if (!careTabDrawn) c.care.WindowHidden();
    } catch (...) {}
}

CabbirdStatusV1 CABBIRD_CALL Load(const CabbirdHostApiV1* host, void** output) noexcept {
    if (!host || !output) return Status(CABBIRD_STATUS_V1_INVALID_ARGUMENT);
    *output = nullptr;
    try {
        auto c = std::make_unique<Context>(host);
        c->core = Query<CabbirdCoreServiceV1>(host, CABBIRD_CORE_SERVICE_V1_ID);
        const auto invocation = Host(host).Query<CabbirdIl2CppServiceV2>(CABBIRD_IL2CPP_SERVICE_V2_ID, 2);
        c->il2cpp = invocation && invocation.get()->struct_size >= sizeof(CabbirdIl2CppServiceV2) ? invocation.get() : nullptr;
        c->windows = Query<CabbirdWindowServiceV1>(host, CABBIRD_WINDOW_SERVICE_V1_ID);
        c->lifecycle = Query<CabbirdGameLifecycleServiceV1>(host, CABBIRD_GAME_LIFECYCLE_SERVICE_V1_ID);
        if (!c->core || !c->core->log || !c->core->plugin_directory || !c->il2cpp || !c->il2cpp->with_runtime_v2 ||
            !c->windows || !c->windows->register_window || !c->windows->release_window ||
            !c->windows->begin || !c->windows->end || !c->lifecycle ||
            !c->lifecycle->register_stop_cleanup || !c->lifecycle->unregister_stop_cleanup)
            return Status(CABBIRD_STATUS_V1_UNAVAILABLE);
        const auto boolean = Json{{"type", "boolean"}};
        auto configured = c->config.Bind(host, "home-automation-settings", HomeSettingsSchema());
        if (!Succeeded(configured)) return configured;
        try {
            if (const auto saved = c->config.Read()) {
                bool migrated{};
                c->settings = ReadSettings(*saved, migrated);
                if (migrated) c->core->log(c->core->user, CABBIRD_CORE_LOG_LEVEL_V1_WARNING,
                    StringView("HomeAutomation: preserved legacy seed choices in bag mode. Switch to quantities to set quotas."));
            }
        }
        catch (...) { c->core->log(c->core->user, CABBIRD_CORE_LOG_LEVEL_V1_WARNING,
            StringView("HomeAutomation: invalid saved settings; using defaults")); }
        c->effective = c->settings;
        configured = c->muteConfig.Bind(host, "home-automation-reward-windows", ObjectSchema({{"mute", boolean}}));
        if (!Succeeded(configured)) return configured;
        try { if (const auto saved = c->muteConfig.Read()) c->muteSetting.store(saved->at("mute").get<bool>()); } catch (...) {}
        configured = c->voiceConfig.Bind(host, "home-automation-harvest-voice", ObjectSchema({{"mute", boolean}}));
        if (!Succeeded(configured)) return configured;
        try { if (const auto saved = c->voiceConfig.Read()) c->voiceSetting.store(saved->at("mute").get<bool>()); } catch (...) {}
        const auto hooks = Query<CabbirdUnityMethodHookServiceV1>(host, CABBIRD_UNITY_METHOD_HOOK_SERVICE_V1_ID);
        c->mute.Bind(hooks);
        c->voiceMute.Bind(hooks);
        std::size_t size{};
        configured = c->core->plugin_directory(c->core->user, nullptr, &size);
        if (!Succeeded(configured) && configured.code != CABBIRD_STATUS_V1_BUFFER_TOO_SMALL) return configured;
        std::string directory(size, '\0');
        configured = c->core->plugin_directory(c->core->user, directory.data(), &size);
        if (!Succeeded(configured)) return configured;
        while (!directory.empty() && directory.back() == '\0') directory.pop_back();
        const auto plugin_directory = std::filesystem::path(
            std::u8string_view(reinterpret_cast<const char8_t*>(directory.data()), directory.size()));
        home_names::Shared().Load(plugin_directory / "assets" / "names.json");
        home_names::Shared().SetLocale(c->text.Locale());
        c->icons.Bind(host);
        configured = c->mill.Bind(host, c->text, c->core, c->icons);
        if (!Succeeded(configured)) return configured;
        configured = c->workshop.Bind(host, c->text, c->core, c->icons);
        if (!Succeeded(configured)) return configured;
        c->workshop.LoadAssets(plugin_directory);
        configured = BindHotkeys(*c, host);
        if (!Succeeded(configured)) return configured;
        configured = c->care.Bind(host, c->text, c->core);
        if (!Succeeded(configured)) return configured;
        configured = c->lifecycle->register_stop_cleanup(c->lifecycle->user, Cleanup, c.get(), &c->cleanup);
        if (!Succeeded(configured)) {
            static_cast<void>(c->care.Stop());
            return configured;
        }
        *output = c.release();
        return Ok();
    } catch (...) { return Status(CABBIRD_STATUS_V1_FAILED); }
}
CabbirdStatusV1 CABBIRD_CALL Start(void* raw) noexcept {
    try {
        auto& c = *static_cast<Context*>(raw);
        const auto title = c.text.Text("window.title", "Home Automation");
        CabbirdWindowSpecV1 spec{sizeof(spec)};
        spec.id = StringView("home-automation");
        spec.title = StringView(title);
        spec.initial_width = 780; spec.initial_height = 700;
        spec.minimum_width = 640; spec.minimum_height = 480;
        spec.maximum_width = 8192; spec.maximum_height = 8192; spec.default_open = 1;
        if (!c.cleanup.id) {
            const auto cleanup = c.lifecycle->register_stop_cleanup(c.lifecycle->user, Cleanup, &c, &c.cleanup);
            if (!Succeeded(cleanup)) return cleanup;
        }
        const auto status = c.windows->register_window(c.windows->user, &spec, &c.window);
        if (Succeeded(status)) c.running.store(true);
        return status;
    } catch (...) { return Status(CABBIRD_STATUS_V1_FAILED); }
}
CabbirdStatusV1 CABBIRD_CALL Stop(void* raw, std::uint32_t) noexcept {
    try {
        auto& c = *static_cast<Context*>(raw);
        c.running.store(false);
        const bool hotkeysSaved = c.hotkeys.Stop();
        const bool saved = c.config.Stop();
        const bool muteSaved = c.muteConfig.Stop();
        const bool voiceSaved = c.voiceConfig.Stop();
        const bool millSaved = c.mill.Stop();
        const bool workshopSaved = c.workshop.Stop();
        c.icons.Release();
        const bool careStopped = c.care.Stop();
        if (c.initialized || c.sellCallback.Live() || c.mute.Live() || c.voiceMute.Live() ||
            !hotkeysSaved || !saved || !muteSaved || !voiceSaved || !millSaved || !workshopSaved || !careStopped)
            return Status(CABBIRD_STATUS_V1_FAILED);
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

CABBIRD_SDK_EXPORT CabbirdStatusV1 CABBIRD_CALL CabbirdPluginEntryV1(CabbirdPluginDescriptorV1* descriptor) {
    if (!descriptor || descriptor->struct_size < sizeof(*descriptor) ||
        descriptor->api_major != CABBIRD_PLUGIN_API_V1_MAJOR) return Status(CABBIRD_STATUS_V1_INVALID_ARGUMENT);
    *descriptor = {sizeof(*descriptor), CABBIRD_PLUGIN_API_V1_MAJOR, CABBIRD_PLUGIN_API_V1_MINOR,
        StringView("cabbird.home-automation"), StringView("Home Automation"),
        StringView("Cabbird / Sakuya / Compeador / doughnutbean / laoyb / Stars426 / subsharp / YuFermion / CarolBicsi"), StringView("1.6.30"), Load, Start, Stop, Unload, Update, Draw};
    cabbird::plugins::usage::Attach(*descriptor);
    return Ok();
}
