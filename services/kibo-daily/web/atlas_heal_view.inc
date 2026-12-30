    string HealTitle() const {return say("治疗量对比","治療量比較","回復量の比較");}
    string HealDesk() const {
        auto* g=PracticeSource("ale","azur-promilia/guides/healers");
        if (!g || g->sheets.empty() || g->sheets.front().rows.size()!=4) return PlanMessage();
        auto& sheet=g->sheets.front();
        auto v=f.plan.mode=="heal" && f.plan.calculated?f.plan.values:toolbox::Initial(toolbox::healPlan);
        auto hp=say("奇波生命上限","奇波生命上限","キボの最大 HP");
        auto attack=say("奇波攻击力","奇波攻擊力","キボの攻撃力");
        auto lv=say("特技等级","特技等級","特技レベル");
        ListByName levels;
        for (int i=1;i<=5;++i) levels.emplace_back("Lv. "+to_string(i),i);
        string out="<section id=heal class=working-desk><h2>"+HealTitle()+"</h2><p>"+
            say("按同一名队友的缺血量，对照四只奇波。面板取自施放者，不计额外治疗加成和受疗加成。",
                "按同一名隊友的缺血量，比較四隻奇波。面板取自施放者，不計額外治療加成和受療加成。",
                "味方 1 人に対する回復量を比較します。入力は回復するキボ側の値です。回復効率と被回復効果を除きます。")+
            "</p><form class=\"tool-form work-form\" method=get action=\"/atlas#restore\">"+ToolInputs("heal")+
            "<div class=bench-settings>"+DraftSelect("skilllv",v[0],lv,levels,{},false)+
            ToolField(v,1,hp,toolbox::healPlan)+ToolField(v,2,attack,toolbox::healPlan)+
            ToolField(v,3,say("队友缺少生命","隊友缺少生命","味方の不足 HP"),toolbox::healPlan)+
            ToolField(v,4,say("站在范围内的秒数","站在範圍內的秒數","領域内の秒数"),toolbox::healPlan)+
            "</div><div class=bench-actions><button type=submit>"+say("对比治疗","比較治療","回復量を比較")+"</button>"+
            Choice(ToolAddress("squad"),SquadName(),false)+"</div></form><h3 id=restore>"+lv+" "+to_string(v[0])+
            " · "+say("单名队友","單名隊友","味方 1 人")+"</h3><div class=heal-comparison>";
        const string comments[]{
            say("施放时全队回复一次","施放時全隊回復一次","発動時に全員を回復"),
            say("后续自我回复不计入队友治疗","後續自我回復不計入隊友治療","発動後の自己回復は味方に加算しません"),
            say("每秒一次，持续 5 秒","每秒一次，持續 5 秒","1 秒ごと・5 秒間"),
            say("领域内每 2 秒一次，最多 10 秒","領域內每 2 秒一次，最多 10 秒","領域内で 2 秒ごと・最大 10 秒")};
        auto show=[](std::int64_t n){
            if (n%10000==0) return to_string(n/10000);
            auto x=Decimal(n/10000.,4);
            while (x.back()=='0') x.pop_back();
            return x;
        };
        for (int i=0;i<4;++i) {
            auto& row=sheet.rows[i];
            const int id=readings::Number(row[0]);
            auto& percent=row[2+v[0]];
            const int ticks=i<2?1:i==2?5:v[4]/2;
            const auto value=std::int64_t(v[i==2?2:1])*readings::facts::SoulUnits(percent,true);
            const auto want=std::int64_t(v[3])*10000;
            const auto total=value*ticks;
            auto name=PetTitle(id);
            if (name.empty() || name.front()=='#') name=row[1];
            out+="<article><header>"+Portrait(f,id,68,true)+"<div><h4><a href=\""+AtlasUrl(f,"kibo",id)+"\">"+Escape(name)+
                "</a></h4><small>"+(i==2?attack:hp)+" × "+Escape(percent)+"</small></div></header><p>"+comments[i]+"</p>"+
                "<strong>"+show(value)+" × "+to_string(ticks)+" = "+show(total)+"</strong><p>"+
                (total>=want?say("溢出治疗","溢出治療","余剰回復量"):say("还缺生命","還缺生命","残りの不足 HP"))+
                " "+show(std::abs(total-want))+"</p><nav class=atlas-links>"+VitalJump(id)+"</nav></article>";
        }
        auto note=say("按完整触发间隔估算，实际取整与中断以游戏为准。","按完整觸發間隔估算，實際取整與中斷以遊戲為準。",
            "発動間隔を満たした回数で試算します。端数処理や中断はゲーム内で確認してください。");
        return out+"</div><p class=atlas-meta>"+note+" <small class=source-credit>ProjectALE</small></p></section>";
    }
