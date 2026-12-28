// SPDX-License-Identifier: AGPL-3.0-only
// Original: mayuzumi (#281, 3df2634) | Native C++ port: CarolBicsi
#include "settings.hpp"
#include "../shared/daily_activity.hpp"
#include "native_fill.hpp"
#include "cabbird/sdk/plugin.h"
#include "cabbird/sdk/cpp.hpp"
#include "cabbird/plugin_support/responsive_list.hpp"
#include "cabbird/sdk/profile.hpp"
#include "cabbird/sdk/localization.hpp"
#include "cabbird/sdk/config_save_queue.hpp"
#include "cabbird/sdk/services/unity_method_hook.h"
#include "cabbird/sdk/services/game_lifecycle.h"
#include "cabbird/sdk/services/ui_resources.h"
#include <atomic>
#include <cstring>
#include <memory>
namespace {
using namespace cabbird::sdk;
using namespace ksa;
using Method = const n::MethodInfo*;
constexpr CabbirdStatusV1 Status(std::uint32_t code) noexcept {return {code,0,{}};}
template<class T> bool Service(const T* table,std::uint32_t version=1) {
    return table && table->struct_size>=sizeof(T) && table->service_version==version;
}
bool UiService(const CabbirdUiServiceV1* ui) {
    return ui && ui->struct_size >= offsetof(CabbirdUiServiceV1, combo) + sizeof(ui->combo) &&
           ui->service_version == 1;
}
struct Context {
    explicit Context(const CabbirdHostApiV1* host):text(host){}
    Localizer text; ConfigSaveQueue saves;
    const CabbirdCoreServiceV1* core{}; const CabbirdConfigServiceV1* config{};
    const CabbirdUiServiceV1* ui{}; const CabbirdWindowServiceV1* windows{};
    const CabbirdSchedulerServiceV1* scheduler{}; const CabbirdStorageServiceV1* storage{};
    const CabbirdIl2CppServiceV2* il2cpp{}; const CabbirdUnityMethodHookServiceV1* hooks{};
    const CabbirdGameLifecycleServiceV1* lifecycle{};
    CabbirdGenerationHandleV1 window{},cleanup{};
    CabbirdUnityMethodHookInfoV1 hook{sizeof(hook)}; Method syncMethod{};
    std::atomic<bool> cardsRequested{};
    bool cardIdsOpen{};
    double cardWait{}, refreshWait{};
    std::atomic<bool> refreshRequested{};
    std::atomic<bool> active{}; bool installNeeded{true};
    std::mutex mutex; Settings settings; Engine engine,display; std::deque<Action> actions;
    enum class Import { Idle, Reading, Ready, Applied, Failed };
    Import importState{Import::Idle};
    nlohmann::json pendingOverride;
    std::string pendingReport; bool reportScheduled{}; int reportResult{};
    std::unique_ptr<const SourceBook> sourceBook;
    Route route;
    Fill fill;
    const CabbirdIpcServiceV1* journal{};
    Account currentOwner{};
    int lastEnabled{-1};
    double nextStatus{};
    // Journeys are local, separate from the exportable settings.
    std::string region, traveler;
    std::map<std::string,std::set<int>> pointHistory;
    bool historyDamaged{}, pointsScheduled{};
    std::uint64_t pointRevision{}, writtenRevision{};
    CatalogSync catalog; n::Cache metadata; std::map<int,TaskRow> taskRows;
    double elapsed{},popupAt{-1}; bool changed{true}; std::string lastFailure;
};
std::atomic<Context*> observer{};
alignas(std::atomic_ref<std::uintptr_t>::required_alignment) std::uintptr_t originalSync{};
using Dispatch=void(CABBIRD_CALL*)(n::Object*,int,n::Object*,Method);
void Log(Context& c,std::string_view message) noexcept {
    try {if(c.core&&c.core->log)c.core->log(c.core->user,CABBIRD_CORE_LOG_LEVEL_V1_WARNING,StringView(message));}catch(...){}
}
void Failure(Context& c,std::string message) {
    if(c.lastFailure!=message){Log(c,message);c.lastFailure=message;}
    c.engine.Fail(std::move(message));
}
struct SyncWork {Context& c;n::Object* response;};
CabbirdStatusV1 CABBIRD_CALL CopySync(void* raw,const CabbirdIl2CppApiV2* api) noexcept {
    auto& w=*static_cast<SyncWork*>(raw);
    try {
        n::Runtime r(*api); Backend b(r,w.c.catalog,w.c.taskRows,w.c.popupAt);
        w.c.catalog.Copy(r,w.response,b.Owner()); return Ok();
    }catch(const std::exception& e){Log(w.c,e.what());return Status(CABBIRD_STATUS_V1_UNAVAILABLE);}
    catch(...){return Status(CABBIRD_STATUS_V1_UNAVAILABLE);}
}
void CABBIRD_CALL Observe(n::Object* self,int error,n::Object* response,Method method) noexcept {
    auto original=reinterpret_cast<Dispatch>(std::atomic_ref<std::uintptr_t>(originalSync).load(std::memory_order_acquire));
    auto pass=[&]() noexcept {try{if(original)original(self,error,response,method);}catch(...){}};
    auto* c=observer.load(std::memory_order_acquire); if(!c){pass();return;}
    CabbirdGenerationHandleV1 lease{};
    if(!Succeeded(c->hooks->begin_callback(c->hooks->user,c->hook.handle,&lease))){pass();return;}
    struct End {Context& c;CabbirdGenerationHandleV1 lease;~End(){try{c.hooks->end_callback(c.hooks->user,lease);}catch(...){}}} end{*c,lease};
    try {
        if(c->active.load()&&!error&&response&&(!(c->hook.flags&CABBIRD_UNITY_METHOD_HOOK_V1_INTERPRETED)||method==c->syncMethod)){
            SyncWork w{*c,response}; static_cast<void>(c->hooks->with_runtime(c->hooks->user,lease,CopySync,&w));
        }
    }catch(...){}
    pass(); // Exactly once, including all observation failures, before the response can be recycled
}
CabbirdStatusV1 ReleaseHook(Context& c) {
    if(!c.hook.handle.id)return Ok();
    auto result=c.hooks->release(c.hooks->user,c.hook.handle);
    if(Succeeded(result)||result.code==CABBIRD_STATUS_V1_NOT_FOUND){c.hook={sizeof(c.hook)};observer.store(nullptr);return Ok();}
    return result;
}
void Install(Context& c,n::Runtime& r) {
    constexpr auto type="Lens.Gameplay.UI.BattleParser";
    c.syncMethod=r.Method(type,"OnSocket_11020",Void,{Int,"Protocal.Cs.SCPetHandbookInfoSync"});
    CabbirdStringViewV1 args[]{StringView(Int),StringView("Protocal.Cs.SCPetHandbookInfoSync")};
    CabbirdUnityMethodHookRequestV1 req{sizeof(req)};
    req.method={sizeof(req.method),CABBIRD_UNITY_METHOD_V1_INSTANCE,StringView("GameAssembly.dll"),
        StringView(type),StringView("OnSocket_11020"),StringView(Void),args,std::size(args)};
    req.detour=reinterpret_cast<void*>(Observe);req.passthrough=&originalSync;req.label=StringView("mayuzumi.kibo-skill-auto.catalog");
    observer.store(&c); auto result=c.hooks->create(c.hooks->user,&req,&c.hook);
    if(!Succeeded(result)||!c.hook.handle.id){
        if(c.hook.handle.id)static_cast<void>(ReleaseHook(c));else observer.store(nullptr);
        std::string message="Native catalog observation unavailable";
        if(result.message.data)message.append(": ").append(result.message.data,result.message.size);
        throw std::runtime_error(message);
    }
}
void CABBIRD_CALL ExportReport(void* raw,CabbirdGenerationHandleV1) noexcept {
    auto& c=*static_cast<Context*>(raw);
    try {
        std::string report; {std::scoped_lock lock(c.mutex);report=std::move(c.pendingReport);c.reportScheduled=false;}
        auto result=c.storage->write_atomic(c.storage->user,StringView("dungeon_scan.txt"),
            {reinterpret_cast<const std::uint8_t*>(report.data()),report.size()});
        {std::scoped_lock lock(c.mutex);c.reportResult=Succeeded(result)?1:-1;}
        if(!Succeeded(result))Log(c,"Dungeon report storage write failed");
    }catch(...){Log(c,"Dungeon report export failed");}
}
void QueueReport(Context& c) {
    std::scoped_lock lock(c.mutex); c.pendingReport=c.engine.dungeonReport; c.reportResult=0;
    if(c.reportScheduled)return; CabbirdGenerationHandleV1 task{};
    const auto result=c.scheduler->schedule(c.scheduler->user,0,ExportReport,&c,&task);
    c.reportScheduled=Succeeded(result)&&task.id; if(!c.reportScheduled){c.reportResult=-1;Log(c,"Could not schedule dungeon report export");}
}
constexpr auto pointFile="capture-points-v1.json";
void ReadPoints(Context& c) noexcept {
    try {
        std::size_t size{};
        auto status=c.storage->read(c.storage->user,StringView(pointFile),{},&size);
        if (status.code==CABBIRD_STATUS_V1_NOT_FOUND) return;
        if ((Succeeded(status) || status.code==CABBIRD_STATUS_V1_BUFFER_TOO_SMALL) && size && size<=4194304) {
            std::string body(size,'\0');
            status=c.storage->read(c.storage->user,StringView(pointFile),
                {reinterpret_cast<std::uint8_t*>(body.data()),body.size()},&size);
            if (Succeeded(status) && size==body.size()) {
                auto doc=nlohmann::json::parse(body);
                auto seen=doc.at("visited").get<decltype(c.pointHistory)>();
                if (doc.at("points")==kCapturePointCount) {
                    for (const auto& [id,indices]:seen) for (int index:indices)
                        if (index<0 || index>=kCapturePointCount) throw std::runtime_error("Visit index");
                    c.pointHistory=std::move(seen);
                    return;
                }
            }
        }
    } catch (...) {}
    c.historyDamaged=true;
    Log(c,"Capture point history unavailable. Existing file preserved.");
}
bool FlushPoints(Context& c) noexcept {
    try {
        for (;;) {
            std::uint64_t revision{};
            decltype(c.pointHistory) snapshot;
            {
                std::scoped_lock lock(c.mutex);
                if (c.pointRevision==c.writtenRevision || c.historyDamaged) {c.pointsScheduled=false;return true;}
                revision=c.pointRevision;
                snapshot=c.pointHistory;
            }
            const auto body=nlohmann::json{{"points",kCapturePointCount},{"visited",snapshot}}.dump();
            const auto status=c.storage->write_atomic(c.storage->user,StringView(pointFile),
                {reinterpret_cast<const std::uint8_t*>(body.data()),body.size()});
            if (!Succeeded(status)) break;
            std::scoped_lock lock(c.mutex);
            c.writtenRevision=revision;
        }
    } catch (...) {}
    std::scoped_lock lock(c.mutex);
    c.pointsScheduled=false;
    return false;
}
void CABBIRD_CALL WritePoints(void* raw,CabbirdGenerationHandleV1) noexcept {
    auto& c=*static_cast<Context*>(raw);
    if (!FlushPoints(c)) Log(c,"Capture point history write failed");
}
void StorePoints(Context& c) {
    if (c.traveler.empty()) return;
    std::scoped_lock lock(c.mutex);
    auto& current=c.pointHistory[c.traveler];
    if (current==c.fill.Visited()) return;
    current=c.fill.Visited();
    ++c.pointRevision;
    if (c.pointsScheduled || c.historyDamaged || c.region.empty()) return;
    CabbirdGenerationHandleV1 handle{};
    c.pointsScheduled=Succeeded(c.scheduler->schedule(c.scheduler->user,0,WritePoints,&c,&handle)) && handle.id;
}
struct TickWork {Context& c;double dt;};
CabbirdStatusV1 CABBIRD_CALL GameWork(void* raw,const CabbirdIl2CppApiV2* api) noexcept {
    auto& w=*static_cast<TickWork*>(raw);auto& c=w.c;
    try {
        n::Runtime r(*api,&c.metadata);Game b(r,c.catalog,c.taskRows,c.popupAt,c.sourceBook,c.route);
        const auto owner = b.Owner();
        const bool ownerChanged = c.catalog.Owner(owner);
        Settings settings;std::deque<Action> actions;bool changed{};
        {std::scoped_lock lock(c.mutex);settings=c.settings;actions.swap(c.actions);changed=std::exchange(c.changed,false);}
        if (ownerChanged || !owner) {
            c.currentOwner=owner;
            c.lastEnabled=-1;
            c.traveler=owner ? c.region+"-"+std::to_string(owner.player)+"-"+std::to_string(owner.display) : "";
            c.engine = Engine{};
            c.fill = {};
            c.engine.Configure(settings);
            c.popupAt = -1;
            actions.clear();
        }
        else if(changed){
            const bool rescan=c.engine.options.excludeWorking!=settings.excludeWorking;
            c.engine.Configure(settings);if(rescan&&!c.engine.catalog.empty())c.engine.Scan(b,true);
        }
        c.refreshWait = std::max(0., c.refreshWait-w.dt);
        // Running batches already rescan at their own transaction boundaries.
        if (owner && !c.engine.running && !c.route.Active() && actions.empty() &&
            !c.engine.catalog.empty() && c.refreshWait == 0 && c.refreshRequested.exchange(false)) {
            c.refreshWait = 30;
            c.engine.Scan(b,true);
        }
        c.cardWait = std::max(0.,c.cardWait-w.dt);
        if (owner && c.cardWait==0 && c.cardsRequested.exchange(false)) {
            c.cardWait = 1;
            try { c.engine.stock=b.ReadCards(); }
            catch (const std::exception& e) {
                c.engine.stock.reset();
                if (c.lastFailure!=e.what()) { c.lastFailure=e.what(); Log(c,e.what()); }
            }
        }
        // The incremental preview is optional. A hook conflict must not
        // prevent direct, account-bound reads of the current store.
        if (owner && c.installNeeded) {
            c.installNeeded = false;
            try { Install(c,r); } catch (const std::exception& e) { Log(c,e.what()); }
        }
        if (c.route.Active() && c.engine.phase != Phase::Fill) actions.clear();
        for(auto action:actions){
            if (action == Action::Scan || action == Action::Probe) c.refreshWait = 30;
            if (action==Action::ResetPoints) {
                if (!c.engine.running && !c.route.Active()) { c.fill={}; StorePoints(c); }
                continue;
            }
            if ((action == Action::Start || action == Action::Acquire) && !c.engine.running) {
                c.fill={};
                std::scoped_lock lock(c.mutex);
                const auto it=c.pointHistory.find(c.traveler);
                if (it!=c.pointHistory.end()) c.fill.ResumePoints(it->second);
            }
            if(action==Action::Rebind){
                const auto status=ReleaseHook(c);if(!Succeeded(status))throw std::runtime_error("Catalog hook could not be released");
                c.engine=Engine{};c.engine.Configure(settings);c.metadata={};c.taskRows.clear();c.sourceBook.reset();c.installNeeded=true;
            } else if (action == Action::Probe && !c.engine.running) {
                c.engine.Command(Action::Scan,b);
                if (c.engine.acquisition) {
                    int count{};
                    const auto nearest = b.Nearby(*c.engine.acquisition,b.SceneStatus().position,{},&count);
                    c.engine.Notify(Event::Nearby,count,nearest ? nearest->name : std::string{});
                }
            }else {c.engine.Command(action,b);if(action==Action::Search)QueueReport(c);}
        }
        if (c.engine.phase == Phase::Fill) {
            const auto visited=c.fill.Visited().size();
            c.fill.Tick(c.engine,b,w.dt);
            if (visited!=c.fill.Visited().size()) StorePoints(c);
        }
        else c.engine.Tick(w.dt,b);
        if (c.journal && owner) {
            using namespace cabbird::plugins::activity;
            auto& run=c.engine;
            const auto enabled=std::uint16_t(Feature::Skill | (settings.autoCapture ? Capture : 0) |
                (settings.autoEvolve ? Evolve : 0) | (settings.autoHatch ? Incubate : 0));
            const auto used=std::uint16_t((run.usedSkill ? Feature::Skill : 0) | (run.usedCapture ? Capture : 0) |
                (run.usedEvolve ? Evolve : 0) | (run.usedIncubation ? Incubate : 0));
            c.nextStatus-=w.dt;
            if (used || enabled!=c.lastEnabled || c.nextStatus<=0) {
                Notify(c.journal,{owner.display,owner.player,enabled,used});
                c.lastEnabled=enabled;
                c.nextStatus=60;
                run.usedSkill=run.usedCapture=run.usedEvolve=run.usedIncubation=false;
            }
        }
        if (!c.engine.sourceError.empty() && c.engine.sourceError != c.lastFailure) {
            Log(c,c.engine.sourceError);
            c.lastFailure = c.engine.sourceError;
        }
        if (c.engine.phase != Phase::Fill && c.route.Active())
            c.route.Cancel(r,owner);
    } catch (const std::exception& e) {
        Failure(c,e.what());
        std::scoped_lock lock(c.mutex); c.actions.clear();
    } catch (...) {
        Failure(c,"Native Kibo skill action failed");
        std::scoped_lock lock(c.mutex); c.actions.clear();
    }
    if (c.engine.phase != Phase::Fill) {
        static_cast<void>(c.route.Release());
        c.engine.settling = c.route.Active();
    }
    {std::scoped_lock lock(c.mutex);c.display=c.engine;}
    return Ok();
}
void CABBIRD_CALL Update(void* raw,double dt) noexcept {
    auto& c=*static_cast<Context*>(raw); if(!c.active.load())return;
    try {
        c.elapsed+=std::isfinite(dt)?std::clamp(dt,0.,.5):0.;
        bool pending{};{std::scoped_lock lock(c.mutex);pending=!c.actions.empty()||c.changed;}
        if(!c.engine.running&&!c.installNeeded&&!pending&&c.elapsed<.25)return;
        TickWork w{c,c.elapsed}; c.elapsed=0;auto result=c.il2cpp->with_runtime_v2(c.il2cpp->user,GameWork,&w);
        if (!Succeeded(result)) {
            Failure(c,"Game runtime admission unavailable");
            static_cast<void>(c.route.Release());
            c.engine.settling = c.route.Active();
            std::scoped_lock lock(c.mutex);
            c.actions.clear(); c.display=c.engine;
        }
    }catch(...){Log(c,"Kibo skill update failed");}
}
void Enqueue(Context& c,Action action) {
    std::scoped_lock lock(c.mutex);
    if (action == Action::Stop) c.actions.clear();
    if (c.actions.empty()) c.actions.push_back(action);
}
void Persist(Context& c,const Settings& settings){
    {std::scoped_lock lock(c.mutex);c.settings=settings;c.changed=true;}
    if(!c.saves.Queue(Document(settings).dump()))Log(c,"Could not queue Kibo skill settings");
}
std::string Format(Context& c,const char* key,const char* english,std::initializer_list<std::string> args){
    std::vector<std::string_view> views;for(const auto& arg:args)views.push_back(arg);return c.text.Format(key,english,views);
}
void Print(Context& c,const CabbirdUiServiceV1* ui,const char* key,const char* english){ui->text_wrapped(ui->user,StringView(c.text.Text(key,english)));}
void Button(Context& c,const CabbirdUiServiceV1* ui,const char* key,const char* english,Action action,bool enabled=true){
    if(ui->button_enabled(ui->user,StringView(c.text.Text(key,english)),0,0,enabled))Enqueue(c,action);
}
void Combo(Context& c,const CabbirdUiServiceV1* ui,const char* key,const char* english,int& selected,
        const std::vector<std::pair<const char*,const char*>>& labels,bool& changed){
    std::vector<std::string> text;std::vector<CabbirdStringViewV1> views;
    for(const auto& [k,v]:labels)text.push_back(c.text.Text(k,v));for(const auto& v:text)views.push_back(StringView(v));
    auto index=static_cast<std::size_t>(selected);if(ui->combo(ui->user,StringView(c.text.Text(key,english)),views.data(),views.size(),&index)){selected=static_cast<int>(index);changed=true;}
}
void Input(Context& c,const CabbirdUiServiceV1* ui,const char* key,const char* english,std::string& value,bool& changed){
    std::array<char,513> buffer{};std::memcpy(buffer.data(),value.data(),std::min(value.size(),buffer.size()-1));
    if(ui->input_text(ui->user,StringView(c.text.Text(key,english)),buffer.data(),buffer.size(),0)){value=buffer.data();changed=true;}
}
void DrawProgress(Context& c, const CabbirdUiServiceV1* ui, const Engine& d) {
    if (d.running) {
        std::string stage;
        switch (d.phase) {
        case Phase::Idle: break;
        case Phase::Fill: stage = c.text.Text("phase.fill","Acquire missing Kibo"); break;
        case Phase::Swap: stage = c.text.Text("phase.swap", "Swap team"); break;
        case Phase::Enter: case Phase::AbyssEnter: stage = c.text.Text("phase.enter", "Enter"); break;
        case Phase::WaitDungeon: case Phase::AbyssReady: stage = c.text.Text("phase.load", "Load dungeon"); break;
        case Phase::Activate: stage = c.text.Text("phase.activate", "Activate combat"); break;
        case Phase::Cast: stage = c.text.Text("phase.cast", "Cast skills"); break;
        case Phase::Check: stage = c.text.Text("phase.check", "Check progress"); break;
        case Phase::Retry: case Phase::WaitRetry: stage = c.text.Text("phase.retry", "Retry"); break;
        case Phase::Exit: case Phase::Quit: stage = c.text.Text("phase.exit", "Exit"); break;
        case Phase::WaitWorld: case Phase::AbyssWorld: stage = c.text.Text("phase.world", "Return to world"); break;
        }
        const auto scene = d.scene.abyss ? c.text.Text("mode.abyss", "Abyss")
                         : d.scene.dungeon ? c.text.Text("mode.daily", "Daily")
                                           : c.text.Text("scene.world", "World");
        ui->text_wrapped(ui->user, StringView(Format(c, "stats.stage", "{0} / {1}", {scene,stage})));
        if (d.batch) {
            std::string names;
            for (const auto& slot : d.batch->slots) {
                if (!names.empty()) names += " / ";
                names += slot.name.empty() ? std::to_string(slot.species) : slot.name;
            }
            if (!names.empty()) ui->text_wrapped(ui->user, StringView(Format(c, "stats.batch", "Current batch: {0}", {names})));
        }
    }
}

void DrawNotices(Context& c, const CabbirdUiServiceV1* ui, const Engine& d) {
    if (d.notices.empty()) return;
    const bool child = ui->begin_child && ui->end_child;
    const bool visible = !child || cabbird::plugins::BeginResponsiveList(ui, "##ksa_logs", 1);
    struct EndChild {
        const CabbirdUiServiceV1* ui;
        ~EndChild() { if (ui) ui->end_child(ui->user); }
    } end{child ? ui : nullptr};
    if (!visible) return;
    const auto count = std::min<std::size_t>(40, d.notices.size());
    for (std::size_t i = 0; i < count; ++i) {
        const auto& notice = d.notices[d.notices.size() - 1 - i];
        const auto named = [&](const char* key,const char* english){
            ui->text_wrapped(ui->user,StringView(Format(c,key,english,{notice.name})));
        };
        switch (notice.event) {
        case Event::Evolving: named("event.evolving","Evolving to {0}"); break;
        case Event::Evolved: named("event.evolved","Evolution confirmed for {0}"); break;
        case Event::Moving: named("event.move","Moving to a spawn for {0}"); break;
        case Event::Transfer: named("event.transfer","Switching maps to find {0}"); break;
        case Event::Arrived: Print(c,ui,"event.arrived","Map loaded, resuming in 10 seconds"); break;
        case Event::CaptureSkipped: named("event.failed_capture","Capture of {0} failed. Two confirmed failures skip this species."); break;
        case Event::NoSpawn: named("event.empty","No eligible {0} at this point"); break;
        case Event::Catching: named("event.catch","Catching {0}"); break;
        case Event::Caught: named("event.caught","Confirmed {0} in inventory"); break;
        case Event::Hatch: named("event.hatch","Submitting an egg for {0}"); break;
        case Event::Queued: named("event.queued","Egg queued for {0}, check the hatchery after incubation"); break;
        case Event::Full: Print(c,ui,"event.full","Hatcheries full, checking again in 30 seconds"); break;
        case Event::MissingCard: Print(c,ui,"event.card","Restock the selected hatching cards"); break;
        case Event::Remaining:
            ui->text_wrapped(ui->user,StringView(Format(c,"event.left","{0} unfinished species, see Acquisition",{std::to_string(notice.value)})));
            break;
        case Event::Nearby:
            ui->text_wrapped(ui->user,StringView(Format(c,"event.nearby","Nearby targets {0}  {1}",{std::to_string(notice.value),notice.name})));
            break;
        case Event::Progress: ui->text_wrapped(ui->user,StringView(Format(c,"event.progress","Catalog gain: {0}",{std::to_string(notice.value)}))); break;
        case Event::Unconfirmed: ui->text_wrapped(ui->user,StringView(Format(c,"event.missed","Slot {0}: cast unconfirmed",{std::to_string(notice.value)}))); break;
        case Event::Complete: Print(c,ui,"event.complete","All active skill tasks completed"); break;
        case Event::SingleDone: Print(c,ui,"event.step","Step finished"); break;
        case Event::Swapped: Print(c,ui,"event.swapped","Formation confirmed"); break;
        case Event::Entered: Print(c,ui,"event.entered","Dungeon loaded"); break;
        case Event::Cast: Print(c,ui,"event.cast","Cast confirmed"); break;
        case Event::Stopped: Print(c,ui,"event.stop","Stopped"); break;
        case Event::ModeChanged: Print(c,ui,"event.mode","Mode changed"); break;
        case Event::Stalled: ui->text_wrapped(ui->user,StringView(Format(c,"event.stall","No progress for {0} runs",{std::to_string(notice.value)}))); break;
        }
    }
}
struct UiEnd {
    const CabbirdUiServiceV1* ui;
    void (CABBIRD_CALL *end)(void*);
    ~UiEnd() { end(ui->user); }
};
bool UnknownCard(const CaptureCards& cards) {
    return cards.fixed && std::find(CardIds.begin(),CardIds.end(),cards.fixed)==CardIds.end();
}
void Cards(Context& c,const CabbirdUiServiceV1* ui,const Engine& d,Settings& s,bool& changed) {
    c.cardsRequested.store(true);
    auto& cards = s.cards;
    const auto automatic=c.text.Text("set.ball_auto","Auto (current card, then highest stock)");
    if (ui->button_selected
            ? ui->button_selected(ui->user,StringView(automatic),0,0,!cards.fixed,1)
            : ui->button_enabled(ui->user,StringView(automatic),0,0,cards.fixed!=0)) {
        if (cards.fixed) { cards.fixed=0; changed=true; }
    }
    ui->same_line(ui->user,0,6);
    const auto ids=c.text.Text("card.numbers","Card IDs");
    if (ui->button_selected
            ? ui->button_selected(ui->user,StringView(ids),0,0,c.cardIdsOpen,1)
            : ui->button_enabled(ui->user,StringView(ids),0,0,1))
        c.cardIdsOpen=!c.cardIdsOpen;
    if (c.cardIdsOpen) {
        if (ui->input_uint32(ui->user,StringView(c.text.Text("set.ball_id","Fixed card ID (0 = auto)")),&cards.fixed,1,10)) {
            cards.fixed=std::min(cards.fixed,99999999u);
            changed=true;
        }
        Input(c,ui,"set.ball_list","Auto card IDs (comma separated)",cards.list,changed);
    }
    const auto fixed=std::find(CardIds.begin(),CardIds.end(),cards.fixed);
    if (cards.fixed && fixed==CardIds.end())
        Print(c,ui,"error.card_id","Enter a listed card ID");
    else if (!cards.fixed && !cards.Mask())
        Print(c,ui,"error.card_list","Use listed IDs separated by commas or spaces");
    else if (d.stock && !cards.Pick(0,*d.stock))
        Print(c,ui,"error.card","Select a capture card with remaining stock");
    const std::array<std::string,CardIds.size()> names{
        c.text.Text("card.1000001","Ordinary card"),c.text.Text("card.1000002","Curious card"),
        c.text.Text("card.1000003","Precious card"),c.text.Text("card.1000004","Shining card"),
        c.text.Text("card.1000005","Gilded card"),c.text.Text("card.1000006","Superb card"),
        c.text.Text("card.1000007","Exquisite card"),c.text.Text("card.1000008","Outstanding card"),
        c.text.Text("card.1000009","Flawless card"),c.text.Text("card.1000091","Prismatic card")};
    if (fixed!=CardIds.end()) {
        const auto slot=fixed-CardIds.begin();
        ui->text_wrapped(ui->user,StringView(Format(c,"card.fixed","Fixed: {0}. Auto filters apply in auto mode only",{names[slot]})));
    } else if (cards.list.empty())
        Print(c,ui,"set.allowed","Pick a name to fix that card. Auto can use all cards if none are checked");
    else
        Print(c,ui,"card.override","The ID list controls auto selection. Clear it to use the checkboxes");
    const auto mask=cards.Mask();
    if (!ui->begin_table(ui->user,StringView("##ksa_cards"),2,CABBIRD_UI_TABLE_V1_SIZING_STRETCH_PROP,0,0)) return;
    UiEnd table{ui,ui->end_table};
    for (std::size_t i=0;i<CardIds.size();++i) {
        ui->table_next_row(ui->user);
        ui->table_next_column(ui->user);
        const auto id=std::to_string(CardIds[i]);
        const auto label=(d.stock ? Format(c,"card.stock","{0} x{1}",{names[i],std::to_string((*d.stock)[i])}) : names[i])+"###pick"+id;
        const bool selectedCard = cards.fixed == CardIds[i];
        const auto pressed=ui->button_selected
            ? ui->button_selected(ui->user,StringView(label),0,0,selectedCard,1)
            : ui->button_enabled(ui->user,StringView(label),0,0,!selectedCard);
        if (pressed && !selectedCard) {
            cards.fixed=CardIds[i];
            changed=true;
        }
        ui->table_next_column(ui->user);
        const auto bit=1u<<i;
        if (!cards.list.empty()) {
            const auto state=(mask & bit) ? c.text.Text("card.in_list","In list") : c.text.Text("card.not_listed","Not listed");
            ui->text_wrapped(ui->user,StringView(c.cardIdsOpen ? state+"  "+id : state));
            continue;
        }
        const auto allow=c.text.Text("card.allow","Allow in auto")+(c.cardIdsOpen ? "  "+id : "")+"###allow-card-"+id;
        int selected=(cards.allowed & bit)!=0;
        if (ui->checkbox(ui->user,StringView(allow),&selected)) {
            cards.allowed = selected ? cards.allowed|bit : cards.allowed&~bit;
            changed=true;
        }
    }
}
void ShowCoverage(Context& c,const CabbirdUiServiceV1* ui,const Engine& d) {
    if (d.unverified) ui->text_wrapped(ui->user,StringView(Format(c,"stats.unverified",
        "No live task for {0} species. Open the catalog and rescan to verify remaining progress",
        {std::to_string(d.unverified)})));
}
void Controls(Context& c,const CabbirdUiServiceV1* ui,const Engine& d,Settings& s,bool& changed){
    if (s.FillEnabled()) {
        std::string steps;
        if (s.autoEvolve) steps = c.text.Text("spend.evolve", "Evolution materials");
        if (s.autoCapture) {
            if (!steps.empty()) steps += " / ";
            steps += c.text.Text("spend.capture", "Capture cards");
        }
        if (s.autoHatch) {
            if (!steps.empty()) steps += " / ";
            steps += c.text.Text("spend.hatch", "Eggs and hatching cards");
        }
        ui->text_wrapped(ui->user,StringView(Format(c, "spend.summary", "Acquisitions can spend {0}", {steps})));
    }
    if (ui->button_enabled(ui->user,StringView(c.text.Text("guide.title","Quick Start")),0,0,1)) {
        s.showGuide = !s.showGuide;
        changed = true;
    }
    Button(c,ui,"action.scan","Scan Catalog & Kibo",Action::Scan,!d.running && !d.settling);
    ui->same_line(ui->user,0,8);
    if (s.FillEnabled()) Button(c,ui,"action.start_fill","Start with selected acquisitions",Action::Start,!d.running && !d.settling);
    else Button(c,ui,"action.start","Start Workflow",Action::Start,!d.running && !d.settling);
    ui->same_line(ui->user,0,8);Button(c,ui,"action.stop","Stop",Action::Stop,d.running);
    if (d.running || !d.notices.empty() || d.runs || d.casts || d.stalls)
        ui->text_wrapped(ui->user,StringView(Format(c,"stats.runs","Runs: {0} | Confirmed casts: {1} | Stalls: {2}",{std::to_string(d.runs),std::to_string(d.casts),std::to_string(d.stalls)})));
    if(!s.farmMode && !d.resolvedName.empty())ui->text_wrapped(ui->user,StringView(Format(c,"stats.dungeon","Dungeon: {0} [{1}]",{d.resolvedName,std::to_string(d.Target())})));
    ShowCoverage(c,ui,d);
    if (d.observedOnly) Print(c,ui,"error.preview","Sync preview only; live catalog unavailable");
    if (d.incomplete) ui->text_wrapped(ui->user,StringView(Format(c,"error.incomplete",
        "Missing task chains for {0} eligible species; rescan",{std::to_string(d.incomplete)})));
    if (!d.sourceError.empty()) Print(c,ui,"error.sources","Acquisition data unavailable, rebind and scan again");
    if (d.settling) Print(c,ui,"error.settling","Resolve the previous capture before starting another run");
    if(!d.error.empty()){
        const bool catalog=d.error.find("catalog")!=std::string::npos;
        if (d.error.find("stall limit") != std::string::npos) Print(c,ui,"error.stall","Stopped: no catalog progress");
        else if (d.error.find("locked") != std::string::npos) Print(c,ui,"error.locked","Unlock the Abyss level first");
        else if (d.error.find("Search for") != std::string::npos) Print(c,ui,"error.dungeon","Change the dungeon keyword or enter a dungeon ID");
        else if (d.error.find("not confirmed") != std::string::npos)
            Print(c,ui,"error.confirm","Stopped without retrying, check inventory and the hatchery before restarting");
        else if (d.error.find("capture card") != std::string::npos)
            Print(c,ui,"error.card","Select a capture card with remaining stock");
        else if (d.error.find("hatchery") != std::string::npos)
            Print(c,ui,"error.hatchery","Check your hatchery and rescan");
        else if (d.error.find("overworld") != std::string::npos)
            Print(c,ui,"error.world","Return to the overworld before acquiring Kibo");
        else if (d.error.find("previous evolution") != std::string::npos)
            Print(c,ui,"error.evolution","Close the previous evolution result first");
        else if (catalog) Print(c,ui,"error.catalog","Live skill catalog incomplete; rescan before continuing");
        else Print(c,ui,"error.action","Action failed; see plugin log");
    }
    DrawProgress(c, ui, d);
    if (s.showGuide) {
        ui->text_wrapped(ui->user,StringView(c.text.Text("guide.step1",
            "1. Scan the catalog and review the planned batches. Working Kibo are excluded by default")));
        ui->text_wrapped(ui->user,StringView(c.text.Text("guide.step2",
            "2. Daily Entrust swaps overworld Kibo and exits after each run. Abyss uses a separate formation and retries until the batch changes")));
        ui->text_wrapped(ui->user,StringView(c.text.Text("guide.step3",
            "3. Start the workflow. Each batch casts skills in up to three slots. Allow duplicates to train multiple Kibo of one species")));
        ui->text_wrapped(ui->user,StringView(c.text.Text("guide.note",
            "Optional acquisitions spend resources after the last batch. Stop cancels future actions and leaves submitted requests to settle")));
    }
    ui->separator(ui->user);
    Combo(c,ui,"cfg.farm_mode","Mode",s.farmMode,{{"mode.daily","Daily Entrust"},{"mode.abyss","Abyss"}},changed);
    if(!s.farmMode){
        Input(c,ui,"cfg.keyword","Dungeon Keyword",s.dungeonKeyword,changed);
        changed|=ui->input_uint32(ui->user,StringView(c.text.Text("cfg.dungeon_id","Dungeon ID Override (0=auto)")),&s.dungeonIdOverride,1,100)!=0;
        Combo(c,ui,"cfg.enter_mode","Entry Route",s.enterMode,{{"enter.auto","Auto"},{"enter.multi","MultiCampaign"},{"enter.entrust","EnterEntrust"},{"enter.campaign","CampaignCreate"}},changed);
    }
    auto check=[&](const char* key,const char* fallback,bool& flag){int value=flag; if(ui->checkbox(ui->user,StringView(c.text.Text(key,fallback)),&value)){flag=value!=0;changed=true;}};
    check("cfg.exclude_working","Exclude Working Kibo",s.excludeWorking);
    check("cfg.allow_dup","Allow Same Species in Multiple Slots",s.allowDuplicateSpecies);
    check("cfg.evolve","Evolve eligible Kibo (uses materials)",s.autoEvolve);
    check("cfg.capture","Travel between maps, weaken and catch (uses cards)",s.autoCapture);
    check("cfg.hatch","Hatch missing Kibo (uses eggs and cards)",s.autoHatch);
    if (s.autoHatch) Print(c,ui,"cfg.hatch_limit","Up to one unlocked egg and its card per missing species");
    if (s.FillEnabled()) {
        ui->text_wrapped(ui->user,StringView(c.text.Text("cfg.sequence",
            "Repeat selected steps in the order shown, spending resources for each missing species")));
        Button(c,ui,"action.acquire","Run selected acquisitions only",Action::Acquire,!d.running && !d.settling && !changed);
    }
    auto number=[&](const char* key,const char* fallback,double& v,double lo,double hi){
        if(ui->input_double(ui->user,StringView(c.text.Text(key,fallback)),&v,.05,.5)){v=std::isfinite(v)?std::clamp(v,lo,hi):lo;changed=true;}
    };
    if (s.autoCapture) {
        number("cfg.spot_wait","Wait for a spawn (s)",s.spotWaitSeconds,1,60);
        Button(c,ui,"action.reset_points","Allow revisiting this character's capture points",Action::ResetPoints,!d.running && !d.settling);
    }
    number("cfg.swap_delay","Swap Delay (s)",s.swapDelay,.05,10);number("cfg.enter_wait","Entry Wait (s)",s.enterWait,.1,20);
    number("cfg.cast_delay","Cast Delay (s)",s.castDelay,.02,10);number("cfg.exit_wait","Exit Wait (s)",s.exitWait,.2,20);
    std::uint32_t stalls=static_cast<std::uint32_t>(s.stallLimit);
    if(ui->input_uint32(ui->user,StringView(c.text.Text("cfg.stall_limit","No-progress Limit")),&stalls,1,5)){s.stallLimit=static_cast<int>(std::clamp(stalls,1u,20u));changed=true;}
    check("cfg.show_debug_tab","Show Step Tests",s.showDebugTab);
    DrawNotices(c,ui,d);

}
std::string SourceLabel(Context& c,const Gap& gap) {
    if (gap.kind == Source::Gift) return c.text.Text("source.gift","Story or affinity gift");
    if (gap.kind == Source::Weekly) return c.text.Text("source.weekly","Weekly boss");
    if (gap.kind == Source::Periodic) return c.text.Text("source.periodic","Monday / Thursday Kibo");
    if (!gap.sources.empty()) return c.text.Text("source.evolve","Evolve");
    if (gap.world && !gap.hints.empty()) return c.text.Text("source.both","Catch or hatch");
    if (gap.world) return c.text.Text("source.catch","Catch");
    if (!gap.base.empty()) return c.text.Text("source.base","Hatch then evolve");
    if (gap.kind == Source::HatchOnly || !gap.hints.empty()) return c.text.Text("source.hatch","Hatch");
    if (!gap.parent.empty()) return c.text.Text("source.parent","Raise earlier form");
    return c.text.Text("source.unknown","Other source");
}
void SummaryLine(Context& c,const CabbirdUiServiceV1* ui,const Acquisition& plan) {
    ui->text_wrapped(ui->user,StringView(Format(c,"stats.source",
        "Unowned {0} | Can evolve {1} | Can catch {2} | Hatch only {3} | Eggs owned {4} (ready {5})",
        {std::to_string(plan.missing.size()),std::to_string(plan.evolvable),std::to_string(plan.capturable),
         std::to_string(plan.hatchOnly),std::to_string(plan.heldEggs),std::to_string(plan.withEggs)})));
}
std::string Percent(double fraction) {
    const auto value = static_cast<int>(std::lround(fraction*10000));
    const auto decimal = value % 100;
    auto text = std::to_string(value/100);
    if (decimal) text += "." + std::to_string(decimal+100).substr(1,decimal % 10 ? 2 : 1);
    return text;
}
void AcquisitionLog(Context& c,const CabbirdUiServiceV1* ui,const Engine& d) {
    Button(c,ui,"action.scan","Scan Catalog & Kibo",Action::Scan,!d.running && !d.settling);
    if (d.running) {
        ui->same_line(ui->user,0,8);
        Button(c,ui,"action.stop","Stop",Action::Stop);
    }
    if (!d.sourceError.empty()) Print(c,ui,"error.sources","Acquisition data unavailable, rebind and scan again");
    ShowCoverage(c,ui,d);
    if (!d.acquisition) {
        if (d.observedOnly) Print(c,ui,"error.preview","Sync preview only; live catalog unavailable");
        else if (d.incomplete) Print(c,ui,"error.catalog","Live skill catalog incomplete; rescan before continuing");
        else if (!d.catalog.empty() && !d.unverified && d.sourceError.empty()) Print(c,ui,"source.none","All remaining tasks have an owned Kibo");
        return;
    }
    const auto& plan = *d.acquisition;
    SummaryLine(c,ui,plan);
    const auto line = [&](const std::string& text){ui->text_wrapped(ui->user,StringView(text));};
    std::vector<const Gap*> ordered;
    for (const auto& [id,gap] : plan.missing) ordered.push_back(&gap);
    std::sort(ordered.begin(),ordered.end(),[](const Gap* a,const Gap* b) {
        return a->number != b->number ? a->number < b->number : a->species < b->species;
    });
    for (const auto category : {Source::Gift,Source::Weekly,Source::Periodic}) {
        std::string names;
        for (auto* gap : ordered) if (gap->kind == category) {
            if (!names.empty()) names += " / ";
            names += gap->name;
        }
        if (names.empty()) continue;
        switch (category) {
        case Source::Gift: line(Format(c,"hint.gift","Story or affinity gifts | {0}",{names})); break;
        case Source::Weekly: line(Format(c,"hint.weekly","Special bosses, one capture per week | {0}",{names})); break;
        case Source::Periodic: line(Format(c,"hint.periodic","Kibo refreshed on Mondays and Thursdays, also hatchable | {0}",{names})); break;
        default: break;
        }
    }
    for (auto* gap : ordered) {
        if (Manual(gap->kind)) continue;
        ui->separator(ui->user);
        line(Format(c,"hint.title","#{0}  {1}  |  {2}",{std::to_string(gap->number),gap->name,SourceLabel(c,*gap)}));
        if (!gap->parent.empty())
            line(Format(c,"hint.parent","From {0} at level {1} | eligible {2}",
                {gap->parent,std::to_string(gap->level),std::to_string(gap->sources.size())}));
        if (!gap->base.empty()) line(Format(c,"hint.first","Eggs for the earlier form {0}",{gap->base}));
        const auto limit = std::min<std::size_t>(5,gap->hints.size());
        for (std::size_t i=0; i<limit; ++i) {
            const auto& hint = gap->hints[i];
            auto description = Format(c,"hint.egg","{0} | base chance {1}% | ready {2} of {3}",
                {hint.name,Percent(hint.fraction),std::to_string(hint.idle),std::to_string(hint.owned)});
            if (!hint.choice.empty()) description = Format(c,"hint.box","{0} | choose from {1}",{description,hint.choice});
            line(description);
        }
        if (gap->hints.size()>limit)
            line(Format(c,"hint.other","{0} more egg types",{std::to_string(gap->hints.size()-limit)}));
    }
}
void Workflow(Context& c,const CabbirdUiServiceV1* ui,const Engine& d,Settings& s,bool& changed){
    Button(c,ui,"action.scan","Scan Catalog & Kibo",Action::Scan,!d.running && !d.settling);
    if (d.running) { ui->same_line(ui->user,0,8); Button(c,ui,"action.stop","Stop",Action::Stop); }
    const auto working = std::count_if(d.pets.begin(),d.pets.end(),[](const Pet& p){ return p.working; });
    ui->text_wrapped(ui->user,StringView(Format(c,"stats.inventory","Owned: {0} | Idle: {1} | Working: {2}",
        {std::to_string(d.pets.size()),std::to_string(d.pets.size()-working),std::to_string(working)})));
    int done{},missing{},todo{};for(const auto& e:d.catalog){done+=e.done;missing+=!e.done&&e.available.empty();todo+=!e.done&&!e.available.empty();}
    ui->text_wrapped(ui->user,StringView(Format(c,"stats.catalog","Catalog: {0} | Ready: {1} | Missing: {2} | Done: {3}",{std::to_string(d.catalog.size()),std::to_string(todo),std::to_string(missing),std::to_string(done)})));
    ShowCoverage(c,ui,d);
    if (d.acquisition) SummaryLine(c,ui,*d.acquisition);
    Combo(c,ui,"wf.view","Catalog View",s.view,{{"view.todo","Ready"},{"view.missing","Missing"},{"view.done","Done"},{"view.all","All"},{"view.unowned","Unowned"}},changed);
    Input(c,ui,"wf.filter","Filter by Name/ID",s.filter,changed);
    if (!s.filter.empty() && ui->button_enabled(ui->user,StringView(c.text.Text("wf.clear","Clear search")),0,0,1)) {
        s.filter.clear();
        changed = true;
    }
    const bool matches = std::any_of(d.catalog.begin(), d.catalog.end(),
        [&](const Entry& row){ return Visible(row,s.view,s.filter); });
    if (!matches) {
        if (d.catalog.empty()) Print(c,ui,"wf.empty","Scan the catalog to view tasks");
        else Print(c,ui,"wf.no_match","No matching tasks, change the view or search");
    }
    float width = 0, height = 0;
    if (ui->get_window_size) ui->get_window_size(ui->user,&width,&height);
    const float listHeight = std::clamp(height * .43f, 184.0f, 480.0f);
    const bool compact = width < 800;
    const auto pane = [&](const char* id, const auto& draw) {
        if (!ui->begin_child || !ui->end_child) { draw(); return; }
        const auto visible = ui->begin_child(ui->user,StringView(id),0,listHeight,0);
        UiEnd end{ui,ui->end_child};
        if (visible) draw();
    };
    if (matches) pane("##ksa_catalog_rows", [&] {
        if (compact) {
            for (const auto& e : d.catalog) if (Visible(e,s.view,s.filter)) {
                ui->separator(ui->user);
                const auto* gap = d.acquisition ? d.acquisition->Find(e.species) : nullptr;
                auto title = Format(c,"wf.species","{0}  #{1}",{e.name,std::to_string(e.species)});
                if (gap) title += " / " + SourceLabel(c,*gap);
                ui->text_wrapped(ui->user,StringView(title));
                ui->text_wrapped(ui->user,StringView(Format(c,"wf.summary","Progress {0}/{1} · Left {2} · Idle {3} · Working {4}",
                    {std::to_string(e.count),std::to_string(e.target),std::to_string(e.remaining),
                     std::to_string(e.available.size()),std::to_string(e.working)})));
            }
            return;
        }
        if(ui->begin_table(ui->user,StringView("##ksa_catalog"),7,CABBIRD_UI_TABLE_V1_NONE,0,0)){
            UiEnd table{ui,ui->end_table};
            ui->table_next_row(ui->user);
            for(const auto& label:std::array<std::pair<const char*,const char*>,7>{{{"col.kibo","Kibo"},{"col.id","ID"},{"col.progress","Progress"},{"col.remaining","Left"},{"col.idle","Idle"},{"col.working","Working"},{"col.source","Source"}}}){ui->table_next_column(ui->user);Print(c,ui,label.first,label.second);}
            for(const auto& e:d.catalog)if(Visible(e,s.view,s.filter)){
                ui->table_next_row(ui->user);
                for(const auto& cell:std::array<std::string,6>{e.name,std::to_string(e.species),Format(c,"wf.progress","{0}/{1}",{std::to_string(e.count),std::to_string(e.target)}),std::to_string(e.remaining),std::to_string(e.available.size()),std::to_string(e.working)}){ui->table_next_column(ui->user);ui->text_wrapped(ui->user,StringView(cell));}
                ui->table_next_column(ui->user);
                if (const auto* gap = d.acquisition ? d.acquisition->Find(e.species) : nullptr)
                    ui->text_wrapped(ui->user,StringView(SourceLabel(c,*gap)));
            }
        }
    });
    ui->separator(ui->user);
    ui->text_wrapped(ui->user,StringView(Format(c,"stats.plan","Batches: {0} | Planned runs: {1}",{std::to_string(d.plan.batches),std::to_string(d.plan.runs)})));
    if (d.plan.preview.empty()) return;
    if (d.plan.batches > static_cast<int>(d.plan.preview.size()))
        ui->text_wrapped(ui->user,StringView(Format(c,"wf.preview","Preview of the first {0} batches",{std::to_string(d.plan.preview.size())})));
    pane("##ksa_plan_rows", [&] {
        if (compact) {
            for (const auto& batch : d.plan.preview) {
                ui->separator(ui->user);
                ui->text_wrapped(ui->user,StringView(Format(c,"wf.batch","Batch {0} · {1} runs",
                    {std::to_string(batch.index),std::to_string(batch.runs)})));
                int index{};
                for (const auto& slot : batch.slots)
                    ui->text_wrapped(ui->user,StringView(Format(c,"wf.position","Slot {0} · {1} ({2}/{3})",
                        {std::to_string(++index),slot.name,std::to_string(slot.count),std::to_string(slot.target)})));
            }
            return;
        }
        if(ui->begin_table(ui->user,StringView("##ksa_plan"),5,CABBIRD_UI_TABLE_V1_NONE,0,0)){
            UiEnd table{ui,ui->end_table};
            ui->table_next_row(ui->user);
            for(const auto& label:std::array<std::pair<const char*,const char*>,5>{{{"col.batch","Batch"},{"col.slot1","Slot 1"},{"col.slot2","Slot 2"},{"col.slot3","Slot 3"},{"col.runs","Runs"}}}){ui->table_next_column(ui->user);Print(c,ui,label.first,label.second);}
            for(const auto& batch:d.plan.preview){
                ui->table_next_row(ui->user);ui->table_next_column(ui->user);ui->text_wrapped(ui->user,StringView(std::to_string(batch.index)));
                for(std::size_t i{};i<3;++i){ui->table_next_column(ui->user);if(i<batch.slots.size()){const auto& sl=batch.slots[i];ui->text_wrapped(ui->user,StringView(Format(c,"wf.slot","{0} ({1}/{2})",{sl.name,std::to_string(sl.count),std::to_string(sl.target)})));}}
                ui->table_next_column(ui->user);ui->text_wrapped(ui->user,StringView(std::to_string(batch.runs)));
            }
        }
    });
}
void CABBIRD_CALL ReadOverride(void* raw, CabbirdGenerationHandleV1) noexcept {
    auto& c = *static_cast<Context*>(raw);
    try {
        std::string bytes(16384, '\0');
        std::size_t size{};
        const auto result = c.storage->read(c.storage->user, StringView("override.json"),
            {reinterpret_cast<std::uint8_t*>(bytes.data()), bytes.size()}, &size);
        if (!Succeeded(result) || size > bytes.size()) throw std::runtime_error("Cannot read override.json");
        bytes.resize(size);
        auto patch = nlohmann::json::parse(bytes);
        if (!patch.is_object() || patch.empty()) throw std::runtime_error("Expected workflow settings");
        auto document = Document(Settings{});
        for (auto& [key, value] : patch.items()) {
            if (!document.contains(key) || key == "view" || key == "filter" || key == "showDebugTab" || key == "showGuide" ||
                key == "autoEvolve" || key == "autoCapture" || key == "autoHatch" ||
                key == "captureBall" || key == "ballList" || key == "allowedBalls")
                throw std::runtime_error("Unknown workflow setting");
            if (value.is_boolean() && (key == "excludeWorking" || key == "allowDuplicateSpecies"))
                value = int(value.get<bool>());
            document[key] = value;
        }
        // Config migration clamps old values. An explicit import must reject them instead.
        if (Document(ParseSettings(document.dump())) != document)
            throw std::runtime_error("Invalid workflow setting");
        std::scoped_lock lock(c.mutex);
        c.pendingOverride = std::move(patch);
        c.importState = Context::Import::Ready;
    } catch (...) {
        Log(c, "Could not read or validate Kibo skill override.json");
        std::scoped_lock lock(c.mutex);
        c.importState = Context::Import::Failed;
    }
}
void ImportWorkflow(Context& c, const CabbirdUiServiceV1* ui, bool running) {
    using Import = Context::Import;
    Import state;
    { std::scoped_lock lock(c.mutex); state = c.importState; }
    if (ui->button_enabled(ui->user, StringView(c.text.Text("action.override", "Load override.json")),
                           0, 0, !running && state != Import::Reading && state != Import::Ready)) {
        { std::scoped_lock lock(c.mutex); c.importState = Import::Reading; }
        CabbirdGenerationHandleV1 task{};
        if (!Succeeded(c.scheduler->schedule(c.scheduler->user, 0, ReadOverride, &c, &task)) || !task.id) {
            std::scoped_lock lock(c.mutex);
            c.importState = Import::Failed;
        }
    } else if (state == Import::Failed) {
        Print(c, ui, "override.failed", "Check override.json and stop the workflow before importing");
    } else if (state == Import::Applied) {
        Print(c, ui, "override.applied", "Settings imported from override.json");
    }
}
void Debug(Context& c,const CabbirdUiServiceV1* ui,const Engine& d,const Settings& s){
    if(!s.farmMode)Button(c,ui,"action.search_dungeon","Search & Export Dungeon Report",Action::Search,!d.running && !d.settling);
    ImportWorkflow(c,ui,d.running || d.settling);
    Button(c,ui,"action.probe","Check Nearby Missing Kibo",Action::Probe,!d.running && !d.settling);
    Button(c,ui,"action.rebind","Rebind Native Metadata",Action::Rebind,!d.running && !d.settling);
    if(!s.farmMode)Button(c,ui,"action.step_swap","Step: Swap First Batch",Action::StepSwap,!d.running && !d.settling);
    Button(c,ui,"action.step_enter","Step: Enter Dungeon",Action::StepEnter,!d.running && !d.settling);
    if(s.farmMode)Button(c,ui,"action.step_abyss_activate","Step: Activate Combat",Action::StepActivate,!d.running && !d.settling);
    Button(c,ui,"action.step_cast","Step: Cast Kibo Skills",Action::StepCast,!d.running && !d.settling);
    if(s.farmMode)Button(c,ui,"action.step_abyss_retry","Step: Retry Abyss",Action::StepRetry,!d.running && !d.settling);
    Button(c,ui,"action.step_exit","Step: Exit Dungeon",Action::StepExit,!d.running && !d.settling);
    int result{};{std::scoped_lock lock(c.mutex);result=c.reportResult;}
    if (!d.notices.empty() && d.notices.back().event==Event::Nearby) {
        const auto& n = d.notices.back();
        ui->text_wrapped(ui->user,StringView(Format(c,"event.nearby","Nearby targets {0}  {1}",{std::to_string(n.value),n.name})));
    }
    if(result>0)Print(c,ui,"report.saved","Report saved: dungeon_scan.txt");else if(result<0)Print(c,ui,"report.failed","Report export failed; see plugin log");
}
void CABBIRD_CALL Draw(void* raw,const CabbirdUiServiceV1* ui) noexcept {
    auto& c=*static_cast<Context*>(raw);try{
        if(!c.active.load()||!UiService(ui)||!c.window.id)return;
        CabbirdWindowStateV1 state{sizeof(state)};if(!Succeeded(c.windows->state(c.windows->user,c.window,&state))||!state.open)return;
        int visible{};if(!Succeeded(c.windows->begin(c.windows->user,c.window,0,&visible)))return;
        struct End{Context& c;~End(){c.windows->end(c.windows->user,c.window);}}end{c};if(!visible)return;
        Engine d; Settings s; bool changed{};
        {
            std::scoped_lock lock(c.mutex);
            c.refreshRequested = true;
            d = c.display;
            s = c.settings;
            if (c.importState == Context::Import::Ready) {
                if (d.running || d.settling || !c.actions.empty()) {
                    c.importState = Context::Import::Failed;
                } else {
                    auto document = Document(s);
                    document.update(c.pendingOverride);
                    s = ParseSettings(document.dump());
                    c.cardIdsOpen=!s.cards.list.empty() || UnknownCard(s.cards);
                    changed = true;
                    c.importState = Context::Import::Applied;
                }
                c.pendingOverride.clear();
            }
        }
        if(ui->begin_tab_bar(ui->user,StringView("##ksa_tabs"),CABBIRD_UI_TAB_BAR_V1_FITTING_POLICY_SCROLL)){
            UiEnd bar{ui,ui->end_tab_bar};
            const auto tab = [&](const std::string& label, auto render) {
                if (!ui->begin_tab_item(ui->user,StringView(label),nullptr,0,1)) return;
                UiEnd item{ui,ui->end_tab_item};
                render();
            };
            tab(c.text.Text("tab.control","Overview & Control"),[&]{Controls(c,ui,d,s,changed);});
            tab(c.text.Text("tab.workflow","Catalog & Workflow"),[&]{Workflow(c,ui,d,s,changed);});
            tab(c.text.Text("tab.cards","Star-knot cards"),[&]{Cards(c,ui,d,s,changed);});
            tab(c.text.Text("tab.acquisition","Acquisition"),[&]{AcquisitionLog(c,ui,d);});
            if (s.showDebugTab) tab(c.text.Text("tab.debug","Step Tests"),[&]{Debug(c,ui,d,s);});
        }if(changed)Persist(c,ParseSettings(Document(s).dump()));
    }catch(...){Log(c,"Kibo skill UI failed");}
}
CabbirdStatusV1 CABBIRD_CALL CancelCapture(void* raw,const CabbirdIl2CppApiV2* api) noexcept {
    auto& c = *static_cast<Context*>(raw);
    try {
        n::Runtime r(*api,&c.metadata);
        Backend b(r,c.catalog,c.taskRows,c.popupAt);
        return c.route.Cancel(r,b.Owner()) ? Ok() : Status(CABBIRD_STATUS_V1_FAILED);
    } catch (...) { return Status(CABBIRD_STATUS_V1_FAILED); }
}
CabbirdStatusV1 CABBIRD_CALL Cleanup(void* raw) noexcept {
    auto& c = *static_cast<Context*>(raw);
    try {
        c.active.store(false);
        c.engine.Stop();
        const bool released = c.route.Release();
        if (c.route.capture.Owned())
            return c.il2cpp->with_runtime_v2(c.il2cpp->user,CancelCapture,&c);
        return released ? Ok() : Status(CABBIRD_STATUS_V1_FAILED);
    } catch (...) { return Status(CABBIRD_STATUS_V1_FAILED); }
}
CabbirdStatusV1 CABBIRD_CALL Load(const CabbirdHostApiV1* host,void** output) noexcept {
    if(!host||!output)return Status(CABBIRD_STATUS_V1_INVALID_ARGUMENT);*output=nullptr;
    try {
        auto c=std::make_unique<Context>(host);Host h(host);
        c->route.player=h.Query<CabbirdUnityPlayerServiceV1>(CABBIRD_UNITY_PLAYER_SERVICE_V1_ID).get();
        c->route.teleport=h.Query<CabbirdUnityPlayerTeleportServiceV1>(CABBIRD_UNITY_PLAYER_TELEPORT_SERVICE_V1_ID).get();
        c->route.motion=h.Query<CabbirdUnityPlayerMotionServiceV1>(CABBIRD_UNITY_PLAYER_MOTION_SERVICE_V1_ID).get();
        if (!Service(c->route.player) || !c->route.player->snapshot ||
            !Service(c->route.teleport) || !c->route.teleport->teleport || !c->route.teleport->state ||
            !Service(c->route.motion) || !c->route.motion->acquire || !c->route.motion->release)
            return Status(CABBIRD_STATUS_V1_UNAVAILABLE);
        const auto ipc=h.Query<CabbirdIpcServiceV1>(CABBIRD_IPC_SERVICE_V1_ID);
        if (ipc && ipc->struct_size>=sizeof(CabbirdIpcServiceV1) && ipc->invoke) c->journal=ipc.get();
        c->core=h.Query<CabbirdCoreServiceV1>(CABBIRD_CORE_SERVICE_V1_ID).get();
        c->ui=h.Query<CabbirdUiServiceV1>(CABBIRD_UI_SERVICE_V1_ID).get();
        c->windows=h.Query<CabbirdWindowServiceV1>(CABBIRD_WINDOW_SERVICE_V1_ID).get();
        c->config=h.Query<CabbirdConfigServiceV1>(CABBIRD_CONFIG_SERVICE_V1_ID).get();
        c->storage=h.Query<CabbirdStorageServiceV1>(CABBIRD_STORAGE_SERVICE_V1_ID).get();
        c->scheduler=h.Query<CabbirdSchedulerServiceV1>(CABBIRD_SCHEDULER_SERVICE_V1_ID).get();
        c->il2cpp=h.Query<CabbirdIl2CppServiceV2>(CABBIRD_IL2CPP_SERVICE_V2_ID,CABBIRD_IL2CPP_SERVICE_V2_VERSION).get();
        c->hooks=h.Query<CabbirdUnityMethodHookServiceV1>(CABBIRD_UNITY_METHOD_HOOK_SERVICE_V1_ID).get();
        c->lifecycle=h.Query<CabbirdGameLifecycleServiceV1>(CABBIRD_GAME_LIFECYCLE_SERVICE_V1_ID).get();
        if(!Service(c->core)||!UiService(c->ui)||!Service(c->windows)||!Service(c->config)||!Service(c->storage)||
            !Service(c->scheduler)||!Service(c->il2cpp,2)||!Service(c->hooks)||!Service(c->lifecycle))return Status(CABBIRD_STATUS_V1_UNAVAILABLE);
        if(!c->core->log||!c->windows->state||!c->windows->begin||!c->windows->end||!c->windows->register_window||!c->windows->release_window||
            !c->config->register_schema||!c->config->read||!c->config->write_atomic||!c->storage->read||!c->storage->write_atomic||!c->scheduler->schedule||
            !c->il2cpp->with_runtime_v2||!c->hooks->create||!c->hooks->release||!c->hooks->refresh||!c->hooks->begin_callback||
            !c->hooks->end_callback||!c->hooks->with_runtime||!c->lifecycle->register_stop_cleanup||!c->lifecycle->unregister_stop_cleanup)return Status(CABBIRD_STATUS_V1_UNAVAILABLE);
        const auto profile = LoadProfile(h,"compatibility.profile.json",
            {"ap","GameAssembly.dll","il2cpp","mayuzumi.kibo-skill-auto.v1"});
        if (!profile) { Log(*c,profile.error()); return Status(CABBIRD_STATUS_V1_UNAVAILABLE); }
        try {
            const auto& layout = profile.value();
            c->route.aura.Configure({layout.Value("elementId",INT32_MAX),layout.Value("formulaId",INT32_MAX),
                layout.Value("blockedPetId",INT32_MAX),layout.Value("blockedConfigId",INT32_MAX),
                layout.Value("rarePetRarity",INT32_MAX)});
        } catch (const std::exception& e) { Log(*c,e.what()); return Status(CABBIRD_STATUS_V1_UNAVAILABLE); }
        const auto* u=c->ui;
        if(!u->combo||!u->input_text||!u->input_uint32||!u->input_double||!u->checkbox||!u->button_enabled||!u->text||!u->text_wrapped||!u->same_line||!u->separator||!u->begin_table||!u->end_table||!u->table_next_row||!u->table_next_column||!u->begin_tab_bar||!u->end_tab_bar||!u->begin_tab_item||!u->end_tab_item)return Status(CABBIRD_STATUS_V1_UNAVAILABLE);
        const auto schema=SettingsSchema();CabbirdGenerationHandleV1 handle{};
        auto result=c->config->register_schema(c->config->user,StringView(ConfigId),ConfigVersion,{reinterpret_cast<const std::uint8_t*>(schema.data()),schema.size()},&handle);if(!Succeeded(result))return result;
        std::uint32_t version{};std::size_t size{};result=c->config->read(c->config->user,StringView(ConfigId),&version,{},&size);
        if((Succeeded(result)||result.code==CABBIRD_STATUS_V1_BUFFER_TOO_SMALL)&&size&&size<=16384&&version==ConfigVersion){
            std::string document(size,'\0');result=c->config->read(c->config->user,StringView(ConfigId),&version,{reinterpret_cast<std::uint8_t*>(document.data()),document.size()},&size);
            if(!Succeeded(result)||size>document.size()||version!=ConfigVersion)return Status(CABBIRD_STATUS_V1_FAILED);document.resize(size);c->settings=ParseSettings(document);
            c->cardIdsOpen=!c->settings.cards.list.empty() || UnknownCard(c->settings.cards);
        }else if(result.code!=CABBIRD_STATUS_V1_NOT_FOUND)return Status(CABBIRD_STATUS_V1_FAILED);
        const auto region=h.Query<CabbirdProfileServiceV1>(CABBIRD_PROFILE_SERVICE_V1_ID);
        if (region && region->struct_size>=offsetof(CabbirdProfileServiceV1,client)+sizeof(region->client) && region->client) {
            CabbirdStringViewV1 name{};
            if (Succeeded(region->client(region->user,&name)) && name.data)
                c->region.assign(name.data,name.size);
        }
        if (!c->region.empty()) ReadPoints(*c);
        c->saves.Bind(host,c->config,ConfigId,ConfigVersion);*output=c.release();return Ok();
    }catch(...){return Status(CABBIRD_STATUS_V1_FAILED);}
}
CabbirdStatusV1 CABBIRD_CALL Start(void* raw) noexcept {
    auto& c=*static_cast<Context*>(raw);try{
        const auto title=c.text.Text("window.title","Kibo Skill Auto");CabbirdWindowSpecV1 spec{sizeof(spec)};
        spec.id=StringView("kibo-skill-auto");spec.title=StringView(title);spec.initial_width=740;spec.initial_height=620;
        spec.minimum_width=420;spec.minimum_height=360;spec.maximum_width=8192;spec.maximum_height=8192;spec.default_open=1;
        auto result=c.windows->register_window(c.windows->user,&spec,&c.window);if(!Succeeded(result))return result;
        result=c.lifecycle->register_stop_cleanup(c.lifecycle->user,Cleanup,&c,&c.cleanup);
        if(!Succeeded(result)){c.windows->release_window(c.windows->user,c.window);c.window={};return result;}
        c.active.store(true);return Ok();
    }catch(...){return Status(CABBIRD_STATUS_V1_FAILED);}
}
CabbirdStatusV1 CABBIRD_CALL Stop(void* raw,std::uint32_t) noexcept {
    auto& c=*static_cast<Context*>(raw);try{
        c.active.store(false);
        cabbird::plugins::activity::Notify(c.journal,{c.currentOwner.display,c.currentOwner.player,0,0});
        auto result=ReleaseHook(c);
        if ((!c.route.Release() || c.route.capture.Owned()) && Succeeded(result)) result=Status(CABBIRD_STATUS_V1_FAILED);
        if(c.cleanup.id){auto status=c.lifecycle->unregister_stop_cleanup(c.lifecycle->user,c.cleanup);if(Succeeded(status)||status.code==CABBIRD_STATUS_V1_NOT_FOUND)c.cleanup={};else if(Succeeded(result))result=status;}
        if(!c.region.empty() && !FlushPoints(c) && Succeeded(result)) result=Status(CABBIRD_STATUS_V1_FAILED);
        if(!c.saves.Flush()&&Succeeded(result))result=Status(CABBIRD_STATUS_V1_FAILED);
        if(c.window.id){auto status=c.windows->release_window(c.windows->user,c.window);if(Succeeded(status)||status.code==CABBIRD_STATUS_V1_NOT_FOUND)c.window={};else if(Succeeded(result))result=status;}
        return result;
    }catch(...){return Status(CABBIRD_STATUS_V1_FAILED);}
}
void CABBIRD_CALL Unload(void* raw) noexcept {try{delete static_cast<Context*>(raw);}catch(...){}}
}
CABBIRD_SDK_EXPORT CabbirdStatusV1 CABBIRD_CALL CabbirdPluginEntryV1(CabbirdPluginDescriptorV1* descriptor){
    if(!descriptor||descriptor->struct_size<sizeof(*descriptor)||descriptor->api_major!=CABBIRD_PLUGIN_API_V1_MAJOR)return Status(CABBIRD_STATUS_V1_INVALID_ARGUMENT);
    *descriptor={sizeof(*descriptor),CABBIRD_PLUGIN_API_V1_MAJOR,CABBIRD_PLUGIN_API_V1_MINOR,StringView("mayuzumi.kibo-skill-auto"),StringView("Kibo Skill Auto"),StringView("mayuzumi / z1364525045 / Stars426 / CarolBicsi"),StringView("1.2.8"),Load,Start,Stop,Unload,Update,Draw};return Ok();
}
