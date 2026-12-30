    using CycleResult=encounter::rotation::Trial;
    string CycleTitle() const {return say("连招模拟","連招模擬","ローテーション");}
    string MarkLabel() const {return say("初始调谐印记","初始調諧印記","開始時の印");}
    string StartingEnergy() const {return say("初始能量","初始能量","開始時のエネルギー");}
    string CycleAddress() const {
        auto v=f.plan.mode=="strike" && f.plan.calculated?f.plan.values:toolbox::Initial(toolbox::strike);
        if (!v[encounter::Mode]) {
            v[encounter::Mode]=1;
            if (f.plan.mode!="strike" || !f.plan.calculated) v[49]=5;
        }
        return DamageURL(v,"rotation");
    }
    string CycleLink(CombatFields v) const {
        if (v[encounter::Mode]) return Choice("#rotation",CycleTitle()+" ↓",false);
        v[encounter::Mode]=1;
        return Choice(DamageURL(v,"rotation"),CycleTitle()+" →",false);
    }
    string ActionName(char c) const {
        switch(c) {
        case 'a':return MoveKind("normal");
        case 'h':return say("重击","重擊","重撃");
        case 'r':return say("冲刺攻击","衝刺攻擊","ダッシュ攻撃");
        case 's':return MoveKind("starcall");
        case 'u':return MoveKind("stardecree");
        case 'i':case 'o':return MoveKind("starlink");
        case 'd':return say("闪避","閃避","回避");
        case 'f':return say("派生","派生","派生");
        case 'c':return say("蓄力","蓄力","溜め");
        case 'w':return say("等待","等待","待機")+" 0.5 s";
        default:return say("换人","換人","交代")+" "+string(1,c);
        }
    }
    string Crew(const CycleResult& z,int i) const {
        auto& p=z.team[i];
        if (!p.clock) return "—";
        auto name=MemberTitle(p.build.hero);
        if (name.empty()) name=string(encounter::Label(*p.build.actor));
        return Escape(name);
    }
    string CastName(const encounter::rotation::Cast& cast) const {
        string s=ActionName(cast.action.key);
        if (cast.action.chain>0) s+=" "+to_string(cast.action.chain);
        return s;
    }
    string CycleEdit(const CombatFields& v,const string& seq,const CycleResult& z) const {
        namespace rt=encounter::rotation;
        auto href=[&](string value,string_view where="rotation",int select=0){
            auto q=v;q[encounter::Mode]=2;q[encounter::HitPage]=1;q[54]=select;
            return DamageURL(q,where,"strike",&value);
        };
        auto reset=v;reset[encounter::Mode]=1;reset[encounter::HitPage]=1;reset[54]=0;
        auto at=v[54]>0 && std::size_t(v[54])<=seq.size()?std::size_t(v[54]):0;
        auto len=seq.size();
        string out="<section id=presses><header class=rot-sub><h4>"+say("出招顺序","出招順序","入力順")+"</h4><small>"+
            to_string(len)+" / "+to_string(rt::MaxCommands)+"</small></header>";
        if (len) {
            out+="<ol class=rot-order>";
            for (std::size_t j=0;j<len;++j) {
                string label=ActionName(seq[j]);
                if (seq[j]>='1' && seq[j]<='3') label=Crew(z,seq[j]-'1')+" ↗";
                out+="<li><a href=\""+href(seq,"presses",at==j+1?0:int(j+1))+"\" data-key="+
                    string(1,seq[j])+(at==j+1?" aria-current=true":"")+"><small>"+to_string(j+1)+"</small>"+label+"</a></li>";
            }
            out+="</ol>";
        }
        if (at) {
            auto dir=[&](int delta,const string& name){
                string edit=seq;
                std::swap(edit[at-1],edit[int(at)-1+delta]);
                return Choice(href(edit,"presses",int(at)+delta),name,false);
            };
            out+="<nav class=atlas-links><b>"+to_string(at)+" · "+ActionName(seq[at-1])+"</b>";
            if (at>1) out+=dir(-1,say("前移","前移","前へ"));
            if (at<len) out+=dir(1,say("后移","後移","後ろへ"));
            out+=Choice(href(string(seq).erase(at-1,1),"presses"),say("移除这步","移除此步","削除"),false)+
                Choice(href(seq,"presses"),say("回到队尾","回到隊尾","末尾へ"),false)+"</nav>";
        }
        if (len<rt::MaxCommands) {
            out+="<p class=atlas-meta>"+(at?say("在选中步骤后插入","在選中步驟後插入","選択した操作の後に追加"):
                say("点招式追加，点上方步骤可移动或删除。","點招式追加，點上方步驟可移動或刪除。","操作を追加します。上の手順を選ぶと移動・削除できます。"))+"</p><nav class=rot-add>";
            for (char key:string_view("ahsudw123")) {
                string label=ActionName(key);
                if (key>='1' && key<='3') {
                    if (!z.team[key-'1'].clock || (key=='1' && !z.team[1].clock && !z.team[2].clock)) continue;
                    label="↗ "+Crew(z,key-'1');
                }
                string update=seq;update.insert(at?at:len,1,key);
                out+="<a data-add="+string(1,key)+" href=\""+href(update,"presses",at?int(at+1):0)+"\">"+label+"</a>";
            }
            out+="</nav>";
        }
        out+="<nav class=atlas-links id=rot-reset>";
        if (len) out+=Choice(href(seq.substr(0,len-1),"presses"),say("撤回末步","撤回末步","最後を削除"),false)+
            Choice(href("","presses"),say("清空","清空","クリア"),false);
        out+=Choice(DamageURL(reset,"rotation"),say("整套预设","整套預設","基本コンボ"),false)+Choice("#outfit",
            say("改队伍与条件","改隊伍與條件","編成と条件を変更")+" ↓",false);
        if (len) out+=Choice("#cycle-results",say("看结果","看結果","結果へ")+" ↓",false);
        return out+"</nav></section>";
    }
    string CycleTrace(const CycleResult& z,double limit) const {
        if (z.hits.empty() || z.trace.empty() || z.duration<=0) return {};
        string points;
        const auto stride=std::max<std::size_t>(1,(z.trace.size()+383)/384);
        for (std::size_t i=0;i<z.trace.size();++i) {
            if (i%stride && i+1!=z.trace.size()) continue;
            const auto& q=z.trace[i];
            if (!points.empty()) points+=';';
            points+=HitValue(q.frame/60.,3)+","+HitValue(q.damage)+","+HitValue(q.stance)+","+
                HitValue(q.energy[q.active],1)+","+to_string(q.active+1);
        }
        auto name=say("累计伤害","累計傷害","累計ダメージ");
        auto gauge=say("削韧累计","削韌累計","ブレイク蓄積");
        auto sp=say("在场能量","在場能量","出場中のエネルギー");
        return "<figure id=rot-trace hidden><figcaption><span>"+name+"</span><span>"+gauge+"</span><span>"+sp+
            "</span></figcaption><canvas role=img tabindex=0 aria-label=\""+name+" · "+gauge+" · "+sp+
            "\" data-stance=\""+HitValue(limit)+"\" data-points=\""+points+"\"></canvas><output></output></figure>"
            "<script defer src=\"/assets/map.js?v="+web::MapRevision()+"\"></script>";
    }
    string CycleHits(const CycleResult& z,const CombatFields& v) const {
        if (z.hits.empty()) return {};
        constexpr int pageSize=32;
        int pages=(int(z.hits.size())+pageSize-1)/pageSize;
        int active=std::clamp(v[encounter::HitPage],1,pages);
        string next;
        if (pages>1) {
            auto step=[&](int n,const string& title) {
                auto q=v;q[encounter::HitPage]=n;
                return Choice(DamageURL(q,"impact-log"),title,false);
            };
            next="<nav class=atlas-links>";
            if (active>1) next+=step(active-1,"← "+say("上一页","上一頁","前へ"));
            next+="<b>"+to_string(active)+" / "+to_string(pages)+"</b>";
            if (active<pages) next+=step(active+1,say("下一页","下一頁","次へ")+" →");
            next+="</nav>";
        }
        int begin=(active-1)*pageSize;
        string out="<section id=impact-log><header class=rot-sub><h4>"+say("每次命中","每次命中","ヒット履歴")+
            " · "+Format(z.hits.size())+"</h4>"+next+"</header><ol start="+to_string(begin+1)+" class=rot-hits>";
        auto crit=say("暴击","暴擊","会心");
        auto expected=say("期望","期望","期待値");
        auto energy=say("能量","能量","エネルギー");
        for (int i=begin;i<std::min(begin+pageSize,int(z.hits.size()));++i) {
            auto& h=z.hits[i];
            auto& c=z.casts[h.cast];
            auto& x=h.value;
            auto mark=h.extra?say("超限","超限","オーバーリミット"):h.summon?say("召唤物","召喚物","召喚物"):""s;
            out+="<li><a href=\"#cast-"+to_string(h.cast)+"\"><time>"+HitValue(h.frame/60.,2)+" s</time> "+
                Crew(z,c.member)+" · "+CastName(c)+"</a><b>"+expected+" "+HitValue(h.damage)+"</b><small>"+
                (mark.empty()?"":mark+" · ")+(h.broken?say("已击破","已擊破","ブレイク中")+" · ":"")+
                say("普通","普通","通常")+" "+HitValue(h.broken?x.broken:x.normal)+" · "+crit+" "+HitValue(h.broken?x.brokenCrit:x.crit)+
                " ("+HitValue(x.chance*100,2)+"%) · "+HitAttribute(230)+" "+HitValue(h.stagger)+" · "+energy+
                " "+HitValue(h.energy,1)+"</small></li>";
        }
        return out+"</ol>"+next+"</section>";
    }
    string CycleResults(const CycleResult& z,const CombatFields& v,const encounter::Target& t) const {
        if (z.truncated) return "<p role=status>"+say("命中次数过多，请分段试算。","命中次數過多，請分段試算。","ヒット数が多すぎます。分割して計算してください。")+"</p>";
        double dps=z.duration?z.expected/z.duration:0;
        auto damage=say("期望伤害","期望傷害","期待ダメージ");
        auto times=say("命中","命中","ヒット");
        auto units=say("召唤物","召喚物","召喚物");
        auto extra=say("超限","超限","オーバーリミット");
        string out="<section id=cycle-results>";
        if (!z.missed.empty()) {
            out+="<aside role=status><b>"+say("跳过的操作","跳過的操作","スキップした操作")+"</b><ul>";
            for (auto& m:z.missed) {
                using Fail=encounter::rotation::Failure;
                auto why=m.why==Fail::Empty?say("请先添加队友","請先加入隊友","仲間を追加してください"):
                    m.why==Fail::Already?say("已在场","已在場","すでに出場中"):
                    m.why==Fail::Energy?say("60 秒内能量不足","60 秒內能量不足","60 秒以内にエネルギー不足"):
                    m.why==Fail::Delay?say("冷却超过 60 秒","冷卻超過 60 秒","クールタイムが60秒超"):
                    say("没有对应的动作数据","沒有對應的動作資料","動作データなし");
                out+="<li>"+to_string(m.press)+" · "+Crew(z,m.member)+" · "+why+"</li>";
            }
            out+="</ul></aside>";
        }
        if (z.casts.empty()) return out+"<p>"+say("从普攻开始，或选择整套预设。","從普攻開始，或選擇整套預設。","通常攻撃から始めるか、基本コンボを選択してください。")+"</p></section>";
        out+="<dl class=\"strike-stats rot-score\">"+Summary(damage,HitValue(z.expected+1e-7))+
            Summary("DPS",HitValue(dps))+Summary(say("耗时","耗時","所要時間"),HitValue(z.duration,2)+" s")+
            Summary(times,Format(z.hits.size()))+"</dl>";
        if (z.draws) out+="<p class=atlas-meta>"+say("仅模拟暴击波动","僅模擬暴擊波動","会心のみを変動させた試行")+
            " × "+Format(z.draws)+" · P5–P95　"+HitValue(z.low)+" – "+HitValue(z.high)+"</p>";
        out+=CycleTrace(z,t.stance);
        out+="<p>"+HitAttribute(230)+" "+HitValue(z.stagger)+" / "+HitValue(t.stance)+" · "+
            say("击破","擊破","ブレイク")+" × "+Format(z.breaks.size());
        for (std::size_t i=0;i<std::min<std::size_t>(z.breaks.size(),10);++i) out+="　"+HitValue(z.breaks[i]/60.,2)+" s";
        if (z.breaks.size()>10) out+=" …";
        if (t.hp>0 && z.expected>0) out+="<br>"+say("占目标生命","占目標生命","敵HPに対する割合")+" "+
            HitValue(z.expected/t.hp*100,2)+"% · "+say("同等秒伤下预计用时","相同秒傷下預計用時","同じDPSでの討伐時間")+
            " "+HitValue(t.hp/dps,1)+" s";
        out+="</p><div class=rot-team>";
        for (int i=0;i<3;++i) if (z.team[i].clock) {
            auto& p=z.team[i];
            out+="<article>"+Member(p.build.hero)+"<div><b>"+HitValue(p.damage)+"</b> · "+times+" "+to_string(p.count)+
                "<small>"+say("在场","在場","出場")+" "+HitValue(p.field/60.,2)+" s · "+
                say("剩余能量","剩餘能量","残りエネルギー")+" "+HitValue(z.energy[i],1)+"</small></div></article>";
        }
        out+="</div><p class=atlas-meta>"+say("换人","換人","交代")+" × "+to_string(z.switches)+" · "+MoveKind("starlink")+
            " × "+to_string(z.links)+" · "+units+" "+HitValue(z.summons)+" ("+to_string(z.summoned)+") · "+
            extra+" "+HitValue(z.extra)+" ("+to_string(z.overs)+")</p>";
        string elements;
        for (int i=1;i<10;++i) if (z.marks[i] || std::any_of(z.team.begin(),z.team.end(),[i](const auto& p){return p.build.element==i;}))
            elements+="　"+Escape(BattleLabel(combat::Element,i))+" "+to_string(z.marks[i]);
        if (!elements.empty()) out+="<p class=atlas-meta>"+say("结束时印记","結束時印記","終了時の印")+elements+"</p>";
        out+="<nav class=atlas-links>"+Choice("#presses",say("编辑连招","編輯連招","操作を編集")+" ↑",false);
        if (!z.hits.empty()) out+=Choice("#impact-log",say("逐次命中","逐次命中","ヒット履歴")+" ↓",false);
        out+="</nav><ol class=rot-casts>";
        int idx=0;
        for (auto& c:z.casts) {
            out+="<li id=cast-"+to_string(idx++)+"><time>"+HitValue(c.start/60.,2)+"–"+HitValue(c.end/60.,2)+" s</time><span>"+
                Crew(z,c.member)+" · "+CastName(c)+"</span><b>"+HitValue(c.damage+1e-7)+"</b><small>№ "+to_string(c.press)+" · "+times+
                " "+to_string(c.hits)+" · "+HitAttribute(230)+" "+HitValue(c.stance)+" · "+
                say("能量","能量","エネルギー")+" "+HitValue(c.energy,1);
            if (c.pause>.00001) out+=" · "+say("等待","等待","待機")+" "+HitValue(c.pause/60.,2)+" s";
            out+="</small></li>";
        }
        out+="</ol>"+CycleHits(z,v);
        return out+"</section>";
    }
    string CycleDesk(const Fight& book,const Loadout& in,const encounter::Target& t,const CombatFields& v) const {
        namespace rt=encounter::rotation;
        auto seq=v[encounter::Mode]==1?rt::Preset(book.Times(in.actor)):f.plan.sequence;
        auto z=rt::Simulate(book,in,t,seq);
        auto blank=v;blank[encounter::Mode]=0;blank[encounter::HitPage]=1;blank[54]=0;
        string out="<section id=rotation><header class=rot-sub><h3>"+CycleTitle()+"</h3>"+
            Choice(DamageURL(blank),say("返回单招","返回單招","単発計算へ"),false)+"</header>";
        if (!z.team[0].clock) return out+"<p role=status>"+say("此角色暂缺动作时序。","此角色暫缺動作時序。","このキャラの動作情報は未収録です。")+"</p></section>";
        out+="<p class=rot-vs><strong>"+Crew(z,0)+"</strong>　×　"+Escape(EncounterName("enemies",*t.foe))+" · Lv."+
            to_string(t.level)+"</p><nav class=rot-set>";
        for (int m:{0,1,3,5}) {
            auto next=v;next[49]=m;next[encounter::HitPage]=1;
            out+=Choice(DamageURL(next,"rotation"),MarkLabel()+" "+to_string(m),in.sigils==m);
        }
        out+="</nav><nav class=rot-set>";
        for (int e:{0,50,100}) {
            auto next=v;next[50]=e;next[encounter::HitPage]=1;
            out+=Choice(DamageURL(next,"rotation"),StartingEnergy()+" "+to_string(e),in.energy==e);
        }
        auto alt=v;alt[51]=!in.engaged;alt[encounter::HitPage]=1;
        out+=Choice(DamageURL(alt,"rotation"),(in.engaged?say("已受击","已受擊","被弾後"):say("尚未受击","尚未受擊","被弾前"))+" ⇄",false);
        out+="</nav><details class=rot-guide><summary>"+say("印记、能量和换人规则","印記、能量與換人規則","印・エネルギー・交代の条件")+
            "</summary><p>"+say("每种在队属性分别获得初始印记。面板按起始层数，后续消耗按实际余量结算。敌人从未击破开始。计时包含动作停顿、召唤物和飞行中的命中。",
            "每種在隊屬性分別獲得初始印記。面板按起始層數，後續消耗按實際餘量結算。敵人從未擊破開始。計時包含動作停頓、召喚物和飛行中的命中。",
            "各味方属性に初期の印を付与し、ステータスは開始時の値を使用。消費分は残数から計算します。敵は通常状態から開始し、硬直・召喚物・飛翔中の攻撃を含みます。")+
            "</p><p>"+say("闪避或受击后换人可触发星携技。队友沿用等级、技能、星祝、好感与料理，装备和面板覆盖只给首位。后台角色被动回能为在场的四分之一，命中回能为一半。等待指令设定两次输入的最短间隔。",
            "閃避或受擊後換人可觸發星攜技。隊友沿用等級、技能、星祝、好感與料理，裝備和面板覆寫只給首位。後台角色被動回能為在場的四分之一，命中回能為一半。等待指令設定兩次輸入的最短間隔。",
            "回避・被弾後は交代時に星閃スキルが発動できます。レベル・スキル・星祝・好感度・料理は共通で装備と補正は先頭のみ。控えの自然回復は4分の1、命中時は半分です。待機で入力の最短間隔を設定できます。")+
            "</p></details>";
        out+=CycleEdit(v,seq,z)+CycleResults(z,v,t);
        return out+"<nav class=atlas-links>"+Choice("#presses",say("回到连招","回到連招","操作へ戻る")+" ↑",false)+
            Choice("#outfit",say("配装与队友","配裝與隊友","装備と編成")+" ↓",false)+"</nav></section>";
    }
