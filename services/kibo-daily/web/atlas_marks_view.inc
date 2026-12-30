    string ElementTitle() const {return say("印记与克制","印記與克制","刻印と相性");}
    string MarkName(int id) const {
        auto e=web::marks::Find(id);
        return e?Ink(lang==2?e->ja:e->cn):""s;
    }
    string ElementURL(int id,bool arena=false) const {
        auto v=toolbox::Initial(toolbox::elements);
        v[0]=id;v[1]=arena;
        return DraftURL("elements",v,"mark");
    }
    string MemberMarks(int id) const {
        if (!data.matches) return {};
        const auto& index=data.matches->elements;
        if (index.repeated.contains(id)) return Choice(ManualPath("tutorial",9501),
            say("再次获得上枚印记","再度取得上一枚印記","直前の刻印を再獲得"),false);
        auto it=index.marksByMember.find(id);
        if (it==index.marksByMember.end()) return {};
        string out;
        for (int tag:it->second) out+=Choice(ElementURL(tag),Element(f,tag)+MarkName(tag)+say("印记","印記","の刻印"),false);
        return out;
    }
    string GroupElementLink(const std::set<int>& live,bool arena,int first,int second) const {
        auto v=toolbox::Initial(toolbox::elements);
        v[1]=arena;
        for (auto e:live) if (web::marks::Find(e)) v[e+2]=1;
        for (auto e:{first,second}) if (web::marks::Find(e)) v[e+11]=1;
        for (int i:live) if (web::marks::Find(i)) {v[0]=i;break;}
        return Choice(DraftURL("elements",v,"versus"),say("多元素攻守对照","多元素攻守對照","複数属性を比較")+" →",false);
    }
    using MarkGroups=std::map<int,std::set<int>>;
    static const std::set<int>& MarkSet(const MarkGroups& groups,int e) {
        static const std::set<int> empty;
        auto it=groups.find(e);return it==groups.end()?empty:it->second;
    }
    string GroupMarks(const std::set<int>& active) const {
        if (!data.matches || active.empty()) return {};
        auto& idx=data.matches->elements;
        string out;
        auto list=[&](int mark,const MarkGroups& heroes,const MarkGroups& pets) {
            string names;
            for (int member:active)
                if (MarkSet(heroes,mark).contains(member) || MarkSet(pets,mark).contains(member))
                    names+=(names.empty()?""s:" · "s)+Escape(MemberTitle(member));
            return names;
        };
        auto missing=say("资料未列","資料未列","記載なし");
        for (auto& el:web::marks::list) {
            auto give=list(el.id,idx.providers,idx.companions);
            auto take=list(el.id,idx.consumers,idx.spenders);
            if (give.empty() && take.empty()) continue;
            out+=LabRow({Choice(ElementURL(el.id),Element(f,el.id)+MarkName(el.id),false),
                give.empty()?missing:give,take.empty()?missing:take},!give.empty() && !take.empty());
        }
        bool repeat=std::any_of(active.begin(),active.end(),[&](int id){return idx.repeated.contains(id);});
        if (out.empty() && !repeat) return {};
        if (!out.empty()) out=LabGrid(LabHead({say("印记","印記","刻印"),say("获得","獲得","付与"),say("消耗","消耗","消費")}),out);
        if (repeat) out+="<p>"+Choice(ManualPath("tutorial",9501),say("星临者的上一枚印记与上限规则","星臨者的上一枚印記與上限規則",
             "星臨者が直前の刻印を再獲得する条件")+" →",false)+"</p>";
        return DisclosurePanel(say("出战位的印记衔接","出戰位的印記銜接","出撃メンバーの刻印連携"),
            "<p class=atlas-meta>"+say("标星行同时列有获得和消耗。按触发技能核对出手顺序。","標星列同時列有獲得和消耗。請依技能條件核對順序。",
            "星印は付与・消費の両方が掲載された属性です。スキルの発動順も確認してください。")+"</p>"+out,true);
    }
    string MarkLesson(int id) const {
        auto* source=Handbook();
        if (!source || !source->lessons.contains(id)) return {};
        auto& item=source->lessons.at(id);
        return Choice(ManualPath("tutorial",id),Escape(LessonName(item))+" →",false);
    }
    string MarkPair(const CombatFields& v,const CombatBook& b,const web::marks::Index& idx) const {
        auto e=v[0];
        auto options=[&](auto& heroes,auto& pets) {
            ListByName result;
            for (int id:MarkSet(heroes,e)) if (b.heroes.contains(id)) result.emplace_back(Label("hero")+" · "+MemberTitle(id),id);
            for (int id:MarkSet(pets,e)) if (b.pets.contains(id)) result.emplace_back(Label("kibo")+" · "+MemberTitle(id),id);
            return result;
        };
        auto first=options(idx.providers,idx.companions);
        auto last=options(idx.consumers,idx.spenders);
        if (first.empty() || last.empty()) return {};
        string out="<form class=\"tool-form element-pair\" method=get action=\"/atlas#pair\">"+ToolInputs("elements");
        for (int i=0;i<21;++i) if (i==0 || v[i]) out+=Hidden(toolbox::elements[i].key,to_string(v[i]));
        out+="<fieldset><legend>"+say("试配同属性印记","試配同屬性印記","同じ刻印の組み合わせ")+"</legend><div>"+
            DraftSelect("give",v[21],say("获得方","獲得方","付与役"),first)+
            DraftSelect("spend",v[22],say("消耗方","消耗方","消費役"),last)+
            "</div></fieldset><div><button type=submit>"+say("核对搭配","核對搭配","組み合わせを確認")+"</button></div></form>";
        if (!v[21] && !v[22]) return out;
        auto contains=[](const ListByName& opts,int id) {
            return std::any_of(opts.begin(),opts.end(),[&](auto& r){return r.second==id;});
        };
        if (!contains(first,v[21]) || !contains(last,v[22])) return out+"<p role=alert>"+
            say("请从本印记的两栏各选一个成员。","請從此印記兩欄各選一名成員。","付与役と消費役を一人ずつ選択してください。")+"</p>";
        auto plan=toolbox::Initial(toolbox::squad);
        plan[17]=e;
        int people=0,companions=0;
        for (int id:{v[21],v[22]}) {
            if (b.heroes.contains(id) && plan[0]!=id) {plan[people*3]=id;++people;}
            if (b.pets.contains(id) && plan[1]!=id) {plan[companions*3+1]=id;++companions;}
        }
        out+="<p class=mark-linkup>"+Member(v[21])+"<span>→ "+Element(f,e)+MarkName(e)+" →</span>"+Member(v[22])+"</p>";
        if (companions>people) out+="<p class=atlas-meta>"+say("进入配队后，请为每只奇波选择一位出战角色。","進入組隊後，請為每隻奇波選擇一位出戰角色。",
            "編成画面でキボに対応する出撃キャラを追加してください。")+"</p>";
        out+="<nav class=atlas-links>"+Choice(DraftURL("squad",plan),SquadName()+" →",false);
        for (int id:{v[21],v[22]}) if (b.heroes.contains(id)) {
            if (idx.caveats.contains(id)) out+="<span lang=ja>"+Escape(idx.caveats.at(id))+"</span>";
            if (id==v[22] && v[21]==v[22]) break;
        }
        return out+"</nav>";
    }
    string MarkOwners(const CombatFields& v,const CombatBook& book,const web::marks::Index& idx) const {
        auto e=v[0];
        auto gallery=[&](const std::set<int>& ids) {
            string text;
            for (int id:ids) text+=Member(id);
            return text.empty()?"—":"<div class=mark-gallery>"+text+"</div>";
        };
        string out="<h3>"+MarkName(e)+say("印记由谁获得和消耗","印記由誰獲得和消耗","の刻印を付与・消費する仲間")+
            "</h3><nav class=atlas-links>";
        for (int i=0;i<=2;++i) {
            auto next=v;next[2]=i;
            out+=Choice(DraftURL("elements",next,"actors"),i?Label(i==1?"hero":"kibo"):say("全部","全部","すべて"),v[2]==i);
        }
        out+="</nav><div class=mark-roles>";
        auto role=[&](const string& title,const MarkGroups& heroes,const MarkGroups& pets) {
            string body="<section><h4>"+title+"</h4>";
            if (v[2]!=2) body+="<p class=atlas-meta>"+Label("hero")+" · "+to_string(MarkSet(heroes,e).size())+"</p>"+gallery(MarkSet(heroes,e));
            if (v[2]!=1) body+="<p class=atlas-meta>"+Label("kibo")+" · "+to_string(MarkSet(pets,e).size())+"</p>"+gallery(MarkSet(pets,e));
            return body+"</section>";
        };
        out+=role(say("获得印记","獲得印記","付与"),idx.providers,idx.companions)+
             role(say("消耗印记","消耗印記","消費"),idx.consumers,idx.spenders)+"</div>";
        auto* jp=web::sources::Find("hohzuki");
        out+="<p class=atlas-meta>"+Credit(Label("hero")+" · "+Escape(jp->name))+
            "　"+Credit(Label("kibo")+" · "+say("星原档案室","星原檔案室","星原資料室"))+
            "</p><nav class=atlas-links>";
        if (e==1) out+=MarkLesson(9601);
        out+=MarkLesson(9501)+MarkLesson(5801);
        out+=Choice(ArticleURL(string(jp->origin)+"azurpromilia-team-by-engraving/"),
            say("按印记查配队表","按印記查配隊表","刻印別編成表"),false)+"</nav>";
        std::set<int> heroes,pets;
        for (auto& [id,u]:book.heroes) if (HasCode(u.elements,e) && !MarkSet(idx.providers,e).contains(id) &&
            !MarkSet(idx.consumers,e).contains(id)) heroes.insert(id);
        for (auto& [id,u]:book.pets) if (HasCode(u.elements,e) && !MarkSet(idx.companions,e).contains(id) &&
            !MarkSet(idx.spenders,e).contains(id)) pets.insert(id);
        if (v[2]==1) pets.clear();
        if (v[2]==2) heroes.clear();
        if (!heroes.empty() || !pets.empty()) out+=DisclosurePanel(say("其他同属性成员","其他同屬性成員","同属性のほかの仲間")+
            " · "+to_string(heroes.size()+pets.size()),"<p class=atlas-meta>"+say(
                "仅属性相同，未核实能获得或消耗这枚印记。","僅屬性相同，未核實能獲得或消耗這枚印記。",
                "同属性です。この刻印の付与・消費は未確認です。")+"</p>"+gallery(heroes)+gallery(pets));
        return out;
    }
    string MarkDescription(const CombatFields& v,const CombatBook& book,const web::marks::Index& idx) const {
        auto e=v[0];
        auto& el=*web::marks::Find(e);
        string out="<section id=mark><nav class=\"atlas-links mark-compass\">";
        for (auto& option:web::marks::list) {
            auto next=v;next[0]=option.id;
            if (e!=next[0]) next[21]=next[22]=0;
            out+=Choice(DraftURL("elements",next,"mark"),Element(f,option.id)+MarkName(option.id),e==option.id);
        }
        out+="</nav>";
        auto* handbook=Handbook();
        string term;
        for (auto version:{lang,std::size_t(0),std::size_t(2),std::size_t(3)}) if (idx.terms[version].contains(e)) {
            term=idx.terms[version].at(e);break;
        }
        auto name=MarkName(e)+say("印记","印記","の刻印");
        out+="<header class=mark-heading>"+Element(f,e)+"<div><h3>"+name+"</h3>";
        if (!term.empty()) out+="<p class=atlas-meta>"+Credit(Escape(term)+" · AzuPro Hub")+"</p>";
        out+="</div></header>";
        if (handbook) {
            auto brief=[&](int id,const string& role) {
                auto it=handbook->lessons.find(id);
                if (it==handbook->lessons.end()) return ""s;
                auto& row=it->second;
                return "<section><h4>"+role+"</h4><p>"+Escape(Ink(row.steps[0]))+"</p>"+MarkLesson(id)+"</section>";
            };
            out+="<div class=mark-roles>"+brief(el.lesson,say("持有时","持有時","所持中"))+
                brief(el.lesson+1,say("触发超限","觸發超限","EX発動時"))+"</div>"+HandbookNote()+
                "<nav class=atlas-links>"+MarkLesson(5704)+MarkLesson(5705)+MarkLesson(5701)+"</nav>";
        }
        out+="</section><section id=actors>"+MarkOwners(v,book,idx)+"</section>";
        return out+"<section id=pair>"+MarkPair(v,book,idx)+"</section>";
    }
    string Matchup(const CombatFields& v,const CombatBook& b,const web::marks::Index& idx) const {
        bool arena=v[1]!=0;
        auto& grid=arena?b.duel:b.world;
        auto attack=say("攻击方","攻擊方","攻撃側"),defend=say("受击方","受擊方","防御側");
        auto title=say("多元素攻守","多元素攻守","属性の組み合わせ");
        auto scope=arena?DuelName():say("野外战斗","野外戰鬥","フィールド戦闘");
        auto out="<section id=versus><h3>"+title+"</h3><p class=atlas-meta>"+BattleScope()+" · "+scope+"</p>";
        auto mode=[&](bool battle,const string& name) {
            return "<button type=submit form=element-sides name=matchmode value="+to_string(battle?2:1)+
                " aria-pressed="+(battle==arena?"true":"false")+">"+name+"</button>";
        };
        out+="<div class=match-mode>"+mode(false,say("野外战斗","野外戰鬥","フィールド戦闘"))+
            mode(true,DuelName())+"</div>";
        std::vector<int> attacks,targets;
        auto side=[&](int offset,const string& label,std::vector<int>& ids) {
            string line="<fieldset><legend>"+label+"</legend><div class=mark-types>";
            for (auto& option:web::marks::list) {
                int n=option.id+offset;
                if (v[n]) ids.push_back(option.id);
                line+="<label><input type=checkbox name=\""+string(toolbox::elements[n].key)+"\" value=1"+
                    (v[n]?" checked":"")+"><span>"+Element(f,option.id)+MarkName(option.id)+"</span></label>";
            }
            return line+"</div></fieldset>";
        };
        out+="<form class=match-form id=element-sides method=get action=\"/atlas#versus\">"+ToolInputs("elements");
        for (int i:{0,1,2,21,22}) if (!i || v[i]) out+=Hidden(toolbox::elements[i].key,to_string(v[i]));
        out+=side(2,attack,attacks);
        out+=side(11,defend,targets);
        auto clear=v;
        std::fill(clear.begin()+3,clear.begin()+21,0);
        out+="<div class=atlas-links><button type=submit>"+say("比较属性","比較屬性","相性を比較")+"</button>"+
            "<button type=submit name=swap value=1>"+say("交换攻守","交換攻守","攻守を入れ替え")+"</button>"+
            Choice(DraftURL("elements",clear,"versus"),say("全部组合","全部組合","全組み合わせ"),false)+"</div></form>"+
            "<p class=atlas-meta>"+say("未选的一方按全部元素列出。每次只比较一对属性，不合算双属性与技能伤害。",
               "未選的一方按全部元素列出。每次只比較一對屬性，不合算雙屬性與技能傷害。",
               "未選択の側は全属性を表示します。単一属性同士の比較で、複数属性やスキルの合計ダメージは含みません。")+"</p>";
        auto fill=[](auto& values) {
            if (values.empty()) for (auto& el:web::marks::list) values.push_back(el.id);
        };
        fill(attacks);fill(targets);
        string rows,head="<th scope=col>"+attack+" ↓</th>";
        auto link=[&](int id) {
            auto next=v;next[0]=id;
            if (v[0]!=id) next[21]=next[22]=0;
            return Choice(DraftURL("elements",next,"mark"),Element(f,id)+MarkName(id),false);
        };
        for (int e:targets) head+="<th scope=col>"+link(e)+"</th>";
        std::array<int,3> counts{};
        int compared=0;
        string conflicts;
        auto relation=[&](int sign) {return sign>0?say("克制","剋制","有利"):sign<0?say("被克制","被剋制","不利"):
            say("持平","持平","等倍");};
        for (int from:attacks) {
            rows+="<tr><th scope=row>"+link(from)+"</th>";
            for (int to:targets) {
                if (!grid.contains(from) || !grid.at(from).contains(to)) {rows+="<td>—</td>";continue;}
                auto value=grid.at(from).at(to);
                int sign=(value>0)-(value<0);
                counts[sign+1]++;
                if (!arena && idx.relations.contains(from) && idx.relations.at(from).contains(to)) {
                    auto other=idx.relations.at(from).at(to);
                    ++compared;
                    if (other!=sign) conflicts+="<li>"+MarkName(from)+" → "+MarkName(to)+" · AzuPro Hub "+relation(other)+"</li>";
                }
                rows+="<td class="+string(sign>0?"adv":sign<0?"weak":"even")+" title=\""+MarkName(from)+" → "+
                    MarkName(to)+" · "+relation(sign)+"\"><span class=sr>"+relation(sign)+" </span>"+
                    (value>0?"+"s:""s)+RateNumber(double(value)/100.,2)+"%</td>";
            }
            rows+="</tr>";
        }
        out+="<p class=match-result>";
        for (int n:{1,-1,0}) out+="<span>"+relation(n)+" <b>"+to_string(counts[n+1])+"</b></span>";
        out+="</p><div class=mark-matrix>"+LabGrid(head,rows)+"</div>";
        if (compared) out+="<p class=atlas-meta>"+Credit("AzuPro Hub")+" · "+say("方向对照","方向對照","相性を照合")+" "+
            to_string(compared)+(conflicts.empty()?say(" 组一致"," 組相符"," 組一致"):say(" 组，差异如下"," 組，差異如下"," 組、次の差分あり"))+"</p>";
        if (!conflicts.empty()) out+="<ul>"+conflicts+"</ul>";
        return out+"</section>";
    }
    string ElementDesk(bool matrixFirst=false) const {
        auto v=f.plan.mode=="elements"?f.plan.values:toolbox::Initial(toolbox::elements);
        auto* b=Battles();
        if (!b || !data.matches) return "<p class=rate-aside>"+say("战斗资料同步中。","戰鬥資料同步中。","戦闘資料の同期中です。")+"</p>";
        const auto& index=data.matches->elements;
        auto nav="<nav class=\"atlas-links trial-jump\">"+Choice("#mark",say("持有与触发","持有與觸發","所持と発動"),false)+
            Choice("#actors",say("获得与消耗","獲得與消耗","付与と消費"),false)+
            Choice("#pair",say("试配","試配","組み合わせ"),false)+
            Choice("#versus",say("攻守相性","攻守相性","攻守相性"),false)+"</nav>";
        auto match=Matchup(v,*b,index);
        auto mark=MarkDescription(v,*b,index);
        return "<section class=\"tool-budget pet-study element-study\" id=elements><h2>"+ElementTitle()+
             "</h2>"+nav+(matrixFirst?match+mark:mark+match)+"</section>";
    }
