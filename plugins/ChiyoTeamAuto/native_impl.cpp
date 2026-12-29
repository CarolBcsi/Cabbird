// SPDX-License-Identifier: AGPL-3.0-only
// Adaptive Team Rotation by qingsiweisan, native adaptation by CarolBicsi.
#include "../shared/activity_provider.hpp"
#include "cabbird/plugin_support/automation.hpp"
#include "cabbird/plugin_support/ui_prefix.hpp"
#include "cabbird/plugin_support/native_runtime.hpp"
#include "cabbird/sdk/services/game_lifecycle.h"
#include "game.hpp"
#include <filesystem>
#include <fstream>
#include <memory>
#include <mutex>
#include <atomic>
#include <format>

namespace {
using namespace cabbird::sdk;
using namespace cabbird::plugins;
namespace n = cabbird::plugins::native;
namespace a = chiyo_team_auto;
using a::Settings;
struct Telemetry {
    std::uint64_t entity{};
    int hero{};
    bool dungeon{};
    float distance{std::numeric_limits<float>::infinity()};
    std::vector<std::pair<int,int>> formation;
    std::uint64_t target{};
    a::BreakStage stage{};
};
struct Context {
    explicit Context(const CabbirdHostApiV1* host) : text(host) {}
    Localizer text;
    ConfigStore config;
    const CabbirdCoreServiceV1* core{};
    const CabbirdIl2CppServiceV2* il2cpp{};
    const CabbirdWindowServiceV1* windows{};
    const CabbirdGameLifecycleServiceV1* lifecycle{};
    const CabbirdSchedulerServiceV1* scheduler{};
    std::filesystem::path planRoot;
    struct Plans {std::vector<a::Plan> library;std::optional<a::LegacyPlan> legacy;};
    std::optional<Plans> pendingPlans;
    bool plansReloading{},coopLocked{};
    CabbirdGenerationHandleV1 window{}, cleanup{};
    std::atomic_bool running{};
    n::Cache metadata;
    a::GameState gameState;
    a::Engine engine;
    std::mutex mutex;
    Settings settings;
    bool showIds{};
    a::Phase phase{a::Phase::Idle};
    std::size_t step{};
    std::string team, failure, lastEvent;
    Telemetry telemetry;
};
void Log(Context& c, std::string_view message) noexcept {
    try { c.core->log(c.core->user, CABBIRD_CORE_LOG_LEVEL_V1_WARNING, StringView(message)); } catch (...) {}
}
Json Encode(const Settings& s) {
    return {{"enabled",s.enabled},{"bossOnly",s.bossOnly},{"luluChargeZ",s.luluChargeZ},
        {"autoBurstAttack",s.autoBurstAttack},{"verbose",s.verbose},{"triggerRange",s.triggerRange}};
}
Json ReadJson(const std::filesystem::path& path) {
    std::ifstream file(path, std::ios::binary);
    n::Require(file.is_open(), "Cannot open rotation plan");
    std::string bytes(65537, '\0');
    file.read(bytes.data(), static_cast<std::streamsize>(bytes.size()));
    n::Require(!file.bad() && file.gcount() <= 65536, "Unreadable rotation plan or over 64 KiB");
    bytes.resize(static_cast<std::size_t>(file.gcount()));
    return Json::parse(bytes);
}
Context::Plans ReadPlans(Context& context,const std::filesystem::path& pluginRoot) {
    auto root=pluginRoot/"assets"/"plans";
    if(!std::filesystem::exists(root/"manifest.json"))root=pluginRoot/"plans";
    const auto names=a::ParseLibraryManifest(ReadJson(root/"manifest.json"));
    n::Require(!names.empty(),"Rotation plan library is empty");
    Context::Plans snapshot;auto& plans=snapshot.library;
    for(const auto& name:names) {
        auto path=root/name;
        if(!std::filesystem::exists(path))path=pluginRoot/"plans"/name;
        plans.push_back(a::ParsePlan(ReadJson(path)));
    }
    const auto custom=pluginRoot/"generic_rotation_plan.json";
    if(std::filesystem::exists(custom)) {
        try {
            const auto plan=a::ParsePlan(ReadJson(custom));
            auto ids=plan.roster;std::sort(ids.begin(),ids.end());
            const bool duplicate=std::any_of(plans.begin(),plans.end(),[&](const a::Plan& p){auto r=p.roster;std::sort(r.begin(),r.end());return r==ids;});
            if(!duplicate)plans.push_back(plan);
        }catch(const std::exception& e){Log(context,std::string("Invalid custom rotation plan, using packaged plans. ")+e.what());}
    }
    const auto legacy=pluginRoot/"rotation_plan.json";
    if(std::filesystem::exists(legacy)){
        try{snapshot.legacy=a::ParseLegacyPlan(ReadJson(legacy));}
        catch(const std::exception& e){Log(context,std::string("Invalid legacy rotation plan, using defaults. ")+e.what());}
    }
    return snapshot;
}
void BindPlans(Context& c) {
    std::size_t size{};
    auto status=c.core->plugin_directory(c.core->user,nullptr,&size);
    n::Require(Succeeded(status)||status.code==CABBIRD_STATUS_V1_BUFFER_TOO_SMALL,"Plugin directory unavailable");
    std::string dir(size,'\0');
    status=c.core->plugin_directory(c.core->user,dir.data(),&size);
    n::Require(Succeeded(status)&&size<=dir.size(),"Plugin directory unavailable");
    dir.resize(size);
    while(!dir.empty()&&dir.back()=='\0')dir.pop_back();
    c.planRoot=std::filesystem::path(std::u8string_view(reinterpret_cast<const char8_t*>(dir.data()),dir.size()));
    auto plans=ReadPlans(c,c.planRoot);
    c.engine.SetPlans(std::move(plans.library));c.engine.SetLegacyPlan(std::move(plans.legacy));
}
void CABBIRD_CALL ReloadPlans(void* raw,CabbirdGenerationHandleV1) noexcept {
    auto& c=*static_cast<Context*>(raw);
    try {
        auto plans=ReadPlans(c,c.planRoot);
        std::scoped_lock lock(c.mutex);c.pendingPlans=std::move(plans);c.plansReloading=false;
    }catch(const std::exception& e){
        Log(c,e.what());std::scoped_lock lock(c.mutex);c.failure=e.what();c.plansReloading=false;c.settings.enabled=false;c.config.Queue(Encode(c.settings));
    }catch(...){std::scoped_lock lock(c.mutex);c.failure="Rotation plan reload failed";c.plansReloading=false;c.settings.enabled=false;c.config.Queue(Encode(c.settings));}
}

struct Tick { Context& context; Settings settings; };
CabbirdStatusV1 CABBIRD_CALL GameWork(void* raw,const CabbirdIl2CppApiV2* api) noexcept {
    auto& tick=*static_cast<Tick*>(raw);auto& c=tick.context;
    try {
        {std::scoped_lock lock(c.mutex);if(c.pendingPlans){c.engine.SetPlans(std::move(c.pendingPlans->library));c.engine.SetLegacyPlan(std::move(c.pendingPlans->legacy));c.pendingPlans.reset();c.gameState.ResetRound();}}
        Telemetry telemetry;bool coopLocked{};
        if (!tick.settings.enabled) {c.engine.Reset();c.gameState.ResetRound();}
        else {
            n::Require(api,"Game runtime unavailable");
            n::Runtime runtime(*api,&c.metadata);
            a::Game game(runtime,c.gameState);
            const auto frame=game.Read([&](const a::Frame& f){return c.engine.UsesLegacyTargeting(f);},
                [&](const a::Frame& f){return c.engine.AllowsOpenWorld(f);});
            telemetry={frame.entity,frame.hero,frame.dungeon,frame.distance,frame.formation};
            c.engine.Tick(frame,tick.settings,game);
            if(game.confirmed.rotation) cabbird::plugins::usage::Used(
                1 | (game.confirmed.luluCharge ? 2 : 0) | (game.confirmed.burstPet ? 4 : 0));
            telemetry.target=frame.target;
            telemetry.stage=c.engine.Stage();
            coopLocked=game.CoopActionsBlocked();
        }
        const std::string event(c.engine.LastEvent());
        if(tick.settings.verbose&&event!=c.lastEvent&&!event.empty())Log(c,event);
        c.lastEvent=event;
        std::scoped_lock lock(c.mutex);
        c.telemetry=std::move(telemetry);
        c.coopLocked=coopLocked;
        c.phase=c.engine.Phase();c.step=c.engine.Step();c.team=c.engine.Team();if(c.phase!=a::Phase::Done)c.failure.clear();
        return Ok();
    } catch(const std::exception& e) {
        c.engine.Fault(e.what());
        std::scoped_lock lock(c.mutex);
        if(c.failure!=e.what())Log(c,e.what());
        c.failure=e.what();c.phase=c.engine.Phase();
    } catch(...) {
        c.engine.Fault("Rotation update failed");
        std::scoped_lock lock(c.mutex);c.failure="Rotation update failed";c.phase=c.engine.Phase();
    }
    return Status(CABBIRD_STATUS_V1_UNAVAILABLE);
}
CabbirdStatusV1 CABBIRD_CALL Cleanup(void* raw) noexcept {
    auto& c=*static_cast<Context*>(raw);c.running.store(false);
    c.engine.Reset();c.gameState.Reset();return Ok();
}
void CABBIRD_CALL Update(void* raw,double) noexcept {
    auto& c=*static_cast<Context*>(raw);
    try {
        if(!c.running.load())return;
        Settings settings;
        {std::scoped_lock lock(c.mutex);if(c.plansReloading)return;settings=c.settings;}
        cabbird::plugins::usage::EnabledMask(7, settings.enabled ?
            1 | (settings.luluChargeZ ? 2 : 0) | (settings.autoBurstAttack ? 4 : 0) : 0);
        Tick tick{c,settings};
        static_cast<void>(c.il2cpp->with_runtime_v2(c.il2cpp->user,GameWork,&tick));
    }catch(...){Log(c,"Rotation update failed");}
}
void CABBIRD_CALL Draw(void* raw,const CabbirdUiServiceV1* ui) noexcept {
    auto& c=*static_cast<Context*>(raw);
    try {
        if(!ui||ui->struct_size<cabbird::plugins::kUiPrefixBytes||!ui->checkbox||!ui->text)return;
        const automation::WindowFrame window(c.windows,c.window);if(!window)return;
        Settings s;bool coopLocked{}; a::Phase phase;std::size_t step;std::string team,failure;Telemetry telemetry;
        {std::scoped_lock lock(c.mutex);s=c.settings;coopLocked=c.coopLocked;phase=c.phase;step=c.step;team=c.team;failure=c.failure;telemetry=c.telemetry;}
        const auto before=Encode(s);
        const auto toggle=[&](bool& value,const char* key,const char* fallback){int v=value;if(ui->checkbox(ui->user,StringView(c.text.Text(key,fallback)),&v))value=v!=0;};
        toggle(s.enabled,"enabled","Enable auto rotation");
        toggle(s.bossOnly,"bossonly","Boss battles only");
        toggle(s.luluChargeZ,"lulu.charge","Lulu charged attack");
        toggle(s.autoBurstAttack,"burst.attack","Automatic burst attacks");
        toggle(s.verbose,"verbose","Verbose logging");
        float range=static_cast<float>(s.triggerRange);
        if(ui->slider_float&&ui->slider_float(ui->user,StringView(c.text.Text("range","Trigger range (m)")),&range,2,20)&&std::isfinite(range))s.triggerRange=std::clamp(range,2.f,20.f);
        if(ui->button&&ui->button(ui->user,StringView(c.text.Text("reset","Stop and turn off auto rotation")),0,0))s.enabled=false;
        const auto line=ui->text_wrapped?ui->text_wrapped:ui->text;
        if(s.enabled&&phase==a::Phase::Running){
            if(coopLocked)line(ui->user,StringView(c.text.Text("coop","Co-op safety lock")));
            if(!telemetry.entity&&!team.empty())line(ui->user,StringView(team));
            const auto number=std::to_string(step+1);
            std::string stage;
            switch(telemetry.stage){
            case a::BreakStage::Opener:stage=c.text.Text("phase.opener","Opening");break;
            case a::BreakStage::Build:stage=c.text.Text("phase.build","Build");break;
            case a::BreakStage::Hold:stage=c.text.Text("phase.hold","Hold");break;
            case a::BreakStage::Commit:stage=c.text.Text("phase.commit","Prepare");break;
            case a::BreakStage::Push:stage=c.text.Text("phase.push","Break");break;
            case a::BreakStage::Burst:stage=c.text.Text("phase.burst","Burst");break;
            default:break;
            }
            if(stage.empty())line(ui->user,StringView(c.text.Format("step","Step {0}",std::array<std::string_view,1>{number})));
            else line(ui->user,StringView(c.text.Format("phase.step","{0} / Step {1}",std::array<std::string_view,2>{stage,number})));
        }
        if(s.enabled&&telemetry.entity) {
            const auto distance=std::isfinite(telemetry.distance)?std::format("{:.1f} m",telemetry.distance):std::string("-");
            if(telemetry.target&&std::isfinite(telemetry.distance))
                line(ui->user,StringView(c.text.Format("target.distance","Target distance {0}",std::array<std::string_view,1>{distance})));
            if(ui->button&&ui->button(ui->user,StringView(c.showIds?
                c.text.Text("detail.hide","Hide team and target IDs"):c.text.Text("detail.show","Show team and target IDs")),0,0))c.showIds=!c.showIds;
            if(c.showIds||!ui->button) {
                if(!team.empty())line(ui->user,StringView(team));
                const auto hero=std::to_string(telemetry.hero);
                std::string formation;
                for(const auto& [slot,id]:telemetry.formation){if(!formation.empty())formation+=" / ";formation+=std::to_string(slot+1)+"="+std::to_string(id);}
                if(formation.empty())formation="-";
                const auto enemy=telemetry.target?std::to_string(telemetry.target):std::string("-");
                const std::string_view values[]{hero,enemy,distance,formation};
                line(ui->user,StringView(c.text.Format("telemetry","Hero ID {0} / target ID {1} ({2}) / party slots {3}",values)));
            }
        } else c.showIds=false;
        if(s.enabled&&phase==a::Phase::Done&&failure.empty())
            line(ui->user,StringView(c.text.Text("done","Paused or complete, resumes on idle or after battle")));
        if(s.enabled&&!failure.empty())line(ui->user,StringView(c.text.Text("error.native","Game interface unavailable, see the runtime log")));
        if(before!=Encode(s)){
            std::scoped_lock lock(c.mutex);
            const bool rearm=s.enabled&&!c.settings.enabled;
            c.settings=s;c.config.Queue(Encode(s));
            if(rearm&&!c.plansReloading){
                c.plansReloading=true;CabbirdGenerationHandleV1 task{};
                if(!Succeeded(c.scheduler->schedule(c.scheduler->user,0,ReloadPlans,&c,&task))||!task.id){c.plansReloading=false;c.settings.enabled=false;c.failure="Cannot schedule rotation plan reload";c.config.Queue(Encode(c.settings));}
            }
        }
    }catch(...){Log(c,"Rotation draw failed");}
}
CabbirdStatusV1 CABBIRD_CALL Load(const CabbirdHostApiV1* host,void** output) noexcept {
    if(!host||!output)return Status(CABBIRD_STATUS_V1_INVALID_ARGUMENT);*output=nullptr;
    try{
        auto c=std::make_unique<Context>(host);
        c->core=Query<CabbirdCoreServiceV1>(host,CABBIRD_CORE_SERVICE_V1_ID);
        c->scheduler=Query<CabbirdSchedulerServiceV1>(host,CABBIRD_SCHEDULER_SERVICE_V1_ID);
        const auto il2cpp=Host(host).Query<CabbirdIl2CppServiceV2>(CABBIRD_IL2CPP_SERVICE_V2_ID,2);
        c->il2cpp=il2cpp&&il2cpp->struct_size>=sizeof(*il2cpp.get())?il2cpp.get():nullptr;
        c->windows=Query<CabbirdWindowServiceV1>(host,CABBIRD_WINDOW_SERVICE_V1_ID);
        c->lifecycle=Query<CabbirdGameLifecycleServiceV1>(host,CABBIRD_GAME_LIFECYCLE_SERVICE_V1_ID);
        if(!c->scheduler||!c->scheduler->schedule||!c->core||!c->core->log||!c->core->plugin_directory||!c->il2cpp||!c->il2cpp->with_runtime_v2||!c->windows||!c->windows->register_window||!c->windows->release_window||!c->windows->begin||!c->windows->end||!c->lifecycle||!c->lifecycle->register_stop_cleanup||!c->lifecycle->unregister_stop_cleanup)return Status(CABBIRD_STATUS_V1_UNAVAILABLE);
        auto status=c->config.Bind(host,"chiyo-team-auto-settings",ObjectSchema({{"enabled",{{"type","boolean"}}},{"bossOnly",{{"type","boolean"}}},{"luluChargeZ",{{"type","boolean"}}},{"autoBurstAttack",{{"type","boolean"}}},{"verbose",{{"type","boolean"}}},{"triggerRange",NumberSchema(2,20)}}));
        if(!Succeeded(status))return status;
        if(const auto saved=c->config.Read()){
            auto& s=c->settings;
            s.enabled=saved->value("enabled",false);s.bossOnly=saved->value("bossOnly",false);s.luluChargeZ=saved->value("luluChargeZ",true);
            s.autoBurstAttack=saved->value("autoBurstAttack",true);s.verbose=saved->value("verbose",false);
            const auto range=saved->value("triggerRange",12.);s.triggerRange=std::isfinite(range)?static_cast<float>(std::clamp(range,2.,20.)):12.f;
        }
        BindPlans(*c);
        status=c->lifecycle->register_stop_cleanup(c->lifecycle->user,Cleanup,c.get(),&c->cleanup);if(!Succeeded(status))return status;
        *output=c.release();return Ok();
    }catch(...){return Status(CABBIRD_STATUS_V1_UNAVAILABLE);}
}
CabbirdStatusV1 CABBIRD_CALL Start(void* raw) noexcept {
    try{
        auto& c=*static_cast<Context*>(raw);const auto title=c.text.Text("window.title","Adaptive Team Rotation");
        CabbirdWindowSpecV1 spec{sizeof(spec)};spec.id=StringView("chiyo-team-auto");spec.title=StringView(title);
        spec.initial_width=360;spec.initial_height=300;spec.minimum_width=100;spec.minimum_height=60;spec.maximum_width=8192;spec.maximum_height=8192;
        const auto status=c.windows->register_window(c.windows->user,&spec,&c.window);if(Succeeded(status))c.running.store(true);return status;
    }catch(...){return Status(CABBIRD_STATUS_V1_FAILED);}
}
CabbirdStatusV1 CABBIRD_CALL Stop(void* raw,std::uint32_t) noexcept {
    try{
        auto& c=*static_cast<Context*>(raw);c.running.store(false);auto status=c.config.Stop()?Ok():Status(CABBIRD_STATUS_V1_FAILED);
        const auto release=[&](CabbirdStatusV1 result){const bool ok=Succeeded(result)||result.code==CABBIRD_STATUS_V1_NOT_FOUND;if(!ok&&Succeeded(status))status=result;return ok;};
        if(c.cleanup.id&&release(c.lifecycle->unregister_stop_cleanup(c.lifecycle->user,c.cleanup)))c.cleanup={};
        if(c.window.id&&release(c.windows->release_window(c.windows->user,c.window)))c.window={};return status;
    }catch(...){return Status(CABBIRD_STATUS_V1_FAILED);}
}
void CABBIRD_CALL Unload(void* raw) noexcept {try{delete static_cast<Context*>(raw);}catch(...){}}
}
extern "C" CABBIRD_SDK_EXPORT CabbirdStatusV1 CABBIRD_CALL CabbirdPluginEntryV1(CabbirdPluginDescriptorV1* d){
    if(!d||d->struct_size<sizeof(*d)||d->api_major!=CABBIRD_PLUGIN_API_V1_MAJOR)return Status(CABBIRD_STATUS_V1_INVALID_ARGUMENT);
    *d={sizeof(*d),CABBIRD_PLUGIN_API_V1_MAJOR,CABBIRD_PLUGIN_API_V1_MINOR,StringView("local.chiyo-team-auto"),StringView("Adaptive Team Rotation"),StringView("qingsiweisan / CarolBicsi"),StringView("0.2.4"),Load,Start,Stop,Unload,Update,Draw};
    cabbird::plugins::usage::Attach(*d);
    return Ok();
}
