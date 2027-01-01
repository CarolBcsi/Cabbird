// SPDX-License-Identifier: AGPL-3.0-only
#pragma once

bool PercentStat(int id) {
    return id!=1 && id!=3 && id!=5 && id!=6 && id!=229 && id!=230;
}

bool DrawPanelPicker(const CabbirdUiServiceV1* ui,Context& c,const CommunityView& view,
                     const std::string& owner,bool known,bool busy,RankMessage state) {
    const auto text=[&](std::string_view name){return RankLabel(c,name);};
    const auto line=[&](const std::string& s){DailyLine(ui,StringView(s));};
    const auto button=[&](std::string_view id,bool primary=false){
        return DailyButton(ui,text(id)+"###daily-panel-"+std::string(id),primary);
    };
    const auto change=[&](auto fn){
        std::scoped_lock lock(c.mutex);
        if (c.shareEpoch==view.epoch && SessionReady(c) && c.ranks.owner==owner && !c.ranks.task)
            fn(c.ranks.builds);
    };
    skd_rank::Builds b;
    {
        std::scoped_lock lock(c.mutex);
        if(c.ranks.owner!=owner || c.shareEpoch!=view.epoch)return true;
        b=c.ranks.builds;
    }
    const bool result=b.preview && b.preview->data.contains("battle");
    const auto mayCompare=[&](){
        if(!result)return false;
        const auto& s=b.preview->data.at("battle");
        return s.value("scope",1)==0 && s.value("enemy",0)>0;
    };
    if(!b.open){
        if(!busy && button("panel")){
            change([](auto& data){data={};data.open=true;data.request=-1;});
            return true;
        }
        return false;
    }
    if(busy){line(text("working"));return true;}
    if(button("panelExit")) {change([](auto& data){data={};});return true;}
    const auto status=RankStatus(state);
    if(!status.empty())line(text(status));
    if(b.remove || b.confirm){
        line(text(b.remove?"removePanel":"selectPanel")+"  "+(b.slot?"B":"A"));
        if(b.confirm && result)line(text("withBattle"));
        if(b.confirm)line(text("unchanged"));
        const auto start=[&](bool participate){
            change([&](auto& data){
                if(data.slot!=b.slot || data.preview!=b.preview || data.confirm!=b.confirm || data.remove!=b.remove)return;
                data.participate=participate;
                if(!RequestRank(c,b.remove?RankCommand::DropPanel:RankCommand::SavePanel))data.confirm=data.remove=false;
            });
        };
        if(b.remove){
            if(button("removeYes",true))start(false);
        } else if(!b.preview || b.expires<=GetTickCount64())line(text("panelExpired"));
        else if(view.joined) {
            if(button("savePrivate",true))start(false);
            if((b.preview->data.value("stable",false) || mayCompare()) && button("savePublic"))start(true);
        } else line(text("disabled"));
        if(button("cancel"))change([](auto& data){data.confirm=data.remove=false;});
        return true;
    }
    line(text("panelInfo"));
    if(known){
        JournalRow row(ui);
        for(int i=0;i<2;++i){
            const auto id=i?"deleteB":"deleteA";
            row.Next(text(id),i==0);
            if(button(id))change([i](auto& data){data.slot=i;data.remove=true;});
        }
    }
    if(b.error)line(text(b.settlement?"noBattle":"actorError"));
    if(b.request){line(text("readingActor"));return true;}
    if(button("refreshActor"))change([](auto& data){data={};data.open=true;data.request=-1;});
    if(!b.actors || b.actors->empty() || b.index>=b.actors->size())return true;
    auto it=b.actors->begin();
    std::advance(it,b.index);
    line(text("actor")+"  "+it->second+"  ("+std::to_string(b.index+1)+" / "+std::to_string(b.actors->size())+")");
    const auto move=[&](std::size_t index){
        change([&](auto& data){
            if(data.actors!=b.actors || !data.actors)return;
            data.index=index%data.actors->size();
            data.preview.reset();data.checking.reset();data.error=false;data.request=0;
        });
    };
    if(b.actors->size()>1) {
        JournalRow nav(ui);
        nav.Next(text("previousActor"),true);
        if(button("previousActor"))move(b.index+b.actors->size()-1);
        nav.Next(text("nextActor"),false);
        if(button("nextActor"))move(b.index+1);
    }
    const auto preview=[&](bool includeBattle){
        change([&](auto& data){
            if(data.actors!=b.actors || data.index!=b.index)return;
            data.request=it->first;data.settlement=includeBattle;data.error=false;
            data.retries=0;data.preview.reset();data.checking.reset();
        });
    };
    if(button("previewActor",true)){preview(false);return true;}
    line(text("whenBattle"));
    if(button("readBattle")){preview(true);return true;}
    if(!b.preview)return true;
    if(b.expires<=GetTickCount64()){line(text("panelExpired"));return true;}
    const auto& payload=b.preview->data;
    const auto print=[&](std::string_view k,const std::string& s){line(text(k)+"  "+s);};
    const auto title=[&](const nlohmann::json& val){
        const auto id=val.get<int>();
        const auto it=b.preview->names.find(id);
        return it!=b.preview->names.end()?RankGlyphs(it->second):"#"+std::to_string(id);
    };
    const auto item=[&](const auto& entry){
        if(entry.is_null())return text("panelMissing");
        if(entry.empty())return text("panelEmpty");
        const int id=entry.at(0).template get<int>();
        const auto& names=b.preview->names;
        return (names.contains(id)?names.at(id):std::to_string(id))+"  Lv."+entry[1].dump()+"  ★"+entry[2].dump()+
               (entry.size()==4?"  Q"+entry[3].dump():"");
    };
    print("level",payload.at("level").dump()+"   "+text("phase")+"  "+payload.at("rank").dump()+" / "+
          payload.at("star").dump()+" / "+payload.at("grade").dump());
    constexpr std::array labels{"weapon","top","legs","head","wrist"};
    for(std::size_t i=0;i<labels.size();++i)print(labels[i],item(payload.at("gear")[i]));
    print("soul",item(payload.at("soul")));
    const auto& pet=payload.at("pet");
    print("kibo",pet.is_null()?text("panelMissing"):pet==0?text("panelEmpty"):title(pet));
    for(const auto& s:payload.at("skills"))print("skill",title(s[0])+" · Lv."+s[1].dump());
    if(result){
        const auto& s=payload.at("battle");
        line(text(s.value("scope",1)?"bossOnly":"fullStage"));
        print("stageId",title(s.at("dungeon")));print("difficulty",s.at("difficulty").dump());
        print("scene",s.at("scene").dump());print("encMode",s.at("mode").dump());
        if(s.value("enemy",0)>0)print("enemy",title(s.at("enemy")));
        print("party",s.at("party").dump());print("elapsed",s.at("seconds").dump());
        print("damage",s.at("damage").dump());print("heal",s.at("healing").dump());
        if(!mayCompare())line(text("reviewOnly"));
    }
    if(!payload.value("stable",false))line(text(mayCompare()?"statsUnknown":"panelUnstable"));
    else for(const auto& s:payload.at("stats")){
        const int id=s.at(0).get<int>();
        print("attr"+std::to_string(id),RankValue(s.at(1).get<double>()/(id==6?1.:10000.),PercentStat(id)));
    }
    if(known && view.joined) {
        JournalRow row(ui);
        for(int i=0;i<2;++i) {
            const auto id=i?"slotB":"slotA";
            row.Next(text(id),i==0);
            if(button(id))change([&](auto& data){if(data.preview==b.preview){data.slot=i;data.confirm=true;}});
        }
    }
    return true;
}
