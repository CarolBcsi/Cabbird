    string ToolAddress(string_view calc="pull") const {return GuideToolUrl(f,calc);}
    string ToolField(const web::planner::Values& values,int i,const string& name,
                     web::planner::Inputs inputs=web::planner::budget) const {
        auto input=inputs[i];
        return "<label><span>"+name+"</span><input type=number inputmode=numeric required step=1 min="+
            to_string(input.minimum)+" max="+to_string(input.maximum)+" name="+input.key+" value="+
            to_string(values[i])+"></label>";
    }
    string ToolInputs(string_view mode) const {
        string out=Hidden("region",f.region)+Hidden("book","tools")+Hidden("calc",mode)+ViewFields(f);
        if (!f.edition.empty()) out+=Hidden("edition",f.edition);
        if (f.language=="zh-CN" && (f.edition=="zh-TW" || f.edition=="ja-JP")) out+=Hidden("lang",f.language);
        if (f.period!=7) out+=Hidden("period",to_string(f.period));
        if (!f.day.empty()) out+=Hidden("day",f.day);
        return out;
    }
    string PullBudget() const {
        using namespace web::planner;
        auto values=f.plan.mode=="pull" ? f.plan.values : Initial();
        auto result=Pulls(values);
        string out="<section class=tool-budget id=budget><h2>"+say("限定观测预算","限定觀測預算","限定観測の計画")+
            "</h2><p>"+say("角色与灵子的专用票分开使用。目标填 0 可跳过该池。累计抽数从上次五星后算起。",
                "角色和靈子的專用票分開使用。目標填 0 可略過該池。累計抽數從上次五星後算起。",
                "キャラとアニマの専用券は別々に使います。対象外は目標に0を入力。累計は前回の★5以降です。")+"</p>";
        const std::array names{say("限定角色","限定角色","限定キャラ"),say("限定灵子","限定靈子","限定アニマ")};
        if (f.plan.mode=="pull" && f.plan.calculated) {
            out+="<div class=budget-result id=estimate role=status>";
            if (!result.hero.valid || !result.anima.valid) {
                out+="<strong>"+say("请检查累计抽数","請檢查累計抽數","累計回数を確認してください")+"</strong><p>"+
                    say("累计抽数应低于对应上限。已获得五星后，从零重新累计。",
                        "累計抽數應低於對應上限。已獲得五星後，從零重新累計。",
                        "累計は天井未満です。★5を獲得したら0から数えます。")+"</p>";
            } else if (!values[0] && !values[4]) {
                out+=say("至少选择一个目标再计算。","至少選擇一個目標再計算。","目標を1つ以上指定してください。");
            } else {
                auto number=[](std::int64_t n){return "<b>"+std::to_string(n)+"</b>";};
                auto remaining=result.hero.remaining+result.anima.remaining;
                out+="<h3>"+(result.shortfall ? say("还差","還差","不足分")+" "+number(result.shortfall):
                    say("达到上限后可结余","達到上限後可結餘","天井まで引いた後の残り")+" "+number(result.balance))+
                    " "+say("共用资源","共用資源","共通通貨")+"</h3><p>"+say("最多","最多","最大")+" "+number(remaining)+
                    say(" 抽"," 抽"," 回")+" · "+say("需要","需要","必要")+" "+number(result.cost)+" / "+
                    say("可用","可用","手持ち")+" "+number(result.available)+"</p><dl class=atlas-facts>";
                for (int i=0;i<2;++i) {
                    if (!values[4*i]) continue;
                    auto& pool=i?result.anima:result.hero;
                    out+=Summary(names[i],to_string(pool.remaining)+say(" 抽"," 抽"," 回")+" − "+
                        to_string(pool.remaining-pool.uncovered)+say(" 张票"," 張票"," 枚")+" = "+
                        to_string(pool.uncovered)+" × "+to_string(values[9])+" = "+
                        number(std::int64_t(pool.uncovered)*values[9])+
                        (pool.unused ? " · "+say("余票","餘票","余り券")+" "+to_string(pool.unused):""s));
                }
                out+="</dl>";
                if (result.shortfall && values[10])
                    out+="<p>"+say("按同样的每日收入，还需","依同樣的每日收入，還需","同じ日収でさらに必要な日数")+" "+
                        number((result.shortfall+values[10]-1)/values[10])+say(" 天"," 天"," 日")+"</p>";
            }
            out+="</div>";
        }
        out+="<form method=get action=\"/atlas#estimate\" class=tool-form>"+ToolInputs("pull");
        for (int i=0;i<2;++i)
            out+="<fieldset><legend>"+names[i]+"</legend><div>"+ToolField(values,4*i,say("目标份数","目標份數","目標数"))+
                ToolField(values,4*i+1,say("已累计抽数","已累計抽數","累計回数"))+
                ToolField(values,4*i+2,say("专用票","專用票","専用券"))+
                ToolField(values,4*i+3,say("每份上限","每份上限","天井"))+"</div></fieldset>";
        out+="<fieldset><legend>"+say("共用资源","共用資源","共通通貨")+"</legend><div>"+
            ToolField(values,8,say("当前持有","目前持有","所持数"))+
            ToolField(values,9,say("每抽消耗","每抽消耗","1回分の消費"))+
            ToolField(values,10,say("每天可得","每天可得","1日分の獲得"))+
            ToolField(values,11,say("剩余天数","剩餘天數","残り日数"))+"</div></fieldset>"+
            "<div><button type=submit>"+say("计算缺口","計算缺口","必要数を計算")+"</button>"+
            Choice(ToolAddress(),say("重置","重設","リセット"),false)+"</div></form>";
        out+="<p class=atlas-meta>"+say(
            "按每份都到上限计算，未计提前出货和额外赠票。默认数来自社区攻略，请按当期卡池调整。",
            "依每份都到上限計算，未計提前獲得和額外贈票。預設值來自社群攻略，請依當期卡池調整。",
            "毎回天井まで引く想定で、途中の獲得や配布券は含みません。初期値は攻略情報に基づきます。開催中の条件をご確認ください。")+
            " "+Attribution("https://azuprohub.com/zh-cn/guides/minamoto-chiyo-pulls/","AzuPro Hub")+" · "+
            Attribution("https://promiliadex.com/ja/guides/gacha-pity-explained/","PromiliaDex")+" · "+
            Attribution("https://azurpromilia.codes/tools/pity-calculator","Azur Promilia Codes")+"</p>";
        auto report=TopicFilter(f,12);
        return out+BudgetForecast(values,result)+"<nav class=atlas-links>"+
            Choice(ToolAddress("observe"),ObserveTitle(),false)+Choice(ToolAddress("drawlog"),ReviewTitle(),false)+
            Choice(Url(report,"view"),SourceName(report)+" →",false)+
            Choice(AtlasUrl(f,"hero"),Label("hero"),false)+Choice(AtlasUrl(f,"anima"),Label("anima"),false)+
            Choice(AtlasUrl(f,"team"),Label("team"),false)+"</nav></section>";
    }
#include "atlas_incubator_view.inc"
#include "atlas_battle_view.inc"
#include "atlas_strike_view.inc"
#include "atlas_fit_view.inc"
#include "atlas_draft_view.inc"
#include "atlas_squad_view.inc"
#include "atlas_duel_view.inc"
#include "atlas_mount_view.inc"
#include "atlas_sale_view.inc"
#include "atlas_training_view.inc"
#include "atlas_catch_view.inc"
#include "atlas_rates_view.inc"
#include "atlas_petlab_view.inc"
#include "atlas_marks_view.inc"
#include "atlas_routine_view.inc"
#include "atlas_shopping_view.inc"
#include "atlas_station_view.inc"
#include "atlas_vitals_view.inc"
    // Carry only the public species and applicable goal across tab changes.
    // A work roster, observation or personal inventory never becomes a link.
    string CompanionTab(string_view dest) const {
        auto& mode=f.plan.mode;
        const auto& curr=f.plan.values;
        auto blank=[&](){return dest=="hatch"?EggPlannerURL():ToolAddress(dest);};
        int pet=mode=="staff" && !f.plan.staff?curr[2]:
            (mode=="iv" || mode=="breed" || mode=="grow" || mode=="mount" || mode=="hatch")?curr[0]:0;
        if (!pet || !station::Species(pet) || dest==mode) return blank();
        if (dest=="staff") return StaffBranch(0,pet);
        if (dest=="iv") {
            if (!VitalAvailable(pet)) return blank();
            auto v=toolbox::Initial(toolbox::potential);
            v[0]=pet;
            if (mode=="grow") {
                v[1]=v[2]=std::clamp(curr[2],1,int(data.matches->assessment->curve.size()));
                std::fill(v.begin()+10,v.begin()+16,curr[8]);
            }
            return DraftURL(dest,v,"iv");
        }
        if (dest=="hatch") {
            auto& entry=data.library.game[Japanese()][library::Egg];
            if (entry && entry->hatch) {
                int found=0;
                for (auto& [egg,rule]:entry->hatch->eggs) for (auto& [pool,weights]:rule.groups)
                    for (auto [id,n]:weights) if (id==pet && n>0) {
                        if (mode=="breed" && curr[1]==egg) return EggPlannerURL(egg,pet);
                        found=id;
                    }
                if (found) return EggPlannerURL(0,pet);
            }
            return blank();
        }
        bool breeding=dest=="breed";
        auto* ref=PetData(breeding);
        if (!ref || !ref->pets.contains(pet)) return blank();
        if (!breeding && mode=="iv") {
            auto v=toolbox::Initial(toolbox::growth);
            v[0]=pet;v[2]=std::min(int(ref->levels.size()),curr[2]);v[1]=std::min(v[2],curr[1]);
            return DraftURL(dest,v);
        }
        if (breeding && mode=="hatch" && curr[1] && ref->eggs.contains(curr[1])) {
            auto& candidates=ref->eggs.at(curr[1]).pets;
            if (std::find(candidates.begin(),candidates.end(),pet)!=candidates.end()) return PetStudyURL(pet,true,curr[1]);
        }
        return PetStudyURL(pet,breeding);
    }
#include "atlas_observation_view.inc"
#include "atlas_contest_view.inc"
#include "atlas_soul_view.inc"
#include "atlas_names_view.inc"
#include "atlas_walk_view.inc"
#include "atlas_regions_view.inc"
#include "atlas_client_view.inc"
#include "atlas_island_view.inc"
    struct BenchLine {
        std::vector<string> cells;
        bool highlight{};
    };
    static string BenchTable(std::initializer_list<string> labels,const std::vector<BenchLine>& list) {
        string rows;
        for (const auto& line:list) {
            if (line.cells.size()!=labels.size()) continue;
            rows+=line.highlight?"<tr class=pulse-on>":"<tr>";
            rows+="<th scope=row>"+line.cells.front()+"</th>";
            for (std::size_t i=1;i<labels.size();++i)
                rows+="<td data-label=\""+Escape(labels.begin()[i])+"\">"+line.cells[i]+"</td>";
            rows+="</tr>";
        }
        return LabGrid(LabHead(labels),rows);
    }
#include "atlas_particles_view.inc"
#include "atlas_weave_view.inc"
#include "atlas_heal_view.inc"
#include "atlas_runs_view.inc"
#include "atlas_start_view.inc"
#include "atlas_verify_view.inc"
#include "atlas_delivery_view.inc"
#include "atlas_orchard_view.inc"
#include "atlas_tier_view.inc"
#include "atlas_rating_view.inc"
    string ToolNav(string& heading) const {
        string tabs,links;
        int index=0;
        const string_view active=f.plan.mode.empty()?"pull":string_view(f.plan.mode);
        // Use the same localized label for the page heading, tab title and selected action.
        auto action=[&](const string& url,const string& name,bool checked) {
            if (checked) heading=name;
            return Choice(url,name,checked);
        };
        auto tab=[&](const string& name,bool checked) {
            auto id=to_string(index);
            tabs+="<input type=radio name=tool-section id=kit-tab-"+id+" aria-controls=kit-"+
                (index?id:"all"s)+(checked?" checked>"s:">"s)+
                "<label id=kit-label-"+id+" for=kit-tab-"+id+">"+name+"</label>";
        };
        auto group=[&](const string& name,std::initializer_list<string_view> modes,const string& actions) {
            ++index;
            tab(name,std::find(modes.begin(),modes.end(),active)!=modes.end());
            links+="<div class=kit-tray id=kit-"+to_string(index)+" role=group aria-labelledby=kit-label-"+to_string(index)+
                "><strong>"+name+"</strong><div class=atlas-links>"+actions+"</div></div>";
        };
        group(say("探索","探索","探索"),{"routine","regions","eggrun","runs","mount"},
            action(ToolAddress("routine"),RoutineTitle(),f.plan.mode=="routine")+
            action(ToolAddress("regions"),RegionTitle(),f.plan.mode=="regions")+
            action(MapTarget(),Label("map"),false)+
            action(ToolAddress("eggrun"),WalkTitle(),f.plan.mode=="eggrun")+
            action(ToolAddress("runs"),TideTitle(),f.plan.mode=="runs")+
            action(ToolAddress("mount"),RidingTitle(),f.plan.mode=="mount"));
        group(say("奇波","奇波","キボ"),{"iv","hatch","catch","rates","grow","breed","duel","arena"},
            action(CompanionTab("iv"),VitalTitle(),f.plan.mode=="iv")+
            action(CompanionTab("hatch"),say("孵化试算","孵化試算","孵化の試算"),f.plan.mode=="hatch")+
            action(ToolAddress("catch"),CatchName(),f.plan.mode=="catch")+
            action(ToolAddress("rates"),RatesName(),f.plan.mode=="rates")+
            action(CompanionTab("grow"),GrowTitle(),f.plan.mode=="grow")+
            action(CompanionTab("breed"),BreedTitle(),f.plan.mode=="breed")+
            action(ToolAddress("duel"),DuelName(),f.plan.mode=="duel")+
            action(ToolAddress("arena"),LeagueName(),f.plan.mode=="arena"));
        group(say("战斗","戰鬥","戦闘"),{"squad","elements","heal","strike","verify"},
            action(ToolAddress("squad"),SquadName(),f.plan.mode=="squad")+
            action(ToolAddress("elements"),ElementTitle(),f.plan.mode=="elements")+
            action(ToolAddress("heal"),HealTitle(),f.plan.mode=="heal")+
            action(ToolAddress("strike"),StrikeTitle(),f.plan.mode=="strike" && !f.plan.values[encounter::Mode])+
            action(CycleAddress(),CycleTitle(),f.plan.mode=="strike" && f.plan.values[encounter::Mode])+
            action(ToolAddress("verify"),VerifyTitle(),f.plan.mode=="verify"));
        group(say("养成","養成","育成"),{"train","xp","soul","fit","weave","particles"},
            action(ToolAddress("train"),TrainName(),f.plan.mode=="train")+
            action(ToolAddress("xp"),ExperienceName(),f.plan.mode=="xp")+
            action(ToolAddress("soul"),SoulName(),f.plan.mode=="soul")+
            action(ToolAddress("fit"),FitTitle(),f.plan.mode=="fit")+
            action(ToolAddress("weave"),WeaveTitle(),f.plan.mode=="weave")+
            action(ToolAddress("particles"),ParticleTitle(),f.plan.mode=="particles")+
            action(AtlasUrl(f,"study"),Label("study"),false));
        group(say("家园","家園","農園"),{"roster","staff","sell","shops","make","delivery","tech"},
            action(ToolAddress("roster"),FarmTitle(),f.plan.mode=="roster")+
            action(CompanionTab("staff"),StaffTitle(),f.plan.mode=="staff")+
            action(AtlasUrl(f,"work"),Label("work"),false)+
            action(ToolAddress("sell"),SaleTitle(),f.plan.mode=="sell")+
            action(ToolAddress("shops"),ShopTitle(),f.plan.mode=="shops")+
            action(ToolAddress("make"),MakeName(),f.plan.mode=="make")+
            action(ToolAddress("delivery"),DeliveryTitle(),f.plan.mode=="delivery")+
            action(ToolAddress("tech"),ResearchName(),f.plan.mode=="tech"));
        group(say("观测","觀測","ガチャ"),{"pull","observe","drawlog","start"},
            action(ToolAddress(),say("观测预算","觀測預算","観測の計画"),active=="pull")+
            action(ToolAddress("observe"),ObserveTitle(),f.plan.mode=="observe")+
            action(ToolAddress("drawlog"),ReviewTitle(),f.plan.mode=="drawlog")+
            action(ToolAddress("start"),StartTitle(),f.plan.mode=="start"));
        group(say("资料","資料","資料"),{"names","rating","tiers","island","device"},
            action(NamesURL(),LookupTitle(),f.plan.mode=="names")+
            action(ToolAddress("rating"),RatingTitle(),f.plan.mode=="rating")+
            action(ToolAddress("tiers"),TierTitle(),f.plan.mode=="tiers")+
            action(ToolAddress("island"),IslandTitle(),f.plan.mode=="island")+
            action(ToolAddress("device"),ClientTitle(),f.plan.mode=="device"));
        index=0;
        tab(say("全部","全部","すべて"),false);
        return "<nav class=tool-nav aria-label=\""+say("按用途找工具","依用途找工具","ツールを探す")+
            "\">"+tabs+"<div id=kit-all>"+links+"</div></nav>";
    }
    string ToolContent() const {
        if (f.plan.mode=="rating") return RatingDesk();
        if (f.plan.mode=="tiers") return TierDesk();
        if (f.plan.mode=="roster") return FarmRoster();
        if (f.plan.mode=="delivery") return DeliveryDesk();
        if (f.plan.mode=="verify") return VerifyDesk();
        if (f.plan.mode=="particles") return ParticleDesk();
        if (f.plan.mode=="weave") return WeaveDesk();
        if (f.plan.mode=="heal") return HealDesk();
        if (f.plan.mode=="runs") return TideDesk();
        if (f.plan.mode=="start") return StartDesk();
        if (f.plan.mode=="island") return IslandDesk();
        if (f.plan.mode=="device") return ClientDesk();
        if (f.plan.mode=="regions") return RegionDesk();
        if (f.plan.mode=="eggrun") return WalkDesk();
        if (f.plan.mode=="names") return NamesDesk();
        if (f.plan.mode=="observe") return ObserveDesk();
        if (f.plan.mode=="drawlog") return ReviewDesk();
        if (f.plan.mode=="fit") return FitDesk();
        if (f.plan.mode=="strike") return StrikeDesk();
        if (f.plan.mode=="routine") return RoutineDesk();
        if (f.plan.mode=="staff") return StationDesk();
        if (f.plan.mode=="iv") return VitalDesk();
        if (f.plan.mode=="grow") return GrowthDesk();
        if (f.plan.mode=="breed") return BreedingDesk();
        if (f.plan.mode=="catch") return CatchPlanner();
        if (f.plan.mode=="rates") return RatesPlanner();
        if (f.plan.mode=="elements") return ElementDesk();
        if (f.plan.mode=="squad") return SquadPlanner();
        if (f.plan.mode=="train") return Catchup();
        if (f.plan.mode=="xp") return CrystalEstimate();
        if (f.plan.mode=="make") return ProductionPlan();
        if (f.plan.mode=="tech") return TechPlan();
        if (f.plan.mode=="duel") return DuelPlanner();
        if (f.plan.mode=="arena") return LeagueDesk();
        if (f.plan.mode=="soul") return SoulDesk();
        if (f.plan.mode=="mount") return Riding();
        if (f.plan.mode=="shops") return ShopDesk();
        if (f.plan.mode=="sell") return SalePlanner();
        return (f.plan.mode=="hatch"?HatchPlanner():PullBudget());
    }
