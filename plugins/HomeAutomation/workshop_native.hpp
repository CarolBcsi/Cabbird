#pragma once

// Workshop automation through the game's own home requests:
// - Hatching: PetManager.ReqHatchPetEgg(stake, egg) queues an egg on a hatch stake (WmbtHatch). A stake
//   holds GetMaxproduceQueueNum entries; an entry carries its egg in specialGuid, and a hatched entry is
//   collected with ReqProductFinishByPGuidList(stake, {entry}).
// - Cooking: ReqCook(pot, recipe, units, items, per-unit counts); fixed materials go into the same lists.
//   GetDefaultGradeMaterials(recipe, quality) is the game's own set of same-quality materials.
// - Production: the home processing buildings provide their available products, including materials
//   and the workbench/studio goods page. ReqNormalProductStart orders them.
// Cooking and goods orders go out one at a time and are confirmed against the destination's product queue.
#include "cabbird/plugin_support/home_names.hpp"
#include "mill_native.hpp"
#include "task_schedule.hpp"
#include "cabbird/plugin_support/xlua_values.hpp"

#include <algorithm>
#include <chrono>
#include <cstdint>
#include <map>
#include <optional>
#include <set>
#include <string>
#include <utility>
#include <vector>

namespace cabbird::plugins::workshop {
using native::Object;
using native::Runtime;
using mill::Bag;
using mill::Building;
using mill::Call;
using mill::Have;
using mill::Int;
using mill::ItemName;
using mill::Pairs;
using mill::Products;
using mill::QueueItems;
using mill::Row;
using mill::ServerNow;
using mill::Store;
using mill::Text;
using Clock = std::chrono::steady_clock;

// Game configuration supplied by the package Profile.
struct Layout {
    std::int32_t cookGroup{}, cookShopGroup{}, workbenchGroup{}, studioGroup{}, goodsTab{}, goodsItemType{};
    std::int32_t millGroup{};  // not a production page: its products go through the mill tab
};

struct Material {
    int item{}, per{};
    std::string name;
    int have{};
    int selectionRow{};  // TDProductsMaterialGroup.id, distinct from the inventory item
};
struct EggAffixTag {
    int id{}, count{};  // count: free eggs of this kind carrying the affix
    std::string name;   // display label, uniqueness disambiguated within the list
};
struct EggKind {
    int id{}, free{};  // free: eggs not queued, not hatching and not locked
    std::string name;
    std::vector<int> signature;  // sorted affix ids shared by every egg in this row; empty = no affixes
    std::vector<EggAffixTag> affixes;
};
// One hatch choice: a kind plus the exact affix set of the eggs (empty = plain eggs without affixes).
struct EggPick {
    int kind{};
    std::vector<int> affixes;
    int units{}; // 0 keeps continuous hatching from the original checkbox
    bool operator==(const EggPick&) const = default;
};
inline bool ConsumeEgg(std::vector<EggPick>& picks, const EggPick& confirmed) {
    const auto it = std::find_if(picks.begin(), picks.end(), [&](const auto& p) {
        return p.kind == confirmed.kind && p.affixes == confirmed.affixes;
    });
    if (it == picks.end() || it->units <= 0) return false;
    if (!--it->units) picks.erase(it);
    return true;
}
// JP common_item 1000091, egg_affix 5 and 6. These are table identifiers.
inline constexpr int kPrismaticCard = 1000091;
inline bool ShinyEgg(const std::vector<int>& tags) {
    // JP egg_affix: increased and guaranteed flash, respectively.
    return std::any_of(tags.begin(), tags.end(), [](int id) { return id == 5 || id == 6; });
}
inline bool MatchesEggFilter(const std::vector<int>& tags, const std::vector<int>& filter) {
    return filter.empty() || std::any_of(filter.begin(), filter.end(), [&](int id) {
        return std::binary_search(tags.begin(), tags.end(), id);
    });
}
struct Stake {
    std::uint32_t guid{};
    int queued{}, max{}, ready{};
    std::vector<std::uint32_t> eggs;
};

struct VisibleEgg {
    std::uint32_t guid{}, stake{};
    int kind{}, card{};
    std::vector<int> affixes;
    std::string name;
};
struct EggInfo {
    std::string description;
    std::vector<std::pair<std::string, int>> species;
    std::array<int, 7> rarity{};
};
struct HatchList {
    std::vector<VisibleEgg> current, shiny;
    std::map<int, EggInfo> info;
    std::uint32_t owner{};
};
struct CookGroup {
    int group{};
    std::map<int, int> items;  // quality -> item
};
struct CookRecipe {
    int id{}, price{};  // price: today's sell price change, percent
    bool locked{};
    std::string name;
    std::vector<CookGroup> groups;  // materials whose quality decides the dish
    std::array<int, 5> products{};  // dish item per quality 1..5
    std::array<int, 5> outputs{};   // recipe outputs for order confirmation
    bool fixedOutput{};
};

// JP uses a single "0#product" for ungraded dishes. Slot one keeps the
// existing target and resume format, without inventing five grades.
inline void SetCookOutputs(CookRecipe& recipe, const std::vector<std::vector<std::int32_t>>& rows) {
    recipe.outputs = {};
    recipe.fixedOutput = rows.size() == 1 && rows.front().size() == 2 && rows.front()[0] == 0;
    for (const auto& pair : rows) {
        if (pair.size() != 2 || pair[1] <= 0) continue;
        const int grade = recipe.fixedOutput ? 1 : pair[0];
        if (grade >= 1 && grade <= 5) recipe.outputs[grade - 1] = pair[1];
    }
}
// One entry of a production page: the product it orders, its output item and how many it makes.
// region: 0 general production, 1 resonance stone table, 2 element stone furnace, 3 alchemy table.
struct Product {
    int recipe{}, item{}, count{1}, type{}, price{}, stock{}, region{};
    bool locked{};
    std::string name;
    std::vector<Material> materials;
    std::vector<Material> options;  // first group retains the saved manual choice
    std::vector<Material> fixedInputs;
    std::vector<std::vector<Material>> additionalGroups;
    int BestOption() const {
        return static_cast<int>(std::max_element(options.begin(), options.end(), [](const Material& a, const Material& b) {
            return a.have / a.per < b.have / b.per;
        }) - options.begin());
    }
};
struct Site {
    std::uint32_t guid{};
    int queued{}, max{}, left{}, done{};
};
// One cooking or goods order. key: the job it belongs to; items/per: materials and amount per unit.
struct Order {
    int key{}, recipe{}, product{};
    std::vector<int> items, per;
    std::vector<int> choice;  // material-group row IDs in materialSelect order
};
inline Order ProductionOrder(const Product& product) {
    Order order{product.recipe, product.recipe, product.recipe, {}, {}};
    for (const auto& material : product.materials) {
        if (material.selectionRow) order.choice.push_back(material.selectionRow);
        const auto existing = std::find(order.items.begin(), order.items.end(), material.item);
        if (existing == order.items.end()) {
            order.items.push_back(material.item);
            order.per.push_back(material.per);
        } else order.per[static_cast<std::size_t>(existing - order.items.begin())] += material.per;
    }
    return order;
}
enum class Outcome { Sent, Wait, Full, Idle, NoSite };
struct OrderResult {
    Outcome outcome{};
    int confirmedKey{}, confirmedUnits{}, refusedKey{}, collected{};
    home_schedule::Wake wake;
    bool missingStock{};
};

inline std::vector<int> Numbers(const std::string& text, char separator) {
    std::vector<int> result;
    std::size_t start{};
    while (start <= text.size()) {
        const auto end = std::min(text.find(separator, start), text.size());
        try { result.push_back(std::stoi(text.substr(start, end - start))); } catch (...) {}
        start = end + 1;
    }
    return result;
}
// TDProducts.material and rewardId are "type#item#count" entries joined by '|'.
inline std::vector<std::pair<int, int>> Entries(Runtime& r, int product, const char* getter) {
    std::vector<std::pair<int, int>> result;
    auto* row = Row(r, "TDProducts", product);
    const auto text = row ? Text(r, Call(r, row, getter, "System.String")) : std::string{};
    std::size_t start{};
    while (start < text.size()) {
        const auto end = std::min(text.find('|', start), text.size());
        const auto fields = Numbers(text.substr(start, end - start), '#');
        if (fields.size() >= 3) result.emplace_back(fields[1], fields[2]);
        start = end + 1;
    }
    return result;
}
// The item TDProducts.rewardId names: the output of a product order.
inline int RewardItem(Runtime& r, int product) {
    const auto reward = Entries(r, product, "get_rewardId");
    return reward.empty() ? 0 : reward.front().first;
}
// Element particles are currencies, so the bag does not hold them. Read the wallet instead; the
// home resource product ids 160002..160010 map to currency ids 700..708.
inline bool ParticleItem(int item) {
    return (item >= 700 && item <= 708) || (item >= 160002 && item <= 160010);
}
inline int ParticleCurrency(int item) {
    return item >= 160002 && item <= 160010 ? item - 159302 : item;
}
inline int CurrencyNum(Runtime& r, int currency) {
    // The game's own Lua player store has the wallet the home page shows: L_PlayerStore:getCurrencyNum(id).
    try {
        xlua::Values values(r);
        if (auto* store = values.GetGlobal("L_PlayerStore")) {
            const auto result = values.CallMethod(store, "getCurrencyNum", {values.Box<std::int32_t>(currency)});
            if (!result.empty() && result.front()) return static_cast<int>(values.Number(result.front()));
        }
    } catch (...) {}
    const auto read = [&](Object* object, const char* type, bool resources) -> int {
        if (object == nullptr) return -1;
        for (const auto* name : {"getCurrencyNum", "GetCurrencyNum"}) {
            if (auto* method = r.TryMethod(type, name, "System.Int32", {"System.Int32"}))
                return r.Value<std::int32_t>(r.Invoke(method, object, {&currency}));
            if (auto* method = r.TryMethod(type, name, "System.Int64", {"System.Int32"}))
                return static_cast<int>(r.Value<std::int64_t>(r.Invoke(method, object, {&currency})));
        }
        if (resources) {
            for (const auto* name : {"GetResourceNum", "getResourceNum", "GetResourceCount", "getResourceCount"}) {
                if (auto* method = r.TryMethod(type, name, "System.Int32", {"System.Int32"}))
                    return r.Value<std::int32_t>(r.Invoke(method, object, {&currency}));
            }
        }
        return -1;
    };
    try {
        auto* players = r.Invoke(r.Method("Lens.Gameplay.Modules.Azur.AzurWorld", "get_playerMgr",
            "Azur.Gameplay.PlayerModule.PlayerManager", {}, true));
        if (const int count = read(players, "Azur.Gameplay.PlayerModule.PlayerManager", false); count >= 0) return count;
        auto* data = Call(r, players, "get_myPlayerData", "Azur.Gameplay.PlayerModule.MyPlayerData");
        if (const int count = read(data, "Azur.Gameplay.PlayerModule.MyPlayerData", false); count >= 0) return count;
    } catch (...) {}
    try {
        auto* store = r.Invoke(r.Method("Lens.Gameplay.UI.Home.HomeStore", "GetStore",
            "Lens.Gameplay.UI.Home.HomeStore", {}, true));
        if (const int count = read(store, "Lens.Gameplay.UI.Home.HomeStore", true); count >= 0) return count;
    } catch (...) {}
    return -1;
}
// Item counts for the production page: bag first, then the currency wallet for element particles.
inline int Count(Runtime& r, int item, std::map<int, int>* cache = nullptr) {
    if (cache != nullptr)
        if (const auto found = cache->find(item); found != cache->end()) return found->second;
    auto* bag = Bag(r);
    const int held = Have(r, bag, item);
    int result = held;
    if (held <= 0 && ParticleItem(item)) {
        const int wallet = CurrencyNum(r, ParticleCurrency(item));
        if (wallet > 0) result = wallet;
    }
    if (cache != nullptr) cache->emplace(item, result);
    return result;
}
// The name the home build config shows for a placed building; empty when it cannot be read.
inline std::string BuildName(Runtime& r, Object* build) {
    try {
        auto* config = Call(r, build, "GetBuildConfig", "Azur.Gameplay.Table.TDHomeBuilding");
        auto* name = Call(r, config, "get_name", "Lens.Gameplay.Modules.BigWorld.Config.LangString");
        return Text(r, Call(r, name, "get_value", "System.String"));
    } catch (...) {
        return {};
    }
}
inline std::vector<Building> HomeBuildings(Runtime& r) {
    std::vector<Building> result;
    auto* builds = Call(r, Store(r), "GetBuildDatas",
        "System.Collections.Generic.Dictionary<System.UInt32,Lens.Gameplay.UI.Home.HomeBuildData>");
    for (auto* build : r.Items(builds, 4096)) {
        if (!build) continue;
        result.push_back({build, r.Read<std::uint32_t>(build, "guid", "System.UInt32"),
                          static_cast<std::int32_t>(r.Read<std::uint32_t>(build, "buildId", "System.UInt32"))});
    }
    std::sort(result.begin(), result.end(), [](const Building& a, const Building& b) { return a.guid < b.guid; });
    return result;
}
// The home building's production group: 0 for a building without a production page.
inline int ProductionGroup(Runtime& r, std::int32_t building) {
    return Int(r, Row(r, "TDHomeBuildingProduction", building), "get_groupId");
}
inline std::vector<Building> Buildings(Runtime& r, const std::set<std::int32_t>& groups) {
    std::vector<Building> result;
    for (const auto& building : HomeBuildings(r))
        if (groups.contains(ProductionGroup(r, building.id))) result.push_back(building);
    return result;
}
inline std::vector<Building> Buildings(Runtime& r, std::initializer_list<std::int32_t> groups) {
    return Buildings(r, std::set<std::int32_t>(groups.begin(), groups.end()));
}
inline int MaxQueue(Runtime& r, Object* module, std::int32_t building) {
    return r.Value<std::int32_t>(Call(r, module, "GetMaxproduceQueueNum", "System.Int32", {"System.Int32"}, {&building}));
}
inline Object* UIntArray(Runtime& r, const std::vector<int>& values) {
    auto* array = r.Array(r.Class("System.UInt32"), values.size());
    for (std::size_t i{}; i < values.size(); ++i) r.ArraySet(array, i, r.Box(static_cast<std::uint32_t>(values[i])));
    return array;
}
inline std::vector<Object*> PageList(Runtime& r, Object* module, std::int32_t building, std::int32_t tab) {
    return r.Items(Call(r, module, "GetProductDataListForPageProduct",
        "System.Collections.Generic.List<Lens.Gameplay.UI.Home.ProductConfigData>",
        {"System.Int32", "System.Int32"}, {&building, &tab}), 1024);
}

// ------------------------------------------------------------------------------------------------
// Hatching

class Hatchery {
public:
    void Reset() {
        pending_.reset();
        pendingCard_.reset();
        refused_.clear();
        observedQueued_.clear();
        cancelled_.clear();
        cancelledSinceTick_ = 0;
        collecting_.clear();
    }

    std::vector<Stake> Stakes(Runtime& r) {
        std::vector<Stake> result;
        auto* module = Products(r, Store(r));
        const auto now = ServerNow(r);
        for (const auto& stake : Find(r)) {
            Stake row{stake.guid, 0, MaxQueue(r, module, stake.id), 0};
            for (auto* entry : QueueItems(r, stake.data)) {
                ++row.queued;
                const auto egg = r.Read<std::uint32_t>(entry, "specialGuid", "System.UInt32");
                if (egg) row.eggs.push_back(egg);
                if (Ready(r, entry, now)) ++row.ready;
            }
            result.push_back(row);
        }
        return result;
    }

    std::vector<EggKind> Kinds(Runtime& r, bool hatching, const std::vector<Stake>& stakes,
                               HatchList& list, bool details) {
        list.current.clear();
        list.shiny.clear();
        list.owner = 0;
        std::map<std::pair<int, std::vector<int>>, int> free;
        std::string cardError;
        const auto eggs = Eggs(r, &cardError, list.owner, details ? &stakes : nullptr);
        std::map<int, std::string> names;
        const auto nameOf = [&](int id) -> const std::string& {
            const auto [entry, added] = names.try_emplace(id);
            if (added) entry->second = EggName(r, id);
            return entry->second;
        };
        std::map<std::uint32_t, std::uint32_t> queued;
        for (const auto& stake : stakes) for (const auto guid : stake.eggs) queued[guid] = stake.guid;
        for (const auto& egg : eggs) {
            if (hatching && Observe(egg)) ++cancelledSinceTick_;
            const auto at = queued.find(egg.guid);
            const auto stake = at != queued.end() ? at->second : egg.stake;
            if (at != queued.end()) queued.erase(at);
            if (egg.free && !stake) ++free[{egg.kind, egg.affixes}];
            if (stake || (egg.free && ShinyEgg(egg.affixes))) {
                auto& out = stake ? list.current : list.shiny;
                out.push_back({egg.guid, stake, egg.kind, egg.card, egg.affixes, nameOf(egg.kind)});
            }
        }
        // Queued eggs may no longer appear in GetAllEgg.
        for (const auto& [guid, stake] : queued) list.current.push_back({guid, stake});
        if (details) {
            for (const auto& egg : list.current) {
                if (!egg.kind || list.info.contains(egg.kind)) continue;
                try { list.info.emplace(egg.kind, Describe(r, egg.kind)); }
                catch (...) {} // Missing optional details cannot stop other production.
            }
        }
        std::erase_if(list.info, [&](const auto& row) {
            return !std::any_of(list.current.begin(), list.current.end(), [&](const auto& egg) { return row.first == egg.kind; });
        });
        std::vector<EggKind> result;
        for (const auto& [key, count] : free) {
            const auto& [id, tags] = key;
            EggKind kind{id, count, nameOf(id), tags};
            for (const auto tag : tags) {
                kind.affixes.push_back({tag, count, AffixLabel(r, tag)});
            }
            result.push_back(std::move(kind));
        }
        return result;
    }

    const std::string& AffixLabel(Runtime& r, int id) {
        if (const auto found = affixLabels_.find(id); found != affixLabels_.end())
            return found->second;
        auto text = AffixName(r, id);
        return affixLabels_.emplace(id,
            text.detail.empty() ? std::move(text.shortName) : std::move(text.detail)).first->second;
    }

    struct TickResult {
        int sent{}, collected{}, cancelled{};
        int skipped{};      // wanted eggs whose catch card the bag lacks
        int missingCard{};  // one such card, 0 for none
        std::string cardError;  // why catch cards could not be read; eggs then go out without the card check
        home_schedule::Wake wake;
        std::optional<EggPick> confirmed;
    };
    // kinds: egg kinds to hatch, in priority order.
    TickResult Tick(Runtime& r, const std::vector<int>& kinds, const std::vector<EggPick>& picks,
                    bool collect, double confirmWait, const std::vector<int>& filter,
                    const std::vector<EggPick>& prismatic, const std::vector<std::uint32_t>& individuals,
                    std::uint32_t individualOwner) {
        auto* module = Products(r, Store(r));
        const auto now = ServerNow(r);
        const auto stakes = Find(r);
        int collected{}, sent{};
        if (collect) {
            std::set<std::uint64_t> active;
            for (const auto& stake : stakes)
                for (auto* entry : QueueItems(r, stake.data)) {
                    const auto guid = r.Read<std::uint32_t>(entry, "guid", "System.UInt32");
                    const auto key = (static_cast<std::uint64_t>(stake.guid) << 32) | guid;
                    active.insert(key);
                    if (!Ready(r, entry, now)) continue;
                    if (const auto it = collecting_.find(key); it != collecting_.end() && Seconds(it->second) < confirmWait) continue;
                    collecting_[key] = Clock::now();
                    auto building = stake.guid;
                    r.Invoke(r.Method(mill::ProductModule, "ReqProductFinishByPGuidList", "System.Void",
                        {"System.UInt32", "System.UInt32[]", "System.Action<System.Int32,Protocal.Cs.SCProductFinish>"}),
                        module, {&building, UIntArray(r, {static_cast<int>(guid)}), nullptr});
                    ++collected;
                }
            std::erase_if(collecting_, [&](const auto& entry) { return !active.contains(entry.first); });
        }
        TickResult result{sent, collected, std::exchange(cancelledSinceTick_, 0)};
        if ((kinds.empty() && picks.empty()) || stakes.empty()) {
            if (!collected) result.wake = home_schedule::Idle();
            return result;
        }
        std::vector<Egg> eggs;
        // Hatching uses the egg's catch card. With none left the game refuses the egg with a message, and
        // every following egg would show it again, so eggs whose card is used up are skipped. The bag is
        // read again every check, so they go out once the player adds cards.
        Object* bag{};
        std::map<int, int> cards;
        const auto stocked = [&](int card) {
            if (card == 0) return true;
            const auto [it, added] = cards.try_emplace(card);
            if (added) {
                if (!bag) bag = Bag(r);
                it->second = Have(r, bag, card);
            }
            return it->second > 0;
        };
        std::uint32_t owner{};
        const auto individual = [&](const Egg& egg) {
            return owner && (!individualOwner || owner == individualOwner) &&
                std::find(individuals.begin(), individuals.end(), egg.guid) != individuals.end();
        };
        const auto wantsPrismatic = [&](const Egg& egg) {
            if (!ShinyEgg(egg.affixes)) return false;
            if (individual(egg)) return true;
            return std::any_of(prismatic.begin(), prismatic.end(),
                [&](const EggPick& pick) { return pick.kind == egg.kind && pick.affixes == egg.affixes; });
        };
        const auto available = [&](const Egg& egg) {
            return egg.free && !refused_.contains(egg.guid) && !cancelled_.contains(egg.guid) &&
                MatchesEggFilter(egg.affixes, filter) && (result.cardError.empty() || !wantsPrismatic(egg));
        };
        const auto cardOf = [&](const Egg& egg) { return wantsPrismatic(egg) ? kPrismaticCard : egg.card; };
        // Keep bag reads lazy. Failure after collecting must not lose the confirmed request count.
        try {
            eggs = Eggs(r, &result.cardError, owner);
            // Within one selected signature, reserve a finite quota for
            // individually chosen eggs before considering otherwise identical ones.
            if (!individuals.empty()) std::stable_partition(eggs.begin(), eggs.end(), individual);
            for (const auto& egg : eggs) {
                if (Observe(egg)) ++result.cancelled;
                if (!available(egg)) continue;
                const bool exact = std::any_of(picks.begin(), picks.end(), [&](const EggPick& pick) {
                    return pick.kind == egg.kind && pick.affixes == egg.affixes;
                });
                if (!exact && std::find(kinds.begin(), kinds.end(), egg.kind) == kinds.end()) continue;
                if (stocked(cardOf(egg))) continue;
                ++result.skipped;
                if (!result.missingCard) result.missingCard = cardOf(egg);
            }
        } catch (...) {
            if (!collected) throw;
            return {sent, collected, result.cancelled};
        }
        // Queue growth may belong to another egg. Only this egg on its requested stake confirms.
        if (pending_) {
            const bool queued = std::any_of(eggs.begin(), eggs.end(), [&](const Egg& e) {
                return e.guid == pending_->egg && e.stake == pending_->stake;
            });
            const auto confirms = [&](const auto& stake) {
                if (stake.guid != pending_->stake) return false;
                for (auto* entry : QueueItems(r, stake.data))
                    if (r.Read<std::uint32_t>(entry, "specialGuid", "System.UInt32") == pending_->egg) return true;
                return false;
            };
            if (queued || std::any_of(stakes.begin(), stakes.end(), confirms)) {
                result.confirmed = std::move(pending_->pick);
                pending_.reset();
                return result;
            } else if (Seconds(pending_->sent) < confirmWait) return result;
            else {
                refused_.insert(pending_->egg);
                pending_.reset();
            }
        }
        const Egg* chosen{};
        // Wait for the game to show the prismatic card on the egg before sending it to hatch.
        if (pendingCard_) {
            const auto at = std::find_if(eggs.begin(), eggs.end(), [&](const Egg& e) { return e.guid == pendingCard_->egg; });
            if (at == eggs.end() || !at->free || at->stake != 0) {
                pendingCard_.reset();
            } else if (at->assignedCard == kPrismaticCard) {
                pendingCard_.reset();
                if (available(*at) && stocked(cardOf(*at))) chosen = &*at;
            } else if (Seconds(pendingCard_->sent) < confirmWait) {
                return result;  // wait at the short interval until the card change shows
            } else {
                refused_.insert(pendingCard_->egg);
                pendingCard_.reset();
                return result;
            }
        }
        if (!chosen) {
            for (const auto& pick : picks) {
                for (const auto& egg : eggs)
                    if (egg.kind == pick.kind && egg.affixes == pick.affixes && available(egg) && stocked(cardOf(egg))) {
                        chosen = &egg;
                        break;
                    }
                if (chosen) break;
            }
        }
        if (!chosen) {
            for (const auto kind : kinds) {
                for (const auto& egg : eggs)
                    if (egg.kind == kind && available(egg) && stocked(cardOf(egg))) {
                        chosen = &egg;
                        break;
                    }
                if (chosen) break;
            }
        }
        if (!chosen) {
            result.wake = NextWake(r, stakes, now, collect, collected > 0, confirmWait);
            return result;
        }
        for (const auto& stake : stakes) {
            // Eggs already given to the stake hold a place even before its queue shows them.
            const auto queued = static_cast<int>(QueueItems(r, stake.data).size());
            const auto held = static_cast<int>(std::count_if(eggs.begin(), eggs.end(),
                [&](const Egg& e) { return e.stake == stake.guid; }));
            if (std::max(queued, held) >= MaxQueue(r, module, stake.id)) continue;
            auto* manager = r.Invoke(r.Method("Lens.Gameplay.Modules.Azur.AzurWorld", "get_petMgr",
                "Azur.Gameplay.PlayerModule.PetManager", {}, true));
            native::Require(manager != nullptr, "Kibo manager is not active");
            if (wantsPrismatic(*chosen) && chosen->assignedCard != kPrismaticCard) {
                auto eggGuid = chosen->guid;
                auto cardId = static_cast<std::uint32_t>(kPrismaticCard);
                r.Invoke(r.Method("Azur.Gameplay.PlayerModule.PetManager", "ReqSetEggCatchCard", "System.Void",
                    {"System.UInt32", "System.UInt32", "Azur.Gameplay.Core.Net.OnNetMsgCallback"}),
                    manager, {&eggGuid, &cardId, nullptr});
                pendingCard_ = PendingCard{chosen->guid, Clock::now()};
                return result;
            }
            auto building = stake.guid;
            auto guid = chosen->guid;
            r.Invoke(r.Method("Azur.Gameplay.PlayerModule.PetManager", "ReqHatchPetEgg", "System.Void",
                {"System.UInt32", "System.UInt32", "Azur.Gameplay.Core.Net.OnNetMsgCallback"}), manager, {&building, &guid, nullptr});
            pending_ = Pending{guid, stake.guid, Clock::now(), {chosen->kind, chosen->affixes}};
            ++result.sent;
            break;
        }
        if (result.sent == 0) result.wake = NextWake(r, stakes, now, collect, collected > 0, confirmWait);
        return result;
    }
    [[nodiscard]] bool Refused() const noexcept { return !refused_.empty(); }

private:
    struct PendingCard {
        std::uint32_t egg{};
        Clock::time_point sent;
    };
    struct Egg {
        std::uint32_t guid{};
        int kind{};
        bool free{};
        std::uint32_t stake{};  // the hatch stake holding it, 0 for none
        int card{};             // the catch card item it hatches with: its own, else the default, 0 for none
        std::vector<int> affixes;
        int assignedCard{};  // only explicit cardId confirms a card change
    };
    struct Pending {
        std::uint32_t egg{}, stake{};
        Clock::time_point sent;
        EggPick pick;
    };
    // Only a previously queued egg now present without a stake was withdrawn.
    // A missing row alone may be a completed hatch or an incomplete snapshot.
    bool Observe(const Egg& egg) {
        if (egg.stake) {
            observedQueued_.insert(egg.guid);
            return false;
        }
        return observedQueued_.erase(egg.guid) && cancelled_.insert(egg.guid).second;
    }
    static double Seconds(Clock::time_point since) { return std::chrono::duration<double>(Clock::now() - since).count(); }
    home_schedule::Wake NextWake(Runtime& r, const std::vector<Building>& stakes, double now, bool collect,
                                 bool requestInFlight, double confirmWait) {
        if (requestInFlight) return home_schedule::Immediate();
        home_schedule::Timers timers;
        const auto localNow = Clock::now();
        for (const auto& stake : stakes) {
            for (auto* entry : QueueItems(r, stake.data)) {
                if (!entry) continue;
                const auto finish = static_cast<double>(r.Read<std::uint32_t>(entry, "finishTime", "System.UInt32"));
                if (finish > now) { timers.After(finish - now); continue; }
                if (finish <= 0 || !collect) continue;
                const auto guid = r.Read<std::uint32_t>(entry, "guid", "System.UInt32");
                const auto key = (static_cast<std::uint64_t>(stake.guid) << 32) | guid;
                const auto it = collecting_.find(key);
                if (it == collecting_.end()) return home_schedule::Immediate();
                const double remaining = confirmWait - std::chrono::duration<double>(localNow - it->second).count();
                if (remaining > 0.0) timers.After(remaining);
                else return home_schedule::Immediate();
            }
        }
        return timers.Any() ? home_schedule::Timed(timers.Best()) : home_schedule::Idle();
    }
    static std::vector<Building> Find(Runtime& r) {
        const auto hatch = r.Enum("Protocal.Cs.WorldMapBuildType", "WmbtHatch");
        std::vector<Building> result;
        auto* builds = Call(r, Store(r), "GetBuildDatas",
            "System.Collections.Generic.Dictionary<System.UInt32,Lens.Gameplay.UI.Home.HomeBuildData>");
        for (auto* build : r.Items(builds, 4096)) {
            if (!build || r.Value<std::int32_t>(Call(r, build, "GetBuildType", "Protocal.Cs.WorldMapBuildType")) != hatch) continue;
            result.push_back({build, r.Read<std::uint32_t>(build, "guid", "System.UInt32"),
                              static_cast<std::int32_t>(r.Read<std::uint32_t>(build, "buildId", "System.UInt32"))});
        }
        std::sort(result.begin(), result.end(), [](const Building& a, const Building& b) { return a.guid < b.guid; });
        return result;
    }
    // A running entry has its finish time; entries behind it have none yet.
    static bool Ready(Runtime& r, Object* entry, double now) {
        const auto finish = r.Read<std::uint32_t>(entry, "finishTime", "System.UInt32");
        return finish > 0 && finish <= now;
    }
    // The catalog is refreshed before cooking and goods. Missing card data
    // must not prevent either task, or authorize a prismatic card change.
    static std::vector<Egg> Eggs(Runtime& r, std::string* cardError, std::uint32_t& owner,
                                 const std::vector<Stake>* stakes = nullptr) {
        auto* players = r.Invoke(r.Method("Lens.Gameplay.Modules.Azur.AzurWorld", "get_playerMgr",
            "Azur.Gameplay.PlayerModule.PlayerManager", {}, true));
        native::Require(players != nullptr, "Player manager is not active");
        owner = r.Value<std::uint32_t>(Call(r, players, "get_myPlayerId", "System.UInt32"));
        auto* data = Call(r, players, "get_myPlayerData", "Azur.Gameplay.PlayerModule.MyPlayerData");
        native::Require(data != nullptr, "Player data is not active");
        auto* store = Call(r, data, "get_petData", "Lens.Gameplay.UI.PetStore");
        native::Require(store != nullptr, "Kibo store is not active");
        const auto normal = r.Enum("Protocal.Cs.PetEggHatchState", "PehsNormal");
        bool cards = cardError != nullptr;
        const auto readCard = [&](auto&& read) -> std::uint32_t {
            if (!cards) return 0;
            try {
                return read();
            } catch (const std::exception& error) {
                *cardError = error.what();
                cards = false;
                return 0;
            }
        };
        const auto fallback = readCard([&] { return r.Value<std::uint32_t>(Call(r, store, "GetDefaultCatchCardId", "System.UInt32")); });
        std::vector<Egg> result;
        for (auto* egg : r.Items(Call(r, store, "GetAllEgg",
                 "System.Collections.Generic.Dictionary<System.UInt32,Lens.Gameplay.UI.PetEggData>"), 100000)) {
            if (!egg) continue;
            const auto stake = r.Read<std::uint32_t>(egg, "hatchBuildGuid", "System.UInt32");
            const auto card = readCard([&] { return r.Read<std::uint32_t>(egg, "cardId", "System.UInt32"); });
            std::vector<int> tags;
            if (auto* list = r.Read<Object*>(egg, "affixList", "System.Collections.Generic.List<System.UInt32>")) {
                for (auto* value : r.Items(list, 64))
                    tags.push_back(static_cast<int>(r.Value<std::uint32_t>(value)));
                std::sort(tags.begin(), tags.end());
                tags.erase(std::unique(tags.begin(), tags.end()), tags.end());
            }
            result.push_back({r.Read<std::uint32_t>(egg, "guid", "System.UInt32"),
                              static_cast<int>(r.Read<std::uint32_t>(egg, "configId", "System.UInt32")),
                              r.Read<std::int32_t>(egg, "hatchState", "@enum32") == normal &&
                                  !r.Read<bool>(egg, "lockState", "System.Boolean") && stake == 0,
                              stake, static_cast<int>(card ? card : fallback), std::move(tags), static_cast<int>(card)});
        }
        // GetAllEgg can omit items moved to a stake. GetEggData with
        // isCreate=false is a read-only lookup of that exact GUID.
        if (stakes) for (const auto& stake : *stakes) for (auto guid : stake.eggs) {
            if (std::any_of(result.begin(), result.end(), [&](const auto& e) { return e.guid == guid; })) continue;
            try {
                bool create{};
                auto* egg = Call(r, store, "GetEggData", "Lens.Gameplay.UI.PetEggData",
                    {"System.UInt32", "System.Boolean"}, {&guid, &create});
                if (!egg || r.Read<std::uint32_t>(egg, "guid", "System.UInt32") != guid) continue;
                const auto kind = r.Read<std::uint32_t>(egg, "configId", "System.UInt32");
                const auto card = readCard([&] { return r.Read<std::uint32_t>(egg, "cardId", "System.UInt32"); });
                result.push_back({guid, static_cast<int>(kind), false, stake.guid, static_cast<int>(card)});
            } catch (...) {} // Preserve the queue GUID if optional details are unavailable.
        }
        if (cardError && !cards)
            for (auto& egg : result) egg.card = 0;
        return result;
    }
    static std::string EggName(Runtime& r, int id) {
        if (const auto* name = home_names::Shared().Find(home_names::Egg, id)) return *name;
        auto* row = Row(r, "TDPetEgg", id);
        auto* name = row ? Call(r, row, "get_name", "Lens.Gameplay.Modules.BigWorld.Config.LangString") : nullptr;
        return name ? Text(r, Call(r, name, "get_value", "System.String")) : std::string{};
    }

    struct AffixText {
        std::string shortName, detail;
    };
    static std::string PlainText(std::string text) {
        std::string result;
        result.reserve(text.size());
        bool tag{};
        for (const char c : text) {
            if (c == '<') { tag = true; continue; }
            if (tag) { if (c == '>') tag = false; continue; }
            result += c;
        }
        return result;
    }
    static EggInfo Describe(Runtime& r, int kind) {
        EggInfo info;
        const auto plain = [&](Object* row, const char* field) {
            if (!row) return std::string{};
            auto* name = Call(r, row, field, "Lens.Gameplay.Modules.BigWorld.Config.LangString");
            return name ? PlainText(Text(r, Call(r, name, "get_value", "System.String"))) : std::string{};
        };
        auto* egg = Row(r, "TDPetEgg", kind);
        info.description = plain(egg, "get_desc");
        // JP probList describes rarity, independently of species weights.
        auto* rules = Row(r, "TDEggProbList", Int(r, egg, "get_probList"));
        std::size_t index{};
        for (const auto* field : {"get_probability_SSR", "get_probability_SR", "get_probability_R5",
                                  "get_probability_R4", "get_probability_R3", "get_probability_R2", "get_probability_R1"})
            info.rarity[index++] = Int(r, rules, field);
        auto* item = Row(r, "TDEggPoolitem", kind);
        std::map<int, int> weights;
        for (const auto* field : {"get_kipopool1", "get_kipopool2", "get_kipopool3", "get_kipopool4"}) {
            const auto id = Int(r, item, field);
            if (!id) continue;
            auto* pool = Row(r, "TDEggPooltype", id);
            if (!pool) return info; // Do not normalize a truncated distribution.
            for (const auto& pair : Pairs(r, pool, "get_poolTypeProb")) {
                if (pair.size() != 2 || pair[0] <= 0 || pair[1] <= 0) return info;
                weights[pair[0]] += pair[1];
            }
        }
        for (const auto& [id, weight] : weights) {
            auto name = plain(Row(r, "TDPet", id), "get_name");
            if (name.empty()) name = "#" + std::to_string(id);
            info.species.emplace_back(std::move(name), weight);
        }
        return info;
    }
    static AffixText AffixName(Runtime& r, int id) {
        auto* row = Row(r, "TDEggAffix", id);
        if (!row) return {"#" + std::to_string(id), {}};
        const auto read = [&](const char* getter) -> std::string {
            try {
                auto* lang = Call(r, row, getter, "Lens.Gameplay.Modules.BigWorld.Config.LangString");
                return lang ? PlainText(Text(r, Call(r, lang, "get_value", "System.String"))) : std::string{};
            } catch (...) { return {}; }
        };
        auto shortName = read("get_affixname");
        const auto description = read("get_affixtxt");
        const auto name = read("get_name");
        if (shortName.empty()) shortName = name;
        if (shortName.empty()) shortName = "#" + std::to_string(id);
        std::string detail = shortName;
        if (!description.empty()) detail += " · " + description;
        if (!name.empty() && name != shortName) detail += " (" + name + ")";
        return {std::move(shortName), std::move(detail)};
    }
    std::map<int, std::string> affixLabels_;
    std::optional<PendingCard> pendingCard_;
    std::optional<Pending> pending_;
    std::set<std::uint32_t> refused_;
    std::set<std::uint32_t> observedQueued_, cancelled_;
    int cancelledSinceTick_{};
    std::map<std::uint64_t, Clock::time_point> collecting_;
};

// ------------------------------------------------------------------------------------------------
// Cooking and goods: buildings that take one order at a time

class Producer {
public:
    void Reset() { pending_.reset(); refused_.clear(); collecting_.clear(); }
    [[nodiscard]] bool Refused() const noexcept { return !refused_.empty(); }
    [[nodiscard]] bool RefusedKey(int key) const { return refused_.contains(key); }

    std::vector<Site> Sites(Runtime& r, const std::vector<Building>& buildings) {
        std::vector<Site> result;
        auto* module = Products(r, Store(r));
        const auto now = ServerNow(r);
        for (const auto& building : buildings) {
            const auto queue = mill::Progress(r, building.data, now);
            result.push_back({building.guid, queue.count, MaxQueue(r, module, building.id), queue.left, queue.done});
        }
        return result;
    }

    // orders: candidates in priority order, each with the most units wanted now (0 = skip).
    // allowed(building id, recipe): whether a building can make a recipe. cook: ReqCook, else ReqNormalProductStart.
    template<class Allowed>
    OrderResult Tick(Runtime& r, const std::vector<Building>& buildings, const std::vector<std::pair<Order, int>>& orders,
                     Allowed&& allowed, bool cook, bool collect, double confirmWait,
                     const std::set<std::uint32_t>& excludedFromCollect = {}, home_production::Policy policy = {}) {
        OrderResult result;
        if (buildings.empty()) { result.outcome = Outcome::NoSite; return result; }
        auto* module = Products(r, Store(r));
        const auto now = ServerNow(r);
        // A confirmed or refused order returns first: the caller takes it off the targets before the next order.
        if (pending_) {
            bool confirmed{};
            for (const auto& building : buildings)
                if (building.guid == pending_->building)
                    confirmed = mill::OrderAdded(pending_->queue, mill::ProductionQueue(r, building.data),
                                                pending_->product, pending_->units);
            if (confirmed) {
                result.confirmedKey = pending_->key;
                result.confirmedUnits = pending_->units;
                pending_.reset();
                result.outcome = Outcome::Wait;
                return result;
            } else if (std::chrono::duration<double>(Clock::now() - pending_->sent).count() < confirmWait) {
                result.outcome = Outcome::Wait;
                return result;
            } else {
                result.refusedKey = pending_->key;
                refused_.insert(pending_->key);
                pending_.reset();
                result.outcome = Outcome::Wait;
                return result;
            }
        }
        if (collect) result.collected = Collect(r, module, buildings, now, confirmWait, excludedFromCollect);
        std::vector<home_production::Capacity> sites;
        sites.reserve(buildings.size());
        bool room{};
        for (const auto& building : buildings) {
            const auto max = MaxQueue(r, module, building.id);
            const auto& site = sites.emplace_back(mill::CapacityFor(r, building, max, now, policy.balance));
            room = room || site.queued < site.max;
        }
        // Full: every queue is taken, orders wait. Idle: a queue is free but no order can go now.
        if (!room) {
            result.outcome = Outcome::Full;
            result.wake = NextWake(r, buildings, now, collect, result.collected > 0, confirmWait, excludedFromCollect);
            return result;
        }
        for (const auto& [order, wanted] : orders) {
            if (wanted <= 0 || refused_.contains(order.key) || order.items.empty() || order.items.size() != order.per.size())
                continue;
            int units = wanted;
            // A custom cooking choice can put the same item in two ingredient groups.
            // Keep the original rows for the game, count that stock only once.
            std::map<int, std::int64_t> needed;
            for (std::size_t i{}; i < order.items.size(); ++i) {
                if (order.items[i] <= 0 || order.per[i] <= 0) { units = -1; break; }
                needed[order.items[i]] += order.per[i];
            }
            if (units < 0) continue;
            for (const auto& [item, amount] : needed) {
                const auto have = Count(r, item);
                if (have < 0 || amount > INT32_MAX) { units = -1; break; }
                units = std::min(units, have / static_cast<int>(amount));
            }
            if (units < 0) continue;
            const auto pick = home_production::Choose(sites, std::max(1, units),
                [&](int id) { return allowed(id, order.recipe); }, policy);
            if (!pick.units) continue;
            if (!units) { result.missingStock = true; continue; }
            std::int32_t product = order.product;
            const auto limit = r.Value<std::int32_t>(Call(r, module, "GetMaxCanProductNum", "System.Int32", {"System.Int32"}, {&product}));
            units = std::min(pick.units, limit > 0 ? limit : Int(r, Row(r, "TDProducts", product), "get_numberLimit"));
            if (units <= 0) continue;
            const auto& building = buildings[pick.index];
            auto slot = mill::TryProductionSlot(building.guid, confirmWait);
            if (!slot) { result.outcome = Outcome::Wait; return result; }
            auto before = mill::ProductionQueue(r, building.data);
            if (before.size() != static_cast<std::size_t>(sites[pick.index].queued)) {
                result.outcome = Outcome::Wait;
                return result;
            }
            Send(r, module, cook, building.guid, order, units);
            pending_ = Pending{order.key, units, order.product, building.guid, std::move(before), Clock::now(), std::move(slot)};
            result.outcome = Outcome::Sent;
            return result;
        }
        result.outcome = Outcome::Idle;
        result.wake = NextWake(r, buildings, now, collect, result.collected > 0, confirmWait, excludedFromCollect);
        return result;
    }

private:
    struct Pending {
        int key{}, units{}, product{};
        std::uint32_t building{};
        std::vector<mill::ProductionEntry> queue;
        Clock::time_point sent;
        mill::ProductionSlot slot;
    };
    home_schedule::Wake NextWake(Runtime& r, const std::vector<Building>& buildings, double now, bool collect,
                                 bool requestInFlight, double confirmWait, const std::set<std::uint32_t>& excludedFromCollect) {
        if (requestInFlight) return home_schedule::Immediate();
        home_schedule::Timers timers;
        const auto localNow = Clock::now();
        for (const auto& building : buildings) {
            const auto queue = mill::Progress(r, building.data, now);
            if (queue.left > 0) {
                if (queue.seconds > 0.0) timers.After(queue.seconds);
                else return home_schedule::Immediate();
                continue;
            }
            if (!collect || queue.done <= 0 || excludedFromCollect.contains(building.guid)) continue;
            const auto it = collecting_.find(building.guid);
            if (it == collecting_.end()) return home_schedule::Immediate();
            const double remaining = confirmWait - std::chrono::duration<double>(localNow - it->second.sent).count();
            if (remaining > 0.0) timers.After(remaining);
            else return home_schedule::Immediate();
        }
        return timers.Any() ? home_schedule::Timed(timers.Best()) : home_schedule::Idle();
    }
    static void Send(Runtime& r, Object* module, bool cook, std::uint32_t building, const Order& order, int units) {
        auto guid = building;
        auto recipe = static_cast<std::uint32_t>(order.recipe);
        auto count = static_cast<std::uint32_t>(units);
        if (cook) {
            r.Invoke(r.Method(mill::ProductModule, "ReqCook", "System.Void",
                {"System.UInt32", "System.UInt32", "System.UInt32", "System.UInt32[]", "System.UInt32[]", "System.Action<System.Int32>"}),
                module, {&guid, &recipe, &count, UIntArray(r, order.items), UIntArray(r, order.per), nullptr});
        } else {
            r.Invoke(r.Method(mill::ProductModule, "ReqNormalProductStart", "System.Void",
                {"System.UInt32", "System.UInt32", "System.UInt32", "System.UInt32[]", "System.Action<System.Int32>"}),
                module, {&guid, &recipe, &count, UIntArray(r, order.choice), nullptr});
        }
    }
    // A building is collected once its whole queue is done, never halfway. A request is not repeated for the
    // same building within the confirm wait, so a full bag or a slow reply does not resend it every tick.
    int Collect(Runtime& r, Object* module, const std::vector<Building>& buildings, double now, double confirmWait,
                const std::set<std::uint32_t>& excludedFromCollect) {
        int collected{};
        for (const auto& building : buildings) {
            if (excludedFromCollect.contains(building.guid)) continue;
            const auto queue = mill::Progress(r, building.data, now);
            if (queue.left != 0 || queue.done <= 0 || !r.Value<bool>(Call(r, building.data, "CanReward", "System.Boolean"))) continue;
            auto slot = mill::TryProductionSlot(building.guid, confirmWait);
            if (!slot) continue;
            collecting_[building.guid] = {Clock::now(), std::move(slot)};
            auto guid = building.guid;
            r.Invoke(r.Method(mill::ProductModule, "ReqProductFinish", "System.Void",
                {"System.UInt32", "System.Action<System.Int32,Protocal.Cs.SCProductFinish>"}), module, {&guid, nullptr});
            ++collected;
        }
        return collected;
    }
    std::optional<Pending> pending_;
    std::set<int> refused_;
    std::map<std::uint32_t, mill::PendingCollection> collecting_;
};

// ------------------------------------------------------------------------------------------------
// Recipe and goods lists

inline std::vector<Building> CookBuildings(Runtime& r, const Layout& layout) {
    return Buildings(r, {layout.cookGroup, layout.cookShopGroup});
}

// Recipes of every cooking building. sites: recipe -> building ids that list it.
inline std::vector<CookRecipe> CookRecipes(Runtime& r, const Layout& layout, std::map<int, std::set<int>>& sites) {
    std::vector<CookRecipe> result;
    sites.clear();
    auto* module = Products(r, Store(r));
    std::set<int> seen;
    for (const auto& pot : CookBuildings(r, layout))
    for (auto* config : PageList(r, module, pot.id, -1)) {
        if (!config || !r.Read<bool>(config, "IsFood", "System.Boolean")) continue;
        CookRecipe recipe;
        recipe.id = r.Read<std::int32_t>(config, "Id", "System.Int32");
        sites[recipe.id].insert(pot.id);
        if (!seen.insert(recipe.id).second) continue;
        recipe.locked = r.Read<bool>(config, "IsLock", "System.Boolean");
        recipe.price = r.Read<std::int32_t>(config, "PriceChangePercent", "System.Int32");
        const auto* name = home_names::Shared().Find(home_names::Recipe, recipe.id);
        recipe.name = name ? *name : Text(r, r.Read<Object*>(config, "ItemName", "System.String"));
        auto* row = Row(r, "TDProductsMultiQuality", recipe.id);
        if (!row) continue;
        SetCookOutputs(recipe, Pairs(r, row, "get_productId"));
        for (const auto& need : Pairs(r, row, "get_calculateNeedMaterial")) {
            if (need.empty()) continue;
            CookGroup group{need[0], {}};
            auto* table = Row(r, "TDFoodMaterialGroup", need[0]);
            auto* items = table ? Call(r, table, "get_includeItems",
                "System.Collections.Generic.Dictionary<System.Int32,System.Int32>") : nullptr;
            for (auto* key : r.Keys(items, 256)) {
                auto item = r.Value<std::int32_t>(key);
                group.items[r.Value<std::int32_t>(Call(r, items, "get_Item", "System.Int32", {"System.Int32"}, {&item}))] = item;
            }
            recipe.groups.push_back(std::move(group));
        }
        result.push_back(std::move(recipe));
    }
    return result;
}

inline int CookProduct(Runtime& r, std::int32_t recipe, const std::vector<int>& selected) {
    return r.Value<std::int32_t>(r.Invoke(r.Method("Azur.Gameplay.Table.TDProductsMultiQualityTable",
        "CalculateProductIdFromSelects", "System.Int32", {"System.Int32", "System.UInt32[]"}, true),
        nullptr, {&recipe, UIntArray(r, selected)}));
}

// The game's same-quality materials for a recipe, with the items of overridden groups swapped for the
// item of the chosen quality. overrides: group -> quality.
inline std::vector<Material> CookMaterials(Runtime& r, const CookRecipe& recipe, int quality, const std::map<int, int>& overrides) {
    std::vector<Material> result;
    auto* module = Products(r, Store(r));
    auto* bag = Bag(r);
    std::int32_t id = recipe.id, grade = quality;
    for (auto* entry : r.Items(Call(r, module, "GetDefaultGradeMaterials",
             "System.Collections.Generic.List<Lens.Gameplay.UI.Home.ProductMaterialData>",
             {"System.Int32", "System.Int32"}, {&id, &grade}), 64)) {
        if (!entry) return {};
        int item = r.Read<std::int32_t>(entry, "ItemId", "System.Int32");
        const int per = r.Read<std::int32_t>(entry, "ItemNum", "System.Int32");
        for (const auto& group : recipe.groups) {
            const auto chosen = overrides.find(group.group);
            if (chosen == overrides.end()) continue;
            const bool member = std::any_of(group.items.begin(), group.items.end(), [&](const auto& pair) { return pair.second == item; });
            if (!member) continue;
            if (const auto swap = group.items.find(chosen->second); swap != group.items.end()) item = swap->second;
            break;
        }
        result.push_back({item, per, ItemName(r, item), Have(r, bag, item)});
    }
    return result;
}

struct CookSelection {
    int quality{}, product{}, possible{};
    std::vector<Material> materials;
};

inline CookSelection SelectCook(Runtime& r, const CookRecipe& recipe, int quality,
                              const std::map<int, int>& overrides, bool anyQuality, bool keepShortage = false) {
    const auto read = [&](int grade) {
        CookSelection selected;
        selected.product = recipe.outputs[grade - 1];
        if (!selected.product) return selected;
        selected.quality = grade;
        selected.materials = CookMaterials(r, recipe, grade, overrides);
        if (!overrides.empty() && !selected.materials.empty()) {
            std::vector<int> items;
            for (const auto& material : selected.materials) items.push_back(material.item);
            selected.product = CookProduct(r, recipe.id, items);
            selected.quality = 0;
            for (int actual = 1; actual <= 5; ++actual)
                if (selected.product && recipe.outputs[actual - 1] == selected.product) {
                    selected.quality = actual;
                    break;
                }
            if (!selected.quality) return CookSelection{};
        }
        selected.possible = selected.materials.empty() ? 0 : INT32_MAX;
        for (const auto& material : selected.materials)
            selected.possible = std::min(selected.possible,
                material.per > 0 ? material.have / material.per : 0);
        return selected;
    };
    if (!anyQuality) return read(quality);
    CookSelection best, shortage;
    for (int grade = 5; grade >= 1; --grade) {
        auto selected = read(grade);
        if (keepShortage && !shortage.product && selected.product && !selected.materials.empty() && !selected.possible)
            shortage = selected;
        if (selected.possible > 0 && selected.quality > best.quality) {
            if (overrides.empty()) return selected;
            best = std::move(selected);
        }
    }
    return best.product ? best : shortage;
}

// Every product a production building can order. The workbench and the studio keep their goods
// page, the page that already lists the semi-finished goods next to the products; a building
// type this plugin was not written for (furnace, tannery, weaving shop) is read with tab -1,
// which returns every page of it. sites: recipe -> building ids that list it.
inline std::vector<Product> Catalog(Runtime& r, const Layout& layout, const std::set<std::int32_t>& groups,
                                    const std::map<std::int32_t, int>& regionByGroup,
                                    const std::map<int, std::vector<Material>>& optionGroups,
                                    std::map<int, std::set<int>>& sites) {
    std::vector<Product> result;
    sites.clear();
    auto* module = Products(r, Store(r));
    std::map<int, int> counts;
    std::map<int, std::string> optionNames;
    std::set<int> seen;
    for (const auto& building : Buildings(r, groups)) {
        const auto group = ProductionGroup(r, building.id);
        const auto tab = group == layout.workbenchGroup || group == layout.studioGroup ? layout.goodsTab : -1;
        std::vector<Object*> configs;
        try {
            configs = PageList(r, module, building.id, tab);
        } catch (...) {
            continue;  // a building without a production page has nothing to add
        }
        for (auto* config : configs) {
            if (!config) continue;
            const auto id = r.Read<std::int32_t>(config, "Id", "System.Int32");
            sites[id].insert(building.id);
            if (!seen.insert(id).second) continue;
            const auto reward = Entries(r, id, "get_rewardId");
            if (reward.empty()) continue;
            Product product;
            product.recipe = id;
            product.item = reward.front().first;
            product.count = std::max(1, reward.front().second);
            product.type = Int(r, Row(r, "TDCommonItem", product.item), "get_type");
            product.price = r.Read<std::int32_t>(config, "PriceChangePercent", "System.Int32");
            product.locked = r.Read<bool>(config, "IsLock", "System.Boolean");
            if (const auto region = regionByGroup.find(group); region != regionByGroup.end())
                product.region = region->second;
            const auto* name = home_names::Shared().Find(home_names::Item, product.item);
            product.name = name ? *name : Text(r, r.Read<Object*>(config, "ItemName", "System.String"));
            product.stock = Count(r, product.item, &counts);
            for (const auto& [item, count] : Entries(r, id, "get_material"))
                product.materials.push_back({item, count, ItemName(r, item), Count(r, item, &counts)});
            auto* recipe = Row(r, "TDProducts", id);
            if (!recipe) continue;
            const auto groupsForRecipe = r.Ints(Call(r, recipe, "get_materialSelect", "System.Collections.Generic.List<System.Int32>"));
            for (auto groupId : groupsForRecipe) {
                auto* rows = r.Invoke(r.Method("Azur.Gameplay.Table.TDProductsMaterialGroupTable", "GetMaterialGroupsByGroupID",
                    "System.Collections.Generic.List<Azur.Gameplay.Table.TDProductsMaterialGroup>", {"System.Int32"}, true),
                    nullptr, {&groupId});
                std::vector<Material> options;
                for (auto* row : r.Items(rows)) {
                    const auto fields = Numbers(Text(r, Call(r, row, "get_material", "System.String")), '#');
                    const int selection = Int(r, row, "get_id");
                    if (fields.size() != 3 || fields[1] <= 0 || fields[2] <= 0 || selection <= 0) continue;
                    Material option{fields[1], fields[2], {}, Count(r, fields[1], &counts), selection};
                    auto [label, added] = optionNames.try_emplace(option.item);
                    if (added) {
                        if (ParticleItem(option.item)) {
                            auto* currency = Row(r, "TDCurrency", ParticleCurrency(option.item));
                            auto* value = currency ? Call(r, currency, "get_name", "Lens.Gameplay.Modules.BigWorld.Config.LangString") : nullptr;
                            if (value) label->second = Text(r, Call(r, value, "get_value", "System.String"));
                        } else label->second = ItemName(r, option.item);
                    }
                    option.name = label->second;
                    options.push_back(std::move(option));
                }
                if (options.empty()) { product.locked = true; break; }
                if (product.options.empty()) {
                    // Old preferences are indices in the packaged order, not table row indices.
                    const int output = ParticleItem(product.item) ? ParticleCurrency(product.item) : product.item;
                    if (const auto old = optionGroups.find(output); old != optionGroups.end()) {
                        const auto rank = [&](const Material& m) {
                            return std::find_if(old->second.begin(), old->second.end(), [&](const Material& v) { return v.item == m.item; });
                        };
                        std::stable_sort(options.begin(), options.end(), [&](const Material& x, const Material& y) { return rank(x) < rank(y); });
                        for (auto& m : options) {
                            const auto previous = rank(m);
                            if (m.name.empty() && previous != old->second.end()) m.name = previous->name;
                        }
                    }
                    product.options = std::move(options);
                } else {
                    product.additionalGroups.push_back(std::move(options));
                }
            }
            if (!product.options.empty()) product.fixedInputs = product.materials;
            result.push_back(std::move(product));
        }
    }
    std::sort(result.begin(), result.end(), [](const Product& a, const Product& b) {
        return a.type != b.type ? a.type < b.type : a.item < b.item;
    });
    return result;
}
} // namespace cabbird::plugins::workshop
