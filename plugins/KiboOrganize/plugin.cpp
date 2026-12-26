// Moves the kibo of the pet boxes around.
//
// The boxes are the game's own storage: every caught kibo sits in one, and the box UI shows them
// as a grid. This plugin reads that grid, lets the player filter and sort the kibo, shows the plan
// it would run, and then asks the game to move them one by one with a pause between moves so the
// server sees a human pace. Every read is local; the only calls that leave the process are the
// moves themselves, sent through PetManager.ReqSetPetBox exactly as the box UI does.
#include "cabbird/plugin_support/spatial.hpp"
#include "cabbird/plugin_support/native_runtime.hpp"
#include "cabbird/sdk/services/game_lifecycle.h"
#include "cabbird/sdk/localization.hpp"
#include "organize_access.hpp"
#include <algorithm>
#include <array>
#include <atomic>
#include <cmath>
#include <cstdint>
#include <memory>
#include <mutex>
#include <set>
#include <string>
#include <string_view>
#include <utility>
#include <vector>
#include <windows.h>

namespace {
namespace sdk = cabbird::sdk;
using namespace cabbird::plugins;
using cabbird::plugins::native::Object;
using kiboorganize::Position;
using kiboorganize::Slots;
using kiboorganize::Access;
using sdk::Ok;
using sdk::StringView;
using sdk::Succeeded;

constexpr std::string_view kId = "sixkn.kibo-organize";
constexpr std::string_view kSettingsId = "kibo-organize-settings";

struct Settings {
    std::vector<int> boxTos;     // one or more target homes, filled in turn
    // Empty means "any"; a set means "one of these".
    std::vector<int> srcBoxes, filterElements, filterPets, filterRanks, lvBands;
    std::vector<std::string> filterRaceKeys;   // the race list as "2+4"
    std::vector<int> filterLabors;   // labor ids the list must include
    std::vector<int> sortLabors;     // when set, the list sorts by the best grade among these
    int sortField{};     // 0 name, 1 element, 2 race, 3 lv, 4 rank, 5 box, 6 pet id
    int sortAsc{1};
    double moveDelay{3.0};   // seconds between two moves, so the server sees a human pace
    bool operator==(const Settings&) const = default;
};
NLOHMANN_DEFINE_TYPE_NON_INTRUSIVE_WITH_DEFAULT(Settings, boxTos,
    srcBoxes, filterElements, filterPets, filterRanks, lvBands, filterRaceKeys,
    filterLabors, sortLabors, sortField, sortAsc, moveDelay)
Json Schema() {
    return ObjectSchema({
        {"boxTos", Json{{"type", "array"}, {"items", Json{{"type", "integer"}}}} },
        {"srcBoxes", Json{{"type", "array"}, {"items", Json{{"type", "integer"}}}} },
        {"filterElements", Json{{"type", "array"}, {"items", Json{{"type", "integer"}}}} },
        {"filterPets", Json{{"type", "array"}, {"items", Json{{"type", "integer"}}}} },
        {"filterRaceKeys", Json{{"type", "array"}, {"items", Json{{"type", "string"}}}} },
        {"filterLabors", Json{{"type", "array"}, {"items", Json{{"type", "integer"}}}} },
        {"sortLabors", Json{{"type", "array"}, {"items", Json{{"type", "integer"}}}} },
        {"filterRanks", Json{{"type", "array"}, {"items", Json{{"type", "integer"}}}} },
        {"lvBands", Json{{"type", "array"}, {"items", Json{{"type", "integer"}}}} },
        {"sortField", Json{{"type", "integer"}, {"minimum", 0}, {"maximum", 6}}},
        {"sortAsc", Json{{"type", "integer"}, {"minimum", 0}, {"maximum", 1}}},
        {"moveDelay", NumberSchema(0.0, 10.0)},
    });
}
bool Valid(const Settings& s) {
    return (s.sortField >= 0 && s.sortField <= 6) && (s.sortAsc == 0 || s.sortAsc == 1) &&
        std::isfinite(s.moveDelay) && s.moveDelay >= 0.0 && s.moveDelay <= 10.0 &&
        std::all_of(s.lvBands.begin(), s.lvBands.end(), [](int b) { return b >= 0 && b <= 3; });
}
// The race list is stored joined with '+', and each part names a row of the race table.
inline std::vector<std::string> SplitRace(const std::string& text) {
    std::vector<std::string> out;
    std::size_t start{};
    while (start <= text.size()) {
        const auto cut = text.find('+', start);
        out.push_back(text.substr(start, cut == std::string::npos ? std::string::npos : cut - start));
        if (cut == std::string::npos) break;
        start = cut + 1;
    }
    return out;
}
// The talent table names the level as a plain number; the panel writes it as a Roman numeral.
inline const char* RomanLevel(int level) {
    switch (level) {
    case 1: return "I";
    case 2: return "II";
    case 3: return "III";
    case 4: return "IV";
    case 5: return "V";
    case 6: return "VI";
    default: return "";
    }
}
// Home labor ids as the instance reports them: the nine labors of the live build. Quarrying and
// harvesting existed in the beta only, so ids 8 and 10 stay unnamed on purpose.
inline std::string LaborName(const sdk::Localizer& text, int id) {
    switch (id) {
    case 1: return text.Text("labor.1", "Fire");
    case 2: return text.Text("labor.2", "Handicraft");
    case 3: return text.Text("labor.3", "Logging");
    case 4: return text.Text("labor.4", "Elemental");
    case 5: return text.Text("labor.5", "Farming");
    case 6: return text.Text("labor.6", "Watering");
    case 7: return text.Text("labor.7", "Mining");
    case 9: return text.Text("labor.9", "Caring");
    case 11: return text.Text("labor.11", "Forging");
    default: return text.Text("labor.other", "Labor");
    }
}
struct PetInfo {
    std::uint64_t guid{};
    int petId{}, box{}, slot{}, element{}, race{}, lv{}, rank{};
    std::vector<int> elements;
    std::string name, elementName, raceName, laborText, talentText;
    std::vector<int> laborIds;
    std::map<int, int> laborGrade;   // laborId -> grade, for the labor sort
};
struct BoxRow {
    int id{}, count{};
    std::string name;
};
// Filter totals and labels the panel needs, computed once per scan so the draw path does not
// walk the whole kibo list for every option on every frame.
struct Model {
    std::uint32_t owner{};
    std::vector<PetInfo> pets;
    std::vector<BoxRow> boxes;
    std::map<int, std::string> elementNames;
    std::map<int, std::string> raceNames;
    std::map<int, std::string> petNames;    // petId -> name
    std::map<int, int> elementCount, petCount, stageCount, laborCount;
    std::map<std::string, int> raceCount;
    std::array<int, 4> bandCount{};
    std::map<int, int> laborMax;    // laborId -> highest grade in the current list
};
// Template data by pet id. It never changes within a session, so the scan reads each
// template once instead of once per kibo per tick.
struct PetTemplate {
    std::string name, elementName, raceName;
    int element{}, race{}, rank{};
    std::vector<int> elements;
};
struct Move {
    std::uint64_t guid{};
    Position from, to;
    bool operator==(const Move&) const = default;
};
enum class Command { Preview, MoveSelected, Clear };
struct Request {
    Command command;
    std::uint32_t owner{};
    std::set<std::uint64_t> selected;
    Settings settings;
};
struct Context {
    const CabbirdCoreServiceV1* core{};
    const CabbirdWindowServiceV1* windows{};
    const CabbirdIl2CppServiceV2* il2cpp2{};
    const CabbirdGameLifecycleServiceV1* lifecycle{};
    cabbird::sdk::Localizer text;
    ConfigStore config;
    CabbirdGenerationHandleV1 window{}, cleanup{};
    std::mutex settingsMutex;
    Settings settings;
    std::atomic<std::shared_ptr<const Model>> model;
    ULONGLONG nextScan{}, nextPoll{};
    std::atomic<ULONGLONG> uiSeenAt{0};
    std::map<int, PetTemplate> petTemplates;
    std::map<int, std::string> elementNames;
    std::map<int, std::string> talentNames;
    std::map<int, std::string> raceNames;   // race id -> label, cached like the templates
    std::atomic<int> moveConfirmed{0};
    std::atomic<int> moveFailed{0};
    std::atomic<int> moveTotal{0};
    std::atomic<bool> moving{};
    std::atomic<std::shared_ptr<const Request>> request;
    // Game owns the queue and managed receipt. The UI only submits immutable requests.
    std::uint32_t owner{};
    std::vector<Move> moveQueue;
    std::size_t moveIndex{};
    ULONGLONG moveNext{}, receiptDeadline{};
    native::ReplyInbox reply;
    std::vector<Move> preview;
    std::mutex planLock;
    std::string planText;
    std::set<std::string> openSections;
    std::map<std::string, int> sectionPage;
    std::mutex selectedLock;
    std::set<std::uint64_t> selected;
    cabbird::plugins::native::Cache cache;
};
// Each filter lists only the values that still exist under the other filters. skip names the
// filter whose own selection is ignored while its options are collected.
bool PassesFilters(const PetInfo& pet, const Settings& settings, int skip) {
    const auto inSet = [](const std::vector<int>& set, int value) {
        return std::find(set.begin(), set.end(), value) != set.end();
    };
    if (skip != 0 && !settings.srcBoxes.empty() && !inSet(settings.srcBoxes, pet.box)) return false;
    if (skip != 1 && !settings.filterElements.empty() && !inSet(settings.filterElements, pet.element) &&
        std::none_of(pet.elements.begin(), pet.elements.end(),
                     [&](int element) { return inSet(settings.filterElements, element); })) return false;
    if (skip != 2 && !settings.filterPets.empty() && !inSet(settings.filterPets, pet.petId)) return false;
    if (skip != 3 && !settings.filterRaceKeys.empty() &&
        std::find(settings.filterRaceKeys.begin(), settings.filterRaceKeys.end(), pet.raceName) == settings.filterRaceKeys.end()) return false;
    if (skip != 4 && !settings.lvBands.empty()) {
        bool inside{};
        for (const int band : settings.lvBands) {
            const int low = 1 + band * 10, high = band >= 3 ? 9999 : low + 9;
            if (pet.lv >= low && pet.lv <= high) { inside = true; break; }
        }
        if (!inside) return false;
    }
    if (skip != 5 && !settings.filterRanks.empty() && !inSet(settings.filterRanks, pet.rank)) return false;
    if (skip != 6 && !settings.filterLabors.empty() &&
        std::none_of(pet.laborIds.begin(), pet.laborIds.end(),
                     [&](int labor) { return inSet(settings.filterLabors, labor); })) return false;
    return true;
}
// The sorted list the panel shows; the plan builder walks the same order so the preview matches
// the rows on screen.
std::vector<const PetInfo*> SortedPets(const Model& model, const Settings& settings) {
    std::vector<const PetInfo*> list;
    for (const auto& pet : model.pets) {
        if (!PassesFilters(pet, settings, -1)) continue;
        list.push_back(&pet);
    }
    std::sort(list.begin(), list.end(), [&](const PetInfo* l, const PetInfo* r) {
        int cmp{};
        // A labor sort, when any labor is picked, wins over the field sort: the
        // kibo with the best grade among the picked labors comes first.
        if (!settings.sortLabors.empty()) {
            const auto bestGrade = [&](const PetInfo* pet) {
                int best{};
                for (const int want : settings.sortLabors) {
                    const auto found = pet->laborGrade.find(want);
                    if (found != pet->laborGrade.end() && found->second > best) best = found->second;
                }
                return best;
            };
            const int lv = bestGrade(l), rv = bestGrade(r);
            if (lv != rv) return settings.sortAsc ? lv > rv : lv < rv;
            return l->guid < r->guid;
        }
        switch (settings.sortField) {
        case 1: cmp = l->element - r->element; break;
        case 2: cmp = l->race - r->race; break;
        case 3: cmp = l->lv - r->lv; break;
        case 4: cmp = l->rank - r->rank; break;
        case 5: cmp = l->box - r->box; break;
        case 6: cmp = (l->petId > r->petId) - (l->petId < r->petId); break;
        default: cmp = l->name.compare(r->name); break;
        }
        if (cmp == 0) return l->guid < r->guid;
        return settings.sortAsc ? cmp < 0 : cmp > 0;
    });
    return list;
}
PetTemplate ReadTemplate(Access& a, int id, Model& model) {
    PetTemplate result;
    auto* row = a.Table("TDPet", id);
    if (!row) return result;
    result.name = a.Name(row);
    result.elements = a.r.Ints(inventory::Call(a.r, row, "get_element", "System.Collections.Generic.List<System.Int32>"));
    if (!result.elements.empty()) result.element = result.elements.front();
    for (const auto element : result.elements) {
        if (element <= 0) continue;
        auto& label = model.elementNames[element];
        if (label.empty()) label = a.Name(a.Table("TDElementType", element));
        if (!result.elementName.empty()) result.elementName += "\xC2\xB7";
        result.elementName += label.empty() ? "#" + std::to_string(element) : label;
    }
    const auto races = a.r.Ints(inventory::Call(a.r, row, "get_race", "System.Collections.Generic.List<System.Int32>"));
    if (!races.empty()) result.race = races.front();
    for (const auto race : races) result.raceName += (result.raceName.empty() ? "" : "+") + std::to_string(race);
    result.rank = a.r.Value<int>(inventory::Call(a.r, row, "get_petStage", "System.Int32"));
    return result;
}

void ReadModel(Context& c, Access& a, Model& model) {
    auto& r = a.r;
    const auto names = inventory::ReadBoxNames(r, a.store);
    std::map<int, int> counts;
    for (const auto box : a.BoxNumbers()) counts.emplace(box, 0);
    for (const auto& [box, name] : names) counts.emplace(static_cast<int>(box), 0);
    model.owner = c.owner;
    model.elementNames = c.elementNames;
    for (auto* data : r.Items(a.pets)) {
        PetInfo info;
        info.guid = r.Read<std::uint64_t>(data, "guid", "System.UInt64");
        if (!info.guid) continue;
        const auto position = a.Location(data, info.guid);
        if (!position.Valid()) continue;
        info.box = position.box;
        info.slot = position.slot;
        info.petId = r.Read<int>(data, "configId", "System.Int32");
        info.lv = r.Read<int>(data, "lv", "System.Int32");
        const auto* laborType = "System.Collections.Generic.List<Protocal.Cs.laborInfo>";
        for (auto* item : r.Items(inventory::Call(r, data, "GetLaborInfoList", laborType))) {
            const int id = static_cast<int>(r.Value<std::uint32_t>(inventory::Call(r, item, "get_laborId", "System.UInt32")));
            const int grade = static_cast<int>(r.Value<std::uint32_t>(inventory::Call(r, item, "get_laborGrade", "System.UInt32")));
            if (id <= 0) continue;
            info.laborIds.push_back(id);
            info.laborGrade[id] = grade;
            if (!info.laborText.empty()) info.laborText += ' ';
            info.laborText += LaborName(c.text, id) + std::to_string(grade);
        }
        auto known = c.petTemplates.find(info.petId);
        if (known == c.petTemplates.end()) {
            auto fresh = ReadTemplate(a, info.petId, model);
            if (!fresh.name.empty()) known = c.petTemplates.emplace(info.petId, std::move(fresh)).first;
        }
        if (known != c.petTemplates.end()) {
            const auto& tpl = known->second;
            info.name = tpl.name;
            info.element = tpl.element;
            info.elements = tpl.elements;
            info.elementName = tpl.elementName;
            info.race = tpl.race;
            info.raceName = tpl.raceName;
            info.rank = tpl.rank;
        } else {
            info.name = "#" + std::to_string(info.petId);
        }
        for (auto* item : r.Items(r.Ref(data, "talentIds", "System.Collections.Generic.List<System.UInt32>"))) {
            const int tid = static_cast<int>(r.Value<std::uint32_t>(item));
            if (tid <= 0) continue;
            auto& name = c.talentNames[tid];
            if (name.empty()) {
                auto* row = a.Table("TDHomeTalent", tid);
                name = a.Name(row, "get_talentName");
                if (!name.empty()) {
                    const std::string roman = RomanLevel(r.Value<int>(inventory::Call(r, row, "get_talentLevel", "System.Int32")));
                    if (!roman.empty()) name += " \xC2\xB7 " + roman;
                }
            }
            if (!info.talentText.empty()) info.talentText += " \xC2\xB7 ";
            info.talentText += name.empty() ? "#" + std::to_string(tid) : name;
        }
        ++counts[info.box];
        for (const auto element : info.elements) ++model.elementCount[element];
        ++model.petCount[info.petId];
        ++model.stageCount[info.rank];
        ++model.raceCount[info.raceName];
        if (info.lv > 0) ++model.bandCount[static_cast<std::size_t>(std::min(3, (info.lv - 1) / 10))];
        model.petNames.emplace(info.petId, info.name);
        for (const auto& [id, grade] : info.laborGrade) {
            ++model.laborCount[id];
            model.laborMax[id] = std::max(model.laborMax[id], grade);
        }
        model.pets.push_back(std::move(info));
    }
    c.elementNames = model.elementNames;
    for (const auto& [id, count] : counts) {
        const auto it = names.find(static_cast<std::uint32_t>(id));
        model.boxes.push_back({id, count, it == names.end() || it->second.empty() ? "#" + std::to_string(id) : it->second});
    }
    for (const auto& [key, count] : model.raceCount) {
        if (key.empty()) continue;
        for (const auto& part : SplitRace(key)) {
            const int id = std::stoi(part);
            if (id <= 0 || model.raceNames.contains(id)) continue;
            auto& label = c.raceNames[id];
            if (label.empty()) label = a.Name(a.Table("TDPetRace", id), "get_raceType");
            if (!label.empty()) model.raceNames[id] = label;
        }
    }
}

void PlanText(Context& c, std::string text) {
    std::lock_guard lock(c.planLock);
    c.planText = std::move(text);
}

std::vector<Move> BuildPlan(Context& c, const Model& model, const Request& request,
                            std::map<int, Slots> occupied) {
    std::vector<Move> plan;
    std::string placed, stuck;
    int blocked{};
    const auto& targets = request.settings.boxTos;
    if (targets.empty()) {
        PlanText(c, c.text.Text("org.plan.choose", "Choose a target home"));
        return plan;
    }
    // Never allocate a slot that an owned pet still reports during a store update.
    for (const auto& pet : model.pets) {
        const auto home = occupied.find(pet.box);
        if (home == occupied.end()) continue;
        native::Require(Position{pet.box, pet.slot}.Valid() &&
                        home->second[pet.slot - 1] == pet.guid, "Kibo storage is changing");
    }
    for (const auto* pet : SortedPets(model, request.settings)) {
        if (!request.selected.contains(pet->guid)) continue;
        const int to = targets[plan.size() % targets.size()];
        if (pet->box == to) continue;
        const auto toText = std::to_string(to);
        auto& slots = occupied.at(to);
        const auto free = std::find(slots.begin(), slots.end(), 0);
        if (!blocked && free != slots.end()) {
            const int slot = static_cast<int>(std::distance(slots.begin(), free)) + 1;
            *free = pet->guid;
            plan.push_back({pet->guid, {pet->box, pet->slot}, {to, slot}});
            const auto slotText = std::to_string(slot);
            const std::string_view args[]{pet->name, toText, slotText};
            placed += c.text.Format("org.plan.placed", "{0} -> Home {1} / Slot {2}", args) + "\n";
        } else {
            // Full means stay put, never spill the remainder into another home.
            ++blocked;
            const std::string_view args[]{pet->name, toText};
            stuck += c.text.Format("org.plan.full", "{0} -> Home {1} is full, no slot (stays put)", args) + "\n";
        }
    }
    if (blocked) {
        const auto count = std::to_string(blocked);
        const std::string_view args[]{count};
        placed = c.text.Format("org.plan.blocked", "Not enough room in the target homes: {0} kibo have no slot and will stay put", args)
                 + "\n" + placed + stuck;
    }
    PlanText(c, placed.empty() ? c.text.Text("org.plan.empty", "No kibo to move") : std::move(placed));
    return plan;
}

void ResetQueue(Context& c) {
    c.moveQueue.clear();
    c.moveIndex = 0;
    c.moveNext = c.receiptDeadline = 0;
    c.moving.store(false);
}

void ClearPlan(Context& c, native::Runtime& r) {
    c.reply.Reset(r);
    ResetQueue(c);
    c.preview.clear();
    PlanText(c, {});
    c.moveConfirmed.store(0);
    c.moveFailed.store(0);
    c.moveTotal.store(0);
}

void ChangeOwner(Context& c, native::Runtime& r, std::uint32_t owner) {
    ClearPlan(c, r);
    c.owner = owner;
    c.model.store(nullptr);
    std::lock_guard lock(c.selectedLock);
    c.selected.clear();
}

void PrepareMoves(Context& c, const Request& request, std::vector<Move> plan) {
    if (request.command == Command::Preview) {
        c.preview = std::move(plan);
        return;
    }
    if (!c.preview.empty() && c.preview != plan) {
        c.preview.clear();
        PlanText(c, c.text.Text("org.changed", "The plan changed. Preview again before moving."));
        return;
    }
    c.preview.clear();
    c.moveTotal.store(static_cast<int>(plan.size()));
    c.moveConfirmed.store(0);
    c.moveFailed.store(0);
    if (plan.empty()) return;
    c.moveQueue = std::move(plan);
    c.moving.store(true);
    std::lock_guard lock(c.selectedLock);
    for (const auto& move : c.moveQueue) c.selected.erase(move.guid);
}

enum class TransferState { Ready, Waiting, Confirmed, Changed, Rejected, TimedOut };

TransferState InspectMove(const Move& move, Position location, std::uint64_t source, std::uint64_t target,
                      bool sent, std::optional<int> code, bool expired) {
    if (code && *code != 0) return TransferState::Rejected;
    if (target && target != move.guid) return TransferState::Changed;
    if (!sent)
        return location == move.from && source == move.guid && target == 0 ? TransferState::Ready : TransferState::Changed;
    if (code && location == move.to && source != move.guid && target == move.guid) return TransferState::Confirmed;
    return expired ? TransferState::TimedOut : TransferState::Waiting;
}

void AdvanceQueue(Context& c, Access& a, ULONGLONG now) {
    if (!c.moving.load()) return;
    const bool sent = c.reply.Active();
    if (!sent && now < c.moveNext) return;
    const auto& move = c.moveQueue.at(c.moveIndex);
    const auto receipt = c.reply.Poll(a.r);
    const auto source = a.ReadSlot(move.from);
    const auto target = a.ReadSlot(move.to);
    const auto state = InspectMove(move, a.Location(move.guid), source, target, sent,
                                   receipt ? std::optional<int>{receipt->code} : std::nullopt,
                                   now >= c.receiptDeadline);
    if (state == TransferState::Waiting) return;
    if (state == TransferState::Ready) {
        // Clear or a new command can arrive during the storage scan.
        if (c.request.load()) return;
        double delay{};
        { std::lock_guard lock(c.settingsMutex); delay = c.settings.moveDelay; }
        a.Send(move.guid, move.to, c.reply);
        c.receiptDeadline = now + 12000;
        c.moveNext = now + static_cast<ULONGLONG>(std::clamp(delay, 0.0, 10.0) * 1000);
        return;
    }
    if (state == TransferState::Rejected) throw std::runtime_error("ReqSetPetBox rejected: " + std::to_string(receipt->code));
    native::Require(state != TransferState::Changed, "Kibo source or target slot changed");
    native::Require(state != TransferState::TimedOut, "Kibo move confirmation timed out");
    c.reply.Reset(a.r);
    c.moveConfirmed.fetch_add(1);
    if (++c.moveIndex == c.moveQueue.size()) ResetQueue(c);
}

CabbirdStatusV1 CABBIRD_CALL Tick(void* raw, const CabbirdIl2CppApiV2* api) noexcept {
    auto& c = *static_cast<Context*>(raw);
    if (!api || api->api_version != 2 || api->struct_size < sizeof(*api))
        return Status(CABBIRD_STATUS_V1_UNAVAILABLE);
    try {
        native::Runtime runtime(*api, &c.cache);
        Access a(runtime);
        const auto request = c.request.exchange(nullptr);
        if (request && request->command == Command::Clear) {
            ClearPlan(c, runtime);
            return Ok();
        }
        try {
            if (a.Scene() <= 0) return Ok();
            const auto owner = inventory::Owner(runtime);
            if (!owner) return Ok();
            if (owner != c.owner) ChangeOwner(c, runtime, owner);
            a.Open();
            const auto now = GetTickCount64();
            if (c.moving.load()) AdvanceQueue(c, a, now);
            const bool build = request && request->owner == owner && !c.moving.load();
            const auto seen = c.uiSeenAt.load();
            if (!build && (now < c.nextScan || !seen || now - seen > 1500)) return Ok();
            c.nextScan = now + 1500;
            auto model = std::make_shared<Model>();
            ReadModel(c, a, *model);
            c.model.store(model);
            if (build) {
                std::map<int, Slots> occupied;
                for (const auto box : request->settings.boxTos)
                    if (!occupied.contains(box)) occupied.emplace(box, a.ReadBox(box));
                PrepareMoves(c, *request, BuildPlan(c, *model, *request, std::move(occupied)));
                AdvanceQueue(c, a, now);
            }
            return Ok();
        } catch (const std::exception& error) {
            if (c.moving.load() || request) {
                if (c.moving.load()) c.moveFailed.fetch_add(1);
                c.reply.Reset(runtime);
                ResetQueue(c);
                c.preview.clear();
                PlanText(c, c.text.Text("org.stopped", "Storage or move confirmation unavailable. Check the homes and preview again."));
                c.core->log(c.core->user, CABBIRD_CORE_LOG_LEVEL_V1_WARNING, StringView(error.what()));
            }
            return Status(CABBIRD_STATUS_V1_UNAVAILABLE);
        }
    } catch (...) {
        return Status(CABBIRD_STATUS_V1_FAILED);
    }
}

void DrawBoxPage(Context& c, const CabbirdUiServiceV1* ui, const Model* model) {
    if (ui->text) {
        const int boxes = model ? static_cast<int>(model->boxes.size()) : 0;
        int total{};
        if (model) for (const auto& row : model->boxes) total += row.count;
        const std::string boxesText = std::to_string(boxes), totalKiboText = std::to_string(total);
        const std::string_view args[]{boxesText, totalKiboText};
        ui->text(ui->user, StringView(c.text.Format("box.summary", "{0} homes hold {1} kibo", args)));
    }
    if (!model || !ui->begin_table || !ui->table_next_row || !ui->table_next_column || !ui->end_table) return;
    if (!ui->begin_table(ui->user, StringView("kibo-organize-boxes"), 2, 0, 0, 0)) return;
    struct EndTable final { const CabbirdUiServiceV1* ui; ~EndTable() { static_cast<void>(ui->end_table(ui->user)); } } table{ui};
    ui->table_next_row(ui->user);
    for (const auto& label : {c.text.Text("table.box", "Home"), c.text.Text("table.count", "Kibo")}) {
        ui->table_next_column(ui->user); ui->text(ui->user, StringView(label));
    }
    const auto limit = model->boxes.size();
    for (std::size_t index{}; index < limit; ++index) {
        const auto& row = model->boxes[index];
        ui->table_next_row(ui->user);
        ui->table_next_column(ui->user); ui->text(ui->user, StringView(row.name));
        ui->table_next_column(ui->user); ui->text(ui->user, StringView(std::to_string(row.count)));
    }
}
// One filter dropdown: a button that unfolds a paged list of switches, with its own select-all
// and deselect buttons. Values and labels are parallel arrays; T is int or string.
template <typename T>
void DrawSection(Context& c, const CabbirdUiServiceV1* ui, const char* id, const std::string& title,
    const std::vector<T>& values, const std::vector<std::string>& labels, std::vector<T>& chosen) {
    const bool expanded = c.openSections.count(id) > 0;
    if (ui->button) {
        const std::string label = title + (expanded ? "  [-]" : "  [+]") + "###sec-" + id;
        if (ui->button(ui->user, StringView(label), 0, 0)) {
            if (expanded) c.openSections.erase(id);
            else { c.openSections.clear(); c.openSections.insert(id); }
        }
    }
    if (!expanded) return;
    constexpr int kPageSize = 8;
    const std::string base = std::string("###") + id;
    // Both picks are plain buttons: the checkbox control is a self-drawn switch that owns the
    // whole row, so a button placed after it never got laid out where it could be seen.
    if (ui->button) {
        const std::string allLabel = c.text.Text("org.all", "Select all") + base + "-all";
        const std::string noneLabel = c.text.Text("org.select-none", "Deselect") + base + "-none";
        if (ui->button(ui->user, StringView(allLabel), 0, 0)) chosen = values;
        if (ui->same_line) ui->same_line(ui->user, 0, 8);
        if (ui->button(ui->user, StringView(noneLabel), 0, 0)) chosen.clear();
    }
    const int pages = std::max(1, static_cast<int>((values.size() + kPageSize - 1) / kPageSize));
    int& page = c.sectionPage[id];
    if (page >= pages) page = pages - 1;
    const int first = page * kPageSize;
    for (int index = first; index < first + kPageSize && index < static_cast<int>(values.size()) && index < static_cast<int>(labels.size()); ++index) {
        const auto position = static_cast<std::size_t>(index);
        int checked = std::find(chosen.begin(), chosen.end(), values[position]) != chosen.end() ? 1 : 0;
        if (ui->checkbox && ui->checkbox(ui->user, StringView(labels[position] + base + "-" + std::to_string(index)), &checked)) {
            if (checked) chosen.push_back(values[position]);
            else chosen.erase(std::remove(chosen.begin(), chosen.end(), values[position]), chosen.end());
        }
    }
    if (pages > 1 && ui->button) {
        if (ui->button(ui->user, StringView(std::string("<##pg-") + id), 0, 0) && page > 0) --page;
        if (ui->same_line) ui->same_line(ui->user, 0, 8);
        if (ui->button(ui->user, StringView(std::string(">##pg-") + id), 0, 0) && page < pages - 1) ++page;
        if (ui->text) ui->text(ui->user, StringView(std::to_string(page + 1) + "/" + std::to_string(pages)));
    }
}
// The plan list is multi-line text; the UI text call renders one line at a time.

void DrawPlanLines(Context& c, const CabbirdUiServiceV1* ui) {
    if (!ui->text) return;
    std::lock_guard pl(c.planLock);
    if (c.planText.empty()) return;
    std::size_t start{};
    int lines{};
    while (start <= c.planText.size() && lines < 30) {
        const auto cut = c.planText.find('\n', start);
        const auto line = c.planText.substr(start, cut == std::string::npos ? std::string::npos : cut - start);
        if (!line.empty()) { ui->text(ui->user, StringView(line)); ++lines; }
        if (cut == std::string::npos) break;
        start = cut + 1;
    }
    if (lines >= 30) ui->text(ui->user, StringView("..."));
}

void DrawOrganizePage(Context& c, const CabbirdUiServiceV1* ui, const Model* model, Settings& settings) {
    if (!model || model->pets.empty()) {
        if (ui->text) ui->text(ui->user, StringView(c.text.Text("org.no-pets", "The kibo cannot be read yet")));
        return;
    }
    const auto inSet = [](const std::vector<int>& set, int value) {
        return std::find(set.begin(), set.end(), value) != set.end();
    };
    const auto boxName = [&](int id) -> std::string {
        for (const auto& box : model->boxes) if (box.id == id) return box.name;
        return c.text.Text("box.fallback", "Home") + std::to_string(id);
    };
    const auto boxCount = [&](int id) -> int {
        for (const auto& box : model->boxes) if (box.id == id) return box.count;
        return 0;
    };
    const std::string bands[]{"1-10", "11-20", "21-30", "31+"};
    const auto elemName = [&](int id) -> std::string {
        const auto found = model->elementNames.find(id);
        return found == model->elementNames.end() ? "#" + std::to_string(id) : found->second;
    };
    // A race key is the raw list joined with '+', and each part names a row of the race table.
    const auto raceText = [&](const std::string& key) -> std::string {
        if (key.empty()) return {};
        std::string shown;
        for (const auto& piece : SplitRace(key)) {
            int id{};
            try { id = std::stoi(piece); } catch (...) { id = 0; }
            const auto found = model->raceNames.find(id);
            if (!shown.empty()) shown += "\xC2\xB7";
            shown += found == model->raceNames.end() ? "#" + piece : found->second;
        }
        return shown;
    };
    const auto stageName = [&](int id) -> std::string {
        switch (id) {
        case 1: return c.text.Text("stage.baby", "Baby");
        case 2: return c.text.Text("stage.growing", "Growing");
        case 3: return c.text.Text("stage.mature", "Mature");
        case 4: return c.text.Text("stage.perfect", "Perfect");
        default: return "#" + std::to_string(id);
        }
    };
    const auto petName = [&](int id) -> std::string {
        const auto found = model->petNames.find(id);
        return found == model->petNames.end() ? "#" + std::to_string(id) : found->second;
    };
    // A filter is a button that unfolds a child area holding one checkbox per value, because
    // this UI has no combo control. Several values can be ticked at once.
    const auto toggleInt = [&](std::vector<int>& chosen, int value) {
        if (inSet(chosen, value)) chosen.erase(std::remove(chosen.begin(), chosen.end(), value), chosen.end());
        else chosen.push_back(value);
    };
  std::vector<int> boxIds;
    for (const auto& box : model->boxes) boxIds.push_back(box.id);
    std::vector<int> elementIds, petOptions, stageOptions;
    std::vector<std::string> raceOptions;
    {
        std::set<int> elements, pets, stages;
        std::set<std::string> races;
        for (const auto& pet : model->pets) {
            if (PassesFilters(pet, settings, 1)) {
                for (const int element : pet.elements) if (element > 0) elements.insert(element);
            }
            if (PassesFilters(pet, settings, 2) && pet.petId > 0) pets.insert(pet.petId);
            if (PassesFilters(pet, settings, 3) && !pet.raceName.empty()) races.insert(pet.raceName);
            if (PassesFilters(pet, settings, 5) && pet.rank > 0) stages.insert(pet.rank);
        }
        elementIds.assign(elements.begin(), elements.end());
        petOptions.assign(pets.begin(), pets.end());
        raceOptions.assign(races.begin(), races.end());
        stageOptions.assign(stages.begin(), stages.end());
    }
    const auto tag = [](const std::string& label, int n) { return label + " (" + std::to_string(n) + ")"; };
    const auto lookup = [](const auto& counts, const auto& key) {
        const auto found = counts.find(key);
        return found == counts.end() ? 0 : found->second;
    };
    const auto countBand = [&](int band) { return model->bandCount[static_cast<std::size_t>(band)]; };
    const auto countBox = [&](int id) { return boxCount(id); };
    const auto countElement = [&](int id) { return lookup(model->elementCount, id); };
    const auto countPet = [&](int id) { return lookup(model->petCount, id); };
    const auto countStage = [&](int id) { return lookup(model->stageCount, id); };
    const auto countRace = [&](const std::string& key) { return lookup(model->raceCount, key); };
    std::vector<std::string> boxLabels;
    for (const int id : boxIds) boxLabels.push_back(tag(boxName(id), countBox(id)));
    DrawSection(c, ui, "src", c.text.Text("org.srcbox", "Source home") + (settings.srcBoxes.empty() ? "" : " (" + std::to_string(settings.srcBoxes.size()) + ")"),
        boxIds, boxLabels, settings.srcBoxes);
    if (ui->same_line) ui->same_line(ui->user, 0, 8);
    std::vector<std::string> elementLabels;
    for (const int id : elementIds) elementLabels.push_back(tag(elemName(id), countElement(id)));
    DrawSection(c, ui, "el", c.text.Text("table.element", "Element") + (settings.filterElements.empty() ? "" : " (" + std::to_string(settings.filterElements.size()) + ")"),
        elementIds, elementLabels, settings.filterElements);
    if (ui->same_line) ui->same_line(ui->user, 0, 8);
    std::vector<std::string> petLabels;
    for (const int id : petOptions) petLabels.push_back(tag(petName(id), countPet(id)));
    DrawSection(c, ui, "pet", c.text.Text("table.species", "Species") + (settings.filterPets.empty() ? "" : " (" + std::to_string(settings.filterPets.size()) + ")"),
        petOptions, petLabels, settings.filterPets);
    if (ui->same_line) ui->same_line(ui->user, 0, 8);
    std::vector<std::string> raceLabels;
    for (const auto& key : raceOptions) {
        std::string shown;
        for (const auto& piece : SplitRace(key)) {
            int id{};
            try { id = std::stoi(piece); } catch (...) { id = 0; }
            const auto found = model->raceNames.find(id);
            if (!shown.empty()) shown += "\xC2\xB7";
            shown += found == model->raceNames.end() ? "#" + piece : found->second;
        }
        raceLabels.push_back(tag(shown, countRace(key)));
    }
    DrawSection(c, ui, "race", c.text.Text("table.race", "Race") + (settings.filterRaceKeys.empty() ? "" : " (" + std::to_string(settings.filterRaceKeys.size()) + ")"),
        raceOptions, raceLabels, settings.filterRaceKeys);
    if (ui->same_line) ui->same_line(ui->user, 0, 8);
    std::vector<std::string> stageLabels;
    for (const int id : stageOptions) stageLabels.push_back(tag(stageName(id), countStage(id)));
    DrawSection(c, ui, "stage", c.text.Text("table.stage", "Stage") + (settings.filterRanks.empty() ? "" : " (" + std::to_string(settings.filterRanks.size()) + ")"),
        stageOptions, stageLabels, settings.filterRanks);
    if (ui->same_line) ui->same_line(ui->user, 0, 8);
    const std::vector<int> laborValues{1, 2, 3, 4, 5, 6, 7, 9, 11};
    std::vector<int> laborOptions;
    std::vector<std::string> laborLabels;
    for (const int id : laborValues) {
        laborOptions.push_back(id);
        laborLabels.push_back(tag(LaborName(c.text, id), lookup(model->laborCount, id)));
    }
    DrawSection(c, ui, "labor", c.text.Text("table.labor", "Labor") + (settings.filterLabors.empty() ? "" : " (" + std::to_string(settings.filterLabors.size()) + ")"),
        laborOptions, laborLabels, settings.filterLabors);
    if (ui->same_line) ui->same_line(ui->user, 0, 8);
    const std::vector<int> lvValues{0, 1, 2, 3};
    const std::vector<std::string> lvLabels{tag(bands[0], countBand(0)), tag(bands[1], countBand(1)), tag(bands[2], countBand(2)), tag(bands[3], countBand(3))};
    DrawSection(c, ui, "lv", c.text.Text("sort.lv", "Level") + (settings.lvBands.empty() ? "" : " (" + std::to_string(settings.lvBands.size()) + ")"),
        lvValues, lvLabels, settings.lvBands);    if (ui->same_line) ui->same_line(ui->user, 0, 16);
    const std::string fields[]{c.text.Text("sort.name", "Name"), c.text.Text("table.element", "Element"),
        c.text.Text("table.race", "Race"), c.text.Text("sort.lv", "Level"), c.text.Text("table.stage", "Stage"),
        c.text.Text("table.box", "Home"), c.text.Text("table.id", "No.")};
    // The saved setting may be older than this list; clamp before indexing it.
    if (settings.sortField < 0 || settings.sortField >= static_cast<int>(std::size(fields))) settings.sortField = 0;
    if (ui->button) {
        const std::string fieldLabel = c.text.Text("sort.by", "Sort") + ": " + fields[settings.sortField] + "##org-sort";
        if (ui->button(ui->user, StringView(fieldLabel), 0, 0)) settings.sortField = (settings.sortField + 1) % 7;
        if (ui->same_line) ui->same_line(ui->user, 0, 6);
        const std::string dirLabel = (settings.sortAsc ? c.text.Text("sort.asc", "Ascending") : c.text.Text("sort.desc", "Descending")) + "##org-dir";
        if (ui->button(ui->user, StringView(dirLabel), 0, 0)) settings.sortAsc = settings.sortAsc ? 0 : 1;
    if (ui->same_line) ui->same_line(ui->user, 0, 8);
    {
        std::vector<std::string> sortLaborLabels;
        for (const int id : laborValues) {
            const auto found = model->laborMax.find(id);
            sortLaborLabels.push_back(tag(LaborName(c.text, id), found == model->laborMax.end() ? 0 : found->second));
        }
        DrawSection(c, ui, "sortlabor", c.text.Text("sort.labor", "Labor sort") + (settings.sortLabors.empty() ? "" : " (" + std::to_string(settings.sortLabors.size()) + ")"),
            laborValues, sortLaborLabels, settings.sortLabors);
    }
    }
    const auto list = SortedPets(*model, settings);
    if (ui->text) {
        const std::string hitCount = std::to_string(list.size());
        const std::string_view args[]{hitCount};
        ui->text(ui->user, StringView(c.text.Format("org.hit", "{0} matched", args)));
    }
    if (ui->button) {
        if (ui->button(ui->user, StringView(c.text.Text("org.select-all", "Select all") + "##org-all"), 0, 0)) {
            std::lock_guard lock(c.selectedLock);
            c.selected.clear();
            for (const auto* pet : list) c.selected.insert(pet->guid);
        }
        if (ui->same_line) ui->same_line(ui->user, 0, 8);
        if (ui->button(ui->user, StringView(c.text.Text("org.select-none", "Deselect") + "##org-none"), 0, 0)) {
            std::lock_guard lock(c.selectedLock);
            c.selected.clear();
        }
    }

    // The list can hold hundreds of rows and seven columns; a fixed-height child gives it its
    // own vertical scrollbar, and stretch-prop shares the width between the columns.
    if (ui->begin_child && ui->end_child) {
        // BeginChild must be paired with EndChild even when it returns 0 (clipped): the call
        // still pushes a window on the UI stack. Pairing it inside the condition was what left
        // the stack unbalanced (the "unbalanced UI stack: local.kibo-organize" errors).
        static_cast<void>(ui->begin_child(ui->user, StringView("filter-scroll"), 0, 0, 0));
        struct EndScroll final { const CabbirdUiServiceV1* ui; ~EndScroll() { static_cast<void>(ui->end_child(ui->user)); } } scroll{ui};
    if (ui->begin_table && ui->table_next_row && ui->table_next_column && ui->end_table &&
        ui->begin_table(ui->user, StringView("kibo-organize-filter"), 10, 2u, 0, 0)) {
        struct EndTable final { const CabbirdUiServiceV1* ui; ~EndTable() { static_cast<void>(ui->end_table(ui->user)); } } table{ui};
        ui->table_next_row(ui->user);
        for (const auto& label : {std::string{}, c.text.Text("table.id", "No."), c.text.Text("table.name", "Name"),
                 c.text.Text("table.element", "Element"), c.text.Text("table.race", "Race"), c.text.Text("sort.lv", "Level"),
                 c.text.Text("table.stage", "Stage"), c.text.Text("table.labor", "Labor"), c.text.Text("table.talent", "Talent"), c.text.Text("table.box", "Home")}) {
            ui->table_next_column(ui->user); ui->text(ui->user, StringView(label));
        }
        const auto limit = list.size();
        for (std::size_t index{}; index < limit; ++index) {
            const auto* pet = list[index];
            ui->table_next_row(ui->user);
            ui->table_next_column(ui->user);
            if (ui->checkbox_square || ui->checkbox) {
                bool chosen{};
                { std::lock_guard lock(c.selectedLock); chosen = c.selected.count(pet->guid) > 0; }
                int checked = chosen ? 1 : 0;
                const std::string id = "##sel" + std::to_string(pet->guid);
                const auto checkbox = ui->checkbox_square ? ui->checkbox_square : ui->checkbox;
                if (checkbox(ui->user, StringView(id), &checked)) {
                    std::lock_guard lock(c.selectedLock);
                    if (checked) c.selected.insert(pet->guid); else c.selected.erase(pet->guid);
                }
            }
            ui->table_next_column(ui->user); ui->text(ui->user, StringView(std::to_string(pet->petId)));
            ui->table_next_column(ui->user); ui->text(ui->user, StringView(pet->name));
            ui->table_next_column(ui->user); ui->text(ui->user, StringView(pet->elementName));
            {
                ui->table_next_column(ui->user); ui->text(ui->user, StringView(raceText(pet->raceName)));
            }
            ui->table_next_column(ui->user); ui->text(ui->user, StringView(std::to_string(pet->lv)));
            {
                ui->table_next_column(ui->user); ui->text(ui->user, StringView(stageName(pet->rank)));
                ui->table_next_column(ui->user); ui->text(ui->user, StringView(pet->laborText.empty() ? std::string("-") : pet->laborText));
                ui->table_next_column(ui->user); ui->text(ui->user, StringView(pet->talentText.empty() ? std::string("-") : pet->talentText));
            }
            ui->table_next_column(ui->user); ui->text(ui->user, StringView(boxName(pet->box)));
        }
    }
    }
    if (ui->button && ui->text) {
        std::vector<int> filterBoxIds;
        std::vector<std::string> filterBoxLabels;
        for (const auto& box : model->boxes) { filterBoxIds.push_back(box.id); filterBoxLabels.push_back(tag(box.name, countBox(box.id))); }
        DrawSection(c, ui, "fmoveto", c.text.Text("org.to", "Target home") + (settings.boxTos.empty() ? "" : " (" + std::to_string(settings.boxTos.size()) + ")"),
            filterBoxIds, filterBoxLabels, settings.boxTos);
        if (ui->same_line) ui->same_line(ui->user, 0, 12);
        int selectedCount{};
        { std::lock_guard lock(c.selectedLock); selectedCount = static_cast<int>(c.selected.size()); }
        const std::string selectedText = std::to_string(selectedCount);
        const std::string_view args[]{selectedText};
        ui->text(ui->user, StringView(c.text.Format("org.selected", "{0} selected", args)));
        { float delayValue = static_cast<float>(settings.moveDelay);
          if (ui->slider_float && ui->slider_float(ui->user, StringView(c.text.Text("org.delay", "Delay between moves (s)")), &delayValue, 0.f, 10.f)) settings.moveDelay = delayValue; }
        const auto submit = [&](Command command) {
            auto request = std::make_shared<Request>();
            request->command = command;
            request->owner = model->owner;
            if (command != Command::Clear) {
                if (c.moving.load() || c.request.load()) return;
                request->settings = settings;
                std::lock_guard lock(c.selectedLock);
                request->selected = c.selected;
            }
            c.request.store(std::move(request));
        };
        if (ui->button(ui->user, StringView(c.text.Text("org.preview", "Preview plan") + "##org-prev-sel"), 0, 0) && selectedCount > 0)
            submit(Command::Preview);
        if (ui->same_line) ui->same_line(ui->user, 0, 8);
        if (ui->button(ui->user, StringView(c.text.Text("org.move-selected", "Move selected") + "##org-move-sel"), 0, 0) && selectedCount > 0)
            submit(Command::MoveSelected);
        if (ui->same_line) ui->same_line(ui->user, 0, 8);
        if (ui->button(ui->user, StringView(c.text.Text("org.clear", "Clear plan") + "##org-clear-f"), 0, 0))
            submit(Command::Clear);
        const int total = c.moveTotal.load(), confirmed = c.moveConfirmed.load(), failed = c.moveFailed.load();
        if (total > 0) {
            const std::string confirmedText = std::to_string(confirmed), totalText = std::to_string(total), failedText = std::to_string(failed);
            const std::string_view progress[]{confirmedText, totalText, failedText};
            ui->text(ui->user, StringView(c.text.Format("org.progress", "confirmed {0}/{1}, failed {2}", progress)));
        }
        DrawPlanLines(c, ui);
    }
}

void DrawPanel(Context& c, const CabbirdUiServiceV1* ui, const Model* model, Settings& settings) {
    const auto before = settings;
    if (ui->begin_tab_bar && ui->end_tab_bar && ui->begin_tab_item && ui->end_tab_item &&
        ui->begin_tab_bar(ui->user, StringView("kibo-organize.tabs"), 0)) {
        struct EndBar final { const CabbirdUiServiceV1* ui; ~EndBar() { static_cast<void>(ui->end_tab_bar(ui->user)); } } bar{ui};
        const auto tab = [&](std::string label, const char* id, auto&& draw) {
            label += "###" + std::string(id);
            if (ui->begin_tab_item(ui->user, StringView(label), nullptr, 0, 1)) {
                struct EndItem final { const CabbirdUiServiceV1* ui; ~EndItem() { static_cast<void>(ui->end_tab_item(ui->user)); } } item{ui};
                draw();
            }
        };
        tab(c.text.Text("tab.organize", "Organize"), "kibo-organize.org", [&] { DrawOrganizePage(c, ui, model, settings); });
        tab(c.text.Text("tab.box", "Homes"), "kibo-organize.box", [&] { DrawBoxPage(c, ui, model); });
    }
    if (before != settings) {
        { std::lock_guard lock(c.settingsMutex); c.settings = settings; }
        c.config.Queue(Json(settings));
    }
}
CabbirdStatusV1 CABBIRD_CALL Cleanup(void* raw) noexcept {
    auto& c = *static_cast<Context*>(raw);
    return c.reply.Release(c.il2cpp2) ? Ok() : Status(CABBIRD_STATUS_V1_FAILED);
}
CabbirdStatusV1 CABBIRD_CALL Load(const CabbirdHostApiV1* host, void** output) noexcept {
    if (!host || !output) return Status(CABBIRD_STATUS_V1_INVALID_ARGUMENT);
    *output = nullptr;
    try {
        auto c = std::make_unique<Context>();
        c->text = cabbird::sdk::Localizer(host);
        c->core = Query<CabbirdCoreServiceV1>(host, CABBIRD_CORE_SERVICE_V1_ID);
        const auto* ui = Query<CabbirdUiServiceV1>(host, CABBIRD_UI_SERVICE_V1_ID);
        c->windows = Query<CabbirdWindowServiceV1>(host, CABBIRD_WINDOW_SERVICE_V1_ID);
        const auto extended = sdk::Host(host).Query<CabbirdIl2CppServiceV2>(CABBIRD_IL2CPP_SERVICE_V2_ID, 2);
        c->il2cpp2 = extended && extended->struct_size >= sizeof(*extended.get()) ? extended.get() : nullptr;
        c->lifecycle = Query<CabbirdGameLifecycleServiceV1>(host, CABBIRD_GAME_LIFECYCLE_SERVICE_V1_ID);
        if (!c->core || c->core->struct_size < sizeof(*c->core) || !c->core->log ||
            !ui || ui->struct_size < sizeof(*ui) || !ui->checkbox || !ui->slider_float ||
            !c->windows || c->windows->struct_size < sizeof(*c->windows) || !c->windows->register_window ||
            !c->windows->release_window || !c->windows->begin || !c->windows->end ||
            !c->il2cpp2 || !c->il2cpp2->with_runtime_v2 ||
            !c->lifecycle || c->lifecycle->struct_size < sizeof(*c->lifecycle) ||
            !c->lifecycle->register_stop_cleanup || !c->lifecycle->unregister_stop_cleanup)
            return Status(CABBIRD_STATUS_V1_UNAVAILABLE);
        const auto status = c->config.Bind(host, kSettingsId, Schema());
        if (!Succeeded(status)) return status;
        if (const auto saved = c->config.Read()) {
            bool restored{};
            try {
                const auto settings = saved->get<Settings>();
                if (Valid(settings)) { c->settings = settings; restored = true; }
            } catch (...) {}
            if (!restored) c->core->log(c->core->user, CABBIRD_CORE_LOG_LEVEL_V1_WARNING,
                StringView(c->text.Text("log.settings", "Kibo Organize: saved settings are invalid; defaults retained.")));
        }
        const auto cleanup = c->lifecycle->register_stop_cleanup(c->lifecycle->user, Cleanup, c.get(), &c->cleanup);
        if (!Succeeded(cleanup)) return cleanup;
        *output = c.release();
        return Ok();
    } catch (...) { return Status(CABBIRD_STATUS_V1_FAILED); }
}
CabbirdStatusV1 CABBIRD_CALL Start(void* raw) noexcept {
    auto& c = *static_cast<Context*>(raw);
    try {
        CabbirdWindowSpecV1 spec{sizeof(spec)};
        spec.id = StringView("kibo-organize-main");
        const auto title = c.text.Text("window.title", "Kibo Organize");
        spec.title = StringView(title);
        spec.initial_width = 1360; spec.initial_height = 660;
        spec.minimum_width = 820; spec.minimum_height = 360; spec.default_open = 1;
        const auto status = c.windows->register_window(c.windows->user, &spec, &c.window);
        if (!Succeeded(status)) return status;
        c.nextScan = 0;
        return Ok();
    } catch (...) { return Status(CABBIRD_STATUS_V1_FAILED); }
}
CabbirdStatusV1 CABBIRD_CALL Stop(void* raw, std::uint32_t) noexcept {
    auto& c = *static_cast<Context*>(raw);
    try {
        if (c.cleanup.id) {
            const auto status = c.lifecycle->unregister_stop_cleanup(c.lifecycle->user, c.cleanup);
            if (!Succeeded(status) && status.code != CABBIRD_STATUS_V1_NOT_FOUND) return status;
            c.cleanup = {};
        }
        if (!c.reply.Release(c.il2cpp2)) return Status(CABBIRD_STATUS_V1_FAILED);
        const bool saved = c.config.Stop();
        if (c.window.id) {
            const auto status = c.windows->release_window(c.windows->user, c.window);
            if (!Succeeded(status) && status.code != CABBIRD_STATUS_V1_NOT_FOUND) return status;
            c.window = {};
        }
        ResetQueue(c);
        c.preview.clear();
        PlanText(c, {});
        { std::lock_guard sl(c.selectedLock); c.selected.clear(); }
        c.request.store(nullptr);
        c.owner = 0;
        c.nextPoll = 0;
        c.moveTotal.store(0); c.moveConfirmed.store(0); c.moveFailed.store(0);
        c.petTemplates.clear(); c.elementNames.clear(); c.talentNames.clear(); c.raceNames.clear();
        c.cache = native::Cache{};
        c.openSections.clear(); c.sectionPage.clear();
        c.model.store(nullptr);
        c.uiSeenAt.store(0);
        return saved ? Ok() : Status(CABBIRD_STATUS_V1_FAILED);
    } catch (...) { return Status(CABBIRD_STATUS_V1_FAILED); }
}
void CABBIRD_CALL Unload(void* raw) noexcept {
    try { delete static_cast<Context*>(raw); } catch (...) {}
}
void CABBIRD_CALL Update(void* raw, double) noexcept {
    auto& c = *static_cast<Context*>(raw);
    try {
        const auto now = GetTickCount64();
        if (!c.request.load()) {
            if (c.moving.load()) {
                if (now < c.nextPoll) return;
            } else {
                const auto seen = c.uiSeenAt.load();
                if (!seen || now - seen > 1500 || now < c.nextScan) return;
            }
        }
        c.nextPoll = now + 250;
        static_cast<void>(c.il2cpp2->with_runtime_v2(c.il2cpp2->user, Tick, &c));
    } catch (...) {}
}
void CABBIRD_CALL Draw(void* raw, const CabbirdUiServiceV1* ui) noexcept {
    auto& c = *static_cast<Context*>(raw);
    try {
        if (!ui || !c.windows) return;
        const auto model = c.model.load();
        int32_t visible{};
        const auto status = c.windows->begin(c.windows->user, c.window, 0, &visible);
        if (!Succeeded(status)) return;
        struct End final { Context& c; ~End() { static_cast<void>(c.windows->end(c.windows->user, c.window)); } } end{c};
        if (!visible) return;
        c.uiSeenAt.store(GetTickCount64());
        Settings draft;
        { std::lock_guard lock(c.settingsMutex); draft = c.settings; }
        DrawPanel(c, ui, model.get(), draft);
    } catch (...) {}
}
} // namespace
CABBIRD_SDK_EXPORT CabbirdStatusV1 CABBIRD_CALL CabbirdPluginEntryV1(CabbirdPluginDescriptorV1* d) {
    if (!d || d->struct_size < sizeof(*d) || d->api_major != CABBIRD_PLUGIN_API_V1_MAJOR)
        return Status(CABBIRD_STATUS_V1_INVALID_ARGUMENT);
    d->id = StringView(kId);
    d->name = StringView("Kibo Organize");
    d->author = StringView("sixkn / CarolBicsi");
    d->version = StringView("1.0.1");
    d->struct_size = sizeof(*d);
    d->api_minor = CABBIRD_PLUGIN_API_V1_MINOR;
    d->on_load = Load;
    d->on_start = Start;
    d->on_stop = Stop;
    d->on_unload = Unload;
    d->on_update = Update;
    d->on_draw = Draw;
    return Ok();
}
