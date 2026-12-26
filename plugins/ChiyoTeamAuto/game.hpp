// SPDX-License-Identifier: AGPL-3.0-only
// Native bindings for qingsiweisan's #302 and #331, adapted by CarolBicsi.
#pragma once
#include "rotation.hpp"
#include "coop_safety.hpp"
#include "cabbird/plugin_support/native_runtime.hpp"
#include <array>
#include <functional>
#include <set>

namespace chiyo_team_auto {
namespace n = cabbird::plugins::native;
struct ChargeWindow { int from{},to{},id{},index{}; };
struct AuthoredTiming {
    Timeline timeline;
    std::optional<ChargeWindow> first,last;
    std::optional<int> loop,hit;
};
// These snapshots contain no managed objects. Their owner resets them on a new
// plugin session. A co-op observation remains latched until leaving the dungeon.
struct SceneProbe {
    std::string active;
    int world{},map{},count{};
    double sampled{-1};
    bool matches{};
    static bool Activity(std::string name) {
        for(auto& ch:name)if(ch>='A'&&ch<='Z')ch=static_cast<char>(ch-'A'+'a');
        return name.find("dungeon")!=name.npos||name.find("_trial_")!=name.npos||
               name.find("reedboundary_02")!=name.npos;
    }
};
struct GameState {
    SceneProbe scenes;
    CoopState coop{CoopState::Unknown};
    bool recovering{};
    int target{},map{};
    std::map<int,std::vector<AuthoredTiming>> timings;
    void ResetRound() {scenes={};recovering=false;target=map=0;timings.clear();}
    void Reset() {coop=CoopState::Unknown;ResetRound();}
};
class Game final : public Port {
    static constexpr auto Int="System.Int32",Bool="System.Boolean",Float="System.Single",Void="System.Void";
    static constexpr auto World="Lens.Gameplay.Modules.Azur.AzurWorld";
    static constexpr auto Handle="Lens.Gameplay.Modules.BigWorld.EntityHandle";
    static constexpr auto SkillType="Lens.Gameplay.Modules.BigWorld.SkillProperty.Skill";
    n::Runtime& r;
    GameState& state;
    Frame frame;
    n::Object *handle{},*entity{},*data{},*mine{};
    struct Member {int index{},id{},entity{};std::uint64_t guid{};n::Object* data{};};
    std::vector<Member> members;
    bool formationComplete{};
    std::string B(std::string_view type)const{return "Lens.Gameplay.Modules.BigWorld."+std::string(type);}
    n::Object* Call(n::Object* object,std::string_view name,std::string_view result,
        std::initializer_list<std::string_view> types={},std::initializer_list<void*> args={}) {
        n::Require(object,"Native game receiver unavailable: "+std::string(name));
        return r.Invoke(r.Method(r.Api().v1.il2cpp_object_get_class(object),name,result,types),object,args);
    }
    template<class T> T Number(n::Object* object,std::string_view method) {return r.Value<T>(Call(object,method,n::ScalarName<T>()));}
    n::Object* Get(n::Object* object,std::string_view name,std::string_view type) {return Call(object,"get_"+std::string(name),type);}
    int I(n::Object* object,std::string_view name) {return r.Value<int>(Get(object,name,Int));}
    bool V(n::Object* object,std::string_view name) {return r.Value<bool>(Get(object,name,Bool));}
    float F(n::Object* object,std::string_view name) {const auto x=r.Value<float>(Get(object,name,Float));n::Require(std::isfinite(x),"Non-finite game attribute");return x;}
    n::Object* Manager(std::string_view name,std::string_view type) {return r.Invoke(r.Method(World,name,type,{},true));}
    n::Object* Controlled() {return r.Invoke(r.Method(B("EntityManager"),"get_ControllingHeroEntity",Handle,{},true));}
    n::Object* Entity(n::Object* h) {return h&&Number<bool>(h,"IsValid")?Get(h,"entity",B("Entity")):nullptr;}
    n::Object* Data(n::Object* h) {auto* e=Entity(h);return e?r.Ref(e,"data",B("BaseData")):nullptr;}
    n::Object* ById(int id) {return r.Invoke(r.Method(B("EntityManager"),"GetEntity",Handle,{Int},true),nullptr,{&id});}
    n::Object* Prop(n::Object* d,std::string_view name,std::string_view type) {return Get(d,name,B(type));}
    n::Object* Sync(n::Object* d) {return Prop(d,"skillSyncInfo","SkillSyncInfo");}
    n::Object* SkillObject(n::Object* d,int id,bool slot) {
        auto* property=Prop(d,"skillProperty","SkillProperty");
        if(slot)return Call(property,"GetSkillBySlot",SkillType,{Int},{&id});
        bool no=false;return Call(property,"GetSkill",SkillType,{Int,Bool},{&id,&no});
    }
    n::Object* Player(n::Object* d,int id) {auto* skill=SkillObject(d,id,false);return skill?Get(skill,"skillPlayer",B("SkillPlayer")):nullptr;}
    const Member* Find(int hero)const {for(const auto& m:members)if(m.id==hero)return &m;return nullptr;}
    struct Position {float x{},y{},z{};};
    Position Pos(n::Object* d) {auto* p=Call(d,"GetPosition","UnityEngine.Vector3");return {r.Read<float>(p,"x",Float),r.Read<float>(p,"y",Float),r.Read<float>(p,"z",Float)};}
    std::map<int,float> Buffs(n::Object* d) {
        std::map<int,float> result;
        auto* property=Prop(d,"elementProperty","ElementProperty");
        for(auto* b:r.Items(Get(property,"existElements","System.Collections.Generic.List<Lens.Gameplay.Modules.BigWorld.BaseElement>"),4096)) {
            const int id=I(b,"elementConfigId"),layers=I(b,"numberLayers");
            if(id>0)result[id]=std::max(result[id],static_cast<float>(layers));
        }return result;
    }
    void Formation(n::Object* manager) {
        mine=Get(manager,"myPlayerData","Azur.Gameplay.PlayerModule.MyPlayerData");
        if(!mine)return;
        formationComplete=true;
        auto* formation=r.Ref(mine,"formationHeroes","System.Collections.Generic.Dictionary<System.Int32,Azur.Gameplay.PlayerModule.FormationHero>");
        std::vector<int> slots;
        for(auto* key:r.Keys(formation,4))slots.push_back(r.Value<int>(key));
        std::sort(slots.begin(),slots.end());
        for(int i:slots) {
            auto* f=Call(mine,"GetFormationHero","Azur.Gameplay.PlayerModule.FormationHero",{Int},{&i});
            if(!f||r.Read<bool>(f,"disable",Bool))continue;
            auto* create=r.Ref(f,"createData","Azur.Gameplay.PlayerModule.HeroCreateData");
            if(!create){formationComplete=false;continue;}
            Member m{i,r.Read<int>(create,"heroConfigId",Int),r.Read<int>(f,"heroEntityId",Int),r.Read<std::uint64_t>(create,"heroGuid","System.UInt64")};
            if(m.id<=0||m.entity<=0||!m.guid){formationComplete=false;continue;}
            m.data=Data(ById(m.entity));
            if(!m.data||I(m.data,"configId")!=m.id||I(m.data,"entityId")!=m.entity){formationComplete=false;continue;}
            n::Require(!Find(m.id),"Ambiguous formation hero identity");
            members.push_back(m);frame.roster.push_back(m.id);frame.formation.emplace_back(i,m.id);
        }
    }
    void ObserveCoop(n::Object* manager) {
        n::Require(manager != nullptr, "Player manager is unavailable");
        // The entity list can lag behind multiplayer state. Use the manager's
        // authoritative player collections first, and keep the lock enabled
        // whenever that state cannot prove a single-player session.
        auto* others = r.Ref(manager, "otherPlayerUnits",
            "System.Collections.Generic.Dictionary<System.Int64,Azur.Gameplay.PlayerModule.PlayerUnit>");
        const auto otherCount = others ? I(others, "Count") : -1;
        if (otherCount < 0) {
            state.coop = LatchCoop(state.coop, CoopState::Unknown);
            return;
        }
        if (otherCount > 0) {
            state.coop = LatchCoop(state.coop, CoopState::Multiplayer);
            return;
        }
        auto* center = Get(manager, "playerDataCenter", "Azur.Gameplay.PlayerModule.PlayerDataCenter");
        if (!center) {
            state.coop = LatchCoop(state.coop, CoopState::Unknown);
            return;
        }
        auto* present = r.Ref(center, "presentPlayerIds",
            "System.Collections.Generic.HashSet<System.UInt32>");
        if (!present) {
            state.coop = LatchCoop(state.coop, CoopState::Unknown);
            return;
        }
        const auto ids = r.Items(present, 4096);
        auto* idObject = Get(manager, "myPlayerId", "System.UInt32");
        if (!idObject) {
            state.coop = LatchCoop(state.coop, CoopState::Unknown);
            return;
        }
        const auto localPlayerId = r.Value<std::uint32_t>(idObject);
        bool ownsEntry = false;
        for (auto* id : ids) {
            if (localPlayerId && id && r.Value<std::uint32_t>(id) == localPlayerId) {
                ownsEntry = true;
                break;
            }
        }
        const auto observed = chiyo_team_auto::ObserveCoop(static_cast<std::size_t>(otherCount), ids.size(), ownsEntry);
        state.coop = LatchCoop(state.coop, observed);
    }
    bool Same(bool queue=true) {
        auto* h=Controlled();auto* d=Data(h);
        if(!d||I(d,"entityId")!=static_cast<int>(frame.entity)||I(d,"configId")!=frame.hero)return false;
        if(!queue)return true;
        auto* sync=Sync(d);
        const int next=I(sync,"nextSkillId"),cur=I(sync,"curSkillId");
        return next<=0||(cur>0&&next==cur);
    }
    std::vector<n::Object*> Array(n::Object* array,std::string_view type) {
        const int count=I(array,"Count");n::Require(count>=0&&count<=4096,"Skill config array exceeds traversal bound");
        std::vector<n::Object*> values;
        for(int i=0;i<count;++i)values.push_back(Call(array,"get_Item",type,{Int},{&i}));return values;
    }
    n::Object* Config(n::Object* reference) {
        auto* o=r.Invoke(r.Method("Azur.Core.MMap.ConfigUObjectTable","GetConfigObject","Azur.Core.MMap.ConfigObject",{"Azur.Core.MMap.UObjectId"},true),nullptr,{r.Payload(reference)});
        n::Require(V(o,"isValid"),"Invalid skill config reference");return o;
    }
    std::string ConfigType(n::Object* o) {
        auto* t=Get(o,"runtimeType","System.Type");auto s=r.View().ReadString(Call(t,"get_FullName","System.String"));
        n::Require(s.has_value(),"Skill config runtime type unavailable");return *s;
    }
    n::Object* Wrap(n::Object* source,std::string_view type) {
        auto* o=r.New(type,false);static_cast<void>(r.Payload(o,sizeof(int)));
        int pointer=r.Read<int>(source,"pointerOffset",Int);Call(o,"set_pointerOffset",Void,{Int},{&pointer});
        n::Require(V(o,"isValidConfig"),"Invalid skill config wrapper");return o;
    }
    const std::vector<AuthoredTiming>& Authored(int id) {
        if(auto it=state.timings.find(id);it!=state.timings.end())return it->second;
        auto* control=r.Invoke(r.Method(B("SkillConfigManager"),"GetById","Azur.Core.MMap.ConfigSkillControlData",{Int},true),nullptr,{&id});
        n::Require(V(control,"isValidConfig")&&I(control,"skillId")==id,"Skill config identity mismatch");
        std::vector<AuthoredTiming> timings;
        const int charging=r.Enum(B("ESkillEventType"),"Charging"),interrupt=r.Enum(B("ESkillEventType"),"InterruptSkill"),continuous=r.Enum(B("ESkillEventType"),"ContinuousAttack");
        for(auto* player:Array(Get(control,"skillPlayers","Azur.Core.Collection.ConfigArray<Azur.Core.MMap.ConfigSkillPlayerData>"),"Azur.Core.MMap.ConfigSkillPlayerData")) {
            AuthoredTiming t;
            for(auto* f:Array(Get(player,"frameCountDict","Azur.Core.Collection.ConfigArray<Azur.Core.MMap.ConfigFrameCountData>"),"Azur.Core.MMap.ConfigFrameCountData"))if(I(f,"key")==0)t.timeline.total=I(f,"frameCount");
            for(auto* ref:Array(Get(player,"skillTrackDatas","Azur.Core.Collection.ConfigArray<Azur.Core.MMap.UObjectId>"),"Azur.Core.MMap.UObjectId")) {
                auto* source=Config(ref);const auto type=ConfigType(source);
                if(type!="Azur.Core.MMap.ConfigBehaviorlineTrackControlData")continue;
                auto* track=Wrap(source,type);
                for(auto* line:Array(Get(track,"behaviorlineControl","Azur.Core.Collection.ConfigArray<Azur.Core.MMap.ConfigBehaviorlineControlData>"),"Azur.Core.MMap.ConfigBehaviorlineControlData"))
                    for(auto* refBehavior:Array(Get(line,"behaviorList","Azur.Core.Collection.ConfigArray<Azur.Core.MMap.UObjectId>"),"Azur.Core.MMap.UObjectId")) {
                        auto* raw=Config(refBehavior);const auto kind=ConfigType(raw);
                        const bool bridge=kind=="Azur.Core.MMap.ConfigEventBridgeBehaviorData",loop=kind=="Azur.Core.MMap.ConfigLoopBehaviorData";
                        const bool hit=kind.starts_with("Azur.Core.MMap.ConfigInjectToTarget")||kind.starts_with("Azur.Core.MMap.ConfigInjectToOwn")||kind.starts_with("Azur.Core.MMap.ConfigCreateBullet")||kind.starts_with("Azur.Core.MMap.ConfigIndependentSkill");
                        if(!bridge&&!loop&&!hit)continue;
                        auto* b=Wrap(raw,kind);const int from=I(b,"startFrame");
                        if(bridge) {
                            const int event=r.Value<int>(Get(b,"bridge",B("ESkillEventType")));
                            if(event==interrupt&&(t.timeline.interrupt<0||from<t.timeline.interrupt))t.timeline.interrupt=from;
                            if(event==continuous&&(!t.timeline.continuous||from<t.timeline.continuous->from))t.timeline.continuous=Bridge{from,I(b,"skillId"),I(b,"skillIndex")};
                            if(event==charging) {
                                const int length=I(b,"frameCount");n::Require(from>=0&&length>0&&from<100000-length,"Invalid charge timing");
                                ChargeWindow w{from,from+length,I(b,"skillId"),I(b,"skillIndex")};
                                if(!t.first||from<t.first->from)t.first=w;if(!t.last||from>t.last->from)t.last=w;
                            }
                        }else if(loop){if(!t.loop||from<*t.loop)t.loop=from;}
                        else {if(kind.starts_with("Azur.Core.MMap.ConfigInjectToTarget")&&(!t.hit||from<*t.hit))t.hit=from;t.timeline.last=std::max(t.timeline.last,from+std::max(0,I(b,"frameCount")));}
                    }
            }timings.push_back(t);
        }return state.timings.emplace(id,std::move(timings)).first->second;
    }
public:
    Game(n::Runtime& runtime,GameState& persistent):r(runtime),state(persistent){}
    bool ActivityScene(n::Object* proxy) {
        constexpr auto type="Azur.Gameplay.World.Proxy.EWorldType";
        constexpr auto manager="UnityEngine.SceneManagement.SceneManager";
        constexpr auto scene="UnityEngine.SceneManagement.Scene";
        const int world=r.Value<int>(Get(proxy,"curWorldType",type));
        for(const char* name:{"Home","HomeBase","HomeDorm","HomeStory","CulMain"})
            if(world==r.Enum(type,name))return false;
        for(const char* name:{"Dungeon","TaskDungeon","MultiDungeon","CulTrial","KiboDuelArena"})
            if(world==r.Enum(type,name))return true;
        const auto loadedName=[&](n::Object* value){
            if(!value||!V(value,"isLoaded"))return std::string{};
            return r.View().ReadString(Get(value,"name","System.String")).value_or("");
        };
        const auto current=loadedName(r.Invoke(r.Method(manager,"GetActiveScene",scene,{},true)));
        const int count=r.Value<int>(r.Invoke(r.Method(manager,"get_sceneCount",Int,{},true)));
        auto& probe=state.scenes;
        if(probe.map==frame.mapId&&probe.world==world&&probe.active==current&&probe.count==count&&
           frame.now>=probe.sampled&&frame.now-probe.sampled<.5)return probe.matches;
        bool hit=SceneProbe::Activity(current);
        for(int i=0;!hit&&i<std::min(count,32);++i){
            auto* candidate=r.Invoke(r.Method(manager,"GetSceneAt",scene,{Int},true),nullptr,{&i});
            hit=SceneProbe::Activity(loadedName(candidate));
        }
        probe={current,world,frame.mapId,count,frame.now,hit};
        return hit;
    }
    Frame Read(const std::function<bool(const Frame&)>& legacyTargeting={},
               const std::function<bool(const Frame&)>& openWorldAllowed={}) {
        frame.now=r.Value<double>(r.Invoke(r.Method("UnityEngine.Time","get_timeAsDouble","System.Double",{},true)));
        auto* dungeon=Manager("get_DungeonMgr","Azur.Gameplay.Dungeon.DungeonManager");
        const bool dungeonScene=Number<bool>(dungeon,"CheckIsDungeonScene");
        frame.abyss=V(Manager("get_abyssMgr","Azur.Gameplay.Abyss.AbyssManager"),"isInAbyss");
        frame.dungeon=frame.abyss||dungeonScene;
        if(dungeonScene) {
            auto* info=Call(dungeon,"GetServerDungeonInfo","Azur.Gameplay.Dungeon.ServerDungeonInfo");
            frame.mapId=r.Read<int>(info,"curSceneId",Int);
        } else {
            auto* proxy=Manager("get_proxyCenter","Azur.Gameplay.World.Proxy.ProxyManager");
            if(proxy){
                frame.mapId=I(proxy,"curWorldId");
                if(!frame.dungeon)frame.dungeon=ActivityScene(proxy);
            }
        }
        if(!frame.dungeon)state.coop=CoopState::Unknown;
        if(state.map!=frame.mapId){state.target=0;state.recovering=false;state.map=frame.mapId;}
        frame.kiboBattle=r.Value<bool>(r.Invoke(r.Method(B("BattleManager"),"IsInKiBoBattle",Bool,{},true)));
        frame.boss=r.Value<bool>(r.Invoke(r.Method(B("BattleManager"),"IsInBossBattle",Bool,{},true)));
        handle=Controlled();entity=Entity(handle);data=entity?r.Ref(entity,"data",B("BaseData")):nullptr;
        if(!data)return frame;
        frame.entity=I(data,"entityId");frame.hero=I(data,"configId");
        frame.battle=r.Value<bool>(r.Invoke(r.Method(B("BattleManager"),"IsInBattle",Bool,{Handle},true),nullptr,{handle}));
        frame.playerHp=F(Prop(data,"aliveProperty","AliveProperty"),"hp");
        auto* sync=Sync(data);frame.currentSkill=I(sync,"curSkillId");frame.nextId=I(sync,"nextSkillId");frame.frame=I(sync,"curFrame");
        if(frame.nextId>0)frame.nextIndex=I(sync,"nextSkillIndex");
        if(frame.currentSkill>0)if(auto* p=Player(data,frame.currentSkill)) {
            frame.sub=I(p,"currentSubSkillIndex");if(auto* sub=Get(p,"subSkillPlayer",B("ISubSkillPlayer")))frame.frame=Number<int>(sub,"GetCurrentFrame");
        }
        auto* playerManager = Manager("get_playerMgr", "Azur.Gameplay.PlayerModule.PlayerManager");
        Formation(playerManager);
        const auto* controlled=Find(frame.hero);
        formationComplete=formationComplete&&controlled&&controlled->entity==static_cast<int>(frame.entity);
        if (frame.dungeon) ObserveCoop(playerManager);
        // Only a matching plan that allows this world may enumerate combat targets.
        // Disabled sessions never construct Game, and idle callbacks do not scan.
        if((!frame.dungeon&&(!openWorldAllowed||!openWorldAllowed(frame)))||(!frame.battle&&!frame.boss)||frame.kiboBattle)return frame;
        const int camp=r.Value<int>(Get(data,"campType",B("ECampType"))),owner=I(data,"playerId");
        auto* lock=Get(data,"lockTarget",Handle);auto* locked=Data(lock);const int lockId=locked?I(locked,"entityId"):0;
        const bool legacy=legacyTargeting&&legacyTargeting(frame);
        const auto p=Pos(data);n::Object *chosen{},*nearest{},*tracked{},*lockData{},*single{};float distance=std::numeric_limits<float>::infinity();int alive{};
        for(auto* h:r.Items(r.Invoke(r.Method(B("EntityManager"),"GetAllEntities","@ref",{},true)),32768)) {
            auto* e=Entity(h);if(!e)continue;auto* d=r.Ref(e,"data",B("BaseData"));if(!d)continue;
            if(r.Is(d,r.Class(B("HeroData")))) {
                const int other=I(d,"playerId"),id=I(d,"entityId");
                if(other>0&&owner>0){if(other!=owner)state.coop=LatchCoop(state.coop,CoopState::Multiplayer);}
                else if(!formationComplete||std::none_of(members.begin(),members.end(),[&](const Member& m){return m.entity==id;}))
                    state.coop=LatchCoop(state.coop,CoopState::Multiplayer);
                continue;
            }
            if(!r.Is(d,r.Class(B("MonsterData")))||r.Value<int>(Get(d,"campType",B("ECampType")))==camp||F(Prop(d,"aliveProperty","AliveProperty"),"hp")<=0)continue;
            ++alive;single=d;
            const auto q=Pos(d);const float len=std::sqrt((p.x-q.x)*(p.x-q.x)+(p.y-q.y)*(p.y-q.y)+(p.z-q.z)*(p.z-q.z));
            if(len<distance){distance=len;nearest=d;}const int id=I(d,"entityId");if(id==state.target)tracked=d;if(id==lockId)lockData=d;
        }
        chosen=legacy?(state.target?tracked:lockData?lockData:alive==1?single:nullptr):tracked?tracked:lockData?lockData:nearest;
        frame.coopLocked=frame.dungeon&&CoopActionsLocked(state.coop);
        if(!chosen){state.target=0;state.recovering=false;return frame;}
        // A second nearby enemy must not make a distant pinned target actionable.
        if(chosen==nearest)frame.distance=distance;
        else{
            const auto q=Pos(chosen);
            frame.distance=std::sqrt((p.x-q.x)*(p.x-q.x)+(p.y-q.y)*(p.y-q.y)+(p.z-q.z)*(p.z-q.z));
        }
        frame.target=I(chosen,"entityId");frame.targetValid=true;
        if(state.target!=static_cast<int>(frame.target))state.recovering=false;state.target=static_cast<int>(frame.target);
        auto* life=Prop(chosen,"aliveProperty","AliveProperty");
        frame.hp=F(life,"hp");frame.maxHp=F(life,"maxHp");frame.totalHp=F(life,"TotalHp");frame.totalMaxHp=F(life,"totalMaxHp");
        frame.wp=F(life,"weaknessPoint");frame.preBreak=F(life,"preBreakThreshold");frame.hpCount=I(life,"hpCount");frame.hpIndex=I(life,"hpIndex");
        frame.broken=V(chosen,"IsWeaknessPointBreak");frame.targetBuffs=Buffs(chosen);
        if(*frame.wp<=0)state.recovering=true;else if(*frame.wp>*frame.preBreak)state.recovering=false;
        frame.breakCombine=V(chosen,"IsInBreakCombineState")||(*frame.wp>0&&*frame.preBreak>0&&*frame.wp<=*frame.preBreak&&!state.recovering);
        return frame;
    }
    std::optional<float> Health(int hero) override {
        const auto* member=Find(hero);if(!member)return {};
        return F(Prop(member->data,"aliveProperty","AliveProperty"),"hp");
    }
    std::optional<float> Energy(int hero) override {
        const auto* member=Find(hero);if(!member)return {};
        return F(Prop(member->data,"aliveProperty","AliveProperty"),"sp");
    }
    bool SharesSkillProperty(int hero)override {
        const auto* member=Find(hero);
        return member&&Prop(member->data,"skillProperty","SkillProperty")==Prop(data,"skillProperty","SkillProperty");
    }
    HeroState Hero(int hero)override {
        HeroState result;const auto* member=Find(hero);if(!member)return result;
        auto* life=Prop(member->data,"aliveProperty","AliveProperty");
        result.sp=F(life,"sp");result.hp=F(life,"hp");result.buffs=Buffs(member->data);
        const int liveLevel=I(member->data,"level");if(liveLevel>=0)result.level=liveLevel;
        const auto withLiveFallback=[&]() {
            const auto read=[&](std::string_view name)->std::optional<float> {
                int id=r.Enum(B("EBattlePropertyType"),name);
                if(!r.Value<bool>(Call(life,"ContainsAttrById",Bool,{Int},{&id})))return {};
                bool ratio=false;
                const float value=r.Value<float>(Call(life,"GetBattlePropertyCurrentValue",Float,{Int,Bool,"System.Collections.Generic.List<System.Int32>"},{&id,&ratio,nullptr}));
                return std::isfinite(value)?std::optional<float>(value):std::nullopt;
            };
            if(!result.storeAtk)result.liveAtk=read("ATK");
            if(!result.storeMastery)result.liveMastery=read("MASTERY");
            return result;
        };
        auto* store=r.Ref(mine,"heroData","Azur.Gameplay.PlayerModule.HeroStore");auto guid=member->guid;
        auto* owned=Call(store,"GetHero","Azur.Gameplay.PlayerModule.HeroData",{"System.UInt64"},{&guid});
        if(!owned)return withLiveFallback();
        n::Require(r.Read<std::uint64_t>(owned,"guid","System.UInt64")==guid&&r.Read<int>(owned,"configId",Int)==hero,"Formation owned hero mismatch");
        const int grade=r.Read<int>(owned,"heroGrade",Int);if(grade>=0&&grade<=6)result.grade=grade;
        const int storedLevel=r.Read<int>(owned,"lv",Int);if(storedLevel>=0)result.level=storedLevel;
        constexpr auto attr="Lens.Gameplay.Managers.AttributeManager";
        auto* manager=r.Invoke(r.Method(attr,"get_Instance",attr,{},true));int attack=r.Enum(B("EBattlePropertyType"),"ATK");
        if(!manager)return withLiveFallback();
        const float atk=r.Value<float>(Call(manager,"GetAttValueByHeroGuid",Float,{"System.UInt64",Int},{&guid,&attack}));
        if(std::isfinite(atk)&&atk>0)result.storeAtk=atk;
        int mastery=r.Enum(B("EBattlePropertyType"),"MASTERY");const float mat=r.Value<float>(Call(manager,"GetAttValueByHeroGuid",Float,{"System.UInt64",Int},{&guid,&mastery}));
        if(std::isfinite(mat))result.storeMastery=mat;return withLiveFallback();
    }
    SkillState Skill(int hero,std::string_view slot)override {
        SkillState result;const auto* m=Find(hero);if(!m)return result;
        const int index=r.Enum(B("ESkillSlotType"),slot=="Q"?"CommandPetUltra":slot);auto* skill=SkillObject(m->data,index,true);
        if(skill)result.id=I(skill,"id");
        // Cold synthesis uses the hero table only to decide whether a heavy
        // action belongs in its plan. It cannot establish live slot readiness.
        if(slot=="Skill1"&&result.id<=0) {
            bool tips=false;
            auto* row=r.Invoke(r.Method("Azur.Gameplay.Table.TDHeroTable","GetData","Azur.Gameplay.Table.TDHero",{Int,Bool},true),nullptr,{&hero,&tips});
            if(row&&r.Read<int>(row,"rowOffset",Int)>0) {
                n::Require(I(row,"id")==hero,"Heavy-action hero table identity mismatch");
                for(int id:r.Ints(Get(row,"skillSystem","System.Collections.Generic.List<System.Int32>"),4096))
                    if(id>0&&id%100==10){result.configuredId=id;break;}
            }
        }
        if(!skill)return result;
        result.ready=Number<bool>(skill,"Ready");result.release=V(skill,"CanReleaseState");
        if(auto* cd=Get(skill,"coolDown",B("CoolDown"))) {
            result.cdReady=Number<bool>(cd,"Ready");result.inCD=Number<bool>(cd,"InCD");result.charges=I(cd,"currentChargeCount");
            result.coolTime=Number<float>(Get(cd,"coolTime",B("MyFloat")),"ToFloat");
        }return result;
    }
    Timeline Timing(int id,int sub)override {
        Timeline result;const auto& all=Authored(id);if(sub>=0&&static_cast<std::size_t>(sub)<all.size())result=all[sub].timeline;
        // #331 preserves the fourth and fifth hits when the active track
        // exposes only a bridge. Prefer observed hit timing when available.
        if(result.last<0&&(id==10400104||id==10400105))result.last=id==10400104?50:102;
        if(!data||frame.currentSkill!=id)return result;auto* player=Player(data,id);if(!player)return result;
        const int interrupt=r.Enum(B("ESkillEventType"),"InterruptSkill"),continuous=r.Enum(B("ESkillEventType"),"ContinuousAttack");
        for(auto* b:r.Items(Call(player,"GetSkillPlayer","@ref"),4096)) {
            if(!r.Is(b,r.Class(B("SkillBehaviorBase"))))continue;const int from=I(b,"startFrame");
            const auto type=r.TypeName(b);
            if(type.find("InjectToTarget")!=std::string::npos||type.find("CreateBullet")!=std::string::npos||type.find("IndependentSkill")!=std::string::npos)
                result.last=std::max(result.last,std::max(from,I(b,"endFrame")));
            if(type.ends_with("InjectToOwnElementBehavior")||type.ends_with("BoardCastBehavior"))
                result.release=std::max(result.release,std::max(from,I(b,"endFrame")));
            if(r.Is(b,r.Class(B("EventBridgeBehavior")))) {
                const int event=r.Read<int>(b,"m_type",B("ESkillEventType"));
                if(event==interrupt&&(result.interrupt<0||from<result.interrupt))result.interrupt=from;
                if(event==continuous&&(!result.continuous||from<result.continuous->from))result.continuous=Bridge{from,r.Read<int>(b,"m_skillId",Int),r.Read<int>(b,"m_skillIndex",Int)};
            }
        }return result;
    }
    bool CoopActionsBlocked()const noexcept {return CoopLockEnabled()&&frame.dungeon&&CoopActionsLocked(state.coop);}
    bool Switch(int hero,bool force)override {
        const auto* m=Find(hero);if(!m||!Same()||(force&&CoopActionsBlocked()))return false;
        auto* manager=Manager("get_playerMgr","Azur.Gameplay.PlayerModule.PlayerManager");auto* adapter=Get(manager,"myPlayerUnitAdapter","Azur.Gameplay.PlayerModule.PlayerUnitAdapter");
        int slot=m->index,source=r.Enum("Azur.Gameplay.PlayerModule.ESwitchSource","Normal");bool no=false;
        Call(adapter,"SwitchFormationMainControlIndex",Void,{Int,Bool,Bool,Bool,"Azur.Gameplay.PlayerModule.ESwitchSource"},{&slot,&force,&no,&no,&source});return true;
    }
    bool Cast(int id,int index)override {
        if(id<=0||index<0)return false;
        if(id==10400124||id==10400115){
            if(CoopActionsBlocked()||frame.hero!=104001||!Same(false))return false;
            auto* sync=Sync(data);
            const int cur=I(sync,"curSkillId"),next=I(sync,"nextSkillId");
            if(cur!=frame.currentSkill||next!=frame.nextId)return false;
            // Only a matching, already checked A1/A2 continuation can be replaced.
            if(!frame.QueueReady()&&(id!=10400124||I(sync,"nextSkillIndex")!=frame.nextIndex))return false;
        }else if(!Same())return false;
        r.Invoke(r.Method(B("SkillUtility"),"CastNextSkill",Void,{Handle,Int,Int},true),nullptr,{handle,&id,&index});return true;
    }
    bool Pet()override {if(!Same())return false;Call(Manager("get_UIBattleDataMgr","Azur.Gameplay.PlayerModule.UIBattleDataManager"),"TransmitCommandPetUltraSkill",Void);return true;}
    bool Finisher()override {
        if(CoopActionsBlocked()||!Same()||!frame.breakCombine||!frame.targetValid)return false;
        auto* target=Data(ById(static_cast<int>(frame.target)));if(!target)return false;
        auto* life=Prop(target,"aliveProperty","AliveProperty");
        const float wp=F(life,"weaknessPoint"),threshold=F(life,"preBreakThreshold");
        if(F(life,"hp")<=0||(!V(target,"IsInBreakCombineState")&&!(wp>0&&threshold>0&&wp<=threshold&&!state.recovering)))return false;
        // Use the initialized input action owned by this live player entity.
        auto* playerHandle=r.Invoke(r.Method(B("EntityManager"),"get_MainPlayer",Handle,{},true));auto* player=Entity(playerHandle);if(!player)return false;
        for(auto* system:r.Items(Get(player,"m_systems","System.Collections.Generic.List<Lens.Gameplay.Modules.BigWorld.ISystem>"),1024))if(r.Is(system,r.Class(B("PlayerInputSystem")))) {
            auto* current=Data(Get(system,"controllingHeroEntity",Handle));if(!current||I(current,"entityId")!=static_cast<int>(frame.entity))continue;
            for(auto* action:r.Items(r.Ref(system,"m_playerInputActions","System.Collections.Generic.List<Lens.Gameplay.Modules.BigWorld.PlayerInputAction>"),1024))if(r.Is(action,r.Class("Gameplay.Modules.BigWorld.JointStrikeInputAction"))) {
                if(!Number<bool>(action,"CanCastBreakCombine"))return false;bool yes=true;
                Call(action,"OnJointStrikeSkill",Void,{Bool},{&yes});return true;
            }
        }return false;
    }
    void AdvanceCharge(const Action& action)override {
        if(CoopActionsBlocked()||!Same(false)||frame.hero!=action.hero||frame.currentSkill<=0||frame.sub<0)return;
        const auto& timings=Authored(frame.currentSkill);if(static_cast<std::size_t>(frame.sub)>=timings.size())return;
        const auto& t=timings[frame.sub];int stop=action.commitFrame;
        if(action.quickCharge) {
            if(!t.first||!t.last||(t.first->id==t.last->id&&t.first->index==t.last->index)||(t.last->id==frame.currentSkill&&t.last->index==frame.sub)||(t.hit&&*t.hit<t.last->to))return;
            if(action.confirmSkillId>0&&t.last->id!=action.confirmSkillId)return;
            stop=t.last->to;if(t.loop){if(*t.loop<t.last->from||*t.loop>=t.last->to)return;stop=*t.loop;}
        }
        if(stop<=frame.frame||stop>100000)return;auto* p=Player(data,frame.currentSkill);if(!p)return;int at=frame.frame;
        const int limit=std::min(360,2*(stop-at)+4);
        for(int i=0;i<limit&&at<stop;++i) {
            if(!Same(false)||I(Sync(data),"curSkillId")!=frame.currentSkill||I(p,"currentSubSkillIndex")!=frame.sub)return;
            float dt=1.f/60;Call(p,"Update",Void,{Float},{&dt});
            auto* sub=Get(p,"subSkillPlayer",B("ISubSkillPlayer"));if(!sub||I(Sync(data),"curSkillId")!=frame.currentSkill||I(p,"currentSubSkillIndex")!=frame.sub)return;
            const int next=Number<int>(sub,"GetCurrentFrame");if(next<=at)return;at=next;
        }
    }
};
} // namespace chiyo_team_auto
