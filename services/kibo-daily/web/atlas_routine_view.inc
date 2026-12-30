    using RoutineBook=web::routine::Book;
    using RoutinePage=web::routine::Guide;
    using RoutineTime=web::routine::Reset;
    string RoutineTitle() const {return say("日课与体力","日課與體力","日課と原初の潮");}

    string HourStamp(int minute) const {
        auto pad=[](int n){return (n<10?"0"s:""s)+to_string(n);};
        auto days=minute/1440;
        minute%=1440;
        return pad(minute/60)+":"+pad(minute%60)+(days?" (+"+to_string(days)+say("天","天","日")+")":""s);
    }
    string WaitText(int minutes) const {
        return (minutes>=1440 ? to_string(minutes/1440)+say(" 天 "," 天 "," 日 "):""s)+
            (minutes%1440>=60?to_string((minutes%1440)/60)+say(" 小时 "," 小時 "," 時間 "):""s)+
            (!minutes || minutes%60?to_string(minutes%60)+say(" 分"," 分"," 分"):""s);
    }
    string RoutineNav(const CombatFields& v,const RoutineBook& b,int selected) const {
        string links;
        for (auto& [i,_]:b.sheets) {
            auto next=v;next[0]=i+1;
            links+=Choice(DraftURL("routine",next,"tasks"),Escape(web::routine::editions[i].name),i==selected);
        }
        return links.empty()?"":("<nav class=\"atlas-links agenda-langs\">"+links+"</nav>");
    }
    string DayJump() const {
        return "<nav class=\"atlas-links trial-jump\">"+Choice("#recover",say("回满时间","回滿時間","全回復まで"),false)+
            Choice("#tasks",say("每日","每日","デイリー"),false)+Choice("#week",say("每周","每週","ウィークリー"),false)+
            Choice("#supplies",say("副本收益","副本收益","素材と報酬"),false)+
            Choice("#journey-pass",say("通行证","通行證","漫遊記"),false)+
            Choice("#notes",say("自选提醒","自選提醒","自由メモ"),false)+"</nav>";
    }
    string StaminaPlan(const CombatFields& v,const RoutineBook& book,const RoutineTime& now,int zone,int reset) const {
        auto& r=book.rules;
        auto cap=v[2]?v[2]:r.cap,rate=v[3]?v[3]:r.rate;
        int away=v[5]*60+v[6];
        auto q=web::routine::Recover(v[1],cap,rate,v[4],away,v[7]);
        auto stamp=[&](int wait) {
            return wait<0?say("超过上限，无法自然恢复到目标","超過上限，無法自然恢復到目標","上限を超えるため自然回復だけでは不足"):
                wait==0?say("已达到","已達到","到達済み"):HourStamp(now.today+wait)+" · "+WaitText(wait);
        };
        string text="<section id=recover><h3>"+say("下次上线前","下次上線前","次のログインまで")+"</h3>";
        auto clock="UTC"+(zone>=0?"+"s:""s)+to_string(zone);
        text+="<p class=agenda-clock><time>"+HourStamp(now.today)+"</time> "+clock+" · "+
            say("每日","每日","毎日")+" "+HourStamp(reset*60)+" · "+
            say("还有 ","還有 ","あと ")+WaitText(now.toDaily)+" · "+
            say("距周一刷新 ","距週一更新 ","月曜の更新まで ")+WaitText(now.toWeekly)+"</p>";
        if (f.region=="global" && !v[19])
            text+="<p role=note>"+say("国际服暂按 UTC+8 试算，请按游戏计时选时区和换日点。",
                "國際服暫按 UTC+8 試算，請按遊戲計時選時區和換日點。","海外版の初期値は UTC+8 です。ゲーム内の時刻に合わせてください。")+"</p>";
        text+="<p class=atlas-meta>"+say("打开页面时计算。体力按上限 ","開啟頁面時計算。原初之流上限 ","表示時点での計算です。原初の潮の上限 ")+
            to_string(cap)+say("，每点 ","，每點 ","、1回復ごとに ")+to_string(rate)+say(" 分钟。"," 分鐘。"," 分。")+"</p>";
        auto number=[&](int i,string label){return ToolField(v,i,label,toolbox::routinePlan);};
        text+="<form method=get class=\"tool-form agenda-form\" action=\"/atlas#balance\">"+ToolInputs("routine");
        if (v[0]) text+=Hidden("sheet",to_string(v[0]));
        auto group=[&](string name,string body,bool show) {
            return "<details class=agenda-part"+(show?" open"s:""s)+"><summary>"+name+"</summary><div>"+body+"</div></details>";
        };
        text+=group(say("当前体力与离线时长","目前體力與離線時長","原初の潮と留守時間"),
            number(1,say("当前体力","目前體力","現在値"))+number(4,say("目标体力","目標體力","目標値"))+
            number(5,say("离线小时","離線小時","留守の時間"))+number(6,say("另加分钟","另加分鐘","追加の分数")),true);
        ListByName clocks{{"UTC+8",1},{"UTC+9",2},{"UTC",3},{"UTC−5",4},{"UTC+1",5}},hours;
        for (int i=0;i<24;++i) hours.emplace_back(HourStamp(i*60),i+1);
        text+=group(say("时区、换日与恢复规则","時區、換日與恢復規則","時間帯・更新・回復条件"),
            DraftSelect("clock",v[19],say("显示时区","顯示時區","時間帯"),clocks,say("按服区","依伺服器","地域別"))+
            DraftSelect("reset",v[20],say("换日时刻","換日時刻","更新時刻"),hours,say("按资料","依資料","資料に従う"))+
            number(2,say("上限 · 0 自动","上限 · 0 自動","上限 · 0 自動"))+
            number(3,say("每点分钟 · 0 自动","每點分鐘 · 0 自動","1回復の分数 · 0 自動"))+
            number(7,say("本轮已过分钟","本輪已過分鐘","前回回復からの分数")),v[19] || v[20] || v[2] || v[3] || v[7]);
        text+=group(say("周常、副本与剩余次数","週常、副本與剩餘次數","週課・素材・残り回数"),
            number(8,say("普通晶钥石","一般晶鑰石","通常の晶鍵石"))+
            number(9,say("周本已领奖次数","週本已領獎次數","週ボス報酬の受取回数"))+
            number(21,say("星识等级","星識等級","星識レベル"))+number(22,say("副本次数","副本次數","周回数")),
            v[8]||v[9]||v[21]!=10||v[22]!=1);
        text+=group(say("通行证目标与本周计划","通行證目標與本週計畫","漫遊記の目標と今週の予定"),
            number(10,say("当前等级","目前等級","現在レベル"))+number(11,say("目标等级","目標等級","目標レベル"))+
            number(12,say("每级 XP","每級 XP","1レベルの XP"))+number(13,say("本级已有 XP","本級已有 XP","レベル内 XP"))+
            number(14,say("本周已得 XP","本週已得 XP","今週の獲得済み XP"))+
            number(15,say("还做几次日课","還做幾次日課","追加日課の日数"))+
            DraftSelect("weekly",v[16],say("还领周活跃","還領週活躍","週の活躍報酬"),{{say("领取","領取","受取予定"),1}},say("跳过","略過","なし"))+
            number(17,say("本周其他限额内 XP","本週其他限額內 XP","今週の追加 XP（上限内）"))+
            number(18,say("后续完整周数","後續完整週數","以降の週数")),
            v[10]!=1||v[11]!=30||v[13]||v[14]||v[17]||v[18]);
        text+="<div class=atlas-links><button type=submit>"+say("计算计划","計算計畫","計算する")+"</button>"+
            Choice(ToolAddress("routine"),say("还原默认","還原預設","初期値に戻す"),false)+"</div></form>";
        text+="<div id=balance class=agenda-tide><h4>"+WaitText(away)+say("后上线","後上線","後にログイン")+
            " · "+HourStamp(now.today+away)+"</h4><p>"+say("现在至少用掉 ","現在至少用掉 ","今使う目安 ")+
            "<strong>"+to_string(q.spend)+"</strong>"+say("，最多保留 ","，最多保留 "," · 残す量 ")+to_string(q.leave)+"</p>";
        text+="<p>"+say("不消耗时，到时有 ","未消耗時，屆時有 ","消費しない場合の残量 ")+
            "<b>"+to_string(q.returned)+"</b> · "+say("可恢复 ","可恢復 ","回復機会 ")+to_string(q.ticks)+
            " · "+say("实际恢复 ","實際恢復 ","自然回復 ")+to_string(q.gain)+
            " · "+say("损失 ","損失 ","あふれ ")+to_string(q.wasted)+"</p>";
        text+="<p>"+say("达到 ","達到 ","目標 ")+to_string(v[4])+"　"+stamp(q.targetMinutes)+"<br>"+
            say("自然回满","自然回滿","全回復")+"　"+stamp(q.fullMinutes)+"</p>";
        if (q.ticks>cap) text+="<p role=note>"+say("即使清空，期间仍会溢出 ","即使清空，期間仍會溢出 ","使い切ってもあふれる量 ")+
            to_string(q.ticks-cap)+"</p>";
        if (v[7]>=rate) text+="<p role=note>"+say("已过分钟已按每点所需时间减 1 处理。","已過分鐘已依每點所需時間減 1 處理。","経過は回復間隔より1分短い値までです。")+"</p>";
        if (r.ale && r.tools && (r.cap!=book.altCap || r.rate!=book.altRate))
            text+="<p role=note>ProjectALE "+to_string(r.cap)+" / "+to_string(r.rate)+
                " · Promilia Tools "+to_string(book.altCap)+" / "+to_string(book.altRate)+"</p>";
        text+="<nav class=atlas-links>";
        for (int hours:{6,12,24}) {
            auto next=v;next[5]=hours;next[6]=0;
            text+=Choice(DraftURL("routine",next,"balance"),WaitText(hours*60),away==hours*60);
        }
        return text+Choice("#supplies",say("看副本消耗","看副本消耗","素材消費へ"),false)+"</nav></div></section>";
    }
    string TaskName(string_view s,int original) const {
        return Escape(lang==0 && original==0?web::Simplified(s):string(s));
    }
    string TaskLink(const string& text) const {
        // Classify the task itself. A translated row insertion must not move
        // the destination of every task below it by one.
        auto has=[&](std::initializer_list<string_view> words) {
            for (auto k:words) if (text.find(k)!=string::npos) return true;
            return false;
        };
        auto tool=[&](string_view mode,const string& title){return Choice(ToolAddress(mode),title+" →",false);};
        auto page=[&](string_view kind){return Choice(AtlasUrl(f,kind),Label(kind)+" →",false);};
        if (has({"對決","对决","キボファイト","Duel","duel"})) return tool("duel",DuelName());
        if (has({"交易","納品","order","Order Board","trade post","オーダー"})) return tool("sell",SaleTitle());
        if (has({"装备","裝備","装備","equipment","Equipment"})) return page("gear");
        if (has({"料理","cooking","cook ","烹飪","烹饪"})) return page("food");
        if (has({"觀測","观测","観測","gacha","wish","pulls"})) return tool("pull",say("预算","預算","予算"));
        if (has({"地圖","地图","寶箱","宝箱","chest","Chest"})) return Choice(MapTarget(),Label("map")+" →",false);
        if (has({"星结","星結","スターリンク","capture","Catch","Starlink","Star Link"})) return tool("catch",CatchName());
        if (has({"危機","危机","討伐","讨伐","Crisis","Boss"})) return page("stage");
        if (has({"委託","委托","依頼","Commission","commission"})) return page("stage");
        if (has({"靈子","灵子","アニマ","Anima"})) return page("anima");
        if (has({"角色","キャラ","character","Character"})) return tool("train",TrainName());
        if (has({"奇波","キボ","Kibo"})) return tool("grow",GrowTitle());
        if (has({"潮","原初","体力","體力","Tide","Stamina"})) return Choice("#recover",RoutineTitle()+" →",false);
        return {};
    }
    static string StrokeKey(const string& text) {
        // Invalidate a visual tick if the task at this position changes.
        unsigned value=0;
        for (unsigned char c:text) value=value*131u+c;
        return to_string(value);
    }
    string TaskSettings(bool shops=false,bool regions=false,bool book=false) const {
        string text="<div class=ink-settings hidden><label><input type=checkbox autocomplete=off data-save>"+
            say("在此浏览器记住勾选","在此瀏覽器記住勾選","この端末でチェックを記憶")+"</label><label>"+
            say("记录页","記錄頁","シート")+" <select data-folio>";
        for (int i=1;i<=10;++i) text+="<option value="+to_string(i)+">"+to_string(i)+"</option>";
        return text+"</select></label><span hidden data-ink-error>"+say("本机存储不可用","本機儲存無法使用","端末の保存領域が利用できません")+
            "</span></div><p class=atlas-meta>"+(book?say(
                "分服区和栏目保存进度。关闭保存会清除本栏当前记录页，包括筛选以外的项目。",
                "依伺服器和欄目儲存進度。關閉儲存會清除此欄目前記錄頁，包含篩選以外的項目。",
                "サーバーとカテゴリ別に保存します。オフにすると絞り込み対象外を含め、このカテゴリの現在のシートを消去します。"):regions?say("勾选按服区和地区保存在本机。换角色可切换记录页，关闭保存会清除本区当前页。","勾選按伺服器和地區儲存在本機。切換角色可切換記錄頁，關閉儲存將清除此區目前頁。","サーバーとエリアごとに端末に記録します。オフにするとこのエリアの選択中のシートのみ消去されます。"):shops?say("勾选只留在本机。新一期会清空已买，忽略的商品继续隐藏提醒。关闭保存会清除此记录页的勾选。","勾選只留在本機。新一期會清空已買，忽略的商品繼續隱藏提醒。關閉儲存會清除此記錄頁的勾選。","チェックは端末内のみ。購入済みは更新時に解除され、対象外は維持します。保存をオフにするとこのシートの記録を削除します。"):say("勾选不上传。重新打开时按本服换日和周一刷新。关闭保存会清除本页在这台设备上的勾选。",
            "勾選不上傳。重新開啟時依本服換日和週一更新。關閉儲存會清除此記錄頁在本機的勾選。",
            "チェックは送信しません。次に開くと日次・月曜の更新時刻を反映します。保存をオフにすると今のシートの記録を消去します。"))+"</p>";
    }
    string RoutineTick(const string& key,const string& revision,const string& name,int value,const string& link) const {
        return "<div class=agenda-row style=\"--score:"+to_string(value)+"\"><label><input type=checkbox autocomplete=off data-ink=\""+
            key+"\" data-stroke=\""+revision+"\"><span>"+name+"</span></label>"+
            (value?"<b>+"+to_string(value)+"</b>":""s)+link+"</div>";
    }
    string RoutineGroup(const string& heading,const string& entries,int count,string unit={}) const {
        return "<form class=agenda-checks data-sheet><h4>"+heading+"</h4>"+entries+
            "<div class=agenda-readout><span class=agenda-done>"+say("已勾 ","已勾 ","チェック ")+"</span> / "+
            to_string(count)+(unit.empty()?""s:" · <b class=agenda-sum>"+unit+" </b>")+
            "<button type=reset data-uncheck>"+say("重置本组","重設此組","この組を解除")+"</button></div></form>";
    }
    string ActivityList(const RoutineBook& b,const RoutinePage& p,const RoutineTime& date,int version,int group) const {
        string ticks;
        auto& rows=p.sections[group];
        bool score=group==3||group==5;
        for (std::size_t i=1;i<rows.size();++i) {
            auto& r=rows[i];
            auto period=group==3?date.day:group==5||group==8?date.week:0;
            string sourceText=r.front();
            // Share a visual check across editions only if row counts and
            // score ordering agree. New material clears the affected tick.
            auto& base=b.sheets.begin()->second.sections[group];
            if (base.size()==rows.size() && web::routine::Units(base[i][1])==web::routine::Units(r[1])) sourceText=base[i].front();
            auto label=TaskName(r.front(),version);
            ticks+=RoutineTick("g"+to_string(group)+"-"+to_string(i),to_string(period)+"-"+StrokeKey(sourceText),
                label,web::routine::Units(r[1]),TaskLink(label));
        }
        string name=TaskName(rows.front()[0],version);
        return RoutineGroup(name,ticks,int(rows.size()-1),score?say("活跃度","活躍度","活躍度"):"XP");
    }
    string ChestTasks(const RoutinePage& p,const RoutineTime& date,int version,int group) const {
        auto& rows=p.sections[group];
        string ticks;
        for (std::size_t i=1;i<rows.size();++i) {
            auto& r=rows[i];
            ticks+=RoutineTick("g"+to_string(group)+"-"+r[0],to_string(group==4?date.day:date.week),
                "<b>"+r[0]+"</b>　"+TaskName(r[1],version),0,"");
        }
        return RoutineGroup(TaskName(rows[0][0],version),ticks,int(rows.size()-1));
    }
    string SupplyPlan(const CombatFields& v,const RoutinePage& book,int version) const {
        auto& routes=book.sections[2];
        auto& stages=book.sections[7];
        string rows,head;
        int current=0;
        for (std::size_t i=1;i<stages.size();++i)
            if (web::routine::Units(stages[i][0])<=v[21]) current=int(i);
        string out="<section id=supplies><h3>"+say("体力花在哪里","體力花在哪裡","原初の潮の使い道")+"</h3>";
        for (auto& t:routes[0]) head+="<th scope=col>"+TaskName(t,version)+"</th>";
        head+="<th scope=col>× "+to_string(v[22])+"</th>";
        for (std::size_t i=1;i<routes.size();++i) {
            auto& row=routes[i];
            int cost=web::routine::Units(row[2])*v[22];
            auto next=v;next[4]=std::min(9999,cost);
            auto caption=[&](int i) {return "<small>"+TaskName(routes[0][i],version)+" </small>";};
            string total=cost<=9999?Choice(DraftURL("routine",next,"balance"),to_string(cost)+" →",false):to_string(cost);
            rows+=LabRow({TaskName(row[0],version),TaskName(row[1],version),caption(2)+Escape(row[2]),
                caption(3)+TaskName(row[3],version),caption(4)+TaskName(row[4],version),
                "<small>× "+to_string(v[22])+"　</small>"+total});
        }
        out+="<p class=atlas-meta>"+say("点总消耗，把目标体力带回试算。","點總消耗，把目標體力帶回試算。","合計の数字から目標値を設定できます。")+
            "</p><div class=agenda-dungeons>"+LabGrid(head,rows)+"</div>";
        rows.clear();head.clear();
        for (auto& t:stages[0]) head+="<th scope=col>"+TaskName(t,version)+"</th>";
        for (std::size_t i=1;i<stages.size();++i) {
            auto& row=stages[i];
            rows+=LabRow({Escape(row[0]),Escape(row[1]),Escape(row[2]),Escape(row[3]),Escape(row[4])},int(i)==current);
        }
        out+="<h4>"+say("首领挑战 · 单次记录","首領挑戰 · 單次紀錄","ボス挑戦・1回分")+"</h4>";
        if (current) {
            auto& row=stages[current];
            out+="<p>"+TaskName(stages[0][0],version)+" "+to_string(v[21])+" · × "+to_string(v[22])+" · "+
                TaskName(stages[0][2],version)+" <b>"+to_string(web::routine::Units(row[2])*1LL*v[22])+"</b> · "+
                TaskName(stages[0][4],version)+" <b>"+to_string(web::routine::Units(row[4])*1LL*v[22])+"</b></p>";
        } else out+="<p>"+say("尚未达到最低收录等级。","尚未達到最低收錄等級。","収録された最低レベル未満です。")+"</p>";
        return out+LabGrid(head,rows)+"<nav class=atlas-links>"+
            Choice(AtlasUrl(f,"stage"),Label("stage"),false)+TideLink()+Choice(ToolAddress("train"),TrainName(),false)+
            Choice(AtlasUrl(f,"gear"),Label("gear"),false)+Choice("#recover",say("调整次数","調整次數","周回数を変更"),false)+"</nav></section>";
    }
    string WeekBudget(const CombatFields& v,const RoutineBook& b,const RoutineTime& date) const {
        auto& r=b.rules;
        int keep=std::max(0,r.keyLimit-r.keyGain),remain=std::max(0,r.visits-v[9]);
        auto next=v;next[4]=std::min(9999,remain*r.fee);
        string text="<p>"+say("普通晶钥石每周恢复 ","一般晶鑰石每週恢復 ","通常の晶鍵石の週回復 ")+to_string(r.keyGain)+
            " · "+say("上限 ","上限 ","上限 ")+to_string(r.keyLimit)+
            " · "+say("本周至少用掉 ","本週至少用掉 ","今週中に使う目安 ")+
            "<b>"+to_string(std::max(0,v[8]-keep))+"</b></p><p>"+
            say("残影难度Ⅰ本周剩余 ","殘影難度Ⅰ本週剩餘 ","シャドウブレイズ難度Ⅰの残り ")+to_string(remain)+
            " × "+to_string(r.fee)+" = "+(remain*r.fee>9999?to_string(remain*r.fee):Choice(DraftURL("routine",next,"balance"),to_string(remain*r.fee)+" →",false))+"</p>";
        auto limit=std::max(0,r.weekLimit-v[14]);
        auto daily=std::min(v[15],8-date.weekday);
        int earned=daily*r.dayXp+v[16]*r.weekXp+v[17],used=std::min(limit,earned);
        auto target=std::max(0,(v[11]-v[10])*v[12]-v[13]);
        int later=v[18]*std::min(r.weekLimit,r.dayXp*7+r.weekXp);
        text+="<h4>"+say("通行证进度试算","通行證進度試算","漫遊記の進み方")+"</h4><p>"+
            say("本周剩余额度 ","本週剩餘額度 ","今週の残り枠 ")+to_string(limit)+" / "+to_string(r.weekLimit)+
            " XP · "+say("计划获得 ","計畫獲得 ","獲得予定 ")+to_string(used)+" XP</p><p>"+
            to_string(daily)+" × "+to_string(r.dayXp)+" + "+to_string(v[16])+" × "+to_string(r.weekXp)+" + "+
            to_string(v[17])+" = "+to_string(earned)+" XP</p>";
        if (daily!=v[15] || v[13]>=v[12] || earned>limit)
            text+="<p class=atlas-meta>"+say("日课次数以本周剩余天数为限。已填本级经验抵扣目标差值，周经验只算额度内的部分。",
                "日課次數以本週剩餘天數為限。已填本級經驗抵扣目標差值，週經驗只算額度內的部分。",
                "日課は今週の残り日数まで。現在レベルの経験値を引き、週間上限を適用します。")+"</p>";
        text+="<p>Lv. "+to_string(v[10])+" → "+to_string(v[11])+" · "+
            say("还需 ","還需 ","必要 ")+to_string(target)+" XP · "+
            say("后续每个完整周按 7 次日课和 1 次周常，合计 ","之後每個完整週以 7 次日課和 1 次週常計算，合計 ",
                "以降は週ごとに日課7回・週課1回、合計 ")+to_string(later)+" XP · "+
            say("最终缺口 ","最終缺口 ","不足 ")+"<b>"+to_string(std::max(0,target-used-later))+" XP</b></p>";
        return text+"<p class=atlas-meta>"+say("按自填的固定每级经验估算，活动和赛季任务可能重合，不自动相加。","按自填的固定每級經驗估算，活動與賽季任務可能重疊，不自動相加。",
            "1レベルの必要値を固定した試算です。イベントとシーズンの重複を避けるため自動合算はしません。")+"</p>";
    }
    string AgendaExtras(const RoutineTime& date) const {
        string rows;
        auto todo=[&](int key,const string& text,const string& url,const string& title) {
            rows+=RoutineTick("tip"+to_string(key),to_string(key<=4?date.day:date.week),text,0,
                Choice(url,title+" →",false));
        };
        todo(1,say("看野外特殊奇波","看野外特殊奇波","特殊キボを確認"),
            Url(TopicFilter(f,3),"view"),say("野外日报","野外日報","フィールド日報"));
        todo(2,say("检查孵化与原蛋","檢查孵化與原蛋","孵化とタマゴを確認"),
            Url(TopicFilter(f,-5),"view"),say("孵化日报","孵化日報","孵化日報"));
        todo(3,say("家园收获与补给","家園收穫與補給","農園の回収と食料補充"),AtlasUrl(f,"farm"),Label("farm"));
        todo(4,say("领取限时奖励","領取限時獎勵","期間報酬の確認"),AtlasUrl(f,"codes"),Label("codes"));
        todo(5,say("整理本周采集路线","整理本週採集路線","今週の採取ルート"),MapTarget(),Label("map"));
        todo(6,say("核对行商与库存","核對行商與庫存","商人と在庫の確認"),ToolAddress("sell"),SaleTitle());
        todo(7,say("检查奇波对决牌组","檢查奇波對決牌組","キボファイトのデッキ確認"),ToolAddress("duel"),DuelName());
        todo(8,say("本周特殊奇波","本週特殊奇波","今週の特殊キボ"),AtlasUrl(f,"kibo",500313),Label("kibo"));
        todo(9,say("查看商店限购","查看商店限購","購入制限の確認"),ToolAddress("shops"),ShopTitle());
        auto own=say("自选提醒","自選提醒","自由メモ");
        string out="<section id=notes>"+RoutineGroup(say("每日与每周提醒","每日與每週提醒","毎日と毎週のメモ"),rows,9);
        out+="<details class=\"atlas-skill pulse-detail\"><summary>"+own+"</summary><p class=atlas-meta>"+
            say("便签只留在当前页面，不上传也不随勾选保存。","便箋只留在當前頁面，不上傳也不隨勾選儲存。","自由メモはこのページだけで使えます。送信・保存はしません。")+"</p>";
        for (int i=1;i<=3;++i) {
            auto title=own+" "+to_string(i);
            out+="<div class=agenda-note><label><input type=checkbox autocomplete=off aria-label=\""+
                title+" · "+say("已完成","已完成","完了")+"\"></label><input type=text autocomplete=off maxlength=80 aria-label=\""+
                title+"\" placeholder=\""+title+"\"></div>";
        }
        return out+"</details></section>";
    }
    string RoutineDesk(int from=-1) const {
        auto v=f.plan.mode=="routine"?f.plan.values:toolbox::Initial(toolbox::routinePlan);
        using namespace web::routine;
        RoutineBook fallback;
        const auto& b=data.matches?data.matches->agenda:fallback;
        auto& r=b.rules;
        if (from>=0 && from<Planner) v[0]=from+1;
        int selected=v[0]?v[0]-1:lang==2?1:lang==3?2:0;
        if (!b.sheets.contains(selected) && !b.sheets.empty()) selected=b.sheets.begin()->first;
        const int zones[]{f.region=="jp"?9:8,8,9,0,-5,1};
        int zone=zones[v[19]];
        int base=f.region=="jp"?r.resetJst:r.resetCn;
        int reset=v[20]?v[20]-1:(base+zone-zones[0]+24)%24;
        auto moment=std::chrono::duration_cast<std::chrono::seconds>(std::chrono::system_clock::now().time_since_epoch()).count();
        auto current=Calendar(moment,v[20]?zone:zones[0],v[20]?reset:base);
        current.today=(current.today+(v[20]?0:(zone-zones[0])*60)+1440)%1440;
        string text="<section id=routine class=\"tool-budget pet-study agenda\" data-agenda=\""+Escape(f.region)+"\"><h2>"+
            RoutineTitle()+" · "+Realm(f)+"</h2>";
        if (!b.sheets.empty()) text+=DayJump();
        if (!(r.tools && r.ale))
            text+="<p class=atlas-meta>"+say("部分来源同步中，默认值仅供试算。","部分來源同步中，預設值僅供試算。","一部データは同期中です。初期値で試算します。")+"</p>";
        if (f.region!="jp" && b.altCap && !v[2]) v[2]=r.cap==b.altCap?0:b.altCap;
        if (f.region!="jp" && b.altRate && !v[3]) v[3]=r.rate==b.altRate?0:b.altRate;
        text+=StaminaPlan(v,b,current,zone,reset);
        text+="<p class=atlas-meta>"+Credit((r.tools?"Promilia Tools"s:""s)+(r.tools&&r.ale?" · ":"")+(r.ale?"ProjectALE":""))+"</p>";
        if (b.sheets.contains(selected)) {
            auto& p=b.sheets.at(selected);
            text+="<section id=tasks><h3>"+say("活跃与领奖","活躍與領獎","活躍と報酬")+"</h3>"+
                RoutineNav(v,b,selected)+"<p class=atlas-meta>"+Credit("PromiliaDex · "+string(editions[selected].name));
            if (!selected && !lang) text+=" · 简中转写";
            text+=" · "+say("切换资料不改变服区。","切換資料不改變伺服器。","資料を切り替えても選択中のサーバーは変わりません。")+"</p>";
            text+=TaskSettings()+"<div class=agenda-columns>"+ActivityList(b,p,current,selected,3)+ChestTasks(p,current,selected,4)+"</div>";
            auto payout=[&](int n) {return "<p class=atlas-meta>"+Credit("ProjectALE · JP")+" · "+
                say("活跃 100 · 秘虹晶 ","活躍 100 · 秘虹晶 ","活躍度 100 · 秘虹晶 ")+to_string(n)+"</p>";};
            if (r.ale) text+=payout(r.daily);
            text+="</section><section id=week><h3>"+say("本周","本週","今週")+"</h3><div class=agenda-columns>"+
                ActivityList(b,p,current,selected,5)+ChestTasks(p,current,selected,6)+"</div>";
            if (r.ale) text+=payout(r.weekly);
            text+="</section>"+SupplyPlan(v,p,selected)+"<section id=journey-pass><h3>"+
                say("通行证与周常","通行證與週常","漫遊記と週課")+"</h3>"+
                WeekBudget(v,b,current)+Choice("#recover",say("修改经验与次数","修改經驗與次數","回数と XP の変更"),false);
            text+=ActivityList(b,p,current,selected,8);
            for (int group:{9,10}) text+=DisclosurePanel(TaskName(p.sections[group].front()[0],selected),
                ActivityList(b,p,current,selected,group));
            text+="</section>";
        } else text+=TaskSettings()+"<p>"+say("任务明细正在同步。","任務明細正在同步。","任務の資料を同期中です。")+"</p>";
        return text+AgendaExtras(current)+"<script defer src=\"/assets/map.js?v="+web::MapRevision()+"\"></script></section>";
    }
