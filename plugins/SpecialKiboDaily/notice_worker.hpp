#pragma once

std::string NoticeFile(const Context& c) { return "community-notices-"+c.client+".json"; }

void ReadNoticeStore(Context& c) noexcept {
    if (!skd_share::KnownClient(c.client)) return;
    auto& service=c.notices;
    try {
        std::string bytes;
        const auto path=NoticeFile(c);
        switch (ReadState(c.storage,path,bytes)) {
            case StateRead::Missing: return;
            case StateRead::Failed: service.unreadable=true; return;
            default: break;
        }
        DailyRecords page;
        auto doc=ArchiveDocument(bytes);
        if (!ReadSegments(c,path,page,doc) || doc.at("version")!=1 || doc.at("region")!=c.client) {
            service.unreadable=true;
            return;
        }
        c.noticeParts=page.segments;
        service.data=doc.at("local").get<skd_notice::Store>();
        for (auto& [owner,p]:service.data.profiles) {
            if (doc.at("destination").get<std::string>()!=skd_share::Origin) {
                p.informed=false;
                for (auto& item:p.cases) item.pending=false;
            }
            for (auto& item:p.cases)
                if (item.pending && (!skd_share::Date(item.day) || item.receipt.size()!=32 ||
                    item.receipt.find_first_not_of("0123456789abcdef")!=std::string::npos))
                    service.unreadable=true;
        }
    } catch (...) { service.unreadable=true; }
}

// Worker and the drained stop path are the only file writers. Save the
// random retry key before issuing any request, including after reconnect.
bool SaveNotices(Context& c) noexcept {
    auto& s=c.notices;
    try {
        unsigned revision{};
        skd_notice::Store local;
        {
            std::scoped_lock lock(c.mutex);
            if (s.unreadable || s.saved==s.version) return true;
            local=s.data;
            revision=s.version;
        }
        const nlohmann::json doc{{"version",1},{"region",c.client},{"destination",skd_share::Origin},{"local",local}};
        const auto status=WritePlayer(c,NoticeFile(c),c.noticeParts,ArchiveBytes(doc.dump(),1));
        std::scoped_lock lock(c.mutex);
        s.failed=!Succeeded(status);
        if (!s.failed) s.saved=revision;
        return !s.failed;
    } catch (...) {
        std::scoped_lock lock(c.mutex);
        s.failed=true;
        return false;
    }
}

void CABBIRD_CALL NoticeTask(void* raw,CabbirdGenerationHandleV1 task) noexcept;

// Called with the journal mutex held.
void WakeNotices(Context& c,std::uint32_t delay) {
    auto& s=c.notices;
    if (!c.running || s.unreadable || s.task.id || !c.scheduler) return;
    CabbirdGenerationHandleV1 task{};
    if (Succeeded(c.scheduler->schedule(c.scheduler->user,delay,NoticeTask,&c,&task))) s.task=task;
}
void NoticeChanged(Context& c) {
    ++c.notices.version;
    WakeNotices(c,0);
}
bool CaseAllowed(const Context& c,const std::string& owner,const skd_notice::Profile& p) {
    return skd_share::Configured && skd_share::KnownClient(c.client) && !c.notices.unreadable &&
        p.informed && p.notices && c.grants.contains(owner) && !c.declined.contains(owner);
}
void CancelNotices(Context& c,const std::string& owner) {
    ++c.notices.epoch;
    auto it=c.notices.data.profiles.find(owner);
    if (it==c.notices.data.profiles.end()) return;
    for (auto& item:it->second.cases) item.pending=false;
    NoticeChanged(c);
}

void CABBIRD_CALL NoticeTask(void* raw,CabbirdGenerationHandleV1 task) noexcept {
    auto& c=*static_cast<Context*>(raw);
    auto& s=c.notices;
    try {
        {
            std::scoped_lock lock(c.mutex);
            if (task.id!=s.task.id || task.generation!=s.task.generation || !c.running) return;
        }
        const bool saved=SaveNotices(c);
        const auto now=skd_share::Now();
        std::string body;
        {
            std::scoped_lock lock(c.mutex);
            if (saved && s.saved==s.version && !s.post && c.running) {
                for (const auto& [owner,p]:s.data.profiles) {
                    if (!CaseAllowed(c,owner,p)) continue;
                    for (const auto& item:p.cases) {
                        if (!item.pending || item.sent || item.retry>now) continue;
                        body=item.Body(c.client,now);
                        s.posting=owner;
                        s.receipt=item.receipt;
                        s.post=std::make_unique<skd_share::Exchange>(s.epoch.load());
                        break;
                    }
                    if (s.post) break;
                }
            }
        }
        if (s.post) {
            if (s.post->epoch!=s.epoch) s.response=0;
            else if (!body.empty()) {
                if (!c.settings.Flush() || !s.post->BeginNotice(std::move(body),s.epoch)) s.response=0;
            } else if (!s.response) s.response=s.post->Poll();
            if (s.response && s.post->Close(0)) {
                std::scoped_lock lock(c.mutex);
                const auto status=*s.response;
                auto it=s.data.profiles.find(s.posting);
                if (it!=s.data.profiles.end()) {
                    for (auto& item:it->second.cases) if (item.receipt==s.receipt && item.pending) {
                        item.sent=status==204;
                        item.pending=!item.sent && status!=400 && status!=422 && status!=413 &&
                            now-item.seen<29*86400 && CaseAllowed(c,s.posting,it->second);
                        if (item.pending) {
                            ++item.attempts;
                            const auto backoff=(std::min)(3600u,5u << std::clamp(item.attempts,0,10));
                            item.retry=now+(status==429 ? std::clamp(s.post->retryAfter,30u,86400u) : backoff);
                        }
                        ++s.version;
                        break;
                    }
                }
                s.post.reset();
                s.response.reset();
            }
        }
        std::scoped_lock lock(c.mutex);
        s.task={};
        if (s.post) WakeNotices(c,75);
        else if (s.saved!=s.version) WakeNotices(c,saved ? 0u : 5000u);
        // Long backoffs are checked by the normal Game poll. Keeping the
        // scheduler slot free lets a different incident go out immediately.
    } catch (...) {
        std::scoped_lock lock(c.mutex);
        s.task={};
        s.failed=true;
        if (s.post) s.response=0;
        WakeNotices(c,5000);
    }
}

bool StopNotices(Context& c) {
    auto& s=c.notices;
    ++s.epoch;
    auto task=std::exchange(s.task,{});
    if (task.id) c.scheduler->cancel(c.scheduler->user,task);
    if (s.post && !s.post->Close(200)) return false;
    s.post.reset();
    s.response.reset();
    bool released=true;
    if (s.ipc && s.endpoint.id) {
        auto status=s.ipc->unregister_endpoint(s.ipc->user,s.endpoint);
        released=Succeeded(status) || status.code==CABBIRD_STATUS_V1_NOT_FOUND;
        if (released) s.endpoint={};
    }
    return SaveNotices(c) && released;
}

void MarkActivity(skd_notice::Activity& day,int minute,int category,int action) {
    // 1 enabled, 2 observed use, 3 disabled. Never infer use from enablement.
    constexpr int groups[]{0,1,2,3,4,5,6,7,6,2,2,3};
    if (action==1 || action==2) day.flags[groups[category]]|=unsigned(action);
    const auto last=std::find_if(day.events.rbegin(),day.events.rend(),[&](auto row){return row[1]==category;});
    if (last!=day.events.rend() && (*last)[2]==action && (action!=2 || (*last)[0]==minute)) return;
    day.events.push_back({minute,category,action});
}

CabbirdStatusV1 CABBIRD_CALL ReadSkillActivity(void* raw,const CabbirdIpcRequestContextV1* sender,
    CabbirdByteSpanV1 input,CabbirdMutableByteSpanV1 output,std::size_t* size) noexcept {
    using Report=cabbird::plugins::activity::Report;
    if (!sender || sender->struct_size<sizeof(*sender) || !sender->caller_plugin_id.data ||
        std::string_view(sender->caller_plugin_id.data,sender->caller_plugin_id.size)!="mayuzumi.kibo-skill-auto" ||
        !size || !input.data || input.size!=sizeof(Report) || !output.data || output.size<1)
        return MakeStatus(CABBIRD_STATUS_V1_INVALID_ARGUMENT);
    try {
        Report message{};
        std::memcpy(&message,input.data,sizeof(message));
        *size=1;
        output.data[0]=1;
        auto& c=*static_cast<Context*>(raw);
        auto& s=c.notices;
        std::scoped_lock lock(c.mutex);
        // No response leaks the player's journal or sharing preference.
        if (!SessionReady(c) || s.unreadable || s.live.empty() || s.lastMinute<0 ||
            c.account!=std::to_string(message.player)+"-"+std::to_string(message.display) ||
            PlayerKey(c,c.account)!=s.live || c.clock.CivilDay()!=s.liveDay) return Ok();
        auto& profile=s.data.profiles.at(s.live);
        if (!profile.log || !profile.informed || !profile.activity.contains(s.liveDay)) return Ok();
        auto& activity=profile.activity.at(s.liveDay);
        const auto before=activity.events.size();
        const auto wall=c.clock.Wall();
        const int minute=60*wall.wHour+wall.wMinute;
        for (int i=0;i<4;++i) {
            const unsigned flag=1u<<i;
            if ((s.enabled^message.enabled)&flag) MarkActivity(activity,minute,8+i,(message.enabled&flag) ? 1 : 3);
            if (message.used&flag) MarkActivity(activity,minute,8+i,2);
        }
        s.enabled=message.enabled;
        if (before!=activity.events.size()) NoticeChanged(c);
        return Ok();
    } catch (...) {return MakeStatus(CABBIRD_STATUS_V1_FAILED);}
}

void NoticeSession(Context& c,bool swept) {
    if (!skd_share::KnownClient(c.client)) return;
    skd_share::SummaryKey summary;
    std::uint64_t epoch{};
    {
        std::scoped_lock lock(c.mutex);
        auto& s=c.notices;
        if (s.unreadable || !SessionReady(c) || !c.clock.Synced()) { s.live.clear(); return; }
        const auto owner=PlayerKey(c,c.account);
        auto& p=s.data.profiles[owner];
        const auto day=c.clock.CivilDay();
        const auto wall=c.clock.Wall();
        const int minute=wall.wHour*60+wall.wMinute;
        const bool fresh=s.live!=owner || s.liveDay!=day;
        p.zone=c.clock.zone;
        if (p.log && (fresh || minute!=s.lastMinute || swept)) {
            while (p.activity.size()>=30 && !p.activity.contains(day)) p.activity.erase(p.activity.begin());
            auto& value=p.activity[day];
            const auto count=value.events.size();
            if (value.events.empty()) value.first=minute;
            if (fresh) {
                s.enabled=0;
                value.events.push_back({minute,0,1});
                value.flags[0]|=1;
                if (c.markersBound) MarkActivity(value,minute,1,1);
            }
            value.last=minute;
            if (swept) MarkActivity(value,minute,1,2);
            if (count!=value.events.size() || (minute%5==0 && minute!=s.lastMinute)) NoticeChanged(c);
            else if (minute!=s.lastMinute) ++s.version;
        }
        s.live=owner;
        s.liveDay=day;
        s.lastMinute=minute;
        const auto tick=GetTickCount64();
        if (p.alerts && p.informed && Sharing(c) && tick>=s.nextRead && SummaryAllowed(c)) {
            s.nextRead=tick+600000;
            summary={c.client,c.ledger.date,7,14};
            epoch=c.query.epoch.load();
        }
    }
    if (epoch) RequestSummary(c,summary,epoch);
}

std::optional<skd_notice::Signal> NoticeFromPage(rt::Runtime& r) {
    constexpr auto ui="Azur.Gameplay.UI.UIManager";
    const auto* shown=r.TryMethod(ui,"IsPageOpeningOrOpened","System.Boolean",{"System.String"},true);
    if (!shown) return {};
    for (auto caption:{"pageNetCommonTip","pageCommonTip"}) {
        auto* name=r.String(caption);
        if (!r.Value<bool>(r.Invoke(shown,nullptr,{name}))) continue;
        auto* page=r.Invoke(r.Method(ui,"GetPage","Azur.Gameplay.UI.Page",{"System.String"},true),nullptr,{name});
        if (!page) continue;
        auto* options=r.GetProperty(page,"options","Azur.Gameplay.UI.UIOptions");
        if (!options || r.TypeName(options)!="Lens.Gameplay.UI.PageCommonTipParams") continue;
        auto* message=r.Read<rt::Object*>(options,"txtContent","System.String");
        if (message) if (auto text=r.ReadString(message))
            if (auto signal=skd_notice::Parse(*text)) return signal;
    }
    return {};
}

bool RegisterNotice(Context& c,const skd_notice::Signal& signal,const std::string& key,GameClock clock) {
    auto& service=c.notices;
    if (service.unreadable || !skd_share::KnownClient(c.client)) return false;
    // The login page may precede myPlayerData. Only a unique previously
    // confirmed display UID in this region can own a pre-login report.
    std::string owner;
    for (const auto& [name,p]:service.data.profiles) {
        if (!name.starts_with(c.client+"-") || !name.ends_with("-"+signal.uid)) continue;
        if (!owner.empty()) return false;
        owner=name;
    }
    if (!key.empty() && PlayerKey(c,key)!=owner) return false;
    if (owner.empty()) return false;
    auto& p=service.data.profiles.at(owner);
    if (!clock.Synced() && p.zone>=-12 && p.zone<=14)
        clock={GameClock::Mono::now(),static_cast<double>(skd_share::Now()),p.zone};
    if (!clock.Synced()) return false;
    for (const auto& prior:p.cases) if (prior.deadline==signal.deadline) return false;
    skd_notice::Incident item;
    item.day=clock.CivilDay();
    item.slot=clock.Wall().wHour/3;
    item.context=owner==service.live && !key.empty() && SessionReady(c) ? 1 : 2;
    item.deadline=signal.deadline;
    item.seen=clock.Now();
    item.receipt=skd_share::NewId();
    item.term=signal.term;
    item.reason=signal.reason;
    item.start=signal.start;
    item.pending=!item.receipt.empty() && CaseAllowed(c,owner,p);
    item.include=item.pending && p.log && p.categories && p.activity.contains(item.day);
    if (item.include) item.categories=p.activity.at(item.day).flags;
    p.cases.push_back(std::move(item));
    NoticeChanged(c);
    return true;
}

void ObserveNotice(Context& c,rt::Runtime& r,const std::string& key,const GameClock& clock) noexcept {
    if (!skd_share::KnownClient(c.client)) return;
    try {
        const auto signal=NoticeFromPage(r);
        std::scoped_lock lock(c.mutex);
        auto& s=c.notices;
        if (signal) RegisterNotice(c,*signal,key,clock);
        if (key.empty()) s.live.clear();
        if (s.task.id || s.unreadable) return;
        const auto now=skd_share::Now();
        for (const auto& [owner,p]:s.data.profiles)
            if (CaseAllowed(c,owner,p) && std::ranges::any_of(p.cases,[&](const auto& item) {
                return item.pending && item.retry<=now;
            })) { WakeNotices(c,0); break; }
    } catch (...) {}
}
