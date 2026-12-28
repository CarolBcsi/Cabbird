#pragma once

// Independent, non-modal community window. It neither invokes nor imitates
// an official game dialog. Expiration and acknowledgement survive reloads.
void DrawAdvisory(const CabbirdUiServiceV1* ui,Context& c) {
    if (!HAS_UI_FIELD(ui,begin_window) || !HAS_UI_FIELD(ui,end_window)) return;
    auto& s=c.notices;
    {
        std::scoped_lock lock(c.mutex);
        const auto until=c.query.advisoryUntil, now=c.clock.Now();
        const auto profile=s.data.profiles.find(s.live);
        if (!SessionReady(c) || !Sharing(c) || profile==s.data.profiles.end() ||
            !profile->second.alerts || !profile->second.informed || until<=now || until>now+1800) {
            s.showing=0;
            return;
        }
        if (until>s.data.lastAlert) {
            s.data.lastAlert=s.showing=until;
            NoticeChanged(c);
        }
        if (!s.showing) return;
    }
    int open=1;
    if (HAS_UI_FIELD(ui,set_next_window_size)) ui->set_next_window_size(ui->user,368,156,4u);
    const auto title=c.text.Text("case.alert_title","Azur Daily · Community alert")+"###skd-advisory";
    const bool visible=ui->begin_window(ui->user,StringView(title),&open,0)!=0;
    if (visible) {
        DailyLine(ui,StringView(c.text.Text("case.burst",
            "This region received several independent restriction reports in 30 minutes. Community data only. Check official notices.")));
        if (DailyButton(ui,c.text.Text("case.close","Dismiss"),false)) open=0;
    }
    ui->end_window(ui->user);
    if (!open) s.showing=0;
}

void DrawNoticeDisclosure(const CabbirdUiServiceV1* ui,Context& c,int page) {
    auto& service=c.notices;
    std::string owner;
    bool first{};
    {
        std::scoped_lock lock(c.mutex);
        if (c.waiting || service.unreadable || c.account.empty()) return;
        owner=PlayerKey(c,c.account);
        const auto it=service.data.profiles.find(owner);
        if (it==service.data.profiles.end()) return;
        auto& profile=it->second;
        if (profile.log && service.live==owner && service.lastPage!=page &&
            profile.activity.contains(service.liveDay)) {
            auto& activity=profile.activity.at(service.liveDay);
            const int group=page==12 ? 1 : page==10 || page==11 ? 4 : page==3 ? 3 :
                page==4 || !page ? 0 : 2;
            MarkActivity(activity,service.lastMinute,group,2);
            service.lastPage=page;
            ++service.version;
        }
        if (!profile.informed && Sharing(c)) service.reminder=owner;
        first=service.reminder==owner && Sharing(c);
    }
    if (!first) return;
    DailyLine(ui,StringView(c.text.Text("case.disclosure",
        "Community shares anonymous totals and confirmed restriction categories. Activity stays here. Change sharing in Community.")));
    JournalRow row(ui);
    const auto review=c.text.Text("case.settings","Review sharing"), done=c.text.Text("case.close","Dismiss");
    row.Next(review,true);
    const bool settings=DailyButton(ui,review+"##initial-notices",false);
    row.Next(done,false);
    const bool dismiss=DailyButton(ui,done+"##initial-done",false);
    {
        std::scoped_lock lock(c.mutex);
        if (c.account.empty() || PlayerKey(c,c.account)!=owner) return;
        if (!service.data.profiles.at(owner).informed) {
            service.data.profiles.at(owner).informed=true;
            NoticeChanged(c);
        }
        if (settings || dismiss) service.reminder.clear();
    }
    if (settings) { c.skdPage=4; service.showSettings=true; }
}

std::string ActivityMinute(int minute) {
    char out[16]{};
    std::snprintf(out,sizeof(out),"%02d:%02d",minute/60,minute%60);
    return out;
}

bool DrawNoticeSettings(const CabbirdUiServiceV1* ui,Context& c,const CommunityView& view) {
    auto& service=c.notices;
    if (DailyButton(ui,c.text.Text("case.settings","Restriction reports & privacy")+"##case-settings",service.showSettings))
        service.showSettings=!service.showSettings;
    if (!service.showSettings) return false;
    const auto line=[&](const std::string& msg){DailyLine(ui,StringView(msg));};
    skd_notice::Profile snapshot;
    std::string owner;
    bool error{};
    {
        std::scoped_lock lock(c.mutex);
        if (c.waiting || c.account.empty() || c.shareEpoch!=view.epoch) return true;
        owner=PlayerKey(c,c.account);
        const auto it=service.data.profiles.find(owner);
        error=service.failed || service.unreadable;
        if (it!=service.data.profiles.end()) snapshot=it->second;
    }
    if (error) line(c.text.Text("case.io","Local history error. Upload paused."));
    if (service.unreadable) return true;
    using Profile=skd_notice::Profile;
    const auto option=[&](const char* id,const char* label,bool Profile::*member) {
        bool value=snapshot.*member;
        const auto caption=(value ? c.text.Text("case.enabled","On") : c.text.Text("case.disabled","Off"))+" · "+c.text.Text(id,label)+"##"+id;
        if (!DailyButton(ui,caption,value)) return;
        std::scoped_lock lock(c.mutex);
        if (c.waiting || c.shareEpoch!=view.epoch || owner!=PlayerKey(c,c.account)) return;
        auto& p=service.data.profiles[owner];
        p.*member=!value;
        p.informed=true;
        if (member==&Profile::alerts) {
            service.nextRead=0;
            if (!p.alerts) service.showing=0;
        }
        if (member==&Profile::notices && !p.notices) CancelNotices(c,owner);
        if (member==&Profile::log) {
            service.live.clear();
            if (!p.log) p.categories=false;
        }
        if (!p.categories) {
            ++service.epoch;
            for (auto& item:p.cases) if (item.pending) {
                item.include=false;
                item.categories={};
            }
        }
        NoticeChanged(c);
    };
    if (view.joined) {
        option("case.auto","Report verified restrictions",&Profile::notices);
        option("case.alerts","Community alerts",&Profile::alerts);
    }
    option("case.local","Keep a local activity history",&Profile::log);
    if (view.joined && snapshot.log && snapshot.notices)
        option("case.groups","Include anonymous usage categories",&Profile::categories);
    line(c.text.Text("case.scope",
        "Reports contain a time range, duration, reason group and login status. Category sharing adds enabled/used flags. No UID, text or action log."));
    if (!snapshot.cases.empty()) {
        const auto& item=snapshot.cases.back();
        const auto status=item.sent ? c.text.Text("case.sent","Received") :
            item.pending ? c.text.Text("case.pending","Queued") : c.text.Text("case.private","Local");
        line(item.day+"   "+std::to_string(item.slot*3)+"–"+std::to_string(item.slot*3+3)+"h  "+
            c.text.Text(("reason."+std::to_string(item.reason)).c_str(),"?")+" · "+
            c.text.Text(("term."+std::to_string(item.term)).c_str(),"?")+" · "+status);
    }
    if (!snapshot.activity.empty()) {
        if (DailyButton(ui,c.text.Text("case.history","Local activity · 30 days"),service.showActivity))
            service.showActivity=!service.showActivity;
        if (service.showActivity) {
            if (cabbird::plugins::DrawPageControls(ui,c.text,snapshot.activity.size(),1,service.activityPage,"case-days")) return true;
            auto it=snapshot.activity.rbegin();
            std::advance(it,(std::min)(service.activityPage,snapshot.activity.size()-1));
            const auto& day=it->second;
            line(it->first+"   "+ActivityMinute(day.first)+" – "+ActivityMinute(day.last));
            constexpr std::size_t limit=16;
            if (cabbird::plugins::DrawPageControls(ui,c.text,day.events.size(),limit,service.eventPage,"activity-log")) return true;
            const auto first=service.eventPage*limit;
            for (std::size_t index=first;index<(std::min)(first+limit,day.events.size());++index) {
                const auto& row=day.events[day.events.size()-index-1];
                if (row[1]<0 || row[1]>11) continue;
                line(ActivityMinute(row[0])+"    "+ActivityName(c,row[1])+"   "+
                    (row[2]==1 ? c.text.Text("case.enabled","Enabled") :
                     row[2]==3 ? c.text.Text("case.disabled","Off") : c.text.Text("case.used","Used")));
            }
        }
    }
    return true;
}
