    string SlotTitle(int slot) const {
        if (slot>=3) return say("候补","候補","控え")+" "+to_string(slot-2);
        return slot==0?say("主位","主位","中心"):to_string(slot+1)+say(" 号位"," 號位","枠目");
    }
    string DraftHeader(bool duel,bool filled) const {
        auto* b=Battles();
        const auto mode=duel?"duel":"squad";
        auto out="<section id="+string(mode)+"><h2>"+(duel?DuelName():SquadName())+"</h2>";
        if (!b) return out+"<p>"+say("本服编队资料待核对，可以先查看配队攻略。","本服編隊資料待確認，可先查看組隊攻略。",
            "編成データの確認中です。先に編成例をご覧ください。")+"</p>"+Choice(PlanURL("team",0),Label("team"),false)+"</section>";
        out+="<p class=atlas-meta>"+BattleScope()+" · "+(duel?""s:to_string(b->heroes.size())+" "+Label("hero")+" · ")+
            to_string(b->pets.size())+" "+Label("kibo")+(duel?""s:" · "+to_string(b->spirits.size())+" "+Label("anima"))+"</p>";
        if (filled) out+="<nav class=atlas-links>"+Choice("#roster",say("修改阵容","修改陣容","編成を変更")+" ↓",false)+
            Choice("#picker",say("查找候选","查找候選","候補を絞る")+" ↓",false)+
            Choice(DraftURL(mode,f.plan.values),say("这份阵容的链接","此陣容的連結","この編成のリンク"),false)+"</nav>";
        return out;
    }
    string DraftSelectBox(bool duel,const CombatFields& v) const {
        auto& b=*Battles();
        auto fields=duel?toolbox::Inputs(toolbox::duel):toolbox::Inputs(toolbox::squad);
        auto select=[&](int idx,const string& label,const ListByName& options,const string& hint=string{}) {
            return DraftSelect(fields[idx].key,v[idx],label,options,hint);
        };
        const auto opponent=say("对手属性","對手屬性","相手の属性");
        auto opponentOptions=BattleNames(b,combat::Element);
        const auto pets=CombatOptions(b,1,duel);
        string out="<form class=\"tool-form draft-edit\" action=\"/atlas#estimate\" method=get id=roster>"+
            ToolInputs(duel?"duel":"squad");
        if (duel) {
            out+="<fieldset><legend>"+say("编队顺序","編隊順序","編成順")+"</legend><div>";
            ListByName seats;
            for (int i=0;i<8;++i) {
                auto title=to_string(i+1)+say(" 号位"," 號位","枠目");
                out+=select(i,title,pets);
                seats.emplace_back(title,i+1);
            }
            out+="</div></fieldset><fieldset><legend>"+say("对战设置","對戰設定","対戦の設定")+
                "</legend><div>"+DraftSelect("lead",v[9],say("首发","首發","先発"),seats,{},false)+ToolField(v,8,say("费用上限","費用上限","コスト上限"),fields)+
                select(15,opponent,opponentOptions,say("不限","不限","指定なし"));
            bool unresolved=Coverage() && std::any_of(b.pets.begin(),b.pets.end(),[&](auto& row) {
                return !FeeDecision(row.first) && WildAlbum()->pets.at(row.first).fee!=row.second.cost;
            });
            if (unresolved) out+=select(17,say("仅待核费用","僅待核費用","未確定コストのみ"),
                {{"X-Zero-L",1},{"Ennead",2}},say("自动","自動","自動"));
            out+="</div></fieldset>";
        } else {
            const auto heroes=CombatOptions(b,0),spirits=CombatOptions(b,2);
            for (int slot=0;slot<5;++slot) {
                if (slot==3) {
                    auto reserve=std::any_of(v.begin()+9,v.begin()+15,[](int n){return n!=0;});
                    out+="<details class=draft-more"+(reserve?" open"s:""s)+"><summary>"+
                        say("候补位 · 仅作比较","候補位 · 僅供比較","控え枠 · 比較のみ")+"</summary>";
                }
                int i=slot*3;
                out+="<fieldset><legend>"+SlotTitle(slot)+"</legend><div>"+
                    select(i,Label("hero"),heroes)+select(i+1,Label("kibo"),pets)+select(i+2,Label("anima"),spirits)+
                    "</div></fieldset>";
            }
            out+="</details><div class=draft-foe>"+select(21,opponent,opponentOptions,say("不限","不限","指定なし"))+
                select(23,say("对手第二属性","對手第二屬性","相手の副属性"),opponentOptions,say("不限","不限","指定なし"))+"</div>";
        }
        out+="<div class=draft-btn><button type=submit>"+say("检查阵容","檢查陣容","編成を確認")+"</button>"+
            Choice(ToolAddress(duel?"duel":"squad"),say("清空","清空","クリア"),false)+"</div>";
        out+="<details id=picker"+(v[duel?16:22]?" open"s:""s)+"><summary>"+say("按属性和职责筛候选",
            "依屬性和職責篩候選","属性・役割で絞り込む")+"</summary><fieldset><legend>"+
            say("指定替换位置","指定替換位置","入れ替える枠")+"</legend><div>";
        ListByName seats;
        for (int i=0;i<(duel?8:5);++i) seats.emplace_back(duel?to_string(i+1):SlotTitle(i),i+1);
        auto all=say("不限","不限","指定なし");
        out+=DraftSelect("seat",v[duel?10:15],say("位置","位置","枠"),seats,{},false);
        if (!duel) out+=DraftSelect("kind",v[16],say("对象","對象","対象"),
            {{Label("hero"),0},{Label("kibo"),1},{Label("anima"),2}},{},false);
        out+="<label><span>"+say("名称或编号","名稱或編號","名前・番号")+"</span><input type=search name=q maxlength=40 value=\""+
            Escape(f.q)+"\"></label>"+select(duel?11:17,say("属性","屬性","属性"),opponentOptions,all);
        if (duel) {
            ListByName prices;
            std::set<int> costs;
            for (auto& [id,p]:b.pets) costs.insert(Fee(id,p));
            for (int cost:costs) prices.emplace_back(to_string(cost),cost);
            out+=select(12,say("对决定位","對決定位","タイプ"),BattleNames(b,combat::Arena,1,199),all)+
                select(13,say("打法","打法","戦法"),BattleNames(b,combat::Arena,200),all)+
                select(14,say("费用","費用","コスト"),prices,all);
        } else {
            out+=select(18,say("战斗定位","戰鬥定位","役割"),BattleNames(b,combat::Role),all)+
                select(19,say("职业","職業","職業"),BattleNames(b,combat::Profession),all)+
                select(20,say("武器","武器","武器"),BattleNames(b,combat::Weapon),all);
        }
        return out+"</div></fieldset><div class=draft-btn><button type=submit name=lookup value=1 formaction=\"/atlas#matches\">"+
            say("列出候选","列出候選","候補を表示")+"</button></div></details></form>";
    }
    string DraftMatches(bool duel,const CombatFields& v) const {
        auto& b=*Battles();
        const auto kind=duel?1:v[16],seat=v[duel?10:15]-1;
        const int key=duel?seat:seat*3+kind;
        const auto mode=duel?"duel":"squad";
        int total=0;
        string items;
        const bool ready=!v[duel?16:22];
        if (ready) return {};
        for (auto& [title,id]:CombatOptions(b,kind,duel)) {
            if (!query.empty() && !Match(title) && !Match(to_string(id))) continue;
            string facts;
            if (kind==2) {
                auto job=b.spirits.at(id);
                if (v[19] && job!=v[19]) continue;
                facts=job?Escape(BattleLabel(combat::Profession,job)):say("未标职业","未標職業","職業記載なし");
            } else {
                const auto& u=(kind?b.pets:b.heroes).at(id);
                if (duel) {
                    if (!HasCode(u.elements,v[11]) || !HasCode(u.arena,v[12]) || !HasCode(u.arena,v[13]) ||
                        (v[14] && Fee(id,u)!=v[14])) continue;
                    facts=to_string(Fee(id,u))+say(" 费"," 費"," コスト");
                } else {
                    if (!HasCode(u.elements,v[17]) || !HasCode(u.roles,v[18])) continue;
                    if (!kind && ((v[19] && v[19]!=u.career) || (v[20] && v[20]!=u.weapon))) continue;
                }
                facts+=DraftFacts(u,duel);
            }
            ++total;
            auto next=v;next[key]=id;next[duel?16:22]=0;
            auto label=duel?to_string(seat+1)+say(" 号位"," 號位","枠目"):SlotTitle(seat);
            auto url=DraftURL(mode,next);
            if (items.empty() || (total-1)%12==0) {
                if (total>1) items+="</ul></details>";
                items+="<details class=draft-set"+(total==1?" open"s:""s)+"><summary>"+
                    say("第 ","第 ","候補 ")+to_string(total)+say(" 位起"," 位起"," から")+"</summary><ul>";
            }
            items+="<li>"+Companion(id)+"<div>"+facts+"</div>"+Choice(url,say("放到","放到","入替　")+label,
                id==v[key])+"</li>";
        }
        return "<section id=matches><h3>"+say("匹配候选","符合的候選","候補")+" · "+to_string(total)+
            "</h3>"+(items.empty()?"<p>"+say("没有符合条件的候选，请减少筛选条件。",
                "沒有符合條件的候選，請減少篩選條件。","条件に合う候補がありません。条件を減らしてください。")+"</p>":
                items+"</ul></details>")+"</section>";
    }
