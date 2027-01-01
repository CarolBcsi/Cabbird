#pragma once
#include "../shared/activity_provider.hpp"

// Workshop tab: hatches eggs of the chosen kinds, cooks dishes and runs production across every
// processing building of the home.
// - Hatching keeps every hatch stake queue full with eggs of the chosen kinds (locked eggs are kept) and
//   collects finished hatches until stopped.
// - Cooking orders a number of dishes per recipe. Materials keep one quality (the game's own default set
//   for the chosen quality) unless the recipe has its own quality per material group.
// - Production: one table for the workbench, studio, furnace, smelter, tanning table, tannery and
//   weaving shop. Every product shows a 64px icon, the stock and the recursive possible count; a
//   target walks the recipe down to raw materials, subtracts what the bag and the queues already
//   hold and orders the missing intermediates first. The old goods tab is merged in.
// The game work lives in workshop_native.hpp, the planning in produce_native.hpp.
// Runs still going when the game closes are saved with what they have left and picked up in the next session.
// Bind in Load, Draw in Render, Update and Cleanup in Game, Stop in Lifecycle.
#include "produce_native.hpp"
#include "ui_items.hpp"
#include "cabbird/plugin_support/spatial.hpp"
#include "cabbird/sdk/localization.hpp"
#include "cabbird/sdk/profile.hpp"
#include "cabbird/sdk/services/il2cpp.h"
#include "cabbird/sdk/services/ui_resources.h"

#include <algorithm>
#include <array>
#include <atomic>
#include <chrono>
#include <cmath>
#include <cstdint>
#include <ctime>
#include <deque>
#include <exception>
#include <filesystem>
#include <fstream>
#include <limits>
#include <map>
#include <mutex>
#include <optional>
#include <set>
#include <span>
#include <string>
#include <string_view>
#include <vector>

namespace cabbird::plugins::workshop {
using namespace std::chrono_literals;
using sdk::Localizer;
using sdk::StringView;

struct GroupQuality {
    int group{}, quality{};
    bool operator==(const GroupQuality&) const = default;
};
NLOHMANN_DEFINE_TYPE_NON_INTRUSIVE_WITH_DEFAULT(GroupQuality, group, quality)
struct CookJob {
    int recipe{}, quality{1}, units{};
    int custom{0};                       // use the per-group qualities below
    std::vector<GroupQuality> groups;
    bool operator==(const CookJob&) const = default;
};
NLOHMANN_DEFINE_TYPE_NON_INTRUSIVE_WITH_DEFAULT(CookJob, recipe, quality, units, custom, groups)
struct GoodsJob {
    int recipe{}, units{};
    bool operator==(const GoodsJob&) const = default;
};
NLOHMANN_DEFINE_TYPE_NON_INTRUSIVE_WITH_DEFAULT(GoodsJob, recipe, units)
// Which alternative material of a recipe's material group the player picked.
struct ProduceChoice {
    int recipe{}, option{};
    bool operator==(const ProduceChoice&) const = default;
};
NLOHMANN_DEFINE_TYPE_NON_INTRUSIVE_WITH_DEFAULT(ProduceChoice, recipe, option)
struct LegacyProduceChoice {
    int recipe{}, item{};
    bool operator==(const LegacyProduceChoice&) const = default;
};
NLOHMANN_DEFINE_TYPE_NON_INTRUSIVE_WITH_DEFAULT(LegacyProduceChoice, recipe, item)

// Kept apart from the settings so a saved run never changes what the player set.
struct CookRemaining {
    int recipe{}, units{}, quality{}; // zero quality identifies a legacy single-target run
    bool operator==(const CookRemaining&) const = default;
};
NLOHMANN_DEFINE_TYPE_NON_INTRUSIVE_WITH_DEFAULT(CookRemaining, recipe, units, quality)

struct Resume {
    int enabled{1};
    int hatch{0}, cook{0}, produce{0};
    std::vector<CookRemaining> cookLeft;         // cooking: recipe and units the run still had to order
    std::vector<GoodsJob> produceTargets;   // production: the targets the run still had left
    int produceRegions{};                   // bit mask of independently active production tabs
    std::vector<int> rising;                // current continuous-mode recipe set for resume
    bool operator==(const Resume&) const = default;
};
NLOHMANN_DEFINE_TYPE_NON_INTRUSIVE_WITH_DEFAULT(Resume, enabled, hatch, cook, produce, cookLeft, produceTargets, produceRegions, rising)

NLOHMANN_DEFINE_TYPE_NON_INTRUSIVE_WITH_DEFAULT(EggPick, kind, affixes, units)
struct Settings {
    std::vector<int> eggKinds;  // in priority order
    std::vector<EggPick> eggPicks, eggPrismatic;
    std::vector<int> eggAffixFilter;
    std::vector<std::uint32_t> prismaticEggGuids;
    std::uint32_t prismaticOwner{};
    int collectRegions{127};
    int hatchCollect{1};
    std::vector<CookJob> cook;
    std::set<int> favoriteCooks, favoriteProducts;
    int favoriteCookOnly{}, favoriteRegions{};
    int cookCollect{1};
    int cookAnyQuality{};  // choose the highest quality currently supported by the materials
    std::vector<GoodsJob> produce;  // production: units per product of the goods page
    int produceCollect{1};
    int produceMode{};  // 0 manual targets, 1 continuously follow today's rising goods
    int risingUnits{10};  // units the rising-goods button fills in per good
    std::vector<ProduceChoice> choices;  // selected material-group option per recipe
    std::vector<LegacyProduceChoice> legacyChoices;  // unresolved old item IDs, retained until the live catalog can map them
    float interval{2.f};     // seconds between two checks
    float confirmWait{5.f};  // seconds a request may take before it counts as refused
    int cookWait{}, produceWait{}, balanceTargets{}, protectAdvanced{};
    bool operator==(const Settings&) const = default;
};
NLOHMANN_DEFINE_TYPE_NON_INTRUSIVE_WITH_DEFAULT(Settings, eggKinds, eggPicks, eggPrismatic, eggAffixFilter, hatchCollect, cook, cookCollect, cookAnyQuality, produce,
                                                produceCollect, produceMode, risingUnits, choices, legacyChoices, interval, confirmWait,
                                              favoriteCooks, favoriteProducts, favoriteCookOnly, favoriteRegions, prismaticEggGuids, prismaticOwner, collectRegions,
                                              cookWait, produceWait, balanceTargets, protectAdvanced)

inline void ReconcileRisingTargets(std::set<int>& previous, std::map<int, int>& targets,
                                   const std::set<int>& current, int units) {
    for (auto it = targets.begin(); it != targets.end();) {
        if (!current.contains(it->first)) it = targets.erase(it);
        else ++it;
    }
    for (const auto recipe : current)
        if (!previous.contains(recipe)) targets[recipe] = units;
    previous = current;
}

inline void SetProduceRegion(std::set<int>& active, int region, bool enabled) {
    region = std::clamp(region, 0, 6);
    if (enabled) active.insert(region);
    else active.erase(region);
}

inline int ProduceRegionMask(const std::set<int>& active) {
    int mask{};
    for (const auto region : active)
        if (region >= 0 && region < 7) mask |= 1 << region;
    return mask;
}

inline int LegacyProduceMode(const nlohmann::json& value, int fallback) {
    const auto mode = value.find("goodsMode");
    return mode != value.end() && mode->is_number_integer() && (*mode == 0 || *mode == 1)
        ? mode->get<int>() : fallback;
}

inline int LegacyProduceRegions(const nlohmann::json& value) {
    const auto category = value.find("goodsCategory");
    if (category == value.end() || !category->is_number_integer()) return 127;
    // PR #305 persists a bit mask over its six pages, with -1 for an
    // unfiltered run. Keep the local alchemy page and translate each bit.
    const int oldMask = category->get<int>();
    if (oldMask == -1) return 127;
    if (oldMask < 0 || oldMask > 63) return 127;
    if (oldMask == 0) return 1;  // older single-page general category
    int regions{};
    if (oldMask & (1 << 0)) regions |= 1 << 0;  // general production
    if (oldMask & (1 << 1)) regions |= 1 << 4;  // leather
    if (oldMask & (1 << 2)) regions |= 1 << 5;  // cloth
    if (oldMask & (1 << 3)) regions |= 1 << 6;  // furnace
    if (oldMask & (1 << 4)) regions |= 1 << 2;  // element furnace
    if (oldMask & (1 << 5)) regions |= 1 << 1;  // resonance
    return regions;
}

class Panel final {
    static constexpr std::size_t kLogLines = 80;
    static constexpr std::size_t kMaximumEntries = 256;
    // Element stone furnace conversions are not treated as material supply for other products.
    static constexpr int kElementRegion = 2;
    // The furnace turns stone, element condensate and ores into other stones/ores, so those item
    // ids/types are raw materials for every other product even when the building was not
    // classified into region 2: 尘石 -> 坚岩 and 闪锡矿 -> 镜铁矿 are furnace conversions.
    static bool FurnaceProduct(const Product& product) {
        const int group = product.item / 1000;
        const bool raw = (product.type >= 301 && product.type <= 303) || (group >= 301 && group <= 303);
        const bool particle = ParticleItem(product.item);
        return product.region == kElementRegion || raw || particle;
    }
    int Choice(const Settings& settings, int recipe) const {
        const auto found = std::find_if(settings.choices.begin(), settings.choices.end(),
            [&](const ProduceChoice& choice) { return choice.recipe == recipe; });
        return found == settings.choices.end() ? -1 : found->option;
    }
    bool SetChoice(Settings& settings, int recipe, int option, bool keepLegacy = false) {
        const auto found = std::find_if(settings.choices.begin(), settings.choices.end(),
            [&](const ProduceChoice& choice) { return choice.recipe == recipe; });
        if (option < 0) {
            if (found != settings.choices.end()) settings.choices.erase(found);
        } else if (found != settings.choices.end()) found->option = option;
        else if (settings.choices.size() < kMaximumEntries) settings.choices.push_back({recipe, option});
        else return false;
        if (!keepLegacy) std::erase_if(settings.legacyChoices, [&](const LegacyProduceChoice& choice) { return choice.recipe == recipe; });
        return true;
    }
    // Replace a grouped recipe's material with the option the player picked.
    void ApplyChoices(const Settings& settings) {
        for (auto& product : local_.produce) {
            if (product.options.empty()) continue;
            const int requested = Choice(settings, product.recipe);
            const int option = requested >= 0 && requested < static_cast<int>(product.options.size()) ? requested : product.BestOption();
            product.materials = product.fixedInputs;
            product.materials.insert(product.materials.begin(), product.options[static_cast<std::size_t>(option)]);
            // JP 1600023 draws both groups from the same stock. Include the first
            // (possibly manual) choice in the cost, preserving each group's row ID.
            for (const auto& group : product.additionalGroups) {
                const auto capacity = [&](const Material& candidate) {
                    int required = candidate.per;
                    for (const auto& input : product.materials)
                        if (input.item == candidate.item) required += input.per;
                    return candidate.have / required;
                };
                product.materials.push_back(*std::max_element(group.begin(), group.end(),
                    [&](const Material& a, const Material& b) { return capacity(a) < capacity(b); }));
            }
        }
    }
    void MigrateLegacyChoices() {
        for (auto it = settings_.legacyChoices.begin(); it != settings_.legacyChoices.end();) {
            const auto product = std::find_if(shown_.produce.begin(), shown_.produce.end(),
                [&](const Product& entry) { return entry.recipe == it->recipe; });
            if (product == shown_.produce.end() || product->options.empty()) { ++it; continue; }
            const auto option = std::find_if(product->options.begin(), product->options.end(),
                [&](const Material& entry) { return entry.item == it->item; });
            if (option == product->options.end()) { ++it; continue; }
            if (SetChoice(settings_, it->recipe, static_cast<int>(option - product->options.begin()), true))
                it = settings_.legacyChoices.erase(it);
            else ++it;
        }
    }
    static constexpr std::int64_t kMaximumId = 99999999, kMaximumUnits = 100000;
    static constexpr int kQualities = 5;
    // Recipe IDs are limited to eight digits. Keep the native recipe separate from this local order key.
    static int CookKey(int recipe, int quality) { return recipe * 10 + quality; }
    static int CookKey(const CookJob& job) { return CookKey(job.recipe, job.quality); }
    static constexpr auto kCookEntries = kMaximumEntries * kQualities;
    struct Range2 { float low, high; };
    static constexpr Range2 kInterval{1.f, 30.f}, kConfirmWait{2.f, 30.f};

    enum class Kind { StartHatch, StopHatch, StartCook, StopCook, StartProduce, StopProduce, Refresh, ScanCook,
                      Options };
    struct Command {
        Kind kind{};
        Settings settings;
        int detail{};          // Refresh: the cooking recipe whose materials are shown
        int produceDetail{};   // Refresh: the produced item whose steps are shown
        bool resumed{};        // Start: picked up from the last session
        bool produceTab{};     // Refresh: the production tab is the visible one
        int produceRegion{-1}; // Start/stop: production category selected by the user
    };
    struct Home { bool seen{}, waiting{}; };  // a run's sites: worked with once; gone now, waiting for the home to load
    struct Shared {
        bool hatching{}, cooking{}, producing{};
        bool cookWaiting{}, produceWaiting{};
        int produceRegions{};
        std::vector<Stake> stakes;
        std::vector<EggKind> kinds;
        HatchList hatch;
        std::map<int, std::string> savedAffixLabels;
        std::vector<CookRecipe> recipes;
        std::vector<Site> pots;
        std::map<int, int> cookPossible;  // recipe -> units the stock allows with the job's materials
        std::map<int, int> cookQuality;  // recipe -> quality currently selected for the material preview
        std::map<int, std::array<int, kQualities>> cookScan;  // recipe -> units per quality, -1 = no such quality
        int detail{};
        std::vector<Material> detailMaterials;
        std::vector<Site> benches;           // every production building in the home
        std::map<int, int> cookLeft;
        std::vector<Product> produce;        // every product of the production buildings
        std::map<int, int> producePossible;  // item -> units the stock can make through every step
        std::map<int, int> produceLeft;      // recipe -> units of the run's target still to order
        int produceDetail{};                 // item of the product whose steps are shown
        std::vector<cabbird::plugins::produce::Line> produceSteps;
        std::uint64_t hatched{}, cooked{}, produced{}, collected{};
        int cardSkipped{};  // wanted eggs skipped for lack of catch cards at the last check
        std::string error;
        std::deque<std::string> log;
        std::uint64_t version{};
    };

public:
    // Regions that get a production tab of their own. The file maps a placed building's id or its
    // displayed name to one of them; anything not listed stays on the general production tab.
    struct RegionRule {
        int region{};
        std::vector<int> buildIds;
        std::vector<std::string> names;
    };
    void LoadAssets(const std::filesystem::path& directory) {
        try {
            std::ifstream input(directory / "assets" / "buildings.json", std::ios::binary);
            const auto document = Json::parse(input, nullptr, false);
            if (!document.is_object()) throw std::runtime_error("buildings.json is not an object");
            std::vector<RegionRule> rules;
            for (const auto& entry : document.value("regions", Json::array())) {
                if (!entry.is_object()) continue;
                RegionRule rule;
                rule.region = entry.value("region", 0);
                if (rule.region <= 0 || rule.region > 6) continue;
                for (const auto& id : entry.value("buildIds", Json::array()))
                    if (id.is_number_integer()) rule.buildIds.push_back(id.get<int>());
                for (const auto& name : entry.value("names", Json::array()))
                    if (name.is_string()) rule.names.push_back(name.get<std::string>());
                rules.push_back(std::move(rule));
            }
            regionRules_ = std::move(rules);
            for (const auto& pair : document.value("productionTiers", Json::array())) {
                const int basic = pair.value("basic", 0), advanced = pair.value("advanced", 0);
                if (basic > 0 && advanced > 0 && basic != advanced)
                    basicByAdvanced_.emplace(advanced, basic);
            }
        } catch (...) {
            Log("building regions could not be read; every processing building stays on production");
        }
        try {
            std::ifstream input(directory / "assets" / "cook_icons.json", std::ios::binary);
            const auto document = Json::parse(input, nullptr, false);
            if (document.is_object()) {
                cookIcons_.clear();
                const auto recipes = document.value("recipes", Json::object());
                for (const auto& [key, value] : recipes.items()) {
                    if (!value.is_array()) continue;
                    std::array<int, kQualities> icons{};
                    for (std::size_t index = 0; index < icons.size() && index < value.size(); ++index)
                        if (value[index].is_number_integer()) icons[index] = value[index].get<int>();
                    try { cookIcons_[std::stoi(key)] = icons; } catch (...) {}
                }
            }
        } catch (...) {}
        try {
            std::ifstream input(directory / "assets" / "material_groups.json", std::ios::binary);
            const auto document = Json::parse(input, nullptr, false);
            if (document.is_object()) {
                materialGroups_.clear();
                const auto groups = document.value("groups", Json::object());
                for (const auto& [key, value] : groups.items()) {
                    if (!value.is_array()) continue;
                    std::vector<Material> options;
                    for (const auto& entry : value) {
                        if (!entry.is_object()) continue;
                        Material option;
                        option.item = entry.value("item", 0);
                        option.per = entry.value("per", 0);
                        // Table labels take precedence. Localize the fallback
                        // even if the live row has no display name.
                        switch (option.item) {
                        case 300000: option.name = T("produce.material.softwood", "Softwood"); break;
                        case 300001: option.name = T("produce.material.hardwood", "Hardwood"); break;
                        case 700: option.name = T("produce.material.earth", "Earth particle"); break;
                        case 701: option.name = T("produce.material.water", "Water particle"); break;
                        case 702: option.name = T("produce.material.fire", "Fire particle"); break;
                        case 703: option.name = T("produce.material.wind", "Wind particle"); break;
                        case 704: option.name = T("produce.material.ice", "Ice particle"); break;
                        case 705: option.name = T("produce.material.lightning", "Lightning particle"); break;
                        case 706: option.name = T("produce.material.wood", "Wood particle"); break;
                        case 707: option.name = T("produce.material.light", "Light particle"); break;
                        case 708: option.name = T("produce.material.dark", "Dark particle"); break;
                        }

                        if (option.item > 0 && option.per > 0) options.push_back(std::move(option));
                    }
                    try { materialGroups_[std::stoi(key)] = std::move(options); } catch (...) {}
                }
            }
        } catch (...) {}
        Log("assets loaded: regions=" + std::to_string(regionRules_.size()) +
            " cookIcons=" + std::to_string(cookIcons_.size()) +
            " materialGroups=" + std::to_string(materialGroups_.size()));
    }

    CabbirdStatusV1 Bind(const CabbirdHostApiV1* host, const Localizer& text, const CabbirdCoreServiceV1* core, ui_items::Icons& icons) {
        text_ = &text;
        core_ = core;
        icons_ = &icons;
        const auto status = config_.Bind(host, "home-automation-workshop", Schema());
        if (!Succeeded(status)) return status;
        try {
            if (const auto json = config_.Read()) {
                auto loaded = json->get<Settings>();
                if (!json->contains("produce")) loaded.produce = LegacyJobs(*json, "goods");
                if (!json->contains("produceCollect"))
                    loaded.produceCollect = LegacyToggle(*json, "goodsCollect", loaded.produceCollect);
                if (!json->contains("produceMode")) loaded.produceMode = LegacyProduceMode(*json, loaded.produceMode);
                if (!json->contains("choices")) {
                    const auto picks = json->find("goodsPicks");
                    if (picks != json->end() && picks->is_array())
                        for (const auto& pick : *picks) {
                            if (!pick.is_object()) continue;
                            const auto recipe = pick.find("recipe"), item = pick.find("item");
                            if (recipe != pick.end() && recipe->is_number_integer() && *recipe > 0 && *recipe <= kMaximumId &&
                                item != pick.end() && item->is_number_integer() && *item > 0 && *item <= kMaximumId)
                                loaded.legacyChoices.push_back({recipe->get<int>(), item->get<int>()});
                        }
                    const auto charcoal = json->find("charcoalWood");
                    if (charcoal != json->end() && charcoal->is_number_integer() &&
                        (*charcoal == 300000 || *charcoal == 300001)) loaded.legacyChoices.push_back({301002, charcoal->get<int>()});
                }
                MigrateSettings(*json, loaded);
                if (Valid(loaded)) settings_ = std::move(loaded);
            }
        } catch (...) {
            Log("invalid saved workshop settings; using defaults");
        }
        persisted_ = settings_;
        const auto resume = resume_.Bind(host, "home-automation-workshop-resume", ResumeSchema());
        if (!Succeeded(resume)) return resume;
        try {
            if (const auto json = resume_.Read()) {
                auto saved = json->get<Resume>();
                // The old run flag was independent of its remainder. Never restart
                // a cancelled run, or repopulate a modern collection-only run.
                if (!json->contains("produceTargets"))
                    saved.produceTargets = LegacyJobs(*json, json->contains("goodsLeft") ? "goodsLeft" : "goods");
                if (!json->contains("produce")) {
                    // Only an explicitly empty legacy list means collection-only.
                    const auto left = json->find("goodsLeft");
                    if (!saved.produceTargets.empty() || (left != json->end() && left->is_array() && left->empty()))
                        saved.produce = LegacyToggle(*json, "goods", 0);
                }
                if (!json->contains("produceRegions") && saved.produce) {
                    saved.produceRegions = LegacyProduceRegions(*json);
                }
                MigrateResume(*json, saved);
                Restore(saved);
            }
        } catch (...) {
            Log("invalid saved workshop runs; not picking them up");
        }
        const auto profile = sdk::LoadProfile(sdk::Host(host), "compatibility.profile.json",
            {"ap", "GameAssembly.dll", "il2cpp", "cabbird.home.v2"});
        if (profile) {
            try {
                const auto& value = profile.value();
                const auto read = [&](const char* key) { return static_cast<std::int32_t>(value.Value(key, INT32_MAX)); };
                layout_ = {read("cookGroupId"), read("cookShopGroupId"), read("workbenchGroupId"), read("studioGroupId"),
                           read("goodsTabId"), read("goodsItemType"), read("millGroupId")};
            } catch (const std::exception& error) { layoutError_ = error.what(); }
        } else layoutError_ = profile.error();
        return sdk::Ok();
    }

    // Game domain.
    void Update(const CabbirdIl2CppServiceV2* il2cpp) {
        {
            std::scoped_lock guard(lock_);
            work_.insert(work_.end(), inbox_.begin(), inbox_.end());
            inbox_.clear();
        }
        // A layout error keeps the last session's runs for a build that can read the home.
        const bool resume = !resumed_.empty() && layoutError_.empty();
        if (work_.empty() && !resume && !(Running() && Clock::now() >= nextTick_)) return;
        static_cast<void>(il2cpp->with_runtime_v2(il2cpp->user, Work, this));
        std::scoped_lock guard(lock_);
        status_ = local_;
    }
    void Cleanup() {
        hatching_ = cooking_ = producing_ = false;
        activeProduceRegions_.clear();
        rising_.clear();
        work_.clear();
        hatchery_.Reset();
        cook_.Reset();
        produce_.Reset();
        local_.hatching = local_.cooking = local_.producing = false;
        local_.cardSkipped = 0;
        local_.produceLeft.clear();
        ++local_.version;
        std::scoped_lock guard(lock_);
        inbox_.clear();
        status_ = local_;
    }

    // Render domain.
    void Draw(const CabbirdUiServiceV1* ui) {
        if (!ui->begin_tab_bar || !ui->end_tab_bar || !ui->begin_tab_item || !ui->end_tab_item || !ui->begin_table ||
            !ui->table_next_row || !ui->table_next_column || !ui->end_table || !ui->begin_child || !ui->end_child ||
            !ui->button || !ui->button_enabled || !ui->checkbox || !ui->input_uint32 || !ui->input_text || !ui->same_line ||
            !ui->separator || !ui->set_next_item_width || !ui->slider_float || !ui->text || !ui->text_wrapped)
            return;
        ui_ = ui;
        panelDrawn_.store(true);
        Exchange();
        const auto before = settings_;
        MigrateLegacyChoices();
        DrawContent();
        if (settings_ == before) return;
        if (!Valid(settings_)) {
            settings_ = before;
            return;
        }
        settingsDirty_ = true;
        // A running task picks up collect toggles, interval and confirm wait now, even if the tab closes next.
        Send(Kind::Options);
        Exchange();
    }

    // Lifecycle domain.
    bool Stop() {
        // The last render exchange may have missed the lock before the tab closed.
        if (settingsDirty_) Exchange();
        const bool settings = config_.Stop();
        return resume_.Stop() && settings;
    }

private:
    static int LegacyToggle(const Json& document, const char* key, int fallback) {
        const auto it = document.find(key);
        return it != document.end() && it->is_number_integer() && (*it == 0 || *it == 1)
            ? it->get<int>() : fallback;
    }
    static std::vector<GoodsJob> LegacyJobs(const Json& document, const char* key) {
        std::vector<GoodsJob> jobs;
        const auto list = document.find(key);
        if (list == document.end() || !list->is_array()) return jobs;
        for (const auto& entry : *list) {
            if (!entry.is_object()) continue;
            const auto recipe = entry.find("recipe"), units = entry.find("units");
            if (recipe == entry.end() || !recipe->is_number_integer() || *recipe < 1 || *recipe > kMaximumId ||
                units == entry.end() || !units->is_number_integer() || *units < 1 || *units > kMaximumUnits) continue;
            jobs.push_back({recipe->get<int>(), units->get<int>()});
            if (jobs.size() == kMaximumEntries) break;
        }
        return jobs;
    }
    static void MigrateSettings(const Json& document, Settings& loaded) {
        if (!document.contains("eggAffixFilter") && document.contains("eggAffixes"))
            loaded.eggAffixFilter = document.at("eggAffixes").get<std::vector<int>>();
        const auto favorites = [&](const char* name, auto& output) {
            if (const auto list = document.find(name); list != document.end() && list->is_array())
                for (const auto& value : *list)
                    if (value.is_number_integer() && value > 0 && value <= kMaximumId) output.insert(value.get<int>());
        };
        if (!document.contains("favoriteCooks")) {
            favorites("favoriteCook", loaded.favoriteCooks);
            favorites("cookFavorites", loaded.favoriteCooks);
        }
        if (!document.contains("favoriteProducts")) {
            for (const auto* name : {"favoriteGoods", "goodsFavorites", "leatherFavorites", "textileFavorites", "smeltFavorites"})
                favorites(name, loaded.favoriteProducts);
        }
        // The old recipe format stored up to five independent targets in stars.
        if (document.contains("cook")) {
            std::vector<CookJob> expanded;
            for (const auto& value : document.at("cook")) {
                auto job = value.get<CookJob>();
                const auto stars = value.find("stars");
                if (stars == value.end() || !stars->is_array() || stars->size() != kQualities) {
                    expanded.push_back(std::move(job));
                    continue;
                }
                for (int quality = 1; quality <= kQualities; ++quality) {
                    job.quality = quality;
                    job.units = (*stars)[quality - 1].get<int>();
                    if (job.units) expanded.push_back(job);
                }
            }
            loaded.cook = std::move(expanded);
        }
        if (!document.contains("produce") && (document.contains("leatherJobs") || document.contains("textileJobs") ||
                                              document.contains("smeltJobs"))) {
            loaded.collectRegions = loaded.produceCollect ? 15 : 0;
            int region = 4;
            for (const std::string prefix : {"leather", "textile", "smelt"}) {
                const auto jobs = LegacyJobs(document, (prefix + "Jobs").c_str());
                loaded.produce.insert(loaded.produce.end(), jobs.begin(), jobs.end());
                if (LegacyToggle(document, (prefix + "Collect").c_str(), 1)) loaded.collectRegions |= 1 << region;
                ++region;
            }
            loaded.produceCollect = loaded.collectRegions != 0;
        }
    }
    static void MigrateResume(const Json& document, Resume& saved) {
        // PR 305 used quality * 100000000 + recipe. Preserve an ungraded legacy key.
        for (auto& entry : saved.cookLeft) {
            if (entry.recipe <= kMaximumId) continue;
            entry.quality = entry.recipe / 100000000;
            entry.recipe %= 100000000;
        }
        if (document.contains("produce") || document.contains("produceTargets") ||
            (!document.contains("leather") && !document.contains("textile") && !document.contains("smelt"))) return;
        // PR 320 stored independently active workshops. A cancelled workshop's
        // targets are retained as settings only and must never restart it.
        if (!saved.produce) saved.produceTargets.clear();
        saved.produceRegions = saved.produce ? 15 : 0;
        int region = 4;
        for (const std::string prefix : {"leather", "textile", "smelt"}) {
            const auto key = prefix + "Left";
            if (LegacyToggle(document, prefix.c_str(), 0) && document.contains(key) && document.at(key).is_array()) {
                const auto jobs = LegacyJobs(document, key.c_str());
                saved.produceTargets.insert(saved.produceTargets.end(), jobs.begin(), jobs.end());
                saved.produceRegions |= 1 << region;
            }
            ++region;
        }
        saved.produce = saved.produceRegions != 0;
    }
    static Json IntegerSchema(std::int64_t low, std::int64_t high) {
        return {{"type", "integer"}, {"minimum", low}, {"maximum", high}};
    }
    static Json ListSchema(const Json& items) { return {{"type", "array"}, {"maxItems", kMaximumEntries}, {"items", items}}; }
    static Json Schema() {
        const auto id = IntegerSchema(1, kMaximumId);
        const auto group = ObjectSchema({{"group", id}, {"quality", IntegerSchema(1, kQualities)}});
        const auto cook = ObjectSchema({{"recipe", id}, {"quality", IntegerSchema(1, kQualities)},
            {"units", IntegerSchema(0, kMaximumUnits)}, {"custom", ToggleSchema()}, {"groups", ListSchema(group)}});
        const auto produce = ObjectSchema({{"recipe", id}, {"units", IntegerSchema(0, kMaximumUnits)}});
        const auto choice = ObjectSchema({{"recipe", id}, {"option", IntegerSchema(0, 8)}});
        auto eggPick = ObjectSchema({{"kind", id}, {"affixes", ListSchema(id)}});
        eggPick["properties"]["units"] = IntegerSchema(0, kMaximumUnits);
        auto schema = ObjectSchema({{"eggKinds", ListSchema(id)}, {"hatchCollect", ToggleSchema()},
                             {"cook", ListSchema(cook)}, {"cookCollect", ToggleSchema()},
                             {"risingUnits", IntegerSchema(1, kMaximumUnits)},
                             {"interval", NumberSchema(kInterval.low, kInterval.high)},
                             {"confirmWait", NumberSchema(kConfirmWait.low, kConfirmWait.high)}});
        // Optional, so a file written before production existed still validates as it is.
        schema["properties"]["produce"] = ListSchema(produce);
        schema["properties"]["cook"]["maxItems"] = kCookEntries;
        schema["properties"]["favoriteCooks"] = ListSchema(id);
        schema["properties"]["favoriteProducts"] = ListSchema(id);
        schema["properties"]["favoriteCookOnly"] = ToggleSchema();
        schema["properties"]["favoriteRegions"] = IntegerSchema(0, 127);
        schema["properties"]["eggPicks"] = ListSchema(eggPick);
        schema["properties"]["eggPrismatic"] = ListSchema(eggPick);
        schema["properties"]["eggAffixFilter"] = ListSchema(id);
        schema["properties"]["prismaticEggGuids"] = ListSchema(IntegerSchema(1, UINT32_MAX));
        schema["properties"]["prismaticOwner"] = IntegerSchema(0, UINT32_MAX);
        schema["properties"]["collectRegions"] = IntegerSchema(0, 127);
        schema["properties"]["cookAnyQuality"] = ToggleSchema();
        schema["properties"]["cookWait"] = ToggleSchema();
        schema["properties"]["produceWait"] = ToggleSchema();
        schema["properties"]["balanceTargets"] = ToggleSchema();
        schema["properties"]["protectAdvanced"] = ToggleSchema();
        schema["properties"]["produceCollect"] = ToggleSchema();
        schema["properties"]["produceMode"] = IntegerSchema(0, 1);
        schema["properties"]["choices"] = ListSchema(choice);
        schema["properties"]["legacyChoices"] = ListSchema(ObjectSchema({{"recipe", id}, {"item", id}}));
        // Legacy goods fields stay accepted so an old file reaches the migration below; they are
        // optional and disappear on the next save.
        schema["properties"]["goods"] = Json::object();
        schema["properties"]["goodsMode"] = Json::object();
        schema["properties"]["goodsPicks"] = Json::object();
        schema["properties"]["cook"]["items"]["properties"]["stars"] = ListSchema(IntegerSchema(0, kMaximumUnits));
        for (const auto* key : {"eggAffixes", "hatchPrismaticFlash", "goodsMaterials", "favoriteCook", "favoriteGoods",
                               "cookFavorites", "goodsFavorites", "leatherJobs", "textileJobs", "smeltJobs",
                               "leatherFavorites", "textileFavorites", "smeltFavorites", "leatherCollect",
                               "textileCollect", "smeltCollect"})
            schema["properties"][key] = Json::object();
        schema["properties"]["charcoalWood"] = Json::object();
        schema["properties"]["goodsCategory"] = Json::object();
        schema["properties"]["goodsCollect"] = Json::object();
        schema["properties"]["rising"] = Json::object();
        return schema;
    }
    static Json ResumeSchema() {
        const auto left = ObjectSchema({{"recipe", IntegerSchema(1, kMaximumId)}, {"units", IntegerSchema(1, kMaximumUnits)}});
        auto schema = ObjectSchema({{"enabled", ToggleSchema()}, {"hatch", ToggleSchema()}, {"cook", ToggleSchema()},
                             {"cookLeft", ListSchema(left)}});
        schema["properties"]["produce"] = ToggleSchema();
        schema["properties"]["cookLeft"]["maxItems"] = kCookEntries;
        schema["properties"]["cookLeft"]["items"]["properties"]["recipe"] = IntegerSchema(1, 599999999);
        for (const auto* key : {"leather", "textile", "smelt", "leatherLeft", "textileLeft", "smeltLeft"})
            schema["properties"][key] = Json::object();
        schema["properties"]["cookLeft"]["items"]["properties"]["quality"] = IntegerSchema(0, kQualities);
        schema["properties"]["produceTargets"] = ListSchema(left);
        schema["properties"]["produceRegions"] = IntegerSchema(0, 127);
        schema["properties"]["rising"] = ListSchema(IntegerSchema(1, kMaximumId));
        // Legacy run fields from before production was merged into the goods page.
        schema["properties"]["goods"] = Json::object();
        schema["properties"]["goodsMode"] = Json::object();
        schema["properties"]["goodsCategory"] = Json::object();
        schema["properties"]["goodsCollect"] = Json::object();
        schema["properties"]["goodsLeft"] = Json::object();
        return schema;
    }
    // Load: turns the saved runs into starts with the targets they had left.
    void Restore(const Resume& saved) {
        resumeSaved_ = saved;
        resumeEnabled_.store(saved.enabled != 0);
        if (!saved.enabled) return;
        auto run = settings_;
        std::set<int> restoredLegacy;
        for (auto& job : run.cook) {
            const auto entry = std::find_if(saved.cookLeft.begin(), saved.cookLeft.end(), [&](const CookRemaining& e) {
                return e.recipe == job.recipe && (!e.quality || e.quality == job.quality);
            });
            // One legacy order has no grade. Never repeat it for every new grade.
            job.units = entry != saved.cookLeft.end() && (entry->quality || restoredLegacy.insert(job.recipe).second)
                ? entry->units : 0;
        }
        // Production keeps the targets it still had to order; anything collected is not ordered again.
        if (saved.produce) run.produce = saved.produceTargets;
        if (!Valid(run)) return;
        const auto any = [](const auto& jobs) {
            return std::any_of(jobs.begin(), jobs.end(), [](const auto& e) { return e.units > 0; });
        };
        // With nothing left to order, a run that collects still has products to pick up.
        if (saved.hatch && (!run.eggKinds.empty() || !run.eggPicks.empty() || run.hatchCollect))
            resumed_.push_back({Kind::StartHatch, run, 0, 0, true});
        if (saved.cook && (any(run.cook) || run.cookCollect)) resumed_.push_back({Kind::StartCook, run, 0, 0, true});
        if (saved.produce && (run.produceMode == 1 || any(run.produce) || run.produceCollect)) {
            const int regions = saved.produceRegions ? saved.produceRegions : 15;
            for (int region = 0; region < 7; ++region) if (regions & (1 << region)) {
                Command command{Kind::StartProduce, run, 0, 0, true};
                command.produceRegion = region;
                resumed_.push_back(std::move(command));
            }
            if (run.produceMode == 1) {
                std::map<int, int> leftTargets;
                for (const auto& job : run.produce) if (job.units > 0) leftTargets[job.recipe] = job.units;
                risingResume_.emplace(std::set<int>(saved.rising.begin(), saved.rising.end()), std::move(leftTargets));
            }
        }
    }
    // What the runs still going when the game closes need; written from Game whenever it changes.
    void SaveResume() {
        if (!resumed_.empty()) return;  // the last session's runs are not picked up yet: keep them
        const bool enabled = resumeEnabled_.load();
        Resume state{enabled ? 1 : 0, enabled && hatching_, enabled && cooking_, enabled && producing_, {}, {}, 0};
        if (state.produce) state.produceRegions = ProduceRegionMask(activeProduceRegions_);
        const auto list = [](const std::map<int, int>& left, std::vector<GoodsJob>& out) {
            for (const auto& [recipe, units] : left)
                if (units > 0 && out.size() < kMaximumEntries)
                    out.push_back({recipe, static_cast<int>(std::min<std::int64_t>(units, kMaximumUnits))});
        };
        if (state.cook)
            for (const auto& [key, units] : local_.cookLeft)
                if (units > 0) state.cookLeft.push_back({key / 10, units, key % 10});
        if (state.produce) list(local_.produceLeft, state.produceTargets);
        if (state.produce && settingsSeen_.produceMode == 1) state.rising.assign(rising_.begin(), rising_.end());
        if (state == resumeSaved_) return;
        if (resume_.Queue(Json(state))) resumeSaved_ = std::move(state);
        else Log("workshop runs could not be queued for saving");
    }
    // A site this run already worked with is gone only while the home loads again (a new login).
    bool WaitForHome(Home& home) {
        if (!home.seen || !resumeEnabled_.load()) return false;
        if (!home.waiting) Note(T("workshop.log.wait_home", "Waiting for the home to load"));
        home.waiting = true;
        return true;
    }
    static bool Valid(const Settings& s) {
        const auto id = [](int value) { return value >= 1 && value <= kMaximumId; };
        const auto quality = [](int value) { return value >= 1 && value <= kQualities; };
        const auto units = [](int value) { return value >= 0 && value <= kMaximumUnits; };
        const auto validPicks = [&](const std::vector<EggPick>& picks) {
            return picks.size() <= kMaximumEntries && std::all_of(picks.begin(), picks.end(), [&](const EggPick& pick) {
                return id(pick.kind) && units(pick.units) && pick.affixes.size() <= kMaximumEntries &&
                       std::all_of(pick.affixes.begin(), pick.affixes.end(), id) &&
                       std::is_sorted(pick.affixes.begin(), pick.affixes.end());
            });
        };
        return validPicks(s.eggPicks) && validPicks(s.eggPrismatic) &&
               Toggle(s.cookWait) && Toggle(s.produceWait) && Toggle(s.balanceTargets) && Toggle(s.protectAdvanced) &&
               s.prismaticEggGuids.size() <= kMaximumEntries && s.collectRegions >= 0 && s.collectRegions <= 127 &&
               s.eggAffixFilter.size() <= kMaximumEntries &&
               std::all_of(s.eggAffixFilter.begin(), s.eggAffixFilter.end(), id) &&
               s.eggKinds.size() <= kMaximumEntries && std::all_of(s.eggKinds.begin(), s.eggKinds.end(), id) &&
               s.favoriteCooks.size() <= kMaximumEntries && s.favoriteProducts.size() <= kMaximumEntries &&
               std::all_of(s.favoriteCooks.begin(), s.favoriteCooks.end(), id) &&
               std::all_of(s.favoriteProducts.begin(), s.favoriteProducts.end(), id) &&
               Toggle(s.favoriteCookOnly) && s.favoriteRegions >= 0 && s.favoriteRegions <= 127 &&
               s.cook.size() <= kCookEntries &&
               std::all_of(s.cook.begin(), s.cook.end(), [&](const CookJob& job) {
                   return id(job.recipe) && quality(job.quality) && units(job.units) && Toggle(job.custom) &&
                          job.groups.size() <= kMaximumEntries &&
                          std::all_of(job.groups.begin(), job.groups.end(),
                                      [&](const GroupQuality& g) { return id(g.group) && quality(g.quality); });
               }) &&
               s.produce.size() <= kMaximumEntries &&
               std::all_of(s.produce.begin(), s.produce.end(), [&](const GoodsJob& job) { return id(job.recipe) && units(job.units); }) &&
               s.risingUnits >= 1 && s.risingUnits <= kMaximumUnits &&
               (s.produceMode == 0 || s.produceMode == 1) &&
               std::all_of(s.choices.begin(), s.choices.end(), [&](const ProduceChoice& choice) {
                   return id(choice.recipe) && choice.option >= 0 && choice.option <= 8;
               }) &&
               s.legacyChoices.size() <= kMaximumEntries &&
               std::all_of(s.legacyChoices.begin(), s.legacyChoices.end(), [&](const LegacyProduceChoice& choice) {
                   return id(choice.recipe) && id(choice.item);
               }) &&
               Toggle(s.hatchCollect) && Toggle(s.cookCollect) && Toggle(s.cookAnyQuality) && Toggle(s.produceCollect) &&
               Range(s.interval, kInterval.low, kInterval.high) && Range(s.confirmWait, kConfirmWait.low, kConfirmWait.high);
    }

    std::string T(std::string_view key, std::string_view english) const { return text_->Text(key, english); }
    std::string F(std::string_view key, std::string_view english, std::initializer_list<std::string_view> arguments) const {
        return text_->Format(key, english, std::span<const std::string_view>(arguments.begin(), arguments.size()));
    }
    void Log(std::string_view message, CabbirdCoreLogLevelV1 level = CABBIRD_CORE_LOG_LEVEL_V1_WARNING) const noexcept {
        if (!core_ || !core_->log) return;
        try {
            const auto line = "HomeAutomation: " + std::string(message);
            core_->log(core_->user, level, StringView(line));
        } catch (...) {}
    }
    static std::string Label(int id, const std::string& name) { return name.empty() ? std::to_string(id) : name; }
    // Distinct egg kinds can share a localized name. Only qualify rows that would look identical.
    void DistinguishEggNames(std::vector<EggKind>& kinds) const {
        std::map<std::string, std::set<int>> ids;
        for (const auto& kind : kinds) ids[kind.name].insert(kind.id);
        for (auto& kind : kinds) {
            if (kind.name.empty() || ids.at(kind.name).size() < 2) continue;
            // JP pet_egg -> world_reborn_action -> world_reborn_pos, and the two Enzan egg descriptions.
            std::string source;
            if (kind.id >= 30102001 && kind.id <= 30102009) source = T("workshop.egg.tag.sprout_valley", "Sprout Valley");
            else if (kind.id >= 30202001 && kind.id <= 30202009) source = T("workshop.egg.tag.fliss_city", "Fliss City");
            else if (kind.id == 30101001) source = T("workshop.egg.tag.common", "Common");
            else if (kind.id == 30101002) source = T("workshop.egg.tag.lili_flower", "Lili Flower");
            if (!source.empty()) kind.name += " · " + source;
            kind.name += " (" + std::to_string(kind.id) + ")";
        }
    }
    static const CookJob* FindCook(const Settings& s, int recipe, int quality) {
        for (const auto& job : s.cook)
            if (job.recipe == recipe && job.quality == quality) return &job;
        return nullptr;
    }
    static CookJob* EditCook(Settings& s, int recipe, int quality) {
        for (auto& job : s.cook)
            if (job.recipe == recipe && job.quality == quality) return &job;
        if (s.cook.size() >= kCookEntries) return nullptr;
        s.cook.push_back({recipe, quality, 0, 0, {}});
        return &s.cook.back();
    }
    static std::map<int, int> Overrides(const CookJob& job) {
        std::map<int, int> result;
        if (job.custom)
            for (const auto& group : job.groups) result[group.group] = group.quality;
        return result;
    }
    bool Running() const { return hatching_ || cooking_ || producing_; }

    // ------------------------------------------------------------------------------------------
    // Game domain

    void Note(std::string line) {
        const auto now = std::time(nullptr);
        std::tm local{};
        char stamp[16]{};
        if (localtime_s(&local, &now) == 0 && std::strftime(stamp, sizeof(stamp), "%H:%M:%S  ", &local) > 0)
            line.insert(0, stamp);
        local_.log.push_back(std::move(line));
        while (local_.log.size() > kLogLines) local_.log.pop_front();
    }
    std::string RecipeName(int recipe) const {
        for (const auto& entry : local_.recipes) if (entry.id == recipe) return Label(recipe, entry.name);
        return std::to_string(recipe);
    }
    std::string ProduceName(int recipe) const {
        for (const auto& entry : local_.produce)
            if (entry.recipe == recipe) return Label(entry.item, entry.name);
        return std::to_string(recipe);
    }
    int ProduceCount(int recipe) const {
        for (const auto& entry : local_.produce)
            if (entry.recipe == recipe) return std::max(1, entry.count);
        return 1;
    }
    // A rising good shows the larger pre-rendered price with a red outline; anything else stays plain text.
    void PriceBadge(int percent) {
        if (percent > 0 && percent < 100 &&
            icons_->DrawAsset("assets/prices/p" + std::to_string(percent) + ".png")) return;
        Text(Price(percent));
    }
    // Production buildings are discovered once per home: every building whose production group is
    // not the cooking pot or the mill and whose page returns at least one product. The furnace, the
    // tannery, the tanning table and the weaving shop are found this way without their group ids.
    void Discover(Runtime& r) {
        const auto homes = HomeBuildings(r);
        const auto now = Clock::now();
        // A building whose page was not loaded yet when it was tried is retried every so often.
        if (!productionGroups_.empty() && homes.size() == buildingsSeen_ && now < nextDiscover_) return;
        nextDiscover_ = now + 20s;
        buildingsSeen_ = homes.size();
        std::set<std::int32_t> groups{layout_.workbenchGroup, layout_.studioGroup};
        auto* module = Products(r, Store(r));
        for (const auto& building : homes) {
            const auto group = ProductionGroup(r, building.id);
            if (group <= 0 || group == layout_.cookGroup || group == layout_.cookShopGroup ||
                group == layout_.millGroup)
                continue;
            if (!groups.contains(group)) {
                try {
                    const auto configs = PageList(r, module, building.id, -1);
                    if (std::none_of(configs.begin(), configs.end(), [](Object* config) { return config != nullptr; }))
                        continue;
                } catch (...) {
                    continue;
                }
                groups.insert(group);
            }
            if (!regionByGroup_.contains(group)) regionByGroup_[group] = RegionOf(r, building);
        }
        if (groups != productionGroups_) {
            std::string found;
            for (const auto group : groups) found += (found.empty() ? "" : ", ") + std::to_string(group);
            Log("production groups: " + found, CABBIRD_CORE_LOG_LEVEL_V1_INFO);
        }
        productionGroups_ = std::move(groups);
    }
    std::vector<Building> ProductionBuildings(Runtime& r) { return Buildings(r, productionGroups_); }
    int RegionOf(Runtime& r, const Building& building) const {
        for (const auto& rule : regionRules_)
            if (std::find(rule.buildIds.begin(), rule.buildIds.end(), building.id) != rule.buildIds.end())
                return rule.region;
        const auto name = BuildName(r, building.data);
        if (!name.empty())
            for (const auto& rule : regionRules_)
                for (const auto& known : rule.names)
                    if (!known.empty() && name.find(known) != std::string::npos) return rule.region;
        return 0;
    }
    void Refresh(Runtime& r, int detail, int produceDetail, const Settings& settings, bool display) {
        // A background task needs only its own sites and inputs. In particular,
        // checking eggs must not enumerate recipes or production buildings.
        if (display || producing_) Discover(r);
        if (display || hatching_) RefreshHatch(r, settings);
        if (display || cooking_) RefreshKitchen(r);
        if (display || producing_) {
            if (producing_ || produceTabSeen_)
                local_.produce = Catalog(r, layout_, productionGroups_, regionByGroup_, materialGroups_, productSites_);
            local_.benches = produce_.Sites(r, ProductionBuildings(r));
        }
        if (display) {
            RefreshMaterials(r, detail, settings);
            RefreshProduce(produceDetail, settings);
        }
    }

    void RefreshHatch(Runtime& r, const Settings& settings) {
        local_.stakes = hatchery_.Stakes(r);
        // While the home loads, a missing stake is not evidence of a withdrawal.
        local_.kinds = hatchery_.Kinds(r, hatching_ && !local_.stakes.empty(), local_.stakes, local_.hatch, hatchDetails_.load());
        DistinguishEggNames(local_.kinds);
        std::erase_if(local_.savedAffixLabels, [&](const auto& label) {
            return std::find(settings.eggAffixFilter.begin(), settings.eggAffixFilter.end(), label.first)
                == settings.eggAffixFilter.end();
        });
        for (const int id : settings.eggAffixFilter) {
            if (local_.savedAffixLabels.contains(id)) continue;
            try { local_.savedAffixLabels.emplace(id, hatchery_.AffixLabel(r, id)); }
            catch (...) { /* Keep the filter editable with its ID until the table is available. */ }
        }
    }

    void RefreshKitchen(Runtime& r) {
        local_.recipes = CookRecipes(r, layout_, cookSites_);
        // The dish item of each quality only changes with a game update; read it once per recipe.
        for (auto& recipe : local_.recipes) {
            auto found = cookProducts_.find(recipe.id);
            if (found == cookProducts_.end()) {
                std::array<int, kQualities> products{};
                for (int quality = 1; quality <= kQualities; ++quality)
                    if (const auto product = recipe.outputs[quality - 1]; product)
                        products[quality - 1] = RewardItem(r, product);
                found = cookProducts_.emplace(recipe.id, products).first;
            }
            recipe.products = found->second;
        }
        local_.pots = cook_.Sites(r, CookBuildings(r, layout_));
    }

    void RefreshMaterials(Runtime& r, int detail, const Settings& settings) {
        local_.cookPossible.clear();
        local_.cookQuality.clear();
        local_.detail = detail;
        local_.detailMaterials.clear();
        for (const auto& recipe : local_.recipes) {
            for (int quality = 1; quality <= kQualities; ++quality) {
                const int key = CookKey(recipe.id, quality);
                const auto* job = FindCook(settings, recipe.id, quality);
                if (key != detail && (!job || job->units <= 0)) continue;
                const auto selected = SelectCook(r, recipe, quality,
                    job ? Overrides(*job) : std::map<int, int>{}, settings.cookAnyQuality != 0);
                local_.cookPossible[key] = selected.possible;
                local_.cookQuality[key] = selected.quality;
                if (key == detail) local_.detailMaterials = selected.materials;
            }
        }
    }
    // The production table: what the stock makes through every step and the step table of the
    // picked product. ProduceLeft belongs to the running task and is not touched here.
    void RefreshProduce(int produceDetail, const Settings& settings) {
        local_.produceDetail = produceDetail;
        local_.produceSteps.clear();
        if (!producing_ && !produceTabSeen_) return;
        ApplyChoices(settingsSeen_);
        local_.producePossible.clear();
        if (local_.produce.empty()) return;
        std::map<int, int> stock;
        std::map<int, std::string> names;
        for (const auto& product : local_.produce) {
            stock[product.item] = product.stock;
            names[product.item] = product.name;
            for (const auto& material : product.materials) {
                stock[material.item] = material.have;
                names[material.item] = material.name;
            }
        }
        const auto products = produce::Index(local_.produce);
        const auto productsWithoutFurnace = produce::Index(local_.produce,
            [](const Product& product) { return !FurnaceProduct(product); });
        for (const auto& product : local_.produce) {
            if (local_.producePossible.size() >= kMaximumEntries) break;
            std::map<int, const Product*> special;
            const std::map<int, const Product*>* recipes = &productsWithoutFurnace;
            if (FurnaceProduct(product)) {
                special = productsWithoutFurnace;
                special[product.item] = &product;
                recipes = &special;
            }
            local_.producePossible[product.item] =
                produce::MaxCraft(*recipes, product, stock, static_cast<int>(kMaximumUnits), product.item);
        }
        const auto& targets = producing_ ? produceRun_ : settings;
        if (produceDetail <= 0) return;
        const auto product = std::find_if(local_.produce.begin(), local_.produce.end(),
            [&](const Product& entry) { return entry.item == produceDetail; });
        if (product == local_.produce.end()) return;
        int units = 1;
        for (const auto& job : targets.produce)
            if (job.recipe == product->recipe) units = std::max(1, job.units);
        std::map<int, const Product*> special;
        const std::map<int, const Product*>* detailRecipes = &productsWithoutFurnace;
        if (FurnaceProduct(*product)) {
            special = productsWithoutFurnace;
            special[product->item] = &*product;
            detailRecipes = &special;
        }
        auto detailStock = stock;
        detailStock.erase(product->item);
        produce::Breakdown(*detailRecipes, names, product->item, units, 0, detailStock, local_.produceSteps, 96);
    }

    struct Messages {
        const char *noSiteKey, *noSite, *sentKey, *sent, *refusedKey, *refused, *doneKey, *done, *shortKey, *shortage;
    };
    static constexpr Messages kCookMessages{
        "workshop.log.cook_no_site", "Cooking stopped: no cooking pot in the home",
        "workshop.log.cooked", "Cooking {0} x{1}", "workshop.log.cook_refused", "{0} was not taken, skipped this run",
        "workshop.log.cook_done", "Cooking finished: every target is done",
        "workshop.log.cook_short", "Cooking stopped: not enough materials for the remaining targets"};

    // Units of every unlocked recipe the stock allows at each quality with same-quality materials.
    void ScanCook(Runtime& r) {
        local_.cookScan.clear();
        for (const auto& recipe : local_.recipes) {
            if (recipe.locked) continue;
            auto& row = local_.cookScan[recipe.id];
            for (int quality = 1; quality <= kQualities; ++quality) {
                row[quality - 1] = -1;
                if (!recipe.outputs[quality - 1]) continue;
                const auto materials = CookMaterials(r, recipe, quality, {});
                int possible = materials.empty() ? 0 : INT32_MAX;
                for (const auto& material : materials) possible = std::min(possible, material.per > 0 ? material.have / material.per : 0);
                row[quality - 1] = possible;
            }
        }
    }

    std::optional<home_schedule::Wake> TickHatch(Runtime& r) {
        const auto [sent, collected, cancelled, skipped, missingCard, cardError, wake, confirmed] =
            hatchery_.Tick(r, hatchRun_.eggKinds, hatchRun_.eggPicks, settingsSeen_.hatchCollect != 0,
                           settingsSeen_.confirmWait, settingsSeen_.eggAffixFilter, hatchRun_.eggPrismatic,
                           settingsSeen_.prismaticEggGuids, settingsSeen_.prismaticOwner);
        if (confirmed && ConsumeEgg(hatchRun_.eggPicks, *confirmed)) {
            std::scoped_lock guard(lock_);
            ConsumeEgg(persisted_.eggPicks, *confirmed);
            eggDeductions_.push_back(*confirmed);
            SaveTargets();
        }
        if (!cardError.empty() && !hatchCardWarned_) {
            hatchCardWarned_ = true;
            Log("catch cards unreadable, skipping prismatic picks and using unchecked defaults for others: " + cardError);
        }
        if (confirmed) {
            ++local_.hatched;
            cabbird::plugins::usage::Used(512);
        }
        local_.collected += static_cast<std::uint64_t>(collected);
        if (confirmed) Note(F("workshop.log.hatch_sent", "Queued {0} eggs", {"1"}));
        if (collected > 0) Note(F("workshop.log.hatch_collected", "Collected {0} hatches", {std::to_string(collected)}));
        if (cancelled > 0)
            Note(F("workshop.log.hatch_cancelled", "{0} eggs removed from the queue will be skipped this run",
                   {std::to_string(cancelled)}));
        // Eggs without cards are skipped and the run goes on collecting; they go out once cards are added.
        // Counted only with the home loaded, and logged once each time skipping starts, not every check.
        if (!local_.stakes.empty()) {
            if (skipped > 0 && local_.cardSkipped == 0) {
                Note(F("workshop.hatch.card_skipped", "{0} eggs skipped for lack of catch cards. Restock the default or prismatic card",
                       {std::to_string(skipped)}));
                Log("skipping " + std::to_string(skipped) + " eggs: no catch card " + std::to_string(missingCard) + " left",
                    CABBIRD_CORE_LOG_LEVEL_V1_INFO);
            }
            local_.cardSkipped = skipped;
            hatchHome_ = {true, false};
        } else if (!WaitForHome(hatchHome_)) {
            hatching_ = false;
            Note(T("workshop.log.no_stake", "Hatching stopped: no hatch stake in the home"));
        }
        if (hatchRun_.eggKinds.empty() && hatchRun_.eggPicks.empty() &&
            (!settingsSeen_.hatchCollect || (!local_.stakes.empty() && local_.hatch.current.empty() &&
                std::none_of(local_.stakes.begin(), local_.stakes.end(), [](const auto& stake) { return stake.queued; }))))
            hatching_ = false;
        if (!hatching_ || hatchHome_.waiting) return std::nullopt;
        return wake;
    }

    home_production::Policy TargetPolicy(const Settings& s) const {
        return {s.balanceTargets != 0, s.protectAdvanced ? &basicByAdvanced_ : nullptr};
    }

    std::optional<home_schedule::Wake> TickCook(Runtime& r) {
        std::vector<std::pair<Order, int>> orders;
        for (const auto& job : cookRun_.cook) {
            const auto left = local_.cookLeft.find(CookKey(job));
            if (left == local_.cookLeft.end()) continue;
            const auto recipe = std::find_if(local_.recipes.begin(), local_.recipes.end(), [&](const CookRecipe& e) { return e.id == job.recipe; });
            if (recipe == local_.recipes.end() || recipe->locked) continue;
            const auto selected = SelectCook(r, *recipe, job.quality, Overrides(job), cookRun_.cookAnyQuality != 0,
                                             cookRun_.cookWait != 0);
            if (!selected.product) continue;
            Order order{CookKey(job), job.recipe, selected.product, {}, {}};
            for (const auto& material : selected.materials) {
                order.items.push_back(material.item);
                order.per.push_back(material.per);
            }
            orders.emplace_back(std::move(order), left->second);
        }
        const auto result = cook_.Tick(r, CookBuildings(r, layout_), orders,
            [&](int building, int recipe) { return cookSites_[recipe].contains(building); }, true, settingsSeen_.cookCollect != 0,
                                       settingsSeen_.confirmWait, {}, TargetPolicy(cookRun_));
        local_.cookWaiting = result.outcome == Outcome::Idle && home_production::WaitForSupply(
            cookRun_.cookWait, !local_.cookLeft.empty(), cook_.Refused(), result.missingStock) &&
            std::none_of(local_.pots.begin(), local_.pots.end(), [&](const auto& site) {
                return site.left > 0 || (settingsSeen_.cookCollect && site.done > 0);
            });
        Account(result, local_.cookLeft, local_.cooked, cooking_, cookHome_, local_.cookWaiting, local_.pots, settingsSeen_.cookCollect != 0,
            [&](int key) { return RecipeName(key / 10); }, kCookMessages);
        if (!cooking_ || cookHome_.waiting) return std::nullopt;
        if (local_.cookWaiting) return home_schedule::Timed(home_production::kSupplyRecheckSeconds);
        return result.wake;
    }

    // Orders the recipes the plan still needs, materials first, so a missing board or ingot is made
    // before the product that needs it. Stock plus the units already queued count as covered. The
    // target asks for new units: copies already in the bag do not shorten the order.
    std::optional<home_schedule::Wake> TickProduce(Runtime& r) {
        ApplyChoices(settingsSeen_);
        const auto products = produce::Index(local_.produce);
        std::map<int, int> stock, inflight;
        for (const auto& product : local_.produce) {
            stock[product.item] = product.stock;
            for (const auto& material : product.materials) stock[material.item] = material.have;
        }
        const bool collect = settingsSeen_.produceCollect && settingsSeen_.collectRegions;
        bool working{};
        std::set<std::uint32_t> excludedFromCollect;
        const auto buildings = ProductionBuildings(r);
        for (const auto& building : buildings) {
            if (collect && settingsSeen_.collectRegions != 127) {
                const auto group = regionByGroup_.find(ProductionGroup(r, building.id));
                const int region = group != regionByGroup_.end() ? group->second : 0;
                if (!(settingsSeen_.collectRegions & (1 << region))) excludedFromCollect.insert(building.guid);
            }
            for (auto* entry : QueueItems(r, building.data)) {
                const auto recipe = static_cast<int>(r.Read<std::uint32_t>(entry, "productId", "System.UInt32"));
                // Same counters as mill::Progress: remaining and finished but not yet collected.
                const auto left = r.Read<std::uint32_t>(entry, "totalCount", "System.UInt32");
                const auto done = r.Read<std::uint32_t>(entry, "finishCount", "System.UInt32");
                auto& queued = inflight[recipe];
                queued = produce::Saturate(static_cast<std::int64_t>(queued) + left + done);
                if (left || (collect && done && !excludedFromCollect.contains(building.guid))) working = true;
            }
        }
        auto planned = stock;
        for (const auto& product : local_.produce)
            planned[product.item] = produce::SaturatingAdd(planned[product.item],
                produce::SaturatingMul(inflight[product.recipe], std::max(1, product.count)));
        if (settingsSeen_.produceMode == 1) {
            std::set<int> rising;
            for (const auto& product : local_.produce)
                if (activeProduceRegions_.contains(product.region) && product.price > 0 && !product.locked && !product.materials.empty())
                    rising.insert(product.recipe);
            if (!local_.produce.empty()) ReconcileRisingTargets(rising_, local_.produceLeft, rising, settingsSeen_.risingUnits);
        }
        std::set<int> excluded;
        for (const auto& product : local_.produce)
            if (FurnaceProduct(product)) excluded.insert(product.item);
        produce::Planner planner(products, std::move(planned), std::move(excluded));
        for (const auto& [recipe, units] : local_.produceLeft) {
            if (units <= 0) continue;
            const auto product = std::find_if(local_.produce.begin(), local_.produce.end(),
                [&](const Product& entry) { return entry.recipe == recipe; });
            if (product != local_.produce.end() && !product->locked) planner.Add(product->item, units);
        }
        std::vector<std::pair<Order, int>> orders;
        for (const int item : planner.Order()) {
            const auto product = products.find(item);
            if (product == products.end() || product->second->locked) continue;
            // Queued intermediates were credited to planned stock before expanding the recipes.
            const int wanted = planner.Crafts().at(item);
            if (wanted <= 0) continue;
            auto order = ProductionOrder(*product->second);
            if (order.items.empty()) continue;
            orders.emplace_back(std::move(order), wanted);
        }
        const auto result = produce_.Tick(r, buildings, orders,
            [&](int building, int recipe) { return productSites_[recipe].contains(building); }, false, collect,
                                          settingsSeen_.confirmWait, excludedFromCollect,
                                          settingsSeen_.produceMode == 0 ? TargetPolicy(produceRun_) : home_production::Policy{});
        AccountProduce(result, working);
        if (!producing_ || produceHome_.waiting) return std::nullopt;
        if (local_.produceWaiting) return home_schedule::Timed(home_production::kSupplyRecheckSeconds);
        return result.wake;
    }

    void AccountProduce(const OrderResult& result, bool working) {
        local_.produceWaiting = false;
        local_.collected += static_cast<std::uint64_t>(std::max(0, result.collected));
        if (result.outcome == Outcome::NoSite) {
            if (WaitForHome(produceHome_)) return;
            producing_ = false;
            activeProduceRegions_.clear();
            Note(T("produce.log.no_site", "Production stopped: no production building in the home"));
            return;
        }
        produceHome_ = {true, false};
        if (const int key = result.confirmedKey; key > 0) {
            const int units = produce::SaturatingMul(result.confirmedUnits, ProduceCount(key));
            if (result.confirmedUnits > 0) cabbird::plugins::usage::Used(2048);
            Note(F("produce.log.crafted", "Crafted {0} x{1}", {ProduceName(key), std::to_string(units)}));
            // Only the targets count on the running line; intermediates are only logged.
            if (auto it = local_.produceLeft.find(key); it != local_.produceLeft.end()) {
                if (settingsSeen_.produceMode == 0) ConfirmTarget(false, key, units);
                local_.produced += static_cast<std::uint64_t>(std::max(0, units));
                if ((it->second -= units) <= 0) local_.produceLeft.erase(it);
            }
        }
        if (const int key = result.refusedKey; key > 0)
            Note(F("produce.log.refused", "{0} was not taken, skipped this run", {ProduceName(key)}));
        if (local_.produceLeft.empty()) {
            // Everything was ordered: stay until the queues are collected, then finish.
            if (working) return;
            if (settingsSeen_.produceMode == 1) return;
            producing_ = false;
            activeProduceRegions_.clear();
            Note(T("produce.log.done", "Production finished: every target is done"));
            return;
        }
        // Fixed targets stop when no more can be made. Continuous rising-goods runs wait for
        // materials or the next day's products while keeping their selected categories active.
        if (result.outcome == Outcome::Idle && !working && settingsSeen_.produceMode != 1) {
            if (home_production::WaitForSupply(produceRun_.produceWait, !local_.produceLeft.empty(),
                                               produce_.Refused(), result.missingStock)) {
                local_.produceWaiting = true;
                return;
            }
            producing_ = false;
            activeProduceRegions_.clear();
            Note(T("produce.log.short", "Production stopped: not enough materials for the remaining targets"));
        }
    }

    // Applies one order tick to a cooking or goods run and stops it when it is done or stuck (endless: never).
    template<class Name>
    void Account(const OrderResult& result, std::map<int, int>& left, std::uint64_t& ordered, bool& running, Home& home, bool endless,
                 const std::vector<Site>& sites, bool collect, Name&& name, const Messages& m) {
        local_.collected += static_cast<std::uint64_t>(std::max(0, result.collected));
        if (result.outcome == Outcome::NoSite) {
            if (WaitForHome(home)) return;
            running = false;
            Note(T(m.noSiteKey, m.noSite));
            return;
        }
        home = {true, false};
        if (const int key = result.confirmedKey; key > 0) {
            ConfirmTarget(true, key, result.confirmedUnits);
            if (result.confirmedUnits > 0) cabbird::plugins::usage::Used(1024);
            ordered += static_cast<std::uint64_t>(std::max(0, result.confirmedUnits));
            if (auto it = left.find(key); it != left.end() && (it->second -= result.confirmedUnits) <= 0) left.erase(it);
            Note(F(m.sentKey, m.sent, {name(key), std::to_string(result.confirmedUnits)}));
        }
        if (const int key = result.refusedKey; key > 0) Note(F(m.refusedKey, m.refused, {name(key)}));
        // Full with no target left: the queues may only hold finished products nobody collects.
        if (result.outcome != Outcome::Idle && !(result.outcome == Outcome::Full && left.empty())) return;
        int busy = 0;
        for (const auto& site : sites) busy += site.left + (collect ? site.done : 0);
        if (busy > 0 || endless) return;
        running = false;
        Note(left.empty() ? T(m.doneKey, m.done) : T(m.shortKey, m.shortage));
    }

    void Execute(Runtime& r, const Command& command) {
        switch (command.kind) {
        case Kind::StartHatch:
            hatchRun_ = settingsSeen_ = command.settings;
            hatchery_.Reset();
            local_.cardSkipped = 0;
            hatchCardWarned_ = false;
            nextTick_ = {};
            hatching_ = true;
            hatchHome_ = {command.resumed, false};
            Note(command.resumed ? T("workshop.log.hatch_resumed", "Hatching picked up from the last session")
                                 : T("workshop.log.hatch_start", "Hatching started"));
            break;
        case Kind::StopHatch:
            if (hatching_) Note(T("workshop.log.hatch_stop", "Hatching stopped"));
            hatching_ = false;
            local_.cardSkipped = 0;
            break;
        case Kind::StartCook:
            cookRun_ = settingsSeen_ = command.settings;
            local_.cookWaiting = false;
            cook_.Reset();
            nextTick_ = {};
            local_.cookLeft.clear();
            for (const auto& job : cookRun_.cook) if (job.units > 0) local_.cookLeft[CookKey(job)] = job.units;
            cooking_ = true;
            cookHome_ = {command.resumed, false};
            Note(command.resumed ? T("workshop.log.cook_resumed", "Cooking picked up from the last session")
                                 : T("workshop.log.cook_start", "Cooking started"));
            break;
        case Kind::StopCook:
            if (cooking_) Note(T("workshop.log.cook_stop", "Cooking stopped"));
            cooking_ = false;
            break;
        case Kind::StartProduce: {
            local_.produceWaiting = false;
            const bool fresh = !producing_;
            if (fresh) {
                produce_.Reset();
                local_.produceLeft.clear();
                local_.produced = 0;
                rising_.clear();
                produceHome_ = {command.resumed, false};
            }
            produceRun_ = settingsSeen_ = command.settings;
            const int region = std::clamp(command.produceRegion, 0, 6);
            SetProduceRegion(activeProduceRegions_, region, true);
            if (command.resumed && fresh) {
                for (const auto& job : produceRun_.produce) if (job.units > 0) local_.produceLeft[job.recipe] = job.units;
            } else if (produceRun_.produceMode == 0) {
                for (const auto& job : produceRun_.produce) {
                    if (job.units <= 0) continue;
                    const auto product = std::find_if(local_.produce.begin(), local_.produce.end(),
                        [&](const Product& entry) { return entry.recipe == job.recipe; });
                    if (product != local_.produce.end() && product->region == region)
                        local_.produceLeft[job.recipe] = job.units;
                }
            }
            if (command.resumed && fresh && risingResume_) {
                rising_ = std::move(risingResume_->first);
                local_.produceLeft = std::move(risingResume_->second);
                risingResume_.reset();
            }
            producing_ = true;
            nextTick_ = {};
            if (!fresh) produceHome_ = {true, false};
            Note(command.resumed ? T("produce.log.resumed", "Production picked up from the last session")
                                 : T("produce.log.start", "Production started"));
            break;
        }
        case Kind::StopProduce: {
            const int region = std::clamp(command.produceRegion, 0, 6);
            SetProduceRegion(activeProduceRegions_, region, false);
            for (auto it = local_.produceLeft.begin(); it != local_.produceLeft.end();) {
                const auto product = std::find_if(local_.produce.begin(), local_.produce.end(),
                    [&](const Product& entry) { return entry.recipe == it->first; });
                if (product != local_.produce.end() && product->region == region) it = local_.produceLeft.erase(it);
                else ++it;
            }
            if (activeProduceRegions_.empty()) {
                if (producing_) Note(T("produce.log.stop", "Production stopped"));
                producing_ = false;
                produce_.Reset();
                rising_.clear();
            }
            break;
        }
        case Kind::ScanCook:
            ScanCook(r);
            break;
        case Kind::Refresh:
            settingsSeen_ = command.settings;
            produceTabSeen_ = command.produceTab;
            Refresh(r, command.detail, command.produceDetail, command.settings, true);
            break;
        case Kind::Options:
            settingsSeen_ = command.settings;
            produceTabSeen_ = command.produceTab;
            // A shorter interval applies from now instead of after the tick already planned.
            if (Running())
                nextTick_ = std::min(nextTick_, Clock::now() +
                    std::chrono::duration_cast<Clock::duration>(std::chrono::duration<float>(settingsSeen_.interval)));
            break;
        }
    }
    static CabbirdStatusV1 CABBIRD_CALL Work(void* raw, const CabbirdIl2CppApiV2* api) noexcept {
        auto& p = *static_cast<Panel*>(raw);
        try {
            if (!api || api->struct_size < sizeof(*api) || api->api_version != 2) return Status(CABBIRD_STATUS_V1_UNAVAILABLE);
            const auto view = home::LookupApi(*api, p.metadata_);
            Runtime runtime(view, &p.metadata_);
            const auto now = Clock::now();
            // Ahead of the layout check: unticking resume is saved even while the layout data is broken.
            if (!p.resumed_.empty() && !p.resumeEnabled_.load()) p.resumed_.clear();
            try {
                native::Require(p.layoutError_.empty(), p.layoutError_);
                if (!p.resumed_.empty()) {
                    // Ahead of anything the player asked meanwhile, so a start or stop of theirs still wins.
                    p.work_.insert(p.work_.begin(), p.resumed_.begin(), p.resumed_.end());
                    p.resumed_.clear();
                }
                // One by one: a failed refresh must not drop a stop queued behind it.
                std::exception_ptr failed;
                for (const auto& command : p.work_)
                    try { p.Execute(runtime, command); } catch (...) { if (!failed) failed = std::current_exception(); }
                if (failed) std::rethrow_exception(failed);
                if (p.Running() && now >= p.nextTick_) {
                    // Collect toggles, interval and confirm wait follow the latest settings; targets stay as started.
                    p.nextTick_ = now + std::chrono::duration_cast<Clock::duration>(std::chrono::duration<float>(p.settingsSeen_.interval));
                    const bool display = p.panelDrawn_.exchange(false);
                    // A final explicit refresh already read these exact inputs.
                    if (p.work_.empty() || p.work_.back().kind != Kind::Refresh)
                        p.Refresh(runtime, p.local_.detail, p.local_.produceDetail, p.settingsSeen_, display);
                    double pause = std::numeric_limits<double>::infinity();
                    const auto observe = [&](const std::optional<home_schedule::Wake>& wake) {
                        if (wake) pause = std::min(pause, home_schedule::PauseSeconds(*wake, p.settingsSeen_.interval));
                    };
                    if (p.hatching_) observe(p.TickHatch(runtime));
                    if (p.cooking_) observe(p.TickCook(runtime));
                    if (p.producing_) observe(p.TickProduce(runtime));
                    if (p.Running() && std::isfinite(pause))
                        p.nextTick_ = Clock::now() +
                            std::chrono::milliseconds(static_cast<long long>(pause * 1000.0 + 0.5));
                    // Every running task waits for the home: look again in a while, not every interval.
                    if (p.Running() && (!p.hatching_ || p.hatchHome_.waiting) && (!p.cooking_ || p.cookHome_.waiting) &&
                        (!p.producing_ || p.produceHome_.waiting))
                        p.nextTick_ = std::max(p.nextTick_, now + 10s);
                }
                p.local_.error.clear();
            } catch (const std::exception& error) {
                if (p.local_.error != error.what()) p.Log(error.what());
                p.local_.error = error.what();
                if (p.Running()) p.nextTick_ = now + 3s;
            }
            p.work_.clear();
            p.local_.hatching = p.hatching_;
            p.local_.cooking = p.cooking_;
            p.local_.producing = p.producing_;
            cabbird::plugins::usage::EnabledMask(3584, static_cast<std::uint16_t>(
                (p.hatching_ ? 512 : 0) | (p.cooking_ ? 1024 : 0) | (p.producing_ ? 2048 : 0)));
            p.local_.produceRegions = 0;
            p.local_.produceRegions = ProduceRegionMask(p.activeProduceRegions_);
            p.SaveResume();
            ++p.local_.version;
            return sdk::Ok();
        } catch (...) {
            p.work_.clear();
            return Status(CABBIRD_STATUS_V1_FAILED);
        }
    }

    // ------------------------------------------------------------------------------------------
    // Render domain

    void Send(Kind kind, int region = -1) {
        Command command{kind, settings_, detail_, produceDetail_, false, produceTab_};
        command.produceRegion = region;
        outbox_.push_back(std::move(command));
    }
    // Both domains publish under lock_. Queue only schedules the worker write. Preserve
    // acknowledgements while the panel is hidden, including through a concurrent options edit.
    static void Deduct(Settings& settings, bool cook, int key, int units) {
        if (cook) {
            for (auto& job : settings.cook)
                if (CookKey(job) == key) job.units = std::max(0, job.units - units);
        } else {
            for (auto& job : settings.produce)
                if (job.recipe == key) job.units = std::max(0, job.units - units);
        }
    }
    void SaveTargets() {
        if (!config_.Queue(Json(persisted_))) Log("workshop settings could not be queued for saving");
    }
    void ConfirmTarget(bool cook, int key, int units) {
        std::scoped_lock guard(lock_);
        Deduct(persisted_, cook, key, units);
        deductions_[{cook, key}] += units;
        SaveTargets();
    }
    void Exchange() {
        std::unique_lock guard(lock_, std::try_to_lock);
        if (!guard) return;
        for (const auto& [target, units] : deductions_) Deduct(settings_, target.first, target.second, units);
        deductions_.clear();
        for (const auto& pick : eggDeductions_) ConsumeEgg(settings_.eggPicks, pick);
        eggDeductions_.clear();
        if (settingsDirty_) {
            persisted_ = settings_;
            SaveTargets();
            settingsDirty_ = false;
        }
        inbox_.insert(inbox_.end(), outbox_.begin(), outbox_.end());
        outbox_.clear();
        if (status_.version != shown_.version) shown_ = status_;
    }
    void Text(const std::string& text) { Wrapped(text); }
    void Wrapped(const std::string& text) { ui_->text_wrapped(ui_->user, StringView(text)); }
    void SameLine() { ui_->same_line(ui_->user, 0, -1); }
    bool Button(const std::string& label, bool enabled = true) {
        return ui_->button_enabled(ui_->user, StringView(label), 0, 0, enabled) != 0;
    }
    bool Selected(const std::string& label, bool selected) {
        return ui_->button_selected ? ui_->button_selected(ui_->user, StringView(label), 0, 0, selected, 1) != 0
                                    : ui_->button(ui_->user, StringView((selected ? "> " : "") + label), 0, 0) != 0;
    }
    void Check(const std::string& label, int& value) { ui_->checkbox(ui_->user, StringView(label), &value); }
    bool Column() { return ui_->table_next_column(ui_->user) != 0; }
    static std::string Price(int percent) {
        return percent > 0 ? "+" + std::to_string(percent) + "%" : percent < 0 ? std::to_string(percent) + "%" : "-";
    }
    // Quality 1..5 as buttons, the chosen one highlighted; counts (from a scan) follow each quality.
    bool QualityButtons(const std::string& id, int& quality, const std::array<int, kQualities>* counts) {
        bool changed{}, first{true};
        for (int q = 1; q <= kQualities; ++q) {
            if (counts && (*counts)[q - 1] < 0) continue;
            if (!std::exchange(first, false)) SameLine();
            const auto label = (counts ? std::to_string(q) + ":" + std::to_string((*counts)[q - 1]) : std::to_string(q)) +
                               "##" + id + "-" + std::to_string(q);
            if (Selected(label, quality == q) && quality != q) {
                quality = q;
                changed = true;
            }
        }
        return changed;
    }
    void ReviewPlan(Kind start, int region) {
        const auto& s = settings_;
        std::int64_t total{};
        if (start == Kind::StartHatch) {
            std::size_t continuous = s.eggKinds.size();
            for (const auto& pick : s.eggPicks) {
                if (!MatchesEggFilter(pick.affixes, s.eggAffixFilter)) continue;
                if (!pick.units) ++continuous;
                total += pick.units;
            }
            Text(F("workshop.review.eggs", "Fixed target: {0} eggs · continuous: {1} selections",
                   {std::to_string(total), std::to_string(continuous)}));
            if (!s.eggAffixFilter.empty()) Text(T("workshop.review.filtered", "Only eggs matching the affix filter will hatch"));
            const auto owner = shown_.hatch.owner;
            const bool current = owner && (!s.prismaticOwner || s.prismaticOwner == owner);
            const auto selected = [&](const auto& egg) {
                if (!MatchesEggFilter(egg.affixes, s.eggAffixFilter)) return false;
                if (std::find(s.eggKinds.begin(), s.eggKinds.end(), egg.kind) != s.eggKinds.end()) return true;
                return std::any_of(s.eggPicks.begin(), s.eggPicks.end(), [&](const EggPick& pick) {
                    return pick.kind == egg.kind && pick.affixes == egg.affixes;
                });
            };
            const auto groups = std::count_if(s.eggPrismatic.begin(), s.eggPrismatic.end(), selected);
            const auto& shiny = shown_.hatch.shiny;
            const auto individuals = !current ? 0 : std::count_if(shiny.begin(), shiny.end(), [&](const VisibleEgg& egg) {
                return selected(egg) && std::find(s.prismaticEggGuids.begin(), s.prismaticEggGuids.end(), egg.guid) !=
                                            s.prismaticEggGuids.end();
            });
            Text(F("workshop.review.cards", "Prismatic card choices: {0} groups, {1} individual eggs",
                   {std::to_string(groups), std::to_string(individuals)}));
            Text(T("workshop.review.hatch", "Each egg uses its assigned card. Eggs without enough cards are skipped"));
        } else if (start == Kind::StartCook) {
            for (const auto& job : s.cook) total += job.units;
            Text(F("workshop.review.cook", "Cook {0} portions using the selected ingredients, subject to stock",
                   {std::to_string(total)}));
        } else if (s.produceMode) {
            Text(F("workshop.review.rising", "Track rising goods in this category, {0} units each",
                   {std::to_string(s.risingUnits)}));
        } else {
            for (const auto& job : s.produce)
                if (std::any_of(shown_.produce.begin(), shown_.produce.end(), [&](const Product& p) {
                        return p.region == region && p.recipe == job.recipe;
                    })) total += job.units;
            Text(F("workshop.review.produce", "Make {0} units in this category", {std::to_string(total)}));
        }
        if (start == Kind::StartProduce)
            Text(T("workshop.review.steps", "Materials and any necessary intermediate products will be used as stock allows"));
    }

    void StartStop(bool running, Kind start, Kind stop, bool ready, int region = -1) {
        if (start != Kind::StartProduce) clearRegion_ = -1;
        ready = ready && layoutError_.empty();
        if (review_ && (running || !ready || review_->kind != start || review_->produceRegion != region ||
                        review_->settings != settings_)) review_.reset();
        if (running) {
            if (Button(T("workshop.action.stop", "Stop"))) Send(stop, region);
        } else if (!review_) {
            if (Button(T("workshop.action.start", "Review plan"), ready)) {
                review_.emplace();
                review_->kind = start;
                review_->produceRegion = region;
                review_->settings = settings_;
            }
        } else {
            ReviewPlan(start, region);
            if (Button(T("workshop.action.confirm", "Confirm and start"))) {
                Send(start, region);
                review_.reset();
            }
            SameLine();
            if (Button(T("action.cancel", "Cancel") + "##workshop")) review_.reset();
        }
    }

    bool HatchSection(bool& open, const std::string& label, const char* id) {
        if (Button((open ? "- " : "+ ") + label + "###" + id)) open = !open;
        return open;
    }
    void DrawHatchOverview() {
        auto& s = settings_;
        const auto& list = shown_.hatch;
        const auto label = [&](const VisibleEgg& egg) {
            const auto name = egg.name.empty() ? T("workshop.col.egg", "Egg") : egg.name;
            return egg.card == kPrismaticCard ? F("workshop.hatch.with_card", "{0} · Prismatic card", {name}) : name;
        };
        if (HatchSection(shinyOpen_, F("workshop.hatch.individual", "Prismatic cards by egg ({0})",
                {std::to_string(list.shiny.size())}), "hatch-individual")) {
            const bool otherOwner = s.prismaticOwner && list.owner != s.prismaticOwner && !s.prismaticEggGuids.empty();
            if (otherOwner)
                Wrapped(T("workshop.hatch.other_owner", "Another character owns this selection. Clear it to choose new eggs."));
            if (!s.prismaticEggGuids.empty() && Button(T("workshop.hatch.clear_cards", "Clear individual card choices"))) {
                s.prismaticEggGuids.clear();
                s.prismaticOwner = 0;
            }
            const auto eggs = ui_items::Page(ui_, *text_, list.shiny, 12, shinyPage_, "hatch-shiny");
            std::size_t position = 12 * shinyPage_;
            if (!otherOwner && list.owner) for (const auto& egg : eggs) {
                const bool guaranteed = std::binary_search(egg.affixes.begin(), egg.affixes.end(), 6);
                const auto kind = guaranteed ? T("workshop.hatch.guaranteed", "Guaranteed shiny")
                                             : T("workshop.hatch.chance", "Shiny rate up");
                const auto id = std::to_string(egg.guid);
                const auto title = F("workshop.hatch.one", "{0} · {1} · #{2}", {label(egg), kind, std::to_string(++position)}) + "###egg-card-" + id;
                auto& chosen = s.prismaticEggGuids;
                const auto at = std::find(chosen.begin(), chosen.end(), egg.guid);
                int checked = at != chosen.end();
                if (!ui_->checkbox(ui_->user, StringView(title), &checked)) continue;
                if (checked && at == chosen.end() && chosen.size() < kMaximumEntries) {
                    s.prismaticOwner = list.owner;
                    chosen.push_back(egg.guid);
                } else if (!checked && at != chosen.end()) chosen.erase(at);
            }
        }
        auto details = hatchDetails_.load();
        HatchSection(details, F("workshop.hatch.current", "Currently hatching ({0})", {std::to_string(list.current.size())}),
                     "hatch-current");
        if (details != hatchDetails_.exchange(details)) nextRefresh_ = {};
        if (!details) return;
        for (const auto& egg : ui_items::Page(ui_, *text_, list.current, 4, hatchingPage_, "hatch-current")) {
            const auto stake = std::find_if(shown_.stakes.begin(), shown_.stakes.end(),
                                            [&](const Stake& item) { return item.guid == egg.stake; });
            if (stake == shown_.stakes.end()) Wrapped(label(egg));
            else Wrapped(F("workshop.hatch.stake_egg", "Stake #{0} · {1}",
                           {std::to_string(1 + (stake - shown_.stakes.begin())), label(egg)}));
            const auto at = list.info.find(egg.kind);
            if (at == list.info.end()) continue;
            const auto& info = at->second;
            if (!info.description.empty()) Wrapped(info.description);
            const auto append = [&](std::string& row, const std::string& name, double percent) {
                char buffer[32]{};
                std::snprintf(buffer, sizeof(buffer), "%.2f", percent);
                if (!row.empty()) row += "  ";
                row += F("workshop.hatch.weight", "{0} {1}%", {name, buffer});
            };
            std::string species, rarity;
            std::int64_t total{};
            for (const auto& entry : info.species) total += entry.second;
            if (total > 0) for (const auto& [name, weight] : info.species)
                append(species, name, 100.0 * weight / static_cast<double>(total));
            // Grade identifiers match the game's probability columns.
            constexpr const char* grades[]{"SSR", "SR", "R5", "R4", "R3", "R2", "R1"};
            for (std::size_t i{}; i < info.rarity.size(); ++i)
                if (info.rarity[i]) append(rarity, grades[i], info.rarity[i] / 100.0);
            if (!rarity.empty()) Wrapped(F("workshop.hatch.rarity", "Rarity {0}", {rarity}));
            if (!species.empty()) Wrapped(F("workshop.hatch.possible", "Hatchable Kibo (estimated) {0}", {species}));
        }
    }
    void DrawHatch() {
        auto& s = settings_;
        const bool running = shown_.hatching;
        StartStop(running, Kind::StartHatch, Kind::StopHatch, (!s.eggKinds.empty() || !s.eggPicks.empty()));
        if (running) {
            SameLine();
            Text(F("workshop.hatch.running", "Running, {0} eggs queued", {std::to_string(shown_.hatched)}));
            if (shown_.cardSkipped > 0) {
                SameLine();
                Text(F("workshop.hatch.card_skipped", "{0} eggs skipped for lack of catch cards. Restock the default or prismatic card",
                       {std::to_string(shown_.cardSkipped)}));
            }
        }
        if (shown_.stakes.empty()) Text(T("workshop.hatch.no_stake", "No hatch stake in the home"));
        for (const auto& stake : ui_items::Page(ui_, *text_, shown_.stakes, 3, stakePage_, "hatch-stakes"))
            Text(F("workshop.hatch.stake", "Hatch stake queue {0}/{1}, {2} hatched",
                   {std::to_string(stake.queued), std::to_string(stake.max), std::to_string(stake.ready)}));
        Check(T("workshop.hatch.collect", "Collect hatched kibo"), s.hatchCollect);
        DrawHatchOverview();
        std::map<int, std::string> affixTags;
        for (const auto& kind : shown_.kinds)
            for (const auto& tag : kind.affixes) affixTags.emplace(tag.id, tag.name);
        // Keep saved selections removable after their last egg leaves the bag.
        for (const int id : s.eggAffixFilter) {
            if (affixTags.contains(id)) continue;
            const auto found = shown_.savedAffixLabels.find(id);
            affixTags.emplace(id, found != shown_.savedAffixLabels.end()
                ? found->second : F("workshop.hatch.affix_unknown", "Affix #{0}", {std::to_string(id)}));
        }
        if ((!shown_.kinds.empty() || !affixTags.empty()) &&
            HatchSection(affixOpen_, F("workshop.hatch.filters", "Affix filters ({0})",
                {std::to_string(s.eggAffixFilter.size())}), "hatch-affix-section")) {
            Text(T("workshop.hatch.affix_filter", "Only hatch eggs with affixes (any selected):"));
            const auto filterButton = [&](const std::string& label, bool selected, auto&& click) {
                if (Selected(label, selected)) {
                    click();
                    eggPage_ = 0;
                }
            };
            filterButton(T("workshop.hatch.filter_all", "All") + "##affix-filter-all", s.eggAffixFilter.empty(),
                         [&] { s.eggAffixFilter.clear(); });
            if (affixTags.empty()) {
                SameLine();
                Text(T("workshop.hatch.filter_none", "No free egg carries an affix right now"));
            }
            for (const auto& [id, name] : affixTags) {
                const bool selected = std::find(s.eggAffixFilter.begin(), s.eggAffixFilter.end(), id) != s.eggAffixFilter.end();
                SameLine();
                filterButton(name + "##affix-filter-" + std::to_string(id), selected, [&] {
                    const auto at = std::find(s.eggAffixFilter.begin(), s.eggAffixFilter.end(), id);
                    if (at != s.eggAffixFilter.end()) s.eggAffixFilter.erase(at);
                    else if (s.eggAffixFilter.size() < kMaximumEntries) s.eggAffixFilter.push_back(id);
                });
            }
        }
        if (!running && (!s.eggKinds.empty() || !s.eggPicks.empty()) &&
            Button(T("workshop.hatch.clear", "Clear hatch choices"))) {
            s.eggPicks.clear();
            s.eggKinds.clear();
        }
        if (shown_.kinds.empty() || !HatchSection(kindsOpen_,
                F("workshop.hatch.groups", "Egg groups ({0})", {std::to_string(shown_.kinds.size())}), "hatch-groups")) return;
        const bool filtering = !s.eggAffixFilter.empty();
        const auto matching = [&](const EggKind& kind) {
            return MatchesEggFilter(kind.signature, s.eggAffixFilter) ? kind.free : 0;
        };
        const auto pickMatches = [](const EggPick& pick, const EggKind& kind) {
            return pick.kind == kind.id && pick.affixes == kind.signature;
        };
        // Narrow only the edited legacy kind. Other kinds retain their priority and future variants.
        const auto materializePicks = [&](int id) {
            if (std::find(s.eggKinds.begin(), s.eggKinds.end(), id) == s.eggKinds.end()) return true;
            auto next = s.eggPicks;
            for (const auto& kind : shown_.kinds) {
                if (kind.id != id) continue;
                if (std::any_of(next.begin(), next.end(), [&](const auto& pick) { return pickMatches(pick, kind); })) continue;
                if (next.size() >= kMaximumEntries) return false;
                next.push_back({id, kind.signature});
            }
            s.eggPicks = std::move(next);
            std::erase(s.eggKinds, id);
            return true;
        };
        // Number only the selected rows that are actually visible in the table, so saved
        // selections whose eggs are gone (or filtered out) do not leave gaps.
        std::map<std::pair<int, std::vector<int>>, int> hatchOrder;
        {
            int number{};
            {
                for (const auto& pick : s.eggPicks) {
                    const auto at = std::find_if(shown_.kinds.begin(), shown_.kinds.end(),
                                                 [&](const EggKind& kind) { return pickMatches(pick, kind); });
                    if (at == shown_.kinds.end()) continue;
                    if (filtering && matching(*at) == 0) continue;
                    hatchOrder[{at->id, at->signature}] = ++number;
                }
            }
            {
                for (const int selectedId : s.eggKinds)
                    for (const auto& kind : shown_.kinds) {
                        if (kind.id != selectedId) continue;
                        if (filtering && matching(kind) == 0) continue;
                        hatchOrder[{kind.id, kind.signature}] = ++number;
                    }
            }
        }
        std::vector<const EggKind*> visible;
        for (const auto& kind : shown_.kinds)
            if (!filtering || matching(kind) > 0) visible.push_back(&kind);
        if (visible.empty()) Text(T("workshop.hatch.no_match", "No free eggs carry the selected affixes"));
        const auto groups = ui_items::Page(ui_, *text_, visible, 10, eggPage_, "hatch-groups");
        for (const auto* entry : groups) {
            const auto& kind = *entry;
            ui_->separator(ui_->user);
            std::string rowId = std::to_string(kind.id);
            for (const int affix : kind.signature) rowId += "_" + std::to_string(affix);
            std::string tags;
            for (const auto& tag : kind.affixes) {
                if (!tags.empty()) tags += ", ";
                tags += tag.name;
            }
            Text(F("workshop.hatch.available", "{0} · {1} available",
                   {Label(kind.id, kind.name), std::to_string(kind.free)}));
            if (!tags.empty()) Text(tags);
            const auto order = hatchOrder.find({kind.id, kind.signature});
            const bool value = order != hatchOrder.end();
            const auto label = value ? F("workshop.hatch.order", "Hatch #{0}", {std::to_string(order->second)})
                                     : T("workshop.col.hatch", "Hatch");
            const auto findPick = [&] {
                return std::find_if(s.eggPicks.begin(), s.eggPicks.end(), [&](const auto& pick) { return pickMatches(pick, kind); });
            };
            if (!running) {
                int checked = value ? 1 : 0;
                if (ui_->checkbox(ui_->user, StringView(label + "###egg-" + rowId), &checked)) {
                    if (!materializePicks(kind.id)) continue;
                    if (checked) {
                        if (findPick() == s.eggPicks.end() && s.eggPicks.size() < kMaximumEntries)
                            s.eggPicks.push_back({kind.id, kind.signature});
                    } else {
                        std::erase_if(s.eggPicks, [&](const EggPick& pick) { return pickMatches(pick, kind); });
                    }
                }
                SameLine();
                const auto at = findPick();
                int amount = at == s.eggPicks.end() ? 0 : at->units;
                const auto field = T("workshop.hatch.quantity", "Quantity (0 = continuous)") + "##hatch-units-" + rowId;
                if (ui_items::NumberField(ui_, field, amount, kMaximumUnits) && materializePicks(kind.id)) {
                    const auto pick = findPick();
                    if (pick != s.eggPicks.end()) pick->units = amount;
                    else if (amount && s.eggPicks.size() < kMaximumEntries)
                        s.eggPicks.push_back({kind.id, kind.signature, amount});
                }
            } else if (value) {
                const auto at = findPick();
                const auto amount = at == s.eggPicks.end() ? 0 : at->units;
                Text(label + " · " + (amount ? F("workshop.hatch.remaining", "{0} left", {std::to_string(amount)})
                                              : T("workshop.hatch.continuous", "Continuous")));
            }
            if (!ShinyEgg(kind.signature)) continue;
            const bool on = std::any_of(s.eggPrismatic.begin(), s.eggPrismatic.end(),
                                        [&](const EggPick& pick) { return pickMatches(pick, kind); });
            const auto card = T("workshop.hatch.prismatic", "Use a prismatic card for this group");
            if (running) {
                if (on) Text(card);
            } else {
                int checked = on ? 1 : 0;
                if (ui_->checkbox(ui_->user, StringView(card + "##egg-prismatic-" + rowId), &checked)) {
                    if (checked) {
                        if (!on && s.eggPrismatic.size() < kMaximumEntries)
                            s.eggPrismatic.push_back({kind.id, kind.signature});
                    } else {
                        std::erase_if(s.eggPrismatic, [&](const EggPick& pick) { return pickMatches(pick, kind); });
                    }
                }
            }
        }
    }

    void Favorite(std::set<int>& favorites, int id, const std::string& suffix) {
        SameLine();
        const bool active = favorites.contains(id);
        if (Button((active ? T("workshop.star.on", "\u2605") : T("workshop.star.off", "\u2606")) + "##star-" + suffix)) {
            if (active) favorites.erase(id);
            else favorites.insert(id);
        }
    }
    void DrawCook() {
        auto& s = settings_;
        const bool running = shown_.cooking;
        const bool any = std::any_of(s.cook.begin(), s.cook.end(), [](const CookJob& job) { return job.units > 0; });
        StartStop(running, Kind::StartCook, Kind::StopCook, any);
        if (running) {
            SameLine();
            Text(F("workshop.cook.running", "Running, {0} dishes ordered", {std::to_string(shown_.cooked)}));
            if (shown_.cookWaiting) Text(T("production.waiting", "Waiting for materials to resume"));
        }
        if (!running) {
            SameLine();
            if (Button(T("workshop.action.scan", "Scan"), !shown_.recipes.empty())) Send(Kind::ScanCook);
            SameLine();
            if (Button(T("workshop.action.clear_targets", "Clear targets"))) s.cook.clear();
        }
        if (shown_.pots.empty()) Text(T("workshop.cook.no_site", "No cooking pot in the home"));
        for (const auto& pot : ui_items::Page(ui_, *text_, shown_.pots, 3, potPage_, "cooking-pots"))
            Text(F("workshop.site", "Queue {0}/{1}, {2} in production, {3} ready",
                   {std::to_string(pot.queued), std::to_string(pot.max), std::to_string(pot.left), std::to_string(pot.done)}));
        Check(T("workshop.collect", "Collect finished products"), s.cookCollect);
        if (!running) Check(T("production.wait", "Resume manual targets after restocking"), s.cookWait);
        if (!running || s.cookAnyQuality) {
            SameLine();
            if (!running) Check(T("workshop.cook.any_quality", "Choose any available quality"), s.cookAnyQuality);
            else Text(T("workshop.cook.any_quality", "Choose any available quality"));
        }
        if (shown_.recipes.empty()) {
            Text(T("workshop.cook.empty", "No recipes found in this home"));
            return;
        }
        SameLine();
        if (ui_->checkbox(ui_->user, StringView(T("workshop.star.only", "Favorites only")), &s.favoriteCookOnly)) cookPage_ = 0;
        DrawCookDetail(running);
        std::vector<const CookRecipe*> visible;
        for (const auto& recipe : shown_.recipes)
            if (!recipe.locked && (!s.favoriteCookOnly || s.favoriteCooks.contains(recipe.id))) visible.push_back(&recipe);
        if (visible.empty()) {
            Text(s.favoriteCookOnly ? T("workshop.star.none", "No favorites here. Turn off Favorites only to show all")
                                    : T("workshop.cook.locked", "No recipes unlocked"));
        } else {
            if (!running) Text(T("workshop.cook.targets", "Target portions by quality"));
            const auto page = ui_items::WindowPage(ui_, *text_, visible, 10, cookPage_, "cook-recipes", 175, 570.f);
            if (BeginResponsiveList(ui_, "workshop-cook"))
                ui_items::Grid(ui_, "cook-grid", 570.f, page.size(),
                               [&](std::size_t index) { CookCard(*page[index], running); });
            ui_->end_child(ui_->user);
        }
        std::erase_if(s.cook, [](const CookJob& job) { return job.units == 0 && !job.custom && job.groups.empty(); });
    }
    void CookCard(const CookRecipe& recipe, bool running) {
        auto& s = settings_;
        int quality = 1;
        while (quality < kQualities && !recipe.products[quality - 1]) ++quality;
        if (detail_ / 10 == recipe.id) quality = detail_ % 10;
        const auto id = std::to_string(recipe.id);
        const auto mapped = cookIcons_.find(recipe.id);
        const auto activeDish = recipe.products[static_cast<std::size_t>(quality - 1)];
        const auto dish = activeDish || mapped == cookIcons_.end()
            ? activeDish : mapped->second[static_cast<std::size_t>(quality - 1)];
        if (dish > 0 && icons_->Draw(dish)) SameLine();
        if (Selected(Label(recipe.id, recipe.name) + "##cook-pick-" + id, detail_ / 10 == recipe.id))
            detail_ = detail_ / 10 == recipe.id ? 0 : CookKey(recipe.id, quality);
        Favorite(s.favoriteCooks, recipe.id, "cook-" + id);
        PriceBadge(recipe.price);
        const auto scan = shown_.cookScan.find(recipe.id);
        const auto row = "cook-targets-" + id;
        if (!ui_->begin_table(ui_->user, StringView(row), recipe.fixedOutput ? 1 : kQualities, 0, 0, 0)) return;
        ui_->table_next_row(ui_->user);
        for (int q = 1; q <= kQualities; ++q) {
            if (recipe.fixedOutput && q > 1) break;
            if (!Column() || !recipe.products[q - 1]) continue;
            const int key = CookKey(recipe.id, q);
            const auto suffix = std::to_string(key);
            const auto* job = FindCook(s, recipe.id, q);
            const auto actual = shown_.cookQuality.find(key);
            auto label = recipe.fixedOutput ? T("workshop.cook.fixed", "Fixed output") :
                         F("workshop.cook.quality", "{0} star", {std::to_string(q)});
            if (actual != shown_.cookQuality.end() && actual->second && actual->second != q)
                label = F("workshop.cook.quality_change", "{0} to {1} stars",
                          {std::to_string(q), std::to_string(actual->second)});
            if (Selected(label + "##grade-" + suffix, detail_ == key)) detail_ = detail_ == key ? 0 : key;
            int units = job ? job->units : 0;
            if (running) {
                const auto left = shown_.cookLeft.find(key);
                Text(F("produce.left_line", "Left {0}", {left == shown_.cookLeft.end() ? "0" : std::to_string(left->second)}));
            } else if (ui_items::NumberField(ui_, "##cook-units-" + suffix, units, kMaximumUnits, -1.f)) {
                if (auto* edit = EditCook(s, recipe.id, q)) edit->units = units;
            }
            const auto possible = shown_.cookPossible.find(key);
            const int count = possible != shown_.cookPossible.end() ? possible->second :
                              scan != shown_.cookScan.end() ? scan->second[q - 1] : -1;
            Text(F("produce.possible_line", "Possible {0}", {count < 0 ? "-" : std::to_string(count)}));
        }
        ui_->end_table(ui_->user);
    }
    // The picked recipe: its materials at the chosen quality and, when custom, a quality per material group.
    void DrawCookDetail(bool running) {
        const auto recipe = std::find_if(shown_.recipes.begin(), shown_.recipes.end(), [&](const CookRecipe& e) { return e.id == detail_ / 10; });
        if (recipe == shown_.recipes.end()) return;
        auto& s = settings_;
        if (Button(T("workshop.close_details", "Close details") + "##cook")) {
            detail_ = 0;
            return;
        }
        Text(F("workshop.cook.detail", "{0} materials:", {Label(recipe->id, recipe->name)}));
        if (shown_.detail == detail_)
            for (const auto& material : shown_.detailMaterials)
                Text(F("workshop.material", "  {0} x{1} (have {2})",
                       {Label(material.item, material.name), std::to_string(material.per), std::to_string(material.have)}));
        const auto* job = FindCook(s, recipe->id, detail_ % 10);
        if (running) {
            if (job && job->custom) Text(T("workshop.cook.custom", "Custom quality"));
            return;
        }
        if (recipe->groups.empty()) return;
        int custom = job ? job->custom : 0;
        if (ui_->checkbox(ui_->user, StringView(T("workshop.cook.custom_toggle", "Set a quality per material")), &custom)) {
            auto* edit = EditCook(s, recipe->id, detail_ % 10);
            if (!edit) return;
            edit->custom = custom;
            if (custom && edit->groups.empty())
                for (const auto& group : recipe->groups) edit->groups.push_back({group.group, edit->quality});
        }
        if (!custom) return;
        auto* found = EditCook(s, recipe->id, detail_ % 10);
        if (!found) return;
        auto& edit = *found;
        int groupIndex{};
        for (const auto& group : recipe->groups) {
            auto it = std::find_if(edit.groups.begin(), edit.groups.end(), [&](const GroupQuality& g) { return g.group == group.group; });
            if (it == edit.groups.end()) {
                edit.groups.push_back({group.group, edit.quality});
                it = edit.groups.end() - 1;
            }
            // Named after the group's material in the list above.
            std::string name = F("workshop.cook.material_group", "Ingredient group {0}", {std::to_string(++groupIndex)});
            if (shown_.detail == detail_) for (const auto& material : shown_.detailMaterials)
                if (std::any_of(group.items.begin(), group.items.end(), [&](const auto& pair) { return pair.second == material.item; }))
                    name = Label(material.item, material.name);
            Text(name);
            SameLine();
            QualityButtons("cook-group-" + std::to_string(group.group), it->quality, nullptr);
        }
    }

    // One card per product, laid out in as many columns as the window has room for. Region 0 is
    // the general production tab; 1..3 are the resonance stone table, the element stone furnace and
    // the alchemy table. All regions share the one production task and its target list.
    void DrawProduce(int region) {
        produceActive_ = true;
        auto& s = settings_;
        const bool running = (shown_.produceRegions & (1 << region)) != 0;
        if (clearRegion_ != region || shown_.producing || s.produceMode != 0) clearRegion_ = -1;
        std::vector<const Product*> products;
        for (const auto& product : shown_.produce)
            if (product.region == region) products.push_back(&product);
        const bool any = s.produceMode == 1 || std::any_of(s.produce.begin(), s.produce.end(), [&](const GoodsJob& job) {
            if (job.units <= 0) return false;
            const auto product = std::find_if(shown_.produce.begin(), shown_.produce.end(),
                [&](const Product& entry) { return entry.recipe == job.recipe; });
            return product != shown_.produce.end() && product->region == region;
        });
        StartStop(running, Kind::StartProduce, Kind::StopProduce, any, region);
        if (running) {
            SameLine();
            Text(F("produce.run.running", "Running, {0} crafted", {std::to_string(shown_.produced)}));
            if (shown_.produceWaiting) Text(T("production.waiting", "Waiting for materials to resume"));
        }
        if (produceDetail_ > 0 && std::any_of(products.begin(), products.end(),
                [&](const Product* row) { return row->item == produceDetail_; })) {
            DrawProduceSteps();
            return;
        }
        if (!shown_.producing) {
            if (Selected(T("produce.mode.manual", "Manual targets"), s.produceMode == 0)) s.produceMode = 0;
            SameLine();
            if (Selected(T("produce.mode.rising", "Today's rising goods"), s.produceMode == 1)) s.produceMode = 1;
        }
        if (!shown_.producing && s.produceMode == 1) {
            SameLine();
            ui_items::NumberField(ui_, T("produce.option.rising_units", "Units per rising good") + "##rising-units", s.risingUnits, kMaximumUnits);
            s.risingUnits = std::max(1, s.risingUnits);
        }
        if (!shown_.producing && s.produceMode == 0) {
            if (Button(T("produce.clear_page", "Clear this page's targets"))) {
                std::erase_if(s.produce, [&](const auto& job) {
                    return std::any_of(products.begin(), products.end(), [&](const auto* product) {
                        return product->recipe == job.recipe;
                    });
                });
            }
            SameLine();
            if (clearRegion_ == region) {
                if (Button(T("produce.clear_confirm", "Confirm clearing all categories"))) {
                    s.produce.clear();
                    clearRegion_ = -1;
                }
                SameLine();
                if (Button(T("action.cancel", "Cancel") + "##clear-all")) clearRegion_ = -1;
            } else if (Button(T("produce.clear_all", "Clear all production targets"), !s.produce.empty())) {
                clearRegion_ = region;
            }
            SameLine();
            if (Button(F("produce.action.rising_count", "Fill rising goods, {0} each", {std::to_string(s.risingUnits)}),
                       !products.empty())) {
                for (const auto* product : products) {
                    if (product->price <= 0 || product->locked || product->materials.empty()) continue;
                    auto it = std::find_if(s.produce.begin(), s.produce.end(),
                        [&](const GoodsJob& job) { return job.recipe == product->recipe; });
                    if (it != s.produce.end()) it->units = s.risingUnits;
                    else if (s.produce.size() < kMaximumEntries) s.produce.push_back({product->recipe, s.risingUnits});
                }
            }
        }
        if (region == 0) {
            if (shown_.benches.empty()) Text(T("produce.no_site", "No production building in the home"));
            // Only buildings with something in their queue are listed; an idle home would otherwise
            // repeat one line per processing building above the cards.
            std::vector<const Site*> active;
            for (const auto& bench : shown_.benches)
                if (bench.queued > 0 || bench.left > 0 || bench.done > 0) active.push_back(&bench);
            for (const auto* bench : ui_items::Page(ui_, *text_, active, 3, benchPage_, "production-sites"))
                Text(F("workshop.site", "Queue {0}/{1}, {2} in production, {3} ready",
                       {std::to_string(bench->queued), std::to_string(bench->max),
                        std::to_string(bench->left), std::to_string(bench->done)}));
        }
        Check(T("produce.collect_all", "Enable production collection"), s.produceCollect);
        if (s.produceCollect) {
            const int bit = 1 << region;
            int enabled = (s.collectRegions & bit) != 0;
            SameLine();
            Check(T("produce.collect_page", "Collect on this page"), enabled);
            if (enabled) s.collectRegions |= bit;
            else s.collectRegions &= ~bit;
        }
        if (!shown_.producing && s.produceMode == 0)
            Check(T("production.wait", "Resume manual targets after restocking"), s.produceWait);
        if (products.empty()) {
            if (region != 0 || !shown_.benches.empty()) Text(T("produce.no_region", "No matching building in the home"));
            return;
        }
        const int mask = 1 << region;
        int only = (s.favoriteRegions & mask) != 0;
        auto& pageIndex = productPages_[static_cast<std::size_t>(region)];
        SameLine();
        if (ui_->checkbox(ui_->user, StringView(T("workshop.star.only", "Favorites only")), &only)) pageIndex = 0;
        if (only) {
            s.favoriteRegions |= mask;
            std::erase_if(products, [&](const Product* product) { return !s.favoriteProducts.contains(product->recipe); });
        } else s.favoriteRegions &= ~mask;
        if (products.empty()) {
            Text(T("workshop.star.none", "No favorites here. Turn off Favorites only to show all"));
        } else {
            const auto child = "workshop-produce-" + std::to_string(region);
            const auto page = ui_items::WindowPage(ui_, *text_, products, 12, pageIndex, child, 185, 340.f);
            if (BeginResponsiveList(ui_, child, 3)) {
                const auto grid = "produce-grid-" + std::to_string(region);
                ui_items::Grid(ui_, grid.c_str(), 340.f, page.size(),
                               [&](std::size_t index) { ProductCard(*page[index], running); });
            }
            ui_->end_child(ui_->user);
        }
        std::erase_if(s.produce, [](const GoodsJob& job) { return job.units == 0; });
    }
    void ProductCard(const Product& product, bool running) {
        auto& s = settings_;
        const auto id = std::to_string(product.recipe);
        if (icons_->Draw(product.item)) SameLine();
        if (Selected(Label(product.item, product.name) + "##produce-pick-" + id, produceDetail_ == product.item))
            produceDetail_ = produceDetail_ == product.item ? 0 : product.item;
        Favorite(s.favoriteProducts, product.recipe, "product-" + id);
        Text(F("produce.stock_line", "Stock {0}", {std::to_string(product.stock)}));
        SameLine();
        PriceBadge(product.price);
        if (!product.options.empty()) {
            const auto total = static_cast<int>(product.options.size());
            const int requested = Choice(settings_, product.recipe);
            const int selected = requested >= 0 && requested < total ? requested : product.BestOption();
            const auto& option = product.options[static_cast<std::size_t>(selected)];
            if (!shown_.producing) {
                if (Button("<##produce-option-prev-" + id))
                    SetChoice(settings_, product.recipe, requested <= -1 ? total - 1 : requested - 1);
                SameLine();
            }
            if (requested < 0) { Text(T("produce.option.auto", "Auto")); SameLine(); }
            if (icons_->Draw(option.item)) SameLine();
            Text(F("produce.option.source", "{0} x{1}", {Label(option.item, option.name), std::to_string(option.per)}));
            if (!shown_.producing) {
                SameLine();
                if (Button(">##produce-option-next-" + id))
                    SetChoice(settings_, product.recipe, requested + 1 >= total ? -1 : requested + 1);
            }
        }
        const auto possible = shown_.producePossible.find(product.item);
        Text(F("produce.possible_line", "Possible {0}",
               {possible != shown_.producePossible.end() ? std::to_string(possible->second) : std::string{"-"}}));
        if (running) {
            const auto left = shown_.produceLeft.find(product.recipe);
            if (left != shown_.produceLeft.end())
                Text(F("produce.left_line", "Left {0}", {std::to_string(left->second)}));
        } else if (product.locked) {
            Text(T("workshop.locked", "Locked"));
        } else if (s.produceMode == 1) {
            if (product.price > 0) Text(F("produce.target_line", "Target {0}", {std::to_string(s.risingUnits)}));
        } else if (!product.materials.empty() || !product.options.empty()) {
            auto it = std::find_if(s.produce.begin(), s.produce.end(),
                [&](const GoodsJob& job) { return job.recipe == product.recipe; });
            int units = it == s.produce.end() ? 0 : it->units;
            if (ui_items::NumberField(ui_, T("produce.col.target", "Target") + "##produce-units-" + id, units, kMaximumUnits)) {
                if (it != s.produce.end()) it->units = units;
                else if (units > 0 && s.produce.size() < kMaximumEntries) s.produce.push_back({product.recipe, units});
            }
        }
    }

    // The picked product: its price, its materials per craft and the full step table of the target.
    void DrawProduceSteps() {
        if (produceDetail_ <= 0) return;
        const auto product = std::find_if(shown_.produce.begin(), shown_.produce.end(),
            [&](const Product& entry) { return entry.item == produceDetail_; });
        if (product == shown_.produce.end()) return;
        if (Button(T("workshop.close_details", "Close details") + "##produce")) {
            produceDetail_ = 0;
            return;
        }
        if (icons_->Draw(product->item)) SameLine();
        Text(F("produce.detail.title", "{0} in steps", {Label(product->item, product->name)}));
        if (product->price != 0) {
            Text(T("produce.detail.price_label", "Today's price"));
            SameLine();
            PriceBadge(product->price);
        }
        for (const auto& material : product->materials)
            Text(F("workshop.material", "  {0} x{1} (have {2})",
                   {Label(material.item, material.name), std::to_string(material.per), std::to_string(material.have)}));
        if (shown_.produceDetail != produceDetail_ || shown_.produceSteps.empty()) return;
        if (!BeginResponsiveList(ui_, "produce-steps", 3)) {
            ui_->end_child(ui_->user);
            return;
        }
        if (ui_items::Columns(ui_, 290.f) < 2) {
            for (const auto& line : shown_.produceSteps) {
                Text(std::string(static_cast<std::size_t>(std::max(0, line.depth)) * 2, ' ') + Label(line.item, line.name));
                auto summary = F("produce.detail.amounts", "Need {0} / Stock {1}",
                                 {std::to_string(line.need), std::to_string(line.have)});
                if (!line.craftable && line.need > line.have)
                    summary += F("produce.detail.missing", " / Short {0}", {std::to_string(line.need - line.have)});
                Text(summary);
            }
        } else if (ui_->begin_table(ui_->user, StringView("produce-steps-table"), 4, 0, 0, 0)) {
            ui_->table_next_row(ui_->user);
            if (Column()) Text(T("produce.detail.material", "Material"));
            if (Column()) Text(T("produce.detail.need", "Needed"));
            if (Column()) Text(T("produce.col.stock", "Stock"));
            if (Column()) Text(T("produce.detail.short", "Short"));
            for (const auto& line : shown_.produceSteps) {
                ui_->table_next_row(ui_->user);
                if (Column())
                    Text(std::string(static_cast<std::size_t>(std::max(0, line.depth)) * 2, ' ') + Label(line.item, line.name));
                if (Column()) Text(std::to_string(line.need));
                if (Column()) Text(std::to_string(line.have));
                if (Column()) Text(line.craftable ? std::string{} : std::to_string(std::max(0, line.need - line.have)));
            }
            ui_->end_table(ui_->user);
        }
        ui_->end_child(ui_->user);
    }

    void DrawOptions() {
        auto& s = settings_;
        if (!shown_.cooking && !shown_.producing) {
            Check(T("production.balance", "Split manual targets across available facilities"), s.balanceTargets);
            if (!basicByAdvanced_.empty())
                Check(T("production.protect", "Save advanced facilities for recipes basic ones cannot make"), s.protectAdvanced);
        } else {
            Wrapped(T("production.options_idle", "Stop cooking and production to change manual target allocation"));
        }
        ui_->set_next_item_width(ui_->user, 160);
        ui_->slider_float(ui_->user, StringView(T("workshop.option.interval", "Fallback check interval (s)")), &s.interval, kInterval.low, kInterval.high);
        s.interval = std::clamp(s.interval, kInterval.low, kInterval.high);
        ui_->set_next_item_width(ui_->user, 160);
        ui_->slider_float(ui_->user, StringView(T("workshop.option.confirm", "Request confirm wait (s)")), &s.confirmWait,
                          kConfirmWait.low, kConfirmWait.high);
        s.confirmWait = std::clamp(s.confirmWait, kConfirmWait.low, kConfirmWait.high);
    }
    void DrawLog() {
        if (shown_.log.empty()) {
            Text(T("log.empty", "No recent actions"));
            return;
        }
        if (!BeginResponsiveList(ui_, "workshop-log")) {
            ui_->end_child(ui_->user);
            return;
        }
        for (auto it = shown_.log.rbegin(); it != shown_.log.rend(); ++it) Wrapped(*it);
        ui_->end_child(ui_->user);
    }
    void DrawContent() {
        const auto now = Clock::now();
        produceTab_ = produceActive_;
        produceActive_ = false;
        if (now >= nextRefresh_ || detail_ != sentDetail_ || produceDetail_ != sentProduceDetail_ ||
            produceTab_ != sentProduceTab_) {
            nextRefresh_ = now + 3s;
            sentDetail_ = detail_;
            sentProduceDetail_ = produceDetail_;
            sentProduceTab_ = produceTab_;
            Send(Kind::Refresh);
        }
        if (!layoutError_.empty() || !shown_.error.empty())
            Wrapped(T("workshop.unavailable", "Workshop unavailable. Check your home or the log"));
        int resume = resumeEnabled_.load() ? 1 : 0;
        if (ui_->checkbox(ui_->user, StringView(T("workshop.option.resume", "Continue running tasks after the next login")), &resume)) {
            resumeEnabled_.store(resume != 0);
            Send(Kind::Options);  // the game side saves the new choice
            Exchange();
        }
        if (!ui_->begin_tab_bar(ui_->user, StringView("workshop-tabs"), 0)) return;
        const auto tab = [&](const std::string& label, auto&& body) {
            if (ui_->begin_tab_item(ui_->user, StringView(label), nullptr, 0, 1)) {
                body();
                ui_->end_tab_item(ui_->user);
            }
        };
        tab(T("workshop.tab.hatch", "Hatching"), [&] { DrawHatch(); });
        tab(T("workshop.tab.cook", "Cooking"), [&] { DrawCook(); });
        tab(T("workshop.tab.produce", "Production"), [&] {
            if (!ui_->begin_tab_bar(ui_->user, StringView("workshop-production"), 0)) return;
            tab(T("workshop.tab.general", "General"), [&] { DrawProduce(0); });
            tab(T("workshop.tab.resonance", "Resonance"), [&] { DrawProduce(1); });
            tab(T("workshop.tab.element", "Element"), [&] { DrawProduce(2); });
            tab(T("workshop.tab.alchemy", "Alchemy"), [&] { DrawProduce(3); });
            tab(T("workshop.tab.leather", "Leather"), [&] { DrawProduce(4); });
            tab(T("workshop.tab.cloth", "Cloth"), [&] { DrawProduce(5); });
            tab(T("workshop.tab.furnace", "Furnace"), [&] { DrawProduce(6); });
            ui_->end_tab_bar(ui_->user);
        });
        tab(T("workshop.tab.options", "Options"), [&] { review_.reset(); clearRegion_ = -1; DrawOptions(); });
        tab(T("workshop.tab.log", "Log"), [&] { review_.reset(); clearRegion_ = -1; DrawLog(); });
        ui_->end_tab_bar(ui_->user);
    }

    const Localizer* text_{};
    const CabbirdCoreServiceV1* core_{};
    const CabbirdUiServiceV1* ui_{};
    ui_items::Icons* icons_{};
    ConfigStore config_;
    ConfigStore resume_;
    std::atomic_bool resumeEnabled_{true};  // Render writes, Game reads
    Resume resumeSaved_;                    // Game: last state written
    std::vector<Command> resumed_;          // Load fills, Game sends once: the last session's runs
    Home hatchHome_, cookHome_, produceHome_;
    bool hatchCardWarned_{};  // the unreadable catch cards were logged for this hatching run
    Layout layout_;  // from the package Profile, immutable after Bind
    std::string layoutError_;

    // Render-owned.
    Settings settings_;
    std::optional<Command> review_;
    int clearRegion_{-1};
    std::size_t shinyPage_{}, hatchingPage_{}, eggPage_{}, stakePage_{};
    std::size_t potPage_{}, benchPage_{}, cookPage_{};
    std::array<std::size_t, 7> productPages_{};
    bool settingsDirty_{};
    std::vector<Command> outbox_;
    Shared shown_;
    Clock::time_point nextRefresh_{};
    int detail_{}, sentDetail_{-1};
    int produceDetail_{}, sentProduceDetail_{-1};
    bool produceActive_{}, produceTab_{}, sentProduceTab_{};

    // Shared; render only try_locks.
    std::mutex lock_;
    std::vector<Command> inbox_;
    Shared status_;
    Settings persisted_;
    std::map<std::pair<bool, int>, int> deductions_;
    std::vector<EggPick> eggDeductions_;
    std::atomic_bool hatchDetails_{};
    std::atomic_bool panelDrawn_{};
    bool shinyOpen_{}, affixOpen_{true}, kindsOpen_{true};

    // Game-owned.
    native::Cache metadata_;
    Hatchery hatchery_;
    Producer cook_, produce_;
    std::map<int, std::set<int>> cookSites_, productSites_;
    std::map<int, std::array<int, kQualities>> cookProducts_;
    std::map<int, std::array<int, kQualities>> cookIcons_;
    std::map<int, std::vector<Material>> materialGroups_;
    std::set<std::int32_t> productionGroups_;
    std::map<std::int32_t, int> regionByGroup_;
    std::vector<RegionRule> regionRules_;
    std::map<int, int> basicByAdvanced_;
    std::size_t buildingsSeen_{};
    Clock::time_point nextDiscover_{};
    bool produceTabSeen_{};
    std::vector<Command> work_;
    Shared local_;
    Settings hatchRun_, cookRun_, produceRun_, settingsSeen_;
    bool hatching_{}, cooking_{}, producing_{};
    std::set<int> activeProduceRegions_;
    std::set<int> rising_;
    std::optional<std::pair<std::set<int>, std::map<int, int>>> risingResume_;
    Clock::time_point nextTick_{};
};
} // namespace cabbird::plugins::workshop
