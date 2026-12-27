#pragma once
// Release of this run's ordinary captures and quick production of star knot cards, through the
// game's own requests. Release follows HomeInventory's native release (PetManager.ReqRemovePet with
// a managed reply inbox). Only the GUID and species from a completed capture
// may be handled, and the GUID must not have existed when this run began.
// Game protections and unread scores always prevent release. Route and work use separate
// aptitude floors. Work captures below the score are only listed by default. Only this
// mode can relax protection for specials, rare species and fruit-fed individuals.
// Cards use the quick production of L_ProductStore.
#include "cabbird/plugin_support/native_reply.hpp"
#include "cabbird/plugin_support/xlua_values.hpp"
#include "cabbird/sdk/localization.hpp"
#include "settings.hpp"
#include "scan_metrics.hpp"

#include <algorithm>
#include <chrono>
#include <cstdint>
#include <functional>
#include <map>
#include <optional>
#include <set>
#include <string>
#include <vector>

namespace route_capture {
class Upkeep final {
    using Runtime = cabbird::plugins::native::Runtime;
    using Object = cabbird::plugins::native::Object;
    using Clock = std::chrono::steady_clock;
    static constexpr auto kWorld = "Lens.Gameplay.Modules.Azur.AzurWorld";
    static constexpr std::size_t kGroup = 10;          // the server takes at most this many per request
    static constexpr auto kSettle = std::chrono::seconds(2);      // aptitude data arrives after the pet
    static constexpr auto kUnread = std::chrono::seconds(30);     // then keep a pet whose aptitude never arrived
    static constexpr auto kReplyTimeout = std::chrono::seconds(10);
    static constexpr auto kMuteAfter = std::chrono::seconds(2);   // the reward window opens after the reply
    static constexpr auto kCraftGap = std::chrono::seconds(5);
    static constexpr int kTries = 3;
    static constexpr std::uint32_t kRankS = 7;  // comprehension level 1..9 = F..SSS
public:
    using Note = std::function<void(std::string)>;
    struct Rules {
        bool all{};      // release every ordinary capture
        bool work{};     // judge the ticked work kibo
        bool release{};  // release the judged ones below the mark
        int minimum{};
        const std::vector<int>* picks{};
        bool preview{};
        int releaseKeepRank{7};  // aptitude floor to keep when releasing this run's captures (7 = S, 8 = SS, 9 = SSS)
        int keepRank{7};         // below-mark work captures: aptitude floor to keep (7 = S, 8 = SS, 9 = SSS)
        bool keepSpecial{true};  // keep special individuals among them
        bool keepRare{true};     // keep rare species among them
        bool keepFruit{true};
        int minimumStored{};  // zero means immediate release
    };
    void Bind(const cabbird::sdk::Localizer& text) noexcept { text_ = &text; }
    // A new run: the kibo already in storage are never released.
    void Restart() noexcept {
        base_.reset(); seen_.clear(); kept_.clear(); tries_.clear(); judged_.clear(); preview_.clear();
        confirmed_.clear(); unmatched_.clear(); names_.clear(); pending_ = false; next_release_ = {}; group_ = kGroup;
        product_.reset(); warned_ = false;
    }
    void Confirm(std::uint64_t guid, int species, Clock::time_point now) {
        if (!guid || species <= 0 || !base_ || base_->contains(guid)) return;
        const auto [it, inserted] = confirmed_.emplace(guid, species);
        if (inserted) {
            unmatched_.erase(guid);
            caught_at_ = now;
        }
        else if (it->second != species) kept_.insert(guid);
    }
    // Also busy while a capture has not reached the storage yet (at most kUnread after the last one).
    [[nodiscard]] bool Busy(Clock::time_point now) const noexcept {
        return inbox_.Active() || pending_ || (base_ && seen_.size() < confirmed_.size() && now - caught_at_ < kUnread);
    }
    [[nodiscard]] bool Muting(Clock::time_point now) const noexcept { return inbox_.Active() || now < mute_until_; }
    [[nodiscard]] std::uint64_t Released() const noexcept { return released_; }
    [[nodiscard]] Json Totals() const {
        return {{"released", Released()}, {"craftRequested", cards_.requested}, {"bagIncrease", cards_.observed}};
    }
    void ClearWork() { entries_.clear(); passed_ = missed_ = work_released_ = 0; }
    void ClearTotals() { ClearWork(); released_ = 0; cards_ = {}; }
    // The judged captures, newest first.
    [[nodiscard]] Json Work() const {
        auto list = Json::array();
        for (const auto& entry : entries_)
            list.push_back({{"name", entry.name}, {"job", entry.job}, {"score", entry.score}, {"state", entry.state}, {"reason", entry.reason}});
        return {{"passed", passed_}, {"missed", missed_}, {"released", work_released_}, {"list", std::move(list)}};
    }
    void Stop(Runtime& r) noexcept { inbox_.Reset(r); flight_.clear(); pending_ = false; cards_.CancelObservation(); }

    // Only called from the current player's Game tick.
    void Release(Runtime& r, Clock::time_point now, const Rules& rules,
                 const std::function<std::optional<bool>(int)>& rare, const Note& note, const Note& problem) {
        if (inbox_.Active()) {
            if (const auto reply = inbox_.Poll(r)) Settle(r, reply->code, now, note, problem);
            else if (now >= sent_ + kReplyTimeout) {
                problem(T("release.timeout", "The release request got no reply; retrying later"));
                inbox_.Reset(r); flight_.clear();
            }
            return;
        }
        if (now < next_release_) return;
        next_release_ = now + std::chrono::seconds(1);
        auto* manager = r.Invoke(r.Method(kWorld, "get_petMgr", "Azur.Gameplay.PlayerModule.PetManager", {}, true));
        cabbird::plugins::native::Require(manager != nullptr, "The kibo manager is unavailable");
        auto* store = Call(r, manager, "get_m_PetStore", "Lens.Gameplay.UI.PetStore");
        const auto stored = r.Items(Call(r, store, "GetOwnPetDic",
            "System.Collections.Generic.Dictionary<System.UInt64,Lens.Gameplay.UI.PetData>"));
        if (!base_) {
            if (stored.empty()) return;
            std::set<std::uint64_t> existing;
            for (auto* pet : stored) if (pet) existing.insert(Guid(r, pet));
            base_.emplace(std::move(existing));
            return;
        }
        // A trade, hatch or late warehouse sync can coincide with a capture.
        // Never assign a capture to a row by count or arrival order.
        std::size_t external{};
        for (auto* pet : stored) if (pet) {
            const auto guid = Guid(r, pet);
            if (!guid || base_->contains(guid)) continue;
            if (confirmed_.contains(guid)) seen_.try_emplace(guid, now);
            // The inventory update may arrive before this run's capture reply.
            else if (unmatched_.insert(guid).second) ++external;
        }
        if (external)
            note(F("release.resync", "Kept {0} new Kibo without a matching capture receipt", {std::to_string(external)}));
        std::vector<std::uint64_t> group;
        pending_ = false;
        // Track receipts and settle pending requests even below the threshold.
        // Only the confirmed captures considered below may be released.
        if (rules.minimumStored > 0 && std::count_if(stored.begin(), stored.end(),
            [](auto* pet) { return pet != nullptr; }) < rules.minimumStored) return;
        for (auto* pet : stored) {
            if (!pet) continue;
            const auto guid = Guid(r, pet);
            const auto receipt = confirmed_.find(guid);
            if (receipt == confirmed_.end() || kept_.contains(guid) || tries_[guid] >= kTries) continue;
            const auto first = seen_.at(guid);
            if (now - first < kSettle) { pending_ = true; continue; }
            const auto species = r.Read<std::int32_t>(pet, "configId", "System.Int32");
            if (species != receipt->second) {
                if (species <= 0 && now - first < kUnread) pending_ = true;
                else kept_.insert(guid);
                continue;
            }
            bool below{};
            if (rules.work && rules.picks) {
                const auto grades = Grades(r, pet, *rules.picks);
                if (grades && grades->empty()) {
                    if (now - first < kUnread) { pending_ = true; continue; }
                    kept_.insert(guid);
                    problem(F("release.kept", "Kept {0}: {1}", {Name(r, pet), T("work.reason.unread", "work score not read")}));
                    continue;
                }
                if (grades) {
                    const auto best = *std::ranges::max_element(*grades, {}, [](const auto& item) { return item.second; });
                    const auto name = Name(r, pet);
                    below = best.second < rules.minimum;
                    if (judged_.contains(guid)) {
                        // A retry must still match the current picks and threshold.
                        if (!below) { kept_.insert(guid); Mark(guid, "passed"); continue; }
                    } else {
                        entries_.insert(entries_.begin(), {guid, name, best.first, best.second, below ? "missed" : "passed", {}});
                        if (entries_.size() > kEntries) entries_.pop_back();
                        ++(below ? missed_ : passed_);
                        note(below ? F("work.missed", "{0}: work score {1}, below the mark of {2}", {name, std::to_string(best.second), std::to_string(rules.minimum)})
                                   : F("work.passed", "{0}: work score {1}, at the mark; kept", {name, std::to_string(best.second)}));
                        if (!below) { kept_.insert(guid); continue; }
                        judged_.insert(guid);
                    }
                }
            }
            const bool free = rules.all || (below && rules.work && rules.release);
            if (!free && !below) { kept_.insert(guid); continue; }
            if (free && group.size() >= group_) { pending_ = true; continue; }
            const bool workJudge = below && rules.work && rules.release;
            const auto reason = KeepReason(r, store, pet, rare, rules, workJudge);
            if (!reason && !free) { kept_.insert(guid); continue; }
            if (!reason) { group.push_back(guid); names_[guid] = Name(r, pet); continue; }
            if (reason->empty()) { if (now - first < kUnread) { pending_ = true; continue; }
                kept_.insert(guid); note(F("release.kept", "Kept {0}: {1}", {Name(r, pet), T("release.reason.unread", "rarity or aptitude unavailable")})); continue; }
            kept_.insert(guid);
            Mark(guid, "protected", *reason);
            note(F("release.kept", "Kept {0}: {1}", {Name(r, pet), *reason}));
        }
        if (group.empty()) return;
        if (rules.preview) {
            if (preview_ != group) note(F("upkeep.preview.release", "Would release {0} kibo; preview only", {std::to_string(group.size())}));
            preview_ = std::move(group);
            return;
        }
        preview_.clear();
        for (const auto guid : group) ++tries_[guid];
        cabbird::plugins::xlua::Values values(r);
        auto* table = values.NewTable();
        for (std::size_t index{}; index < group.size(); ++index)
            values.Set(table, values.Box(static_cast<std::int32_t>(index + 1)), values.Box(group[index]));
        inbox_.Create(r);
        flight_ = std::move(group);
        sent_ = now;
        // Install the inbox and flight before invoking: the game may answer synchronously.
        try {
            Call(r, manager, "ReqRemovePet", "System.Void", {"XLua.LuaTable", "Azur.Gameplay.Core.Net.OnNetMsgCallback"},
                 {table, inbox_.Callback(r)});
        } catch (...) { inbox_.Reset(r); flight_.clear(); throw; }
    }

    // Quick production of `card` up to `goal` in the bag (`have` now).
    void Craft(Runtime& r, std::uint32_t card, int have, int goal, Clock::time_point now, const Note& note, const Note& problem, bool preview = false) {
        cards_.Observe(card, have, now);
        if (now < next_craft_ || !card || card > INT32_MAX || goal <= 0) return;
        next_craft_ = now + kCraftGap;
        if (have >= goal) { warned_ = false; return; }
        cabbird::plugins::xlua::Values v(r);
        auto* manager = v.GetGlobal("L_ProductManager");
        auto* store = v.GetGlobal("L_ProductStore");
        cabbird::plugins::native::Require(manager && store, "The game's quick production is unavailable");
        if (product_card_ != card) { product_card_ = card; product_.reset(); }
        if (!product_) {
            product_ = Product{};
            const auto list = v.CallMethod(manager, "getQuickProductDataList");
            if (!list.empty() && v.IsTable(list.front()))
                for (auto* key : v.Keys(list.front())) {
                    auto* entry = v.Get(list.front(), key);
                    if (!v.IsTable(entry) || v.Integer(v.Get(entry, "itemId")) != card) continue;
                    product_ = Product{static_cast<std::int32_t>(v.Integer(v.Get(entry, "productId"))), v.Boolean(v.Get(entry, "isLock"))};
                    break;
                }
        }
        const auto warn = [&](std::string text) { if (!warned_) problem(std::move(text)); warned_ = true; };
        if (product_->id <= 0) return warn(T("craft.unavailable", "This card cannot be quick-produced; card crafting skipped"));
        if (product_->locked) return warn(T("craft.locked", "The recipe of this card is locked; card crafting skipped"));
        const auto idle = v.CallMethod(manager, "onIsHadIdleQueueWithFastProduct");
        if (idle.empty() || !v.Boolean(idle.front())) return;  // the production queue is full
        const auto number = [&](const char* method) {
            const auto values = v.CallMethod(manager, method, {v.Box(product_->id)});
            return values.empty() ? 0 : static_cast<int>(v.Number(values.front()));
        };
        const auto need = goal - have - number("onGetInFastProductCount");
        if (need <= 0) return;
        const auto most = number("getMaxCanProductNum");
        if (most <= 0) return warn(T("craft.materials", "Not enough materials for cards; card crafting paused"));
        warned_ = false;
        const auto amount = std::min(need, most);
        if (preview) {
            note(F("upkeep.preview.craft", "Would make {0} cards; preview only", {std::to_string(amount)}));
            return;
        }
        v.CallMethod(store, "req_CSProtoSimpleProductStart", {v.Box(product_->id), v.Box(static_cast<std::int32_t>(amount)), nullptr, nullptr});
        cards_.Record(card, have, amount, next_craft_);
        note(F("craft.started", "{0} cards left, below {1}; making {2}",
               {std::to_string(have), std::to_string(goal), std::to_string(amount)}));
    }

private:
    struct Product { std::int32_t id{}; bool locked{}; };
    std::string T(std::string_view key, std::string_view english) const { return text_->Text(key, english); }
    std::string F(std::string_view key, std::string_view english, std::initializer_list<std::string> arguments) const {
        std::vector<std::string_view> values(arguments.begin(), arguments.end());
        return text_->Format(key, english, values);
    }
    static Object* Call(Runtime& r, Object* object, const char* method, const char* result,
                        std::initializer_list<std::string_view> parameters = {}, std::initializer_list<void*> args = {}) {
        cabbird::plugins::native::Require(object != nullptr, std::string(method) + " receiver is unavailable");
        return r.Invoke(r.Method(r.Api().v1.il2cpp_object_get_class(object), method, result, parameters), object, args);
    }
    struct Entry { std::uint64_t guid{}; std::string name; int job{}, score{}; std::string state, reason; };
    static constexpr std::size_t kEntries = 50;
    void Mark(std::uint64_t guid, const char* state, std::string reason = {}) {
        for (auto& entry : entries_) if (entry.guid == guid) { entry.state = state; entry.reason = std::move(reason); }
    }
    // The scores of the jobs this kibo was ticked for; nullopt: not ticked, empty: not read yet.
    static std::optional<std::vector<std::pair<int, int>>> Grades(Runtime& r, Object* pet, const std::vector<int>& picks) {
        const auto species = r.Read<std::int32_t>(pet, "configId", "System.Int32");
        if (species <= 0) return std::vector<std::pair<int, int>>{};
        std::set<int> jobs;
        for (const auto pick : picks) if (pick % kWorkPickStep == species) jobs.insert(pick / kWorkPickStep);
        if (jobs.empty()) return std::nullopt;
        std::vector<std::pair<int, int>> grades;
        auto* list = Call(r, pet, "GetLaborInfoList", "System.Collections.Generic.List<Protocal.Cs.laborInfo>");
        if (!list) return grades;
        for (auto* item : r.Items(list)) {
            if (!item) continue;
            const auto job = static_cast<int>(r.Value<std::uint32_t>(Call(r, item, "get_laborId", "System.UInt32")));
            const auto grade = static_cast<int>(r.Value<std::uint32_t>(Call(r, item, "get_laborGrade", "System.UInt32")));
            if (grade > 0 && jobs.erase(job)) grades.emplace_back(job, grade);
        }
        // Choosing the best of multiple jobs requires every selected grade.
        if (!jobs.empty()) grades.clear();
        return grades;
    }
    static std::uint64_t Guid(Runtime& r, Object* pet) { return r.Read<std::uint64_t>(pet, "guid", "System.UInt64"); }
    static std::string Name(Runtime& r, Object* pet) {
        auto* name = Call(r, pet, "GetPetName", "System.String");
        return name ? r.View().ReadString(name).value_or(std::string{}) : std::string{};
    }
    // nullopt: release; empty: protection data pending; otherwise the reason to keep.
    std::optional<std::string> KeepReason(Runtime& r, Object* store, Object* pet,
                                          const std::function<std::optional<bool>(int)>& rare, const Rules& rules,
                                          bool workJudge) const {
        if (r.Read<bool>(pet, "canNotRelease", "System.Boolean") ||
            r.Read<std::uint32_t>(pet, "favorLv", "System.UInt32") >= 2)
            return T("release.reason.protected", "marked as non-releasable by the game");
        if (r.Read<bool>(pet, "isLock", "System.Boolean"))
            return T("release.reason.locked", "locked");
        if (r.Read<std::uint64_t>(pet, "heroId", "System.UInt64") != 0)
            return T("release.reason.hero", "bound to a character");
        if (r.Read<std::uint32_t>(pet, "roulettePos", "System.UInt32") != 0)
            return T("release.reason.roulette", "on the mount wheel");
        if (r.Read<std::uint32_t>(pet, "showBuildGuid", "System.UInt32") != 0)
            return T("release.reason.show", "on a display stand");
        if (r.Read<std::uint32_t>(pet, "workBuild", "System.UInt32") != 0 ||
            r.Read<std::int32_t>(pet, "workStatus", "Protocal.Cs.PetStationedWorkStatusType") != 0)
            return T("release.reason.work", "at work");
        auto guid = Guid(r, pet);
        const auto flag = [&](const char* method) { return r.Value<bool>(Call(r, store, method, "System.Boolean", {"System.UInt64"}, {&guid})); };
        // Only below-target work catches can relax these protections.
        const bool keepSpecial = !workJudge || rules.keepSpecial;
        const bool keepRare = !workJudge || rules.keepRare;
        const bool keepFruit = !workJudge || rules.keepFruit;
        const int requested = workJudge ? rules.keepRank : rules.releaseKeepRank;
        // A malformed floor must never disable S protection at the final release decision.
        const int rankFloor = requested >= 7 && requested <= 9 ? requested : static_cast<int>(kRankS);
        if (keepSpecial && (r.Read<std::int32_t>(pet, "special", "Protocal.Cs.PetSpecialType") > 0 ||
                            r.Read<std::uint32_t>(pet, "color", "System.UInt32") > 0 ||
                            flag("GetIsFlash") || flag("GetIsColor") || flag("GetIsSpecial")))
            return T("release.reason.special", "special individual");
        const auto species = r.Read<std::int32_t>(pet, "configId", "System.Int32");
        if (species <= 0) return std::string{};
        if (keepRare) {
            const auto isRare = rare(species);
            if (!isRare) return std::string{};  // Same bounded wait as incomplete aptitude data.
            if (*isRare) return T("release.reason.rare", "rare species");
        }
        std::set<std::uint32_t> attributes;
        std::uint32_t best{};
        for (auto* item : r.Items(r.Ref(pet, "comprehension", "System.Collections.Generic.List<Protocal.Cs.Comprehension>"))) {
            if (!item) return std::string{};
            const auto id = r.Value<std::uint32_t>(Call(r, item, "get_attrId", "System.UInt32"));
            if (!id || !attributes.insert(id).second) return std::string{};
            if (keepFruit && r.Value<bool>(Call(r, item, "get_feedFruit", "System.Boolean"))) return T("release.reason.fruit", "fed fruit");
            const auto rank = std::max(r.Value<std::uint32_t>(Call(r, item, "get_level", "System.UInt32")),
                                       r.Value<std::uint32_t>(Call(r, item, "get_initLevel", "System.UInt32")));
            if (!rank) return std::string{};
            best = std::max(best, rank);
        }
        if (attributes.size() != 6) return std::string{};
        if (best >= static_cast<std::uint32_t>(rankFloor)) {
            if (rankFloor == static_cast<int>(kRankS)) return T("release.reason.rank", "S aptitude or better");
            return F("release.reason.rank_floor", "{0} aptitude or better", {rankFloor == 8 ? "SS" : "SSS"});
        }
        return std::nullopt;
    }
    void Settle(Runtime& r, std::int32_t code, Clock::time_point now, const Note& note, const Note& problem) {
        mute_until_ = now + kMuteAfter;
        if (code == 0) {
            std::string names;
            for (const auto guid : flight_) { if (!names.empty()) names += ", "; names += names_[guid]; names_.erase(guid); }
            // A successful reply can precede removal from the warehouse.
            kept_.insert(flight_.begin(), flight_.end());
            released_ += flight_.size();
            for (const auto guid : flight_) if (judged_.contains(guid)) { ++work_released_; Mark(guid, "released"); }
            note(F("release.done", "Released {0}: {1}", {std::to_string(flight_.size()), names}));
        } else if (code == 10557 && group_ > 1) {
            // The server takes fewer at a time; these tries do not count.
            group_ = std::max<std::size_t>(1, group_ / 2);
            for (const auto guid : flight_) --tries_[guid];
            note(F("release.smaller", "The server takes fewer kibo per request; now {0} per group", {std::to_string(group_)}));
        } else {
            problem(F("release.refused", "Release refused (code {0}); {1} kibo will be retried later",
                   {std::to_string(code), std::to_string(flight_.size())}));
        }
        inbox_.Reset(r);
        flight_.clear();
    }

    const cabbird::sdk::Localizer* text_{};
    cabbird::plugins::native::ReplyInbox inbox_;
    std::optional<std::set<std::uint64_t>> base_;
    std::map<std::uint64_t, int> confirmed_;
    std::set<std::uint64_t> unmatched_;
    std::map<std::uint64_t, Clock::time_point> seen_;
    std::map<std::uint64_t, int> tries_;
    std::map<std::uint64_t, std::string> names_;
    std::set<std::uint64_t> kept_;
    std::set<std::uint64_t> judged_;  // below the mark
    std::vector<Entry> entries_;
    std::uint64_t passed_{}, missed_{}, work_released_{};
    std::vector<std::uint64_t> flight_;
    std::vector<std::uint64_t> preview_;
    std::size_t group_{kGroup};
    std::uint64_t released_{};
    CraftTotals cards_;
    bool pending_{}, warned_{};
    Clock::time_point sent_{}, next_release_{}, mute_until_{}, next_craft_{}, caught_at_{};
    std::uint32_t product_card_{};
    std::optional<Product> product_;
};
}
