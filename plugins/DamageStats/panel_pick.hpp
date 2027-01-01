// SPDX-License-Identifier: AGPL-3.0-only
#pragma once

// This is a local pick, not an export of a party or a battle. Only the
// current fight's in-memory preview can propose a permanent roster read.
void CABBIRD_CALL PickCompleted(void* raw,CabbirdGenerationHandleV1,CabbirdStatusV1 status,
                                CabbirdByteSpanV1 response) noexcept {
    auto& c=*static_cast<Context*>(raw);
    c.pickState.store(Succeeded(status) && response.data && response.size==1 && response.data[0]==1?2:3);
}

void PickPanel(Context& c,const damage_stats::Encounter& e,const damage_stats::Build* selected) {
    namespace link=cabbird::plugins::panel_link;
    if(!c.panelIpc || !c.panelIpc->invoke_async || c.selected>=c.history.size() ||
       !e.local_observation || e.manual_export || e.local_player_id.empty())return;
    const auto& doc=*c.history[c.selected];
    const auto account=c.accountHero.load();
    const auto now=GetTickCount64();
    if(!doc.preview || &doc.encounter!=&e || !doc.previewStart || doc.previewStart!=c.activePreview.load() ||
       now-c.lastPreviewCheck.load()>2500 || !account.player || e.local_player_id!=std::to_string(account.player) ||
       doc.preview->local_player_id<=0 || static_cast<unsigned>(doc.preview->local_player_id)!=account.player)return;
    const damage_stats::Build* latest{};
    for(const auto& row:e.builds)
        if(row.player_id==e.local_player_id && !row.observed_units && !row.same_as_previous)latest=&row;
    if(!latest || (selected && selected!=latest))return;
    const auto number=[](std::string_view s){
        std::uint32_t v{};
        if(s.empty())return 0u;
        const auto r=std::from_chars(s.data(),s.data()+s.size(),v);
        return r.ec==std::errc{} && r.ptr==s.data()+s.size()?v:0u;
    };
    for(const auto& unit:latest->units) {
        if(unit.companion || unit.name.empty())continue;
        const link::Selection pick{now,account.player,number(unit.config_id),number(unit.level)};
        if(!pick.Current(now))continue;
        if(std::count_if(latest->units.begin(),latest->units.end(),[&](const auto& other){
            return !other.companion && number(other.config_id)==pick.hero;
        })!=1)continue;
        const auto label=T(c,"build.compare","Compare current gear in Azur Daily")+" · "+unit.name+
                         "###daily-pick-"+unit.config_id;
        if(c.ui->button(c.ui->user,StringView(label),0,0) && c.pickState.load()!=1 &&
           account==c.accountHero.load() && c.activePreview.load()==doc.previewStart) {
            const auto selector=link::Selector();
            CabbirdGenerationHandleV1 pending{};
            c.pickState.store(1);
            c.pickUntil=now+6000;
            if(!Succeeded(c.panelIpc->invoke_async(c.panelIpc->user,&selector,
                {reinterpret_cast<const std::uint8_t*>(&pick),sizeof(pick)},PickCompleted,&c,&pending)))
                c.pickState.store(3);
        }
    }
    if(now<c.pickUntil) {
        const auto state=c.pickState.load();
        if(state==2)Text(c,T(c,"build.preview","Check your current equipment in Azur Daily. No battle data was sent."));
        if(state==3)Text(c,T(c,"build.unavailable","Open Azur Daily on this account and finish any pending actions first."));
    }
}
