#include "../shared/activity_provider.hpp"
#include "cabbird/plugin_support/responsive_list.hpp"
#include "cabbird/plugin_support/spatial.hpp"
#include "cabbird/plugin_support/page_controls.hpp"
#include "cabbird/plugin_support/feature_hotkeys.hpp"
#include "cabbird/sdk/services/game_lifecycle.h"
#include "cabbird/sdk/services/player_motion.h"
#include "cabbird/sdk/profile.hpp"
#include "cabbird/map/map_runtime.hpp"
#include "saved_points.hpp"
#include "point_hotkeys.hpp"
#include "cabbird/map/map_shortcut.hpp"
#include "cabbird/map/teleport_receipt.hpp"
#include "tracked_access.hpp"
#include "task_targets.hpp"
#include "trial_entrance.hpp"

#include <Windows.h>
#include <shellapi.h>

#include <algorithm>
#include <array>
#include <cmath>
#include <ranges>
#include <span>
#include <utility>
#include <vector>

namespace {
using namespace cabbird::plugins;
struct Settings {
    int relative{1}, setRotation{}, trackRoles{};
    // Whether the game is asked to take the player to another map when the
    // traced task stands in one.
    int crossMap{1};
    int snapGround{}, closeMap{1}, mapGround{1}, ctrlMapClick{};
    std::uint32_t mapKey{}, pointPage{};
    std::string pointFile{"teleport-points.json"};
    std::string pointFilter, roleFilter, markFilter;
    std::array<double, 3> position{}, rotation{};
    std::uint32_t page{}, pageSize{8}, trackedKey{}, tracedKey{}, sideKey{};
    float width{600}, height{670};
    int watchCoordinates{1};
    bool operator==(const Settings&) const = default;
};
NLOHMANN_DEFINE_TYPE_NON_INTRUSIVE_WITH_DEFAULT(Settings, relative, setRotation, trackRoles, crossMap,
                                                snapGround, closeMap, mapGround, ctrlMapClick, mapKey, pointFile, pointFilter, pointPage,
                                                roleFilter, markFilter,
                                                position, rotation, page, pageSize, trackedKey, tracedKey, sideKey,
                                                width, height, watchCoordinates)
Json Schema() {
    auto schema = ObjectSchema({{"relative", ToggleSchema()},
                         {"watchCoordinates", ToggleSchema()},
                         {"setRotation", ToggleSchema()},
                         {"trackRoles", ToggleSchema()},
                         {"crossMap", ToggleSchema()},
                         {"snapGround", ToggleSchema()}, {"closeMap", ToggleSchema()}, {"mapGround", ToggleSchema()},
                         {"ctrlMapClick", ToggleSchema()},
                         {"mapKey", {{"type", "integer"}, {"minimum", 0}, {"maximum", 255}}},
                         {"pointFile", {{"type", "string"}, {"minLength", 1}, {"maxLength", 240}}},
                         {"pointFilter", {{"type", "string"}, {"maxLength", 160}}},
                         {"pointPage", {{"type", "integer"}, {"minimum", 0}, {"maximum", 10000}}},
                         {"position", ArraySchema(3, NumberSchema(-1e6, 1e6))},
                         {"rotation", ArraySchema(3, NumberSchema(-1e6, 1e6))},
                         {"page", {{"type", "integer"}, {"minimum", 0}, {"maximum", 1000000}}},
                         {"pageSize", {{"type", "integer"}, {"minimum", 1}, {"maximum", 64}}},
                         {"trackedKey", {{"type", "integer"}, {"minimum", 0}, {"maximum", 255}}},
                         {"tracedKey", {{"type", "integer"}, {"minimum", 0}, {"maximum", 255}}},
                         {"sideKey", {{"type", "integer"}, {"minimum", 0}, {"maximum", 255}}},
                         {"width", NumberSchema(100, 8192)},
                         {"height", NumberSchema(100, 8192)}});
    // Existing version-2 documents predate the new optional settings.
    for (const auto* key : {"roleFilter", "markFilter"})
        schema["properties"][key] = Json{{"type", "string"}, {"maxLength", 160}};
    auto& required = schema["required"];
    for (const auto* key : {"watchCoordinates", "snapGround", "closeMap", "mapGround", "ctrlMapClick", "mapKey", "pointFile", "pointFilter", "pointPage"})
        std::erase_if(required.get_ref<Json::array_t&>(), [&](const auto& value) { return value == key; });
    return schema;
}
bool Valid(const Settings& s) {
    return Toggle(s.relative) && Toggle(s.setRotation) && Toggle(s.trackRoles) && Toggle(s.watchCoordinates) &&
           Toggle(s.crossMap) && Toggle(s.snapGround) && Toggle(s.closeMap) && Toggle(s.mapGround) &&
           Toggle(s.ctrlMapClick) && s.mapKey <= 255 &&
           !s.pointFile.empty() && s.pointFile.size() <= 240 && s.pointFilter.size() <= 160 && s.pointPage <= 10000 &&
           s.roleFilter.size() <= 160 && s.markFilter.size() <= 160 &&
           InRange(s.position, -1e6, 1e6) && InRange(s.rotation, -1e6, 1e6) && s.page <= 1000000 &&
           s.pageSize >= 1 && s.pageSize <= 64 && Range(s.width, 100, 8192) && Range(s.height, 100, 8192) &&
           s.trackedKey <= 255 && s.tracedKey <= 255 && s.sideKey <= 255;
}
struct Intent {
    bool controlled{};
    bool ground{};
    std::int32_t pointScene{};
    EntityMove move;
};
struct Model {
    CabbirdUnityPlayerSnapshotV1 player{sizeof(player)};
    std::shared_ptr<const EntityFrame> roles;
    std::shared_ptr<const EntityIdentities> identities;
};
struct Vector3 {
    float x{}, y{}, z{};
};
struct TrackedTarget {
    enum class Status { NotRead, Tracking, Idle, Failed };
    Status status{Status::NotRead};
    std::array<double, 3> position{};
    std::int32_t id{}, node_type{}, world_map_id{}, scene_id{};
    std::uint64_t generation{};
    std::string name;
};
// A player-placed map marker. The game keeps these in MapStore.m_markInfoDic, not in
// curTargetInfo: tracing a marker only sets a per-map flag there and leaves the position zero.
struct MapMark {
    std::uint32_t map_id{}, mark_id{};
    std::array<double, 3> position{};
    std::string notes;
};

// Render-only view of one immutable marker snapshot. Retain indices rather
// than copying every marker and its notes into a sorted list on every frame.
struct MarkRows {
    using List = std::vector<MapMark>;
    using Row = std::pair<double, std::size_t>;
    std::weak_ptr<const List> source;
    std::array<double, 3> origin{};
    std::uint32_t scene{};
    std::vector<Row> rows;
    std::string filter;
    std::size_t sortedCount{};

    std::span<const Row> Select(const std::shared_ptr<const List>& marks, std::uint32_t currentScene,
                                const std::array<double, 3>& position, std::size_t limit = 12,
                                std::string_view query = {}) {
        const auto shown = std::min(limit, marks->size());
        if (scene == currentScene && origin == position && source.lock() == marks &&
            filter == query && sortedCount == shown) return rows;
        rows.resize(shown);

        // Scene 101 can also be stored as map 101000. Keep the old fallback
        // when no marker matches the current scene in either format.
        const auto here = [currentScene](const MapMark& m) {
            return m.map_id == currentScene || m.map_id / 1000u == currentScene;
        };
        const bool separate = currentScene != 0 && std::any_of(marks->begin(), marks->end(), here);
        auto candidates = std::views::iota(std::size_t{}, marks->size()) |
            std::views::filter([&](std::size_t i) {
                return query.empty() || (*marks)[i].notes.find(query) != std::string::npos;
            }) |
            std::views::transform([&](std::size_t i) -> Row {
                const auto& m = (*marks)[i];
                if (separate && !here(m)) return {-1.0, i};
                const auto dx = m.position[0] - position[0];
                const auto dy = m.position[1] - position[1];
                const auto dz = m.position[2] - position[2];
                return {dx * dx + dy * dy + dz * dz, i};
            });
        const auto sorted = std::ranges::partial_sort_copy(candidates, rows, [](const Row& a, const Row& b) {
            if ((a.first < 0) != (b.first < 0)) return a.first >= 0;
            return a < b;
        });
        rows.erase(sorted.out, rows.end());
        filter = query;
        sortedCount = shown;
        for (std::size_t i{}; i < rows.size(); ++i)
            if (rows[i].first >= 0) rows[i].first = std::sqrt(rows[i].first);
        source = marks;
        scene = currentScene;
        origin = position;
        return rows;
    }
};
enum class PointFileOperation { Import, Export, OpenDirectory };
struct PointFileRequest {
    PointFileOperation operation{};
    std::string file;
    std::shared_ptr<const player_teleport::SavedPoints::List> points;
};
struct Context {
    player_teleport::MapShortcut ctrlClick{CABBIRD_INPUT_MODIFIER_V1_CONTROL};
    explicit Context(const CabbirdHostApiV1* host) : text(host) {}
    cabbird::sdk::Localizer text;
    ConfigStore config;
    FeatureHotkeys hotkeys;
    const CabbirdGameLifecycleServiceV1* lifecycle{};
    CabbirdGenerationHandleV1 cleanup{};
    const CabbirdCoreServiceV1* core{};
    const CabbirdUiServiceV1* ui{};
    const CabbirdUnityPlayerServiceV1* player{};
    const CabbirdUnityPlayerTeleportServiceV1* teleport{};
    const CabbirdUnityEntitiesServiceV1* entities{};
    const CabbirdUnityTransformServiceV1* transforms{};
    const CabbirdIl2CppServiceV2* mapIl2cpp{};
    const CabbirdUnityPlayerMotionServiceV1* motion{};
    const CabbirdStorageServiceV1* storage{};
    const CabbirdSchedulerServiceV1* scheduler{};
    player_teleport::SavedPoints savedPoints;
    std::optional<player_teleport::SavedPoint> removingPoint;
    std::size_t markPage{};
    player_teleport::PointHotkeys pointKeys;
    const CabbirdInputServiceV1* input{};
    player_teleport::MapClick mapClick; // Game domain only
    std::atomic<std::shared_ptr<const player_teleport::SelectedDestination>> selectedMapPoint;
    std::atomic_bool selectedTeleport{}, mapGround{true};
    double checkMapAfter{};
    player_teleport::MapRuntime mapRuntime; // Game domain only.
    std::string stateDirectory;
    std::array<char, 161> pointName{};
    std::array<char, 241> pointFile{};
    std::array<char, 161> pointFilter{};
    std::atomic<std::shared_ptr<const std::string>> savePointName, extraError;
    std::atomic<std::shared_ptr<const player_teleport::SavedPoint>> savedTeleport;
    std::atomic_bool mapTeleport{}, mapClose{true}, ctrlMapClick{}, fileBusy{};
    bool ctrlShortcutRequested{}; // Game domain only
    std::atomic_bool groundEnabled{}, crossMapEnabled{true};
    std::mutex fileMutex;
    std::optional<PointFileRequest> fileRequest;
    std::optional<EntityMove> groundMove;
    std::array<double, 3> groundReturn{};
    std::array<double, 3> groundHold{};
    bool groundKnownHeight{true};
    float groundSearchHeight{200};
    std::optional<std::int32_t> collisionMask;
    std::string groundProfileError;
    double groundRemaining{}, groundPoll{};
    bool cursorMove{};
    std::uint16_t controlledUsage{}; // Carried across the streaming hold until the final write receipt.
    int cursorPollFrames{};
    std::mutex settingsMutex;
    Settings settings, effective;
    // Invalid edits stay visible without replacing usable coordinates in the saved profile.
    std::optional<std::array<double, 3>> invalidPosition, invalidRotation;
    int selectedTab{};
    bool compactTabs{}, showTargetDetails{};
    // Cabbird's archived PlayerCoords reading. Protected by settingsMutex,
    // independent of the live Model used for targeting and movement.
    CabbirdUnityPlayerSnapshotV1 coordinateReading{sizeof(coordinateReading)};
    bool refreshCoordinates{};
    std::atomic_bool readPositionRequested{}, coordinateTeleportRequested{};
    std::atomic_bool tracking{}, rescan{}, busy{};
    std::atomic_bool readTracked{}, teleportTracked{}, hotkeyTeleport{};
    // Manual map markers: read on demand, then teleport by index (position captured on the UI thread).
    std::atomic_bool readMarks{};
    std::atomic_bool readTracedTarget{}, readSideTarget{};
    std::atomic_bool markTeleport{};
    std::atomic<float> markX{}, markY{}, markZ{};
    std::atomic<std::shared_ptr<const std::vector<MapMark>>> marks;
    MarkRows markRows;
    // Map the player is in right now (MapService.m_Local.m_CacheMapId); markers of other maps are
    // listed but their distance is meaningless.
    std::atomic<std::uint32_t> currentMapId{};
    // Resolved targets: the main-line task is always traced, a side task only when chosen, so they
    // are read and teleported independently.
    std::atomic_bool tracedTargetValid{};
    std::array<player_teleport::TaskPositionCache, 2> taskPositionCache; // Game domain only.
    std::atomic<std::int32_t> tracedTargetTask{};
    std::atomic<double> tracedTargetX{}, tracedTargetY{}, tracedTargetZ{};
    std::atomic_bool teleportTracedTarget{}, hotkeyTracedTarget{};
    // The traced task stands in another map, so the game has to take the
    // player there instead of the player being moved inside the map.
    std::atomic_bool tracedTargetCrossMap{};
    std::int32_t tracedScene{}; // Game only
    player_teleport::TaskTransfer transfer;
    std::atomic_bool transferTracedTarget{};
    // The question of the game is answered a moment after it was asked.
    std::atomic_bool confirmTransfer{};
    // The jump screen has to be confirmed once per transfer, or it is pressed again every tick.
    // The map page stalls while it opens, so the press waits until the page has been seen twice,
    // and is repeated once at most if the game never asks its question.
    std::int32_t jumpAttempts{};
    double jumpTimer{};
    std::int32_t pageSeen{};
    // After a cross-map jump the map changes; the target is read and teleported again once it does.
    std::atomic_bool awaitingArrival{};
    double arrivalTimer{};
    double arrivalDeadline{};
    // Right after a scene change the player is not readable for a moment; the target read waits for it.
    std::atomic_bool awaitingRead{};
    // After the jump the game is still placing the player; a write in that window is ignored.
    std::atomic_bool settleArmed{};
    double settleTimer{};
    std::atomic_bool verifyArmed{};
    // Counts the reads of one click. The first read of the game can still answer with the step that
    // was just finished, so a click reads once more before anything is moved.
    int confirmReads{};
    // The last place the plugin moved the player to. A read that answers with it again is the step
    // that was just finished, so only that case is worth a second look before moving.
    std::array<double, 3> lastMoveTarget{};
    bool lastMoveValid{};
    // Where the player stood when the teleport was queued. The check asks whether the player moved
    // at all, not whether the landing point equals the target: a dungeon floor or a wall can leave a
    // few metres between the two, and repeating the write would only move the player again.
    std::array<double, 3> verifyFrom{};
    double verifyTimer{};
    std::array<double, 3> expected{};
    std::int32_t retries{};
    double readDeadline{};
    double confirmDelay{};
    double confirmWait_{};
    // Display names, read from the task metadata the manager already loads.
    std::atomic<std::shared_ptr<const std::string>> tracedTargetName;
    std::atomic<std::shared_ptr<const std::string>> sideTargetName;
    std::atomic_bool sideTargetValid{};
    std::atomic<std::shared_ptr<const player_teleport::TrialEntrance>> trial;
    bool firstUpdate{}; // Start, then Game only.
    bool inspectTrialOnArrival{}; // Game only, one check per distant read.
    std::atomic<std::int32_t> sideTargetTask{};
    std::atomic<double> sideTargetX{}, sideTargetY{}, sideTargetZ{};
    std::atomic_bool teleportSideTarget{}, hotkeySideTarget{};
    CabbirdGenerationHandleV1 motionHold{};
    double holdRemaining{};
    std::atomic<std::shared_ptr<const Intent>> intent;
    std::atomic<std::shared_ptr<const Model>> model;
    std::atomic<std::shared_ptr<const TrackedTarget>> tracked;
    std::shared_ptr<const EntityFrame> gameRoles;
    std::shared_ptr<const EntityIdentities> gameIdentities;
    EntityMover mover;
    std::optional<EntityMove> controlled;
    player_teleport::TeleportReceipt receipt;
    std::uint64_t readGeneration{};
    double scanRemaining{}, scanStep{}, trackingElapsed{};
    std::uint64_t scene{};
    bool windowInitialized{}, worldActive{};
};
void LogFailure(Context& c, std::string_view message) {
    if (c.core && c.core->log)
        c.core->log(c.core->user, CABBIRD_CORE_LOG_LEVEL_V1_WARNING, StringView(message));
}
void LogInfo(Context& c, std::string_view message) {
    if (c.core && c.core->log)
        c.core->log(c.core->user, CABBIRD_CORE_LOG_LEVEL_V1_INFO, StringView(message));
}
void PublishEffectiveLocked(Context& c) noexcept {
    c.tracking.store(c.effective.trackRoles != 0);
    c.groundEnabled.store(c.effective.snapGround != 0);
    c.mapClose.store(c.effective.closeMap != 0);
    c.ctrlMapClick.store(c.effective.ctrlMapClick != 0);
    c.mapGround.store(c.effective.mapGround != 0);
    c.crossMapEnabled.store(c.effective.crossMap != 0);
    cabbird::plugins::usage::Enabled(c.effective.watchCoordinates != 0, 32);
}
void SaveSettingsLocked(Context& c) {
    if (!c.config.Queue(Json(c.settings)))
        LogFailure(c,c.text.Text("error.save","Could not save player teleport settings"));
}
void SetToggle(Context& c, int Settings::* member, bool value, bool transient) {
    std::scoped_lock lock(c.settingsMutex);
    c.effective.*member = value ? 1 : 0;
    PublishEffectiveLocked(c);
    if (!transient && c.settings.*member != (value ? 1 : 0)) {
        c.settings.*member = value ? 1 : 0;
        SaveSettingsLocked(c);
    }
}
// Draw owns settingsMutex while editing its controls.
void DrawToggle(Context& c, const char* key, const char* english, int Settings::* member) {
    int value = c.settings.*member;
    if (c.ui->checkbox(c.ui->user,StringView(c.text.Text(key,english)),&value)) {
        c.settings.*member = c.effective.*member = value;
        PublishEffectiveLocked(c);
    }
}
Settings IntentSettingsLocked(Context& c) {
    auto value = c.settings;
    value.relative = c.effective.relative;
    value.setRotation = c.effective.setRotation;
    value.snapGround = c.effective.snapGround;
    return value;
}
void ExtraFailure(Context& c, std::string message) {
    LogFailure(c, message);
    c.extraError.store(std::make_shared<const std::string>(std::move(message)));
}
bool TrackedPositionReady(const TrackedTarget& target) noexcept {
    return target.status == TrackedTarget::Status::Tracking &&
           std::isfinite(target.position[0]) && std::isfinite(target.position[1]) &&
           std::isfinite(target.position[2]) &&
           (target.position[0] != 0.0 || target.position[1] != 0.0 || target.position[2] != 0.0);
}
bool ReleaseMotionHold(Context& c) {
    if (!c.motion || c.motionHold.id == 0) {
        c.motionHold = {};
        c.holdRemaining = 0;
        return true;
    }
    const auto status = c.motion->release(c.motion->user, c.motionHold);
    if (!Succeeded(status) && status.code != CABBIRD_STATUS_V1_NOT_FOUND) {
        LogFailure(c, Format(c.text, "error.hold_release", "Could not release the movement hold (status {0})",
                             {std::to_string(status.code)}));
        return false;
    }
    c.motionHold = {};
    c.holdRemaining = 0;
    return true;
}
bool BeginMotionHold(Context& c, const CabbirdUnityPlayerSnapshotV1& player) {
    if (!c.motion || !c.motion->acquire) {
        LogFailure(c, c.text.Text("error.hold_unavailable", "Player movement hold is unavailable"));
        return false;
    }
    if (!ReleaseMotionHold(c)) return false;
    CabbirdUnityPlayerMotionRequestV1 request{sizeof(request)};
    request.mode = CABBIRD_UNITY_PLAYER_MOTION_V1_HOLD_POSITION;
    request.entity_id = player.entity_id;
    CabbirdGenerationHandleV1 handle{};
    const auto status = c.motion->acquire(c.motion->user, &request, &handle);
    if (!Succeeded(status)) {
        LogFailure(c, Format(c.text, "error.hold", "Could not hold the player in place (status {0})",
                             {std::to_string(status.code)}));
        return false;
    }
    c.motionHold = handle;
    c.holdRemaining = 5.0;
    return true;
}
void ReportMoveFailure(Context& c, MoveState state) {
    std::string message;
    switch (state) {
        case MoveState::Held:
            cabbird::plugins::usage::Used(2048);
            return;
        case MoveState::Reverted:
            message = c.text.Text("result.reverted", "The game moved the entity away from the target");
            break;
        case MoveState::Unavailable:
            message = c.text.Text("result.unavailable", "Teleport service unavailable");
            break;
        case MoveState::Refused:
            message = c.text.Text("result.refused", "The game or host refused the teleport");
            break;
        case MoveState::Invalid:
            message = c.text.Text("result.invalid", "Coordinates must be finite and within +/-1e6");
            break;
        default:
            return;
    }
    LogFailure(c, message);
}
void Queue(Context& c, const Model& model, std::uint64_t entity, bool controlled) {
    if (c.invalidPosition || (c.effective.setRotation && c.invalidRotation)) return;
    if (!controlled && (!model.identities || !model.identities->contains(entity)))
        return;
    bool expected = false;
    if (!c.busy.compare_exchange_strong(expected, true))
        return;
    auto intent = std::make_shared<Intent>();
    const auto settings = IntentSettingsLocked(c);
    intent->controlled = controlled;
    intent->ground = controlled && settings.snapGround != 0;
    intent->move.entity = entity;
    intent->move.scene = model.player.generation;
    intent->move.player = model.player.entity_id;
    intent->move.kind = settings.relative ? MoveKind::Relative : MoveKind::Absolute;
    intent->move.position = settings.position;
    intent->move.setRotation = settings.setRotation != 0;
    intent->move.rotation = settings.rotation;
    if (!controlled)
        intent->move.identity = model.identities->at(entity);
    c.intent.store(std::move(intent));
}
void QueueToPosition(Context& c, const CabbirdUnityPlayerSnapshotV1& player,
                     const std::array<double, 3>& position) {
    bool expected = false;
    if (!c.busy.compare_exchange_strong(expected, true))
        return;
    auto intent = std::make_shared<Intent>();
    intent->controlled = true;
    intent->move.entity = player.entity_id;
    intent->move.scene = player.generation;
    intent->move.player = player.entity_id;
    intent->move.kind = MoveKind::Absolute;
    intent->move.position = position;
    intent->move.setRotation = false;
    c.intent.store(std::move(intent));
}
void StartTrackedTeleport(Context& c, const CabbirdUnityPlayerSnapshotV1& player, const TrackedTarget& target) {
    if (!TrackedPositionReady(target)) {
        LogFailure(c, c.text.Text("log.no_tracked_target", "No tracked target is available for teleport"));
        return;
    }
    if (!c.busy.load(std::memory_order_relaxed))
        BeginMotionHold(c, player);
    QueueToPosition(c, player, target.position);
    if (!c.busy.load(std::memory_order_relaxed))
        ReleaseMotionHold(c);
}
enum class MapOperation { Cursor, Select, OpenWorld, Ground, CurrentWorld, Close };
struct MapCall {
    Context& owner;
    MapOperation operation{};
    std::array<double, 3> position{};
    std::int32_t world{};
    bool found{};
    std::string error;
    bool knownHeight{true}, requireCollision{true}, immediate{true}, prepareHold{};
    float searchHeight{200};
    std::array<double, 3> hold{};
    player_teleport::Vec2 click{};
};
CabbirdStatusV1 CABBIRD_CALL MapCallback(void* raw, const CabbirdIl2CppApiV2* api) noexcept {
    auto& call = *static_cast<MapCall*>(raw);
    try {
        if (!player_teleport::MetadataApiAvailable(api)) {
            call.error = "Map reflection or value-layout metadata is unavailable";
            return Status(CABBIRD_STATUS_V1_UNAVAILABLE);
        }
        const cabbird::sdk::il2cpp::Context runtime(api->v1);
        const player_teleport::Managed managed(runtime, *api);
        auto& map = call.owner.mapRuntime;
        if (call.operation == MapOperation::Cursor || call.operation == MapOperation::Select ||
            call.operation == MapOperation::OpenWorld) {
            auto* page = map.OpenMap(managed);
            if (!page && call.operation == MapOperation::Cursor) {
                call.error = call.owner.text.Text("error.open-map", "Open the world map first");
                return Status(CABBIRD_STATUS_V1_UNAVAILABLE);
            }
            call.world = map.OpenWorld(managed, page);
            if (call.operation == MapOperation::OpenWorld) return cabbird::sdk::Ok();
            if (!call.world) {
                if (call.operation == MapOperation::Select) return cabbird::sdk::Ok();
                call.error = call.owner.text.Text("error.map-open", "Open the map of your current world");
                return Status(CABBIRD_STATUS_V1_UNAVAILABLE);
            }
            const auto p = map.Cursor(managed, page, call.searchHeight,
                call.operation == MapOperation::Select ? &call.click : nullptr);
            call.position = {p.x, p.y, p.z};
            call.found = true;
        } else if (call.operation == MapOperation::Ground) {
            if (!call.owner.collisionMask) {
                call.error = call.owner.groundProfileError;
                return Status(CABBIRD_STATUS_V1_UNAVAILABLE);
            }
            player_teleport::Vec3 result{};
            const player_teleport::Vec3 target{static_cast<float>(call.position[0]), static_cast<float>(call.position[1]),
                static_cast<float>(call.position[2])};
            call.found = map.Ground(managed, target,
                {call.knownHeight, call.requireCollision, call.immediate, call.searchHeight, *call.owner.collisionMask}, result);
            if (call.found) call.position = {result.x, result.y, result.z};
            else if (call.prepareHold) {
                const auto hold = map.GroundHold(managed, target, call.knownHeight, call.searchHeight);
                call.hold = {hold.x, hold.y, hold.z};
            }
        } else if (call.operation == MapOperation::Close) {
            map.CloseMap(managed);
        } else call.world = map.CurrentWorld(managed);
        return cabbird::sdk::Ok();
    } catch (const std::exception& error) {
        try { call.error = error.what(); } catch (...) {}
    } catch (...) { try { call.error = "Map metadata call failed"; } catch (...) {} }
    return Status(CABBIRD_STATUS_V1_UNAVAILABLE);
}
bool CallMap(MapCall& call) {
    auto& c = call.owner;
    if (!c.mapIl2cpp || !c.mapIl2cpp->with_runtime_v2) {
        call.error = "Map metadata service is unavailable";
        return false;
    }
    const auto status = c.mapIl2cpp->with_runtime_v2(c.mapIl2cpp->user, MapCallback, &call);
    if (!Succeeded(status) && call.error.empty()) call.error = "Map metadata call is unavailable";
    return Succeeded(status);
}
void PollControlled(Context& c, const CabbirdUnityPlayerSnapshotV1& player) {
    if (!c.controlled)
        return;
    if (!PlayerValid(player) || player.generation != c.controlled->scene ||
        player.entity_id != c.controlled->entity) {
        ReleaseMotionHold(c);
        c.controlled.reset();
        c.groundMove.reset();
        c.cursorMove = false;
        c.busy.store(false);
        return;
    }
    CabbirdUnityPlayerWriteResultV1 result{sizeof(result)};
    const auto verdict = c.receipt.Poll(*c.teleport, result);
    if (verdict == player_teleport::TeleportReceipt::Verdict::Waiting) return;
    if (verdict == player_teleport::TeleportReceipt::Verdict::Applied && !c.groundMove)
        cabbird::plugins::usage::Used(c.controlledUsage);
    if (verdict == player_teleport::TeleportReceipt::Verdict::Failed) {
        if (result.result_code == CABBIRD_UNITY_PLAYER_WRITE_V1_RESULT_REFUSED ||
            result.result_code == CABBIRD_UNITY_PLAYER_WRITE_V1_RESULT_REVERTED)
            LogFailure(c, Format(c.text, "error.result",
                                 "Player teleport failed (result {0}, request {1}, offset {2} m)",
                                 {std::to_string(result.result_code), std::to_string(result.request_sequence),
                                  Number(result.position_error)}));
        else LogFailure(c, c.text.Text("error.receipt", "No matching teleport result was received"));
        ReleaseMotionHold(c);
        c.groundMove.reset();
    } else if (c.motionHold.id != 0 && !c.groundMove) {
        if (c.cursorMove) ReleaseMotionHold(c);
        else c.holdRemaining = std::min(c.holdRemaining, 0.5);
    }
    if (!c.groundMove) c.cursorMove = false;
    c.controlled.reset();
    c.busy.store(c.groundMove.has_value());
}
void ApplyControlled(Context& c, const EntityMove& move, const CabbirdUnityPlayerSnapshotV1& player) {
    if (!c.teleport) {
        ReportMoveFailure(c, MoveState::Unavailable);
        c.busy.store(false);
        return;
    }
    if (!PlayerValid(player) || move.entity != player.entity_id || move.scene != player.generation) {

        c.busy.store(false);
        return;
    }
    auto target = move.position;
    if (move.kind == MoveKind::Relative)
        for (std::size_t axis = 0; axis < 3; ++axis) target[axis] += player.position[axis];
    if (!ValidVector(target.data()) || (move.setRotation && !ValidVector(move.rotation.data()))) {
        ReportMoveFailure(c, MoveState::Invalid);
        c.busy.store(false);
        return;
    }
    CabbirdUnityPlayerWriteRequestV1 request{sizeof(request)};
    request.entity_id = move.entity;
    request.flags = move.setRotation ? CABBIRD_UNITY_PLAYER_WRITE_V1_SET_ROTATION : 0;
    std::copy(target.begin(), target.end(), request.position);
    std::copy(move.rotation.begin(), move.rotation.end(), request.euler_degrees);
    const auto status = c.receipt.Submit(*c.teleport, request);
    if (!Succeeded(status)) {
        LogFailure(c, Format(c.text, "error.request", "Player teleport request failed (status {0})",
                             {std::to_string(status.code)}));
        c.busy.store(false);
        return;
    }
    c.controlled = move;
}

void StartExtraMove(Context& c, EntityMove move, const CabbirdUnityPlayerSnapshotV1& player,
                    bool ground, std::optional<float> cursorSearch = std::nullopt) {
    bool known_height = !cursorSearch;
    const float search_height = cursorSearch.value_or(200.f);
    if (move.kind == MoveKind::Relative)
        for (std::size_t i = 0; i < 3; ++i) move.position[i] += player.position[i];
    move.kind = MoveKind::Absolute;
    if (!ValidVector(move.position.data())) {
        ExtraFailure(c, c.text.Text("result.invalid", "Coordinates must be finite and within +/-1e6"));
        c.busy.store(false);
        return;
    }
    c.extraError.store({});
    if (ground) {
        if (std::abs(move.position[1]) > 5000) {
            known_height = false;
            move.position[1] = player.position[1];
        }
        MapCall sample{c, MapOperation::Ground, move.position};
        sample.knownHeight = known_height;
        sample.searchHeight = search_height;
        sample.prepareHold = true;
        if (!CallMap(sample)) {
            ExtraFailure(c, sample.error);
            c.busy.store(false);
            return;
        }
        const bool held = BeginMotionHold(c, player);
        if (!sample.found && !held) {
            ExtraFailure(c, c.text.Text("error.hold_unavailable", "Player movement hold is unavailable"));
            c.busy.store(false);
            return;
        }
        if (sample.found) move.position = sample.position;
        else {
            // Kibo keeps the destination loaded for up to 3.5 s before sampling again.
            c.groundMove = move;
            c.groundKnownHeight = known_height;
            c.groundSearchHeight = search_height;
            c.groundHold = sample.hold;
            std::copy(player.position, player.position + 3, c.groundReturn.begin());
            c.groundRemaining = 3.5;
            c.groundPoll = 0;
            c.cursorPollFrames = 0;
            move.position = c.groundHold;
        }
    }
    ApplyControlled(c, move, player);
    if (c.controlled) c.controlledUsage = ground ? (1 | 32768) : 1;
    if (!c.controlled) {
        c.groundMove.reset();
        ReleaseMotionHold(c);
    } else if (cursorSearch) {
        c.cursorMove = true;
        if (c.mapClose.load()) {
            MapCall close{c, MapOperation::Close};
            if (!CallMap(close)) LogFailure(c, close.error);
        }
    }
}

void MoveOnMap(Context& c, const CabbirdUnityPlayerSnapshotV1& player,
               std::array<double, 3> position, float searchHeight) {
    c.busy.store(true);
    EntityMove move;
    move.entity = move.player = player.entity_id;
    move.scene = player.generation;
    move.kind = MoveKind::Absolute;
    // A 2D map has no authoritative altitude. Preserve the player's height unless snapping.
    position[1] = player.position[1];
    move.position = position;
    StartExtraMove(c, move, player, c.mapGround.load(), searchHeight);
    if (c.controlled) c.controlledUsage |= 2;
}

void UpdateMapSelection(Context& c, const CabbirdUnityPlayerSnapshotV1& player, double delta) {
    const bool requested = c.selectedTeleport.exchange(false);
    CabbirdInputSnapshotV1 input{sizeof(input)};
    if (!PlayerValid(player) || !c.teleport || c.busy.load() ||
        !Succeeded(c.input->snapshot(c.input->user, &input))) {
        c.mapClick = {};
        c.selectedMapPoint.store({});
        return;
    }
    const bool captured = input.capture_flags != 0 || input.modifiers != 0;
    const bool held = (input.mouse_buttons & 1u) != 0;
    const auto clicked = c.mapClick.Sample(held, input.mouse_x, input.mouse_y, captured);
    if (clicked) {
        MapCall pick{c, MapOperation::Select};
        pick.click = {clicked->x, clicked->y};
        if (!CallMap(pick) || !pick.found) {
            c.selectedMapPoint.store({});
            if (pick.world && !pick.error.empty()) LogFailure(c, pick.error);
            return;
        }
        c.selectedMapPoint.store(std::make_shared<const player_teleport::SelectedDestination>(
            player_teleport::SelectedDestination{pick.position, pick.world, pick.searchHeight,
                player.generation, player.entity_id}));
        c.checkMapAfter = .1;
    }
    const auto selected = c.selectedMapPoint.load();
    if (!selected) return;
    c.checkMapAfter -= std::max(0., delta);
    if (!requested && c.checkMapAfter > 0) return;
    c.checkMapAfter = .1;
    MapCall page{c, MapOperation::OpenWorld};
    if (!CallMap(page) || !selected->Matches(page.world, player.generation, player.entity_id)) {
        c.selectedMapPoint.store({});
        return;
    }
    if (!requested || held) return;
    c.selectedMapPoint.store({});
    MoveOnMap(c, player, selected->position, selected->searchHeight);
}

bool UpdateExtras(Context& c, const CabbirdUnityPlayerSnapshotV1& player, double delta,
                  std::optional<player_teleport::MapClick::Pixel> ctrlClick) {
    const bool live = PlayerValid(player);
    if (const auto name = c.savePointName.exchange({})) {
        if (name->find_first_not_of(" \t\r\n") == name->npos)
            ExtraFailure(c, c.text.Text("points.enter_name", "Enter a point name before saving"));
        else if (live) {
            MapCall world{c, MapOperation::CurrentWorld};
            if (CallMap(world)) {
                try {
                    c.savedPoints.Merge({{*name, {player.position[0], player.position[1], player.position[2]}, world.world}});
                    cabbird::plugins::usage::Used(4096);
                    c.extraError.store({});
                } catch (const std::exception& e) { ExtraFailure(c, e.what()); }
            } else ExtraFailure(c, world.error);
        } else ExtraFailure(c, c.text.Text("error.no_player", "A controlled player is required"));
    }
    if (c.groundMove) {
        c.groundRemaining -= std::max(0.0, delta);
        c.groundPoll -= std::max(0.0, delta);
        if (c.cursorMove) {
            ++c.cursorPollFrames;
            if (c.cursorPollFrames >= 3 || c.groundRemaining <= 0) c.groundPoll = 0;
        }
        if (!live || player.generation != c.groundMove->scene || player.entity_id != c.groundMove->entity) {
            c.groundMove.reset();
            c.cursorMove = false;
            ReleaseMotionHold(c);
            c.busy.store(c.controlled.has_value());
        } else if (!c.controlled && c.groundPoll <= 0) {
            c.groundPoll = .1;
            c.cursorPollFrames = 0;
            MapCall sample{c, MapOperation::Ground, c.groundMove->position};
            sample.knownHeight = c.groundKnownHeight;
            sample.searchHeight = c.groundSearchHeight;
            sample.immediate = false;
            sample.requireCollision = c.groundRemaining > 0;
            if (!sample.requireCollision && !sample.knownHeight) sample.position[1] = c.groundHold[1];
            const bool resolved = CallMap(sample);
            if (sample.found || !resolved || c.groundRemaining <= 0) {
                auto move = *c.groundMove;
                c.groundMove.reset();
                if (resolved && sample.found) move.position = sample.position;
                else {
                    move.position = c.groundReturn;
                    ExtraFailure(c, resolved ? c.text.Text("error.ground", "Ground was not loaded at the destination")
                                             : sample.error);
                }
                ApplyControlled(c, move, player);
                if (!resolved || !sample.found) c.controlledUsage = 0; // Returning to the origin is not a landing.
                if (!c.controlled) {
                    c.cursorMove = false;
                    ReleaseMotionHold(c);
                }
            }
        }
    }
    if (const auto saved = c.savedTeleport.exchange({})) {
        if (live && !c.busy.load() && c.teleport) {
            MapCall world{c, MapOperation::CurrentWorld};
            if (saved->scene != 0 && (!CallMap(world) || world.world != saved->scene)) {
                ExtraFailure(c, c.text.Text("error.point-map", "This point belongs to another map"));
            } else {
                c.busy.store(true);
                EntityMove move;
                move.entity = player.entity_id;
                move.player = player.entity_id;
                move.scene = player.generation;
                move.kind = MoveKind::Absolute;
                move.position = saved->position;
                StartExtraMove(c, move, player, c.groundEnabled.load());
                if (c.controlled) c.controlledUsage |= 4;
            }
        }
    }
    UpdateMapSelection(c, player, delta);
    const bool requested = c.mapTeleport.exchange(false);
    if (requested) ctrlClick.reset();
    if ((requested || ctrlClick) && live && !c.busy.load() && c.teleport) {
        MapCall cursor{c, ctrlClick ? MapOperation::Select : MapOperation::Cursor};
        if (ctrlClick) cursor.click = {ctrlClick->x, ctrlClick->y};
        if (CallMap(cursor)) {
            if (cursor.found) {
                c.selectedMapPoint.store({});
                MoveOnMap(c, player, cursor.position, cursor.searchHeight);
                if (ctrlClick && c.controlled) c.controlledUsage |= 8;
                return true;
            }
        } else ExtraFailure(c, cursor.error);
    }
    return false;
}

void CABBIRD_CALL PointFileTask(void* raw, CabbirdGenerationHandleV1) noexcept {
    auto& c = *static_cast<Context*>(raw);
    try {
        std::optional<PointFileRequest> request;
        { std::scoped_lock lock(c.fileMutex); request = std::exchange(c.fileRequest, {}); }
        if (request) {
            if (request->operation == PointFileOperation::OpenDirectory) {
                const int size = MultiByteToWideChar(CP_UTF8, MB_ERR_INVALID_CHARS,
                    c.stateDirectory.data(), static_cast<int>(c.stateDirectory.size()), nullptr, 0);
                if (!size) throw std::runtime_error("Point directory is unavailable");
                std::wstring path(size, L'\0');
                MultiByteToWideChar(CP_UTF8, MB_ERR_INVALID_CHARS, c.stateDirectory.data(),
                    static_cast<int>(c.stateDirectory.size()), path.data(), size);
                if (reinterpret_cast<std::intptr_t>(ShellExecuteW(nullptr, L"open", path.c_str(), nullptr, nullptr,
                                                                SW_SHOWNORMAL)) <= 32)
                    throw std::runtime_error("Could not open the point directory");
            } else if (request->operation == PointFileOperation::Export) {
                const auto document = Json{{"name", "Cabbird"}, {"points", *request->points}}.dump(2);
                if (!Succeeded(c.storage->write_atomic(c.storage->user, StringView(request->file),
                    {reinterpret_cast<const std::uint8_t*>(document.data()), document.size()})))
                    throw std::runtime_error("Could not export the relative point file");
                cabbird::plugins::usage::Used(8192);
            } else {
                std::size_t size{};
                const auto query = c.storage->read(c.storage->user, StringView(request->file), {nullptr, 0}, &size);
                if (!Succeeded(query)) throw std::runtime_error("Could not open the relative point file");
                if (size == 0 || size > 4 * 1024 * 1024) throw std::runtime_error("Point file must contain 1 byte to 4 MiB");
                std::string text(size, '\0');
                if (!Succeeded(c.storage->read(c.storage->user, StringView(request->file),
                    {reinterpret_cast<std::uint8_t*>(text.data()), text.size()}, &size)) || size > text.size())
                    throw std::runtime_error("Could not read the complete point file");
                text.resize(size);
                auto name = request->file.substr(request->file.find_last_of("/\\") + 1);
                if (const auto dot = name.rfind('.'); dot != std::string::npos) name.resize(dot);
                c.savedPoints.Merge(player_teleport::ParsePoints(std::move(text), name));
                cabbird::plugins::usage::Used(16384);
            }
            c.extraError.store({});
        }
    } catch (const std::exception& e) { try { ExtraFailure(c, e.what()); } catch (...) {} }
      catch (...) { try { ExtraFailure(c, "Point file operation failed"); } catch (...) {} }
    c.fileBusy.store(false);
}
void QueuePointFile(Context& c, PointFileOperation operation) {
    if (operation != PointFileOperation::OpenDirectory && !c.pointFile[0]) {
        ExtraFailure(c, c.text.Text("points.enter_file", "Enter a file name before importing or exporting"));
        return;
    }
    bool expected = false;
    if (!c.scheduler || !c.scheduler->schedule || !c.storage ||
        !c.fileBusy.compare_exchange_strong(expected, true)) return;
    {
        std::scoped_lock lock(c.fileMutex);
        c.fileRequest = PointFileRequest{operation, c.settings.pointFile, c.savedPoints.Snapshot()};
    }
    CabbirdGenerationHandleV1 task{};
    if (!Succeeded(c.scheduler->schedule(c.scheduler->user, 0, PointFileTask, &c, &task))) {
        c.fileBusy.store(false);
        ExtraFailure(c, c.text.Text("error.file-task", "Could not schedule the point file operation"));
    }
}

CabbirdStatusV1 BindFeatureHotkeys(Context& c, const CabbirdHostApiV1* host) {
    const auto toggle = [&c](const char* id,const char* key,const char* english,int Settings::* member) {
        return FeatureHotkeys::Entry{id,key,english,
            [&c,member]{ std::scoped_lock lock(c.settingsMutex); return c.settings.*member != 0; },
            [&c,member](bool value,bool transient){ SetToggle(c,member,value,transient); },{}};
    };
    const auto action = [](const char* id,const char* key,const char* english,std::function<void()> run,
                           std::uint32_t legacyKey = 0) {
        FeatureHotkeys::Binding binding{legacyKey,0,FeatureHotkeys::Mode::Press};
        if (!FeatureHotkeys::ValidBinding(binding,false)) binding = {};
        return FeatureHotkeys::Entry{id,key,english,{},{},std::move(run),binding};
    };
    return c.hotkeys.Bind(host,c.text,{
        toggle("relative","settings.relative","Move relative to the current position",&Settings::relative),
        toggle("rotation","settings.set_rotation","Set rotation as well",&Settings::setRotation),
        toggle("track-roles","settings.track_roles","Track roles every 5 seconds",&Settings::trackRoles),
        toggle("cross-map","settings.cross_map","Auto-confirm map changes for main tasks",&Settings::crossMap),
        toggle("snap-ground","settings.snap-ground","Snap to ground",&Settings::snapGround),
        toggle("ctrl-map-click","settings.ctrl-map-click","Ctrl + left click to teleport on the world map",&Settings::ctrlMapClick),
        toggle("close-map","settings.close-map","Close map after teleport",&Settings::closeMap),
        action("read-position","action.use_current","Use current world position",[&c]{c.readPositionRequested.store(true);}),
        action("teleport","action.teleport","Teleport my character",[&c]{c.coordinateTeleportRequested.store(true);}),
        action("refresh-roles","roles.rescan","Refresh role list",[&c]{c.rescan.store(true);}),
        action("read-tracked","tracked.read","Read tracked target position",[&c]{c.readTracked.store(true);}),
        action("tracked","hotkeys.action-tracked","Read and teleport to tracked target",[&c]{c.hotkeyTeleport.store(true);},c.settings.trackedKey),
        action("read-main","tracked.read_main_task","Read main task",[&c]{c.readTracedTarget.store(true);}),
        action("main-task","hotkeys.action-main","Read and teleport to main task",[&c]{c.hotkeyTracedTarget.store(true);},c.settings.tracedKey),
        action("read-side","tracked.read_side_task","Read side task",[&c]{c.readSideTarget.store(true);}),
        action("side-task","hotkeys.action-side","Read and teleport to side task",[&c]{c.hotkeySideTarget.store(true);},c.settings.sideKey),
        action("read-marks","tracked.read_marks","Read map markers",[&c]{c.readMarks.store(true);}),
        action("map-cursor","action.map-cursor","Teleport to map cursor",[&c]{c.mapTeleport.store(true);},c.settings.mapKey),
        action("map-selected","action.map-selected","Teleport to selected map point",[&c]{c.selectedTeleport.store(true);},'T'),
        action("save-point","points.save","Save current position",[&c]{
            std::scoped_lock lock(c.settingsMutex);
            c.savePointName.store(std::make_shared<const std::string>(c.pointName.data()));
        }),
        action("import-points","points.import","Import points",[&c]{
            std::scoped_lock lock(c.settingsMutex); QueuePointFile(c,PointFileOperation::Import);
        }),
        action("export-points","points.export","Export points",[&c]{
            std::scoped_lock lock(c.settingsMutex); QueuePointFile(c,PointFileOperation::Export);
        }),
        action("point-directory","points.directory","Open point directory",[&c]{
            std::scoped_lock lock(c.settingsMutex); QueuePointFile(c,PointFileOperation::OpenDirectory);
        })
    });
}
CabbirdStatusV1 CABBIRD_CALL Cleanup(void* raw) noexcept {
    try {
        auto& c = *static_cast<Context*>(raw);
        const bool restored = c.hotkeys.ReleaseHolds();
        c.confirmTransfer.store(false);
        c.transfer = {};
        c.awaitingArrival.store(false);
        c.awaitingRead.store(false);
        c.settleArmed.store(false);
        c.verifyArmed.store(false);
        c.controlled.reset();
        c.groundMove.reset();
        c.cursorMove = false;
        c.selectedMapPoint.store({});
        c.mapClick = {};
        c.busy.store(false);
        return ReleaseMotionHold(c) && restored ? cabbird::sdk::Ok() : Status(CABBIRD_STATUS_V1_FAILED);
    } catch (...) { return Status(CABBIRD_STATUS_V1_FAILED); }
}

double TrialDistance(const Context& c, const CabbirdUnityPlayerSnapshotV1& player) noexcept {
    return std::hypot(player.position[0] - c.sideTargetX.load(),
                      player.position[1] - c.sideTargetY.load(),
                      player.position[2] - c.sideTargetZ.load());
}

void ClearTaskTarget(Context& c, bool side, bool clearTask = true) noexcept {
    if (side) {
        c.inspectTrialOnArrival = false;
        c.sideTargetValid.store(false);
        c.sideTargetName.store({});
        c.trial.store({});
        if (clearTask) c.sideTargetTask.store(0);
    } else {
        c.tracedTargetValid.store(false);
        c.tracedTargetCrossMap.store(false);
        c.tracedScene = 0;
        c.tracedTargetName.store({});
        if (clearTask) c.tracedTargetTask.store(0);
    }
}

class TrackedReader final {
   public:
    TrackedReader(Context& context, const CabbirdIl2CppApiV2* api) : context_(context), api_(&api->v1), access_(*api) {}

    void Run(std::uint64_t generation) {
        CabbirdIl2CppImageV1* image = FindImage("Assembly-CSharp.dll");
        if (image == nullptr)
            return Fail(generation, "image");
        auto* entryClass = api_->il2cpp_class_from_name(image, "Azur.Gameplay", "AzurEntry");
        auto* storeManagerClass = api_->il2cpp_class_from_name(image, "Lens.Gameplay.UI", "StoreManager");
        auto* mapStoreClass = api_->il2cpp_class_from_name(image, "Lens.Gameplay.UI", "MapStore");
        auto* nodeInfoClass = api_->il2cpp_class_from_name(image, "Lens.Gameplay.UI", "NodeTargetInfo");
        if (entryClass == nullptr || storeManagerClass == nullptr || mapStoreClass == nullptr ||
            nodeInfoClass == nullptr)
            return Fail(generation, "class lookup");

        CabbirdIl2CppObjectV1* entry = nullptr;
        if (!GetStatic(entryClass, "instance", &entry) || entry == nullptr)
            return Fail(generation, "AzurEntry.instance");
        CabbirdIl2CppObjectV1* storeManager = nullptr;
        if (!GetObject(entry, entryClass, "m_StoreManager", &storeManager) || storeManager == nullptr)
            return Fail(generation, "StoreManager");
        CabbirdIl2CppObjectV1* dictionary = nullptr;
        if (!GetObject(storeManager, storeManagerClass, "m_typeDict", &dictionary) || dictionary == nullptr)
            return Fail(generation, "m_typeDict");
        CabbirdIl2CppObjectV1* mapStore = FindMapStore(dictionary);
        if (mapStore == nullptr)
            return Fail(generation, "MapStore");
        CabbirdIl2CppObjectV1* current = nullptr;
        if (!GetObject(mapStore, mapStoreClass, "curTargetInfo", &current) || current == nullptr)
            return Fail(generation, "curTargetInfo");

        std::uint8_t tracing = 0;
        if (!GetScalar(current, nodeInfoClass, "isTracing", &tracing))
            return Fail(generation, "isTracing");
        auto target = std::make_shared<TrackedTarget>();
        target->generation = generation;
        if (tracing == 0) {
            target->status = TrackedTarget::Status::Idle;
            context_.tracked.store(std::move(target));
            return;
        }

        Vector3 position{};
        if (!GetScalar(current, nodeInfoClass, "pos", &position))
            return Fail(generation, "pos");
        if (!std::isfinite(position.x) || !std::isfinite(position.y) || !std::isfinite(position.z) ||
            (position.x == 0.0f && position.y == 0.0f && position.z == 0.0f)) {
            target->status = TrackedTarget::Status::Idle;
            context_.tracked.store(std::move(target));
            return;
        }
        target->status = TrackedTarget::Status::Tracking;
        target->position = {position.x, position.y, position.z};
        GetScalar(current, nodeInfoClass, "id", &target->id);
        GetScalar(current, nodeInfoClass, "nodeType", &target->node_type);
        GetScalar(current, nodeInfoClass, "worldMapId", &target->world_map_id);
        GetScalar(current, nodeInfoClass, "sceneId", &target->scene_id);
        target->name = ReadString(current, nodeInfoClass, "name");
        LogInfo(context_, "tracked target: pos=" + VectorText(target->position) + " name=" + target->name);
        context_.tracked.store(std::move(target));
    }

    // Reads MapStore.m_markInfoDic: mapId -> (markId -> MapPointItem). The ids are the dictionary
    // keys (the same-named item fields are empty), and the world position is the integer triple.
    void ReadMarks(std::uint64_t) {
        auto list = std::make_shared<std::vector<MapMark>>();
        auto* image = FindImage("Assembly-CSharp.dll");
        auto* entryClass = image ? api_->il2cpp_class_from_name(image, "Azur.Gameplay", "AzurEntry") : nullptr;
        auto* storeClass = image ? api_->il2cpp_class_from_name(image, "Lens.Gameplay.UI", "StoreManager") : nullptr;
        auto* mapStoreClass = image ? api_->il2cpp_class_from_name(image, "Lens.Gameplay.UI", "MapStore") : nullptr;
        auto* itemClass = image ? api_->il2cpp_class_from_name(image, "Lens.Gameplay.UI", "MapPointItem") : nullptr;
        if (entryClass == nullptr || storeClass == nullptr || mapStoreClass == nullptr || itemClass == nullptr) {
            LogFailure(context_, "manual marks read failed: class lookup");
            context_.marks.store(std::move(list));
            return;
        }
        CabbirdIl2CppObjectV1* entry = nullptr;
        CabbirdIl2CppObjectV1* storeManager = nullptr;
        CabbirdIl2CppObjectV1* dictionary = nullptr;
        if (!GetStatic(entryClass, "instance", &entry) || entry == nullptr ||
            !GetObject(entry, entryClass, "m_StoreManager", &storeManager) || storeManager == nullptr ||
            !GetObject(storeManager, storeClass, "m_typeDict", &dictionary) || dictionary == nullptr) {
            LogFailure(context_, "manual marks read failed: store lookup");
            context_.marks.store(std::move(list));
            return;
        }
        auto* mapStore = FindMapStore(dictionary);
        CabbirdIl2CppObjectV1* marks = nullptr;
        if (mapStore == nullptr ||
            !GetObject(mapStore, mapStoreClass, "m_markInfoDic", &marks) || marks == nullptr) {
            LogFailure(context_, "manual marks read failed: m_markInfoDic");
            context_.marks.store(std::move(list));
            return;
        }
        for (const auto& outer : access_.Entries(marks)) {
            if (!outer.key || !outer.value) continue;
            const auto mapId = access_.Value<std::uint32_t>(outer.key);
            for (const auto& inner : access_.Entries(outer.value)) {
                if (!inner.key || !inner.value || list->size() >= 256) continue;
                auto* item = inner.value;
                if (!api_->il2cpp_class_is_assignable_from(itemClass, api_->il2cpp_object_get_class(item))) continue;
                MapMark mark;
                mark.map_id = mapId;
                mark.mark_id = access_.Value<std::uint32_t>(inner.key);
                std::int32_t x{}, y{}, z{};
                if (!GetScalar(item,itemClass,"posX",&x) || !GetScalar(item,itemClass,"posY",&y) ||
                    !GetScalar(item,itemClass,"posZ",&z)) continue;
                if (x == 0 && y == 0 && z == 0) continue;
                mark.position = {static_cast<double>(x),static_cast<double>(y),static_cast<double>(z)};
                mark.notes = ReadString(item,itemClass,"notes");
                list->push_back(std::move(mark));
            }
        }
        ReadCurrentMap();
        LogInfo(context_, "manual marks: " + std::to_string(list->size()));
        if (!list->empty()) cabbird::plugins::usage::Used(64);
        context_.marks.store(std::move(list));
    }

    // Resolves the traced task's target: the trace info names a world map object, and the map
    // manager turns that id into a position. Field reads plus one read-only game query.
    // Resolves one traced task target: the main-line task is always traced, a side task only when
    // the player picked it, so each is read and stored on its own.
    // The map the player is in right now.
    //
    // The current map id lives behind AzurWorld's static service:
    // SceneService.map (MapService) -> m_Local (LocalMap) -> m_CacheMapId.
    std::int32_t ReadCurrentMap() {
        context_.currentMapId.store(0);
        auto* image = FindImage("Assembly-CSharp.dll");
        if (image == nullptr) return 0;
        auto* worldClass = api_->il2cpp_class_from_name(image, "Lens.Gameplay.Modules.Azur", "AzurWorld");
        if (worldClass == nullptr) return 0;
        CabbirdIl2CppObjectV1 *sceneService{}, *mapService{}, *localMap{};
        std::int32_t mapId{};
        GetStatic(worldClass,"<service>k__BackingField",&sceneService);
        if (sceneService) GetObject(sceneService,api_->il2cpp_object_get_class(sceneService),"map",&mapService);
        if (mapService) GetObject(mapService,api_->il2cpp_object_get_class(mapService),"m_Local",&localMap);
        if (localMap) GetScalar(localMap,api_->il2cpp_object_get_class(localMap),"m_CacheMapId",&mapId);
        if (mapId <= 0) {
            const player_teleport::Managed managed(access_.runtime,access_.extended);
            mapId = context_.mapRuntime.CurrentWorld(managed);
        }
        if (mapId > 0) context_.currentMapId.store(static_cast<std::uint32_t>(mapId));
        return mapId;
    }


    // The class with the given name, in any of the images of the game.
    //
    // The game is built from many images, and a class is not always in the
    // one the plugin starts with.
    CabbirdIl2CppClassV1* FindClassAnyImage(const char* namespaze, const char* name) {
        return access_.FindClass(namespaze,name);
    }

    // The plays of the game, by the name of their class.
    //
    // The game keeps every one of its managers in one dictionary, and the
    // name of the class tells them apart.
    CabbirdIl2CppObjectV1* FindPlay(const char* className) {
        auto* image = FindImage("Assembly-CSharp.dll");
        if (image == nullptr) return nullptr;
        auto* playClass = api_->il2cpp_class_from_name(image, "Azur.Gameplay.Core.Play", "AzurPlay");
        if (playClass == nullptr) return nullptr;
        CabbirdIl2CppObjectV1* plays = nullptr;
        GetStatic(playClass,"m_AzurPlaysDict",&plays);
        if (plays == nullptr) return nullptr;
        for (const auto& entry : access_.Entries(plays))
            if (entry.value && ClassName(entry.value) == className) return entry.value;
        return nullptr;
    }

    // The jump types of the game, by the name of their class.
    //
    // The manager of the jumps holds one of them for every kind of jump.
    CabbirdIl2CppObjectV1* FindJumpType(const char* className) {
        auto* manager = FindPlay("Azur.Gameplay.Jump.JumpManager");
        if (manager == nullptr) return nullptr;
        auto* managerClass = api_->il2cpp_object_get_class(manager);
        CabbirdIl2CppObjectV1* dictionary = nullptr;
        if (!GetObject(manager, managerClass, "m_jumpDict", &dictionary) || dictionary == nullptr)
            return nullptr;
        for (const auto& entry : access_.Entries(dictionary))
            if (entry.value && ClassName(entry.value) == className) return entry.value;
        return nullptr;
    }

    // Whether the task stands in the map the player is in.
    //
    // The game answers the question itself, so the answer is the same as the
    // one the button of the task gives.
    bool TaskInCurrentScene(std::int32_t task) {
        auto* image = FindImage("Assembly-CSharp.dll");
        if (image == nullptr) return true;
        auto* pageTask = api_->il2cpp_class_from_name(image, "Azur.Gameplay.UI", "PageTask");
        if (pageTask == nullptr) return true;
        const auto* method = access_.MethodNamed(pageTask,
                                                                      "IsTaskTargetInCurrentScene", 1);
        if (method == nullptr) return true;
        auto value = task;
        void* arguments[]{&value};
        CabbirdIl2CppObjectV1* exception = nullptr;
        auto* boxed = access_.Invoke(method, nullptr, arguments, &exception);
        if (boxed == nullptr || exception != nullptr) return true;
        return access_.Value<bool>(boxed);
    }

    // Ask the game to take the player to the traced task in another map.
    //
    // The button of the task opens the place of the task, and the game asks
    // the player before it sends the request to the server. The plugin asks
    // for the same thing and answers the question of the game by itself, so
    // the player is taken there without the question and without the wait.
    bool RequestCrossMapTransfer(std::int32_t task) {
        auto* image = FindImage("Assembly-CSharp.dll");
        if (image == nullptr) return false;
        auto* pageTask = FindClassAnyImage("Azur.Gameplay.UI", "PageTask");
        if (pageTask == nullptr) {
            LogFailure(context_, "cross map: the page of the task is missing");
            return false;
        }
        const auto* open = access_.MethodNamed(pageTask, "OpenTaskJumpTarget", 3);
        if (open == nullptr) {
            LogFailure(context_, "cross map: the entry of the task is missing");
            return false;
        }
        auto id = task;
        std::uint8_t guide = 0;
        void* arguments[]{&id, nullptr, &guide};
        CabbirdIl2CppObjectV1* exception = nullptr;
        access_.Invoke(open, nullptr, arguments, &exception);
        if (exception != nullptr) {
            LogFailure(context_, "cross map: the game refused to open the task");
            return false;
        }
        LogInfo(context_, "cross map: the place of the task " + std::to_string(task) +
                           " was opened");
        return true;
    }

    // Only the task-owned map and its own teleport confirmation are actionable.
    // Other pages also expose OnClick_Confirm, including cost and reward dialogs.
    bool ConfirmTransferPrompt() {
        using Object = player_teleport::Object;
        const auto& transfer = context_.transfer;
        if (!transfer.Valid() || !context_.awaitingArrival.load() || !context_.crossMapEnabled.load()) return false;
        const player_teleport::Managed managed(access_.runtime, access_.extended);
        const auto* top = access_.MethodNamed(FindClassAnyImage("Azur.Gameplay.UI", "UIManager"), "GetShowedTopPage", 1);
        const auto get = [&](Object* object, const char* method, const char* type) -> Object* {
            if (!object) return nullptr;
            return access_.Call(managed.RequireMethod(api_->il2cpp_object_get_class(object), method, {}, type), object);
        };
        const auto read = [&](Object* object, const char* name, const char* type) -> Object* {
            if (!object) return nullptr;
            auto* field = managed.FindField(api_->il2cpp_object_get_class(object), name, type);
            return field ? access_.Keep(managed.Read<Object*>(object, field)) : nullptr;
        };
        const auto matches = [&](Object* page) {
            if (access_.Name(page) != "Lens.Gameplay.UI.PageBigMap") return false;
            auto* options = get(page, "get_options", "Azur.Gameplay.UI.UIOptions");
            auto* data = read(page, "mapData", "Lens.Gameplay.UI.Map.MapBuilderData");
            if (!data || access_.Name(options) != "Lens.Gameplay.UI.PageBigMapOptions") return false;
            const auto integer = [&](Object* object, const char* field) {
                return managed.Read<std::int32_t>(object, managed.RequireField(
                    api_->il2cpp_object_get_class(object), field, "System.Int32"));
            };
            return transfer.Matches(integer(options, "taskId"), integer(data, "sceneId"));
        };

        Object* map{};
        // EUIGroup.Stack and EUIGroup.Freedom are the two JP UI stacks.
        for (std::int32_t group{}; group < 2; ++group) {
            void* args[]{&group};
            auto* page = access_.Call(top, nullptr, args);
            if (matches(page)) map = page;
            if (access_.Name(page) != "Lens.Gameplay.UI.PageCommonTip") continue;
            auto* options = get(page, "get_options", "Azur.Gameplay.UI.UIOptions");
            if (access_.Name(options) != "Lens.Gameplay.UI.PageCommonTipParams") return false;
            auto* action = read(options, "confirmCallback", "System.Action");
            auto* owner = get(action, "get_Target", "System.Object");
            if (!owner) return false;
            auto* cls = api_->il2cpp_object_get_class(owner);
            // The JP TeleportNodeLogicInternal closure captures both the page and the destination.
            auto* scene = managed.FindField(cls, "sceneId", "System.UInt32");
            if (!scene || !managed.FindMethod(cls, "<TeleportNodeLogicInternal>b__0", {}, "System.Void") ||
                managed.Read<std::uint32_t>(owner, scene) != static_cast<std::uint32_t>(transfer.destination) ||
                !matches(read(owner, "<>4__this", "Lens.Gameplay.UI.PageBigMap"))) return false;
            access_.Call(access_.MethodNamed(api_->il2cpp_object_get_class(page), "OnClick_Confirm", 0), page);
            LogInfo(context_, "cross map: confirmed the task map's teleport prompt");
            return true;
        }
        if (!map) context_.pageSeen = 0;
        else if (++context_.pageSeen >= 2 && context_.jumpTimer <= 0.0 && context_.jumpAttempts < 2) {
            ++context_.jumpAttempts;
            context_.jumpTimer = 1.0;
            access_.Call(access_.MethodNamed(api_->il2cpp_object_get_class(map), "TeleportAndTraceNodeLogic", 0), map);
            LogInfo(context_, "cross map: requested teleport from the task map");
        }
        return false;
    }

    player_teleport::TrialEntrance InspectTrial(CabbirdIl2CppObjectV1* tasks, CabbirdIl2CppClassV1* world,
                                                CabbirdIl2CppObjectV1* markers, CabbirdIl2CppObjectV1* taskStore) {
        using Object = CabbirdIl2CppObjectV1;
        using Trial = player_teleport::TrialEntrance;
        Trial result;
        const auto member = [&](Object* object, const char* getter, const char* type, void** args = nullptr) -> Object* {
            if (!object) return nullptr;
            const auto* method = access_.Shape(api_->il2cpp_object_get_class(object), getter,
                args ? std::vector<std::string>{"System.Int32"} : std::vector<std::string>{}, type, false);
            Object* exception{};
            return access_.Invoke(method, object, args, &exception);
        };
        const auto fromWorld = [&](const char* name, const char* type) {
            Object* exception{};
            return access_.Invoke(access_.Shape(world, name, {}, type, true), nullptr, nullptr, &exception);
        };
        const auto flag = [&](Object* object, const char* getter, void** args = nullptr) -> std::optional<bool> {
            auto* value = member(object, getter, "System.Boolean", args);
            return value ? std::optional{access_.Value<bool>(value)} : std::nullopt;
        };
        auto task = Trial::taskId, id = Trial::objectId;
        void* taskArgs[]{&task};
        void* mapArgs[]{&id};
        std::optional<bool> mapExists, matchingRecord;
        std::optional<bool> pendingChange;
        std::int64_t lastInteraction = -1, nextRefresh = -1;
        // This is a read of the selected task, never a repair of all task objects.
        try {
            result.finished = flag(tasks, "IsFinishTask", taskArgs);
            if (auto* node = member(tasks, "GetExcuteNode", "System.Int32", taskArgs))
                result.node = access_.Value<std::int32_t>(node);
            auto* players = fromWorld("get_playerMgr", "Azur.Gameplay.PlayerModule.PlayerManager");
            auto* player = member(players, "get_myPlayerData", "Azur.Gameplay.PlayerModule.MyPlayerData");
            Object* info{};
            if (player && GetObject(player, api_->il2cpp_object_get_class(player), "baseInfoData", &info) &&
                ClassName(info) == "Azur.Gameplay.PlayerModule.PlayerInfoData")
                GetScalar(info, api_->il2cpp_object_get_class(info), "level", &result.level);
            // The tracked target describes the destination. The live map can
            // still be another zone or a co-op host's world.
            if (auto* current = fromWorld("get_Instance", "Lens.Gameplay.Modules.Azur.AzurWorld")) {
                if (auto* idValue = member(current, "get_CurWorldId", "System.Int32"))
                    result.world = access_.Value<std::int32_t>(idValue);
                result.shared = flag(current, "get_IsMulitPlayerOnlineMode");
            }
            const bool onLocalMap = result.world == Trial::mapId && result.shared == false;
            auto* service = fromWorld("get_service", "Azur.Gameplay.World.Service.SceneService");
            Object* map{};
            if (service && GetObject(service, api_->il2cpp_object_get_class(service), "map", &map) &&
                ClassName(map) == "Azur.Gameplay.World.Service.Map.MapService") {
                result.sceneReady = flag(map, "get_IsScenePrepared");
            }
            if (onLocalMap && result.sceneReady == true) {
                result.active = flag(map, "IsObjectActive", mapArgs);
                result.localActive = flag(map, "IsLocalObjectActive", mapArgs);
                result.mapDone = flag(map, "IsObjectComplete", mapArgs);
                // Read the existing scene snapshot only. A missing row is not an
                // inactive server object; static entries may have no row at all.
                auto* record = member(map, "GetServerData", "Azur.Gameplay.World.Service.Map.ObjectServerData", mapArgs);
                if (record) {
                    auto* cls = api_->il2cpp_object_get_class(record);
                    std::int32_t object{}, scene{};
                    if (GetScalar(record, cls, "objectId", &object) && GetScalar(record, cls, "mapId", &scene)) {
                        matchingRecord = object == id && (!scene || scene == Trial::mapId);
                        if (*matchingRecord) {
                            result.hasMapRecord = flag(map, "HaveServerData", mapArgs);
                            bool value{};
                            if (GetScalar(record, cls, "active", &value)) result.recordActive = value;
                            if (GetScalar(record, cls, "complete", &value)) result.recordDone = value;
                            if (GetScalar(record, cls, "dirty", &value)) pendingChange = value;
                            GetScalar(record, cls, "lastInteractTime", &lastInteraction);
                            GetScalar(record, cls, "nextRefreshTime", &nextRefresh);
                        }
                    }
                }
            }
            if (markers && onLocalMap && result.sceneReady == true) {
                mapExists = flag(markers, "IsWorldMapExist", mapArgs);
                const auto* lookup = access_.Shape(api_->il2cpp_object_get_class(markers), "GetWorldMapUnit",
                    {"System.Int32"}, "Azur.Gameplay.Units.World.WorldUnit", false);
                if (lookup) {
                    auto* unit = access_.Call(lookup, markers, mapArgs);
                    if (!unit || flag(unit, "IsDispose") == true) {
                        result.model = false;
                    } else if (access_.Value<std::int32_t>(member(unit, "get_WorldMapId", "System.Int32")) == id &&
                               access_.Value<std::int32_t>(member(unit, "get_SpawnerId", "System.Int32")) == Trial::spawnerId) {
                        result.logic = flag(unit, "get_LogicActive");
                        result.model = flag(unit, "get_ViewActive");
                    }
                }
            }
        } catch (const std::exception& e) {
            LogFailure(context_, std::string("trial entrance: ") + e.what());
        }
        const auto status = [](std::optional<bool> field) { return field ? (*field ? "yes" : "no") : "unknown"; };
        // JP quest graph 400201 has exactly one objective at node 3: clear
        // the trial. Portal completion and task completion are separate facts.
        if (result.node == 3 && result.finished == false && result.sceneReady == true &&
            result.world == Trial::mapId && result.shared == false) {
            void* nodeArgs[]{&task, &result.node};
            const auto readNode = [&](Object* object, const char* name, const char* type) -> Object* {
                if (!object) return nullptr;
                const auto* method = access_.Shape(api_->il2cpp_object_get_class(object), name,
                    {"System.Int32", "System.Int32"}, type, false);
                Object* exception{};
                return access_.Invoke(method, object, nodeArgs, &exception);
            };
            try {
                result.blockedByTask = flag(tasks, "CheckTaskNodeMutexOccupiedByOther", taskArgs);
                if (auto* before = readNode(taskStore, "GetTaskNodeBeforIsFinish", "System.Boolean"))
                    result.beforeDone = access_.Value<bool>(before);
                auto* targets = readNode(tasks, "GetNodeInfoParam",
                    "System.Collections.Generic.List<Azur.Gameplay.Task.TaskInfoData>");
                const auto values = access_.Items(targets, 2);
                if (values.size() == 1 && values.front() &&
                    ClassName(values.front()) == "Azur.Gameplay.Task.TaskInfoData") {
                    bool done{};
                    if (GetScalar(values.front(), api_->il2cpp_object_get_class(values.front()), "isComplate", &done))
                        result.goalDone = done;
                }
            } catch (const std::exception& error) {
                LogFailure(context_, std::string("trial objective: ") + error.what());
            }
            LogInfo(context_, std::string("trial objective: beforeDone=") + status(result.beforeDone) +
                " blockedByTask=" + status(result.blockedByTask) + " clearGoal=" + status(result.goalDone));
            // A map object's completed flag never establishes dungeon credit.
            // Inspect the local history by dungeon id, not the last played dungeon.
            std::optional<bool> hasHistory, anyPrompt;
            const char* source = "unavailable";
            try {
                auto* dungeons = fromWorld("get_DungeonMgr", "Azur.Gameplay.Dungeon.DungeonManager");
                auto dungeon = Trial::dungeonId;
                void* args[]{&dungeon};
                const auto* lookup = dungeons ? access_.Shape(api_->il2cpp_object_get_class(dungeons),
                    "GetDungeonInstanceInfo", {"System.Int32"}, "Protocal.Cs.InstanceInfo", false) : nullptr;
                Object* error{};
                auto* entry = access_.Invoke(lookup, dungeons, args, &error);
                if (lookup && !error) source = entry ? "present" : "no-entry";
                if (entry && ClassName(entry) == "Protocal.Cs.InstanceInfo") {
                    auto* key = member(entry, "get_insId", "System.UInt32");
                    if (key) hasHistory = access_.Value<std::uint32_t>(key) == static_cast<std::uint32_t>(dungeon);
                    if (hasHistory == true) {
                        if (auto* time = member(entry, "get_successTime", "System.UInt64"))
                            result.dungeonSuccess = access_.Value<std::uint64_t>(time) > 0;
                    }
                }
                auto* menu = fromWorld("get_InteractMgr", "Azur.Gameplay.World.WorldInteract.WorldInteractManager");
                if (auto* count = member(menu, "GetShownInteractiveCount", "System.Int32"))
                    anyPrompt = access_.Value<std::int32_t>(count) > 0;
            } catch (const std::exception& error) {
                LogFailure(context_, std::string("trial history: ") + error.what());
            }
            LogInfo(context_, std::string("trial history: matched=") + status(hasHistory) +
                " successRecorded=" + status(result.dungeonSuccess) + " anyPrompt=" + status(anyPrompt) +
                " instance=" + source + " lastInteraction=" + std::to_string(lastInteraction) +
                " nextRefresh=" + std::to_string(nextRefresh) +
                " dirty=" + status(pendingChange));
        }
        if (tasks && result.sceneReady == true && result.world == Trial::mapId && result.shared == false) {
            // World Difficulty also requires the node-resonance step of the
            // main story. Do not select or advance that quest while reading it.
            try {
                std::int32_t story = 106010, step = 153;
                void* storyArgs[]{&story};
                const auto complete = flag(tasks, "IsFinishTask", storyArgs);
                if (complete == true) {
                    result.worldStepDone = true;
                } else if (complete == false) {
                    void* stepArgs[]{&story, &step};
                    const auto* method = access_.Shape(api_->il2cpp_object_get_class(tasks), "CheckTaskNodeIsFinished",
                        {"System.Int32", "System.Int32"}, "System.Boolean", false);
                    Object* exception{};
                    if (auto* done = access_.Invoke(method, tasks, stepArgs, &exception); done && !exception)
                        result.worldStepDone = access_.Value<bool>(done);
                }
            } catch (const std::exception& error) {
                LogFailure(context_, std::string("trial world difficulty: ") + error.what());
            }
        }
        LogInfo(context_, "trial entrance: level=" + std::to_string(result.level) + " node=" + std::to_string(result.node) +
            " finished=" + status(result.finished) + " active=" + status(result.active) +
            " logic=" + status(result.logic) + " visible=" + status(result.model) +
            " world=" + std::to_string(result.world) + " shared=" + status(result.shared) +
            " prepared=" + status(result.sceneReady) + " exists=" + status(mapExists) +
            " local=" + status(result.localActive) + " mapDone=" + status(result.mapDone) +
            " serverRecord=" + status(result.hasMapRecord) +
            " recordMatch=" + status(matchingRecord) + " recordActive=" + status(result.recordActive) +
            " recordDone=" + status(result.recordDone) + " worldStepDone=" + status(result.worldStepDone));
        return result;
    }

    void ReadTracedTarget(std::uint64_t generation, bool side) {
        auto& cache = context_.taskPositionCache[side ? 1 : 0];
        const auto now = GetTickCount64();
        auto* image = FindImage("Assembly-CSharp.dll");
        auto* entryClass = image ? api_->il2cpp_class_from_name(image, "Azur.Gameplay", "AzurEntry") : nullptr;
        auto* storeClass = image ? api_->il2cpp_class_from_name(image, "Lens.Gameplay.UI", "StoreManager") : nullptr;
        CabbirdIl2CppObjectV1* entry = nullptr;
        CabbirdIl2CppObjectV1* storeManager = nullptr;
        CabbirdIl2CppObjectV1* dictionary = nullptr;
        if (entryClass == nullptr || storeClass == nullptr || !GetStatic(entryClass, "instance", &entry) ||
            entry == nullptr || !GetObject(entry, entryClass, "m_StoreManager", &storeManager) ||
            storeManager == nullptr || !GetObject(storeManager, storeClass, "m_typeDict", &dictionary) ||
            dictionary == nullptr) {
            LogFailure(context_, "traced target read failed: store lookup");
            return;
        }
        auto* taskManager = FindPlay("Azur.Gameplay.Task.TaskManager");
        std::int32_t storeTask{};
        auto* taskStore = FindStore(dictionary, "Lens.Gameplay.UI.TaskStore");
        if (taskStore) {
            auto* storeKlass = api_->il2cpp_object_get_class(taskStore);
            GetScalar(taskStore, storeKlass, "<highestPriorityTraceTask>k__BackingField", &storeTask);
        }
        // The task manager lists every traced task, main line first, side tasks after it.
        std::vector<std::int32_t> apiList;
        if (taskManager) {
            const auto* getList = access_.MethodNamed(api_->il2cpp_object_get_class(taskManager),"GetTraceTaskList",0);
            if (getList) {
                auto* list = access_.Call(getList,taskManager);
                for (auto* boxed : access_.Items(list)) {
                    const auto id = access_.Value<std::int32_t>(boxed);
                    if (id > 0) apiList.push_back(id);
                }
            }
        }
        if (!taskManager) {
            LogFailure(context_, "traced target: no task manager");
            return;
        }
        auto* managerClass = api_->il2cpp_object_get_class(taskManager);
        auto* table = FindClassAnyImage("Azur.Gameplay.Table", "TDTaskTable");
        const auto* rowFor = access_.Shape(table, "GetData", {"System.Int32", "System.Boolean"},
                                           "Azur.Gameplay.Table.TDTask", true);
        auto* rowClass = FindClassAnyImage("Azur.Gameplay.Table", "TDTask");
        const auto* rowId = access_.Shape(rowClass, "get_id", {}, "System.Int32", false);
        const auto* rowTab = access_.Shape(rowClass, "get_tabType", {}, "System.Int32", false);
        if (!rowFor || !rowTab || !rowId) {
            LogFailure(context_, "traced target: task tab metadata unavailable");
            return;
        }
        std::vector<std::pair<std::int32_t, CabbirdIl2CppObjectV1*>> rows;
        const auto candidates = player_teleport::TaskCandidates(storeTask, apiList, side, [&](std::int32_t id) {
            bool showError = false;
            void* args[]{&id, &showError};
            CabbirdIl2CppObjectV1* exception{};
            auto* row = access_.Invoke(rowFor, nullptr, args, &exception);
            if (!row || exception || access_.Value<std::int32_t>(access_.Call(rowId, row)) != id) return 0;
            rows.emplace_back(id, row);
            return access_.Value<std::int32_t>(access_.Call(rowTab, row));
        });
        if (candidates.empty()) {
            LogInfo(context_, side ? "side target: no tracked branch task" : "main target: no tracked main task");
            return;
        }
        (side ? context_.sideTargetTask : context_.tracedTargetTask).store(candidates.front());
        const auto* getInfos = access_.MethodNamed(managerClass, "GetTaskTraceInfos", 1);
        const auto* getTriggers = access_.Shape(managerClass, "GetTaskNodeCommonData", {"System.Int32"},
            "System.Collections.Generic.List<Azur.Gameplay.Task.TaskMapTriggerData>", false);
        auto* worldClass = api_->il2cpp_class_from_name(image, "Lens.Gameplay.Modules.Azur", "AzurWorld");
        auto* mapClass = api_->il2cpp_class_from_name(image, "Azur.Gameplay.World", "WorldMapMgr");
        CabbirdIl2CppObjectV1* mapManager = nullptr;
        if (worldClass != nullptr) {
            if (const auto* get = access_.MethodNamed(worldClass, "get_WorldMapMgr", 0)) {
                CabbirdIl2CppObjectV1* exception = nullptr;
                mapManager = access_.Invoke(get, nullptr, nullptr, &exception);
                if (exception != nullptr) mapManager = nullptr;
            }
        }
        // A trace may exist before the journal has populated TaskActiveMetadata.
        const auto task_name = [&](std::int32_t task) {
            const auto* method = access_.MethodNamed(managerClass, "TryGetLoadedTaskMetadata", 1);
            void* args[]{&task};
            CabbirdIl2CppObjectV1* error{};
            const auto readable = [](const std::string& value) {
                return value.find_first_not_of("0123456789 ") != std::string::npos;
            };
            if (auto* metadata = access_.Invoke(method, taskManager, args, &error)) {
                auto title = ReadString(metadata, api_->il2cpp_object_get_class(metadata), "<mainTaskName>k__BackingField");
                if (readable(title)) return title;
            }
            const auto* readName = access_.Shape(rowClass, "get_name", {},
                "Lens.Gameplay.Modules.BigWorld.Config.LangString", false);
            for (const auto& [id, row] : rows) {
                if (id != task) continue;
                auto* name = access_.Invoke(readName, row, nullptr, &error);
                if (!name) break;
                const auto* value = access_.Shape(api_->il2cpp_object_get_class(name), "get_value", {},
                                                  "System.String", false);
                if (auto* str = access_.Invoke(value, name, nullptr, &error)) {
                    auto title = access_.runtime.ReadString(str, 4096).value_or(std::string{});
                    if (readable(title)) return title;
                }
                break;
            }
            return std::string{};
        };
        const auto here = ReadCurrentMap();
        if (here <= 0) {
            LogFailure(context_, "traced target: player map unavailable");
            return;
        }
        const auto usable = [](const Vector3& p) {
            return std::isfinite(p.x) && std::isfinite(p.y) && std::isfinite(p.z) &&
                   (p.x != 0 || p.y != 0 || p.z != 0);
        };
        // Every position must have an owner. The first visible MapTaskNode belongs to an
        // arbitrary tracked task, even if the map and the displayed tab are the same.
        struct Place {
            Vector3 position;
            std::int32_t scene;
            std::int32_t worldMap;
            const char* source;
        };
        for (auto task : candidates) {
            void* args[]{&task};
            std::optional<Place> selected;
            const auto consider = [&](CabbirdIl2CppObjectV1* traceInfo, CabbirdIl2CppObjectV1* trigger) {
                auto owner = task;
                if (traceInfo) {
                    auto* cls = api_->il2cpp_object_get_class(traceInfo);
                    const auto* readOwner = access_.Shape(cls, "get_TaskId", {}, "System.Int32", false);
                    if (!readOwner) return;
                    owner = access_.Value<std::int32_t>(access_.Call(readOwner, traceInfo));
                    if (owner != task) return;
                    GetObject(traceInfo, cls, "<TriggerData>k__BackingField", &trigger);
                }
                std::int32_t hudScene{}, worldMapId{}, triggerScene{};
                if (auto* hud = access_.BoxField(traceInfo, "m_HudContext")) {
                    auto* cls = api_->il2cpp_object_get_class(hud);
                    GetScalar(hud, cls, "m_SceneId", &hudScene);
                    GetScalar(hud, cls, "m_WorldMapId", &worldMapId);
                }
                Vector3 triggerPos{};
                bool haveTrigger{};
                if (trigger) {
                    auto* cls = api_->il2cpp_object_get_class(trigger);
                    GetScalar(trigger, cls, "<sceneId>k__BackingField", &triggerScene);
                    CabbirdIl2CppObjectV1* pos{};
                    if (GetObject(trigger, cls, "<targetPos>k__BackingField", &pos) && pos) {
                        auto* pc = api_->il2cpp_object_get_class(pos);
                        haveTrigger = GetScalar(pos, pc, "<x>k__BackingField", &triggerPos.x) &&
                                      GetScalar(pos, pc, "<y>k__BackingField", &triggerPos.y) &&
                                      GetScalar(pos, pc, "<z>k__BackingField", &triggerPos.z) && usable(triggerPos);
                    }
                }
                auto scene = triggerScene > 0 ? triggerScene : (hudScene > 0 ? hudScene : here);
                if (!player_teleport::AcceptTaskPlace(task, owner, here, scene, side)) return;
                if (selected && scene != here) return;
                if (haveTrigger) {
                    selected = Place{triggerPos, scene, 0, "task trigger"};
                    return;
                }
                if (traceInfo) {
                    auto* cls = api_->il2cpp_object_get_class(traceInfo);
                    const auto* position = access_.MethodNamed(cls, "GetPosition", 3);
                    if (position) {
                        for (int attempt{}; attempt < 2; ++attempt) {
                            bool valid{}, addHeight{};
                            auto positionScene = scene;
                            void* arguments[]{&valid, &addHeight, &positionScene};
                            CabbirdIl2CppObjectV1* error{};
                            auto* boxed = access_.Invoke(position, traceInfo, arguments, &error);
                            if (valid && boxed && !error && access_.Name(boxed) == "UnityEngine.Vector3") {
                                const auto point = access_.Value<Vector3>(boxed);
                                if (usable(point) && player_teleport::AcceptTaskPlace(task, owner, here, positionScene, side)) {
                                    selected = Place{point, positionScene, worldMapId, "task trace"};
                                    return;
                                }
                            }
                        }
                    }
                }
                if (scene == here) {
                    if (const auto previous = cache.Read(task, here, generation, now)) {
                        const auto& p = previous->position;
                        selected = Place{{p[0], p[1], p[2]}, here, previous->worldMap, "recent task trace"};
                        return;
                    }
                }
                Vector3 found{};
                const auto byTable = [&]() {
                    if (worldMapId == 0) return false;
                    auto* tableClass = api_->il2cpp_class_from_name(image, "Azur.Gameplay.Table", "TDWorldmapTable");
                    if (tableClass == nullptr) return false;
                    const auto* getData = access_.MethodNamed(tableClass, "GetData", 2);
                    if (getData == nullptr) return false;
                    auto id = worldMapId;
                    auto scene = hudScene != 0 ? hudScene : here;
                    void* arguments[]{&id, &scene};
                    CabbirdIl2CppObjectV1* exception = nullptr;
                    auto* row = access_.Invoke(getData, nullptr, arguments, &exception);
                    if (row == nullptr || exception != nullptr) return false;
                    auto* rowClass = api_->il2cpp_object_get_class(row);
                    const auto* getPosition = access_.MethodNamed(rowClass, "get_Position", 0);
                    if (getPosition == nullptr) return false;
                    exception = nullptr;
                    auto* boxed = access_.Invoke(getPosition, row, nullptr, &exception);
                    if (boxed == nullptr || exception != nullptr) return false;
                    if (access_.Name(boxed) != "UnityEngine.Vector3") return false;
                    found = access_.Value<Vector3>(boxed);
                    if (!std::isfinite(found.x) || !std::isfinite(found.y) || !std::isfinite(found.z)) return false;
                    // A row without a place answers with zeros, and an id of another layer answers with a
                    // number no place of this game has. The world coordinates sit within a few thousand.
                    const auto plausible = [](double v) { return std::abs(v) <= 5000.0; };
                    if (!plausible(found.x) || !plausible(found.y) || !plausible(found.z) ||
                        (found.y == 0.0f && found.z == 0.0f)) {
                        LogInfo(context_, "traced target: the map table has no usable place for " +
                                           std::to_string(worldMapId) + " (" + Number(found.x) + ',' +
                                           Number(found.y) + ',' + Number(found.z) + ")");
                        return false;
                    }
                    LogInfo(context_, "traced target: the map table gave the place of the task");
                    return true;
                };
                const auto byMap = [&]() {
                    if (worldMapId == 0 || mapManager == nullptr || mapClass == nullptr) return false;
                    const auto* resolve =
                        access_.MethodNamed(mapClass, "GetWorldMapCreatePos", 2);
                    if (resolve == nullptr) return false;
                    auto id = worldMapId;
                    void* arguments[]{&id, &found};
                    CabbirdIl2CppObjectV1* exception = nullptr;
                    auto* boxed = access_.Invoke(resolve, mapManager, arguments, &exception);
                    if (boxed == nullptr || exception != nullptr) {
                        LogInfo(context_, "traced target: the map call failed for " + std::to_string(worldMapId) +
                                           (exception != nullptr ? " (exception)" : " (no result)"));
                        return false;
                    }
                    if (!access_.Value<bool>(boxed)) {
                        LogInfo(context_, "traced target: the map knows no place for " + std::to_string(worldMapId));
                        return false;
                    }
                    LogInfo(context_, "traced target: the map gave the place of the task");
                    return true;
                };
                if ((byMap() || byTable()) && usable(found)) {
                    if (hudScene > 0) scene = hudScene;
                    if (player_teleport::AcceptTaskPlace(task, owner, here, scene, side))
                        selected = Place{found, scene, worldMapId, "task map"};
                }
            };
            CabbirdIl2CppObjectV1* error{};
            if (getInfos) {
                auto* traces = access_.Invoke(getInfos, taskManager, args, &error);
                for (auto* trace : access_.Items(traces)) {
                    if (trace) consider(trace, nullptr);
                    if (selected && selected->scene == here) break;
                }
            }
            // Task scenes may only publish an active trigger and no world trace.
            if ((!selected || selected->scene != here) && getTriggers) {
                auto* triggers = access_.Invoke(getTriggers, taskManager, args, &error);
                for (auto* trigger : access_.Items(triggers)) {
                    if (trigger) consider(nullptr, trigger);
                    if (selected && selected->scene == here) break;
                }
            }
            if (!selected) {
                if (const auto previous = cache.Read(task, here, generation, now)) {
                    const auto& p = previous->position;
                    selected = Place{{p[0], p[1], p[2]}, here, previous->worldMap, "recent task trace"};
                }
            }
            if (!selected) continue;
            const auto& [found, chosenScene, worldMapId, source] = *selected;
            if (chosenScene == here && std::string_view(source) != "recent task trace")
                cache.Store(task, here, generation, now, {{found.x, found.y, found.z}, worldMapId});
            const auto name = std::make_shared<const std::string>(task_name(task));
            (side ? context_.sideTargetName : context_.tracedTargetName).store(name);
            if (!side) context_.tracedTargetCrossMap.store(chosenScene != here);
            if (side) {
                context_.sideTargetX.store(found.x);
                context_.sideTargetY.store(found.y);
                context_.sideTargetZ.store(found.z);
                context_.sideTargetTask.store(task);
                if (player_teleport::TrialEntrance::Matches(task, chosenScene, worldMapId)) {
                    const auto trial = InspectTrial(taskManager, worldClass, mapManager, taskStore);
                    context_.trial.store(std::make_shared<const player_teleport::TrialEntrance>(trial));
                }
                context_.sideTargetValid.store(true);
                cabbird::plugins::usage::Used(256);
            } else {
                context_.tracedTargetX.store(found.x);
                context_.tracedTargetY.store(found.y);
                context_.tracedTargetZ.store(found.z);
                context_.tracedTargetTask.store(task);
                context_.tracedScene = chosenScene;
                context_.tracedTargetValid.store(true);
                cabbird::plugins::usage::Used(128);
            }
            LogInfo(context_, std::string(side ? "side target: task=" : "traced target: task=") +
                std::to_string(task) + " named=" + (name->empty() ? "no" : "yes") + " source=" + source + " scene=" + std::to_string(chosenScene) +
                " worldMap=" + std::to_string(worldMapId) + " pos=(" + Number(found.x) +
                ',' + Number(found.y) + ',' + Number(found.z) + ")");
            return;
        }
        (side ? context_.sideTargetName : context_.tracedTargetName).store(
            std::make_shared<const std::string>(task_name(candidates.front())));
        LogFailure(context_, std::string(side ? "side target" : "main target") + ": no owned position for task=" +
                             std::to_string(candidates.front()));
    }
   private:
    void Fail(std::uint64_t generation, std::string_view stage) {
        auto target = std::make_shared<TrackedTarget>();
        target->status = TrackedTarget::Status::Failed;
        target->generation = generation;
        context_.tracked.store(std::move(target));
        LogFailure(context_, std::string("tracked target read failed: ") + std::string(stage));
    }

    CabbirdIl2CppImageV1* FindImage(const char* name) {
        auto* domain = api_->il2cpp_domain_get();
        if (domain == nullptr)
            return nullptr;
        std::size_t count = 0;
        const CabbirdIl2CppAssemblyV1** assemblies = api_->il2cpp_domain_get_assemblies(domain, &count);
        if (assemblies == nullptr)
            return nullptr;
        for (std::size_t index = 0; index < count; ++index) {
            auto* image = api_->il2cpp_assembly_get_image(assemblies[index]);
            if (image == nullptr)
                continue;
            const char* imageName = api_->il2cpp_image_get_name(image);
            if (imageName != nullptr && std::strcmp(imageName, name) == 0)
                return image;
        }
        return nullptr;
    }

    bool GetStatic(CabbirdIl2CppClassV1* cls, const char* field, CabbirdIl2CppObjectV1** out) {
        return access_.Static(cls, field, out);
    }

    bool GetObject(CabbirdIl2CppObjectV1* object, CabbirdIl2CppClassV1* cls, const char* field,
                   CabbirdIl2CppObjectV1** out) {
        return access_.Reference(object, cls, field, out);
    }

    template <typename T>
    bool GetScalar(CabbirdIl2CppObjectV1* object, CabbirdIl2CppClassV1* cls, const char* field, T* out) {
        return access_.Scalar(object, cls, field, out);
    }

    CabbirdIl2CppObjectV1* FindStore(CabbirdIl2CppObjectV1* dictionary, const char* className) {
        for (const auto& entry : access_.Entries(dictionary))
            if (entry.value && ClassName(entry.value) == className) return entry.value;
        return nullptr;
    }
    CabbirdIl2CppObjectV1* FindMapStore(CabbirdIl2CppObjectV1* dictionary) {
        return FindStore(dictionary, "Lens.Gameplay.UI.MapStore");
    }

    std::string ClassName(CabbirdIl2CppObjectV1* object) {
        return access_.Name(object);
    }

    std::string ReadString(CabbirdIl2CppObjectV1* object, CabbirdIl2CppClassV1* cls, const char* field) {
        CabbirdIl2CppObjectV1* value{};
        if (!GetObject(object,cls,field,&value) || access_.Name(value) != "System.String") return {};
        return access_.runtime.ReadString(value,4096).value_or(std::string{});
    }

    static std::string VectorText(const std::array<double, 3>& value) {
        char text[96]{};
        std::snprintf(text, sizeof(text), "(%.2f, %.2f, %.2f)", value[0], value[1], value[2]);
        return text;
    }

    Context& context_;
    const CabbirdIl2CppApiV1* api_{};
    player_teleport::TrackedAccess access_;
};
CabbirdStatusV1 TrackedUnavailable(Context& c, const char* reason) noexcept {
    try { LogFailure(c,std::string("Tracked target metadata: ") + reason); } catch (...) {}
    return Status(CABBIRD_STATUS_V1_UNAVAILABLE);
}
CabbirdStatusV1 CABBIRD_CALL ReadTrackedCallback(void* raw, const CabbirdIl2CppApiV2* api) noexcept {
    auto& c = *static_cast<Context*>(raw);
    if (api == nullptr)
        return Status(CABBIRD_STATUS_V1_INVALID_ARGUMENT);
    try {
        TrackedReader(c, api).Run(c.readGeneration);
        if (const auto target = c.tracked.load(); target && TrackedPositionReady(*target) &&
            target->generation == c.readGeneration) cabbird::plugins::usage::Used(512);
    } catch (const std::exception& e) {
        c.tracked.store({});
        return TrackedUnavailable(c,e.what());
    } catch (...) {
        c.tracked.store({});
        return Status(CABBIRD_STATUS_V1_FAILED);
    }
    return cabbird::sdk::Ok();
}
CabbirdStatusV1 CABBIRD_CALL ReadTracedTargetCallback(void* raw, const CabbirdIl2CppApiV2* api) noexcept {
    auto& c = *static_cast<Context*>(raw);
    ClearTaskTarget(c,false);
    if (api == nullptr)
        return Status(CABBIRD_STATUS_V1_INVALID_ARGUMENT);
    try {
        TrackedReader(c, api).ReadTracedTarget(c.readGeneration, false);
    } catch (const std::exception& e) {
        return TrackedUnavailable(c,e.what());
    } catch (...) {
        return Status(CABBIRD_STATUS_V1_FAILED);
    }
    return cabbird::sdk::Ok();
}
CabbirdStatusV1 CABBIRD_CALL TransferTracedTargetCallback(void* raw, const CabbirdIl2CppApiV2* api) noexcept {
    auto& c = *static_cast<Context*>(raw);
    if (api == nullptr)
        return Status(CABBIRD_STATUS_V1_INVALID_ARGUMENT);
    try {
        TrackedReader reader(c, api);
        const player_teleport::TaskTransfer pending{c.tracedTargetTask.load(), reader.ReadCurrentMap(), c.tracedScene};
        if (!pending.Valid() || !reader.RequestCrossMapTransfer(pending.task)) return Status(CABBIRD_STATUS_V1_FAILED);
        c.transfer = pending;
    } catch (const std::exception& e) {
        return TrackedUnavailable(c,e.what());
    } catch (...) {
        return Status(CABBIRD_STATUS_V1_FAILED);
    }
    return cabbird::sdk::Ok();
}
CabbirdStatusV1 CABBIRD_CALL PollMapCallback(void* raw, const CabbirdIl2CppApiV2* api) noexcept {
    auto& c = *static_cast<Context*>(raw);
    if (api == nullptr)
        return Status(CABBIRD_STATUS_V1_INVALID_ARGUMENT);
    try {
        TrackedReader(c, api).ReadCurrentMap();
    } catch (const std::exception& e) {
        return TrackedUnavailable(c,e.what());
    } catch (...) {
        return Status(CABBIRD_STATUS_V1_FAILED);
    }
    return cabbird::sdk::Ok();
}
CabbirdStatusV1 CABBIRD_CALL ConfirmTransferCallback(void* raw, const CabbirdIl2CppApiV2* api) noexcept {
    auto& c = *static_cast<Context*>(raw);
    if (api == nullptr)
        return Status(CABBIRD_STATUS_V1_INVALID_ARGUMENT);
    try {
        if (TrackedReader(c, api).ConfirmTransferPrompt()) c.confirmTransfer.store(false);
    } catch (const std::exception& e) {
        return TrackedUnavailable(c,e.what());
    } catch (...) {
        return Status(CABBIRD_STATUS_V1_FAILED);
    }
    return cabbird::sdk::Ok();
}
CabbirdStatusV1 CABBIRD_CALL ReadSideTargetCallback(void* raw, const CabbirdIl2CppApiV2* api) noexcept {
    auto& c = *static_cast<Context*>(raw);
    ClearTaskTarget(c,true);
    if (api == nullptr)
        return Status(CABBIRD_STATUS_V1_INVALID_ARGUMENT);
    try {
        TrackedReader(c, api).ReadTracedTarget(c.readGeneration, true);
    } catch (const std::exception& e) {
        return TrackedUnavailable(c,e.what());
    } catch (...) {
        return Status(CABBIRD_STATUS_V1_FAILED);
    }
    return cabbird::sdk::Ok();
}
CabbirdStatusV1 CABBIRD_CALL ReadMarksCallback(void* raw, const CabbirdIl2CppApiV2* api) noexcept {
    auto& c = *static_cast<Context*>(raw);
    if (api == nullptr)
        return Status(CABBIRD_STATUS_V1_INVALID_ARGUMENT);
    try {
        TrackedReader(c, api).ReadMarks(c.readGeneration);
    } catch (const std::exception& e) {
        c.marks.store({});
        return TrackedUnavailable(c,e.what());
    } catch (...) {
        c.marks.store({});
        return Status(CABBIRD_STATUS_V1_FAILED);
    }
    return cabbird::sdk::Ok();
}
void CABBIRD_CALL Update(void* raw, double delta) noexcept {
    try {
        auto& c = *static_cast<Context*>(raw);
        if (c.motionHold.id != 0) {
            c.holdRemaining -= std::max(0.0, delta);
            if (c.holdRemaining <= 0)
                ReleaseMotionHold(c);
        }
        const auto player = ReadPlayer(c.player);
        const bool live = PlayerValid(player);
        if (c.scene != player.generation || !live) {
            c.verifyArmed.store(false);
            if (!c.awaitingArrival.load() && !c.awaitingRead.load()) {
                c.settleArmed.store(false);
                c.lastMoveValid = false;
            }
            c.gameRoles.reset();
            c.gameIdentities.reset();
            c.scanRemaining = 0;
            c.scene = player.generation;
            c.tracked.store(std::shared_ptr<const TrackedTarget>{});
            c.readTracked.store(false);
            c.teleportTracked.store(false);
            c.hotkeyTeleport.store(false);
            // A pending cross-map transfer still owns its task id; visible
            // coordinates belong to the old player generation and cannot be used.
            ClearTaskTarget(c,false,false);
            ClearTaskTarget(c,true,false);
            ReleaseMotionHold(c);
        }
        {
            std::scoped_lock lock(c.settingsMutex);
            c.effective = c.settings;
            PublishEffectiveLocked(c);
            auto& reading = c.coordinateReading;
            if (c.settings.watchCoordinates || c.refreshCoordinates || !live || !PlayerValid(reading) ||
                reading.entity_id != player.entity_id || reading.generation != player.generation) {
                if (live && c.refreshCoordinates) cabbird::plugins::usage::Used(32);
                reading = player;
                c.refreshCoordinates = false;
            }
        }
        c.hotkeys.Update();
        // Held hotkeys override the saved settings for this tick.
        cabbird::plugins::usage::EnabledMask(8 | 16 | 1024 | 32768,
            (c.ctrlMapClick.load() ? 8 : 0) | (c.crossMapEnabled.load() ? 16 : 0) |
            (c.tracking.load() ? 1024 : 0) | (c.groundEnabled.load() || c.mapGround.load() ? 32768 : 0));
        const bool enableCtrl = c.ctrlMapClick.load() && c.mapIl2cpp && c.teleport;
        if (enableCtrl != c.ctrlShortcutRequested) {
            c.ctrlShortcutRequested = enableCtrl;
            if (!enableCtrl) c.ctrlClick.Release(*c.input);
            else if (!c.ctrlClick.Bind(*c.input, "player-teleport.map-ctrl-click"))
                LogFailure(c, c.text.Text("map.ctrl-conflict", "Ctrl + left click is unavailable, check for hotkey conflicts"));
        }
        auto ctrlClick = c.ctrlClick.Take();
        if (!enableCtrl || !live || c.busy.load()) ctrlClick.reset();
        if (auto point = c.pointKeys.Update(c.savedPoints); point && live && c.teleport && !c.busy.load())
            c.savedTeleport.store(std::move(point));
        if (c.readPositionRequested.exchange(false)) {
            if (live) {
                std::scoped_lock lock(c.settingsMutex);
                c.settings.relative = c.effective.relative = 0;
                c.invalidPosition.reset();
                std::copy(player.position,player.position+3,c.settings.position.begin());
                SaveSettingsLocked(c);
                cabbird::plugins::usage::Used(32);
            } else LogFailure(c,c.text.Text("error.no_player","A controlled player is required"));
        }
        if (c.coordinateTeleportRequested.exchange(false)) {
            if (live && c.teleport && !c.busy.load()) {
                Model current;
                current.player = player;
                std::scoped_lock lock(c.settingsMutex);
                Queue(c,current,player.entity_id,true);
            } else if (!live) LogFailure(c,c.text.Text("error.no_player","A controlled player is required"));
        }
        if (live && (!c.worldActive || !c.gameRoles))
            c.rescan.store(true);
        c.worldActive = live;
        PollControlled(c, player);
        const bool pendingDestination = c.intent.load() || c.savedTeleport.load() || c.mapTeleport.load() ||
            (c.selectedTeleport.load() && c.selectedMapPoint.load());
        const bool otherDestination = UpdateExtras(c, player, delta, ctrlClick) || pendingDestination;
        const bool hotkeyRead = c.hotkeyTeleport.exchange(false);
        const bool buttonRead = c.readTracked.exchange(false);
        const bool can_read =
            live && c.mapIl2cpp && c.mapIl2cpp->with_runtime_v2;
        // User input supersedes automatic follow-ups from a previous trip. A plain
        // read must never inherit the move intent from a hotkey or an expired retry.
        const bool mainKey = c.hotkeyTracedTarget.exchange(false);
        const bool sideKey = c.hotkeySideTarget.exchange(false);
        const bool readMain = c.readTracedTarget.exchange(false);
        const bool readSide = c.readSideTarget.exchange(false);
        bool moveMain = c.teleportTracedTarget.exchange(false);
        bool moveSide = c.teleportSideTarget.exchange(false);
        const bool explicitRead = readMain || readSide;
        const bool differentMove = mainKey || sideKey || moveMain || moveSide || explicitRead ||
            hotkeyRead || buttonRead || c.teleportTracked.load() || c.markTeleport.load() || otherDestination;
        if (differentMove || (c.transfer.Valid() && !c.crossMapEnabled.load())) {
            c.transfer = {};
            c.settleArmed.store(false);
            c.verifyArmed.store(false);
            c.awaitingRead.store(false);
            c.awaitingArrival.store(false);
            c.confirmTransfer.store(false);
            c.transferTracedTarget.store(false);
            c.confirmReads = 0;
            c.retries = 0;
        }
        // Only an explicit shortcut or this frame's own settled trip can combine
        // reading and moving. Never leave a queued intent behind on failure.
        bool resumeMain{};
        if (c.awaitingRead.load()) {
            c.readDeadline -= std::max(0.0, delta);
            if (can_read) {
                c.awaitingRead.store(false);
                c.settleArmed.store(true);
                c.settleTimer = 2.0;
                c.retries = 0;
                LogInfo(c, "arrival: the player is readable, waiting for the game to settle");
            } else if (c.readDeadline <= 0.0) {
                c.awaitingRead.store(false);
                LogFailure(c, c.text.Text("error.tracked_unavailable", "Tracked target reading is unavailable"));
            }
        }
        if (buttonRead || hotkeyRead) {
            if (can_read) {
                c.tracked.store(std::shared_ptr<const TrackedTarget>{});
                c.readGeneration = player.generation;
                const auto status = c.mapIl2cpp->with_runtime_v2(c.mapIl2cpp->user, ReadTrackedCallback, &c);
                const auto target = c.tracked.load();
                if (!Succeeded(status) && (!target || target->generation != player.generation)) {
                    auto failed = std::make_shared<TrackedTarget>();
                    failed->status = TrackedTarget::Status::Failed;
                    failed->generation = player.generation;
                    c.tracked.store(std::move(failed));
                }
                if (hotkeyRead) {
                    const auto fresh = c.tracked.load();
                    if (fresh && TrackedPositionReady(*fresh) && c.teleport &&
                        fresh->generation == player.generation)
                        StartTrackedTeleport(c, player, *fresh);
                    else
                        LogFailure(c, c.text.Text("log.no_tracked_target",
                                                  "No tracked target is available for teleport"));
                }
            } else if (hotkeyRead) {
                LogFailure(c, c.text.Text("error.tracked_unavailable",
                                          "Tracked target reading is unavailable"));
            }
        }
        if (c.settleArmed.load()) {
            c.settleTimer -= std::max(0.0, delta);
            if (c.settleTimer <= 0.0) {
                c.settleArmed.store(false);
                resumeMain = true;
                LogInfo(c, "arrival: reading the target after the wait");
            }
        }
        if (c.verifyArmed.load()) {
            c.verifyTimer -= std::max(0.0, delta);
            if (c.verifyTimer <= 0.0) {
                c.verifyArmed.store(false);
                const auto placed = ReadPlayer(c.player);
                if (PlayerValid(placed)) {
                    const auto dx = placed.position[0] - c.expected[0];
                    const auto dy = placed.position[1] - c.expected[1];
                    const auto dz = placed.position[2] - c.expected[2];
                    const auto distance = std::sqrt(dx * dx + dy * dy + dz * dz);
                    const auto mx = placed.position[0] - c.verifyFrom[0];
                    const auto my = placed.position[1] - c.verifyFrom[1];
                    const auto mz = placed.position[2] - c.verifyFrom[2];
                    const auto moved = std::sqrt(mx * mx + my * my + mz * mz);
                    // A write that did not take leaves the player where it stood; a write that landed
                    // somewhere a few metres off is still the teleport the player asked for.
                    if (distance >= 2.0 && moved < 2.0 && c.retries < 2) {
                        ++c.retries;
                        LogInfo(c, "arrival: the teleport did not take (the player did not move), retrying");
                        // Put the player on the place that was asked for. Reading the target again
                        // would follow the task to its next step and keep moving the player on.
                        if (!c.busy.load(std::memory_order_relaxed)) BeginMotionHold(c, placed);
                        QueueToPosition(c, placed, c.expected);
                        if (!c.busy.load(std::memory_order_relaxed)) ReleaseMotionHold(c);
                        c.verifyTimer = 2.5;
                        c.verifyArmed.store(true);
                    } else {
                        if (distance >= 2.0 && moved < 2.0)
                            LogFailure(c, "arrival: move could not be confirmed after retries");
                        else
                            LogInfo(c, "arrival: distance to target " + Number(distance) + " m");
                        c.retries = 0;
                    }
                }
            }
        }
        if (readMain || mainKey || resumeMain) {
            ClearTaskTarget(c,false);
            if (can_read) {
                c.readGeneration = player.generation;
                const auto status = c.mapIl2cpp->with_runtime_v2(c.mapIl2cpp->user, ReadTracedTargetCallback, &c);
                if (!Succeeded(status)) ClearTaskTarget(c,false);
                if (resumeMain || (mainKey && !sideKey && !explicitRead && !moveSide)) {
                    if (resumeMain && c.transfer.Valid() &&
                        (!c.transfer.Matches(c.tracedTargetTask.load(), c.tracedScene) || c.tracedTargetCrossMap.load())) {
                        c.confirmReads = 0;
                        c.transfer = {};
                        LogFailure(c, c.text.Text("error.transfer-target", "The task or map changed during transfer"));
                    } else if (!c.tracedTargetValid.load()) {
                        c.confirmReads = 0;
                        LogFailure(c, c.text.Text("log.no_traced_target", "No traced target position is available"));
                    } else if (c.confirmReads < 1 && c.lastMoveValid &&
                               std::abs(c.lastMoveTarget[0] - c.tracedTargetX.load()) < 2.0 &&
                               std::abs(c.lastMoveTarget[1] - c.tracedTargetY.load()) < 2.0 &&
                               std::abs(c.lastMoveTarget[2] - c.tracedTargetZ.load()) < 2.0) {
                        // The game can still answer with the step that was just finished. Read once
                        // more after a short wait and move on the answer of that read.
                        ++c.confirmReads;
                        LogInfo(c, "reached the target, reading it once more before moving");
                        c.settleArmed.store(true);
                        c.settleTimer = 0.3;
                    } else {
                        c.confirmReads = 0;
                        moveMain = true;
                    }
                }
            } else if (resumeMain) {
                // The world is still being placed after the jump, so the read cannot happen yet. Keep
                // waiting instead of dropping the second half of the trip.
                c.awaitingRead.store(true);
                c.readDeadline = 20.0;
            } else {
                LogFailure(c, c.text.Text("error.tracked_unavailable", "Tracked target reading is unavailable"));
            }
        }
        // A distant read can resolve the map point before the portal is loaded.
        // Inspect it once in interaction range, without scheduling movement or input.
        const bool arrivedAtTrial = c.inspectTrialOnArrival && !differentMove && can_read &&
            !c.busy.load() && TrialDistance(c, player) <= player_teleport::TrialEntrance::interactionRange;
        // A hot reload drops the old generation's task snapshot. Re-read once
        // if already in game, with no pending input or movement. Do not poll
        // task stores during login or enqueue any action on the player's behalf.
        const bool restoreSide = std::exchange(c.firstUpdate, false) && can_read && !differentMove &&
            !c.busy.load() && !c.awaitingArrival.load() && !c.awaitingRead.load();
        if (readSide || sideKey || arrivedAtTrial || restoreSide) {
            ClearTaskTarget(c,true);
            if (can_read) {
                c.readGeneration = player.generation;
                const auto status = c.mapIl2cpp->with_runtime_v2(c.mapIl2cpp->user, ReadSideTargetCallback, &c);
                if (!Succeeded(status)) ClearTaskTarget(c,true);
                if (c.trial.load() && c.sideTargetValid.load()) {
                    const auto distance = TrialDistance(c, player);
                    c.inspectTrialOnArrival = !arrivedAtTrial && distance > player_teleport::TrialEntrance::interactionRange;
                    LogInfo(c, "trial proximity: distance=" + Number(distance, 2) +
                        " heightDelta=" + Number(player.position[1] - c.sideTargetY.load(), 2));
                }
                if (sideKey && !mainKey && !explicitRead && !moveMain) {
                    if (c.sideTargetValid.load())
                        moveSide = true;
                    else
                        LogFailure(c, c.text.Text("log.no_traced_target", "No traced target position is available"));
                }
            } else {
                LogFailure(c, c.text.Text("error.tracked_unavailable", "Tracked target reading is unavailable"));
            }
        }
        if (c.readMarks.exchange(false)) {
            if (can_read) {
                c.readGeneration = player.generation;
                static_cast<void>(c.mapIl2cpp->with_runtime_v2(c.mapIl2cpp->user, ReadMarksCallback, &c));
            } else {
                LogFailure(c, c.text.Text("error.tracked_unavailable", "Tracked target reading is unavailable"));
            }
        }
        if (moveMain && !moveSide && !explicitRead && !c.busy.load() && c.tracedTargetValid.load()) {
            const bool crossMap = c.tracedTargetCrossMap.load();

            LogInfo(c, crossMap ? "the traced task stands in another map"
                                 : "the traced task stands in the map of the player");
            if (crossMap && !c.crossMapEnabled.load()) {
                LogFailure(c, c.text.Text("tracked.other_map", "The task stands in another map"));
            } else if (crossMap) {
                // The task stands in another map. The game has to load that
                // map, so it is the game that takes the player there.
                c.transferTracedTarget.store(true);
            } else {
                const std::array<double, 3> position{c.tracedTargetX.load(), c.tracedTargetY.load(),
                                                     c.tracedTargetZ.load()};
                const auto tx = player.position[0] - position[0];
                const auto ty = player.position[1] - position[1];
                const auto tz = player.position[2] - position[2];
                const auto toTarget = std::sqrt(tx * tx + ty * ty + tz * tz);
                // A place that is where the player already stands is the step that was just finished:
                // the game has not published the next one yet, and moving there would go backwards.
                if (live && c.tracedTargetValid.load() && toTarget < 3.0 && c.retries < 2) {
                    ++c.retries;
                    LogInfo(c, "the place of the task is where the player stands, reading it again");
                    c.settleArmed.store(true);
                    c.settleTimer = 1.0;
                } else if (live && toTarget < 2.0) {
                    c.retries = 0;
                    LogInfo(c, "arrival: already within two metres of the task");
                } else if (live && c.teleport && c.tracedTargetValid.load()) {
                    c.retries = 0;
                    if (!c.busy.load(std::memory_order_relaxed))
                        BeginMotionHold(c, player);
                    QueueToPosition(c, player, position);
                    if (!c.busy.load(std::memory_order_relaxed))
                        ReleaseMotionHold(c);
                    c.expected = position;
                    c.lastMoveTarget = position;
                    c.lastMoveValid = true;
                    c.verifyFrom = {player.position[0], player.position[1], player.position[2]};
                    c.verifyTimer = 2.5;
                    c.verifyArmed.store(true);
                } else {
                    LogFailure(c, c.text.Text("log.no_traced_target", "No traced target position is available"));
                }
            }
        }
        // Once the game has moved the player to the other map, read the target again there and let
        // the ordinary position teleport finish the trip.
        if (c.awaitingArrival.load()) {
            c.arrivalDeadline -= std::max(0.0, delta);
            c.arrivalTimer -= std::max(0.0, delta);
            if (c.arrivalDeadline <= 0.0) {
                c.awaitingArrival.store(false);
                c.confirmTransfer.store(false);
                c.transfer = {};
                LogInfo(c, "arrival: destination map was not reached");
            } else if (c.arrivalTimer <= 0.0) {
                c.arrivalTimer = 0.5;
                if (c.mapIl2cpp && c.mapIl2cpp->with_runtime_v2)
                    c.mapIl2cpp->with_runtime_v2(c.mapIl2cpp->user, PollMapCallback, &c);
                const auto now = c.currentMapId.load();
                const auto before = c.transfer.source;
                if (now && now != static_cast<std::uint32_t>(before) &&
                    now != static_cast<std::uint32_t>(c.transfer.destination)) {
                    c.awaitingArrival.store(false);
                    c.confirmTransfer.store(false);
                    c.transfer = {};
                    LogFailure(c, c.text.Text("error.transfer-target", "The task or map changed during transfer"));
                } else if (now && now == static_cast<std::uint32_t>(c.transfer.destination)) {
                    if (now != static_cast<std::uint32_t>(before)) cabbird::plugins::usage::Used(16);
                    c.awaitingArrival.store(false);
                    c.confirmTransfer.store(false);
                    c.awaitingRead.store(true);
                    c.readDeadline = 20.0;
                    LogInfo(c, "arrival: map " + std::to_string(before) + " -> " + std::to_string(now) +
                        ", the target is read once the player is readable");
                }
            }
        }
        if (c.transferTracedTarget.exchange(false) && c.mapIl2cpp && c.mapIl2cpp->with_runtime_v2 &&
            Succeeded(c.mapIl2cpp->with_runtime_v2(c.mapIl2cpp->user, TransferTracedTargetCallback, &c))) {
            c.confirmDelay = 20.0;
            c.confirmWait_ = 1.0;
            c.jumpAttempts = 0;
            c.jumpTimer = 0.0;
            c.pageSeen = 0;
            c.confirmTransfer.store(true);
            c.arrivalTimer = 1.0;
            c.arrivalDeadline = 120.0;
            c.awaitingArrival.store(true);
        }
        // The question of the game is looked for while the player is on the
        // way to the task. The player may need a moment to press the button
        // of the task, and the question of the game comes after that.
        if (c.confirmTransfer.load()) {
            c.confirmDelay -= std::max(0.0, delta);
            c.jumpTimer -= std::max(0.0, delta);
            if (c.confirmDelay <= 0.0) {
                c.confirmTransfer.store(false);
                LogInfo(c, "cross map: the game was not asked, so nothing was answered");
            } else if (c.confirmWait_ <= 0.0) {
                // The question of the game is looked for again and again,
                // because the player may need a moment for the button of the
                // task.
                c.confirmWait_ = 0.25;
                if (c.mapIl2cpp && c.mapIl2cpp->with_runtime_v2)
                    c.mapIl2cpp->with_runtime_v2(c.mapIl2cpp->user, ConfirmTransferCallback, &c);
            } else {
                c.confirmWait_ -= std::max(0.0, delta);
            }
        }
        if (moveSide && !moveMain && !explicitRead && !c.busy.load()) {
            const std::array<double, 3> position{c.sideTargetX.load(), c.sideTargetY.load(), c.sideTargetZ.load()};
            if (live && c.teleport && c.sideTargetValid.load()) {
                if (!c.busy.load(std::memory_order_relaxed))
                    BeginMotionHold(c, player);
                QueueToPosition(c, player, position);
                if (!c.busy.load(std::memory_order_relaxed))
                    ReleaseMotionHold(c);
            } else {
                LogFailure(c, c.text.Text("log.no_traced_target", "No traced target position is available"));
            }
        }
        if (c.markTeleport.exchange(false)) {
            const std::array<double, 3> position{c.markX.load(), c.markY.load(), c.markZ.load()};
            if (live && c.teleport) {
                if (!c.busy.load(std::memory_order_relaxed))
                    BeginMotionHold(c, player);
                QueueToPosition(c, player, position);
                if (!c.busy.load(std::memory_order_relaxed))
                    ReleaseMotionHold(c);
            } else {
                LogFailure(c, c.text.Text("log.no_mark_target", "No saved map marker at that index"));
            }
        }
        if (c.teleportTracked.exchange(false)) {
            const auto target = c.tracked.load();
            if (target && TrackedPositionReady(*target) && live && c.teleport &&
                target->generation == player.generation)
                StartTrackedTeleport(c, player, *target);
        }
        if (c.mover.Busy()) {
            c.mover.Tick(player, c.entities, c.transforms);
            if (!c.mover.Busy()) {
                ReportMoveFailure(c, c.mover.Result().state);
                c.busy.store(false);
            }
        }
        if (const auto intent = c.intent.exchange({})) {
            if (intent->controlled)
                StartExtraMove(c, intent->move, player, intent->ground);
            else {
                c.mover.Apply(intent->move, player, c.entities, c.transforms);
                if (!c.mover.Busy()) {
                    ReportMoveFailure(c, c.mover.Result().state);
                    c.busy.store(false);
                }
            }
        }
        if (PlayerValid(player) && c.entities) {
            if (c.rescan.exchange(false)) {
                c.scanRemaining = 0.8;
                c.scanStep = 0.4;
            }
            if (c.tracking.load()) {
                c.trackingElapsed += std::max(0.0, delta);
                if (c.trackingElapsed >= 5) {
                    c.trackingElapsed = 0;
                    c.scanRemaining = 0.8;
                    c.scanStep = 0.4;
                }
            }
            if (c.scanRemaining > 0) {
                if (c.entities->set_want_labels)
                    c.entities->set_want_labels(c.entities->user, 1);
                c.scanRemaining -= std::max(0.0, delta);
                c.scanStep += std::max(0.0, delta);
                if (c.scanStep >= 0.4) {
                    c.scanStep = 0;
                    auto frame = std::make_shared<EntityFrame>();
                    frame->player = player;
                    ReadEntities(c.entities, *frame, 128, true);
                    c.gameIdentities = std::make_shared<EntityIdentities>(c.mover.Capture(*frame));
                    if (c.tracking.load() && !frame->rows.empty()) cabbird::plugins::usage::Used(1024);
                    c.gameRoles = std::move(frame);
                }
            }
        }
        auto model = std::make_shared<Model>();
        model->player = player;
        model->roles = c.gameRoles;
        model->identities = c.gameIdentities;
        c.model.store(std::move(model));
    } catch (...) {
    }
}
void DrawPlayerText(const CabbirdUiServiceV1* ui, CabbirdStringViewV1 value) {
    if (ui->struct_size >= offsetof(CabbirdUiServiceV1, text_wrapped) + sizeof(ui->text_wrapped) && ui->text_wrapped)
        ui->text_wrapped(ui->user, value);
    else ui->text(ui->user, value);
}

bool DrawSearch(Context& c, const std::string& label, std::string& query, std::string_view scope) {
    const auto* ui = c.ui;
    if (!ui->input_text) return false;
    std::array<char, 161> edit{};
    std::copy(query.begin(), query.end(), edit.begin());
    bool changed = ui->input_text(ui->user, StringView(label), edit.data(), edit.size(), 0) != 0;
    if (changed) query = edit.data();
    if (!query.empty()) {
        if (ui->same_line) ui->same_line(ui->user, 0, 8);
        if (ui->button_enabled(ui->user, StringView(c.text.Label("points.clear_filter", "Clear filter", scope)), 0, 0, 1)) {
            query.clear();
            changed = true;
        }
    }
    return changed;
}

class PlayerList {
public:
    PlayerList(const CabbirdUiServiceV1* ui, const std::string& id, std::size_t count)
        : ui_(count > 3 && ui->begin_child && ui->end_child ? ui : nullptr) {
        visible_ = !ui_ || BeginResponsiveList(ui_, id, 1);
    }
    ~PlayerList() { if (ui_) ui_->end_child(ui_->user); }
    explicit operator bool() const { return visible_; }
private:
    const CabbirdUiServiceV1* ui_;
    bool visible_;
};

void DrawManualTab(Context& c, const Model* model, bool live, bool available) {
    auto& s = c.settings;
    const auto* ui = c.ui;
    DrawToggle(c,"settings.watch_coordinates","Refresh coordinates continuously",&Settings::watchCoordinates);
    if (!s.watchCoordinates && ui->button_enabled(ui->user,
            StringView(c.text.Text("action.refresh_coordinates", "Read current position")), 0, 0, live))
        c.refreshCoordinates = true;
    const auto& reading = c.coordinateReading;
    if (PlayerValid(reading)) {
        const auto x = Number(reading.position[0]);
        const auto y = Number(reading.position[1]);
        const auto z = Number(reading.position[2]);
        DrawPlayerText(ui, StringView(s.watchCoordinates
            ? Format(c.text, "snapshot.current", "Current position ({0}, {1}, {2})", {x,y,z})
            : Format(c.text, "snapshot.held", "Last reading ({0}, {1}, {2})", {x,y,z})));
        if ((reading.flags & CABBIRD_UNITY_PLAYER_V1_HAS_BOUNDS) && ValidVector(reading.bounds_center))
            DrawPlayerText(ui, StringView(Format(c.text, "snapshot.bounds", "Character center ({0}, {1}, {2})",
                {Number(reading.bounds_center[0]), Number(reading.bounds_center[1]), Number(reading.bounds_center[2])})));
    } else {
        DrawPlayerText(ui, StringView(c.text.Text("snapshot.empty", "Current position unavailable")));
    }
    DrawToggle(c,"settings.relative","Move relative to the current position",&Settings::relative);
    auto position = c.invalidPosition.value_or(s.position);
    ui->input_double(ui->user, StringView(c.text.Text("settings.x", "X")), &position[0], 0, 0);
    ui->input_double(ui->user, StringView(c.text.Text("settings.y", "Y (up)")), &position[1], 0, 0);
    ui->input_double(ui->user, StringView(c.text.Text("settings.z", "Z")), &position[2], 0, 0);
    if (ui->button_enabled(ui->user,
                           StringView(c.text.Text("action.use_current", "Use current world position")), 0, 0, live)) {
        s.relative = 0;
        c.effective.relative = 0;
        std::copy_n(model->player.position, 3, position.begin());
    }
    if (InRange(position, -1e6, 1e6)) {
        s.position = position;
        c.invalidPosition.reset();
    } else c.invalidPosition = position;
    DrawToggle(c,"settings.snap-ground","Snap to ground",&Settings::snapGround);
    DrawToggle(c,"settings.set_rotation","Set rotation as well",&Settings::setRotation);
    if (s.setRotation) {
        auto rotation = c.invalidRotation.value_or(s.rotation);
        ui->input_double(ui->user, StringView(c.text.Text("settings.rx", "X rotation (degrees)")), &rotation[0], 0, 0);
        ui->input_double(ui->user, StringView(c.text.Text("settings.ry", "Y rotation (degrees)")), &rotation[1], 0, 0);
        ui->input_double(ui->user, StringView(c.text.Text("settings.rz", "Z rotation (degrees)")), &rotation[2], 0, 0);
        if (InRange(rotation, -1e6, 1e6)) {
            s.rotation = rotation;
            c.invalidRotation.reset();
        } else c.invalidRotation = rotation;
    } else c.invalidRotation.reset();
    if (c.invalidPosition || c.invalidRotation) {
        available = false;
        DrawPlayerText(ui, StringView(c.text.Text("settings.invalid", "Use values from -1,000,000 to 1,000,000 for each coordinate and rotation")));
    }
    if (ui->button_enabled(ui->user, StringView(c.text.Text("action.teleport", "Teleport my character")),
                           0, 0, available && c.teleport))
        Queue(c, *model, model->player.entity_id, true);
    ui->separator(ui->user);
    DrawPlayerText(ui, StringView(c.text.Text("roles.title", "Other characters")));
    DrawToggle(c,"settings.track_roles","Track roles every 5 seconds",&Settings::trackRoles);
    if (ui->button_enabled(ui->user, StringView(c.text.Text("roles.rescan", "Refresh role list")), 0, 0,
                           live && c.entities))
        c.rescan.store(true);
    if (ui->input_uint32(ui->user, StringView(c.text.Text("settings.page_size", "Rows per page (1-64)")), &s.pageSize, 1, 4))
        s.page = 0;
    s.pageSize = std::clamp(s.pageSize, 1u, 64u);
    const auto roles = model ? model->roles : nullptr;
    if (!roles) return;
    if (DrawSearch(c, c.text.Text("roles.search", "Find character"), s.roleFilter, "role-filter")) s.page = 0;
    const auto unnamed = c.text.Text("roles.unnamed", "Unnamed role");
    std::vector<const EntityRow*> shown;
    shown.reserve(roles->rows.size());
    for (const auto& row : roles->rows) {
        if (row.entity.entity_id == model->player.entity_id) continue;
        const auto& name = row.label.empty() ? unnamed : row.label;
        if (s.roleFilter.empty() || name.find(s.roleFilter) != name.npos) shown.push_back(&row);
    }
    if (shown.empty()) {
        DrawPlayerText(ui, StringView(s.roleFilter.empty()
            ? c.text.Text("roles.empty", "No other characters nearby. Try refreshing")
            : c.text.Text("roles.no_matches", "No matching characters")));
        s.page = 0;
        return;
    }
    std::size_t page = s.page;
    DrawPageControls(ui, c.text, shown.size(), s.pageSize, page, "player-roles-page");
    s.page = static_cast<std::uint32_t>(page);
    const auto first = page * s.pageSize;
    const auto stop = std::min(shown.size(), first + s.pageSize);
    const PlayerList list(ui, "player-roles-" + std::to_string(page), stop - first);
    if (!list) return;
    for (auto index = first; index < stop; ++index) {
        const auto& row = *shown[index];
        if (index != first) ui->separator(ui->user);
        DrawPlayerText(ui, StringView(row.label.empty() ? unnamed : row.label));
        const auto button = c.text.Label("roles.move", "Move using the coordinates above", "role-" + std::to_string(row.entity.entity_id));
        const bool valid = (row.entity.flags & CABBIRD_UNITY_ENTITY_V1_VALID) &&
                           !(row.entity.flags & CABBIRD_UNITY_ENTITY_V1_STALE) && row.entity.entity_data;
        if (ui->button_enabled(ui->user, StringView(button), 0, 0,
                               available && c.transforms && c.mover.Available() && valid &&
                                   model->identities && model->identities->contains(row.entity.entity_id)))
            Queue(c, *model, row.entity.entity_id, false);
    }
}
std::string TrackedStateText(Context& c, TrackedTarget::Status status) {
    switch (status) {
    case TrackedTarget::Status::Tracking:
        return c.text.Text("tracked.state.tracking", "Tracking");
    case TrackedTarget::Status::Idle:
        return c.text.Text("tracked.state.idle", "Not tracking");
    case TrackedTarget::Status::Failed:
        return c.text.Text("tracked.state.failed", "Read failed");
    case TrackedTarget::Status::NotRead:
        break;
    }
    return c.text.Text("tracked.state.not_read", "Not read");
}
std::string TrialEntranceHint(Context& c, const player_teleport::TrialEntrance& trial, double distance) {
    using State = player_teleport::TrialEntrance::State;
    switch (trial.Describe(distance)) {
    case State::Complete:
        return c.text.Text("trial.complete", "Trial cleared. Check World Difficulty in the map");
    case State::Level:
        return Format(c.text, "trial.level", "Player level {0} / 25 required for this trial", {std::to_string(trial.level)});
    case State::NotStarted:
        return c.text.Text("trial.not-started", "Check the trial in the side quest journal and track it again");
    case State::Approach:
        return Format(c.text, "trial.approach", "Entrance {0} m away. Walk within 2 m and face the portal", {Number(distance, 1)});
    case State::Loading:
        return c.text.Text("trial.loading", "The map is still loading. Check again when the area is ready");
    case State::Shared:
        return c.text.Text("trial.shared", "Return to your own single-player world to check this trial");
    case State::OtherScene:
        return c.text.Text("trial.other-scene", "Return to the trial's map and check the entrance there");
    case State::OtherQuest:
        return c.text.Text("trial.busy", "Another quest is using this location. Check the quest journal for conflicts");
    case State::Preparation:
        return c.text.Text("trial.preparation", "Trial introduction not finished. Check the quest journal for the opening dialogue");
    case State::GoalDone:
        return c.text.Text("trial.goal", "The trial objective is complete. Check the quest journal for the next step");
    case State::Uncredited:
        return c.text.Text("trial.uncredited", "Dungeon clear record found, side quest not credited. Check the objective in the quest journal");
    case State::ServerInactive:
        return c.text.Text("trial.server_inactive", "Trial not credited, side quest incomplete\nPortal marked complete and inactive in the server map record despite meeting local conditions");
    case State::Conflict:
        if (trial.goalDone == false)
            return c.text.Text("trial.uncleared", "Trial not cleared in the quest log, side quest incomplete\nPortal marked complete on the map. Refreshing it cannot clear the trial");
        return c.text.Text("trial.conflict", "Side quest incomplete, trial result unknown\nPortal marked complete on the map. Check the trial objective in the quest journal");
    case State::Missing:
        return c.text.Text("trial.missing", "No active portal here. Return to the title screen and sign in to your own world");
    case State::Inactive:
        return c.text.Text("trial.inactive", "Entrance inactive. Check the quest and your current world");
    case State::Unloaded:
        return c.text.Text("trial.unloaded", "Entrance model not loaded. Return to the area and check again");
    case State::Center:
        return c.text.Text("trial.center", "At the portal center. Step outside, then walk toward it and choose Enter trial");
    case State::Interact:
        return c.text.Text("trial.interact", "Face the portal and choose Enter trial. Clear the dungeon to finish");
    default:
        return c.text.Text("trial.unknown", "Could not confirm the entrance. Check again after the map loads");
    }
}

std::string TrialHint(Context& c, const player_teleport::TrialEntrance& trial, double distance) {
    auto hint = TrialEntranceHint(c, trial, distance);
    if (trial.worldStepDone == false) {
        hint += '\n';
        hint += c.text.Text("trial.world_step", "World Difficulty also requires the main quest step to resonate with the star node");
    }
    return hint;
}

void DrawTrackedTab(Context& c, const Model* model, bool live, bool available) {
    const auto* ui = c.ui;
    const auto target = c.tracked.load();
    const auto empty = c.text.Text("value.empty", "-");
    const bool tracking = target && target->status == TrackedTarget::Status::Tracking;
    const bool can_read = live && c.mapIl2cpp;
    const bool can_teleport = available && c.teleport != nullptr && model != nullptr;
    const auto section = [&](const char* key, const char* fallback) {
        DrawPlayerText(ui, StringView(c.text.Text(key, fallback)));
    };

    // Built-in traced object: whatever the game itself is tracking as a node.
    section("tracked.section_tracked", "Tracked object");
    if (ui->button_enabled(ui->user,
                           StringView(c.text.Text("tracked.read", "Read tracked target position")), 0, 0,
                           can_read))
        c.readTracked.store(true);
    const bool target_ready = tracking && model && TrackedPositionReady(*target) &&
                              target->generation == model->player.generation;
    if (tracking) {
        if (!target->name.empty())
            DrawPlayerText(ui, StringView(Format(c.text, "tracked.name", "Name: {0}", {target->name})));
        if (target_ready) {
            const auto position = Format(c.text, "tracked.position_value", "({0}, {1}, {2})",
                                        {Number(target->position[0]), Number(target->position[1]), Number(target->position[2])});
            DrawPlayerText(ui, StringView(Format(c.text, "tracked.position", "Position: {0}", {position})));
        } else {
            DrawPlayerText(ui, StringView(c.text.Text("tracked.stale", "Read the target again to update its position")));
        }
        if (ui->button_enabled(ui->user, StringView(c.showTargetDetails
            ? c.text.Text("tracked.collapse", "Hide target details")
            : c.text.Text("tracked.details", "Show target details")), 0, 0, 1))
            c.showTargetDetails = !c.showTargetDetails;
        if (c.showTargetDetails) {
            DrawPlayerText(ui, StringView(Format(c.text, "tracked.node", "Target {0} · Type {1} · Map {2} · Scene {3}",
                {std::to_string(target->id), std::to_string(target->node_type),
                 std::to_string(target->world_map_id), std::to_string(target->scene_id)})));
        }
    }
    if (target && (!target_ready || c.showTargetDetails))
        DrawPlayerText(ui, StringView(Format(c.text, "tracked.state", "State: {0}", {TrackedStateText(c, target->status)})));
    if (ui->button_enabled(
            ui->user,
            StringView(c.text.Text("tracked.teleport", "Teleport controlled player to tracked target")), 0, 0,
            can_teleport && target_ready))
        c.teleportTracked.store(true);

    ui->separator(ui->user);
    // The main-line task is always traced; a side task only when picked. Each resolves through its
    // own trace info, so they get their own read, teleport and hotkey.
    const auto target_row = [&](bool side) {
        const auto task = side ? c.sideTargetTask.load() : c.tracedTargetTask.load();
        const bool valid = side ? c.sideTargetValid.load() : c.tracedTargetValid.load();
        const auto name = side ? c.sideTargetName.load() : c.tracedTargetName.load();
        const auto label = name && !name->empty() ? *name : std::string();
        if (!label.empty()) DrawPlayerText(ui, StringView(label));
        if (valid) {
            DrawPlayerText(ui, StringView(Format(c.text, "tracked.target_line", "Task #{0}   X {1}   Y {2}   Z {3}",
                {std::to_string(task), Number(side ? c.sideTargetX.load() : c.tracedTargetX.load()),
                 Number(side ? c.sideTargetY.load() : c.tracedTargetY.load()),
                 Number(side ? c.sideTargetZ.load() : c.tracedTargetZ.load())})));
        } else if (task > 0) {
            DrawPlayerText(ui, StringView(Format(c.text, "tracked.target_line_only",
                "Task #{0} has no available position", {std::to_string(task)})));
        } else {
            DrawPlayerText(ui, StringView(c.text.Text("tracked.target_none", "No target read yet")));
        }
        // The task stands in another map, so the game has to take the player
        // there. The game asks the player first; the plugin answers that
        // question by itself.
        if (!side && c.tracedTargetCrossMap.load() && valid)
            DrawPlayerText(ui, StringView(c.text.Text("tracked.other_map", "The task stands in another map")));
        if (ui->button_enabled(
                ui->user,
                StringView(side ? c.text.Text("tracked.teleport_side", "Teleport to side task")
                                : c.text.Text("tracked.teleport_target", "Teleport to main task")),
                0, 0, can_teleport && valid))
            (side ? c.teleportSideTarget : c.teleportTracedTarget).store(true);
    };

    // Whether the game is asked to take the player to another map.
    DrawToggle(c,"settings.cross_map","Auto-confirm map changes for main tasks",&Settings::crossMap);

    section("tracked.section_main_task", "Main task target");
    if (ui->button_enabled(ui->user, StringView(c.text.Text("tracked.read_main_task", "Read main task")), 0, 0,
                           can_read))
        c.readTracedTarget.store(true);
    target_row(false);

    section("tracked.section_side_task", "Side task target");
    if (ui->button_enabled(ui->user, StringView(c.text.Text("tracked.read_side_task", "Read side task")), 0, 0,
                           can_read))
        c.readSideTarget.store(true);
    target_row(true);
    const auto trial = c.trial.load();
    if (trial && live && model && c.sideTargetValid.load() &&
        c.sideTargetTask.load() == player_teleport::TrialEntrance::taskId) {
        const double distance = TrialDistance(c, model->player);
        ui->text_wrapped(ui->user, StringView(TrialHint(c, *trial, distance)));
        if (ui->button_enabled(ui->user, StringView(c.text.Text("trial.check", "Check trial entrance again")),
                               0, 0, can_read)) c.readSideTarget.store(true);
    }

    ui->separator(ui->user);
    // Player-placed map markers live in MapStore.m_markInfoDic, which the node reader never sees.
    section("tracked.section_marks", "Map markers");
    if (const auto hereMap = c.currentMapId.load())
        DrawPlayerText(ui, StringView(Format(c.text, "tracked.current_map", "Current map {0}", {std::to_string(hereMap)})));
    if (ui->button_enabled(ui->user, StringView(c.text.Text("tracked.read_marks", "Read map markers")), 0, 0,
                           can_read))
        c.readMarks.store(true);
    const auto marks = c.marks.load();
    if (marks && !marks->empty()) {
        DrawPlayerText(ui, StringView(Format(c.text, "tracked.marks_count", "Map markers: {0}",
                                             {std::to_string(marks->size())})));
        CabbirdUnityPlayerSnapshotV1 here = model != nullptr ? model->player : ReadPlayer(c.player);
        if (!PlayerValid(here)) here = ReadPlayer(c.player);
        const bool has_player = PlayerValid(here);
        std::array<double, 3> origin{};
        if (has_player) std::copy_n(here.position, 3, origin.begin());
        if (DrawSearch(c, c.text.Text("tracked.filter", "Find marker"), c.settings.markFilter, "mark-filter")) c.markPage = 0;
        const auto ordered = c.markRows.Select(marks, c.currentMapId.load(), origin, marks->size(), c.settings.markFilter);
        if (ordered.empty()) {
            DrawPlayerText(ui, StringView(c.text.Text("tracked.no_matches", "No matching markers")));
            c.markPage = 0;
            return;
        }
        constexpr std::size_t perPage = 12;
        DrawPageControls(ui, c.text, ordered.size(), perPage, c.markPage, "player-marks");
        const auto first = c.markPage * perPage;
        const auto stop = std::min(first + perPage, ordered.size());
        const PlayerList list(ui, "player-markers-" + std::to_string(c.markPage), stop - first);
        if (!list) return;
        for (auto index = first; index < stop; ++index) {
            if (index != first) ui->separator(ui->user);
            const auto [distance, row] = ordered[index];
            const std::pair<double, const MapMark&> entry{distance, (*marks)[row]};
            auto label = Format(c.text, "tracked.mark_entry", "{0}. [map {1}] {2} ({3}, {4}, {5})",
                                {std::to_string(index + 1), std::to_string(entry.second.map_id),
                                 entry.second.notes.empty() ? empty : entry.second.notes,
                                 Number(entry.second.position[0]), Number(entry.second.position[1]),
                                 Number(entry.second.position[2])});
            if (entry.first >= 0.0 && has_player)
                label += " " + Format(c.text, "tracked.mark_distance", "{0} m", {Number(entry.first)});
            else if (entry.first < 0.0)
                label += " " + c.text.Text("tracked.mark_other_map", "(another map)");
            DrawPlayerText(ui, StringView(label));
            std::string button = c.text.Text("tracked.teleport_mark", "Teleport");
            button += "###player-teleport.mark." + std::to_string(entry.second.map_id) + "." +
                std::to_string(entry.second.mark_id);
            // A marker in another map has no valid position here, so its button stays disabled.
            if (ui->button_enabled(ui->user, StringView(button), 0, 0,
                                   can_teleport && entry.first >= 0.0)) {
                c.markX.store(static_cast<float>(entry.second.position[0]));
                c.markY.store(static_cast<float>(entry.second.position[1]));
                c.markZ.store(static_cast<float>(entry.second.position[2]));
                c.markTeleport.store(true);
            }
        }
    } else if (marks) {
        DrawPlayerText(ui, StringView(c.text.Text("tracked.no_marks", "No markers found. Add one on the map and read again")));
    }
}
void DrawMapKey(Context& c, bool selected) {
    bool active{};
    const auto binding = c.hotkeys.GetBinding(selected ? "map-selected" : "map-cursor", &active);
    if (binding && binding->virtual_key) {
        const auto key = c.pointKeys.KeyName(*binding);
        if (!active) {
            DrawPlayerText(c.ui, StringView(Format(c.text, "map.key-unavailable",
                "{0} is inactive. Check for a conflict in Hotkeys or saved points", {key})));
            return;
        }
        const auto hint = selected
            ? Format(c.text, "map.click-key", "Click the world map, then press {0}", {key})
            : Format(c.text, "map.cursor-key", "Hover over the map and press {0}", {key});
        DrawPlayerText(c.ui, StringView(hint));
    } else {
        DrawPlayerText(c.ui, StringView(c.text.Text("map.bind", "Choose a key in Hotkeys")));
    }
}

void DrawSelectedTab(Context& c, bool available) {
    const auto* ui = c.ui;
    DrawMapKey(c, true);
    DrawToggle(c,"settings.map-ground","Snap map teleports to ground",&Settings::mapGround);
    DrawToggle(c,"settings.close-map","Close map after teleport",&Settings::closeMap);
    if (const auto point = c.selectedMapPoint.load()) {
        DrawPlayerText(ui, StringView(Format(c.text, "map.picked", "Selected  X {0}   Z {1}",
            {Number(point->position[0]), Number(point->position[2])})));
    }
    if (ui->button_enabled(ui->user, StringView(c.text.Text("action.map-selected", "Teleport to selected map point")),
                           0, 0, available && c.mapIl2cpp && c.selectedMapPoint.load()))
        c.selectedTeleport.store(true);
}

void DrawMapTab(Context& c, bool available) {
    const auto* ui = c.ui;
    if (c.mapIl2cpp && c.teleport) {
        DrawToggle(c,"settings.ctrl-map-click","Ctrl + left click to teleport on the world map",&Settings::ctrlMapClick);
        if (c.ctrlMapClick.load() && !c.ctrlClick.Bound())
            DrawPlayerText(ui, StringView(c.text.Text("map.ctrl-conflict", "Ctrl + left click is unavailable, check for hotkey conflicts")));
    }
    DrawMapKey(c, false);
    DrawToggle(c,"settings.map-ground","Snap map teleports to ground",&Settings::mapGround);
    DrawToggle(c,"settings.close-map","Close map after teleport",&Settings::closeMap);
    if (ui->button_enabled(ui->user, StringView(c.text.Text("action.map-cursor", "Teleport to map cursor")),
                           0, 0, available && c.mapIl2cpp)) c.mapTeleport.store(true);

}
void DrawPointsTab(Context& c, bool live, bool available) {
    const auto* ui = c.ui;
    if (!ui->input_text) return;
    ui->input_text(ui->user, StringView(c.text.Text("points.name", "Point name")),
                   c.pointName.data(), c.pointName.size(), 0);
    const auto points = c.savedPoints.Snapshot();
    const std::string_view name(c.pointName.data());
    const bool named = name.find_first_not_of(" \t\r\n") != name.npos;
    if (named && std::any_of(points->begin(), points->end(), [&](const auto& point) { return point.name == name; }))
        DrawPlayerText(ui, StringView(c.text.Text("points.duplicate", "Saving updates a point with the same name on this map")));
    if (ui->button_enabled(ui->user, StringView(c.text.Text("points.save", "Save current position")),
                           0, 0, live && named))
        c.savePointName.store(std::make_shared<const std::string>(name));
    ui->separator(ui->user);
    ui->input_text(ui->user, StringView(c.text.Text("points.file", "File (.json / .tp)")),
                   c.pointFile.data(), c.pointFile.size(), 0);
    if (c.pointFile[0]) c.settings.pointFile = c.pointFile.data();
    else DrawPlayerText(ui, StringView(c.text.Text("points.enter_file", "Enter a file name before importing or exporting")));
    const bool file_available = !c.fileBusy.load() && c.storage && c.scheduler;
    if (ui->button_enabled(ui->user, StringView(c.text.Text("points.import", "Import points")),
                           0, 0, file_available && c.pointFile[0])) QueuePointFile(c, PointFileOperation::Import);
    if (ui->same_line) ui->same_line(ui->user, 0, 8);
    if (ui->button_enabled(ui->user, StringView(c.text.Text("points.export", "Export points")),
                           0, 0, file_available && c.pointFile[0] && !points->empty()))
        QueuePointFile(c, PointFileOperation::Export);
    if (ui->button_enabled(ui->user, StringView(c.text.Text("points.directory", "Open point directory")),
                           0, 0, file_available && !c.stateDirectory.empty()))
        QueuePointFile(c, PointFileOperation::OpenDirectory);
    ui->separator(ui->user);
    if (ui->input_text(ui->user, StringView(c.text.Text("points.filter", "Filter points")),
                        c.pointFilter.data(), c.pointFilter.size(), 0)) c.settings.pointPage = 0;
    c.settings.pointFilter = c.pointFilter.data();
    if (!c.settings.pointFilter.empty()) {
        if (ui->same_line) ui->same_line(ui->user, 0, -1);
        if (ui->button_enabled(ui->user, StringView(c.text.Text("points.clear_filter", "Clear filter")), 0, 0, true)) {
            c.settings.pointFilter.clear();
            c.pointFilter.fill(0);
            c.settings.pointPage = 0;
        }
    }
    const auto& matches = c.savedPoints.Matches(points, c.settings.pointFilter);
    if (matches.empty()) {
        DrawPlayerText(ui, StringView(points->empty()
            ? c.text.Text("points.none", "Save your current position or import a point file")
            : c.text.Text("points.no_matches", "No matching points")));
    }
    constexpr std::size_t perPage = 8;
    std::size_t page = c.settings.pointPage;
    cabbird::plugins::DrawPageControls(ui, c.text, matches.size(), perPage, page);
    c.settings.pointPage = static_cast<std::uint32_t>(page);
    const auto begin = page * perPage;
    const auto drawPoint = [&](const player_teleport::SavedPoint& point) {
        DrawPlayerText(ui, StringView(Format(c.text, "points.row", "{0} [map {1}]\nX {2}   Y {3}   Z {4}",
            {point.name, std::to_string(point.scene), Number(point.position[0]), Number(point.position[1]),
             Number(point.position[2])})));
    };
    const auto title = c.text.Label("points.remove_title", "Delete this point?", "remove-saved-point");
    bool requestDelete{};
    {
        const auto stop = std::min(matches.size(), begin + perPage);
        const PlayerList list(ui, "player-points-" + std::to_string(page), stop - begin);
        if (list) for (auto i = begin; i < stop; ++i) {
            const auto& point = (*points)[matches[i]];
            ui->separator(ui->user);
            drawPoint(point);
            const auto id = "point-" + std::to_string(matches[i]);
            if (ui->button_enabled(ui->user, StringView(c.text.Label("points.teleport", "Teleport", id)),
                                   0, 0, available)) c.savedTeleport.store(std::make_shared<const player_teleport::SavedPoint>(point));
            c.pointKeys.Draw(ui, point, id);
            if (ui->same_line) ui->same_line(ui->user, 0, 8);
            if (ui->button_enabled(ui->user, StringView(c.text.Label("points.delete", "Delete", id + "-delete")), 0, 0, 1)) {
                c.removingPoint = point;
                requestDelete = true;
            }
        }
    }
    // Popup IDs must belong to the parent, even if the row scrolls out of view.
    if (requestDelete) ui->open_popup(ui->user, StringView(title));
    c.pointKeys.DrawCapture(ui, c.savedPoints);
    if (!c.removingPoint) return;
    ui->set_next_window_size(ui->user, 380, 0, 0);
    int open = 1;
    if (ui->begin_popup_modal(ui->user, StringView(title), &open, 0)) {
        struct EndPopup { const CabbirdUiServiceV1* ui; ~EndPopup() { ui->end_popup(ui->user); } } end{ui};
        drawPoint(*c.removingPoint);
        const auto cancel = c.text.Text("points.remove_cancel", "Cancel");
        if (ui->button_enabled(ui->user, StringView(cancel), 0, 0, 1)) open = 0;
        if (ui->same_line) ui->same_line(ui->user, 0, 8);
        const auto confirm = c.text.Text("points.remove_confirm", "Confirm deletion");
        if (ui->button_enabled(ui->user, StringView(confirm), 0, 0, open)) {
            try { c.savedPoints.Remove(*c.removingPoint); c.extraError.store({}); }
            catch (const std::exception& error) { ExtraFailure(c, error.what()); }
            open = 0;
        }
        if (open) return;
        ui->close_current_popup(ui->user);
    }
    c.removingPoint.reset();
}
void DrawContent(Context& c) {
    auto& s = c.settings;
    const auto* ui = c.ui;
    Window window(ui, c.text.Label("window.title", "Player Teleport", "player-teleport"), s.width, s.height,
                  c.windowInitialized);
    if (!window) { c.hotkeys.CancelCapture(); c.pointKeys.CancelCapture(); return; }
    if (const auto error = c.extraError.load())
        DrawPlayerText(ui, StringView(Format(c.text, "error.operation", "Operation failed: {0}", {*error})));
    const auto model = c.model.load();
    const bool live = model && PlayerValid(model->player);
    const bool available = live && !c.busy.load();
    const bool tabs = ui->begin_tab_bar && ui->begin_tab_item && ui->end_tab_item && ui->end_tab_bar;
    if (tabs) {
        const std::array labels{
            c.text.Text("tab.manual", "Manual teleport"), c.text.Text("tab.tracked", "Tracked target"),
            c.text.Text("tab.selected", "World map"), c.text.Text("tab.map", "Map cursor"),
            c.text.Text("tab.points", "Saved points"), c.text.Text("tab.hotkeys", "Hotkeys")};
        const auto draw = [&](int tab) {
            c.selectedTab = tab;
            switch (tab) {
            case 0: DrawManualTab(c, model.get(), live, available); break;
            case 1: DrawTrackedTab(c, model.get(), live, available); break;
            case 2: DrawSelectedTab(c, available && c.teleport); break;
            case 3: DrawMapTab(c, available && c.teleport); break;
            case 4: DrawPointsTab(c, live, available && c.teleport); break;
            case 5: c.hotkeys.Draw(ui, false); break;
            }
        };
        const bool grid = s.width < 700.f &&
            ui->struct_size >= offsetof(CabbirdUiServiceV1, button_selected) + sizeof(ui->button_selected) &&
            ui->button_selected && ui->begin_table && ui->table_next_column && ui->end_table;
        int active = -1;
        if (grid) {
            if (ui->begin_table(ui->user, StringView("player-panels"), 3, 0, 0, 0)) {
                for (int i = 0; i < static_cast<int>(labels.size()); ++i) {
                    ui->table_next_column(ui->user);
                    const auto label = labels[i] + "###player-panel-" + std::to_string(i);
                    if (ui->button_selected(ui->user, StringView(label), -1.f, 0, c.selectedTab == i, 1))
                        c.selectedTab = i;
                }
                ui->end_table(ui->user);
            }
            active = c.selectedTab;
            draw(active);
            c.compactTabs = true;
        } else if (ui->begin_tab_bar(ui->user, StringView("player-teleport.tabs"), 0)) {
            const auto restore = c.compactTabs ? c.selectedTab : -1;
            for (int i = 0; i < static_cast<int>(labels.size()); ++i) {
                const auto flags = i == restore ? CABBIRD_UI_TAB_ITEM_V1_SET_SELECTED : 0;
                if (!ui->begin_tab_item(ui->user, StringView(labels[i]), nullptr, flags, 1)) continue;
                active = i;
                draw(i);
                ui->end_tab_item(ui->user);
            }
            ui->end_tab_bar(ui->user);
            c.compactTabs = false;
        }
        if (active != 5) c.hotkeys.CancelCapture();
        if (active != 4) c.pointKeys.CancelCapture();
        return;
    }
    DrawManualTab(c, model.get(), live, available);
    ui->separator(ui->user);
    DrawTrackedTab(c, model.get(), live, available);
    ui->separator(ui->user);
    DrawSelectedTab(c, available && c.teleport);
    ui->separator(ui->user);
    DrawMapTab(c, available && c.teleport);
    ui->separator(ui->user);
    DrawPointsTab(c, live, available && c.teleport);
    ui->separator(ui->user);
    c.hotkeys.Draw(ui);
}
void CABBIRD_CALL Draw(void* raw, const CabbirdUiServiceV1*) noexcept {
    try {
        auto& c = *static_cast<Context*>(raw);
        std::scoped_lock lock(c.settingsMutex);
        const auto before = c.settings;
        DrawContent(c);
        if (c.settings != before) SaveSettingsLocked(c);
    } catch (...) {
    }
}
CabbirdStatusV1 CABBIRD_CALL Load(const CabbirdHostApiV1* host, void** output) noexcept {
    if (!host || !output)
        return Status(CABBIRD_STATUS_V1_INVALID_ARGUMENT);
    *output = nullptr;
    try {
        auto c = std::make_unique<Context>(host);
        c->core = Query<CabbirdCoreServiceV1>(host, CABBIRD_CORE_SERVICE_V1_ID);
        c->ui = Query<CabbirdUiServiceV1>(host, CABBIRD_UI_SERVICE_V1_ID);
        if (!UiAvailable(c->ui) || !c->ui->open_popup || !c->ui->begin_popup_modal || !c->ui->close_current_popup || !c->ui->end_popup)
            return Status(CABBIRD_STATUS_V1_UNAVAILABLE);
        const auto status = c->config.Bind(host, "player-teleport-settings", Schema());
        if (!Succeeded(status))
            return status;
        try {
            if (const auto json = c->config.Read()) {
                const auto loaded = json->get<Settings>();
                if (Valid(loaded))
                    c->settings = loaded;
            }
        } catch (...) {
        }
        c->effective = c->settings;
        PublishEffectiveLocked(*c);
        const auto hotkeyStatus = BindFeatureHotkeys(*c,host);
        if (!Succeeded(hotkeyStatus)) return hotkeyStatus;
        c->lifecycle = Query<CabbirdGameLifecycleServiceV1>(host,CABBIRD_GAME_LIFECYCLE_SERVICE_V1_ID);
        if (!c->lifecycle || !c->lifecycle->register_stop_cleanup || !c->lifecycle->unregister_stop_cleanup)
            return Status(CABBIRD_STATUS_V1_UNAVAILABLE);
        c->input = Query<CabbirdInputServiceV1>(host, CABBIRD_INPUT_SERVICE_V1_ID);
        if (!c->input || !c->input->snapshot || !c->input->register_hotkey || !c->input->release_hotkey)
            return Status(CABBIRD_STATUS_V1_UNAVAILABLE);
        const auto points_status = c->savedPoints.Bind(host);
        if (!Succeeded(points_status)) return points_status;
        const auto keysStatus = c->pointKeys.Bind(host, c->text);
        if (!Succeeded(keysStatus)) return keysStatus;
        c->storage = Query<CabbirdStorageServiceV1>(host, CABBIRD_STORAGE_SERVICE_V1_ID);
        c->scheduler = Query<CabbirdSchedulerServiceV1>(host, CABBIRD_SCHEDULER_SERVICE_V1_ID);
        if (!c->storage || !c->storage->read || !c->storage->write_atomic ||
            !c->scheduler || !c->scheduler->schedule) return Status(CABBIRD_STATUS_V1_UNAVAILABLE);
        const auto ground_profile = cabbird::sdk::LoadProfile(cabbird::sdk::Host(host), "compatibility.profile.json",
            {"ap", "GameAssembly.dll", "il2cpp", "player-teleport-ground-v1"});
        if (ground_profile) {
            try {
                const auto mask = ground_profile.value().Value("collisionMask", INT32_MAX);
                if (!mask) throw std::runtime_error("Ground collision mask must include a physics layer");
                c->collisionMask = static_cast<std::int32_t>(mask);
            } catch (const std::exception& error) { c->groundProfileError = error.what(); }
        } else c->groundProfileError = ground_profile.error();
        if (const auto* state = Query<CabbirdPluginStateServiceV1>(host, CABBIRD_PLUGIN_STATE_SERVICE_V1_ID);
            state && state->directory) {
            std::size_t size{};
            if (Succeeded(state->directory(state->user, nullptr, &size)) && size <= 32768) {
                std::string path(size, '\0');
                if (Succeeded(state->directory(state->user, path.data(), &size)) && size <= path.size()) {
                    path.resize(size);
                    while (!path.empty() && path.back() == '\0') path.pop_back();
                    c->stateDirectory = std::move(path);
                }
            }
        }
        std::copy(c->settings.pointFile.begin(), c->settings.pointFile.end(), c->pointFile.begin());
        std::copy(c->settings.pointFilter.begin(), c->settings.pointFilter.end(), c->pointFilter.begin());
        c->player = Query<CabbirdUnityPlayerServiceV1>(host, CABBIRD_UNITY_PLAYER_SERVICE_V1_ID);
        if (c->player && !c->player->snapshot)
            c->player = nullptr;
        c->teleport =
            Query<CabbirdUnityPlayerTeleportServiceV1>(host, CABBIRD_UNITY_PLAYER_TELEPORT_SERVICE_V1_ID);
        if (c->teleport && (!c->teleport->teleport || !c->teleport->state))
            c->teleport = nullptr;
        c->entities = Query<CabbirdUnityEntitiesServiceV1>(host, CABBIRD_UNITY_ENTITIES_SERVICE_V1_ID);
        if (c->entities && (!c->entities->lookup || !c->entities->entity_count || !c->entities->entity_at))
            c->entities = nullptr;
        c->transforms = Query<CabbirdUnityTransformServiceV1>(host, CABBIRD_UNITY_TRANSFORM_SERVICE_V1_ID);
        if (c->transforms && (!c->transforms->resolve || !c->transforms->position))
            c->transforms = nullptr;
        const auto extended = cabbird::sdk::Host(host).Query<CabbirdIl2CppServiceV2>(CABBIRD_IL2CPP_SERVICE_V1_ID, 2);
        if (extended && extended->struct_size >= sizeof(CabbirdIl2CppServiceV2) && extended->with_runtime_v2)
            c->mapIl2cpp = extended.get();
        c->motion = Query<CabbirdUnityPlayerMotionServiceV1>(host, CABBIRD_UNITY_PLAYER_MOTION_SERVICE_V1_ID);
        if (c->motion && (!c->motion->acquire || !c->motion->release))
            c->motion = nullptr;
        if (!c->mapIl2cpp)
            LogFailure(*c, c->text.Text("error.tracked_unavailable", "Tracked target reading is unavailable"));
        c->mover.Bind(host);
        if (!c->player || !c->teleport || !c->entities || !c->transforms || !c->mover.Available())
            LogFailure(*c, c->text.Text("error.services", "Player teleport services unavailable"));
        const auto cleanupStatus = c->lifecycle->register_stop_cleanup(c->lifecycle->user,Cleanup,c.get(),&c->cleanup);
        if (!Succeeded(cleanupStatus)) return cleanupStatus;
        *output = c.release();
        return cabbird::sdk::Ok();
    } catch (...) {
        return Status(CABBIRD_STATUS_V1_FAILED);
    }
}
CabbirdStatusV1 CABBIRD_CALL Start(void* raw) noexcept {
    try {
        auto& c = *static_cast<Context*>(raw);
        c.firstUpdate = true;
        c.ctrlShortcutRequested = false;
        return cabbird::sdk::Ok();
    } catch (...) { return Status(CABBIRD_STATUS_V1_FAILED); }
}
CabbirdStatusV1 CABBIRD_CALL Stop(void* raw, std::uint32_t) noexcept {
    try {
        auto& c = *static_cast<Context*>(raw);
        const bool released = ReleaseMotionHold(c);
        const bool shortcutReleased = c.ctrlClick.Release(*c.input);
        const bool hotkeysSaved = c.hotkeys.Stop();
        const bool keysStopped = c.pointKeys.Stop();
        const bool pointsSaved = c.savedPoints.Stop();
        const bool settingsSaved = c.config.Stop();
        if (c.cleanup.id) {
            const auto status = c.lifecycle->unregister_stop_cleanup(c.lifecycle->user,c.cleanup);
            if (!Succeeded(status) && status.code != CABBIRD_STATUS_V1_NOT_FOUND) return status;
            c.cleanup = {};
        }
        if (hotkeysSaved && keysStopped && pointsSaved && settingsSaved)
            return released && shortcutReleased ? cabbird::sdk::Ok() : Status(CABBIRD_STATUS_V1_FAILED);
        LogFailure(c,c.text.Text("error.save","Could not save player teleport settings"));
        return Status(CABBIRD_STATUS_V1_FAILED);
    } catch (...) { return Status(CABBIRD_STATUS_V1_FAILED); }
}
void CABBIRD_CALL Unload(void* raw) noexcept {
    try {
        delete static_cast<Context*>(raw);
    } catch (...) {
    }
}
}  // namespace
CABBIRD_SDK_EXPORT CabbirdStatusV1 CABBIRD_CALL CabbirdPluginEntryV1(CabbirdPluginDescriptorV1* d) {
    if (!d || d->struct_size < sizeof(*d) || d->api_major != CABBIRD_PLUGIN_API_V1_MAJOR)
        return {CABBIRD_STATUS_V1_INVALID_ARGUMENT, 0, {}};
    *d = {sizeof(*d),
          CABBIRD_PLUGIN_API_V1_MAJOR,
          CABBIRD_PLUGIN_API_V1_MINOR,
          cabbird::sdk::StringView("cabbird.player-teleport"),
          cabbird::sdk::StringView("Player Teleport"),
          cabbird::sdk::StringView("Cabbird / Yumouqianxia / CarolBicsi"),
          cabbird::sdk::StringView("1.4.19"),
          Load,
          Start,
          Stop,
          Unload,
          Update,
          Draw};
    cabbird::plugins::usage::Attach(*d);
    return cabbird::sdk::Ok();
}
