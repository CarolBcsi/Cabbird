// SPDX-License-Identifier: AGPL-3.0-only
// Easy Rotation by Cabbird / Compeador (#155, #226). Native C++ port by CarolBicsi.
// Chiyo S0: CabbirdAP/Cabbird #288 by GitHub qingsiweisan (6c98fa3, Git: qisiweisan).
#include "../shared/activity_provider.hpp"
#include "cabbird/plugin_support/automation.hpp"
#include "cabbird/plugin_support/ui_prefix.hpp"
#include "cabbird/plugin_support/native_runtime.hpp"
#include "cabbird/sdk/services/game_lifecycle.h"
#include "cabbird/sdk/services/unity_method_hook.h"
#include "defense.hpp"
#include "projectile.hpp"
#include "rotation.hpp"
#include "chiyo.hpp"
#include "charge.hpp"

#include <algorithm>
#include <array>
#include <atomic>
#include <chrono>
#include <cmath>
#include <cstring>
#include <memory>
#include <mutex>
#include <stdexcept>
#include <unordered_map>
#include <unordered_set>
#include <vector>

namespace {
using namespace cabbird::sdk;
using namespace cabbird::plugins;
using cabbird::plugins::automation::WindowFrame;
namespace n = cabbird::plugins::native;
using Method = const n::MethodInfo*;
using Clock = std::chrono::steady_clock;
using easy_rotation::Snapshot;
using easy_rotation::TimelineHit;
using easy_rotation::BulletTrack;
using easy_rotation::ColliderBounds;
using easy_rotation::ColliderKind;
using easy_rotation::ProjectileSample;
using easy_rotation::HitArea;
using easy_rotation::HitKey;
using easy_rotation::HitShape;
using easy_rotation::Position;
using easy_rotation::SkillConfig;
namespace chiyo = easy_rotation::chiyo;

constexpr auto kNamespace = "Lens.Gameplay.Modules.BigWorld.";
constexpr auto kInt = "System.Int32";
constexpr auto kBool = "System.Boolean";
constexpr auto kSkill = "Lens.Gameplay.Modules.BigWorld.SkillProperty.Skill";
constexpr auto kPlayer = "Lens.Gameplay.Modules.BigWorld.SkillPlayer";
constexpr auto kHandle = "Lens.Gameplay.Modules.BigWorld.EntityHandle";

struct Settings {
    bool faranta{}, autoEvade{}, autoParry{}, logging{}, interrupt{}, projectiles{true}, markers{true}, rings{true}, chiyo{}, chiyoSkill{}, quickCharge{};
    bool dodgeRange{true};
    std::array<std::int32_t, 64> chargeOff{};
    int parryLead{4}, dodgeLead{2}, reach{10}, markerFill{95};
    bool EvadeWarnings() const noexcept { return autoEvade || (autoParry && dodgeRange); }
};
struct AlertEvent { int source{}, kind{}; };
struct AlertTrack {
    int source{}, skill{}, next{}, frame{-1}, castAt{-1};
    std::int64_t endedAt{-1};
    bool timelineLoaded{}, seeded{}, expired{};
    std::vector<TimelineHit> hits;
    easy_rotation::ContactProgress contact;
    std::int64_t asked{-1};
};

// Metadata is retained by the game domain. A handle, receiver or boxed result
// is always local to one update. The nested skill class comes from GetSkill's
// checked return type, avoiding a scan of nested types when combat begins.
struct Bindings {
    Method controlled{}, valid{}, entity{}, configId{}, entityId{}, property{}, sync{};
    n::FieldInfo* data{};
    Method attack{}, current{}, group{}, nextId{}, nextIndex{}, skill{}, player{}, sub{};
    Method gameTime{}, skillFrame{}, follow{};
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
        skillFrame = r.Method(info, "get_curFrame", kInt);
        gameTime = r.Method("UnityEngine.Time", "get_timeAsDouble", "System.Double", {}, true);
        follow = r.Method(type("SkillUtility"), "CastNextSkill", "System.Void", {kHandle, kInt, kInt}, true);
    }
};

constexpr std::array kTraceNames{"hero", "entity", "attackSkill", "lastNormal", "nextSlot",
    "slotSkill", "slotIndex", "slotSub", "cur", "curSlot", "curSub", "last", "state",
    "cont", "contGroup", "contIndex", "nextId", "nextIndex", "rebound", "reboundSkill", "reboundCount", "witch"};
using TraceValues = std::array<std::int64_t, kTraceNames.size()>;
struct Trace {
    Method lastNormal{}, nextSlot{}, bySlot{}, id{}, skillIndex{}, curSlot{}, last{}, state{};
    Method continuous{}, groupIndex{}, skillFrame{}, time{};
    Method alive{}, hp{}, rebound{}, reboundSkill{}, reboundCount{};
    std::optional<float> lastHp;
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
        rebound = r.Method(sync, "get_isReboundTime", kBool);
        reboundSkill = r.Method(sync, "get_curReboundSkillId", kInt);
        reboundCount = r.Method(sync, "get_reboundCount", kInt);
        alive = r.Method("Lens.Gameplay.Modules.BigWorld.AliveData", "get_aliveProperty", "Lens.Gameplay.Modules.BigWorld.AliveProperty");
        hp = r.Method("Lens.Gameplay.Modules.BigWorld.AliveProperty", "get_hp", "System.Single");
        time = r.Method("UnityEngine.Time", "get_time", "System.Single", {}, true);
        attackSlot = r.Enum("Lens.Gameplay.Modules.BigWorld.ESkillSlotType", "Attack");
    }
};

struct EvadeBindings {
    Method area{}, areaFrom{}, witchTime{}, witchTimeLeft{}, bySlot{}, skillId{}, curSlot{}, configData{};
    n::FieldInfo* perfectFrame{};
    int evadeSlot{}, blockSlot{}, skill1{}, skill2{}, ultimate{};

    explicit EvadeBindings(n::Runtime& r, const Bindings& b) {
        auto* base = r.Class("Lens.Gameplay.Modules.BigWorld.BaseData");
        area = r.Method(base, "get_IsInWitchTimeArea", kBool);
        areaFrom = r.Method(base, "GetWitchTimeAreaFrom", kHandle);
        witchTime = r.Method(base, "get_InWitchTime", kBool);
        witchTimeLeft = r.Method(base, "get_witchTimeLeftTime", "System.Single");
        try {
            constexpr auto configType = "Lens.Gameplay.Modules.BigWorld.Config.BattleConfigData";
            configData = r.TryMethod("Lens.Gameplay.Modules.BigWorld.BattleConfigManager", "get_Data",
                configType, {}, true);
            perfectFrame = r.TryField(configType, "dodgeWitchTimeFrame", kInt);
        } catch (...) {}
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

struct TimelineBindings {
    Method getEntity{}, start{}, end{}, behaviorIndex{}, getPlayers{}, effectPath{}, enemyFrame{};
    Method rebound{}, blockHeld{}, camp{};
    n::FieldInfo* warningData{};
    n::ClassInfo *base{}, *inject{}, *element{}, *keyFrame{}, *warning{}, *create{};
    int blockKey{}, ally{}, self{};
    explicit TimelineBindings(n::Runtime& r) {
        constexpr auto prefix = "Lens.Gameplay.Modules.BigWorld.";
        getEntity = r.Method(std::string(prefix) + "EntityManager", "GetEntity", kHandle, {kInt}, true);
        base = r.Class(std::string(prefix) + "SkillBehaviorBase");
        inject = r.Class(std::string(prefix) + "InjectToTargetBehaviorV2");
        element = r.Class(std::string(prefix) + "InjectToTargetElementBehavior");
        keyFrame = r.Class(std::string(prefix) + "InjectToTargetKeyFrameBehavior");
        create = r.Class(std::string(prefix) + "CreateBulletBehavior");
        ally = r.Enum("Lens.Gameplay.Modules.BigWorld.ETargetType", "Ally");
        self = r.Enum("Lens.Gameplay.Modules.BigWorld.ETargetType", "Self");
        warning = r.Class(std::string(prefix) + "SkillEarlyWaringBehavior");
        start = r.Method(base, "get_startFrame", kInt);
        end = r.Method(base, "get_endFrame", kInt);
        behaviorIndex = r.Method(base, "get_behaviorIndex", kInt);
        warningData = r.Field(warning, "m_warningData", "Azur.Core.MMap.ConfigEarlyWaringBehaviorData");
        effectPath = r.Method("Azur.Core.MMap.ConfigEarlyWaringBehaviorData", "get__effectPath", "System.String");
        getPlayers = r.Method("Lens.Gameplay.Modules.BigWorld.SkillPlayer", "GetSkillPlayer", "@ref");
        enemyFrame = r.Method("Lens.Gameplay.Modules.BigWorld.SkillSyncInfo", "get_curFrame", kInt);
        rebound = r.Method("Lens.Gameplay.Modules.BigWorld.SkillSyncInfo", "get_isReboundTime", kBool);
        camp = r.Method("Lens.Gameplay.Modules.BigWorld.BaseData", "get_campType", "Lens.Gameplay.Modules.BigWorld.ECampType");
        blockHeld = r.Method("Lens.Framework.Managers.InputManager", "GetKeyCache", kBool,
            {"Lens.Framework.Managers.EInputKeyType"}, true);
        blockKey = r.Enum("Lens.Framework.Managers.EInputKeyType", "EMainCountermeasures");
    }
};

struct HeldBlock {
    std::uint64_t hero{};
    int skill{}, sub{}, enemy{}, enemySkill{};
    std::int64_t tick{};
    bool started{}, opened{};
};

struct ChiyoBindings {
    n::ClassInfo *bridge{}, *ownElement{}, *broadcast{};
    n::FieldInfo *kind{}, *skill{}, *index{};
    Method players{}, start{}, end{}, release{}, ready{}, cooldown{}, cdReady{}, inCD{}, charges{};
    int interrupt{}, continuous{}, backSlot{}, attackSlot{};
    ChiyoBindings(n::Runtime& r, const Bindings& b) {
        bridge = r.Class("Lens.Gameplay.Modules.BigWorld.EventBridgeBehavior");
        ownElement = r.Class("Lens.Gameplay.Modules.BigWorld.InjectToOwnElementBehavior");
        broadcast = r.Class("Lens.Gameplay.Modules.BigWorld.BoardCastBehavior");
        constexpr auto eventType = "Lens.Gameplay.Modules.BigWorld.ESkillEventType";
        kind = r.Field(bridge, "m_type", eventType);
        skill = r.Field(bridge, "m_skillId", kInt);
        index = r.Field(bridge, "m_skillIndex", kInt);
        players = r.Method(kPlayer, "GetSkillPlayer", "@ref");
        constexpr auto base = "Lens.Gameplay.Modules.BigWorld.SkillBehaviorBase";
        start = r.Method(base, "get_startFrame", kInt);
        end = r.Method(base, "get_endFrame", kInt);
        interrupt = r.Enum(eventType, "InterruptSkill");
        continuous = r.Enum(eventType, "ContinuousAttack");
        constexpr auto slots = "Lens.Gameplay.Modules.BigWorld.ESkillSlotType";
        backSlot = r.Enum(slots, "EvadeBack");
        attackSlot = r.Enum(slots, "EvadeAttack");
        auto* skillClass = r.Api().il2cpp_method_get_class(b.player);
        release = r.Method(skillClass, "get_CanReleaseState", kBool);
        ready = r.TryMethod(skillClass, "Ready", kBool);
        constexpr auto cd = "Lens.Gameplay.Modules.BigWorld.CoolDown";
        cooldown = r.Method(skillClass, "get_coolDown", cd);
        cdReady = r.TryMethod(cd, "Ready", kBool);
        inCD = r.TryMethod(cd, "InCD", kBool);
        charges = r.Method(cd, "get_currentChargeCount", kInt);
    }
};

struct RefillBindings {
    Method property{}, elements{}, elementId{}, layers{};
    std::array<n::ClassInfo*, 5> damage{};
    explicit RefillBindings(n::Runtime& r) {
        constexpr auto element = "Lens.Gameplay.Modules.BigWorld.BaseElement";
        constexpr auto prop = "Lens.Gameplay.Modules.BigWorld.ElementProperty";
        property = r.Method("Lens.Gameplay.Modules.BigWorld.AliveData", "get_elementProperty", prop);
        elements = r.Method(prop, "get_existElements",
            "System.Collections.Generic.List<Lens.Gameplay.Modules.BigWorld.BaseElement>");
        elementId = r.Method(element, "get_elementConfigId", kInt);
        layers = r.Method(element, "get_numberLayers", kInt);
        damage = {r.Class("Lens.Gameplay.Modules.BigWorld.InjectToTargetBehaviorV2"),
            r.Class("Lens.Gameplay.Modules.BigWorld.InjectToTargetElementBehavior"),
            r.Class("Lens.Gameplay.Modules.BigWorld.InjectToTargetKeyFrameBehavior"),
            r.Class("Lens.Gameplay.Modules.BigWorld.CreateBulletBehavior"),
            r.Class("Lens.Gameplay.Modules.BigWorld.IndependentSkillBehavior")};
    }
};

struct MarkerBindings {
    n::FieldInfo *skillController{}, *effect{}, *kind{}, *radius{}, *angle{}, *width{}, *height{}, *scan{};
    n::FieldInfo *bulletLogic{}, *triggers{}, *logics{}, *triggerController{}, *triggerRunning{};
    Method effectTransform{}, position{}, forward{}, actions{};
    n::ClassInfo *logicClass{}, *triggerClass{};
    int circle{}, rectangle{};
    explicit MarkerBindings(n::Runtime& r) {
        constexpr auto prefix = "Lens.Gameplay.Modules.BigWorld.";
        skillController = r.Field(std::string(prefix) + "SkillEarlyWaringBehavior", "m_earlyWarningController",
            "Lens.Gameplay.Modules.BigWorld.EarlyWarningController");
        auto* controller = r.Class(std::string(prefix) + "EarlyWarningController");
        const auto kindType = std::string(prefix) + "SkillEarlyWaringBehaviorData.EarlyWaringType";
        effect = r.Field(controller, "effect", std::string(prefix) + "IEffect");
        kind = r.Field(controller, "warningType", kindType);
        radius = r.Field(controller, "circleRadius", "System.Single");
        angle = r.Field(controller, "circleAngle", "System.Single");
        width = r.Field(controller, "rectangleWidth", "System.Single");
        height = r.Field(controller, "rectangleHeight", "System.Single");
        scan = r.Field(controller, "scanPercent", "System.Single");
        effectTransform = r.Method(std::string(prefix) + "IEffect", "get_transform", "UnityEngine.Transform");
        position = r.Method("UnityEngine.Transform", "get_position", "UnityEngine.Vector3");
        forward = r.Method("UnityEngine.Transform", "get_forward", "UnityEngine.Vector3");
        circle = r.Enum(kindType, "CommonCircle");
        rectangle = r.Enum(kindType, "CommonRectange");
        bulletLogic = r.Field(std::string(prefix) + "BulletEntity", "m_logicSystem", std::string(prefix) + "IUpdate");
        logicClass = r.Class(std::string(prefix) + "BulletLogicSystem");
        triggers = r.Field(logicClass, "m_bulletTriggers",
            "System.Collections.Generic.List<Lens.Gameplay.Modules.BigWorld.BulletTriggerBase>");
        logics = r.Field(logicClass, "m_bulletLogics",
            "System.Collections.Generic.List<Lens.Gameplay.Modules.BigWorld.BulletLogic>");
        actions = r.Method(std::string(prefix) + "BulletLogic", "get_bulletActionBases", "@ref");
        triggerClass = r.Class(std::string(prefix) + "BulletTriggerEarlyWarning");
        triggerController = r.Field(triggerClass, "m_earlyWarningController",
            "Lens.Gameplay.Modules.BigWorld.EarlyWarningController");
        triggerRunning = r.Field(triggerClass, "m_running", kBool);
    }
};

struct BulletBindings {
    Method all{}, transform{}, position{}, forward{}, owner{}, rebound{};
    n::ClassInfo *bullet{}, *monster{};
    explicit BulletBindings(n::Runtime& r) {
        constexpr auto prefix = "Lens.Gameplay.Modules.BigWorld.";
        all = r.Method(std::string(prefix) + "EntityManager", "GetAllEntities", "@ref", {}, true);
        bullet = r.Class(std::string(prefix) + "BulletEntity");
        monster = r.Class(std::string(prefix) + "MonsterEntity");
        transform = r.Method(std::string(prefix) + "Entity", "get_transform",
            "Lens.Gameplay.Modules.BigWorld.RelativeTransform");
        position = r.Method(std::string(prefix) + "RelativeTransform", "get_worldPosition", "UnityEngine.Vector3");
        forward = r.Method(std::string(prefix) + "RelativeTransform", "get_forward", "UnityEngine.Vector3");
        owner = r.Method(std::string(prefix) + "BulletData", "get_ownerEntityId", kInt);
        rebound = r.Method(std::string(prefix) + "BulletData", "get_canBeRebound", kBool);
    }
};

struct MarkerTrack {
    easy_rotation::MarkerShape shape;
    int hitFrom{}, untilFrame{};
    easy_rotation::MarkerRequest request;
};

struct MarkerSource { int id{}; n::Object* data{}; }; // Game-domain snapshot, never retained.
struct MarkerSkill {
    int id{}, frame{-1};
    bool loaded{};
    std::vector<TimelineHit> hits;
    std::vector<std::size_t> warnings;
};

struct BulletPosition { easy_rotation::Position position; std::int64_t tick{}; };

struct Context {
    explicit Context(const CabbirdHostApiV1* host) : text(host) {}
    Localizer text;
    ConfigStore config;
    const CabbirdCoreServiceV1* core{};
    const CabbirdUiServiceV1* ui{};
    const CabbirdIl2CppServiceV2* il2cpp{};
    const CabbirdWindowServiceV1* windows{};
    const CabbirdUnityMethodHookServiceV1* hooks{};
    const CabbirdGameLifecycleServiceV1* lifecycle{};
    CabbirdGenerationHandleV1 window{};
    CabbirdGenerationHandleV1 cleanup{};
    CabbirdUnityMethodHookInfoV1 alertHook{sizeof(alertHook)};
    Method alertMethod{};
    int attackNotice{}, alertStart{}, alertEnd{};
    n::Cache metadata;
    std::optional<Bindings> bindings;
    std::optional<Trace> trace;
    std::optional<EvadeBindings> evadeBindings;
    std::optional<TimelineBindings> timelineBindings;
    std::optional<BulletBindings> bulletBindings;
    std::optional<MarkerBindings> markerBindings;
    easy_rotation::Rotation rotation;
    chiyo::ChiyoRotation chiyoRotation;
    chiyo::StarGate starGate;
    Method chiyoStar{}, kiboBattle{}, inBattle{}, boss{};
    easy_rotation::QuickCharge charge;
    std::shared_ptr<const std::vector<easy_rotation::QuickCharge::Hero>> chargeHeroes;
    std::string chargeFailure;
    std::optional<ChiyoBindings> chiyoBindings;
    std::optional<RefillBindings> refillBindings;
    std::unordered_map<std::uint64_t, chiyo::StepTiming> chiyoTimings;
    easy_rotation::EvadePolicy evadePolicy;
    easy_rotation::WitchTime witchTime;
    Clock::time_point retry{};
    std::string lastFailure;
    std::atomic_bool running{}, failed{};
    std::atomic_bool observeAlerts{};
    std::mutex mutex;
    std::mutex alertMutex;
    std::array<AlertEvent, 64> alerts{};
    std::size_t alertCount{};
    std::vector<AlertTrack> alertTracks;
    bool blockAvailable{};
    std::string lastAlertFailure;
    std::string lastMarkerFailure;
    std::string lastBulletFailure;
    std::string lastHitFailure;
    bool projectileWarning{};
    std::optional<HeldBlock> heldBlock;
    std::atomic_bool hasHeldBlock{};
    std::atomic_bool resetThreats{};
    std::int64_t lastThreatEvade{-20};
    // Game-thread evidence only. A void cast request is not a started skill.
    int pendingEvade{}, pendingCancel{};
    std::int64_t cancelTick{};
    std::int64_t lastGameTick{-1};
    int lateTicks{};
    std::optional<int> perfectWindow;
    std::uint64_t lastHeroEntity{};
    bool reseed{true};
    std::optional<bool> battle;
    std::unordered_set<int> hostile;
    std::unordered_map<int, BulletTrack> bullets;
    std::unordered_map<int, int> blockOf;
    std::unordered_map<int, int> windowSub;
    std::unordered_map<std::string, MarkerTrack> markerTracks;
    std::unordered_map<int, MarkerSkill> markerSkills;
    std::unordered_map<std::string, MarkerTrack> bulletMarkerTracks;
    std::unordered_map<int, BulletPosition> bulletPositions;
    Clock::time_point alertRetry{};
    Settings settings;
};

bool ParryProtects(const Context& c, const Settings& settings, bool rebound, std::int64_t tick) noexcept {
    if (!c.heldBlock) return rebound;
    const auto age = tick - c.heldBlock->tick;
    return (age >= 0 && age <= 3 && !c.heldBlock->opened) ||
        (rebound && age >= 0 && age <= settings.parryLead + 6);
}

bool BlockAnswers(const Context& c, int source) noexcept {
    if (!c.blockAvailable) return false;
    const auto found = std::find_if(c.alertTracks.begin(), c.alertTracks.end(),
        [source](const AlertTrack& track) { return track.source == source; });
    return found != c.alertTracks.end() &&
        easy_rotation::NextHitCanBeBlocked(found->hits, found->frame, found->castAt);
}

void Log(Context& c, std::uint32_t level, std::string_view message) noexcept;

std::atomic<Context*> activeAlert{};
alignas(std::atomic_ref<std::uintptr_t>::required_alignment) std::uintptr_t originalAlert{};
using DispatchAlert = void(CABBIRD_CALL*)(n::Object*, std::int32_t, n::Object*, Method);
void PassAlert(DispatchAlert original, n::Object* entity, std::int32_t type,
    n::Object* args, Method method) noexcept {
    try { if (original) original(entity, type, args, method); } catch (...) {}
}

struct AlertWork { Context& context; n::Object* args; };
CabbirdStatusV1 CABBIRD_CALL ReadAlert(void* raw, const CabbirdIl2CppApiV2* api) noexcept {
    try {
        auto& work = *static_cast<AlertWork*>(raw);
        n::Runtime r(*api);
        auto* kind = r.Class("Lens.Gameplay.Modules.BigWorld.AttackAlertArgs");
        if (!r.Is(work.args, kind)) return Ok();
        const int source = r.Read<std::int32_t>(work.args,
            r.Field(kind, "entityId", "System.Int32"));
        const int event = r.Read<std::int32_t>(work.args,
            r.Field(kind, "attackAlertType", "Lens.Gameplay.Modules.BigWorld.EAttackAlertType"));
        if (source <= 0 || (event != work.context.alertStart && event != work.context.alertEnd)) return Ok();
        std::scoped_lock lock(work.context.alertMutex);
        if (work.context.alertCount < work.context.alerts.size())
            work.context.alerts[work.context.alertCount++] = {source, event};
        return Ok();
    } catch (...) { return Status(CABBIRD_STATUS_V1_UNAVAILABLE); }
}

void CABBIRD_CALL ObserveAlert(n::Object* entity, std::int32_t type, n::Object* args, Method method) noexcept {
    const auto original = reinterpret_cast<DispatchAlert>(
        std::atomic_ref<std::uintptr_t>(originalAlert).load(std::memory_order_acquire));
    auto* c = activeAlert.load(std::memory_order_acquire);
    if (!c) { PassAlert(original, entity, type, args, method); return; }
    CabbirdGenerationHandleV1 lease{};
    if (!Succeeded(c->hooks->begin_callback(c->hooks->user, c->alertHook.handle, &lease))) {
        PassAlert(original, entity, type, args, method);
        return;
    }
    struct End {
        Context& context; CabbirdGenerationHandleV1 lease;
        ~End() { try { static_cast<void>(context.hooks->end_callback(context.hooks->user, lease)); } catch (...) {} }
    } end{*c, lease};
    try {
        if (c->running.load() && c->observeAlerts.load() && type == c->attackNotice && args &&
            (!(c->alertHook.flags & CABBIRD_UNITY_METHOD_HOOK_V1_INTERPRETED) || method == c->alertMethod)) {
            AlertWork work{*c, args};
            static_cast<void>(c->hooks->with_runtime(c->hooks->user, lease, ReadAlert, &work));
        }
    } catch (...) {}
    PassAlert(original, entity, type, args, method);
}

void InstallAlertHook(Context& c, n::Runtime& r) {
    if (!c.hooks) return;
    if (c.alertHook.handle.id) {
        static_cast<void>(c.hooks->refresh(c.hooks->user, c.alertHook.handle));
        return;
    }
    if (Clock::now() < c.alertRetry) return;
    c.alertRetry = Clock::now() + std::chrono::seconds(5);
    constexpr auto type = "Lens.Gameplay.Modules.BigWorld.Entity";
    c.attackNotice = r.Enum("Lens.Gameplay.Modules.BigWorld.EUIEventType", "AttackAlertNotice");
    c.alertStart = r.Enum("Lens.Gameplay.Modules.BigWorld.EAttackAlertType", "Start");
    c.alertEnd = r.Enum("Lens.Gameplay.Modules.BigWorld.EAttackAlertType", "End");
    c.alertMethod = r.Method(type, "DispatchUIEvent", "System.Void",
        {"Lens.Gameplay.Modules.BigWorld.EUIEventType", "Lens.Gameplay.Modules.BigWorld.BaseEventArgs"});
    const CabbirdStringViewV1 params[]{StringView("Lens.Gameplay.Modules.BigWorld.EUIEventType"),
        StringView("Lens.Gameplay.Modules.BigWorld.BaseEventArgs")};
    CabbirdUnityMethodHookRequestV1 request{sizeof(request)};
    request.method = {sizeof(request.method), CABBIRD_UNITY_METHOD_V1_INSTANCE, StringView("GameAssembly.dll"),
        StringView(type), StringView("DispatchUIEvent"), StringView("System.Void"), params, std::size(params)};
    request.detour = reinterpret_cast<void*>(ObserveAlert);
    request.passthrough = &originalAlert;
    request.label = StringView("cabbird.easy-rotation.attack-alert");
    activeAlert.store(&c, std::memory_order_release);
    const auto status = c.hooks->create(c.hooks->user, &request, &c.alertHook);
    if (!Succeeded(status)) {
        if (c.alertHook.handle.id) {
            const auto released = c.hooks->release(c.hooks->user, c.alertHook.handle);
            if (Succeeded(released) || released.code == CABBIRD_STATUS_V1_NOT_FOUND)
                c.alertHook = {sizeof(c.alertHook)};
        }
        if (!c.alertHook.handle.id) activeAlert.store(nullptr, std::memory_order_release);
        if (status.message.data && status.message.size)
            Log(c, CABBIRD_CORE_LOG_LEVEL_V1_WARNING,
                std::string_view(status.message.data, status.message.size));
    }
}

CabbirdStatusV1 ReleaseAlertHook(Context& c) noexcept {
    if (!c.alertHook.handle.id) return Ok();
    const auto status = c.hooks->release(c.hooks->user, c.alertHook.handle);
    if (!Succeeded(status) && status.code != CABBIRD_STATUS_V1_NOT_FOUND) return status;
    c.alertHook = {sizeof(c.alertHook)};
    activeAlert.store(nullptr, std::memory_order_release);
    return Ok();
}

void Log(Context& c, std::uint32_t level, std::string_view message) noexcept {
    try {
        c.core->log(c.core->user, level, StringView(std::string("EasyRotation: ").append(message)));
    } catch (...) {}
}

void ResetChiyo(Context& c) noexcept {
    c.pendingCancel = 0;
    c.chiyoRotation.Reset();
    c.chiyoTimings.clear();
}

void ResetSequence(Context& c) {
    c.rotation.Reset();
    ResetChiyo(c);
    c.charge.ResetRun();
    c.evadePolicy.Reset();
    c.witchTime = {};
    if (c.trace && c.trace->previous) {
        Log(c, CABBIRD_CORE_LOG_LEVEL_V1_INFO, "controlled hero lost");
        c.trace->previous.reset();
    }
}

int Number(n::Runtime& r, n::Object* source, Method method) {
    return r.Value<std::int32_t>(r.Invoke(method, source));
}

n::Object* SkillState(n::Runtime& r, const Bindings& b, Snapshot& s,
    n::Object* prop, n::Object* info, bool needPlayer) {
    s.cur = Number(r, info, b.current);
    s.nextId = Number(r, info, b.nextId);
    s.nextIndex = Number(r, info, b.nextIndex);
    s.curSub = -1;
    if (s.cur <= 0 || (!needPlayer && s.cur != easy_rotation::kFollowUpSkill)) return nullptr;
    bool ignoreMapped{};
    auto* current = r.Invoke(b.skill, prop, {&s.cur, &ignoreMapped});
    auto* player = current ? r.Invoke(b.player, current) : nullptr;
    if (player) s.curSub = Number(r, player, b.sub);
    return player;
}

bool PauseChiyo(Context& c, n::Runtime& r, bool enabled, n::Object* data) {
    std::optional<int> star;
    if (enabled) {
        try {
            if (!c.chiyoStar) c.chiyoStar = r.Method("Lens.Gameplay.Modules.BigWorld.HeroData", "get_star", kInt);
            star = Number(r, data, c.chiyoStar);
        } catch (const std::exception&) {} // Missing/unreadable is not S0.
    }
    return c.starGate.Paused(enabled, star, [&] {
        Log(c, CABBIRD_CORE_LOG_LEVEL_V1_INFO, star ?
            "Chiyo rotation paused: only S0 is supported" : "Chiyo rotation paused: star unavailable");
    });
}

bool ChargeEnabled(const Settings& settings, int hero) {
    return settings.quickCharge &&
        std::find(settings.chargeOff.begin(), settings.chargeOff.end(), hero) == settings.chargeOff.end();
}

void ChargeError(Context& c, std::string_view message) {
    if (c.chargeFailure == message) return;
    Log(c, CABBIRD_CORE_LOG_LEVEL_V1_WARNING, message);
    c.chargeFailure = message;
}

bool BattleActive(Context& c, n::Runtime& r, n::Object* handle) {
    if (!c.alertTracks.empty() || !c.bullets.empty() || !c.bulletMarkerTracks.empty() ||
        !c.markerTracks.empty()) return true;
    if (!c.battle) {
        constexpr auto manager = "Lens.Gameplay.Modules.BigWorld.BattleManager";
        if (!c.inBattle) c.inBattle = r.Method(manager, "IsInBattle", kBool, {kHandle}, true);
        if (!c.boss) c.boss = r.Method(manager, "IsInBossBattle", kBool, {}, true);
        c.battle = r.Value<bool>(r.Invoke(c.inBattle, nullptr, {handle})) || r.Value<bool>(r.Invoke(c.boss));
    }
    return *c.battle;
}

// One Game update only. Data comes from the same controlled hero as #226;
// the live guard reads a new snapshot before submitting a skill.
struct ChiyoView {
    Context& c;
    n::Runtime& r;
    const Settings& settings;
    const Snapshot& s;
    n::Object *handle, *data, *prop, *player;

    std::optional<int> Fire() const {
        const auto& b = *c.refillBindings;
        auto* property = r.Invoke(b.property, data);
        auto* elements = property ? r.Invoke(b.elements, property) : nullptr;
        if (!elements) return {};
        chiyo::FireGauge gauge;
        for (auto* element : r.Items(elements, 4096)) {
            if (!element) continue;
            const int id = Number(r, element, b.elementId);
            if (id == chiyo::FireElement) gauge.Add(id, Number(r, element, b.layers));
        }
        return gauge.Value();
    }

    chiyo::SlotState ReadSlot(chiyo::Slot slot) const {
        const auto& b = *c.chiyoBindings;
        const auto& d = *c.evadeBindings;
        int key{};
        switch (slot) {
        case chiyo::Slot::Skill1: key = d.skill1; break;
        case chiyo::Slot::Skill2: key = d.skill2; break;
        case chiyo::Slot::Ultimate: key = d.ultimate; break;
        case chiyo::Slot::EvadeBack: key = b.backSlot; break;
        case chiyo::Slot::EvadeAttack: key = b.attackSlot; break;
        }
        auto* skill = r.Invoke(d.bySlot, prop, {&key});
        if (!skill) return {};
        chiyo::SlotState result{Number(r, skill, d.skillId)};
        if (slot == chiyo::Slot::EvadeAttack) return result;
        result.release = r.Value<bool>(r.Invoke(b.release, skill));
        if (b.ready) result.ready = r.Value<bool>(r.Invoke(b.ready, skill));
        if (auto* cd = r.Invoke(b.cooldown, skill)) {
            if (slot == chiyo::Slot::EvadeBack) result.charges = Number(r, cd, b.charges);
            if (b.cdReady) result.coolReady = r.Value<bool>(r.Invoke(b.cdReady, cd));
            if (b.inCD) result.inCooldown = r.Value<bool>(r.Invoke(b.inCD, cd));
        }
        return result;
    }

    chiyo::StepTiming Timing() const {
        const auto key = (static_cast<std::uint64_t>(s.cur) << 32) | static_cast<std::uint32_t>(s.curSub);
        if (auto it = c.chiyoTimings.find(key); it != c.chiyoTimings.end()) return it->second;
        if (!player) return {};
        const auto& b = *c.chiyoBindings;
        chiyo::StepTiming t;
        const bool opener = s.cur == chiyo::A1 || s.cur == chiyo::A2;
        for (auto* behavior : r.Items(r.Invoke(b.players, player), 4096)) {
            if (!behavior) continue;
            const int from = Number(r, behavior, b.start);
            if (from < 0) continue;
            if (r.Is(behavior, b.bridge)) {
                const auto kind = r.Read<std::int32_t>(behavior, b.kind);
                if (kind == b.interrupt) t.Open(from);
                if (kind == b.continuous) t.Bridge(from, Number(r, behavior, b.end),
                    {r.Read<std::int32_t>(behavior, b.skill), r.Read<std::int32_t>(behavior, b.index)});
            } else if (opener && (r.Is(behavior, b.ownElement) || r.Is(behavior, b.broadcast))) {
                t.ready = std::max(t.ready, Number(r, behavior, b.end));
            } else if (!opener && c.refillBindings) {
                const auto& damage = c.refillBindings->damage;
                if (std::any_of(damage.begin(), damage.end(), [&](auto* type) { return r.Is(behavior, type); }))
                    t.Hit(from, Number(r, behavior, b.end));
            }
        }
        if (t.Cacheable(s.cur)) c.chiyoTimings.emplace(key, t);
        return t;
    }

    bool CanCharge() const {
        return ChargeEnabled(settings, s.hero) &&
            c.charge.CanRefill(r, s.hero, chiyo::Z, [&](std::string_view why) { ChargeError(c, why); });
    }
    std::optional<bool> Battle() const {
        try { return BattleActive(c, r, handle); }
        catch (const std::exception&) { return {}; }
    }

    std::optional<chiyo::ChiyoFrame> Live() {
        const auto& b = *c.bindings;
        handle = r.Invoke(b.controlled);
        if (!handle || !r.Value<bool>(r.Invoke(b.valid, handle))) return {};
        auto* entity = r.Invoke(b.entity, handle);
        auto* active = entity ? r.Read<n::Object*>(entity, b.data) : nullptr;
        if (!active) return {};
        chiyo::ChiyoFrame f;
        f.s.hero = Number(r, active, b.configId);
        f.s.entity = static_cast<std::uint32_t>(Number(r, active, b.entityId));
        auto* property = r.Invoke(b.property, active);
        auto* info = r.Invoke(b.sync, active);
        if (!property || !info || !SkillState(r, b, f.s, property, info, true)) return {};
        f.frame = Number(r, info, b.skillFrame);
        return f;
    }

    void ObserveCancel(int skill) const noexcept {
        c.pendingCancel = skill;
        c.cancelTick = s.frame;
    }
    bool Cast(int skill) const {
        int index{};
        try {
            r.Invoke(c.bindings->follow, nullptr, {handle, &skill, &index});
        } catch (const std::exception& e) {
            Log(c, CABBIRD_CORE_LOG_LEVEL_V1_WARNING, e.what());
            return false;
        }
        if (settings.logging) Log(c, CABBIRD_CORE_LOG_LEVEL_V1_INFO,
            "Chiyo request " + std::to_string(skill) + " from " + std::to_string(s.cur));
        return true; // CastNextSkill is void; only the next snapshot confirms startup.
    }
};

chiyo::ChargeMode RunChiyo(Context& c, n::Runtime& r, const Settings& settings,
    const Snapshot& s, n::Object* handle, n::Object* data, n::Object* prop, n::Object* info,
    n::Object* player, std::int64_t tick) {
    if (!c.chiyoBindings) c.chiyoBindings.emplace(r, *c.bindings);
    if (settings.chiyoSkill && !c.refillBindings) c.refillBindings.emplace(r);
    ChiyoView view{c, r, settings, s, handle, data, prop, player};
    const auto before = c.chiyoRotation.Route().Stage();
    const auto mode = c.chiyoRotation.Tick({s, Number(r, info, c.bindings->skillFrame), tick},
        settings.chiyo, settings.chiyoSkill, view);
    const auto confirmed = c.chiyoRotation.LastObservation();
    if (confirmed == chiyo::Observation::EStarted || confirmed == chiyo::Observation::ZStarted)
        cabbird::plugins::usage::Used(4);
    if (settings.logging) {
        const auto& route = c.chiyoRotation.Route();
        if (route.Stage() != before) {
            constexpr std::array names{"idle", "first", "wait R", "R", "second", "wait E", "E", "finish", "done"};
            Log(c, CABBIRD_CORE_LOG_LEVEL_V1_INFO, std::string("Chiyo 443: ") +
                names[static_cast<std::size_t>(route.Stage())] + " observed spent=" + std::to_string(route.Spent()));
        }
        const auto observation = c.chiyoRotation.LastObservation();
        if (observation != chiyo::Observation::None) {
            constexpr std::array messages{"", "E started", "Z started", "Z +3, native attack resumed",
                "Z interrupted by manual R", "Z exited unconfirmed", "Z timed out"};
            Log(c, CABBIRD_CORE_LOG_LEVEL_V1_INFO, std::string("Chiyo S0: ") +
                messages[static_cast<std::size_t>(observation)] + " tick=" + std::to_string(tick));
        }
    }
    return mode;
}

bool ChargeNative(Context& c, n::Runtime& r, const Settings& settings, const Snapshot& s,
    n::Object* info, n::Object* player, chiyo::ChargeMode mode) {
    if (!settings.quickCharge) { c.charge.ResetRun(); return false; }
    const auto error = [&](std::string_view message) { ChargeError(c, message); };
    try { c.charge.Scan(r, error); }
    catch (const std::exception& e) { error(e.what()); c.charge.StopScan(); }
    if (c.charge.Listed()) {
        std::scoped_lock lock(c.mutex);
        if (!c.chargeHeroes) c.chargeHeroes = std::make_shared<const std::vector<easy_rotation::QuickCharge::Hero>>(c.charge.Heroes());
    }
    if (mode == chiyo::ChargeMode::Skip) return false;
    try {
        return c.charge.Advance(r, s, Number(r, info, c.bindings->skillFrame), player, info,
            ChargeEnabled(settings, s.hero), error, mode == chiyo::ChargeMode::AutoZ);
    } catch (const std::exception& e) { error(e.what()); return true; } // refresh state after a partial advance
}

std::optional<Position> VectorPosition(n::Runtime& r, n::Object* boxed);
ColliderBounds ReadCollider(n::Runtime& r, n::Object* object, bool config);

constexpr auto kMyVector = "Lens.Gameplay.Modules.BigWorld.MyVector3";
std::optional<Position> SkillVector(n::Runtime& r, n::Object* value) {
    if (!value) return {};
    const auto convert = r.Method(kMyVector, "op_Implicit", "UnityEngine.Vector3", {kMyVector}, true);
    return VectorPosition(r, r.Invoke(convert, nullptr, {r.Payload(value)}));
}

std::optional<HitArea> ReadArea(n::Runtime& r, const TimelineBindings& t, n::Object* behavior, int from, int to) {
    constexpr auto pos = "Lens.Gameplay.Modules.BigWorld.InjectToTargetBehaviorV2Data.EPositionType";
    constexpr auto lock = "Lens.Gameplay.Modules.BigWorld.InjectToTargetBehaviorV2Data.ELockType";
    if (!r.Is(behavior, t.inject) || r.Read<std::int32_t>(behavior, "m_positionType", pos) != r.Enum(pos, "Self") ||
        r.Read<bool>(behavior, "m_unFollow", kBool) || r.Read<bool>(behavior, "m_useRaycast", kBool)) return {};
    if (auto* name = r.Ref(behavior, "m_bindTransformName", "System.String")) {
        const auto bone = r.View().ReadString(name);
        if (!bone || !bone->empty()) return {};
    }
    const auto type = r.Read<std::int32_t>(behavior, "m_lockType", lock);
    HitArea area{type == r.Enum(lock, "Box") ? HitShape::Box :
        type == r.Enum(lock, "Sphere") ? HitShape::Sphere : HitShape::Other,
        Number(r, behavior, t.behaviorIndex), from, to};
    auto* keys = r.FieldBox(behavior, "m_keyFrameData",
        "Azur.Core.Collection.ConfigArray<Azur.Core.MMap.ConfigKeyFrameData_InjectToTargetBehaviorV2Data>");
    for (auto* key : SkillConfig::Array(r, keys, "Azur.Core.MMap.ConfigKeyFrameData_InjectToTargetBehaviorV2Data")) {
        const auto origin = SkillVector(r, SkillConfig::Get(r, key, "position", kMyVector));
        const auto size = SkillVector(r, SkillConfig::Get(r, key, "size", kMyVector));
        if (!origin || !size) return {};
        area.keys.push_back({SkillConfig::Int(r, key, "frame"), *origin, *size});
    }
    if (area.keys.empty()) return {};
    return area;
}

void ReadSpawns(n::Runtime& r, n::Object* behavior, int from, std::vector<TimelineHit>& hits) {
    constexpr auto pos = "Lens.Gameplay.Modules.BigWorld.Config.Bullet.EPositionType";
    auto* data = r.FieldBox(behavior, "m_data", "Azur.Core.MMap.ConfigCreateBulletBehaviorData");
    for (auto* shot : SkillConfig::List(r, data, "bulletShootDataConfigs", "Azur.Core.MMap.ConfigBulletShootDataConfig")) {
        if (r.Value<std::int32_t>(SkillConfig::Get(r, shot, "positionType", pos)) != r.Enum(pos, "Self")) continue;
        const auto at = VectorPosition(r, SkillConfig::Get(r, shot, "shootOffset", "UnityEngine.Vector3"));
        if (!at) continue;
        for (auto* entry : SkillConfig::List(r, shot, "bullets", "Azur.Core.MMap.ConfigBulletBornConfig")) {
            const int id = SkillConfig::Int(r, entry, "bulletId");
            if (id <= 0 || SkillConfig::Int(r, entry, "delayTime") != 0) continue;
            auto bullet = static_cast<std::uint32_t>(id);
            auto* cfg = r.Invoke(r.Method("Lens.Gameplay.Modules.BigWorld.SkillConfigManager", "GetBulletConfig",
                "Azur.Core.MMap.ConfigBulletConfig", {"System.UInt32"}, true), nullptr, {&bullet});
            if (!cfg || !SkillConfig::Valid(r, cfg) || !SkillConfig::Bool(r, cfg, "collision")) continue;
            const auto bounds = ReadCollider(r, cfg, true);
            if (!(bounds.radius > 0)) continue;
            const bool parry = SkillConfig::Bool(r, cfg, "canBeRebound");
            auto it = std::find_if(hits.begin(), hits.end(), [=](const TimelineHit& h) { return h.spawn && h.from == from; });
            if (it == hits.end()) {
                hits.push_back({from, from});
                it = std::prev(hits.end());
                it->spawn = true;
            }
            it->counter = parry && it->counter != false;
            it->areas.push_back({HitShape::Spawn, 0, from, from, {{from,
                {at->x, at->y + (bounds.low + bounds.high) / 2, at->z},
                {bounds.radius, bounds.high - bounds.low, bounds.radius}}}});
        }
    }
}

std::optional<bool> CanCounter(n::Runtime& r, n::Object* behavior, bool multiple) {
    constexpr auto array = "Azur.Core.Collection.ConfigArray<Azur.Core.MMap.UObjectId>";
    constexpr auto damage = "Azur.Core.MMap.ConfigTDamageElementParams";
    auto* entries = r.FieldBox(behavior, multiple ? "m_injectToTargetElementDatas" : "m_injectToTargetElementData", array);
    std::optional<bool> result;
    for (auto* id : SkillConfig::Array(r, entries, "Azur.Core.MMap.UObjectId")) {
        auto* object = SkillConfig::Config(r, id);
        if (SkillConfig::ConfigType(r, object) != damage) continue;
        auto* config = SkillConfig::Wrap(r, object, damage);
        if (SkillConfig::Bool(r, config, "useCountermeasures")) return true;
        result = false;
    }
    return result;
}

void HitFailure(Context& c, const std::exception& e) {
    if (c.lastHitFailure == e.what()) return;
    c.lastHitFailure = e.what();
    Log(c, CABBIRD_CORE_LOG_LEVEL_V1_WARNING, std::string("attack detail unavailable: ").append(e.what()));
}

std::optional<std::vector<TimelineHit>> ReadTimeline(Context& c, n::Runtime& r, const Bindings& b,
    const TimelineBindings& t, n::Object* property, int skillId,
    std::vector<std::size_t>* warnings = nullptr) {
    bool ignoreMapped{};
    auto* skill = r.Invoke(b.skill, property, {&skillId, &ignoreMapped});
    auto* player = skill ? r.Invoke(b.player, skill) : nullptr;
    if (!player) return std::nullopt;
    auto* behaviors = r.Invoke(t.getPlayers, player);
    std::vector<TimelineHit> hits, rings;
    auto steps = r.Items(behaviors, 512);
    if (steps.empty()) return std::nullopt;
    if (warnings) warnings->clear();
    for (std::size_t i{}; i < steps.size(); ++i) {
        auto* behavior = steps[i];
        if (!behavior || !r.Is(behavior, t.base)) continue;
        const bool damage = r.Is(behavior, t.inject) || r.Is(behavior, t.element) || r.Is(behavior, t.keyFrame);
        const bool ring = r.Is(behavior, t.warning);
        const bool spawn = !warnings && r.Is(behavior, t.create);
        if (ring && warnings) warnings->push_back(i);
        if (!damage && !ring && !spawn) continue;
        const int from = Number(r, behavior, t.start);
        const int to = std::max(from, Number(r, behavior, t.end));
        if (from < 0 || to > 100000) continue;
        if (spawn) {
            try { ReadSpawns(r, behavior, from, hits); }
            catch (const std::exception& e) { HitFailure(c, e); }
        } else if (damage) {
            const auto target = r.Read<std::int32_t>(behavior, "m_targetType", "Lens.Gameplay.Modules.BigWorld.ETargetType");
            if (target == t.ally || target == t.self) continue;
            auto found = std::find_if(hits.begin(), hits.end(), [=](const TimelineHit& h) { return !h.spawn && h.from == from; });
            if (found == hits.end()) {
                hits.push_back({from, to});
                found = std::prev(hits.end());
            }
            else found->to = std::max(found->to, to);
            // Marker scans only need hit times. For defense the damage
            // element takes precedence over the visual ring (#226).
            if (!warnings && found->counter != true) {
                try { found->MergeCounter(CanCounter(r, behavior, r.Is(behavior, t.inject))); }
                catch (const std::exception& e) { HitFailure(c, e); }
            }
            if (!warnings && !found->unknownArea) {
                try {
                    if (auto area = ReadArea(r, t, behavior, from, to)) found->areas.push_back(std::move(*area));
                    else found->unknownArea = true;
                } catch (const std::exception& e) {
                    found->unknownArea = true;
                    HitFailure(c, e);
                }
            }
        }
        if (ring) {
            auto* warning = r.FieldBox(behavior, t.warningData);
            auto* path = warning ? r.Invoke(t.effectPath, warning) : nullptr;
            const auto name = path ? r.View().ReadString(path).value_or("") : "";
            const bool red = name.find("pre_boss_attackhint_2") != std::string::npos;
            const bool yellow = name.find("pre_boss_attackhint_1") != std::string::npos;
            if (red || yellow) rings.push_back({from, to, red, yellow});
        }
    }
    std::sort(hits.begin(), hits.end(), [](const auto& a, const auto& b) { return a.from < b.from; });
    for (std::size_t i = 1; i < hits.size(); ++i)
        if (!hits[i].spawn && !hits[i-1].spawn && hits[i].counter == false &&
            hits[i-1].counter == true && hits[i].from <= hits[i-1].to)
            hits[i].counter = true;
    for (auto& hit : hits) {
        if (hit.spawn) continue;
        const TimelineHit* latest{};
        for (const auto& ring : rings)
            if (hit.from >= ring.from && hit.from <= ring.to + 5 && (!latest || ring.from > latest->from)) latest = &ring;
        if (latest) { hit.red = latest->red; hit.yellow = latest->yellow; }
    }
    return hits;
}

std::optional<double> GapToHit(Context& c, n::Runtime& r, const TimelineHit& hit, int at,
    n::Object* property, int skillId, n::Object* heroHandle, n::Object* enemy) {
    if (hit.unknownArea || hit.areas.empty()) return {};
    if (!c.bulletBindings) c.bulletBindings.emplace(r);
    const auto& p = *c.bulletBindings;
    const auto& b = *c.bindings;
    const auto& t = *c.timelineBindings;
    auto* self = r.Invoke(b.entity, heroHandle);
    auto* me = self ? r.Invoke(p.transform, self) : nullptr;
    auto* other = r.Invoke(p.transform, enemy);
    if (!me || !other) return {};
    const auto hero = VectorPosition(r, r.Invoke(p.position, me));
    const auto origin = VectorPosition(r, r.Invoke(p.position, other));
    const auto forward = VectorPosition(r, r.Invoke(p.forward, other));
    if (!hero || !origin || !forward) return {};
    const double length = std::hypot(forward->x, forward->z);
    if (length < 1e-4) return {};
    const Position delta{hero->x - origin->x, hero->y - origin->y, hero->z - origin->z};
    std::optional<double> best;
    std::vector<n::Object*> steps;
    for (const auto& area : hit.areas) {
        const auto include = [&](const HitKey& key) {
            const double gap = easy_rotation::ContactGap(area.kind, key, delta, forward->x / length, forward->z / length);
            if (!best || gap < *best) best = gap;
        };
        if (auto frame = area.Frame(at)) {
            // Reacquire the live step. Only authored numbers survive a callback.
            if (steps.empty()) {
                bool mapped{};
                auto* skill = r.Invoke(b.skill, property, {&skillId, &mapped});
                auto* player = skill ? r.Invoke(b.player, skill) : nullptr;
                if (player) steps = r.Items(r.Invoke(t.getPlayers, player), 512);
            }
            const auto it = std::find_if(steps.begin(), steps.end(), [&](auto* step) {
                return step && r.Is(step, t.inject) && Number(r, step, t.behaviorIndex) == area.step &&
                    Number(r, step, t.start) == area.from;
            });
            if (it != steps.end()) {
                const auto sample = [&](std::string_view method) {
                    return SkillVector(r, r.Invoke(r.Method(t.inject, method, kMyVector, {kInt}), *it, {&*frame}));
                };
                const auto pos = sample("GetCurrentPosition");
                const auto size = sample("GetCurrentSize");
                if (pos && size && area.Contains({*frame, *pos, *size})) {
                    include({*frame, *pos, *size});
                    continue;
                }
            }
        }
        for (const auto& key : area.keys) include(key);
    }
    return best;
}

void TrackAlerts(Context& c, n::Runtime& r, const Settings& settings,
    n::Object* heroHandle, n::Object* heroData, n::Object* heroProperty,
    n::Object* heroInfo, std::uint64_t heroEntity, int heroSkill, int heroSub, std::int64_t tick) {
    c.blockAvailable = false;
    if (c.alertTracks.empty() && !c.heldBlock && !settings.autoParry) return;
    if (!c.bindings) c.bindings.emplace(r);
    if (!c.timelineBindings) c.timelineBindings.emplace(r);
    const auto& b = *c.bindings;
    const auto& t = *c.timelineBindings;
    if (!c.evadeBindings) c.evadeBindings.emplace(r, b);
    const auto& d = *c.evadeBindings;
    const int heroSlot = Number(r, heroInfo, d.curSlot);
    const bool rebound = r.Value<bool>(r.Invoke(t.rebound, heroInfo));
    const bool busy = heroSkill > 0 && (heroSlot == d.skill1 || heroSlot == d.skill2 || heroSlot == d.ultimate);
    const bool evading = heroSkill > 0 && heroSlot == d.evadeSlot;
    const bool witchTime = c.witchTime.Active(tick);
    const int heroConfig = Number(r, heroData, b.configId);
    if (heroSkill > 0 && heroSlot == d.blockSlot) {
        c.blockOf[heroConfig] = heroSkill;
        if (rebound && heroSub >= 0) c.windowSub[heroSkill] = heroSub;
    }
    int blockKey = t.blockKey;
    if (c.heldBlock) {
        auto& held = *c.heldBlock;
        if (heroEntity != held.hero) {
            c.heldBlock.reset();
            c.hasHeldBlock.store(false);
        } else if (heroSkill == held.skill && heroSub == held.sub) {
            if (!held.started) cabbird::plugins::usage::Used(32);
            held.started = true;
            if (rebound) held.opened = true;
            else if (held.opened && !r.Value<bool>(r.Invoke(t.blockHeld, nullptr, {&blockKey}))) {
                int release = held.sub + 1;
                r.Invoke(b.follow, nullptr, {heroHandle, &held.skill, &release});
                c.heldBlock.reset();
                c.hasHeldBlock.store(false);
            }
        } else if (held.started || tick - held.tick > 15) {
            c.heldBlock.reset();
            c.hasHeldBlock.store(false);
        }
    }
    if (c.alertTracks.empty()) return;
    int blockSkill{};
    if (settings.autoParry) {
        int blockSlot = d.blockSlot;
        if (auto* slot = r.Invoke(d.bySlot, heroProperty, {&blockSlot}))
            blockSkill = Number(r, slot, d.skillId);
        if (blockSkill <= 0 && c.blockOf.contains(heroConfig)) blockSkill = c.blockOf.at(heroConfig);
    }
    c.blockAvailable = settings.autoParry && blockSkill > 0 && (!busy || settings.interrupt);
    const int heroCamp = Number(r, heroData, t.camp);
    for (auto& alert : c.alertTracks) {
      try {
        if (alert.endedAt == -2) alert.endedAt = tick;
        if (alert.endedAt >= 0 && tick - alert.endedAt > 10) continue;
        auto* handle = r.Invoke(t.getEntity, nullptr, {&alert.source});
        if (!handle || !r.Value<bool>(r.Invoke(b.valid, handle))) { alert.expired = true; continue; }
        auto* entity = r.Invoke(b.entity, handle);
        auto* data = entity ? r.Read<n::Object*>(entity, b.data) : nullptr;
        if (!data || r.Is(entity, r.Class("Lens.Gameplay.Modules.BigWorld.BulletEntity")) ||
            !r.Is(data, r.Class("Lens.Gameplay.Modules.BigWorld.AliveData"))) { alert.expired = true; continue; }
        // A friendly pet can emit the same attack alert as an enemy.
        if (Number(r, data, t.camp) == heroCamp) {
            c.hostile.erase(alert.source);
            alert.expired = true;
            continue;
        }
        c.hostile.insert(alert.source);
        auto* info = r.Invoke(b.sync, data);
        auto* property = r.Invoke(b.property, data);
        if (!info || !property) { alert.expired = true; continue; }
        const int skillId = Number(r, info, b.current);
        const int at = Number(r, info, t.enemyFrame);
        if (skillId != alert.skill || (alert.frame >= 0 && at < alert.frame)) {
            if (alert.seeded || alert.endedAt >= 0) { alert.expired = true; continue; }
            alert.skill = skillId;
            alert.next = 0;
            alert.castAt = -1;
            alert.asked = -1;
            alert.contact = {};
            alert.frame = -1;
            alert.timelineLoaded = false;
            alert.hits.clear();
        }
        alert.frame = at;
        if (skillId <= 0) continue;
        if (!alert.timelineLoaded) {
            auto hits = ReadTimeline(c, r, b, t, property, skillId);
            if (!hits) continue;
            alert.hits = std::move(*hits);
            alert.timelineLoaded = true;
            if (settings.logging) {
                std::string line = "enemy " + std::to_string(alert.source) + " skill " + std::to_string(skillId) + " hits";
                for (const auto& hit : alert.hits) line += " " + std::to_string(hit.from) + "-" +
                    std::to_string(hit.to) + (hit.red ? " red" : hit.yellow ? " yellow" : " unmarked") +
                    (hit.counter ? (*hit.counter ? " parryable" : " unparryable") : " ring fallback");
                Log(c, CABBIRD_CORE_LOG_LEVEL_V1_INFO, line);
            }
        }
        if (!settings.autoParry) continue;
        while (alert.next < static_cast<int>(alert.hits.size())) {
            const auto& hit = alert.hits[alert.next];
            const bool parry = hit.CanParry();
            const int lead = (parry ? settings.parryLead : settings.dodgeLead) + c.lateTicks;
            if ((!parry && !(hit.spawn ? settings.projectiles : settings.rings)) || at > hit.to) {
                ++alert.next;
                alert.asked = -1;
                continue;
            }
            if (at < hit.from - lead || at < 0) break;
            std::optional<double> gap;
            try { gap = GapToHit(c, r, hit, at, property, skillId, heroHandle, entity); }
            catch (const std::exception& e) { HitFailure(c, e); }
            if (gap && alert.contact.Outside(alert.next, *gap, tick, lead, parry)) {
                bool warned{};
                if (parry && r.Value<bool>(r.Invoke(d.area, heroData))) {
                    auto* source = r.Invoke(d.areaFrom, heroData);
                    warned = source && r.Value<bool>(r.Invoke(b.valid, source)) && r.Invoke(b.entity, source) == entity;
                }
                if (!warned) {
                    const auto next = static_cast<std::size_t>(alert.next) + 1;
                    if (next == alert.hits.size() || at < alert.hits[next].from -
                        (alert.hits[next].CanParry() ? settings.parryLead : settings.dodgeLead) - c.lateTicks) break;
                    ++alert.next;
                    alert.asked = -1;
                    continue;
                }
            }
            if (!parry) {
                if (alert.asked < 0) alert.asked = tick;
                if (c.lastThreatEvade >= alert.asked) {
                    ++alert.next;
                    alert.asked = -1;
                    continue;
                }
                if (tick - c.lastThreatEvade < 20 || witchTime || evading || (busy && !settings.interrupt) ||
                    ParryProtects(c, settings, rebound, tick)) break;
                int evadeSkill{};
                int evadeSlot = d.evadeSlot;
                if (auto* slot = r.Invoke(d.bySlot, heroProperty, {&evadeSlot}))
                    evadeSkill = Number(r, slot, d.skillId);
                if (evadeSkill <= 0) break;
                int index{};
                r.Invoke(b.follow, nullptr, {heroHandle, &evadeSkill, &index});
                c.pendingEvade = evadeSkill;
                c.lastThreatEvade = tick;
                if (settings.logging) Log(c, CABBIRD_CORE_LOG_LEVEL_V1_INFO,
                    "unparryable hit evade enemy=" + std::to_string(alert.source) + " skill=" + std::to_string(skillId));
            } else {
                if ((!gap && at >= hit.from) || (alert.castAt >= 0 && hit.to <= alert.castAt + 28)) {
                    ++alert.next;
                    continue;
                }
                if (blockSkill <= 0 || rebound || c.heldBlock || evading ||
                    tick == c.lastThreatEvade ||
                    (busy && !settings.interrupt)) break;
                int index = c.windowSub.contains(blockSkill) ? c.windowSub.at(blockSkill) : 0;
                r.Invoke(b.follow, nullptr, {heroHandle, &blockSkill, &index});
                c.heldBlock = HeldBlock{heroEntity, blockSkill, index, alert.source, skillId, tick};
                c.hasHeldBlock.store(true);
                alert.castAt = at;
                if (settings.logging) Log(c, CABBIRD_CORE_LOG_LEVEL_V1_INFO,
                    "parry requested enemy=" + std::to_string(alert.source) + " skill=" + std::to_string(skillId));
            }
            ++alert.next;
            alert.asked = -1;
            break;
        }
      } catch (const std::exception& e) {
          alert.expired = true;
          HitFailure(c, e);
      }
    }
}

std::optional<easy_rotation::Position> VectorPosition(n::Runtime& r, n::Object* boxed) {
    if (!boxed) return std::nullopt;
    n::Require(r.TypeName(boxed) == "UnityEngine.Vector3", "World position type mismatch");
    struct Vector3 { float x, y, z; } vector{};
    std::memcpy(&vector, r.Payload(boxed, sizeof(vector)), sizeof(vector));
    if (!std::isfinite(vector.x) || !std::isfinite(vector.y) || !std::isfinite(vector.z)) return std::nullopt;
    return easy_rotation::Position{vector.x, vector.y, vector.z};
}

std::optional<easy_rotation::Position> WorldPosition(n::Runtime& r, const BulletBindings& b, n::Object* entity) {
    auto* transform = r.Invoke(b.transform, entity);
    return transform ? VectorPosition(r, r.Invoke(b.position, transform)) : std::nullopt;
}

ColliderBounds ReadCollider(n::Runtime& r, n::Object* object, bool config) {
    constexpr auto collisionType = "Lens.Gameplay.Modules.BigWorld.Config.Bullet.EBulletCollisionType";
    const int value = Number(r, object, r.Method(r.Api().v1.il2cpp_object_get_class(object),
        "get_collisionType", collisionType));
    const auto kind = value == r.Enum(collisionType, "Box") ? ColliderKind::Box :
        value == r.Enum(collisionType, "Sphere") ? ColliderKind::Sphere :
        value == r.Enum(collisionType, "Capsule") ? ColliderKind::Capsule : ColliderKind::Other;
    ColliderBounds bounds;
    const auto include = [&](n::Object* shape, std::string_view offset) {
        const auto size = VectorPosition(r, SkillConfig::Get(r, shape, "collisionSize", "UnityEngine.Vector3"));
        const auto origin = VectorPosition(r, SkillConfig::Get(r, shape, offset, "UnityEngine.Vector3"));
        if (size && origin)
            bounds.Include(kind, *size, *origin, SkillConfig::Float(r, shape, "radius"), SkillConfig::Float(r, shape, "height"));
    };
    include(object, "colliderOffset");
    if (config) {
        for (auto* key : SkillConfig::List(r, object, "keyBulletCollisionInfos", "Azur.Core.MMap.ConfigKeyFrameBulletCollisionInfo"))
            include(key, "offset");
    }
    return bounds;
}

void ReadBulletRules(n::Runtime& r, n::Object* data, BulletTrack& bullet) {
    auto* cfg = SkillConfig::Get(r, data, "bulletConfig", "Azur.Core.MMap.ConfigBulletConfig");
    if (!cfg || !SkillConfig::Valid(r, cfg)) return;
    if (SkillConfig::Bool(r, cfg, "collision")) {
        bullet.stationary = !bullet.parryable && SkillConfig::Float(r, cfg, "speed") <= 0.01f;
        bullet.bounds = ReadCollider(r, cfg, true);
    }
    constexpr auto when = "Lens.Gameplay.Modules.BigWorld.Config.Bullet.EBulletConditionType";
    constexpr auto what = "Lens.Gameplay.Modules.BigWorld.Config.Bullet.EBulletActionType";
    const int lifetime = r.Enum(when, "LifeTime");
    const int modify = r.Enum(what, "ModifyCollider");
    for (auto* rule : SkillConfig::List(r, cfg, "bulletLogicObjects", "Azur.Core.MMap.ConfigBulletLogicObject")) {
        const auto conditions = SkillConfig::List(r, rule, "conditionObjects", "Azur.Core.MMap.ConfigBulletConditionObject");
        // A distance, target or event condition cannot be predicted from age.
        if (conditions.size() != 1 ||
            r.Value<std::int32_t>(SkillConfig::Get(r, conditions[0], "conditionType", when)) != lifetime) continue;
        const double at = SkillConfig::Int(r, conditions[0], "lifeTime");
        for (auto* action : SkillConfig::List(r, rule, "actionObjects", "Azur.Core.MMap.ConfigBulletActionObject")) {
            if (r.Value<std::int32_t>(SkillConfig::Get(r, action, "actionType", what)) != modify) continue;
            auto* change = SkillConfig::Get(r, action, "actionModifyCollider", "Azur.Core.MMap.ConfigActionModifyCollider");
            if (change && SkillConfig::Bool(r, change, "collider"))
                bullet.enabledAt.push_back((at + SkillConfig::Int(r, action, "doDelayActionTime")) / 1000.0);
        }
    }
    std::sort(bullet.enabledAt.begin(), bullet.enabledAt.end());
}

void ReadBulletState(n::Runtime& r, n::Object* data, std::int32_t hero, BulletTrack& bullet, ProjectileSample& sample) {
    constexpr auto infoType = "Lens.Gameplay.Modules.BigWorld.BulletConditionHitInfo";
    constexpr auto hitType = "Lens.Gameplay.Modules.BigWorld.BulletHitParameter";
    auto* info = SkillConfig::Get(r, data, "bulletConditionInfo", infoType);
    if (!info) return;
    if (auto* hit = SkillConfig::Get(r, info, "bulletHitParameter", hitType)) {
        sample.collision = SkillConfig::Bool(r, hit, "collision");
        if (!*sample.collision) sample.life = SkillConfig::Float(r, data, "lifeTime");
        const auto shape = ReadCollider(r, hit, false);
        if (shape.radius > 0) bullet.bounds = shape;
    }
    if (auto* area = r.Ref(info, "m_preEntity", "System.Collections.Generic.Dictionary<System.Int32,Lens.Gameplay.Modules.BigWorld.EntityHandle>")) {
        const auto contains = r.Method(r.Api().v1.il2cpp_object_get_class(area), "ContainsKey", kBool, {kInt});
        sample.warned = r.Value<bool>(r.Invoke(contains, area, {&hero}));
        constexpr auto move = "Lens.Gameplay.Modules.BigWorld.Config.Bullet.EBulletMoveType";
        if (sample.warned && !bullet.parryable &&
            r.Value<std::int32_t>(SkillConfig::Get(r, data, "curBulletMoveType", move)) == r.Enum(move, "Line"))
            sample.lineSpeed = r.Read<float>(data, "m_curSpeed", "System.Single");
    }
}

struct LiveMarker { easy_rotation::MarkerShape shape; float scan{}; };
std::optional<LiveMarker> ReadMarker(n::Runtime& r, const MarkerBindings& b, n::Object* controller) {
    if (!controller) return std::nullopt;
    auto* effect = r.Read<n::Object*>(controller, b.effect);
    auto* transform = effect ? r.Invoke(b.effectTransform, effect) : nullptr;
    if (!transform) return std::nullopt;
    const auto center = VectorPosition(r, r.Invoke(b.position, transform));
    const auto forward = VectorPosition(r, r.Invoke(b.forward, transform));
    if (!center || !forward) return std::nullopt;
    const int kind = r.Read<std::int32_t>(controller, b.kind);
    easy_rotation::MarkerShape shape;
    shape.kind = kind == b.circle ? easy_rotation::MarkerKind::Circle :
        kind == b.rectangle ? easy_rotation::MarkerKind::Rectangle : easy_rotation::MarkerKind::Unknown;
    shape.center = *center;
    shape.forward = *forward;
    shape.radius = r.Read<float>(controller, b.radius);
    shape.angle = r.Read<float>(controller, b.angle);
    shape.width = r.Read<float>(controller, b.width);
    shape.height = r.Read<float>(controller, b.height);
    return LiveMarker{shape, r.Read<float>(controller, b.scan)};
}

std::vector<n::Object*> BulletMarkerControllers(n::Runtime& r, const MarkerBindings& b, n::Object* bullet) {
    std::vector<n::Object*> found;
    auto* logic = r.Read<n::Object*>(bullet, b.bulletLogic);
    if (!logic || !r.Is(logic, b.logicClass)) return found;
    const auto scan = [&](n::Object* list) {
        for (auto* trigger : r.Items(list, 128)) {
            if (!trigger || !r.Is(trigger, b.triggerClass) || !r.Read<bool>(trigger, b.triggerRunning)) continue;
            if (auto* controller = r.Read<n::Object*>(trigger, b.triggerController)) found.push_back(controller);
        }
    };
    scan(r.Read<n::Object*>(logic, b.triggers));
    for (auto* entry : r.Items(r.Read<n::Object*>(logic, b.logics), 128))
        if (entry) scan(r.Invoke(b.actions, entry));
    return found;
}

void TrackSkillMarkers(Context& c, n::Runtime& r, const Settings& settings,
    n::Object* heroHandle, easy_rotation::Position hero, n::Object* heroProperty,
    n::Object* heroInfo, std::int64_t tick, std::span<const MarkerSource> monsters) {
    if (!c.markerBindings) c.markerBindings.emplace(r);
    if (!c.bulletBindings) c.bulletBindings.emplace(r);
    const auto& m = *c.markerBindings;
    const auto& b = *c.bindings;
    const auto& t = *c.timelineBindings;
    const auto& d = *c.evadeBindings;
    const int heroSkill = Number(r, heroInfo, b.current);
    const int heroSlot = Number(r, heroInfo, d.curSlot);
    const bool busy = heroSkill > 0 && (heroSlot == d.skill1 || heroSlot == d.skill2 || heroSlot == d.ultimate);
    const bool evading = heroSkill > 0 && heroSlot == d.evadeSlot;
    const bool witch = c.witchTime.Active(tick);
    const bool rebound = r.Value<bool>(r.Invoke(t.rebound, heroInfo));
    std::unordered_set<std::string> seen;
    std::unordered_set<int> active;
    for (const auto& monster : monsters) {
        const int source = monster.id;
        auto* info = r.Invoke(b.sync, monster.data);
        auto* property = r.Invoke(b.property, monster.data);
        if (!info || !property) continue;
        int skillId = Number(r, info, b.current);
        if (skillId <= 0) continue;
        const int at = Number(r, info, t.enemyFrame);
        if (at < 0) continue;
        active.insert(source);
        auto& timeline = c.markerSkills[source];
        const bool restarted = timeline.id != skillId || at < timeline.frame;
        if (restarted) {
            // A restarted skill with the same ID is a new marker lifecycle.
            timeline = {};
            timeline.id = skillId;
        }
        timeline.frame = at;
        if (!timeline.loaded) {
            if (auto hits = ReadTimeline(c, r, b, t, property, skillId, &timeline.warnings)) {
                timeline.hits = std::move(*hits);
                timeline.loaded = true;
            }
        }
        if (!timeline.loaded || timeline.warnings.empty()) continue;
        bool ignoreMapped{};
        auto* skill = r.Invoke(b.skill, property, {&skillId, &ignoreMapped});
        auto* player = skill ? r.Invoke(b.player, skill) : nullptr;
        if (!player) continue;
        const auto behaviors = r.Items(r.Invoke(t.getPlayers, player), 512);
        for (const auto slot : timeline.warnings) {
            if (slot >= behaviors.size()) continue;
            auto* behavior = behaviors[slot];
            if (!behavior || !r.Is(behavior, t.warning)) continue;
            const int from = Number(r, behavior, t.start);
            const int to = Number(r, behavior, t.end);
            const int index = Number(r, behavior, t.behaviorIndex);
            if (from < 0 || to < from || at < from) continue;
            const auto key = std::to_string(source) + ":" + std::to_string(skillId) + ":" + std::to_string(index);
            auto found = c.markerTracks.find(key);
            if (restarted && found != c.markerTracks.end()) {
                c.markerTracks.erase(found);
                found = c.markerTracks.end();
            }
            if (at <= to) {
                auto* controller = r.Read<n::Object*>(behavior, m.skillController);
                const auto marker = ReadMarker(r, m, controller);
                if (marker) {
                    auto& track = c.markerTracks[key];
                    track.shape = marker->shape;
                    const auto window = easy_rotation::DamageWindow(to, timeline.hits);
                    track.hitFrom = window.hitFrom;
                    track.untilFrame = window.untilFrame;
                    found = c.markerTracks.find(key);
                }
            }
            if (found == c.markerTracks.end() || at > found->second.untilFrame) continue;
            seen.insert(key);
            auto& track = found->second;
            if (!easy_rotation::Covers(track.shape, hero)) { track.request = {}; continue; }
            const bool parryCovered = BlockAnswers(c, source);
            if (parryCovered || !track.request.Pending(at >= track.hitFrom - settings.dodgeLead - c.lateTicks,
                tick, c.lastThreatEvade) || tick - c.lastThreatEvade < 20 || witch || evading ||
                (busy && !settings.interrupt) || ParryProtects(c, settings, rebound, tick)) continue;
            int evadeSlot = d.evadeSlot;
            auto* evade = r.Invoke(d.bySlot, heroProperty, {&evadeSlot});
            int evadeSkill = evade ? Number(r, evade, d.skillId) : 0;
            if (evadeSkill <= 0) continue;
            int sub{};
            r.Invoke(b.follow, nullptr, {heroHandle, &evadeSkill, &sub});
            c.pendingEvade = evadeSkill;
            c.lastThreatEvade = tick;
            if (settings.logging) Log(c, CABBIRD_CORE_LOG_LEVEL_V1_INFO, "marker evade " + key);
        }
    }
    std::erase_if(c.markerTracks, [&seen](const auto& entry) { return !seen.contains(entry.first); });
    std::erase_if(c.markerSkills, [&active](const auto& entry) { return !active.contains(entry.first); });
}

void TrackBulletMarkers(Context& c, n::Runtime& r, const Settings& settings,
    n::Object* heroHandle, n::Object* bulletEntity, int bulletId,
    easy_rotation::Position position, easy_rotation::Position hero,
    int evadeSkill, bool busy, bool evading, bool witch, bool rebound, std::int64_t tick,
    std::unordered_set<std::string>& seen) {
    if (!c.markerBindings) c.markerBindings.emplace(r);
    const auto previous = c.bulletPositions.find(bulletId);
    const bool measured = previous != c.bulletPositions.end() && tick > previous->second.tick;
    const bool moving = measured && easy_rotation::Distance(previous->second.position, position) /
        (tick - previous->second.tick) > 0.1;
    c.bulletPositions[bulletId] = {position, tick};
    const auto controllers = BulletMarkerControllers(r, *c.markerBindings, bulletEntity);
    for (std::size_t i{}; i < controllers.size(); ++i) {
        const auto marker = ReadMarker(r, *c.markerBindings, controllers[i]);
        if (!marker || !easy_rotation::Covers(marker->shape, hero)) continue;
        const auto key = "bullet:" + std::to_string(bulletId) + ":" + std::to_string(i);
        seen.insert(key);
        auto& track = c.bulletMarkerTracks[key];
        track.shape = marker->shape;
        if (marker->shape.kind == easy_rotation::MarkerKind::Rectangle) continue;
        const bool imminent = marker->scan <= 0 || marker->scan >= settings.markerFill / 100.0f;
        const bool pending = track.request.Pending(imminent, tick, c.lastThreatEvade);
        if (!measured || moving || !pending || evadeSkill <= 0 ||
            tick - c.lastThreatEvade < 20 || witch || evading ||
            (busy && !settings.interrupt) || ParryProtects(c, settings, rebound, tick)) continue;
        int skill = evadeSkill, sub{};
        r.Invoke(c.bindings->follow, nullptr, {heroHandle, &skill, &sub});
        c.pendingEvade = skill;
        c.lastThreatEvade = tick;
        if (settings.logging) Log(c, CABBIRD_CORE_LOG_LEVEL_V1_INFO, "bullet marker evade " + key);
    }
}

void TrackBullets(Context& c, n::Runtime& r, const Settings& settings,
    n::Object* heroHandle, n::Object* heroEntity, n::Object* heroData,
    n::Object* heroProperty, n::Object* heroInfo, std::uint64_t heroId, std::int64_t tick) {
    if (!settings.autoParry) {
        c.bullets.clear(); c.bulletMarkerTracks.clear(); c.bulletPositions.clear(); return;
    }
    if (!c.bindings) c.bindings.emplace(r);
    if (!c.evadeBindings) c.evadeBindings.emplace(r, *c.bindings);
    if (!c.timelineBindings) c.timelineBindings.emplace(r);
    if (!c.bulletBindings) c.bulletBindings.emplace(r);
    const auto& b = *c.bindings;
    const auto& d = *c.evadeBindings;
    const auto& t = *c.timelineBindings;
    const auto& p = *c.bulletBindings;
    const auto hero = WorldPosition(r, p, heroEntity);
    if (!hero) return;
    const int heroSkill = Number(r, heroInfo, b.current);
    const int heroSlot = Number(r, heroInfo, d.curSlot);
    const bool rebound = r.Value<bool>(r.Invoke(t.rebound, heroInfo));
    const bool witch = c.witchTime.Active(tick);
    const bool busy = heroSkill > 0 && (heroSlot == d.skill1 || heroSlot == d.skill2 || heroSlot == d.ultimate);
    const bool evading = heroSkill > 0 && heroSlot == d.evadeSlot;
    int blockSlot = d.blockSlot, evadeSlot = d.evadeSlot;
    auto* block = r.Invoke(d.bySlot, heroProperty, {&blockSlot});
    auto* evade = r.Invoke(d.bySlot, heroProperty, {&evadeSlot});
    int blockSkill = block ? Number(r, block, d.skillId) : 0;
    const int heroConfig = Number(r, heroData, b.configId);
    if (blockSkill <= 0 && c.blockOf.contains(heroConfig)) blockSkill = c.blockOf.at(heroConfig);
    const int evadeSkill = evade ? Number(r, evade, d.skillId) : 0;
    std::unordered_set<int> seen;
    std::unordered_set<int> present, monsterIds, owned, seenMarkerBullets;
    std::vector<MarkerSource> monsters;
    std::unordered_set<std::string> seenMarkers;
    struct MarkerCandidate { int id{}; n::Object* entity{}; easy_rotation::Position position; };
    std::vector<MarkerCandidate> markerCandidates;
    struct Candidate { int id{}, owner{}; n::Object *entity{}, *data{}; };
    std::vector<Candidate> candidates;
    std::unordered_map<int, int> bulletOwners;
    const int heroCamp = Number(r, heroData, t.camp);
    for (auto* handle : r.Items(r.Invoke(p.all), 20000)) {
        if (!handle || !r.Value<bool>(r.Invoke(b.valid, handle))) continue;
        auto* entity = r.Invoke(b.entity, handle);
        if (!entity) continue;
        auto* data = r.Read<n::Object*>(entity, b.data);
        if (!data) continue;
        const int id = Number(r, data, b.entityId);
        if (id <= 0) continue;
        present.insert(id);
        if (r.Is(entity, p.monster)) {
            if (Number(r, data, t.camp) == heroCamp) {
                c.hostile.erase(id);
                continue;
            }
            monsterIds.insert(id);
            if (settings.markers) monsters.push_back({id, data});
            if (c.reseed) {
                const auto position = WorldPosition(r, p, entity);
                if (position && easy_rotation::Distance(*position, *hero) <= 25) {
                    auto* sync = r.Invoke(b.sync, data);
                    const int current = sync ? Number(r, sync, b.current) : 0;
                    const bool tracked = std::any_of(c.alertTracks.begin(), c.alertTracks.end(),
                        [id](const AlertTrack& alert) { return alert.source == id; });
                    if (current > 0) {
                        if (!tracked && c.alertTracks.size() < 64) {
                            AlertTrack alert{id};
                            alert.skill = current;
                            alert.seeded = true;
                            c.alertTracks.push_back(std::move(alert));
                        }
                        c.hostile.insert(id);
                    }
                }
            }
        }
        if (!r.Is(entity, p.bullet) || !r.Is(data, r.Class("Lens.Gameplay.Modules.BigWorld.BulletData")) ||
            Number(r, data, t.camp) == heroCamp) continue;
        const int owner = Number(r, data, p.owner);
        candidates.push_back({id, owner, entity, data});
        bulletOwners.emplace(id, owner);
    }
    c.reseed = false;
    for (const auto& candidate : candidates) {
        int owner = candidate.owner;
        bool hostile{}, monsterOwner{};
        for (int depth{}; depth < 4; ++depth) {
            owned.insert(owner);
            if (c.hostile.contains(owner)) hostile = true;
            if (monsterIds.contains(owner)) { monsterOwner = true; break; }
            const auto parent = bulletOwners.find(owner);
            if (parent == bulletOwners.end() || parent->second == owner) break;
            owner = parent->second;
        }
        if (!hostile && !(settings.markers && monsterOwner)) continue;
        const int id = candidate.id;
        auto* entity = candidate.entity;
        auto* data = candidate.data;
        const auto position = WorldPosition(r, p, entity);
        if (!position) continue;
        // Marker shapes can cover the hero even when their projectile origin
        // is outside the trajectory range or its owner never emitted an alert.
        if (settings.markers && monsterOwner) {
            markerCandidates.push_back({id, entity, *position});
            seenMarkerBullets.insert(id);
        }
        if (!hostile) continue;
        const double distance = easy_rotation::Distance(*position, *hero);
        if (distance > 40) continue;
        seen.insert(id);
        auto [it, inserted] = c.bullets.try_emplace(id);
        auto& bullet = it->second;
        ProjectileSample sample{*position, *hero, tick, settings.reach / 10.0};
        try {
            if (inserted) {
                bullet.parryable = r.Value<bool>(r.Invoke(p.rebound, data));
                ReadBulletRules(r, data, bullet);
            }
            ReadBulletState(r, data, static_cast<std::int32_t>(heroId), bullet, sample);
        } catch (const std::exception& e) {
            if (c.lastBulletFailure != e.what()) {
                Log(c, CABBIRD_CORE_LOG_LEVEL_V1_WARNING, std::string("projectile state unavailable: ").append(e.what()));
                c.lastBulletFailure = e.what();
            }
            // Keep the existing point-trajectory fallback when shape metadata
            // is unavailable. An explicit disabled collider still gates it.
        }
        sample.lead = (bullet.parryable ? settings.parryLead : settings.dodgeLead) + c.lateTicks;
        c.projectileWarning |= sample.warned;
        if (!bullet.Due(sample)) continue;
        if (bullet.parryable) {
            if (blockSkill <= 0 || rebound || c.heldBlock || evading || tick == c.lastThreatEvade ||
                (busy && !settings.interrupt)) continue;
            int index = c.windowSub.contains(blockSkill) ? c.windowSub.at(blockSkill) : 0;
            int skill = blockSkill;
            r.Invoke(b.follow, nullptr, {heroHandle, &skill, &index});
            c.heldBlock = HeldBlock{heroId, blockSkill, index, owner, -1, tick};
            c.hasHeldBlock.store(true);
        } else {
            if (!settings.projectiles) continue; // This switch gates dodging, never projectile parries.
            if (c.lastThreatEvade >= bullet.threat) { bullet.answered = true; continue; }
            if (evadeSkill <= 0 || tick - c.lastThreatEvade < 20 || witch || evading ||
                (busy && !settings.interrupt) || ParryProtects(c, settings, rebound, tick)) continue;
            int index{};
            int skill = evadeSkill;
            r.Invoke(b.follow, nullptr, {heroHandle, &skill, &index});
            c.pendingEvade = skill;
            c.lastThreatEvade = tick;
        }
        bullet.answered = true;
        if (settings.logging) Log(c, CABBIRD_CORE_LOG_LEVEL_V1_INFO,
            std::string(bullet.parryable ? "bullet parry " : "bullet evade ") + std::to_string(id));
    }
    for (const auto& candidate : markerCandidates) {
        try {
            TrackBulletMarkers(c, r, settings, heroHandle, candidate.entity, candidate.id, candidate.position,
                *hero, evadeSkill, busy, evading, witch, rebound, tick, seenMarkers);
            c.lastMarkerFailure.clear();
        } catch (const std::exception& e) {
            if (c.lastMarkerFailure != e.what()) {
                Log(c, CABBIRD_CORE_LOG_LEVEL_V1_WARNING,
                    std::string("bullet marker unavailable: ").append(e.what()));
                c.lastMarkerFailure = e.what();
            }
        }
    }
    std::erase_if(c.bullets, [&seen](const auto& entry) { return !seen.contains(entry.first); });
    std::erase_if(c.bulletPositions, [&seenMarkerBullets](const auto& entry) {
        return !seenMarkerBullets.contains(entry.first);
    });
    std::erase_if(c.bulletMarkerTracks, [&seenMarkers](const auto& entry) {
        return !seenMarkers.contains(entry.first);
    });
    std::erase_if(c.hostile, [&](int id) { return !present.contains(id) && !owned.contains(id); });
    if (settings.markers) {
        try {
            TrackSkillMarkers(c, r, settings, heroHandle, *hero, heroProperty, heroInfo, tick, monsters);
        } catch (const std::exception& e) {
            if (settings.logging) Log(c, CABBIRD_CORE_LOG_LEVEL_V1_WARNING,
                std::string("marker tracking unavailable: ").append(e.what()));
            c.markerTracks.clear(); c.markerSkills.clear();
        }
    } else { c.markerTracks.clear(); c.markerSkills.clear(); }
}

void TraceChanges(Context& c, n::Runtime& r, n::Object* data, n::Object* prop, n::Object* info, const Snapshot& s) {
    const auto& b = *c.bindings;
    if (!c.trace) c.trace.emplace(r, b);
    auto& t = *c.trace;
    auto* slot = r.Invoke(t.bySlot, prop, {&t.attackSlot});
    auto* player = slot ? r.Invoke(b.player, slot) : nullptr;
    const TraceValues values{s.hero, static_cast<std::int64_t>(s.entity), s.attackSkill,
        Number(r, prop, t.lastNormal), Number(r, prop, t.nextSlot), slot ? Number(r, slot, t.id) : -1,
        player ? Number(r, player, t.skillIndex) : -1, player ? Number(r, player, b.sub) : -1,
        s.cur, Number(r, info, t.curSlot), s.curSub, Number(r, info, t.last), Number(r, info, t.state),
        r.Value<bool>(r.Invoke(t.continuous, info)), s.contGroup, Number(r, info, t.groupIndex), s.nextId, s.nextIndex,
        r.Value<bool>(r.Invoke(t.rebound, info)), Number(r, info, t.reboundSkill), Number(r, info, t.reboundCount),
        c.witchTime.Active(s.frame)};
    if (auto* alive = r.Invoke(t.alive, data)) {
        const auto hp = r.Value<float>(r.Invoke(t.hp, alive));
        if (t.previous && (*t.previous)[1] == values[1] && t.lastHp && hp < *t.lastHp) {
            auto change = "tick=" + std::to_string(s.frame) + " hp=" +
                std::to_string(*t.lastHp) + "->" + std::to_string(hp);
            if (c.lastThreatEvade >= 0 && s.frame - c.lastThreatEvade <= 60)
                change += " ticks since evade request=" + std::to_string(s.frame - c.lastThreatEvade);
            if (c.heldBlock) change += c.heldBlock->opened ? " block window opened" : " block window unconfirmed";
            Log(c, CABBIRD_CORE_LOG_LEVEL_V1_INFO, change);
        }
        t.lastHp = hp;
    } else t.lastHp.reset();
    if (t.previous && *t.previous == values) return;
    auto line = "tick=" + std::to_string(s.frame) + " t=" + std::to_string(r.Value<float>(r.Invoke(t.time))) +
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

void ReseedThreats(Context& c) {
    c.blockAvailable = false;
    c.projectileWarning = false;
    c.alertTracks.clear();
    c.hostile.clear();
    c.bullets.clear();
    c.markerTracks.clear();
    c.markerSkills.clear();
    c.bulletMarkerTracks.clear();
    c.bulletPositions.clear();
    c.reseed = true;
}

void DropDefense(Context& c) {
    c.observeAlerts.store(false);
    { std::scoped_lock lock(c.alertMutex); c.alertCount = 0; }
    c.evadePolicy.Reset();
    c.witchTime = {};
    c.pendingEvade = 0;
    c.lastThreatEvade = -20;
    ReseedThreats(c);
}

void DropBlock(Context& c, n::Runtime& r, n::Object* handle, const Snapshot& s) {
    if (!c.heldBlock) return;
    if (s.entity == c.heldBlock->hero && s.cur == c.heldBlock->skill && s.curSub == c.heldBlock->sub) {
        const auto& t = *c.timelineBindings;
        int key = t.blockKey;
        if (!r.Value<bool>(r.Invoke(t.blockHeld, nullptr, {&key}))) {
            int skill = s.cur, release = s.curSub + 1;
            r.Invoke(c.bindings->follow, nullptr, {handle, &skill, &release});
        }
    }
    c.heldBlock.reset();
    c.hasHeldBlock.store(false);
}

void TakeAlerts(Context& c, n::Runtime& r, const Settings& settings) {
    c.observeAlerts.store(true);
    InstallAlertHook(c, r);
    std::array<AlertEvent, 64> alerts{};
    std::size_t alertCount{};
    {
        std::scoped_lock lock(c.alertMutex);
        alertCount = c.alertCount;
        std::copy_n(c.alerts.begin(), alertCount, alerts.begin());
        c.alertCount = 0;
    }
    for (std::size_t i{}; i < alertCount; ++i) {
        if (settings.logging) Log(c, CABBIRD_CORE_LOG_LEVEL_V1_INFO,
            "attack alert source=" + std::to_string(alerts[i].source) +
            (alerts[i].kind == c.alertStart ? " start" : " end"));
        auto found = std::find_if(c.alertTracks.begin(), c.alertTracks.end(), [&](const AlertTrack& track) {
            return track.source == alerts[i].source;
        });
        if (alerts[i].kind == c.alertEnd) {
            if (found != c.alertTracks.end()) found->endedAt = -2;
        } else if (found != c.alertTracks.end()) *found = {alerts[i].source};
        else if (c.alertTracks.size() < 64) c.alertTracks.push_back({alerts[i].source});
    }
}

void Sample(Context& c, n::Runtime& r, const Settings& settings) {
    c.battle.reset();
    if (!settings.logging) c.trace.reset();
    if (c.resetThreats.exchange(false)) {
        ResetSequence(c);
        c.starGate = {};
        c.trace.reset();
        DropDefense(c);
        c.lastGameTick = -1;
        c.lateTicks = 0;
        c.lastHeroEntity = 0;
    } else if (!settings.autoParry && !settings.logging) ReseedThreats(c);
    if (!c.bindings) c.bindings.emplace(r);
    const auto& b = *c.bindings;
    auto* handle = r.Invoke(b.controlled);
    if (!handle || !r.Value<bool>(r.Invoke(b.valid, handle))) {
        c.starGate = {};
        c.heldBlock.reset(); c.hasHeldBlock.store(false);
        DropDefense(c);
        return ResetSequence(c);
    }
    auto* entity = r.Invoke(b.entity, handle);
    auto* data = entity ? r.Read<n::Object*>(entity, b.data) : nullptr;
    if (!data) { c.starGate = {}; c.heldBlock.reset(); c.hasHeldBlock.store(false); DropDefense(c); return ResetSequence(c); }
    Snapshot s;
    s.hero = Number(r, data, b.configId);
    const bool chiyoHero = s.hero == easy_rotation::kChiyoHero;
    const bool s0 = settings.chiyoSkill && chiyoHero;
    if (PauseChiyo(c, r, s0, data)) {
        // Gate every automatic action on this hero, including #226 and defense.
        c.heldBlock.reset(); c.hasHeldBlock.store(false);
        DropDefense(c);
        return ResetSequence(c);
    }
    if (!settings.logging && !settings.autoEvade && !settings.autoParry && !settings.chiyo && !s0 && !settings.quickCharge && !c.heldBlock &&
        s.hero != easy_rotation::kFarantaHero) return ResetSequence(c);
    auto* prop = r.Invoke(b.property, data);
    auto* info = r.Invoke(b.sync, data);
    if (!prop || !info) { DropDefense(c); return ResetSequence(c); }
    s.entity = static_cast<std::uint32_t>(Number(r, data, b.entityId));
    if (c.lastHeroEntity && c.lastHeroEntity != s.entity) {
        DropDefense(c);
        c.heldBlock.reset(); c.hasHeldBlock.store(false);
        ResetSequence(c);
    }
    c.lastHeroEntity = s.entity;
    s.attackSkill = Number(r, prop, b.attack);
    s.contGroup = Number(r, info, b.group);
    // #226 uses game-time ticks for all request deadlines, including
    // Faranta's pending follow-up. Render FPS must not change the budget.
    const double gameTime = r.Value<double>(r.Invoke(b.gameTime));
    n::Require(std::isfinite(gameTime) && gameTime >= 0 && gameTime < 1000000000.0, "Game time unavailable");
    const auto gameTick = static_cast<std::int64_t>(std::floor(gameTime * 60.0));
    s.frame = gameTick;
    if (c.lastGameTick >= 0 && gameTick < c.lastGameTick) {
        ResetSequence(c);
        DropDefense(c);
        c.heldBlock.reset(); c.hasHeldBlock.store(false);
    }
    c.lateTicks = c.lastGameTick >= 0 ?
        static_cast<int>(std::clamp<std::int64_t>(gameTick - c.lastGameTick - 1, 0, 4)) : 0;
    c.lastGameTick = gameTick;
    bool inKibo{};
    const bool defend = settings.autoParry || settings.autoEvade || settings.logging;
    if (s0 || defend) {
        if (!c.kiboBattle) c.kiboBattle = r.Method("Lens.Gameplay.Modules.BigWorld.BattleManager",
            "IsInKiBoBattle", kBool, {}, true);
        inKibo = r.Value<bool>(r.Invoke(c.kiboBattle));
    }
    if (inKibo) DropDefense(c);
    else if (settings.logging || settings.autoParry) TakeAlerts(c, r, settings);
    if ((!inKibo && (defend || s0)) || (settings.chiyo && chiyoHero && !s0)) {
        if (!c.evadeBindings) c.evadeBindings.emplace(r, b);
    }
    if (defend && !inKibo) {
        const auto& d = *c.evadeBindings;
        const bool witch = r.Value<bool>(r.Invoke(d.witchTime, data));
        c.witchTime.Observe(gameTick, witch, witch ? r.Value<float>(r.Invoke(d.witchTimeLeft, data)) : 0);
    }
    const bool needPlayer = settings.chiyo || s0 || settings.quickCharge || settings.logging || settings.autoParry || c.heldBlock;
    auto* currentPlayer = SkillState(r, b, s, prop, info, needPlayer);
    if (c.pendingEvade && gameTick > c.lastThreatEvade) {
        if (gameTick - c.lastThreatEvade > 6 || !defend || inKibo) c.pendingEvade = 0;
        else if (s.cur == c.pendingEvade) {
            cabbird::plugins::usage::Used(16);
            c.pendingEvade = 0;
        }
    }
    if (c.pendingCancel && gameTick > c.cancelTick) {
        if (gameTick - c.cancelTick > 6 || !settings.chiyo || !chiyoHero) c.pendingCancel = 0;
        else if (s.cur == c.pendingCancel) {
            cabbird::plugins::usage::Used(2);
            c.pendingCancel = 0;
        }
    }
    if (!settings.autoParry || inKibo) DropBlock(c, r, handle, s);
    auto mode = chiyo::ChargeMode::Normal;
    if (s0 && !inKibo) {
        // Observe the actual Z opener before the native quick-charge pass.
        mode = RunChiyo(c, r, settings, s, handle, data, prop, info, currentPlayer, gameTick);
    }
    if (ChargeNative(c, r, settings, s, info, currentPlayer, mode)) {
        s.contGroup = Number(r, info, b.group);
        currentPlayer = SkillState(r, b, s, prop, info, true);
    }
    if (s0 && inKibo) {
        // Keep #226's independent manual charge run, not the S0 request
        // or any threats observed before entering the Kibo battle.
        ResetChiyo(c);
    }
    if (!s0) {
        if (settings.chiyo && chiyoHero)
            RunChiyo(c, r, settings, s, handle, data, prop, info, currentPlayer, gameTick);
        else c.chiyoRotation.Reset();
    }
    if (settings.logging) TraceChanges(c, r, data, prop, info, s);
    auto hit = c.rotation.Tick(s, settings.faranta);
    if (c.rotation.LastConfirmation() == easy_rotation::Rotation::Confirmation::Started)
        cabbird::plugins::usage::Used();
    if (settings.logging) {
        using Confirmation = easy_rotation::Rotation::Confirmation;
        const auto result = c.rotation.LastConfirmation();
        if (result != Confirmation::None)
            Log(c, CABBIRD_CORE_LOG_LEVEL_V1_INFO, "tick=" + std::to_string(s.frame) +
                (result == Confirmation::Started ? " follow-up started" : " follow-up timed out") +
                " skill=" + std::to_string(s.cur) + " index=" + std::to_string(s.curSub));
    }
    if (hit) {
        r.Invoke(b.follow, nullptr, {handle, &hit->id, &hit->index});
        c.rotation.Requested(*hit, s.frame);
        if (settings.logging)
            Log(c, CABBIRD_CORE_LOG_LEVEL_V1_INFO, "tick=" + std::to_string(s.frame) +
                " follow-up requested skill=" + std::to_string(hit->id) + " index=" + std::to_string(hit->index));
    }
    if (inKibo) return;
    if (settings.logging || settings.autoParry || c.heldBlock) {
        try {
            const auto tick = gameTick;
            TrackAlerts(c, r, settings, handle, data, prop, info, s.entity, s.cur, s.curSub, tick);
            std::erase_if(c.alertTracks, [tick](const AlertTrack& track) {
                return track.expired || (track.endedAt >= 0 && tick - track.endedAt > 10);
            });
            c.lastAlertFailure.clear();
        } catch (const std::exception& e) {
            if (c.lastAlertFailure != e.what()) {
                Log(c, CABBIRD_CORE_LOG_LEVEL_V1_WARNING,
                    std::string("attack timeline unavailable: ").append(e.what()));
                c.lastAlertFailure = e.what();
            }
            c.alertTracks.clear();
        }
    }
    c.projectileWarning = false;
    if (settings.autoParry) {
        try {
            const auto tick = gameTick;
            if (BattleActive(c, r, handle))
                TrackBullets(c, r, settings, handle, entity, data, prop, info, s.entity, tick);
            else if (!c.reseed) ReseedThreats(c);
        } catch (const std::exception& e) {
            if (settings.logging) Log(c, CABBIRD_CORE_LOG_LEVEL_V1_WARNING,
                std::string("bullet tracking unavailable: ").append(e.what()));
            c.bullets.clear();
        }
    } else c.bullets.clear();
    if (!settings.EvadeWarnings()) {
        c.evadePolicy.Reset();
        return;
    }
    if (!c.evadeBindings) c.evadeBindings.emplace(r, b);
    const auto& d = *c.evadeBindings;
    const int slot = Number(r, info, d.curSlot);
    bool warning = r.Value<bool>(r.Invoke(d.area, data));
    if (warning) {
        bool parryAnswers = false;
        if (!c.timelineBindings) c.timelineBindings.emplace(r);
        const auto& t = *c.timelineBindings;
        const bool rebound = r.Value<bool>(r.Invoke(t.rebound, info));
        parryAnswers = ParryProtects(c, settings, rebound, gameTick);
        auto* sourceHandle = r.Invoke(d.areaFrom, data);
        if (sourceHandle && r.Value<bool>(r.Invoke(b.valid, sourceHandle))) {
            auto* sourceEntity = r.Invoke(b.entity, sourceHandle);
            auto* sourceData = sourceEntity ? r.Read<n::Object*>(sourceEntity, b.data) : nullptr;
            if (sourceData) {
                const int source = Number(r, sourceData, b.entityId);
                parryAnswers = parryAnswers || BlockAnswers(c, source);
            }
        } else if (c.projectileWarning) {
            // A projectile can hold a warning long before its damage collider
            // opens. Leave the timing to its own track.
            warning = false;
            c.evadePolicy.Reset();
        }
        if (parryAnswers) c.evadePolicy.Reset();
        warning = warning && !parryAnswers;
    }
    if (warning && !c.perfectWindow) {
        c.perfectWindow = 0;
        if (d.configData && d.perfectFrame) {
            try {
                if (auto* config = r.Invoke(d.configData))
                    c.perfectWindow = std::clamp(r.Read<std::int32_t>(config, d.perfectFrame), 0, 120);
            } catch (const std::exception& e) {
                Log(c, CABBIRD_CORE_LOG_LEVEL_V1_WARNING,
                    std::string("perfect evade window unavailable: ").append(e.what()));
            }
        }
    }
    const bool activeSkill = s.cur > 0 &&
        (slot == d.skill1 || slot == d.skill2 || slot == d.ultimate);
    const easy_rotation::EvadeSample sample{s.entity, gameTick, warning,
        c.witchTime.Active(gameTick),
        activeSkill && !settings.interrupt,
        s.cur > 0 && slot == d.evadeSlot, c.perfectWindow.value_or(0), c.lastThreatEvade};
    if (!c.evadePolicy.ShouldCast(sample)) return;
    int evadeSlot = d.evadeSlot;
    auto* evadeSkill = r.Invoke(d.bySlot, prop, {&evadeSlot});
    if (!evadeSkill) return;
    int skillId = Number(r, evadeSkill, d.skillId);
    if (skillId <= 0) return;
    int index{};
    r.Invoke(b.follow, nullptr, {handle, &skillId, &index});
    c.evadePolicy.Requested(sample.tick);
    c.pendingEvade = skillId;
    c.lastThreatEvade = sample.tick;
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

CabbirdStatusV1 CABBIRD_CALL ReleaseHeldWork(void* raw, const CabbirdIl2CppApiV2* api) noexcept {
    auto& c = *static_cast<Context*>(raw);
    try {
        if (!c.heldBlock || !api) return Ok();
        n::Runtime r(*api, &c.metadata);
        if (!c.bindings) c.bindings.emplace(r);
        if (!c.timelineBindings) c.timelineBindings.emplace(r);
        const auto& b = *c.bindings;
        auto* handle = r.Invoke(b.controlled);
        Snapshot s;
        if (handle && r.Value<bool>(r.Invoke(b.valid, handle))) {
            auto* entity = r.Invoke(b.entity, handle);
            auto* data = entity ? r.Read<n::Object*>(entity, b.data) : nullptr;
            auto* info = data ? r.Invoke(b.sync, data) : nullptr;
            auto* property = data ? r.Invoke(b.property, data) : nullptr;
            if (info && property) {
                s.entity = static_cast<std::uint32_t>(Number(r, data, b.entityId));
                SkillState(r, b, s, property, info, true);
            }
        }
        DropBlock(c, r, handle, s);
        return Ok();
    } catch (const std::exception& e) {
        Log(c, CABBIRD_CORE_LOG_LEVEL_V1_WARNING, std::string("block release failed: ").append(e.what()));
        return Status(CABBIRD_STATUS_V1_FAILED);
    } catch (...) { return Status(CABBIRD_STATUS_V1_FAILED); }
}

CabbirdStatusV1 CABBIRD_CALL Cleanup(void* raw) noexcept {
    auto& c = *static_cast<Context*>(raw);
    c.running.store(false);
    c.observeAlerts.store(false);
    ResetSequence(c);
    DropDefense(c);
    c.starGate = {};
    if (!c.hasHeldBlock.load()) return Ok();
    return c.il2cpp->with_runtime_v2(c.il2cpp->user, ReleaseHeldWork, &c);
}

void CABBIRD_CALL Update(void* raw, double) noexcept {
    auto& c = *static_cast<Context*>(raw);
    try {
        Settings settings;
        { std::scoped_lock lock(c.mutex); settings = c.settings; }
        settings.logging = settings.logging && c.ui && c.ui->developer_mode_enabled &&
            c.ui->developer_mode_enabled(c.ui->user) != 0;
        cabbird::plugins::usage::EnabledMask(63, std::uint16_t((settings.faranta ? 1 : 0) | (settings.chiyo ? 2 : 0) |
            (settings.chiyoSkill ? 4 : 0) | (settings.quickCharge ? 8 : 0) |
            ((settings.autoEvade || settings.autoParry) ? 16 : 0) | (settings.autoParry ? 32 : 0)));
        if (!settings.logging && !settings.autoParry) {
            c.observeAlerts.store(false);
            static_cast<void>(ReleaseAlertHook(c));
            std::scoped_lock lock(c.alertMutex);
            c.alertCount = 0;
        }
        if (!c.running.load() || (!settings.faranta && !settings.chiyo && !settings.chiyoSkill && !settings.quickCharge && !settings.autoEvade && !settings.autoParry &&
            !settings.logging && !c.hasHeldBlock.load())) {
            c.resetThreats.store(true);
            c.failed.store(false);
            c.retry = {};
            return;
        }
        if (Clock::now() < c.retry) return;
        Tick tick{c, settings};
        const auto result = c.il2cpp->with_runtime_v2(c.il2cpp->user, GameWork, &tick);
        if (!Succeeded(result)) {
            c.resetThreats.store(true);
            if (!c.failed.exchange(true))
                Log(c, CABBIRD_CORE_LOG_LEVEL_V1_WARNING, "skill data callback unavailable");
        }
    } catch (...) {
        c.resetThreats.store(true);
        Log(c, CABBIRD_CORE_LOG_LEVEL_V1_WARNING, "update failed");
    }
}

void CABBIRD_CALL Draw(void* raw, const CabbirdUiServiceV1* ui) noexcept {
    auto& c = *static_cast<Context*>(raw);
    try {
        if (!ui || ui->struct_size < cabbird::plugins::kUiPrefixBytes || !ui->checkbox || !ui->text) return;
        const bool developer = ui->developer_mode_enabled && ui->developer_mode_enabled(ui->user) != 0;
        const WindowFrame frame(c.windows, c.window);
        if (!frame) return;
        Settings settings;
        std::shared_ptr<const std::vector<easy_rotation::QuickCharge::Hero>> chargeHeroes;
        { std::scoped_lock lock(c.mutex); settings = c.settings; chargeHeroes = c.chargeHeroes; }
        bool changed = false;
        int faranta = settings.faranta ? 1 : 0, autoEvade = settings.autoEvade ? 1 : 0;
        int autoParry = settings.autoParry ? 1 : 0, interrupt = settings.interrupt ? 1 : 0;
        int projectiles = settings.projectiles ? 1 : 0, markers = settings.markers ? 1 : 0;
        int rings = settings.rings ? 1 : 0;
        int logging = settings.logging ? 1 : 0;
        int chiyo = settings.chiyo ? 1 : 0;
        int chiyoSkill = settings.chiyoSkill ? 1 : 0;
        int quickCharge = settings.quickCharge ? 1 : 0;
        if (ui->checkbox(ui->user, StringView(c.text.Text("toggle.faranta", "Faranta - Normal attacks always follow up")),
                &faranta)) {
            settings.faranta = faranta != 0;
            changed = true;
        }
        if (ui->checkbox(ui->user, StringView(c.text.Text("toggle.chiyo", "Chiyo - Dodge-cancel into the third normal attack")),
                &chiyo)) {
            settings.chiyo = chiyo != 0;
            changed = true;
        }
        if (ui->checkbox(ui->user, StringView(c.text.Text("toggle.chiyo-skill", "Chiyo - Auto Skill2 and fire refill (S0 only)")),
                &chiyoSkill)) {
            settings.chiyoSkill = chiyoSkill != 0;
            changed = true;
        }
        if (ui->checkbox(ui->user, StringView(c.text.Text("toggle.quick-charge", "Quick charge attack")), &quickCharge)) {
            settings.quickCharge = quickCharge != 0;
            changed = true;
        }
        if (settings.quickCharge && chargeHeroes) {
            for (const auto& hero : *chargeHeroes) {
                const auto found = std::find(settings.chargeOff.begin(), settings.chargeOff.end(), hero.id);
                int enabled = found == settings.chargeOff.end() ? 1 : 0;
                if (ui->checkbox(ui->user, StringView(hero.label), &enabled)) {
                    if (enabled && found != settings.chargeOff.end()) { *found = 0; changed = true; }
                    if (!enabled && found == settings.chargeOff.end()) {
                        const auto slot = std::find(settings.chargeOff.begin(), settings.chargeOff.end(), 0);
                        if (slot != settings.chargeOff.end()) { *slot = hero.id; changed = true; }
                    }
                }
            }
        }
        if (ui->checkbox(ui->user, StringView(c.text.Text("toggle.auto-evade", "Auto evade on perfect-evade warning")),
                &autoEvade)) {
            settings.autoEvade = autoEvade != 0;
            changed = true;
        }
        if (ui->checkbox(ui->user, StringView(c.text.Text("toggle.auto-parry", "Auto defend against enemy attacks")),
                &autoParry)) {
            settings.autoParry = autoParry != 0;
            changed = true;
        }
        if ((settings.autoParry || settings.autoEvade) &&
            ui->checkbox(ui->user, StringView(c.text.Text("toggle.interrupt", "Interrupt combat skills for defense")),
                &interrupt)) {
            settings.interrupt = interrupt != 0;
            changed = true;
        }
        if (settings.autoParry) {
            float lead = static_cast<float>(settings.parryLead);
            if (ui->slider_float && ui->slider_float(ui->user, StringView(c.text.Text("setting.parry-lead", "Parry lead (ticks)")),
                    &lead, 1.0f, 30.0f)) {
                settings.parryLead = std::clamp(static_cast<int>(std::lround(lead)), 1, 30);
                changed = true;
            }
            int dodgeRange = settings.dodgeRange ? 1 : 0;
            if (!settings.autoEvade && ui->checkbox(ui->user, StringView(c.text.Text("toggle.dodge-range",
                    "Evade perfect-evade warnings with auto defense")), &dodgeRange)) {
                settings.dodgeRange = dodgeRange != 0;
                changed = true;
            }
            float dodgeLead = static_cast<float>(settings.dodgeLead);
            if (ui->slider_float && ui->slider_float(ui->user, StringView(c.text.Text("setting.dodge-lead", "Dodge lead (ticks)")),
                    &dodgeLead, 0.0f, 15.0f)) {
                settings.dodgeLead = std::clamp(static_cast<int>(std::lround(dodgeLead)), 0, 15);
                changed = true;
            }
            if (ui->checkbox(ui->user, StringView(c.text.Text("toggle.projectiles", "Dodge enemy projectiles")),
                    &projectiles)) {
                settings.projectiles = projectiles != 0;
                changed = true;
            }
            if (ui->checkbox(ui->user, StringView(c.text.Text("toggle.rings", "Evade red rings and other unparryable attacks")),
                    &rings)) {
                settings.rings = rings != 0;
                changed = true;
            }
            if (settings.projectiles && ui->slider_float) {
                float reach = static_cast<float>(settings.reach) / 10.0f;
                if (ui->slider_float(ui->user, StringView(c.text.Text("setting.reach", "Projectile reach (m)")),
                        &reach, 0.5f, 4.0f)) {
                    settings.reach = std::clamp(static_cast<int>(std::lround(reach * 10.0f)), 5, 40);
                    changed = true;
                }
            }
            if (ui->checkbox(ui->user, StringView(c.text.Text("toggle.markers", "Evade ground markers")),
                    &markers)) {
                settings.markers = markers != 0;
                changed = true;
            }
            if (settings.markers && ui->slider_float) {
                float fill = static_cast<float>(settings.markerFill);
                if (ui->slider_float(ui->user, StringView(c.text.Text("setting.marker-fill", "Marker fill (%)")),
                        &fill, 50.0f, 99.0f)) {
                    settings.markerFill = std::clamp(static_cast<int>(std::lround(fill)), 50, 99);
                    changed = true;
                }
            }
        }
        if (developer && ui->checkbox(ui->user, StringView(c.text.Text("toggle.logging", "Log skill state")), &logging)) {
            settings.logging = logging != 0;
            changed = true;
        }
        if (c.failed.load()) ui->text(ui->user, StringView(c.text.Text("error.native", "Skill data unavailable, check the log")));
        if (changed) {
            std::scoped_lock lock(c.mutex);
            c.settings = settings;
            Json chargeOff = Json::array();
            for (const auto hero : settings.chargeOff) if (hero > 0) chargeOff.push_back(hero);
            c.config.Queue(Json{{"faranta", settings.faranta}, {"autoEvade", settings.autoEvade},
                {"autoParry", settings.autoParry}, {"dodgeRange", settings.dodgeRange}, {"parryLead", settings.parryLead},
                {"dodgeLead", settings.dodgeLead}, {"reach", settings.reach},
                {"projectiles", settings.projectiles}, {"markers", settings.markers},
                {"rings", settings.rings},
                {"markerFill", settings.markerFill}, {"interrupt", settings.interrupt},
                {"logging", settings.logging}, {"chiyo", settings.chiyo}, {"chiyoSkill", settings.chiyoSkill},
                {"quickCharge", settings.quickCharge}, {"quickChargeOff", std::move(chargeOff)}});
        }
    } catch (...) { Log(c, CABBIRD_CORE_LOG_LEVEL_V1_WARNING, "draw failed"); }
}

CabbirdStatusV1 CABBIRD_CALL Load(const CabbirdHostApiV1* host, void** output) noexcept {
    if (!host || !output) return Status(CABBIRD_STATUS_V1_INVALID_ARGUMENT);
    *output = nullptr;
    try {
        auto c = std::make_unique<Context>(host);
        c->core = Query<CabbirdCoreServiceV1>(host, CABBIRD_CORE_SERVICE_V1_ID);
        c->ui = Query<CabbirdUiServiceV1>(host, CABBIRD_UI_SERVICE_V1_ID);
        const auto api = Host(host).Query<CabbirdIl2CppServiceV2>(CABBIRD_IL2CPP_SERVICE_V2_ID, 2);
        c->il2cpp = api && api->struct_size >= sizeof(*api.get()) ? api.get() : nullptr;
        c->windows = Query<CabbirdWindowServiceV1>(host, CABBIRD_WINDOW_SERVICE_V1_ID);
        c->hooks = Query<CabbirdUnityMethodHookServiceV1>(host, CABBIRD_UNITY_METHOD_HOOK_SERVICE_V1_ID);
        c->lifecycle = Query<CabbirdGameLifecycleServiceV1>(host, CABBIRD_GAME_LIFECYCLE_SERVICE_V1_ID);
        if (!c->core || !c->core->log || !c->il2cpp || !c->il2cpp->with_runtime_v2 ||
            !c->windows || !c->windows->register_window || !c->windows->release_window || !c->windows->begin ||
            !c->windows->end || !c->hooks || !c->hooks->create || !c->hooks->refresh ||
            !c->hooks->release || !c->hooks->begin_callback || !c->hooks->end_callback ||
            !c->hooks->with_runtime || !c->lifecycle || !c->lifecycle->register_stop_cleanup ||
            !c->lifecycle->unregister_stop_cleanup) return Status(CABBIRD_STATUS_V1_UNAVAILABLE);
        auto status = c->config.Bind(host, "easy-rotation-settings", Json{
            {"type", "object"}, {"additionalProperties", false},
            // #155 wrote only these two keys. Accept the #226/#288 spelling
            // on input; continue saving one canonical set of native options.
            {"required", Json::array({"faranta", "logging"})},
            {"properties", Json{
                {"faranta", {{"type", "boolean"}}},
                {"autoEvade", {{"type", "boolean"}}},
                {"autoParry", {{"type", "boolean"}}},
                {"parryLead", {{"type", "integer"}, {"minimum", 1}, {"maximum", 30}}},
                {"dodgeLead", {{"type", "integer"}, {"minimum", 0}, {"maximum", 15}}},
                {"reach", {{"type", "integer"}, {"minimum", 5}, {"maximum", 40}}},
                {"projectileDistance", {{"type", "number"}, {"minimum", 0.5}, {"maximum", 4.0}}},
                {"dodgeRange", {{"type", "boolean"}}},
                {"dodgeProjectiles", {{"type", "boolean"}}},
                {"dodgeRings", {{"type", "boolean"}}},
                {"dodgeMarkers", {{"type", "boolean"}}},
                {"interruptSkills", {{"type", "boolean"}}},
                {"projectiles", {{"type", "boolean"}}},
                {"rings", {{"type", "boolean"}}},
                {"markers", {{"type", "boolean"}}},
                {"markerFill", {{"type", "integer"}, {"minimum", 50}, {"maximum", 99}}},
                {"interrupt", {{"type", "boolean"}}},
                {"chiyo", {{"type", "boolean"}}},
                {"chiyoSkill", {{"type", "boolean"}}},
                {"cancelFaranta", {{"type", "boolean"}}},
                {"quickCharge", {{"type", "boolean"}}},
                {"quickChargeOff", {{"type", "array"}, {"maxItems", 64}, {"uniqueItems", true},
                    {"items", {{"type", "integer"}, {"minimum", 1}, {"maximum", 2147483647}}}}},
                {"logging", {{"type", "boolean"}}}}}});
        if (!Succeeded(status)) return status;
        try {
            if (const auto saved = c->config.Read()) {
                c->settings.faranta = saved->value("faranta", false);
                c->settings.autoParry = saved->value("autoParry", false);
                // #226 stored a subordinate switch. Older native releases
                // used the independent switch and had no subordinate default.
                c->settings.autoEvade = saved->value("autoEvade", false);
                c->settings.dodgeRange = saved->value("dodgeRange", !saved->contains("autoEvade"));
                c->settings.parryLead = std::clamp(saved->value("parryLead", 4), 1, 30);
                c->settings.dodgeLead = std::clamp(saved->value("dodgeLead", 2), 0, 15);
                const auto metres = saved->value("projectileDistance", 1.0);
                c->settings.reach = std::clamp(saved->value("reach", static_cast<int>(std::lround(metres * 10))), 5, 40);
                c->settings.projectiles = saved->value("projectiles", saved->value("dodgeProjectiles", true));
                c->settings.rings = saved->value("rings", saved->value("dodgeRings", true));
                c->settings.markers = saved->value("markers", saved->value("dodgeMarkers", true));
                c->settings.markerFill = std::clamp(saved->value("markerFill", 95), 50, 99);
                c->settings.interrupt = saved->value("interrupt", saved->value("interruptSkills", false));
                c->settings.chiyo = saved->value("chiyo", saved->value("cancelFaranta", false));
                c->settings.chiyoSkill = saved->value("chiyoSkill", false);
                c->settings.quickCharge = saved->value("quickCharge", false);
                if (const auto off = saved->find("quickChargeOff"); off != saved->end()) {
                    std::size_t at = 0;
                    if (!off->is_array()) throw std::invalid_argument("Invalid quick charge exclusions");
                    for (const auto& hero : *off) {
                        const auto id = hero.get<std::int32_t>();
                        if (!hero.is_number_integer() || id <= 0 || hero != id)
                            throw std::invalid_argument("Invalid quick charge hero");
                        auto& ids = c->settings.chargeOff;
                        if (std::find(ids.begin(), ids.end(), id) != ids.end()) continue;
                        if (at == ids.size()) throw std::invalid_argument("Too many quick charge exclusions");
                        ids[at++] = id;
                    }
                }
                c->settings.logging = saved->value("logging", false);
            }
        } catch (...) {
            c->settings = {};
            Log(*c, CABBIRD_CORE_LOG_LEVEL_V1_WARNING, "saved settings are invalid, using defaults");
        }
        status = c->lifecycle->register_stop_cleanup(c->lifecycle->user, Cleanup, c.get(), &c->cleanup);
        if (!Succeeded(status)) return status;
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
        spec.initial_width = 360; spec.initial_height = 350;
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
        c.observeAlerts.store(false);
        auto result = ReleaseAlertHook(c);
        if (c.cleanup.id) {
            const auto cleanup = c.lifecycle->unregister_stop_cleanup(c.lifecycle->user, c.cleanup);
            if (Succeeded(cleanup) || cleanup.code == CABBIRD_STATUS_V1_NOT_FOUND) c.cleanup = {};
            else if (Succeeded(result)) result = cleanup;
        }
        const bool saved = c.config.Stop();
        if (c.window.id) {
            const auto window = c.windows->release_window(c.windows->user, c.window);
            if (Succeeded(window) || window.code == CABBIRD_STATUS_V1_NOT_FOUND) c.window = {};
            else if (Succeeded(result)) result = window;
        }
        return saved ? result : Status(CABBIRD_STATUS_V1_FAILED);
    } catch (...) { return Status(CABBIRD_STATUS_V1_FAILED); }
}

void CABBIRD_CALL Unload(void* raw) noexcept { try { delete static_cast<Context*>(raw); } catch (...) {} }
} // namespace

CABBIRD_SDK_EXPORT CabbirdStatusV1 CABBIRD_CALL CabbirdPluginEntryV1(CabbirdPluginDescriptorV1* descriptor) {
    if (!descriptor || descriptor->struct_size < sizeof(*descriptor) || descriptor->api_major != CABBIRD_PLUGIN_API_V1_MAJOR)
        return Status(CABBIRD_STATUS_V1_INVALID_ARGUMENT);
    *descriptor = {sizeof(*descriptor), CABBIRD_PLUGIN_API_V1_MAJOR, CABBIRD_PLUGIN_API_V1_MINOR,
        StringView("cabbird.easy-rotation"), StringView("Easy Rotation"), StringView("Cabbird / Compeador / ken1882 / qingsiweisan / CarolBicsi"),
        StringView("1.2.4"), Load, Start, Stop, Unload, Update, Draw};
    cabbird::plugins::usage::Attach(*descriptor);
    return Ok();
}
