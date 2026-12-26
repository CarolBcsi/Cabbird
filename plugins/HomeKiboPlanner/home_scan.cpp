#include "home_scan.hpp"
#include "home_data.hpp"
#include "home_native.hpp"

#include <algorithm>
#include <set>

namespace home_kibo {
namespace {
using namespace game;

Json ReadPets(Runtime& r, std::set<int>& talents) {
    Json result = Json::array();
    auto* dictionary = Call(r, Pets(r), "GetOwnPetDic",
        "System.Collections.Generic.Dictionary<System.UInt64,Lens.Gameplay.UI.PetData>");
    Require(dictionary != nullptr, "stores");
    // Multiple owned Kibo often share the same home template.
    struct Template { int size{}; std::string products; };
    std::map<int, Template> templates;
    for (auto* pet : r.Items(dictionary, 100000)) {
        const auto id = r.Read<std::int32_t>(pet, "configId", "System.Int32");
        auto [it, inserted] = templates.try_emplace(id);
        if (inserted) {
            if (auto* home = Row(r, "TDPetHomeTalent", id)) {
                it->second.size = r.Value<int>(Call(r, home, "get_sizeType", "System.Int32"));
                it->second.products = IntList(r, Call(r, home, "get_farmProducts", "System.Collections.Generic.List<System.Int32>"));
            }
        }
        Json labor = Json::array(), petTalents = Json::array();
        for (auto* info : r.Items(Call(r, pet, "GetLaborInfoList",
                 "System.Collections.Generic.List<Protocal.Cs.laborInfo>"), 256)) {
            labor.push_back(Json{{"i", r.Value<std::uint32_t>(Call(r, info, "get_laborId", "System.UInt32"))},
                                 {"g", r.Value<std::uint32_t>(Call(r, info, "get_laborGrade", "System.UInt32"))}});
        }
        for (auto* value : r.Items(r.Ref(pet, "talentIds", "System.Collections.Generic.List<System.UInt32>"), 256)) {
            const auto talent = r.Value<std::uint32_t>(value);
            Require(talent <= INT32_MAX, "Kibo talent identifier is invalid");
            if (talent) { talents.insert(static_cast<int>(talent)); petTalents.push_back(talent); }
        }
        result.push_back(Json{
            {"g", std::to_string(r.Read<std::uint64_t>(pet, "guid", "System.UInt64"))},
            {"id", id}, {"n", Text(r, Call(r, pet, "GetPetName", "System.String"))},
            {"lv", r.Read<std::int32_t>(pet, "lv", "System.Int32")},
            {"st", r.Read<std::int32_t>(pet, "workStatus", "@enum32")},
            {"sat", r.Read<std::uint32_t>(pet, "satietyVal", "System.UInt32")},
            {"b", std::to_string(r.Read<std::uint32_t>(pet, "workBuild", "System.UInt32"))},
            {"sz", it->second.size}, {"fp", it->second.products},
            {"l", std::move(labor)}, {"t", std::move(petTalents)}});
    }
    return result;
}

std::map<int, double> AltarShares(Runtime& r, Object* collection) {
    const auto plans = r.Ints(Call(r, collection, "get_planID", "System.Collections.Generic.List<System.Int32>"));
    if (plans.size() != 1) return {};
    auto* plan = Row(r, "TDHomeBuildingCollectionplan", plans.front());
    if (!plan) return {};
    std::map<int, double> shares;
    double total{};
    for (auto id : r.Ints(Call(r, plan, "get_products", "System.Collections.Generic.List<System.Int32>"))) {
        auto* drop = Row(r, "TDHomeDrop", id);
        if (!drop) return {};
        const auto field = [&](const char* name) { return r.Value<int>(Call(r, drop, name, "System.Int32")); };
        const int element = field("get_elementTypeId");
        if (element <= 0) continue;  // The experience drop is not a particle.
        const int period = field("get_dropTime");
        const int amount = field("get_minValue");
        if (period <= 0 || amount != field("get_maxValue")) return {};
        const double rate = static_cast<double>(amount) * field("get_rate") / period;
        total += rate;
        shares[element] += rate;
    }
    if (total <= 0.0) return {};
    for (auto& [element, share] : shares) share /= total;
    return shares;
}

Json ReadBuilds(Runtime& r, Object* store) {
    Json result = Json::array();
    auto* dictionary = Call(r, store, "GetBuildDatas",
        "System.Collections.Generic.Dictionary<System.UInt32,Lens.Gameplay.UI.Home.HomeBuildData>");
    Require(dictionary != nullptr, "stores");
    for (auto* build : r.Items(dictionary, 4096)) {
        const auto id = r.Read<std::uint32_t>(build, "buildId", "System.UInt32");
        Require(id <= INT32_MAX, "Building configuration identifier is invalid");
        const auto occupants = Occupants(r, build);
        auto* production = Row(r, "TDHomeBuildingProduction", static_cast<int>(id));
        auto* facility = production;
        std::vector<int> labors;
        std::map<int, double> shares;
        if (production) {
            labors = r.Ints(Call(r, production, "get_laborType", "System.Collections.Generic.List<System.Int32>"));
        } else if (HasGatherPlacement(static_cast<int>(id)) || id == 130041 || id == 130051) {
            if (auto* collection = Row(r, "TDHomeBuildingHomecollection", static_cast<int>(id))) {
                facility = collection;
                if (id == 130041) shares = AltarShares(r, collection);
                labors.push_back(r.Value<int>(Call(r, collection, "get_laborType", "System.Int32")));
            }
        }
        auto* config = Call(r, build, "GetBuildConfig", "Azur.Gameplay.Table.TDHomeBuilding");
        auto* automatic = r.Ref(build, "auto", AutoData);
        std::array<std::string, 3> crop;
        if (automatic) {
            constexpr std::array<std::string_view, 3> fields{"plantPetGuid", "waterPetGuid", "harvestPetGuid"};
            for (std::size_t i{}; i < crop.size(); ++i)
                crop[i] = std::to_string(r.Read<std::uint64_t>(automatic, fields[i], "System.UInt64"));
        }
        result.push_back(Json{
            {"g", std::to_string(r.Read<std::uint32_t>(build, "guid", "System.UInt32"))},
            {"b", id}, {"blk", r.Read<std::uint32_t>(build, "blockId", "System.UInt32")},
            {"bt", r.Value<std::int32_t>(Call(r, build, "GetBuildType", "Protocal.Cs.WorldMapBuildType"), "Protocal.Cs.WorldMapBuildType")},
            {"n", Name(r, config, "get_name")}, {"p", occupants.assigned}, {"vacant", occupants.vacant},
            {"pg", occupants.direct}, {"spg", occupants.shown},
            {"ap", crop[0]}, {"aw", crop[1]}, {"ah", crop[2]},
            {"ak", Json::array({automatic != nullptr, automatic != nullptr, automatic != nullptr})},
            {"autoProbe", automatic ? "native:truetruetrue" : "nil"},
            {"labors", std::move(labors)}, {"elementShares", std::move(shares)},
            {"ps", facility ? IntList(r, Call(r, facility, "get_petSize", "System.Collections.Generic.List<System.Int32>")) : std::string{}},
            {"pt", production ? r.Value<std::int32_t>(Call(r, production, "get_type", "System.Int32")) : 0},
            {"prod", Json::array()}});
    }
    return result;
}

Json ReadRanches(Runtime& r, Object* store, bool& known) {
    Json result = Json::array();
    auto* dictionary = Call(r, store, "get_HomeRanchDataDic",
        "System.Collections.Generic.Dictionary<System.UInt32,Lens.Gameplay.UI.Home.HomeRanchData>");
    known = dictionary != nullptr;
    if (!known) return result;
    for (auto* ranch : r.Items(dictionary, 4096)) {
        auto slots = RanchSlots(r, ranch);
        Json products = Json::array();
        if (slots) for (const auto& slot : *slots)
            if (slot["pet"] != "0") products.push_back(slot["pet"]);
        result.push_back(Json{{"block", r.Read<std::uint32_t>(ranch, "blockId", "System.UInt32")},
            {"harvest", std::to_string(r.Read<std::uint64_t>(ranch, "harvestPetGuid", "System.UInt64"))},
            {"products", std::move(products)}, {"slotsKnown", slots.has_value()},
            {"slots", slots ? std::move(*slots) : Json::array()}});
    }
    return result;
}

Json ReadScores(Runtime& r) {
    Json result = Json::object();
    constexpr std::array<std::pair<std::string_view, std::string_view>, 7> fields{{
        {"t", "get_timeReduct"}, {"g", "get_gatherTimeReduct"}, {"w", "get_waterTimeReduct"},
        {"sr", "get_seedRecycle"}, {"sh", "get_seedHarvest"}, {"p", "get_pastureTimeReduct"}, {"egg", "get_eggTimeReduct"}}};
    for (int grade = 1; grade <= 120; ++grade) {
        auto* row = Row(r, "TDHomeLaborEfficiency", grade);
        if (!row) continue;
        Json score = Json::object();
        for (const auto& [key, getter] : fields) {
            const auto value = r.Value<std::int32_t>(Call(r, row, getter, "System.Int32"));
            if (value > 0) score[std::string(key)] = value;
        }
        if (!score.empty()) result[std::to_string(grade)] = std::move(score);
    }
    Require(!result.empty(), "Labor efficiency configuration is unavailable");
    return result;
}

Json ReadTalents(Runtime& r, const std::set<int>& talents) {
    Json result = Json::object();
    for (auto id : talents) {
        auto* row = Row(r, "TDHomeTalent", id);
        if (!row) continue;
        const auto buffs = r.Ints(Call(r, row, "get_buffId", "System.Collections.Generic.List<System.Int32>"), 256);
        if (buffs.empty()) continue;
        constexpr auto matrix = "System.Collections.Generic.List<System.Collections.Generic.List<System.Int32>>";
        const auto params = r.Items(Call(r, row, "get_buffParams", matrix), 256);
        if (params.empty()) continue;
        const auto values = r.Ints(params.front(), 256);
        if (values.empty()) continue;
        int productType{}, elementType{};
        if (buffs.front() == 2011 || buffs.front() == 2013 || buffs.front() == 2004) {
            for (auto* condition : r.Items(Call(r, row, "get_buffCondition", matrix), 256)) {
                const auto pair = r.Ints(condition, 256);
                if (pair.size() != 2) continue;
                if (pair[0] == 2021) productType = pair[1];
                if (pair[0] == 2024) elementType = pair[1];
            }
        }
        result[std::to_string(id)] = Json{{"b", buffs.front()}, {"bp", values.front()}, {"pt", productType},
            {"et", elementType}, {"n", Name(r, row, "get_talentName")},
            {"lv", r.Value<std::int32_t>(Call(r, row, "get_talentLevel", "System.Int32"))}};
    }
    return result;
}

void ReadLimits(Runtime& r, Object* store, Json& result) {
    auto* level = Call(r, store, "get_LevelModule", "Lens.Gameplay.UI.Home.HomeStoreModule_CultivationLevel");
    Require(level != nullptr, "capacity-unavailable");
    const auto homeLevel = r.Value<std::uint32_t>(Call(r, level, "GetCurHomeLevel", "System.UInt32"));
    Require(homeLevel > 0 && homeLevel <= INT32_MAX, "capacity-unavailable");
    std::int32_t oldLevel = 1, latestLevel = std::max(2, static_cast<int>(homeLevel));
    auto* rows = r.Invoke(r.Method("Lens.Gameplay.UI.HomeLevelUtil", "CalculateScrollRendererCount",
        "System.Collections.Generic.List<Lens.Gameplay.UI.HomeLevelComparedData>", {"System.Int32", "System.Int32"}, true),
        nullptr, {&oldLevel, &latestLevel});
    const auto workers = r.Enum("Lens.Gameplay.Home.EHomeLevelPropertyType", "WorkerMax");
    const auto pasture = r.Enum("Lens.Gameplay.Home.EHomeLevelPropertyType", "PastureWokerMax");
    int limit = -1, pastureLimit = -1;
    Json levelRows = Json::array();
    for (auto* row : r.Items(rows, 256)) {
        const auto property = r.Read<std::int32_t>(row, "PropertyType", "@enum32");
        // Other rows can contain titles and arrays. Only capacity rows contain
        // numeric values, so they are the only objects unboxed as integers.
        if (property != workers && property != pasture) continue;
        const auto previous = r.Value<std::int32_t>(r.Ref(row, "OldValue", "System.Object"));
        const auto latest = r.Value<std::int32_t>(r.Ref(row, "LatestValue", "System.Object"));
        const auto capacity = homeLevel <= 1 ? previous : latest;
        if (property == workers) limit = capacity;
        else pastureLimit = capacity;
        levelRows.push_back(Json{{"pt", property == workers ? "WorkerMax" : "PastureWokerMax"}, {"ov", previous}, {"nv", latest}});
    }
    // The comparison view can omit an unchanged property. In particular,
    // many early levels share one pasture capacity. Read only missing rows.
    if (limit < 0 || pastureLimit < 0) {
        auto* current = Row(r, "TDHomeLevel", static_cast<int>(homeLevel));
        Require(current != nullptr, "capacity-unavailable");
        if (limit < 0) limit = r.Value<int>(Call(r, current, "get_worker_max", "System.Int32"));
        if (pastureLimit < 0) pastureLimit = r.Value<int>(Call(r, current, "get_pasture_woker_max", "System.Int32"));
    }
    Require(limit > 0 && pastureLimit >= 0, "capacity-unavailable");
    result["homeLevel"] = homeLevel;
    result["limit"] = limit;
    result["pastureLimit"] = pastureLimit;
    result["unlockedNum"] = limit;
    result["levelRows"] = std::move(levelRows);
}
}  // namespace

bool Scan(const CabbirdIl2CppApiV2& api, NativeState& state, std::string& output, std::string& error) {
    state.owner = 0;
    return game::Run(api, state, output, error, [&](game::Runtime& r) {
        state.reply.Reset(r);
        state.owner = Owner(r);
        Require(state.owner != 0, "no-player");
        auto* store = Store(r);
        Json result{{"ok", true}};
        std::set<int> talents;
        result["pets"] = ReadPets(r, talents);
        result["builds"] = ReadBuilds(r, store);
        bool ranchesKnown{};
        result["ranches"] = ReadRanches(r, store, ranchesKnown);
        result["ranchesKnown"] = ranchesKnown;
        if (!ranchesKnown) result["ranchesError"] = "Ranch data is unavailable";
        result["hubMembers"] = Hub(r, store);
        result["stationed"] = result["hubMembers"].size();
        result["scores"] = ReadScores(r);
        result["talents"] = ReadTalents(r, talents);
        ReadLimits(r, store, result);
        return result;
    });
}
}  // namespace home_kibo
