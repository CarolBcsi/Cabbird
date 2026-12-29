// Physics catch-up limiter + quality controls for Azur Promilia (Cabbird ABI v1).
//
// Sections, each behind its own switch:
//
//   1. Catch-up limit   lowers Time.maximumDeltaTime so a long frame cannot trigger a burst
//                       of fixed-step catch-up updates. Restores the captured original.
//   2. Shadows / LOD    QualitySettings.shadowDistance / shadowCascades / shadowResolution /
//                       lodBias / shadows. The engine's CPU-side culling and submission work
//                       scales with these, which is where this game's D3D11 path spends it.
//   3. Logs             Application.SetStackTraceLogType(None) and Debug.unityLogger.logEnabled
//                       = false. The shipped client keeps full stacks on every line; muting also
//                       removes most of the cost of a repeated-error storm (the throw itself
//                       still happens, and the game's crash reporter still receives it).
//   4. Memory           periodic Resources.UnloadUnusedAssets with optional forced GC, a manual
//                       full cleanup, and a restart reminder.
//
// Tuning is opt-in. Existing saved choices take precedence over installation defaults.
// Originals are captured before the first write and restored on disable or stop.
//
// Stall lines are written to one file per game launch under the plugin state directory
// (<state>/logs/performance-<session>.log). Only the three most recent launches are kept; older
// files are pruned when the plugin loads. Disk I/O happens on the Worker thread through
// cabbird.scheduler, never inside the game frame.
//
// No compatibility profile: every method is resolved by name from live IL2CPP metadata.

#include "../shared/activity_provider.hpp"
#include "cabbird/sdk/cpp.hpp"
#include "cabbird/plugin_support/ui_prefix.hpp"
#include "cabbird/sdk/il2cpp.hpp"
#include "cabbird/sdk/localization.hpp"
#include "cabbird/sdk/config_save_queue.hpp"
#include "cabbird/sdk/services/core.h"
#include "cabbird/sdk/services/game_lifecycle.h"
#include "cabbird/sdk/services/il2cpp.h"
#include "cabbird/sdk/services/platform.h"
#include "cabbird/sdk/services/plugin_state.h"
#include "cabbird/sdk/services/ui.h"
#include "cabbird/sdk/services/ui_resources.h"

#include <Windows.h>

#include <algorithm>
#include <array>
#include <atomic>
#include <chrono>
#include <cmath>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <ctime>
#include <filesystem>
#include <fstream>
#include <memory>
#include <mutex>
#include <span>
#include <string>
#include <string_view>
#include <system_error>
#include <vector>

namespace {

using namespace cabbird::sdk;
using Object = CabbirdIl2CppObjectV1;
using Method = CabbirdMethodInfoV1;
using Runtime = cabbird::sdk::il2cpp::Context;
using Clock = std::chrono::steady_clock;

constexpr const char* kPluginVersion = "1.0.6";

constexpr float kMinimumDelta = 0.0340f;
constexpr float kMaximumDelta = 0.3333f;
constexpr float kDefaultDelta = 0.0667f;

constexpr float kMinimumShadowDistance = 0.0f;
constexpr float kMaximumShadowDistance = 150.0f;
constexpr float kMinimumLodBias = 0.3f;
constexpr float kMaximumLodBias = 2.0f;

constexpr std::uint32_t kSchemaVersion = 4;

constexpr double kStallThreshold = 0.050;
constexpr double kClampMarginMs = 20.0;
constexpr std::size_t kRetainedSessionLogs = 3;

constexpr const char* kSchemaId = "performance-tuning-settings";
constexpr const char* kSchemaJson =
    "{\"type\":\"object\",\"properties\":{"
    "\"enabled\":{\"type\":\"integer\",\"minimum\":0,\"maximum\":1},"
    "\"maximum_delta_time\":{\"type\":\"number\",\"minimum\":0.034,\"maximum\":0.3333},"
    "\"tune_shadows\":{\"type\":\"integer\",\"minimum\":0,\"maximum\":1},"
    "\"shadow_distance\":{\"type\":\"number\",\"minimum\":0,\"maximum\":150},"
    "\"shadow_cascades\":{\"type\":\"number\",\"minimum\":1,\"maximum\":4},"
    "\"shadow_resolution\":{\"type\":\"number\",\"minimum\":0,\"maximum\":3},"
    "\"lod_bias\":{\"type\":\"number\",\"minimum\":0.3,\"maximum\":2},"
    "\"disable_shadows\":{\"type\":\"integer\",\"minimum\":0,\"maximum\":1},"
    "\"tune_logs\":{\"type\":\"integer\",\"minimum\":0,\"maximum\":1},"
    "\"mute_logs\":{\"type\":\"integer\",\"minimum\":0,\"maximum\":1},"
    "\"strip_stack\":{\"type\":\"integer\",\"minimum\":0,\"maximum\":1},"
    "\"clean_heap\":{\"type\":\"integer\",\"minimum\":0,\"maximum\":1},"
    "\"periodic_gc\":{\"type\":\"integer\",\"minimum\":0,\"maximum\":1},"
    "\"heap_interval_minutes\":{\"type\":\"integer\",\"minimum\":0,\"maximum\":120},"
    "\"reminder_minutes\":{\"type\":\"integer\",\"minimum\":0,\"maximum\":600}},"
    "\"required\":[\"enabled\",\"maximum_delta_time\"],\"additionalProperties\":false}";

CabbirdStatusV1 Status(std::uint32_t code) noexcept { return {code, 0, {}}; }

template <class Service>
const Service* Query(const CabbirdHostApiV1* host, std::string_view id) noexcept {
    const auto service = cabbird::sdk::Host(host).Query<Service>(id);
    return service && service->struct_size >= cabbird::plugins::kRequiredServiceBytes<Service> ? service.get() : nullptr;
}

struct Settings {
    int enabled{0};
    float maximum_delta_time{kDefaultDelta};

    int tune_shadows{0};
    float shadow_distance{kMaximumShadowDistance};
    float shadow_cascades{4.0f};
    float shadow_resolution{2.0f};
    float lod_bias{1.0f};
    int disable_shadows{0};

    int tune_logs{0};
    int mute_logs{0};
    int strip_stack{1};

    int clean_heap{0};
    int periodic_gc{0};
    int heap_interval_minutes{30};
    int reminder_minutes{0};

    bool operator==(const Settings&) const = default;
};

Clock::time_point NextHeapClean(const Settings& settings, Clock::time_point from) noexcept {
    if (!settings.clean_heap) return {};
    return from + std::chrono::minutes(std::max(1, settings.heap_interval_minutes));
}

bool InRange(double value, double low, double high) noexcept {
    return std::isfinite(value) && value >= low && value <= high;
}

bool Valid(const Settings& s) noexcept {
    return (s.enabled == 0 || s.enabled == 1) && InRange(s.maximum_delta_time, kMinimumDelta, kMaximumDelta) &&
        (s.tune_shadows == 0 || s.tune_shadows == 1) && InRange(s.shadow_distance, 0.0, 150.0) &&
        InRange(s.shadow_cascades, 1.0, 4.0) && InRange(s.shadow_resolution, 0.0, 3.0) &&
        InRange(s.lod_bias, kMinimumLodBias, kMaximumLodBias) &&
        (s.disable_shadows == 0 || s.disable_shadows == 1) && (s.tune_logs == 0 || s.tune_logs == 1) &&
        (s.mute_logs == 0 || s.mute_logs == 1) && (s.strip_stack == 0 || s.strip_stack == 1) &&
        (s.clean_heap == 0 || s.clean_heap == 1) && (s.periodic_gc == 0 || s.periodic_gc == 1) &&
        s.heap_interval_minutes >= 0 && s.heap_interval_minutes <= 120 &&
        s.reminder_minutes >= 0 && s.reminder_minutes <= 600;
}

std::string Serialize(const Settings& s) {
    char buffer[640];
    std::snprintf(buffer, sizeof buffer,
        "{\"enabled\":%d,\"maximum_delta_time\":%.4f,\"tune_shadows\":%d,\"shadow_distance\":%.1f,"
        "\"shadow_cascades\":%.0f,\"shadow_resolution\":%.0f,\"lod_bias\":%.3f,\"disable_shadows\":%d,"
        "\"tune_logs\":%d,\"mute_logs\":%d,\"strip_stack\":%d,\"clean_heap\":%d,"
        "\"periodic_gc\":%d,\"heap_interval_minutes\":%d,\"reminder_minutes\":%d}",
        s.enabled != 0 ? 1 : 0, static_cast<double>(s.maximum_delta_time), s.tune_shadows != 0 ? 1 : 0,
        static_cast<double>(s.shadow_distance), static_cast<double>(s.shadow_cascades),
        static_cast<double>(s.shadow_resolution), static_cast<double>(s.lod_bias),
        s.disable_shadows != 0 ? 1 : 0, s.tune_logs != 0 ? 1 : 0, s.mute_logs != 0 ? 1 : 0,
        s.strip_stack != 0 ? 1 : 0, s.clean_heap != 0 ? 1 : 0, s.periodic_gc, s.heap_interval_minutes, s.reminder_minutes);
    return buffer;
}

const char* NumberAt(const std::string& text, const char* key) noexcept {
    const std::string needle = std::string("\"") + key + "\"";
    const auto key_at = text.find(needle);
    if (key_at == std::string::npos) return nullptr;
    const auto colon = text.find(':', key_at + needle.size());
    if (colon == std::string::npos) return nullptr;
    const char* start = text.c_str() + colon + 1;
    while (*start == ' ' || *start == '\t' || *start == '\r' || *start == '\n') ++start;
    return start;
}

// Older documents retain their existing settings. Periodic GC requires explicit opt-in.
double ReadNumber(const std::string& text, const char* key, double fallback) noexcept {
    const char* at = NumberAt(text, key);
    if (!at) return fallback;
    char* end{};
    const double value = std::strtod(at, &end);
    if (end == at || !std::isfinite(value)) return fallback;
    return value;
}

int ReadInt(const std::string& text, const char* key, int fallback) noexcept {
    const double value = ReadNumber(text, key, fallback);
    return static_cast<int>(std::lround(value));
}

bool Parse(const std::string& text, Settings& out) noexcept {
    Settings parsed;
    parsed.enabled = ReadInt(text, "enabled", parsed.enabled) != 0 ? 1 : 0;
    parsed.maximum_delta_time = static_cast<float>(ReadNumber(text, "maximum_delta_time", parsed.maximum_delta_time));
    parsed.tune_shadows = ReadInt(text, "tune_shadows", parsed.tune_shadows) != 0 ? 1 : 0;
    parsed.shadow_distance = static_cast<float>(ReadNumber(text, "shadow_distance", parsed.shadow_distance));
    parsed.shadow_cascades = static_cast<float>(ReadNumber(text, "shadow_cascades", parsed.shadow_cascades));
    parsed.shadow_resolution = static_cast<float>(ReadNumber(text, "shadow_resolution", parsed.shadow_resolution));
    parsed.lod_bias = static_cast<float>(ReadNumber(text, "lod_bias", parsed.lod_bias));
    parsed.disable_shadows = ReadInt(text, "disable_shadows", parsed.disable_shadows) != 0 ? 1 : 0;
    parsed.tune_logs = ReadInt(text, "tune_logs", parsed.tune_logs) != 0 ? 1 : 0;
    parsed.mute_logs = ReadInt(text, "mute_logs", parsed.mute_logs) != 0 ? 1 : 0;
    parsed.strip_stack = ReadInt(text, "strip_stack", parsed.strip_stack) != 0 ? 1 : 0;
    parsed.clean_heap = ReadInt(text, "clean_heap", parsed.clean_heap) != 0 ? 1 : 0;
    parsed.periodic_gc = ReadNumber(text, "periodic_gc", parsed.periodic_gc) == 1.0 ? 1 : 0;
    parsed.heap_interval_minutes = ReadInt(text, "heap_interval_minutes", parsed.heap_interval_minutes);
    parsed.reminder_minutes = ReadInt(text, "reminder_minutes", parsed.reminder_minutes);
    if (!Valid(parsed)) return false;
    out = parsed;
    return true;
}

struct Methods {
    Clock::time_point retry_time{}, retry_shadows{}, retry_logs{};
    bool time_ready{};
    const Method* set_maximum{};
    const Method* get_maximum{};
    const Method* get_delta{};
    const Method* get_fixed{};

    bool shadows_ready{};
    const Method* set_shadow_distance{};
    const Method* get_shadow_distance{};
    const Method* set_cascades{};
    const Method* get_cascades{};
    const Method* set_shadow_resolution{};
    const Method* get_shadow_resolution{};
    const Method* set_lod_bias{};
    const Method* get_lod_bias{};
    const Method* set_shadows{};
    const Method* get_shadows{};

    bool logs_ready{};
    CabbirdIl2CppClassV1* logger_class{};
    const Method* set_stack_trace{};
    const Method* get_stack_trace{};
    const Method* get_unity_logger{};
    const Method* set_log_enabled{};
    const Method* get_log_enabled{};

    bool heap_ready{};
    const Method* unload_unused{};
    const Method* gc_collect{};
};

const Method* MethodWithShape(Runtime& runtime, CabbirdIl2CppClassV1* type, const char* name,
    const char* result, std::initializer_list<const char*> parameters, bool is_static = true) {
    const auto& api = runtime.Functions();
    if (!api.il2cpp_class_get_methods || !api.il2cpp_method_get_name || !api.il2cpp_method_get_param_count ||
        !api.il2cpp_method_get_return_type || !api.il2cpp_method_get_flags) return nullptr;
    const auto* method = runtime.FindMethodBySignature(type, name, parameters);
    if (!method || runtime.TypeName(api.il2cpp_method_get_return_type(method)) != result) return nullptr;
    std::uint32_t implementation_flags{};
    return ((api.il2cpp_method_get_flags(method, &implementation_flags) & 0x10u) != 0) == is_static ? method : nullptr;
}

// Successful bindings are cached. Limit repeated full-image scans independently per group.
bool BeginLookup(Clock::time_point& retry) noexcept {
    const auto now = Clock::now();
    if (now < retry) return false;
    retry = now + std::chrono::seconds(5);
    return true;
}

bool ResolveTime(Runtime& runtime, Methods& m) noexcept {
    if (m.time_ready) return true;
    if (!BeginLookup(m.retry_time)) return false;
    auto* time = runtime.FindClassAnyImage("UnityEngine", "Time");
    if (!time) return false;
    const Method* set_maximum = MethodWithShape(runtime, time, "set_maximumDeltaTime", "System.Void", {"System.Single"});
    const Method* get_maximum = MethodWithShape(runtime, time, "get_maximumDeltaTime", "System.Single", {});
    if (!set_maximum || !get_maximum) return false;
    m.set_maximum = set_maximum;
    m.get_maximum = get_maximum;
    m.get_delta = MethodWithShape(runtime, time, "get_deltaTime", "System.Single", {});
    m.get_fixed = MethodWithShape(runtime, time, "get_fixedDeltaTime", "System.Single", {});
    m.time_ready = true;
    return true;
}

bool ResolveShadows(Runtime& runtime, Methods& m) noexcept {
    if (m.shadows_ready) return true;
    if (!BeginLookup(m.retry_shadows)) return false;
    auto* quality = runtime.FindClassAnyImage("UnityEngine", "QualitySettings");
    if (!quality) return false;
    const Method* set_distance = MethodWithShape(runtime, quality, "set_shadowDistance", "System.Void", {"System.Single"});
    const Method* get_distance = MethodWithShape(runtime, quality, "get_shadowDistance", "System.Single", {});
    const Method* set_lod = MethodWithShape(runtime, quality, "set_lodBias", "System.Void", {"System.Single"});
    const Method* get_lod = MethodWithShape(runtime, quality, "get_lodBias", "System.Single", {});
    const Method* set_cascades = MethodWithShape(runtime, quality, "set_shadowCascades", "System.Void", {"System.Int32"});
    const Method* get_cascades = MethodWithShape(runtime, quality, "get_shadowCascades", "System.Int32", {});
    const Method* set_resolution = MethodWithShape(runtime, quality, "set_shadowResolution", "System.Void", {"UnityEngine.ShadowResolution"});
    const Method* get_resolution = MethodWithShape(runtime, quality, "get_shadowResolution", "UnityEngine.ShadowResolution", {});
    const Method* set_shadows = MethodWithShape(runtime, quality, "set_shadows", "System.Void", {"UnityEngine.ShadowQuality"});
    const Method* get_shadows = MethodWithShape(runtime, quality, "get_shadows", "UnityEngine.ShadowQuality", {});
    if (!set_distance || !get_distance || !set_lod || !get_lod || !set_cascades || !get_cascades ||
        !set_resolution || !get_resolution || !set_shadows || !get_shadows) return false;
    m.set_shadow_distance = set_distance;
    m.get_shadow_distance = get_distance;
    m.set_lod_bias = set_lod;
    m.get_lod_bias = get_lod;
    m.set_cascades = set_cascades;
    m.get_cascades = get_cascades;
    m.set_shadow_resolution = set_resolution;
    m.get_shadow_resolution = get_resolution;
    m.set_shadows = set_shadows;
    m.get_shadows = get_shadows;
    m.shadows_ready = true;
    return true;
}

bool ResolveLogs(Runtime& runtime, Methods& m) noexcept {
    if (m.logs_ready) return true;
    if (!BeginLookup(m.retry_logs)) return false;
    auto* app = runtime.FindClassAnyImage("UnityEngine", "Application");
    auto* debug = runtime.FindClassAnyImage("UnityEngine", "Debug");
    auto* logger = runtime.FindClassAnyImage("UnityEngine", "Logger");
    if (!app || !debug || !logger) return false;
    const Method* set_stack = MethodWithShape(runtime, app, "SetStackTraceLogType", "System.Void",
        {"UnityEngine.LogType", "UnityEngine.StackTraceLogType"});
    const Method* get_stack = MethodWithShape(runtime, app, "GetStackTraceLogType", "UnityEngine.StackTraceLogType", {"UnityEngine.LogType"});
    const Method* get_logger = MethodWithShape(runtime, debug, "get_unityLogger", "UnityEngine.ILogger", {});
    const Method* set_enabled = MethodWithShape(runtime, logger, "set_logEnabled", "System.Void", {"System.Boolean"}, false);
    const Method* get_enabled = MethodWithShape(runtime, logger, "get_logEnabled", "System.Boolean", {}, false);
    if (!set_stack || !get_stack || !get_logger || !set_enabled || !get_enabled) return false;
    m.logger_class = logger;
    m.set_stack_trace = set_stack;
    m.get_stack_trace = get_stack;
    m.get_unity_logger = get_logger;
    m.set_log_enabled = set_enabled;
    m.get_log_enabled = get_enabled;
    m.logs_ready = true;
    return true;
}

bool ResolveHeap(Runtime& runtime, Methods& m, bool collect) noexcept {
    if (!m.heap_ready) {
        auto* resources = runtime.FindClassAnyImage("UnityEngine", "Resources");
        if (!resources) return false;
        m.unload_unused = MethodWithShape(runtime, resources, "UnloadUnusedAssets", "UnityEngine.AsyncOperation", {});
        if (!m.unload_unused) return false;
        m.heap_ready = true;
    }
    if (!collect || m.gc_collect) return true;
    auto* gc = runtime.FindClassAnyImage("System", "GC");
    if (!gc) return false;
    m.gc_collect = MethodWithShape(runtime, gc, "Collect", "System.Void", {});
    return m.gc_collect != nullptr;
}

bool ReadFloat(Runtime& runtime, const CabbirdIl2CppApiV1* api, const Method* method, float& out) noexcept {
    if (!method || !api) return false;
    Object* boxed{};
    if (!runtime.Invoke(method, nullptr, nullptr, &boxed) || !boxed) return false;
    const auto* value = static_cast<const float*>(api->il2cpp_object_unbox(boxed));
    if (!value) return false;
    out = *value;
    return true;
}

bool ReadInt(Runtime& runtime, const CabbirdIl2CppApiV1* api, const Method* method, std::int32_t& out) noexcept {
    if (!method || !api) return false;
    Object* boxed{};
    if (!runtime.Invoke(method, nullptr, nullptr, &boxed) || !boxed) return false;
    const auto* value = static_cast<const std::int32_t*>(api->il2cpp_object_unbox(boxed));
    if (!value) return false;
    out = *value;
    return true;
}

bool WriteFloat(Runtime& runtime, const Method* method, float value) noexcept {
    if (!method) return false;
    float argument = value;
    void* arguments[]{&argument};
    Object* ignored{};
    return runtime.Invoke(method, nullptr, arguments, &ignored);
}

bool WriteInt(Runtime& runtime, const Method* method, std::int32_t value) noexcept {
    if (!method) return false;
    std::int32_t argument = value;
    void* arguments[]{&argument};
    Object* ignored{};
    return runtime.Invoke(method, nullptr, arguments, &ignored);
}

bool CallVoid(Runtime& runtime, const Method* method) noexcept {
    if (!method) return false;
    Object* ignored{};
    return runtime.Invoke(method, nullptr, nullptr, &ignored);
}

std::string FormatLocalTime(std::time_t value, const char* format) {
    std::tm local{};
    if (localtime_s(&local, &value) != 0) return {};
    char buffer[64]{};
    if (std::strftime(buffer, sizeof buffer, format, &local) == 0) return {};
    return buffer;
}

std::wstring Utf8ToWide(const std::string& value) {
    if (value.empty()) return {};
    const int size = MultiByteToWideChar(CP_UTF8, 0, value.data(), static_cast<int>(value.size()), nullptr, 0);
    if (size <= 0) return {};
    std::wstring result(static_cast<std::size_t>(size), L'\0');
    if (MultiByteToWideChar(CP_UTF8, 0, value.data(), static_cast<int>(value.size()), result.data(), size) <= 0) return {};
    return result;
}

std::string SessionId() {
    FILETIME creation{}, exit{}, kernel{}, user{};
    if (!GetProcessTimes(GetCurrentProcess(), &creation, &exit, &kernel, &user)) return "unknown";
    ULARGE_INTEGER ticks{};
    ticks.LowPart = creation.dwLowDateTime;
    ticks.HighPart = creation.dwHighDateTime;
    constexpr unsigned long long kEpochOffset = 116444736000000000ULL;
    if (ticks.QuadPart <= kEpochOffset) return "unknown";
    const auto seconds = static_cast<std::time_t>((ticks.QuadPart - kEpochOffset) / 10000000ULL);
    return FormatLocalTime(seconds, "%Y%m%d-%H%M%S");
}

struct StallStats {
    std::uint64_t frames{};
    std::uint64_t stalls{};
    std::uint64_t stalls_100{};
    std::uint64_t stalls_200{};
    std::uint64_t pauses_1_to_2{};
    std::uint64_t pauses_2_to_3{};
    std::uint64_t pauses_3_plus{};
    std::time_t last_pause_end{};
    double last_pause_ms{};
    std::uint64_t clamped_frames{};
    double truncated_ms{};
    double max_wall_ms{};
    double max_unity_ms{-1.0};
    double last_wall_ms{};
    double last_unity_ms{-1.0};
};

int CascadeCount(float value) noexcept {
    const auto rounded = std::lround(value);
    return rounded >= 4 ? 4 : (rounded >= 2 ? 2 : 1);
}

struct ShadowOriginals {
    float distance{};
    std::int32_t cascades{};
    std::int32_t resolution{};
    float lod_bias{};
    std::int32_t shadows{};
};

struct LogOriginals {
    // Indexed by LogType: Error=0, Assert=1, Warning=2, Log=3, Exception=4. -1 means the read
    // failed, and a failed read is never written back.
    std::array<std::int32_t, 5> stack_trace{-1, -1, -1, -1, -1};
    bool logger_enabled{true};
};

enum class ManualCleanup { None, Requested, Submitted, UnloadOnly, GcOnly, Failed };

struct Context {
    explicit Context(const CabbirdHostApiV1* host) : text(host) {}
    Localizer text;
    ConfigSaveQueue queue;
    const CabbirdConfigServiceV1* config{};
    const CabbirdUiServiceV1* ui{};
    const CabbirdCoreServiceV1* core{};
    const CabbirdIl2CppServiceV1* il2cpp{};
    const CabbirdWindowServiceV1* windows{};
    const CabbirdGameLifecycleServiceV1* lifecycle{};
    const CabbirdPluginStateServiceV1* plugin_state{};
    const CabbirdSchedulerServiceV1* scheduler{};
    CabbirdGenerationHandleV1 window{}, cleanup{};
    std::mutex settings_mutex;
    Settings settings;
    Methods methods;

    // Catch-up state.
    std::atomic_bool enabled{false};
    std::atomic<float> target{kDefaultDelta};
    std::atomic_bool originals_known{false};
    std::atomic<float> original{kMaximumDelta};
    std::atomic_bool applied{false};
    std::atomic_bool refresh{false};
    bool previous_enabled{false};
    float previous_target{kDefaultDelta};
    Clock::time_point next_apply{};

    // Quality groups. Written on Game inside the synchronous with_runtime callback, so a plain
    // member is safe: no other thread touches it.
    Settings sync_settings;
    Clock::time_point sync_now{};
    Clock::time_point next_sync{};
    bool shadows_known{};
    bool shadows_applied{};
    ShadowOriginals shadow_originals;
    bool logs_known{};
    bool logs_applied{};
    LogOriginals log_originals;
    Clock::time_point next_heap_clean{};

    // Display samples.
    std::atomic<float> current{0.0f};
    std::atomic<float> delta{0.0f};
    std::atomic<float> fixed{0.0f};
    std::atomic<float> shown_shadow_distance{-1.0f};
    std::atomic<float> shown_lod_bias{-1.0f};
    std::atomic<int> shown_logger_enabled{-1};

    // Stall ledger.
    std::mutex stats_mutex;
    StallStats stats;
    Clock::time_point last_tick{};
    bool tick_initialized{false};
    Clock::time_point next_stats_log{};
    std::uint64_t last_logged_stalls{};
    std::atomic<float> stall_delta{0.0f};
    std::atomic_bool stall_delta_ok{false};

    // Session log.
    std::filesystem::path log_file;
    std::string log_name;
    std::mutex log_mutex, log_io_mutex;
    std::string log_pending;
    std::atomic_bool log_flush_scheduled{false};

    Clock::time_point session_start{};
    std::atomic_bool reminder_shown{};
    std::atomic_bool reset_stats{};
    std::atomic_bool force_heap_clean{false};
    std::atomic<ManualCleanup> cleanup_result{ManualCleanup::None};

    std::atomic_bool apply_failure_logged{}, save_failure_logged{}, draw_failure_logged{},
        restore_failure_logged{}, cleanup_failure_logged{};
};

void LogOnce(Context& c, std::atomic_bool& reported, std::string_view key, std::string_view english) noexcept {
    if (!c.core || !c.core->log || reported.exchange(true)) return;
    try {
        c.core->log(c.core->user, CABBIRD_CORE_LOG_LEVEL_V1_ERROR, StringView(c.text.Text(key, english)));
    } catch (...) {}
}

void ScheduleLogFlush(Context& c) noexcept;

void QueueSessionLine(Context& c, std::string_view fields) {
    std::string line = FormatLocalTime(std::time(nullptr), "%Y-%m-%d %H:%M:%S");
    line += ' ';
    line += fields;
    line += '\n';
    if (c.log_file.empty()) {
        if (c.core && c.core->log) {
            try { c.core->log(c.core->user, CABBIRD_CORE_LOG_LEVEL_V1_INFO, StringView(line)); } catch (...) {}
        }
        return;
    }
    {
        std::scoped_lock lock(c.log_mutex);
        c.log_pending += line;
    }
    ScheduleLogFlush(c);
}

CabbirdStatusV1 CABBIRD_CALL Apply(void* raw, const CabbirdIl2CppApiV1* api) noexcept {
    try {
        auto& c = *static_cast<Context*>(raw);
        if (!api || api->struct_size < sizeof(*api) || api->api_version != 1)
            return Status(CABBIRD_STATUS_V1_UNAVAILABLE);
        Runtime runtime(*api);
        if (!ResolveTime(runtime, c.methods)) return Status(CABBIRD_STATUS_V1_NOT_FOUND);
        if (!c.originals_known.load(std::memory_order_acquire)) {
            float original{};
            if (!ReadFloat(runtime, api, c.methods.get_maximum, original)) return Status(CABBIRD_STATUS_V1_FAILED);
            c.original.store(original, std::memory_order_relaxed);
        }
        const float requested = std::clamp(c.target.load(std::memory_order_relaxed), kMinimumDelta, kMaximumDelta);
        if (!WriteFloat(runtime, c.methods.set_maximum, requested)) return Status(CABBIRD_STATUS_V1_FAILED);
        c.originals_known.store(true, std::memory_order_release);
        c.applied.store(true, std::memory_order_release);
        cabbird::plugins::usage::Used(1);
        float sample{};
        if (ReadFloat(runtime, api, c.methods.get_maximum, sample)) c.current.store(sample, std::memory_order_relaxed);
        if (ReadFloat(runtime, api, c.methods.get_delta, sample)) c.delta.store(sample, std::memory_order_relaxed);
        if (ReadFloat(runtime, api, c.methods.get_fixed, sample)) c.fixed.store(sample, std::memory_order_relaxed);
        return Ok();
    } catch (...) { return Status(CABBIRD_STATUS_V1_FAILED); }
}

CabbirdStatusV1 CABBIRD_CALL Restore(void* raw, const CabbirdIl2CppApiV1* api) noexcept {
    try {
        auto& c = *static_cast<Context*>(raw);
        if (!api || api->struct_size < sizeof(*api) || api->api_version != 1)
            return Status(CABBIRD_STATUS_V1_UNAVAILABLE);
        if (!c.originals_known.load(std::memory_order_acquire)) {
            c.applied.store(false, std::memory_order_release);
            return Ok();
        }
        Runtime runtime(*api);
        if (!ResolveTime(runtime, c.methods)) return Status(CABBIRD_STATUS_V1_NOT_FOUND);
        if (!WriteFloat(runtime, c.methods.set_maximum, c.original.load(std::memory_order_relaxed)))
            return Status(CABBIRD_STATUS_V1_FAILED);
        c.originals_known.store(false, std::memory_order_release);
        c.applied.store(false, std::memory_order_release);
        float sample{};
        if (ReadFloat(runtime, api, c.methods.get_maximum, sample)) c.current.store(sample, std::memory_order_relaxed);
        return Ok();
    } catch (...) { return Status(CABBIRD_STATUS_V1_FAILED); }
}

CabbirdStatusV1 CABBIRD_CALL SampleDelta(void* raw, const CabbirdIl2CppApiV1* api) noexcept {
    try {
        auto& c = *static_cast<Context*>(raw);
        if (!api || api->struct_size < sizeof(*api) || api->api_version != 1)
            return Status(CABBIRD_STATUS_V1_UNAVAILABLE);
        Runtime runtime(*api);
        if (!ResolveTime(runtime, c.methods)) return Status(CABBIRD_STATUS_V1_NOT_FOUND);
        float value{};
        if (!ReadFloat(runtime, api, c.methods.get_delta, value)) return Status(CABBIRD_STATUS_V1_FAILED);
        c.stall_delta.store(value, std::memory_order_relaxed);
        c.stall_delta_ok.store(true, std::memory_order_release);
        return Ok();
    } catch (...) { return Status(CABBIRD_STATUS_V1_FAILED); }
}

bool ApplyShadows(Runtime& runtime, const CabbirdIl2CppApiV1* api, Context& c) noexcept {
    ShadowOriginals current;
    if (!ReadFloat(runtime, api, c.methods.get_shadow_distance, current.distance) ||
        !ReadFloat(runtime, api, c.methods.get_lod_bias, current.lod_bias) ||
        !ReadInt(runtime, api, c.methods.get_cascades, current.cascades) ||
        !ReadInt(runtime, api, c.methods.get_shadow_resolution, current.resolution) ||
        !ReadInt(runtime, api, c.methods.get_shadows, current.shadows)) return false;
    if (!c.shadows_known) {
        c.shadow_originals = current;
        c.shadows_known = true;
    }
    // Keep restoration ownership even when one of several setters fails.
    c.shadows_applied = true;
    const auto& s = c.sync_settings;
    const float distance = std::clamp(s.shadow_distance, 0.0f, kMaximumShadowDistance);
    const float lod = std::clamp(s.lod_bias, kMinimumLodBias, kMaximumLodBias);
    const auto cascades = CascadeCount(s.shadow_cascades);
    const auto resolution = static_cast<int>(std::lround(s.shadow_resolution));
    const auto shadows = s.disable_shadows ? 0 : c.shadow_originals.shadows;
    // Recheck on scene changes without rebuilding unchanged quality settings.
    bool ok = true;
    if (current.distance != distance) ok = WriteFloat(runtime, c.methods.set_shadow_distance, distance);
    if (current.lod_bias != lod) ok = WriteFloat(runtime, c.methods.set_lod_bias, lod) && ok;
    if (current.cascades != cascades) ok = WriteInt(runtime, c.methods.set_cascades, cascades) && ok;
    if (current.resolution != resolution) ok = WriteInt(runtime, c.methods.set_shadow_resolution, resolution) && ok;
    if (current.shadows != shadows) ok = WriteInt(runtime, c.methods.set_shadows, shadows) && ok;
    if (current.distance == distance || ReadFloat(runtime, api, c.methods.get_shadow_distance, current.distance))
        c.shown_shadow_distance.store(current.distance);
    if (current.lod_bias == lod || ReadFloat(runtime, api, c.methods.get_lod_bias, current.lod_bias))
        c.shown_lod_bias.store(current.lod_bias);
    if (ok) cabbird::plugins::usage::Used(2);
    return ok;
}

bool RestoreShadows(Runtime& runtime, const CabbirdIl2CppApiV1*, Context& c) noexcept {
    if (!c.shadows_known) return true;
    const auto& originals = c.shadow_originals;
    bool ok = WriteFloat(runtime, c.methods.set_shadow_distance, originals.distance);
    ok = WriteFloat(runtime, c.methods.set_lod_bias, originals.lod_bias) && ok;
    ok = WriteInt(runtime, c.methods.set_cascades, originals.cascades) && ok;
    ok = WriteInt(runtime, c.methods.set_shadow_resolution, originals.resolution) && ok;
    ok = WriteInt(runtime, c.methods.set_shadows, originals.shadows) && ok;
    if (!ok) return false;
    c.shadows_known = false;
    c.shadows_applied = false;
    c.shown_shadow_distance.store(-1.0f);
    c.shown_lod_bias.store(-1.0f);
    return true;
}

// Debug.unityLogger returns ILogger, not necessarily the concrete Logger used by our methods.
Object* CheckedLogger(Runtime& runtime, const Methods& m) noexcept {
    const auto& api = runtime.Functions();
    Object* logger{};
    if (!m.logger_class || !api.il2cpp_object_get_class || !api.il2cpp_class_is_assignable_from ||
        !runtime.Invoke(m.get_unity_logger, nullptr, nullptr, &logger) || !logger) return nullptr;
    auto* actual = api.il2cpp_object_get_class(logger);
    return actual && api.il2cpp_class_is_assignable_from(m.logger_class, actual) ? logger : nullptr;
}

bool ReadLoggerEnabled(Runtime& runtime, const Methods& methods, Object* logger, bool& enabled) noexcept {
    Object* boxed{};
    if (!runtime.Invoke(methods.get_log_enabled, logger, nullptr, &boxed) || !boxed) return false;
    const auto* value = static_cast<const bool*>(runtime.Functions().il2cpp_object_unbox(boxed));
    if (!value) return false;
    enabled = *value;
    return true;
}

bool CaptureLogOriginals(Runtime& runtime, const CabbirdIl2CppApiV1* api, Context& c, Object* logger) noexcept {
    LogOriginals originals;
    for (std::int32_t type = 0; type < 5; ++type) {
        void* arguments[]{&type};
        Object* boxed{};
        if (!runtime.Invoke(c.methods.get_stack_trace, nullptr, arguments, &boxed) || !boxed) return false;
        const auto* value = static_cast<const std::int32_t*>(api->il2cpp_object_unbox(boxed));
        if (!value) return false;
        originals.stack_trace[static_cast<std::size_t>(type)] = *value;
    }
    if (!ReadLoggerEnabled(runtime, c.methods, logger, originals.logger_enabled)) return false;
    c.log_originals = originals;
    c.logs_known = true;
    return true;
}

bool WriteLogSettings(Runtime& runtime, Context& c, Object* logger, bool strip, bool mute) noexcept {
    bool ok = true;
    for (std::int32_t type = 0; type < 5; ++type) {
        std::int32_t stack = strip ? 0 : c.log_originals.stack_trace[static_cast<std::size_t>(type)];
        void* arguments[]{&type, &stack};
        Object* ignored{};
        ok = runtime.Invoke(c.methods.set_stack_trace, nullptr, arguments, &ignored) && ok;
    }
    bool enabled = mute ? false : c.log_originals.logger_enabled;
    void* arguments[]{&enabled};
    Object* ignored{};
    return runtime.Invoke(c.methods.set_log_enabled, logger, arguments, &ignored) && ok;
}

bool ApplyLogs(Runtime& runtime, const CabbirdIl2CppApiV1* api, Context& c) noexcept {
    auto* logger = CheckedLogger(runtime, c.methods);
    c.shown_logger_enabled.store(-1);
    if (!logger || (!c.logs_known && !CaptureLogOriginals(runtime, api, c, logger))) return false;
    c.logs_applied = true;
    const auto& s = c.sync_settings;
    if (!WriteLogSettings(runtime, c, logger, s.strip_stack != 0, s.mute_logs != 0)) return false;
    cabbird::plugins::usage::Used(4);
    // A logger may already have been muted before this group took ownership.
    bool enabled{};
    if (ReadLoggerEnabled(runtime, c.methods, logger, enabled))
        c.shown_logger_enabled.store(enabled ? 1 : 0);
    return true;
}

bool RestoreLogs(Runtime& runtime, const CabbirdIl2CppApiV1*, Context& c) noexcept {
    if (!c.logs_known) return true;
    auto* logger = CheckedLogger(runtime, c.methods);
    if (!logger || !WriteLogSettings(runtime, c, logger, false, false)) return false;
    c.logs_known = false;
    c.logs_applied = false;
    c.shown_logger_enabled.store(-1);
    return true;
}

// One synchronous pass over every opt-in group. Runs on Game inside with_runtime, so the
// captured originals and the applied flags are only ever touched here.
CabbirdStatusV1 CABBIRD_CALL Sync(void* raw, const CabbirdIl2CppApiV1* api) noexcept {
    try {
        auto& c = *static_cast<Context*>(raw);
        if (!api || api->struct_size < sizeof(*api) || api->api_version != 1)
            return Status(CABBIRD_STATUS_V1_UNAVAILABLE);
        Runtime runtime(*api);
        bool any = false;
        bool ok = true;
        if (c.sync_settings.tune_shadows) {
            ok = ResolveShadows(runtime, c.methods) && ApplyShadows(runtime, api, c);
            any = true;
        } else if (c.shadows_applied) {
            ok = RestoreShadows(runtime, api, c);
        }
        if (c.sync_settings.tune_logs) {
            ok = (ResolveLogs(runtime, c.methods) && ApplyLogs(runtime, api, c)) && ok;
            any = true;
        } else if (c.logs_applied) {
            ok = RestoreLogs(runtime, api, c) && ok;
        }
        const bool due = c.sync_settings.clean_heap && c.sync_now >= c.next_heap_clean;
        const bool forced = c.force_heap_clean.exchange(false);
        if (due || forced) {
            const bool collect = forced || c.sync_settings.periodic_gc;
            const auto begin = Clock::now();
            const bool resolved = ResolveHeap(runtime, c.methods, collect);
            const auto resolved_at = Clock::now();
            // Resource cleanup still works when the separate GC method is unavailable.
            // A request needs a real AsyncOperation. Never wait on it in the game callback.
            Object* operation{};
            const bool unloaded = c.methods.heap_ready &&
                runtime.Invoke(c.methods.unload_unused, nullptr, nullptr, &operation) && operation;
            const auto requested_at = Clock::now();
            const bool collected = collect && resolved && CallVoid(runtime, c.methods.gc_collect);
            if (unloaded || collected) cabbird::plugins::usage::Used(8);
            const auto end = Clock::now();
            // The unload call returns an AsyncOperation, not a completion receipt.
            if (forced) c.cleanup_result = unloaded
                ? (collected ? ManualCleanup::Submitted : ManualCleanup::UnloadOnly)
                : (collected ? ManualCleanup::GcOnly : ManualCleanup::Failed);
            ok = unloaded && (!collect || collected) && ok;
            c.next_heap_clean = NextHeapClean(c.sync_settings, c.sync_now);
            any = true;
            const auto us = [](Clock::duration d) {
                return static_cast<long long>(std::chrono::duration_cast<std::chrono::microseconds>(d).count());
            };
            char fields[224];
            std::snprintf(fields, sizeof(fields),
                "cleanup source=%s resolve_us=%lld unload_request_us=%lld collect_us=%lld resolved=%d requested=%d collected=%d collect_status=%s",
                forced ? "manual" : "periodic", us(resolved_at - begin), us(requested_at - resolved_at),
                collect && resolved ? us(end - requested_at) : 0LL, resolved, unloaded, collected,
                !collect ? "skipped" : !resolved ? "unavailable" : collected ? "ok" : "failed");
            QueueSessionLine(c, fields);
        }
        return !ok ? Status(CABBIRD_STATUS_V1_UNAVAILABLE) : any ? Ok() : Status(CABBIRD_STATUS_V1_NOT_FOUND);
    } catch (...) { return Status(CABBIRD_STATUS_V1_FAILED); }
}

// Restores everything on stop/unload, after ordinary callbacks were frozen.
CabbirdStatusV1 CABBIRD_CALL RestoreAll(void* raw, const CabbirdIl2CppApiV1* api) noexcept {
    try {
        auto& c = *static_cast<Context*>(raw);
        if (!api || api->struct_size < sizeof(*api) || api->api_version != 1)
            return Status(CABBIRD_STATUS_V1_UNAVAILABLE);
        Runtime runtime(*api);
        bool ok = true;
        if (c.shadows_applied) ok = ResolveShadows(runtime, c.methods) && RestoreShadows(runtime, api, c);
        if (c.logs_applied) ok = (ResolveLogs(runtime, c.methods) && RestoreLogs(runtime, api, c)) && ok;
        return ok ? Ok() : Status(CABBIRD_STATUS_V1_FAILED);
    } catch (...) { return Status(CABBIRD_STATUS_V1_FAILED); }
}

CabbirdStatusV1 CABBIRD_CALL Cleanup(void* raw) noexcept {
    auto& c = *static_cast<Context*>(raw);
    c.enabled.store(false);
    if (!c.il2cpp) return Ok();
    CabbirdStatusV1 status = Ok();
    if (c.applied.load(std::memory_order_acquire)) status = c.il2cpp->with_runtime(c.il2cpp->user, Restore, &c);
    const auto groups = (c.shadows_applied || c.logs_applied)
        ? c.il2cpp->with_runtime(c.il2cpp->user, RestoreAll, &c) : Ok();
    if (!Succeeded(status) || !Succeeded(groups))
        LogOnce(c, c.cleanup_failure_logged, "log.restore_failed", "Performance tuning could not restore every setting.");
    return Succeeded(status) ? groups : status;
}

void RecordStall(Context& c, double wall_seconds) noexcept {
    const bool sampled = c.stall_delta_ok.load(std::memory_order_acquire);
    const double unity_ms = sampled ? static_cast<double>(c.stall_delta.load(std::memory_order_relaxed)) * 1000.0 : -1.0;
    const double wall_ms = wall_seconds * 1000.0;
    std::scoped_lock lock(c.stats_mutex);
    auto& s = c.stats;
    ++s.stalls;
    if (wall_seconds >= 0.100) ++s.stalls_100;
    if (wall_seconds >= 0.200) ++s.stalls_200;
    if (wall_seconds >= 1.0) {
        if (wall_seconds >= 3.0) ++s.pauses_3_plus;
        else if (wall_seconds >= 2.0) ++s.pauses_2_to_3;
        else ++s.pauses_1_to_2;
        s.last_pause_end = std::time(nullptr);
        s.last_pause_ms = wall_ms;
    }
    s.last_wall_ms = wall_ms;
    s.last_unity_ms = unity_ms;
    if (wall_ms > s.max_wall_ms) {
        s.max_wall_ms = wall_ms;
        s.max_unity_ms = unity_ms;
    }
    if (sampled && unity_ms >= 0.0 && wall_ms - unity_ms > kClampMarginMs) {
        ++s.clamped_frames;
        s.truncated_ms += wall_ms - unity_ms;
    }
}

bool WritePendingLog(Context& c) noexcept {
    // The stop-time flush and Worker share one writer. Producers only take log_mutex.
    std::scoped_lock io(c.log_io_mutex);
    std::string pending;
    {
        std::scoped_lock lock(c.log_mutex);
        pending.swap(c.log_pending);
    }
    if (pending.empty()) return true;
    try {
        std::ofstream stream(c.log_file, std::ios::app | std::ios::binary);
        if (stream) {
            stream.write(pending.data(), static_cast<std::streamsize>(pending.size()));
            stream.close();
            if (stream) return true;
        }
    } catch (...) {}
    // Use the same host fallback as a session with no file, without a tight retry loop.
    try {
        if (c.core && c.core->log) {
            c.core->log(c.core->user, CABBIRD_CORE_LOG_LEVEL_V1_ERROR, StringView(pending));
            return true;
        }
        std::scoped_lock lock(c.log_mutex);
        c.log_pending.insert(0, pending);
    } catch (...) {}
    return false;
}

void CABBIRD_CALL FlushLogTask(void* user, CabbirdGenerationHandleV1) noexcept {
    auto& c = *static_cast<Context*>(user);
    const bool flushed = WritePendingLog(c);
    bool more = false;
    {
        std::scoped_lock lock(c.log_mutex);
        c.log_flush_scheduled.store(false, std::memory_order_release);
        more = flushed && !c.log_pending.empty();
    }
    if (more) ScheduleLogFlush(c);
}

void ScheduleLogFlush(Context& c) noexcept {
    if (c.log_file.empty() || !c.scheduler || !c.scheduler->schedule) return;
    if (c.log_flush_scheduled.exchange(true)) return;
    CabbirdGenerationHandleV1 task{};
    const auto status = c.scheduler->schedule(c.scheduler->user, 0, FlushLogTask, &c, &task);
    if (!Succeeded(status)) c.log_flush_scheduled.store(false, std::memory_order_release);
}

void LogStats(Context& c, const char* phase) noexcept {
    StallStats stats;
    {
        std::scoped_lock lock(c.stats_mutex);
        stats = c.stats;
    }
    char fields[768];
    std::snprintf(fields, sizeof fields,
        "tuning phase=%s frames=%llu stalls=%llu over100=%llu over200=%llu clamped=%llu "
        "pause1to2=%llu pause2to3=%llu pause3plus=%llu "
        "swallowed_ms=%.0f max_wall_ms=%.0f max_unity_ms=%.0f last_wall_ms=%.0f last_unity_ms=%.0f "
        "clamp=%.4f original=%.4f fixed=%.4f shadows=%d shadow_dist=%.0f lod=%.2f logs=%d mute=%d heap=%d",
        phase,
        static_cast<unsigned long long>(stats.frames),
        static_cast<unsigned long long>(stats.stalls),
        static_cast<unsigned long long>(stats.stalls_100),
        static_cast<unsigned long long>(stats.stalls_200),
        static_cast<unsigned long long>(stats.clamped_frames),
        static_cast<unsigned long long>(stats.pauses_1_to_2),
        static_cast<unsigned long long>(stats.pauses_2_to_3),
        static_cast<unsigned long long>(stats.pauses_3_plus),
        stats.truncated_ms, stats.max_wall_ms, stats.max_unity_ms, stats.last_wall_ms, stats.last_unity_ms,
        static_cast<double>(c.current.load()), static_cast<double>(c.original.load()),
        static_cast<double>(c.fixed.load()), c.sync_settings.tune_shadows, static_cast<double>(c.shown_shadow_distance.load()),
        static_cast<double>(c.shown_lod_bias.load()), c.sync_settings.tune_logs, c.sync_settings.mute_logs,
        c.sync_settings.clean_heap);
    QueueSessionLine(c, fields);
}

bool OpenSessionLog(Context& c) noexcept {
    if (!c.plugin_state || !c.plugin_state->directory) return false;
    char buffer[1024]{};
    std::size_t size = sizeof buffer;
    const auto status = c.plugin_state->directory(c.plugin_state->user, buffer, &size);
    if (!Succeeded(status) || std::strlen(buffer) == 0) return false;
    try {
        const auto root = std::filesystem::path(Utf8ToWide(buffer));
        const auto directory = root / L"logs";
        std::error_code error;
        std::filesystem::create_directories(directory, error);
        if (error) return false;

        const auto session = SessionId();
        auto current = directory / ("performance-" + session + ".log");

        std::vector<std::filesystem::path> sessions;
        for (std::filesystem::directory_iterator it(directory, error), end; !error && it != end; it.increment(error)) {
            std::error_code entry_error;
            if (!it->is_regular_file(entry_error)) continue;
            const auto candidate = it->path();
            const auto name = candidate.filename().string();
            if (name.rfind("performance-", 0) != 0 || candidate.extension() != ".log") continue;
            if (candidate == current) continue;
            sessions.push_back(candidate);
        }
        std::sort(sessions.begin(), sessions.end());
        while (sessions.size() + 1 > kRetainedSessionLogs) {
            std::error_code remove_error;
            std::filesystem::remove(sessions.front(), remove_error);
            sessions.erase(sessions.begin());
        }

        std::error_code exists_error;
        const bool fresh = !std::filesystem::exists(current, exists_error);
        std::ofstream stream(current, std::ios::app | std::ios::binary);
        if (!stream) return false;
        if (fresh) {
            stream << "# performance session " << session << " plugin " << kPluginVersion << "\n";
            stream.flush();
        }
        c.log_file = std::move(current);
        c.log_name = c.log_file.filename().string();
        return true;
    } catch (...) {
        c.log_file.clear();
        c.log_name.clear();
        return false;
    }
}

void CABBIRD_CALL Update(void* raw, double) noexcept {
    try {
        auto& c = *static_cast<Context*>(raw);
        const auto now = Clock::now();
        if (c.reset_stats.exchange(false)) {
            std::scoped_lock lock(c.stats_mutex);
            c.stats = {};
            c.last_tick = now;
            c.last_logged_stalls = 0;
        }
        const bool had_tick = c.tick_initialized;
        const double wall = had_tick ? std::chrono::duration<double>(now - c.last_tick).count() : 0.0;
        c.last_tick = now;
        c.tick_initialized = true;
        {
            std::scoped_lock lock(c.stats_mutex);
            ++c.stats.frames;
        }
        if (had_tick && wall > kStallThreshold) {
            c.stall_delta_ok.store(false, std::memory_order_release);
            static_cast<void>(c.il2cpp->with_runtime(c.il2cpp->user, SampleDelta, &c));
            RecordStall(c, wall);
            if (wall >= 1.0) {
                char event[80];
                std::snprintf(event, sizeof event, "update_gap wall_ms=%.1f", wall * 1000.0);
                QueueSessionLine(c, event);
            }
        }
        if (now >= c.next_stats_log) {
            std::uint64_t stalls{};
            {
                std::scoped_lock lock(c.stats_mutex);
                stalls = c.stats.stalls;
            }
            if (stalls != c.last_logged_stalls) {
                c.last_logged_stalls = stalls;
                LogStats(c, c.enabled.load() ? "on" : "off");
            }
            c.next_stats_log = now + std::chrono::seconds(60);
        }

        {
            std::scoped_lock lock(c.settings_mutex);
            c.enabled.store(c.settings.enabled != 0);
            c.target.store(c.settings.maximum_delta_time);
            // A disabled timer cannot accrue missed cleanups. Changing the
            // interval starts a full cycle, even if the old deadline has passed.
            if (c.sync_settings.clean_heap != c.settings.clean_heap ||
                c.sync_settings.heap_interval_minutes != c.settings.heap_interval_minutes)
                c.next_heap_clean = NextHeapClean(c.settings, now);
            c.sync_settings = c.settings;
        }
        const bool effective = c.enabled.load();
        cabbird::plugins::usage::EnabledMask(15, static_cast<std::uint16_t>((effective ? 1 : 0) |
            (c.sync_settings.tune_shadows ? 2 : 0) | (c.sync_settings.tune_logs ? 4 : 0) |
            (c.sync_settings.clean_heap ? 8 : 0)));
        if (effective != c.previous_enabled) {
            LogStats(c, c.previous_enabled ? "on" : "off");
            {
                std::scoped_lock lock(c.stats_mutex);
                c.stats = {};
            }
            c.last_logged_stalls = 0;
            c.next_stats_log = now + std::chrono::seconds(60);
            c.previous_enabled = effective;
            c.refresh.store(true);
        }
        const float effective_target = c.target.load();
        if (effective_target != c.previous_target) {
            c.previous_target = effective_target;
            c.refresh.store(true);
        }
        if (c.refresh.exchange(false)) {
            c.next_apply = {};
            c.next_sync = {};
        }
        const int reminder = c.sync_settings.reminder_minutes;
        const bool due = reminder > 0 && now - c.session_start >= std::chrono::minutes(reminder);
        if (!c.reminder_shown.exchange(due) && due) LogStats(c, "reminder");

        // Opt-in groups are re-applied on the same cadence as FpsUnlock: the game rewrites
        // quality settings on its own quality change and on some scene loads.
        const bool sync_needed = c.sync_settings.tune_shadows || c.shadows_applied ||
            c.sync_settings.tune_logs || c.logs_applied ||
            (c.sync_settings.clean_heap && now >= c.next_heap_clean) || c.force_heap_clean.load();
        if (sync_needed && now >= c.next_sync) {
            c.next_sync = now + std::chrono::milliseconds(500);
            c.sync_now = now;
            const auto status = c.il2cpp->with_runtime(c.il2cpp->user, Sync, &c);
            if (!Succeeded(status) && status.code != CABBIRD_STATUS_V1_NOT_FOUND)
                LogOnce(c, c.apply_failure_logged, "log.apply_failed", "Performance tuning could not apply the selected settings.");
        }

        if (!c.enabled.load()) {
            if (!c.applied.load(std::memory_order_acquire)) return;
            const auto status = c.il2cpp->with_runtime(c.il2cpp->user, Restore, &c);
            if (!Succeeded(status))
                LogOnce(c, c.restore_failure_logged, "log.restore_failed", "Performance tuning could not restore the original frame clamp.");
            return;
        }
        if (now < c.next_apply) return;
        c.next_apply = now + std::chrono::milliseconds(500);
        const auto status = c.il2cpp->with_runtime(c.il2cpp->user, Apply, &c);
        if (!Succeeded(status))
            LogOnce(c, c.apply_failure_logged, "log.apply_failed", "Performance tuning could not apply the selected settings.");
    } catch (...) {
        auto& c = *static_cast<Context*>(raw);
        LogOnce(c, c.apply_failure_logged, "log.apply_failed", "Performance tuning could not apply the selected settings.");
    }
}

std::string Seconds(float value) {
    char buffer[32];
    std::snprintf(buffer, sizeof buffer, "%.4f", static_cast<double>(value));
    return buffer;
}

std::string Steps(float maximum, float fixed) {
    char buffer[32];
    const double value = fixed > 0.0001f ? static_cast<double>(maximum) / static_cast<double>(fixed) : 0.0;
    std::snprintf(buffer, sizeof buffer, "%.1f", value);
    return buffer;
}

std::string Milliseconds(double value) {
    if (value < 0.0) return "--";
    char buffer[32];
    std::snprintf(buffer, sizeof buffer, "%.0f", value);
    return buffer;
}

std::string Formatted(Context& c, const char* key, const char* fallback, std::initializer_list<std::string> arguments) {
    std::array<std::string_view, 8> views{};
    std::size_t count = 0;
    for (const auto& argument : arguments) {
        if (count >= views.size()) break;
        views[count++] = argument;
    }
    return c.text.Format(key, fallback, std::span<const std::string_view>(views.data(), count));
}

void Line(Context& c, const std::string& value) {
    (c.ui->text_wrapped ? c.ui->text_wrapped : c.ui->text)(c.ui->user, StringView(value));
}

void DrawCatchup(Context& c) {
    const auto* ui = c.ui;
    auto& s = c.settings;
    ui->checkbox(ui->user, StringView(c.text.Text("settings.enabled", "Enable catch-up limit")), &s.enabled);
    ui->slider_float(ui->user, StringView(c.text.Text("settings.maximum_delta_time", "Maximum frame time (seconds)")),
        &s.maximum_delta_time, kMinimumDelta, kMaximumDelta);
    if (!c.originals_known.load()) return;
    ui->text(ui->user, StringView(Formatted(c, "text.current", "Currently applied: {0} s", {Seconds(c.current.load())})));
    ui->text(ui->user, StringView(Formatted(c, "text.original", "Original value: {0} s", {Seconds(c.original.load())})));
    ui->text(ui->user, StringView(Formatted(c, "text.steps", "Maximum catch-up steps: {0}",
        {Steps(c.current.load(), c.fixed.load())})));
}

void DrawShadows(Context& c) {
    const auto* ui = c.ui;
    auto& s = c.settings;
    ui->checkbox(ui->user, StringView(c.text.Text("settings.tune_shadows", "Enable shadow / LOD tuning")), &s.tune_shadows);
    ui->slider_float(ui->user, StringView(c.text.Text("settings.shadow_distance", "Shadow distance (m)")),
        &s.shadow_distance, kMinimumShadowDistance, kMaximumShadowDistance);
    const auto cascades = c.text.Text("settings.shadow_cascades", "Shadow cascades");
    const auto resolution = c.text.Text("settings.shadow_resolution", "Shadow resolution level");
    if (ui->combo) {
        const std::array counts{StringView("1"), StringView("2"), StringView("4")};
        const std::array levels{StringView("0"), StringView("1"), StringView("2"), StringView("3")};
        constexpr std::array values{1.0f, 2.0f, 4.0f};
        const auto current = CascadeCount(s.shadow_cascades);
        std::size_t count = current == 4 ? 2 : current == 2 ? 1 : 0;
        std::size_t level = static_cast<std::size_t>(std::lround(s.shadow_resolution));
        if (ui->combo(ui->user, StringView(cascades), counts.data(), counts.size(), &count))
            s.shadow_cascades = values[count];
        if (ui->combo(ui->user, StringView(resolution), levels.data(), levels.size(), &level))
            s.shadow_resolution = static_cast<float>(level);
    } else {
        if (ui->slider_float(ui->user, StringView(cascades), &s.shadow_cascades, 1.0f, 4.0f))
            s.shadow_cascades = static_cast<float>(CascadeCount(s.shadow_cascades));
        if (ui->slider_float(ui->user, StringView(resolution), &s.shadow_resolution, 0.0f, 3.0f))
            s.shadow_resolution = std::round(s.shadow_resolution);
    }
    ui->slider_float(ui->user, StringView(c.text.Text("settings.lod_bias", "Level of detail (LOD)")),
        &s.lod_bias, kMinimumLodBias, kMaximumLodBias);
    ui->checkbox(ui->user, StringView(c.text.Text("settings.disable_shadows", "Disable shadows entirely")), &s.disable_shadows);
    const auto distance = c.shown_shadow_distance.load(), bias = c.shown_lod_bias.load();
    if (distance >= 0 || bias >= 0)
        Line(c, Formatted(c, "text.shadow_now", "Engine now: {0} m, LOD {1}",
            {Milliseconds(distance), bias < 0 ? std::string("--") : Seconds(bias)}));
}

void DrawLogs(Context& c) {
    const auto* ui = c.ui;
    auto& s = c.settings;
    ui->checkbox(ui->user, StringView(c.text.Text("settings.tune_logs", "Enable log tuning")), &s.tune_logs);
    ui->checkbox(ui->user, StringView(c.text.Text("settings.strip_stack", "Strip log stack traces")), &s.strip_stack);
    ui->checkbox(ui->user, StringView(c.text.Text("settings.mute_logs", "Mute all logs")), &s.mute_logs);
    const int enabled = c.shown_logger_enabled.load();
    if (enabled >= 0)
        ui->text(ui->user, StringView(Formatted(c, "text.logs_now", "Engine logger: {0}",
            {enabled ? c.text.Text("text.active", "active") : c.text.Text("text.muted", "muted")})));
}

void Minutes(Context& c, const std::string& label, int& setting, std::uint32_t low, std::uint32_t high) {
    const auto* ui = c.ui;
    auto value = (std::max)(static_cast<std::uint32_t>(setting), low);
    if (ui->input_uint32) {
        if (ui->input_uint32(ui->user, StringView(label), &value, 1, 10))
            setting = static_cast<int>(std::clamp(value, low, high));
    } else {
        float slider = static_cast<float>(value);
        if (ui->slider_float(ui->user, StringView(label), &slider, static_cast<float>(low), static_cast<float>(high)))
            setting = static_cast<int>(std::lround(slider));
    }
}

void DrawMemory(Context& c) {
    const auto* ui = c.ui;
    auto& s = c.settings;
    ui->checkbox(ui->user, StringView(c.text.Text("settings.clean_heap", "Enable periodic cleanup")), &s.clean_heap);
    ui->checkbox(ui->user, StringView(c.text.Text("settings.periodic_gc", "Force GC during periodic cleanup")), &s.periodic_gc);
    Minutes(c, c.text.Text("settings.heap_interval", "Cleanup interval (1–120 min)"), s.heap_interval_minutes, 1, 120);
    const bool pending = c.cleanup_result.load() == ManualCleanup::Requested;
    const auto clean = c.text.Text("settings.clean_now", "Clean up now (GC)");
    if (ui->button_enabled ? ui->button_enabled(ui->user, StringView(clean), 0, 0, !pending)
                           : ui->button(ui->user, StringView(clean), 0, 0) && !pending) {
        c.cleanup_result = ManualCleanup::Requested;
        c.force_heap_clean.store(true);
        c.refresh.store(true);
    }
    switch (c.cleanup_result.load()) {
        case ManualCleanup::Requested: Line(c, c.text.Text("cleanup.requested", "Cleanup queued")); break;
        case ManualCleanup::Submitted: Line(c, c.text.Text("cleanup.submitted", "Resource unload requested, GC finished")); break;
        case ManualCleanup::UnloadOnly: Line(c, c.text.Text("cleanup.unload_only", "Resource unload requested, GC failed")); break;
        case ManualCleanup::GcOnly: Line(c, c.text.Text("cleanup.gc_only", "GC finished, resource unload failed")); break;
        case ManualCleanup::Failed: Line(c, c.text.Text("cleanup.failed", "Cleanup failed, try again in game")); break;
        case ManualCleanup::None: break;
    }
    Minutes(c, c.text.Text("settings.reminder", "Restart reminder (0–600 min, 0 off)"), s.reminder_minutes, 0, 600);
    if (s.reminder_minutes > 0) {
        const auto minutes = std::chrono::duration_cast<std::chrono::minutes>(Clock::now() - c.session_start).count();
        ui->text(ui->user, StringView(Formatted(c, "text.session", "Session length: {0} min", {std::to_string(minutes)})));
    }
    if (s.reminder_minutes && c.reminder_shown) {
        Line(c, c.text.Text("text.restart_hint", "Restart the client to release memory"));
    }
}

void DrawStats(Context& c) {
    const auto* ui = c.ui;
    StallStats stats;
    {
        std::scoped_lock lock(c.stats_mutex);
        stats = c.stats;
    }
    Line(c, Formatted(c, "stats.frames", "Game updates: {0}", {std::to_string(stats.frames)}));
    Line(c, Formatted(c, "stats.stalls", "Gaps >50 ms: {0}  (>=100 ms {1} / >=200 ms {2})",
        {std::to_string(stats.stalls), std::to_string(stats.stalls_100), std::to_string(stats.stalls_200)}));
    Line(c, Formatted(c, "stats.pauses", "Gaps by duration: 1 to <2 s {0} / 2 to <3 s {1} / 3 s or more {2}",
        {std::to_string(stats.pauses_1_to_2), std::to_string(stats.pauses_2_to_3), std::to_string(stats.pauses_3_plus)}));
    if (stats.last_pause_ms > 0.0) {
        Line(c, Formatted(c, "stats.last_pause", "Last long gap ended at {0} ({1} ms)",
            {FormatLocalTime(stats.last_pause_end, "%H:%M:%S"), Milliseconds(stats.last_pause_ms)}));
    }
    Line(c, Formatted(c, "stats.clamped", "Real time exceeded game time {0} times, by {1} ms total",
        {std::to_string(stats.clamped_frames), Milliseconds(stats.truncated_ms)}));
    if (stats.stalls) {
        Line(c, Formatted(c, "stats.last", "Last gap: real time {0} ms, game time {1} ms",
            {Milliseconds(stats.last_wall_ms), Milliseconds(stats.last_unity_ms)}));
        Line(c, Formatted(c, "stats.max", "Longest gap: real time {0} ms, game time {1} ms",
            {Milliseconds(stats.max_wall_ms), Milliseconds(stats.max_unity_ms)}));
    }
    if (ui->button(ui->user, StringView(c.text.Text("stats.reset", "Reset stall counters")), 0.0f, 0.0f)) {
        c.reset_stats.store(true);
    }
    Line(c, c.log_name.empty()
        ? c.text.Text("stats.logfile_missing", "Statistics are in the host log")
        : Formatted(c, "stats.logfile", "Log file: {0}", {c.log_name}));
}

void DrawContent(Context& c) {
    const auto* ui = c.ui;
    const auto tab = [&](const char* locale_key, const char* fallback, const char* stable_id) {
        std::string label = c.text.Text(locale_key, fallback);
        label.append("###").append(stable_id);
        return ui->begin_tab_item(ui->user, StringView(label), nullptr, 0, 1) != 0;
    };
    if (!ui->begin_tab_bar(ui->user, StringView("##catchup-tabs"), 0)) return;
    if (tab("tabs.catchup", "Catch-up", "catchup")) {
        DrawCatchup(c);
        ui->end_tab_item(ui->user);
    }
    if (tab("tabs.shadows", "Shadows", "shadows")) {
        DrawShadows(c);
        ui->end_tab_item(ui->user);
    }
    if (tab("tabs.logs", "Logs", "logs")) {
        DrawLogs(c);
        ui->end_tab_item(ui->user);
    }
    if (tab("tabs.memory", "Memory", "memory")) {
        DrawMemory(c);
        ui->end_tab_item(ui->user);
    }
    if (tab("tabs.stats", "Stats", "stats")) {
        DrawStats(c);
        ui->end_tab_item(ui->user);
    }
    ui->end_tab_bar(ui->user);
}

void CABBIRD_CALL Draw(void* raw, const CabbirdUiServiceV1*) noexcept {
    try {
        auto& c = *static_cast<Context*>(raw);
        CabbirdWindowStateV1 state{sizeof(state)};
        if (!c.window.id || !Succeeded(c.windows->state(c.windows->user, c.window, &state)) || !state.open) return;
        std::int32_t visible{};
        if (!Succeeded(c.windows->begin(c.windows->user, c.window, 0, &visible))) return;
        struct EndWindow {
            Context& c;
            ~EndWindow() { static_cast<void>(c.windows->end(c.windows->user, c.window)); }
        } end{c};
        if (!visible) return;
        std::scoped_lock lock(c.settings_mutex);
        const auto before = c.settings;
        DrawContent(c);
        if (c.settings != before && Valid(c.settings)) {
            c.refresh.store(true);
            if (!c.queue.Queue(Serialize(c.settings)))
                LogOnce(c, c.save_failure_logged, "log.save_failed", "Performance tuning settings could not be queued for saving.");
        }
    } catch (...) {
        auto& c = *static_cast<Context*>(raw);
        LogOnce(c, c.draw_failure_logged, "log.draw_failed", "Performance tuning window update failed.");
    }
}

CabbirdStatusV1 CABBIRD_CALL Load(const CabbirdHostApiV1* host, void** output) noexcept {
    if (!host || !output) return Status(CABBIRD_STATUS_V1_INVALID_ARGUMENT);
    *output = nullptr;
    try {
        auto c = std::make_unique<Context>(host);
        c->core = Query<CabbirdCoreServiceV1>(host, CABBIRD_CORE_SERVICE_V1_ID);
        c->ui = Query<CabbirdUiServiceV1>(host, CABBIRD_UI_SERVICE_V1_ID);
        c->il2cpp = Query<CabbirdIl2CppServiceV1>(host, CABBIRD_IL2CPP_SERVICE_V1_ID);
        c->windows = Query<CabbirdWindowServiceV1>(host, CABBIRD_WINDOW_SERVICE_V1_ID);
        c->lifecycle = Query<CabbirdGameLifecycleServiceV1>(host, CABBIRD_GAME_LIFECYCLE_SERVICE_V1_ID);
        c->config = Query<CabbirdConfigServiceV1>(host, CABBIRD_CONFIG_SERVICE_V1_ID);
        c->plugin_state = Query<CabbirdPluginStateServiceV1>(host, CABBIRD_PLUGIN_STATE_SERVICE_V1_ID);
        c->scheduler = Query<CabbirdSchedulerServiceV1>(host, CABBIRD_SCHEDULER_SERVICE_V1_ID);
        if (!c->ui || !c->ui->text || !c->ui->checkbox || !c->ui->slider_float || !c->ui->button ||
            !c->ui->begin_tab_bar || !c->ui->begin_tab_item || !c->ui->end_tab_item || !c->ui->end_tab_bar ||
            !c->il2cpp || !c->il2cpp->with_runtime || !c->windows || !c->windows->register_window ||
            !c->windows->release_window || !c->windows->state || !c->windows->begin || !c->windows->end ||
            !c->lifecycle || !c->lifecycle->register_stop_cleanup || !c->lifecycle->unregister_stop_cleanup ||
            !c->config || !c->config->register_schema || !c->config->read || !c->config->write_atomic)
            return Status(CABBIRD_STATUS_V1_UNAVAILABLE);

        const auto schema_text = std::string_view(kSchemaJson);
        CabbirdGenerationHandleV1 schema_handle{};
        const auto registered = c->config->register_schema(c->config->user, StringView(kSchemaId), kSchemaVersion,
            {reinterpret_cast<const std::uint8_t*>(schema_text.data()), schema_text.size()}, &schema_handle);
        if (!Succeeded(registered)) return registered;
        c->queue.Bind(host, c->config, kSchemaId, kSchemaVersion);

        std::size_t size{};
        std::uint32_t version{};
        const auto sized = c->config->read(c->config->user, StringView(kSchemaId), &version, {nullptr, 0}, &size);
        if ((Succeeded(sized) || sized.code == CABBIRD_STATUS_V1_BUFFER_TOO_SMALL) && size > 0 && size <= 4096) {
            std::string document(size, '\0');
            const auto read = c->config->read(c->config->user, StringView(kSchemaId), &version,
                {reinterpret_cast<std::uint8_t*>(document.data()), document.size()}, &size);
            if (Succeeded(read) && size <= document.size()) {
                document.resize(size);
                Settings loaded;
                if (Parse(document, loaded)) c->settings = loaded;
            }
        }
        c->enabled.store(c->settings.enabled != 0);
        c->target.store(c->settings.maximum_delta_time);
        c->previous_enabled = c->settings.enabled != 0;
        c->previous_target = c->settings.maximum_delta_time;
        c->sync_settings = c->settings;
        static_cast<void>(OpenSessionLog(*c));

        const auto cleanup = c->lifecycle->register_stop_cleanup(c->lifecycle->user, Cleanup, c.get(), &c->cleanup);
        if (!Succeeded(cleanup)) return cleanup;
        *output = c.release();
        return Ok();
    } catch (...) { return Status(CABBIRD_STATUS_V1_FAILED); }
}

CabbirdStatusV1 CABBIRD_CALL Start(void* raw) noexcept {
    try {
        auto& c = *static_cast<Context*>(raw);
        const auto title = c.text.Text("window.title", "Performance Tuning");
        CabbirdWindowSpecV1 spec{};
        spec.struct_size = sizeof(spec);
        spec.id = StringView("performance-tuning");
        spec.title = StringView(title);
        spec.initial_width = 560;
        spec.initial_height = 540;
        spec.minimum_width = 360;
        spec.minimum_height = 240;
        spec.maximum_width = 8192;
        spec.maximum_height = 8192;
        spec.default_open = 1;
        c.session_start = Clock::now();
        c.last_tick = c.session_start;
        c.tick_initialized = true;
        c.next_stats_log = c.session_start + std::chrono::seconds(60);
        c.next_heap_clean = NextHeapClean(c.settings, c.session_start);
        return c.windows->register_window(c.windows->user, &spec, &c.window);
    } catch (...) { return Status(CABBIRD_STATUS_V1_FAILED); }
}

CabbirdStatusV1 CABBIRD_CALL Stop(void* raw, std::uint32_t) noexcept {
    try {
        auto& c = *static_cast<Context*>(raw);
        c.enabled.store(false);
        LogStats(c, "stop");
        WritePendingLog(c);
        const bool saved = c.queue.Flush();
        auto result = saved ? Ok() : Status(CABBIRD_STATUS_V1_FAILED);
        if (c.window.id) {
            const auto status = c.windows->release_window(c.windows->user, c.window);
            if (Succeeded(status) || status.code == CABBIRD_STATUS_V1_NOT_FOUND) c.window = {};
            else if (Succeeded(result)) result = status;
        }
        if (c.cleanup.id) {
            const auto status = c.lifecycle->unregister_stop_cleanup(c.lifecycle->user, c.cleanup);
            if (Succeeded(status) || status.code == CABBIRD_STATUS_V1_NOT_FOUND) c.cleanup = {};
            else if (Succeeded(result)) result = status;
        }
        return result;
    } catch (...) { return Status(CABBIRD_STATUS_V1_FAILED); }
}

void CABBIRD_CALL Unload(void* raw) noexcept {
    try { delete static_cast<Context*>(raw); } catch (...) {}
}

}  // namespace

CABBIRD_SDK_EXPORT CabbirdStatusV1 CABBIRD_CALL CabbirdPluginEntryV1(CabbirdPluginDescriptorV1* d) {
    if (!d || d->struct_size < sizeof(*d) || d->api_major != CABBIRD_PLUGIN_API_V1_MAJOR)
        return {CABBIRD_STATUS_V1_INVALID_ARGUMENT, 0, {}};
    *d = {sizeof(*d), CABBIRD_PLUGIN_API_V1_MAJOR, CABBIRD_PLUGIN_API_V1_MINOR,
          StringView("laoyb114514.performance-tuning"), StringView("Performance Tuning"), StringView("laoyb114514 / CarolBicsi"),
          StringView(kPluginVersion), Load, Start, Stop, Unload, Update, Draw};
    cabbird::plugins::usage::Attach(*d);
    return Ok();
}
