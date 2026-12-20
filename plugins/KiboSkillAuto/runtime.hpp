// SPDX-License-Identifier: AGPL-3.0-only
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
    std::uint32_t Owner() {return Number<std::uint32_t>(r,Player(),"get_myPlayerId");}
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
        try {while(Number<bool>(r,iterator,"MoveNext")) fn(Row(data,Number<int>(r,iterator,"get_Current")));}
        catch (...) {try{Call(r,iterator,"Dispose",Void);}catch(...){} throw;}
        Call(r,iterator,"Dispose",Void);
    }
    std::string Name(n::Object* row) {
        auto* cls=r.Api().v1.il2cpp_object_get_class(row);
        if (auto* m=r.TryMethod(cls,"get_name",String)) return Text(r,r.Invoke(m,row));
        return Text(r,Call(r,row,"get_name","Lens.Gameplay.Modules.BigWorld.Config.LangString"));
    }
    void TaskRows() {
        if(!rows.empty()) return; std::map<int,TaskRow> next;
        EachRow("TDIconographyTask",[&](n::Object* row) {
            TaskRow t; t.id=Number<int>(r,row,"get_id"); t.next=Number<int>(r,row,"get_nextTaskId");
            const auto text=Text(r,Call(r,row,"get_taskcondition",String)); std::vector<int> v;
            for(std::size_t i{};i<text.size();) {
                if(text[i]<'0'||text[i]>'9'){++i;continue;} int value{};
                const auto p=std::from_chars(text.data()+i,text.data()+text.size(),value);
                n::Require(p.ec==std::errc{},"Invalid iconography task condition");
                v.push_back(value); i=static_cast<std::size_t>(p.ptr-text.data());
            }
            if(v.size()>=3){t.condition=v[0]; t.species=v[1]; t.target=v[2]>0?v[2]:50;}
            next[t.id]=t;
        }); rows=std::move(next);
    }
    void RequireCatalogSnapshot() { static_cast<void>(sync.Snapshot()); }
    std::pair<std::vector<Entry>,std::vector<Pet>> Scan(bool exclude) {
        TaskRows(); auto* manager=Manager("get_petMgr","Azur.Gameplay.PlayerModule.PetManager");
        auto* store=Call(r,manager,"get_m_PetStore","Lens.Gameplay.UI.PetStore");
        auto* all=Call(r,store,"GetOwnPetDic","System.Collections.Generic.Dictionary<System.UInt64,Lens.Gameplay.UI.PetData>");
        std::vector<Pet> pets;
        for(auto* p:r.Items(all,50000)) {
            Pet pet; pet.species=r.Read<int>(p,"configId",Int); pet.guid=r.Read<Guid>(p,"guid",ULong);
            pet.name=Name(Row("TDPet",pet.species));
            pet.working=r.Read<int>(p,"workStatus","Protocal.Cs.PetStationedWorkStatusType")!=0 ||
                r.Read<std::uint32_t>(p,"workBuild",UInt)!=0 || Number<bool>(r,p,"IsWorking");
            pets.push_back(std::move(pet));
        }
        auto tasks=sync.Snapshot();
        // Missing incremental notifications must never be interpreted as zero.
        for(const auto& p:pets) {
            bool relevant=false; for(const auto& [id,t]:rows) if(t.condition==13081 && t.species==p.species){relevant=true;break;}
            const auto it=tasks.find(p.species);
            n::Require(!relevant || (it!=tasks.end() && SelectTask(it->second,rows).has_value()),
                "Native skill catalog snapshot missing for owned species "+std::to_string(p.species)+"; a complete native handbook sync is required after plugin load");
        }
        n::Require(!tasks.empty(),"No native skill catalog snapshot; load before the game handbook sync");
        auto entries=Catalog(tasks,rows,pets,exclude);
        for(auto& e:entries) if(e.available.empty()) e.name=Name(Row("TDPet",e.species));
        return {std::move(entries),std::move(pets)};
    }
    bool Unlocked() {
        int mode=r.Enum(AbyssMode,"Newer"),level=10001; auto* store=AbyssStore();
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
        if(heroes.size()>=3) {heroes.resize(3);return heroes;}
        int mode=r.Enum(AbyssMode,"Newer"); std::uint32_t level=10001;
        auto* saved=Call(r,AbyssStore(),"GetDungeonFormationSnapshot","System.Collections.Generic.IReadOnlyList<Azur.Gameplay.UI.AbbysChallengeData>",{AbyssMode,UInt},{&mode,&level});
        for(auto* node:r.Items(saved,32)) {
            std::vector<Guid> found;
            for(int i{};i<3;++i) {
                auto* slot=Call(r,node,"GetTeamSlotData","Azur.Gameplay.UI.TeamSlotData",{Int},{&i});
                if(slot) found.push_back(r.Read<Guid>(slot,"heroGuid",ULong));
            }
            if(found.size()==3 && std::all_of(found.begin(),found.end(),[](Guid g){return g!=0;})) return found;
        }
        n::Require(!heroes.empty(),"No normal or saved Abyss hero formation"); return heroes;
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
    void Enter(int mode,int dungeon,int entrust) {
        if(mode==2) {
            auto* mgr=Manager("get_DungeonEntrustManager","Lens.Gameplay.Managers.DungeonEntrust.DungeonEntrustManager");
            auto* store=Call(r,mgr,"get_store","Lens.Gameplay.UI.DungeonEntrustStore");
            Call(r,store,"req_CSProtoEnterEntrust",Void,{Int,"System.Action"},{&entrust,nullptr});
        } else if(mode==3) {int difficulty=1; Call(r,DungeonMgr(),"CreateDungeon",Void,{Int,Int,"System.Action"},{&dungeon,&difficulty,nullptr});}
        else throw std::runtime_error("MultiCampaign entry has no verified native daily-dungeon wrapper in the current JP dump");
    }
    void Exit(bool abyss,bool fallback) {
        if(abyss) {
            bool no=false; auto* store=AbyssStore();
            Call(r,store,"PrepareAbyssQuitUIRestoreData",Void,{Bool,Bool},{&no,&no});
            Call(r,store,"ReqAbyssChallengeQuit",Void,{Callback},{nullptr});
        } else if(fallback) {bool yes=true; Call(r,DungeonMgr(),"ExitDungeon",Void,{Bool},{&yes});}
        else Call(r,DungeonMgr(),"ReqExitDungeon",Void,{"System.Action"},{nullptr});
    }
    void EnterAbyss(const Batch& batch,const std::vector<Guid>& heroes) {
        n::Require(heroes.size()>=batch.slots.size(),"Abyss has fewer heroes than planned pets");
        auto* node=r.New("Protocal.Cs.AbyssChallengeNode"); std::uint32_t dungeon=34760;
        Call(r,node,"set_dungeonId",Void,{UInt},{&dungeon}); Guid control=heroes.front();
        Call(r,node,"set_control",Void,{ULong},{&control});
        auto* units=Call(r,node,"get_heros","System.Collections.Generic.List<Protocal.Cs.AbyssHeroUnit>");
        for(std::uint32_t i{};i<batch.slots.size();++i) {
            auto* wear=r.New("Protocal.Cs.CSWearPet"); auto hero=heroes[i],pet=batch.slots[i].guid;
            Call(r,wear,"set_heroGuid",Void,{ULong},{&hero}); Call(r,wear,"set_petGuid",Void,{ULong},{&pet});
            auto* unit=r.New("Protocal.Cs.AbyssHeroUnit"); auto index=i+1;
            Call(r,unit,"set_index",Void,{UInt},{&index}); Call(r,unit,"set_hero",Void,{"Protocal.Cs.CSWearPet"},{wear}); Add(units,unit,"Protocal.Cs.AbyssHeroUnit");
        }
        auto* nodes=List("Protocal.Cs.AbyssChallengeNode"); Add(nodes,node,"Protocal.Cs.AbyssChallengeNode");
        auto* store=AbyssStore(); int mode=r.Enum(AbyssMode,"Newer"),level=10001;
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
        auto* data=Controlled(); s.controlled=data!=nullptr;
        auto* player=Call(r,Player(),"get_myPlayerData","Azur.Gameplay.PlayerModule.MyPlayerData");
        s.controlIndex=Number<int>(r,player,"get_formationMainControlIndex");
        auto* position=Call(r,player,"get_mainControlPosition","UnityEngine.Vector3");
        s.position={r.Read<float>(position,"x","System.Single"),r.Read<float>(position,"y","System.Single"),r.Read<float>(position,"z","System.Single")};
        auto* adapter=Call(r,Player(),"get_myPlayerUnitAdapter","Azur.Gameplay.PlayerModule.PlayerUnitAdapter");
        auto* transform=Call(r,adapter,"get_transform","UnityEngine.Transform");
        s.loaded=transform && r.Value<bool>(r.Invoke(r.Method("Lens.Gameplay.Managers.WorldScene.WorldSceneManager","IsLoadingComplete",Bool,{"UnityEngine.Transform"},true),nullptr,{transform}));
        if(data)s.entity=Number<int>(r,data,"get_entityId");
        if(s.abyss) {
            s.popup=Popup("pageAbbysBuffInfo")||Popup("pageAbbysTips"); int seen{};
            for(auto* item:r.Items(Interacts(),4096)) {
                if(seen++>=20)break; const int config=Number<int>(r,item,"GetConfigId");
                auto* action=Call(r,item,"GetAction","Azur.Gameplay.World.WorldInteract.WorldInteractActionBase"); const auto type=r.TypeName(action);
                if((config==4012||type.find("SetWorldObjComplete")!=std::string::npos||type.find("AbbysAction")!=std::string::npos) && Number<bool>(r,item,"get_CanTrigger")) {s.trigger=Number<int>(r,item,"GetSID");break;}
            }
        } return s;
    }
    std::vector<Dungeon> Search(const std::string& keyword,std::string& report) {
        std::vector<Dungeon> result; std::ostringstream out;
        for(const auto* table:{"TDDungeonMaterial","TDDungeonExp","TDDungeonEntrust","TDDungeon"}) {
            EachRow(table,[&](n::Object* row) {
                Dungeon d; d.id=Number<int>(r,row,"get_id"); d.name=Name(row); d.dungeon=d.id;
                d.kind=std::string_view(table)=="TDDungeonEntrust"?"entrust":std::string_view(table)=="TDDungeonMaterial"?"material":"dungeon"; d.mode=d.kind=="entrust"?2:3;
                auto* cls=r.Api().v1.il2cpp_object_get_class(row);
                if(auto* m=r.TryMethod(cls,"get_dungeonId",Int))d.dungeon=r.Value<int>(r.Invoke(m,row));
                if(auto* m=r.TryMethod(cls,"get_level",Int))d.level=r.Value<int>(r.Invoke(m,row));
                else if(auto* m=r.TryMethod(cls,"get_showLevel",Int))d.level=r.Value<int>(r.Invoke(m,row));
                std::string names=d.name; if(auto* m=r.TryMethod(cls,"get_subName",String))names+=" "+Text(r,r.Invoke(m,row));
                out<<table<<'\t'<<d.id<<'\t'<<d.dungeon<<'\t'<<d.level<<'\t'<<names<<'\n';
                if(keyword.empty()||names.find(keyword)!=std::string::npos||std::to_string(d.id)==keyword)result.push_back(std::move(d));
            });
        } report=out.str(); return result;
    }
};
}
