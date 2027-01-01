    using FitReport=encounter::fitting::Report;
    using GearPick=encounter::fitting::Pick;
    using Exclusions=encounter::fitting::Omitted;
    string FitTitle() const {return say("自动配装","自動配裝","装備の組み合わせ");}
    string FitSlot(int i) const {
        const string names[]{say("武器","武器","武器"),say("上装","上裝","上半身"),say("下装","下裝","下半身"),
            say("头颈","頭頸","頭・首"),say("手部","手部","手")};
        return names[i];
    }
    string FitURL(const CombatFields& v,const Exclusions& omitted={},string_view section="matches") const {
        auto next=f;next.book="tools";next.reference.clear();next.collection.clear();next.q.clear();
        next.page=1;next.entry=next.atlasPick=0;next.plan={"fit",v,true,omitted};
        auto url=AtlasUrl(next,"tools",0,true);
        url.replace(url.rfind('#')+1,string::npos,section);
        return url;
    }
    string ToFit(const CombatFields& trial,bool pins=false) const {
        auto v=toolbox::Initial(toolbox::fitting);
        v[0]=trial[0];v[1]=trial[1];v[2]=trial[13];v[3]=trial[14];v[4]=trial[15];
        v[5]=trial[4];v[6]=trial[7];v[7]=trial[8];v[8]=trial[10];
        if (pins) for (int i=0;i<5;++i) v[12+i]=trial[encounter::FirstGear+3*i];
        return Choice(FitURL(v),FitTitle()+" →",false);
    }
    string FitTrial(const Fight& book,const CombatFields& v,const GearPick& set,const Loadout& in) const {
        auto trial=encounter::fitting::Trial(v,set.ids);
        trial[encounter::Revision]=encounter::OptionScope(book,trial);
        auto dest=f;
        dest.plan={"strike",trial,true,in.enabled};
        return AtlasView(dest,data).DamageURL(trial);
    }
    string FitForm(const Fight& b,CombatFields v,const Exclusions& removed,const FitReport& r) const {
        auto number=[&](int i,const string& title){return ToolField(v,i,title,toolbox::fitting);};
        auto menu=[&](int i,const string& title,const ListByName& names,bool allow=false,const string& prompt={}) {
            return DraftSelect(toolbox::fitting[i].key,v[i],title,names,prompt,allow);
        };
        auto out="<form id=loadout class=\"tool-form fit-fields\" method=get action=\"/atlas#matches\">"+ToolInputs("fit")+
            Hidden("owner",to_string(v[0]));
        for (auto& [id,_]:removed) out+=Hidden("omit"+to_string(id),"1");
        auto level=say("等级","等級","レベル");
        auto essences=StrikeItems(b,"essences");
        if (auto* hero=b.Actor(v[0])) {
            auto allowed=[&](int id) {
                auto* x=b.Find("essences",id);
                return x && encounter::CanEquip(*x,*hero);
            };
            std::stable_partition(essences.begin(),essences.end(),[&](auto& x){return allowed(x.second);});
            for (auto& [name,id]:essences) if (!allowed(id)) name+=" · "+say("仅属性","僅屬性","能力値のみ");
        }
        out+="<fieldset><legend>"+say("出战角色","出戰角色","戦闘キャラ")+"</legend><div>"+
            menu(0,Label("hero"),ActorLabels(b))+menu(2,Label("anima"),essences,true)+
            menu(9,say("装备和灵子条件","裝備和靈子條件","装備・アニマの条件"),
                {{say("仅常驻","僅常駐","常時のみ"),0},{say("各触发一层","各觸發一層","各 1 回と仮定"),1},
                 {say("假定满层","假定滿層","最大スタックと仮定"),2}})+
            menu(11,say("候选稀有度","候選稀有度","候補のレア度"),
                {{say("传说","傳說","レジェンド"),4},{say("史诗","史詩","エピック"),3},
                {say("稀有","稀有","レア"),2},{say("精良","精良","アンコモン"),1},{say("普通","普通","コモン"),0}})+
            "</div></fieldset>";
        out+="<details><summary>"+say("等级、敌人和强化","等級、敵人和強化","レベル・敵・強化")+
            "</summary><fieldset><div>"+number(1,Label("hero")+level)+number(3,Label("anima")+level)+
            number(4,say("共鸣","共鳴","共鳴"))+number(5,say("技能等级","技能等級","スキルレベル"))+
            menu(6,say("目标","目標","対象"),StrikeItems(b,"enemies"))+number(7,say("敌人等级","敵人等級","敵レベル"))+
            menu(8,say("敌人状态","敵人狀態","敵の状態"),{{say("常态","常態","通常"),0},{say("击破","擊破","ブレイク"),1}})+
            menu(17,say("强化","強化","強化"),FitEnhance())+number(18,say("词条星级","詞條星級","装備の星数"))+"</div></fieldset></details>";
        out+="<details class=fit-pins><summary>"+say("锁定部位","鎖定部位","部位を固定")+"</summary><fieldset><div>";
        for (int i=0;i<5;++i) out+=menu(12+i,FitSlot(i),StrikeItems(b,"gear",i+1),true,say("自动","自動","自動"));
        out+="</div></fieldset></details>";
        if (!r.limit && !r.moves.empty()) {
            out+="<details class=fit-casts"+(r.zero?" open"s:""s)+"><summary>"+
                say("调整各段使用次数","調整各段使用次數","各攻撃の使用回数")+"</summary><fieldset><div>";
            for (int i=0;i<int(r.casts.size());++i) {
                v[20+i]=r.casts[i];
                out+=number(20+i,to_string(i+1)+" · "+MoveName(v[0],r.moves[i]));
            }
            out+="</div></fieldset></details>";
        }
        out+="<div class=draft-btn><button type=submit>"+say("计算搭配","計算搭配","組み合わせを計算")+"</button>";
        auto fresh=v;
        for (int i=12;i<17;++i) fresh[i]=0;
        std::fill(fresh.begin()+20,fresh.end(),-1);
        fresh[10]=1;
        out+=Choice(FitURL(fresh,removed),say("解除锁定并恢复次数","解除鎖定並恢復次數","固定と回数をリセット"),false)+
            Choice(ToolAddress("fit"),say("恢复示例","恢復範例","初期設定"),false)+"</div></form>";
        return out;
    }
    static ListByName FitEnhance() {
        ListByName names;
        for (int n=0;n<=15;++n) names.emplace_back("+"+to_string(n),n+1);
        return names;
    }
    string FitPiece(const Fight& b,int id) const {
        if (auto* x=b.Find("gear",id)) return Escape(EncounterName("gear",*x));
        return "#"+to_string(id);
    }
    string FitStyle(const GearPick& set) const {
        if (set.four) return say("四件套","四件套","4 セット");
        if (set.sets[1]) return "2 + 2";
        return set.sets[0]?say("两件混搭","兩件混搭","2 セット混合"):say("散件","散件","セットなし");
    }
    string FitChoices(const Fight& b,const CombatFields& v,const Exclusions& removed,const FitReport& r) const {
        // Public loadout data only. The browser handles quantities and team
        // locks locally, without sending a roster or inventory to the site.
        std::set<encounter::fitting::Outfit> saved;
        string choices;
        auto add=[&](const GearPick& row) {
            if (!saved.emplace(row.ids).second) return;
            if (!choices.empty()) choices+=";";
            choices+=to_string(std::llround(row.damage));
            for(int id:row.ids) choices+=","+to_string(id);
        };
        for(auto& row:r.top) add(row);
        for(auto& row:r.distinct) add(row);
        for(auto& [id,row]:r.withItem) add(row);
        string out="<ol class=fit-ranks data-team-options=\""+choices+"\">";
        int place=0;
        for (auto& row:r.top) {
            auto change=v;change[10]=++place;
            auto amount=Format(std::llround(row.damage));
            string line="<small>"+to_string(place)+"</small><span class=fit-items>";
            for (int i=0;i<5;++i) {
                bool changed=place>1 && row.ids[i]!=r.top.front().ids[i];
                line+="<span"+(changed?" class=fit-change"s:""s)+"><small>"+FitSlot(i)+(changed?" ↔":""s)+"</small>"+
                    FitPiece(b,row.ids[i])+"</span>";
            }
            auto gap=std::llround(r.top.front().damage)-std::llround(row.damage);
            line+="</span><span class=fit-score><small>"+FitStyle(row)+"</small><strong>"+amount+"</strong>"+
                (place==1?""s:gap?"<small>−"+Format(gap)+"</small>":"<small>±0</small>"s)+"</span>";
            out+="<li>"+Choice(FitURL(change,removed,"fitted"),line,v[10]==place)+"</li>";
        }
        return out+"</ol>";
    }
    string FitDetails(const Fight& book,const CombatFields& v,const Exclusions& omitted,const FitReport& r) const {
        auto& pick=r.top[v[10]-1];
        auto in=encounter::fitting::Scenario(book,v,pick.ids);
        auto target=encounter::Opponent(book,0,in.enemy,in.foeLevel);
        auto build=encounter::Make(book,in);
        auto moves=encounter::Kit(book,in,build,target);
        auto trial=FitTrial(book,v,pick,in);
        auto title=say("方案","方案","候補")+" "+to_string(v[10]);
        auto out="<section id=fitted><h3>"+title+" · "+FitStyle(pick)+"</h3><nav class=atlas-links>"+
            Choice(trial,StrikeTitle()+" →",false)+Choice("#matches",say("换一套","換一套","別の候補"),false)+
            Choice(SoulURL(v[2],v[0],v[3],v[4]),SoulName()+" →",false)+
            Choice("#loadout",say("调整条件","調整條件","条件変更"),false)+Develop({v[0],0,0})+"</nav>";
        out+="<ul class=fit-pieces>";
        for (int i=0;i<5;++i) {
            auto id=pick.ids[i];
            bool fixed=v[12+i]==id;
            auto removed=omitted;removed[id]=1;
            auto next=v;next[10]=1;next[12+i]=fixed?0:id;
            auto original=FitPiece(book,id);
            string photo,url;
            if (data.matches) if (auto* obj=data.matches->Get("gear",id)) {
                url=LocalTarget(*obj);
                for (auto k:obj->articles) {
                    auto& hit=data.matches->links[k];
                    if (!hit.historical && hit.note && !hit.note->image.empty()) {photo=Photo(hit.note->image,48);break;}
                }
            }
            string set;
            if (auto* shelf=LifeBook();shelf && shelf->gearSet.contains(id))
                set=LifeLink({life::Set,shelf->gearSet.at(id)});
            if (set.empty()) if (auto* gear=book.Find("gear",id))
                if (auto* item=book.Find("sets",encounter::Int(*gear,"set"))) set=Escape(encounter::Label(*item));
            auto icon=photo+"<span><small>"+FitSlot(i)+"</small><b>"+original+"</b></span>";
            out+="<li><div>"+(url.empty()?icon:Choice(url,icon,false))+"</div><small>"+set+
                 "</small><nav class=atlas-links>"+Choice(FitURL(next,omitted),fixed?say("解锁","解鎖","解除"):say("锁定","鎖定","固定"),false);
            next[12+i]=0;
            if (removed.size()<=160) out+=Choice(FitURL(next,removed),say("我没有","我沒有","未所持"),false);
            out+="</nav></li>";
        }
        out+="</ul>";
        if (auto* v=LifeBook()) {
            auto entry=v->formulas.lower_bound({life::Forge,0});
            if (entry!=v->formulas.end() && entry->first.first==life::Forge)
                out+="<nav class=atlas-links>"+Choice(MakeAddress(entry->first),
                    say("选择锻造委托与备料 →","選擇鍛造委託與備料 →","鍛造依頼と素材を選ぶ →"),false)+"</nav>";
        }
        out+=StrikeStats(build,encounter::Make(book,in,true));
        string contributions;
        for (std::size_t i=0;i<moves.size();++i) if (auto n=r.casts[i]) {
            auto& row=moves[i];
            auto total=(in.broken?row.total.brokenAverage:row.total.average)*n;
            contributions+="<div><dt>"+to_string(i+1)+" · "+MoveName(v[0],row)+" <span style=\"white-space:nowrap\">× "+Format(n)+"</span></dt><dd>"+
                Format(std::llround(total))+(pick.damage>0?" <small>"+HitValue(100.*total/pick.damage,1)+"%</small>":""s)+"</dd></div>";
        }
        out+="<h4>"+say("各段期望伤害","各段期望傷害","攻撃ごとの期待ダメージ")+"</h4><dl class=fit-impact>"+contributions+"</dl>";
        string conditions;
        for (auto& opt:build.options) if (opt.count>0)
            conditions+="<li>"+Escape(opt.name)+" × "+to_string(opt.count)+"</li>";
        if (!conditions.empty()) out+="<details><summary>"+say("本轮生效的条件","本輪生效的條件","有効な条件")+
            "</summary><ul>"+conditions+"</ul></details>";
        return out+"</section>";
    }
    string FitDesk() const {
        auto out="<section id=fit><h2>"+FitTitle()+"</h2>";
        if (!data.encounters || data.encounters->heroes.empty() || !data.encounters->base) return out+Empty()+"</section>";
        auto& book=*data.encounters;
        auto v=f.plan.calculated?f.plan.values:toolbox::Initial(toolbox::fitting);
        if (!book.Actor(v[0]) && !f.plan.calculated) v[0]=book.heroes.begin()->first;
        if (encounter::Readiness(book,encounter::fitting::Trial(v))) return out+
            "<p>"+say("角色或目标尚未收录。","角色或目標尚未收錄。","キャラまたは敵が未収録です。")+"</p>"+
            Choice(ToolAddress("fit"),FitTitle()+" →",false)+"</section>";
        auto removed=f.plan.stock;
        auto r=encounter::fitting::Rank(book,v,removed);
        if (r.newActor) {
            std::fill(v.begin()+12,v.begin()+17,0);
            std::fill(v.begin()+20,v.end(),-1);
            out+="<p role=status>"+say("已换角色，部位锁定和招式次数已重置。","已換角色，部位鎖定和招式次數已重設。","キャラ変更のため固定装備と使用回数をリセットしました。")+"</p>";
        }
        v[19]=v[0];
        out+="<p>"+say("按技能属性筛选装备，逐套比较五个部位。锁定已有装备，或点「我没有」排除一件。",
            "按技能屬性篩選裝備，逐套比較五個部位。鎖定現有裝備，或點「我沒有」排除一件。",
            "スキルの属性に合わせて 5 部位を比較。所持品は固定でき、未所持の装備は候補から外せます。")+"</p>";
        out+=FitForm(book,v,removed,r);
        out+="<section id=matches><header class=fit-actor>"+Member(v[0])+"<div><b>"+FitTitle()+" · "+
            Format(r.tested)+say(" 套"," 套"," 通り")+"</b><small>Lv."+to_string(v[1])+" · "+
            Escape(EncounterName("enemies",*book.Find("enemies",v[6])))+" Lv."+to_string(v[7])+
            " · "+(v[8]?say("击破","擊破","ブレイク"):say("常态","常態","通常"))+"</small></div></header>";
        if (!removed.empty()) {
            out+="<nav class=\"atlas-links fit-removed\"><small>"+say("已排除 · 点名称恢复","已排除 · 點名稱恢復","除外中・名前で戻す")+"</small>";
            for (auto& [id,_]:removed) {
                auto rest=removed;rest.erase(id);
                out+=Choice(FitURL(v,rest),FitPiece(book,id)+" ＋",false);
            }
            out+=Choice(FitURL(v),say("全部恢复","全部恢復","すべて戻す"),false)+"</nav>";
        }
        if (r.unfit) out+="<p role=status>"+say("灵子职业不匹配或资料缺失，未计入限定效果。","靈子職業不符或資料缺失，未計入限定效果。","アニマのクラス不一致または未収録のため限定効果を除外しました。")+"</p>";
        if (r.top.empty()) {
            auto note=r.limit?say("可选组合过多，请先锁定部分装备。","可選組合過多，請先鎖定部分裝備。","候補が多すぎるため装備を固定してください。"):
                r.zero?say("请至少填入一次攻击。","請至少填入一次攻擊。","使用回数を入力してください。"):
                say("有部位无可用装备，请恢复排除项、换稀有度或解除锁定。","有部位無可用裝備，請恢復排除項、換稀有度或解除鎖定。","装備のない部位があります。除外・レア度・固定を確認してください。");
            return out+"<p role=status>"+note+"</p>"+Choice("#loadout",say("修改","修改","変更"),false)+"</section></section>";
        }
        v[10]=std::min(v[10],int(r.top.size()));
        out+="<p class=atlas-meta>"+say("按所选次数的个人期望伤害排序。↔ 表示与第一套不同，负数是伤害差。选择一行看详情。",
            "按所選次數的個人期望傷害排序。↔ 表示與第一套不同，負數是傷害差。選取一列看詳情。",
            "指定回数での個人の期待ダメージ順です。↔ は 1 位と違う装備、負の値はダメージ差です。行を選ぶと詳細を表示します。")+"</p>";
        out+=FitChoices(book,v,removed,r);
        out+="<nav class=\"atlas-links fit-style\">";
        for (auto& variant:r.styles) if (variant) {
            auto other=v;
            for (int i=0;i<5;++i) other[12+i]=variant->ids[i];
            other[10]=1;
            out+=Choice(FitURL(other,removed,"fitted"),FitStyle(*variant)+" · "+Format(std::llround(variant->damage)),false);
        }
        out+="</nav></section>"+FitDetails(book,v,removed,r);
        return out+"<p class=atlas-meta>"+
            say("比较同稀有度、职业和攻击属性适配的装备，锁定时可跨稀有度和属性。套装链接锁定该类最佳组合。强化按各自上限截取。默认采用满级星祝与好感，只计算常驻效果。可假设各条件同时生效，实际覆盖率、辅助收益和冷却未计入。",
                "比較同稀有度、職業與攻擊屬性相符的裝備，鎖定時可跨稀有度與屬性。套裝連結鎖定該類最佳組合。強化依各自上限截取。預設採用滿級星祝與好感，僅計常駐效果。可假定各條件同時生效，實際覆蓋率、輔助收益與冷卻未計入。",
                "同レア度でクラスと攻撃属性の合う装備を比較します。固定なら別レア度や属性も選べます。セットのリンクでその分類の最良候補を固定。強化は各上限まで。初期値は星祝・好感度最大、常時効果のみです。条件同時発動は仮定で、実際の稼働率、支援効果、クールタイムは含みません。")+
            "</p><small>"+Credit("Hideout Gacha · Ennead · アズプロ.com")+"</small></section>";
    }
