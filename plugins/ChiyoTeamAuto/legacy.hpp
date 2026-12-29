// SPDX-License-Identifier: AGPL-3.0-only
// Included after the primitive Game port declarations in rotation.hpp.
#pragma once
namespace chiyo_team_auto {
class LegacyRunner {
public:
    void Reset(){*this={};}
    Phase Stage()const noexcept{return phase_;}
    std::size_t Step()const noexcept{return step_;}
    void Tick(const LegacyPlan& plan,const Frame& f,const Settings& settings,Port& port){
        const auto& o=plan.options;const auto& l=o.location;
        port.SetCoopLock(l.coopLock);
        if(!l.Allows(f.abyss,f.dungeon,f.mapId)||!f.entity||f.kiboBattle||!f.playerHp||*f.playerHp<=0||((settings.bossOnly||l.bossOnly)&&!f.boss)){Reset();return;}
        const bool noBattle=(!f.battle&&!f.boss)||!f.targetValid;
        if(noBattle){if(phase_!=Phase::Idle&&f.dungeon){if(!gap_)gap_=f.now;if(f.now-*gap_<2.5)return;}Reset();return;}gap_.reset();
        if(phase_==Phase::Done)return;
        if(phase_==Phase::Idle){if(f.distance>settings.triggerRange)return;phase_=Phase::Running;Enter(0,f.now);maxWp_=f.wp;target_=f.target;}
        if(f.target!=target_&&target_)return;
        const bool burst=step_==plan.burstStep;
        const bool finisher=step_==plan.finisherStep;
        const int hero=burst?104001:HeroId(plan.roles[step_]);
        if(control_&&f.hero!=hero){phase_=Phase::Done;return;}
        if(!f.breakCombine){jointTries_=0;jointTarget_=0;jointAt_=0;}
        else if((!control_||f.hero==hero)&&(!burst||f.hero==104001)&&l.autoBreakFinisher&&!(l.coopLock&&f.coopLocked)&&f.distance<=settings.triggerRange&&Queue(f)&&jointTarget_!=f.target&&f.now>=jointAt_){
            const auto ult=port.Skill(f.hero,"UltraSkill").id;
            if((ult<=0||f.currentSkill!=ult)&&(!pending_||pending_->action!='R')){++jointTries_;jointAt_=f.now+.55;if(jointTries_==1)readyAt_=std::max(readyAt_,f.now+.65);port.Finisher();if(jointTries_>=3)jointTarget_=f.target;}
        }
        if(f.now<readyAt_||!std::isfinite(f.distance))return;
        if(f.hero!=hero){if(!Queue(f)||f.now<retryAt_)return;++attempts_;if(!firstSwitch_)firstSwitch_=f.now;const bool force=!(l.coopLock&&f.coopLocked)&&!forced_&&attempts_>=4&&f.currentSkill!=11200110&&(f.currentSkill<=0||f.now-*firstSwitch_>=1.2);forced_=forced_||force;retryAt_=f.now+.2;port.Switch(hero,force);return;}
        control_=true;
        if(burst){Burst(plan,f,settings,port);return;}
        if(finishAt_&&(Broken(f)||f.now-*finishAt_>=o.finisherTimeout)){Enter(step_+1,f.now);return;}
        if(!finishAt_&&f.now-entered_>=9){if(f.currentSkill==11200110)phase_=Phase::Done;else Enter(step_+1,f.now);return;}
        char action=index_<plan.plan[step_].size()?plan.plan[step_][index_]:'\0';
        if(finisher&&!action&&o.maxExtraActions>0){
            if(!pending_&&!Remaining(f)){Enter(step_+1,f.now);return;}
            if(pending_)action=pending_->action;
            else {
                if(committed_&&f.now-*committed_<1.25)return;
                if(zBefore_){if(f.wp&&*f.wp<*zBefore_)stalls_=0;else ++stalls_;zBefore_.reset();if(stalls_>=2){Enter(step_+1,f.now);return;}}
                if(extra_>=o.maxExtraActions){Enter(step_+1,f.now);return;}
                if(!Queue(f)||(f.currentSkill>0&&f.currentSkill!=11200141&&!(woveE_&&f.currentSkill==11200112)))return;
                const auto e=port.Skill(hero,"Skill2");action=!woveE_&&!retryZ_&&Ready(e)&&e.id==11200112?'E':'Z';
            }
        }
        if(!action){Enter(step_+1,f.now);return;}
        const auto h=port.Hero(hero);const auto fire=Fire(h);
        if(action=='Z'&&((hero==108002&&!o.luluChargeZ.value_or(settings.luluChargeZ))||(hero==104001&&(!fire||*fire>=6)&&!pending_))){Advance(f.now);return;}
        if(pending_){auto& p=*pending_;
            if(p.maid){
                if(p.previousFrame>=0&&f.currentSkill==11200141&&f.frame>=p.previousFrame&&f.now-p.sent<.65)return;
                if(f.currentSkill==11200141){if(!p.started)p.started=f.now;if(f.frame>=4||f.now-*p.started>=.1){committed_=p.started;retries_=0;if(finishAt_){++extra_;zBefore_=p.beforeWp;woveE_=false;}if(index_+1<plan.plan[step_].size()){Advance(f.now);return;}if(!finisher||!Remaining(f)||o.maxExtraActions==0||(f.wp&&*f.wp<=o.lethalBreakWp)){Enter(step_+1,f.now);return;}if(!finishAt_)finishAt_=f.now;Advance(f.now);return;}return;}
                if(f.currentSkill==11200110){if(!(l.coopLock&&f.coopLocked)&&!p.assisted){p.assisted=true;Action a;a.hero=112001;a.skillId=11200110;a.skillIndex=1;a.confirmSkillId=11200141;a.commitFrame=4;a.quickCharge=true;port.AdvanceCharge(a);}p.started=f.now;return;}
                if(p.started||f.currentSkill==11200114||f.currentSkill==11200115||f.now-p.sent>=.65){pending_.reset();if(retries_>=2){if(finishAt_)Enter(step_+1,f.now);else Advance(f.now);return;}++retries_;retryZ_=true;}return;
            }
            if(!p.started){
                if(f.currentSkill==p.id){
                    p.started=f.now;
                    if(p.id>0){
                        port.confirmed.rotation=true;
                        if(hero==108002&&action=='Z')port.confirmed.luluCharge=true;
                    }
                }else if(f.now-p.sent>=(action=='Q'?.25:.65)){Advance(f.now);return;}else return;
            }
            const double frames=(f.now-*p.started)*60;
            if(hero!=104001&&(action=='E'||action=='R')){if(f.currentSkill!=p.id){Advance(f.now);return;}const auto t=port.Timing(p.id,f.sub);if((f.frame>=0?f.frame:frames)>=std::max(action=='E'?45:180,t.last>=0?t.last+1:0))Advance(f.now);return;}
            const bool gained=fire&&p.fire&&*fire>*p.fire;int guard=action=='Z'?45:4;if(hero==104001)guard=gained?(action=='Z'?18:6):(action=='E'?25:45);
            if(action=='Z'&&f.currentSkill==p.id&&f.sub==0&&frames<45)return;
            if(frames>=guard)Advance(f.now);return;
        }
        if(retryZ_&&f.currentSkill>0&&!(finishAt_&&f.currentSkill==11200141))return;
        if(!Queue(f))return;
        const std::string_view slot=action=='E'?"Skill2":action=='Z'?"Skill1":action=='R'?"UltraSkill":"Q";
        auto skill=port.Skill(hero,slot);
        if(finisher&&action=='E'&&!Ready(skill)){if(!waitE_)waitE_=f.now;if(f.now-*waitE_<1.5)return;}
        if(!Ready(skill)){if(finishAt_&&!retryZ_)Enter(step_+1,f.now);else if(!retryZ_||f.now-entered_>=8)Advance(f.now);return;}
        if(action=='R'&&skill.release!=true&&h.sp&&*h.sp<99.5){Advance(f.now);return;}
        if(action=='Q'&&f.currentSkill>0){if(!waitQ_)waitQ_=f.now;if(f.now-*waitQ_<.3)return;}
        Pending p;p.id=skill.id;p.sent=f.now;p.fire=fire;p.action=action;p.maid=hero==112001&&action=='Z';p.beforeWp=f.wp;
        if(p.maid){p.id=11200110;retryZ_=false;if(f.currentSkill==11200141)p.previousFrame=f.frame;}
        if(finishAt_&&action=='E'){woveE_=true;++extra_;}
        pending_=p;const bool ok=action=='Q'?port.Pet():port.Cast(p.id,p.maid?1:0);if(action=='Q'&&ok){Advance(f.now);return;}if(!ok){pending_.reset();if(p.maid){retryZ_=true;++retries_;}else Advance(f.now);}
    }
    void Fault()noexcept{phase_=Phase::Done;pending_.reset();}
private:
    struct Pending {int id{},previousFrame{-1};double sent{};char action{};bool maid{},assisted{};std::optional<double> started;std::optional<float> fire,beforeWp;};
    Phase phase_{};std::size_t step_{},index_{};double entered_{},readyAt_{},retryAt_{},attackAt_{},skillAt_{},startAt_{};bool control_{},forced_{},retryZ_{},woveE_{},sawBreak_{},ultimate_{},refill_{},finalA3_{};int attempts_{},retries_{},extra_{},stalls_{},lastCur_{},bridgeSub_{-1};bool bridgeSent_{};std::uint64_t target_{};std::optional<double> firstSwitch_,finishAt_,committed_,waitE_,waitQ_,gap_,idleSince_,regenStable_;std::optional<float> maxWp_,minWp_,lastWp_,zBefore_;std::optional<Pending> pending_;
    static int HeroId(int role){return role==1?112001:role==2?108002:104001;}
    static bool Queue(const Frame& f){return f.QueueReady();}
    static bool Ready(const SkillState& s){return s.id>0&&s.ready!=false&&!s.Cooling();}
    static bool Broken(const Frame& f){return f.broken==true||(f.wp&&*f.wp<=0);}
    bool Remaining(const Frame& f)const{return f.target==target_&&f.wp&&*f.wp>0&&f.broken!=true;}
    static std::optional<float> Fire(const HeroState& h){if(!h.buffs)return {};const auto i=h.buffs->find(104001132);if(i==h.buffs->end())return 0.f;if(i->second<0||i->second>6||std::floor(i->second)!=i->second)return {};return i->second;}
    void Enter(std::size_t step,double now){step_=step;index_=0;entered_=readyAt_=now;pending_.reset();control_=forced_=retryZ_=woveE_=petDone_=false;attempts_=retries_=extra_=stalls_=0;firstSwitch_.reset();finishAt_.reset();committed_.reset();waitE_.reset();waitQ_.reset();zBefore_.reset();idleSince_.reset();regenStable_.reset();sawBreak_=ultimate_=refill_=finalA3_=false;minWp_.reset();lastWp_.reset();pet_.reset();bridgeSent_=false;lastCur_=0;bridgeSub_=-1;}
    void Advance(double now){++index_;pending_.reset();readyAt_=now;waitQ_.reset();waitE_.reset();}
    void Burst(const LegacyPlan& p,const Frame& f,const Settings& cfg,Port& port){
        const auto fire=Fire(port.Hero(104001));const auto cur=f.currentSkill;
        if(Broken(f))sawBreak_=true;
        if(f.wp&&*f.wp>=0&&std::isfinite(*f.wp)){minWp_=std::min(minWp_.value_or(*f.wp),*f.wp);if(*f.wp-*minWp_>1000)sawBreak_=true;}
        if(f.wp){if(!maxWp_||*f.wp>*maxWp_)maxWp_=f.wp;if(lastWp_&&*f.wp>*lastWp_+1)regenStable_.reset();else if(!regenStable_)regenStable_=f.now;lastWp_=f.wp;}
        if(cur==10400113||cur==1040010113)ultimate_=true;if(ultimate_&&cur==10400112)refill_=true;if(refill_&&cur==10400103&&fire==0)finalA3_=true;if(fire&&*fire>0)finalA3_=false;
        const bool safe=Queue(f)&&(cur<=0||(cur==10400101&&fire==0));
        if(!Broken(f)){
            if(Remaining(f)&&sawBreak_&&fire==0&&(finalA3_||port.Skill(104001,"Skill2").Cooling())){const bool full=maxWp_&&f.wp&&*f.wp>=*maxWp_-1;const bool stable=regenStable_&&f.now-*regenStable_>=.45;if(safe&&(full||stable))Enter(0,f.now);return;}
            if(safe&&f.now-entered_>=24&&(!sawBreak_||!Remaining(f))){Enter(0,f.now);return;}
        }
        if(cur<=0){if(!idleSince_)idleSince_=f.now;}else idleSince_.reset();
        if(cur!=lastCur_||f.sub!=bridgeSub_){bridgeSent_=false;lastCur_=cur;bridgeSub_=f.sub;}
        if(!cfg.autoBurstAttack||f.distance>cfg.triggerRange||!Queue(f))return;
        if(p.options.chiyoBurstQ&&BurstPet(f,port))return;
        const auto refill=[&](bool idle){if(f.now<skillAt_)return;auto sk=port.Skill(104001,"Skill2");if(!Ready(sk)||sk.id!=10400112){if(!idle||!Broken(f))return;sk=port.Skill(104001,"Skill1");if(!Ready(sk)||sk.id!=10400110)return;}skillAt_=f.now+.45;port.Cast(sk.id,0);};
        if(cur<=0){if(fire==0){if(idleSince_&&f.now-*idleSince_>=.08)refill(true);return;}if(!fire||f.now<startAt_||(startAt_&&idleSince_&&f.now-*idleSince_<.12)||!Ready(port.Skill(104001,"Attack")))return;startAt_=f.now+.25;port.Cast(10400101,0);return;}
        if((cur!=10400101&&cur!=10400102&&cur!=10400103)||bridgeSent_||f.now<attackAt_)return;
        const auto t=port.Timing(cur,f.sub);if(!t.continuous||f.frame<t.continuous->from||f.sub<0)return;const auto b=*t.continuous;
        const bool valid=(cur==10400101&&b.id==10400102)||(cur==10400102&&b.id==10400103)||(cur==10400103&&(b.id==10400104||(b.id==10400103&&b.index!=f.sub)));
        if(!valid||b.index<0)return;if(b.id==10400104&&fire==0){refill(false);return;}bridgeSent_=true;attackAt_=f.now+.1;port.Cast(b.id,b.index);
    }
    struct PetRequest {int id{};double sent{};std::optional<double> cooldown,started;};
    std::optional<PetRequest> pet_;
    bool BurstPet(const Frame& f,Port& port) {
        if(petDone_)return false;
        if(!pet_) {
            if(f.currentSkill>0||!Queue(f))return true;
            const auto skill=port.Skill(104001,"Q");
            petDone_=true;
            if(!Ready(skill)||!port.Pet())return false;
            petDone_=false;pet_=PetRequest{skill.id,f.now,skill.coolTime,{}};
            return true;
        }
        auto& request=*pet_;
        if(!request.started) {
            const auto skill=port.Skill(104001,"Q");
            if(f.currentSkill==request.id||skill.Cooling()||
               (skill.coolTime&&request.cooldown&&*skill.coolTime>=0&&std::abs(*skill.coolTime-*request.cooldown)>.01)){
                request.started=f.now;
                port.confirmed.rotation=port.confirmed.burstPet=true;
            }
            else if(f.now-request.sent<.25)return true;
        }
        if(request.started&&f.now-*request.started<4./60)return true;
        petDone_=true;pet_.reset();return false;
    }
    bool petDone_{};
    std::uint64_t jointTarget_{};int jointTries_{};double jointAt_{};
};
} // namespace chiyo_team_auto
