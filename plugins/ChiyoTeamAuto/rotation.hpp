// SPDX-License-Identifier: AGPL-3.0-only
// Native C++ adaptation of the ChiyoTeamAuto #302 and #331 rotation runner.
#pragma once
#include "plan.hpp"
#include "break_rotation.hpp"
#include <cstdint>
#include <limits>
#include <string_view>

namespace chiyo_team_auto {
struct Settings {
    bool enabled{},bossOnly{},luluChargeZ{true},autoBurstAttack{true},verbose{};
    float triggerRange{12};
    bool operator==(const Settings&)const=default;
};
struct SkillState {
    int id{},charges{};
    std::optional<bool> ready,release,cdReady,inCD;
    std::optional<double> coolTime;
    int configuredId{};
    bool Cooling()const noexcept{return cdReady==false||(charges<=0&&inCD==true);}
    bool OffFieldCooling() const {return charges<=0&&(inCD==true||coolTime.value_or(0)>.05);}
};
struct HeroState {
    std::optional<float> sp,storeAtk,storeMastery,hp;
    std::optional<int> grade,level;
    std::optional<std::map<int,float>> buffs;
    std::optional<float> liveAtk,liveMastery;
};
struct Bridge {int from{},id{},index{};};
struct Timeline {int last{-1},interrupt{-1},total{-1};std::optional<Bridge> continuous;int release{-1};};
struct Frame {
    double now{};
    int hero{},currentSkill{-1},nextId{},sub{-1},frame{-1},mapId{};
    std::uint64_t entity{},target{};
    bool battle{},boss{},dungeon{},abyss{},coopLocked{},targetValid{},kiboBattle{},breakCombine{};
    float distance{std::numeric_limits<float>::infinity()};
    std::optional<float> playerHp,wp,hp,maxHp,totalHp,totalMaxHp,preBreak;
    std::optional<int> hpCount,hpIndex;
    std::optional<bool> broken;
    std::optional<std::map<int,float>> targetBuffs;
    std::vector<int> roster;
    std::vector<std::pair<int,int>> formation;
    int nextIndex{-1};
    bool QueueReady() const {return nextId<=0||(currentSkill>0&&nextId==currentSkill);}
    std::optional<double> HpRatio() const {
        if(totalHp&&*totalHp>=0&&totalMaxHp&&*totalMaxHp>0)return static_cast<double>(*totalHp)/ *totalMaxHp;
        if(hpCount.value_or(0)>1||hpIndex.value_or(0)>0||!hp||*hp<0||!maxHp||*maxHp<=0)return {};
        return static_cast<double>(*hp)/ *maxHp;
    }
};
// All methods run in Game. Implementations recheck the controlling entity and
// queue immediately before issuing a command. No live game object crosses Tick.
class Port {
public:
    virtual ~Port()=default;
    // Game is scoped to one update. Only existing post-action confirmations
    // set these flags. No command, timeout or plan selection is evidence.
    struct Confirmed { bool rotation{}, luluCharge{}, burstPet{}; } confirmed;
    // The selected schema 1/2 plan owns this policy for the current Game callback.
    void SetCoopLock(bool enabled)noexcept{coopLock_=enabled;}
protected:
    bool CoopLockEnabled()const noexcept{return coopLock_;}
private:
    bool coopLock_{true};
public:
    virtual HeroState Hero(int hero)=0;
    virtual std::optional<float> Health(int hero){return Hero(hero).hp;}
    virtual std::optional<float> Energy(int hero){return Hero(hero).sp;}
    virtual bool SharesSkillProperty(int){return false;}
    virtual SkillState Skill(int hero,std::string_view slot)=0;
    virtual Timeline Timing(int id,int sub)=0;
    virtual bool Switch(int hero,bool force)=0;
    virtual bool Cast(int id,int index)=0;
    virtual bool Pet()=0;
    virtual bool Finisher()=0;
    virtual void AdvanceCharge(const Action& action)=0;
};
enum class Phase {Idle,Running,Done};
} // namespace chiyo_team_auto
#include "legacy.hpp"
namespace chiyo_team_auto {
class Engine {
public:
    void SetPlans(std::vector<Plan> plans){plans_=std::move(plans);cold_.reset();coldLiving_.clear();Reset();}
    void SetLegacyPlan(std::optional<LegacyPlan> plan){legacyPlan_=std::move(plan);Reset();}
    void Reset() noexcept {
        plan_=nullptr;Idle({});event_.clear();legacy_.Reset();usingLegacy_=false;
    }
    BreakStage Stage() const noexcept {return breaks_.Stage();}
    bool UsesLegacyTargeting(const Frame& f)const {auto ids=f.roster;std::sort(ids.begin(),ids.end());return !Find(ids)&&ids==std::vector<int>{104001,108002,112001};}
    bool AllowsOpenWorld(const Frame& f)const {
        const auto* p=Find(f.roster);
        const auto* o=p?&p->options:UsesLegacyTargeting(f)&&legacyPlan_?&legacyPlan_->options.location:nullptr;
        return o&&o->Allows(false,false,f.mapId);
    }
    chiyo_team_auto::Phase Phase()const noexcept{return usingLegacy_?legacy_.Stage():phase_;}
    std::size_t Step()const noexcept{return usingLegacy_?legacy_.Step():state_.index;}
    std::string_view Team()const noexcept{return usingLegacy_?"104001,108002,112001":plan_?plan_->team:std::string_view{};}
    std::string_view LastEvent()const noexcept{return event_;}
    void Fault(std::string_view reason="Game operation failed") {phase_=chiyo_team_auto::Phase::Done;legacy_.Fault();manual_=false;state_.pending.reset();Event(reason);}
    void Tick(const Frame& f,const Settings& cfg,Port& port) {
        port.SetCoopLock(true);
        event_.clear();
        if(!cfg.enabled){Reset();return;}
        if(!std::isfinite(f.now)){Reset();return;}
        if(f.now<lastNow_){Reset();}lastNow_=f.now;
        const auto* selected=Find(f.roster);
        auto ids=f.roster;std::sort(ids.begin(),ids.end());
        if(UsesLegacyTargeting(f)){if(!usingLegacy_){Reset();usingLegacy_=true;}legacy_.Tick(legacyPlan_.value_or(LegacyPlan{}),f,cfg,port);return;}
        if(!selected&&f.dungeon&&!ids.empty()&&ids.size()<=4&&std::find(ids.begin(),ids.end(),f.hero)!=ids.end()){
            auto living=ids;
            std::erase_if(living,[&](int id){const auto hp=port.Health(id);return hp&&*hp<=0;});
            if(!cold_||living!=coldLiving_||!SameParty(cold_->roster,ids)){
                auto generated=Synthesize(ids,f.hero,port);
                const bool keepPause=manual_&&cold_&&plan_==&*cold_;
                if(!keepPause)Reset();
                cold_=std::move(generated);coldLiving_=std::move(living);
                if(keepPause&&cold_)plan_=&*cold_;
            }
            if(cold_)selected=&*cold_;
        }
        if(selected!=plan_){Reset();plan_=selected;lastNow_=f.now;}
        if(!plan_) {Event("No plan matches the current formation");return;}
        const auto& o=plan_->options;
        port.SetCoopLock(o.coopLock);
        if(!o.Allows(f.abyss,f.dungeon,f.mapId)||
            !f.entity||f.kiboBattle||!f.playerHp||*f.playerHp<=0||((cfg.bossOnly||o.bossOnly)&&!f.boss)) {Idle("Plan location or battle requirements are unavailable");return;}
        const bool gap=(!f.battle&&!f.boss)||!f.targetValid;
        if(gap){
            if(phase_!=chiyo_team_auto::Phase::Idle&&f.dungeon){if(!gap_)gap_=f.now;if(f.now-*gap_<2.5)return;}
            Idle("Waiting for a battle target");return;
        }
        const bool resumed=gap_.has_value();
        if(resumed&&f.now-*gap_>=2.5){Idle("Battle wave gap expired");return;}gap_.reset();
        if(phase_==chiyo_team_auto::Phase::Done){
            if(!manual_)return;
            if(!resumed){
                if(f.hero!=observed_||f.currentSkill>0||f.distance>std::max(cfg.triggerRange,16.f)){
                    observed_=f.hero;manualIdle_.reset();return;
                }
                if(!manualIdle_)manualIdle_=f.now;
                if(f.now-*manualIdle_<2.5)return;
            }
            Begin(f,port,true);Event("Resumed after a manual switch");
        }
        if(phase_==chiyo_team_auto::Phase::Idle){
            if(f.distance>cfg.triggerRange)return;
            Begin(f,port,false);
        }
        if(phase_!=chiyo_team_auto::Phase::Running)return;
        if(!ObserveControl(f,port))return;
        const bool targetChanged=target_!=f.target;
        if(targetChanged){
            target_=f.target;bar_={};lightTarget_=false;idle_={};jointTarget_=0;jointTries_=0;jointAt_=0;
        }
        bar_.Observe(f.now,f.wp,f.broken==true);
        if(resumed)lightTarget_=false;
        if((resumed&&(state_.opener||breaks_.Active()))||(targetChanged&&breaks_.Active()))resumeLoop_=true;
        if(!(state_.pending&&state_.action.slot=="UltraSkill")){
            if(resumeLoop_){
                resumeLoop_=false;breaks_={};Select(0,1,false,f.now,false);
            }
            if(!lightTarget_&&plan_->adaptive&&breaks_.Update(*plan_->adaptive,bar_,f.now,state_.opener,
                f.wp,f.preBreak.value_or(0),f.HpRatio(),[&](int hero){return port.Energy(hero);})){
                Select(0,1,breaks_.Stage()==BreakStage::Opener,f.now,false);
                idle_={};
            }
        }
        auto& s=state_;
        auto& a=s.action;
        if(WaitingForProgress(f,port))return;
        if(Joint(f,cfg,port))return;
        auto range=std::max(cfg.triggerRange,a.slot=="Attack"?16.f:22.f);
        if(a.conditional&&!s.pending&&(s.rep==1||a.independentRepeat)&&f.distance<=range){
            if(const auto why=Gate(a.when,f,port.Hero(a.hero));!why.empty()){
                if(!a.fallback){Finish(f.now,port,f,true,"Action condition was not met");return;}
                const auto fallback=a.fallback;
                a=*fallback;range=std::max(cfg.triggerRange,a.slot=="Attack"?16.f:22.f);s.owner=a.hero;s.control=false;s.switches=0;s.firstSwitch.reset();s.forced=false;s.entered=s.readyAt=f.now;
                Event("Using the conditional fallback action");
            }
        }
        double timeout=a.timeout>0?a.timeout:o.stepTimeout;
        if(s.pending){const auto& p=*s.pending;const auto start=p.started.value_or(p.sent+.65);const auto t=p.timeline.value_or(Timeline{});
            if(a.slot=="UltraSkill")timeout=std::max({timeout,EndCap(t)+2,start-s.entered+EndCap(t)+.1});
            if(a.wait=="lastHit"||a.wait=="interrupt"||a.holdMs>0)timeout=std::max(timeout,start-s.entered+std::max(Window(a,t).first,a.holdMs/1000)+.1);
            if(p.started&&(a.wait=="end"||a.wait=="continuous"))timeout=std::max(timeout,*p.started-s.entered+std::max(a.wait=="end"?NormalCap(a,t):0.,(BridgeFrame(t).value_or(0)+20)/60.)+.1);
        }
        if(f.now-s.entered>=timeout){Finish(f.now,port,f,true,"Action timed out");return;}
        if(f.distance>range&&!(s.pending&&f.hero==a.hero))return;
        const auto cur=f.currentSkill;
        const bool empty=QueueReady(f);
        if(f.hero!=a.hero){
            const auto hp=port.Health(a.hero);
            if(hp&&*hp<=0){Finish(f.now,port,f,true,"Party member is down");return;}
        }
        if(a.slot=="Q"&&!s.pending){
            const auto pet=port.Skill(a.hero,"Q");
            if(pet.id<=0||(a.hero==f.hero?pet.Cooling():pet.OffFieldCooling())){
                Finish(f.now,port,f,true,pet.id<=0?"Pet is unavailable":"Pet is cooling down");return;
            }
        }
        if(f.hero!=a.hero){
            if(!s.pending&&(s.rep==1||a.independentRepeat)&&a.slot=="Skill2"&&!port.SharesSkillProperty(a.hero)&&port.Skill(a.hero,a.slot).OffFieldCooling()){
                Finish(f.now,port,f,true,"Off-field skill is cooling down");return;
            }
            if(!empty||f.now<s.readyAt)return;
            ++s.switches;if(!s.firstSwitch)s.firstSwitch=f.now;
            const bool force=!(o.coopLock&&f.coopLocked)&&!s.forced&&s.switches>=4&&f.now-*s.firstSwitch>=o.switchForceAfter;
            if(force)s.forced=true;
            s.switchAt=f.now;s.readyAt=f.now+.2;
            if(port.Switch(a.hero,force)){switchTarget_=a.hero;switchFrom_=f.hero;switchAt_=f.now;}
            return;
        }
        s.control=true;
        if(a.directSkill&&o.coopLock&&f.coopLocked){Finish(f.now,port,f,true,"Direct skills are locked in co-op");return;}
        if(s.pending){Wait(f,cfg,port,range);return;}
        if(s.fireRetry){
            if(cur>0&&(cur%100==14||cur%100==24))return;
            const auto slot=port.Skill(a.hero,a.slot);
            if(slot.ready!=true||slot.release==false||slot.Cooling())return;
        }
        if(a.confirmSkillId>0&&cur==a.confirmSkillId){const auto t=port.Timing(cur,f.sub);if(f.frame< std::max(t.last>=0?t.last+2:62,80))return;}
        if(a.slot=="Attack"&&(cur==f.hero*100+14||cur==f.hero*100+24)){s.readyAt=std::max(s.readyAt,f.now+.35);return;}
        if(f.now<s.readyAt&&(a.quickCharge||a.commitFrame>=0||a.slot=="Attack"))return;
        if(s.waitIdle&&cur>0&&f.now-*s.waitIdle<.45)return;s.waitIdle.reset();
        if(a.slot=="UltraSkill"){
            const auto sp=port.Energy(a.hero);
            if(sp&&*sp<99.5){Finish(f.now,port,f,true,"Ultimate energy is insufficient");return;}
        }
        if(!empty)return;
        int id{},index=a.skillIndex;bool bridging{};
        const bool repeatCast=s.rep>1&&!a.independentRepeat&&!a.directSkill&&(a.slot=="Skill1"||a.slot=="Skill2");
        auto skill=port.Skill(a.hero,a.slot);
        if(a.directSkill)id=s.fallbackId?s.fallbackId:a.skillId;
        else if(a.slot=="Attack"&&cur>0&&cur!=a.hero*100+21){
            const auto t=port.Timing(cur,f.sub);const auto base=skill.id;
            if(!t.continuous){const int goal=t.last>=0?std::max(t.last+2,t.interrupt):t.interrupt>0?t.interrupt:30;if(f.frame<goal||base<=0||skill.ready==false||skill.Cooling())return;id=base;}
            else {bridging=true;if(!BridgeFrame(t)||f.frame<*BridgeFrame(t))return;id=t.continuous->id;index=t.continuous->index;
                if(f.sub>0&&index==0&&(id==base||id==a.skillId||(id==cur&&cur==base))){if(Ruby(a)){if(!s.tailAt)s.tailAt=f.now;if(f.now-*s.tailAt>=.5)Finish(f.now,port,f,true,"Enhanced attack tail did not clear");}return;}
                if(id<=0||index<0||(id==cur&&(index==f.sub||(f.sub>0&&index==0)))){const auto goal=t.last>=0?std::max(t.last+2,t.interrupt):t.interrupt>0?t.interrupt:30;if(f.frame<goal||base<=0||base==cur)return;bridging=false;id=base;index=a.skillIndex;}
            }
        }else if(repeatCast){if(cur>0&&cur==s.previousId&&f.now-s.previousStart<1.05)return;id=s.retryId?s.retryId:skill.id;if(id<=0)id=a.skillId?a.skillId:s.previousId;if(s.retryId)index=1;}
        else {
            if(skill.ready==false){if(skill.Cooling()){Finish(f.now,port,f,true,"Skill is cooling down");return;}
                const bool basic=a.slot=="Skill1"||a.slot=="Skill2";if((basic&&skill.release==false)||s.switchAt){if(!s.readyWaitAt)s.readyWaitAt=f.now;if(f.now-*s.readyWaitAt<(basic?.4:.55))return;}
                Finish(f.now,port,f,true,"Skill is not ready");return;}
            if(skill.Cooling()){Finish(f.now,port,f,true,"Skill is cooling down");return;}
            if(a.slot=="UltraSkill"&&skill.ready!=true){Finish(f.now,port,f,true,"Ultimate readiness is unavailable");return;}
            id=skill.id>0?skill.id:a.skillId;
        }
        if(a.requireExactSkillId&&a.skillId>0&&id!=a.skillId){Finish(f.now,port,f,true,"The skill ID changed");return;}
        if(a.slot=="Attack"&&!a.directSkill&&!bridging&&a.skillId&&skill.id>0&&skill.id!=a.skillId){const bool normal=skill.id/100==a.hero&&skill.id%100>=1&&skill.id%100<=9;if(a.requireExactSkillId||!normal){Finish(f.now,port,f,true,"Attack slot no longer matches the plan");return;}}
        if(a.slot!="Q"&&id<=0){Finish(f.now,port,f,true,"Skill is unavailable");return;}
        Pending p;p.id=id>0?id:a.skillId;p.index=index;p.sent=p.lastTry=f.now;p.repeatCast=repeatCast;p.direct=a.directSkill&&!s.fallbackId;p.fallback=s.fallbackId!=0;
        if(cur>0&&(cur==id||cur==a.skillId||cur==a.confirmSkillId||a.slot=="Attack"||repeatCast)){p.previous=cur;p.previousSub=f.sub;p.previousFrame=f.frame;}
        if(id==10400112||a.skillId==10400110)p.beforeFire=Fire(port);
        if(idle_.paused&&a.slot!="Q"){idle_.paused=f.now;idle_.delay=std::min(10.,idle_.delay*2);}
        s.pending=p;
        if(a.slot=="Q"){
            s.pending->petCooldown=skill.coolTime;
            if(!port.Pet()){Finish(f.now,port,f,true,"Pet command rejected");return;}
            if(PetStarted(*s.pending,port.Skill(a.hero,"Q"))){port.confirmed.rotation=true;idle_={};Finish(f.now,port,f,false,"Pet cooldown confirmed");}
            else if(a.wait!="pet")Finish(f.now,port,f,false,"Pet command submitted");
            return;
        }
        const bool ok=port.Cast(id,index);
        if(!ok&&(a.quickCharge||a.commitFrame>=0||a.directSkill||repeatCast||!RetrySlot(a.slot)))Failed(f,port,"Skill request was rejected");
    }
private:
    struct Dodge {double sent{};int ticks{};bool asked{};};
    struct Pending {
        int id{},index{},retries{},confirmedId{},previous{},previousSub{-1},previousFrame{-1};
        double sent{},lastTry{};
        std::optional<double> started;
        bool repeatCast{},direct{},fallback{},assisted{},committed{},restarted{},triedEvade{};
        std::optional<Timeline> timeline;
        int sub{-1};
        std::optional<double> petCooldown;
        std::optional<float> beforeFire;
        std::optional<Dodge> dodge;
    };
    struct State {Action action;std::size_t index{};int rep{1},owner{},switches{},chargeRetries{},retryId{},fallbackId{},previousId{};double entered{},readyAt{},previousStart{};bool opener{},control{},forced{},mapleR{},fireRetry{};std::optional<double> firstSwitch,switchAt,readyWaitAt,waitIdle,tailAt;std::optional<Pending> pending;};
    struct IdleProbe {
        std::optional<double> paused;
        double delay{3};
        std::optional<float> hp,wp,sp;
        int hero{},failures{};
    } idle_;
    WeaknessBar bar_;
    BreakRotation breaks_;
    bool lightTarget_{},resumeLoop_{};
    int observed_{},switchTarget_{},switchFrom_{};
    double switchAt_{};
    std::optional<double> manualIdle_;
    std::vector<Plan> plans_;const Plan* plan_{};chiyo_team_auto::Phase phase_{};State state_;std::optional<double> gap_;std::uint64_t target_{},jointTarget_{};int jointTries_{};double jointAt_{},lastNow_{};bool manual_{};std::string event_;
    std::optional<LegacyPlan> legacyPlan_;LegacyRunner legacy_;bool usingLegacy_{};
    std::optional<Plan> cold_;
    std::vector<int> coldLiving_;
    static std::optional<Plan> Synthesize(const std::vector<int>& ids,int controlled,Port& port){
        std::vector<int> living;int carry{};std::optional<double> best;
        for(const auto id:ids){const auto h=port.Hero(id);if(h.hp&&*h.hp<=0)continue;living.push_back(id);const auto atk=h.storeAtk?h.storeAtk:h.liveAtk;const auto mastery=h.storeMastery?h.storeMastery:h.liveMastery;const double score=atk&&*atk>0?*atk*(1+mastery.value_or(0)/1000.):h.level.value_or(0)-10000.;if(!best||score>*best||(score==*best&&id==controlled)){best=score;carry=id;}}
        if(!carry)return {};Plan p;p.team="automatic";p.name="Automatic formation plan";p.roster=ids;
        const auto add=[&](int hero,std::string slot,std::string wait,double timeout,int repeat=1){Action a;a.hero=hero;a.slot=std::move(slot);a.wait=std::move(wait);a.timeout=timeout;a.repeat=repeat;if(a.slot=="UltraSkill"){a.conditional=true;a.when.spMin=100;}p.actions.push_back(std::move(a));};
        for(const auto id:living)if(id!=carry){add(id,"Skill2","lastHit",3.5);add(id,"UltraSkill","end",5);add(id,"Q","pet",2);}
        p.options.stepTimeout=6;
        add(carry,"Q","pet",2);
        if(carry==104001){
            add(carry,"UltraSkill","end",6.5);
            add(carry,"Attack","continuous",6,4);
            add(carry,"Skill2","lastHit",6);
            add(carry,"Attack","continuous",6,6);
            add(carry,"Skill1","cast",6);
            auto& heavy=p.actions.back();
            heavy.skillId=10400110;heavy.holdMs=400;heavy.intentionalCancel=true;
            heavy.conditional=true;heavy.when.buffMax=104001132;heavy.when.buffStacksMax=3;
        }else{
            const auto heavyState=port.Skill(carry,"Skill1");
            const auto heavy=heavyState.id>0?heavyState.id:heavyState.configuredId;
            if(heavy>0&&heavy%100==10)add(carry,"Skill1","lastHit",3);
            add(carry,"Skill2","timeline",3.5);add(carry,"UltraSkill","end",5.5);
            add(carry,"Attack","continuous",4.5,4);add(carry,"Skill2","timeline",3.5);add(carry,"Attack","continuous",4,3);
        }
        // Keep the carry first, as required by the light-target entry decision.
        p.roster.erase(std::find(p.roster.begin(),p.roster.end(),carry));p.roster.insert(p.roster.begin(),carry);return p;
    }
    void Event(std::string_view s){event_=s;}
    void Idle(std::string_view reason) {
        phase_=chiyo_team_auto::Phase::Idle;
        state_={};idle_={};gap_.reset();manual_=lightTarget_=resumeLoop_=false;
        target_=jointTarget_=0;jointTries_=0;jointAt_=0;
        observed_=switchTarget_=switchFrom_=0;switchAt_=0;manualIdle_.reset();
        bar_={};breaks_={};
        if(!reason.empty())Event(reason);
    }
    bool ObserveControl(const Frame& f,Port& port) {
        const int previous=observed_;
        observed_=f.hero;
        if(switchTarget_==f.hero){
            if(switchTarget_ && switchFrom_!=f.hero)port.confirmed.rotation=true;
            switchTarget_=0;
        }
        else if(previous&&f.hero!=previous){
            const bool drift=f.hero==switchFrom_&&f.now-switchAt_<.4&&!(state_.pending&&state_.pending->started);
            const auto hp=port.Health(previous);
            if(!drift&&!(hp&&*hp<=0)&&std::find(f.roster.begin(),f.roster.end(),previous)!=f.roster.end()){
                phase_=chiyo_team_auto::Phase::Done;manual_=true;manualIdle_.reset();
                Event("Paused after a manual character switch");return false;
            }
            state_.control=false;switchTarget_=0;state_.pending.reset();
        }else if(switchTarget_&&f.now-switchAt_>=.4)switchTarget_=0;
        return true;
    }
    bool WaitingForProgress(const Frame& f,Port& port) {
        if(!idle_.paused)return false;
        if(idle_.hp!=f.hp||f.currentSkill>0||idle_.wp!=f.wp||
           (f.hero==idle_.hero&&port.Energy(f.hero)!=idle_.sp)){
            idle_={};state_.entered=f.now;return false;
        }
        if(state_.pending)return false;
        if(f.now-*idle_.paused<idle_.delay)return true;
        state_.entered=f.now;
        return false;
    }
    static bool SameParty(const std::vector<int>& a,const std::vector<int>& b) {
        return std::is_permutation(a.begin(),a.end(),b.begin(),b.end());
    }
    const Plan* Find(const std::vector<int>& roster)const {
        for(const auto& p:plans_)if(SameParty(p.roster,roster))return &p;
        return nullptr;
    }
    static bool QueueReady(const Frame& f)noexcept{return f.QueueReady();}
    static bool RetrySlot(std::string_view s)noexcept{return s=="Attack"||s=="Skill1"||s=="Skill2"||s=="UltraSkill";}
    static bool Ruby(const Action& a)noexcept{return a.slot=="Attack"&&a.hero==103002&&a.skillId==10300201&&!a.directSkill&&!a.requireExactSkillId;}
    static double EndCap(const Timeline& t)noexcept{return std::max(5.8,(std::max({0,t.last,t.interrupt})+20)/60.);}
    static std::pair<double,std::optional<int>> Window(const Action& a,const Timeline& t){std::optional<int> edge=t.last>=0?std::optional<int>(t.last):std::nullopt;std::optional<int> goal=edge?std::optional<int>(std::max(10,*edge+2)):std::nullopt;if(a.wait=="interrupt"){if(t.interrupt>0){edge=t.interrupt;goal=t.interrupt;}else if(edge)goal=*edge+2;}if(!edge&&a.slot!="UltraSkill")return {.85,30};return {a.slot=="UltraSkill"?EndCap(t):std::max(2.5,(edge.value_or(0)+20)/60.),goal};}
    static std::optional<int> BridgeFrame(const Timeline& t){if(t.continuous)return std::max(t.continuous->from,t.last>=0?t.last+1:0);if(t.last>=0)return t.last+2;return {};}
    static double NormalCap(const Action& a,const Timeline& t){if(t.last<0&&t.total<0)return std::min(a.timeout>0?a.timeout:2.2,2.2);return std::min(a.timeout>0?a.timeout:4.5,std::max(2.5,(t.total>=0?t.total:std::max(0,t.last)+60)/60.));}
    static float Stacks(const std::map<int,float>& b,int id){const auto i=b.find(id);return i==b.end()?0:i->second;}
    std::string_view Gate(const Condition& w,const Frame& f,const HeroState& h)const{
        if((w.gradeMin||w.gradeMax)&&(!h.grade||*h.grade<w.gradeMin.value_or(0)||*h.grade>w.gradeMax.value_or(6)))return "grade";
        if(w.wpRatioMin&&(!f.wp||!std::isfinite(*f.wp)||bar_.Peak()<=0||*f.wp<bar_.Peak() * *w.wpRatioMin))return "wpRatioMin";
        if(w.wpMax&&(!f.wp||!std::isfinite(*f.wp)||*f.wp>*w.wpMax))return "wpMax";
        if(w.bossBroken||w.bossNotBroken==true){
            if(!f.wp&&!f.broken&&!bar_.Broken())return "break unknown";
            if(w.bossBroken&&bar_.Broken()!=*w.bossBroken)return "bossBroken";
            if(w.bossNotBroken==true&&bar_.Broken())return "bossNotBroken";
        }
        if(w.spMin&&(!h.sp||*h.sp<*w.spMin))return "spMin";
        if(w.targetBuff||!w.marksMin.empty()){if(!f.targetBuffs)return "target buffs unavailable";if(w.targetBuff){const auto n=Stacks(*f.targetBuffs,*w.targetBuff);if(n<w.targetBuffStacksMin.value_or(1)||n>w.targetBuffStacksMax.value_or(INT_MAX))return "targetBuff";}for(const auto& [id,min]:w.marksMin){const auto i=f.targetBuffs->find(id);if(i!=f.targetBuffs->end()){if(i->second<min)return "marksMin";}else if(!h.buffs||Stacks(*h.buffs,id)<min)return "marksMin";}}
        if(w.buff||w.noBuff||w.buffMax){if(!h.buffs)return "self buffs unavailable";if(w.buff&&Stacks(*h.buffs,*w.buff)<w.buffStacksMin.value_or(1))return "buff";const auto max=w.buffMax?w.buffMax:w.buffStacksMax?w.buff:std::nullopt;if(max&&Stacks(*h.buffs,*max)>w.buffStacksMax.value_or(0))return "buffMax";if(w.noBuff&&Stacks(*h.buffs,*w.noBuff)>0)return "noBuff";}return {};
    }
    const std::vector<Action>& Actions(bool opener) const {
        if(breaks_.Active())return breaks_.Steps(*plan_->adaptive);
        return opener?plan_->opener:plan_->actions;
    }
    void Select(std::size_t index,int rep,bool opener,double now,bool preserve){
        auto old=std::move(state_);
        if(breaks_.Active()){
            if(index>=Actions(opener).size()){
                breaks_.Wrap(*plan_->adaptive,bar_.Broken(),now);
                opener=breaks_.Stage()==BreakStage::Opener;
                index=0;
            }
        }else{
            if(opener&&index>=plan_->opener.size()){opener=false;index=0;}
            if(!opener&&index>=plan_->actions.size()){
                if(!plan_->loop){phase_=chiyo_team_auto::Phase::Done;return;}
                index=0;
            }
        }
        state_={};auto& s=state_;s.index=index;s.rep=rep;s.opener=opener;
        s.action=rep>1?std::move(old.action):Actions(opener)[index];
        s.owner=s.action.hero;s.entered=s.readyAt=now;
        if(preserve){
            s.control=old.control&&old.owner==s.owner;
            if(rep>1&&old.pending){s.previousId=old.pending->confirmedId;s.previousStart=old.pending->started.value_or(0);}
            s.mapleR=rep>1&&old.mapleR;
        }
    }
    void Begin(const Frame& f,Port& port,bool loop){
        phase_=chiyo_team_auto::Phase::Running;manual_=false;manualIdle_.reset();
        observed_=f.hero;switchTarget_=switchFrom_=0;
        target_=f.target;lightTarget_=resumeLoop_=false;idle_={};breaks_={};bar_={};
        bool opener=!loop&&!plan_->opener.empty();std::size_t index{};
        if(!f.boss&&(!f.wp||*f.wp<=0)&&plan_->options.skipOpenerOnNoBreak)opener=false;
        if(!loop&&(f.boss||f.wp.value_or(0)>0)&&!f.abyss&&plan_->options.skipOpenerOnLowHp&&f.hp&&*f.hp>0){const auto bar=f.maxHp.value_or(0),total=f.totalMaxHp.value_or(0),remaining=f.totalHp.value_or(0);const bool multiple=f.hpCount.value_or(0)>1||f.hpIndex.value_or(0)>0||(bar>0&&std::max(total,remaining)>bar)||(total<=0&&f.hpCount.value_or(0)<=0&&f.preBreak.value_or(0)>0);
            if(!multiple){const auto carry=plan_->roster.front();auto atk=port.Hero(carry).storeAtk;if(!atk)atk=port.Hero(f.hero).storeAtk;if(atk&&std::max({*f.hp,bar,total,remaining})<std::min(900000.f,200.f**atk)){for(std::size_t i=0;i<plan_->actions.size();++i)if(plan_->actions[i].hero==carry){opener=false;lightTarget_=true;index=i;break;}}}}
        Select(index,1,opener,f.now,false);Event("Started the matching formation plan");
    }
    void Finish(double now,Port& port,const Frame& f,bool skip,std::string_view reason){const auto& old=state_;bool maple=old.action.skillId==19900813&&!skip&&old.pending&&old.pending->started;
        if(!skip&&old.action.skillId==19900812&&old.rep<old.action.repeat&&!old.mapleR){const auto h=port.Hero(old.action.hero);const auto sk=port.Skill(old.action.hero,"Skill2");if((!h.buffs||Stacks(*h.buffs,199008300)<=0)&&sk.charges<=0)skip=true;}
        if(!skip&&old.rep<old.action.repeat)Select(old.index,old.rep+1,old.opener,now,true);else Select(old.index+1,1,old.opener,now,true);
        if(maple&&phase_==chiyo_team_auto::Phase::Running&&state_.action.skillId==19900812)state_.mapleR=true;Event(reason);(void)f;
    }
    void Failed(const Frame& f,Port& port,std::string_view why){auto& s=state_;const auto& a=s.action;
        if(a.quickCharge&&plan_->options.coopLock&&f.coopLocked){Finish(f.now,port,f,true,why);return;}
        if(a.quickCharge||a.commitFrame>=0){if(s.chargeRetries>=2){Finish(f.now,port,f,true,why);return;}++s.chargeRetries;s.pending.reset();s.waitIdle=f.now;Event(why);return;}
        if(f.currentSkill<=0&&s.pending&&!s.pending->started&&f.now-s.pending->sent>=.35){
            idle_.failures=idle_.hp==f.hp?idle_.failures+1:1;
            idle_.hp=f.hp;
            if(idle_.failures>=(breaks_.Active()?3:6)&&!idle_.paused){
                idle_.paused=f.now;idle_.wp=f.wp;idle_.sp=port.Energy(f.hero);idle_.hero=f.hero;
            }
        }
        if(s.pending&&s.pending->repeatCast&&!s.retryId){s.retryId=s.pending->id;s.pending.reset();Event(why);return;}
        if(a.directSkill&&!a.requireExactSkillId&&!s.fallbackId){const auto id=port.Skill(a.hero,"Skill1").id;if(id>0&&id!=a.skillId){s.fallbackId=id;s.pending.reset();Event(why);return;}}
        Finish(f.now,port,f,true,why);
    }
    static bool PetStarted(const Pending& p,const SkillState& skill) {
        return skill.id==p.id&&(skill.inCD==true||
            (p.petCooldown&&skill.coolTime&&*skill.coolTime>=0&&std::abs(*skill.coolTime-*p.petCooldown)>.01));
    }
    static std::optional<float> Fire(Port& port) {
        const auto h=port.Hero(104001);
        return h.buffs?std::optional<float>{Stacks(*h.buffs,104001132)}:std::nullopt;
    }
    struct Next {std::size_t index;int rep;};
    std::optional<Next> NextAttack(Port& port)const{
        const auto& s=state_;
        const auto& a=s.action;
        if(a.slot=="Attack"&&s.rep<a.repeat)return Next{s.index,s.rep+1};
        if(a.slot!="Skill2"||s.rep!=a.repeat)return {};
        auto i=s.index+1;
        const auto& list=Actions(s.opener);
        if(i>=list.size())return {};
        const auto& after=list[i];
        if(after.hero==104001&&after.slot=="UltraSkill"&&after.when.spMin&&
           port.Energy(104001).value_or(0)<*after.when.spMin)++i;
        if(i>=list.size())return {};
        const auto& next=list[i];
        if(next.hero!=104001||next.slot!="Attack"||next.conditional||next.directSkill||next.requireExactSkillId)return {};
        return Next{i,1};
    }
    bool TryEvade(const Frame& f,const Settings& cfg,Port& port,const Timeline& t){
        auto& s=state_;
        const auto& a=s.action;
        auto& pending=*s.pending;
        if(pending.triedEvade||f.sub!=0||f.frame<0||a.directSkill||a.requireExactSkillId)return false;
        const bool skill=f.currentSkill==10400112&&a.slot=="Skill2";
        if(skill){
            if(f.frame<25)return false;
        }else{
            if(a.slot!="Attack"||(f.currentSkill!=10400101&&f.currentSkill!=10400102))return false;
            if(t.interrupt<0||t.last<0||!t.continuous||
               f.frame<std::max({t.interrupt,t.release,t.last+1})||t.continuous->from-f.frame<=4)return false;
        }
        if((plan_->options.coopLock&&f.coopLocked)||f.distance>std::min(8.f,cfg.triggerRange)||!NextAttack(port)){
            pending.triedEvade=true;return false;
        }
        if(!f.QueueReady()&&(skill||!t.continuous||f.nextId!=t.continuous->id||f.nextIndex!=t.continuous->index))return false;
        if(skill&&(!pending.beforeFire||(*pending.beforeFire<6&&Fire(port).value_or(0)<=*pending.beforeFire)))return false;
        pending.triedEvade=true;
        const auto back=port.Skill(104001,"EvadeBack");
        if(back.id!=10400124||back.charges<=0||back.release!=true||back.ready==false||
           (!back.ready&&(back.cdReady!=true||back.inCD!=false))||port.Skill(104001,"EvadeAttack").id!=10400115)return false;
        if(!port.Cast(back.id,0))return false;
        pending.dodge=Dodge{f.now};return true;
    }
    bool FollowEvade(const Frame& f,const Settings& cfg,Port& port,Pending& pending){
        auto& dodge=*pending.dodge;
        const double elapsed=f.now-dodge.sent;
        if(!dodge.ticks&&f.currentSkill!=10400124)
            return (f.currentSkill==pending.confirmedId||f.currentSkill<=0)&&elapsed<.25;
        if(f.currentSkill==10400115)return elapsed<.85;
        if(f.currentSkill!=10400124||elapsed>=.65)return false;
        if(dodge.ticks>=3&&!dodge.asked&&!(plan_->options.coopLock&&f.coopLocked)&&
           f.distance<=std::min(8.f,cfg.triggerRange)&&f.QueueReady()&&port.Skill(104001,"EvadeAttack").id==10400115){
            dodge.asked=true;
            port.Cast(10400115,0);
        }
        ++dodge.ticks;return true;
    }
    void Wait(const Frame& f,const Settings& cfg,Port& port,float range){auto& s=state_;auto& a=s.action;auto& p=*s.pending;const auto cur=f.currentSkill;
        if(a.slot=="Q"&&a.wait=="pet"){
            if(!p.started&&(cur==p.id||PetStarted(p,port.Skill(a.hero,"Q")))){
                port.confirmed.rotation=true;
                p.started=f.now;idle_={};
            }
            if(p.started&&f.now-*p.started>=4./60)Finish(f.now,port,f,false,"Pet skill confirmed");
            else if(!p.started&&f.now-p.sent>=.25)Finish(f.now,port,f,false,"Pet skill was not confirmed");
            return;
        }
        if(!p.started){
            const bool exact=a.requireExactSkillId&&a.skillId>0;
            bool confirmed=(a.skillId>0&&cur==a.skillId&&(!p.fallback||exact))||
                (!exact&&cur==p.id)||(a.confirmSkillId>0&&cur==a.confirmSkillId);
            if(!exact&&a.slot=="Attack"&&cur>0&&cur/100==a.hero)confirmed=confirmed||cur%100<=9||(cur%100>=40&&cur%100<=49);
            if(!exact&&p.repeatCast&&cur/1000==a.hero&&cur%1000<100)confirmed=true;
            if(p.previous>0&&p.previous==cur&&confirmed){confirmed=(cur!=a.confirmSkillId&&f.sub>=0&&f.sub!=p.previousSub)||(f.frame>=0&&p.previousFrame>=0&&f.frame<p.previousFrame);}else if(p.previous!=cur)p.previous=0;
            if(!confirmed){if(f.now-p.sent>=((p.direct||p.repeatCast)?.35:.65)){Failed(f,port,"Skill did not start before the confirmation deadline");return;}
                if(f.distance<=range&&!a.quickCharge&&a.commitFrame<0)Retry(f,port);return;}
            idle_={};p.confirmedId=cur;p.started=f.now;
            port.confirmed.rotation=true;
        }
        const auto elapsed=f.now-*p.started;
        if(a.quickCharge&&plan_->options.coopLock&&f.coopLocked){if(cur!=p.confirmedId){if(cur!=a.confirmSkillId){Finish(f.now,port,f,false,"Co-op tap ended");return;}p.confirmedId=cur;}if(elapsed>=std::min(2.2,(a.timeout>0?a.timeout:6)*.8))Finish(f.now,port,f,false,"Co-op tap duration completed");return;}
        if(a.quickCharge&&f.distance<=range&&!p.assisted&&cur==p.id&&f.sub==p.index){p.assisted=true;port.AdvanceCharge(a);}
        if(a.confirmSkillId>0&&cur==a.confirmSkillId&&p.confirmedId!=cur){p.confirmedId=cur;p.timeline.reset();}
        if(a.commitFrame>=0){const auto target=a.confirmSkillId>0?a.confirmSkillId:p.confirmedId;if(cur==target){if(f.frame>=a.commitFrame)p.committed=true;}else if(!p.committed&&(cur!=p.id||p.confirmedId==target)){Failed(f,port,"Skill was interrupted before its commit frame");return;}if(p.committed&&elapsed>=a.holdMs/1000)Finish(f.now,port,f,false,"Commit frame confirmed");return;}
        if(a.quickCharge&&a.confirmSkillId>0&&p.confirmedId!=a.confirmSkillId){if(cur!=p.id)Failed(f,port,"Charge was interrupted");return;}
        if(a.slot=="Skill1"&&p.beforeFire&&*p.beforeFire<6&&a.wait=="cast"){
            const auto fire=Fire(port);
            if(fire&&*fire>*p.beforeFire){Finish(f.now,port,f,false,"Ghost fire gained");return;}
            if(cur==p.confirmedId){
                if(!p.timeline||p.sub!=f.sub){p.sub=f.sub;p.timeline=port.Timing(cur,f.sub);}
                if((p.timeline->last>=0&&f.frame>=p.timeline->last)||elapsed>=2.2)
                    Finish(f.now,port,f,false,"Heavy attack completed");
                return;
            }
            if(elapsed<.4||(cur>0&&(cur%100==14||cur%100==24))){
                if(fire&&!s.fireRetry){s.fireRetry=true;s.pending.reset();return;}
                Finish(f.now,port,f,true,"Heavy attack was interrupted");return;
            }
        }
        if(elapsed<a.holdMs/1000)return;
        if(a.wait=="cast"){Finish(f.now,port,f,false,"Skill start confirmed");return;}
        if(p.dodge){
            if(FollowEvade(f,cfg,port,p))return;
            p.dodge.reset();
        }
        if(cur!=p.confirmedId){
            // A queued normal may already have begun during the preceding skill.
            if(a.hero==104001&&cur>=10400101&&cur<=10400105){
                if(const auto next=NextAttack(port)){
                    Select(next->index,next->rep,s.opener,f.now,true);
                    auto& chain=state_.pending.emplace();
                    chain.confirmedId=chain.id=cur;chain.started=chain.sent=chain.lastTry=f.now;
                    return;
                }
            }
            Finish(f.now,port,f,false,"Skill ended");return;
        }
        if(!p.timeline||p.sub!=f.sub){p.sub=f.sub;p.timeline=port.Timing(cur,f.sub);}const auto& t=*p.timeline;const int last=std::max(0,t.last),at=f.frame;bool done{};
        if(a.hero==104001&&(a.slot=="Attack"||a.slot=="Skill2")&&TryEvade(f,cfg,port,t))return;
        if(a.wait=="lastHit"||a.wait=="interrupt"){const auto [cap,goal]=Window(a,t);done=elapsed>=cap||(goal&&at>=*goal);}
        else if(a.slot=="UltraSkill")done=elapsed>=EndCap(t)||(t.last>=0&&at>=std::max(last+2,t.interrupt));
        else if(p.repeatCast&&a.wait!="end"&&a.wait!="continuous")done=at>=30||elapsed>=2;
        else if(a.wait=="full")done=elapsed>=2.6||(elapsed>=1.55&&at>=std::max(90,last+2));
        else if(a.wait=="continuous"||(a.wait=="end"&&a.slot=="Attack"&&s.rep<a.repeat&&t.continuous)){const auto guard=BridgeFrame(t);done=guard?at>=*guard:at>=30||elapsed>=.85;}
        else if(a.wait=="end")done=elapsed>=NormalCap(a,t)&&(t.last<0||at<0||at>t.last);
        else if(a.wait=="pet")done=elapsed>=4./60;
        else done=elapsed>=2.2||at>=(t.last>=0?std::max(10,last+2):30);
        if(done)Finish(f.now,port,f,false,"Skill timeline completed");
    }
    void Retry(const Frame& f,Port& port){auto& s=state_;const auto& a=s.action;auto& p=*s.pending;if(idle_.paused||(a.slot=="Attack"&&(f.currentSkill==a.hero*100+14||f.currentSkill==a.hero*100+24)))return;
        if(!RetrySlot(a.slot)||f.currentSkill==p.id||p.retries>=4||f.now-p.lastTry<.12||!QueueReady(f))return;
        const auto sk=port.Skill(a.hero,a.slot);if(sk.ready==false||sk.Cooling()||(a.slot=="UltraSkill"&&sk.ready!=true))return;
        if(Ruby(a)){if(f.currentSkill>0||sk.release==false||sk.id<10300201||sk.id>10300204)return;if(sk.id!=p.id&&!p.restarted){p.id=sk.id;p.index=0;}else if(!p.restarted){p.id=a.skillId;p.index=0;p.restarted=true;}else return;p.previous=0;}
        if(a.slot=="UltraSkill"){const auto h=port.Hero(a.hero);if(h.sp&&*h.sp<99.5)return;}
        p.lastTry=f.now;++p.retries;port.Cast(p.id,p.index);
    }
    bool Joint(const Frame& f,const Settings& cfg,Port& port){auto& s=state_;
        if(!f.breakCombine){jointTarget_=0;jointTries_=0;jointAt_=0;}
        if((plan_->options.coopLock&&f.coopLocked)||bar_.Broken()||
           (breaks_.Active()&&!breaks_.AllowsFinisher(*plan_->adaptive)))return false;
        if(s.pending&&!s.pending->started&&Ruby(s.action))return false;
        if(!f.breakCombine||!plan_->options.autoBreakFinisher||f.distance>cfg.triggerRange||!QueueReady(f)||jointTarget_==f.target||f.now<jointAt_)return false;
        const auto ult=port.Skill(f.hero,"UltraSkill").id;if((s.pending&&(s.action.slot=="UltraSkill"||s.pending->id==ult))||(ult>0&&f.currentSkill==ult))return false;
        if(s.action.slot=="PlayerJointStrikeSkill")return false;
        // The game's joint-strike input targets the pet. It need not start a
        // hero skill, so accepting that input never pauses the hero timeline.
        ++jointTries_;jointAt_=f.now+.55;if(jointTries_==1)s.readyAt=std::max(s.readyAt,f.now+.65);
        port.Finisher();if(jointTries_>=3)jointTarget_=f.target;return false;
    }
};
} // namespace chiyo_team_auto
