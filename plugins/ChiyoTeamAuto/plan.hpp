// SPDX-License-Identifier: AGPL-3.0-only
// Native adaptation of ChiyoTeamAuto #302 and #331 plan contracts.
#pragma once
#include <nlohmann/json.hpp>
#include <algorithm>
#include <cmath>
#include <climits>
#include <map>
#include <memory>
#include <optional>
#include <set>
#include <stdexcept>
#include <string>
#include <vector>

namespace chiyo_team_auto {
using Json = nlohmann::json;
struct Condition {
    std::optional<int> gradeMin,gradeMax,buff,noBuff,buffMax,buffStacksMin,buffStacksMax,targetBuff,targetBuffStacksMin,targetBuffStacksMax;
    std::optional<double> spMin,wpMax,wpRatioMin;
    std::optional<bool> bossBroken,bossNotBroken;
    std::map<int,int> marksMin;
};
struct Action {
    int hero{},skillId{},skillIndex{},confirmSkillId{},commitFrame{-1},repeat{1};
    double holdMs{},timeout{};
    std::string code,slot,wait{"timeline"};
    bool quickCharge{},independentRepeat{},directSkill{},requireExactSkillId{},intentionalCancel{},breakRole{},conditional{};
    Condition when;
    std::shared_ptr<const Action> fallback;
};
struct PlanOptions {
    double stepTimeout{7},switchForceAfter{1.2};
    bool coopLock{true},skipOpenerOnLowHp{true},skipOpenerOnNoBreak{true},autoBreakFinisher{true},bossOnly{},abyssOnly{},dungeonOnly{true};
    std::vector<int> mapIds;
    bool Allows(bool abyss, bool dungeon, int map) const {
        return (abyssOnly ? abyss : !dungeonOnly || dungeon) &&
            (mapIds.empty() || std::find(mapIds.begin(),mapIds.end(),map)!=mapIds.end());
    }
};
struct BreakPlan {
    double holdWp{},holdRatio{},preBreakBuffer{},commitFloorWp{},commitFloorRatio{};
    double maxHold{28},maxCommit{25},executeRatio{.12};
    int carry{};
    std::optional<double> carrySp;
    std::map<int,double> readySp;
    std::vector<Action> opener,build,hold,commit,commitBreak,burst;
};
struct Plan {
    std::string team,name,source;
    std::vector<int> roster;
    std::vector<Action> opener,actions;
    bool loop{true};
    PlanOptions options;
    std::optional<BreakPlan> adaptive;
};
struct LegacyOptions {
    double lethalBreakWp{1200},finisherTimeout{14};int maxExtraActions{8};
    bool chiyoBurstQ{true};std::optional<bool> luluChargeZ;
    PlanOptions location;
};
struct LegacyPlan {
    std::string name{"New_TextAxis_QERZ"},source;
    std::vector<int> roles{1,3,1,2,3,1,3};
    std::vector<std::string> plan{"EZ","E","QRZ","QERZ","EZ","EZ",""};
    std::size_t finisherStep{5},burstStep{6};
    LegacyOptions options;
};
inline void Check(bool ok,const char* why) { if(!ok)throw std::runtime_error(why); }
inline int Integer(const Json& j,int low=1,int high=INT_MAX) {
    Check(j.is_number_integer(),"Expected an integer");
    const auto n=j.get<std::int64_t>();Check(n>=low&&n<=high,"Integer is outside the supported range");return static_cast<int>(n);
}
inline double Number(const Json& j) { Check(j.is_number(),"Expected a number");const auto n=j.get<double>();Check(std::isfinite(n),"Expected a finite number");return n; }
inline std::string Label(const Json& j) { Check(j.is_string(),"Expected text");auto s=j.get<std::string>();Check(std::none_of(s.begin(),s.end(),[](unsigned char c){return c<32||c==127;}),"Text contains control characters");return s; }
inline bool Boolean(const Json& j) { Check(j.is_boolean(),"Expected a boolean");return j.get<bool>(); }
inline Condition ParseCondition(const Json& j) {
    Check(j.is_object(),"Invalid action condition");Condition w;
    for(const auto& [key,v]:j.items()) {
        if(key=="gradeMin")w.gradeMin=Integer(v,0,6);else if(key=="gradeMax")w.gradeMax=Integer(v,0,6);
        else if(key=="buff")w.buff=Integer(v);else if(key=="noBuff")w.noBuff=Integer(v);else if(key=="buffMax")w.buffMax=Integer(v);
        else if(key=="buffStacksMin")w.buffStacksMin=Integer(v);else if(key=="buffStacksMax")w.buffStacksMax=Integer(v,0);
        else if(key=="targetBuff")w.targetBuff=Integer(v);else if(key=="targetBuffStacksMin")w.targetBuffStacksMin=Integer(v);
        else if(key=="targetBuffStacksMax")w.targetBuffStacksMax=Integer(v,0);
        else if(key=="bossBroken")w.bossBroken=Boolean(v);else if(key=="bossNotBroken")w.bossNotBroken=Boolean(v);
        else if(key=="wpRatioMin"){const auto n=Number(v);Check(n>=0&&n<=1,"Invalid weakness point ratio");w.wpRatioMin=n;}
        else if(key=="spMin"||key=="wpMax") {const auto n=Number(v);Check(n>=0&&(key!="spMin"||n<=200),"Invalid condition threshold");if(key=="spMin")w.spMin=n;else w.wpMax=n;}
        else if(key=="marksMin") {Check(v.is_object()&&!v.empty(),"Invalid mark conditions");for(const auto& [raw,n]:v.items()){std::size_t used{};const auto id=std::stoll(raw,&used);Check(used==raw.size()&&id>0&&id<=INT_MAX,"Invalid mark ID");Check(w.marksMin.emplace(static_cast<int>(id),Integer(n)).second,"Duplicate mark ID");}}
        else throw std::runtime_error("Unknown action predicate");
    }
    Check(w.gradeMin.value_or(0)<=w.gradeMax.value_or(6),"Invalid grade range");
    Check(w.targetBuff||(!w.targetBuffStacksMin&&!w.targetBuffStacksMax),"Target stack condition requires a buff");
    Check(!w.buffStacksMin||w.buff,"Minimum stacks require a buff");Check(!w.buffStacksMax||w.buffMax||w.buff,"Maximum stacks require a buff");return w;
}
inline Action ParseAction(const Json& j,const std::set<int>& allowed,const Action* parent=nullptr) {
    Check(j.is_object(),"Invalid plan action");Action a;
    Check(!parent||(!j.contains("fallback")&&!j.contains("when")),"Nested fallback or condition");
    a.hero=j.contains("hero")?Integer(j.at("hero")):parent?parent->hero:0;Check(allowed.contains(a.hero),"Action hero is absent from roster");
    a.slot=Label(j.at("slot"));if(a.slot=="Kibo"||a.slot=="PetSkill")a.slot="Q";
    const std::set<std::string> slots{"PlayerJointStrikeSkill","Attack","Skill1","Skill2","UltraSkill","Q","EnterSkill","ExitSkill"};Check(slots.contains(a.slot),"Invalid skill slot");
    if(j.contains("wait"))a.wait=Label(j.at("wait"));const std::set<std::string> waits{"lastHit","interrupt","cast","end","full","timeline","continuous","pet"};Check(waits.contains(a.wait),"Invalid wait mode");
    if(j.contains("code"))a.code=Label(j.at("code"));
    if(j.contains("skillId"))a.skillId=Integer(j.at("skillId"));if(j.contains("skillIndex"))a.skillIndex=Integer(j.at("skillIndex"),0);
    if(j.contains("confirmSkillId"))a.confirmSkillId=Integer(j.at("confirmSkillId"));if(j.contains("commitFrame"))a.commitFrame=Integer(j.at("commitFrame"),0);
    if(j.contains("repeat"))a.repeat=Integer(j.at("repeat"),1,a.slot=="Attack"?6:4);
    if(j.contains("holdMs")){a.holdMs=Number(j.at("holdMs"));Check(a.holdMs>=0,"Invalid hold duration");}
    if(j.contains("timeout"))a.timeout=std::clamp(Number(j.at("timeout")),.5,12.);
    for(const auto* key:{"quickCharge","independentRepeat","directSkill","requireExactSkillId","intentionalCancel","breakRole"})if(j.contains(key)) {const bool b=Boolean(j.at(key));if(std::string_view(key)=="quickCharge")a.quickCharge=b;else if(std::string_view(key)=="independentRepeat")a.independentRepeat=b;else if(std::string_view(key)=="directSkill")a.directSkill=b;else if(std::string_view(key)=="requireExactSkillId")a.requireExactSkillId=b;else if(std::string_view(key)=="intentionalCancel")a.intentionalCancel=b;else a.breakRole=b;}
    Check(!a.directSkill||a.skillId>0,"Direct action requires a skill ID");if(j.contains("when")){a.conditional=true;a.when=ParseCondition(j.at("when"));}if(j.contains("fallback"))a.fallback=std::make_shared<Action>(ParseAction(j.at("fallback"),allowed,&a));return a;
}
inline std::optional<BreakPlan> ParseBreakPlan(const Json& value,const std::set<int>& roster) {
    Check(value.is_object(),"Invalid adaptive break plan");
    const bool enabled=!value.contains("enabled")||Boolean(value.at("enabled"));
    BreakPlan plan;
    const auto read=[&](const char* key,double& target,bool ratio=false) {
        if(!value.contains(key))return;
        target=Number(value.at(key));
        Check(target>=0&&(!ratio||target<=1),"Invalid break threshold");
    };
    read("holdWp",plan.holdWp);
    read("holdWpRatio",plan.holdRatio,true);
    read("preBreakBuffer",plan.preBreakBuffer);
    read("commitFloorWp",plan.commitFloorWp);
    read("commitFloorRatio",plan.commitFloorRatio,true);
    read("maxHoldSec",plan.maxHold);
    read("maxCommitSec",plan.maxCommit);
    read("executeHpRatio",plan.executeRatio,true);
    Check(plan.maxHold>0&&plan.maxCommit>0,"Invalid break time limit");
    if(value.contains("carryHero")){
        plan.carry=Integer(value.at("carryHero"));
        Check(roster.contains(plan.carry),"Break carry is absent from roster");
    }
    if(value.contains("carryReadySp"))read("carryReadySp",plan.carrySp.emplace());
    if(value.contains("readySp")){
        const auto& thresholds=value.at("readySp");
        Check(thresholds.is_object(),"Invalid break SP thresholds");
        for(const auto& [key,entry]:thresholds.items()){
            std::size_t end{};
            const auto id=std::stoll(key,&end);
            const auto sp=Number(entry);
            Check(end==key.size()&&id>0&&id<=INT_MAX&&roster.contains(static_cast<int>(id))&&sp>=0&&
                plan.readySp.emplace(static_cast<int>(id),sp).second,"Invalid or duplicate break SP entry");
        }
    }
    const auto actions=[&](const char* key,std::vector<Action>& list,bool required=true) {
        if(value.contains(key)){
            const auto& seq=value.at(key);
            Check(seq.is_array()&&seq.size()<=128,"Invalid break sequence");
            for(const auto& item:seq)list.push_back(ParseAction(item,roster));
        }
        Check(!enabled||!required||!list.empty(),"Missing break sequence");
    };
    actions("opener",plan.opener,false);
    actions("build",plan.build);
    actions("hold",plan.hold);
    actions("commit",plan.commit);
    actions("commitBreak",plan.commitBreak,false);
    actions("burst",plan.burst);
    if(!enabled)return {};
    return plan;
}
inline Plan ParsePlan(const Json& j) {
    Check(j.is_object()&&j.at("schema")==2,"Expected plan schema 2");Plan p;p.team=Label(j.at("team"));Check(p.team.find_first_not_of(" \t\r\n")!=std::string::npos,"Missing plan team");
    if(j.contains("name"))p.name=Label(j.at("name"));if(j.contains("source"))p.source=Label(j.at("source"));if(j.contains("loop"))p.loop=Boolean(j.at("loop"));
    const auto& r=j.at("roster");Check(r.is_array()&&!r.empty()&&r.size()<=4,"Invalid plan roster");std::set<int> allowed;for(const auto& id:r){const auto n=Integer(id);Check(allowed.insert(n).second,"Duplicate roster hero");p.roster.push_back(n);}
    if(j.contains("options")){const auto& o=j.at("options");Check(o.is_object(),"Invalid plan options");auto& v=p.options;
        if(o.contains("stepTimeout"))v.stepTimeout=std::clamp(Number(o.at("stepTimeout")),2.,20.);if(o.contains("switchForceAfter"))v.switchForceAfter=std::clamp(Number(o.at("switchForceAfter")),.4,5.);
        for(const auto* key:{"coopLock","skipOpenerOnLowHp","skipOpenerOnNoBreak","autoBreakFinisher","bossOnly","abyssOnly","dungeonOnly"})if(o.contains(key)){const bool b=Boolean(o.at(key));const std::string_view k=key;if(k=="coopLock")v.coopLock=b;else if(k=="skipOpenerOnLowHp")v.skipOpenerOnLowHp=b;else if(k=="skipOpenerOnNoBreak")v.skipOpenerOnNoBreak=b;else if(k=="autoBreakFinisher")v.autoBreakFinisher=b;else if(k=="bossOnly")v.bossOnly=b;else if(k=="abyssOnly")v.abyssOnly=b;else v.dungeonOnly=b;}
        if(o.contains("abyssOnly")&&!o.contains("dungeonOnly"))v.dungeonOnly=false;
        if(o.contains("mapIds")){Check(o.at("mapIds").is_array(),"Invalid map IDs");for(const auto& id:o.at("mapIds"))v.mapIds.push_back(Integer(id));}}
    if(j.contains("adaptiveBreak"))p.adaptive=ParseBreakPlan(j.at("adaptiveBreak"),allowed);
    const auto read=[&](const char* key,std::vector<Action>& out,std::size_t cap,bool required){if(!j.contains(key)){Check(!required,"Missing plan actions");return;}const auto& a=j.at(key);Check(a.is_array()&&a.size()<=cap&&(!required||!a.empty()),"Invalid plan actions");for(const auto& item:a)out.push_back(ParseAction(item,allowed));};read("opener",p.opener,64,false);read("actions",p.actions,128,true);return p;
}
inline LegacyPlan ParseLegacyPlan(const Json& j) {
    Check(j.is_object()&&j.at("schema")==1,"Expected legacy plan schema 1");LegacyPlan p;
    if(j.contains("name"))p.name=Label(j.at("name"));if(j.contains("source"))p.source=Label(j.at("source"));
    Check(j.at("roles").is_array()&&j.at("plan").is_array()&&j.at("roles").size()>=3&&j.at("roles").size()<=12&&j.at("roles").size()==j.at("plan").size(),"Invalid legacy roles or actions");
    p.roles.clear();p.plan.clear();for(const auto& r:j.at("roles"))p.roles.push_back(Integer(r,1,3));
    p.burstStep=j.contains("burstStep")?static_cast<std::size_t>(Integer(j.at("burstStep"),2,static_cast<int>(p.roles.size()))-1):p.roles.size()-1;
    Check(p.roles[p.burstStep]==3,"Invalid legacy burst role");std::optional<std::size_t> last;
    for(std::size_t i=0;i<p.roles.size();++i){auto s=Label(j.at("plan").at(i));Check(i==p.burstStep?s.empty():!s.empty()&&s.find_first_not_of("EQZR")==std::string::npos,"Invalid legacy action string");if(i<p.burstStep&&p.roles[i]==1)last=i;p.plan.push_back(std::move(s));}
    if(j.contains("finisherStep"))p.finisherStep=static_cast<std::size_t>(Integer(j.at("finisherStep"),1,static_cast<int>(p.burstStep))-1);else {Check(last.has_value(),"Missing legacy finisher");p.finisherStep=*last;}Check(p.roles[p.finisherStep]==1,"Invalid legacy finisher role");
    if(j.contains("options")){const auto& o=j.at("options");Check(o.is_object(),"Invalid legacy options");auto& v=p.options;
        if(o.contains("lethalBreakWp"))v.lethalBreakWp=std::clamp(Number(o.at("lethalBreakWp")),0.,5000.);if(o.contains("finisherTimeout"))v.finisherTimeout=std::clamp(Number(o.at("finisherTimeout")),1.,25.);if(o.contains("maxExtraActions"))v.maxExtraActions=std::clamp(Integer(o.at("maxExtraActions"),0),0,12);
        if(o.contains("chiyoBurstQ"))v.chiyoBurstQ=Boolean(o.at("chiyoBurstQ"));if(o.contains("luluChargeZ"))v.luluChargeZ=Boolean(o.at("luluChargeZ"));
        auto normalized=Json{{"schema",2},{"team","legacy"},{"roster",{104001,108002,112001}},{"actions",Json::array({{{"hero",104001},{"slot","Attack"}}})},{"options",o}};
        v.location=ParsePlan(normalized).options;
    }return p;
}
inline std::vector<std::string> ParseLibraryManifest(const Json& j) {
    Check(j.is_object()&&j.at("schema")==1&&j.at("plans").is_array(),"Invalid plan library manifest");std::vector<std::string> result;std::set<std::string> seen;
    for(const auto& item:j.at("plans")){auto name=Label(item);Check(name.size()>5&&name.size()<=255&&name.find("..")==std::string::npos&&name.ends_with(".json")&&name!="manifest.json"&&name.find_first_not_of("abcdefghijklmnopqrstuvwxyzABCDEFGHIJKLMNOPQRSTUVWXYZ0123456789_-. ")==std::string::npos&&name.front()!='.'&&name.front()!=' ',"Invalid plan filename");if(seen.insert(name).second)result.push_back(std::move(name));}return result;
}
} // namespace chiyo_team_auto
