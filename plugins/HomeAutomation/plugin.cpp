// Home actions ported from CabbirdAP/Kibo and the CarolBcsi maintenance branch
// The host owns scheduling, configuration, windows and the game-thread runtime
#include "cabbird/plugin_support/automation.hpp"
#include "cabbird/plugin_support/feature_hotkeys.hpp"
#include "cabbird/plugin_support/home_names.hpp"
#include "home_native.hpp"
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
#include <limits>
#include <mutex>
#include <set>

namespace cabbird::plugins::home {
NLOHMANN_DEFINE_TYPE_NON_INTRUSIVE_WITH_DEFAULT(Settings, water, harvest, replant, ranch, collect, autoSell, sellChange, sellGoods, replantSeeds, replantCounts)
}

namespace {
using namespace cabbird::plugins;
using namespace cabbird::plugins::automation;
using cabbird::sdk::Host;
using cabbird::sdk::Localizer;
using cabbird::sdk::Ok;

constexpr std::int64_t kWarehouseRequestGapMs = 150;
constexpr std::int64_t kWarehouseStepTimeoutMs = 3000;
constexpr std::int64_t kWarehouseClearDeadlineMs = 30000;
constexpr std::int64_t kWarehouseRefillDeadlineMs = 120000;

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
    std::atomic_bool sellRequest{}, sellScanRequest{}, sellResumeRequest{}, sellRunning{};
    std::atomic_bool sellReview{};
    std::atomic_bool sellBoxMatched{};
    std::mutex mutex;
    Settings settings, effective;
    std::atomic_bool applyWarehouseRequested{}, clearWarehouseRequested{}, applyBusy{}, clearBusy{};
    std::vector<cabbird::plugins::home::WarehouseSlot> warehouseSlots;
    std::vector<cabbird::plugins::home::CabinLogEntry> cabinLogAdded, cabinLogSkipped;
    int warehouseStage{};
    std::vector<int> warehouseItems, warehouseCounts;
    std::size_t warehouseIndex{};
    std::vector<int> applyTarget, applyCounts;
    std::size_t applyIndex{};
    bool applyWaiting{};
    std::int64_t applyNext{}, applyDeadline{}, applyStepDeadline{};
    int applyPendingCount{}, applyPendingItem{}, applyPendingConfigured{}, applyPendingActual{};
    bool clearWaiting{};
    std::int64_t clearNext{}, clearDeadline{}, clearStepDeadline{};
    int clearPendingCount{}, clearTotal{};
    Reading reading;
    std::vector<SeedOption> seedOptions;
    bool replantSeedsExpanded{};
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
    std::chrono::steady_clock::duration muteTime{}, rewardMuteTime{}, voiceMuteTime{};
    bool initialized{};
    std::string lastError, muteError, voiceError, muteDiag;
    std::chrono::steady_clock::time_point muteCheck{};  // when the hooks are looked at again
    std::chrono::steady_clock::time_point voiceCheck{};
};

void SetReplantSeed(Context& c, int id, bool selected) {
    std::scoped_lock lock(c.mutex);
    auto& values = c.settings.replantSeeds;
    const auto at = std::find(values.begin(), values.end(), id);
    if (selected && at == values.end()) values.push_back(id);
    else if (!selected && at != values.end()) values.erase(at);
    c.effective.replantSeeds = values;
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
            if (c.mute.Live()) static_cast<void>(c.mute.Stop());
            c.muteCheck = {};
            return;
        }
        // Not every tick: a method missing on this client is looked up again after a while only.
        const auto now = std::chrono::steady_clock::now();
        if (now < c.muteCheck) return;
        c.muteCheck = now + std::chrono::seconds(5);
        try {
            c.mute.Install(runtime);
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
            if (c.voiceMute.Live()) static_cast<void>(c.voiceMute.Stop());
            c.voiceCheck = {};
            return;
        }
        const auto now = std::chrono::steady_clock::now();
        if (now < c.voiceCheck) return;
        c.voiceCheck = now + std::chrono::seconds(5);
        try {
            c.voiceMute.Install(runtime);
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

int SellItemId(cabbird::plugins::native::Runtime& r, cabbird::plugins::native::Object* item) {
    auto* boxed = r.New("Azur.Gameplay.Table.TDHomeExchangeItem", false);
    auto* field = r.Field("Lens.Gameplay.UI.Home.HomeExchangeBagItemData", "config",
        "Azur.Gameplay.Table.TDHomeExchangeItem");
    r.Api().v1.il2cpp_field_get_value(item, field, r.Api().v1.il2cpp_object_unbox(boxed));
    return r.Value<int>(r.Invoke(r.Method("Azur.Gameplay.Table.TDHomeExchangeItem", "get_itemId", "System.Int32"), boxed));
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
        entry.itemId = SellItemId(r, item);
        if (const auto* name = home_names::Shared().Find(home_names::Item, entry.itemId)) entry.name = *name;
        if (entry.name.empty()) {
            const auto id = std::to_string(entry.itemId);
            const std::string_view args[]{id};
            entry.name = text.Format("sell.item_fallback", "Item #{0}", args);
        }
        if (entry.num > 0) result.push_back(std::move(entry));
    }
    std::sort(result.begin(), result.end(), [](const auto& a, const auto& b) {
        return a.change != b.change ? a.change > b.change : a.id < b.id;
    });
    return result;
}

void PollSell(cabbird::plugins::native::Runtime& r, Context& c) {
    try {
        std::string notice;
        auto entries = ReadSellEntries(r, c.text, notice);
        std::scoped_lock lock(c.mutex);
        c.sellItems = std::move(entries);
        c.sellNotice = std::move(notice);
        c.sellValid.store(c.sellNotice.empty() && !c.sellItems.empty());
    } catch (const std::exception& e) {
        std::scoped_lock lock(c.mutex);
        c.sellValid.store(false);
        const std::string_view args[]{e.what()};
        c.sellNotice = c.text.Format("sell.read_error", "Cannot scan sellable goods ({0})", args);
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
    c.sellRequest.store(false);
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

void ProcessSell(cabbird::plugins::native::Runtime& r, Context& c, const Settings& settings) {
    using namespace cabbird::plugins::home;
    const auto now = std::chrono::steady_clock::now();
    if (c.sellReview.load()) {
        c.sellRequest.store(false);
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
            const std::string_view args[]{e.what()};
            PauseSell(c, c.text.Format("sell.review_error", "Check the sell box before resuming ({0})", args));
        }
        return;
    }
    if (c.sellPhase == 0) {
        if (!c.sellRequest.exchange(false) || !c.sellValid.load()) return;
        try {
            auto* store = Static(r, "Lens.Gameplay.UI.Home.HomeStore", "GetStore",
                "Lens.Gameplay.UI.Home.HomeStore");
            auto* exchange = Call(r, store, "get_ExchangeModule",
                "Lens.Gameplay.UI.Home.HomeStoreModule_Exchange");
            if (!ReadSellBox(r, exchange).empty()) {
                PauseSell(c, c.text.Text("sell.clear_first", "Check and settle or remove the sell box contents before resuming"));
                return;
            }
            auto* all = Call(r, exchange, "GetAllExchangeItem",
                "System.Collections.Generic.List<Lens.Gameplay.UI.Home.HomeExchangeBagItemData>");
            if (!all) throw std::runtime_error("Sellable goods are unavailable");
            c.sellBatch.clear();
            c.sellIndex = 0;
            for (auto* item : r.Items(all, 500)) {
                int id = r.Read<int>(item, "id", "System.Int32");
                int guid = r.Read<int>(item, "guid", "System.Int32");
                const int change = r.Read<int>(item, "finalPriceChangePercent", "System.Int32");
                const int have = r.Read<int>(item, "num", "System.Int32");
                const bool selected = std::find(settings.sellGoods.begin(), settings.sellGoods.end(), id) != settings.sellGoods.end() &&
                    (!settings.autoSell || change >= settings.sellChange);
                if (!selected || have <= 0) continue;
                const int maximum = r.Value<int>(r.Invoke(r.Method("Lens.Gameplay.UI.Home.HomeStoreModule_Exchange",
                    "GetMaxAddableNum", "System.Int32",
                    {"Lens.Gameplay.UI.Home.HomeExchangeBagItemData"}), exchange,
                    {r.Api().v1.il2cpp_object_unbox(item)}));
                int amount = std::min(have, maximum);
                if (amount <= 0) continue;
                c.sellBatch.push_back({id, guid, amount});
            }
            if (!c.sellBatch.empty()) {
                c.sellBoxMatched.store(false);
                { std::scoped_lock lock(c.mutex); c.sellNotice.clear(); }
                SendSellAdd(r, c, exchange, c.sellBatch.front(), now);
                return;
            }
            std::scoped_lock lock(c.mutex);
            c.sellNotice = c.text.Text("sell.no_goods", "No selected goods can be added to the sell box");
            c.sellValid.store(false);
            c.sellNext = now + std::chrono::seconds(3);
        } catch (const std::exception& e) {
            const std::string_view args[]{e.what()};
            PauseSell(c, c.text.Format("sell.review_error", "Check the sell box before resuming ({0})", args));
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
            if (c.sellIndex < c.sellBatch.size()) {
                SendSellAdd(r, c, exchange, c.sellBatch[c.sellIndex], now);
                return;
            }
            SendSellSettlement(r, c, exchange, now);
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
        c.sellBatch.clear();
        c.sellIndex = 0;
        c.sellRequest.store(false);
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
        const std::string_view args[]{e.what()};
        PauseSell(c, c.text.Format("sell.review_error", "Check the sell box before resuming ({0})", args));
    }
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
        if (c.visible.load() && wallNow >= c.seedRefreshNext) {
            c.seedRefreshNext = wallNow + std::chrono::seconds(3);
            try {
                auto options = cabbird::plugins::home::ListSeeds(runtime, settings.replantSeeds);
                std::scoped_lock lock(c.mutex);
                c.seedOptions = std::move(options);
            } catch (const std::exception& e) {
                if (c.lastError != e.what()) {
                    c.lastError = e.what();
                    const auto message = std::string("HomeAutomation seed list: ") + e.what();
                    c.core->log(c.core->user, CABBIRD_CORE_LOG_LEVEL_V1_WARNING, StringView(message));
                }
            }
        }
        const bool collect = c.collectRequested.exchange(false);
        const bool farm = c.farmRequested.exchange(false);
        const bool inventory = c.inventoryRequested.exchange(false);
        if (!c.sellReview.load() && !c.sellRunning.load() &&
            (c.sellScanRequest.exchange(false) || (settings.autoSell && wallNow >= c.sellScanNext))) {
            PollSell(runtime, c);
            c.sellScanNext = wallNow + std::chrono::seconds(30);
        }
        if (settings.autoSell && c.sellValid.load() && !c.sellRunning.load() && c.sellPhase == 0 &&
            wallNow >= c.sellNext)
            c.sellRequest.store(true);
        ProcessSell(runtime, c, settings);
        DismissSellReward(runtime, c.sellReward, home::PageRewardOpenWindow::suppressed.load(), c.muteRewards.load(), wallNow);
        DismissSellReward(runtime, c.sellTip, home::CommonRewardsTipWindow::suppressed.load(), c.muteRewards.load(), wallNow);
        const auto beforeMute = std::chrono::steady_clock::now();
        const auto now = std::chrono::duration_cast<std::chrono::milliseconds>(beforeMute.time_since_epoch()).count();
        try {
            using cabbird::plugins::home::CabinLogEntry;
            using cabbird::plugins::home::SeedWarehouse;
            using cabbird::plugins::home::WarehouseSlot;
            const auto sameOrder = [](const std::vector<WarehouseSlot>& cells, const std::vector<int>& list) {
                if (cells.size() != list.size()) return false;
                for (std::size_t i = 0; i < cells.size(); ++i)
                    if (cells[i].item != list[i]) return false;
                return true;
            };
            const auto logLine = [&](CabbirdCoreLogLevelV1 level, const std::string& message) {
                if (c.core && c.core->log) c.core->log(c.core->user, level, StringView(message));
            };
            const auto abortApply = [&](const std::string& reason) {
                logLine(CABBIRD_CORE_LOG_LEVEL_V1_WARNING, reason);
                c.warehouseStage = 0;
                c.applyWaiting = false;
                c.applyTarget.clear();
                c.applyCounts.clear();
                c.applyBusy.store(false);
            };
            const auto snapshot = SeedWarehouse(runtime);
            const bool readable = snapshot.has_value();
            const std::vector<WarehouseSlot> emptyCells;
            const auto& cells = readable ? *snapshot : emptyCells;

            if (c.clearWarehouseRequested.exchange(false) && !c.clearBusy.load() && c.warehouseStage == 0) {
                c.clearBusy.store(true);
                c.clearWaiting = false;
                c.clearNext = now;
                c.clearStepDeadline = 0;
                c.clearDeadline = now + kWarehouseClearDeadlineMs;
                c.clearTotal = 0;
            }
            if (c.clearBusy.load()) {
                if (now >= c.clearDeadline) {
                    logLine(CABBIRD_CORE_LOG_LEVEL_V1_WARNING, "HomeAutomation: seed warehouse clear timed out; stopped");
                    c.clearBusy.store(false);
                    c.clearWaiting = false;
                } else if (readable) {
                    if (cells.empty()) {
                        logLine(CABBIRD_CORE_LOG_LEVEL_V1_INFO,
                            "HomeAutomation: seed warehouse clear done: removed " + std::to_string(c.clearTotal) + " cells");
                        c.clearBusy.store(false);
                        c.clearWaiting = false;
                    } else if (now >= c.clearNext) {
                        if (c.clearWaiting) {
                            if (cells.size() < static_cast<std::size_t>(c.clearPendingCount)) {
                                c.clearWaiting = false;
                                c.clearNext = now + kWarehouseRequestGapMs;
                            } else if (now >= c.clearStepDeadline) {
                                logLine(CABBIRD_CORE_LOG_LEVEL_V1_WARNING,
                                    "HomeAutomation: seed warehouse removal confirmation timed out; clear stopped");
                                c.clearBusy.store(false);
                                c.clearWaiting = false;
                            }
                        } else {
                            const int removed = cabbird::plugins::home::RemoveSeedWarehouseFirst(runtime);
                            if (removed > 0) {
                                c.clearWaiting = true;
                                c.clearPendingCount = static_cast<int>(cells.size());
                                c.clearStepDeadline = now + kWarehouseStepTimeoutMs;
                                c.clearNext = now + kWarehouseRequestGapMs;
                                ++c.clearTotal;
                            } else {
                                logLine(CABBIRD_CORE_LOG_LEVEL_V1_WARNING,
                                    "HomeAutomation: seed warehouse removal was not accepted; clear stopped");
                                c.clearBusy.store(false);
                            }
                        }
                    }
                }
            }

            if (c.applyWarehouseRequested.exchange(false) && c.warehouseStage == 0 && !c.clearBusy.load()) {
                std::vector<int> chosen, counts;
                for (std::size_t i = 0; i < settings.replantSeeds.size(); ++i) {
                    if (i >= settings.replantCounts.size() || settings.replantSeeds[i] <= 0 || settings.replantCounts[i] <= 0) continue;
                    chosen.push_back(settings.replantSeeds[i]);
                    counts.push_back(settings.replantCounts[i]);
                }
                if (chosen.size() > static_cast<std::size_t>(cabbird::plugins::home::kSeedWarehouseSlots)) {
                    chosen.resize(static_cast<std::size_t>(cabbird::plugins::home::kSeedWarehouseSlots));
                    counts.resize(static_cast<std::size_t>(cabbird::plugins::home::kSeedWarehouseSlots));
                }
                if (chosen.empty()) {
                    logLine(CABBIRD_CORE_LOG_LEVEL_V1_WARNING,
                        "HomeAutomation: seed warehouse start: no seed or quantity configured, nothing to refill");
                } else if (!readable) {
                    logLine(CABBIRD_CORE_LOG_LEVEL_V1_WARNING,
                        "HomeAutomation: seed warehouse start: warehouse could not be read; start skipped");
                } else {
                    bool matches = sameOrder(cells, chosen) && counts.size() == cells.size();
                    if (matches) for (std::size_t i = 0; i < counts.size(); ++i)
                        if (counts[i] != cells[i].count) { matches = false; break; }
                    if (matches) {
                        logLine(CABBIRD_CORE_LOG_LEVEL_V1_INFO,
                            "HomeAutomation: seed warehouse start: already filled as configured");
                    } else {
                        c.applyTarget = std::move(chosen);
                        c.applyCounts = std::move(counts);
                        c.applyIndex = 0;
                        c.applyWaiting = false;
                        c.applyNext = now;
                        c.applyDeadline = now + kWarehouseRefillDeadlineMs;
                        { std::scoped_lock lock(c.mutex); c.cabinLogAdded.clear(); c.cabinLogSkipped.clear(); }
                        c.applyBusy.store(true);
                        c.warehouseStage = cells.empty() ? 2 : 1;
                    }
                }
            }
            if (c.warehouseStage == 1) {
                if (now >= c.applyDeadline) {
                    abortApply("HomeAutomation: seed warehouse did not clear in time; refill stopped");
                } else if (readable) {
                    if (cells.empty()) {
                        c.warehouseStage = 2;
                        c.applyWaiting = false;
                        c.applyNext = now;
                    } else if (now >= c.applyNext) {
                        if (c.applyWaiting) {
                            if (cells.size() < static_cast<std::size_t>(c.applyPendingCount)) {
                                c.applyWaiting = false;
                                c.applyNext = now + kWarehouseRequestGapMs;
                            } else if (now >= c.applyStepDeadline) {
                                abortApply("HomeAutomation: seed warehouse removal confirmation timed out; refill stopped");
                            }
                        } else {
                            const int removed = cabbird::plugins::home::RemoveSeedWarehouseFirst(runtime);
                            if (removed > 0) {
                                c.applyWaiting = true;
                                c.applyPendingCount = static_cast<int>(cells.size());
                                c.applyStepDeadline = now + kWarehouseStepTimeoutMs;
                                c.applyNext = now + kWarehouseRequestGapMs;
                            } else {
                                abortApply("HomeAutomation: seed warehouse removal was not accepted; refill stopped");
                            }
                        }
                    }
                }
            }
            if (c.warehouseStage == 2) {
                if (now >= c.applyDeadline) {
                    abortApply("HomeAutomation: seed warehouse refill timed out; stopped");
                } else if (readable && now >= c.applyNext) {
                    bool handled = false;
                    if (c.applyWaiting) {
                        if (cells.size() >= static_cast<std::size_t>(c.applyPendingCount)) {
                            { std::scoped_lock lock(c.mutex); c.cabinLogAdded.push_back(
                                {cabbird::plugins::home::DescribeSeed(runtime, c.applyPendingItem, c.applyPendingActual, true),
                                 c.applyPendingActual, c.applyPendingConfigured}); }
                            c.applyWaiting = false;
                            c.applyNext = now + kWarehouseRequestGapMs;
                            handled = true;
                        } else if (now >= c.applyStepDeadline) {
                            { std::scoped_lock lock(c.mutex); c.cabinLogSkipped.push_back(
                                {cabbird::plugins::home::DescribeSeed(runtime, c.applyPendingItem, 0, true),
                                 0, c.applyPendingConfigured}); }
                            c.applyWaiting = false;
                            c.applyNext = now + kWarehouseRequestGapMs;
                            handled = true;
                        }
                    }
                    if (!handled && !c.applyWaiting && c.applyIndex < c.applyTarget.size()) {
                        const int item = c.applyTarget[c.applyIndex];
                        const int configured = c.applyCounts[c.applyIndex];
                        const int actual = cabbird::plugins::home::AddSeedWarehouseOne(runtime, item, configured);
                        ++c.applyIndex;
                        if (actual > 0) {
                            c.applyPendingItem = item;
                            c.applyPendingConfigured = configured;
                            c.applyPendingActual = actual;
                            c.applyPendingCount = static_cast<int>(cells.size()) + 1;
                            c.applyWaiting = true;
                            c.applyStepDeadline = now + kWarehouseStepTimeoutMs;
                            c.applyNext = now + kWarehouseRequestGapMs;
                        } else {
                            { std::scoped_lock lock(c.mutex); c.cabinLogSkipped.push_back(
                                {cabbird::plugins::home::DescribeSeed(runtime, item, 0, true), 0, configured}); }
                            c.applyNext = now + kWarehouseRequestGapMs;
                        }
                    }
                    if (c.applyIndex >= c.applyTarget.size() && !c.applyWaiting) {
                        int addedCount = 0, skippedCount = 0;
                        { std::scoped_lock lock(c.mutex); addedCount = static_cast<int>(c.cabinLogAdded.size()); skippedCount = static_cast<int>(c.cabinLogSkipped.size()); }
                        logLine(CABBIRD_CORE_LOG_LEVEL_V1_INFO,
                            "HomeAutomation: seed warehouse refill done: added " + std::to_string(addedCount) +
                            ", skipped " + std::to_string(skippedCount));
                        c.warehouseStage = 0;
                        c.applyTarget.clear();
                        c.applyCounts.clear();
                        c.applyBusy.store(false);
                    }
                }
            }
            if (readable) { std::scoped_lock lock(c.mutex); c.warehouseSlots = *snapshot; }
        } catch (const std::exception& e) {
            if (c.core && c.core->log) c.core->log(c.core->user, CABBIRD_CORE_LOG_LEVEL_V1_WARNING,
                StringView(std::string("HomeAutomation seed warehouse: ") + e.what()));
            c.warehouseStage = 0;
            c.applyBusy.store(false);
            c.clearBusy.store(false);
        }
        const bool muteRewards = c.muteRewards.load();
        const bool muteHarvestVoice = c.harvestVoice.load();
        PrepareMute(c, runtime, muteRewards);
        const auto afterRewards = std::chrono::steady_clock::now();
        PrepareHarvestVoice(c, runtime, muteHarvestVoice);
        const auto afterVoice = std::chrono::steady_clock::now();
        c.rewardMuteTime = afterRewards - beforeMute;
        c.voiceMuteTime = afterVoice - afterRewards;
        c.muteTime = afterVoice - beforeMute;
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

void CABBIRD_CALL Update(void* raw, double) noexcept {
    auto& c = *static_cast<Context*>(raw);
    try {
        if (!c.running.load()) return;
        const auto started = std::chrono::steady_clock::now();
        c.mill.Update(c.il2cpp);
        const auto afterMill = std::chrono::steady_clock::now();
        c.workshop.Update(c.il2cpp);
        const auto afterWorkshop = std::chrono::steady_clock::now();
        c.care.Update(c.il2cpp);
        const auto afterCare = std::chrono::steady_clock::now();
        CabbirdWindowStateV1 state{sizeof(state)};
        if (c.windows->state && Succeeded(c.windows->state(c.windows->user, c.window, &state)) && !state.open) {
            c.visible.store(false);
            c.hotkeys.CancelCapture();
            c.care.WindowHidden();
        }
        { std::scoped_lock lock(c.mutex); c.effective = c.settings; }
        c.muteRewards.store(c.muteSetting.load());
        c.harvestVoice.store(c.voiceSetting.load());
        if (!c.voiceSetting.load()) c.voiceMute.Disable();
        c.hotkeys.Update();
        bool active;
        { std::scoped_lock lock(c.mutex); active = c.effective.Active(); }
        const auto now = std::chrono::steady_clock::now();
        const bool requested = c.collectRequested.load() || c.farmRequested.load() || c.inventoryRequested.load() ||
                               c.applyWarehouseRequested.load() || c.clearWarehouseRequested.load() ||
                               c.applyBusy.load() || c.clearBusy.load() ||
                               c.sellReward.Pending(now) || c.sellTip.Pending(now) ||
                               c.sellRequest.load() || c.sellScanRequest.load() || c.sellResumeRequest.load() || c.sellRunning.load() ||
                               (c.mute.Live() && !c.muteRewards.load()) ||
                               (c.voiceMute.Live() && !c.harvestVoice.load());
        c.muteTime = {};
        c.rewardMuteTime = c.voiceMuteTime = {};
        if ((active || c.visible.load() || requested) && now >= c.next && (requested || now >= c.startupRetry)) {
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
                "HomeAutomation: update_us=%lld mill_us=%lld workshop_us=%lld care_us=%lld controls_us=%lld mute_us=%lld reward_mute_us=%lld voice_mute_us=%lld home_us=%lld",
                us(end - started), us(afterMill - started), us(afterWorkshop - afterMill), us(afterCare - afterWorkshop),
                us(now - afterCare),
                us(c.muteTime), us(c.rewardMuteTime), us(c.voiceMuteTime), us(end - now - c.muteTime));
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
        c.sellRequest.store(false); c.sellScanRequest.store(false); c.sellResumeRequest.store(false);
        c.sellRunning.store(false); c.sellReview.store(false); c.sellBoxMatched.store(false); c.sellPhase = 0;
        const bool hooks = c.mute.Stop();
        const bool voiceHooks = c.voiceMute.Stop();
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
    if (seeds.empty()) {
        ui->text(ui->user, StringView(c.text.Text("replant.empty", "No seeds in the bag")));
        return;
    }
    ui->text(ui->user, StringView(c.text.Text("replant.group", "Replant seed choices")));
    ui->text(ui->user, StringView(c.text.Text("replant.hint",
        "Select seeds to restrict automatic replanting. Leave all unchecked to use the original choice.")));
    const auto foldLabel = c.replantSeedsExpanded
        ? c.text.Text("settings.replant_seeds_collapse", "Collapse seed settings")
        : c.text.Text("settings.replant_seeds_expand", "Expand seed settings");
    if (ui->button_enabled(ui->user, StringView(foldLabel), 0, 0, 1))
        c.replantSeedsExpanded = !c.replantSeedsExpanded;
    if (!c.replantSeedsExpanded) return;
    const auto groupKey = [](const SeedOption& seed) {
        return std::pair{seed.cropId, seed.cropId > 0 ? 0 : seed.itemId};
    };
    const auto isSelected = [&](const SeedOption& seed) {
        return std::find(settings.replantSeeds.begin(), settings.replantSeeds.end(), seed.itemId)
            != settings.replantSeeds.end();
    };
    // ListSeeds sorts by crop ID and then by quality and item ID.
    for (auto first = seeds.begin(); first != seeds.end();) {
        const auto key = groupKey(*first);
        const auto last = std::find_if(std::next(first), seeds.end(),
            [&](const SeedOption& seed) { return groupKey(seed) != key; });
        bool open = c.openSeedGroups.contains(key);
        const auto id = std::to_string(key.first > 0 ? key.first : key.second);
        const std::string_view cropArgs[]{id};
        const auto cropName = !first->cropName.empty()
            ? first->cropName : c.text.Format("replant.crop_unknown", "Crop #{0}", cropArgs);
        const auto picked = std::to_string(std::count_if(first, last, isSelected));
        const std::string_view groupArgs[]{cropName, picked};
        const auto heading = (open ? "- " : "+ ") +
            c.text.Format("replant.crop_group", "{0} ({1} selected)", groupArgs) +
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
            std::int32_t selected = isSelected(seed);
            if (ui->checkbox(ui->user, StringView(label), &selected))
                SetReplantSeed(c, seed.itemId, selected != 0);
        }
        first = last;
    }
}

void CABBIRD_CALL Draw(void* raw, const CabbirdUiServiceV1* ui) noexcept {
    auto& c = *static_cast<Context*>(raw);
    try {
        if (!ui || ui->struct_size < sizeof(*ui) || !ui->checkbox || !ui->button_enabled || !ui->text) {
            c.care.WindowHidden();
            return;
        }
        const WindowFrame frame(c.windows, c.window);
        c.visible.store(static_cast<bool>(frame));
        if (!frame) { c.hotkeys.CancelCapture(); c.care.WindowHidden(); return; }
        bool careTabDrawn{};
        c.hotkeys.DrawTabbed(ui, c.text.Text("tab.features", "Features"), [&] {
            if (!ui->begin_tab_bar || !ui->end_tab_bar || !ui->begin_tab_item || !ui->end_tab_item) return;
            if (!ui->begin_tab_bar(ui->user, StringView("home-automation-tabs"), 0)) return;
            struct EndHomeTabs { const CabbirdUiServiceV1* ui; ~EndHomeTabs() { ui->end_tab_bar(ui->user); } } homeTabs{ui};
            if (ui->begin_tab_item(ui->user, StringView(c.text.Label("tab.home", "Home", "home-automation.home")), nullptr, 0, 1)) {
            struct EndHomeTab { const CabbirdUiServiceV1* ui; ~EndHomeTab() { ui->end_tab_item(ui->user); } } homeTab{ui};
            Settings settings;
            Reading reading;
            std::vector<SeedOption> seedOptions;
            { std::scoped_lock lock(c.mutex); settings = c.settings; reading = c.reading; seedOptions = c.seedOptions; }
            const auto toggle = [&](const char* key, const char* fallback, bool Settings::* member) {
                std::int32_t selected = settings.*member;
                if (ui->checkbox(ui->user, StringView(c.text.Text(key, fallback)), &selected)) {
                    SetToggle(c, member, selected != 0, false);
                }
            };
            toggle("settings.water", "Auto water", &Settings::water);
            toggle("settings.harvest", "Auto harvest", &Settings::harvest);
            toggle("settings.replant", "Auto replant", &Settings::replant);
            if (settings.replant) DrawReplantSeeds(c, ui, settings, seedOptions);
            toggle("settings.ranch", "Auto collect ranch", &Settings::ranch);
            toggle("settings.collect", "Auto collect home rewards", &Settings::collect);
            std::int32_t mute = c.muteSetting.load();
            if (ui->checkbox(ui->user, StringView(c.text.Text("settings.mute", "No reward or EXP popups when claiming")), &mute))
                SetMute(c, mute != 0, false);
            if (mute && c.muteFailed.load()) {
                ui->text(ui->user, StringView(c.text.Text("mute.failed", "Reward or EXP popups cannot be muted; check the log")));
            } else if (mute) {
                const auto blocked = std::to_string(cabbird::plugins::home::MuteWindow::Blocked());
                const std::string_view argument[]{blocked};
                ui->text(ui->user, StringView(c.text.Format("mute.count", "Reward windows muted: {0}", argument)));
                const auto experience = std::to_string(cabbird::plugins::home::MuteWindow::ExperienceBlocked());
                const std::string_view experienceArgument[]{experience};
                ui->text(ui->user, StringView(c.text.Format("mute.exp_count", "Home EXP popups muted: {0}", experienceArgument)));
            }
            std::int32_t voice = c.voiceSetting.load();
            if (ui->checkbox(ui->user, StringView(c.text.Text("settings.harvest-voice", "Mute automatic harvest voices")), &voice))
                SetHarvestVoice(c, voice != 0);
            if (voice && c.voiceFailed.load())
                ui->text(ui->user, StringView(c.text.Text("voice.failed", "Automatic harvest voices cannot be muted; check the log")));
            if (ui->button_enabled(ui->user, StringView(c.text.Text("action.farm", "Water, harvest and replant")), 0, 0, reading.valid))
                c.farmRequested.store(true);
            if (ui->button_enabled(ui->user, StringView(c.text.Text("action.collect", "Collect home rewards")), 0, 0, reading.valid))
                c.collectRequested.store(true);
            if (ui->button_enabled(ui->user, StringView(c.text.Text("action.inventory", "Plant the most abundant inventory seed")), 0, 0, reading.valid))
                c.inventoryRequested.store(true);
            if (ui->button_enabled(ui->user, StringView(c.text.Text("action.seed-warehouse", "Apply configured seed warehouse")), 0, 0,
                !c.applyBusy.load() && !c.clearBusy.load()))
                c.applyWarehouseRequested.store(true);
            if (ui->button_enabled(ui->user, StringView(c.text.Text("action.seed-warehouse-clear", "Clear seed warehouse")), 0, 0,
                !c.applyBusy.load() && !c.clearBusy.load()))
                c.clearWarehouseRequested.store(true);
            if (ui->separator) ui->separator(ui->user);
            std::int32_t autoSell = settings.autoSell;
            if (ui->checkbox(ui->user, StringView(c.text.Text("settings.auto-sell", "Automatically sell selected goods")), &autoSell))
                SetToggle(c, &Settings::autoSell, autoSell != 0, false);
            if (ui->slider_float) {
                float threshold = static_cast<float>(settings.sellChange);
                if (ui->slider_float(ui->user, StringView(c.text.Text("sell.threshold", "Minimum price increase (%)")), &threshold, 0.0f, 100.0f)) {
                    const auto value = std::clamp(static_cast<int>(threshold), 0, 100);
                    std::scoped_lock lock(c.mutex);
                    c.settings.sellChange = value;
                    c.config.Queue(Json(c.settings));
                }
            }
            const bool review = c.sellReview.load();
            const bool pending = c.sellRunning.load();
            if (ui->button_enabled(ui->user, StringView(c.text.Text("sell.scan", "Scan sellable goods")), 0, 0, !pending && !review))
                c.sellScanRequest.store(true);
            if (ui->button_enabled(ui->user, StringView(c.text.Text("sell.action", "Sell selected goods now")), 0, 0, c.sellValid.load() && !pending && !review))
                c.sellRequest.store(true);
            if (review && ui->button_enabled(ui->user, StringView(c.text.Text("sell.resume", "Resume after checking and emptying the sell box")), 0, 0, !pending))
                c.sellResumeRequest.store(true);
            {
                std::string notice;
                { std::scoped_lock lock(c.mutex); notice = c.sellNotice; }
                if (!notice.empty()) {
                    const std::string_view args[]{notice};
                    ui->text(ui->user, StringView(c.text.Format("sell.notice", "{0}", args)));
                }
            }
            std::vector<cabbird::plugins::home::SellEntry> sellItems;
            { std::scoped_lock lock(c.mutex); sellItems = c.sellItems; }
            for (const auto& item : sellItems) {
                std::int32_t selected = std::find(settings.sellGoods.begin(), settings.sellGoods.end(), item.id) != settings.sellGoods.end();
                const std::string sign = item.change > 0 ? "+" : "";
                const std::string change = sign + std::to_string(item.change);
                const std::string count = std::to_string(item.num);
                const std::string_view args[]{item.name, count, change};
                const auto label = c.text.Format("sell.item", "{0} x{1} ({2}%)", args) + "###home-sell-" + std::to_string(item.id);
                if (ui->checkbox(ui->user, StringView(label), &selected)) {
                    std::scoped_lock lock(c.mutex);
                    auto& selectedGoods = c.settings.sellGoods;
                    auto at = std::find(selectedGoods.begin(), selectedGoods.end(), item.id);
                    if (selected && at == selectedGoods.end()) selectedGoods.push_back(item.id);
                    else if (!selected && at != selectedGoods.end()) selectedGoods.erase(at);
                    c.config.Queue(Json(c.settings));
                }
            }
            if (reading.valid) {
                std::array<std::string, 4> counts;
                std::array<std::string_view, 4> countArguments;
                for (std::size_t i{}; i < counts.size(); ++i) {
                    counts[i] = std::to_string(reading.crops[i]);
                    countArguments[i] = counts[i];
                }
                ui->text(ui->user, StringView(c.text.Format("farm.counts",
                    "Growing {0} / Dry {1} / Ready {2} / Empty {3}", countArguments)));
                const auto now = std::chrono::duration_cast<std::chrono::seconds>(
                    std::chrono::system_clock::now().time_since_epoch()).count();
                const auto countdown = [&](std::uint64_t finish) {
                    const auto remaining = finish > static_cast<std::uint64_t>(now) ? finish - now : 0;
                    char display[48]{};
                    std::snprintf(display, sizeof(display), "%llu:%02llu:%02llu", remaining / 3600,
                        (remaining / 60) % 60, remaining % 60);
                    return std::string(display);
                };
                if (reading.nextCrop) {
                    const auto time = countdown(reading.nextCrop);
                    const std::string_view argument[]{time};
                    ui->text(ui->user, StringView(c.text.Format("farm.next", "Next crop: {0}", argument)));
                }
                if (reading.ranchDrops || reading.eggs) {
                    const auto drops = std::to_string(reading.ranchDrops), eggs = std::to_string(reading.eggs);
                    const std::string_view arguments[]{drops, eggs};
                    ui->text(ui->user, StringView(c.text.Format("ranch.counts", "Ranch drops {0} / Eggs {1}", arguments)));
                }
                for (const auto& product : reading.production) {
                    const auto amount = std::to_string(product.amount), total = std::to_string(product.total);
                    const auto status = product.claimable || (product.finish && product.finish <= static_cast<std::uint64_t>(now))
                        ? c.text.Text("production.claimable", "Ready to collect") : product.finish
                        ? countdown(product.finish) : c.text.Text("production.active", "Producing");
                    const std::string_view arguments[]{product.name, amount, total, status};
                    ui->text(ui->user, StringView(c.text.Format("production.row", "{0} / {1} of {2} / {3}", arguments)));
                }
            }
            if (reading.failed) ui->text(ui->user,
                StringView(c.text.Text("action.failed", "Cannot run home actions; check the log")));
            }
            if (ui->begin_tab_item(ui->user, StringView(c.text.Label("care.tab", "Kibo Care", "home-automation.care")), nullptr, 0, 1)) {
                careTabDrawn = true;
                struct EndCareTab { const CabbirdUiServiceV1* ui; ~EndCareTab() { ui->end_tab_item(ui->user); } } careTab{ui};
                c.care.DrawTab(ui);
            } else {
                c.care.WindowHidden();
            }
        }, c.text.Text("mill.title", "Stone mill"), [&] { c.mill.Draw(ui); },
           c.text.Text("workshop.title", "Workshop"), [&] { c.workshop.Draw(ui); });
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
        if (!c->core || !c->core->log || !c->il2cpp || !c->il2cpp->with_runtime_v2 ||
            !c->windows || !c->windows->register_window || !c->windows->release_window ||
            !c->windows->begin || !c->windows->end || !c->lifecycle ||
            !c->lifecycle->register_stop_cleanup || !c->lifecycle->unregister_stop_cleanup)
            return Status(CABBIRD_STATUS_V1_UNAVAILABLE);
        const auto boolean = Json{{"type", "boolean"}};
        auto configured = c->config.Bind(host, "home-automation-settings", ObjectSchema({
            {"water", boolean}, {"harvest", boolean}, {"replant", boolean},
            {"ranch", boolean}, {"collect", boolean}, {"autoSell", boolean},
            {"sellChange", {{"type", "integer"}, {"minimum", 0}, {"maximum", 100}}},
            {"sellGoods", {{"type", "array"}, {"maxItems", 2000}, {"uniqueItems", true},
                {"items", {{"type", "integer"}, {"minimum", 1}}}}},
            {"replantSeeds", {{"type", "array"}, {"maxItems", 2000}, {"uniqueItems", true},
                {"items", {{"type", "integer"}, {"minimum", 1}}}}},
            {"replantCounts", {{"type", "array"}, {"maxItems", 2000},
                {"items", {{"type", "integer"}, {"minimum", 0}, {"maximum", 999999999}}}}}}));
        if (!Succeeded(configured)) return configured;
        try { if (const auto saved = c->config.Read()) c->settings = saved->get<Settings>(); }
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
        configured = c->mill.Bind(host, c->text, c->core);
        if (!Succeeded(configured)) return configured;
        configured = c->workshop.Bind(host, c->text, c->core);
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
        const bool careStopped = c.care.Stop();
        if (c.initialized || c.sellCallback.Live() || !hotkeysSaved || !saved || !muteSaved || !voiceSaved || !millSaved || !workshopSaved || !careStopped) return Status(CABBIRD_STATUS_V1_FAILED);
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
        StringView("Cabbird / Sakuya / Compeador / doughnutbean / laoyb / Stars426 / subsharp / YuFermion / CarolBicsi"), StringView("1.6.20"), Load, Start, Stop, Unload, Update, Draw};
    return Ok();
}
