    using Fight=encounter::Book;
    using Loadout=encounter::Setting;
    using Attack=encounter::Technique;
    string StrikeTitle() const {return say("伤害试算","傷害試算","ダメージ計算");}
    static string HitValue(double n,int places=0) {
        if (!std::isfinite(n) || std::abs(n)>9.e14) return "—";
        if (places<=0) return to_string(std::llround(n));
        int scale=places==1?10:places==2?100:1000;
        auto u=std::llround(std::abs(n)*scale);
        string s=(n<0 && u?"-"s:""s)+to_string(u/scale);
        if (u%scale) {
            auto digits=to_string(scale+u%scale).substr(1);
            while (!digits.empty() && digits.back()=='0') digits.pop_back();
            s+="."+digits;
        }
        return s;
    }
    string EncounterName(string_view group,const encounter::Json& row) const {
        int id=encounter::Int(row,"id");
        if (data.matches) {
            auto type=group=="roster"?"hero":group=="essences"?"anima":group=="foods"?"item":group=="gear"?"gear":"";
            if (*type) if (auto* obj=data.matches->Get(type,id)) {
                auto name=obj->Name(lang);
                if (!name.empty()) return Ink(name);
            }
            if (group=="enemies" && lang<2) {
                auto& lookup=data.matches->byShelfPath;
                auto item=lookup.find("enemy/"+to_string(id));
                if (item!=lookup.end() && item->second->note && !item->second->note->title.empty())
                    return Ink(item->second->note->title);
            }
        }
        auto name=encounter::Label(row);
        return name.empty()?"#"+to_string(id):string(name);
    }
    string DamageURL(const CombatFields& values,string_view anchor="result",string_view mode="strike",const string* sequence=nullptr) const {
        auto next=f;
        next.entry=next.atlasPick=0;next.page=1;next.reference.clear();next.collection.clear();next.q.clear();
        next.book="tools";next.plan={};next.plan.mode=mode;next.plan.values=values;next.plan.calculated=true;
        if (f.plan.mode=="strike" && values[encounter::Revision] && values[encounter::Revision]==f.plan.values[encounter::Revision])
            next.plan.stock=f.plan.stock;
        if (mode=="strike" && values[encounter::Mode]==2)
            next.plan.sequence=sequence?*sequence:f.plan.sequence;
        auto url=AtlasUrl(next,"tools",0,true);
        url.replace(url.rfind('#')+1,string::npos,anchor);
        return url;
    }
    string StrikeLink(string_view group,int id,int a=0,int b=0) const {
        if (!data.encounters || !data.encounters->base || data.encounters->heroes.empty()) return {};
        const auto& catalog=*data.encounters;
        auto trial=toolbox::Initial(toolbox::strike);
        if (!catalog.Actor(trial[0])) trial[0]=catalog.heroes.begin()->first;
        if (group=="hero" && catalog.Actor(id)) {
            trial[0]=id;
            if (a!=id && catalog.Actor(a)) trial[11]=a;
            if (b!=id && b!=a && catalog.Actor(b)) trial[12]=b;
        }
        else if (group=="anima" && catalog.Find("essences",id)) trial[13]=id;
        else if (group=="item" && catalog.Find("foods",id)) trial[16]=id;
        else if (group=="gear" && catalog.Find("gear",id)) {
            const auto& piece=*catalog.Find("gear",id);
            int slot=encounter::Int(piece,"slot");
            auto type=encounter::Int(piece,"cls");
            auto fits=[&](int actor) {
                return !type || encounter::Index(catalog.base->doc.at("classes"),type)==
                    string(encounter::Label(*catalog.Actor(actor),"role"));
            };
            if (!fits(trial[0])) for (auto& [actor,_]:catalog.heroes)
                if (fits(actor)) {trial[0]=actor;break;}
            if (slot<1 || slot>5) return {};
            trial[encounter::FirstGear+3*(slot-1)]=id;
        } else if (group=="enemy" && catalog.Find("enemies",id)) {
            trial[6]=0;trial[7]=id;
        } else return {};
        return Choice(DamageURL(trial,"strike"),StrikeTitle()+" →",false)+
            (group=="gear" || group=="hero" || group=="anima"?ToFit(trial,group=="gear"):""s);
    }
    string StrikeInput(const CombatFields& v,int key,const string& label) const {
        auto spec=toolbox::strike[key];
        auto value=toolbox::Display(spec,v[key]);
        return "<label><span>"+label+"</span><input type=number name="+spec.key+
            (spec.decimal?" inputmode=decimal step=0.01":" inputmode=numeric step=1")+
            " min="+toolbox::Display(spec,spec.minimum)+" max="+toolbox::Display(spec,spec.maximum)+
            (spec.initial<0?" placeholder=\""+say("自动","自動","自動")+"\"":" required"s)+" value=\""+value+"\"></label>";
    }
    string HitAttribute(int key) const {
        switch (key) {
        case 1:return say("攻击","攻擊","攻撃力");
        case 3:return say("防御","防禦","防御力");
        case 5:return say("生命","生命","HP");
        case 7:return say("暴击率","暴擊率","会心率");
        case 8:return say("暴击伤害","暴擊傷害","会心ダメージ");
        case 21:return say("伤害加成","傷害加成","与ダメージ");
        case 22:return say("减伤","減傷","ダメージ軽減");
        case 29:return say("防御穿透","防禦穿透","防御貫通");
        case 222:return say("削韧效率","削韌效率","ブレイク効率");
        case 229:return say("超限强度","超限強度","オーバーリミット");
        case 230:return say("削韧","削韌","ブレイク");
        }
        return "#"+to_string(key);
    }
    string MoveKind(string_view kind) const {
        if (kind=="normal") return say("普攻","普攻","通常攻撃");
        if (kind=="starcall") return say("星鸣技","星鳴技","星響スキル");
        if (kind=="stardecree") return say("星决技","星決技","星極スキル");
        if (kind=="starlink") return say("星携技","星攜技","星閃スキル");
        return Escape(kind);
    }
    string StrikeStats(const encounter::Build& actual,const encounter::Build& base) const {
        string rows;
        for (int key:encounter::attributes) {
            auto format=[&](double n) {return key==7 || key==8 || key==222?
                HitValue(n/100,2)+"%":HitValue(n);};
            auto diff=actual.Stat(key)-base.Stat(key);
            rows+="<div><dt>"+HitAttribute(key)+"</dt><dd>"+format(actual.Stat(key));
            if (std::abs(diff)>.01) rows+=" <small>"+(diff>0?"+"s:""s)+format(diff)+"</small>";
            rows+="</dd></div>";
        }
        return "<dl class=strike-stats>"+rows+"</dl>";
    }
    string MoveName(int actor,const Attack& move) const {
        auto& sheet=lang==2?data.heroes.jp:data.heroes.cn;
        if (lang!=3 && sheet && sheet->rows.contains(actor)) {
            for (auto& skill:sheet->rows.at(actor).skills) if (skill.id==move.id) {
                string label=Ink(skill.name);
                auto part=string_view(skill.labels);
                for (int i=0;i<move.index;++i) {
                    auto next=part.find(" / ");
                    if (next==part.npos) {part={};break;}
                    part.remove_prefix(next+3);
                }
                auto title=part.substr(0,part.find(" / "));
                if (!title.empty()) return Escape(label+" · "+Ink(title));
            }
        }
        return Escape(move.name)+" · "+Escape(move.section);
    }
    string TrialEffects(const Fight& book,const encounter::Build& b) const {
        string out;
        for (auto& effect:b.options) {
            if (effect.id<101 || effect.id>9999) continue;
            string list;
            for (auto& buff:effect.values) {
                auto& stat=encounter::Index(book.base->doc.at("stats"),buff.key);
                auto label=HitAttribute(buff.key);
                if (label.starts_with("#") && !encounter::Label(stat).empty()) label=string(encounter::Label(stat));
                const bool ratio=buff.calc==2 || encounter::Group(stat,"ratio")==true;
                if (!list.empty()) list+=" · ";
                if (buff.enemy) list+=say("目标","目標","対象");
                list+=Escape(label)+(buff.amount>0?" +"s:" "s)+
                    (ratio?HitValue(buff.amount/100.,2)+"%":to_string(buff.amount));
                if (!buff.tags.empty()) list+=say("（限定招式）","（限定招式）","（対象スキルのみ）");
            }
            auto description=list;
            if (effect.seconds>0) description+=" · "+to_string(effect.seconds)+" s";
            if (effect.max>1) description+=" · "+say("每层","每層","1層あたり");
            out+="<label><span>"+Escape(effect.name)+"<small>"+description+"</small></span>"+
                "<input type=number name=fx"+to_string(effect.id)+" required min=0 max="+to_string(effect.max)+
                " value="+to_string(effect.count)+" inputmode=numeric></label>";
        }
        if (out.empty()) return {};
        return "<details class=strike-fx><summary>"+say("条件效果与层数","條件效果與層數","条件効果とスタック")+
            " · "+to_string(b.options.size())+"</summary><p class=atlas-meta>"+
            say("填 0 关闭，填 1 开启。多层效果填实际层数。更换角色或装备后，请重新确认触发条件。",
                "填 0 關閉，填 1 開啟。多層效果填實際層數。更換角色或裝備後，請重新確認觸發條件。",
                "0で解除、1で有効。重複する効果は実際の数を指定。装備や編成の変更後は発動条件を確認してください。")+
            "</p><div>"+out+"</div></details>";
    }
    ListByName ActorLabels(const Fight& book) const {
        ListByName choices;
        for (auto& [id,who]:book.heroes) choices.emplace_back(EncounterName("roster",who->doc),id);
        std::sort(choices.begin(),choices.end());
        return choices;
    }
    ListByName StrikeItems(const Fight& book,string_view key,int slot=0) const {
        ListByName out;
        for (auto& row:book.base->doc.at(key)) {
            if (slot && encounter::Int(row,"slot")!=slot) continue;
            string label=EncounterName(key,row);
            if (key=="dungeons") {
                int level=encounter::Int(row,"level");
                auto& lineup=row.at("lineup");
                auto* enemy=book.Find("enemies",encounter::Int(lineup.front(),"id"));
                if (enemy && lang<2 && lineup.size()==1) {
                    auto translated=EncounterName("enemies",*enemy);
                    if (translated!=label) label=translated+" · "+label;
                }
                label+=" · Lv."+to_string(level)+" · #"+to_string(encounter::Int(row,"id"));
            }
            out.emplace_back(label,encounter::Int(row,"id"));
        }
        if (key=="essences") for (auto& [id,part]:book.additional)
            out.emplace_back(EncounterName(key,part.item),id);
        if (key!="dungeons") std::sort(out.begin(),out.end());
        return out;
    }
    string StrikeSelect(const Fight& book,const CombatFields& v,const encounter::Build& b,const encounter::Target& t) const {
        bool cycle=v[encounter::Mode]!=0;
        string out="<form class=\"tool-form strike-form\" id=outfit action=\"/atlas#"+string(cycle?"rotation":"result")+"\" method=get>"+ToolInputs("strike");
        if (cycle) out+=Hidden("cycle",to_string(v[encounter::Mode]));
        if (v[encounter::Mode]==2 && !f.plan.sequence.empty()) out+=Hidden("seq",f.plan.sequence);
        auto control=[&](int n,string label){return StrikeInput(v,n,label);};
        auto pick=[&](int n,string label,const ListByName& names,bool zero=true,string hint={}) {
            return DraftSelect(toolbox::strike[n].key,v[n],label,names,hint,zero);
        };
        auto heroes=ActorLabels(book);
        auto targets=StrikeItems(book,"enemies");
        auto rooms=StrikeItems(book,"dungeons");
        const auto stage=say("关卡","關卡","ステージ");
        const auto enemy=say("敌人","敵人","敵");
        const auto level=say("等级","等級","レベル");
        const auto skill=say("技能等级","技能等級","スキルレベル");
        const auto equipment=say("装备","裝備","装備");
        out+="<fieldset><legend>"+Label("hero")+"</legend><div class=strike-controls>"+
            pick(0,Label("hero"),heroes,false)+control(1,level)+control(4,skill)+
            control(2,say("星祝阶段","星祝階段","星祝段階"))+control(3,say("好感度","好感度","好感度"))+
            control(5,say("突破节点","突破節點","解放段階"))+"</div></fieldset>";
        out+="<fieldset><legend>"+say("作战环境","作戰環境","戦闘条件")+"</legend><div class=strike-controls>"+
            pick(6,stage,rooms,true,say("自选敌人及等级","自選敵人與等級","敵とレベルを指定"))+
            pick(7,enemy,targets,false)+control(8,say("自选等级","自選等級","指定レベル"))+
            pick(9,say("自选时等级压制","自選時等級壓制","指定時のレベル差補正"),
                {{say("副本","副本","ダンジョン"),0},{say("大世界","大世界","フィールド"),1}},false)+
            pick(10,say("比较状态","比較狀態","比較する状態"),
                {{say("常态","常態","通常"),0},{say("击破后","擊破後","ブレイク後"),1}},false)+
            control(49,MarkLabel()+" · 0–5")+control(50,StartingEnergy()+" · 0–100")+
            pick(51,say("开场已受击","開場已受擊","被弾済み"),
                {{say("否","否","いいえ"),0},{say("是","是","はい"),1}},false)+"</div>";
        if (t.room) {
            out+="<p class=atlas-meta>"+say("关卡锁定等级，只计算场内敌人。自由选择时把关卡改成第一项。",
                "關卡鎖定等級，只計算場內敵人。自由選擇時把關卡改成第一項。",
                "ステージ選択中は出現する敵とレベルに固定。自由に指定する場合は先頭の項目を選択。")+"</p>";
        }
        out+="</fieldset>";
        out+="<details><summary>"+say("队友、灵子与料理","隊友、靈子與料理","仲間・アニマ・料理")+"</summary><div class=strike-controls>"+
            pick(11,say("队友一","隊友一","仲間 1"),heroes)+pick(12,say("队友二","隊友二","仲間 2"),heroes)+
            pick(13,Label("anima"),StrikeItems(book,"essences"))+control(14,Label("anima")+level)+
            control(15,say("共鸣","共鳴","共鳴"))+pick(16,say("料理","料理","料理"),StrikeItems(book,"foods"))+
            "</div><nav class=atlas-links>"+Choice(SoulURL(v[13],v[0],v[14],v[15]),SoulName()+" →",false)+"</nav></details>";
        out+="<details><summary>"+equipment+" · "+say("强化与词条","強化與詞條","強化と特性")+"</summary><p class=atlas-meta>"+
            say("强化填 0 使用该件最高等级，高于上限时按上限。星级决定可用词条。",
                "強化填 0 使用該件最高等級，高於上限時按上限。星級決定可用詞條。",
                "強化 0 はその装備の最大値。上限を超えた場合は上限値。星数で対象の特性を選択。")+"</p>";
        const string labels[]{say("武器","武器","武器"),say("上装","上裝","上半身"),say("下装","下裝","下半身"),
            say("头颈","頭頸","頭・首"),say("手部","手部","手")};
        for (int i=0;i<5;++i) {
            int n=encounter::FirstGear+i*3;
            out+="<div class=\"strike-controls gear-row\">"+pick(n,labels[i],StrikeItems(book,"gear",i+1))+
                control(n+1,say("强化","強化","強化"))+control(n+2,say("星级","星級","星数"))+"</div>";
        }
        out+="</details><details><summary>"+say("用实际面板试算","使用實際面板試算","実際のステータスを入力")+
            "</summary><p class=atlas-meta>"+say("仅替换填入的属性，留空自动计算。百分数填面板数值，如 7.53。",
                "僅替換填入的屬性，留空自動計算。百分數填面板數值，如 7.53。",
                "入力項目のみ上書き。空欄は自動計算。% は表示どおり入力（例 7.53）。")+"</p><div class=strike-controls>";
        int at=encounter::FirstPanel;
        for (int key:{1,3,5,7,8,229,230}) out+=control(at++,HitAttribute(key)+(key==7 || key==8?" %":""));
        out+="</div></details><details><summary>"+say("额外修正","額外修正","追加補正")+
            "</summary><div class=strike-controls>";
        at=encounter::FirstAdjustment;
        for (auto label:{HitAttribute(29),HitAttribute(21),say("降低防御","降低防禦","防御力低下"),
            say("易伤","易傷","被ダメージ増加"),say("降低属性抗性","降低屬性抗性","属性耐性低下"),HitAttribute(222)})
            out+=control(at++,label+" %");
        ListByName elements;
        for (int i=0;i<10;++i) elements.emplace_back(BattleLabel(combat::Element,i),i+1);
        out+=pick(45,say("指定属性","指定屬性","属性の指定"),elements,true,say("技能原属性","技能原屬性","スキル本来の属性"))+
            "</div></details>"+TrialEffects(book,b)+Hidden("fxkey",to_string(encounter::OptionScope(book,v)));
        auto blank=toolbox::Initial(toolbox::strike);
        if (book.Actor(v[0])) blank[0]=v[0];
        return out+"<div class=draft-btn><button type=submit>"+(cycle?CycleTitle():say("计算伤害","計算傷害","計算する"))+"</button>"+
            Choice(DamageURL(blank,"strike"),say("重置配装","重設配裝","装備リセット"),false)+
            Choice(ToolAddress("strike"),say("恢复示例","恢復範例","初期設定"),false)+"</div></form>";
    }
    string StrikeMath(const encounter::Impact& x,bool cracked) const {
        auto coeff=[&](double n){return HitValue(n,3);};
        auto one=say("未暴击","未暴擊","非会心");
        auto crit=say("暴击","暴擊","会心");
        auto line="<div class=hit-line><header><b>"+Escape(BattleLabel(combat::Element,x.element))+" · "+
            HitAttribute(x.scale)+" "+HitValue(x.rate/100.,2)+"%</b><small>× "+to_string(x.times)+"</small></header>";
        line+="<dl>"+Summary(say("面板与倍率","面板與倍率","能力値 × 倍率"),coeff(x.raw))+
            Summary(say("防御系数","防禦係數","防御補正"),coeff(x.guard))+
            Summary(say("增伤与减伤","增傷與減傷","ダメージ補正"),coeff(x.bonus))+
            Summary(say("属性与抗性","屬性與抗性","属性と耐性"),coeff(x.elemental))+
            Summary(say("属性克制","屬性相剋","属性相性"),coeff(x.counter))+
            Summary(say("等级压制","等級壓制","レベル差"),coeff(x.pressure))+
            Summary(say("击破倍率","擊破倍率","ブレイク倍率"),coeff(cracked?x.fracture:1.))+
            Summary(HitAttribute(7),HitValue(x.chance*100,2)+"%")+Summary(HitAttribute(8),HitValue(x.critical*100,2)+"%")+
            Summary(one,HitValue(cracked?x.broken:x.normal))+Summary(crit,HitValue(cracked?x.brokenCrit:x.crit))+
            Summary(HitAttribute(230),x.measured?HitValue(x.stance):"—"s)+"</dl></div>";
        return line;
    }
    string StrikeLines(const CombatFields& v,const Loadout& in,const std::vector<Attack>& moves,
                       const std::vector<Attack>& plain) const {
        bool cracked=in.broken!=0;
        auto ordinary=say("常态","常態","通常");
        auto broken=say("击破后","擊破後","ブレイク後");
        auto average=say("暴击期望","暴擊期望","期待値");
        auto change=say("相对基础","相對基礎","基本値との差");
        string out="<section id=move-list><header><h3>"+say("技能逐段试算","技能逐段試算","スキル別の試算")+" · "+Format(moves.size())+
            "</h3><span>"+(cracked?broken:ordinary)+"</span></header>";
        auto swap=v;swap[10]=!cracked;swap[46]=swap[47]=0;
        out+="<nav class=atlas-links>"+Choice(DamageURL(swap,"move-list"),(cracked?ordinary:broken)+" →",false)+
            Choice("#outfit",say("改配装","改配裝","装備を変更")+" ↓",false)+"</nav>";
        out+="<p class=atlas-meta>"+say("每行是一种动作，展开可核对每击。期望按暴击率加权，先逐击取整。基础对照保留角色自身成长与条件。",
            "每列是一種動作，展開可核對每擊。期望依暴擊率加權，先逐擊取整。基本對照保留角色自身成長與條件。",
            "各行は別のアクションです。1 ヒットごとに丸め、会心率で加重平均。比較元には本人の成長と条件を含みます。")+"</p>";
        string last;
        for (std::size_t i=0;i<moves.size();++i) {
            const auto& m=moves[i];
            const auto& r=m.total;
            if (last!=m.kind) {last=m.kind;out+="<h4>"+MoveKind(m.kind)+"</h4>";}
            auto expected=[&](const auto& value){return cracked?value.brokenAverage:value.average;};
            auto name=MoveName(in.actor,m);
            auto key="hit-"+to_string(m.id)+"-"+to_string(m.index);
            auto focus=v;focus[46]=m.id;focus[47]=m.index;
            auto link=DamageURL(focus,key);
            bool show=v[46]==m.id && v[47]==m.index;
            auto compare=expected(r)-expected(plain.at(i).total);
            out+="<details class=strike-move id="+key+(show?" open"s:""s)+"><summary><span>"+name+
                "<small>"+(m.expanded?to_string(r.count)+" "+say("击","擊","ヒット"):say("合计倍率","合計倍率","合計倍率"))+" · "+HitAttribute(230)+" "+
                (r.measured?HitValue(r.stance):"—"s)+"</small></span><b><small>"+average+"</small> "+
                HitValue(expected(r))+"</b></summary><section>";
            out+="<table><thead><tr><th>"+say("状态","狀態","状態")+"</th><th>"+
                say("未暴击","未暴擊","非会心")+"</th><th>"+say("暴击","暴擊","会心")+"</th><th>"+
                say("期望","期望","期待値")+"</th></tr></thead><tbody>";
            for (bool br:{false,true}) {
                out+="<tr"+(cracked==br?" class=chosen"s:""s)+"><th scope=row>"+(br?broken:ordinary)+
                    "</th><td>"+HitValue(br?r.broken:r.normal)+"</td><td>"+HitValue(br?r.brokenCrit:r.crit)+
                    "</td><td>"+HitValue(br?r.brokenAverage:r.average)+"</td></tr>";
            }
            out+="</tbody></table><p>"+change+" "+(compare>=.5?"+"s:""s)+HitValue(compare)+" · "+
                Choice(link,say("此段链接","此段連結","この段のリンク"),false)+"</p>";
            if (!m.expanded) out+="<p>"+say("仅有技能总倍率，无法拆分命中和削韧。","僅有技能總倍率，無法拆分命中與削韌。",
                "合計倍率のみ。ヒット数とブレイク値は未確認です。")+"</p>";
            for (const auto& hit:m.hits) out+=StrikeMath(hit,cracked);
            out+="</section></details>";
        }
        return out+"</section>";
    }
    string StrikeParty(const CombatFields& v) const {
        auto plan=toolbox::Initial(toolbox::squad);
        plan[0]=v[0];plan[3]=v[11];plan[6]=v[12];plan[2]=v[13];
        return Choice(DraftURL("squad",plan),SquadName()+" →",false);
    }
    string StrikeForParty(const CombatFields& v) const {
        if (!data.encounters || data.encounters->heroes.empty()) return {};
        string out;
        for (int slot:{0,3,6}) {
            if (!data.encounters->Actor(v[slot])) continue;
            auto plan=toolbox::Initial(toolbox::strike);
            plan[0]=v[slot];
            int at=11;
            for (int other:{0,3,6}) if (slot!=other && v[other] && data.encounters->Actor(v[other]))
                plan[at++]=v[other];
            if (data.encounters->Find("essences",v[slot+2])) plan[13]=v[slot+2];
            out+=Choice(DamageURL(plan,"result"),Escape(MemberTitle(plan[0]))+" · "+StrikeTitle()+" →",false);
        }
        return out.empty()?out:"<nav class=atlas-links>"+out+"</nav>";
    }
    string StrikeTarget(const Fight& book,const CombatFields& v,const encounter::Target& t) const {
        auto text="<section class=strike-target><header><h4>"+Escape(EncounterName("enemies",*t.foe))+
            "</h4><span>Lv."+to_string(t.level)+" · "+BattleList(combat::Element,t.elements)+"</span></header>";
        if (t.room) {
            text+="<small>"+Escape(EncounterName("dungeons",*t.room))+" · #"+to_string(t.stage)+"</small>";
            if (t.fallback) text+="<p role=status>"+say("所选敌人不在这一关，已改用本关首位。","所選敵人不在這一關，已改用本關首位。",
                "指定した敵はこのステージにいないため、最初の敵を表示しました。")+"</p>";
            if (t.room->at("lineup").size()>1) {
                text+="<nav class=atlas-links>";
                for (const auto& enemy:t.room->at("lineup")) {
                    auto id=encounter::Int(enemy,"id");
                    auto who=v;who[7]=id;
                    if (auto* row=book.Find("enemies",id))
                        text+=Choice(DamageURL(who),Escape(EncounterName("enemies",*row)),t.id==id);
                }
                text+="</nav>";
            }
        }
        text+="<dl class=strike-stats>"+Summary(HitAttribute(5),HitValue(t.hp))+
            Summary(HitAttribute(3),HitValue(t.armor,1))+
            Summary(say("韧性","韌性","靭性"),HitValue(t.stance,1))+
            Summary(say("击破倍率","擊破倍率","ブレイク倍率"),"× "+HitValue(t.broken,2))+
            Summary(say("击破时长","擊破時長","ブレイク時間"),t.breakSeconds>0?HitValue(t.breakSeconds,2)+" s":"—"s)+"</dl>";
        return text+"</section>";
    }
#include "atlas_rotation_view.inc"
    string StrikeDesk() const {
        auto out="<section id=strike><h2>"+StrikeTitle()+"</h2><nav class=atlas-links>"+
            Choice(VerifyURL(2),VerifyTitle(2),false)+Choice(VerifyURL(3),VerifyTitle(3),false)+"</nav>";
        if (!data.encounters || data.encounters->heroes.empty()) return out+"<p>"+say("正在核对角色、敌人和命中数据。","正在核對角色、敵人和命中資料。","キャラ・敵・ヒット情報の確認中です。")+
            "</p>"+Choice(ToolAddress("squad"),SquadName()+" →",false)+"</section>";
        const auto& book=*data.encounters;
        CombatFields v=f.plan.calculated?f.plan.values:toolbox::Initial(toolbox::strike);
        out+="<p class=atlas-meta>"+Credit("Hideout Gacha")+" · "+Escape(encounter::Label(book.base->doc.at("meta"),"version"))+
            " · "+Label("hero")+" "+Format(book.heroes.size())+" · "+say("敌人","敵人","敵")+" "+
            Format(book.base->doc.at("enemies").size())+" · "+say("关卡","關卡","ステージ")+" "+
            Format(book.base->doc.at("dungeons").size())+"</p>";
        if (book.additional.contains(v[13])) out+="<p class=atlas-meta>Ennead · "+Escape(MemberTitle(v[13]))+" · "+SoulTrigger(v[13])+"</p>";
        if (!book.complete()) {
            out+="<small>"+say("其他角色资料仍在更新。","其他角色資料仍在更新。","ほかのキャラ情報は更新中です。")+"</small>";
            if (!f.plan.calculated && !book.Actor(v[0])) v[0]=book.heroes.begin()->first;
        }
        if (encounter::Readiness(book,v)) return out+"<p role=status>"+say("当前资料里找不到对应的角色、关卡或敌人。","目前資料裡找不到對應的角色、關卡或敵人。",
            "指定したキャラ、ステージ、または敵が見つかりません。")+"</p>"+Choice(ToolAddress("strike"),
            say("恢复示例","恢復範例","初期設定"),false)+"</section>";
        auto in=encounter::Settings(book,v,f.plan.stock);
        auto unit=encounter::Make(book,in);
        auto baseline=encounter::Make(book,in,true);
        auto target=encounter::Opponent(book,in.raid,in.enemy,in.foeLevel);
        if (!unit.actor || !target.foe) return out+"<p>"+say("资料待核实","資料待核實","確認中")+"</p></section>";
        auto skills=encounter::Kit(book,in,unit,target);
        auto plain=encounter::Kit(book,in,baseline,target,true);
        v[7]=target.id;
        auto stamp=encounter::OptionScope(book,v);
        out+="<section id=result><nav class=atlas-links>"+Choice("#outfit",say("修改条件","修改條件","条件を変更")+" ↓",false)+
            CycleLink(v)+ToFit(v)+Choice("#move-list",say("看技能","看技能","スキルを見る")+" ↓",false)+StrikeParty(v)+"</nav>";
        if (v[48]!=stamp && !f.plan.stock.empty()) out+="<p role=status>"+say("配装或队伍已变，条件效果已恢复初始值。","配裝或隊伍已變，條件效果已恢復初始值。",
            "装備や編成が変わったため、条件効果を初期値に戻しました。")+"</p>";
        v[48]=stamp;
        out+="<header class=strike-actor>"+Member(in.actor)+"<div><b>Lv."+to_string(unit.level)+" · "+
            Escape(BattleLabel(combat::Element,unit.element))+"</b><span>"+
            say("星祝","星祝","星祝")+" "+to_string(unit.baseStars)+" · "+say("好感","好感","好感度")+" "+to_string(unit.bond)+
            " · "+say("技能","技能","スキル")+" "+to_string(unit.skill)+"</span></div></header>";
        if (unit.baseStars!=in.stars) out+="<small>"+say("星祝已按等级上限调整。","星祝已依等級上限調整。","星祝はレベル上限に合わせて調整しました。")+"</small>";
        if (!unit.skipped.empty()) {
            out+="<p role=status>"+say("职业、部位不符、重复或缺档，已跳过","職業、部位不符、重複或缺檔，已略過","職業・部位の不一致、重複または未収録のため除外");
            for (int id:unit.skipped) out+=" #"+to_string(id);
            out+="</p>";
        }
        if (in.sigils>0) out+="<p class=atlas-meta>"+MarkLabel()+" · "+to_string(in.sigils)+"</p>";
        if (v[encounter::Mode]) out+=CycleDesk(book,in,target,v);
        out+=StrikeStats(unit,baseline)+StrikeTarget(book,v,target)+StrikeLines(v,in,skills,plain)+"</section>";
        out+=StrikeSelect(book,v,unit,target);
        return out+"<small>"+say("按公开参数估算，条件效果需手动确认。未读出的削韧用横线标识。多段取整、触发时机和实战增益会影响结果。",
            "按公開參數估算，條件效果需手動確認。未讀出的削韌用橫線標記。多段取整、觸發時機和實戰增益會影響結果。",
            "公開値に基づく試算です。条件効果は手動で指定します。未確認のブレイク値は横線で示します。端数処理や発動時刻で実戦値は変動します。")+"</small></section>";
    }
