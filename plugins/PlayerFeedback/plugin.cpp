// SPDX-License-Identifier: AGPL-3.0-only
#include "delivery.hpp"
#include "cabbird/clipboard.hpp"
#include "cabbird/sdk/localization.hpp"
#include "cabbird/sdk/services/plugin_state.h"
#include "cabbird/sdk/services/platform.h"
#include "cabbird/plugin_support/automation.hpp"
#include <shellapi.h>
#include <array>
#include <mutex>

namespace feedback {
namespace {
using namespace cabbird::sdk;
using cabbird::plugins::Status;
constexpr std::string_view Id="carolbcsi.player-feedback";
struct Form {
    std::array<char,201> title{};
    std::array<char,2049> problem{},steps{},expected{};
    int attach{1};
    Draft Read(bool feature) const {
        return {feature,!feature && attach!=0,title.data(),problem.data(),steps.data(),expected.data()};
    }
};
enum class Task { Idle, Preview, Send, Poll, Save, Web, Folder };
enum class Note { None, Failed, NoCli, Unknown, Browser, Copied, Saved, Published };
struct Context {
    explicit Context(const CabbirdHostApiV1* host):text(host){}
    Localizer text;
    const CabbirdWindowServiceV1* windows{};
    const CabbirdSchedulerServiceV1* scheduler{};
    CabbirdGenerationHandleV1 window{},pending{};
    fs::path state;
    std::mutex mutex;
    Form bug,request;
    Headings labels;
    bool feature{},stopped{},cli{};
    Task task{Task::Idle};
    Note note{Note::None};
    std::shared_ptr<const Report> preview;
    Delivery delivery;
    fs::path zip;
    std::string receipt;
};

void CABBIRD_CALL Work(void*,CabbirdGenerationHandleV1) noexcept;
void Schedule(Context& c,Task task) {
    if (c.stopped || c.task!=Task::Idle) return;
    c.task=task;
    c.note=Note::None;
    if (!Succeeded(c.scheduler->schedule(c.scheduler->user,task==Task::Poll?150:0,Work,&c,&c.pending))) {
        c.pending={};
        c.task=Task::Idle;
        c.note=task==Task::Poll?Note::Unknown:Note::Failed;
    }
}

// Scheduling hands the form to the worker. While it is busy the render
// callback only draws a status line, never waits for a file or child process.
void CABBIRD_CALL Work(void* raw,CabbirdGenerationHandleV1) noexcept {
    auto& c=*static_cast<Context*>(raw);
    std::unique_lock lock(c.mutex);
    if (c.stopped) return;
    c.pending={};
    const auto task=c.task;
    lock.unlock();
    Note note=Note::None;
    bool again=false;
    try {
        switch (task) {
        case Task::Preview: {
            const auto draft=(c.feature?c.request:c.bug).Read(c.feature);
            c.preview=std::make_shared<Report>(Prepare(draft,c.state,c.labels));
            c.cli=Installed();
            c.zip.clear();
            break;
        }
        case Task::Send:
            if (c.delivery.Start(*c.preview,c.state)) again=true;
            else note=Note::NoCli;
            break;
        case Task::Poll:
            if (const auto result=c.delivery.Poll()) {
                if (result->status==Outcome::Sent) {
                    c.receipt=result->url;
                    note=Note::Published;
                } else note=Note::Unknown;
            } else again=true;
            break;
        case Task::Save:
            c.zip=SaveZip(c.state,*c.preview);
            note=c.zip.empty()?Note::Failed:Note::Saved;
            break;
        case Task::Web:
            if (!cabbird::plugins::CopyClipboardUtf8(c.preview->body)) note=Note::Failed;
            else note=Browser(c.preview->WebUrl())?Note::Browser:Note::Copied;
            break;
        case Task::Folder:
            if (c.zip.empty() || reinterpret_cast<INT_PTR>(ShellExecuteW(nullptr,L"open",
                    c.zip.parent_path().c_str(),nullptr,nullptr,SW_SHOWNORMAL))<=32) note=Note::Failed;
            break;
        default: break;
        }
    } catch (...) {
        note=(task==Task::Poll || task==Task::Send)?Note::Unknown:Note::Failed;
    }
    lock.lock();
    c.note=note;
    c.task=Task::Idle;
    if (again) Schedule(c,Task::Poll);
}

void Draw(Context& c,const CabbirdUiServiceV1* ui) {
    std::lock_guard lock(c.mutex);
    if (c.stopped) return;
    const auto line=[&](std::string_view s){ui->text_wrapped(ui->user,StringView(s));};
    const auto button=[&](const std::string& s,bool enabled=true){
        return ui->button_enabled(ui->user,StringView(s),0,0,enabled?1:0)!=0;
    };
    const auto next=[&](){ui->same_line(ui->user,0,8);};
    const auto link=[&](const std::string& s,std::string_view url){
        ui->text_link(ui->user,StringView(s),StringView(url));
    };
    float width{},height{};
    ui->get_window_size(ui->user,&width,&height);
    if (c.task!=Task::Idle) {
        if (c.task==Task::Send || c.task==Task::Poll)
            line(c.text.Text("progress.send","Waiting for GitHub. Check Issues before retrying if you close the plugin."));
        else line(c.text.Text("progress.local","Preparing your feedback..."));
        return;
    }
    if (!c.receipt.empty()) {
        line(c.text.Text("result.sent","Published. You can follow replies on GitHub."));
        line(c.preview->title);
        link(c.text.Text("action.view","View issue"),c.receipt);
        if (button(c.text.Text("action.new","New draft"))) {
            (c.feature?c.request:c.bug)=Form{};
            c.preview.reset();
            c.receipt.clear();
            c.note=Note::None;
        }
        return;
    }
    line(c.text.Text("public","Public issue in CarolBcsi/Cabbird. Do not enter account IDs, passwords or private details."));
    if (c.note==Note::Failed)
        line(c.text.Text("result.failed","Action failed. Check the clipboard and folder permissions, then try again."));
    if (!c.preview) {
        const auto mode=[&](bool feature,const std::string& label){
            if (ui->button_selected(ui->user,StringView(label),0,0,c.feature==feature,1)) {
                c.feature=feature;
                c.note=Note::None;
            }
        };
        mode(false,c.text.Text("mode.bug","Report a bug"));
        next();
        mode(true,c.text.Text("mode.request","Request a feature"));
        auto& form=c.feature?c.request:c.bug;
        ui->separator(ui->user);
        const auto field=[&](const std::string& label,std::string_view id,auto& data){
            line(label);
            if (ui->set_next_item_width) ui->set_next_item_width(ui->user,-1.0f);
            ui->input_text(ui->user,StringView(id),data.data(),data.size(),0);
        };
        field(c.text.Text("field.title","Title *"),"##feedback-title",form.title);
        field(c.feature?c.text.Text("field.need","What would you like to do? *"):
            c.text.Text("field.problem","What happened? *"),"##feedback-body",form.problem);
        field(c.feature?c.text.Text("field.flow","How should it work?"):
            c.text.Text("field.steps","Steps to reproduce"),"##feedback-steps",form.steps);
        field(c.feature?c.text.Text("field.benefit","Who would benefit, and how?"):
            c.text.Text("field.expect","Expected result"),"##feedback-expect",form.expected);
        if (c.feature) line(c.text.Text("logs.none","Feature requests never read or attach logs."));
        else {
            ui->checkbox(ui->user,StringView(c.text.Text("logs.attach","Include filtered diagnostics")),&form.attach);
            if (form.attach) line(c.text.Text("logs.info","Preview recent errors, built-in plugin IDs and timing. Raw logs and saved data stay local."));
        }
        const auto draft=form.Read(c.feature);
        const bool valid=Valid(draft);
        if (!valid && !draft.title.empty() && !draft.problem.empty())
            line(c.text.Text("field.check","Check required fields and remove paths, mentions or secrets."));
        if (button(c.text.Text("action.preview","Preview issue"),valid)) {
            c.labels={
                c.feature?c.text.Text("preview.need","Use case"):c.text.Text("preview.problem","Observed behavior"),
                c.feature?c.text.Text("field.flow","How should it work?"):c.text.Text("field.steps","Steps to reproduce"),
                c.feature?c.text.Text("field.benefit","Who would benefit, and how?"):c.text.Text("field.expect","Expected result"),
                c.text.Text("preview.log","Filtered diagnostics")};
            Schedule(c,Task::Preview);
        }
        if (width>410) next();
        link(c.text.Text("action.issues","Browse issues"),Issues);
        return;
    }
    if (c.note==Note::Unknown || c.note==Note::Browser) {
        if (c.note==Note::Unknown)
            line(c.text.Text("result.unknown","No confirmed issue number. Check the issue list before sending again. You can also sign in on the web."));
        else line(c.text.Text("result.browser","Body copied. Replace the template with it in your browser and submit there."));
        link(c.text.Text("action.issues","Browse issues"),Issues);
    } else if (c.note==Note::Copied) {
        line(c.text.Text("result.copied","Body copied. Open GitHub to finish."));
        link(c.text.Text("action.open","Open form"),c.preview->WebUrl());
    } else if (c.note==Note::NoCli || !c.cli) {
        line(c.text.Text("result.nocli","Use your browser to submit. Direct submission needs GitHub CLI installed in Program Files and signed in."));
    }
    if (c.preview->noLog)
        line(c.text.Text("logs.empty","No usable diagnostics found. Only the text below will be shared."));
    ui->separator(ui->user);
    line(c.preview->title);
    if (ui->begin_child(ui->user,StringView("feedback-preview"),0,(std::clamp)(height*0.37f,110.f,440.f),1))
        line(c.preview->display);
    ui->end_child(ui->user);
    if (c.cli && c.note!=Note::Unknown && c.note!=Note::Browser && c.note!=Note::NoCli) {
        line(c.text.Text("direct","Publish the preview with the account signed in to GitHub CLI."));
        if (button(c.text.Text("action.send","Publish issue now"))) { Schedule(c,Task::Send);return; }
        if (width>510) next();
    }
    if (button(c.text.Text("action.web","Copy body and open GitHub"))) { Schedule(c,Task::Web);return; }
    if (button(c.text.Text("action.edit","Edit"))) { c.preview.reset(); c.note=Note::None;return; }
    next();
    if (button(c.text.Text("action.zip","Save ZIP"))) { Schedule(c,Task::Save);return; }
    if (!c.zip.empty()) {
        if (width>420) next();
        if (button(c.text.Text("action.folder","Open folder"))) Schedule(c,Task::Folder);
        line(c.text.Text("result.zip","Saved locally. You can drag the ZIP into a GitHub issue."));
        line(c.zip.filename().string());
    }
}

CabbirdStatusV1 CABBIRD_CALL Load(const CabbirdHostApiV1* host,void** out) noexcept {
    if (!host || !out) return Status(CABBIRD_STATUS_V1_INVALID_ARGUMENT);
    *out=nullptr;
    try {
        auto c=std::make_unique<Context>(host);
        const Host services(host);
        const auto* ui=services.Query<CabbirdUiServiceV1>(CABBIRD_UI_SERVICE_V1_ID).get();
        c->windows=services.Query<CabbirdWindowServiceV1>(CABBIRD_WINDOW_SERVICE_V1_ID).get();
        c->scheduler=services.Query<CabbirdSchedulerServiceV1>(CABBIRD_SCHEDULER_SERVICE_V1_ID).get();
        const auto* state=services.Query<CabbirdPluginStateServiceV1>(CABBIRD_PLUGIN_STATE_SERVICE_V1_ID).get();
        if (!ui || ui->struct_size<offsetof(CabbirdUiServiceV1,button_selected)+sizeof(ui->button_selected) ||
            !ui->text_wrapped || !ui->button_selected || !ui->button_enabled || !ui->same_line ||
            !ui->text_link || !ui->get_window_size || !ui->checkbox || !ui->input_text || !ui->separator ||
            !ui->begin_child || !ui->end_child || !state || !state->directory ||
            !c->windows || !c->windows->register_window || !c->windows->release_window ||
            !c->windows->begin || !c->windows->end ||
            !c->scheduler || !c->scheduler->schedule || !c->scheduler->cancel)
            return Status(CABBIRD_STATUS_V1_UNAVAILABLE);
        std::size_t size{};
        const auto query=state->directory(state->user,nullptr,&size);
        if ((!Succeeded(query) && query.code!=CABBIRD_STATUS_V1_BUFFER_TOO_SMALL) || size<2 || size>131072)
            return Status(CABBIRD_STATUS_V1_UNAVAILABLE);
        std::u8string path(size,0);
        if (!Succeeded(state->directory(state->user,reinterpret_cast<char*>(path.data()),&size)) ||
            path.back()!=0) return Status(CABBIRD_STATUS_V1_UNAVAILABLE);
        c->state=fs::path(path.c_str());
        *out=c.release();
        return Ok();
    } catch (...) { return Status(CABBIRD_STATUS_V1_FAILED); }
}
CabbirdStatusV1 CABBIRD_CALL Start(void* raw) noexcept {
    auto& c=*static_cast<Context*>(raw);
    try {
        const auto title=c.text.Text("window.title","Issues and suggestions");
        CabbirdWindowSpecV1 spec{sizeof(spec)};
        spec.id=StringView(Id);
        spec.title=StringView(title);
        spec.initial_width=560; spec.initial_height=515;
        spec.minimum_width=320; spec.minimum_height=260;
        spec.default_open=1;
        c.stopped=false;
        return c.windows->register_window(c.windows->user,&spec,&c.window);
    } catch (...) { return Status(CABBIRD_STATUS_V1_FAILED); }
}
void CABBIRD_CALL Render(void* raw,const CabbirdUiServiceV1* ui) noexcept {
    auto& c=*static_cast<Context*>(raw);
    try {
        if (!c.window.id) return;
        const cabbird::plugins::automation::WindowFrame frame(c.windows,c.window);
        if (frame) Draw(c,ui);
    } catch (...) {}
}
CabbirdStatusV1 CABBIRD_CALL Stop(void* raw,std::uint32_t) noexcept {
    auto& c=*static_cast<Context*>(raw);
    CabbirdGenerationHandleV1 task{};
    {
        std::lock_guard lock(c.mutex);
        c.stopped=true;
        task=c.pending;
        c.pending={};
    }
    if (task.id) c.scheduler->cancel(c.scheduler->user,task);
    if (c.window.id) {
        const auto result=c.windows->release_window(c.windows->user,c.window);
        c.window={};
        return result;
    }
    return Ok();
}
void CABBIRD_CALL Unload(void* raw) noexcept { delete static_cast<Context*>(raw); }
} // namespace
} // namespace feedback

CABBIRD_SDK_EXPORT CabbirdStatusV1 CABBIRD_CALL CabbirdPluginEntryV1(CabbirdPluginDescriptorV1* d) {
    using namespace cabbird::sdk;
    if (!d || d->struct_size<sizeof(*d) || d->api_major!=CABBIRD_PLUGIN_API_V1_MAJOR)
        return cabbird::plugins::Status(CABBIRD_STATUS_V1_INVALID_ARGUMENT);
    d->struct_size=sizeof(*d);
    d->api_minor=CABBIRD_PLUGIN_API_V1_MINOR;
    d->id=StringView(feedback::Id);
    d->name=StringView("Issues and suggestions");
    d->author=StringView("CarolBicsi");
    d->version=StringView("1.0.0");
    d->on_load=feedback::Load;
    d->on_start=feedback::Start;
    d->on_stop=feedback::Stop;
    d->on_unload=feedback::Unload;
    d->on_draw=feedback::Render;
    return Ok();
}
