    string ObserveTitle() const {return say("观测模拟","觀測模擬","ガチャシミュレーター");}
    string ReviewTitle() const {return say("抽卡复盘","抽卡回顧","ガチャ履歴の集計");}
    string BannerLabel(int pool) const {
        switch (pool) {
        case wish::Essence:return say("限定灵子","限定靈子","限定アニマ");
        case wish::Standard:return say("恒常角色","恆常角色","恒常キャラ");
        case wish::Choice:return say("恒序自选","恆序自選","選択アニマ");
        case wish::Beginner:return say("始源观测","始源觀測","初心者");
        default:return say("限定角色","限定角色","限定キャラ");
        }
    }
    static string DrawRate(double p) {
        if (p<=0) return "0%";
        if (p>=1) return "100%";
        if (p<.00005) return "&lt;0.01%";
        if (p>.99995) return "&gt;99.99%";
        return Decimal(100*p,2)+"%";
    }
    string BannerNav(int pool,int index=0) const {
        return "<nav class=atlas-links>"+Choice(ToolAddress(),say("观测预算","觀測預算","ガチャ予算"),false)+
            Choice(ToolAddress("drawlog"),ReviewTitle(),f.plan.mode=="drawlog")+
            Choice(RatesURL(7,std::max(index,0)),say("公示概率","公示機率","確率表"),false)+
            Choice(AtlasUrl(f,wish::Anima(pool)?"anima":"hero"),Label(wish::Anima(pool)?"anima":"hero"),false)+
            Choice(Url(TopicFilter(f,12),"view"),say("本服抽卡日报","本服抽卡日報","ガチャ日報")+" →",false)+"</nav>";
    }
    string BudgetForecast(const toolbox::Values& n,const toolbox::Estimate& result) const {
        if (f.plan.mode!="pull" || !f.plan.calculated || (!n[0] && !n[4]) ||
            !result.hero.valid || !result.anima.valid || (n[0] && n[3]!=90) || (n[4] && n[7]!=80) ||
            n[0]>10 || n[4]>10) return {};
        const auto h=wish::Chances(wish::Character,n[1],n[0]);
        const auto a=wish::Chances(wish::Essence,n[5],n[4]);
        const int common=int(std::min<std::int64_t>(1800,result.available/n[9]));
        double chance=0;
        int limit=std::min(common+n[2],h.max);
        for (int i=h.min;i<=limit;++i) {
            double p=n[0]?h.Within(i)-h.Within(i-1):1.;
            chance+=p*(n[4]?a.Within(n[6]+common-std::max(0,i-n[2])):1.);
        }
        if (!result.shortfall) chance=1;
        string out="<div class=wish-prose><h3>"+say("用现有预算达成全部目标","用現有預算達成全部目標","予算内で全目標を達成する確率")+
            " <strong>"+DrawRate(chance)+"</strong></h3><p>"+say(
            "含计划天数的收入。按两池累计进度分别计算，先用专用票，余下共用资源可在两池之间调配。",
            "含計畫天數的收入。兩池進度分開計算，先用專用票，剩餘共用資源可在兩池間調配。",
            "指定期間の収入を含みます。各ガチャの専用券を先に消費し、残りの共通通貨を振り分けます。")+
            "</p><nav class=atlas-links>";
        for (int i:{0,4}) if (n[i]) {
            auto v=toolbox::Initial(toolbox::observing);
            v[wish::Channel]=i?2:1;v[wish::Built]=n[i+1];v[wish::Goal]=n[i];v[wish::Tickets]=n[i+2];
            v[wish::Plan]=std::min(900,n[i+2]+common);
            if (n[9]==160) v[wish::Crystals]=int(std::min<std::int64_t>(999999999,result.available));
            out+=Choice(DraftURL("observe",v,"forecast"),BannerLabel(v[0])+" · "+ObserveTitle(),false);
        }
        return out+"</nav></div>";
    }
    string DrawSummary(const wish::Log& log,bool simulated) const {
        auto unit=say(" 抽"," 抽"," 回");
        string out="<h3>"+(simulated?say("模拟记录","模擬紀錄","シミュレーション履歴"):ReviewTitle())+" · "+to_string(log.total)+unit+
            "</h3><dl class=atlas-facts>";
        for (int i:{5,4,3}) out+=Summary(to_string(i)+"★",to_string(log.count[i])+unit+" · "+DrawRate(double(log.count[i])/log.total));
        if (!log.intervals.empty()) {
            out+=Summary(say("五星平均间隔","五星平均間隔","★5の平均間隔"),Decimal(log.Average(),2)+unit)+
                Summary(say("最长间隔","最長間隔","最長間隔"),to_string(log.longest)+unit);
        }
        out+="</dl>";
        if (log.intervals.empty()) out+="<p class=atlas-meta>"+say("同一段内有两次五星才能算出间隔。","同一段內有兩次五星才能算出間隔。","同じ区間で★5が2回以上出た場合に間隔を計算します。")+"</p>";
        else {
            out+="<details class=atlas-skill><summary>"+say("五星间隔 · 由早到晚","五星間隔 · 由早到晚","★5の間隔・古い順")+" ("+
                to_string(log.intervals.size())+")</summary><p>";
            int prior=0,repeat=0;
            auto emit=[&](){
                if (prior) out+="<span class=wish-interval>"+to_string(prior)+unit+(repeat>1?" × "+to_string(repeat):""s)+"</span> ";
            };
            for (auto n:log.intervals) {
                if (n!=prior) {emit();prior=n;repeat=0;}
                ++repeat;
            }
            emit();out+="</p></details>";
        }
        return out;
    }
    string DrawVisual(const wish::Forecast& odds,int end,int budget,bool beginner) const {
        if (end<=1) return {};
        string out="<figure class=wish-curve><figcaption>"+say("目标达成率随抽数的变化","目標達成率隨抽數的變化","回数ごとの目標達成確率")+
            "</figcaption><div class=wish-grid><span>100%</span><span>50%</span><span>0%</span><div>";
        for (int i=0;i<=std::min(100,end);++i) {
            int n=int(std::round(double(i)*end/std::min(100,end)));
            if (beginner && n%10) continue;
            auto p=odds.Within(n);
            string tip=to_string(n)+say(" 抽"," 抽"," 回")+" · "+DrawRate(p);
            out+="<i aria-hidden=true title=\""+tip+"\" style=\"--along:"+Decimal(100.*n/end,3)+"%;--at:"+Decimal(p*100,3)+
                "%;--seq:"+to_string(i)+"\"></i>";
        }
        if (budget>=0 && budget<=end) out+="<b aria-hidden=true style=\"--along:"+Decimal(100.*budget/end,3)+"%;--at:"+
            Decimal(100*odds.Within(budget),3)+"%\"></b>";
        out+="</div></div><div class=wish-axis><span>0</span><span>"+to_string(end)+say(" 抽"," 抽"," 回")+"</span></div></figure>";
        return out;
    }
    string DrawEstimate(const CombatFields& v) const {
        int pool=v[wish::Channel],previous=v[wish::Previous],built=v[wish::Built],plan=v[wish::Plan];
        bool first=pool==wish::Beginner;
        auto odds=wish::Chances(pool,built,v[wish::Goal]);
        int end=first?30-previous:odds.max;
        if (!end) return {};
        int wallet=first?std::min(end,v[wish::Tickets]/8*10):v[wish::Tickets]+v[wish::Crystals]/160;
        auto unit=say(" 抽"," 抽"," 回");
        auto p=odds.Within(plan);
        string out="<div class=wish-prose><h3>"+to_string(plan)+unit+say("内得到 ","內得到 ","以内に★5を ")+
            to_string(v[wish::Goal])+say(" 次五星"," 次五星"," 回獲得")+" · <strong>"+DrawRate(p)+"</strong></h3>"+
            "<p>"+say("下一抽五星概率","下一抽五星機率","次の★5確率")+" "+DrawRate(wish::Chance(pool,built+1)/10000.);
        if (odds.max<=end) out+=" · "+say("最迟","最晚","最大")+" "+to_string(odds.max)+unit;
        if (pool==wish::Standard || first) out+=" · "+say("任意五星角色","任意五星角色","いずれかの★5キャラ");
        out+="</p></div><div class=wish-pair>"+DrawVisual(odds,end,plan,first)+"<dl class=atlas-facts>";
        for (int q:{50,90,99}) {
            int at=odds.Quantile(q/100.);
            if (at>end) continue;
            if (first) at=(at+9)/10*10;
            out+=Summary(to_string(q)+"% "+say("把握","把握","達成率"),to_string(at)+unit);
        }
        if (!first) out+=Summary(say("平均所需","平均所需","平均回数"),Decimal(odds.expected,2)+unit);
        out+="</dl></div>";
        if (v[wish::Tickets] || (!first && v[wish::Crystals])) {
            out+="<p>"+say("手头资源可抽","手頭資源可抽","手持ちで引ける回数")+" <b>"+to_string(wallet)+unit+"</b> · "+
                say("达成率","達成率","達成率")+" "+DrawRate(odds.Within(wallet))+"</p>";
        }
        int shortfall=std::max(0,first?plan/10*8-v[wish::Tickets]:plan-wallet);
        if (shortfall) out+="<p>"+(first?say("按计划还需票数","依計畫還需票數","追加で必要な券"):say("按计划还需秘虹晶","依計畫還需秘虹晶","必要な追加通貨"))+
            " "+to_string(first?shortfall:shortfall*160-v[wish::Crystals]%160)+"</p>";
        if (pool==wish::Standard) {
            int before=wish::Bonus(previous);
            out+="<p>"+say("额外自选","額外自選","選択報酬")+" +"+to_string(wish::Bonus(previous+plan)-before)+
                " · "+say("距离下一次","距離下一次","次の報酬まで")+" "+to_string(50+200*before-previous)+unit+
                "</p><p class=atlas-meta>"+say("累计 50 抽首次自选，之后每 200 抽一次。额外自选单列，不重置五星进度。",
                "累計 50 抽首次自選，之後每 200 抽一次。額外自選另計，不重設五星進度。",
                "累計50回で初回、その後200回ごとの選択報酬は★5のカウントとは別です。")+"</p>";
        }
        return out;
    }
    string DrawPage(CombatFields v,const wish::Roster& roster,int total) const {
        int pool=v[wish::Channel],begun=v[wish::Previous];
        auto b=wish::Roll(roster,pool,v[wish::Built],v[wish::Lower],total,v[wish::Pick],v[wish::Seed]);
        if (int(b.draws.size())!=total) return "<p>"+say("未能对齐奖池，请重新选择。","未能對齊獎池，請重新選擇。","ガチャを選択し直してください。")+"</p>";
        v[wish::Count]=total;v[wish::Step]=0;
        int pages=(total+9)/10,page=std::min(v[wish::Page],pages);
        v[wish::Page]=page;
        auto unit=say(" 抽"," 抽"," 回");
        string out="<div class=wish-run id=sim><h3>"+say("本轮模拟","本輪模擬","今回の結果")+" · "+to_string(total)+unit+
            "</h3><p>5★ "+to_string(b.built)+" / "+to_string(wish::Ceiling(pool))+" · 4★+ "+to_string(b.lower)+" / 10";
        if (pool==wish::Standard) out+=" · "+say("额外自选","額外自選","選択報酬")+" +"+to_string(wish::Bonus(begun+total)-wish::Bonus(begun));
        if (pool==wish::Beginner) out+=" · "+say("消耗票数","消耗票數","消費枚数")+" "+to_string(total/10*8);
        out+="</p><nav class=atlas-links>";
        auto move=v;move[wish::Page]=1;move[wish::Order]=1;
        for (int step:{1,10,100}) {
            if ((pool==wish::Beginner && (step!=10 || begun+total+step>30)) || total+step>900) continue;
            move[wish::Step]=step;
            out+=Choice(DraftURL("observe",move,"sim"),say("再模拟 ","再模擬 ","追加 ")+to_string(step)+unit,false);
        }
        move[wish::Step]=0;move[wish::Count]=0;move[wish::Seed]=0;
        out+=Choice(DraftURL("observe",move,"forecast"),say("重新开始","重新開始","最初から"),false)+"</nav><ol class=wish-reel>";
        for (int i=10*(page-1);i<std::min(total,10*page);++i) {
            auto& d=b.draws[v[wish::Order]?total-i-1:i];
            auto& p=d.prize;
            auto* obj=data.matches?readings::RateObject(*data.matches,p.character?"hero":"anima",p.name):nullptr;
            out+="<li class=rank"+to_string(p.rarity)+" style=\"--seq:"+to_string(i%10)+"\"><small>#"+to_string(d.at)+"</small>"+
                (obj?Companion(obj->id):"<span>"+Escape(Ink(p.name))+"</span>")+"<b>"+to_string(p.rarity)+"★</b>";
            if (p.rarity==5) out+="<small>"+to_string(d.built)+unit+"</small>";
            else if (d.floor) out+="<small>"+say("十抽保底","十抽保底","10回保証")+"</small>";
            out+="</li>";
        }
        out+="</ol><nav class=atlas-links>";
        auto at=v;
        if (page>1) {at[wish::Page]=page-1;out+=Choice(DraftURL("observe",at,"sim"),say("上一页","上一頁","前へ"),false);}
        out+="<span>"+to_string(page)+" / "+to_string(pages)+"</span>";
        if (page<pages) {at[wish::Page]=page+1;out+=Choice(DraftURL("observe",at,"sim"),say("下一页","下一頁","次へ"),false);}
        at[wish::Order]=1-v[wish::Order];at[wish::Page]=1;
        out+=Choice(DraftURL("observe",at,"sim"),v[wish::Order]?say("从第一抽看","從第一抽看","古い順"):say("从最新看","從最新看","新しい順"),false)+
            Choice(DraftURL("observe",v,"sim"),say("本轮固定链接","本輪固定連結","この結果のリンク"),false)+"</nav>"+
            DrawSummary(wish::Evaluate(b.ranks),true);
        return out+"</div>";
    }
    string ObserveDesk(int initial=1) const {
        auto v=f.plan.mode=="observe"?f.plan.values:toolbox::Initial(toolbox::observing);
        if (f.plan.mode!="observe") v[wish::Channel]=initial;
        int pool=v[wish::Channel],cap=wish::Ceiling(pool),prior=v[wish::Previous];
        bool beginner=pool==wish::Beginner;
        int total=v[wish::Count]+v[wish::Step];
        auto* ed=RatesEdition(7);
        auto roster=wish::Read(ed?ed->release.get():nullptr,pool);
        string out="<section class=\"tool-budget wish-desk\" id=forecast><h2>"+ObserveTitle()+"</h2><nav class=atlas-links>";
        for (int p=1;p<=5;++p) {
            auto to=toolbox::Initial(toolbox::observing);
            to[wish::Channel]=p;
            out+=Choice(DraftURL("observe",to,"forecast"),BannerLabel(p),p==pool);
        }
        out+="</nav><p>"+say("每十抽内至少一次四星或以上。五星后重新累计，两种限定池的进度分开。",
            "每十抽內至少一次四星或以上。五星後重新累計，兩種限定池的進度分開。",
            "10回以内に★4以上が1回確定。★5でカウントをリセットし、各限定ガチャは別集計です。")+"</p>";
        if (beginner) out+="<p>"+say("8 张票十连，累计 30 抽关闭。已出过五星时，剩余次数内不保证再出。",
            "8 張票十連，累計 30 抽關閉。已出過五星時，剩餘次數內不保證再出。",
            "8枚で10連、通算30回まで。★5獲得後は残り回数内の再獲得は保証されません。")+"</p>";
        else out+="<p>"+say("五星基础概率","五星基礎機率","★5基本確率")+" "+DrawRate(wish::Chance(pool,1)/10000.)+" · "+
            say("连空","連續未出","連続未獲得")+" "+to_string(cap-20)+say(" 抽后，每抽先增加 2 个百分点，最后十抽每抽增加 8 个百分点。",
            " 抽後，每抽先增加 2 個百分點，最後十抽每抽增加 8 個百分點。",
            " 回の後は毎回2ポイント、最後の10回は毎回8ポイント上昇。")+"</p>";
        if (beginner && prior<=30 && prior%10==0 && v[wish::Plan]%10==0)
            v[wish::Plan]=std::min(v[wish::Plan],30-prior);
        if (!total && roster.Available() && (!beginner || prior<30)) {
            out+="<div class=wish-act>";
            for (int n:{1,10,100}) if (!beginner || n==10)
                out+="<button form=wish-calc type=submit name=gstep value="+to_string(n)+
                    " formaction=\"/atlas#sim\">"+say("模拟 ","模擬 ","試す ")+to_string(n)+say(" 抽"," 抽"," 回")+"</button>";
            out+="<a href=\"#wish-calc\">"+say("调整票数与保底","調整票數與保底","条件を変更")+"</a></div>";
        }
        bool invalid=v[wish::Built]>=cap || v[wish::Lower]>v[wish::Built] || total>900 ||
            (pool==wish::Choice && roster.Available() && v[wish::Pick]>int(roster.choices.size())) ||
            (pool==wish::Standard && v[wish::Built]>prior) ||
            (beginner && (prior>30 || prior%10 || v[wish::Built]>prior || v[wish::Goal]!=1 || total%10 ||
                total+prior>30 || v[wish::Plan]%10 || v[wish::Plan]+prior>30));
        if (!invalid && beginner && prior==30) out+="<p id=sim>"+say("已用完 30 次机会。","已用完 30 次機會。","30回分を使い切りました。")+"</p>";
        else if (invalid) out+="<p id=sim role=alert>"+say(
            "请检查累计抽数。连续三星不能超过距上次五星的抽数。恒常与始源还要填累计总数，始源的总数和计划须为整十，合计最多 30 抽。每轮模拟最多 900 抽。",
            "請檢查累計抽數。連續三星不能超過距上次五星的抽數。恆常與始源還要填累計總數，始源的總數和計畫須為整十，合計最多 30 抽。每輪模擬最多 900 抽。",
            "★3連続回数は★5以降の回数まで。恒常と初心者は通算回数も入力し、初心者は10回単位で合計30回まで。シミュレーションは900回までです。")+"</p>";
        else {
            if (total && roster.Available()) out+=DrawPage(v,roster,total);
            out+=DrawEstimate(v);
        }
        if (!roster.Available()) out+="<p>"+say("暂未核对完整名单，保留概率试算。","暫未核對完整名單，保留機率試算。","一覧の確認中は確率の計算のみ利用できます。")+"</p>";
        else {
            out+="<p class=atlas-meta>"+Escape(Ink(roster.title))+" · "+say("韩服公示名单，档期可能不同。模拟不消耗游戏资源，也不计入日报。",
                "韓服公示名單，檔期可能不同。模擬不消耗遊戲資源，也不計入日報。",
                "韓国版の公表リストです。開催時期にご注意ください。ゲーム内通貨を消費せず、日報にも反映されません。")+"</p>";
            if (pool!=wish::Choice) {
                out+="<div class=wish-focus>5★ ";
                for (auto& p:roster.prizes) if (p.rarity==5) {
                    auto* obj=readings::RateObject(*data.matches,p.character?"hero":"anima",p.name);
                    out+=obj?Companion(obj->id):Escape(Ink(p.name));
                }
                out+="</div>";
            }
        }
        static thread_local std::mt19937 rng{std::random_device{}()};
        int seed=1+int(rng()%999999999);
        out+="<form method=get id=wish-calc action=\"/atlas#forecast\" class=tool-form>"+ToolInputs("observe")+
            Hidden("gpool",to_string(pool))+Hidden("gseed",to_string(seed))+Hidden("gorder","1")+
            "<fieldset><legend>"+BannerLabel(pool)+" · "+say("新一轮","新一輪","新しく試す")+"</legend><div>";
        auto field=[&](int i,string name){return ToolField(v,i,name,toolbox::observing);};
        if (pool==wish::Choice && roster.Available()) {
            out+="<label><span>"+say("选择五星灵子","選擇五星靈子","★5アニマ")+"</span><select name=gchoice>";
            int i=0;
            for (auto& name:roster.choices) {
                auto* obj=readings::RateObject(*data.matches,"anima",name);
                ++i;
                out+="<option value="+to_string(i)+(v[wish::Pick]==i?" selected":"")+">"+Escape(RateLabel(obj,name))+"</option>";
            }
            out+="</select></label>";
        }
        if (pool==wish::Standard || beginner) out+=field(wish::Previous,say("本池累计总抽数","本池累計總抽數","通算回数"));
        out+=field(wish::Built,say("上次五星后已抽","上次五星後已抽","★5以降の回数"))+
            field(wish::Lower,say("末尾连续三星","末尾連續三星","直近の★3連続回数"))+
            field(wish::Plan,say("计划追加抽数","計畫追加抽數","追加予定回数"))+
            field(wish::Tickets,say("可用票数","可用票數","所持券"));
        if (!beginner) out+=field(wish::Goal,say("目标五星次数","目標五星次數","★5の目標数"))+
            field(wish::Crystals,say("秘虹晶（160 / 抽）","秘虹晶（160 / 抽）","共通通貨（160 / 回）"));
        out+="</div></fieldset><div><button type=submit>"+say("计算概率","計算機率","確率を計算")+"</button>";
        if (total && roster.Available() && (!beginner || prior<30))
            for (int n:{1,10,100}) if (!beginner || n==10) out+="<button type=submit name=gstep value="+to_string(n)+
                " formaction=\"/atlas#sim\">"+say("模拟 ","模擬 ","試す ")+to_string(n)+say(" 抽"," 抽"," 回")+"</button>";
        return out+"</div></form>"+BannerNav(pool,roster.index)+RatesCredit(7)+
            "<p class=atlas-meta>"+Credit(say("规则参考","規則參考","参考")+" · MANJUU / AzuPro Hub / Azupuro / Yuanaruru")+"</p></section>";
    }
    string ReviewDesk() const {
        auto v=f.plan.mode=="drawlog"?f.plan.values:toolbox::Initial(toolbox::observing);
        int pool=v[wish::Channel];
        auto& ranks=f.plan.drawlog;
        string out="<section class=\"tool-budget wish-desk\" id=record><h2>"+ReviewTitle()+"</h2>";
        if (!ranks.empty()) {
            auto log=wish::Evaluate(ranks,v[wish::Order]!=0);
            auto unit=say(" 抽"," 抽"," 回");
            bool knownFive=log.seenFive;
            bool knownFour=log.seenFour;
            out+="<p>"+BannerLabel(pool)+" · "+to_string(log.groups)+say(" 段连续记录"," 段連續紀錄"," 区間")+"</p>"+
                "<dl class=atlas-facts>"+Summary(say("最新一段未出五星","最新一段未出五星","直近の★5未獲得回数"),
                string(knownFive?"":"≥ ")+to_string(log.sinceFive)+unit)+Summary(say("末尾连续三星","末尾連續三星","直近の★3連続回数"),
                string(knownFour?"":"≥ ")+to_string(log.sinceFour)+unit)+"</dl>"+DrawSummary(log,false);
            if (log.mostMissed>=wish::Ceiling(pool) || log.longest>wish::Ceiling(pool) || log.mostThree>=10 ||
                (pool==wish::Beginner && log.total>30))
                out+="<p role=alert>"+say("记录超过规则上限。请检查顺序、漏记或混池。","紀錄超過規則上限。請檢查順序、漏記或混池。",
                    "天井を超えています。順番、記録漏れ、ガチャの種類を確認してください。")+"</p>";
            else if (knownFive && pool!=wish::Beginner)
                out+="<p>"+say("下一抽五星概率","下一抽五星機率","次の★5確率")+" "+DrawRate(wish::Chance(pool,log.sinceFive+1)/10000.)+"</p>";
            out+="<p class=atlas-meta>"+say("≥ 表示这一段记录只能确定下限。五星间隔不跨断档。",
                "≥ 表示這一段紀錄只能確定下限。五星間隔不跨斷檔。","≥ は記録から分かる下限です。記録の切れ目をまたぐ間隔は除外します。")+"</p>";
        }
        out+="<p>"+say("一次填一个卡池。按顺序输入星级 3、4、5，可用空格或逗号隔开。中间漏记用 | 断开，最多一万抽。",
            "一次填一個卡池。依順序輸入星級 3、4、5，可用空格或逗號隔開。中間漏記用 | 斷開，最多一萬抽。",
            "1種類ずつ★の数を3、4、5で入力。空白とカンマは任意です。不明区間は | で区切ります。最大1万回。")+"</p>"+
            "<form class=tool-form method=post action=\"/atlas/drawlog#record\" autocomplete=off>"+ToolInputs("drawlog")+
            "<fieldset><legend>"+say("本次记录","本次紀錄","集計対象")+"</legend><div><label><span>"+
            say("卡池","卡池","ガチャ")+"</span><select name=gpool>";
        for (int i=1;i<=5;++i) out+="<option value="+to_string(i)+(i==pool?" selected":"")+">"+BannerLabel(i)+"</option>";
        out+="</select></label><label><span>"+say("输入顺序","輸入順序","入力順")+"</span><select name=gorder>"+
            "<option value=0>"+say("旧 → 新","舊 → 新","古い順")+"</option><option value=1"+(v[wish::Order]?" selected":"")+">"+
            say("新 → 旧","新 → 舊","新しい順")+"</option></select></label></div><label><span>"+
            say("星级序列","星級序列","レア度")+"</span><textarea name=ranks required maxlength=24000 rows=4 spellcheck=false placeholder=\"33345 33335 | 54333\">"+
            Escape(ranks)+"</textarea></label></fieldset><p class=atlas-meta>"+say(
            "只提交星级到本站做本次计算，不保存、不进社区统计。请勿输入账号、凭据或日志。",
            "只提交星級到本站做本次計算，不儲存、不進社群統計。請勿輸入帳號、憑證或日誌。",
            "★の数だけを送信します。保存・日報集計は行いません。アカウントやログは入力しないでください。")+
            "</p><div><button type=submit>"+say("复盘","回顧","集計")+"</button>"+Choice(ToolAddress("drawlog"),say("清空","清空","クリア"),false)+
            Choice(ToolAddress("observe"),ObserveTitle(),false)+"</div></form>";
        return out+BannerNav(pool)+"<p class=atlas-meta>"+Credit("AzuPro Hub / Azupuro")+"</p></section>";
    }
