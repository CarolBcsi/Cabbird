    string SoulName() const {return say("灵子对比","靈子比較","アニマ比較");}
    string SoulURL(int id,int wearer=0,int level=100,int echo=1) const {
        auto v=toolbox::Initial(toolbox::souls);
        if (id) v[0]=id;
        v[3]=level;v[4]=wearer;v[5]=echo;
        return DraftURL("soul",v,"soul");
    }
    string SoulTrigger(int id) const {
        if (id==10086) return say("施放星鸣技后 12 秒内提高暴击率。","施放星鳴技後 12 秒內提高暴擊率。","星響スキル発動後の12秒間、会心率が上昇。");
        if (id==10148) return say("每次普攻叠一层暴击率，持续 3 秒，最多 5 层。","每次普攻疊一層暴擊率，持續 3 秒，最多 5 層。","通常攻撃ごとに会心率が上昇。3秒間、最大5層。");
        if (id==10164) return say("持有至少 2 枚暗印记时，重击、星鸣技、星决技命中分别叠 1、2、3 层。每种间隔 3 秒，最多 4 层，持续 12 秒。",
            "持有至少 2 枚暗印記時，重擊、星鳴技、星決技命中分別疊 1、2、3 層。每種間隔 3 秒，最多 4 層，持續 12 秒。",
            "闇の刻印2個以上で、チャージ攻撃・星響・星極の命中時に各1・2・3層。各3秒間隔、最大4層、12秒間。");
        return {};
    }
    struct SoulRow {
        const web::heroes::detail::Page* page{};
        const readings::Link* link{};
        const readings::Link* levelPage{};
        bool extraRow{};
        const encounter::Json* item{};
        const encounter::Json* levels{};
        std::span<const int> exp;
        int extra{};
    };
    string SoulLevels(const SoulRow& a) const {
        if (!a.levelPage) return {};
        auto url=ArticleURL(string(a.levelPage->site->origin)+a.levelPage->page->path);
        if (auto p=url.find('#');p!=string::npos) url.erase(p);
        return "<nav class=atlas-links>"+Choice(url+"#sheet-match",
            say("逐级属性","逐級屬性","レベル別ステータス")+" · EN →",false)+"</nav>";
    }
    SoulRow SoulAt(int id) const {
        SoulRow row;
        for (auto* book:{BattleJP()?data.heroes.jp.get():data.heroes.cn.get(),
                         BattleJP()?data.heroes.cn.get():data.heroes.jp.get()}) {
            if (!book || !book->rows.contains(id) || !web::heroes::detail::Anima(id)) continue;
            row.page=&book->rows.at(id);
            auto it=book->exp.find(row.page->rarity);
            if (it!=book->exp.end() && it->second.size()>=100) row.exp=it->second;
            break;
        }
        if (data.matches && data.matches->animaLevels.contains(id)) row.levelPage=data.matches->animaLevels.at(id);
        if (data.matches) if (auto* o=data.matches->Get("anima",id))
            for (auto i:o->articles) {
                auto& l=data.matches->links[i];
                if (l.site->key=="ale" && l.guide && !l.historical &&
                    l.page->path.find("/progression/spirits/")!=string::npos) {row.link=&l;break;}
            }
        if (data.encounters && data.encounters->base && (row.item=data.encounters->Find("essences",id))) {
            row.extraRow=data.encounters->additional.contains(id);
            auto& a=data.encounters->AnimaData(*row.item);
            if (a.is_object()) {
                row.levels=&a;
                for (auto& [key,values]:a.items()) {
                    int stat=encounter::AsId(key);
                    if (stat!=1 && stat!=3 && stat!=5 && values.is_array()) {
                        if (row.extra) {row.extra=0;break;}
                        row.extra=stat;
                    }
                }
            }
        }
        if (!row.levels && row.levelPage) {
            row.extra=readings::facts::SoulExtra(row.levelPage->guide->sheets[0].columns.back());
            row.extraRow=true;
        }
        return row;
    }
    string SoulAttr(int key) const {
        auto title=HitAttribute(key%1000);
        return key>=1000 && key<2000?title+say("加成","加成","補正"):title;
    }
    string SoulStat(const SoulRow& a,int level,int col) const {
        if (!a.levels && a.levelPage && col) {
            auto& line=a.levelPage->guide->sheets[0].rows[level-1];
            return Escape(line[col==1?1:col==3?2:col==5?3:4]);
        }
        if (!a.levels || !col) return "—";
        auto& curve=encounter::Index(*a.levels,col);
        if (!curve.is_array() || curve.size()<std::size_t(level)) return "—";
        int value=encounter::Tier(curve,level-1,-1);
        if (value<0) return "—";
        if (col==7 || col==8 || (col>=1000 && col<2000)) return HitValue(value/100.,2)+"%";
        return to_string(value);
    }
    string SoulSource(const SoulRow& a,int from,int to) const {
        string note;
        if (!a.exp.empty()) note="AzurPromiliaData";
        if (a.levels && !a.extraRow) note+=" · Hideout";
        bool agree=true;
        for (auto* link:{a.link,a.levelPage}) if (link) {
            note+=link==a.link?" · ALE Lab":" · Ennead";
            auto& sheet=link->guide->sheets[0];
            for (int level=from;level<=to && agree;++level) {
                auto& record=sheet.rows[level-1];
                if (link==a.link && !a.exp.empty() && record[6]!=to_string(a.exp[level-1])) agree=false;
                if (!a.levels || (link==a.levelPage && a.extraRow)) continue;
                int i=0;
                for (int key:{1,3,5,a.extra}) {
                    bool percent=key==7 || key==8 || (key>=1000 && key<2000);
                    if (readings::facts::SoulUnits(record[++i],percent)!=encounter::Tier(encounter::Index(*a.levels,key),level-1,-2))
                        agree=false;
                }
            }
        }
        if (a.levels && (a.link || (a.levelPage && !a.extraRow))) note+=" · "+(agree?say("区间数值一致","區間數值相同","区間内一致"):
            say("区间数值有差异，请查逐级表。","區間數值有差異，請查逐級表。","数値に差があります。各レベルの表を確認してください。"));
        return note;
    }
    string SoulPairings(const SoulRow& a) const {
        if (!a.link) return SoulLevels(a);
        string body;
        for (auto& s:a.link->guide->sheets) {
            if (s.name=="装備例" || s.name=="キャラ" || s.name=="入手先") {
                auto heading=s.name=="装備例"?say("装备示例","裝備示例","装備例"):
                    s.name=="キャラ"?say("推荐角色","推薦角色","おすすめキャラ"):say("获取途径","取得方式","入手方法");
                string items;
                if (s.name=="入手先" && lang!=2) heading+=" · JP";
                for (auto& values:s.rows) {
                    auto& text=values.back();
                    auto* obj=readings::GuideName(*data.matches,text,s.columns.back());
                    if (!items.empty()) items+=" · ";
                    if (obj && (obj->book=="gear" || obj->book=="hero") && !LocalTarget(*obj).empty())
                        items+=Choice(LocalTarget(*obj),Escape(obj->Name(lang)),false);
                    else if (text=="星臨者" && s.name=="キャラ")
                        items+=Companion(199001,false)+" #199001 / "+Companion(199002,false)+" #199002";
                    else items+=Escape(text);
                }
                body+="<div><dt>"+heading+"</dt><dd>"+items+"</dd></div>";
            }
        }
        auto url=ArticleURL(string(a.link->site->origin)+a.link->page->path);
        if (auto p=url.find('#');p!=string::npos) url.erase(p);
        return "<dl class=soul-pairs>"+body+"</dl><nav class=atlas-links>"+
            Choice(url+"#sheet-match",say("逐级数值与技能","逐級數值與技能","レベル別データとスキル")+" →",false)+"</nav>"+SoulLevels(a);
    }
    string SoulKey(const SoulRow& a,int from,int to) const {
        if (!a.levels && !a.levelPage) return "<p>"+say("基础属性待核，已知经验和技能仍可查。","基礎屬性待核，已知經驗和技能仍可查。","基礎能力は未確認。経験値とスキルは確認できます。")+"</p>";
        string out="<dl class=soul-numbers>";
        for (int key:{1,3,5,a.extra}) if (key) {
            auto line=from==to?""s:"<small>"+SoulStat(a,from,key)+" → </small>";
            out+="<div><dt>"+SoulAttr(key)+"</dt><dd>"+line+"<b>"+SoulStat(a,to,key)+"</b></dd></div>";
        }
        return out+"</dl>";
    }
    string SoulPreview(int id) const {
        auto a=SoulAt(id);
        if (!a.page) return {};
        return "<section class=soul-panel><h3>"+say("等级成长","等級成長","レベル成長")+
            " · Lv.1 → 100</h3>"+SoulKey(a,1,100)+SoulPairings(a)+"<p class=atlas-meta>"+SoulSource(a,1,100)+"</p></section>";
    }
    string SoulCard(int id,const CombatFields& v) const {
        auto a=SoulAt(id);
        if (!a.page) return "<p role=status>#"+to_string(id)+" · "+say("未找到这件灵子。","找不到此靈子。","アニマが見つかりません。")+"</p>";
        const int low=v[2],high=v[3],actor=v[4],echo=v[5],have=v[6];
        const auto* labels=web::heroes::detail::Game(data.heroes,lang==2?"jp":"cn",id);
        if (!labels) labels=a.page;
        string out="<article class=soul-panel><header>"+Companion(id)+"<span>★"+to_string(a.page->rarity+1)+
            " · "+Escape(Ink(labels->role))+"</span></header>"+SoulKey(a,low,high);
        if (!a.exp.empty()) {
            int amount=a.exp[high-1]-a.exp[low-1];
            int limit=low<100?a.exp[low]-a.exp[low-1]:0;
            if (have && have>=limit) out+="<p role=status>"+say("级内经验超出范围，未扣减。","級內經驗超出範圍，未扣減。","レベル内の経験値が範囲外のため未反映です。")+"</p>";
            else amount=std::max(0,amount-have);
            out+="<p class=soul-xp><b>"+to_string(amount)+"</b> EXP · Lv."+to_string(low)+" → "+to_string(high)+"</p>";
        }
        std::int64_t cost=0;
        string stages;
        for (auto& r:a.page->ranks) {
            if (r.level<low || r.level>=high) continue;
            cost+=r.coins;
            stages+="<li>Lv."+to_string(r.level)+" · "+say("星识","星識","星識")+" "+to_string(r.condition)+
                " · "+to_string(r.coins)+"</li>";
        }
        if (!stages.empty()) out+="<details class=atlas-skill><summary>"+say("突破费用","突破費用","突破費用")+" · "+
            to_string(cost)+"</summary><p>"+say("假设尚未突破当前上限。仅计货币，材料未列入。","假設尚未突破目前上限。僅計貨幣，未計材料。","現在の上限を突破する前の費用です。素材は含みません。")+"</p><ul>"+stages+"</ul></details>";
        for (auto& skill:a.page->skills) {
            auto effect=web::heroes::detail::AnimaEffect(skill,echo-1);
            if (!effect.empty()) out+="<p class=soul-echo>"+say("共鸣效果","共鳴效果","共鳴効果")+" · "+to_string(echo)+" · <b>"+Escape(effect)+"</b></p>";
        }
        if (auto trigger=SoulTrigger(id);!trigger.empty()) out+="<p class=atlas-meta>"+trigger+"</p>";
        if (actor && a.item && data.encounters->Actor(actor)) {
            bool same=encounter::CanEquip(*a.item,*data.encounters->Actor(actor));
            out+="<p>"+Companion(actor,false)+" · "+(same?
                say("职业相同，满足条件时计入效果","職業相同，符合條件時計入效果","同じ職業です。条件を満たすと効果を反映"):
                say("跨职业，仅计基础属性","跨職業，僅計基礎屬性","職業が異なるため基礎能力のみ反映"))+"</p>";
        }
        out+="<nav class=atlas-links>";
        if (auto* b=Battles();b && b->spirits.contains(id)) {
            auto q=toolbox::Initial(toolbox::squad);
            if (b->heroes.contains(actor)) q[0]=actor;
            q[2]=id;
            out+=Choice(DraftURL("squad",q),SquadName()+" →",false);
        }
        if (a.item && !data.encounters->heroes.empty()) {
            auto trial=toolbox::Initial(toolbox::strike);
            if (actor && data.encounters->Actor(actor)) trial[0]=actor;
            else for (auto& [n,info]:data.encounters->heroes) if (encounter::CanEquip(*a.item,info->doc)) {trial[0]=n;break;}
            trial[13]=id;trial[14]=high;trial[15]=echo;
            if (data.encounters->Actor(trial[0])) {
                out+=Choice(DamageURL(trial),Escape(MemberTitle(trial[0]))+" · "+StrikeTitle()+" →",false);
                trial[encounter::Mode]=1;
                out+=Choice(DamageURL(trial,"rotation"),CycleTitle()+" →",false);
            }
        }
        return out+"</nav>"+SoulPairings(a)+"<p class=atlas-meta>"+SoulSource(a,low,high)+"</p></article>";
    }
    string SoulDesk() const {
        const auto& v=f.plan.values;
        auto id=v[0],other=v[1];
        ListByName list;
        std::set<int> seen;
        for (auto* sheet:{data.heroes.cn.get(),data.heroes.jp.get()}) if (sheet)
            for (auto& [n,entry]:sheet->rows) if (web::heroes::detail::Anima(n) && seen.insert(n).second)
                list.emplace_back(MemberTitle(n)+" · ★"+to_string(entry.rarity+1),n);
        std::sort(list.begin(),list.end());
        auto heroes=data.encounters?ActorLabels(*data.encounters):ListByName{};
        string out="<section id=soul class=tool-budget><h2>"+SoulName()+" · "+to_string(list.size())+"</h2>"+
            "<form method=get action=\"/atlas#soul-result\" class=\"tool-form soul-form\">"+ToolInputs("soul")+
            "<fieldset><legend>"+say("装备选择","裝備選擇","装備選択")+"</legend><div>"+
            DraftSelect("ess",id,Label("anima"),list,{},false)+
            DraftSelect("other",other,say("对比对象","比較對象","比較対象"),list,say("只看一件","只看一件","単体表示"))+
            DraftSelect("wearer",v[4],Label("hero"),heroes,say("按职业试搭","依職業試搭","職業別に試す"))+
            "</div></fieldset><fieldset><legend>"+say("共同条件","共同條件","共通条件")+"</legend><div>"+
            ToolField(v,2,say("当前等级","目前等級","現在レベル"),toolbox::souls)+
            ToolField(v,3,say("目标等级","目標等級","目標レベル"),toolbox::souls)+
            ToolField(v,5,say("共鸣","共鳴","共鳴"),toolbox::souls)+
            ToolField(v,6,say("级内已有经验","級內已有經驗","レベル内の経験値"),toolbox::souls)+
            "</div></fieldset><div><button type=submit>"+say("查看成长与搭配","查看成長與搭配","成長と装備を確認")+
            "</button>"+Choice(ToolAddress("soul"),say("重置","重設","リセット"),false)+"</div></form>"+
            "<section id=soul-result><h3>Lv."+to_string(v[2])+" → "+to_string(v[3])+"</h3>";
        if (v[2]>v[3]) {
            auto flip=v;std::swap(flip[2],flip[3]);flip[6]=0;
            return out+"<p role=status>"+say("目标等级低于当前等级。","目標等級低於目前等級。","目標レベルが現在より低くなっています。")+
                Choice(DraftURL("soul",flip,"soul-result"),say("交换等级","交換等級","レベルを入れ替え"),false)+"</p></section></section>";
        }
        if (other==id) out+="<p role=status>"+say("两栏相同，仅显示一次。","兩欄相同，只顯示一次。","同一のアニマは1件だけ表示します。")+"</p>";
        out+="<nav class=atlas-links>";
        for (auto level:{30,50,60,70,80,90,100}) if (level>=v[2]) {
            auto step=v;step[3]=level;
            out+=Choice(DraftURL("soul",step,"soul-result"),"Lv."+to_string(level),level==v[3]);
        }
        out+="</nav><div class=soul-grid>"+SoulCard(id,v);
        if (other && other!=id) out+=SoulCard(other,v);
        out+="</div></section><nav class=atlas-links>"+Choice(AtlasUrl(f,"anima"),Label("anima"),false)+
            Choice(ToolAddress("pull"),say("观测预算","觀測預算","観測の計画"),false);
        return out+"</nav></section>";
    }
