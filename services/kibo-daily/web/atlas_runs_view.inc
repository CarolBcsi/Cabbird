    string TideTitle() const {return say("灵粹与体力","靈粹與體力","霊精と周回数");}
    string TideLink(int item=1600031,int tier=6) const {
        auto v=toolbox::Initial(toolbox::tidePlan);
        v[0]=item;v[3]=tier;
        return Choice(DraftURL("runs",v,"runs"),TideTitle()+" →",false);
    }
    string TideDesk() const {
        auto* g=PracticeSource("ale","azur-promilia/guides/tide");
        if (!g || g->sheets.empty() || g->sheets.front().rows.size()!=5) return PlanMessage();
        auto& sheet=g->sheets.front();
        auto v=f.plan.mode=="runs" && f.plan.calculated?f.plan.values:toolbox::Initial(toolbox::tidePlan);
        ListByName items,tiers;
        for (int i=0;i<5;++i) items.emplace_back(SupplyName(1600031+i),1600031+i);
        for (int j=0;j<6;++j) tiers.emplace_back(sheet.columns[j+3],j+1);
        string place=say("千锤百炼","千錘百鍊","千錘百錬");
        string out="<section class=working-desk id=runs><h2>"+TideTitle()+"</h2><p>"+
            say("从总需求中扣除库存，只比较已经解锁的难度。相同体力下，按剩余用量和其他掉落选关。",
                "從總需求扣除庫存，只比較已解鎖的難度。相同體力下，按剩餘用量和其他掉落選關。",
                "必要数から所持分を引き、解放済みの難易度を比較します。同じ消費なら余りとほかの報酬を確認しましょう。")+
            "</p><form class=\"tool-form work-form\" method=get action=\"/atlas#trips\">"+ToolInputs("runs")+
            "<div class=bench-settings>"+DraftSelect("essence",v[0],place,items,{},false)+
            ToolField(v,1,say("所需总数","所需總數","必要数"),toolbox::tidePlan)+
            ToolField(v,2,say("已持有","已持有","所持数"),toolbox::tidePlan)+
            DraftSelect("unlocked",v[3],say("已解锁至","已解鎖至","解放済み"),tiers,{},false)+
            ToolField(v,4,say("可用体力","可用體力","現在の原初の潮"),toolbox::tidePlan)+
            "</div><div class=bench-actions><button type=submit>"+say("计算趟数","計算趟數","周回数を計算")+"</button>"+
            Choice(ToolAddress("routine"),RoutineTitle(),false)+"</div></form>";
        auto& selected=sheet.rows[v[0]-1600031];
        const int shortage=std::max(0,v[1]-v[2]),cost=readings::Number(selected[2]);
        out+="<h3 id=trips>"+SupplyLink(v[0])+" · "+say("还缺","還缺","不足")+" "+to_string(shortage)+"</h3>";
        if (!shortage) return out+"<p>"+say("库存已足够，无需消耗体力。","庫存已足夠，無需消耗體力。","所持数が足りています。周回は不要です。")+"</p></section>";
        int best=0,next=0,checked=0,blocked=0;
        std::vector<BenchLine> rows;
        for (int i=0;i<6;++i) {
            int each=readings::Number(selected[i+3]);
            if (each<=0) continue;
            if (i>=v[3]) {if (!next) next=i+1;continue;}
            string chapter=sheet.columns[i+3],level;
            const auto& ranks=data.journey.shelf[journey::TierJP];
            if (ranks) for (auto& rank:ranks->rows) if (rank.key=="rank-"+to_string(10301+i)) {
                int need=0,total=0;
                for (auto& d:rank.details) {
                    string_view text=d.value;
                    if (d.section=="@cost" && d.label=="@sense") level=d.value;
                    if (!text.starts_with("×")) continue;
                    text.remove_prefix(string_view("×").size());
                    int n=readings::Number(text.substr(0,text.find(' ')));
                    if (d.section=="@chest" && d.role==9 && d.id==3) need=n;
                    if (d.section=="@loot" && d.role==1 && d.id==v[0] && text.ends_with(" · 100%")) total=n;
                }
                if (need!=cost || total!=each) {++blocked;each=0;}
                else ++checked;
                chapter=Choice(TravelLink(journey::TierJP,rank),place+" "+chapter,false);
                break;
            }
            if (!each) continue;
            int trips=(shortage+each-1)/each;
            int pay=cost*trips;
            if (!best || pay<best) best=pay;
            string extra;
            for (int n=0;n<5;++n) if (n!=v[0]-1600031) {
                int per=readings::Number(sheet.rows[n][i+3]);
                if (per>0) extra+=SupplyLink(1600031+n)+" × "+to_string(std::int64_t(per)*trips)+"　";
            }
            rows.push_back({{chapter+" "+Escape(level),to_string(each),to_string(trips),to_string(pay),to_string(each*trips-shortage),
                    extra.empty()?"—":extra},false});
        }
        if (blocked) out+="<p class=iv-conflict>"+say("部分关卡与掉落表有差异，暂不列入试算。","部分關卡與掉落表有差異，暫不列入試算。","報酬表が一致しない難易度を除いています。")+"</p>";
        if (best) {
            out+="<dl class=\"atlas-facts blend-tally\">"+
                Summary(say("最少趟数","最少趟數","最少周回数"),to_string(best/cost))+
                Summary(say("消耗体力","消耗體力","消費する潮"),to_string(best))+
                Summary(best>v[4]?say("还差体力","還差體力","潮の不足分"):say("剩余体力","剩餘體力","潮の残り"),to_string(std::abs(best-v[4])))+"</dl>";
            for (auto& line:rows) line.highlight=line.cells[3]==to_string(best);
            out+=BenchTable({Label("stage"),say("每趟","每趟","1 周"),say("趟数","趟數","周回"),say("体力","體力","消費"),
                say("溢出","多出","余り"),say("同时获得","同時獲得","ほかの報酬")},rows);
            if (best<=9999) {
                auto values=toolbox::Initial(toolbox::routinePlan);
                values[1]=v[4];values[4]=best;
                out+="<nav class=atlas-links>"+Choice(DraftURL("routine",values,"recover"),RoutineTitle()+" →",false)+"</nav>";
            }
        } else if (next) out+="<p role=status>"+say("至少需要解锁","至少需要解鎖","必要な難易度")+" "+place+" "+sheet.columns[next+2]+"</p>";
        out+="<p class=atlas-meta>"+say("按公开固定掉落计算，额外活动奖励另计。与关卡记录一致的档数","按公開固定掉落計算，額外活動獎勵另計。與關卡紀錄一致的檔數",
            "固定報酬のみ。イベントボーナスを除きます。ステージと一致した難易度")+" "+to_string(checked)+" · <small class=source-credit>ProjectALE · Ennead</small></p>";
        return out+"</section>";
    }
