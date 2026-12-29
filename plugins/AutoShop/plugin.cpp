// Automatic purchasing from NPC shops (home coin, Shining Treasures, and Uni).
// Catalog: the game's C# configuration tables (shop groups, shops, goods).
// Purchasing: the game's own Lua shop store, exactly as the shop page sends it
// (CSProtoShopBuyItems with one goods line per request). Game objects are only
// touched inside the Game runtime callback; Render reads a locked snapshot.
#include "../shared/activity_provider.hpp"
#include "cabbird/plugin_support/automation.hpp"
#include "cabbird/plugin_support/page_controls.hpp"
#include "cabbird/plugin_support/responsive_list.hpp"
#include "cabbird/plugin_support/xlua_values.hpp"
#include "cabbird/sdk/cpp.hpp"

#include <algorithm>
#include <array>
#include <atomic>
#include <chrono>
#include <cmath>
#include <deque>
#include <map>
#include <memory>
#include <mutex>
#include <optional>
#include <set>
#include <string>
#include <vector>

namespace {
using namespace cabbird::sdk;
using namespace cabbird::plugins;
using Object = native::Object;
using Clock = std::chrono::steady_clock;

// Game currency ids (TDCurrency rows) that select the three shop tabs.
constexpr std::int32_t kHomeCoin = 103;  // home shop coin
constexpr std::int32_t kUni = 2;         // Uni
constexpr std::int32_t kCurrencyCost = 10; // TDGoods.costId entry type for currencies
constexpr std::int32_t kNpcShopType = 2;   // TDShopGroup.shopType of NPC shops
constexpr std::int32_t kTreasureShopType = 6; // TDShopGroup.shopType of Shining Treasures
constexpr auto kReplyTimeout = std::chrono::seconds(6);
constexpr auto kTick = std::chrono::milliseconds(200);
constexpr auto kBalanceRefresh = std::chrono::seconds(1);
constexpr auto kDrawnRecently = std::chrono::seconds(2);  // window counts as visible
constexpr std::size_t kMaxSelected = 2000;
constexpr std::size_t kMaxTableRows = 100000;
constexpr std::uint32_t kDefaultKeep = 10000;
constexpr std::uint32_t kMaxKeep = 2000000000;

enum Tab : int { Home = 0, Uni = 1, Treasure = 2 };
constexpr std::int32_t Currency(Tab tab) { return tab == Uni ? kUni : kHomeCoin; }

struct Goods final {
    std::int32_t id{}, price{}, currency{}, limit{};
    std::string name, limit_label;
    int discount{};
    std::int64_t reference{};
};
// JP TDGoods uses basis points. Superscript 102 is the reduction badge.
// Never substitute a reconstructed list price for the purchase cost.
void SetDiscount(Goods& goods, int basisPoints, std::string_view badge, std::string_view amount) {
    if (badge != "102" || basisPoints <= 0 || basisPoints > 10000 || basisPoints % 100 != 0 ||
        amount != std::to_string(basisPoints / 100)) return;
    goods.discount = basisPoints / 100;
    const auto scaled = static_cast<std::int64_t>(goods.price) * 100;
    const int remaining = 100 - goods.discount;
    if (remaining > 0 && scaled % remaining == 0) goods.reference = scaled / remaining;
}
struct Shop final { std::int32_t id{}; Tab tab{}; std::string name; std::vector<Goods> goods; };

struct Settings final {
    int tab{Home};
    std::vector<std::int32_t> goods;
    std::uint32_t keep_home{kDefaultKeep}, keep_uni{kDefaultKeep};  // currency reserve per tab
    std::array<bool, 3> login_shops{};
    bool BuyOnLogin() const { return std::ranges::any_of(login_shops, [](bool on) { return on; }); }
    std::string search;
    bool chosen_only{};
    bool operator==(const Settings&) const = default;
};
NLOHMANN_DEFINE_TYPE_NON_INTRUSIVE_WITH_DEFAULT(Settings, tab, goods, keep_home, keep_uni, login_shops, search, chosen_only)
Json Schema() {
    return ObjectSchema({{"tab", {{"type", "integer"}, {"minimum", 0}, {"maximum", 2}}},
        {"login_shops", {{"type", "array"}, {"minItems", 3}, {"maxItems", 3}, {"items", {{"type", "boolean"}}}}},
        {"search", {{"type", "string"}, {"maxLength", 95}}}, {"chosen_only", {{"type", "boolean"}}},
        {"goods", {{"type", "array"}, {"maxItems", kMaxSelected}, {"uniqueItems", true},
            {"items", {{"type", "integer"}, {"minimum", 1}}}}},
        {"keep_home", {{"type", "integer"}, {"minimum", 0}, {"maximum", kMaxKeep}}},
        {"keep_uni", {{"type", "integer"}, {"minimum", 0}, {"maximum", kMaxKeep}}}});
}

struct Job final { std::int32_t shop{}, goods{}, price{}, currency{}, limit{}; Tab tab{}; };

// Game-thread run state.
struct Run final {
    bool automatic{};
    std::deque<Job> jobs;
    std::set<std::int32_t> listed;
    enum class Wait { None, List, Purchase } wait{Wait::None};
    double stock_before{};
    std::optional<double> balance_after;  // expected balance once the in-flight purchase lands
    // Per currency: the balance may sync after the stock, so a confirmed purchase caps it.
    std::map<std::int32_t, double> balance_cap;
    Clock::time_point deadline{};
    Clock::time_point sent_at{}, began_at{};  // log timing only
};

struct Counters final { std::uint32_t purchased{}, pending{}, skipped{}; };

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
    std::atomic<bool> running{}, start{}, stop{}, scan{true};
    std::atomic<Clock::rep> drawn_at{};  // last Draw, steady clock ticks
    std::mutex mutex;  // guards everything below
    Settings settings;
    std::vector<Shop> catalog;
    std::array<char, 96> search{};
    std::size_t page{}, reviewPage{};
    bool review{}, clearMissing{};
    bool buying{};
    bool login_handled{};
    Clock::time_point next_login_check{};
    Counters counters;
    std::array<std::string, 3> currency_names;          // per Tab, from TDCurrencyTable
    std::array<std::optional<double>, 3> balances;      // per Tab, from the Lua player store
    // Game thread only.
    Run run;
    Clock::time_point next_tick{}, next_balance{};
    // A purchase whose reply is pending may still land after a stop; a new run waits until its deadline.
    Clock::time_point settle_until{};
    bool start_deferred_logged{};
    std::string last_diagnostic;
};

void Log(Context& c, std::string_view detail, CabbirdCoreLogLevelV1 level = CABBIRD_CORE_LOG_LEVEL_V1_WARNING) noexcept {
    try {
        if (c.core && c.core->log)
            c.core->log(c.core->user, level, StringView(std::string("AutoShop: ").append(detail)));
    } catch (...) {}
}
void Info(Context& c, std::string_view detail) noexcept { Log(c, detail, CABBIRD_CORE_LOG_LEVEL_V1_INFO); }
std::string Ms(Clock::duration elapsed) {
    return std::to_string(std::chrono::duration_cast<std::chrono::milliseconds>(elapsed).count()) + " ms";
}
std::string Num(double value) { return std::to_string(static_cast<std::int64_t>(value)); }
void Diagnostic(Context& c, std::string_view detail) noexcept {
    try { if (detail != c.last_diagnostic) { c.last_diagnostic.assign(detail); Log(c, detail); } } catch (...) {}
}

// ---- C# configuration tables --------------------------------------------------------------
class Tables final {
public:
    explicit Tables(native::Runtime& runtime) : r(runtime) {}
    // Keys of a configuration table. TDShopGroupTable.GetAllShopGroupIds returns an empty cached list in
    // the live game, so the ids come from the table's own key enumerator.
    std::vector<std::int32_t> Keys(std::string_view table) {
        bool create = false;
        auto* instance = r.Invoke(r.Method(table, "GetInstance", "@ref", {"System.Boolean"}, true), nullptr, {&create});
        native::Require(instance != nullptr, "Configuration table is not loaded");
        auto* keys = r.Invoke(r.Method(Class(instance), "GetKeysEnumerator", "@value"), instance);
        native::Require(keys != nullptr, "Configuration table key enumerator is unavailable");
        const auto* next = r.Method(Class(keys), "MoveNext", "System.Boolean");
        const auto* current = r.Method(Class(keys), "get_Current", "System.Int32");
        std::vector<std::int32_t> ids;
        while (ids.size() < kMaxTableRows && r.Value<bool>(r.Invoke(next, keys)))
            ids.push_back(r.Value<std::int32_t>(r.Invoke(current, keys)));
        return ids;
    }
    Object* Row(std::string_view table, std::int32_t id) {
        const auto* get = r.Method(table, "GetData", "@value", {"System.Int32", "System.Boolean"}, true);
        bool create = false;
        return r.Invoke(get, nullptr, {&id, &create});
    }
    std::int32_t Int(Object* row, std::string_view getter) { return r.Value<std::int32_t>(r.Invoke(Getter(row, getter, "System.Int32"), row)); }
    void Discount(Object* row, Goods& goods) {
        const auto rate = Int(row, "get_specialPrice");
        if (rate <= 0) return;
        const auto tips = r.Items(r.Invoke(Getter(row, "get_specialTips", "System.Collections.Generic.List<System.String>"), row));
        if (tips.size() == 2 && tips[0] && tips[1])
            SetDiscount(goods, rate, r.View().ReadString(tips[0]).value_or(""), r.View().ReadString(tips[1]).value_or(""));
    }
    bool Bool(Object* row, std::string_view getter) { return r.Value<bool>(r.Invoke(Getter(row, getter, "System.Boolean"), row)); }
    std::vector<std::int32_t> Ints(Object* row, std::string_view getter) { return r.Ints(r.Invoke(Getter(row, getter, "@ref"), row)); }
    std::vector<std::vector<std::int32_t>> Pairs(Object* row, std::string_view getter) {
        std::vector<std::vector<std::int32_t>> result;
        for (auto* inner : r.Items(r.Invoke(Getter(row, getter, "@ref"), row))) result.push_back(r.Ints(inner));
        return result;
    }
    std::string Lang(Object* row, std::string_view getter) {
        auto* lang = r.Invoke(Getter(row, getter, "@ref"), row);
        if (!lang) return {};
        auto* value = r.Invoke(r.Method(r.Api().v1.il2cpp_object_get_class(lang), "get_value", "System.String"), lang);
        return value ? r.View().ReadString(value).value_or(std::string{}) : std::string{};
    }
private:
    native::ClassInfo* Class(Object* object) { return r.Api().v1.il2cpp_object_get_class(object); }
    const native::MethodInfo* Getter(Object* row, std::string_view name, std::string_view result) {
        native::Require(row != nullptr, "Configuration row is missing");
        return r.Method(r.Api().v1.il2cpp_object_get_class(row), name, result);
    }
    native::Runtime& r;
};

// Row counts at each filter stage, logged after every scan.
struct CatalogStats final { std::size_t groups{}, npc_groups{}, shops{}, goods{}, kept{}; };

std::vector<Shop> LoadCatalog(native::Runtime& runtime, CatalogStats& stats) {
    Tables t(runtime);
    std::vector<Shop> shops;
    std::set<std::int32_t> seen_shops;
    const auto group_ids = t.Keys("Azur.Gameplay.Table.TDShopGroupTable");
    stats.groups = group_ids.size();
    for (const auto group_id : group_ids) {
        auto* group = t.Row("Azur.Gameplay.Table.TDShopGroupTable", group_id);
        const auto shop_type = t.Int(group, "get_shopType");
        if (t.Bool(group, "get_isMall") || (shop_type != kNpcShopType && shop_type != kTreasureShopType)) continue;
        ++stats.npc_groups;
        for (const auto shop_id : t.Ints(group, "get_shopList")) {
            if (!seen_shops.insert(shop_id).second) continue;
            ++stats.shops;
            auto* shop = t.Row("Azur.Gameplay.Table.TDShopTable", shop_id);
            if (!shop) continue;  // dangling id in the group's shop list
            const auto name = t.Lang(shop, "get_shopName");
            Shop home{shop_id, Home, name, {}}, uni{shop_id, Uni, name, {}}, treasure{shop_id, Treasure, name, {}};
            std::set<std::int32_t> seen_goods;
            for (const auto goods_id : t.Ints(shop, "get_goodsList")) {
                if (!seen_goods.insert(goods_id).second) continue;
                auto* goods = t.Row("Azur.Gameplay.Table.TDGoodsTable", goods_id);
                ++stats.goods;
                if (!goods || t.Bool(goods, "get_isDelete")) continue;
                const auto cost = t.Pairs(goods, "get_costId");
                // Only a single plain currency cost is purchasable here; item exchanges are excluded.
                if (cost.size() != 1 || cost[0].size() != 3 || cost[0][0] != kCurrencyCost || cost[0][2] < 0) continue;
                const auto limit = t.Int(goods, "get_goodsNum");
                if (limit <= 0) continue;
                Goods entry{goods_id, cost[0][2], cost[0][1], limit, t.Lang(goods, "get_goodsName"), {}};
                t.Discount(goods, entry);
                entry.limit_label = t.Lang(goods, "get_limitTxt");
                if (const auto placeholder = entry.limit_label.find("{0}"); placeholder != std::string::npos)
                    entry.limit_label.replace(placeholder, 3, std::to_string(limit));
                if (entry.currency == kHomeCoin) {
                    if (shop_type == kTreasureShopType) treasure.goods.push_back(std::move(entry));
                    else home.goods.push_back(std::move(entry));
                    ++stats.kept;
                } else if (entry.currency == kUni && shop_type == kNpcShopType) {
                    uni.goods.push_back(std::move(entry)); ++stats.kept;
                }
            }
            if (!home.goods.empty()) shops.push_back(std::move(home));
            if (!uni.goods.empty()) shops.push_back(std::move(uni));
            if (!treasure.goods.empty()) shops.push_back(std::move(treasure));
        }
    }
    return shops;
}

// ---- Lua shop store -----------------------------------------------------------------------
class Store final {
public:
    explicit Store(xlua::Values& values) : v(values) {
        auto* stores = v.Get(v.GetGlobal("L_StoreManager"), "_stores");
        shop_ = v.Get(stores, "L_ShopStore");
        player_ = v.Get(stores, "L_PlayerStore");
        native::Require(v.IsTable(shop_) && v.IsTable(player_), "Game shop or player store is unavailable");
    }
    bool Cached(std::int32_t shop) { return v.Get(v.Path(shop_, {"data", "shopList"}), v.Box<std::int32_t>(shop)) != nullptr; }
    void List(std::int32_t shop) { v.CallMethod(shop_, "req_listShopItems", {v.Box<std::int32_t>(shop)}); }
    std::optional<double> Stock(std::int32_t shop, std::int32_t goods) {
        const auto result = v.CallMethod(shop_, "getStock", {v.Box<std::int32_t>(shop), v.Box<std::int32_t>(goods)});
        if (result.empty() || !result.front()) return {};
        const auto remaining = First(result);
        if (remaining < 0) return {};
        return remaining;
    }
    double Balance(std::int32_t currency, bool require_ready = false) {
        const auto result = v.CallMethod(player_, "getCurrencyNum", {v.Box<std::int32_t>(currency)});
        if (require_ready)
            native::Require(!result.empty() && result.front(), "Waiting for player currency");
        return First(result);
    }
    void Purchase(std::int32_t shop, std::int32_t goods, std::int32_t times) {
        auto* line = v.NewTable();
        v.Set(line, "goods_id", v.Box<std::int32_t>(goods));
        v.Set(line, "slot_id", v.Box<std::int32_t>(goods));  // the shop slot id is the goods id
        v.Set(line, "times", v.Box<std::int32_t>(times));
        auto* items = v.NewTable();
        v.Set(items, v.Box<std::int32_t>(1), line);
        auto* param = v.NewTable();
        v.Set(param, "shop_id", v.Box<std::int32_t>(shop));
        v.Set(param, "items", items);
        v.Set(param, "sign", v.Box<std::int32_t>(0));
        v.CallMethod(shop_, "req_purchaseShopItem", {param});
    }
private:
    double First(const std::vector<Object*>& values) {
        const double value = values.empty() || !values.front() ? 0.0 : v.Number(values.front());
        native::Require(std::isfinite(value), "Game returned a non-finite number");
        return value;
    }
    xlua::Values& v;
    Object* shop_{};
    Object* player_{};
};

void ReportLoginOptions(const Settings& settings) noexcept {
    cabbird::plugins::usage::EnabledMask(14,
        (settings.login_shops[Home] ? 2 : 0) | (settings.login_shops[Uni] ? 4 : 0) |
        (settings.login_shops[Treasure] ? 8 : 0));
}

void Resolve(Context& c, bool purchased) {
    std::scoped_lock lock(c.mutex);
    if (purchased) ++c.counters.purchased; else ++c.counters.skipped;
    if (c.counters.pending) --c.counters.pending;
}
bool Visible(const Context& c, Clock::time_point now) {
    return now - Clock::time_point(Clock::duration(c.drawn_at.load())) < kDrawnRecently;
}
void Skip(Context& c, const Job& job, std::string_view reason) {
    Log(c, "skipped goods " + std::to_string(job.goods) + " in shop " + std::to_string(job.shop) + ": " + std::string(reason),
        CABBIRD_CORE_LOG_LEVEL_V1_INFO);
    Resolve(c, false);
}
void LowerCap(Run& run, std::int32_t currency) {
    if (!run.balance_after) return;
    const auto [cap, inserted] = run.balance_cap.try_emplace(currency, *run.balance_after);
    if (!inserted) cap->second = std::min(cap->second, *run.balance_after);
}
void Finish(Context& c, std::string_view reason) {
    const auto began = c.run.began_at;
    c.run = {};
    Counters counters;
    {
        std::scoped_lock lock(c.mutex);
        if (!c.buying) return;  // idle failures and plugin Stop end no run
        counters = c.counters;
        c.buying = false;
        c.counters.pending = 0;
    }
    try {
        Info(c, "run ended (" + std::string(reason) + "): purchased " + std::to_string(counters.purchased) + " skipped " +
            std::to_string(counters.skipped) + " unprocessed " + std::to_string(counters.pending) + " in " + Ms(Clock::now() - began));
    } catch (...) {}
}

bool LoginCheckDue(const Context& c, Clock::time_point now) {
    return c.settings.BuyOnLogin() && !c.buying && !c.start.load() && now >= c.settle_until &&
        now >= c.next_login_check;
}

enum class PlayerState { Unknown, Offline, Ready };

PlayerState ReadPlayerState(xlua::Values& values) {
    auto* stores = values.Get(values.GetGlobal("L_StoreManager"), "_stores");
    if (!values.IsTable(stores)) return PlayerState::Unknown;
    auto* player = values.Get(stores, "L_PlayerStore");
    if (!player) return PlayerState::Offline;
    const auto info = values.CallMethod(player, "getPlayerBaseInfo");
    if (info.empty() || !info.front()) return PlayerState::Offline;
    if (!values.IsTable(info.front()) || !values.Get(info.front(), "home_lv")) return PlayerState::Unknown;
    return PlayerState::Ready;
}

bool ShouldStartOnLogin(Context& c, PlayerState state) {
    std::scoped_lock lock(c.mutex);
    // Missing scene objects, a Lua error or a shop refresh alone never rearm purchases.
    if (state == PlayerState::Offline) c.login_handled = false;
    if (state != PlayerState::Ready) return false;
    if (c.settings.goods.empty()) c.login_handled = true;
    return c.settings.BuyOnLogin() && !c.login_handled && !c.catalog.empty();
}

void BeginRun(Context& c, bool automatic = false) {
    std::vector<Job> jobs;
    {
        std::scoped_lock lock(c.mutex);
        // Consume the queued start and publish the active run under the same UI lock.
        if (!automatic) c.start.store(false);
        if (c.stop.load() || c.buying) return;
        if (automatic && (!c.settings.BuyOnLogin() || c.login_handled || c.start.load())) return;
        c.login_handled = true;
        const std::set<std::int32_t> selected(c.settings.goods.begin(), c.settings.goods.end());
        for (const auto& shop : c.catalog)
            for (const auto& goods : shop.goods)
                if ((!automatic || c.settings.login_shops[shop.tab]) && selected.contains(goods.id))
                    jobs.push_back({shop.id, goods.id, goods.price, goods.currency, goods.limit, shop.tab});
        c.counters = {0, static_cast<std::uint32_t>(jobs.size()), 0};
        c.buying = !jobs.empty();
    }
    c.run = {};
    c.run.automatic = automatic;
    c.run.jobs.assign(jobs.begin(), jobs.end());
    if (!jobs.empty()) c.run.began_at = Clock::now();
    std::uint32_t keep_home{}, keep_uni{};
    { std::scoped_lock lock(c.mutex); keep_home = c.settings.keep_home; keep_uni = c.settings.keep_uni; }
    Info(c, "run started: jobs " + std::to_string(jobs.size()) + " keep_home " + std::to_string(keep_home) + " keep_uni " +
        std::to_string(keep_uni));
}

// One step of the purchase loop; at most one request is in flight.
void Step(Context& c, Store& store, Clock::time_point now) {
    auto& run = c.run;
    if (run.wait == Run::Wait::Purchase) {
        const auto& job = run.jobs.front();
        // Missing stock is not a receipt. Keep the original deadline and balance cap.
        if (const auto after = store.Stock(job.shop, job.goods); after && *after < run.stock_before) {
            Info(c, "purchased goods " + std::to_string(job.goods) + " in shop " + std::to_string(job.shop) + ": stock " +
                Num(run.stock_before) + " -> " + Num(*after) + " after " + Ms(now - run.sent_at));
            LowerCap(run, job.currency);
            c.settle_until = {};
            cabbird::plugins::usage::Used(run.automatic ? static_cast<std::uint16_t>(2u << job.tab) : 1);
            run.wait = Run::Wait::None; run.jobs.pop_front(); Resolve(c, true);
            return;
        }
        if (now < run.deadline) return;
        LowerCap(run, job.currency);  // the request may still land later
        const auto skipped = job;
        run.wait = Run::Wait::None; run.jobs.pop_front();
        Skip(c, skipped, "purchase not confirmed within the reply timeout");
        return;
    }
    if (run.jobs.empty()) { Finish(c, "completed"); return; }
    const auto job = run.jobs.front();
    if (!store.Cached(job.shop)) {
        if (run.wait == Run::Wait::List && now >= run.deadline) {
            run.wait = Run::Wait::None;
            while (!run.jobs.empty() && run.jobs.front().shop == job.shop) {
                const auto skipped = run.jobs.front();
                run.jobs.pop_front();
                Skip(c, skipped, "shop stock did not arrive");
            }
            return;
        }
        if (run.wait == Run::Wait::List) return;
        if (!run.listed.insert(job.shop).second) {  // listed earlier in this run but evicted since
            run.jobs.pop_front(); Skip(c, job, "shop stock is no longer cached"); return;
        }
        store.List(job.shop);
        Info(c, "requested stock of shop " + std::to_string(job.shop));
        run.wait = Run::Wait::List; run.deadline = now + kReplyTimeout; run.sent_at = now;
        return;
    }
    if (run.wait == Run::Wait::List) Info(c, "stock of shop " + std::to_string(job.shop) + " arrived after " + Ms(now - run.sent_at));
    run.wait = Run::Wait::None;
    double keep{};
    bool selected{};
    {
        std::scoped_lock lock(c.mutex);  // edits made during the run apply from the next goods
        selected = (!run.automatic || c.settings.login_shops[job.tab]) &&
            std::find(c.settings.goods.begin(), c.settings.goods.end(), job.goods) != c.settings.goods.end();
        keep = static_cast<double>(job.tab == Uni ? c.settings.keep_uni : c.settings.keep_home);
    }
    if (!selected) { run.jobs.pop_front(); Skip(c, job, "unticked during the run"); return; }
    const auto available = store.Stock(job.shop, job.goods);
    if (!available) { run.jobs.pop_front(); Skip(c, job, "stock unavailable"); return; }
    const double stock = std::min(*available, static_cast<double>(job.limit));
    if (stock < 1) { run.jobs.pop_front(); Skip(c, job, "sold out or not restocked yet, stock " + Num(stock)); return; }
    run.balance_after.reset();
    auto times = static_cast<std::int32_t>(stock);
    std::string funds = "free";
    if (job.price != 0) {
        double balance = store.Balance(job.currency);
        funds = "balance " + Num(balance);
        if (const auto cap = run.balance_cap.find(job.currency); cap != run.balance_cap.end()) {
            funds += " cap " + Num(cap->second);
            balance = std::min(balance, cap->second);
        }
        funds += " keep " + Num(keep) + " price " + std::to_string(job.price);
        times = static_cast<std::int32_t>(std::min(stock, std::floor(std::max(0.0, balance - keep) / job.price)));
        if (times < 1) { run.jobs.pop_front(); Skip(c, job, "not enough currency above the reserve, " + funds); return; }
        run.balance_after = balance - static_cast<double>(times) * job.price;
    }
    if (c.stop.load()) return;
    run.stock_before = *available;
    run.wait = Run::Wait::Purchase; run.sent_at = now; run.deadline = c.settle_until = now + kReplyTimeout;
    store.Purchase(job.shop, job.goods, times);
    Info(c, "purchase sent: goods " + std::to_string(job.goods) + " in shop " + std::to_string(job.shop) + " times " +
        std::to_string(times) + " stock " + Num(run.stock_before) + " limit " + std::to_string(job.limit) + " " + funds);
}

CabbirdStatusV1 CABBIRD_CALL GameTick(void* raw, const CabbirdIl2CppApiV2* api) noexcept {
    auto& c = *static_cast<Context*>(raw);
    try {
        if (c.stop.exchange(false)) {
            {
                std::scoped_lock lock(c.mutex);
                c.start.store(false);
                c.login_handled = true;
            }
            Finish(c, "stopped");
            return Ok();
        }
        if (!api) return Status(CABBIRD_STATUS_V1_UNAVAILABLE);
        native::Runtime runtime(*api, &c.metadata);
        const auto now = Clock::now();
        bool check_login;
        bool retry_catalog;
        {
            std::scoped_lock lock(c.mutex);
            check_login = LoginCheckDue(c, now);
            retry_catalog = check_login && !c.login_handled && c.catalog.empty();
            if (check_login)
                c.next_login_check = now + std::chrono::seconds(c.login_handled ? 1 : 5);
        }
        if (c.scan.load() || retry_catalog) {
            // Before the player store is ready, reading TDShopGroupTable can cache an
            // empty table and also blank the game's shop page. Keep the scan pending.
            bool ready{};
            try {
                xlua::Values probe(runtime);
                ready = ReadPlayerState(probe) == PlayerState::Ready;
            } catch (...) {}
            if (!ready) return Ok();
            c.scan.exchange(false);
            CatalogStats stats;
            auto catalog = LoadCatalog(runtime, stats);
            Tables tables(runtime);
            std::array<std::string, 3> names;
            for (const auto tab : {Home, Uni, Treasure})  // a missing row leaves the name empty; the label then shows the balance alone
                if (auto* row = tables.Row("Azur.Gameplay.Table.TDCurrencyTable", Currency(tab))) names[tab] = tables.Lang(row, "get_name");
            Log(c, "catalog groups=" + std::to_string(stats.groups) + " npc_groups=" + std::to_string(stats.npc_groups) +
                " shops=" + std::to_string(stats.shops) + " goods=" + std::to_string(stats.goods) +
                " kept=" + std::to_string(stats.kept), CABBIRD_CORE_LOG_LEVEL_V1_INFO);
            std::scoped_lock lock(c.mutex);
            c.catalog = std::move(catalog);
            c.currency_names = std::move(names);
        }
        if (c.start.load() && now < c.settle_until) {
            if (!c.start_deferred_logged) Info(c, "start waits " + Ms(c.settle_until - now) + " for the unconfirmed purchase");
            c.start_deferred_logged = true;
        } else {
            c.start_deferred_logged = false;
            if (c.start.load()) BeginRun(c);
        }
        bool buying;
        { std::scoped_lock lock(c.mutex); buying = c.buying; }
        const bool refresh = now >= c.next_balance && (buying || Visible(c, now));
        if (!buying && !refresh && !check_login) return Ok();
        if (refresh) c.next_balance = now + kBalanceRefresh;  // before game access, which may be unavailable during loading
        xlua::Values values(runtime);
        const bool auto_start = check_login && !buying && ShouldStartOnLogin(c, ReadPlayerState(values));
        if (!buying && !refresh && !auto_start) return Ok();
        Store store(values);
        if (refresh || auto_start) {
            const auto home_balance = store.Balance(Currency(Home), auto_start);
            const std::array<std::optional<double>, 3> balances{
                home_balance, store.Balance(Currency(Uni), auto_start), home_balance};
            std::scoped_lock lock(c.mutex);
            c.balances = balances;
        }
        if (auto_start) BeginRun(c, true);
        if (buying && !c.stop.load()) Step(c, store, now);
        return Ok();
    } catch (const std::exception& error) {
        Diagnostic(c, error.what());
        Finish(c, "error");
        return Status(CABBIRD_STATUS_V1_FAILED);
    } catch (...) {
        Diagnostic(c, "Game update failed");
        Finish(c, "error");
        return Status(CABBIRD_STATUS_V1_FAILED);
    }
}

void CABBIRD_CALL Update(void* raw, double) noexcept {
    try {
        auto& c = *static_cast<Context*>(raw);
        if (!c.running.load()) return;
        const auto now = Clock::now();
        if (now < c.next_tick) return;
        c.next_tick = now + kTick;
        bool idle;
        {
            std::scoped_lock lock(c.mutex);
            idle = !c.buying && !LoginCheckDue(c, now);
        }
        const bool balance_due = now >= c.next_balance && Visible(c, now);
        if (idle && !c.start.load() && !c.stop.load() && !c.scan.load() && !balance_due) return;
        static_cast<void>(c.il2cpp->with_runtime_v2(c.il2cpp->user, GameTick, &c));
    } catch (...) {}
}

void SaveSettings(Context& c) {
    if (!c.config.Queue(Json(c.settings))) Log(c, "settings could not be queued for saving");
}

void CABBIRD_CALL Draw(void* raw, const CabbirdUiServiceV1*) noexcept {
    try {
        auto& c = *static_cast<Context*>(raw);
        if (!c.window.id) return;
        const automation::WindowFrame frame(c.windows, c.window);
        if (!frame) return;
        c.drawn_at.store(Clock::now().time_since_epoch().count());
        const auto* ui = c.ui;
        std::scoped_lock lock(c.mutex);
        const auto show = ui->text_wrapped ? ui->text_wrapped : ui->text;
        const auto line = [&](const std::string& s) { show(ui->user, StringView(s)); };
        const auto button = [&](const std::string& label, bool enabled = true) {
            return ui->button_enabled(ui->user, StringView(label), 0, 0, enabled) != 0;
        };
        const auto same = [&] { ui->same_line(ui->user, 0, -1); };
        auto& settings = c.settings;
        auto& selected = settings.goods;
        const bool busy = c.buying || c.start.load();
        if (busy) c.review = false;
        std::map<std::int32_t, bool> chosen;
        for (const auto id : selected) chosen.emplace(id, false);
        const auto tabName = [&](Tab tab) {
            return tab == Uni ? c.text.Text("tab.uni", "Uni shops") :
                   tab == Treasure ? c.text.Text("tab.treasure", "Shining Treasures") : c.text.Text("tab.home", "Home");
        };
        std::size_t matched{};
        auto missing = chosen.size();
        for (const auto& shop : c.catalog) {
            for (const auto& goods : shop.goods) {
                const auto it = chosen.find(goods.id);
                if (it == chosen.end()) continue;
                ++matched;  // Each shop has its own stock, but selection is by goods ID.
                if (!it->second) { it->second = true; --missing; }
            }
        }
        if (busy || c.review || !missing) c.clearMissing = false;
        if (c.review) {
            if (button(c.text.Text("action.back", "Back to selection"))) { c.review = false; return; }
            same();
            if (button(Format(c.text, "action.confirm", "Buy selected offers ({0})", {std::to_string(matched)}),
                       matched && !c.stop.load())) {
                c.start.store(true);
                c.review = false;
                return;
            }
        } else {
            if (busy) {
                if (button(c.text.Text("action.stop", "Stop"), !c.stop.load())) c.stop.store(true);
            } else if (button(Format(c.text, "action.review", "Review purchases ({0})", {std::to_string(matched)}),
                              matched && !c.stop.load())) {
                c.review = true;
                c.reviewPage = 0;
                return;
            }
            if (c.catalog.empty()) {
                same();
                if (button(c.text.Text("action.scan", "Rescan"), !c.scan.load())) c.scan.store(true);
                line(c.text.Text("scan.empty", "Enter the open world and rescan for shops"));
            }
            if (c.buying || c.counters.purchased || c.counters.skipped)
                line(Format(c.text, "run.counters", "Purchased {0}  Pending {1}  Skipped {2}",
                            {std::to_string(c.counters.purchased), std::to_string(c.counters.pending),
                             std::to_string(c.counters.skipped)}));
            for (const auto tab : {Home, Uni, Treasure}) {
                if (tab != Home) same();
                if (ui->button_selected(ui->user, StringView(tabName(tab)), 0, 0, settings.tab == tab, 1) && settings.tab != tab) {
                    settings.tab = tab;
                    c.page = 0;
                    SaveSettings(c);
                }
            }
            int login = settings.login_shops[settings.tab];
            if (ui->checkbox(ui->user, StringView(c.text.Text("settings.buy_on_login", "Buy selected items from this shop on login")), &login)) {
                settings.login_shops[settings.tab] = login != 0;
                ReportLoginOptions(settings);
                c.login_handled = true;
                SaveSettings(c);
            }
            auto& keep = settings.tab == Uni ? settings.keep_uni : settings.keep_home;
            const auto keepLabel = settings.tab == Uni ? c.text.Text("settings.keep", "Keep at least")
                : c.text.Text("settings.keep_shared", "Keep for Home and Treasures");
            line(keepLabel);
            same();
            ui->set_next_item_width(ui->user, 222);
            if (ui->input_uint32(ui->user, StringView("##keep"), &keep, 1000, 10000)) {
                keep = std::min(keep, kMaxKeep);
                SaveSettings(c);
            }
            const auto& balance = c.balances[settings.tab];
            const auto amount = balance ? std::to_string(static_cast<std::int64_t>(*balance)) : c.text.Text("balance.unknown", "Unknown");
            const auto& currency = c.currency_names[settings.tab];
            line(currency.empty() ? Format(c.text, "settings.balance_only", "Balance {0}", {amount})
                                  : Format(c.text, "settings.balance", "{0}, balance {1}", {currency, amount}));
            if (c.catalog.empty()) return;
            if (ui->input_text) {
                ui->set_next_item_width(ui->user, 165);
                if (ui->input_text(ui->user, StringView(c.text.Text("action.search", "Find shop or item") + "##search"),
                                   c.search.data(), c.search.size(), 0)) {
                    settings.search = c.search.data();
                    c.page = 0;
                    SaveSettings(c);
                }
            }
            if (!settings.search.empty()) {
                if (ui->input_text) same();
                if (button(c.text.Text("action.reset_search", "Clear search"))) {
                    c.search.fill(0); settings.search.clear(); c.page = 0; SaveSettings(c);
                }
            }
            int only = settings.chosen_only;
            if (ui->checkbox(ui->user, StringView(c.text.Text("settings.selected", "Only selected in this tab")), &only)) {
                settings.chosen_only = only != 0;
                c.page = 0;
                SaveSettings(c);
            }
        }

        // A manual run spans every tab, regardless of search and selection filters. Stock is read only at purchase time.
        struct Offer { const Shop* shop; const Goods* goods; };
        std::vector<Offer> offers;
        for (const auto& shop : c.catalog) {
            if (!c.review && shop.tab != settings.tab) continue;
            for (const auto& goods : shop.goods) {
                if ((c.review || settings.chosen_only) && !chosen.contains(goods.id)) continue;
                if (!c.review && !settings.search.empty() && goods.name.find(settings.search) == std::string::npos &&
                    shop.name.find(settings.search) == std::string::npos) continue;
                offers.push_back({&shop, &goods});
            }
        }
        if (c.review) {
            line(c.text.Text("review.scope", "All shops included. Each offer buys as many as stock, limit and funds permit"));
            for (const auto tab : {Home, Uni}) {
                const auto paid = std::find_if(offers.begin(), offers.end(), [&](const Offer& o) {
                    return o.goods->currency == Currency(tab) && o.goods->price > 0;
                });
                if (paid == offers.end()) continue;
                const auto source = paid->shop->tab;
                const auto& balance = c.balances[source];
                const auto keep = tab == Uni ? settings.keep_uni : settings.keep_home;
                const auto funds = balance ? std::to_string(std::max<std::int64_t>(0, static_cast<std::int64_t>(*balance) - keep))
                                           : c.text.Text("balance.unknown", "Unknown");
                const auto& currency = c.currency_names[source];
                line(Format(c.text, "review.budget", "{0}: keep {1}, available {2}",
                            {currency.empty() ? tabName(source) : currency, std::to_string(keep), funds}));
            }
        }
        if (missing) {
            line(Format(c.text, "goods.missing", "Unavailable selections to skip: {0}",
                        {std::to_string(missing)}));
            if (!c.review && !busy) {
                if (!c.clearMissing) {
                    if (button(c.text.Text("action.clear_missing", "Remove unavailable selections"))) c.clearMissing = true;
                } else {
                    if (button(Format(c.text, "action.drop", "Remove unavailable selections ({0})?", {std::to_string(missing)}))) {
                        std::erase_if(selected, [&](auto id) { return !chosen.at(id); });
                        c.clearMissing = false;
                        SaveSettings(c);
                    }
                    same();
                    if (button(c.text.Text("action.cancel", "Cancel"))) c.clearMissing = false;
                }
            }
        }
        if (offers.empty()) {
            line(c.text.Text("goods.empty", "No matching offers. Check the shop and filters"));
            return;
        }
        auto& page = c.review ? c.reviewPage : c.page;
        constexpr std::size_t pageSize = 12;
        DrawPageControls(ui, c.text, offers.size(), pageSize, page, c.review ? "buy" : "offers");
        const auto first = page * pageSize, end = std::min(first + pageSize, offers.size());
        const bool scroll = end - first > 3;
        if (!scroll || cabbird::plugins::BeginResponsiveList(ui, c.review ? "auto-shop.review" : "auto-shop.goods", 0,
            !c.review && selected.size() >= kMaxSelected ? 52.f : 0.f)) {
            const Shop* group{};
            for (auto i = first; i < end; ++i) {
                const auto& [shop, item] = offers[i];
                if (shop != group) {
                    if (group) ui->separator(ui->user);
                    group = shop;
                    line(tabName(shop->tab) + " · " + shop->name);
                }
                const auto& goods = *item;
                const auto id = std::to_string(goods.id);
                const auto name = goods.name.empty() ? Format(c.text, "goods.unnamed", "Unnamed offer {0}", {id}) : goods.name;
                if (c.review) line(name);
                else {
                    int on = chosen.contains(goods.id);
                    if (ui->checkbox(ui->user, StringView(name + "##goods-" + std::to_string(shop->id) + "-" + id), &on)) {
                        if (on && selected.size() < kMaxSelected) selected.push_back(goods.id);
                        else if (!on) std::erase(selected, goods.id);
                        SaveSettings(c);
                    }
                }
                auto price = !goods.price ? c.text.Text("goods.free", "Free")
                    : Format(c.text, "goods.price", "Unit price {0}", {std::to_string(goods.price)});
                if (goods.discount) price += "  " + Format(c.text, "goods.discount", "-{0}%", {std::to_string(goods.discount)});
                if (goods.reference) price += "  " + Format(c.text, "goods.reference", "Implied original {0}", {std::to_string(goods.reference)});
                price += "  " + (goods.limit_label.empty() ? Format(c.text, "goods.limit", "Up to {0}", {std::to_string(goods.limit)}) : goods.limit_label);
                line(price);
            }
        }
        if (scroll) ui->end_child(ui->user);
        if (!c.review && selected.size() >= kMaxSelected) line(c.text.Text("goods.full", "Selection full. Deselect an item to add another"));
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
            !c->ui->checkbox || !c->ui->input_uint32 || !c->ui->set_next_item_width || !c->ui->same_line || !c->ui->separator || !c->ui->begin_child || !c->ui->end_child ||
            !c->windows || !c->windows->register_window || !c->windows->release_window || !c->windows->begin ||
            !c->windows->end || !c->windows->state || !c->il2cpp || !c->il2cpp->with_runtime_v2)
            return Status(CABBIRD_STATUS_V1_UNAVAILABLE);
        const auto config_status = c->config.Bind(host, "auto-shop-settings", Schema());
        if (!Succeeded(config_status)) return config_status;
        // The host validates on write only; an unreadable stored document falls back to defaults.
        try {
            if (const auto value = c->config.Read()) {
                auto saved = value->get<Settings>();
                if (!value->contains("login_shops")) saved.login_shops.fill(value->value("buy_on_login", false));
                else if (value->at("login_shops").size() != saved.login_shops.size()) saved.login_shops.fill(false);
                std::erase_if(saved.goods, [](std::int32_t id) { return id <= 0; });
                std::sort(saved.goods.begin(), saved.goods.end());
                saved.goods.erase(std::unique(saved.goods.begin(), saved.goods.end()), saved.goods.end());
                if ((saved.tab == Home || saved.tab == Uni || saved.tab == Treasure) && saved.goods.size() <= kMaxSelected && saved.keep_home <= kMaxKeep &&
                    saved.keep_uni <= kMaxKeep && saved.search.size() < c->search.size()) {
                    c->settings = std::move(saved);
                    std::copy(c->settings.search.begin(), c->settings.search.end(), c->search.begin());
                }
            }
        } catch (const std::exception& error) {
            Log(*c, std::string("stored settings are unreadable, using defaults: ") + error.what());
        }
        ReportLoginOptions(c->settings);
        *output = c.release();
        return Ok();
    } catch (...) { return Status(CABBIRD_STATUS_V1_FAILED); }
}
CabbirdStatusV1 CABBIRD_CALL Start(void* raw) noexcept {
    try {
        auto& c = *static_cast<Context*>(raw);
        const auto title = c.text.Text("window.title", "Auto Shop");
        CabbirdWindowSpecV1 spec{};
        spec.struct_size = sizeof(spec); spec.id = StringView("auto-shop"); spec.title = StringView(title);
        spec.initial_width = 380; spec.initial_height = 560;
        spec.minimum_width = 100; spec.minimum_height = 100;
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
        c.start.store(false);
        c.stop.store(false);
        Finish(c, "plugin stopped");
        {
            std::scoped_lock lock(c.mutex);
            c.counters = {};
            c.balances = {};
        }
        auto result = c.config.Stop() ? Ok() : Status(CABBIRD_STATUS_V1_FAILED);
        if (c.window.id) {
            const auto status = c.windows->release_window(c.windows->user, c.window);
            if (Succeeded(status) || status.code == CABBIRD_STATUS_V1_NOT_FOUND) c.window = {};
            else if (Succeeded(result)) result = status;
        }
        return result;
    } catch (...) { return Status(CABBIRD_STATUS_V1_FAILED); }
}
void CABBIRD_CALL Unload(void* raw) noexcept { try { delete static_cast<Context*>(raw); } catch (...) {} }
} // namespace

CABBIRD_SDK_EXPORT CabbirdStatusV1 CABBIRD_CALL CabbirdPluginEntryV1(CabbirdPluginDescriptorV1* d) {
    if (!d || d->struct_size < sizeof(*d) || d->api_major != CABBIRD_PLUGIN_API_V1_MAJOR)
        return {CABBIRD_STATUS_V1_INVALID_ARGUMENT, 0, {}};
    *d = {sizeof(*d), CABBIRD_PLUGIN_API_V1_MAJOR, CABBIRD_PLUGIN_API_V1_MINOR,
        StringView("cabbird.auto-shop"), StringView("Auto Shop"), StringView("Cabbird / Compeador / Stars426 / Kayn Xu / CarolBicsi"),
        StringView("1.2.7"), Load, Start, Stop, Unload, Update, Draw};
    cabbird::plugins::usage::Attach(*d);
    return Ok();
}
