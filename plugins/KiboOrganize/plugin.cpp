// Moves the kibo of the pet boxes around.
//
// The boxes are the game's own storage: every caught kibo sits in one, and the box UI shows them
// as a grid. This plugin reads that grid, lets the player filter and sort the kibo, shows the plan
// it would run, and then asks the game to move them one by one with a pause between moves so the
// server sees a human pace. Every read is local; the only calls that leave the process are the
// moves themselves, sent through PetManager.ReqSetPetBox exactly as the box UI does.
#include "../shared/activity_provider.hpp"
#include "cabbird/plugin_support/spatial.hpp"
#include "cabbird/plugin_support/ui_prefix.hpp"
#include "cabbird/plugin_support/responsive_list.hpp"
#include "cabbird/plugin_support/page_controls.hpp"
#include "cabbird/plugin_support/native_runtime.hpp"
#include "cabbird/sdk/services/game_lifecycle.h"
#include "cabbird/sdk/localization.hpp"
#include "organize_access.hpp"
#include "organize_filters.hpp"
#include "organize_labels.hpp"
#include <algorithm>
#include <array>
#include <atomic>
#include <charconv>
#include <chrono>
#include <cmath>
#include <cstdint>
#include <memory>
#include <mutex>
#include <set>
#include <string>
#include <string_view>
#include <type_traits>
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
using kiboorganize::Field;
using kiboorganize::Id;
using kiboorganize::Key;
using kiboorganize::Unknown;
using sdk::Ok;
using sdk::StringView;
using sdk::Succeeded;

constexpr std::string_view kId = "sixkn.kibo-organize";
constexpr std::string_view kSettingsId = "kibo-organize-settings";

struct Settings {
    std::vector<int> boxTos;     // one or more target homes, filled in turn
    // Empty means "any"; a set means "one of these".
    std::string search;
    std::vector<int> srcBoxes, filterElements, filterPets, filterRanks, lvBands;
    std::vector<std::string> filterRaceKeys;   // the race list as "2+4"
    std::vector<int> filterLabors;   // labor ids the list must include
    std::vector<int> sortLabors;     // when set, the list sorts by the best grade among these
    int sortField{};     // 0 name, 1 element, 2 race, 3 lv, 4 rank, 5 box, 6 pet id
    int sortAsc{1};
    double moveDelay{3.0};   // seconds between two moves, so the server sees a human pace
    kiboorganize::Filters filters;
    bool operator==(const Settings&) const = default;
};
NLOHMANN_DEFINE_TYPE_NON_INTRUSIVE_WITH_DEFAULT(Settings, boxTos, search,
    srcBoxes, filterElements, filterPets, filterRanks, lvBands, filterRaceKeys,
    filterLabors, sortLabors, sortField, sortAsc, moveDelay, filters)
Json Schema() {
    auto schema = ObjectSchema({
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
    // Older saves have no search field.
    schema["properties"]["search"] = Json{{"type", "string"}, {"maxLength", 127}};
    schema["properties"]["filters"] = kiboorganize::FilterSchema();
    return schema;
}
bool Valid(const Settings& s) {
    return s.filters.valid() && s.search.size() < 128 && (s.sortField >= 0 && s.sortField <= 6) && (s.sortAsc == 0 || s.sortAsc == 1) &&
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
    std::string nickname;
    kiboorganize::Traits traits;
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
    std::map<Field, std::map<int, std::string>> names;
};
// Template data by pet id. It never changes within a session, so the scan reads each
// template once instead of once per kibo per tick.
struct PetTemplate {
    std::string name, elementName, raceName;
    int element{}, race{}, rank{};
    std::vector<int> elements;
    int family{Unknown}, tier{Unknown}, evolves{Unknown}, mount{Unknown}, catchable{Unknown};
    int battle{Unknown}, mutates{Unknown};
    int homeSize{Unknown}, recommended{Unknown};
    std::vector<int> innate, races, battleTags, duelTags, alternate;
    bool innateKnown{};
};
struct Talent { int group{Unknown}, grade{Unknown}, labor{Unknown}; std::string name; };
struct Gene { int quality{Unknown}, type{Unknown}, element{Unknown}; };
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
// The Game dispatcher reads one bounded batch per frame. Only ids and
// copied native values survive a callback. Render sees complete scans.
struct Scan {
    Model model;
    std::map<int, int> counts;
    std::vector<std::uint64_t> guids;
    std::size_t next{};
    std::shared_ptr<const Request> operation;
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
    std::unique_ptr<Scan> scan;
    std::atomic<std::size_t> scanned{}, scanSize{};
    ULONGLONG nextScan{}, nextPoll{};
    std::atomic<ULONGLONG> uiSeenAt{0};
    std::map<int, PetTemplate> petTemplates;
    std::map<int, std::string> elementNames;
    std::map<int, Talent> talents;
    std::map<int, Gene> genes;
    std::map<Field, std::map<int, std::string>> names;
    std::map<int, std::string> raceNames;   // race id -> label, cached like the templates
    std::atomic<int> moveConfirmed{0};
    std::atomic<int> moveFailed{0};
    std::atomic<int> moveTotal{0};
    std::atomic<bool> moving{};
    std::atomic<std::shared_ptr<const Request>> request;
    // Game owns the queue and managed receipt. The UI only submits immutable requests.
    std::uint32_t owner{};
    std::vector<Move> moveQueue;
    Settings moveSettings;
    std::size_t moveIndex{};
    ULONGLONG moveNext{}, receiptDeadline{};
    native::ReplyInbox reply;
    std::vector<Move> preview;
    bool previewed{};
    std::mutex planLock;
    std::string planText;
    std::set<std::string> openSections;
    std::map<std::string, std::size_t> sectionPage;
    std::size_t resultsPage{}, planPage{};
    bool filtersOpen{};
    bool chooseHome{};
    int filterPage{};
    std::string optionSearch;
    std::uint64_t detailPet{};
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
    if (!kiboorganize::MatchesName(settings.search, pet.name, pet.nickname, pet.petId)) return false;
    const auto& filters = settings.filters;
    if ((filters.minLevel && pet.lv < filters.minLevel) ||
        (filters.maxLevel && (pet.lv <= 0 || pet.lv > filters.maxLevel))) return false;
    if (skip != 0 && !settings.srcBoxes.empty() && !inSet(settings.srcBoxes, pet.box)) return false;
    if (skip != 1 && !settings.filterElements.empty()) {
        const auto has = [&](int element) { return pet.element == element || inSet(pet.elements, element); };
        if (filters.all(Field::Element) ? !std::ranges::all_of(settings.filterElements, has)
                                        : !std::ranges::any_of(settings.filterElements, has)) return false;
    }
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
    const auto qualified = [&](int id) {
        if (!filters.minLabor) return inSet(pet.laborIds, id);
        const auto found = pet.laborGrade.find(id);
        return found != pet.laborGrade.end() && found->second >= filters.minLabor;
    };
    if (skip != 6 && !settings.filterLabors.empty()) {
        if (filters.all(Field::Labor) ? !std::ranges::all_of(settings.filterLabors, qualified)
                                      : !std::ranges::any_of(settings.filterLabors, qualified)) return false;
    } else if (filters.minLabor && !std::ranges::any_of(pet.laborIds, qualified)) return false;
    return filters.matches(pet.traits, skip);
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
PetTemplate ReadTemplate(Context& c, Access& a, int id, Model& model) {
    PetTemplate result;
    auto* row = a.Table("TDPet", id);
    if (!row) return result;
    result.name = a.Name(row);
    // A missing translation does not invalidate the species' other table data.
    if (result.name.empty()) result.name = "#" + std::to_string(id);
    result.elements = a.r.Ints(inventory::Call(a.r, row, "get_element", "System.Collections.Generic.List<System.Int32>"));
    if (!result.elements.empty()) result.element = result.elements.front();
    for (const auto element : result.elements) {
        if (element <= 0) continue;
        auto& label = model.elementNames[element];
        if (label.empty()) label = a.Name(a.Table("TDElementType", element));
        if (!result.elementName.empty()) result.elementName += "\xC2\xB7";
        result.elementName += label.empty() ? "#" + std::to_string(element) : label;
    }
    result.races = a.r.Ints(inventory::Call(a.r, row, "get_race", "System.Collections.Generic.List<System.Int32>"));
    if (!result.races.empty()) result.race = result.races.front();
    for (const auto race : result.races) result.raceName += (result.raceName.empty() ? "" : "+") + std::to_string(race);
    const auto tags = [&](Field field, const char* getter, const char* table, const char* title) {
        std::vector<int> ids;
        if (auto* entries = inventory::Call(a.r, row, getter, "System.Collections.Generic.List<System.Int32>")) {
            ids = a.r.Ints(entries);
            for (const auto tag : ids) {
                auto& label = c.names[field][tag];
                if (label.empty()) label = a.Name(a.Table(table, tag), title);
            }
            if (ids.empty()) ids.push_back(0);
        }
        return ids;
    };
    result.battleTags = tags(Field::BattleTag, "get_battleTag", "TDBattleTag", "get_title");
    result.duelTags = tags(Field::DuelTag, "get_kiboDuelTag", "TDKiboDuelTag", "get_tagName");
    result.alternate = a.r.Ints(inventory::Call(a.r, row, "get_petSpecial", "System.Collections.Generic.List<System.Int32>"));
    if (auto* home = a.Table("TDPetHomeTalent", id)) {
        const auto size = a.r.Value<int>(inventory::Call(a.r, home, "get_sizeType", "System.Int32"));
        if (size > 0) {
            result.homeSize = size;
            auto& label = c.names[Field::HomeSize][size];
            if (label.empty()) label = a.Name(a.Table("TDPetHomeSize", size), "get_sizeName");
        }
        result.recommended = a.r.Value<bool>(inventory::Call(a.r, home, "get_isRecommend", "System.Boolean"));
    }
    result.rank = a.r.Value<int>(inventory::Call(a.r, row, "get_petStage", "System.Int32"));
    result.tier = a.r.Value<int>(inventory::Call(a.r, row, "get_petrare", "System.Int32"));
    if (result.tier <= 0) result.tier = Unknown;
    result.catchable = a.r.Value<bool>(inventory::Call(a.r, row, "get_isCatch", "System.Boolean"));
    result.mutates = a.r.Value<bool>(inventory::Call(a.r, row, "get_isMutation", "System.Boolean"));
    result.battle = a.r.Value<bool>(inventory::Call(a.r, row, "get_isBattle", "System.Boolean"));
    if (auto* innate = inventory::Call(a.r, row, "get_petTalentDna", "System.Collections.Generic.List<System.Int32>")) {
        result.innate = a.r.Ints(innate);
        result.innateKnown = true;
    }
    if (auto* family = a.Table("TDPetRank", id)) {
        result.family = a.r.Value<int>(inventory::Call(a.r, family, "get_petGroup", "System.Int32"));
        c.names[Field::Family][result.family] = a.Name(family, "get_petGroupName");
        result.evolves = a.r.Value<int>(inventory::Call(a.r, family, "get_nextPetId", "System.Int32")) > 0;
    }
    result.mount = a.Table("TDMount", id) != nullptr;
    return result;
}

int GameId(std::uint32_t value) {
    return value <= static_cast<std::uint32_t>(INT32_MAX) ? static_cast<int>(value) : Unknown;
}

void ReadAptitudes(Access& a, Object* data, PetInfo& info) {
    auto& r = a.r;
    auto& stats = info.traits;
    const int score = GameId(r.Read<std::uint32_t>(data, "grade", "System.UInt32"));
    if (score > 0) {
        stats.scalar(Field::Score) = score;
        // JP PetStore.GetPetGradeNew returns the current score followed by
        // CalculatePetGradeRank(score, stage, tier). Do not guess a cutoff.
        auto guid = info.guid;
        auto* pair = inventory::Call(r, a.store, "GetPetGradeNew", "System.ValueTuple<System.Int32,System.Int32>",
                                    {"System.UInt64"}, {&guid});
        if (pair && r.Read<int>(pair, "Item1", "System.Int32") == score) {
            const int rating = r.Read<int>(pair, "Item2", "System.Int32");
            if (rating >= 1 && rating <= 9) stats.scalar(Field::Rating) = rating;
        }
    }
    auto* entries = r.Ref(data, "comprehension", "System.Collections.Generic.List<Protocal.Cs.Comprehension>");
    if (!entries) return;
    std::array<bool, 6> seen{};
    bool fed{}, complete = true;
    for (auto* item : r.Items(entries)) {
        if (!item) { complete = false; continue; }
        const int attr = GameId(r.Value<std::uint32_t>(inventory::Call(r, item, "get_attrId", "System.UInt32")));
        const auto& keys = kiboorganize::aptitudeKeys;
        const auto match = std::ranges::find(keys, attr);
        if (match == keys.end()) continue;
        const auto index = static_cast<std::size_t>(match - keys.begin());
        const int level = GameId(r.Value<std::uint32_t>(inventory::Call(r, item, "get_level", "System.UInt32")));
        const auto field = static_cast<Field>(Id(Field::Health) + static_cast<int>(index));
        stats.scalar(field) = !seen[index] && level >= 1 && level <= 9 ? level : Unknown;
        complete &= stats.value(field) != Unknown;
        seen[index] = true;
        fed |= r.Value<bool>(inventory::Call(r, item, "get_feedFruit", "System.Boolean"));
    }
    if (fed || (complete && std::ranges::find(seen, false) == seen.end())) stats.scalar(Field::Fed) = fed;
}

void ReadTalents(Context& c, Access& a, Object* data, PetInfo& info) {
    auto& r = a.r;
    auto* entries = r.Ref(data, "talentIds", "System.Collections.Generic.List<System.UInt32>");
    if (!entries) return;
    auto& facts = info.traits;
    int count{};
    bool complete = true;
    for (auto* item : r.Items(entries)) {
        if (!item) { complete = false; continue; }
        const int id = GameId(r.Value<std::uint32_t>(item));
        if (id == 0) continue;
        if (id < 0) { complete = false; continue; }
        ++count;
        auto& talent = c.talents[id];
        if (talent.name.empty()) {
            if (auto* row = a.Table("TDHomeTalent", id)) {
                talent.grade = r.Value<int>(inventory::Call(r, row, "get_talentLevel", "System.Int32"));
                talent.labor = r.Value<int>(inventory::Call(r, row, "get_laborTypeId", "System.Int32"));
                talent.group = r.Value<int>(inventory::Call(r, row, "get_talentGroupId", "System.Int32"));
                const auto name = a.Name(row, "get_talentName");
                if (!name.empty()) {
                    const auto groupName = LaborName(c.text, talent.labor) + " · " + name;
                    c.names[Field::TalentGroup][talent.group] = groupName;
                    const std::string level = RomanLevel(talent.grade);
                    const auto suffix = level.empty() ? "" : " " + level;
                    c.names[Field::Talent][id] = groupName + suffix;
                    talent.name = name + suffix;
                }
            }
        }
        facts.record(facts.talents, {id, talent.group, talent.grade, talent.labor});
        if (!info.talentText.empty()) info.talentText += " · ";
        info.talentText += talent.name.empty() ? c.text.Text("filter.unknown", "Unknown") : talent.name;
    }
    if (complete) facts.scalar(Field::TalentCount) = count;
    if (!complete || !count) {
        const auto missing = complete ? 0 : Unknown;
        facts.record(facts.talents, {missing, missing, missing, missing});
    }
}

void ReadGenes(Context& c, Access& a, Object* data, const PetTemplate* species, PetInfo& info) {
    auto& r = a.r;
    auto* entries = r.Ref(data, "geneInfos", "System.Collections.Generic.List<Lens.Gameplay.UI.CNewGeneInfo>");
    if (!entries) return;
    auto& facts = info.traits;
    int count{};
    bool complete = true;
    for (auto* item : r.Items(entries)) {
        if (!item) { complete = false; continue; }
        const int id = GameId(r.Read<std::uint32_t>(item, "geneId", "System.UInt32"));
        if (id == 0) continue;
        if (id < 0) { complete = false; continue; }
        ++count;
        auto& gene = c.genes[id];
        if (gene.quality == Unknown) {
            if (auto* row = a.Table("TDPetDna", id)) {
                gene.quality = r.Value<int>(inventory::Call(r, row, "get_rarity", "System.Int32"));
                gene.type = r.Value<int>(inventory::Call(r, row, "get_type", "System.Int32"));
                gene.element = r.Value<int>(inventory::Call(r, row, "get_dnaElement", "System.Int32"));
                if (gene.element > 0) {
                    auto& element = c.names[Field::GeneElement][gene.element];
                    if (element.empty()) element = a.Name(a.Table("TDElementType", gene.element));
                }
                const auto name = a.Name(row);
                if (!name.empty()) {
                    c.names[Field::Gene][id] = name + " · " + kiboorganize::QualityName(c.text, gene.quality);
                    if (gene.quality == 6) c.names[Field::FlashGene][id] = name;
                }
                auto& typeName = c.names[Field::GeneType][gene.type];
                if (typeName.empty()) typeName = a.Name(a.Table("TDPetDnaType", gene.type));
            }
        }
        const auto level = GameId(r.Read<std::uint32_t>(item, "geneLv", "System.UInt32"));
        facts.record(facts.genes, {id, gene.quality, gene.type, gene.element, level > 0 ? level : Unknown});
        // JP pet_builder.geneQuality tier 6, from the individual's reported genes.
        // The template's specialDna pool is never evidence of possession.
        if (gene.quality == 6) facts.add(Field::FlashGene, id);
        if (species && species->innateKnown &&
            std::ranges::find(species->innate, id) != species->innate.end()) facts.add(Field::Innate, id);
    }
    if (complete) facts.scalar(Field::GeneCount) = count;
    if (!complete || !count) {
        const auto missing = complete ? 0 : Unknown;
        facts.record(facts.genes, {missing, missing, missing, missing, missing});
    }
    if (complete && species && species->innateKnown && facts.list(Field::Innate).empty()) facts.add(Field::Innate, 0);
    auto& shiny = facts.list(Field::FlashGene);
    const auto& marks = facts.list(Field::Mark);
    const auto& qualities = facts.list(Field::GeneQuality);
    // JP factor rules allow one shiny factor. Leave contradictory input unknown.
    if (shiny.size() > 1) shiny.clear();
    else if (shiny.empty() && complete && std::ranges::find(qualities, Unknown) == qualities.end() &&
             std::ranges::find(marks, 2) == marks.end()) shiny.push_back(0);
}

void ReadIndividual(Context& c, Access& a, Object* data, const PetTemplate* species, PetInfo& info) {
    auto& r = a.r;
    auto& facts = info.traits;
    const auto number = [&](const char* key) { return GameId(r.Read<std::uint32_t>(data, key, "System.UInt32")); };
    const auto flag = [&](const char* key) { return r.Read<bool>(data, key, "System.Boolean"); };
    const auto named = [&](Field f, int id, const char* table, const char* getter = "get_name") {
        if (id > 0) {
            auto& label = c.names[f][id];
            if (label.empty()) label = a.Name(a.Table(table, id), getter);
        }
        facts.scalar(f) = id;
    };
    info.nickname = inventory::ReadText(r, r.Ref(data, "petName", "System.String"));
    if (info.nickname == info.name) info.nickname.clear();
    facts.setForm(r.Read<int>(data, "special", "Protocal.Cs.PetSpecialType"), number("colorMatId"));
    if (species) {
        facts.scalar(Field::Tier) = species->tier;
        facts.scalar(Field::Family) = species->family;
        facts.scalar(Field::Evolves) = species->evolves;
        facts.scalar(Field::Mount) = species->mount;
        facts.scalar(Field::Catchable) = species->catchable;
        facts.scalar(Field::Battle) = species->battle;
        facts.scalar(Field::Mutates) = species->mutates;
        facts.scalar(Field::HomeSize) = species->homeSize;
        facts.scalar(Field::Recommended) = species->recommended;
        const auto form = facts.value(Field::Form);
        if (form == 1 || form == 3) {
            const auto color = number("color");
            if (color > 0 && std::ranges::find(species->alternate, color) != species->alternate.end())
                facts.scalar(Field::AltVariant) = color;
        } else if (form != Unknown) facts.scalar(Field::AltVariant) = 0;
        facts.list(Field::RaceTag) = species->races;
        facts.list(Field::BattleTag) = species->battleTags;
        facts.list(Field::DuelTag) = species->duelTags;
        if (species->mount == 1) {
            const auto speed = number("speed");
            if (speed > 0) facts.scalar(Field::Speed) = speed;
        }
    }
    named(Field::Feature, number("feature"), "TDPetFeature", "get_feature");
    named(Field::Skin, number("wearSkinId"), "TDPetSkin");
    named(Field::CatchItem, number("catchItem"), "TDCommonItem");
    // The client copies suppressLv here, including a zero when not reported.
    // It does not identify a hatch, gift or a wild encounter.
    const auto caught = number("catchLevel");
    if (caught > 0) facts.scalar(Field::CatchLevel) = caught;
    facts.scalar(Field::Favor) = number("favorLv");
    facts.scalar(Field::SoulStage) = r.Read<int>(data, "starSoulStage", "System.Int32");
    facts.scalar(Field::SoulNode) = r.Read<int>(data, "starSoulNode", "System.Int32");
    facts.scalar(Field::Locked) = flag("isLock");
    facts.scalar(Field::Protected) = flag("canNotRelease");
    facts.scalar(Field::Hero) = r.Read<std::uint64_t>(data, "heroId", "System.UInt64") != 0;
    facts.scalar(Field::Roulette) = r.Read<std::uint32_t>(data, "roulettePos", "System.UInt32") != 0;
    facts.scalar(Field::Display) = r.Read<std::uint32_t>(data, "showBuildGuid", "System.UInt32") != 0;
    const auto work = r.Read<int>(data, "workStatus", "Protocal.Cs.PetStationedWorkStatusType");
    if (work >= 0 && work <= 7) facts.scalar(Field::Work) = work;
    facts.scalar(Field::Paused) = flag("workPause");
    facts.scalar(Field::Hungry) = flag("workHungry");
    facts.scalar(Field::Satiety) = number("satietyVal");
    facts.scalar(Field::FreeWork) = r.Value<bool>(inventory::Call(r, data, "GetIsFreeWork", "System.Boolean"));
    const auto state = r.Value<int>(inventory::Call(r, data, "GetGamePlayStatus", "Protocal.Cs.PetState"));
    if (state == 0 || (state >= 2 && state <= 8)) facts.scalar(Field::State) = state;
    ReadTalents(c, a, data, info);
    ReadAptitudes(a, data, info);
    ReadGenes(c, a, data, species, info);
    if (auto* skills = r.Ref(data, "skills", "System.Collections.Generic.List<Protocal.Cs.PetSkillInfo>")) {
        for (auto* item : r.Items(skills)) {
            if (!item) { facts.record(facts.skills, {Unknown, Unknown}); continue; }
            const auto id = GameId(r.Value<std::uint32_t>(inventory::Call(r, item, "get_skillId", "System.UInt32")));
            if (!id) continue;
            auto& name = c.names[Field::Skill][id];
            if (name.empty()) name = a.Name(a.Table("TDSkill", id));
            const auto level = GameId(r.Value<std::uint32_t>(inventory::Call(r, item, "get_skillLv", "System.UInt32")));
            facts.record(facts.skills, {id, level > 0 ? level : Unknown});
        }
        if (facts.skills.rows.empty()) facts.record(facts.skills, {0, 0});
    }
}

PetInfo ReadPet(Context& c, Access& a, Object* data, std::uint64_t guid, Position position, Model& model) {
    auto& r = a.r;
    PetInfo info;
    info.guid = guid;
    info.box = position.box;
    info.slot = position.slot;
    info.petId = r.Read<int>(data, "configId", "System.Int32");
    info.lv = r.Read<int>(data, "lv", "System.Int32");
    const auto* laborType = "System.Collections.Generic.List<Protocal.Cs.laborInfo>";
    if (auto* labors = inventory::Call(r, data, "GetLaborInfoList", laborType)) {
        bool complete = true;
        for (auto* item : r.Items(labors)) {
            if (!item) { complete = false; continue; }
            const int id = GameId(r.Value<std::uint32_t>(inventory::Call(r, item, "get_laborId", "System.UInt32")));
            const int grade = GameId(r.Value<std::uint32_t>(inventory::Call(r, item, "get_laborGrade", "System.UInt32")));
            if (id <= 0) continue;
            info.laborIds.push_back(id);
            info.laborGrade[id] = grade;
            if (!info.laborText.empty()) info.laborText += ' ';
            info.laborText += LaborName(c.text, id) + std::to_string(grade);
        }
        if (complete) info.traits.scalar(Field::LaborCount) = static_cast<int>(info.laborGrade.size());
    }
    auto known = c.petTemplates.find(info.petId);
    if (known == c.petTemplates.end()) {
        auto fresh = ReadTemplate(c, a, info.petId, model);
        if (!fresh.name.empty()) known = c.petTemplates.emplace(info.petId, std::move(fresh)).first;
    }
    const auto* species = known != c.petTemplates.end() ? &known->second : nullptr;
    if (species) {
        info.name = species->name;
        info.element = species->element;
        info.elements = species->elements;
        info.elementName = species->elementName;
        info.race = species->race;
        info.raceName = species->raceName;
        info.rank = species->rank;
    } else {
        info.name = "#" + std::to_string(info.petId);
    }
    ReadIndividual(c, a, data, species, info);
    return info;
}

void EndScan(Context& c) {
    c.scan.reset();
    c.scanSize.store(0);
}

std::shared_ptr<const Model> ScanBatch(Context& c, Access& a, const std::shared_ptr<const Request>& operation) {
    if (!c.scan || c.scan->operation != operation) {
        auto scan = std::make_unique<Scan>();
        scan->operation = operation;
        scan->model.owner = c.owner;
        scan->model.elementNames = c.elementNames;
        for (const auto box : a.BoxNumbers()) scan->counts.emplace(box, 0);
        for (auto* key : a.r.Keys(a.pets)) {
            const auto guid = a.r.Value<std::uint64_t>(key);
            if (guid) scan->guids.push_back(guid);
        }
        scan->model.pets.reserve(scan->guids.size());
        c.scanned.store(0);
        c.scanSize.store(scan->guids.size());
        c.scan = std::move(scan);
    }
    auto& scan = *c.scan;
    auto& model = scan.model;
    const auto until = std::chrono::steady_clock::now() + std::chrono::milliseconds(4);
    const auto end = std::min(scan.guids.size(), scan.next + 24);
    while (scan.next < end) {
        const auto guid = scan.guids[scan.next++];
        auto* data = a.Owned(guid);
        if (!data) continue;
        const auto position = a.Location(data, guid);
        if (!position.Valid()) continue;
        auto info = ReadPet(c, a, data, guid, position, model);
        ++scan.counts[info.box];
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
        if (std::chrono::steady_clock::now() >= until) break;
    }
    if (scan.next < scan.guids.size()) {
        c.scanned.store(scan.next);
        return {};
    }
    c.elementNames = model.elementNames;
    model.names = c.names;
    const auto names = inventory::ReadBoxNames(a.r, a.store);
    std::map<std::string, int> repeated;
    for (const auto& [box, name] : names) {
        scan.counts.emplace(static_cast<int>(box), 0);
        if (!name.empty()) ++repeated[name];
    }
    for (const auto& [id, count] : scan.counts) {
        const auto it = names.find(static_cast<std::uint32_t>(id));
        auto name = it == names.end() ? std::string{} : it->second;
        if (name.empty() || repeated[name] > 1) {
            const auto number = std::to_string(id);
            const std::string_view args[]{number};
            const auto home = c.text.Format("box.number", "Home {0}", args);
            name = name.empty() ? home : name + " · " + home;
        }
        model.boxes.push_back({id, count, std::move(name)});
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
    auto result = std::make_shared<Model>(std::move(model));
    EndScan(c);
    return result;
}

void PlanText(Context& c, std::string text) {
    std::lock_guard lock(c.planLock);
    c.planText = std::move(text);
    c.planPage = 0;
}

void InvalidatePlan(Context& c) {
    // A preview or move may span several frames. Only the game callback may
    // consume that request and commit its queue, or touch an in-flight receipt.
    auto pending = c.request.load();
    if (pending && pending->command != Command::Clear) c.request.compare_exchange_strong(pending, nullptr);
    if (!c.moving.load()) PlanText(c, {});
}

std::string PetName(Context& c, const PetInfo& pet);

std::vector<Move> BuildPlan(Context& c, const Model& model, const Request& request,
                            std::map<int, Slots> occupied) {
    std::vector<Move> plan;
    std::string placed, stuck;
    int blocked{}, alreadyThere{};
    const auto homeName = [&](int id) {
        const auto found = std::ranges::find(model.boxes, id, &BoxRow::id);
        return found == model.boxes.end() ? c.text.Text("box.fallback", "Home") + " " + std::to_string(id)
                                           : found->name;
    };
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
        if (pet->box == to) { ++alreadyThere; continue; }
        const auto toText = homeName(to);
        const auto from = homeName(pet->box), position = std::to_string(pet->slot);
        const auto displayName = PetName(c, *pet);
        const std::string_view source[]{displayName, from, position};
        const auto who = c.text.Format("org.plan.source", "{0} ({1}, slot {2})", source);
        auto& slots = occupied.at(to);
        const auto free = std::find(slots.begin(), slots.end(), 0);
        if (!blocked && free != slots.end()) {
            const int slot = static_cast<int>(std::distance(slots.begin(), free)) + 1;
            *free = pet->guid;
            plan.push_back({pet->guid, {pet->box, pet->slot}, {to, slot}});
            const auto slotText = std::to_string(slot);
            const std::string_view args[]{who, toText, slotText};
            placed += c.text.Format("org.plan.placed", "{0} -> {1} / Slot {2}", args) + "\n";
        } else {
            // Full means stay put, never spill the remainder into another home.
            ++blocked;
            const std::string_view args[]{who, toText};
            stuck += c.text.Format("org.plan.full", "{0} -> {1} is full (stays put)", args) + "\n";
        }
    }
    const auto willMove = std::to_string(plan.size()), atHome = std::to_string(alreadyThere);
    const auto noRoom = std::to_string(blocked);
    const std::string_view counts[]{willMove, atHome, noRoom};
    auto summary = c.text.Format("org.plan.summary", "Move {0} · Already there {1} · {2} kibo without room", counts);
    if (!placed.empty() || !stuck.empty()) summary += "\n" + placed + stuck;
    PlanText(c, std::move(summary));
    return plan;
}

void ResetQueue(Context& c) {
    c.moveQueue.clear();
    c.moveSettings = {};
    c.moveIndex = 0;
    c.moveNext = c.receiptDeadline = 0;
    c.moving.store(false);
}

void ClearPlan(Context& c, native::Runtime& r) {
    c.reply.Reset(r);
    ResetQueue(c);
    EndScan(c);
    c.preview.clear();
    c.previewed = false;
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
        c.previewed = true;
        cabbird::plugins::usage::Used(2);
        c.moveTotal.store(0);
        c.moveConfirmed.store(0);
        c.moveFailed.store(0);
        return;
    }
    if (c.previewed && c.preview != plan) {
        c.preview.clear();
        c.previewed = false;
        PlanText(c, c.text.Text("org.changed", "The plan changed. Preview again before moving."));
        return;
    }
    c.preview.clear();
    c.previewed = false;
    c.moveTotal.store(static_cast<int>(plan.size()));
    c.moveConfirmed.store(0);
    c.moveFailed.store(0);
    if (plan.empty()) return;
    c.moveSettings = request.settings;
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
    auto* pet = a.Owned(move.guid);
    const auto location = pet ? a.Location(pet, move.guid) : Position{};
    const auto state = InspectMove(move, location, source, target, sent,
                                   receipt ? std::optional<int>{receipt->code} : std::nullopt,
                                   now >= c.receiptDeadline);
    if (state == TransferState::Waiting) return;
    if (state == TransferState::Ready) {
        // A long queue may outlive an assignment, form, lock or training change.
        Model labels;
        const auto live = ReadPet(c, a, pet, move.guid, location, labels);
        native::Require(PassesFilters(live, c.moveSettings, -1), "Kibo no longer matches the move filters");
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
    cabbird::plugins::usage::Used(4);
    if (++c.moveIndex == c.moveQueue.size()) ResetQueue(c);
}

CabbirdStatusV1 CABBIRD_CALL Tick(void* raw, const CabbirdIl2CppApiV2* api) noexcept {
    auto& c = *static_cast<Context*>(raw);
    if (!api || api->api_version != 2 || api->struct_size < sizeof(*api))
        return Status(CABBIRD_STATUS_V1_UNAVAILABLE);
    try {
        native::Runtime runtime(*api, &c.cache);
        Access a(runtime);
        auto request = c.request.load();
        if (request && request->command == Command::Clear) {
            ClearPlan(c, runtime);
            c.request.compare_exchange_strong(request, nullptr);
            return Ok();
        }
        try {
            if (a.Scene() <= 0) {
                EndScan(c);
                if (request) c.request.compare_exchange_strong(request, nullptr);
                return Ok();
            }
            const auto owner = inventory::Owner(runtime);
            if (owner != c.owner) ChangeOwner(c, runtime, owner);
            if (request && (request->owner != owner || c.moving.load())) {
                c.request.compare_exchange_strong(request, nullptr);
                return Ok();
            }
            if (!owner) return Ok();
            a.Open();
            const auto now = GetTickCount64();
            if (c.moving.load()) AdvanceQueue(c, a, now);
            const bool build = static_cast<bool>(request);
            const auto seen = c.uiSeenAt.load();
            if (!build && (now < c.nextScan || !seen || now - seen > 1500)) return Ok();
            auto model = ScanBatch(c, a, request);
            if (!model) return Ok();
            c.nextScan = now + 1500;
            c.model.store(model);
            if (!model->pets.empty()) cabbird::plugins::usage::Used();
            if (build) {
                std::map<int, Slots> occupied;
                for (const auto box : request->settings.boxTos)
                    if (!occupied.contains(box)) occupied.emplace(box, a.ReadBox(box));
                auto plan = BuildPlan(c, *model, *request, std::move(occupied));
                auto expected = request;
                if (!c.request.compare_exchange_strong(expected, nullptr)) {
                    PlanText(c, {});
                    return Ok();
                }
                PrepareMoves(c, *request, std::move(plan));
                AdvanceQueue(c, a, now);
            }
            return Ok();
        } catch (const std::exception& error) {
            EndScan(c);
            c.nextScan = GetTickCount64() + 1500;
            if (c.moving.load() || request) {
                if (request) c.request.compare_exchange_strong(request, nullptr);
                if (c.moving.load()) c.moveFailed.fetch_add(1);
                c.reply.Reset(runtime);
                ResetQueue(c);
                c.preview.clear();
                c.previewed = false;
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
    const auto line = ui->text_wrapped ? ui->text_wrapped : ui->text;
    if (line) {
        const int boxes = model ? static_cast<int>(model->boxes.size()) : 0;
        int total{};
        if (model) for (const auto& row : model->boxes) total += row.count;
        const std::string boxesText = std::to_string(boxes), totalKiboText = std::to_string(total);
        const std::string_view args[]{boxesText, totalKiboText};
        line(ui->user, StringView(c.text.Format("box.summary", "{0} homes hold {1} kibo", args)));
    }
    if (!model || !ui->begin_table || !ui->table_next_row || !ui->table_next_column || !ui->end_table) return;
    if (!ui->begin_table(ui->user, StringView("kibo-organize-boxes"), 2, 0, 0, 0)) return;
    struct EndTable final { const CabbirdUiServiceV1* ui; ~EndTable() { static_cast<void>(ui->end_table(ui->user)); } } table{ui};
    ui->table_next_row(ui->user);
    for (const auto& label : {c.text.Text("table.box", "Home"), c.text.Text("table.count", "Kibo")}) {
        ui->table_next_column(ui->user); line(ui->user, StringView(label));
    }
    const auto limit = model->boxes.size();
    for (std::size_t index{}; index < limit; ++index) {
        const auto& row = model->boxes[index];
        ui->table_next_row(ui->user);
        ui->table_next_column(ui->user); line(ui->user, StringView(row.name));
        ui->table_next_column(ui->user); line(ui->user, StringView(std::to_string(row.count)));
    }
}
bool ChoiceButton(const CabbirdUiServiceV1* ui, const std::string& label, bool active) {
    if (ui->button_selected) return ui->button_selected(ui->user, StringView(label), 0, 0, active, 1) != 0;
    return ui->button(ui->user, StringView(label), 0, 0) != 0;
}

bool ToggleSection(Context& c, const CabbirdUiServiceV1* ui, const char* id, std::string title, std::size_t count) {
    const bool open = c.openSections.contains(id);
    if (count) title += " (" + std::to_string(count) + ")";
    title += open ? "  [-]" : "  [+]";
    if (ChoiceButton(ui, title + "###sec-" + id, open || count != 0)) {
        c.openSections.clear();
        c.optionSearch.clear();
        if (!open) { c.openSections.insert(id); c.sectionPage[id] = 0; }
    }
    return c.openSections.contains(id);
}

bool SearchBox(Context& c, const CabbirdUiServiceV1* ui, std::string label, std::string& query, const char* id) {
    if (!ui->input_text) return false;
    const auto before = query;
    std::array<char, 128> data{};
    std::copy_n(query.begin(), std::min(query.size(), data.size() - 1), data.begin());
    if (ui->input_text(ui->user, StringView(label), data.data(), data.size(), 0)) query = data.data();
    if (!query.empty()) {
        if (ui->same_line) ui->same_line(ui->user, 0, 6);
        if (ui->button(ui->user, StringView(c.text.Text("filter.clear-search", "Clear search") + "##clear-" + id), 0, 0))
            query.clear();
    }
    return query != before;
}

// The picker query searches options only. It never deselects hidden choices.
template <typename T>
void DrawOptions(Context& c, const CabbirdUiServiceV1* ui, const char* id,
                 const std::vector<T>& values, const std::vector<std::string>& labels,
                 std::vector<T>& chosen, kiboorganize::Filters* filters = nullptr, Field field = Field::Home,
                 const Model* species = nullptr) {
    constexpr std::size_t perPage = 8;
    const std::string base = std::string("###") + id;
    auto& page = c.sectionPage[id];
    const auto wrap = ui->text_wrapped ? ui->text_wrapped : ui->text;
    const bool searchable = values.size() > perPage || field == Field::Species ||
                            field == Field::FlashGene || !c.optionSearch.empty();
    if (searchable && SearchBox(c, ui, c.text.Text("filter.search", "Find an option") + base + "-search",
                                c.optionSearch, id)) page = 0;
    std::vector<std::size_t> visible;
    std::set<int> matchingSpecies;
    if (species && !c.optionSearch.empty()) {
        for (const auto& pet : species->pets)
            if (kiboorganize::MatchesName(c.optionSearch, pet.name, pet.nickname, pet.petId))
                matchingSpecies.insert(pet.petId);
    }
    for (std::size_t i{}; i < values.size(); ++i) {
        if constexpr (std::is_same_v<T, int>) {
            if (species && !c.optionSearch.empty()) {
                if (matchingSpecies.contains(values[i])) visible.push_back(i);
                continue;
            }
        }
        if (c.optionSearch.empty() || kiboorganize::ContainsName(labels[i], c.optionSearch)) visible.push_back(i);
    }
    if (!visible.empty()) {
        if (ui->button(ui->user, StringView(c.text.Text("org.all", "Select all") + base + "-all"), 0, 0)) {
            if (c.optionSearch.empty()) chosen = values;
            else for (const auto i : visible)
                if (std::ranges::find(chosen, values[i]) == chosen.end()) chosen.push_back(values[i]);
        }
        if (ui->same_line) ui->same_line(ui->user, 0, 6);
    }
    if (ui->button(ui->user, StringView(c.text.Text("filter.clear-choice", "Clear group") + base + "-none"), 0, 0)) {
        chosen.clear();
        if (filters) std::erase(filters->matchAll, Id(field));
        c.optionSearch.clear();
        page = 0;
    }
    if (filters && kiboorganize::Multiple(field)) {
        if (ui->same_line) ui->same_line(ui->user, 0, 6);
        const bool all = filters->all(field);
        if (ChoiceButton(ui, c.text.Text("filter.any", "Any selected") + base + "-any", !all))
            std::erase(filters->matchAll, Id(field));
        if (ui->same_line) ui->same_line(ui->user, 0, 6);
        if (ChoiceButton(ui, c.text.Text("filter.all", "All selected") + base + "-every", all) && !all)
            filters->matchAll.push_back(Id(field));
    }
    if (visible.empty()) {
        wrap(ui->user, StringView(c.optionSearch.empty() ?
            c.text.Text("filter.empty", "No options. Adjust the other filters.") :
            c.text.Text("filter.search-empty", "No matching options")));
        return;
    }
    if (DrawPageControls(ui, c.text, visible.size(), perPage, page, id)) return;
    const auto first = page * perPage;
    for (auto index = first; index < first + perPage && index < visible.size(); ++index) {
        const auto i = visible[index];
        const auto& value = values[i];
        int checked = std::ranges::find(chosen, value) != chosen.end();
        const auto key = [&]() -> std::string {
            if constexpr (std::is_same_v<T, std::string>) return value;
            else return std::to_string(value);
        }();
        const auto item = base + "-" + key;
        // A name can repeat, need several lines or include ImGui's ## marker.
        bool clicked{};
        if (ui->button_selected && labels[i].find("##") == std::string::npos) {
            clicked = ChoiceButton(ui, labels[i] + item, checked != 0);
            if (clicked) checked = !checked;
        } else {
            const auto check = ui->checkbox_square ? ui->checkbox_square : ui->checkbox;
            clicked = check(ui->user, StringView(item), &checked) != 0;
            if (ui->same_line) ui->same_line(ui->user, 0, 6);
            wrap(ui->user, StringView(labels[i]));
        }
        if (clicked) {
            if (checked) chosen.push_back(value);
            else std::erase(chosen, value);
        }
    }
}

void DrawSection(Context& c, const CabbirdUiServiceV1* ui, const char* id, const std::string& title,
                 const std::vector<int>& values, const std::vector<std::string>& labels, std::vector<int>& chosen) {
    if (ToggleSection(c, ui, id, title, chosen.size())) DrawOptions(c, ui, id, values, labels, chosen);
}

void DrawPlanLines(Context& c, const CabbirdUiServiceV1* ui) {
    constexpr std::size_t perPage = 16;
    std::string text;
    std::size_t page{};
    {
        std::lock_guard lock(c.planLock);
        if (c.planText.empty()) return;
        text = c.planText;
        page = c.planPage;
    }
    const auto wrap = ui->text_wrapped ? ui->text_wrapped : ui->text;
    const auto header = text.find('\n');
    wrap(ui->user, StringView(std::string_view(text).substr(0, header)));
    if (header == std::string::npos) return;
    const auto count = std::count(text.begin() + header + 1, text.end(), '\n') + (text.back() != '\n');
    if (DrawPageControls(ui, c.text, count, perPage, page, "plan")) {
        std::lock_guard lock(c.planLock);
        if (c.planText == text) c.planPage = page;
    }
    auto start = header + 1;
    const auto first = perPage * page;
    for (std::size_t index{}; index < first + perPage && start < text.size(); ++index) {
        const auto cut = text.find('\n', start);
        if (index >= first) wrap(ui->user, StringView(std::string_view(text).substr(start, cut - start)));
        if (cut == std::string::npos) break;
        start = cut + 1;
    }
}

std::string ValueLabel(Context& c, const Model& model, Field f, int value) {
    auto& text = c.text;
    const auto unknown = [&] { return text.Text("filter.unknown", "Unknown"); };
    if (value == Unknown) return unknown();
    const auto label = [&](const auto& names) {
        const auto it = names.find(value);
        return it == names.end() || it->second.empty() ? unknown() + " #" + std::to_string(value) : it->second;
    };
    switch (f) {
    case Field::Home: {
        const auto found = std::ranges::find(model.boxes, value, &BoxRow::id);
        return found == model.boxes.end() ? text.Text("box.fallback", "Home") + " " + std::to_string(value) : found->name;
    }
    case Field::Element: return value ? label(model.elementNames) : unknown();
    case Field::RaceTag: return value ? label(model.raceNames) : unknown();
    case Field::Species: return label(model.petNames);
    case Field::LevelBand: {
        const char* bands[]{"1-10", "11-20", "21-30", "31+"};
        return value >= 0 && value < 4 ? bands[value] : unknown();
    }
    case Field::Stage:
        switch (value) {
        case 1: return text.Text("stage.baby", "Baby");
        case 2: return text.Text("stage.growing", "Growing");
        case 3: return text.Text("stage.mature", "Mature");
        case 4: return text.Text("stage.perfect", "Perfect");
        default: return unknown();
        }
    case Field::Labor: return LaborName(text, value);
    case Field::TalentLabor: return value ? LaborName(text, value) : text.Text("filter.none", "None");
    case Field::Form:
    case Field::Mark: return kiboorganize::FormName(text, value);
    case Field::StarColor:
        return value == 0 ? text.Text("filter.no-star", "Not starlit") : kiboorganize::ColorName(text, value);
    case Field::AltVariant: {
        if (value == 0) return text.Text("filter.none", "None");
        const auto number = std::to_string(value);
        const std::string_view args[]{number};
        return text.Format("filter.variant", "Variant {0}", args);
    }
    case Field::GeneQuality:
        return value == 0 ? text.Text("filter.none", "None") : kiboorganize::QualityName(text, value);
    case Field::Work: return kiboorganize::WorkName(text, value);
    case Field::State: return kiboorganize::StateName(text, value);
    case Field::SkillLevel: case Field::GeneLevel:
        return value ? std::to_string(value) : text.Text("filter.none", "None");
    case Field::Locked: return value ? text.Text("filter.locked", "Locked") : text.Text("filter.unlocked", "Unlocked");
    case Field::TalentLevel: return value ? RomanLevel(value) : text.Text("filter.none", "None");
    case Field::Rating: case Field::Health: case Field::Attack: case Field::Defense:
    case Field::Critical: case Field::Break: case Field::Overlimit:
        return value >= 1 && value <= 9 ? kiboorganize::grades[value - 1] : unknown();
    case Field::Speed: {
        const auto hundredths = value % 100;
        return std::to_string(value / 100) + (hundredths == 0 ? "" : (hundredths < 10 ? ".0" : ".") +
               std::to_string(hundredths)) + "%";
    }
    case Field::Recommended: case Field::Mutates: case Field::Battle: case Field::Evolves: case Field::Catchable: case Field::FreeWork:
    case Field::Mount: case Field::Fed: case Field::Protected: case Field::Hero: case Field::Roulette:
    case Field::Display: case Field::Paused: case Field::Hungry:
        return value ? text.Text("filter.yes", "Yes") : text.Text("filter.no", "No");
    case Field::HomeSize: case Field::BattleTag: case Field::DuelTag: case Field::GeneElement: case Field::FlashGene:
    case Field::Gene: case Field::GeneType: case Field::Innate: case Field::Skill: case Field::Talent:
    case Field::TalentGroup: case Field::Feature: case Field::Skin: case Field::Family: case Field::CatchItem: {
        if (!value) return f == Field::CatchItem || f == Field::Feature ? text.Text("filter.no-record", "Not recorded")
                                                                       : text.Text("filter.none", "None");
        const auto names = model.names.find(f == Field::Innate ? Field::Gene : f);
        return names != model.names.end() ? label(names->second) : unknown() + " #" + std::to_string(value);
    }
    default: return std::to_string(value);
    }
}

std::string RaceText(Context& c, const Model& model, const std::string& key) {
    std::string result;
    for (const auto& part : SplitRace(key)) {
        int id{};
        const auto parsed = std::from_chars(part.data(), part.data() + part.size(), id);
        if (parsed.ec != std::errc{} || parsed.ptr != part.data() + part.size()) return c.text.Text("filter.unknown", "Unknown");
        const auto found = model.raceNames.find(id);
        if (!result.empty()) result += " · ";
        result += found == model.raceNames.end() ? "#" + part : found->second;
    }
    return result;
}

std::string ValueList(Context& c, const Model& model, Field f, std::span<const int> values, std::size_t limit = SIZE_MAX) {
    std::string result;
    for (std::size_t i{}; i < std::min(limit, values.size()); ++i) {
        if (i) result += " / ";
        result += ValueLabel(c, model, f, values[i]);
    }
    if (values.size() <= limit) return result;
    const auto count = std::to_string(values.size());
    const std::string_view args[]{result, count};
    return c.text.Format("filter.more-picked", "{0} ({1} total)", args);
}

std::string WithName(Context& c, const std::string& label, const std::string& detail) {
    const std::string_view args[]{label, detail};
    return c.text.Format("filter.chosen", "{0} · {1}", args);
}

std::string PetName(Context& c, const PetInfo& pet) {
    if (pet.nickname.empty()) return pet.name;
    const std::string_view args[]{pet.nickname, pet.name};
    return c.text.Format("filter.name", "{0} ({1})", args);
}

std::string IndividualSummary(Context& c, const Model& model, const PetInfo& pet) {
    const auto& facts = pet.traits;
    auto result = ValueLabel(c, model, Field::Form, facts.value(Field::Form));
    if (facts.value(Field::AltVariant) > 0) result += " · " + ValueLabel(c, model, Field::AltVariant, facts.value(Field::AltVariant));
    if (facts.value(Field::StarColor) > 0) result += " · " + ValueLabel(c, model, Field::StarColor, facts.value(Field::StarColor));
    if (facts.value(Field::FlashGene) > 0) result += " · " + ValueLabel(c, model, Field::FlashGene, facts.value(Field::FlashGene));
    if (facts.value(Field::Locked) == 1) result += " · " + ValueLabel(c, model, Field::Locked, 1);
    if (facts.value(Field::Rating) > 0) result += " · " + ValueLabel(c, model, Field::Rating, facts.value(Field::Rating));
    if (facts.value(Field::Score) > 0) result += " " + std::to_string(facts.value(Field::Score));
    if (facts.value(Field::Speed) > 0)
        result += " · " + c.text.Text("filter.speed", "Speed") + " " + ValueLabel(c, model, Field::Speed, facts.value(Field::Speed));
    return result;
}

void DrawDetails(Context& c, const CabbirdUiServiceV1* ui, const Model& model, const PetInfo& pet) {
    const auto wrap = ui->text_wrapped ? ui->text_wrapped : ui->text;
    bool open = c.detailPet == pet.guid;
    const auto caption = open ? c.text.Text("filter.less", "Hide details") : c.text.Text("filter.more", "Details");
    if (ui->button(ui->user, StringView(caption + "###detail-" + std::to_string(pet.guid)), 0, 0)) {
        open = !open;
        c.detailPet = open ? pet.guid : 0;
    }
    if (!open) return;
    const auto& facts = pet.traits;
    for (const auto group : {std::initializer_list<Field>{Field::Health, Field::Attack, Field::Defense},
             {Field::Break, Field::Critical, Field::Overlimit}, {Field::Fed, Field::Feature, Field::Skin},
             {Field::Family, Field::Tier, Field::Evolves}, {Field::Favor, Field::SoulStage, Field::SoulNode},
             {Field::HomeSize, Field::Recommended},
             {Field::State, Field::Work, Field::FreeWork}, {Field::Paused, Field::Hungry, Field::Satiety},
             {Field::Hero, Field::Display, Field::Protected},
             {Field::Mount, Field::Speed, Field::Roulette}, {Field::CatchItem, Field::CatchLevel},
             {Field::Catchable, Field::Mutates, Field::Battle}, {Field::BattleTag, Field::DuelTag},
             {Field::Talent}, {Field::FlashGene}, {Field::Gene}, {Field::GeneQuality, Field::GeneLevel},
             {Field::GeneType}, {Field::GeneElement}, {Field::Innate}, {Field::Skill}, {Field::SkillLevel}}) {
        std::string line;
        for (const auto f : group) {
            if (f == Field::Speed && facts.value(Field::Mount) != 1) continue;
            if (!line.empty()) line += "   ";
            line += FieldName(c.text, f) + " " + ValueList(c, model, f, facts.values(f));
        }
        wrap(ui->user, StringView(line));
    }
}

std::vector<int>& Choices(Settings& s, Field f) {
    switch (f) {
    case Field::Home: return s.srcBoxes;
    case Field::Element: return s.filterElements;
    case Field::Species: return s.filterPets;
    case Field::Stage: return s.filterRanks;
    case Field::Labor: return s.filterLabors;
    case Field::LevelBand: return s.lvBands;
    default: return s.filters.selected[f];
    }
}

std::size_t ChoiceCount(const Settings& s, Field f) {
    switch (f) {
    case Field::Home: return s.srcBoxes.size();
    case Field::Element: return s.filterElements.size();
    case Field::Species: return s.filterPets.size();
    case Field::Race: return s.filterRaceKeys.size();
    case Field::Stage: return s.filterRanks.size();
    case Field::Labor: return s.filterLabors.size();
    case Field::LevelBand: return s.lvBands.size();
    default: {
        const auto it = s.filters.selected.find(f);
        return it != s.filters.selected.end() ? it->second.size() : 0;
    }
    }
}

void DrawField(Context& c, const CabbirdUiServiceV1* ui, const Model& model, Settings& s, Field f) {
    const auto tag = [](const std::string& label, int n) { return label + " (" + std::to_string(n) + ")"; };
    if (f == Field::Race) {
        std::map<std::string, int> counts;
        for (const auto& key : s.filterRaceKeys) counts.emplace(key, 0);
        for (const auto& pet : model.pets) if (PassesFilters(pet, s, Id(f))) ++counts[pet.raceName];
        std::vector<std::string> keys, labels;
        for (const auto& [key, count] : counts) { keys.push_back(key); labels.push_back(tag(RaceText(c, model, key), count)); }
        DrawOptions(c, ui, Key(f), keys, labels, s.filterRaceKeys);
        return;
    }
    auto& chosen = Choices(s, f);
    auto options = s;
    if (f == Field::Species) options.search.clear();
    std::map<int, int> counts;
    for (const auto value : chosen) counts.emplace(value, 0);
    if (f == Field::Home) for (const auto& box : model.boxes) counts.emplace(box.id, 0);
    if (f == Field::LevelBand) for (int i{}; i < 4; ++i) counts.emplace(i, 0);
    if (f == Field::Labor) for (const int id : {1, 2, 3, 4, 5, 6, 7, 9, 11}) counts.emplace(id, 0);
    for (const auto& pet : model.pets) {
        if (!PassesFilters(pet, options, Id(f))) continue;
        switch (f) {
        case Field::Home: ++counts[pet.box]; break;
        case Field::Element:
            for (const auto id : pet.elements) ++counts[id];
            if (pet.elements.empty()) ++counts[pet.element];
            break;
        case Field::Species: ++counts[pet.petId]; break;
        case Field::FlashGene:
            if (const int id = pet.traits.value(f); id > 0) ++counts[id];
            break;
        case Field::Stage: ++counts[pet.rank]; break;
        case Field::Labor:
            for (const auto& [id, grade] : pet.laborGrade) if (grade >= s.filters.minLabor) ++counts[id];
            break;
        case Field::LevelBand:
            if (pet.lv > 0) ++counts[std::min(3, (pet.lv - 1) / 10)];
            break;
        default:
            for (const auto value : pet.traits.values(f))
                if (s.filters.related(pet.traits, f, value, Id(f))) ++counts[value];
        }
    }
    std::vector<int> keys;
    std::vector<std::string> labels;
    std::map<std::string, int> frequencies;
    for (const auto& [value, count] : counts) {
        keys.push_back(value);
        auto name = ValueLabel(c, model, f, value);
        if (f == Field::Form && (value == 1 || value == 2 || value == 4)) {
            const std::string_view args[]{name};
            name = c.text.Format("filter.exact", "Only {0}", args);
        } else if (f == Field::Mark && value > 0) {
            const std::string_view args[]{name};
            name = c.text.Format("filter.includes", "Includes {0}", args);
        }
        ++frequencies[name];
        labels.push_back(std::move(name));
    }
    for (std::size_t i{}; i < keys.size(); ++i) {
        auto& name = labels[i];
        if (frequencies.at(name) > 1) name += " #" + std::to_string(keys[i]);
        name = tag(name, counts.at(keys[i]));
    }
    const auto before = chosen;
    DrawOptions(c, ui, Key(f), keys, labels, chosen, &s.filters, f, f == Field::Species ? &model : nullptr);
    if (f == Field::Species && chosen != before) s.search.clear();
    if (f >= Field::Form && chosen.empty()) s.filters.selected.erase(f);
}

void DrawLimits(Context& c, const CabbirdUiServiceV1* ui, Settings& s) {
    auto& f = s.filters;
    const auto wrap = ui->text_wrapped ? ui->text_wrapped : ui->text;
    const auto number = [&](const std::string& label, int& input) {
        auto value = static_cast<std::uint32_t>(input);
        if (ui->set_next_item_width) ui->set_next_item_width(ui->user, 108);
        if (ui->input_uint32 && ui->input_uint32(ui->user, StringView(label), &value, 0, 0) && value <= INT32_MAX)
            input = static_cast<int>(value);
    };
    const auto pair = [&](int& low, int& high, const std::string& lo, const std::string& hi) {
        number(lo, low);
        if (ui->same_line) ui->same_line(ui->user, 0, 8);
        number(hi, high);
        if (high && high < low) wrap(ui->user, StringView(c.text.Text("filter.bounds", "Minimum exceeds maximum")));
    };
    if (c.filterPage == 0) {
        pair(f.minLevel, f.maxLevel, c.text.Text("filter.min-level", "Min. level"), c.text.Text("filter.max-level", "Max. level"));
    } else if (c.filterPage == 2) {
        number(c.text.Text("filter.min-labor", "Min. score per chosen labor"), f.minLabor);
    } else if (c.filterPage == 3) {
        if (ui->combo) {
            const auto any = c.text.Text("filter.unlimited", "Any");
            std::array<CabbirdStringViewV1, 10> labels{StringView(any)};
            for (std::size_t i = 1; i < labels.size(); ++i) labels[i] = StringView(kiboorganize::grades[i - 1]);
            auto rank = static_cast<std::size_t>(f.minGrade);
            if (ui->combo(ui->user, StringView(c.text.Text("filter.threshold", "Minimum aptitude")),
                          labels.data(), labels.size(), &rank)) f.minGrade = static_cast<int>(rank);
            if (f.minGrade) {
                const std::array<CabbirdStringViewV1, 6> counts{StringView("1"), StringView("2"), StringView("3"),
                                                               StringView("4"), StringView("5"), StringView("6")};
                auto count = static_cast<std::size_t>(f.dimensions - 1);
                if (ui->combo(ui->user, StringView(c.text.Text("filter.dimensions", "Required stats")),
                              counts.data(), counts.size(), &count)) f.dimensions = static_cast<int>(count + 1);
            }
        }
        pair(f.minScore, f.maxScore, c.text.Text("filter.min-score", "Min. score"), c.text.Text("filter.max-score", "Max. score"));
    } else if (c.filterPage == 6 && ui->input_double) {
        auto value = static_cast<double>(f.minSpeed) / 100;
        if (ui->set_next_item_width) ui->set_next_item_width(ui->user, 110);
        if (ui->input_double(ui->user, StringView(c.text.Text("filter.min-speed", "Min. mount speed factor (%)")),
                             &value, 0, 0) && std::isfinite(value) && value >= 0 && value <= INT32_MAX / 100.0)
            f.minSpeed = static_cast<int>(std::lround(value * 100));
    } else return;
    if (ui->same_line) ui->same_line(ui->user, 0, 6);
    wrap(ui->user, StringView(c.text.Text("filter.zero", "0 means no limit")));
}

void DrawFilterPages(Context& c, const CabbirdUiServiceV1* ui, const Model& model, Settings& s) {
    const std::array pages{
        c.text.Text("filter.basic", "Basics"), c.text.Text("filter.looks", "Appearance"),
        c.text.Text("filter.jobs", "Talents & labor"), c.text.Text("filter.stats", "Aptitudes"),
        c.text.Text("filter.factors", "Factors & skills"), c.text.Text("filter.state", "Status"),
        c.text.Text("filter.origin", "Capture & mounts")
    };
    const std::array<std::initializer_list<Field>, 7> fields{{
        {Field::Home, Field::Element, Field::RaceTag, Field::Race, Field::Stage, Field::LevelBand,
         Field::Family, Field::Tier, Field::Evolves, Field::BattleTag, Field::DuelTag},
        {Field::Mark, Field::Form, Field::AltVariant, Field::StarColor, Field::Feature, Field::Skin},
        {Field::TalentGroup, Field::Talent, Field::TalentLevel, Field::TalentLabor,
         Field::TalentCount, Field::Labor, Field::LaborCount, Field::HomeSize, Field::Recommended},
        {Field::Rating, Field::Health, Field::Attack, Field::Defense, Field::Break, Field::Critical, Field::Overlimit, Field::Fed},
        {Field::Gene, Field::GeneQuality, Field::Innate, Field::GeneType, Field::GeneElement, Field::GeneLevel,
         Field::GeneCount, Field::Skill, Field::SkillLevel, Field::Mutates},
        {Field::State, Field::Locked, Field::Protected, Field::Hero, Field::Display, Field::Work, Field::FreeWork,
         Field::Paused, Field::Hungry, Field::Satiety, Field::Favor, Field::SoulStage, Field::SoulNode, Field::Battle},
        {Field::CatchItem, Field::CatchLevel, Field::Catchable, Field::Mount, Field::Roulette, Field::Speed}
    }};
    const auto& f = s.filters;
    const bool limits[]{f.minLevel || f.maxLevel, false, f.minLabor != 0, f.minGrade || f.minScore || f.maxScore,
                        false, false, f.minSpeed != 0};
    for (std::size_t i{}; i < pages.size(); ++i) {
        if (i && ui->same_line) ui->same_line(ui->user, 0, 6);
        const auto count = std::ranges::count_if(fields[i], [&](Field key) { return ChoiceCount(s, key) != 0; }) + limits[i];
        const auto badge = count ? " (" + std::to_string(count) + ")" : "";
        const auto label = pages[i] + badge + "###org-group-" + std::to_string(i);
        if (ChoiceButton(ui, label, static_cast<int>(i) == c.filterPage)) {
            c.filterPage = static_cast<int>(i);
            c.openSections.clear();
            c.optionSearch.clear();
        }
    }
    if (ui->separator) ui->separator(ui->user);
    bool first = true;
    for (const auto field : fields[c.filterPage]) {
        if (!first && ui->same_line) ui->same_line(ui->user, 0, 6);
        first = false;
        ToggleSection(c, ui, Key(field), FieldName(c.text, field), ChoiceCount(s, field));
    }
    DrawLimits(c, ui, s);
    for (const auto field : fields[c.filterPage]) if (c.openSections.contains(Key(field))) {
        DrawField(c, ui, model, s, field);
        break;
    }
}

void ClearFilters(Context& c, Settings& s) {
    s.search.clear();
    s.srcBoxes.clear();
    s.filterElements.clear();
    s.filterPets.clear();
    s.filterRaceKeys.clear();
    s.filterRanks.clear();
    s.filterLabors.clear();
    s.lvBands.clear();
    s.filters = {};
    c.openSections.clear();
    c.sectionPage.clear();
    c.optionSearch.clear();
}

// Keep the result list close to the controls even on narrow windows. A longer
// combination can be expanded without visiting each category separately.
void DrawAppliedFilters(Context& c, const CabbirdUiServiceV1* ui, const Model& model, const Settings& s) {
    const auto wrap = ui->text_wrapped ? ui->text_wrapped : ui->text;
    if (!s.filterPets.empty())
        wrap(ui->user, StringView(WithName(c, c.text.Text("table.species", "Species"),
                                         ValueList(c, model, Field::Species, s.filterPets, 3))));
    if (c.filtersOpen || c.openSections.contains("pet") || c.openSections.contains(Key(Field::FlashGene))) return;
    std::vector<std::string> items;
    const auto& limits = s.filters;
    const auto append = [&](Field f, std::span<const int> picked) {
        if (picked.empty()) return;
        auto label = FieldName(c.text, f);
        if (picked.size() > 1 && kiboorganize::Multiple(f))
            label += " (" + (limits.all(f) ? c.text.Text("filter.all", "All selected")
                                           : c.text.Text("filter.any", "Any selected")) + ")";
        items.push_back(WithName(c, label, ValueList(c, model, f, picked, 3)));
    };
    append(Field::Home, s.srcBoxes);
    append(Field::Element, s.filterElements);
    append(Field::Stage, s.filterRanks);
    append(Field::LevelBand, s.lvBands);
    append(Field::Labor, s.filterLabors);
    if (!s.filterRaceKeys.empty()) {
        std::string races;
        for (const auto& key : s.filterRaceKeys) {
            if (!races.empty()) races += " / ";
            races += RaceText(c, model, key);
        }
        items.push_back(WithName(c, FieldName(c.text, Field::Race), races));
    }
    for (const auto& [field, values] : limits.selected) append(field, values);
    const auto range = [&](Field f, int low, int high) {
        if (!low && !high) return;
        const auto from = low ? ValueLabel(c, model, f, low) : std::string{};
        const auto to = high ? ValueLabel(c, model, f, high) : std::string{};
        const auto value = low && high ? from + " – " + to : (low ? "≥ " + from : "≤ " + to);
        items.push_back(WithName(c, FieldName(c.text, f), value));
    };
    if (limits.minLevel) items.push_back(WithName(c, c.text.Text("filter.min-level", "Min. level"), std::to_string(limits.minLevel)));
    if (limits.maxLevel) items.push_back(WithName(c, c.text.Text("filter.max-level", "Max. level"), std::to_string(limits.maxLevel)));
    if (limits.minLabor) items.push_back(WithName(c, c.text.Text("filter.min-labor", "Min. score per chosen labor"),
                                                std::to_string(limits.minLabor)));
    range(Field::Score, limits.minScore, limits.maxScore);
    range(Field::Speed, limits.minSpeed, 0);
    if (limits.minGrade) {
        const auto count = std::to_string(limits.dimensions);
        const std::string_view args[]{count, kiboorganize::grades[limits.minGrade - 1]};
        items.push_back(c.text.Format("filter.aptitude-count", "{0} or more aptitudes at {1} or higher", args));
    }
    if (items.empty()) return;
    if (items.size() > 2) {
        const auto count = std::to_string(items.size());
        const std::string_view args[]{count};
        if (!ToggleSection(c, ui, "review", c.text.Format("filter.picked", "{0} filters active", args), 0))
            items.resize(2);
    }
    for (const auto& item : items) wrap(ui->user, StringView(item));
}

void DrawScanStatus(Context& c, const CabbirdUiServiceV1* ui, bool noModel) {
    const auto wrap = ui->text_wrapped ? ui->text_wrapped : ui->text;
    if (const auto total = c.scanSize.load()) {
        const auto done = std::to_string(c.scanned.load()), size = std::to_string(total);
        const std::string_view args[]{done, size};
        wrap(ui->user, StringView(c.text.Format("org.checking", "Checking Kibo {0}/{1}", args)));
    } else if (noModel) wrap(ui->user, StringView(c.text.Text("org.no-pets", "The kibo cannot be read yet")));
}

void DrawOrganizePage(Context& c, const CabbirdUiServiceV1* ui, const Model* model, Settings& settings) {
    const auto wrap = ui->text_wrapped ? ui->text_wrapped : ui->text;
    if (!model) {
        DrawScanStatus(c, ui, true);
        return;
    }
    const auto before = settings;
    const bool editedName = SearchBox(c, ui, c.text.Text("org.search", "Name, nickname or ID (comma-separated)"),
                                      settings.search, "main");
    const bool speciesWasOpen = c.openSections.contains("pet");
    const bool chooseSpecies = ToggleSection(c, ui, "pet", FieldName(c.text, Field::Species), settings.filterPets.size());
    if (chooseSpecies && (!speciesWasOpen || editedName)) {
        c.filtersOpen = false;
        c.optionSearch = settings.search;
        c.sectionPage["pet"] = 0;
    }
    if (ui->same_line) ui->same_line(ui->user, 0, 6);
    if (ToggleSection(c, ui, Key(Field::FlashGene), FieldName(c.text, Field::FlashGene),
                      ChoiceCount(settings, Field::FlashGene))) c.filtersOpen = false;
    const auto boxName = [&](int id) { return ValueLabel(c, *model, Field::Home, id); };
    const auto raceText = [&](const std::string& key) { return RaceText(c, *model, key); };
    const auto stageName = [&](int id) { return ValueLabel(c, *model, Field::Stage, id); };
    const std::string fields[]{c.text.Text("sort.name", "Name"), c.text.Text("table.element", "Element"),
        c.text.Text("table.race", "Race"), c.text.Text("sort.lv", "Level"), c.text.Text("table.stage", "Stage"),
        c.text.Text("table.box", "Home"), c.text.Text("table.id", "No.")};
    if (settings.sortField < 0 || settings.sortField >= static_cast<int>(std::size(fields))) settings.sortField = 0;
    std::string order = fields[settings.sortField];
    if (!settings.sortLabors.empty()) order = c.text.Text("sort.labor", "Labor sort");
    const auto direction = settings.sortLabors.empty()
        ? (settings.sortAsc ? c.text.Text("sort.asc", "Ascending") : c.text.Text("sort.desc", "Descending"))
        : (settings.sortAsc ? c.text.Text("sort.high", "Highest first") : c.text.Text("sort.low", "Lowest first"));
    const std::string_view sortArgs[]{order, direction};
    const auto filtersLabel = c.filtersOpen ? c.text.Text("org.hide-filters", "Hide filters and sorting")
        : c.text.Format("org.filters", "Filter and sort · {0} · {1}", sortArgs);
    if (ui->same_line) ui->same_line(ui->user, 0, 6);
    if (ui->button(ui->user, StringView(filtersLabel + "###org-filters"), 0, 0)) {
        c.filtersOpen = !c.filtersOpen;
        c.openSections.clear();
        c.optionSearch.clear();
    }
    const auto& extra = settings.filters;
    const auto active = extra.selected.size() + !settings.srcBoxes.empty() + !settings.filterElements.empty() +
        !settings.filterPets.empty() + !settings.filterRaceKeys.empty() + !settings.filterRanks.empty() +
        !settings.filterLabors.empty() + !settings.lvBands.empty() + (extra.minLabor != 0) + (extra.minLevel || extra.maxLevel) +
        (extra.minScore || extra.maxScore) + (extra.minGrade != 0) + (extra.minSpeed != 0);
    if (active || !settings.search.empty() || !extra.matchAll.empty()) {
        if (ui->same_line) ui->same_line(ui->user, 0, 6);
        if (ui->button(ui->user, StringView(c.text.Text("org.reset", "Clear filters")), 0, 0)) ClearFilters(c, settings);
    }
    if (c.openSections.contains("pet")) DrawField(c, ui, *model, settings, Field::Species);
    if (c.openSections.contains(Key(Field::FlashGene))) DrawField(c, ui, *model, settings, Field::FlashGene);
    if (c.filtersOpen) {
        DrawFilterPages(c, ui, *model, settings);
        if (ui->separator) ui->separator(ui->user);
        if (ui->combo) {
            std::array<CabbirdStringViewV1, std::size(fields)> labels{};
            for (std::size_t i = 0; i < labels.size(); ++i) labels[i] = StringView(fields[i]);
            auto chosen = static_cast<std::size_t>(settings.sortField);
            if (ui->combo(ui->user, StringView(c.text.Text("sort.by", "Sort") + "##org-sort"),
                          labels.data(), labels.size(), &chosen)) settings.sortField = static_cast<int>(chosen);
        } else {
            const auto label = c.text.Text("sort.by", "Sort") + " · " + fields[settings.sortField] + "##org-sort";
            if (ui->button(ui->user, StringView(label), 0, 0)) settings.sortField = (settings.sortField + 1) % 7;
        }
        if (ui->same_line) ui->same_line(ui->user, 0, 6);
        if (ui->button(ui->user, StringView(direction + "##org-dir"), 0, 0)) settings.sortAsc = settings.sortAsc ? 0 : 1;
        if (ui->same_line) ui->same_line(ui->user, 0, 8);
        const std::vector<int> laborValues{1, 2, 3, 4, 5, 6, 7, 9, 11};
        std::vector<std::string> sortLaborLabels;
        for (const int id : laborValues) {
            const auto found = model->laborMax.find(id);
            const auto grade = found == model->laborMax.end() ? 0 : found->second;
            sortLaborLabels.push_back(LaborName(c.text, id) + " (" + std::to_string(grade) + ")");
        }
        DrawSection(c, ui, "sortlabor", c.text.Text("sort.labor", "Labor sort"),
                    laborValues, sortLaborLabels, settings.sortLabors);
    }
    DrawAppliedFilters(c, ui, *model, settings);
    if (settings != before) {
        c.resultsPage = 0;
        c.detailPet = 0;
        InvalidatePlan(c);
    }
    if (model->pets.empty()) {
        wrap(ui->user, StringView(c.text.Text("filter.no-pets", "No Kibo in the storage homes")));
        return;
    }
    const auto list = SortedPets(*model, settings);
    if (list.empty()) {
        wrap(ui->user, StringView(c.text.Text("org.no-match", "No matching Kibo. Clear or change the filters.")));
        return;
    }
    std::size_t selected{};
    {
        std::lock_guard lock(c.selectedLock);
        for (const auto* pet : list) if (c.selected.contains(pet->guid)) ++selected;
    }
    const auto count = std::to_string(list.size()), chosen = std::to_string(selected);
    const std::string_view args[]{count, chosen};
    wrap(ui->user, StringView(c.text.Format("org.matches", "{0} matches · {1} selected across pages", args)));
    if (ui->button(ui->user, StringView(c.text.Text("org.select-all", "Select all matches") + "##org-all"), 0, 0)) {
        InvalidatePlan(c);
        std::lock_guard lock(c.selectedLock);
        c.selected.clear();
        for (const auto* pet : list) c.selected.insert(pet->guid);
        selected = list.size();
    }
    if (ui->same_line) ui->same_line(ui->user, 0, 8);
    if (ui->button(ui->user, StringView(c.text.Text("org.select-none", "Deselect") + "##org-none"), 0, 0)) {
        InvalidatePlan(c);
        std::lock_guard lock(c.selectedLock);
        c.selected.clear();
        selected = 0;
    }
    if (selected) {
        if (ui->same_line) ui->same_line(ui->user, 0, 8);
        if (ui->button(ui->user, StringView(c.text.Text("org.choose-home", "Choose destination") + "##org-go"), 0, 0)) {
            c.chooseHome = true;
            c.openSections = {"fmoveto"};
            c.optionSearch.clear();
        }
    }
    constexpr std::size_t perPage = 12;
    if (DrawPageControls(ui, c.text, list.size(), perPage, c.resultsPage)) return;
    const auto first = c.resultsPage * perPage, end = std::min(first + perPage, list.size());
    float width{}, height{}, pixels{}, em{};
    if (ui->get_window_size) ui->get_window_size(ui->user, &width, &height);
    if (ui->overlay_measure_text) ui->overlay_measure_text(ui->user, StringView("M"), 0, &pixels, &em);
    const bool table = width >= 90 * (em > 0 ? em : 14.0f) + 64 && ui->begin_table && ui->table_next_row &&
                       ui->table_next_column && ui->end_table;
    // The narrow layout already stacks each pet. Use one vertical scroller for
    // either layout so the page and selection controls stay within reach.
    const bool child = ui->begin_child && ui->end_child;
    const bool visible = !child || cabbird::plugins::BeginResponsiveList(ui, "kibo-organize-results", 1);
    struct EndList final {
        const CabbirdUiServiceV1* ui;
        ~EndList() { if (ui) ui->end_child(ui->user); }
    } endList{child ? ui : nullptr};
    if (!visible) return;
    if (table && !ui->begin_table(ui->user, StringView("kibo-organize-filter"), 9, 0, 0, 0)) return;
    struct EndTable final {
        const CabbirdUiServiceV1* ui;
        ~EndTable() { if (ui) ui->end_table(ui->user); }
    } endTable{table ? ui : nullptr};
    const auto cell = [&](const std::string& value) {
        ui->table_next_column(ui->user);
        wrap(ui->user, StringView(value));
    };
    const auto labor = c.text.Text("table.labor", "Labor"), talent = c.text.Text("table.talent", "Talent");
    if (table) {
        ui->table_next_row(ui->user);
        for (const auto& label : {c.text.Text("table.name", "Name"), c.text.Text("table.box", "Home"),
                                 c.text.Text("table.element", "Element"), c.text.Text("table.race", "Race"),
                                 c.text.Text("sort.lv", "Level"), c.text.Text("table.stage", "Stage"), labor, talent,
                                 c.text.Text("table.id", "No.")}) cell(label);
    }
    for (auto index = first; index < end; ++index) {
        const auto& pet = *list[index];
        if (table) {
            ui->table_next_row(ui->user);
            ui->table_next_column(ui->user);
        } else if (ui->separator) ui->separator(ui->user);
        int checked{};
        { std::lock_guard lock(c.selectedLock); checked = c.selected.contains(pet.guid); }
        const auto checkbox = ui->checkbox_square ? ui->checkbox_square : ui->checkbox;
        if (checkbox(ui->user, StringView("##sel" + std::to_string(pet.guid)), &checked)) {
            InvalidatePlan(c);
            std::lock_guard lock(c.selectedLock);
            if (checked) c.selected.insert(pet.guid); else c.selected.erase(pet.guid);
        }
        if (ui->same_line) ui->same_line(ui->user, 0, 6);
        const auto box = boxName(pet.box), slot = std::to_string(pet.slot);
        const std::string_view where[]{box, slot};
        const auto home = c.text.Format("org.slot", "{0} · slot {1}", where);
        const auto race = raceText(pet.raceName), stage = stageName(pet.rank);
        const auto id = std::to_string(pet.petId), level = std::to_string(pet.lv);
        const auto displayName = PetName(c, pet);
        const auto summary = IndividualSummary(c, *model, pet);
        if (table) {
            wrap(ui->user, StringView(displayName));
            wrap(ui->user, StringView(summary));
            DrawDetails(c, ui, *model, pet);
            cell(home);
            cell(pet.elementName);
            cell(race);
            cell(level);
            cell(stage);
            cell(pet.laborText.empty() ? "-" : pet.laborText);
            cell(pet.talentText.empty() ? "-" : pet.talentText);
            cell(id);
        } else {
            const std::string_view title[]{displayName, level, id};
            wrap(ui->user, StringView(c.text.Format("org.identity", "{0} · Lv.{1} · #{2}", title)));
            wrap(ui->user, StringView(summary));
            wrap(ui->user, StringView(home));
            wrap(ui->user, StringView(pet.elementName + " · " + race + " · " + stage));
            if (!pet.laborText.empty()) wrap(ui->user, StringView(labor + " · " + pet.laborText));
            if (!pet.talentText.empty()) wrap(ui->user, StringView(talent + " · " + pet.talentText));
            DrawDetails(c, ui, *model, pet);
        }
    }
}

void DrawTransfer(Context& c, const CabbirdUiServiceV1* ui, const Model* model, Settings& settings) {
    const auto wrap = ui->text_wrapped ? ui->text_wrapped : ui->text;
    if (!model) {
        DrawScanStatus(c, ui, true);
        return;
    }
    std::set<std::uint64_t> selected;
    { std::lock_guard lock(c.selectedLock); selected = c.selected; }
    const auto totalSelected = selected.size();
    std::set<std::uint64_t> matches;
    for (const auto& pet : model->pets)
        if (selected.contains(pet.guid) && PassesFilters(pet, settings, -1)) matches.insert(pet.guid);
    const auto count = std::to_string(matches.size());
    const std::string_view args[]{count};
    if (matches.empty()) wrap(ui->user, StringView(c.text.Text("org.pick", "Select Kibo on the first tab")));
    else wrap(ui->user, StringView(c.text.Format("org.selected", "{0} selected for this move", args)));
    if (totalSelected > matches.size()) {
        const auto number = std::to_string(totalSelected - matches.size());
        const std::string_view skipped[]{number};
        wrap(ui->user, StringView(c.text.Format("org.hidden", "{0} selected outside the results will not move", skipped)));
    }
    std::vector<int> ids;
    std::vector<std::string> labels;
    std::string targets;
    for (const auto& box : model->boxes) {
        ids.push_back(box.id);
        const auto filled = std::to_string(box.count), capacity = std::to_string(kiboorganize::SlotsPerBox);
        const std::string_view values[]{box.name, filled, capacity};
        labels.push_back(c.text.Format("org.capacity", "{0} ({1}/{2})", values));
    }
    const auto before = settings.boxTos;
    DrawSection(c, ui, "fmoveto", c.text.Text("org.to", "Target home"), ids, labels, settings.boxTos);
    if (before != settings.boxTos) InvalidatePlan(c);
    bool missingTarget{};
    for (const auto box : settings.boxTos) {
        const auto it = std::find(ids.begin(), ids.end(), box);
        if (it == ids.end()) { missingTarget = true; continue; }
        if (!targets.empty()) targets += " · ";
        targets += labels[static_cast<std::size_t>(it - ids.begin())];
    }
    if (!targets.empty()) wrap(ui->user, StringView(targets));
    float delay = static_cast<float>(settings.moveDelay);
    if (ui->slider_float(ui->user, StringView(c.text.Text("org.delay", "Delay between moves (s)")), &delay, 0, 10))
        settings.moveDelay = delay;
    const auto send = [&](Command command) {
        auto request = std::make_shared<Request>();
        request->command = command;
        request->owner = model->owner;
        if (command != Command::Clear) {
            if (c.moving.load() || c.request.load()) return;
            request->settings = settings;
            request->selected = matches;
        }
        c.request.store(std::move(request));
    };
    const auto pending = c.request.load();
    const bool busy = c.moving.load() || pending;
    if (missingTarget)
        wrap(ui->user, StringView(c.text.Text("org.missing", "A saved destination is missing. Reselect the target homes.")));
    const bool canMove = !busy && !matches.empty() && !targets.empty() && !missingTarget;
    const auto action = [&](std::string label, bool enabled) {
        if (ui->button_enabled) return ui->button_enabled(ui->user, StringView(label), 0, 0, enabled) != 0;
        return ui->button(ui->user, StringView(label), 0, 0) && enabled;
    };
    if (action(c.text.Text("org.preview", "Preview plan") + "##org-prev-sel", canMove)) send(Command::Preview);
    if (ui->same_line) ui->same_line(ui->user, 0, 8);
    if (action(c.text.Text("org.move-selected", "Move selected") + "##org-move-sel", canMove))
        send(Command::MoveSelected);
    if (ui->same_line) ui->same_line(ui->user, 0, 8);
    const auto clearLabel = c.moving.load() ? c.text.Text("org.stop", "Stop moving") :
        (pending ? c.text.Text("org.cancel", "Cancel") : c.text.Text("org.clear", "Clear plan"));
    if (action(clearLabel + "##org-clear-f", true)) send(Command::Clear);
    if (pending && pending->command != Command::Clear) DrawScanStatus(c, ui, false);
    if (!matches.empty() && targets.empty() && !missingTarget)
        wrap(ui->user, StringView(c.text.Text("org.plan.choose", "Choose a target home")));
    const int total = c.moveTotal.load(), confirmed = c.moveConfirmed.load(), failed = c.moveFailed.load();
    if (total > 0) {
        const std::string confirmedText = std::to_string(confirmed), totalText = std::to_string(total), failedText = std::to_string(failed);
        const std::string_view progress[]{confirmedText, totalText, failedText};
        wrap(ui->user, StringView(c.text.Format("org.progress", "confirmed {0}/{1}, failed {2}", progress)));
    }
    DrawPlanLines(c, ui);
}

void DrawPanel(Context& c, const CabbirdUiServiceV1* ui, const Model* model, Settings& settings) {
    const auto before = settings;
    if (ui->begin_tab_bar && ui->end_tab_bar && ui->begin_tab_item && ui->end_tab_item &&
        ui->begin_tab_bar(ui->user, StringView("kibo-organize.tabs"), 0)) {
        struct EndBar final { const CabbirdUiServiceV1* ui; ~EndBar() { static_cast<void>(ui->end_tab_bar(ui->user)); } } bar{ui};
        const auto tab = [&](std::string label, const char* id, auto&& draw, bool select = false) {
            label += "###" + std::string(id);
            if (ui->begin_tab_item(ui->user, StringView(label), nullptr, select ? CABBIRD_UI_TAB_ITEM_V1_SET_SELECTED : 0, 1)) {
                struct EndItem final { const CabbirdUiServiceV1* ui; ~EndItem() { static_cast<void>(ui->end_tab_item(ui->user)); } } item{ui};
                draw();
            }
        };
        tab(c.text.Text("tab.organize", "Organize"), "kibo-organize.org", [&] { DrawOrganizePage(c, ui, model, settings); });
        tab(c.text.Text("tab.move", "Move Kibo"), "kibo-organize.move", [&] { DrawTransfer(c, ui, model, settings); },
            std::exchange(c.chooseHome, false));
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
            !ui || ui->struct_size < cabbird::plugins::kUiPrefixBytes || !ui->checkbox || !ui->slider_float ||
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
        spec.minimum_width = 310; spec.minimum_height = 280; spec.default_open = 1;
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
        EndScan(c); c.previewed = false;
        c.petTemplates.clear(); c.elementNames.clear(); c.talents.clear(); c.raceNames.clear();
        c.genes.clear(); c.names.clear();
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
                if (!seen || now - seen > 1500) {
                    if (c.scan) EndScan(c);
                    return;
                }
                if (now < c.nextScan) return;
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
    d->version = StringView("1.1.2");
    d->struct_size = sizeof(*d);
    d->api_minor = CABBIRD_PLUGIN_API_V1_MINOR;
    d->on_load = Load;
    d->on_start = Start;
    d->on_stop = Stop;
    d->on_unload = Unload;
    d->on_update = Update;
    d->on_draw = Draw;
    cabbird::plugins::usage::Attach(*d);
    return Ok();
}
