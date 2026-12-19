// SPDX-License-Identifier: AGPL-3.0-only
// Native port of the charge-stage discovery in upstream EasyRotation PR #226.
#pragma once

#include "rotation.hpp"
#include "cabbird/plugin_support/native_runtime.hpp"
#include <chrono>
#include <functional>
#include <limits>
#include <map>
#include <string>
#include <vector>

namespace easy_rotation {
struct ChargeStage { int from{}, to{}, stop{}; FollowUp target; };
struct ChargeShape {
    std::optional<ChargeStage> first, last;
    std::optional<int> hit, loop;
    std::optional<ChargeStage> Finish(int skill, int index) const {
        if (!first || !last || (first->target.id == last->target.id && first->target.index == last->target.index) ||
            (last->target.id == skill && last->target.index == index) || (hit && *hit < last->to)) return {};
        auto result = *last;
        if (!loop) result.stop = result.to;
        else if (*loop >= result.from && *loop < result.to) result.stop = *loop;
        else return {};
        return result;
    }
};

class QuickCharge {
public:
    struct Hero { int id{}; std::string label; };
    using Error = std::function<void(std::string_view)>;
    const std::vector<Hero>& Heroes() const noexcept { return heroes_; }
    bool Listed() const noexcept { return listed_; }

    // Only primitive IDs/names/config snapshots survive a Game callback.
    void Scan(cabbird::plugins::native::Runtime& r, const Error& error) {
        if (listed_) return;
        if (!started_) {
            started_ = true;
            constexpr auto table = "Azur.Gameplay.Table.TDHeroTable";
            for (auto* id : r.Items(r.Invoke(r.Method(table, "GetAllHeroList", "@ref", {}, true)), 4096))
                ids_.push_back(r.Value<std::int32_t>(id));
            std::sort(ids_.begin(), ids_.end());
            ids_.erase(std::unique(ids_.begin(), ids_.end()), ids_.end());
        }
        const auto deadline = std::chrono::steady_clock::now() + std::chrono::milliseconds(2);
        do {
            if (!scanning_) {
                if (at_ == ids_.size()) { listed_ = true; return; }
                const int id = ids_[at_++];
                try { scanning_ = ReadHero(r, id); }
                catch (const std::exception& e) { error(e.what()); }
            } else if (scanning_->at == scanning_->skills.size()) scanning_.reset();
            else {
                const int skill = scanning_->skills[scanning_->at++];
                const auto& stages = Stages(r, skill, error);
                if (std::any_of(stages.begin(), stages.end(), [](const auto& s) { return s.has_value(); })) {
                    supported_.insert(scanning_->hero.id);
                    heroes_.push_back(scanning_->hero);
                    scanning_.reset();
                }
            }
        } while (std::chrono::steady_clock::now() < deadline);
    }

    bool Advance(cabbird::plugins::native::Runtime& r, const Snapshot& s,
        int frame, cabbird::plugins::native::Object* player, cabbird::plugins::native::Object* sync,
        bool enabled, const Error& error) {
        if (!enabled || !listed_ || !supported_.contains(s.hero) || !player || s.cur <= 0 || s.curSub < 0) {
            run_.reset(); return false;
        }
        if (!run_ || run_->entity != s.entity || run_->skill != s.cur || run_->index != s.curSub ||
            (frame < run_->frame && (!run_->stop || frame < *run_->stop)))
            run_ = Run{s.entity, s.cur, s.curSub, frame};
        run_->frame = frame;
        if (run_->done) return false;
        run_->done = true;
        const auto& stages = Stages(r, s.cur, error);
        if (static_cast<std::size_t>(s.curSub) >= stages.size() || !stages[s.curSub]) return false;
        const auto stage = *stages[s.curSub];
        run_->stop = stage.stop;
        constexpr auto type = "Lens.Gameplay.Modules.BigWorld.SkillPlayer";
        const auto sub = r.Method(type, "get_subSkillPlayer", "Lens.Gameplay.Modules.BigWorld.ISubSkillPlayer");
        const auto currentFrame = r.Method("Lens.Gameplay.Modules.BigWorld.ISubSkillPlayer", "GetCurrentFrame", "System.Int32");
        const auto index = r.Method(type, "get_currentSubSkillIndex", "System.Int32");
        const auto update = r.Method(type, "Update", "System.Void", {"System.Single"});
        const auto currentSkill = r.Method("Lens.Gameplay.Modules.BigWorld.SkillSyncInfo", "get_curSkillId", "System.Int32");
        auto* step = r.Invoke(sub, player);
        if (!step) return false;
        int at = r.Value<std::int32_t>(r.Invoke(currentFrame, step));
        cabbird::plugins::native::Require(at >= 0, "Negative charge frame");
        const std::int64_t limit = 2LL * (stage.stop - at) + 4;
        std::int64_t updates{};
        while (at < stage.stop && updates < limit) {
            float dt = 1.0f / 60.0f;
            r.Invoke(update, player, {&dt});
            ++updates;
            step = r.Invoke(sub, player);
            if (!step || r.Value<std::int32_t>(r.Invoke(index, player)) != s.curSub ||
                r.Value<std::int32_t>(r.Invoke(currentSkill, sync)) != s.cur) return true;
            at = r.Value<std::int32_t>(r.Invoke(currentFrame, step));
        }
        cabbird::plugins::native::Require(at >= stage.stop, "Charge update stopped before its authored stage");
        return updates != 0;
    }
    void ResetRun() noexcept { run_.reset(); }
    void StopScan() noexcept { listed_ = true; scanning_.reset(); }

private:
    using Runtime = cabbird::plugins::native::Runtime;
    using Object = cabbird::plugins::native::Object;
    struct ScanHero { Hero hero; std::vector<int> skills; std::size_t at{}; };
    struct Run { std::uint64_t entity{}; int skill{}, index{}, frame{}; std::optional<int> stop; bool done{}; };
    Object* Get(Runtime& r, Object* object, std::string_view name, std::string_view type) {
        return r.Invoke(r.Method(r.Api().v1.il2cpp_object_get_class(object), std::string("get_") + std::string(name), type), object);
    }
    int Int(Runtime& r, Object* object, std::string_view name) {
        return r.Value<std::int32_t>(Get(r, object, name, "System.Int32"));
    }
    bool Valid(Runtime& r, Object* object) { return r.Value<bool>(Get(r, object, "isValidConfig", "System.Boolean")); }
    std::vector<Object*> Array(Runtime& r, Object* array, std::string_view itemType) {
        const auto count = Int(r, array, "Count");
        cabbird::plugins::native::Require(count >= 0 && count <= 4096, "Charge config array exceeds traversal bound");
        const auto item = r.Method(r.Api().v1.il2cpp_object_get_class(array), "get_Item", itemType, {"System.Int32"});
        std::vector<Object*> result;
        for (int i = 0; i < count; ++i) result.push_back(r.Invoke(item, array, {&i}));
        return result;
    }
    Object* Config(Runtime& r, Object* reference) {
        auto* object = r.Invoke(r.Method("Azur.Core.MMap.ConfigUObjectTable", "GetConfigObject",
            "Azur.Core.MMap.ConfigObject", {"Azur.Core.MMap.UObjectId"}, true), nullptr, {r.Payload(reference)});
        cabbird::plugins::native::Require(r.Value<bool>(Get(r, object, "isValid", "System.Boolean")), "Invalid charge config reference");
        return object;
    }
    std::string ConfigType(Runtime& r, Object* object) {
        auto* type = Get(r, object, "runtimeType", "System.Type");
        auto name = r.View().ReadString(r.Invoke(r.Method("System.Type", "get_FullName", "System.String"), type));
        cabbird::plugins::native::Require(name.has_value(), "Charge config type unavailable");
        return *name;
    }
    Object* Wrap(Runtime& r, Object* object, const std::string& type) {
        auto* cls = r.Class(type);
        auto* boxed = r.New(cls, false);
        static_cast<void>(r.Payload(boxed, sizeof(std::int32_t)));
        auto pointer = r.Read<std::int32_t>(object, "pointerOffset", "System.Int32");
        r.Invoke(r.Method(cls, "set_pointerOffset", "System.Void", {"System.Int32"}), boxed, {&pointer});
        cabbird::plugins::native::Require(Valid(r, boxed), "Charge config wrapper is invalid");
        return boxed;
    }
    std::vector<std::optional<ChargeStage>> ReadStages(Runtime& r, int skill) {
        auto* control = r.Invoke(r.Method("Lens.Gameplay.Modules.BigWorld.SkillConfigManager", "GetById",
            "Azur.Core.MMap.ConfigSkillControlData", {"System.Int32"}, true), nullptr, {&skill});
        if (!Valid(r, control)) return {};
        cabbird::plugins::native::Require(Int(r, control, "skillId") == skill, "Charge skill config ID mismatch");
        std::vector<std::optional<ChargeStage>> result;
        const int charging = r.Enum("Lens.Gameplay.Modules.BigWorld.ESkillEventType", "Charging");
        auto* players = Get(r, control, "skillPlayers", "Azur.Core.Collection.ConfigArray<Azur.Core.MMap.ConfigSkillPlayerData>");
        for (auto* player : Array(r, players, "Azur.Core.MMap.ConfigSkillPlayerData")) {
            ChargeShape shape;
            auto* tracks = Get(r, player, "skillTrackDatas", "Azur.Core.Collection.ConfigArray<Azur.Core.MMap.UObjectId>");
            for (auto* ref : Array(r, tracks, "Azur.Core.MMap.UObjectId")) {
                auto* object = Config(r, ref);
                const auto trackType = ConfigType(r, object);
                cabbird::plugins::native::Require(trackType == "Azur.Core.MMap.ConfigBehaviorlineTrackControlData", "Charge track type mismatch");
                auto* track = Wrap(r, object, trackType);
                auto* lines = Get(r, track, "behaviorlineControl", "Azur.Core.Collection.ConfigArray<Azur.Core.MMap.ConfigBehaviorlineControlData>");
                for (auto* line : Array(r, lines, "Azur.Core.MMap.ConfigBehaviorlineControlData")) {
                    auto* behaviors = Get(r, line, "behaviorList", "Azur.Core.Collection.ConfigArray<Azur.Core.MMap.UObjectId>");
                    for (auto* refBehavior : Array(r, behaviors, "Azur.Core.MMap.UObjectId")) {
                        auto* source = Config(r, refBehavior);
                        const auto type = ConfigType(r, source);
                        if (type != "Azur.Core.MMap.ConfigEventBridgeBehaviorData" && type != "Azur.Core.MMap.ConfigLoopBehaviorData" &&
                            !type.starts_with("Azur.Core.MMap.ConfigInjectToTarget")) continue;
                        auto* behavior = Wrap(r, source, type);
                        const auto from = Int(r, behavior, "startFrame");
                        if (type == "Azur.Core.MMap.ConfigEventBridgeBehaviorData") {
                            if (r.Value<std::int32_t>(Get(r, behavior, "bridge", "Lens.Gameplay.Modules.BigWorld.ESkillEventType")) != charging) continue;
                            const auto length = Int(r, behavior, "frameCount");
                            cabbird::plugins::native::Require(from >= 0 && length > 0 && from <= std::numeric_limits<int>::max()-length, "Invalid charge stage frames");
                            ChargeStage stage{from, from+length, 0, {Int(r, behavior, "skillId"), Int(r, behavior, "skillIndex")}};
                            if (!shape.first || from < shape.first->from) shape.first = stage;
                            if (!shape.last || from > shape.last->from) shape.last = stage;
                        } else if (type == "Azur.Core.MMap.ConfigLoopBehaviorData") {
                            if (!shape.loop || from < *shape.loop) shape.loop = from;
                        } else if (!shape.hit || from < *shape.hit) shape.hit = from;
                    }
                }
            }
            result.push_back(shape.Finish(skill, static_cast<int>(result.size())));
        }
        return result;
    }
    const std::vector<std::optional<ChargeStage>>& Stages(Runtime& r, int skill, const Error& error) {
        const auto [it, fresh] = stages_.try_emplace(skill);
        if (fresh) {
            try { it->second = ReadStages(r, skill); }
            catch (const std::exception& e) { error(std::string("Charge skill ")+std::to_string(skill)+": "+e.what()); }
        }
        return it->second;
    }
    ScanHero ReadHero(Runtime& r, int id) {
        bool warn = false;
        auto* row = r.Invoke(r.Method("Azur.Gameplay.Table.TDHeroTable", "GetData", "Azur.Gameplay.Table.TDHero",
            {"System.Int32", "System.Boolean"}, true), nullptr, {&id, &warn});
        ScanHero result; result.hero = {id, std::to_string(id)};
        auto* name = Get(r, row, "name", "Lens.Gameplay.Modules.BigWorld.Config.LangString");
        auto text = name ? r.View().ReadString(Get(r, name, "value", "System.String")) : std::nullopt;
        if (!text || text->empty()) text = r.View().ReadString(Get(r, row, "englishName", "System.String"));
        if (text && !text->empty()) result.hero.label = *text;
        result.hero.label += "###charge-" + std::to_string(id);
        std::set<int> skills;
        skills.insert(Int(r, row, "attackSkill"));
        for (const auto property : {"skillList", "aerialSkillList", "backupSkillList"})
            for (auto* value : r.Items(Get(r, row, property, "@ref"), 4096)) skills.insert(r.Value<std::int32_t>(value));
        skills.erase(0);
        result.skills.assign(skills.begin(), skills.end());
        return result;
    }
    bool started_{}, listed_{};
    std::size_t at_{};
    std::vector<int> ids_;
    std::optional<ScanHero> scanning_;
    std::vector<Hero> heroes_;
    std::set<int> supported_;
    std::map<int, std::vector<std::optional<ChargeStage>>> stages_;
    std::optional<Run> run_;
};
} // namespace easy_rotation
