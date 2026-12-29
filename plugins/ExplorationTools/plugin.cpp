// Kibo feature base by 1pineappleduck; exploration redesign by sunxiaoshou
// (CarolBcsi/Kibo db74441), AutoCollect port by Sakuya (LA-Sakuya/Cabbird),
// and maintenance/JP fixes by CarolBicsi, AGPL-3.0-only
#include "../shared/activity_provider.hpp"
#include "cabbird/plugin_support/automation.hpp"
#include "cabbird/plugin_support/exploration_status.hpp"
#include "exploration_auto.hpp"
#include "exploration_radar.hpp"
#include "cabbird/plugin_support/feature_hotkeys.hpp"
#include "cabbird/plugin_support/hud_layer.hpp"
#include "cabbird/plugin_support/page_controls.hpp"
#include "cabbird/sdk/services/game_lifecycle.h"
#include "cabbird/sdk/services/player_motion.h"
#include "farm.hpp"
#include <bit>
#include <chrono>
#include <cstdio>
#include <filesystem>
#include <fstream>
#include <locale>
#include <limits>
#include <iterator>
#include <set>
#include <sstream>
#include <stdexcept>

namespace {
namespace sdk = cabbird::sdk;
using namespace cabbird::plugins;
using namespace cabbird::plugins::automation;
using exploration::kAllProgressMetrics;
using exploration::MetricBit;
using exploration::MetricMask;
using exploration::ProgressMetric;
using sdk::StringView;
using sdk::Succeeded;
constexpr auto kId = "cabbird.exploration-tools";
struct TargetSelection {
    int scene{};
    MetricMask metrics{};
    int collectionGroup{-1};
    bool operator==(const TargetSelection&) const = default;
};
struct Settings {
    int waypoints{1}, oculi{1}, chests{1}, puzzles{1}, books{1}, claim{1};
    int guide{}, hideDone{1}, availableOnly{1}, rareOnly{}, area{}, eggFilter{}, scene{}, collectionGroup{-1};
    MetricMask metrics{MetricBit(ProgressMetric::Puzzles)};
    std::uint32_t page{};
    double delay{0.5};
    std::string filter, gatherName;
    TargetSelection Selection() const { return {scene, collectionGroup < 0 ? metrics : 0, collectionGroup}; }
    bool operator==(const Settings&) const = default;
};
NLOHMANN_DEFINE_TYPE_NON_INTRUSIVE_WITH_DEFAULT(Settings, waypoints, oculi, chests, puzzles, books, claim,
    guide, hideDone, availableOnly, rareOnly, area, eggFilter, scene, metrics, collectionGroup, page, delay, filter, gatherName)
std::optional<Settings> ReadSettings(const Json& saved) {
    if (const auto metrics = saved.find("metrics"); metrics != saved.end()) {
        if (!metrics->is_number_integer() || metrics->get<std::uint64_t>() > kAllProgressMetrics) return {};
        return saved.get<Settings>();
    }
    auto settings = saved.get<Settings>();
    if (const auto legacy = saved.find("metric"); legacy != saved.end()) {
        if (!legacy->is_number_integer()) return {};
        const auto metric = legacy->get<std::uint64_t>();
        if (metric == 0 || metric > static_cast<unsigned>(ProgressMetric::KiboEggs)) return {};
        settings.metrics = MetricBit(static_cast<ProgressMetric>(metric));
    }
    return settings;
}
Json Schema() {
    auto schema = ObjectSchema({{"waypoints", ToggleSchema()}, {"oculi", ToggleSchema()}, {"chests", ToggleSchema()},
        {"puzzles", ToggleSchema()}, {"books", ToggleSchema()}, {"claim", ToggleSchema()}, {"guide", ToggleSchema()},
        {"hideDone", ToggleSchema()}, {"availableOnly", ToggleSchema()}, {"rareOnly", ToggleSchema()},
        {"area", {{"type", "integer"}, {"minimum", 0}, {"maximum", 2147483647}}},
        {"eggFilter", {{"type", "integer"}, {"minimum", 0}, {"maximum", 3}}},
        {"gatherName", {{"type", "string"}, {"maxLength", 255}}},
        {"scene", {{"type", "integer"}, {"enum", {0, 100, 101, 200}}}},
        {"metric", {{"type", "integer"}, {"minimum", 1}, {"maximum", static_cast<unsigned>(ProgressMetric::KiboEggs)}}},
        {"metrics", {{"type", "integer"}, {"minimum", 0}, {"maximum", kAllProgressMetrics}}},
        {"collectionGroup", {{"type", "integer"}, {"minimum", -1}, {"maximum", 7}}},
        {"page", {{"type", "integer"}, {"minimum", 0}, {"maximum", 1000000}}},
        {"delay", NumberSchema(0.35, 6)}, {"filter", {{"type", "string"}, {"maxLength", 127}}}});
    auto& required = schema["required"];
    required.erase(std::remove_if(required.begin(), required.end(), [](const Json& key) {
        return key == "collectionGroup" || key == "metric" || key == "metrics";
    }), required.end());
    return schema;
}
bool Valid(const Settings& s) {
    return Toggle(s.waypoints) && Toggle(s.oculi) && Toggle(s.chests) && Toggle(s.puzzles) && Toggle(s.books) &&
        Toggle(s.claim) && Toggle(s.guide) && Toggle(s.hideDone) && Toggle(s.availableOnly) && Toggle(s.rareOnly) &&
        s.area >= 0 && s.eggFilter >= 0 && s.eggFilter <= 3 && s.gatherName.size() <= 255 && Range(s.delay, 0.35, 6) &&
        (s.scene == 0 || s.scene == 100 || s.scene == 101 || s.scene == 200) &&
        s.collectionGroup >= -1 && s.collectionGroup <= 7 && s.page <= 1000000 && s.filter.size() <= 127;
}
struct Metric { const char* id; const char* key; const char* fallback; };
constexpr std::pair<const char*, const char*> kMetricLabels[]{
    {"metric.puzzles", "Kibo puzzles"}, {"metric.challenges", "Exploration challenges"},
    {"metric.umi", "Umi"}, {"metric.star-oculi", "Star laws"}, {"metric.starlinks", "Star-bond kibo"},
    {"metric.waypoints", "Star-vein waypoints"}, {"metric.facilities", "Bonus facilities"},
    {"metric.strong-enemies", "Strong enemies"}, {"metric.photo-spots", "Photo spots"},
    {"metric.gatherables", "Gatherables"}, {"metric.kibo-eggs", "Kibo eggs"}
};
static_assert(std::size(kMetricLabels) == static_cast<unsigned>(ProgressMetric::KiboEggs));
using VisitedTargets = std::set<std::pair<ProgressMetric, std::int64_t>>;
enum class Command { None, Start, Waypoints, Stop, Claim, Refresh, Teleport, NextTarget, ResetVisited, Radar };
enum class ViewIssue { None, Scene, Player, Service };

ViewIssue UnavailableIssue(bool stop, bool requested, bool sceneMissing, ViewIssue previous) {
    if (stop || (!requested && previous != ViewIssue::Scene && previous != ViewIssue::Player))
        return ViewIssue::None;
    return sceneMissing ? ViewIssue::Scene : ViewIssue::Player;
}
struct Intent { Command command{}; double position[3]{}; std::uint64_t generation{}; int scene{}; };
struct Model {
    Json report = Json::object();
    TargetSelection selection;
    CabbirdUnityPlayerSnapshotV1 player{sizeof(player)};
    bool automatic{}, waitingForTip{}, guideValid{}, minimapValid{}, radarFailed{}, reportFailed{};
    double target[3]{};
    std::string targetName;
    Json guideRow = Json::object();
    float mapX{}, mapY{}, mapRadius{};
    int phase{}, done{}, skipped{}, manualSkipped{}, total{};
};
struct Context {
    explicit Context(const CabbirdHostApiV1* host) : host(host), text(host) {}
    const CabbirdHostApiV1* host{};
    sdk::Localizer text;
    ConfigStore config;
    Settings settings, effective;
    std::mutex settingsMutex;
    FeatureHotkeys hotkeys;
    exploration_farm::Farm farm;
    std::atomic<std::shared_ptr<const Settings>> options;
    const CabbirdCoreServiceV1* core{};
    const CabbirdUiServiceV1* ui{};
    const CabbirdWindowServiceV1* windows{};
    const CabbirdIl2CppServiceV2* il2cpp2{};
    const CabbirdUnityPlayerServiceV1* player{};
    const CabbirdUnityPlayerTeleportServiceV1* teleport{};
    const CabbirdUnityPlayerMotionServiceV1* motion{};
    const CabbirdGameLifecycleServiceV1* lifecycle{};
    CabbirdGenerationHandleV1 window{}, cleanup{};
    exploration::native::Cache nativeCache;
    exploration::Targets targets;
    exploration::Report report;
    exploration::Radar radar;
    exploration::Automatic explorer;
    ExplorationStatusProvider busy;
    bool automatic{};
    std::uint32_t revision{1};
    ULONGLONG nextSnapshot{};
    std::chrono::steady_clock::time_point nextSlowLog{};
    TargetSelection snapshotSelection;
    bool publishedReport{};
    int phase{}, done{}, skipped{}, total{};
    std::map<int, VisitedTargets> visited;
    std::atomic_bool running{}, visible{}, progressVisible{};
    std::atomic_bool noNextTarget{};
    std::atomic_bool automaticFailed{};
    std::atomic<ViewIssue> viewIssue{};
    std::atomic<std::shared_ptr<const Intent>> intent;
    std::atomic<std::shared_ptr<const Model>> model;
    std::array<char, 128> filter{};
    std::mutex logMutex;
    std::string lastFailure;
};
void Failure(Context& c, std::string_view reason) noexcept {
    try {
        std::scoped_lock lock(c.logMutex);
        if (c.lastFailure == reason) return;
        c.lastFailure = reason;
        const auto line = "ExplorationTools: UNAVAILABLE: " + std::string(reason);
        c.core->log(c.core->user, CABBIRD_CORE_LOG_LEVEL_V1_WARNING, StringView(line));
    } catch (...) {}
}
void RestoreSettings(Context& c) {
    try {
        const auto saved = c.config.Read();
        if (!saved) return;
        if (auto settings = ReadSettings(*saved); settings && Valid(*settings)) {
            c.settings = std::move(*settings);
            return;
        }
    } catch (const Json::exception&) {}
    Failure(c, "Stored exploration settings failed validation");
}
void Queue(Context& c, std::shared_ptr<const Intent> intent) {
    // The UI and hotkeys share one slot. Only the consumer may remove a pending stop.
    auto pending = c.intent.load();
    while (!pending || pending->command != Command::Stop) {
        if (c.intent.compare_exchange_weak(pending, intent)) return;
    }
}
void Queue(Context& c, Command command) { Queue(c, std::make_shared<Intent>(Intent{command})); }
CabbirdStatusV1 BindHotkeys(Context& c, const CabbirdHostApiV1* host) {
    std::vector<FeatureHotkeys::Entry> entries;
    const auto toggle = [&](const char* id, const char* key, const char* english, int Settings::*field) {
        entries.push_back({id, key, english,
            [&c, field] { std::scoped_lock lock(c.settingsMutex); return c.settings.*field != 0; },
            [&c, field](bool value, bool transient) {
                c.effective.*field = value ? 1 : 0;
                if (transient) return;
                std::scoped_lock lock(c.settingsMutex); c.settings.*field = value ? 1 : 0;
                c.options.store(std::make_shared<const Settings>(c.settings));
                Require(c.config.Queue(Json(c.settings)), "Exploration hotkey settings could not be queued");
            }, {}, {}});
    };
    toggle("exploration.waypoints", "settings.waypoints", "Waypoints", &Settings::waypoints);
    toggle("exploration.oculus", "settings.oculi", "Star oculi and eggs", &Settings::oculi);
    toggle("exploration.chests", "settings.chests", "Chests", &Settings::chests);
    toggle("exploration.puzzles", "settings.puzzles", "Puzzles", &Settings::puzzles);
    toggle("exploration.books", "settings.books", "Books and voice records", &Settings::books);
    toggle("exploration.auto-claim", "settings.claim", "Claim exploration rewards", &Settings::claim);
    const auto action = [&](const char* id, const char* key, const char* english, Command command) {
        entries.push_back({id, key, english, {}, {}, [&c, command] { Queue(c, command); }, {}});
    };
    entries.push_back({"exploration.start", "action.start", "Start exploration", {}, {},
        [&c] { Queue(c, c.automatic ? Command::Stop : Command::Start); }, {}});
    action("exploration.waypoints-only", "action.waypoints", "Unlock waypoints", Command::Waypoints);
    action("exploration.stop", "action.stop", "Stop exploration", Command::Stop);
    action("exploration.claim", "action.claim", "Claim available rewards", Command::Claim);
    action("exploration.refresh", "action.refresh", "Refresh overview", Command::Refresh);
    action("collect.next", "action.next-target", "Teleport to next matching target", Command::NextTarget);
    action("collect.reset", "action.reset-visited", "Reset visited targets", Command::ResetVisited);
    action("exploration.radar", "action.radar", "Refresh whole-map kibo radar", Command::Radar);
    c.farm.AddHotkeys(entries);
    return c.hotkeys.Bind(host, c.text, std::move(entries));
}
void StopRun(Context& c, exploration::Access& access) {
    c.explorer.Stop(access);
    c.automatic = false;
}
bool Completed(const Json& row) { return row.contains("completed") && row["completed"].is_boolean() && row["completed"].get<bool>(); }
bool Available(const Json& row) {
    const auto active = row.find("active");
    return !Completed(row) && (active == row.end() || !active->is_boolean() || active->get<bool>());
}
ProgressMetric RowMetric(const Json& row) {
    return static_cast<ProgressMetric>(row.value("progress_metric", 0u));
}
VisitedTargets::key_type TargetKey(const Json& row) { return {RowMetric(row), row.value<std::int64_t>("id", 0)}; }
std::string RowName(const Context& c, const Json& row) {
    if (const auto name = row.find("name"); name != row.end() && name->is_string() && !name->get_ref<const std::string&>().empty())
        return name->get<std::string>();
    const auto id = std::to_string(row.value<std::int64_t>("id", 0));
    const std::string_view args[]{id};
    return c.text.Format("target.id", "Object {0}", args);
}
std::string Fold(std::string value) {
    for (auto& c : value) if (c >= 'A' && c <= 'Z') c = static_cast<char>(c - 'A' + 'a');
    return value;
}
bool MatchesTarget(const Context& c, const Json& row, const Settings& settings, std::string_view foldedFilter) {
    if (settings.collectionGroup >= 0) {
        const auto group = row.value("group", 0);
        if (settings.collectionGroup && group != settings.collectionGroup) return false;
        if (group == 6 && !row.value("known", false)) return false;
        if (settings.hideDone && !Available(row)) return false;
    } else {
        const auto metric = RowMetric(row);
        if (metric == ProgressMetric::Gatherables) {
            if (!settings.gatherName.empty() && RowName(c, row) != settings.gatherName) return false;
        } else if (metric == ProgressMetric::KiboEggs) {
            const auto tier = row.value("egg_tier", 0);
            if ((settings.eggFilter == 1 && tier != 1) || (settings.eggFilter == 2 && tier != 2) ||
                (settings.eggFilter == 3 && tier != 0)) return false;
        } else if (settings.area != 0) {
            const auto area = row.find("area_id");
            if (area == row.end() || !area->is_number_integer() || area->get<int>() != settings.area) return false;
        }
        if (metric == ProgressMetric::Starlinks && settings.rareOnly && !row.value("rare", false)) return false;
        if (settings.hideDone) {
            const auto done = row.find("completed");
            if (done == row.end() || !done->is_boolean() || !Available(row)) return false;
        }
    }
    if (foldedFilter.empty()) return true;
    return Fold(RowName(c, row)).find(foldedFilter) != std::string::npos ||
        std::to_string(row.value<std::int64_t>("id", 0)).find(foldedFilter) != std::string::npos;
}
bool HasPosition(const Json& row) {
    return row.contains("x") && row["x"].is_number() && row.contains("y") && row["y"].is_number() &&
        row.contains("z") && row["z"].is_number() && std::isfinite(row["x"].get<double>()) &&
        std::isfinite(row["y"].get<double>()) && std::isfinite(row["z"].get<double>());
}
// An inferred position can guide the player, but it isn't a real landmark.
bool CanMoveToTarget(const Json& row) {
    return HasPosition(row) && row.value("source", std::string{}) != "live-pet";
}
const Json* NearestTarget(const Context& c, const Json& items, const Settings& settings,
                          const CabbirdUnityPlayerSnapshotV1& player, const VisitedTargets* visited = nullptr) {
    const auto filter = Fold(settings.filter);
    const bool onlyAvailable = !visited || settings.availableOnly;
    const Json* selected{};
    double best = std::numeric_limits<double>::infinity();
    constexpr const char* fields[]{"x", "y", "z"};
    for (const auto& row : items) {
        // A borrowed position (live-pet) only drives the guide arrow; teleporting follows the
        // table, which hides its button for those rows, so NextTarget skips them as well.
        if (visited != nullptr && row.value("source", std::string{}) == "live-pet") continue;
        if ((onlyAvailable && !Available(row)) || (visited && visited->contains(TargetKey(row))) ||
            !(visited ? CanMoveToTarget(row) : HasPosition(row)) || !MatchesTarget(c, row, settings, filter)) continue;
        double distance{};
        for (int i{}; i < 3; ++i) { const auto d = row[fields[i]].get<double>() - player.position[i]; distance += d * d; }
        if (distance >= best) continue;
        best = distance;
        selected = &row;
    }
    return selected;
}
void PickGuide(const Context& c, Model& model, const Settings& settings) {
    if (!settings.guide || !PlayerValid(model.player) || !model.report.contains("details")) return;
    const auto* row = NearestTarget(c, model.report.at("details").at("items"), settings, model.player);
    if (!row) return;
    model.target[0] = row->at("x").get<double>(); model.target[1] = row->at("y").get<double>(); model.target[2] = row->at("z").get<double>();
    model.targetName = RowName(c, *row); model.guideRow = *row; model.guideValid = true;
}
bool GameOwned(const Context& c) noexcept {
    return c.targets.Owned() || c.radar.Owned() || c.explorer.Owned() || c.farm.Owned() || c.explorer.Running() || c.farm.Running();
}
void Minimap(exploration::Access& a, Model& model) {
    auto* object = a.StaticCall("UnityEngine.GameObject","Find",{a.String("mapMask")});
    if (!object || !a.Boolean(a.Get(object,"activeInHierarchy"))) return;
    auto* rect = a.Call(object,"GetComponent",{a.r.SystemType("UnityEngine.RectTransform")});
    auto* canvas = a.Call(object,"GetComponentInParent",{a.r.SystemType("UnityEngine.Canvas")});
    if (!rect) return;
    auto* root = a.Get(canvas,"rootCanvas");
    auto* camera = a.Get(root ? root : canvas,"worldCamera");
    auto* corners = a.r.Array(a.r.Class("UnityEngine.Vector3"),4);
    a.Call(rect,"GetWorldCorners",{corners});
    auto* low = a.StaticCall("UnityEngine.RectTransformUtility","WorldToScreenPoint",{camera,a.r.ArrayGet(corners,0)});
    auto* high = a.StaticCall("UnityEngine.RectTransformUtility","WorldToScreenPoint",{camera,a.r.ArrayGet(corners,2)});
    const auto x1 = a.Number(a.Get(low,"x")),x2 = a.Number(a.Get(high,"x"));
    const auto y1 = a.Number(a.Get(low,"y")),y2 = a.Number(a.Get(high,"y"));
    model.mapX = static_cast<float>((x1+x2)*.5);
    model.mapY = static_cast<float>(a.Number(a.Static("UnityEngine.Screen","height"))-(y1+y2)*.5);
    model.mapRadius = static_cast<float>(std::abs(x2-x1)*.5);
    model.minimapValid = std::isfinite(model.mapX) && std::isfinite(model.mapY) && std::isfinite(model.mapRadius) && model.mapRadius>0;
}
struct DisplayWork { bool targets, report, publish; };
DisplayWork ViewDemand(const Context& c, Command command) {
    const auto selection = c.effective.Selection();
    const bool visible = c.visible.load();
    const bool report = (visible && c.progressVisible.load()) ||
        (c.effective.guide && (selection.metrics || selection.collectionGroup >= 0)) ||
        command == Command::Refresh || command == Command::NextTarget;
    const bool targets = report || c.explorer.Running() || c.farm.Running() || c.farm.StartRequested() ||
        command == Command::Start || command == Command::Waypoints;
    return {targets, report, visible || report};
}

std::shared_ptr<const Model> BuildModel(Context& c, exploration::Access& access,
                                       const CabbirdUnityPlayerSnapshotV1& player, bool report) {
    const auto selection = c.effective.Selection();
    auto model = std::make_shared<Model>();
    model->selection = selection;
    model->player = player;
    model->automatic = c.automatic;
    model->waitingForTip = c.explorer.WaitingForTip();
    model->manualSkipped = c.explorer.ManualSkipped();
    model->phase = c.phase;
    model->done = c.done;
    model->skipped = c.skipped;
    model->total = c.total;
    if (!report) return model;
    try {
        model->report = c.report.Snapshot(access, c.targets, selection.scene, selection.metrics, selection.collectionGroup, c.revision);
        const bool starlinks = (selection.metrics & MetricBit(ProgressMetric::Starlinks)) != 0;
        const bool creatures = selection.collectionGroup == 0 || selection.collectionGroup == 5;
        const auto scene = model->report.at("region").value("scene_id", 0);
        if ((starlinks || creatures) && (!selection.scene || selection.scene == scene) && model->report.contains("details")) {
            // The starlinks list holds the fixed exploration entries and the whole-map
            // radar's special kibo, not the living kibo and monsters of the scene
            // (source=live): those are not exploration progress, and listing them put
            // every wandering monster in front of the player. Their positions are still
            // useful - a starlink entry names a kibo id and has no position of its own, so
            // the nearest live monster of the same species lends it one, which keeps the
            // guide arrow on the starlink targets. Radar::Items() drops live rows itself
            // (and skips them for the proximity check) so a radar rare is not swallowed.
            const bool place = starlinks && c.effective.guide;
            Json living = Json::array();
            auto rows = starlinks ? c.radar.Items(access, c.targets, false, place ? &living : nullptr) :
                c.radar.Items(access, c.targets);
            struct PetAnchor { double x{}, y{}, z{}; bool active{true}; };
            std::map<int, std::vector<PetAnchor>> located;
            if (place) {
                for (const auto& row : living)
                    if (row.value("pet", 0) > 0)
                        located[row.value("pet", 0)].push_back({
                            row.value("x", 0.0), row.value("y", 0.0), row.value("z", 0.0),
                            row.value("active", true)});
                for (const auto& target : c.targets.RouteRows())
                    if (target.group == 5 && target.world == scene && target.active && !target.complete)
                        for (const int pet : target.pets)
                            if (pet > 0)
                                located[pet].push_back({
                                    target.position.x, target.position.y, target.position.z, true});
            }
            for (auto& row : rows) {
                if (starlinks) row["progress_metric"] = static_cast<unsigned>(ProgressMetric::Starlinks);
                model->report["details"]["items"].push_back(std::move(row));
            }
            if (place) {
                for (auto& item : model->report["details"]["items"]) {
                    if (item.contains("x") || item.value("progress_metric", 0u) != static_cast<unsigned>(ProgressMetric::Starlinks)) continue;
                    const auto known = located.find(item.value("pet", 0));
                    if (known == located.end()) continue;
                    double best = std::numeric_limits<double>::infinity();
                    const PetAnchor* chosen{};
                    for (const auto& anchor : known->second) {
                        const double dx = anchor.x - player.position[0];
                        const double dy = anchor.y - player.position[1];
                        const double dz = anchor.z - player.position[2];
                        const double distance = dx * dx + dy * dy + dz * dz;
                        if (distance < best) { best = distance; chosen = &anchor; }
                    }
                    if (!chosen) continue;
                    item["x"] = chosen->x; item["y"] = chosen->y; item["z"] = chosen->z;
                    item["active"] = chosen->active;
                    item["source"] = "live-pet";
                }
            }
            model->radarFailed = !c.radar.Error().empty();
            if (model->radarFailed) Failure(c, c.radar.Error());
        }
        PickGuide(c, *model, c.effective);
        if (model->guideValid) Minimap(access, *model);
    } catch (const std::exception& error) {
        Failure(c, error.what());
        model->reportFailed = true;
    }
    return model;
}

// A refused synchronous callback and a missing scene can both return UNAVAILABLE.
struct ViewUpdate { Context& context; ViewIssue issue{ViewIssue::Service}; };
CabbirdStatusV1 CABBIRD_CALL TickV2(void* raw, const CabbirdIl2CppApiV2* api) noexcept {
    auto& update = *static_cast<ViewUpdate*>(raw);
    auto& c = update.context;
    bool automaticWork = c.explorer.Running();
    try {
        Require(api && api->api_version==2 && api->struct_size>=sizeof(*api),"Native IL2CPP API is unavailable");
        exploration::native::Runtime runtime(*api,&c.nativeCache);
        exploration::Access access(runtime);
        const auto* settings=&c.effective;
        const auto selection = settings->Selection();
        const auto player=ReadPlayer(c.player);
        const bool playerReady=PlayerValid(player);
        const bool dungeonFarmTicked=playerReady&&
            access.Boolean(access.StaticCall("Lens.Gameplay.UI.Util.GameUtil","IsInDungeon"));
        const auto intent=c.intent.exchange(nullptr);
        // Keep native dungeon rewards active without skipping the shared puzzle/minigame tick.
        if(dungeonFarmTicked)c.farm.TickDungeon(access);
        const auto previous = c.viewIssue.load();
        const bool pending = previous == ViewIssue::Player || previous == ViewIssue::Scene;
        const bool requested = intent || c.farm.StartRequested() || automaticWork || c.farm.Running();
        bool sceneReady = false;
        if (playerReady || requested || pending) {
            try {
                auto* map = access.Map();
                sceneReady = map && access.Boolean(access.Get(map, "IsScenePrepared"));
            } catch (const std::runtime_error& error) {
                if (playerReady) Failure(c, error.what());
            }
        }
        const auto clearSceneFailure = [&] {
            if (!pending) return;
            std::scoped_lock lock(c.logMutex);
            c.lastFailure.clear();
        };
        if (!sceneReady || !playerReady) {
            const bool stop = (intent && intent->command == Command::Stop) || c.farm.StopRequested();
            const auto issue = UnavailableIssue(stop, requested, !sceneReady, previous);
            if (stop) clearSceneFailure();
            if (!stop && intent && (intent->command == Command::Start || intent->command == Command::Waypoints)) {
                c.automaticFailed.store(false);
                Failure(c, !sceneReady ? "Cannot start exploration: scene is not prepared"
                                       : "Cannot start exploration: controlled player is unavailable");
            } else if (issue == ViewIssue::Player && previous != issue && (automaticWork || c.farm.Running())) {
                Failure(c, "Exploration paused until control of the player is restored");
            }
            // A kibo transformation or a short load leaves the player or map unreadable for a moment: the run
            // pauses itself and goes on once the scene is back, and still stops if the world changed meanwhile.
            const bool holdRun = c.explorer.Running() && !stop;
            if (holdRun) c.explorer.Suspend();
            else if (c.explorer.Running() || c.explorer.Owned()) c.explorer.Stop(access, true);
            // A long teleport can leave the map briefly unprepared (or the player briefly unreadable):
            // pause automatic collection and resume when the scene is back instead of silently ending the run.
            if (c.farm.Running() && !stop) Require(c.farm.Suspend(access), "Collection could not be paused while the scene was unavailable");
            else if (c.farm.Owned()) Require(c.farm.Cleanup(access), "Collection cleanup failed while leaving the scene");
            else c.farm.Halt(access);
            if (c.radar.Owned()) c.radar.Stop(runtime);
            if (c.targets.Owned() && !holdRun) c.targets.Reset(runtime);
            c.automatic = holdRun;
            if (stop) c.automaticFailed.store(false);
            c.busy.Set(c.explorer.Busy() || c.farm.Busy());
            update.issue = issue;
            return Status(CABBIRD_STATUS_V1_UNAVAILABLE);
        }
        clearSceneFailure();
        using Clock = std::chrono::steady_clock;
        const auto scanBegin = Clock::now();
        std::string targetFailure;
        const auto demand = ViewDemand(c, intent ? intent->command : Command::None);
        try {
            if (demand.targets) c.targets.Step(access);
            else if (c.targets.Owned()) c.targets.Reset(runtime);
        }
        catch(const std::exception& error) {
            targetFailure = error.what(); Failure(c, targetFailure);
            if (c.explorer.Running()) { c.automaticFailed.store(true); StopRun(c, access); }
        }
        const auto workBegin = Clock::now();
        std::shared_ptr<const Model> onDemand;
        if(c.farm.StartRequested()) StopRun(c,access);
        if(intent) {
            if(intent->command==Command::ResetVisited) { c.visited.clear(); c.noNextTarget.store(false); }
            else if(intent->command==Command::NextTarget && (selection.metrics || selection.collectionGroup >= 0)) {
                // A shortcut also works with the progress tab closed. Never act
                // on a report left over from an earlier visit to the window.
                onDemand = BuildModel(c, access, player, true);
                const auto& model = onDemand;
                Require(model && PlayerValid(player) && model->player.generation==player.generation,"Collection target snapshot belongs to a previous scene");
                Require(model->selection == selection && !model->reportFailed && model->report.contains("details"),
                    "Refresh the selected target list before requesting a target");
                const auto& detail=model->report.at("details");
                const auto scene=model->report.at("region").value("scene_id",0);
                Require(scene==access.Scene(),"Collection target snapshot belongs to a previous world");
                auto& visited = c.visited[scene];
                const auto* selected = NearestTarget(c, detail.at("items"), *settings, player, &visited);
                c.noNextTarget.store(selected==nullptr);
                if(selected) {
                    c.farm.Halt(access);StopRun(c,access);
                    CabbirdUnityPlayerWriteRequestV1 request{sizeof(request)};request.entity_id=player.entity_id;
                    request.position[0]=(*selected)["x"].get<double>();request.position[1]=(*selected)["y"].get<double>();request.position[2]=(*selected)["z"].get<double>();
                    if(selected->value("source",std::string{})=="radar") {
                        const auto point=c.radar.PositionFor(access,selected->at("id").get<std::int64_t>());
                        request.position[0]=point.x;request.position[1]=point.y;request.position[2]=point.z;
                    }
                    Require(Succeeded(c.teleport->teleport(c.teleport->user,&request)),"Next collection target teleport was refused");
                    visited.insert(TargetKey(*selected));
                }
            } else if(intent->command==Command::Radar)c.radar.Start(access);
            else if(intent->command==Command::Stop) { StopRun(c,access); c.automaticFailed.store(false); }
            else if(intent->command==Command::Claim)c.report.Claim(access);
            else if(intent->command==Command::Refresh){++c.revision;c.targets.Refresh();c.nextSnapshot=0;}
            else if(intent->command==Command::Teleport) {
                Require(PlayerValid(player)&&player.generation==intent->generation,"Target snapshot belongs to a previous scene");
                Require(intent->scene == access.Scene(), "Target snapshot belongs to a previous world");
                c.farm.Halt(access);StopRun(c,access);
                CabbirdUnityPlayerWriteRequestV1 request{sizeof(request)};request.entity_id=player.entity_id;
                std::copy(std::begin(intent->position),std::end(intent->position),request.position);
                Require(Succeeded(c.teleport->teleport(c.teleport->user,&request)),"Target teleport was refused");
            } else if(intent->command==Command::Start||intent->command==Command::Waypoints) {
                automaticWork = true;
                c.automaticFailed.store(false);
                Require(targetFailure.empty(), targetFailure);
                Require(c.farm.Configured(),"Exploration compatibility profile is unavailable");
                c.farm.Halt(access);
                exploration::AutomaticOptions options;
                options.waypoints=settings->waypoints!=0;options.oculi=settings->oculi!=0;options.chests=settings->chests!=0;options.puzzles=settings->puzzles!=0;
                options.books=settings->books!=0;options.claim=settings->claim!=0;options.delay=static_cast<float>(settings->delay);options.waypointsOnly=intent->command==Command::Waypoints;
                c.explorer.Start(access,c.targets,options);
            }
        }
        const auto previousTip = c.explorer.TipName();
        c.explorer.Tick(access,c.targets,c.report);
        if (previousTip != c.explorer.TipName()) {
            c.nextSnapshot = 0;
            if (c.explorer.WaitingForTip()) {
                const auto line = "ExplorationTools: paused for " + std::string(c.explorer.TipName()) +
                    ", target " + c.explorer.TipContext();
                c.core->log(c.core->user, CABBIRD_CORE_LOG_LEVEL_V1_INFO, StringView(line));
            }
        }
        const std::int32_t explorerTarget=c.explorer.TargetId();
        if(!dungeonFarmTicked){
            c.farm.SetExcluded(explorerTarget>0?std::span<const std::int32_t>(&explorerTarget,1):std::span<const std::int32_t>{});
            c.farm.Tick(access,c.targets);
        }
        c.automatic=c.explorer.Running();c.phase=c.explorer.Phase();c.done=c.explorer.Done();c.skipped=c.explorer.Skipped();c.total=c.explorer.Total();
        c.busy.Set(c.explorer.Busy()||c.farm.Busy());
        c.radar.Poll(access);
        if(!c.explorer.Error().empty()) {
            Failure(c,c.explorer.Error());
        }
        const auto reportBegin = Clock::now();
        if (!demand.publish) {
            if (c.nextSnapshot) c.model.store(nullptr);
            c.nextSnapshot = 0;
        } else if (intent || selection != c.snapshotSelection || demand.report != c.publishedReport ||
                   GetTickCount64() >= c.nextSnapshot) {
            c.nextSnapshot = GetTickCount64() + (settings->guide ? 500 : 1000);
            c.snapshotSelection = selection;
            c.publishedReport = demand.report;
            c.model.store(onDemand ? std::move(onDemand) : BuildModel(c, access, player, demand.report));
        }
        const auto end = Clock::now();
        if (end - scanBegin >= std::chrono::milliseconds(5) && end >= c.nextSlowLog && c.core && c.core->log) {
            c.nextSlowLog = end + std::chrono::seconds(3);
            const auto us = [](Clock::duration d) {
                return static_cast<long long>(std::chrono::duration_cast<std::chrono::microseconds>(d).count());
            };
            char line[160];
            std::snprintf(line, sizeof(line), "ExplorationTools: targets_us=%lld actions_us=%lld report_us=%lld visible=%d guide=%d",
                us(workBegin-scanBegin), us(reportBegin-workBegin), us(end-reportBegin), int(c.visible.load()), settings->guide);
            c.core->log(c.core->user, CABBIRD_CORE_LOG_LEVEL_V1_INFO, StringView(line));
        }
        return Ok();
    } catch(const std::exception& error){Failure(c,error.what());if(automaticWork)c.automaticFailed.store(true);}
      catch(...){Failure(c,"Unexpected native exploration callback failure");if(automaticWork)c.automaticFailed.store(true);}
    c.busy.Set(c.explorer.Busy()||c.farm.Busy());
    return Status(CABBIRD_STATUS_V1_UNAVAILABLE);
}
CabbirdStatusV1 CABBIRD_CALL StopGameV2(void* raw,const CabbirdIl2CppApiV2* api)noexcept {
    auto& c=*static_cast<Context*>(raw);
    try {
        Require(api&&api->api_version==2&&api->struct_size>=sizeof(*api),"Native IL2CPP API is unavailable during exploration cleanup");
        exploration::native::Runtime runtime(*api,&c.nativeCache);exploration::Access access(runtime);
        std::exception_ptr first;const bool farmClean=c.farm.Cleanup(access);
        try{c.explorer.Stop(access,true);c.automatic=false;}catch(...){first=std::current_exception();}
        try{c.radar.Stop(runtime);}catch(...){if(!first)first=std::current_exception();}
        try{c.targets.Reset(runtime);}catch(...){if(!first)first=std::current_exception();}
        if(first)std::rethrow_exception(first);
        if(!farmClean)return Status(CABBIRD_STATUS_V1_FAILED);
        c.busy.Set(false);return Ok();
    } catch(const std::exception& error){Failure(c,error.what());}
      catch(...){Failure(c,"Native exploration cleanup failed");}
    return Status(CABBIRD_STATUS_V1_FAILED);
}
CabbirdStatusV1 CABBIRD_CALL Cleanup(void* raw)noexcept {
    auto& c=*static_cast<Context*>(raw);c.running.store(false);
    const bool hotkeysClean=c.hotkeys.ReleaseHolds();
    const auto status=GameOwned(c)?c.il2cpp2->with_runtime_v2(c.il2cpp2->user,StopGameV2,&c):Ok();
    if(Succeeded(status)&&hotkeysClean){c.busy.Set(false);return Ok();}
    return Status(CABBIRD_STATUS_V1_FAILED);
}
CabbirdStatusV1 CABBIRD_CALL Load(const CabbirdHostApiV1* host, void** output) noexcept {
    if (!host || !output) return Status(CABBIRD_STATUS_V1_INVALID_ARGUMENT);
    *output = nullptr;
    try {
        auto c = std::make_unique<Context>(host);
        c->core = Query<CabbirdCoreServiceV1>(host, CABBIRD_CORE_SERVICE_V1_ID);
        const auto ui = sdk::Host(host).Query<CabbirdUiServiceV1>(CABBIRD_UI_SERVICE_V1_ID);
        // Keep the existing v1 prefix. Optional HUD layers check their own tail.
        if (ui && ui->struct_size >= offsetof(CabbirdUiServiceV1, item_hover_fraction)) c->ui = ui.get();
        c->windows = Query<CabbirdWindowServiceV1>(host, CABBIRD_WINDOW_SERVICE_V1_ID);
        const auto extended = sdk::Host(host).Query<CabbirdIl2CppServiceV2>(CABBIRD_IL2CPP_SERVICE_V2_ID, 2);
        c->il2cpp2 = extended && extended->struct_size >= sizeof(*extended.get()) ? extended.get() : nullptr;
        c->player = Query<CabbirdUnityPlayerServiceV1>(host, CABBIRD_UNITY_PLAYER_SERVICE_V1_ID);
        c->teleport = Query<CabbirdUnityPlayerTeleportServiceV1>(host, CABBIRD_UNITY_PLAYER_TELEPORT_SERVICE_V1_ID);
        c->motion = Query<CabbirdUnityPlayerMotionServiceV1>(host, CABBIRD_UNITY_PLAYER_MOTION_SERVICE_V1_ID);
        c->lifecycle = Query<CabbirdGameLifecycleServiceV1>(host, CABBIRD_GAME_LIFECYCLE_SERVICE_V1_ID);
        if (!c->core || !c->core->log || !c->core->plugin_directory || !c->ui || !c->ui->checkbox ||
            !c->ui->button || !c->ui->text || !c->windows || !c->windows->register_window ||
            !c->windows->release_window || !c->windows->begin || !c->windows->end ||
            !c->il2cpp2 || !c->il2cpp2->with_runtime_v2 ||
            !c->player || !c->player->snapshot || !c->teleport || !c->teleport->teleport || !c->motion || !c->motion->acquire ||
            !c->motion->update || !c->motion->release || !c->lifecycle || !c->lifecycle->register_stop_cleanup ||
            !c->lifecycle->unregister_stop_cleanup) return Status(CABBIRD_STATUS_V1_UNAVAILABLE);
        std::size_t size{};
        auto status = c->core->plugin_directory(c->core->user, nullptr, &size);
        if (!Succeeded(status) && status.code != CABBIRD_STATUS_V1_BUFFER_TOO_SMALL) return status;
        std::string directory(size, '\0');
        status = c->core->plugin_directory(c->core->user, directory.data(), &size);
        if (!Succeeded(status)) return status;
        while (!directory.empty() && directory.back() == '\0') directory.pop_back();
        const auto assets = std::filesystem::path(std::u8string(directory.begin(), directory.end())) / "assets";
        c->farm.Load(host,assets,c->text);
        c->targets.Load(assets/"farm-egg-points.json");c->report.Bind(c->text);
        if(c->farm.Configured())c->explorer.Bind(host,c->text,c->farm.AuraCompatibility(),c->farm.TipCodes(),c->farm.StateMessage());
        status = c->config.Bind(host, "exploration-tools-settings", Schema());
        if (!Succeeded(status)) return status;
        RestoreSettings(*c);
        c->options.store(std::make_shared<const Settings>(c->settings));
        c->effective = c->settings;
        status = BindHotkeys(*c, host);
        if (!Succeeded(status)) return status;
        std::snprintf(c->filter.data(), c->filter.size(), "%s", c->settings.filter.c_str());
        status = c->lifecycle->register_stop_cleanup(c->lifecycle->user, Cleanup, c.get(), &c->cleanup);
        if (!Succeeded(status)) return status;
        *output = c.release(); return Ok();
    } catch (...) { return Status(CABBIRD_STATUS_V1_FAILED); }
}
CabbirdStatusV1 CABBIRD_CALL Start(void* raw) noexcept {
    try {
        auto& c = *static_cast<Context*>(raw);
        CabbirdWindowSpecV1 spec{sizeof(spec)}; spec.id = StringView(kId);
        const auto title = c.text.Text("window.title", "Exploration Tools"); spec.title = StringView(title);
        spec.initial_width = 740; spec.initial_height = 620; spec.minimum_width = 360; spec.default_open = 1;
        const auto status = c.windows->register_window(c.windows->user, &spec, &c.window);
        if(!Succeeded(status))return status;
        const auto endpoint=c.busy.Bind(c.host);
        if(!Succeeded(endpoint))return endpoint;
        c.running.store(true);return Ok();
    } catch (...) { return Status(CABBIRD_STATUS_V1_FAILED); }
}
CabbirdStatusV1 CABBIRD_CALL Stop(void* raw, std::uint32_t) noexcept {
    try {
        auto& c = *static_cast<Context*>(raw); c.running.store(false);
        const bool settingsSaved = c.config.Stop();
        const bool farmSaved = c.farm.Stop();
        if (GameOwned(c)) return Status(CABBIRD_STATUS_V1_FAILED);
        if (!c.busy.Stop()) return Status(CABBIRD_STATUS_V1_FAILED);
        if (c.cleanup.id) {
            const auto status = c.lifecycle->unregister_stop_cleanup(c.lifecycle->user, c.cleanup);
            if (!Succeeded(status) && status.code != CABBIRD_STATUS_V1_NOT_FOUND) return status;
            c.cleanup = {};
        }
        const bool hotkeysSaved = c.hotkeys.Stop();
        if (!hotkeysSaved || !settingsSaved || !farmSaved) return Status(CABBIRD_STATUS_V1_FAILED);
        if (c.window.id) {
            const auto status = c.windows->release_window(c.windows->user, c.window);
            if (!Succeeded(status) && status.code != CABBIRD_STATUS_V1_NOT_FOUND) return status;
            c.window = {};
        }
        return Ok();
    } catch (...) { return Status(CABBIRD_STATUS_V1_FAILED); }
}
void CABBIRD_CALL Unload(void* raw) noexcept { try { delete static_cast<Context*>(raw); } catch (...) {} }
void CABBIRD_CALL Update(void* raw, double) noexcept {
    try {
        auto& c = *static_cast<Context*>(raw);
        if (!c.running.load()) return;
        if (const auto desired = c.options.load()) c.effective = *desired;
        c.farm.BeginFrame();
        if (!c.hotkeys.Update()) Failure(c, "Exploration feature hotkeys could not be applied");
        ViewUpdate update{c};
        const auto status = c.il2cpp2->with_runtime_v2(c.il2cpp2->user, TickV2, &update);
        cabbird::plugins::usage::Enabled(c.farm.Running(), 16);
        if (Succeeded(status)) c.viewIssue.store(ViewIssue::None);
        else {
            c.model.store(nullptr);
            c.nextSnapshot = 0;
            c.viewIssue.store(update.issue);
            if (status.code != CABBIRD_STATUS_V1_UNAVAILABLE) Failure(c, "Exploration Game callback was refused");
        }
    } catch (...) {}
}
std::string CountText(const Json& value, const char* key) {
    const auto found = value.find(key);
    return found != value.end() && found->is_number() ? found->dump() : "-";
}
struct EggProgress {
    std::string label;
    int total{};
};
EggProgress EggProgressLabel(const Context& c, const Model* model, const Json& metrics) {
    if (model && c.settings.scene && c.settings.scene != model->report.value("current_overview_scene", 0))
        return {c.text.Text("egg.current-map", "Kibo eggs: current map only")};
    const auto counts = metrics.find(exploration::MetricKey(ProgressMetric::KiboEggs));
    if (counts != metrics.end() && counts->contains("count") && counts->at("count").is_number_integer() &&
        counts->contains("total") && counts->at("total").is_number_integer()) {
        const auto done = counts->at("count").get<int>(), total = counts->at("total").get<int>();
        if (done == 0 && total == 0) return {c.text.Text("egg.empty", "Kibo eggs: none confirmed on this map")};
        if (done >= 0 && done <= total) {
            const auto available = std::to_string(total - done), completed = std::to_string(done), identified = std::to_string(total);
            const std::string_view args[]{available, completed, identified};
            return {c.text.Format("egg.progress", "Kibo eggs: {0} available / {1} collected / {2} total", args), total};
        }
    }
    return {c.text.Text("egg.unsynced", "Kibo eggs: progress not synced")};
}
// The host reports the outer window size. Leave room for its margins and
// scroll bar, and wrap entire choices instead of cutting through labels.
struct ActionRow {
    const CabbirdUiServiceV1* ui;
    float width{}, height{}, em{14}, used{};
    explicit ActionRow(const CabbirdUiServiceV1* service) : ui(service) {
        if (ui->get_window_size) ui->get_window_size(ui->user, &width, &height);
        float w{}, h{};
        if (ui->overlay_measure_text) ui->overlay_measure_text(ui->user, StringView("M"), 0, &w, &h);
        if (h > 0) em = h;
    }
    void Next(std::string_view label, bool first = false) {
        if (!ui->overlay_measure_text || !ui->same_line || !width) return;
        float w{}, h{};
        ui->overlay_measure_text(ui->user, StringView(label.substr(0, label.find("##"))), 0, &w, &h);
        const auto size = w + em * 2.3f;
        if (!first && used > 0 && used + size < width - 4 * em) ui->same_line(ui->user, 0, -1);
        else used = 0;
        used += size;
    }
};

void DrawDetailFilters(Context& c, const CabbirdUiServiceV1* ui, const Model* model) {
    const auto metrics = c.settings.metrics;
    constexpr auto gatherables = MetricBit(ProgressMetric::Gatherables);
    constexpr auto eggs = MetricBit(ProgressMetric::KiboEggs);
    const auto line = ui->text_wrapped ? ui->text_wrapped : ui->text;
    if (metrics & MetricBit(ProgressMetric::Starlinks)) {
        if (ui->checkbox(ui->user, StringView(c.text.Text("filter.rare", "Rare kibo only")), &c.settings.rareOnly))
            c.settings.page = 0;
        if (ui->button(ui->user, StringView(c.text.Text("action.radar", "Refresh whole-map kibo radar")), 0, 0)) Queue(c, Command::Radar);
        if (model && model->radarFailed) line(ui->user, StringView(c.text.Text("error.radar", "Radar search failed; refresh to retry")));
    }
    if (metrics & eggs) {
        const std::string labels[]{c.text.Text("filter.all", "All"), c.text.Text("egg.shiny", "Shining eggs"),
            c.text.Text("egg.special", "Unusual eggs"), c.text.Text("egg.normal", "Normal eggs")};
        ActionRow eggRow(ui);
        for (int tier{}; tier < 4; ++tier) {
            const auto label = labels[tier] + "##egg-filter-" + std::to_string(tier);
            eggRow.Next(label);
            const bool clicked = ui->button_selected ? ui->button_selected(ui->user, StringView(label), 0, 0, c.settings.eggFilter == tier, 1) != 0 :
                ui->button(ui->user, StringView(label), 0, 0) != 0;
            if (clicked) { c.settings.eggFilter = tier; c.settings.page = 0; }
        }
    }
    if (!model || !ui->begin_menu || !ui->end_menu) return;
    const auto all = c.text.Text("filter.all", "All");
    const auto openFilter = [&](const std::string& label, const std::string& change) {
        ActionRow space(ui);
        float w{}, h{};
        if (ui->overlay_measure_text) ui->overlay_measure_text(ui->user, StringView(label), 0, &w, &h);
        if (space.width && w + 6 * space.em > space.width) {
            line(ui->user, StringView(label));
            return ui->begin_menu(ui->user, StringView(change), 1);
        }
        return ui->begin_menu(ui->user, StringView(label), 1);
    };
    if (metrics & gatherables) {
        const std::string_view args[]{c.settings.gatherName.empty() ? std::string_view(all) : std::string_view(c.settings.gatherName)};
        const auto label = c.text.Format("filter.resource", "Resource: {0}", args);
        if (openFilter(label, c.text.Text("filter.choose-resource", "Choose resource"))) {
            if (ui->button(ui->user, StringView(all), 0, 0)) { c.settings.gatherName.clear(); c.settings.page = 0; }
            std::set<std::string> names;
            if (model->report.contains("details")) {
                for (const auto& row : model->report["details"]["items"]) {
                    if (RowMetric(row) != ProgressMetric::Gatherables) continue;
                    const auto name = row.find("name");
                    if (name != row.end() && name->is_string() && !name->get_ref<const std::string&>().empty())
                        names.insert(name->get<std::string>());
                }
            }
            for (const auto& name : names) {
                if (ui->button(ui->user, StringView(name), 0, 0)) { c.settings.gatherName = name; c.settings.page = 0; }
            }
            ui->end_menu(ui->user);
        }
    }
    if ((metrics & ~(gatherables | eggs)) && model->report.contains("areas") && model->report["areas"].is_array()) {
        auto selected = all;
        for (const auto& area : model->report["areas"]) {
            if (area.value("id", 0) == c.settings.area && area.contains("name") && area["name"].is_string())
                selected = area["name"].get<std::string>();
        }
        const std::string_view args[]{selected};
        const auto label = c.text.Format("filter.area", "Area: {0}", args);
        if (!openFilter(label, c.text.Text("filter.choose-area", "Choose area"))) return;
        if (ui->button(ui->user, StringView(all), 0, 0)) { c.settings.area = 0; c.settings.page = 0; }
        for (const auto& area : model->report["areas"]) {
            const auto id = area.value("id", 0);
            auto name = area.value("name", std::string{});
            if (name.empty()) {
                const auto number = std::to_string(id);
                const std::string_view values[]{number}; name = c.text.Format("area.id", "Area {0}", values);
            }
            if (ui->button(ui->user, StringView(name + "##area-" + std::to_string(id)), 0, 0)) {
                c.settings.area = id; c.settings.page = 0;
            }
        }
        ui->end_menu(ui->user);
    }
}
void DrawGuide(Context& c, const CabbirdUiServiceV1* ui, const Model& model) {
    if (!model.guideValid || !model.minimapValid || model.mapRadius <= 10 || !ui->overlay_line || !ui->overlay_circle || !ui->overlay_text) return;
    if (model.selection != c.settings.Selection() || !MatchesTarget(c, model.guideRow, c.settings, Fold(c.settings.filter))) return;
    const auto player = ReadPlayer(c.player);
    if (!PlayerValid(player) || player.generation != model.player.generation) return;
    const auto dx = model.target[0] - player.position[0], dy = model.target[1] - player.position[1], dz = model.target[2] - player.position[2];
    const auto distance = std::sqrt(dx * dx + dy * dy + dz * dz);
    const float x = static_cast<float>(dx), y = static_cast<float>(-dz);
    const auto length = std::sqrt(x * x + y * y);
    const float radius = model.mapRadius - 6;
    const float scale = radius / 95.f;
    float px = x * scale, py = y * scale;
    if (length * scale > radius && length > 0) { px = x * radius / length; py = y * radius / length; }
    const float tx = model.mapX + px, ty = model.mapY + py;
    constexpr std::uint32_t accent = 0xffc99dff;
    const cabbird::plugins::HudLayer layer(*ui);
    ui->overlay_line(ui->user, model.mapX, model.mapY, tx, ty, accent, 1.6f);
    ui->overlay_circle(ui->user, tx, ty, 6, accent, 2);
    if (length * scale > radius && length > 0) {
        const float ux = x / length, uy = y / length;
        ui->overlay_line(ui->user, tx, ty, tx - ux * 10 - uy * 5, ty - uy * 10 + ux * 5, accent, 2);
        ui->overlay_line(ui->user, tx, ty, tx - ux * 10 + uy * 5, ty - uy * 10 - ux * 5, accent, 2);
    }
    const auto meters = std::to_string(static_cast<int>(distance));
    const std::string_view args[]{model.targetName, meters};
    const auto label = c.text.Format("guide.target", "{0} - {1} m", args);
    float width{}, height{};
    if (ui->overlay_measure_text) ui->overlay_measure_text(ui->user, StringView(label), 0, &width, &height);
    ui->overlay_text(ui->user, std::max(4.f, model.mapX - width / 2), model.mapY + model.mapRadius + 8, StringView(label), accent, 0);
}
void CABBIRD_CALL Draw(void* raw, const CabbirdUiServiceV1* ui) noexcept {
    try {
        auto& c = *static_cast<Context*>(raw);
        if (!ui || ui->struct_size < offsetof(CabbirdUiServiceV1, item_hover_fraction)) return;
        std::unique_lock settingsLock(c.settingsMutex);
        const auto issue = c.viewIssue.load();
        const auto model = issue == ViewIssue::None ? c.model.load() : nullptr;
        const auto before = c.settings;
        if (model && c.settings.guide) DrawGuide(c, ui, *model);
        const WindowFrame window(c.windows, c.window);
        if (!window) { c.visible.store(false); c.progressVisible.store(false); c.hotkeys.CancelCapture(); return; }
        c.visible.store(true);
        const auto line = ui->text_wrapped ? ui->text_wrapped : ui->text;
        if (issue == ViewIssue::Player) line(ui->user, StringView(c.text.Text("error.player",
            "Regain control of your character. If transformed, finish or leave the challenge")));
        if (issue == ViewIssue::Scene) line(ui->user, StringView(c.text.Text("error.scene", "Enter a scene before using this action")));
        if (issue == ViewIssue::Service) line(ui->user, StringView(c.text.Text("error.service", "Exploration data is unavailable. Try again later")));
        if (model && model->waitingForTip)
            line(ui->user, StringView(c.text.Text("progress.dialog", "Exploration paused. Dismiss the game dialog to resume")));
        bool hotkeys_drawn{}, progress_drawn{};
        struct Capture {
            Context& c; bool& drawn; bool& progress;
            ~Capture() {
                c.progressVisible.store(progress);
                if (!drawn) c.hotkeys.CancelCapture();
            }
        } capture{c, hotkeys_drawn, progress_drawn};
        if (!ui->begin_tab_bar || !ui->end_tab_bar || !ui->begin_tab_item || !ui->end_tab_item ||
            !ui->begin_tab_bar(ui->user, StringView("exploration.tabs"), CABBIRD_UI_TAB_BAR_V1_FITTING_POLICY_SCROLL)) return;
        struct EndBar { const CabbirdUiServiceV1* ui; ~EndBar() { ui->end_tab_bar(ui->user); } } bar{ui};
        const auto tab = [&](std::string label, const char* id, auto&& draw) {
            label += "###" + std::string(id);
            if (ui->begin_tab_item(ui->user, StringView(label), nullptr, 0, 1)) {
                struct EndItem { const CabbirdUiServiceV1* ui; ~EndItem() { ui->end_tab_item(ui->user); } } item{ui};
                draw();
            }
        };
        tab(c.text.Text("tab.explore", "Automatic exploration"), "exploration.auto", [&] {
            const auto stopLabel = c.text.Text("action.stop", "Stop exploration");
            const bool running = model && model->automatic;
            if (running && ui->button(ui->user, StringView(stopLabel), 0, 0)) Queue(c, Command::Stop);
            ui->checkbox(ui->user, StringView(c.text.Text("settings.waypoints", "Waypoints")), &c.settings.waypoints);
            ui->checkbox(ui->user, StringView(c.text.Text("settings.oculi", "Star oculi and eggs")), &c.settings.oculi);
            ui->checkbox(ui->user, StringView(c.text.Text("settings.chests", "Chests")), &c.settings.chests);
            ui->checkbox(ui->user, StringView(c.text.Text("settings.puzzles", "Puzzles")), &c.settings.puzzles);
            ui->checkbox(ui->user, StringView(c.text.Text("settings.books", "Books and voice records")), &c.settings.books);
            ui->checkbox(ui->user, StringView(c.text.Text("settings.claim", "Claim exploration rewards")), &c.settings.claim);
            // 0.35f is slightly below the configuration schema's minimum of 0.35.
            float delay = static_cast<float>(c.settings.delay);
            if (ui->slider_float && ui->slider_float(ui->user, StringView(c.text.Text("settings.delay", "Delay between targets (s)")), &delay, 0.35f, 6.f))
                c.settings.delay = std::clamp(static_cast<double>(delay), 0.35, 6.);
            const auto startLabel = c.text.Text("action.start", "Start exploration");
            const bool start = ui->button_selected ? ui->button_selected(ui->user, StringView(startLabel), 0, 0, model && model->automatic, 1) != 0 :
                ui->button(ui->user, StringView(startLabel), 0, 0) != 0;
            if (start) Queue(c, Command::Start);
            if (!running) {
                ActionRow actions(ui);
                actions.Next(startLabel);
                actions.Next(stopLabel);
                if (ui->button(ui->user, StringView(stopLabel), 0, 0)) Queue(c, Command::Stop);
            }
            if (ui->button(ui->user, StringView(c.text.Text("action.waypoints", "Unlock waypoints")), 0, 0)) Queue(c, Command::Waypoints);
            if (ui->button(ui->user, StringView(c.text.Text("action.claim", "Claim available rewards")), 0, 0)) Queue(c, Command::Claim);
            if (c.automaticFailed.load()) line(ui->user, StringView(c.text.Text("error.automatic", "Exploration failed; check the log and retry")));
            if (model && model->total > 0) {
                const auto done = std::to_string(model->done), total = std::to_string(model->total), skipped = std::to_string(model->skipped);
                if (model->manualSkipped > 0) {
                    const auto count = std::to_string(model->manualSkipped);
                    const std::string_view args[]{done, total, skipped, count};
                    ui->text(ui->user, StringView(c.text.Format("progress.targets-manual", "{0}/{1} - skipped {2} ({3} manual)", args)));
                } else {
                    const std::string_view args[]{done, total, skipped};
                    ui->text(ui->user, StringView(c.text.Format("progress.targets", "{0}/{1} - skipped {2}", args)));
                }
            }
        });
        tab(c.text.Text("tab.progress", "Exploration progress"), "exploration.progress", [&] {
            progress_drawn = true;
            ActionRow tools(ui);
            if (model && model->reportFailed) line(ui->user, StringView(c.text.Text("error.overview", "Cannot read exploration progress; refresh to retry")));
            const auto refresh = c.text.Text("action.refresh", "Refresh overview");
            tools.Next(refresh);
            if (ui->button(ui->user, StringView(refresh), 0, 0)) Queue(c, Command::Refresh);
            const auto selectScene = [&](int scene, std::string label) {
                tools.Next(label);
                label += "##scene-" + std::to_string(scene);
                const bool clicked = ui->button_selected ? ui->button_selected(ui->user, StringView(label), 0, 0, c.settings.scene == scene, 1) != 0 :
                    ui->button(ui->user, StringView(label), 0, 0) != 0;
                if (clicked) { c.settings.scene = scene; c.settings.page = 0; Queue(c, Command::Refresh); }
            };
            selectScene(0, c.text.Text("map.current", "Current map"));
            selectScene(100, c.text.Text("map.sprout", "Sprout Valley"));
            selectScene(101, c.text.Text("map.flis", "Flis City"));
            selectScene(200, c.text.Text("map.halo", "Halo Village"));
            Json metrics = Json::object();
            const auto* overview = model && !model->reportFailed && model->report.contains("region") &&
                model->selection.scene == c.settings.scene ? model.get() : nullptr;
            if (overview && overview->report.contains("area_overview") && overview->report["area_overview"].is_object())
                metrics = overview->report["area_overview"].value("metrics", Json::object());
            const auto eggs = EggProgressLabel(c, overview, metrics);
            std::array<std::string, std::size(kMetricLabels)> metricNames;
            for (std::size_t index{}; index < std::size(kMetricLabels); ++index) {
                const auto metric = static_cast<ProgressMetric>(index + 1);
                const auto& [key, fallback] = kMetricLabels[index];
                const auto id = exploration::MetricKey(metric);
                const auto bit = MetricBit(metric);
                auto& name = metricNames[index];
                name = c.text.Text(key, fallback);
                std::string label;
                if (metric == ProgressMetric::KiboEggs) label = eggs.label;
                else if (const auto counts = metrics.find(id); counts != metrics.end()) {
                    const auto count = CountText(*counts, "count"), total = CountText(*counts, "total");
                    const std::string_view args[]{name, count, total}; label = c.text.Format("metric.count", "{0}: {1}/{2}", args);
                } else label = name;
                tools.Next(label, index == 0);
                label += "##metric-" + std::to_string(index);
                int selected = c.settings.collectionGroup < 0 && (c.settings.metrics & bit);
                const bool clicked = ui->button_selected ? ui->button_selected(ui->user, StringView(label), 0, 0, selected, 1) != 0 :
                    ui->checkbox(ui->user, StringView(label), &selected) != 0;
                if (clicked) {
                    if (c.settings.collectionGroup >= 0) c.settings.metrics |= bit;
                    else c.settings.metrics ^= bit;
                    c.settings.collectionGroup = -1;
                    c.settings.page = 0;
                }
            }
            if (ui->button(ui->user, StringView(c.text.Text("collection.targets", "Collection targets")), 0, 0)) {
                c.settings.collectionGroup = 0; c.settings.page = 0;
            }
            if (c.settings.collectionGroup >= 0) {
                const Metric groups[]{
                    {"all", "collection.all", "All groups"}, {"chests", "collection.chests", "Chests"},
                    {"puzzles", "collection.puzzles", "Puzzles and oculi"}, {"resources", "collection.resources", "Resources"},
                    {"eggs", "collection.eggs", "Kibo eggs"}, {"creatures", "collection.creatures", "Kibo and monsters"},
                    {"waypoints", "collection.waypoints", "Waypoints"}, {"facilities", "collection.facilities", "Fishing and field facilities"}};
                for (int group{}; group < static_cast<int>(std::size(groups)); ++group) {
                    const auto label = c.text.Text(groups[group].key, groups[group].fallback) + "##collect-group-" + groups[group].id;
                    tools.Next(label, group == 0);
                    const bool clicked = ui->button_selected ? ui->button_selected(ui->user, StringView(label), 0, 0, c.settings.collectionGroup == group, 1) != 0 :
                        ui->button(ui->user, StringView(label), 0, 0) != 0;
                    if (clicked) { c.settings.collectionGroup = group; c.settings.page = 0; }
                }
                if (c.settings.collectionGroup == 0 || c.settings.collectionGroup == 5) {
                    if (ui->button(ui->user, StringView(c.text.Text("action.radar", "Refresh whole-map kibo radar")), 0, 0)) Queue(c, Command::Radar);
                }
            } else DrawDetailFilters(c, ui, model && model->selection == c.settings.Selection() ? model.get() : nullptr);
            if (ui->checkbox(ui->user, StringView(c.text.Text("settings.hide-done", "Hide completed and inactive targets")), &c.settings.hideDone))
                c.settings.page = 0;
            ui->checkbox(ui->user, StringView(c.text.Text("settings.available-only", "Next target: active and incomplete only")), &c.settings.availableOnly);
            ui->checkbox(ui->user, StringView(c.text.Text("settings.guide", "Minimap guide to nearest target")), &c.settings.guide);
            if (ui->input_text && ui->input_text(ui->user, StringView(c.text.Text("settings.filter", "Name or ID")), c.filter.data(), c.filter.size(), 0)) {
                c.settings.filter = c.filter.data(); c.settings.page = 0;
            }
            if (!c.settings.filter.empty() && ui->button(ui->user,
                StringView(c.text.Text("action.clear-search", "Clear search") + "##explore-clear"), 0, 0)) {
                c.settings.filter.clear();
                c.filter.fill(0);
                c.settings.page = 0;
            }
            const auto nextLabel = c.text.Text("action.next-target", "Teleport to next matching target");
            const auto selection = c.settings.Selection();
            const bool targetsReady = model && model->selection == selection && !model->reportFailed && model->report.contains("details");
            const bool next = ui->button_enabled ? ui->button_enabled(ui->user, StringView(nextLabel), 0, 0, targetsReady) != 0 :
                ui->button(ui->user, StringView(nextLabel), 0, 0) != 0;
            if (next && targetsReady) Queue(c, Command::NextTarget);
            if (ui->button(ui->user, StringView(c.text.Text("action.reset-visited", "Reset visited targets")), 0, 0)) Queue(c, Command::ResetVisited);
            if (targetsReady && c.noNextTarget.load()) line(ui->user, StringView(c.text.Text("error.no-target", "No unvisited target matches the filters")));
            if (targetsReady) {
                const auto& detail = model->report["details"];
                if (detail.contains("items") && detail["items"].is_array()) {
                    const bool showCategory = std::popcount(selection.metrics) > 1;
                    std::vector<const Json*> rows;
                    const auto filter = Fold(c.settings.filter);
                    const bool showEggMatches = eggs.total > 0 &&
                        (selection.collectionGroup == 4 || (selection.metrics & MetricBit(ProgressMetric::KiboEggs)));
                    std::size_t eggMatches{};
                    for (const auto& row : detail["items"]) {
                        if (!MatchesTarget(c, row, c.settings, filter)) continue;
                        rows.push_back(&row);
                        if (showEggMatches && (selection.collectionGroup == 4 || RowMetric(row) == ProgressMetric::KiboEggs))
                            ++eggMatches;
                    }
                    if (showEggMatches) {
                        const auto matched = std::to_string(eggMatches);
                        const std::string_view args[]{matched};
                        line(ui->user, StringView(c.text.Format("egg.filtered", "Kibo egg details: {0} matching filters", args)));
                    }
                    if (rows.empty()) {
                        c.settings.page = 0;
                        line(ui->user, StringView(!selection.metrics && selection.collectionGroup < 0 ?
                            c.text.Text("target.choose", "Select at least one category or collection group.") :
                            c.text.Text("target.none", "No matching targets. Change the filters or map.")));
                        return;
                    }
                    constexpr std::size_t pageSize = 40;
                    std::size_t page = c.settings.page;
                    DrawPageControls(ui, c.text, rows.size(), pageSize, page, "explore-top");
                    c.settings.page = static_cast<std::uint32_t>(page);
                    const auto first = page * pageSize;
                    const auto end = std::min(rows.size(), first + pageSize);
                    const bool child = end - first > 6 && ui->begin_child && ui->end_child && tools.height > 0;
                    const auto list = "##explore-targets-" + std::to_string(page);
                    const bool drawList = !child || ui->begin_child(ui->user, StringView(list), 0,
                        std::min(tools.height * .65f, 24.f * tools.em), CABBIRD_UI_CHILD_V1_NONE);
                    struct EndList {
                        const CabbirdUiServiceV1* ui;
                        bool child, table{};
                        ~EndList() {
                            if (table) ui->end_table(ui->user);
                            if (child) ui->end_child(ui->user);
                        }
                    } scope{ui, child};
                    if (!drawList) return;
                    const bool table = tools.width >= 46 * tools.em + 64 && ui->begin_table && ui->table_next_row &&
                                       ui->table_next_column && ui->end_table;
                    if (table) {
                        if (!ui->begin_table(ui->user, StringView("exploration.targets"), 4, 0, 0, 0)) return;
                        scope.table = true;
                        ui->table_next_row(ui->user);
                        for (const auto& label : {c.text.Text("table.name", "Target"), c.text.Text("table.id", "ID"),
                                 c.text.Text("table.state", "State"), c.text.Text("table.action", "Action")}) {
                            ui->table_next_column(ui->user);
                            line(ui->user, StringView(label));
                        }
                    }
                    for (std::size_t index = first; index < end; ++index) {
                        const auto& row = *rows[index];
                        const auto id = std::to_string(row.value<std::int64_t>("id", 0));
                        const auto metric = RowMetric(row);
                        auto name = RowName(c, row);
                        if (showCategory && MetricBit(metric)) {
                            const std::string_view args[]{name, metricNames[static_cast<unsigned>(metric) - 1]};
                            name = c.text.Format("target.with-category", "{0} ({1})", args);
                        }
                        const auto state = Completed(row) ? c.text.Text("state.complete", "Completed") :
                            !Available(row) ? c.text.Text("state.inactive", "Inactive") :
                            row.contains("completed") && row["completed"].is_boolean() ?
                                c.text.Text("state.incomplete", "Incomplete") : c.text.Text("state.unknown", "Unverified");
                        if (table) {
                            ui->table_next_row(ui->user);
                            for (const auto value : {std::string_view(name), std::string_view(id), std::string_view(state)}) {
                                ui->table_next_column(ui->user);
                                line(ui->user, StringView(value));
                            }
                            ui->table_next_column(ui->user);
                        } else {
                            if (index != first && ui->separator) ui->separator(ui->user);
                            line(ui->user, StringView(name));
                            const std::string_view args[]{id, state};
                            line(ui->user, StringView(c.text.Format("target.caption", "ID {0} · {1}", args)));
                        }
                        // Live-pet positions are estimates for the guide only.
                        if (!CanMoveToTarget(row)) {
                            if (row.value("source", std::string{}) == "live-pet")
                                line(ui->user, StringView(c.text.Text("target.approximate", "Approximate position · guide only")));
                            continue;
                        }
                        const auto category = std::to_string(static_cast<unsigned>(metric));
                        const auto label = c.text.Text("action.teleport", "Teleport") + "##explore-" + category + "-" + id;
                        if (ui->button(ui->user, StringView(label), 0, 0)) {
                            auto intent = std::make_shared<Intent>(); intent->command = Command::Teleport;
                            intent->position[0] = row["x"].get<double>(); intent->position[1] = row["y"].get<double>(); intent->position[2] = row["z"].get<double>();
                            intent->generation = model->player.generation;
                            intent->scene = model->report.at("region").value("scene_id", 0); Queue(c, std::move(intent));
                        }
                    }
                }
            }
        });
        if (before != c.settings) {
            c.noNextTarget.store(false);
            c.options.store(std::make_shared<const Settings>(c.settings));
            if (!c.config.Queue(Json(c.settings))) Failure(c, "Exploration settings could not be queued for saving");
        }
        settingsLock.unlock();
        tab(c.text.Text("farm.title", "Automatic collection"), "exploration.collection", [&] {
            c.farm.Draw(ui, exploration_farm::Farm::Page::Collection);
        });
        tab(c.text.Text("tab.pickup", "Range pickup"), "exploration.pickup", [&] {
            c.farm.Draw(ui, exploration_farm::Farm::Page::Pickup);
        });
        tab(c.text.Text("tab.aura", "Collection combat aura"), "exploration.aura", [&] {
            c.farm.Draw(ui, exploration_farm::Farm::Page::Aura);
        });
        tab(c.text.Text("hotkeys.title", "Hotkeys"), "exploration.hotkeys", [&] {
            hotkeys_drawn = true;
            c.hotkeys.Draw(ui, false);
        });
    } catch (...) {}
}
} // namespace
CABBIRD_SDK_EXPORT CabbirdStatusV1 CABBIRD_CALL CabbirdPluginEntryV1(CabbirdPluginDescriptorV1* d) {
    if (!d || d->struct_size < sizeof(*d)) return {CABBIRD_STATUS_V1_INVALID_ARGUMENT, 0, {}};
    *d = {sizeof(*d), CABBIRD_PLUGIN_API_V1_MAJOR, CABBIRD_PLUGIN_API_V1_MINOR,
        sdk::StringView(kId), sdk::StringView("Exploration Tools"), sdk::StringView("Cabbird / sunxiaoshou / Sakuya / z1364525045 / CarolBicsi"),
        sdk::StringView("1.2.4"), Load, Start, Stop, Unload, Update, Draw};
    cabbird::plugins::usage::Attach(*d);
    return sdk::Ok();
}
