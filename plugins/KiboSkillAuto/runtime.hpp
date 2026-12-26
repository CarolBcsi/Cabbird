// SPDX-License-Identifier: AGPL-3.0-only
// Original: mayuzumi (#281, 3df2634) | Native C++ port: CarolBicsi
#pragma once
#include "engine.hpp"
#include "catalog_sync.hpp"
#include <charconv>
#include <sstream>
namespace ksa {
inline constexpr auto World = "Lens.Gameplay.Modules.Azur.AzurWorld";
inline constexpr auto Big = "Lens.Gameplay.Modules.BigWorld.";
inline constexpr auto Callback = "Azur.Gameplay.Core.Net.OnNetMsgCallback";
inline constexpr auto AbyssMode = "Protocal.Cs.AbyssModeType";
inline constexpr auto PosData = "Azur.Gameplay.PlayerModule.FormationPosData";
class Backend {
protected:
    n::Runtime& r; CatalogSync& sync; std::map<int,TaskRow>& rows; double& popupAt;
public:
    Backend(n::Runtime& runtime,CatalogSync& catalog,std::map<int,TaskRow>& taskRows,double& lastPopup)
        :r(runtime),sync(catalog),rows(taskRows),popupAt(lastPopup){}
    n::Object* Manager(std::string_view name,std::string_view type) {return r.Invoke(r.Method(World,name,type,{},true));}
    n::Object* Player() {return Manager("get_playerMgr","Azur.Gameplay.PlayerModule.PlayerManager");}
    n::Object* Form() {return Manager("get_formationMgr","Azur.Gameplay.PlayerModule.FormationManager");}
    n::Object* DungeonMgr() {return Manager("get_DungeonMgr","Azur.Gameplay.Dungeon.DungeonManager");}
    n::Object* AbyssMgr() {return Manager("get_abyssMgr","Azur.Gameplay.Abyss.AbyssManager");}
    n::Object* AbyssStore() {return r.Ref(AbyssMgr(),"m_abyssStore","Azur.Gameplay.UI.AbbysStore");}
    Account Owner() {
        auto* manager = Player();
        if (!manager) return {};
        auto* mine = Call(r,manager,"get_myPlayerData","Azur.Gameplay.PlayerModule.MyPlayerData");
        if (!mine) return {};
        Account account{Number<std::uint32_t>(r,manager,"get_myPlayerId"),
                        Number<Guid>(r,manager,"get_myDisplayPlayerId")};
        if (!account || account.player != Number<std::uint32_t>(r,mine,"get_playerId") ||
            account.display != Number<Guid>(r,mine,"get_displayPlayerId")) return {};
        return account;
    }
    n::Object* Table(std::string_view data) {
        bool force{}; const auto type=std::string("Azur.Gameplay.Table.")+std::string(data)+"Table";
        auto* table=r.Invoke(r.Method(type,"GetInstance",type,{Bool},true),nullptr,{&force});
        n::Require(table,"Game table unavailable: "+type); return table;
    }
    n::Object* Row(std::string_view data,int id) {
        bool tips{}; const auto type=std::string("Azur.Gameplay.Table.")+std::string(data);
        auto* row=r.Invoke(r.Method(type+"Table","GetData",type,{Int,Bool},true),nullptr,{&id,&tips});
        n::Require(row && r.Read<std::int32_t>(row,"rowOffset",Int)>0,"Missing game table row: "+type+"#"+std::to_string(id)); return row;
    }
    template<class F> void EachRow(std::string_view data,F fn) {
        auto* table=Table(data); auto* iterator=Call(r,table,"GetKeysEnumerator","@value");
        const int expected = Number<int>(r,table,"get_count");
        int count{};
        try {
            while (Number<bool>(r,iterator,"MoveNext")) {
                const int key = Number<int>(r,iterator,"get_Current");
                auto* row = Row(data,key);
                n::Require(Number<int>(r,row,"get_id") == key, "Game table key mismatch");
                fn(row);
                ++count;
            }
        }
        catch (...) {try{Call(r,iterator,"Dispose",Void);}catch(...){} throw;}
        Call(r,iterator,"Dispose",Void);
        n::Require(count == expected, "Incomplete game table: "+std::string(data));
    }
    std::string Name(n::Object* row) {
        auto* cls=r.Api().v1.il2cpp_object_get_class(row);
        if (auto* m=r.TryMethod(cls,"get_name",String)) return Text(r,r.Invoke(m,row));
        return Text(r,Call(r,row,"get_name","Lens.Gameplay.Modules.BigWorld.Config.LangString"));
    }
    void TaskRows() {
        if (!rows.empty()) return;
        std::map<int,TaskRow> next;
        EachRow("TDIconographyTask",[&](n::Object* row) {
            const int id = Number<int>(r,row,"get_id");
            const auto text = Text(r,Call(r,row,"get_taskcondition",String));
            n::Require(id > 0 && !text.empty(),"Invalid catalog task row");
            TaskRow definition{id};
            if (text.starts_with("13081|")) {
                auto task = SkillDefinition(id,Number<int>(r,row,"get_nextTaskId"),text);
                n::Require(task.has_value(),"Invalid skill catalog task definition");
                definition = *task;
            }
            n::Require(next.emplace(id,definition).second,"Duplicate catalog task ID");
        });
        std::map<int,std::vector<int>> roots;
        EachRow("TDPet",[&](n::Object* pet) {
            auto* ids = Call(r,pet,"get_iconographyTaskId","System.Collections.Generic.List<System.Int32>");
            if (!ids) return;
            auto tasks = r.Ints(ids);
            if (!tasks.empty())
                n::Require(roots.emplace(Number<int>(r,pet,"get_id"),std::move(tasks)).second,
                           "Duplicate Kibo catalog identity");
        });
        n::Require(BindSkillChains(next,roots),"Invalid Kibo catalog task links");
        rows = std::move(next);
    }
    n::Object* OwnPets() {
        auto* manager = Manager("get_petMgr","Azur.Gameplay.PlayerModule.PetManager");
        auto* store = Call(r,manager,"get_m_PetStore","Lens.Gameplay.UI.PetStore");
        auto* all = Call(r,store,"GetOwnPetDic","System.Collections.Generic.Dictionary<System.UInt64,Lens.Gameplay.UI.PetData>");
        n::Require(all,"Owned Kibo catalog unavailable");
        return all;
    }
    Pet ReadPet(n::Object* p) {
        n::Require(p,"Missing owned Kibo catalog row");
        Pet pet;
        pet.species = r.Read<int>(p,"configId",Int);
        pet.guid = r.Read<Guid>(p,"guid",ULong);
        n::Require(pet.species > 0 && pet.guid,"Invalid owned Kibo catalog identity");
        pet.working = r.Read<int>(p,"workStatus","Protocal.Cs.PetStationedWorkStatusType") != 0 ||
                      r.Read<std::uint32_t>(p,"workBuild",UInt) != 0 || Number<bool>(r,p,"IsWorking");
        return pet;
    }
    CatalogRead Live(Account account,const std::set<int>& candidates,bool focused) {
        cabbird::plugins::xlua::Values values(r);
        auto* current = r.Invoke(r.Method("Lens.Gameplay.Managers.LuaShitManager",
                                         "get_L_CatalogStore","XLua.LuaTable",{},true));
        n::Require(current && values.Same(current,values.GetGlobal("L_CatalogStore")),
                   "Live catalog store identity mismatch");
        auto read = sync.Snapshot(values,account,rows,candidates,focused);
        n::Require(account == Owner(),"Live catalog session changed");
        return read;
    }
    ScanResult Scan(bool exclude,bool preview) {
        const auto account = Owner();
        n::Require(bool(account),"No active catalog account");
        TaskRows();
        auto* all = OwnPets();
        std::set<int> definitions, candidates;
        for (const auto& [id,row] : rows) if (row.condition == 13081) definitions.insert(row.species);
        ScanResult result;
        const int count = Number<int>(r,all,"get_Count");
        std::set<Guid> seen;
        for (auto* p : r.Items(all,50000)) {
            auto pet = ReadPet(p);
            n::Require(seen.insert(pet.guid).second,"Duplicate owned Kibo catalog identity");
            if ((!exclude || !pet.working) && definitions.contains(pet.species)) candidates.insert(pet.species);
            result.pets.push_back(std::move(pet));
        }
        n::Require(count == static_cast<int>(seen.size()),"Incomplete owned Kibo catalog");
        CatalogRead read;
        try {
            read = Live(account,candidates,false);
        } catch (const std::runtime_error&) {
            if (!preview || Owner() != account) throw;
            read.tasks = sync.Observed(rows);
            if (read.tasks.empty()) throw;
            result.observedOnly = true;
        }
        result.incomplete = static_cast<int>(read.incomplete.size());
        // An absent live task is not evidence of completion or a missing pet.
        if (!result.observedOnly)
            for (int species : definitions)
                if (!candidates.contains(species) && !read.tasks.contains(species)) ++result.unverified;
        result.entries = Catalog(read.tasks,rows,result.pets,exclude);
        for (auto& e : result.entries) {
            auto* row = Row("TDPet",e.species);
            e.name = Name(row);
            e.codex = Number<int>(r,row,"get_iconographyNum");
        }
        return result;
    }
    // Refresh only the actual batch before dispatch and while polling progress.
    std::vector<Entry> Refresh(const Batch& batch,bool exclude) {
        const auto account = Owner();
        auto* all = OwnPets();
        std::vector<Pet> pets;
        std::set<int> candidates;
        for (const auto& slot : batch.slots) {
            auto guid = slot.guid;
            auto pet = ReadPet(Call(r,all,"get_Item","Lens.Gameplay.UI.PetData",{ULong},{&guid}));
            n::Require(pet.guid == guid && pet.species == slot.species && (!exclude || !pet.working),
                       "Kibo catalog candidate changed");
            pets.push_back(std::move(pet));
            candidates.insert(slot.species);
        }
        const auto read = Live(account,candidates,true);
        n::Require(read.incomplete.empty(),"Incomplete batch catalog");
        return Catalog(read.tasks,rows,pets,exclude);
    }
    FormationSlot ActiveSlot(n::Object* player,int index,int entity = 0) {
        auto* hero = Call(r,player,"GetFormationHero","Azur.Gameplay.PlayerModule.FormationHero",{Int},{&index});
        if (!hero || (entity && r.Read<int>(hero,"heroEntityId",Int) != entity)) return {};
        auto* data = r.Ref(hero,"createData","Azur.Gameplay.PlayerModule.HeroCreateData");
        if (!data) return {};
        return {r.Read<Guid>(data,"heroGuid",ULong),r.Read<Guid>(data,"petGuid",ULong)};
    }
    Batch ActiveBatch(const std::vector<Entry>& catalog) {
        auto* player = Call(r,Player(),"get_myPlayerData","Azur.Gameplay.PlayerModule.MyPlayerData");
        Batch batch;
        for (int i{}; i<3; ++i) {
            const auto slot = ActiveSlot(player,i);
            if (!slot.hero || !slot.pet) break;
            auto it = std::find_if(catalog.begin(),catalog.end(),[&](const Entry& e) {
                return !e.done && std::find(e.available.begin(),e.available.end(),slot.pet) != e.available.end();
            });
            n::Require(it != catalog.end(),"Active Kibo not in pending catalog");
            batch.slots.push_back({it->species,it->count,it->target,it->remaining,slot.pet,it->name});
        }
        return batch;
    }
    bool Unlocked() {
        int mode=r.Enum(AbyssMode,"AbyssModeNewer"),level=10001; auto* store=AbyssStore();
        auto* row = Row("TDAbbysLevel",level);
        if (Number<int>(r,row,"get_mode") != mode ||
            r.Ints(Call(r,row,"get_dungeonId","System.Collections.Generic.List<System.Int32>")) != std::vector<int>{34760})
            return false;
        return r.Value<bool>(Call(r,store,"CheckModeIsUnlock",Bool,{AbyssMode},{&mode})) &&
            r.Value<bool>(Call(r,store,"HasLevelUnlocked",Bool,{Int},{&level}));
    }
    std::pair<std::uint32_t,std::uint32_t> FormationKey(bool normal=false) {
        auto* f=Form(); auto type=normal?1u:Number<std::uint32_t>(r,f,"GetCurFormationType");
        auto index=r.Value<std::uint32_t>(Call(r,f,"GetUsingTeamIndex",UInt,{UInt},{&type})); return {type,index};
    }
    std::vector<FormationSlot> Formation(bool normal=false) {
        auto [type,index]=FormationKey(normal);
        auto* all=Call(r,Form(),"GetAllPosData","System.Collections.Generic.List<Azur.Gameplay.PlayerModule.FormationPosData>",{UInt,UInt},{&type,&index});
        std::vector<FormationSlot> result;
        for(auto* p:r.Items(all,16)) result.push_back({r.Read<Guid>(p,"hero_guid",ULong),r.Read<Guid>(p,"pet_guid",ULong)});
        return result;
    }
    std::vector<Guid> AbyssHeroes() {
        std::vector<Guid> heroes; for(const auto& p:Formation(true)) if(p.hero) heroes.push_back(p.hero);
        if (!heroes.empty()) {
            if (heroes.size() > 3) heroes.resize(3);
            return heroes;
        }
        int mode = r.Enum(AbyssMode,"AbyssModeNewer");
        std::uint32_t level = 10001;
        auto* store = AbyssStore();
        auto* saved = Call(r,store,"GetDungeonFormationSnapshot",
            "System.Collections.Generic.IReadOnlyList<Azur.Gameplay.UI.AbbysChallengeData>",{AbyssMode,UInt},{&mode,&level});
        auto nodes = r.Items(saved,32);
        auto* node = nodes.empty() ? nullptr : nodes.front();
        if (!node) {
            auto* levels = Call(r,store,"get_AbbysLevelData","Azur.Gameplay.UI.AbbysLevelData");
            auto* info = Call(r,levels,"GetSingleLevelInfo","Azur.Gameplay.UI.AbbysLevelItemData",
                              {AbyssMode,UInt},{&mode,&level});
            int first{};
            if (info) node = Call(r,info,"GetChallengeDataByIndex","Azur.Gameplay.UI.AbbysChallengeData",{Int},{&first});
        }
        for (int i{}; node && i<3; ++i) {
            auto* slot = Call(r,node,"GetTeamSlotData","Azur.Gameplay.UI.TeamSlotData",{Int},{&i});
            if (slot) {
                auto hero = r.Read<Guid>(slot,"heroGuid",ULong);
                if (hero) heroes.push_back(hero);
            }
        }
        n::Require(!heroes.empty(),"No normal or saved Abyss hero formation");
        return heroes;
    }
    n::Object* List(std::string_view type) {return r.NewGeneric(std::string("System.Collections.Generic.List")+char(96)+"1, mscorlib",{type});}
    void Add(n::Object* list,n::Object* item,std::string_view type,bool value=false) {Call(r,list,"Add",Void,{type},{value?r.Payload(item):item});}
    void Swap(const std::vector<FormationSlot>& slots) {
        auto [type,index]=FormationKey(); auto* list=List(PosData);
        for(const auto& p:slots) {
            auto* v=r.New(PosData,false); r.Set(v,"hero_guid",ULong,p.hero); r.Set(v,"pet_guid",ULong,p.pet); Add(list,v,PosData,true);
        }
        Call(r,Form(),"ReqQuickFormation",Void,{UInt,UInt,"System.Collections.Generic.List<Azur.Gameplay.PlayerModule.FormationPosData>",Callback},{&type,&index,list,nullptr});
    }
    // Use only the game's own store action. KiboArenaStore has a similarly
    // named method, but is not the daily dungeon receiver.
    bool MultiCampaign(bool quit,int dungeon = 0) {
        cabbird::plugins::xlua::Values values(r);
        auto* store = r.Invoke(r.Method("Lens.Gameplay.Managers.LuaShitManager",
                                      "get_L_MultiDungeonStore","XLua.LuaTable",{},true));
        if (!values.IsTable(store)) return false;
        auto* action = values.Get(store,quit ? "req_CSProtoMultiCampaignQuit" : "req_CSProtoMultiCampaignCreate");
        if (!values.IsFunction(action)) return false;
        if (quit) values.Call(action,{store,nullptr});
        else values.Call(action,{store,values.Box(dungeon),nullptr});
        return true;
    }
    bool Enter(int mode,int dungeon,int entrust) {
        if (mode == 1) return MultiCampaign(false,dungeon);
        if(mode==2) {
            auto* mgr=Manager("get_DungeonEntrustManager","Lens.Gameplay.Managers.DungeonEntrust.DungeonEntrustManager");
            auto* store=Call(r,mgr,"get_store","Lens.Gameplay.UI.DungeonEntrustStore");
            Call(r,store,"req_CSProtoEnterEntrust",Void,{Int,"System.Action"},{&entrust,nullptr});
        } else if(mode==3) {int difficulty=1; Call(r,DungeonMgr(),"CreateDungeon",Void,{Int,Int,"System.Action"},{&dungeon,&difficulty,nullptr});}
        else return false;
        return true;
    }
    void Exit(bool abyss,bool fallback,bool multi) {
        if (!abyss && !fallback && multi && MultiCampaign(true)) return;
        if(abyss) {
            bool no=false; auto* store=AbyssStore();
            Call(r,store,"PrepareAbyssQuitUIRestoreData",Void,{Bool,Bool},{&no,&no});
            Call(r,store,"ReqAbyssChallengeQuit",Void,{Callback},{nullptr});
        } else if(fallback) {bool yes=true; Call(r,DungeonMgr(),"ExitDungeon",Void,{Bool},{&yes});}
        else Call(r,DungeonMgr(),"ReqExitDungeon",Void,{"System.Action"},{nullptr});
    }
    void EnterAbyss(const Batch& batch,const std::vector<Guid>& heroes) {
        n::Require(Unlocked(),"Abyss level unavailable");
        n::Require(heroes.size()>=batch.slots.size(),"Abyss has fewer heroes than planned pets");
        auto* node=r.New("Protocal.Cs.AbyssChallengeNode"); std::uint32_t dungeon=34760;
        Call(r,node,"set_dungeonId",Void,{UInt},{&dungeon}); Guid control=heroes.front();
        Call(r,node,"set_control",Void,{ULong},{&control});
        std::uint32_t buff{}; Call(r,node,"set_buffId",Void,{UInt},{&buff});
        auto* units=Call(r,node,"get_heros","System.Collections.Generic.List<Protocal.Cs.AbyssHeroUnit>");
        for(std::uint32_t i{};i<batch.slots.size();++i) {
            auto* wear=r.New("Protocal.Cs.CSWearPet"); auto hero=heroes[i],pet=batch.slots[i].guid;
            Call(r,wear,"set_heroGuid",Void,{ULong},{&hero}); Call(r,wear,"set_petGuid",Void,{ULong},{&pet});
            auto* unit=r.New("Protocal.Cs.AbyssHeroUnit"); auto index=i;
            Call(r,unit,"set_index",Void,{UInt},{&index}); Call(r,unit,"set_hero",Void,{"Protocal.Cs.CSWearPet"},{wear}); Add(units,unit,"Protocal.Cs.AbyssHeroUnit");
        }
        auto* nodes=List("Protocal.Cs.AbyssChallengeNode"); Add(nodes,node,"Protocal.Cs.AbyssChallengeNode");
        auto* store=AbyssStore(); int mode=r.Enum(AbyssMode,"AbyssModeNewer"),level=10001;
        Call(r,store,"SetCurrentLevelInfo",Void,{AbyssMode,Int},{&mode,&level});
        std::uint32_t id=10001; std::int64_t request{};
        Call(r,store,"ReqBattleStart",Void,{AbyssMode,UInt,"System.Collections.Generic.List<Protocal.Cs.AbyssChallengeNode>","System.Action","System.Int64"},{&mode,&id,nodes,nullptr,&request});
    }
    void Retry() {Call(r,AbyssStore(),"ReqAbyssChallengeRetry",Void,{Callback},{nullptr});}
    void Switch(int slot,bool force) {
        auto* adapter=Call(r,Player(),"get_myPlayerUnitAdapter","Azur.Gameplay.PlayerModule.PlayerUnitAdapter");
        bool no=false; int source=r.Enum("Azur.Gameplay.PlayerModule.ESwitchSource","Normal");
        Call(r,adapter,"SwitchFormationMainControlIndex",Void,{Int,Bool,Bool,Bool,"Azur.Gameplay.PlayerModule.ESwitchSource"},{&slot,&force,&no,&no,&source});
    }
    void Fire() {Call(r,Manager("get_UIBattleDataMgr","Azur.Gameplay.PlayerModule.UIBattleDataManager"),"TransmitCommandPetUltraSkill",Void);}
    n::Object* Controlled() {
        auto* handle=r.Invoke(r.Method(std::string(Big)+"EntityManager","get_ControllingHeroEntity",std::string(Big)+"EntityHandle",{},true));
        if(!handle || !Number<bool>(r,handle,"IsValid")) return nullptr;
        auto* entity=Call(r,handle,"get_entity",std::string(Big)+"Entity");
        return entity?r.Ref(entity,"data",std::string(Big)+"BaseData"):nullptr;
    }
    Skill SkillStatus() {
        Skill s; auto* data=Controlled(); if(!data)return s;
        auto* prop=Call(r,data,"get_skillProperty",std::string(Big)+"SkillProperty");
        int slot=r.Enum(std::string(Big)+"ESkillSlotType","CommandPetUltra");
        auto* skill=Call(r,prop,"GetSkillBySlot",std::string(Big)+"SkillProperty.Skill",{Int},{&slot});
        if(skill) {
            s.id=Number<int>(r,skill,"get_id"); auto* cd=Call(r,skill,"get_coolDown",std::string(Big)+"CoolDown");
            if(cd) s.cooldown=Number<float>(r,Call(r,cd,"get_coolTime",std::string(Big)+"MyFloat"),"ToFloat");
        }
        auto* info=Call(r,data,"get_skillSyncInfo",std::string(Big)+"SkillSyncInfo");
        if(info) {s.currentId=Number<int>(r,info,"get_curSkillId");s.currentSlot=Number<int>(r,info,"get_curSkillSlot");} return s;
    }
    bool Popup(std::string_view page) {
        return r.Value<bool>(r.Invoke(r.Method("Azur.Gameplay.UI.UIManager","IsPageOpeningOrOpened",Bool,{String},true),nullptr,{r.String(page)}));
    }
    void DismissPopup(double now) {
        if(now-popupAt<.25)return; popupAt=now; bool immediate=true;
        for(const auto* page:{"pageAbbysBuffInfo","pageAbbysTips"}) if(Popup(page))
            r.Invoke(r.Method("Azur.Gameplay.UI.UIManager","Close",Void,{String,"Azur.Gameplay.UI.UIOptions","System.Action",Bool},true),nullptr,{r.String(page),nullptr,nullptr,&immediate});
    }
    n::Object* Interacts() {
        auto* mgr=Manager("get_InteractMgr","Azur.Gameplay.World.WorldInteract.WorldInteractManager");
        return r.Ref(mgr,"m_AllWorldInteracts","System.Collections.Generic.Dictionary<System.Int32,Azur.Gameplay.World.WorldInteract.WorldInteractObject>");
    }
    void Activate(int sid,bool click) {
        for(auto* item:r.Items(Interacts(),4096)) if(Number<int>(r,item,"GetSID")==sid) {
            constexpr auto type="Azur.Gameplay.World.WorldInteract.WorldInteractActionInvoker.InteractReason";
            int why=r.Enum(type,click?"BtnClick":"Enter"); Call(r,item,"TriggerInteractEvt",Void,{type},{&why}); return;
        } throw std::runtime_error("Abyss combat trigger disappeared");
    }
    Scene SceneStatus() {
        Scene s; s.dungeon=Number<bool>(r,DungeonMgr(),"CheckIsDungeonScene");
        s.exiting=Number<bool>(r,DungeonMgr(),"get_GetIsReqExitDungeon"); s.abyss=Number<bool>(r,AbyssMgr(),"get_isInAbyss");
        auto* proxyMgr=Manager("get_proxyCenter","Azur.Gameplay.World.Proxy.ProxyManager");
        auto* proxy=r.Ref(proxyMgr,"curProxy","Azur.Gameplay.World.Proxy.SceneProxy");
        s.proxyReady=proxy && Number<bool>(r,proxy,"get_started");
        if (s.abyss) s.dungeonId = Number<int>(r,AbyssMgr(),"get_dungeonId");
        else if (s.dungeon && s.proxyReady) {
            int id{};
            if (r.Value<bool>(Call(r,proxyMgr,"TryGetDungeonId",Bool,{"System.Int32&"},{&id}))) s.dungeonId = id;
        }
        auto* data=Controlled(); s.controlled=data!=nullptr;
        auto* player=Call(r,Player(),"get_myPlayerData","Azur.Gameplay.PlayerModule.MyPlayerData");
        if (!player) return s;
        s.controlIndex=Number<int>(r,player,"get_formationMainControlIndex");
        auto* position=Call(r,player,"get_mainControlPosition","UnityEngine.Vector3");
        s.position={r.Read<float>(position,"x","System.Single"),r.Read<float>(position,"y","System.Single"),r.Read<float>(position,"z","System.Single")};
        if (data) {
            s.entity = Number<int>(r,data,"get_entityId");
            if (s.entity && s.controlIndex >= 0 && s.controlIndex < 3) {
                const auto slot = ActiveSlot(player,s.controlIndex,s.entity);
                s.hero = slot.hero;
                s.pet = slot.pet;
            }
            auto* relative = Call(r,data,"get_transform",std::string(Big)+"RelativeTransform");
            if (relative && Number<bool>(r,relative,"IsTransformValid")) {
                auto* transform = Call(r,relative,"GetRawTransform","UnityEngine.Transform");
                s.loaded = transform && r.Value<bool>(r.Invoke(r.Method("Lens.Gameplay.Managers.WorldScene.WorldSceneManager",
                    "IsLoadingComplete",Bool,{"UnityEngine.Transform"},true),nullptr,{transform}));
            }
        }
        if(s.abyss) {
            s.popup=Popup("pageAbbysBuffInfo")||Popup("pageAbbysTips");
            for(auto* item:r.Items(Interacts(),4096)) {
                const int config=Number<int>(r,item,"GetConfigId");
                auto* action=Call(r,item,"GetAction","Azur.Gameplay.World.WorldInteract.WorldInteractActionBase"); const auto type=action?r.TypeName(action):std::string{};
                if((config==4012||type.find("SetWorldObjComplete")!=std::string::npos||type.find("AbbysAction")!=std::string::npos) && Number<bool>(r,item,"get_CanTrigger")) {s.trigger=Number<int>(r,item,"GetSID");break;}
            }
        } return s;
    }
    std::vector<Dungeon> Search(const std::string& keyword,std::string& report) {
        std::vector<Dungeon> result; std::ostringstream out;
        std::map<int,std::string> groups;
        EachRow("TDDungeonEntrustGroup",[&](n::Object* row) {
            groups.emplace(Number<int>(r,row,"get_id"),Name(row));
        });
        std::map<int,std::string> materialTypes;
        EachRow("TDDungeonMaterialType",[&](n::Object* row) {
            const int tag = Number<int>(r,row,"get_tagId");
            materialTypes.emplace(Number<int>(r,row,"get_id"),Name(Row("TDDungeonMaterialTag",tag)));
        });
        for(const auto* table:{"TDDungeonMaterial","TDDungeonExp","TDDungeon","TDDungeonEntrust"}) {
            EachRow(table,[&](n::Object* row) {
                Dungeon d; d.id=Number<int>(r,row,"get_id"); d.name=Name(row); d.dungeon=d.id;
                d.source = table;
                d.kind = d.source == "TDDungeonEntrust" ? "entrust" : d.source == "TDDungeonMaterial" ?
                    "material" : d.source == "TDDungeonExp" ? "exp" : "dungeon";
                d.mode = d.kind == "entrust" ? 2 : d.kind == "dungeon" ? 3 : 1;
                auto* cls=r.Api().v1.il2cpp_object_get_class(row);
                if(auto* m=r.TryMethod(cls,"get_dungeonId",Int))d.dungeon=r.Value<int>(r.Invoke(m,row));
                if(auto* m=r.TryMethod(cls,"get_level",Int))d.level=r.Value<int>(r.Invoke(m,row));
                else if(auto* showLevel=r.TryMethod(cls,"get_showLevel",Int))d.level=r.Value<int>(r.Invoke(showLevel,row));
                std::string names=d.name; if(auto* m=r.TryMethod(cls,"get_subName",String))names+=" "+Text(r,r.Invoke(m,row));
                if (d.kind == "entrust") {
                    const auto it = groups.find(Number<int>(r,row,"get_groupId"));
                    if (it != groups.end() && names.find(it->second) == std::string::npos)
                        names = it->second+" - "+names;
                }
                if (d.kind == "material") {
                    const auto it = materialTypes.find(Number<int>(r,row,"get_type"));
                    if (it != materialTypes.end() && names.find(it->second) == std::string::npos)
                        names = it->second+" - "+names;
                }
                d.name = names;
                if (d.dungeon <= 0) d.dungeon = d.id;
                out<<table<<'\t'<<d.id<<'\t'<<d.dungeon<<'\t'<<d.level<<'\t'<<names<<'\n';
                if (MatchesDungeon(d,keyword)) result.push_back(std::move(d));
            });
        } report=out.str(); return result;
    }
};
}
