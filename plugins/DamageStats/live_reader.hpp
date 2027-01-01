// SPDX-License-Identifier: AGPL-3.0-only
#pragma once
#include "../shared/activity_provider.hpp"
#include "live_meter.hpp"
#include "cabbird/plugin_support/automation.hpp"

namespace damage_stats {
namespace managed = cabbird::plugins::automation;
// battle_info distinguishes display ratios from combat fractions. CRI and
// cooldown reductions are already in basis points. Lookup uses enum names,
// while labelId only selects the existing localized build attribute.
enum class StatGroup { Base, Advanced, Recovery, Elements };
struct CombatField {
    const char* name;
    const char* key;
    unsigned labelId;
    bool ratio, fractional;
    StatGroup group;
};
inline constexpr CombatField combatFields[]{
    {"ATK", "attack", 1, false, false, StatGroup::Base},
    {"DEF", "defense", 3, false, false, StatGroup::Base},
    {"CRI", "crit_rate_bp", 7, true, false, StatGroup::Base},
    {"CRI_DMG", "crit_dmg_bp", 8, true, true, StatGroup::Base},
    {"SHOOT_DMGUP", "bonus_bp", 21, true, true, StatGroup::Base},
    {"SUFFER_DMGDOWN", "reduction_bp", 22, true, true, StatGroup::Base},
    {"MASTERY", "ex_intensity", 229, false, false, StatGroup::Advanced},
    {"BREAK_VALUE", "break_value", 230, false, false, StatGroup::Advanced},
    {"MASTERY_INC", "ex_crit_bp", 231, true, false, StatGroup::Advanced},
    {"WDM_TAG_HEAVYATTACK", "stagger_bp", 222, true, true, StatGroup::Advanced},
    {"PERPIERCING", "penetration_bp", 29, true, true, StatGroup::Advanced},
    {"PIERCING", "penetration", 107, false, false, StatGroup::Advanced},
    {"CD_SKILL", "skill_cd_bp", 115, true, false, StatGroup::Advanced},
    {"CD_SKILL_3", "chime_cd_bp", 118, true, false, StatGroup::Advanced},
    {"SHOOT_HEALUP", "healing_bp", 23, true, true, StatGroup::Recovery},
    {"SUFFER_HEALUP", "received_bp", 24, true, true, StatGroup::Recovery},
    {"SPGETUP", "energy_bp", 105, true, true, StatGroup::Recovery},
    {"SPGETUP_ATK", "attack_energy_bp", 228, true, true, StatGroup::Recovery},
    {"SPR_SEC", "sp_sec", 110, false, false, StatGroup::Recovery},
    {"NORMAL_SHOOTDMGUP", "normal_damage_bp", 51, true, true, StatGroup::Elements},
    {"FIRE_SHOOTDMGUP", "fire_damage_bp", 52, true, true, StatGroup::Elements},
    {"WIND_SHOOTDMGUP", "wind_damage_bp", 53, true, true, StatGroup::Elements},
    {"EARTH_SHOOTDMGUP", "earth_damage_bp", 54, true, true, StatGroup::Elements},
    {"WOOD_SHOOTDMGUP", "wood_damage_bp", 55, true, true, StatGroup::Elements},
    {"ICE_SHOOTDMGUP", "ice_damage_bp", 56, true, true, StatGroup::Elements},
    {"WATER_SHOOTDMGUP", "water_damage_bp", 57, true, true, StatGroup::Elements},
    {"ELEC_SHOOTDMGUP", "elec_damage_bp", 58, true, true, StatGroup::Elements},
    {"LIGHT_SHOOTDMGUP", "light_damage_bp", 59, true, true, StatGroup::Elements},
    {"DARK_SHOOTDMGUP", "dark_damage_bp", 60, true, true, StatGroup::Elements},
};
// Publish the owner and the game's default hero as a single snapshot. The
// profile picture and the currently controlled party member are unrelated.
struct AccountHero {
    std::uint32_t player{};
    int config{};
    bool operator==(const AccountHero&) const = default;
};
class LiveReader {
    using Runtime = managed::Runtime;
    using Object = managed::Object;
    using Root = managed::Root;
    using Clock = Meter::Clock;
    struct Target {
        HitWindow ring;
        bool initialized{};
        int frame{-1}, tail{-1};
        unsigned checkedScore{};
        std::uint64_t battleId{};
        std::string battleName;
        Clock::time_point seen{};
    };
    managed::Metadata m;
    std::map<std::uint64_t, Target> targets;
    std::size_t cursor{};
    bool completedPass{};
    std::optional<int> scene;
    int dungeon{};
    Clock::time_point checkDungeon{};
    Root Multiplayer(const Runtime& r) {
        return Root(r,m.Invoke(r,m.Resolve(r,m.Find(r,"Lens.Gameplay.Modules.Azur.AzurWorld"),
            "get_MultipleDungeonMgr","Azur.Gameplay.Dungeon.MultipleDungeonManager",{},true)));
    }
    int CurrentDungeon(const Runtime& r) {
        // Matched battles have their own scene lifetime, independent of IsInDungeon.
        try {
            auto multi=Multiplayer(r);
            if (multi.get() && m.Value<bool>(r,multi.get(),"get_IsBattleSceneActive","System.Boolean")) {
                const int id=m.Value<int>(r,multi.get(),"GetDungeonID","System.Int32");
                if (id>0) return id;
                const auto* team=m.Resolve(r,m.Find(r,"Lens.Gameplay.UI.MultiTeamManager"),
                    "GetDungeonId","System.Int32",{},true);
                const int selected=m.Unbox<int>(r,m.Invoke(r,team),"System.Int32");
                if (selected>0) return selected;
            }
        } catch (const std::exception&) { ++sampleErrors; }
        const auto* inside=m.Resolve(r,m.Find(r,"Lens.Gameplay.UI.Util.GameUtil"),
            "IsInDungeon","System.Boolean",{},true);
        if (!m.Unbox<bool>(r,m.Invoke(r,inside,nullptr),"System.Boolean")) return 0;
        Root manager(r,m.Invoke(r,m.Resolve(r,m.Find(r,"Lens.Gameplay.Modules.Azur.AzurWorld"),
            "get_DungeonMgr","Azur.Gameplay.Dungeon.DungeonManager",{},true)));
        if (manager.get()) {
            const int id=m.Value<int>(r,manager.get(),"get_DungeonID","System.Int32");
            if (id>0) return id;
        }
        const auto* team=m.Resolve(r,m.Find(r,"Lens.Gameplay.UI.MultiTeamManager"),
            "GetDungeonId","System.Int32",{},true);
        return std::max(0,m.Unbox<int>(r,m.Invoke(r,team,nullptr),"System.Int32"));
    }
    Clock::time_point next{};
    Meter meter;
    struct PlayerLabel {
        std::string name;
        Clock::time_point nextLookup{}, nextPetCheck{};
        unsigned petEncounter{};
        bool local{};
    };
    std::map<int, PlayerLabel> names;
    struct MemberSnapshot {
        std::string name;
        std::vector<PartySlot> slots;
        int rosterId{};
        std::map<int,PetBuild> appearances;
        void PairUnique(Meter& meter,int player) const {
            // A second same-species unit may not have entered combat yet.
            for (const auto& slot:slots)
                if (slot.pet && std::count_if(slots.begin(),slots.end(),
                    [&](const auto& s){return s.pet==slot.pet;})==1)
                    meter.PairConfigs(player,slot.hero,slot.pet);
        }
    };
    std::map<int,MemberSnapshot> roster;
    void MoveRoster(int account,int owner) {
        if (account<=0 || owner<=0 || account==owner) return;
        if (auto prior=roster.find(account);prior!=roster.end()) {
            auto snapshot=std::move(prior->second);
            roster.erase(prior);
            snapshot.rosterId=account;
            roster[owner]=std::move(snapshot);
        }
    }
    unsigned teamUpdates{}, teamMembers{},teamSlots{};
    std::map<int,int> combatIds;
    void ReadParty(const Runtime& r,Clock::time_point now) {
        auto multi=Multiplayer(r);
        if (!multi.get() || !m.Value<bool>(r,multi.get(),"get_IsBattleSceneActive","System.Boolean")) return;
        auto adapter=Get(r,multi.get(),"get_CurBattleAdapter","Lens.Gameplay.UI.TeamMatch.Material.ITeamMatchBattleAdapter");
        if (!adapter.get()) return;
        const int count=m.Value<int>(r,adapter.get(),"GetTeamCount","System.Int32");
        if (count<1 || count>3) return;
        teamMembers=static_cast<unsigned>(count);
        teamSlots=0;
        const auto* get=m.Member(r,adapter.get(),"GetTeamData","Lens.Gameplay.UI.MultTeamNumData",{"System.Int32"});
        Root manager(r,m.Invoke(r,m.Resolve(r,m.Find(r,"Lens.Gameplay.Modules.Azur.AzurWorld"),
            "get_playerMgr","Azur.Gameplay.PlayerModule.PlayerManager",{},true)));
        const auto mine=manager.get() ? m.Value<std::uint32_t>(r,manager.get(),"get_myPlayerId","System.UInt32") : 0;
        std::array<int,3> seen{};
        unsigned zeroRows{};
        std::map<int,int> deployed;
        std::vector<std::pair<int,Root>> rows;
        for (int slot=0;slot<=3 && teamSlots<teamMembers;++slot) try {
            void* args[]{&slot};
            Root row(r,m.Invoke(r,get,adapter.get(),args));
            if (!row.get()) continue;
            const int id=m.Value<int>(r,row.get(),"get_PlayerId","System.Int32");
            if (id<=0 || std::find(seen.begin(),seen.end(),id)!=seen.end()) continue;
            seen[teamSlots++]=id;
            rows.emplace_back(id,std::move(row));
        } catch (const std::exception&) { ++sampleErrors; }
        std::map<int,int> candidates;
        for (const auto& [id,row]:rows) {
            if (combatIds[id] || !manager.get()) continue;
            try {
                auto pid=static_cast<std::uint32_t>(id);
                void* lookup[]{&pid};
                Root data(r,m.Invoke(r,m.Member(r,manager.get(),"GetPlayerData",
                    "Azur.Gameplay.PlayerModule.AzurPlayerData",{"System.UInt32"}),manager.get(),lookup));
                if (data.get()) {
                    const int entity=m.Value<int>(r,data.get(),"get_playerEntityId","System.Int32");
                    if (entity>0) candidates.emplace(id,entity);
                }
            } catch (const std::exception&) { ++sampleErrors; }
        }
        for (const auto& [id,row]:rows) try {
            auto title=Get(r,row.get(),"get_PlayerName","System.String");
            // The adapter uses roster IDs. Use the combat entity when the game
            // confirms it; keep one identity per roster member across refreshes.
            auto& combat=combatIds[id];
            if (const auto found=candidates.find(id);found!=candidates.end()) {
                const int entity=found->second;
                if (std::count_if(candidates.begin(),candidates.end(),[&](const auto& p){return p.second==entity;})==1 &&
                    std::none_of(combatIds.begin(),combatIds.end(),[&](const auto& p){return p.first!=id && p.second==entity;}) &&
                    meter.ResolvePlayer(id,entity)) {
                    combat=entity;
                    if (id!=entity) {
                        if (auto prior=names.find(id);prior!=names.end()) {
                            auto& label=names[entity];
                            label.local|=prior->second.local;
                            if (label.name.empty()) label.name=std::move(prior->second.name);
                            names.erase(prior);
                        }
                        for (auto& [_,unit]:observed)
                            if (unit.participant.player==id) unit.participant.player=entity;
                    }
                    dirty=true;
                }
            }
            const int player=combat ? combat : id;
            // A delayed mapping must move the roster snapshot as well as the
            // meter, names and observed participants. Keeping both keys causes
            // later refreshes to maintain two snapshots for one member.
            MoveRoster(id,player);
            auto& info=roster[player];
            info.rosterId=id;
            if (title.get()) {
                auto name=r.ReadString(title.get(),256).value_or("");
                if (!name.empty()) info.name=std::move(name);
            }
            auto& label=names[player];
            label.local|=mine==static_cast<std::uint32_t>(id) || mine==static_cast<std::uint32_t>(player);
            if (!info.name.empty() && label.name!=info.name) {
                label.name=info.name;
                meter.ResolveName(player,label.name,label.local);
                dirty=true;
            }
            const int damage=m.Value<int>(r,row.get(),"get_Damage","System.Int32");
            if (damage==0) ++zeroRows;
            int boss=-1;
            if (damage>0) try { boss=m.Value<int>(r,row.get(),"get_BossDamage","System.Int32"); }
            catch (const std::exception&) { ++sampleErrors; }
            if (meter.TeamTotal(now,player,damage,label.name,label.local,boss)) {
                cabbird::plugins::usage::Used();
                if (!teamUpdates++) report={};
                dirty=true;
            }
            try {
                auto heroes=Get(r,row.get(),"get_Heroes",
                    "System.Collections.Generic.Dictionary<System.Int32,Lens.Gameplay.UI.TeamFormationData>");
                if (heroes.get()) {
                    std::vector<PartySlot> slots;
                    std::map<int,PetBuild> appearances;
                    for (auto& unit:m.Enumerate(r,m.CollectionValues(r,heroes.get()),"Lens.Gameplay.UI.TeamFormationData")) {
                        const int hero=m.Value<int>(r,unit.get(),"get_HeroId","System.Int32");
                        const int pet=m.Value<int>(r,unit.get(),"get_KiboId","System.Int32");
                        if (hero<=0) continue;
                        auto& entry=slots.emplace_back();
                        entry.hero=hero;
                        if (pet>0) entry.pet=pet;
                        try {
                            entry.position=m.Value<int>(r,unit.get(),"get_TeamPos","System.Int32");
                            entry.heroLevel=m.Value<int>(r,unit.get(),"get_HeroLevel","System.Int32");
                            if (pet>0) entry.petLevel=m.Value<int>(r,unit.get(),"get_KiboLevel","System.Int32");
                            entry.clothing=m.Value<int>(r,unit.get(),"get_ClothingId","System.Int32");
                        } catch (const std::exception&) { ++sampleErrors; }
                        if (pet<=0) continue;
                        try {
                            int form=m.Value<int>(r,unit.get(),"get_KiboSpecial","System.Int32");
                            const auto star=m.Value<int>(r,unit.get(),"get_KiboStarColorId","System.Int32");
                            const auto shiny=m.Value<bool>(r,unit.get(),"get_KiboIsFlashed","System.Boolean");
                            if (form<0 || form>5) continue;
                            if (star>=1001 && star<=1015 && (form==0 || form==2)) form=IsShiny(form)?5:4;
                            if (shiny && !IsShiny(form)) form=form==4 ? 5 : form+2;
                            entry.form=form;
                            entry.colors=KiboColors::From(form,0,star);
                        } catch (const std::exception&) { ++sampleErrors; }
                    }
                    if (!slots.empty()) {
                        std::stable_sort(slots.begin(),slots.end(),[](const auto& a,const auto& b){
                            return a.position<b.position;
                        });
                        for (const auto& entry:slots) {
                            if (!entry.form || label.local || std::count_if(slots.begin(),slots.end(),
                                [&](const auto& s){return s.pet==entry.pet;})!=1) continue;
                            auto& appearance=appearances[entry.pet];
                            appearance.special=entry.form;
                            appearance.colors=entry.colors;
                            appearance.identified=appearance.matchedPeer=true;
                        }
                        if (!label.local) peerRosterPeak=std::max(peerRosterPeak,unsigned(slots.size()));
                        info.slots=std::move(slots);
                        info.appearances=std::move(appearances);
                    }
                }
            } catch (const std::exception&) { ++sampleErrors; }
            if (damage>0 && meter.Active()) try {
                ObserveDeployedPet(r,player,label,now,&deployed);
            } catch (const std::exception&) { ++sampleErrors; }
        } catch (const std::exception&) { ++sampleErrors; }
        if (meter.TeamReset(teamMembers,zeroRows)) dirty=true;
        for (const auto& [pid,info]:roster) {
            auto it=names.find(pid);
            if (it==names.end()) continue;
            if (!info.name.empty() && it->second.name.empty()) {
                it->second.name=info.name;
                meter.ResolveName(pid,info.name,it->second.local);
                dirty=true;
            }
            if (meter.TeamRoster(pid,info.slots)) dirty=true;
            if (!it->second.local) info.PairUnique(meter,pid);
        }
        if (teamSlots==teamMembers) for (const auto& [pid,owner]:meter.ReconcilePeers(teamMembers,deployed)) {
            MoveRoster(pid,owner);
            const auto& info=roster.at(owner);
            combatIds[info.rosterId]=owner;
            names[owner].name=info.name;
            info.PairUnique(meter,owner);
            dirty=true;
        }
    }
    Root MyPlayer(const Runtime& r) {
        constexpr auto world="Lens.Gameplay.Modules.Azur.AzurWorld";
        Root manager(r,m.Invoke(r,m.Resolve(r,m.Find(r,world),"get_playerMgr",
            "Azur.Gameplay.PlayerModule.PlayerManager",{},true)));
        return Get(r,manager.get(),"get_myPlayerData","Azur.Gameplay.PlayerModule.MyPlayerData");
    }
    void ReadFormationPet(const Runtime& r,Object* formation,int config,PetBuild& result) {
        Root champion(r,m.Field<Object*>(r,formation,"champData","Lens.Gameplay.Modules.BigWorld.InjectData.ChampionFormationData"));
        if (!champion.get()) return;
        Root pet(r,m.Field<Object*>(r,champion.get(),"petData","Lens.Gameplay.Modules.BigWorld.InjectData.PetData"));
        if (!pet.get()) return;
        const auto number=[&](const char* key){ return m.Field<int>(r,pet.get(),key,"System.Int32"); };
        if (number("petId")!=config) return;
        result.identified=result.matchedPeer=true;
        if (const int rank=number("rank");rank>0) result.rank=rank;
        const int star=number("starColorId"),color=number("colorParam");
        const bool flash=m.Field<bool>(r,pet.get(),"flashParam","System.Boolean");
        if (star>=1001 && star<=1015) result.special=flash?5:4;
        else if (color>=1 && color<=3) result.special=flash?3:1;
        else if (flash) result.special=2;
        result.colors=KiboColors::From(result.special.value_or(0),color,star);
        constexpr auto type="Lens.Gameplay.Modules.BigWorld.InjectData.SkillInfo";
        Root skills(r,m.Field<Object*>(r,pet.get(),"inherentSkills",
            "System.Collections.Generic.List<Lens.Gameplay.Modules.BigWorld.InjectData.SkillInfo>"));
        if (skills.get()) for (const auto& skill:m.List(r,skills.get(),type)) {
            const auto get=[&](const char* key){ return m.Field<int>(r,skill.get(),key,"System.Int32"); };
            const int id=get("skillId"), level=get("level"), slot=get("skillSlot");
            if (id>0 && level>0 && slot>=0) result.skills.push_back({unsigned(id),unsigned(level),unsigned(slot)});
        }
        if (const int skin=number("wearSkinId");skin>0) result.skin=static_cast<unsigned>(skin);
    }
    // Use the same individual key for deployment, status sources and hits.
    std::uint64_t PetIdentity(const Runtime& r,Object* data) {
        try {
            const auto id=m.Field<std::uint64_t>(r,data,"UUID","System.UInt64");
            if (id) return id;
            const auto source=m.Value<std::uint64_t>(r,data,"get_source_pet_guid","System.UInt64");
            if (source) return source;
            // A deployed peer may still have an exact creation GUID. Resolve
            // it before forming the Participant key, never from a species alone.
            const int owner=m.Value<int>(r,data,"get_playerId","System.Int32");
            const auto member=roster.find(owner);
            const auto label=names.find(owner);
            if (member==roster.end() || member->second.rosterId<=0 ||
                label==names.end() || label->second.local) return 0;
            const auto entity=m.Value<int>(r,data,"get_entityId","System.Int32");
            const auto config=m.Value<int>(r,data,"get_configId","System.Int32");
            if (entity<=0 || config<=0) return 0;
            std::uint64_t guid{};
            auto slot=MatchingFormation(r,member->second.rosterId,owner,guid,0,entity,config);
            return slot.get() ? guid : 0;
        }
        catch (const std::exception&) { ++sampleErrors; return 0; }
    }
    // Aggregate diagnostics only. No pet GUIDs or player identifiers in logs.
    std::array<unsigned,14> peerChecks{};
    Root MatchingFormation(const Runtime& r,int account,int combat,std::uint64_t& guid,std::uint64_t source,
                           int entity,int config) {
        Root manager(r,m.Invoke(r,m.Resolve(r,m.Find(r,"Lens.Gameplay.Modules.Azur.AzurWorld"),
            "get_playerMgr","Azur.Gameplay.PlayerModule.PlayerManager",{},true)));
        if (!manager.get()) return Root(r,nullptr);
        // The match adapter can use a roster ID while the world uses the
        // combat owner. Require the existing team member AND exact pet GUID.
        constexpr auto type="Azur.Gameplay.PlayerModule.OtherPlayerFormationHero";
        bool foundPeer=false,foundSlots=false;
        for (const int pid:{account,combat==account ? 0 : combat}) {
            if (pid<=0) continue;
            auto peer=PeerData(r,manager.get(),static_cast<unsigned>(pid));
            if (!peer.get()) continue;
            foundPeer=true;
            const auto matches=[&](Object* slot){
                if (!slot) return false;
                foundSlots=true;
                const auto owner=m.Field<std::uint32_t>(r,slot,"playerId","System.UInt32");
                if (!owner || (owner!=static_cast<unsigned>(account) && owner!=static_cast<unsigned>(combat)))
                    return false;
                const auto deployed=m.Field<std::uint64_t>(r,slot,"PetGuid","System.UInt64");
                if (deployed && deployed==guid) return true;
                if (source && deployed==source) {
                    guid=source;
                    ++peerChecks[10];
                    return true;
                }
                // A peer's combat UUID can differ from the roster's pet GUID.
                // Require its actual deployed entity and matching creation
                // config before using the individual key from that same slot.
                if (entity<=0 || m.Field<int>(r,slot,"petEntityId","System.Int32")!=entity) return false;
                ++peerChecks[11];
                Root creation(r,m.Field<Object*>(r,slot,"createData","Azur.Gameplay.PlayerModule.HeroCreateData"));
                if (!creation.get() || m.Field<int>(r,creation.get(),"petConfigId","System.Int32")!=config)
                    return false;
                const auto created=m.Field<std::uint64_t>(r,creation.get(),"petGuid","System.UInt64");
                if (deployed && created && deployed!=created) return false;
                guid=created ? created : deployed;
                if (!guid) ++peerChecks[12];
                else ++peerChecks[13];
                return true;
            };
            auto active=Get(r,peer.get(),"get_mainControlFormationHero",type);
            if (matches(active.get())) return active;
            // Damage from a benched pet may arrive after its owner swaps.
            Root slots(r,m.Field<Object*>(r,peer.get(),"formationHeroes",
                "System.Collections.Generic.Dictionary<System.UInt64,Azur.Gameplay.PlayerModule.OtherPlayerFormationHero>"));
            if (!slots.get()) continue;
            for (auto& slot:m.Enumerate(r,m.CollectionValues(r,slots.get()),type))
                if (matches(slot.get())) return std::move(slot);
        }
        ++peerChecks[!foundPeer ? 6 : !foundSlots ? 7 : 8];
        return Root(r,nullptr);
    }
    // A peer lookup must match the deployed individual, not just the species.
    PetBuild PetDetails(const Runtime& r,std::uint64_t id,int config,int peerId=0,int combatId=0,Object* combatPet=nullptr) {
        PetBuild result;
        if (peerId) ++peerChecks[0];
        if (!id) {
            if (peerId) ++peerChecks[5];
            return result;
        }
        // Keep the battle participant stable. The formation may reference the
        // source individual rather than the current combat entity's UUID.
        result.guid=id;
        if (peerId) {
            std::uint64_t source{};
            int entity{};
            if (combatPet) try { source=m.Value<std::uint64_t>(r,combatPet,"get_source_pet_guid","System.UInt64"); }
            catch (const std::exception&) { ++sampleErrors; }
            if (combatPet) try {
                const int owner=m.Value<int>(r,combatPet,"get_playerId","System.Int32");
                if (owner==combatId || owner==peerId) entity=m.Value<int>(r,combatPet,"get_entityId","System.Int32");
            } catch (const std::exception&) { ++sampleErrors; }
            auto formation=MatchingFormation(r,peerId,combatId,id,source,entity,config);
            if (!formation.get()) return result;
            ++peerChecks[1];
            try { ReadFormationPet(r,formation.get(),config,result); }
            catch (const std::exception&) { ++sampleErrors; }
            if (!id) return result;
        }
        auto player=MyPlayer(r);
        auto store=Get(r,player.get(),"get_petData","Lens.Gameplay.UI.PetStore");
        const auto lookup=[&]() -> Root {
            if (peerId) {
                constexpr auto dictionary="System.Collections.Generic.Dictionary<System.UInt64,Lens.Gameplay.UI.PetData>";
                auto owned=Get(r,store.get(),"GetOwnPetDic",dictionary);
                void* key[]{&id};
                if (!owned.get() || m.Value<bool>(r,owned.get(),"ContainsKey","System.Boolean",{"System.UInt64"},key))
                    return Root(r,nullptr);
                Root shared(r,m.Field<Object*>(r,store.get(),"petDic",dictionary));
                if (!shared.get() || !m.Value<bool>(r,shared.get(),"ContainsKey","System.Boolean",{"System.UInt64"},key))
                    return Root(r,nullptr);
                return Root(r,m.Invoke(r,m.Member(r,shared.get(),"get_Item","Lens.Gameplay.UI.PetData",
                    {"System.UInt64"}),shared.get(),key));
            }
            bool create=false; // A read must never create an empty PetData record.
            void* args[]{&id,&create};
            return Root(r,m.Invoke(r,m.Member(r,store.get(),"GetPet","Lens.Gameplay.UI.PetData",
                {"System.UInt64","System.Boolean"}),store.get(),args));
        };
        Root pet=lookup();
        if (!pet.get() || m.Field<std::uint64_t>(r,pet.get(),"guid","System.UInt64")!=id ||
            m.Field<int>(r,pet.get(),"configId","System.Int32")!=config) {
            if (peerId) ++peerChecks[9];
            return result;
        }
        result.identified=true;
        result.matchedPeer=peerId!=0;
        if (peerId) ++peerChecks[2];
        const auto items=[&](const char* field,const char* type) {
            auto list="System.Collections.Generic.List<"+std::string(type)+">";
            return m.List(r,m.Field<Object*>(r,pet.get(),field,list.c_str()),type);
        };
        const auto value=[&](Object* object,const char* method) {
            return m.Value<std::uint32_t>(r,object,method,"System.UInt32");
        };
        const auto field=[&](Object* object,const char* key) {
            return m.Field<std::uint32_t>(r,object,key,"System.UInt32");
        };
        // Each optional component is independent; a missing skill list must
        // not discard the already sampled aptitudes or combat attributes.
        try {
            for (const auto& item:items("comprehension","Protocal.Cs.Comprehension")) if (auto* a=item.get())
                result.aptitudes.push_back({value(a,"get_attrId"),value(a,"get_level"),value(a,"get_initLevel"),
                    m.Value<int>(r,a,"get_value","System.Int32")});
        } catch (const std::exception&) { ++sampleErrors; }
        // A duplicate attribute cannot certify two axes. Leave ambiguous
        // values out until a later sample supplies a unique observation.
        for (auto attribute:kAptitudeAxes) {
            const auto matches=[&](const auto& axis) { return axis.attribute==attribute; };
            if (std::count_if(result.aptitudes.begin(),result.aptitudes.end(),matches)>1)
                std::erase_if(result.aptitudes,matches);
        }
        if (result.SixAxes()) try {
            if (peerId) ++peerChecks[3];
            void* args[]{pet.get()};
            Root talent(r,m.Invoke(r,m.Resolve(r,m.Find(r,"Lens.Gameplay.UI.FlymsgPetCatalog"),
                "GetPetTalentByGrade","Azur.Gameplay.Table.TDPetTalent",{"Lens.Gameplay.UI.PetData"},true),nullptr,args));
            if (talent.get()) result.crown=m.Value<int>(r,talent.get(),"get_id","System.Int32");
        } catch (const std::exception&) { ++sampleErrors; }
        try {
            for (const auto& item:items("talentIds","System.UInt32"))
                result.talents.push_back(m.Unbox<std::uint32_t>(r,item.get(),"System.UInt32"));
            if (peerId && !result.talents.empty()) ++peerChecks[4];
        } catch (const std::exception&) { ++sampleErrors; }
        try {
            for (const auto& item:items("geneInfos","Lens.Gameplay.UI.CNewGeneInfo")) if (auto* g=item.get())
                result.genes.push_back({field(g,"geneId"),field(g,"geneLv"),field(g,"pos")});
        } catch (const std::exception&) { ++sampleErrors; }
        try {
            auto skills=items("skills","Protocal.Cs.PetSkillInfo");
            if (!skills.empty()) result.skills.clear();
            for (const auto& item:skills) if (auto* s=item.get())
                result.skills.push_back({value(s,"get_skillId"),value(s,"get_skillLv"),value(s,"get_skillSlot")});
        } catch (const std::exception&) { ++sampleErrors; }
        try {
            result.special=m.Field<int>(r,pet.get(),"special","Protocal.Cs.PetSpecialType");
            // Read only the verified individual, never a species' roll table.
            const auto form=static_cast<unsigned>(*result.special);
            if (IsAlternate(form) || IsStarlit(form)) {
                // The deployment and this pet record matched the same owner,
                // GUID and config. Preserve each independently confirmed field
                // on lookup failure, but honour a successful read of zero.
                const auto color=[&](const char* key,unsigned known) -> std::uint32_t {
                    try { return field(pet.get(),key); }
                    catch (const std::exception&) { ++sampleErrors; return known; }
                };
                result.colors=KiboColors::From(form,color("color",result.colors.alternate),
                                               color("colorMatId",result.colors.material));
            } else result.colors={};
        } catch (const std::exception&) { ++sampleErrors; }
        try {
            result.rank=field(pet.get(),"rank");
            result.grade=field(pet.get(),"grade");
            result.skin=field(pet.get(),"wearSkinId");
        } catch (const std::exception&) { ++sampleErrors; }
        return result;
    }
    std::string PlayerName(const Runtime& r, int player, bool& local) {
        constexpr auto world = "Lens.Gameplay.Modules.Azur.AzurWorld";
        Root manager(r, m.Invoke(r, m.Resolve(r, m.Find(r, world), "get_playerMgr",
            "Azur.Gameplay.PlayerModule.PlayerManager", {}, true)));
        if (!manager.get()) return {};
        auto id = static_cast<std::uint32_t>(player);
        local = id == m.Value<std::uint32_t>(r, manager.get(), "get_myPlayerId", "System.UInt32");
        if (!local) try {
            // Combat player IDs can be scene-local. Match the controlled hero,
            // never the first row of a damage ranking or the current team leader.
            constexpr auto entityManager = "Lens.Gameplay.Modules.BigWorld.EntityManager";
            Root handle(r, m.Invoke(r, m.Resolve(r, m.Find(r, entityManager), "get_ControllingHeroEntity",
                "Lens.Gameplay.Modules.BigWorld.EntityHandle", {}, true)));
            if (handle.get()) {
                auto hero = Get(r, handle.get(), "get_entity", "Lens.Gameplay.Modules.BigWorld.Entity");
                if (hero.get() && m.Name(r, hero.get()) == "Lens.Gameplay.Modules.BigWorld.HeroEntity")
                    local = player == m.Value<int>(r, hero.get(),
                        "Lens.Framework.Utility.ICombatNumericalUnit.get_playerId", "System.Int32");
            }
        } catch (const std::exception&) { /* Peer data remains independent. */ }
        if (local) {
            auto mine = Get(r, manager.get(), "get_myPlayerData", "Azur.Gameplay.PlayerModule.MyPlayerData");
            if (!mine.get()) return {};
            Root info(r,m.Field<Object*>(r,mine.get(),"baseInfoData","Azur.Gameplay.PlayerModule.PlayerInfoData"));
            if (!info.get()) return {};
            Root name(r,m.Field<Object*>(r,info.get(),"playerName","System.String"));
            return name.get() ? r.ReadString(name.get(),256).value_or("") : "";
        }
        if (auto it=roster.find(player);it!=roster.end() && !it->second.name.empty()) return it->second.name;
        auto peer=PeerData(r,manager.get(),id);
        if (!peer.get()) return {};
        auto name = Get(r, peer.get(), "get_playerName", "System.String");
        return r.ReadString(name.get(), 256).value_or("");
    }
    unsigned passTargets{}, passProps{}, passSlots{}, newHits{}, owned{};
    unsigned scoreChecks{}, scoreRecoveries{}, emptyChecks{}, targetChanges{};
    // Aggregate only. Expose where an incomplete party observation stopped
    // without logging player identifiers, entities or individual skill use.
    unsigned absentSource{},absentOwner{},noAmount{},peerRosterPeak{};

    Root Get(const Runtime& r, Object* obj, const char* method, const char* type) {
        return Root(r, m.Invoke(r, m.Member(r, obj, method, type), obj));
    }
    // Game thread only. A table can return a boxed default row on a miss;
    // copy a definition only after both the row and the requested ID match.
    Root DefinitionRow(const Runtime& r,const char* type,int id,const char* key) {
        const auto table=std::string(type)+"Table";
        const auto* get=m.Resolve(r,m.Find(r,table),"GetData",type,{"System.Int32","System.Boolean"},true);
        bool printError{};
        void* args[]{&id,&printError};
        Root row(r,m.Invoke(r,get,nullptr,args));
        managed::Require(row.get() && m.Field<int>(r,row.get(),"rowOffset","System.Int32")>0 &&
            m.Value<int>(r,row.get(),key,"System.Int32")==id,"Kibo table row unavailable");
        return row;
    }
    std::string DefinitionName(const Runtime& r,Object* row,const char* key) {
        auto label=Get(r,row,key,"Lens.Gameplay.Modules.BigWorld.Config.LangString");
        auto text=Get(r,label.get(),"get_value","System.String");
        return text.get() ? r.ReadString(text.get(),256).value_or("") : "";
    }
    struct PetDefinition {
        std::string name;
        std::vector<unsigned> elements;
        Clock::time_point nextLookup{};
    };
    std::map<int,PetDefinition> petDefinitions;
    std::map<std::uint32_t,PetBuild::Definition> talentDefinitions,geneDefinitions;
    const PetDefinition& Species(const Runtime& r,int id) {
        auto& info=petDefinitions[id];
        if ((info.name.empty() || info.elements.empty()) && Clock::now()>=info.nextLookup) try {
            info.nextLookup=Clock::now()+std::chrono::seconds(1);
            auto row=DefinitionRow(r,"Azur.Gameplay.Table.TDPet",id,"get_id");
            if (info.name.empty()) info.name=DefinitionName(r,row.get(),"get_name");
            if (info.elements.empty()) {
                auto list=Get(r,row.get(),"get_element","System.Collections.Generic.List<System.Int32>");
                for (const auto& item:m.List(r,list.get(),"System.Int32")) {
                    const int element=m.Unbox<int>(r,item.get(),"System.Int32");
                    if (element>0) info.elements.push_back(static_cast<unsigned>(element));
                }
            }
        } catch (const std::exception&) {}
        return info;
    }
    std::string PetName(const Runtime& r,Object* data,std::string label) {
        if (!label.empty() || !data) return label;
        try {
            const int id=m.Value<int>(r,data,"get_configId","System.Int32");
            if (id>0) {
                const auto& species=Species(r,id);
                return species.name.empty() ? "#"+std::to_string(id) : species.name;
            }
        } catch (const std::exception&) {}
        return label;
    }
    bool DescribePet(const Runtime& r,int config,PetBuild& pet) {
        pet.elements=Species(r,config).elements;
        bool complete=!pet.elements.empty();
        const auto add=[&](std::uint32_t id,bool talent) {
            if (!id || id>INT32_MAX) return;
            auto& cached=talent ? talentDefinitions : geneDefinitions;
            auto& output=talent ? pet.talentDefinitions : pet.geneDefinitions;
            if (auto it=cached.find(id);it!=cached.end()) {
                output.emplace(id,it->second);
                return;
            }
            try {
                auto row=DefinitionRow(r,talent ? "Azur.Gameplay.Table.TDHomeTalent" : "Azur.Gameplay.Table.TDPetDna",
                                       static_cast<int>(id),talent ? "get_talentId" : "get_id");
                PetBuild::Definition item;
                item.name=DefinitionName(r,row.get(),talent ? "get_talentName" : "get_name");
                item.levelOrRarity=m.Value<int>(r,row.get(),talent ? "get_talentLevel" : "get_rarity","System.Int32");
                if (!item.name.empty() && item.levelOrRarity>0) {
                    output.emplace(id,item);
                    cached.emplace(id,std::move(item));
                    return;
                }
            } catch (const std::exception&) {}
            complete=false;
        };
        for (auto id:pet.talents) add(id,true);
        for (const auto& gene:pet.genes) add(gene.id,false);
        return complete;
    }
    struct ObservedUnit {
        Participant participant;
        Clock::time_point next{};
        unsigned encounter{};
        Clock::time_point lastSkill{};
        bool described{};
        Clock::time_point nextDetails{};
        unsigned definitionAttempts{};
    };
    // Keys are opaque snapshot identities. Re-read a current, valid row
    // before each observation. No managed references leave the Game domain.
    std::map<std::uint64_t, ObservedUnit> observed;
    std::map<int, std::string> effectNames;
    unsigned sampledEffects{}, sampleErrors{};
    // The first observed hit is a combat snapshot, not a permanent base build.
    // Resolve the public enum and the typed getter on the current client.
    auto CombatStats(const Runtime& r, Object* data) {
        std::vector<std::pair<std::string, std::int64_t>> values;
        try {
            auto alive = Get(r, data, "get_aliveProperty", "Lens.Gameplay.Modules.BigWorld.AliveProperty");
            if (!alive.get()) return values;
            const auto stat = [&](const char* key, const char* getter) {
                const auto n = m.Value<float>(r, alive.get(), getter, "System.Single");
                if (std::isfinite(n) && n >= 0 && n <= 1e12f)
                    values.emplace_back(key, std::llround(n));
            };
            stat("hp", "get_hp");
            stat("max_hp", "get_maxHp");
            stat("sp", "get_sp");
            stat("max_sp", "get_maxSp");
            constexpr auto type = "Lens.Gameplay.Modules.BigWorld.EBattlePropertyType";
            values.reserve(4+std::size(combatFields));
            for (const auto& field : combatFields) try {
                auto id = m.StaticField<int>(r, type, field.name, type);
                void* select[]{&id};
                Root attr(r, m.Invoke(r, m.Member(r, alive.get(), "GetBattlePropertyData",
                    "Lens.Gameplay.Modules.BigWorld.BattlePropertyData", {"System.Int32"}), alive.get(), select));
                if (!attr.get() || m.Value<int>(r, attr.get(), "get_id", "System.Int32") != id) continue;
                auto ratio = m.Value<bool>(r, attr.get(), "get_isRatio", "System.Boolean");
                if (ratio != field.ratio) continue;
                void* args[]{&id, &ratio, nullptr};
                auto value = m.Value<float>(r, alive.get(), "GetBattlePropertyCurrentValue", "System.Single",
                    {"System.Int32","System.Boolean","System.Collections.Generic.List<System.Int32>"}, args);
                if (!std::isfinite(value) || std::abs(value) > 1e12f) continue;
                values.emplace_back(field.key, std::llround(value * (field.fractional ? 10000. : 1.)));
            } catch (const std::exception&) { ++sampleErrors; }
        } catch (const std::exception&) { ++sampleErrors; }
        return values;
    }
    void DescribeUnit(const Runtime& r,Object* data,ObservedUnit& unit,Clock::time_point now) {
        const auto& who = unit.participant;
        // An owner can become identifiable after the first combat snapshot.
        const bool localPet=who.kind==SourceKind::Pet && names[who.player].local;
        const auto teammate=who.kind==SourceKind::Pet && !localPet ? roster.find(who.player) : roster.end();
        const bool peerPet=teammate!=roster.end() && teammate->second.rosterId>0;
        // Do not consume the first details sample while owner mapping is missing.
        if (unit.described && ((!localPet && !peerPet) || now<unit.nextDetails)) return;
        if (localPet || peerPet) unit.nextDetails=now+std::chrono::seconds(2);
        try {
            const auto config = m.Value<int>(r,data,"get_configId","System.Int32");
            const auto level = m.Value<int>(r,data,"get_level","System.Int32");
            if (config > 0 && level > 0) {
                PetBuild pet;
                if (localPet) try {
                    pet=PetDetails(r,who.petGuid,config);
                } catch (const std::exception&) { ++sampleErrors; }
                if (peerPet) {
                    const auto& member=teammate->second;
                    auto appearance=member.appearances.find(config);
                    if (appearance!=member.appearances.end()) pet=appearance->second;
                    try { pet.Merge(PetDetails(r,who.petGuid,config,member.rosterId,who.player,data)); }
                    catch (const std::exception&) { ++sampleErrors; }
                }
                const bool ready=!pet.identified || DescribePet(r,config,pet);
                if (pet.SixAxes() && !pet.talents.empty() && pet.crown>0 && (ready || ++unit.definitionAttempts>=3))
                    unit.nextDetails=Clock::time_point::max();
                meter.Describe(now,who,level,config,unit.described ? decltype(CombatStats(r,data)){} : CombatStats(r,data),std::move(pet));
                if (auto it=roster.find(who.player);it!=roster.end() && !names[who.player].local)
                    it->second.PairUnique(meter,who.player);
                unit.described = true;
            }
        } catch (const std::exception&) { ++sampleErrors; }
    }
    void ObserveUnit(const Runtime& r, Object* data, ObservedUnit& unit, Clock::time_point now,
                     bool ownerConfirmed = false) {
        if (unit.lastSkill == now || !meter.Active() || unit.encounter != meter.Number()) return;
        const auto& who = unit.participant;
        const auto player = m.Value<int>(r,data,"get_playerId","System.Int32");
        if (player != who.player && !(player <= 0 && ownerConfirmed)) return;
        unit.lastSkill = now;
        DescribeUnit(r,data,unit,now);
        int skill = -1, frame{};
        try {
            auto current = Get(r, data, "get_skillSyncInfo", "Lens.Gameplay.Modules.BigWorld.SkillSyncInfo");
            if (current.get()) {
                const auto state = m.Value<int>(r,current.get(),"get_skillState",
                    "Lens.Gameplay.Modules.BigWorld.ESkillStateType");
                if (!state) skill = 0;
                else {
                    frame = m.Value<int>(r,current.get(),"get_curFrame","System.Int32");
                    skill = m.Value<int>(r,current.get(),"get_curSkillId","System.Int32");
                }
            }
        } catch (const std::exception&) { ++sampleErrors; }
        // Hit attribution needs this sample's skill. The heavier status list
        // keeps its independent cadence even during multi-target bursts.
        if (now < unit.next) {
            meter.Observe(now,who,nullptr,skill,frame);
            return;
        }
        unit.next = now + std::chrono::milliseconds(150);
        ActiveEffects effects;
        bool valid{};
        try {
            auto prop = Get(r,data,"get_elementProperty","Lens.Gameplay.Modules.BigWorld.ElementProperty");
            if (prop.get()) {
                auto list = Get(r,prop.get(),"get_existElements",
                    "System.Collections.Generic.List<Lens.Gameplay.Modules.BigWorld.BaseElement>");
                for (auto& item : m.List(r,list.get(),"Lens.Gameplay.Modules.BigWorld.BaseElement")) {
                    auto* buff = item.get();
                    if (!buff || m.Name(r,buff) != "Lens.Gameplay.Modules.BigWorld.BuffElement" ||
                        m.Value<bool>(r,buff,"get_free","System.Boolean")) continue;
                    const auto uid = m.Value<std::uint64_t>(r,buff,"get_uniqueId","System.UInt64");
                    const auto id = m.Value<int>(r,buff,"get_elementConfigId","System.Int32");
                    if (!uid || id <= 0) continue;
                    auto& effect = effects[uid];
                    effect.id = id;
                    effect.stacks = (std::max)(1,m.Value<int>(r,buff,"get_numberLayers","System.Int32"));
                    if (!effectNames.contains(id) && effectNames.size()<2048) {
                        auto name = Get(r,buff,"get_elementName","System.String");
                        effectNames[id] = name.get() ? r.ReadString(name.get(),256).value_or("") : "";
                    }
                    if (auto known=effectNames.find(id);known!=effectNames.end()) effect.name=known->second;
                    try {
                        auto src = Get(r,buff,"get_p_attackerData","Lens.Gameplay.Modules.BigWorld.AliveData");
                        if (src.get()==data) effect.from=who;
                        else if (src.get()) {
                            const auto type=m.Name(r,src.get());
                            const auto kind=type=="Lens.Gameplay.Modules.BigWorld.HeroData" ? SourceKind::Hero :
                                type=="Lens.Gameplay.Modules.BigWorld.PetData" || type=="Lens.Gameplay.Modules.BigWorld.KiBoData"
                                ? SourceKind::Pet : SourceKind::Unknown;
                            const auto pid=m.Value<int>(r,src.get(),"get_playerId","System.Int32");
                            auto name=Get(r,src.get(),"get_configName","System.String");
                            if (pid>0 && (name.get() || kind==SourceKind::Pet) && kind!=SourceKind::Unknown) {
                                auto title=name.get() ? r.ReadString(name.get(),256).value_or("") : "";
                                if (kind==SourceKind::Pet) title=PetName(r,src.get(),std::move(title));
                                effect.from={pid,std::move(title),kind,
                                    kind==SourceKind::Pet ? PetIdentity(r,src.get()) : 0};
                                // A support Kibo may never score a hit. Read the
                                // source snapshot, not its own effects recursively.
                                if (kind==SourceKind::Pet && pid==who.player && !effect.from.name.empty()) {
                                    auto& caster=observed[reinterpret_cast<std::uintptr_t>(src.get())];
                                    if (caster.encounter!=meter.Number() || caster.participant!=effect.from)
                                        caster={effect.from,{},meter.Number()};
                                    DescribeUnit(r,src.get(),caster,now);
                                }
                            }
                        }
                    } catch (const std::exception&) { /* The caster may have left the scene. */ }
                }
                valid = list.get()!=nullptr;
                sampledEffects += static_cast<unsigned>(effects.size());
            }
        } catch (const std::exception&) { ++sampleErrors; }
        meter.Observe(now,who,valid ? &effects : nullptr,skill,frame);
    }
    Root PeerData(const Runtime& r,Object* manager,std::uint32_t id) {
        void* args[]{&id};
        return Root(r,m.Invoke(r,m.Member(r,manager,"GetOtherPlayerData",
            "Azur.Gameplay.PlayerModule.OtherPlayerData",{"System.UInt32"}),manager,args));
    }
    Root PeerFormation(const Runtime& r,int player) {
        constexpr auto world="Lens.Gameplay.Modules.Azur.AzurWorld";
        Root manager(r,m.Invoke(r,m.Resolve(r,m.Find(r,world),"get_playerMgr",
            "Azur.Gameplay.PlayerModule.PlayerManager",{},true)));
        if (!manager.get()) return Root(r,nullptr);
        auto peer=PeerData(r,manager.get(),static_cast<std::uint32_t>(player));
        if (!peer.get()) return Root(r,nullptr);
        return Get(r,peer.get(),"get_mainControlFormationHero","Azur.Gameplay.PlayerModule.OtherPlayerFormationHero");
    }
    void ObserveDeployedPet(const Runtime& r,int player,PlayerLabel& label,Clock::time_point now,
                            std::map<int,int>* deployed=nullptr) {
        if (label.petEncounter==meter.Number() && now<label.nextPetCheck) return;
        label.nextPetCheck=now+std::chrono::milliseconds(250);
        label.petEncounter=meter.Number();
        // A delayed hit can come from a previous hero. Read both handles from
        // one deployment, not from the last two actors in the damage stream.
        const auto entryId=roster.find(player);
        const int account=entryId==roster.end() ? player : entryId->second.rosterId;
        auto deployment=label.local ? MyPlayer(r) : PeerFormation(r,account);
        if (!deployment.get()) return;
        auto current=Get(r,deployment.get(),"GetHeroEntity","Lens.Gameplay.Modules.BigWorld.EntityHandle");
        if (!current.get() || !m.Value<bool>(r,current.get(),"IsValid","System.Boolean")) return;
        auto hero=Get(r,current.get(),"get_entity","Lens.Gameplay.Modules.BigWorld.Entity");
        if (!hero.get() || m.Name(r,hero.get())!="Lens.Gameplay.Modules.BigWorld.HeroEntity") return;
        const auto heroOwner=m.Value<int>(r,hero.get(),"Lens.Framework.Utility.ICombatNumericalUnit.get_playerId","System.Int32");
        if (heroOwner!=player) {
            if (deployed && !label.local && heroOwner>0 && entryId!=roster.end() &&
                m.Field<std::uint32_t>(r,deployment.get(),"playerId","System.UInt32")==static_cast<unsigned>(account))
                deployed->emplace(player,heroOwner);
            return;
        }
        auto title=Get(r,hero.get(),"Lens.Framework.Utility.ICombatNumericalUnit.get_configName","System.String");
        if (!title.get()) return;
        const Participant currentHero{player,r.ReadString(title.get(),256).value_or(""),SourceKind::Hero};
        if (entryId!=roster.end() && !currentHero.name.empty()) try {
            Root heroData(r,m.Field<Object*>(r,hero.get(),"data","Lens.Gameplay.Modules.BigWorld.HeroData"));
            if (heroData.get()) {
                auto& h=observed[reinterpret_cast<std::uintptr_t>(heroData.get())];
                if (h.encounter!=meter.Number() || h.participant!=currentHero) h={currentHero,{},meter.Number()};
                DescribeUnit(r,heroData.get(),h,now);
            }
        } catch (const std::exception&) { ++sampleErrors; }
        auto handle=Get(r,deployment.get(),"GetPetEntity","Lens.Gameplay.Modules.BigWorld.EntityHandle");
        if (!handle.get() || !m.Value<bool>(r,handle.get(),"IsValid","System.Boolean")) return;
        auto entity=Get(r,handle.get(),"get_entity","Lens.Gameplay.Modules.BigWorld.Entity");
        const auto type=m.Name(r,entity.get());
        if (type!="Lens.Gameplay.Modules.BigWorld.KiBoEntity" && type!="Lens.Gameplay.Modules.BigWorld.PetEntity") return;
        auto* field=r.FindField(r.Functions().il2cpp_object_get_class(entity.get()),"data");
        if (!field) return;
        const auto shape=r.TypeName(r.Functions().il2cpp_field_get_type(field));
        if (shape!="Lens.Gameplay.Modules.BigWorld.EntityData" &&
            shape!="Lens.Gameplay.Modules.BigWorld.KiBoData" && shape!="Lens.Gameplay.Modules.BigWorld.PetData" &&
            shape!="Lens.Gameplay.Modules.BigWorld.AliveData") return;
        Root data(r,m.Field<Object*>(r,entity.get(),"data",shape.c_str()));
        const auto kind=m.Name(r,data.get());
        if (kind!="Lens.Gameplay.Modules.BigWorld.KiBoData" && kind!="Lens.Gameplay.Modules.BigWorld.PetData") return;
        const int owner=m.Value<int>(r,data.get(),"get_playerId","System.Int32");
        if (owner>0 && owner!=player) return;
        auto& entry=observed[reinterpret_cast<std::uintptr_t>(data.get())];
        auto name=Get(r,data.get(),"get_configName","System.String");
        const Participant pet{player,PetName(r,data.get(),name.get() ? r.ReadString(name.get(),256).value_or("") : ""),
                              SourceKind::Pet,PetIdentity(r,data.get())};
        if (pet.name.empty()) return;
        if (entry.encounter!=meter.Number() || entry.participant!=pet)
            entry={pet,{},meter.Number()};
        ObserveUnit(r,data.get(),entry,now,true);
        meter.Pair(currentHero,pet);
    }
    HitTraits Traits(const Runtime& r,Object* record) {
        HitTraits result;
        try {
            result.type=m.Field<int>(r,record,"type","Lens.Gameplay.Modules.BigWorld.EDamageType");
            result.element=m.Field<int>(r,record,"damageElementalType","Lens.Gameplay.Modules.BigWorld.EDamageElementalType");
            result.category=m.Field<int>(r,record,"damageCategory","System.Int32");
        } catch (const std::exception&) { ++sampleErrors; }
        return result;
    }
    void Add(const Runtime& r, Object* rec, Clock::time_point now, const std::string& target,
             std::uint64_t targetId) {
        constexpr auto unit = "Lens.Framework.Utility.ICombatNumericalUnit";
        constexpr auto playerId = "Lens.Framework.Utility.ICombatNumericalUnit.get_playerId";
        auto actor = [&]() -> Root {
            auto source=Get(r,rec,"Lens.Framework.Utility.IDamageRecord.get_attacker",unit);
            // The record owns this handle in both solo and team battles.
            // Require its live identity even before a scoreboard is available.
            if (source.get()) return source;
            Root handle(r,m.Field<Object*>(r,rec,"attacker","Lens.Gameplay.Modules.BigWorld.EntityHandle"));
            if (!handle.get() || !m.Value<bool>(r,handle.get(),"IsValid","System.Boolean")) return Root(r,nullptr);
            return Get(r,handle.get(),"get_entity","Lens.Gameplay.Modules.BigWorld.Entity");
        }();
        const auto unowned=[&] {
            if (meter.Active())
                meter.UnownedHit(now,m.Field<int>(r,rec,"dmgSkillId","System.Int32"),
                    m.Field<float>(r,rec,"RealDamage","System.Single"),Traits(r,rec));
        };
        if (!actor.get()) { ++absentSource; unowned(); return; }
        const auto type = m.Name(r, actor.get());
        const auto kind = type == "Lens.Gameplay.Modules.BigWorld.HeroEntity" ? SourceKind::Hero :
            type == "Lens.Gameplay.Modules.BigWorld.PetEntity" || type == "Lens.Gameplay.Modules.BigWorld.KiBoEntity"
            ? SourceKind::Pet : SourceKind::Unknown;
        auto player = m.Value<int>(r, actor.get(), playerId, "System.Int32");
        const bool viaOwner = player <= 0;
        if (viaOwner) {
            auto owner = Get(r, actor.get(), "Lens.Framework.Utility.ICombatNumericalUnit.get_owner", unit);
            if (owner.get()) player=m.Value<int>(r,owner.get(),playerId,"System.Int32");
            if (player<=0) {
                ++absentOwner;
                // Keep evidence separate from credited hits. A monster effect
                // or stage mechanic cannot be assigned by timing alone.
                unowned();
                return;
            }
        }
        auto name = Get(r, actor.get(), "Lens.Framework.Utility.ICombatNumericalUnit.get_configName", "System.String");
        // The raw skill value can be positive while the applied amount is zero.
        const auto damage = m.Field<float>(r, rec, "RealDamage", "System.Single");
        if (!std::isfinite(damage) || damage<0 || damage>1e12f) { ++noAmount; return; }
        if (damage>0) ++owned;
        else {
            ++noAmount;
            if (!meter.Active()) return;
        }
        auto& label = names[player];
        if (label.name.empty() && now >= label.nextLookup) {
            // Peer information can arrive after the first hit. Do not query
            // the same unavailable name on every hit in a burst.
            label.nextLookup = now + std::chrono::seconds(1);
            try { label.name = PlayerName(r, player, label.local); }
            catch (const std::exception&) { ++sampleErrors; }
        }
        auto actorName = name.get() ? r.ReadString(name.get()).value_or("") : "";
        std::optional<Root> data;
        if (kind!=SourceKind::Unknown) try {
            const auto dataType = kind == SourceKind::Hero ? "Lens.Gameplay.Modules.BigWorld.HeroData" :
                type == "Lens.Gameplay.Modules.BigWorld.KiBoEntity" ? "Lens.Gameplay.Modules.BigWorld.KiBoData" :
                "Lens.Gameplay.Modules.BigWorld.PetData";
            data.emplace(r,m.Field<Object*>(r,actor.get(),"data",dataType));
        } catch (const std::exception&) { ++sampleErrors; }
        if (kind==SourceKind::Pet && data) actorName=PetName(r,data->get(),std::move(actorName));
        const auto petGuid=kind==SourceKind::Pet && data && data->get() ? PetIdentity(r,data->get()) : 0;
        meter.Record(now, player, actorName, m.Field<int>(r, rec, "dmgSkillId", "System.Int32"),
                     damage, target, kind, label.name, targetId, label.local,false,petGuid,Traits(r,rec));
        if (!meter.Active() || kind == SourceKind::Unknown) return;
        if (damage >= 0.5f && player > 0) cabbird::plugins::usage::Used();
        // A second pet of the same species can land its first hit inside the
        // previous deployment's throttle window. Recheck the actual handles
        // once for a new individual; a delayed hit is not itself a pairing.
        const Participant source{player,actorName,kind,petGuid};
        if (damage>0 && (kind==SourceKind::Hero || kind==SourceKind::Pet)) try {
            if (petGuid) {
                const auto it=observed.find(reinterpret_cast<std::uintptr_t>(data->get()));
                if (it==observed.end() || it->second.encounter!=meter.Number() || it->second.participant!=source)
                    label.nextPetCheck={};
            }
            ObserveDeployedPet(r,player,label,now);
        } catch (const std::exception&) { ++sampleErrors; }
        try {
            if (!data || !data->get()) return;
            auto& entry = observed[reinterpret_cast<std::uintptr_t>(data->get())];
            if (entry.encounter != meter.Number() || entry.participant != source)
                entry = {source,{},meter.Number()};
            ObserveUnit(r,data->get(),entry,now,viaOwner);
        } catch (const std::exception&) { ++sampleErrors; }
    }
    void ObserveBattle(const Runtime& r, Clock::time_point now) {
        constexpr auto handle = "Lens.Gameplay.Modules.BigWorld.EntityHandle";
        Root controlled(r,m.Invoke(r,m.Resolve(r,m.Find(r,"Lens.Gameplay.Modules.BigWorld.EntityManager"),
            "get_ControllingEntity",handle,{},true)));
        if (!controlled.get() || m.Name(r,controlled.get()) != handle ||
            !m.Value<bool>(r,controlled.get(),"IsValid","System.Boolean")) return;
        const auto* battle = m.Resolve(r,m.Find(r,"Lens.Gameplay.Modules.BigWorld.BattleManager"),
            "IsInBattle","System.Boolean",{handle},true);
        void* args[]{controlled.get()};
        meter.Battle(m.Unbox<bool>(r,m.Invoke(r,battle,nullptr,args),"System.Boolean"),now);
    }
    void Inspect(const Runtime& r, const CabbirdUnityEntityV1& row, Clock::time_point now) {
        ++passTargets;
        Root data(r, reinterpret_cast<Object*>(static_cast<std::uintptr_t>(row.entity_data)));
        auto prop = Get(r, data.get(), "get_damageRecordProperty", "Lens.Gameplay.Modules.BigWorld.DamageRecordProperty");
        auto& target = targets[row.entity_id];
        target.seen = now;
        if (!prop.get()) return; // A missing property is not evidence the previous hits expired.
        ++passProps;
        const int frame = m.Value<int>(r, prop.get(), "get_latestDamagedFrame", "System.Int32");
        const int tail = m.Value<int>(r, prop.get(), "get_recordsTail", "System.Int32");
        // A replicated cumulative score can advance without a change in
        // frame/tail. Recheck once per score update, not every render frame.
        const bool unchanged=target.initialized && target.frame==frame && target.tail==tail;
        if (unchanged && (!teamMembers || target.checkedScore==teamUpdates)) return;
        if (unchanged) ++scoreChecks;
        auto array = Get(r, prop.get(), "get_attackerRecords", "Lens.Gameplay.Modules.BigWorld.DamageRecord[]");
        std::vector<HitKey> keys;
        std::vector<Root> records;
        if (array.get()) {
            const auto length = r.Functions().il2cpp_array_length(array.get());
            if (length>4096) { ++sampleErrors; return; }
            const auto* get = m.Resolve(r, m.Find(r, "System.Array"), "GetValue", "System.Object", {"System.Int32"});
            for (int i = 0; static_cast<std::size_t>(i) < length; ++i) {
                void* args[]{&i};
                Root rec(r, m.Invoke(r, get, array.get(), args));
                if (!rec.get()) continue;
                managed::Require(m.Name(r, rec.get()) == "Lens.Gameplay.Modules.BigWorld.DamageRecord",
                                 "Unexpected damage record type");
                keys.push_back({m.Field<std::uint64_t>(r, rec.get(), "uniqueId", "System.UInt64"),
                                m.Value<int>(r, rec.get(), "get_version", "System.Int32"),
                                m.Value<std::uint32_t>(r, rec.get(), "get_objIndex", "System.UInt32")});
                records.push_back(std::move(rec));
            }
        }
        // A replicated target can expose only the latest record, not a history.
        // Never append the same hit from both sources.
        if (teamMembers && keys.empty() && frame>0) try {
            auto latest=Get(r,prop.get(),"get_latestRecord","Lens.Gameplay.Modules.BigWorld.DamageRecord");
            if (latest.get()) {
                keys.push_back({m.Field<std::uint64_t>(r,latest.get(),"uniqueId","System.UInt64"),
                                m.Value<int>(r,latest.get(),"get_version","System.Int32"),
                                m.Value<std::uint32_t>(r,latest.get(),"get_objIndex","System.UInt32")});
                records.push_back(std::move(latest));
            }
        } catch (const std::exception&) { ++sampleErrors; }
        // Newly spawned waves may already have been hit before our first poll.
        // Initial scene entities still get the normal baseline.
        if (teamMembers && !target.initialized && completedPass) target.ring.Update({});
        auto fresh = target.ring.Update(keys);
        target.checkedScore=teamUpdates;
        if (unchanged) {
            scoreRecoveries+=static_cast<unsigned>(fresh.size());
            if (keys.empty()) ++emptyChecks;
        }
        passSlots += static_cast<unsigned>(keys.size());
        if (!newHits && !fresh.empty()) report = {};
        newHits += static_cast<unsigned>(fresh.size());
        target.initialized = true;
        target.frame = frame;
        target.tail = tail;
        if (!fresh.empty()) {
            // Query once per fresh batch. The host can cache a label by address;
            // read the current config name on each new gameplay identity.
            auto id=target.battleId ? target.battleId : row.entity_id;
            try {
                const int entity=m.Value<int>(r,data.get(),"get_entityId","System.Int32");
                const int config=m.Value<int>(r,data.get(),"get_configId","System.Int32");
                if (entity>0 && config>0) id=BattleTargetId(row.entity_id,entity,config);
                if (target.battleId!=id) {
                    if (target.battleId) ++targetChanges;
                    target.battleName.clear();
                }
                if (target.battleName.empty()) {
                    auto title=Get(r,data.get(),"get_configName","System.String");
                    if (title.get()) target.battleName=r.ReadString(title.get(),256).value_or("");
                }
            } catch (const std::exception&) { ++sampleErrors; }
            target.battleId=id;
            if (target.battleName.empty() && row.label && row.label_size)
                target.battleName.assign(row.label,row.label_size);
            for (auto i : fresh) Add(r, records[i].get(), now, target.battleName, id);
        }
        dirty |= !fresh.empty();
    }
public:
    AccountHero Protagonist(const Runtime& r) {
        auto mine=MyPlayer(r);
        if (!mine.get()) return {};
        Root info(r,m.Field<Object*>(r,mine.get(),"baseInfoData","Azur.Gameplay.PlayerModule.PlayerInfoData"));
        if (!info.get()) return {};
        const auto player=m.Field<std::uint32_t>(r,info.get(),"id","System.UInt32");
        if (!player) return {};
        constexpr auto type="Azur.Gameplay.PlayerModule.EPlayerSexType";
        auto sex=m.Field<int>(r,info.get(),"sex",type);
        if (sex!=m.StaticField<int>(r,type,"Male",type) && sex!=m.StaticField<int>(r,type,"Female",type))
            return {};
        void* args[]{&sex};
        const auto* method=m.Resolve(r,m.Find(r,"Azur.Gameplay.PlayerModule.MyPlayerHelper"),
            "GetPlayerDefaultId","System.Int32",{type},true);
        const auto config=m.Unbox<int>(r,m.Invoke(r,method,nullptr,args),"System.Int32");
        return config>0 ? AccountHero{player,config} : AccountHero{};
    }
    std::string Language(const Runtime& r) {
        constexpr auto manager="Lens.Gameplay.Managers.I18NManager.I18NManager";
        Root tag(r,m.Invoke(r,m.Resolve(r,m.Find(r,manager),"get_CurLanguageTag","System.String",{},true)));
        return tag.get() ? r.ReadString(tag.get(),32).value_or("") : "";
    }
    std::string selfLabel;
    struct Stats {
        int world{};
        unsigned entities{}, monsters{}, props{}, readSlots{}, hits{}, attributed{};
    } stats;
    Clock::time_point report{};
    bool dirty{};
    int Dungeon() const { return dungeon; }
    bool InScene() const { return scene.has_value(); }
    bool InFight() const { return meter.Active(); }
    std::int64_t CurrentStart() const { return meter.CurrentStart(); }
    unsigned Effects() const { return sampledEffects; }
    unsigned TeamMembers() const { return teamMembers; }
    unsigned TeamSlots() const { return teamSlots; }
    unsigned PeerSlots() const { return meter.FormationCount(true); }
    unsigned PeerRosterPeak() const { return peerRosterPeak; }
    const auto& PeerChecks() const { return peerChecks; }
    unsigned AbsentSource() const { return absentSource; }
    unsigned AbsentOwner() const { return absentOwner; }
    unsigned NoAmount() const { return noAmount; }
    unsigned TeamUpdates() const { return teamUpdates; }
    unsigned ScoreChecks() const { return scoreChecks; }
    unsigned ScoreRecoveries() const { return scoreRecoveries; }
    unsigned EmptyChecks() const { return emptyChecks; }
    unsigned TargetChanges() const { return targetChanges; }
    unsigned ReadErrors() const { return sampleErrors; }
    unsigned Names() const {
        return static_cast<unsigned>(std::count_if(names.begin(), names.end(), [](const auto& row){return !row.second.name.empty();}));
    }
    auto Snapshot(bool details = true) const { return meter.History(details); }
    auto Preview(std::int64_t start) const { return meter.Preview(start); }
    bool DiscardExpired() { return meter.DiscardExpired(std::chrono::system_clock::now()); }
    bool Forget(std::int64_t start) { return meter.Forget(start); }
    auto Take() { return meter.Take(); }
    void Close(const char* reason) { meter.Finish(reason); }
    void Reset(bool clearHistory = true) {
        passTargets = passProps = passSlots = newHits = owned = 0;
        absentSource=absentOwner=noAmount=peerRosterPeak=0;
        peerChecks={};
        stats = {};
        report = {};
        targets.clear();
        names.clear();
        roster.clear();
        combatIds.clear();
        teamUpdates=teamMembers=teamSlots=0;
        scoreChecks=scoreRecoveries=emptyChecks=targetChanges=0;
        observed.clear();
        effectNames.clear();
        sampledEffects = sampleErrors = 0;
        if (clearHistory) {
            meter = {};
            scene.reset();
            dungeon = 0;
        }
        cursor = 0;
        completedPass=false;
        next = {};
        dirty = true;
    }
    void Poll(const Runtime& r, const CabbirdUnityEntitiesServiceV1& entities) {
        const auto now = Clock::now();
        if (now < next) return;
        meter.Expire(now);
        if (!meter.Active()) observed.clear();
        constexpr auto type = "Lens.Gameplay.Modules.Azur.AzurWorld";
        Root world(r, m.Invoke(r, m.Resolve(r, m.Find(r, type), "get_Instance", type, {}, true)));
        // An unknown map ID is not a logout. Instance combat can still have valid entities.
        std::optional<int> id;
        if (world.get() && m.Value<bool>(r, world.get(), "get_inGame", "System.Boolean"))
            id = m.Value<int>(r, world.get(), "get_CurWorldId", "System.Int32");
        int instance = id==scene ? dungeon : 0;
        const bool refresh=id && (id!=scene || now>=checkDungeon);
        if (refresh) {
            checkDungeon = now + std::chrono::milliseconds(500);
            try { instance=CurrentDungeon(r); }
            catch (const std::exception&) { ++sampleErrors; } // Optional labels must not stop sampling.
        }
        if (id==scene && dungeon==0 && instance>0 && meter.Active()) {
            // The match adapter can become ready after the first hit.
            meter.IdentifyDungeon(instance);
            dungeon=instance;
        }
        if (id != scene || instance != dungeon) {
            if (!id) meter.Finish("map_change");
            if (instance>0 && instance==dungeon) {
                // New world handles, same players, team totals and encounter.
                observed.clear();
                targets.clear();
                cursor=0;
                passTargets=passProps=passSlots=0;
            } else Reset(false);
            scene = id;
            dungeon = instance;
            meter.Scene(id.value_or(0), dungeon);
        }
        // The adapter can still expose a former teammate's final score after
        // the dungeon ID has cleared. Never start a new fight from that row.
        if (refresh && id.value_or(0)>0 && dungeon>0) try { ReadParty(r,now); } catch (const std::exception&) { ++sampleErrors; }
        if (!scene) { next = now + std::chrono::milliseconds(500); return; }
        if (entities.set_want_labels) entities.set_want_labels(entities.user, 1);
        const auto count = entities.entity_count(entities.user);
        const auto deadline = now + std::chrono::microseconds(750);
        while (cursor < count) {
            CabbirdUnityEntityV1 row{sizeof(row)};
            if (cabbird::sdk::Succeeded(entities.entity_at(entities.user, static_cast<std::uint32_t>(cursor++), &row))
                && row.struct_size >= sizeof(row) && row.entity_data
                && (row.flags & CABBIRD_UNITY_ENTITY_V1_VALID) && !(row.flags & CABBIRD_UNITY_ENTITY_V1_STALE)) {
                if (row.kind == CABBIRD_UNITY_ENTITY_V1_KIND_MONSTER) try { Inspect(r, row, now); }
                    catch (const std::exception&) { ++sampleErrors; }
                if (const auto it = observed.find(row.entity_data); it != observed.end() && now >= it->second.next) {
                    try {
                        Root data(r,reinterpret_cast<Object*>(static_cast<std::uintptr_t>(row.entity_data)));
                        ObserveUnit(r,data.get(),it->second,now);
                    } catch (const std::exception&) { ++sampleErrors; }
                }
            }
            if (Clock::now() >= deadline) break;
        }
        if (cursor >= count) {
            // In co-op a local exit from combat is not a party battle end.
            // Preserve the idle timeout and scene-change boundary.
            if (meter.Active() && !teamMembers) {
                try { ObserveBattle(r,now); }
                catch (const std::exception&) { ++sampleErrors; } // Keep the inactivity / map-change fallback.
            }
            if (meter.Active()) for (auto& [pid,label] : names) {
                if (!label.name.empty() || now < label.nextLookup) continue;
                label.nextLookup = now + std::chrono::seconds(1);
                try {
                    label.name = PlayerName(r,pid,label.local);
                    if (!label.name.empty()) { meter.ResolveName(pid,label.name,label.local); dirty = true; }
                } catch (const std::exception&) { ++sampleErrors; }
            }
            stats = {*scene, count, passTargets, passProps, passSlots, newHits, owned};
            passTargets = passProps = passSlots = 0;
            cursor = 0;
            completedPass=true;
            next = now + std::chrono::milliseconds(teamMembers ? 32 : 80);
            std::erase_if(targets, [&](const auto& item) { return now - item.second.seen > std::chrono::seconds(5); });
        }
    }
};
} // namespace damage_stats
