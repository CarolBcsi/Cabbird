// Automatic hero favorability gifting through verified public C# IL2CPP APIs.
// Catalog: TDHeroFavorabilityGiftTable, TDHeroFavorabilityExpTable, TDCommonItemTable, TDGameTable.
// State & sending: AzurWorld.get_heroMgr(), get_BagMgr(), get_giftMgr().reqSendgift(CSSendHeroGift).
// Game objects are touched only inside the Game runtime callback; Render reads a locked snapshot.
#include "../shared/activity_provider.hpp"
#include "cabbird/plugin_support/native_runtime.hpp"
#include "cabbird/plugin_support/ui_prefix.hpp"
#include "cabbird/plugin_support/spatial.hpp"
#include "cabbird/plugin_support/page_controls.hpp"
#include "cabbird/plugin_support/responsive_list.hpp"
#include "cabbird/sdk/cpp.hpp"

#include <algorithm>
#include <array>
#include <atomic>
#include <charconv>
#include <chrono>
#include <cstdint>
#include <deque>
#include <map>
#include <memory>
#include <mutex>
#include <optional>
#include <set>
#include <string>
#include <string_view>
#include <vector>

namespace {
using namespace cabbird::sdk;
using namespace cabbird::plugins;
using Object = native::Object;
using Clock = std::chrono::steady_clock;

constexpr auto kTick = std::chrono::milliseconds(200);
constexpr auto kStepDelay = std::chrono::milliseconds(250);
constexpr auto kReplyTimeout = std::chrono::seconds(6);
constexpr auto kSnapshotRefresh = std::chrono::seconds(2);
constexpr auto kDrawnRecently = std::chrono::seconds(2);
constexpr std::size_t kMaxSelectedHeroes = 512;
constexpr std::size_t kMaxHeroes = 2048;
constexpr std::uint32_t kDefaultManualDailyLimit = 10;
constexpr std::uint32_t kMaxDailyLimit = 9999;
constexpr std::uint32_t kMaxReserve = 99999;

enum Strategy : int {
    PreferredOnly = 0,
    PreferredFirst = 1,
    HighestValue = 2,
};

struct Settings final {
    int strategy{PreferredFirst};
    bool anti_overflow{true};
    bool allow_last_overflow{false};
    std::uint32_t reserve_per_gift{0};
    std::uint32_t manual_daily_limit{kDefaultManualDailyLimit};
    std::vector<std::int32_t> heroes;
    std::string search;
    bool chosen_only{};
    bool operator==(const Settings&) const = default;
};

NLOHMANN_DEFINE_TYPE_NON_INTRUSIVE_WITH_DEFAULT(
    Settings, strategy, anti_overflow, allow_last_overflow, reserve_per_gift, manual_daily_limit, heroes, search, chosen_only)

Json Schema() {
    return ObjectSchema({
        {"strategy", {{"type", "integer"}, {"minimum", 0}, {"maximum", 2}}},
        {"search", {{"type", "string"}, {"maxLength", 95}}}, {"chosen_only", {{"type", "boolean"}}},
        {"anti_overflow", {{"type", "boolean"}}},
        {"allow_last_overflow", {{"type", "boolean"}}},
        {"reserve_per_gift", {{"type", "integer"}, {"minimum", 0}, {"maximum", kMaxReserve}}},
        {"manual_daily_limit", {{"type", "integer"}, {"minimum", 0}, {"maximum", kMaxDailyLimit}}},
        {"heroes", {{"type", "array"}, {"maxItems", kMaxSelectedHeroes}, {"uniqueItems", true},
            {"items", {{"type", "integer"}, {"minimum", 1}}}}},
    });
}

struct GiftInfo final {
    std::int32_t id{};
    std::int32_t item_type{};
    std::int32_t normal_value{};
    std::int32_t favour_value{};
    std::int32_t stock{};
    std::string name;
    std::set<std::int32_t> favour_heroes;
};

struct HeroSnapshot final {
    std::uint64_t guid{};
    std::int32_t config_id{};
    std::int32_t level{};
    std::int32_t exp{};
    std::int32_t remaining_exp{};
    std::uint32_t daily_sent{};
    bool is_max{};
    std::string name;
};

struct Counters final {
    std::uint32_t items_sent{};
    std::uint32_t requests_confirmed{};
    std::uint32_t skipped{};
};

struct InFlight final {
    std::int32_t hero_id{};
    std::uint64_t hero_guid{};
    std::int32_t gift_id{};
    std::uint32_t sent_num{};
    std::int32_t bag_before{};
    std::uint32_t daily_before{};
    std::int32_t exp_before{};
    std::int32_t level_before{};
    Clock::time_point deadline{};
};

struct RunState final {
    std::deque<std::int32_t> hero_queue;
    std::uint32_t account{};
    std::optional<InFlight> pending;
    Clock::time_point next_send{};
    Clock::time_point began_at{};
};

struct Context final {
    explicit Context(const CabbirdHostApiV1* host) : text(host) {}
    Localizer text;
    ConfigStore config;
    const CabbirdCoreServiceV1* core{};
    const CabbirdUiServiceV1* ui{};
    const CabbirdWindowServiceV1* windows{};
    const CabbirdIl2CppServiceV2* il2cpp{};
    CabbirdGenerationHandleV1 window{};
    native::Cache metadata;
    std::atomic<bool> running{}, start{}, stop{}, scan{true}, active_run{};
    std::atomic<Clock::rep> drawn_at{};
    std::mutex mutex;
    Settings settings;
    std::vector<HeroSnapshot> heroes;
    std::vector<GiftInfo> gifts;
    std::int32_t max_level{};
    std::optional<std::uint32_t> detected_daily_limit;
    bool sending{};
    std::optional<std::uint32_t> shown_limit, shown_sent;
    std::array<char, 96> search{};
    std::size_t page{}, reviewPage{};
    bool review{}, options{};
    Counters counters;
    // Game thread only.
    RunState run;
    std::vector<GiftInfo> gift_catalog_cache;
    std::int32_t cached_max_level{};
    Clock::time_point next_tick{}, next_refresh{}, settle_until{};
    bool daily_key_probed{};
    std::optional<std::uint32_t> account_daily_limit;
    std::string last_diagnostic;
};

void Log(Context& c, std::string_view detail,
         CabbirdCoreLogLevelV1 level = CABBIRD_CORE_LOG_LEVEL_V1_WARNING) noexcept {
    try {
        if (c.core && c.core->log)
            c.core->log(c.core->user, level, StringView(std::string("AutoGift: ").append(detail)));
    } catch (...) {}
}

void Info(Context& c, std::string_view detail) noexcept {
    Log(c, detail, CABBIRD_CORE_LOG_LEVEL_V1_INFO);
}

void Diagnostic(Context& c, std::string_view detail) noexcept {
    try {
        if (detail != c.last_diagnostic) {
            c.last_diagnostic.assign(detail);
            Log(c, detail);
        }
    } catch (...) {}
}

void SaveSettings(Context& c) {
    if (!c.config.Queue(Json(c.settings))) Log(c, "settings save could not be queued");
}

bool Visible(const Context& c, Clock::time_point now) {
    return now - Clock::time_point(Clock::duration(c.drawn_at.load())) < kDrawnRecently;
}

std::optional<std::uint32_t> ParseUInt(std::string_view text) {
    while (!text.empty() && (text.front() == ' ' || text.front() == '\t')) text.remove_prefix(1);
    while (!text.empty() && (text.back() == ' ' || text.back() == '\t')) text.remove_suffix(1);
    if (text.empty()) return std::nullopt;
    std::uint32_t value{};
    const auto* first = text.data();
    const auto* last = text.data() + text.size();
    const auto [ptr, ec] = std::from_chars(first, last, value);
    if (ec != std::errc{} || ptr != last) return std::nullopt;
    return value;
}

std::string ReadLangString(native::Runtime& r, Object* lang) {
    if (!lang) return {};
    auto* cls = r.Api().v1.il2cpp_object_get_class(lang);
    auto* value = r.Invoke(r.Method(cls, "get_value", "System.String"), lang);
    return value ? r.View().ReadString(value).value_or(std::string{}) : std::string{};
}

// Compute remaining exp needed to reach max_level.
// Verified in live game: HeroData.favorabilityExp is per-level exp (e.g. lv5 exp=1460 while total(5)=24000, total(10)=72000).
std::int32_t ComputeRemainingExp(native::Runtime& r, std::int32_t level, std::int32_t exp,
                                 std::int32_t max_level) {
    if (max_level <= 0 || level >= max_level) return 0;
    const auto* total_exp_fn = r.Method(
        "Azur.Gameplay.Table.TDHeroFavorabilityExpTable", "getFavorabilityTotalExp",
        "System.Int32", {"System.Int32"}, true);
    std::int32_t max_arg = max_level;
    std::int32_t cur_arg = level;
    const std::int32_t total_max = r.Value<std::int32_t>(r.Invoke(total_exp_fn, nullptr, {&max_arg}));
    const std::int32_t total_cur = r.Value<std::int32_t>(r.Invoke(total_exp_fn, nullptr, {&cur_arg}));
    if (total_max <= 0) return 0;
    const std::int32_t span = std::max(0, total_max - std::max(0, total_cur));
    return std::max(0, span - std::max(0, exp));
}

void ProbeDailyLimitFromGameTable(native::Runtime& r, Context& c) {
    if (c.daily_key_probed) return;
    try {
        // TDGameTable has VString keys. Its string overload avoids enumerating unrelated limits.
        const auto* get = r.Method("Azur.Gameplay.Table.TDGameTable", "GetData",
            "Azur.Gameplay.Table.TDGame", {"System.String"}, true);
        const auto limit = [&](std::string_view key) -> std::optional<std::uint32_t> {
            auto* row = r.Invoke(get, nullptr, {r.String(key)});
            if (!row) return {};
            auto* raw = r.Invoke(r.Method("Azur.Gameplay.Table.TDGame", "get_value", "System.String"), row);
            if (!raw) return {};
            auto n = ParseUInt(r.View().ReadString(raw).value_or(std::string{}));
            return n && *n && *n <= kMaxDailyLimit ? n : std::nullopt;
        };
        const auto per_hero = limit("HERO_FAVORABILITY_GIFT_NUM");
        c.account_daily_limit = limit("HERO_FAVORABILITY_ALL_GIFT_NUM");
        c.daily_key_probed = per_hero.has_value() || c.account_daily_limit.has_value();
        std::scoped_lock lock(c.mutex);
        c.detected_daily_limit = per_hero;
    } catch (const std::exception& e) {
        Diagnostic(c, std::string("TDGameTable daily limit probe skipped: ") + e.what());
    }
}

struct PlayerGiftState {
    std::uint32_t account{};
    std::optional<std::uint32_t> sent;
};

PlayerGiftState ReadPlayerGiftState(native::Runtime& r) {
    auto* players = r.Invoke(r.Method("Lens.Gameplay.Modules.Azur.AzurWorld", "get_playerMgr",
        "Azur.Gameplay.PlayerModule.PlayerManager", {}, true));
    if (!players) return {};
    auto* mine = r.Invoke(r.Method("Azur.Gameplay.PlayerModule.PlayerManager", "get_myPlayerData",
        "Azur.Gameplay.PlayerModule.MyPlayerData"), players);
    auto* info = mine ? r.Ref(mine, "baseInfoData", "Azur.Gameplay.PlayerModule.PlayerInfoData") : nullptr;
    if (!info) return {};
    PlayerGiftState result;
    result.account = r.Read<std::uint32_t>(info, "id", "System.UInt32");
    if (auto* gifts = r.Ref(info, "giftInfo", "Protocal.Cs.HeroSendGiftInfo")) {
        result.sent = r.Value<std::uint32_t>(r.Invoke(
            r.Method("Protocal.Cs.HeroSendGiftInfo", "get_giftNum", "System.UInt32"), gifts));
    }
    return result;
}

struct Managers final {
    Object* hero{};
    Object* bag{};
    Object* gift{};
};

Managers GetManagers(native::Runtime& r) {
    constexpr const char* kWorld = "Lens.Gameplay.Modules.Azur.AzurWorld";
    Managers m;
    m.hero = r.Invoke(r.Method(kWorld, "get_heroMgr", "Azur.Gameplay.PlayerModule.HeroManager", {}, true));
    m.bag = r.Invoke(r.Method(kWorld, "get_BagMgr", "Azur.Gameplay.PlayerModule.BagManager", {}, true));
    m.gift = r.Invoke(r.Method(kWorld, "get_giftMgr", "Azur.Gameplay.PlayerModule.GiftManager", {}, true));
    return m;
}

std::int32_t ReadBagNum(native::Runtime& r, Object* bag_mgr, std::int32_t item_id) {
    auto* cls = r.Api().v1.il2cpp_object_get_class(bag_mgr);
    const auto* fn = r.Method(cls, "getItemNum", "System.Int32", {"System.Int32"});
    return std::max(0, r.Value<std::int32_t>(r.Invoke(fn, bag_mgr, {&item_id})));
}

void EnsureGiftCatalog(native::Runtime& r, Context& c) {
    if (!c.gift_catalog_cache.empty()) return;
    auto* key_list = r.Invoke(r.Method(
        "Azur.Gameplay.Table.TDHeroFavorabilityGiftTable", "getAllDataKeys", "@ref", {}, true));
    if (!key_list) return;
    const auto gift_ids = r.Ints(key_list);
    const auto* get_gift = r.Method("Azur.Gameplay.Table.TDHeroFavorabilityGiftTable", "GetData",
        "@value", {"System.Int32", "System.Boolean"}, true);
    const auto* get_item = r.Method("Azur.Gameplay.Table.TDCommonItemTable", "GetData",
        "@value", {"System.Int32", "System.Boolean"}, true);
    std::vector<GiftInfo> out;
    out.reserve(gift_ids.size());
    for (std::int32_t id : gift_ids) {
        if (id <= 0) continue;
        bool create = false;
        auto* row = r.Invoke(get_gift, nullptr, {&id, &create});
        if (!row) continue;
        auto* row_cls = r.Api().v1.il2cpp_object_get_class(row);
        GiftInfo g;
        g.id = id;
        g.normal_value = r.Value<std::int32_t>(r.Invoke(r.Method(row_cls, "get_normalValue", "System.Int32"), row));
        g.favour_value = r.Value<std::int32_t>(r.Invoke(r.Method(row_cls, "get_favourValue", "System.Int32"), row));
        if (g.normal_value <= 0 && g.favour_value <= 0) continue;
        g.name = ReadLangString(r, r.Invoke(r.Method(row_cls, "get_name", "@ref"), row));
        if (auto* fav_list = r.Invoke(r.Method(row_cls, "get_favourHero", "@ref"), row)) {
            for (std::int32_t hid : r.Ints(fav_list)) g.favour_heroes.insert(hid);
        }
        if (auto* item_row = r.Invoke(get_item, nullptr, {&id, &create})) {
            auto* item_cls = r.Api().v1.il2cpp_object_get_class(item_row);
            g.item_type = r.Value<std::int32_t>(r.Invoke(r.Method(item_cls, "get_type", "System.Int32"), item_row));
        }
        if (g.name.empty()) g.name = Format(c.text, "gift.unnamed", "Gift #{0}", {std::to_string(id)});
        out.push_back(std::move(g));
    }
    c.gift_catalog_cache = std::move(out);
}

void RefreshGiftStocks(native::Runtime& r, Object* bag_mgr, Context& c) {
    EnsureGiftCatalog(r, c);
    for (auto& g : c.gift_catalog_cache) {
        g.stock = ReadBagNum(r, bag_mgr, g.id);
    }
}

std::vector<HeroSnapshot> LoadHeroes(native::Runtime& r, Object* hero_mgr, std::int32_t max_level, const Localizer& text) {
    auto* mgr_cls = r.Api().v1.il2cpp_object_get_class(hero_mgr);
    auto* dict = r.Invoke(r.Method(mgr_cls, "GetHero", "@ref"), hero_mgr);
    if (!dict) return {};
    auto* dict_cls = r.Api().v1.il2cpp_object_get_class(dict);
    auto* enumerator = r.Invoke(r.Method(dict_cls, "GetEnumerator", "@value"), dict);
    if (!enumerator) return {};
    auto* enum_cls = r.Api().v1.il2cpp_object_get_class(enumerator);
    const auto* move_next = r.Method(enum_cls, "MoveNext", "System.Boolean");
    const auto* get_current = r.Method(enum_cls, "get_Current", "@value");
    const auto* name_fn = r.TryMethod(mgr_cls, "GetHeroNameWithDefault", "System.String",
        {"System.UInt64", "System.Int32"});
    const auto* name_fallback = r.TryMethod(mgr_cls, "GetHeroName", "System.String", {"System.UInt64"});

    std::vector<HeroSnapshot> heroes;
    std::size_t guard_count{};
    while (guard_count < kMaxHeroes && r.Value<bool>(r.Invoke(move_next, enumerator))) {
        ++guard_count;
        auto* pair = r.Invoke(get_current, enumerator);
        if (!pair) continue;
        auto* pair_cls = r.Api().v1.il2cpp_object_get_class(pair);
        auto* hero_obj = r.Invoke(r.Method(pair_cls, "get_Value", "@ref"), pair);
        if (!hero_obj) continue;

        HeroSnapshot h;
        h.guid = r.Read<std::uint64_t>(hero_obj, "guid", "System.UInt64");
        h.config_id = r.Read<std::int32_t>(hero_obj, "configId", "System.Int32");
        if (h.config_id <= 0) continue;
        h.level = r.Read<std::int32_t>(hero_obj, "favorabilityLevel", "System.Int32");
        h.exp = r.Read<std::int32_t>(hero_obj, "favorabilityExp", "System.Int32");
        h.daily_sent = r.Read<std::uint32_t>(hero_obj, "dailyGiftNum", "System.UInt32");
        h.is_max = max_level > 0 && h.level >= max_level;
        h.remaining_exp = ComputeRemainingExp(r, h.level, h.exp, max_level);

        Object* name_obj{};
        if (name_fn) {
            auto guid_arg = h.guid;
            auto cfg_arg = h.config_id;
            name_obj = r.Invoke(name_fn, hero_mgr, {&guid_arg, &cfg_arg});
        } else if (name_fallback) {
            auto guid_arg = h.guid;
            name_obj = r.Invoke(name_fallback, hero_mgr, {&guid_arg});
        }
        h.name = name_obj ? r.View().ReadString(name_obj).value_or(std::string{}) : std::string{};
        if (h.name.empty()) h.name = Format(text, "hero.unnamed", "Unnamed hero #{0}", {std::to_string(h.config_id)});
        heroes.push_back(std::move(h));
    }
    std::sort(heroes.begin(), heroes.end(), [](const HeroSnapshot& a, const HeroSnapshot& b) {
        if (a.is_max != b.is_max) return !a.is_max;
        if (a.level != b.level) return a.level > b.level;
        return a.config_id < b.config_id;
    });
    return heroes;
}

std::optional<HeroSnapshot> ReadSingleHero(native::Runtime& r, Object* hero_mgr,
                                           std::int32_t config_id, std::int32_t max_level) {
    auto* mgr_cls = r.Api().v1.il2cpp_object_get_class(hero_mgr);
    const auto* get_by_id = r.Method(mgr_cls, "GetHeroByConfigId", "Azur.Gameplay.PlayerModule.HeroData",
        {"System.Int32"});
    auto* hero_obj = r.Invoke(get_by_id, hero_mgr, {&config_id});
    if (!hero_obj) return std::nullopt;
    HeroSnapshot h;
    h.guid = r.Read<std::uint64_t>(hero_obj, "guid", "System.UInt64");
    h.config_id = config_id;
    h.level = r.Read<std::int32_t>(hero_obj, "favorabilityLevel", "System.Int32");
    h.exp = r.Read<std::int32_t>(hero_obj, "favorabilityExp", "System.Int32");
    h.daily_sent = r.Read<std::uint32_t>(hero_obj, "dailyGiftNum", "System.UInt32");
    h.is_max = max_level > 0 && h.level >= max_level;
    h.remaining_exp = ComputeRemainingExp(r, h.level, h.exp, max_level);
    return h;
}

void RefreshSnapshot(native::Runtime& r, Context& c, const PlayerGiftState* known = nullptr) {
    const auto m = GetManagers(r);
    if (!m.hero || !m.bag || !m.gift) return;
    ProbeDailyLimitFromGameTable(r, c);
    if (c.cached_max_level <= 0) {
        c.cached_max_level = r.Value<std::int32_t>(r.Invoke(r.Method(
            "Azur.Gameplay.Table.TDHeroFavorabilityExpTable", "getMaxFavorabilityLevel", "System.Int32", {}, true)));
    }
    RefreshGiftStocks(r, m.bag, c);
    auto heroes = LoadHeroes(r, m.hero, c.cached_max_level, c.text);
    std::optional<std::uint32_t> sent;
    if (known) sent = known->sent;
    else if (c.account_daily_limit) {
        // An unavailable account counter must not prevent the regular recipient snapshot.
        try { sent = ReadPlayerGiftState(r).sent; }
        catch (const std::exception& e) { Diagnostic(c, e.what()); }
    }
    std::scoped_lock lock(c.mutex);
    c.shown_limit = c.account_daily_limit;
    c.shown_sent = sent;
    c.max_level = c.cached_max_level;
    c.gifts = c.gift_catalog_cache;
    c.heroes = std::move(heroes);
}

std::uint32_t ActiveDailyLimit(const Context& c, const Settings& s) {
    if (c.detected_daily_limit) return *c.detected_daily_limit;
    return s.manual_daily_limit;
}

struct PlannedSend final {
    std::int32_t gift_id{};
    std::int32_t item_type{};
    std::uint32_t count{};
    std::int32_t value_each{};
    bool preferred{};
};

std::optional<PlannedSend> PickNextGift(const HeroSnapshot& hero, const std::vector<GiftInfo>& gifts,
                                        const Settings& settings, std::uint32_t daily_limit,
                                        std::uint32_t account_remaining = kMaxDailyLimit) {
    if (hero.is_max || hero.remaining_exp <= 0) return std::nullopt;
    if (!account_remaining) return std::nullopt;
    std::uint32_t remaining_daily = account_remaining;
    if (daily_limit > 0) {
        if (hero.daily_sent >= daily_limit) return std::nullopt;
        remaining_daily = std::min(remaining_daily, daily_limit - hero.daily_sent);
    }

    struct Candidate {
        const GiftInfo* gift{};
        std::uint32_t available{};
        std::int32_t value{};
        bool preferred{};
    };
    std::vector<Candidate> candidates;
    for (const auto& g : gifts) {
        if (g.item_type <= 0) continue;
        if (static_cast<std::uint32_t>(std::max(0, g.stock)) <= settings.reserve_per_gift) continue;
        const std::uint32_t avail = static_cast<std::uint32_t>(g.stock) - settings.reserve_per_gift;
        // The gift table defines an empty preference list as a gift liked by everyone.
        const bool preferred = g.favour_heroes.empty() || g.favour_heroes.contains(hero.config_id);
        if (settings.strategy == PreferredOnly && !preferred) continue;
        const std::int32_t val = preferred ? g.favour_value : g.normal_value;
        if (val <= 0) continue;
        candidates.push_back({&g, avail, val, preferred});
    }
    if (candidates.empty()) return std::nullopt;

    auto cmp_primary = [&](const Candidate& a, const Candidate& b) {
        if (settings.strategy == PreferredFirst && a.preferred != b.preferred)
            return a.preferred;
        if (a.value != b.value) return a.value > b.value;
        return a.gift->id < b.gift->id;
    };
    std::sort(candidates.begin(), candidates.end(), cmp_primary);

    if (!settings.anti_overflow) {
        const auto& top = candidates.front();
        const std::uint32_t need = static_cast<std::uint32_t>(1 + (hero.remaining_exp - 1) / top.value);
        const std::uint32_t count = std::min({top.available, remaining_daily, std::max<std::uint32_t>(1, need)});
        if (count > 0) return PlannedSend{top.gift->id, top.gift->item_type, count, top.value, top.preferred};
        return std::nullopt;
    }

    // Pass 1 (anti-overflow): find a gift that fits within remaining_exp without overflowing.
    for (const auto& cand : candidates) {
        const std::uint32_t fit = static_cast<std::uint32_t>(hero.remaining_exp / cand.value);
        if (fit > 0) {
            const std::uint32_t count = std::min({cand.available, remaining_daily, fit});
            if (count > 0) return PlannedSend{cand.gift->id, cand.gift->item_type, count, cand.value, cand.preferred};
        }
    }

    // Pass 2: remaining_exp is smaller than every candidate gift's value.
    if (settings.allow_last_overflow) {
        // Pick the smallest-value candidate (still honoring preference order for PreferredFirst)
        // to minimize wasted favorability exp.
        auto best = std::min_element(candidates.begin(), candidates.end(), [&](const Candidate& a, const Candidate& b) {
            if (settings.strategy == PreferredFirst && a.preferred != b.preferred)
                return a.preferred;
            if (a.value != b.value) return a.value < b.value;
            return a.gift->id < b.gift->id;
        });
        if (best != candidates.end() && remaining_daily >= 1 && best->available >= 1) {
            return PlannedSend{best->gift->id, best->gift->item_type, 1, best->value, best->preferred};
        }
    }
    return std::nullopt;
}

bool GiftConfirmed(const InFlight& request, const std::optional<HeroSnapshot>& hero, std::int32_t bag_now) {
    // A partial bag update, unrelated EXP gain or a character from another login is not a receipt.
    return hero && hero->guid == request.hero_guid && hero->config_id == request.hero_id &&
           request.bag_before - bag_now >= static_cast<std::int32_t>(request.sent_num) &&
           (hero->daily_sent > request.daily_before || hero->level > request.level_before ||
            (hero->level == request.level_before && hero->exp > request.exp_before));
}

void SendGiftProto(native::Runtime& r, Object* gift_mgr, std::int32_t hero_id,
                   std::int32_t item_id, std::int32_t item_type, std::uint32_t num) {
    auto* proto = r.New("Protocal.Cs.CSSendHeroGift");
    auto* cls = r.Api().v1.il2cpp_object_get_class(proto);
    auto u_item = static_cast<std::uint32_t>(item_id);
    auto u_num = num;
    auto u_hero = static_cast<std::uint32_t>(hero_id);
    auto u_type = static_cast<std::uint32_t>(item_type);
    r.Invoke(r.Method(cls, "set_itemId", "System.Void", {"System.UInt32"}), proto, {&u_item});
    r.Invoke(r.Method(cls, "set_num", "System.Void", {"System.UInt32"}), proto, {&u_num});
    r.Invoke(r.Method(cls, "set_heroId", "System.Void", {"System.UInt32"}), proto, {&u_hero});
    r.Invoke(r.Method(cls, "set_itemType", "System.Void", {"System.UInt32"}), proto, {&u_type});
    auto* mgr_cls = r.Api().v1.il2cpp_object_get_class(gift_mgr);
    r.Invoke(r.Method(mgr_cls, "reqSendgift", "System.Void", {"Protocal.Cs.CSSendHeroGift"}), gift_mgr, {proto});
}

void FinishRun(Context& c, std::string_view reason) {
    c.start.store(false);
    const auto began = c.run.began_at;
    c.run = {};
    Counters counters;
    {
        std::scoped_lock lock(c.mutex);
        if (!c.sending) return;
        counters = c.counters;
        c.sending = false;
    }
    c.active_run.store(false);
    const auto ms = std::chrono::duration_cast<std::chrono::milliseconds>(Clock::now() - began).count();
    Info(c, "run ended (" + std::string(reason) + "): items_sent=" + std::to_string(counters.items_sent) +
        " requests=" + std::to_string(counters.requests_confirmed) + " skipped=" +
        std::to_string(counters.skipped) + " elapsed=" + std::to_string(ms) + "ms");
}

void BeginRun(Context& c, std::uint32_t account) {
    std::vector<std::int32_t> selected;
    {
        std::scoped_lock lock(c.mutex);
        selected = c.settings.heroes;
        c.counters = {};
        c.sending = !selected.empty();
    }
    c.active_run.store(!selected.empty());
    c.run = {};
    c.run.account = account;
    c.run.hero_queue.assign(selected.begin(), selected.end());
    if (!selected.empty()) {
        c.run.began_at = Clock::now();
        Info(c, "run started for " + std::to_string(selected.size()) + " selected hero(es)");
    }
}

CabbirdStatusV1 CABBIRD_CALL Tick(void* raw, const CabbirdIl2CppApiV2* api) noexcept {
    auto& c = *static_cast<Context*>(raw);
    try {
        if (!api || api->struct_size < sizeof(*api) || api->api_version != 2)
            return Status(CABBIRD_STATUS_V1_UNAVAILABLE);
        const auto now = Clock::now();
        if (c.stop.exchange(false)) {
            if (c.run.pending) c.settle_until = std::max(c.settle_until, c.run.pending->deadline);
            FinishRun(c, "stopped");
        }

        bool sending{};
        {
            std::scoped_lock lock(c.mutex);
            sending = c.sending;
        }
        c.active_run.store(sending);

        native::Runtime r(*api, &c.metadata);
        bool refreshed_this_tick = false;
        if ((c.scan.exchange(false) || (!sending && Visible(c, now) && now >= c.next_refresh)) && !c.start.load()) {
            c.next_refresh = now + kSnapshotRefresh;
            RefreshSnapshot(r, c);
            refreshed_this_tick = true;
        }

        if (!sending && (!c.start.load() || now < c.settle_until)) return Ok();
        const auto player = ReadPlayerGiftState(r);
        if (!player.account || (sending && c.run.account != player.account)) {
            FinishRun(c, "player changed or unavailable");
            return Ok();
        }
        if (!sending && c.start.load()) {
            c.start.store(false);
            RefreshSnapshot(r, c, &player);
            refreshed_this_tick = true;
            BeginRun(c, player.account);
            std::scoped_lock lock(c.mutex);
            sending = c.sending;
        }

        if (!sending) return Ok();

        const auto m = GetManagers(r);
        if (!m.hero || !m.bag || !m.gift) {
            FinishRun(c, "game managers unavailable");
            return Ok();
        }

        std::int32_t max_level{};
        Settings settings;
        std::uint32_t daily_limit{};
        {
            std::scoped_lock lock(c.mutex);
            max_level = c.max_level;
            settings = c.settings;
            daily_limit = ActiveDailyLimit(c, settings);
        }

        // 1. Check in-flight reply confirmation.
        if (c.run.pending) {
            const auto& inflight = *c.run.pending;
            const auto hero_now = ReadSingleHero(r, m.hero, inflight.hero_id, max_level);
            const std::int32_t bag_now = ReadBagNum(r, m.bag, inflight.gift_id);
            if (GiftConfirmed(inflight, hero_now, bag_now)) {
                cabbird::plugins::usage::Used();
                {
                    std::scoped_lock lock(c.mutex);
                    c.counters.items_sent += inflight.sent_num;
                    ++c.counters.requests_confirmed;
                }
                c.run.pending.reset();
                c.run.next_send = now + kStepDelay;
                RefreshSnapshot(r, c, &player);
                return Ok();
            }
            if (now >= inflight.deadline) {
                Log(c, "gift reply timed out for hero=" + std::to_string(inflight.hero_id) +
                    " gift=" + std::to_string(inflight.gift_id) + "; skipping hero");
                {
                    std::scoped_lock lock(c.mutex);
                    ++c.counters.skipped;
                }
                if (!c.run.hero_queue.empty() && c.run.hero_queue.front() == inflight.hero_id)
                    c.run.hero_queue.pop_front();
                c.run.pending.reset();
                c.run.next_send = now + kStepDelay;
                RefreshSnapshot(r, c, &player);
            }
            return Ok();
        }

        if (now < c.run.next_send) return Ok();

        // 2. The account limit and the per-hero limit count different things.
        std::uint32_t account_remaining = kMaxDailyLimit;
        if (player.sent && c.account_daily_limit) {
            if (*player.sent >= *c.account_daily_limit) {
                FinishRun(c, "account daily limit reached");
                return Ok();
            }
            account_remaining = *c.account_daily_limit - *player.sent;
        }
        if (!refreshed_this_tick) {
            RefreshGiftStocks(r, m.bag, c);
        }
        while (!c.run.hero_queue.empty()) {
            const std::int32_t hero_id = c.run.hero_queue.front();
            if (std::find(settings.heroes.begin(), settings.heroes.end(), hero_id) == settings.heroes.end()) {
                c.run.hero_queue.pop_front();
                continue;
            }
            const auto hero_now = ReadSingleHero(r, m.hero, hero_id, max_level);
            if (!hero_now || !hero_now->guid) {
                c.run.hero_queue.pop_front();
                std::scoped_lock lock(c.mutex);
                ++c.counters.skipped;
                continue;
            }
            const auto planned = PickNextGift(*hero_now, c.gift_catalog_cache, settings, daily_limit, account_remaining);
            if (!planned) {
                c.run.hero_queue.pop_front();
                continue;
            }
            const std::int32_t bag_before = ReadBagNum(r, m.bag, planned->gift_id);
            if (static_cast<std::uint32_t>(bag_before) < planned->count + settings.reserve_per_gift) {
                c.run.hero_queue.pop_front();
                continue;
            }
            Info(c, "sending hero=" + std::to_string(hero_id) + " item=" + std::to_string(planned->gift_id) +
                " type=" + std::to_string(planned->item_type) + " num=" + std::to_string(planned->count) +
                " pref=" + std::to_string(planned->preferred ? 1 : 0) +
                " remainExp=" + std::to_string(hero_now->remaining_exp));
            SendGiftProto(r, m.gift, hero_id, planned->gift_id, planned->item_type, planned->count);
            c.run.pending = InFlight{
                hero_id, hero_now->guid, planned->gift_id, planned->count, bag_before,
                hero_now->daily_sent, hero_now->exp, hero_now->level, now + kReplyTimeout};
            return Ok();
        }

        RefreshSnapshot(r, c, &player);
        FinishRun(c, "completed");
        return Ok();
    } catch (const std::exception& e) {
        Diagnostic(c, e.what());
        FinishRun(c, "error");
        return Status(CABBIRD_STATUS_V1_UNAVAILABLE);
    } catch (...) {
        FinishRun(c, "unexpected error");
        return Status(CABBIRD_STATUS_V1_FAILED);
    }
}

void CABBIRD_CALL Update(void* raw, double) noexcept {
    auto& c = *static_cast<Context*>(raw);
    if (!c.running.load()) return;
    try {
        const auto now = Clock::now();
        if (now < c.next_tick) return;
        const bool idle = !c.active_run.load() && !c.start.load() && !c.stop.load() && !c.scan.load() &&
            !(Visible(c, now) && now >= c.next_refresh);
        if (idle) return;
        c.next_tick = now + kTick;
        static_cast<void>(c.il2cpp->with_runtime_v2(c.il2cpp->user, Tick, &c));
    } catch (...) {}
}

// Preview consumes a private copy in the same hero order and with the same picker as the Game loop.
// The bag and daily counters are checked again in Game before each real request.
struct GiftReview {
    struct Line { std::string hero, gift; std::uint32_t quantity; };
    std::vector<Line> lines;
    std::uint32_t quantity{}, recipients{};
    std::size_t missing{};
};

GiftReview PreviewGifts(const Settings& settings, const std::vector<HeroSnapshot>& heroes, std::vector<GiftInfo> gifts,
                        std::uint32_t daily, std::optional<std::uint32_t> remaining) {
    GiftReview review;
    std::map<std::int32_t, const HeroSnapshot*> byId;
    for (const auto& hero : heroes) byId.emplace(hero.config_id, &hero);
    review.missing = std::count_if(settings.heroes.begin(), settings.heroes.end(), [&](auto id) { return !byId.contains(id); });
    for (const auto id : settings.heroes) {
        if (remaining && !*remaining) break;
        const auto found = byId.find(id);
        if (found == byId.end() || !found->second->guid) continue;
        auto hero = *found->second;
        const auto before = review.quantity;
        while (auto plan = PickNextGift(hero, gifts, settings, daily, remaining.value_or(kMaxDailyLimit))) {
            auto& gift = *std::find_if(gifts.begin(), gifts.end(), [&](const auto& g) { return g.id == plan->gift_id; });
            review.lines.push_back({hero.name, gift.name, plan->count});
            review.quantity += plan->count;
            gift.stock -= static_cast<std::int32_t>(plan->count);
            hero.daily_sent += plan->count;
            if (remaining) *remaining -= plan->count;
            const auto gain = static_cast<std::int64_t>(plan->count) * plan->value_each;
            hero.remaining_exp = static_cast<std::int32_t>(std::max<std::int64_t>(0, hero.remaining_exp - gain));
        }
        if (before != review.quantity) ++review.recipients;
    }
    return review;
}

void CABBIRD_CALL Draw(void* raw, const CabbirdUiServiceV1* ui) noexcept {
    auto& c = *static_cast<Context*>(raw);
    if (!ui || ui->struct_size < cabbird::plugins::kUiPrefixBytes || !c.window.id) return;
    try {
        std::int32_t visible{};
        if (!Succeeded(c.windows->begin(c.windows->user, c.window, 0, &visible))) return;
        struct End {
            Context& c;
            ~End() { static_cast<void>(c.windows->end(c.windows->user, c.window)); }
        } end{c};
        if (!visible) return;
        c.drawn_at.store(Clock::now().time_since_epoch().count());

        struct RenderSnapshot final {
            bool busy{};
            Counters counters;
            std::uint32_t gift_types{};
            std::uint64_t gift_total{};
            std::int32_t max_level{};
            std::optional<std::uint32_t> detected_daily_limit, account_limit, account_sent;
            std::vector<GiftInfo> gifts;
            Settings settings;
            std::vector<HeroSnapshot> heroes;
        };
        RenderSnapshot snap;
        {
            std::scoped_lock lock(c.mutex);
            snap.busy = c.sending;
            snap.counters = c.counters;
            for (const auto& g : c.gifts) {
                if (g.stock > 0) {
                    ++snap.gift_types;
                    snap.gift_total += static_cast<std::uint64_t>(g.stock);
                }
            }
            snap.max_level = c.max_level;
            snap.detected_daily_limit = c.detected_daily_limit;
            snap.account_limit = c.shown_limit;
            snap.account_sent = c.shown_sent;
            if (c.review) snap.gifts = c.gifts;
            snap.settings = c.settings;
            snap.heroes = c.heroes;
        }

        bool settings_changed = false;
        const auto persist_settings = [&]() {
            if (!settings_changed) return;
            std::scoped_lock lock(c.mutex);
            c.settings = std::move(snap.settings);
            SaveSettings(c);
        };

        const auto show = ui->text_wrapped ? ui->text_wrapped : ui->text;
        const auto line = [&](const std::string& text) { show(ui->user, StringView(text)); };
        const auto same = [&] { ui->same_line(ui->user, 0, -1); };
        const auto button = [&](const std::string& text, bool enabled = true) {
            return ui->button_enabled(ui->user, StringView(text), 0, 0, enabled) != 0;
        };
        const auto limit = snap.detected_daily_limit.value_or(snap.settings.manual_daily_limit);
        std::optional<std::uint32_t> available;
        if (snap.account_limit && snap.account_sent)
            available = *snap.account_sent >= *snap.account_limit ? 0 : *snap.account_limit - *snap.account_sent;
        const bool busy = snap.busy || c.start.load();
        auto& selected = snap.settings.heroes;
        if (busy) c.review = false;
        if (c.review) {
            const auto review = PreviewGifts(snap.settings, snap.heroes, snap.gifts, limit, available);
            if (button(c.text.Text("action.back", "Back to selection"))) { c.review = false; return; }
            same();
            if (button(c.text.Text("action.start", "Confirm and send"), review.quantity && !c.stop.load())) {
                c.review = false;
                c.start.store(true);
                return;
            }
            line(Format(c.text, "review.total", "Selected {0} · Recipients {1} · Estimated gifts {2}",
                        {std::to_string(selected.size()), std::to_string(review.recipients), std::to_string(review.quantity)}));
            if (!available) line(c.text.Text("review.unknown", "Account allowance unavailable. Estimates use bag and hero limits only"));
            else line(Format(c.text, "review.account", "Account allowance left today: {0}", {std::to_string(*available)}));
            if (review.missing)
                line(Format(c.text, "review.missing", "Missing heroes: {0}. Refresh the list or change your selection",
                            {std::to_string(review.missing)}));
            if (review.lines.empty()) {
                if ((!available || *available) && review.missing < selected.size())
                    line(c.text.Text("review.none", "No eligible gifts. Check levels, reserves and daily limits"));
                return;
            }
            line(c.text.Text("review.cost", "Sending uses these gifts. The game rechecks availability before each send"));
            constexpr std::size_t size = 12;
            DrawPageControls(ui, c.text, review.lines.size(), size, c.reviewPage, "send");
            const auto reviewEnd = std::min((c.reviewPage + 1) * size, review.lines.size());
            for (auto i = c.reviewPage * size; i < reviewEnd; ++i) {
                const auto& entry = review.lines[i];
                line(Format(c.text, "review.line", "{0} · {1} × {2}",
                     {entry.hero, entry.gift, std::to_string(entry.quantity)}));
            }
            return;
        }
        if (busy) {
            if (button(c.text.Text("action.stop", "Stop"), !c.stop.load())) c.stop.store(true);
        } else if (button(Format(c.text, "action.review", "Review gifts ({0})", {std::to_string(selected.size())}),
                          !selected.empty() && !snap.heroes.empty() && !c.stop.load())) {
            c.review = true;
            c.reviewPage = 0;
            return;
        }
        same();
        if (button(c.text.Text("action.scan", "Refresh"), !busy)) c.scan.store(true);
        if (snap.busy || snap.counters.items_sent || snap.counters.skipped)
            line(Format(c.text, "run.counters", "Sent {0}  Confirmed {1}  Skipped {2}",
                        {std::to_string(snap.counters.items_sent), std::to_string(snap.counters.requests_confirmed),
                         std::to_string(snap.counters.skipped)}));
        line(Format(c.text, "summary.bag", "Bag: {0} gift types, {1} gifts",
                    {std::to_string(snap.gift_types), std::to_string(snap.gift_total)}));
        if (available) line(Format(c.text, "review.account", "Account allowance left today: {0}", {std::to_string(*available)}));
        if (ui->button_selected(ui->user, StringView(c.text.Text("page.heroes", "Recipients")), 0, 0, !c.options, 1)) c.options = false;
        same();
        if (ui->button_selected(ui->user, StringView(c.text.Text("page.policy", "Strategy and reserves")), 0, 0, c.options, 1)) c.options = true;
        ui->separator(ui->user);
        if (c.options) {
            // Strategy selector
            line(c.text.Text("strategy.label", "Strategy"));
            auto strat_btn = [&](Strategy value, const char* key, const char* english) {
                const auto label = c.text.Text(key, english);
                if (ui->button_selected(ui->user, StringView(label), 0, 0, snap.settings.strategy == value, 1) &&
                    snap.settings.strategy != value) {
                    snap.settings.strategy = value;
                    settings_changed = true;
                }
            };
            strat_btn(PreferredOnly, "strategy.preferred_only", "Preferred only");
            ui->same_line(ui->user, 0, -1);
            strat_btn(PreferredFirst, "strategy.preferred_first", "Preferred first");
            ui->same_line(ui->user, 0, -1);
            strat_btn(HighestValue, "strategy.highest_value", "Highest value");

            // Anti-overflow & reserve & daily limit settings
            int anti_overflow = snap.settings.anti_overflow ? 1 : 0;
            if (ui->checkbox(ui->user, StringView(c.text.Text("settings.anti_overflow", "Anti-overflow at max level")), &anti_overflow)) {
                snap.settings.anti_overflow = anti_overflow != 0;
                settings_changed = true;
            }
            if (snap.settings.anti_overflow) {
                int allow_last = snap.settings.allow_last_overflow ? 1 : 0;
                if (ui->checkbox(ui->user, StringView(c.text.Text("settings.allow_last_overflow", "Allow final 1 gift to finish max level")), &allow_last)) {
                    snap.settings.allow_last_overflow = allow_last != 0;
                    settings_changed = true;
                }
            }

            line(c.text.Text("settings.reserve", "Reserve per gift"));
            ui->same_line(ui->user, 0, -1);
            ui->set_next_item_width(ui->user, 185);
            if (ui->input_uint32(ui->user, StringView("##reserve"), &snap.settings.reserve_per_gift, 1, 10)) {
                snap.settings.reserve_per_gift = std::min(snap.settings.reserve_per_gift, kMaxReserve);
                settings_changed = true;
            }

            if (snap.detected_daily_limit) {
                const std::string lim = std::to_string(*snap.detected_daily_limit);
                const std::array<std::string_view, 1> args{lim};
                line(c.text.Format("summary.daily_auto", "Game limit per hero: {0} a day", args));
            } else {
                line(c.text.Text("settings.daily_limit", "Daily limit per hero"));
                ui->same_line(ui->user, 0, -1);
                ui->set_next_item_width(ui->user, 185);
                if (ui->input_uint32(ui->user, StringView("##daily-limit"), &snap.settings.manual_daily_limit, 1, 5)) {
                    snap.settings.manual_daily_limit = std::min(snap.settings.manual_daily_limit, kMaxDailyLimit);
                    settings_changed = true;
                }
                ui->same_line(ui->user, 0, -1);
                if (snap.settings.manual_daily_limit == 0) {
                    line(c.text.Text("summary.daily_unlimited", "No extra limit"));
                } else {
                    const std::string lim = std::to_string(snap.settings.manual_daily_limit);
                    const std::array<std::string_view, 1> args{lim};
                    line(c.text.Format("summary.daily_manual", "Your limit: {0}", args));
                }
            }
            persist_settings();
            return;
        }
        if (snap.heroes.empty()) {
            line(c.text.Text("hero.empty", "Enter the open world and refresh to load your heroes"));
            return;
        }
        if (ui->input_text) {
            ui->set_next_item_width(ui->user, 160);
            if (ui->input_text(ui->user, StringView(c.text.Text("action.search", "Find hero") + "##search"),
                               c.search.data(), c.search.size(), 0)) {
                snap.settings.search = c.search.data();
                c.page = 0;
                settings_changed = true;
            }
        }
        if (!snap.settings.search.empty()) {
            if (ui->input_text) same();
            if (button(c.text.Text("action.reset_search", "Clear search"))) {
                c.search.fill(0);
                snap.settings.search.clear();
                c.page = 0;
                settings_changed = true;
            }
        }
        int only = snap.settings.chosen_only;
        if (ui->checkbox(ui->user, StringView(c.text.Text("settings.selected", "Selected only")), &only)) {
            snap.settings.chosen_only = only != 0;
            c.page = 0;
            settings_changed = true;
        }
        if (button(c.text.Text("action.select_unfinished", "Select all below max"))) {
            selected.clear();
            for (const auto& hero : snap.heroes)
                if (!hero.is_max && selected.size() < kMaxSelectedHeroes) selected.push_back(hero.config_id);
            settings_changed = true;
            c.page = 0;
        }
        same();
        if (button(c.text.Text("action.clear_selection", "Clear all selections"), !selected.empty())) {
            selected.clear();
            settings_changed = true;
        }
        if (selected.size() >= kMaxSelectedHeroes)
            line(Format(c.text, "hero.limit", "Selection limit: {0}. Deselect a hero to add another", {std::to_string(kMaxSelectedHeroes)}));

        const std::set<std::int32_t> chosen(selected.begin(), selected.end());
        std::vector<const HeroSnapshot*> matches;
        for (const auto& hero : snap.heroes) {
            if (snap.settings.chosen_only && !chosen.contains(hero.config_id)) continue;
            if (!snap.settings.search.empty() && hero.name.find(snap.settings.search) == std::string::npos &&
                std::to_string(hero.config_id).find(snap.settings.search) == std::string::npos) continue;
            matches.push_back(&hero);
        }
        if (matches.empty()) line(c.text.Text("hero.no_match", "No matching heroes. Check the name and filter"));
        else if (!snap.settings.search.empty() && !snap.settings.chosen_only) {
            const auto count = std::count_if(matches.begin(), matches.end(), [&](const HeroSnapshot* hero) {
                return !hero->is_max && !chosen.contains(hero->config_id);
            });
            const auto room = kMaxSelectedHeroes - selected.size();
            const auto add = std::min(room, static_cast<std::size_t>(count));
            if (add && button(Format(c.text, "action.add_matches", "Add matches below max ({0})", {std::to_string(add)}))) {
                for (const auto* hero : matches) {
                    if (selected.size() == kMaxSelectedHeroes) break;
                    if (!hero->is_max && !chosen.contains(hero->config_id)) selected.push_back(hero->config_id);
                }
                settings_changed = true;
            }
        }
        constexpr std::size_t pageSize = 12;
        DrawPageControls(ui, c.text, matches.size(), pageSize, c.page, "heroes");
        const auto first = c.page * pageSize;
        const auto last = std::min(first + pageSize, matches.size());
        const bool scroll = last - first > 3;
        if (!scroll || BeginResponsiveList(ui, "auto-gift.heroes", 0)) {
            for (auto i = first; i < last; ++i) {
                const auto& hero = *matches[i];
                int checked = chosen.contains(hero.config_id);
                if (ui->checkbox(ui->user, StringView(hero.name + "##hero-" + std::to_string(hero.config_id)), &checked)) {
                    if (checked && selected.size() < kMaxSelectedHeroes) selected.push_back(hero.config_id);
                    else if (!checked) std::erase(selected, hero.config_id);
                    settings_changed = true;
                }
                const auto level = std::to_string(hero.level), sent = std::to_string(hero.daily_sent);
                const auto maximum = snap.max_level > 0 ? std::to_string(snap.max_level) : c.text.Text("hero.unknown", "Unknown");
                auto details = limit ? Format(c.text, "hero.row", "Lv.{0}/{1}  Today {2}/{3}", {level, maximum, sent, std::to_string(limit)})
                                     : Format(c.text, "hero.row_unlimited", "Lv.{0}/{1}  Today {2}", {level, maximum, sent});
                if (hero.is_max) details += " · " + c.text.Text("hero.max", "Max");
                else if (hero.remaining_exp > 0)
                    details += " · " + Format(c.text, "hero.need_exp", "Need {0} to reach max", {std::to_string(hero.remaining_exp)});
                line(details);
            }
        }
        if (scroll) ui->end_child(ui->user);
        persist_settings();
    } catch (...) {}
}

CabbirdStatusV1 CABBIRD_CALL Load(const CabbirdHostApiV1* host, void** output) noexcept {
    if (!host || !output) return Status(CABBIRD_STATUS_V1_INVALID_ARGUMENT);
    *output = nullptr;
    try {
        auto c = std::make_unique<Context>(host);
        c->core = Query<CabbirdCoreServiceV1>(host, CABBIRD_CORE_SERVICE_V1_ID);
        c->ui = Query<CabbirdUiServiceV1>(host, CABBIRD_UI_SERVICE_V1_ID);
        c->windows = Query<CabbirdWindowServiceV1>(host, CABBIRD_WINDOW_SERVICE_V1_ID);
        const auto runtime = Host(host).Query<CabbirdIl2CppServiceV2>(CABBIRD_IL2CPP_SERVICE_V2_ID, 2);
        if (runtime && runtime->struct_size >= sizeof(CabbirdIl2CppServiceV2)) c->il2cpp = runtime.get();
        if (!c->core || !c->ui || !c->ui->text || !c->ui->button || !c->ui->button_enabled || !c->ui->button_selected ||
            !c->ui->checkbox || !c->ui->input_uint32 || !c->ui->set_next_item_width || !c->ui->same_line ||
            !c->ui->separator || !c->ui->begin_child || !c->ui->end_child ||
            !c->windows || !c->windows->register_window || !c->windows->release_window || !c->windows->begin ||
            !c->windows->end || !c->windows->state || !c->il2cpp || !c->il2cpp->with_runtime_v2) {
            return Status(CABBIRD_STATUS_V1_UNAVAILABLE);
        }
        const auto config_status = c->config.Bind(host, "auto-gift-settings", Schema());
        if (!Succeeded(config_status)) return config_status;
        try {
            if (const auto value = c->config.Read()) {
                auto saved = value->get<Settings>();
                std::erase_if(saved.heroes, [](std::int32_t id) { return id <= 0; });
                std::sort(saved.heroes.begin(), saved.heroes.end());
                saved.heroes.erase(std::unique(saved.heroes.begin(), saved.heroes.end()), saved.heroes.end());
                if (saved.strategy >= PreferredOnly && saved.strategy <= HighestValue &&
                    saved.reserve_per_gift <= kMaxReserve && saved.manual_daily_limit <= kMaxDailyLimit &&
                    saved.heroes.size() <= kMaxSelectedHeroes && saved.search.size() < c->search.size()) {
                    c->settings = std::move(saved);
                    std::copy(c->settings.search.begin(), c->settings.search.end(), c->search.begin());
                }
            }
        } catch (const std::exception& error) {
            Log(*c, std::string("saved settings ignored: ") + error.what());
        }
        *output = c.release();
        return Ok();
    } catch (...) {
        return Status(CABBIRD_STATUS_V1_FAILED);
    }
}

CabbirdStatusV1 CABBIRD_CALL Start(void* raw) noexcept {
    auto& c = *static_cast<Context*>(raw);
    try {
        const auto title = c.text.Text("window.title", "Auto Gift");
        CabbirdWindowSpecV1 spec{};
        spec.struct_size = sizeof(spec);
        spec.id = StringView("auto-gift");
        spec.title = StringView(title);
        spec.initial_width = 520;
        spec.initial_height = 560;
        spec.minimum_width = 340;
        spec.minimum_height = 280;
        spec.maximum_width = 8192;
        spec.maximum_height = 8192;
        spec.default_open = 1;
        const auto status = c.windows->register_window(c.windows->user, &spec, &c.window);
        if (Succeeded(status)) {
            c.scan.store(true);
            c.running.store(true);
        }
        return status;
    } catch (...) {
        return Status(CABBIRD_STATUS_V1_FAILED);
    }
}

CabbirdStatusV1 CABBIRD_CALL Stop(void* raw, std::uint32_t) noexcept {
    auto& c = *static_cast<Context*>(raw);
    try {
        c.running.store(false);
        c.start.store(false);
        c.stop.store(false);
        c.active_run.store(false);
        c.run = {};
        {
            std::scoped_lock lock(c.mutex);
            c.sending = false;
        }
        const bool saved = c.config.Stop();
        auto result = saved ? Ok() : Status(CABBIRD_STATUS_V1_FAILED);
        if (c.window.id) {
            const auto status = c.windows->release_window(c.windows->user, c.window);
            if (Succeeded(status) || status.code == CABBIRD_STATUS_V1_NOT_FOUND) c.window = {};
            else if (Succeeded(result)) result = status;
        }
        return result;
    } catch (...) {
        return Status(CABBIRD_STATUS_V1_FAILED);
    }
}

void CABBIRD_CALL Unload(void* raw) noexcept {
    try {
        delete static_cast<Context*>(raw);
    } catch (...) {}
}
} // namespace

CABBIRD_SDK_EXPORT CabbirdStatusV1 CABBIRD_CALL CabbirdPluginEntryV1(CabbirdPluginDescriptorV1* d) {
    if (!d || d->struct_size < sizeof(*d) || d->api_major != CABBIRD_PLUGIN_API_V1_MAJOR)
        return Status(CABBIRD_STATUS_V1_INVALID_ARGUMENT);
    *d = {sizeof(*d), CABBIRD_PLUGIN_API_V1_MAJOR, CABBIRD_PLUGIN_API_V1_MINOR,
        StringView("cabbird.auto-gift"), StringView("Auto Gift"),
        StringView("Cabbird / mowuwuwu / CarolBicsi"), StringView("1.0.4"),
        Load, Start, Stop, Unload, Update, Draw};
    cabbird::plugins::usage::Attach(*d);
    return Ok();
}
