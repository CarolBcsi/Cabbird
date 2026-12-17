// SPDX-License-Identifier: AGPL-3.0-only
// Easy Rotation by Cabbird / Compeador (Cabbird PR #155).
// Native port by CarolBicsi. Follow-ups require the player's normal-attack
// input; the optional evade path responds to the game's own attack warning.
#include "cabbird/plugin_support/automation.hpp"
#include "cabbird/plugin_support/native_runtime.hpp"
#include "defense.hpp"
#include "rotation.hpp"

#include <array>
#include <atomic>
#include <chrono>
#include <cmath>
#include <mutex>

namespace {
using namespace cabbird::sdk;
using namespace cabbird::plugins;
using cabbird::plugins::automation::WindowFrame;
namespace n = cabbird::plugins::native;
using Method = const n::MethodInfo*;
using Clock = std::chrono::steady_clock;
using easy_rotation::Snapshot;

constexpr auto kNamespace = "Lens.Gameplay.Modules.BigWorld.";
constexpr auto kInt = "System.Int32";
constexpr auto kBool = "System.Boolean";
constexpr auto kSkill = "Lens.Gameplay.Modules.BigWorld.SkillProperty.Skill";
constexpr auto kPlayer = "Lens.Gameplay.Modules.BigWorld.SkillPlayer";
constexpr auto kHandle = "Lens.Gameplay.Modules.BigWorld.EntityHandle";

struct Settings { bool faranta{}, autoEvade{}, logging{}; };

// Metadata is retained by the game domain. A handle, receiver or boxed result
// is always local to one update. The nested skill class comes from GetSkill's
// checked return type, avoiding a scan of nested types when combat begins.
struct Bindings {
    Method controlled{}, valid{}, entity{}, configId{}, entityId{}, property{}, sync{};
    n::FieldInfo* data{};
    Method attack{}, current{}, group{}, nextId{}, nextIndex{}, skill{}, player{}, sub{};
    Method frame{}, follow{};
    explicit Bindings(n::Runtime& r) {
        const auto type = [&](std::string_view name) { return r.Class(std::string(kNamespace).append(name)); };
        controlled = r.Method(type("EntityManager"), "get_ControllingHeroEntity", kHandle, {}, true);
        valid = r.Method(kHandle, "IsValid", kBool);
        entity = r.Method(kHandle, "get_entity", "Lens.Gameplay.Modules.BigWorld.Entity");
        data = r.Field(type("Entity"), "data", "Lens.Gameplay.Modules.BigWorld.BaseData");
        auto* base = type("BaseData");
        configId = r.Method(base, "get_configId", kInt);
        entityId = r.Method(base, "get_entityId", kInt);
        auto* alive = type("AliveData");
        property = r.Method(alive, "get_skillProperty", "Lens.Gameplay.Modules.BigWorld.SkillProperty");
        sync = r.Method(alive, "get_skillSyncInfo", "Lens.Gameplay.Modules.BigWorld.SkillSyncInfo");
        auto* prop = type("SkillProperty");
        attack = r.Method(prop, "get_attackSkillId", kInt);
        skill = r.Method(prop, "GetSkill", kSkill, {kInt, kBool});
        auto* skillType = r.Api().il2cpp_class_from_type(r.Api().v1.il2cpp_method_get_return_type(skill));
        n::Require(skillType, "Skill class unavailable");
        player = r.Method(skillType, "get_skillPlayer", kPlayer);
        sub = r.Method(kPlayer, "get_currentSubSkillIndex", kInt);
        auto* info = type("SkillSyncInfo");
        current = r.Method(info, "get_curSkillId", kInt);
        group = r.Method(info, "get_nextContinuousAttackGroupId", kInt);
        nextId = r.Method(info, "get_nextSkillId", kInt);
        nextIndex = r.Method(info, "get_nextSkillIndex", kInt);
        frame = r.Method("UnityEngine.Time", "get_frameCount", kInt, {}, true);
        follow = r.Method(type("SkillUtility"), "CastNextSkill", "System.Void", {kHandle, kInt, kInt}, true);
    }
};

constexpr std::array kTraceNames{"hero", "entity", "attackSkill", "lastNormal", "nextSlot",
    "slotSkill", "slotIndex", "slotSub", "cur", "curSlot", "curSub", "last", "state",
    "cont", "contGroup", "contIndex", "nextId", "nextIndex"};
using TraceValues = std::array<std::int64_t, kTraceNames.size()>;
struct Trace {
    Method lastNormal{}, nextSlot{}, bySlot{}, id{}, skillIndex{}, curSlot{}, last{}, state{};
    Method continuous{}, groupIndex{}, skillFrame{}, time{};
    int attackSlot{};
    std::optional<TraceValues> previous;
    explicit Trace(n::Runtime& r, const Bindings& b) {
        auto* prop = r.Class("Lens.Gameplay.Modules.BigWorld.SkillProperty");
        lastNormal = r.Method(prop, "get_lastCastNormalAttackId", kInt);
        nextSlot = r.Method(prop, "get_nextSkillSlot", kInt);
        bySlot = r.Method(prop, "GetSkillBySlot", kSkill, {kInt});
        id = r.Method(r.Api().il2cpp_method_get_class(b.player), "get_id", kInt);
        skillIndex = r.Method(kPlayer, "get_skillIndex", kInt);
        auto* sync = r.Class("Lens.Gameplay.Modules.BigWorld.SkillSyncInfo");
        curSlot = r.Method(sync, "get_curSkillSlot", kInt);
        last = r.Method(sync, "get_lastSkillId", kInt);
        state = r.Method(sync, "get_skillState", "Lens.Gameplay.Modules.BigWorld.ESkillStateType");
        continuous = r.Method(sync, "get_inContinuousAttack", kBool);
        groupIndex = r.Method(sync, "get_nextContinuousAttackGroupIndex", kInt);
        skillFrame = r.Method(sync, "get_curFrame", kInt);
        time = r.Method("UnityEngine.Time", "get_time", "System.Single", {}, true);
        attackSlot = r.Enum("Lens.Gameplay.Modules.BigWorld.ESkillSlotType", "Attack");
    }
};

struct EvadeBindings {
    Method area{}, witchTime{}, gameTime{}, bySlot{}, skillId{}, curSlot{};
    int evadeSlot{}, blockSlot{}, skill1{}, skill2{}, ultimate{};

    explicit EvadeBindings(n::Runtime& r, const Bindings& b) {
        auto* base = r.Class("Lens.Gameplay.Modules.BigWorld.BaseData");
        area = r.Method(base, "get_IsInWitchTimeArea", kBool);
        witchTime = r.Method(base, "get_InWitchTime", kBool);
        gameTime = r.Method("UnityEngine.Time", "get_timeAsDouble", "System.Double", {}, true);
        auto* prop = r.Class("Lens.Gameplay.Modules.BigWorld.SkillProperty");
        bySlot = r.Method(prop, "GetSkillBySlot", kSkill, {kInt});
        skillId = r.Method(r.Api().il2cpp_method_get_class(b.player), "get_id", kInt);
        curSlot = r.Method("Lens.Gameplay.Modules.BigWorld.SkillSyncInfo", "get_curSkillSlot", kInt);
        constexpr auto slotType = "Lens.Gameplay.Modules.BigWorld.ESkillSlotType";
        evadeSlot = r.Enum(slotType, "Evade");
        blockSlot = r.Enum(slotType, "Countermeasures");
        skill1 = r.Enum(slotType, "Skill1");
        skill2 = r.Enum(slotType, "Skill2");
        ultimate = r.Enum(slotType, "UltraSkill");
    }
};

struct Context {
    explicit Context(const CabbirdHostApiV1* host) : text(host) {}
    Localizer text;
    ConfigStore config;
    const CabbirdCoreServiceV1* core{};
    const CabbirdIl2CppServiceV2* il2cpp{};
    const CabbirdWindowServiceV1* windows{};
    CabbirdGenerationHandleV1 window{};
    n::Cache metadata;
    std::optional<Bindings> bindings;
    std::optional<Trace> trace;
    std::optional<EvadeBindings> evadeBindings;
    easy_rotation::Rotation rotation;
    easy_rotation::EvadePolicy evadePolicy;
    Clock::time_point retry{};
    std::string lastFailure;
    std::atomic_bool running{}, developer{}, failed{};
    std::mutex mutex;
    Settings settings;
};

void Log(Context& c, std::uint32_t level, std::string_view message) noexcept {
    try {
        c.core->log(c.core->user, level, StringView(std::string("EasyRotation: ").append(message)));
    } catch (...) {}
}

void ResetSequence(Context& c) {
    c.rotation.Reset();
    c.evadePolicy.Reset();
    if (c.trace && c.trace->previous) {
        Log(c, CABBIRD_CORE_LOG_LEVEL_V1_INFO, "controlled hero lost");
        c.trace->previous.reset();
    }
}

int Number(n::Runtime& r, n::Object* source, Method method) {
    return r.Value<std::int32_t>(r.Invoke(method, source));
}

void TraceChanges(Context& c, n::Runtime& r, n::Object* prop, n::Object* info, const Snapshot& s) {
    const auto& b = *c.bindings;
    if (!c.trace) c.trace.emplace(r, b);
    auto& t = *c.trace;
    auto* slot = r.Invoke(t.bySlot, prop, {&t.attackSlot});
    auto* player = slot ? r.Invoke(b.player, slot) : nullptr;
    const TraceValues values{s.hero, static_cast<std::int64_t>(s.entity), s.attackSkill,
        Number(r, prop, t.lastNormal), Number(r, prop, t.nextSlot), slot ? Number(r, slot, t.id) : -1,
        player ? Number(r, player, t.skillIndex) : -1, player ? Number(r, player, b.sub) : -1,
        s.cur, Number(r, info, t.curSlot), s.curSub, Number(r, info, t.last), Number(r, info, t.state),
        r.Value<bool>(r.Invoke(t.continuous, info)), s.contGroup, Number(r, info, t.groupIndex), s.nextId, s.nextIndex};
    if (t.previous && *t.previous == values) return;
    auto line = "f=" + std::to_string(s.frame) + " t=" + std::to_string(r.Value<float>(r.Invoke(t.time))) +
        " skillFrame=" + std::to_string(Number(r, info, t.skillFrame));
    const bool same = t.previous && (*t.previous)[1] == values[1];
    for (std::size_t i = 0; i != values.size(); ++i) {
        if (same && (*t.previous)[i] == values[i]) continue;
        line.append(" ").append(kTraceNames[i]).append("=");
        if (same) line.append(std::to_string((*t.previous)[i])).append("->");
        line.append(std::to_string(values[i]));
    }
    t.previous = values;
    Log(c, CABBIRD_CORE_LOG_LEVEL_V1_INFO, line);
}

void Sample(Context& c, n::Runtime& r, const Settings& settings) {
    if (!c.bindings) c.bindings.emplace(r);
    const auto& b = *c.bindings;
    auto* handle = r.Invoke(b.controlled);
    if (!handle || !r.Value<bool>(r.Invoke(b.valid, handle))) return ResetSequence(c);
    auto* entity = r.Invoke(b.entity, handle);
    auto* data = entity ? r.Read<n::Object*>(entity, b.data) : nullptr;
    if (!data) return ResetSequence(c);
    Snapshot s;
    s.hero = Number(r, data, b.configId);
    if (!settings.logging && !settings.autoEvade && s.hero != easy_rotation::kFarantaHero) return ResetSequence(c);
    auto* prop = r.Invoke(b.property, data);
    auto* info = r.Invoke(b.sync, data);
    if (!prop || !info) return ResetSequence(c);
    s.entity = static_cast<std::uint32_t>(Number(r, data, b.entityId));
    s.frame = Number(r, nullptr, b.frame);
    s.attackSkill = Number(r, prop, b.attack);
    s.cur = Number(r, info, b.current);
    s.contGroup = Number(r, info, b.group);
    s.nextId = Number(r, info, b.nextId);
    s.nextIndex = Number(r, info, b.nextIndex);
    if (s.cur > 0 && (s.cur == easy_rotation::kFollowUpSkill || settings.logging)) {
        bool ignoreMapped = false;
        auto* current = r.Invoke(b.skill, prop, {&s.cur, &ignoreMapped});
        auto* player = current ? r.Invoke(b.player, current) : nullptr;
        if (player) s.curSub = Number(r, player, b.sub);
    }
    if (settings.logging) TraceChanges(c, r, prop, info, s);
    auto hit = c.rotation.Tick(s, settings.faranta);
    if (settings.logging) {
        using Confirmation = easy_rotation::Rotation::Confirmation;
        const auto result = c.rotation.LastConfirmation();
        if (result != Confirmation::None)
            Log(c, CABBIRD_CORE_LOG_LEVEL_V1_INFO, "f=" + std::to_string(s.frame) +
                (result == Confirmation::Started ? " follow-up started" : " follow-up timed out") +
                " skill=" + std::to_string(s.cur) + " index=" + std::to_string(s.curSub));
    }
    if (hit) {
        r.Invoke(b.follow, nullptr, {handle, &hit->id, &hit->index});
        c.rotation.Requested(*hit, s.frame);
        if (settings.logging)
            Log(c, CABBIRD_CORE_LOG_LEVEL_V1_INFO, "f=" + std::to_string(s.frame) +
                " follow-up requested skill=" + std::to_string(hit->id) + " index=" + std::to_string(hit->index));
    }
    if (!settings.autoEvade) {
        c.evadePolicy.Reset();
        return;
    }
    if (!c.evadeBindings) c.evadeBindings.emplace(r, b);
    const auto& d = *c.evadeBindings;
    const int slot = Number(r, info, d.curSlot);
    const double gameTime = r.Value<double>(r.Invoke(d.gameTime));
    const easy_rotation::EvadeSample sample{s.entity,
        static_cast<std::int64_t>(std::floor(gameTime * 60.0)),
        r.Value<bool>(r.Invoke(d.area, data)), r.Value<bool>(r.Invoke(d.witchTime, data)),
        s.cur > 0 && (slot == d.skill1 || slot == d.skill2 || slot == d.ultimate || slot == d.blockSlot),
        s.cur > 0 && slot == d.evadeSlot};
    if (!c.evadePolicy.ShouldCast(sample)) return;
    int evadeSlot = d.evadeSlot;
    auto* evadeSkill = r.Invoke(d.bySlot, prop, {&evadeSlot});
    if (!evadeSkill) return;
    int skillId = Number(r, evadeSkill, d.skillId);
    if (skillId <= 0) return;
    int index{};
    r.Invoke(b.follow, nullptr, {handle, &skillId, &index});
    c.evadePolicy.Requested(sample.tick);
    if (settings.logging)
        Log(c, CABBIRD_CORE_LOG_LEVEL_V1_INFO, "t=" + std::to_string(sample.tick) +
            " auto evade requested skill=" + std::to_string(skillId));
}

struct Tick { Context& context; Settings settings; };

CabbirdStatusV1 CABBIRD_CALL GameWork(void* raw, const CabbirdIl2CppApiV2* api) noexcept {
    auto& tick = *static_cast<Tick*>(raw);
    auto& c = tick.context;
    try {
        n::Require(api, "Game runtime unavailable");
        n::Runtime r(*api, &c.metadata);
        Sample(c, r, tick.settings);
        c.failed.store(false);
        c.lastFailure.clear();
        return Ok();
    } catch (const std::exception& e) {
        try {
            if (c.lastFailure != e.what()) {
                Log(c, CABBIRD_CORE_LOG_LEVEL_V1_WARNING, e.what());
                c.lastFailure = e.what();
            }
        } catch (...) {}
    } catch (...) { Log(c, CABBIRD_CORE_LOG_LEVEL_V1_WARNING, "skill state unavailable"); }
    ResetSequence(c);
    c.failed.store(true);
    c.retry = Clock::now() + std::chrono::seconds(5);
    return Status(CABBIRD_STATUS_V1_UNAVAILABLE);
}

void CABBIRD_CALL Update(void* raw, double) noexcept {
    auto& c = *static_cast<Context*>(raw);
    try {
        Settings settings;
        { std::scoped_lock lock(c.mutex); settings = c.settings; }
        settings.logging = settings.logging && c.developer.load();
        if (!settings.logging) c.trace.reset();
        if (!c.running.load() || (!settings.faranta && !settings.autoEvade && !settings.logging)) {
            ResetSequence(c);
            c.failed.store(false);
            c.retry = {};
            return;
        }
        if (Clock::now() < c.retry) return;
        Tick tick{c, settings};
        const auto result = c.il2cpp->with_runtime_v2(c.il2cpp->user, GameWork, &tick);
        if (!Succeeded(result)) ResetSequence(c);
    } catch (...) {
        ResetSequence(c);
        Log(c, CABBIRD_CORE_LOG_LEVEL_V1_WARNING, "update failed");
    }
}

void CABBIRD_CALL Draw(void* raw, const CabbirdUiServiceV1* ui) noexcept {
    auto& c = *static_cast<Context*>(raw);
    try {
        if (!ui || ui->struct_size < sizeof(*ui) || !ui->checkbox || !ui->text) return;
        const bool developer = ui->developer_mode_enabled && ui->developer_mode_enabled(ui->user) != 0;
        c.developer.store(developer);
        const WindowFrame frame(c.windows, c.window);
        if (!frame) return;
        Settings settings;
        { std::scoped_lock lock(c.mutex); settings = c.settings; }
        bool changed = false;
        int faranta = settings.faranta ? 1 : 0, autoEvade = settings.autoEvade ? 1 : 0;
        int logging = settings.logging ? 1 : 0;
        if (ui->checkbox(ui->user, StringView(c.text.Text("toggle.faranta", "Faranta - Normal attacks always follow up")),
                &faranta)) {
            settings.faranta = faranta != 0;
            changed = true;
        }
        if (ui->checkbox(ui->user, StringView(c.text.Text("toggle.auto-evade", "Auto evade on perfect-evade warning")),
                &autoEvade)) {
            settings.autoEvade = autoEvade != 0;
            changed = true;
        }
        if (developer && ui->checkbox(ui->user, StringView(c.text.Text("toggle.logging", "Log skill state")), &logging)) {
            settings.logging = logging != 0;
            changed = true;
        }
        if (c.failed.load()) ui->text(ui->user, StringView(c.text.Text("error.native", "Skill data unavailable, check the log")));
        if (changed) {
            std::scoped_lock lock(c.mutex);
            c.settings = settings;
            c.config.Queue(Json{{"faranta", settings.faranta}, {"autoEvade", settings.autoEvade},
                {"logging", settings.logging}});
        }
    } catch (...) { Log(c, CABBIRD_CORE_LOG_LEVEL_V1_WARNING, "draw failed"); }
}

CabbirdStatusV1 CABBIRD_CALL Load(const CabbirdHostApiV1* host, void** output) noexcept {
    if (!host || !output) return Status(CABBIRD_STATUS_V1_INVALID_ARGUMENT);
    *output = nullptr;
    try {
        auto c = std::make_unique<Context>(host);
        c->core = Query<CabbirdCoreServiceV1>(host, CABBIRD_CORE_SERVICE_V1_ID);
        const auto api = Host(host).Query<CabbirdIl2CppServiceV2>(CABBIRD_IL2CPP_SERVICE_V2_ID, 2);
        c->il2cpp = api && api->struct_size >= sizeof(*api.get()) ? api.get() : nullptr;
        c->windows = Query<CabbirdWindowServiceV1>(host, CABBIRD_WINDOW_SERVICE_V1_ID);
        if (!c->core || !c->core->log || !c->il2cpp || !c->il2cpp->with_runtime_v2 ||
            !c->windows || !c->windows->register_window || !c->windows->release_window || !c->windows->begin ||
            !c->windows->end) return Status(CABBIRD_STATUS_V1_UNAVAILABLE);
        auto status = c->config.Bind(host, "easy-rotation-settings", ObjectSchema({
            {"faranta", {{"type", "boolean"}}},
            {"autoEvade", {{"type", "boolean"}}},
            {"logging", {{"type", "boolean"}}}}));
        if (!Succeeded(status)) return status;
        try {
            if (const auto saved = c->config.Read())
                c->settings = {saved->at("faranta").get<bool>(), saved->value("autoEvade", false),
                    saved->at("logging").get<bool>()};
        } catch (...) {}
        *output = c.release();
        return Ok();
    } catch (...) { return Status(CABBIRD_STATUS_V1_FAILED); }
}

CabbirdStatusV1 CABBIRD_CALL Start(void* raw) noexcept {
    try {
        auto& c = *static_cast<Context*>(raw);
        const auto title = c.text.Text("window.title", "Easy Rotation");
        CabbirdWindowSpecV1 spec{sizeof(spec)};
        spec.id = StringView("easy-rotation"); spec.title = StringView(title);
        spec.initial_width = 360; spec.initial_height = 140;
        spec.minimum_width = 100; spec.minimum_height = 60;
        spec.maximum_width = 8192; spec.maximum_height = 8192;
        const auto result = c.windows->register_window(c.windows->user, &spec, &c.window);
        if (Succeeded(result)) {
            c.running.store(true);
        }
        return result;
    } catch (...) { return Status(CABBIRD_STATUS_V1_FAILED); }
}

CabbirdStatusV1 CABBIRD_CALL Stop(void* raw, std::uint32_t) noexcept {
    try {
        auto& c = *static_cast<Context*>(raw);
        c.running.store(false);
        const bool saved = c.config.Stop();
        if (c.window.id) {
            const auto result = c.windows->release_window(c.windows->user, c.window);
            if (!Succeeded(result) && result.code != CABBIRD_STATUS_V1_NOT_FOUND) return result;
            c.window = {};
        }
        return saved ? Ok() : Status(CABBIRD_STATUS_V1_FAILED);
    } catch (...) { return Status(CABBIRD_STATUS_V1_FAILED); }
}

void CABBIRD_CALL Unload(void* raw) noexcept { try { delete static_cast<Context*>(raw); } catch (...) {} }
} // namespace

CABBIRD_SDK_EXPORT CabbirdStatusV1 CABBIRD_CALL CabbirdPluginEntryV1(CabbirdPluginDescriptorV1* descriptor) {
    if (!descriptor || descriptor->struct_size < sizeof(*descriptor) || descriptor->api_major != CABBIRD_PLUGIN_API_V1_MAJOR)
        return Status(CABBIRD_STATUS_V1_INVALID_ARGUMENT);
    *descriptor = {sizeof(*descriptor), CABBIRD_PLUGIN_API_V1_MAJOR, CABBIRD_PLUGIN_API_V1_MINOR,
        StringView("cabbird.easy-rotation"), StringView("Easy Rotation"), StringView("Cabbird / Compeador / CarolBicsi"),
        StringView("1.0.1"), Load, Start, Stop, Unload, Update, Draw};
    return Ok();
}
