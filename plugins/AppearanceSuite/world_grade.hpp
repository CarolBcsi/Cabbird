// The private grade projection is compiled only into AppearanceSuite.
ManagedObject* ListItem(ManagedObject* list, std::uint32_t index, std::string_view shape, std::string& error);
// Included in the suite's local_tuning namespace after the managed helpers.
namespace tuning {
using grade::Id;
struct Bindings {
    const void *rows{}, *effect{}, *set_star{}, *transmit{}, *multi{}, *has{}, *add{}, *release{};
    const void *skills{}, *slot{}, *base{}, *replace{};
    void *event{}, *defaults{}, *empty{}, *live_owner{}, *photo{}, *phantom{};
    std::int32_t default_size{}, empty_size{};
} g;

bool Ready() {
    return g.rows && g.effect && g.set_star && g.transmit && g.multi && g.has && g.add && g.release &&
        g.event && g.defaults && g.empty && g.default_size > 0 && g.empty_size > 0 &&
        g.skills && g.slot && g.base && g.replace && kb.slot && kb.get_skill_two && kb.skill_id &&
        g.live_owner && g.photo && g.phantom && sb.hero_owner && sb.player_id;
}
void Bind() {
    if (Ready()) return;
    constexpr auto ns = "Lens.Gameplay.Modules.BigWorld";
    auto* hero = Class(ns, "HeroData");
    auto* property = Class(ns, "SkillProperty");
    auto* elements = Class(ns, "AliveElementSystem");
    g.rows = Method(Class("Azur.Gameplay.Table", "TDHeroGradeTable"), "GetDataByHero", {"System.Int32"}, "@ref", true);
    g.effect = Method(Class("Azur.Gameplay.Table", "TDHeroGradeEffectTable"), "GetData",
        {"System.Int32", "System.Boolean"}, "Azur.Gameplay.Table.TDHeroGradeEffect", true);
    g.multi = Method(Class("Lens.Gameplay.UI", "MultiTeamManager"), "IsInMultiTeam", {}, "System.Boolean", true);
    g.live_owner = api->FindField(hero, "PlayerUUID", "System.UInt32", false);
    g.photo = api->FindField(hero, "isPhotoHero", "System.Boolean", false);
    g.phantom = api->FindField(hero, "isPhantomHero", "System.Boolean", false);
    g.set_star = Method(hero, "SetStar", {"System.Int32"}, "System.Void");
    g.transmit = Method(Class(ns,"AliveEntity"), "Transmit",
        {"Lens.Gameplay.Modules.BigWorld.ETransmitType", "Lens.Gameplay.Modules.BigWorld.ITransmitArgs"}, "System.Void");
    g.event = api->FindField(Class(ns, "ETransmitType"), "SetHeroGrade", "@enum32", true);
    g.skills = Method(Class(ns, "AliveData"), "get_skillProperty", {}, "Lens.Gameplay.Modules.BigWorld.SkillProperty");
    g.slot = Method(property, "GetSkillBySlot", {"System.Int32"}, "@ref");
    g.base = Method(property, "GetBaseSkillBySlot", {"System.Int32"}, "@ref");
    g.replace = Method(property, "SetSkillBySlot", {"@ref", "System.Int32"}, "System.Void");
    g.has = Method(elements, "HasElement", {"Lens.Gameplay.Modules.BigWorld.EntityHandle", "System.Int32", "System.UInt64&"}, "System.Boolean", true);
    g.add = Method(elements, "InjectElement", {"System.Int32", "System.Int32", "System.Int32", "System.Int32",
        "Lens.Gameplay.Modules.BigWorld.AddElementStruct", "CustomBattleVerifyInfo",
        "System.Collections.Generic.List<Protocal.Cs.AttributeEntry>", "System.Int32",
        "System.Collections.Generic.List<Protocal.Cs.BattleLinkNode>", "System.Int32", "System.UInt64", "System.Int32"}, "System.Void", true);
    g.release = Method(elements, "FreeElement", {"System.UInt64", "System.Int32"}, "System.Void", true);
    // Pass the game's own default values intact. No plugin-side struct layouts.
    const auto bind_default = [](void* type, const char* name, const char* shape, std::int32_t& size) -> void* {
        if (!type || !api->class_is_valuetype(type)) return nullptr;
        std::uint32_t alignment{};
        size = api->class_value_size(type, &alignment);
        return api->FindField(type, name, shape, true);
    };
    g.defaults = bind_default(Class(ns, "AddElementStruct"), "DEFAULT", "Lens.Gameplay.Modules.BigWorld.AddElementStruct", g.default_size);
    g.empty = bind_default(Class("", "CustomBattleVerifyInfo"), "s_null", "CustomBattleVerifyInfo", g.empty_size);
}

bool Rows(Id hero, grade::Rows& result, std::string& error) {
    void* args[]{&hero};
    auto* rows = Call(g.rows, nullptr, args, error);
    if (!rows || !error.empty()) {
        if (error.empty()) error = "Hero tuning table is unavailable for " + std::to_string(hero);
        return false;
    }
    return virtual_heroes::List(rows, "Azur.Gameplay.Table.TDHeroGrade", [&](ManagedObject* row, Id) {
        const auto id = virtual_heroes::Id(row, "heroId", error);
        const auto tier = virtual_heroes::Id(row, "grade", error);
        if (!error.empty()) return false;
        if (id != hero || tier > settings::kMaxGrade || result.contains(tier)) {
            error = "Hero tuning table identity or tier is invalid";
            return false;
        }
        auto& target = result[tier];
        auto* attributes = virtual_heroes::Get(row, "mainAttr", "@ref", error);
        if (!error.empty() || !virtual_heroes::List(attributes, "@ref", [&](ManagedObject* pair, Id) {
            Id key{}, amount{};
            if (virtual_heroes::Id(pair, "Count", error) != 2 ||
                !Integer(ListItem(pair, 0, "System.Int32", error), key) || !key ||
                !Integer(ListItem(pair, 1, "System.Int32", error), amount) || !error.empty()) {
                if (error.empty()) error = "Invalid hero tuning attribute pair";
                return false;
            }
            target.attributes[key] += static_cast<std::int32_t>(amount);
            return true;
        }, error)) return false;
        auto* skills = virtual_heroes::Get(row, "mainSkill", "@ref", error);
        return error.empty() && virtual_heroes::List(skills, "System.Int32", [&](ManagedObject* item, Id) {
            Id key{};
            if (!Integer(item, key) || !key) { error = "Invalid hero tuning effect key"; return false; }
            target.effects.push_back(key);
            return true;
        }, error);
    }, error);
}
bool Effects(Id hero, const grade::Rows& rows, Id tier, grade::Effects& out, std::string& error) {
    const auto row = rows.find(tier);
    if (row == rows.end() || row->second.effects.empty()) {
        error = "Hero tuning effect tier is missing";
        return false;
    }
    for (auto key : row->second.effects) {
        bool warn = false;
        void* args[]{&key, &warn};
        auto* entry = Call(g.effect, nullptr, args, error);
        ManagedRoot root(*api, entry);
        if (!entry || !error.empty() || virtual_heroes::Id(entry, "id", error) != key ||
            virtual_heroes::Id(entry, "heroId", error) != hero || !error.empty()) {
            if (error.empty()) error = "Hero tuning effect identity mismatch";
            return false;
        }
        auto* elements = virtual_heroes::Get(entry, "gradeSkill", "@ref", error);
        if (!error.empty() || !virtual_heroes::List(elements, "System.Int32", [&](ManagedObject* value, Id) {
            Id id{};
            if (!Integer(value, id) || !id) { error = "Invalid hero tuning element"; return false; }
            out.elements.push_back(id);
            return true;
        }, error)) return false;
        auto* switches = virtual_heroes::Get(entry, "switchSkill", "@ref", error);
        if (!error.empty() || !virtual_heroes::Pairs(switches, [&](ManagedObject* pair) {
            const auto old_id = virtual_heroes::Id(pair, "Key", error);
            const auto new_id = virtual_heroes::Id(pair, "Value", error);
            if (!old_id || !new_id || !error.empty()) {
                if (error.empty()) error = "Invalid hero tuning skill mapping";
                return false;
            }
            out.switches.emplace_back(old_id, new_id);
            return true;
        }, error)) return false;
    }
    return true;
}

struct Plan {
    bool enabled{};
    Id owner{};
    grade::Effects added;
    Id real_hero{};
};
bool Prepare(Id config, Id real, Id source, Id source_grade, bool trial, Deltas& delta, Plan& plan, std::string& error) {
    plan.real_hero = trial ? 0 : config;
    grade::Rows rows, borrowed;
    grade::Effects current, full;
    if (!Rows(config, rows, error) || (config != source && !Rows(source, borrowed, error))) return false;
    if ((!trial && !Effects(config, rows, real, current, error)) || !Effects(config, rows, settings::kMaxGrade, full, error)) return false;
    return grade::Project(config == source ? rows : borrowed, source_grade, rows, settings::kMaxGrade, current, full, delta, plan.added, error);
}

struct LocalElements {
    ManagedObject* handle;
    Id entity_id;
    bool Find(Id config, std::uint64_t& unique, std::string& error) const {
        bool found{};
        void* args[]{handle, &config, &unique};
        if (!Boolean(Call(g.has, nullptr, args, error), found) || !error.empty() || (found && !unique)) {
            if (error.empty()) error = "Hero tuning element identity is unavailable";
            return false;
        }
        if (!found) unique = 0;
        return true;
    }
    bool Add(Id config, std::string& error) {
        std::vector<std::uint8_t> defaults(g.default_size), empty(g.empty_size);
        api->field_static_get_value(g.defaults, defaults.data());
        api->field_static_get_value(g.empty, empty.data());
        Id zero{};
        std::uint64_t zero64{};
        void* args[]{&config, &zero, &entity_id, &entity_id, defaults.data(), empty.data(), nullptr, &zero, nullptr, &zero, &zero64, &zero};
        Call(g.add, nullptr, args, error);
        return error.empty();
    }
    bool Release(grade::OwnedEffect owned, std::string& error) {
        std::uint64_t unique{};
        if (!Find(owned.config, unique, error)) return false;
        if (unique != owned.unique) return true;
        void* args[]{&unique, &entity_id};
        Call(g.release, nullptr, args, error);
        if (!error.empty() || !Find(owned.config, unique, error)) return false;
        if (unique != owned.unique) return true;
        error = "Hero tuning element is still present after removal";
        return false;
    }
};

struct Slot {
    grade::Switch change;
    Id slot;
    Root original;
    // UnlockLoadSkill can assign a slot later in its preload callback.
    ULONGLONG pending_until{};
};
struct Live {
    Root data;
    Id owner{}, entity_id{}, real_hero{}, baseline{};
    std::vector<Slot> slots;
    std::vector<grade::OwnedEffect> owned;
};
struct State {
    Id original{};
    Plan plan;
    Live live;
};

bool suspended{};
bool LocalOwner(Id& owner, std::string& error) {
    suspended = false;
    owner = 0;
    if (!hero_max_tuning) return true;
    if (!Ready()) { error = "Local hero tuning metadata is unavailable"; return false; }
    auto* manager = ReadStatic(t.duel_manager);
    if (!manager || True(t.in_duel, nullptr, error) || !error.empty() ||
        True(t.nest_coop, manager, error) || !error.empty() || True(g.multi, nullptr, error) || !error.empty()) {
        suspended = true;
        return error.empty();
    }
    auto* player = ReadStatic(sb.player_manager_field);
    if (!player || !Integer(Call(sb.player_id, player, nullptr, error), owner) || !owner || !error.empty()) {
        if (error.empty()) error = "Local owner is unavailable for hero tuning";
        return false;
    }
    return true;
}

void RestoreField(State& s, ManagedObject* hero) {
    if (!s.plan.enabled) return;
    const auto current = Read32(hero, sb.hero_stats[3]);
    if (current == settings::kMaxGrade) api->field_set_value(hero, sb.hero_stats[3], &s.original);
    else s.original = current;
    s.plan = {};
}
bool SameOwner(ManagedObject* data, Id owner) {
    bool photo{}, phantom{};
    api->field_get_value(data, g.photo, &photo);
    api->field_get_value(data, g.phantom, &phantom);
    const auto player = Read32(data, g.live_owner);
    return owner && (!player || player == owner) && !photo && !phantom;
}

bool Accepts(const State& s, ManagedObject* data) {
    if (!s.plan.enabled && !Value(s.live.data)) return true;
    return SameOwner(data, s.plan.enabled ? s.plan.owner : s.live.owner);
}

// A real upgrade can arrive while a projected effect is still running. Its
// issuer is now the underlying character. Relinquish it without removing it.
bool AdoptEarned(State& s, std::string& error) {
    auto& live = s.live;
    if (live.real_hero && s.original > live.baseline) {
        grade::Effects earned;
        if (!s.plan.enabled) {
            // A native refresh may be followed immediately by a disable/stop.
            grade::Rows rows;
            if (!Rows(live.real_hero, rows, error) ||
                !Effects(live.real_hero, rows, s.original, earned, error)) return false;
        }
        const auto adopted = [&](const auto& key, const auto& added, const auto& native) {
            if (s.plan.enabled) return std::find(added.begin(), added.end(), key) == added.end();
            return std::find(native.begin(), native.end(), key) != native.end();
        };
        std::erase_if(live.owned, [&](const auto& effect) {
            return adopted(effect.config, s.plan.added.elements, earned.elements);
        });
        std::erase_if(live.slots, [&](const auto& slot) {
            return adopted(slot.change, s.plan.added.switches, earned.switches);
        });
    }
    live.baseline = s.original;
    return true;
}

bool SwitchSkills(Live& live, ManagedObject* property, const std::vector<grade::Switch>& changes,
                  bool& refresh, std::string& error) {
    for (auto it = live.slots.begin(); it != live.slots.end();) {
        if (std::find(changes.begin(), changes.end(), it->change) != changes.end()) { ++it; continue; }
        void* args[]{&it->slot};
        auto* current = Call(g.slot, property, args, error);
        if (!error.empty()) return false;
        if (it->pending_until > GetTickCount64() && (!current || Read32(current, kb.skill_id) != it->change.second)) {
            ++it;
            continue;
        }
        // Never overwrite a slot subsequently taken over by an unrelated skill.
        if (current && Read32(current, kb.skill_id) == it->change.second) {
            void* reset[]{Value(it->original), &it->slot};
            Call(g.replace, property, reset, error);
            if (!error.empty()) return false;
            if (Call(g.slot, property, args, error) != Value(it->original) || !error.empty()) {
                if (error.empty()) error = "Original hero skill was not restored";
                return false;
            }
            refresh = true;
        }
        it = live.slots.erase(it);
    }
    for (auto change : changes) {
        auto it = std::find_if(live.slots.begin(), live.slots.end(), [&](const auto& s) { return s.change == change; });
        bool unmapped = true;
        void* find[]{&change.first, &unmapped};
        Id slot{};
        if (!Integer(Call(kb.slot, property, find, error), slot) || !error.empty()) return false;
        if (!slot && it != live.slots.end()) slot = it->slot;
        if (!slot) {
            void* loaded[]{&change.second, &unmapped};
            if (!Integer(Call(kb.slot, property, loaded, error), slot) || !error.empty()) return false;
        }
        void* args[]{&slot};
        auto* current = slot ? Call(g.slot, property, args, error) : nullptr;
        if (!current || !error.empty()) {
            if (error.empty()) error = "Hero tuning skill slot has not loaded";
            return false;
        }
        const bool replaced = Read32(current, kb.skill_id) == change.second;
        if (it == live.slots.end()) {
            // A hero spawned while the overlay was active may already be using
            // the upgraded skill. Keep the native base object for that case.
            auto* original = replaced ? Call(g.base, property, args, error) : current;
            if (!error.empty()) return false;
            if (!original || Read32(original, kb.skill_id) == change.second)
                original = Call(kb.get_skill_two, property, find, error);
            if (!original || !error.empty() || Read32(original, kb.skill_id) == change.second) {
                if (error.empty()) error = "Base hero skill is unavailable for restoration";
                return false;
            }
            live.slots.push_back({change, slot, Keep(original)});
            it = live.slots.end() - 1;
        }
        if (replaced) it->pending_until = 0;
        else if (!it->pending_until) {
            refresh = true;
            it->pending_until = GetTickCount64() + 5000;
        }
    }
    return true;
}

bool Sync(State& s, ManagedObject* handle, ManagedObject* entity, ManagedObject* data, std::string& error) {
    auto& live = s.live;
    const auto& plan = s.plan;
    if (!plan.enabled && !Value(live.data)) return true;
    const auto id = virtual_heroes::Id(data, "entityId", error);
    if (!id || !error.empty()) return error.empty();
    if (Value(live.data) != data || live.entity_id != id) {
        live = {};
        if (!plan.enabled) return true;
        live.data = Keep(data);
        live.entity_id = id;
        live.owner = plan.owner;
        live.real_hero = plan.real_hero;
        live.baseline = s.original;
    }
    if (!AdoptEarned(s, error)) return false;
    const auto star = virtual_heroes::Id(data, "star", error);
    if (!error.empty()) return false;
    auto target = plan.enabled ? settings::kMaxGrade : s.original;
    bool refresh = star != target;
    Root property;
    if (!live.slots.empty() || !plan.added.switches.empty()) {
        property = Keep(Call(g.skills, data, nullptr, error));
        if (!Value(property) || !error.empty()) {
            if (error.empty()) error = "Hero skill property has not loaded";
            return false;
        }
        if (!SwitchSkills(live, Value(property), plan.added.switches, refresh, error)) return false;
    }
    if (refresh) {
        void* set[]{&target};
        Call(g.set_star, data, set, error);
        if (!error.empty() || virtual_heroes::Id(data, "star", error) != target || !error.empty()) {
            if (error.empty()) error = "Hero combat grade did not change";
            return false;
        }
        // The local event replaces grade skills and refreshes passive skills.
        // The player upgrade handler also sends requests and must not run here.
        std::int32_t change{};
        api->field_static_get_value(g.event, &change);
        void* args[]{&change, nullptr};
        Call(g.transmit, entity, args, error);
        if (!error.empty()) return false;
        for (auto& saved : live.slots) {
            void* slot_args[]{&saved.slot};
            auto* actual = Call(g.slot, Value(property), slot_args, error);
            if (!error.empty()) return false;
            if (actual && Read32(actual, kb.skill_id) == saved.change.second) saved.pending_until = 0;
        }
    }
    LocalElements elements{handle, id};
    if (!grade::UpdateElements(elements, plan.added.elements, live.owned, error)) return false;
    if (!plan.enabled && live.slots.empty()) live = {};
    return true;
}

template<class Records>
bool AwaitingRestore(const Records& records) {
    const auto now = GetTickCount64();
    for (const auto& record : records)
        if (!record->tuning.plan.enabled)
            for (const auto& slot : record->tuning.live.slots)
                if (slot.pending_until > now) return true;
    return false;
}
template<class Records>
std::string Reason(const Records& records) {
    if (suspended) return "Local hero tuning requires a single-player world";
    const auto now = GetTickCount64();
    for (const auto& record : records)
        for (const auto& slot : record->tuning.live.slots)
            if (slot.pending_until && slot.pending_until <= now)
                return "Hero tuning skill did not finish loading: " + std::to_string(slot.change.second);
    return {};
}
} // namespace tuning
