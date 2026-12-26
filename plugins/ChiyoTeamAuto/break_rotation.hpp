// SPDX-License-Identifier: AGPL-3.0-only
// Native implementation of qingsiweisan's #331 adaptive sequences.
#pragma once
#include "plan.hpp"

namespace chiyo_team_auto {

enum class BreakStage { None, Opener, Build, Hold, Commit, Push, Burst };

// A break signal can precede the final damage packet. A rising bar is still
// broken until it has refilled or the target takes fresh weakness damage.
class WeaknessBar {
public:
    void Observe(double now,std::optional<float> value,bool pulse) {
        const bool valid=value && std::isfinite(*value) && *value>=0;
        if(valid)peak=std::max(peak,*value);
        const bool signal=pulse||(valid&&*value==0);
        if(recovering){
            if(valid){
                if(falling&&*value<=high){
                    high=*value;
                    falling=high>0;
                }else{
                    falling=false;
                    high=std::max(high,*value);
                }
            }
            if(now-start>=20||(valid&&(*value>=peak*.995||*value<high-250)))recovering=false;
        }else if(peak>0&&signal&&!wasBroken){
            recovering=true;
            start=now;
            high=valid?*value:0;
            falling=high>0;
        }
        wasBroken=signal;
    }
    bool Broken() const {return wasBroken||recovering;}
    float Peak() const {return peak;}
private:
    float peak{},high{};
    bool recovering{},falling{},wasBroken{};
    double start{};
};

class BreakRotation {
public:
    BreakStage Stage() const {return stage;}
    bool Active() const {return stage!=BreakStage::None;}
    const std::vector<Action>& Steps(const BreakPlan& p) const {
        switch(stage){
        case BreakStage::Opener:return p.opener;
        case BreakStage::Build:return p.build;
        case BreakStage::Hold:return p.hold;
        case BreakStage::Commit:return p.commit;
        case BreakStage::Push:return p.commitBreak;
        case BreakStage::Burst:return p.burst;
        default:throw std::logic_error("No active break sequence");
        }
    }
    bool AllowsFinisher(const BreakPlan& p) const {
        return stage==BreakStage::Push||(stage==BreakStage::Commit&&p.commitBreak.empty());
    }
    void Wrap(const BreakPlan& p,bool broken,double now) {
        if(stage==BreakStage::Opener){
            stage=broken?BreakStage::Burst:p.commitBreak.empty()?BreakStage::Commit:BreakStage::Push;
            entered=now;
        }else if(stage==BreakStage::Commit&&!p.commitBreak.empty()){
            // Direct breaking shares the commit deadline.
            stage=BreakStage::Push;
        }
    }
    template<class Energy>
    bool Update(const BreakPlan& p,const WeaknessBar& bar,double now,bool opening,
                std::optional<float> wp,float preBreak,std::optional<double> hpRatio,Energy&& energy) {
        const auto begin=[&](BreakStage next){
            if(stage==next)return false;
            stage=next;
            entered=now;
            return true;
        };
        if(!wp||!std::isfinite(*wp)||*wp<0||bar.Peak()<=0)return begin(BreakStage::None);
        if(!Active()&&opening){
            if(p.opener.empty())return false;
            return begin(bar.Broken()?BreakStage::Burst:BreakStage::Opener);
        }
        if(bar.Broken())return begin(BreakStage::Burst);
        if(stage==BreakStage::Opener)return false;
        if(stage==BreakStage::Burst)return begin(BreakStage::Build);
        const double elapsed=now-entered;
        if(stage==BreakStage::Commit||stage==BreakStage::Push)
            return elapsed>=p.maxCommit&&begin(BreakStage::Build);

        const double hold=std::max({p.holdWp,preBreak>0?preBreak+p.preBreakBuffer:0.,bar.Peak()*p.holdRatio});
        if(stage==BreakStage::Hold&&hold>0&&*wp>hold*1.15)return begin(BreakStage::Build);
        if(stage!=BreakStage::Hold&&(hold<=0||*wp>hold))return begin(BreakStage::Build);
        if(p.executeRatio>0&&hpRatio&&*hpRatio<=p.executeRatio)return begin(BreakStage::Commit);
        const bool ready=std::all_of(p.readySp.begin(),p.readySp.end(),[&](const auto& row){
            return energy(row.first).value_or(0)>=row.second;
        });
        if(ready)return begin(BreakStage::Commit);
        if(stage!=BreakStage::Hold)return begin(BreakStage::Hold);
        if(elapsed>=p.maxHold)return begin(BreakStage::Commit);
        const double floor=std::max(p.commitFloorWp,bar.Peak()*p.commitFloorRatio);
        if(floor>0&&*wp<=floor){
            const auto min=p.carrySp.value_or(p.readySp.contains(p.carry)?p.readySp.at(p.carry):95.);
            if(!p.carry||energy(p.carry).value_or(0)>=min)return begin(BreakStage::Commit);
        }
        return false;
    }
private:
    BreakStage stage{};
    double entered{};
};

} // namespace chiyo_team_auto
