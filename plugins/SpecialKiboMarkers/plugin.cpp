#include "cabbird/sdk/il2cpp.hpp"
#include "cabbird/sdk/localization.hpp"
#include "cabbird/sdk/services/game_lifecycle.h"
#include "cabbird/sdk/services/unity_metadata.h"
#include "cabbird/sdk/services/ui_resources.h"
#include "cabbird/plugin_support/spatial.hpp"
#include "map_scan.hpp"
#include "marker_controls.hpp"
#include "map_overlay.hpp"
#include "map_teleport.hpp"

#include <array>
#include <atomic>
#include <chrono>
#include <limits>
#include <memory>
#include <mutex>
#include <stdexcept>
#include <utility>

namespace {
using namespace cabbird::sdk;
using special_kibo::ScanPhase;
using special_kibo::ScanSnapshot;
using Runtime = il2cpp::Context;
using Object = CabbirdIl2CppObjectV1;
using Method = CabbirdMethodInfoV1;
constexpr auto kManager = "Lens.Gameplay.Modules.Azur.WorldHud.SpecialMonsterHudManager";
constexpr auto kWorld = "Lens.Gameplay.Modules.Azur.AzurWorld";
// Metadata identities: no game addresses or field offsets are embedded here.
constexpr std::array kFields{"m_MainScreenOuterDistanceSqr", "m_MainScreenHudDistanceSqr"};

CabbirdStatusV1 Status(std::uint32_t code) noexcept { return {code, 0, {}}; }
template<class T> const T* Query(const CabbirdHostApiV1* host, std::string_view id) {
    const auto result = Host(host).Query<T>(id);
    return result && result->struct_size >= sizeof(T) ? result.get() : nullptr;
}
// Window, hotkey and Game callbacks share only commands and value snapshots.
class ScanPanel {
    mutable std::mutex mutex_;
    ScanSnapshot state_{};
    bool stop_{};
public:
    void RequestScan() {
        std::scoped_lock lock(mutex_);
        if (!state_.Busy()) state_ = {ScanPhase::Queued};
    }
    void Stop() {
        std::scoped_lock lock(mutex_);
        if (state_.Busy()) stop_ = true;
    }
    ScanSnapshot Read() const {
        std::scoped_lock lock(mutex_);
        return state_;
    }
    bool TakeStop() {
        std::scoped_lock lock(mutex_);
        return std::exchange(stop_, false);
    }
    void Publish(ScanSnapshot next) {
        std::scoped_lock lock(mutex_);
        state_ = next;
        if (!state_.Busy()) stop_ = false;
    }
};

struct Context {
    explicit Context(const CabbirdHostApiV1* host) : text(host) {}
    Localizer text;
    special_kibo::MarkerControls controls;
    ScanPanel panel;
    std::unique_ptr<special_kibo::MapScan> scan;
    const CabbirdCoreServiceV1* core{};
    const CabbirdUnityMetadataServiceV1* metadata{};
    const CabbirdGameLifecycleServiceV1* lifecycle{};
    const CabbirdUiServiceV1* ui{};
    const CabbirdWindowServiceV1* windows{};
    const CabbirdInputServiceV1* input{};
    const CabbirdIl2CppServiceV2* il2cpp2{};
    CabbirdGenerationHandleV1 cleanup{}, window{}, hotkey{};
    std::atomic_bool running{}, hotkeyBound{};
    std::uint32_t reported{}; // Game only, including the stop cleanup.
    const Method *getManager{}, *refresh{}, *tipsCount{};
    CabbirdFieldInfoV1* tipsTargets{};
    std::atomic<std::int32_t> targets{-1};
    CabbirdIl2CppClassV1* managerClass{};
    std::array<std::uint32_t, kFields.size()> offsets{};
    bool bound{};
    std::string bindingError, reportedBindingError, reportedCleanupError;
    special_kibo_map::OverlayState mapOverlay{};
    special_kibo_map::MapTeleport mapTeleport;
    player_teleport::MapRuntime map;
    player_teleport::MapShortcut altClick{CABBIRD_INPUT_MODIFIER_V1_ALT};
    bool clickEnabled{}, scanDue{};
    std::optional<player_teleport::MapClick::Pixel> click;
    std::string overlayFailure;
    std::atomic_bool shortcutUnavailable{};
    CabbirdIl2CppGCHandleV1 owner{};
    float appliedRange{};
    std::array<float, kFields.size()> original{};
    std::chrono::steady_clock::time_point nextUpdate{}, nextCount{}, nextBindAttempt{};
};

void LogBinding(Context& c) {
    if (c.bindingError == c.reportedBindingError && c.panel.Read().phase != ScanPhase::Queued) return;
    c.reportedBindingError = c.bindingError;
    const std::array<std::string_view, 1> args{c.bindingError};
    c.core->log(c.core->user, CABBIRD_CORE_LOG_LEVEL_V1_WARNING, StringView(c.text.Format(
        "log.binding", "Special Kibo marker metadata unavailable: {0}", args)));
}
std::string BindingFailure(std::string_view identity, CabbirdStatusV1 status) {
    auto detail = std::string(identity) + " code=" + std::to_string(status.code);
    if (status.message.data && status.message.size) detail += " " + std::string(status.message.data, status.message.size);
    return detail;
}
void LogApply(Context& c) {
    if (c.reported & 2U) return;
    c.reported |= 2U;
    c.core->log(c.core->user, CABBIRD_CORE_LOG_LEVEL_V1_WARNING, StringView(c.text.Text(
        "log.apply", "Special Kibo Markers: the native marker range could not be updated.")));
}
const Method* ResolveMethod(Context& c, const Runtime& runtime, const char* type,
                            const char* ns, const char* cls, const char* name,
                            const char* result, bool isStatic) {
    CabbirdUnityMethodRequestV1 request{sizeof(request)};
    request.method_kind = isStatic ? CABBIRD_UNITY_METHOD_V1_STATIC : CABBIRD_UNITY_METHOD_V1_INSTANCE;
    request.module_name = StringView("GameAssembly.dll");
    request.type_name = StringView(type);
    request.method_name = StringView(name);
    request.return_type = StringView(result);
    CabbirdUnityMethodResultV1 resolved{sizeof(resolved)};
    const auto status = c.metadata->resolve_method(c.metadata->user, &request, &resolved);
    const auto identity = std::string(type) + "." + name;
    if (!Succeeded(status)) { c.bindingError = BindingFailure(identity, status); return nullptr; }
    // The service admits a unique complete shape before the opaque runtime lookup.
    const auto* method = runtime.FindMethodBySignature(runtime.FindClassAnyImage(ns, cls), name, {});
    if (!method) c.bindingError = identity + ": runtime method lookup failed";
    return method;
}
bool Bind(Context& c, const Runtime& runtime) {
    if (c.bound) return true;
    for (std::size_t i{}; i < kFields.size(); ++i) {
        const CabbirdUnityFieldRequestV1 request{sizeof(request), sizeof(float),
            StringView(kManager), StringView(kFields[i]), StringView("System.Single")};
        CabbirdUnityFieldResultV1 result{sizeof(result)};
        const auto status = c.metadata->resolve_instance_field(c.metadata->user, &request, &result);
        if (!Succeeded(status)) { c.bindingError = BindingFailure(std::string(kManager) + "." + kFields[i], status); return false; }
        c.offsets[i] = result.offset;
    }
    c.getManager = ResolveMethod(c, runtime, kWorld, "Lens.Gameplay.Modules.Azur", "AzurWorld",
        "get_SpecialMonsterHudManager", kManager, true);
    if (!c.getManager) return false;
    c.refresh = ResolveMethod(c, runtime, kManager, "Lens.Gameplay.Modules.Azur.WorldHud", "SpecialMonsterHudManager",
        "UpdateMainScreenTips", "System.Void", false);
    if (!c.refresh) return false;
    c.managerClass = runtime.FindClassAnyImage("Lens.Gameplay.Modules.Azur.WorldHud", "SpecialMonsterHudManager");
    c.bound = c.getManager && c.refresh && c.managerClass;
    if (!c.managerClass) c.bindingError = std::string(kManager) + ": runtime class lookup failed";
    if (c.bound) { c.bindingError.clear(); c.reportedBindingError.clear(); }
    return c.bound;
}
// HUD count and window adapted from wuyaomin248-stack/SpecialKiboMarkers (c8906b3, AGPL-3.0-only).
std::int32_t TargetCount(Context& c, const Runtime& runtime, Object* manager) noexcept {
    try {
        if (!manager) return -1;
        const auto& api = runtime.Functions();
        if (!c.tipsTargets) {
            auto* field = runtime.FindField(c.managerClass, "m_MainScreenTipsTargets");
            if (!field || (api.il2cpp_field_get_flags(field) & 0x10U) ||
                runtime.TypeName(api.il2cpp_field_get_type(field)) !=
                    "System.Collections.Generic.Dictionary<System.Int32,Lens.Gameplay.Modules.Azur.WorldHud.SpecialMonsterHudManager.MainScreenTipsTarget>") return -1;
            c.tipsTargets = field;
        }
        Object* dictionary{};
        api.il2cpp_field_get_value(manager, c.tipsTargets, &dictionary);
        if (!dictionary) return -1;
        if (!c.tipsCount) {
            const auto* method = runtime.FindMethodBySignature(api.il2cpp_object_get_class(dictionary), "get_Count", {});
            std::uint32_t flags{};
            if (!method || runtime.TypeName(api.il2cpp_method_get_return_type(method)) != "System.Int32" ||
                (api.il2cpp_method_get_flags(method, &flags) & 0x10U)) return -1;
            c.tipsCount = method;
        }
        Object* result{};
        if (!runtime.Invoke(c.tipsCount, dictionary, nullptr, &result) || !result) return -1;
        const auto* value = static_cast<const std::int32_t*>(api.il2cpp_object_unbox(result));
        return value && *value >= 0 && *value <= 30000 ? *value : -1;
    } catch (...) { return -1; }
}
bool Read(Context& c, Object* object, std::uint32_t offset, float& value) {
    return Succeeded(c.core->read_memory(c.core->user, reinterpret_cast<std::uintptr_t>(object) + offset,
        {reinterpret_cast<std::uint8_t*>(&value), sizeof(value)}));
}
bool Write(Context& c, Object* object, std::uint32_t offset, const float& value) {
    return Succeeded(c.core->write_memory(c.core->user, reinterpret_cast<std::uintptr_t>(object) + offset,
        {reinterpret_cast<const std::uint8_t*>(&value), sizeof(value)}));
}
bool Refresh(Context& c, const Runtime& runtime, Object* manager) {
    Object* ignored{};
    // The native update walks every target, dispatching per-world-map enter/exit
    // events. ModuleScreenGuide owns one native icon per ID, not one selected icon.
    return runtime.Invoke(c.refresh, manager, nullptr, &ignored);
}
bool Restore(Context& c, const Runtime& runtime, Object* current) {
    if (!c.owner) return true;
    c.appliedRange = 0.f;
    const auto& api = runtime.Functions();
    auto* owner = api.il2cpp_gchandle_get_target(c.owner);
    if (owner) {
        bool restored = true;
        for (std::size_t i{}; i < kFields.size(); ++i)
            restored = Write(c, owner, c.offsets[i], c.original[i]) && restored;
        if (!restored) return false;
        // A replaced/disposed world's manager must not dispatch into its old UI.
        if (owner == current && !Refresh(c, runtime, owner)) return false;
    }
    api.il2cpp_gchandle_free(c.owner);
    c.owner = {};
    return true;
}
bool Apply(Context& c, const Runtime& runtime, Object* manager, float range) {
    const auto& api = runtime.Functions();
    if (c.appliedRange == range && c.owner && api.il2cpp_gchandle_get_target(c.owner) == manager) return true;
    if (!Restore(c, runtime, manager)) return false;
    if (!manager) return true; // The world is entering or leaving.
    if (!api.il2cpp_class_is_assignable_from(c.managerClass, api.il2cpp_object_get_class(manager))) return false;
    for (std::size_t i{}; i < kFields.size(); ++i)
        if (!Read(c, manager, c.offsets[i], c.original[i])) return false;
    c.owner = api.il2cpp_gchandle_new(manager, false);
    if (!c.owner) return false;
    // A negative inner threshold keeps nearby targets in the native guide list.
    const std::array distances{range, -1.f};
    // Capture ownership before the first write so a partial failure is restorable.
    for (std::size_t i{}; i < kFields.size(); ++i) {
        if (!Write(c, manager, c.offsets[i], distances[i])) {
            static_cast<void>(Restore(c, runtime, manager));
            return false;
        }
    }
    if (Refresh(c, runtime, manager)) { c.appliedRange = range; return true; }
    static_cast<void>(Restore(c, runtime, manager));
    return false;
}
void UpdateScan(Context& c, const Runtime& runtime, Object* manager) {
    if (!manager) c.targets.store(-1);
    const bool automatic = c.controls.AutomaticScan();
    const auto before = c.scan->Snapshot();
    const bool cancel = c.panel.TakeStop();
    if (cancel) {
        if (before.Busy()) {
            c.scan->Cancel(runtime);
            c.panel.Publish(c.scan->Snapshot());
        } else {
            c.panel.Publish({ScanPhase::Cancelled});
        }
        return;
    }
    if (before.phase == ScanPhase::CleanupPending) return;

    const bool manual = c.panel.Read().phase == ScanPhase::Queued;
    const auto now = std::chrono::steady_clock::now();
    if (manager && now >= c.nextCount) {
        c.targets.store(TargetCount(c, runtime, manager));
        c.nextCount = now + std::chrono::milliseconds(250);
    }
    c.scan->Tick(runtime, automatic, manual, manager != nullptr);
    if (manual && !manager) {
        c.panel.Publish({ScanPhase::RequestFailed});
        return;
    }
    const auto after = c.scan->Snapshot();
    if (manual || before.Busy() || after.Busy() || after.phase != before.phase || after.map != before.map ||
        c.panel.Read().phase == ScanPhase::Loading || !manager || !c.scan->MapReady())
        c.panel.Publish(after.ForDisplay(true, manager && c.scan->MapReady(), manual));
}
CabbirdStatusV1 CABBIRD_CALL GameWork(void* user, const CabbirdIl2CppApiV1* api) noexcept {
    auto& c = *static_cast<Context*>(user);
    try {
        if (!api || api->struct_size < sizeof(*api) || api->api_version != 1)
            return Status(CABBIRD_STATUS_V1_UNAVAILABLE);
        const Runtime runtime(*api);
        const bool running = c.running.load();
        if (!running) {
            const auto scanStatus = c.scan->Cleanup(runtime);
            Object* current{};
            // The captured owner can be restored even when the world getter is unavailable.
            if (c.owner && c.getManager && !runtime.Invoke(c.getManager, nullptr, nullptr, &current)) current = nullptr;
            const bool restored = Restore(c, runtime, current);
            if (!restored) return {CABBIRD_STATUS_V1_FAILED, 0, StringView("native marker range restore failed")};
            return scanStatus;
        }
        const auto now = std::chrono::steady_clock::now();
        if (!c.bound && (c.panel.Read().phase == ScanPhase::Queued || now >= c.nextBindAttempt)) {
            c.nextBindAttempt = now + std::chrono::seconds(2);
            if (!Bind(c, runtime)) LogBinding(c);
        }
        Object* manager{};
        const bool resolved = c.bound && runtime.Invoke(c.getManager, nullptr, nullptr, &manager);
        const bool manual = c.panel.Read().phase == ScanPhase::Queued;
        const auto range = c.controls.DesiredRange(resolved && manager, manual);
        const bool ok = resolved && (range > 0.f ? Apply(c, runtime, manager, range) : Restore(c, runtime, manager));
        if (c.bound && !ok) LogApply(c);
        // Idle HUD binding failures must not erase an existing result. Active scans still pause and time out.
        if (resolved || manual || c.scan->InProgress() || c.panel.Read().Busy())
            UpdateScan(c, runtime, ok ? manager : nullptr);
        else c.scan->ResetAutomaticDelay();
        return ok ? Ok() : Status(CABBIRD_STATUS_V1_FAILED);
    } catch (...) { return Status(CABBIRD_STATUS_V1_FAILED); }
}
void LogMapIssue(Context& c, std::string_view key, std::string_view fallback, std::string_view detail) {
    const std::array args{detail};
    c.core->log(c.core->user, CABBIRD_CORE_LOG_LEVEL_V1_WARNING, StringView(c.text.Format(key, fallback, args)));
}
void UpdateMap(Context& c, const CabbirdIl2CppApiV2& api) {
    const Runtime runtime(api.v1);
    const player_teleport::Managed managed(runtime, api);
    if (c.click || c.mapTeleport.Active()) {
        try {
            player_teleport::Require(player_teleport::MetadataApiAvailable(&api), "Missing IL2CPP map metadata");
            using Event = special_kibo_map::MapTeleport::Event;
            const auto event = c.mapTeleport.Tick(c.map, managed, c.click);
            if (event == Event::Started) {
                // The accepted write still requires verification if the UI cannot close.
                try { c.map.CloseMap(managed); }
                catch (const std::exception& error) {
                    LogMapIssue(c, "log.map-close", "Could not close the world map: {0}", error.what());
                }
            }
            if (event != Event::None) {
                const auto message = event == Event::Started ? c.text.Text("log.map-start", "Big map teleport started")
                    : event == Event::Landed ? c.text.Text("log.map-complete", "Big map teleport confirmed")
                    : c.text.Text("log.map-return", "No ground at the destination, returned to the original position");
                c.core->log(c.core->user, event == Event::Returned ? CABBIRD_CORE_LOG_LEVEL_V1_WARNING :
                            CABBIRD_CORE_LOG_LEVEL_V1_INFO, StringView(message));
                c.mapOverlay.nextRefresh = {};
            }
        } catch (const std::exception& error) {
            c.mapTeleport.Stop();
            LogMapIssue(c, "log.map-failed", "Big map teleport failed: {0}", error.what());
        }
    }
    const auto now = std::chrono::steady_clock::now();
    if (now < c.mapOverlay.nextRefresh || !c.bound) return;
    c.mapOverlay.nextRefresh = now + std::chrono::milliseconds(250);
    try {
        cabbird::plugins::native::Runtime r(api, &c.mapOverlay.cache);
        const bool wasLimited = c.mapOverlay.limited;
        try { c.mapOverlay.Update(r, c.map, managed); }
        catch (...) { c.mapOverlay.Clear(r); throw; }
        if (c.mapOverlay.limited && !wasLimited)
            LogMapIssue(c, "log.overlay-limit", "Special Kibo map input limited to {0} entries per source",
                        std::to_string(special_kibo_map::kMaxOverlayTargets));
        c.overlayFailure.clear();
    } catch (const std::exception& error) {
        if (c.overlayFailure != error.what()) {
            c.overlayFailure = error.what();
            LogMapIssue(c, "log.overlay", "Big map markers unavailable: {0}", c.overlayFailure);
        }
    }
}
CabbirdStatusV1 CABBIRD_CALL GameWorkV2(void* user, const CabbirdIl2CppApiV2* api) noexcept {
    if (!api || api->struct_size < sizeof(*api) || api->api_version != 2)
        return Status(CABBIRD_STATUS_V1_UNAVAILABLE);
    auto& c = *static_cast<Context*>(user);
    const bool running = c.running.load();
    const auto status = !running || c.scanDue ? GameWork(user, &api->v1) : Ok();
    try {
        if (running) UpdateMap(c, *api);
        else if (!c.mapOverlay.icons.empty()) {
            cabbird::plugins::native::Runtime r(*api, &c.mapOverlay.cache);
            c.mapOverlay.Clear(r);
        }
    } catch (...) {
        if (!running) return {CABBIRD_STATUS_V1_FAILED, 0, StringView("map icon cleanup failed")};
        c.mapTeleport.Stop();
    }
    return status;
}
CabbirdStatusV1 CABBIRD_CALL Cleanup(void* user) noexcept {
    try {
        auto& c = *static_cast<Context*>(user);
        c.running.store(false);
        const bool released = c.mapTeleport.Stop();
        c.click.reset();
        if (!c.owner && (!c.scan || c.scan->Stopped()) && c.mapOverlay.icons.empty() && released) return Ok();
        auto status = c.il2cpp2->with_runtime_v2(c.il2cpp2->user, GameWorkV2, &c);
        if (!released) status = {CABBIRD_STATUS_V1_FAILED, 0, StringView("map position hold release failed")};
        if (!Succeeded(status)) {
            const auto detail = BindingFailure("cleanup", status);
            if (detail != c.reportedCleanupError) {
                c.reportedCleanupError = detail;
                const std::array<std::string_view, 1> args{detail};
                c.core->log(c.core->user, CABBIRD_CORE_LOG_LEVEL_V1_WARNING, StringView(c.text.Format(
                    "log.restore", "Special Kibo cleanup failed: {0}", args)));
            }
        } else c.reportedCleanupError.clear();
        return status;
    } catch (...) { return Status(CABBIRD_STATUS_V1_FAILED); }
}
void CABBIRD_CALL Update(void* user, double) noexcept {
    try {
        auto& c = *static_cast<Context*>(user);
        const auto now = std::chrono::steady_clock::now();
        if (!c.running.load()) return;
        c.controls.Update();
        const auto enabled = c.controls.MapTeleport();
        if (enabled != c.clickEnabled) {
            c.clickEnabled = enabled;
            const bool ready = enabled ? c.mapTeleport.Available() &&
                c.altClick.Bind(*c.input, "special-kibo-markers.map-alt-click") : c.altClick.Release(*c.input);
            c.shortcutUnavailable.store(!ready);
            if (!ready) c.core->log(c.core->user, CABBIRD_CORE_LOG_LEVEL_V1_WARNING, StringView(c.text.Text(
                "error.map-key", "Alt + left click unavailable, check map services and hotkey conflicts")));
        }
        c.click = c.altClick.Take();
        if (!enabled) {
            c.click.reset();
            if (c.mapTeleport.Active()) c.mapTeleport.Stop();
        }
        c.scanDue = now >= c.nextUpdate || c.scan->InProgress() || c.panel.Read().phase == ScanPhase::Queued;
        if (!c.scanDue && !c.click && !c.mapTeleport.Active()) return;
        if (c.scanDue) c.nextUpdate = now + std::chrono::milliseconds(100);
        const auto status = c.il2cpp2->with_runtime_v2(c.il2cpp2->user, GameWorkV2, &c);
        if (!Succeeded(status) && c.mapTeleport.Active() && (!c.scanDue || status.code == CABBIRD_STATUS_V1_UNAVAILABLE))
            c.mapTeleport.Stop();
        if (!Succeeded(status) && c.scanDue) {
            c.scan->ResetAutomaticDelay();
            c.targets.store(-1);
            if (c.panel.Read().phase == ScanPhase::Queued) c.panel.Publish({ScanPhase::RequestFailed});
        }
    } catch (...) {}
}
void CABBIRD_CALL OnScan(void* user, CabbirdGenerationHandleV1, const CabbirdInputSnapshotV1*) noexcept {
    try {
        auto& c = *static_cast<Context*>(user);
        if (c.running.load()) c.panel.RequestScan();
    } catch (...) {}
}
void CABBIRD_CALL Draw(void* user, const CabbirdUiServiceV1*) noexcept {
    try {
        auto& c = *static_cast<Context*>(user);
        CabbirdWindowStateV1 state{sizeof(state)};
        if (!c.running.load() || !c.window.id ||
            !Succeeded(c.windows->state(c.windows->user, c.window, &state)) || !state.open) {
            c.controls.CancelCapture();
            return;
        }
        std::int32_t visible{};
        if (!Succeeded(c.windows->begin(c.windows->user, c.window, 0, &visible))) {
            c.controls.CancelCapture();
            return;
        }
        struct End { Context& c; ~End() { static_cast<void>(c.windows->end(c.windows->user, c.window)); } } end{c};
        if (!visible) { c.controls.CancelCapture(); return; }
        const auto* ui = c.ui;
        const auto snapshot = c.panel.Read();
        const bool busy = snapshot.Busy();
        const bool loading = snapshot.phase == ScanPhase::Loading;
        if (ui->button_enabled(ui->user, StringView(c.text.Text("action.scan-map", "Scan once (F9)")), 0, 0, !busy && !loading))
            c.panel.RequestScan();
        ui->same_line(ui->user, 0, -1);
        const auto stop = snapshot.phase == ScanPhase::CleanupPending
            ? c.text.Text("action.retry-cleanup", "Retry cleanup") : c.text.Text("action.stop", "Stop");
        if (ui->button_enabled(ui->user, StringView(stop), 0, 0, busy)) c.panel.Stop();
        if (!c.hotkeyBound.load()) ui->text(ui->user, StringView(c.text.Text(
            "error.hotkey", "F9 unavailable, use Scan once")));
        const auto message = snapshot.Message(c.text);
        if (!message.empty()) ui->text_wrapped(ui->user, StringView(message));
        const auto targets = c.targets.load();
        if (targets >= 0) {
            const auto count = std::to_string(targets);
            const std::array<std::string_view, 1> result{count};
            ui->text(ui->user, StringView(c.text.Format("scan.result", "Current native special targets: {0}", result)));
        }
        if (snapshot.phase == ScanPhase::Complete || snapshot.phase == ScanPhase::Partial)
            ui->text_wrapped(ui->user, StringView(c.text.Text("map.open", "Open the current world map to locate special Kibo")));
        c.controls.Draw(ui);
        if (c.shortcutUnavailable.load()) ui->text_wrapped(ui->user, StringView(c.text.Text(
            "error.map-key", "Alt + left click unavailable, check map services and hotkey conflicts")));
    } catch (...) {}
}
void LogLoadFailure(Context& c, std::string_view stage, std::string_view detail) noexcept {
    try {
        if (!c.core || !c.core->log) return;
        const std::array args{stage, detail};
        c.core->log(c.core->user, CABBIRD_CORE_LOG_LEVEL_V1_ERROR, StringView(c.text.Format(
            "log.load-failed", "Special Kibo Markers load failed at {0}: {1}", args)));
    } catch (...) {}
}
CabbirdStatusV1 LoadFailure(Context& c, std::string_view stage, CabbirdStatusV1 status) {
    auto detail = "code=" + std::to_string(status.code);
    if (status.message.data && status.message.size) {
        detail += " ";
        detail.append(status.message.data, status.message.size);
    }
    LogLoadFailure(c, stage, detail);
    return status;
}
CabbirdStatusV1 CABBIRD_CALL Load(const CabbirdHostApiV1* host, void** output) noexcept {
    if (!host || !output) return Status(CABBIRD_STATUS_V1_INVALID_ARGUMENT);
    *output = nullptr;
    std::unique_ptr<Context> c;
    std::string_view stage = "context";
    try {
        c = std::make_unique<Context>(host);
        stage = "services";
        c->core = Query<CabbirdCoreServiceV1>(host, CABBIRD_CORE_SERVICE_V1_ID);
        const auto extended = Host(host).Query<CabbirdIl2CppServiceV2>(
            CABBIRD_IL2CPP_SERVICE_V2_ID, CABBIRD_IL2CPP_SERVICE_V2_VERSION);
        if (extended && extended->struct_size >= sizeof(CabbirdIl2CppServiceV2) && extended->with_runtime_v2)
            c->il2cpp2 = extended.get();
        c->mapTeleport.player = Query<CabbirdUnityPlayerServiceV1>(host, CABBIRD_UNITY_PLAYER_SERVICE_V1_ID);
        c->mapTeleport.teleport = Query<CabbirdUnityPlayerTeleportServiceV1>(host, CABBIRD_UNITY_PLAYER_TELEPORT_SERVICE_V1_ID);
        c->mapTeleport.motion = Query<CabbirdUnityPlayerMotionServiceV1>(host, CABBIRD_UNITY_PLAYER_MOTION_SERVICE_V1_ID);
        c->metadata = Query<CabbirdUnityMetadataServiceV1>(host, CABBIRD_UNITY_METADATA_SERVICE_V1_ID);
        c->lifecycle = Query<CabbirdGameLifecycleServiceV1>(host, CABBIRD_GAME_LIFECYCLE_SERVICE_V1_ID);
        const auto ui = Host(host).Query<CabbirdUiServiceV1>(CABBIRD_UI_SERVICE_V1_ID);
        constexpr auto required_ui = offsetof(CabbirdUiServiceV1, text_wrapped)
            + sizeof(decltype(CabbirdUiServiceV1::text_wrapped));
        c->ui = ui && ui->struct_size >= required_ui ? ui.get() : nullptr;
        c->windows = Query<CabbirdWindowServiceV1>(host, CABBIRD_WINDOW_SERVICE_V1_ID);
        c->input = Query<CabbirdInputServiceV1>(host, CABBIRD_INPUT_SERVICE_V1_ID);
        const auto unavailable = [&](std::string_view service) {
            return LoadFailure(*c, service, Status(CABBIRD_STATUS_V1_UNAVAILABLE));
        };
        if (!c->core || !c->core->log || !c->core->read_memory || !c->core->write_memory)
            return unavailable(CABBIRD_CORE_SERVICE_V1_ID);
        if (!c->il2cpp2) return unavailable(CABBIRD_IL2CPP_SERVICE_V2_ID);
        if (!c->metadata || !c->metadata->resolve_method || !c->metadata->resolve_instance_field)
            return unavailable(CABBIRD_UNITY_METADATA_SERVICE_V1_ID);
        if (!c->lifecycle || !c->lifecycle->register_stop_cleanup || !c->lifecycle->unregister_stop_cleanup)
            return unavailable(CABBIRD_GAME_LIFECYCLE_SERVICE_V1_ID);
        if (!c->ui || !c->ui->button || !c->ui->slider_float || !c->ui->separator || !c->ui->text ||
            !c->ui->text_wrapped || !c->ui->checkbox || !c->ui->button_enabled || !c->ui->same_line)
            return unavailable(CABBIRD_UI_SERVICE_V1_ID);
        if (!c->windows || !c->windows->register_window || !c->windows->release_window ||
            !c->windows->state || !c->windows->begin || !c->windows->end)
            return unavailable(CABBIRD_WINDOW_SERVICE_V1_ID);
        if (!c->input || !c->input->register_hotkey || !c->input->release_hotkey)
            return unavailable(CABBIRD_INPUT_SERVICE_V1_ID);
        stage = "configuration";
        const auto settings = c->controls.Bind(host, c->text);
        if (!Succeeded(settings)) return LoadFailure(*c, stage, settings);
        stage = "map scanner";
        c->scan = std::make_unique<special_kibo::MapScan>(Host(host), c->text);
        c->mapTeleport.collisionMask = c->scan->CollisionMask();
        stage = "stop cleanup registration";
        const auto status = c->lifecycle->register_stop_cleanup(c->lifecycle->user, Cleanup, c.get(), &c->cleanup);
        if (!Succeeded(status)) return LoadFailure(*c, stage, status);
        *output = c.release();
        return Ok();
    } catch (const std::exception& error) {
        if (c) LogLoadFailure(*c, stage, error.what());
        return Status(CABBIRD_STATUS_V1_FAILED);
    } catch (...) {
        if (c) LogLoadFailure(*c, stage, "unknown exception");
        return Status(CABBIRD_STATUS_V1_FAILED);
    }
}
CabbirdStatusV1 CABBIRD_CALL Start(void* user) noexcept {
    try {
        auto& c = *static_cast<Context*>(user);
        const auto title = c.text.Text("window.title", "Special Kibo Markers");
        CabbirdWindowSpecV1 window{sizeof(window)};
        window.id = StringView("special-kibo-markers"); window.title = StringView(title);
        window.initial_width = 400; window.initial_height = 390;
        window.minimum_width = 260; window.minimum_height = 135;
        window.maximum_width = 8192; window.maximum_height = 8192; window.default_open = 1;
        const auto status = c.windows->register_window(c.windows->user, &window, &c.window);
        if (!Succeeded(status)) return status;
        CabbirdHotkeySpecV1 hotkey{sizeof(hotkey)};
        hotkey.id = StringView("special-kibo-markers.scan"); hotkey.virtual_key = VK_F9;
        c.hotkeyBound.store(Succeeded(c.input->register_hotkey(c.input->user, &hotkey, OnScan, &c, &c.hotkey)));
        if (!c.hotkeyBound.load()) c.core->log(c.core->user, CABBIRD_CORE_LOG_LEVEL_V1_WARNING, StringView(c.text.Text(
            "error.hotkey", "F9 unavailable, use Scan once")));
        c.running.store(true);
        return Ok();
    } catch (...) { return Status(CABBIRD_STATUS_V1_FAILED); }
}
CabbirdStatusV1 CABBIRD_CALL Stop(void* user, std::uint32_t) noexcept {
    try {
        auto& c = *static_cast<Context*>(user);
        c.running.store(false);
        const bool saved = c.controls.Stop();
        // The host invokes Cleanup in Game before this Lifecycle callback.
        if (c.owner || (c.scan && !c.scan->Stopped()) || !c.mapOverlay.icons.empty() || c.mapTeleport.Active())
            return Status(CABBIRD_STATUS_V1_FAILED);
        if (!c.altClick.Release(*c.input)) return Status(CABBIRD_STATUS_V1_FAILED);
        const auto status = c.lifecycle->unregister_stop_cleanup(c.lifecycle->user, c.cleanup);
        if (!Succeeded(status) && status.code != CABBIRD_STATUS_V1_NOT_FOUND) return status;
        c.cleanup = {};
        if (c.hotkey.id) {
            const auto released = c.input->release_hotkey(c.input->user, c.hotkey);
            if (!Succeeded(released) && released.code != CABBIRD_STATUS_V1_NOT_FOUND) return released;
            c.hotkey = {}; c.hotkeyBound.store(false);
        }
        if (c.window.id) {
            const auto released = c.windows->release_window(c.windows->user, c.window);
            if (!Succeeded(released) && released.code != CABBIRD_STATUS_V1_NOT_FOUND) return released;
            c.window = {};
        }
        return saved ? Ok() : Status(CABBIRD_STATUS_V1_FAILED);
    } catch (...) { return Status(CABBIRD_STATUS_V1_FAILED); }
}
void CABBIRD_CALL Unload(void* user) noexcept { try { delete static_cast<Context*>(user); } catch (...) {} }
} // namespace

CABBIRD_SDK_EXPORT CabbirdStatusV1 CABBIRD_CALL CabbirdPluginEntryV1(CabbirdPluginDescriptorV1* descriptor) {
    if (!descriptor || descriptor->struct_size < sizeof(*descriptor) || descriptor->api_major != CABBIRD_PLUGIN_API_V1_MAJOR)
        return Status(CABBIRD_STATUS_V1_INVALID_ARGUMENT);
    descriptor->id = StringView("cabbird.special-kibo-markers");
    descriptor->name = StringView("Special Kibo Markers");
    descriptor->author = StringView("Cabbird / DayDreamerDD / z1364525045 / CarolBicsi"); descriptor->version = StringView("1.1.11");
    descriptor->on_load = Load; descriptor->on_start = Start; descriptor->on_stop = Stop;
    descriptor->on_unload = Unload; descriptor->on_update = Update; descriptor->on_draw = Draw;
    return Ok();
}
