    // The same eight slots are used here and in the editable duel lineup.
    // A missing opener stays unknown until the player chooses one.
    using LeagueRows=std::vector<std::vector<string>>;
    static constexpr std::array<string_view,6> competition{"","opponents","teams","damage","tier","ranked"};
    static constexpr std::array<string_view,7> openings{"","standard","elecutter-opener","okami-opener","water-sustain","ice-freeze","charge-burst"};
    string LeagueName() const {return say("对决手册","對決手冊","対戦ガイド");}
    string LeagueTab(int i) const {
        switch (i) {
        case 1:return say("挑战对手","挑戰對手","対戦相手");
        case 2:return say("实战阵容","實戰陣容","編成例");
        case 3:return say("技能倍率","技能倍率","技の威力");
        case 4:return say("选用人数","選用人數","採用人数");
        case 5:return say("段位与积分","段位與積分","ランクとポイント");
        default:return say("首发与打法","首發與打法","先発と戦い方");
        }
    }
    static int LeagueStyle(string_view path) {
        for (int i=1;i<=6;++i) if (path.ends_with(openings[i])) return i;
        return 0;
    }
    static int LeaguePart(string_view subject) {
        if (!subject.starts_with("kibo-duel/")) return 0;
        subject.remove_prefix(10);
        for (int i=1;i<=5;++i) if (subject==competition[i]) return i;
        return subject.starts_with("comps/") && LeagueStyle(subject)?6:0;
    }
    static int LeagueGroup(string_view name) {
        constexpr string_view styles[]{"","定番7体","エレキカッター先発","大狼ウル先発","水で守る","氷で固める","ためて撃つ"};
        for (int i=1;i<=6;++i) if (name.find(styles[i])!=string_view::npos) return i;
        return 7;
    }
    string LeagueKind(int k) const {
        switch (k) {
        case 1:return say("固定七只与机动位","固定七隻與機動位","定番7体＋自由枠");
        case 2:return MemberTitle(500070)+say("先手","先手","先発");
        case 3:return MemberTitle(500356)+say("先手","先手","先発");
        case 4:return say("水系续航","水系續航","水で守る");
        case 5:return say("冰系控场","冰系控場","氷で固める");
        case 6:return say("蓄力爆发","蓄力爆發","ためて撃つ");
        default:return say("其他组合","其他組合","その他");
        }
    }
    string LeagueURL(int mode,int id=0,int group=0) const {
        auto v=toolbox::Initial(toolbox::contest);
        v[0]=mode;v[4]=id;v[9]=group;
        return DraftURL("arena",v,"arena");
    }
    string LeaguePetLinks(int id) const {
        if (!data.matches || !data.matches->sources.guides) return {};
        string out;
        for (int mode:{2,3,1,4}) {
            auto* rows=LeagueList(mode);
            if (!rows) continue;
            int hits=0;
            for (auto& row:*rows) {
                auto first=row.begin()+(mode==1?3:mode==2?4:mode==3?2:1);
                if (std::find(first,mode<3?row.end():first+1,to_string(id))!=(mode<3?row.end():first+1)) ++hits;
            }
            if (hits) out+=Choice(LeagueURL(mode,id),LeagueTab(mode)+(hits>1?" · "+to_string(hits):""s),false);
        }
        return out;
    }
    string LeagueLinks(int active) const {
        string out="<nav class=\"atlas-links match-pages\">";
        for (int i=1;i<=6;++i) out+=Choice(LeagueURL(i),LeagueTab(i),active==i);
        if (active) out+=Choice(ToolAddress("duel"),DuelName()+" →",false);
        return out+"</nav>";
    }
    const LeagueRows* LeagueList(int mode,int type=0) const {
        if (!data.matches || !data.matches->sources.guides) return nullptr;
        auto key=mode==6?"comps/"+string(openings[type]):string(competition[mode]);
        auto* g=data.matches->sources.guides->Find("azupuro","kibo-duel/"+key+"/");
        if (!g || g->sheets.size()!=1 || g->sheets.front().rows.empty()) return nullptr;
        auto& sheet=g->sheets.front();
        constexpr int cols[]{0,11,12,6,4,6,4};
        if (sheet.columns.size()!=std::size_t(cols[mode]) || (mode==6 && sheet.rows.size()!=8)) return nullptr;
        return &sheet.rows;
    }
    string LeagueRanking(const LeagueRows& rows,const CombatFields& v) const {
        int points=v[13];
        std::size_t current=0;
        for (std::size_t i=1;i<rows.size();++i) if (readings::Number(rows[i][2])<=points) current=i;
        auto label=[](const auto& row){return Escape(row[0]+(row[0]==row[1]?""s:" "+row[1]));};
        string out="<form class=tool-form method=get action=\"/atlas#contenders\">"+ToolInputs("arena")+
            Hidden("track","5")+"<div>"+ToolField(v,13,say("当前积分","目前積分","現在のポイント"),toolbox::contest)+
            "<button type=submit>"+say("查询段位","查詢段位","ランクを確認")+"</button></div></form>";
        auto& top=rows[current];
        out+="<section id=contenders><h3>"+label(top)+" · "+to_string(points)+"</h3><p>";
        if (current+1<rows.size()) out+=say("距离","距離","次の")+" "+label(rows[current+1])+" "+
            say("还差","還差","まであと")+" <b>"+to_string(readings::Number(rows[current+1][2])-points)+"</b>";
        else out+=say("已达到最高档","已達到最高檔","最高ランク");
        auto reset=say("赛季结算后","賽季結算後","シーズン後");
        out+=" · "+reset+" "+Escape(top[5])+"</p><p class=atlas-meta>"+say(
            "胜负列是积分倍率。没有公布基准分时，无法推算场数。",
            "勝負欄是積分倍率。未公布基準分時，無法推算場數。",
            "勝敗の数値はポイント倍率です。基準点が不明な場合は必要な試合数を推定しません。")+"</p>";
        for (std::size_t i=0;i<rows.size();++i) {
            auto& r=rows[i];
            if (!i || rows[i-1][0]!=r[0]) {
                if (i) out+="</nav>";
                out+="<h4>"+Escape(r[0])+"</h4><p>"+say("胜","勝","勝ち")+" "+Escape(r[3])+" · "+
                    say("负","負","負け")+" "+Escape(r[4])+" · "+reset+" "+Escape(r[5])+"</p><nav class=atlas-links>";
            }
            auto to=v;to[13]=readings::Number(r[2]);
            out+=Choice(DraftURL("arena",to,"contenders"),Escape(r[1])+" · "+Escape(r[2]),current==i);
        }
        return out+"</nav></section>";
    }
    string LeagueFilters(const CombatFields& v,const LeagueRows& rows) const {
        const int mode=v[0];
        string out="<form method=get action=\"/atlas#contenders\" class=tool-form>"+ToolInputs("arena")+Hidden("track",to_string(mode))+
            "<fieldset><legend>"+LeagueTab(mode)+"</legend><div>";
        auto pick=[&](int slot,const string& title,const ListByName& values){
            return DraftSelect(toolbox::contest[slot].key,v[slot],title,values,say("不限","不限","すべて"));
        };
        if (mode==1) {
            ListByName levels,foes;
            std::set<int> known;
            for (auto& r:rows) {
                known.insert(readings::Number(r[2]));
                foes.emplace_back(r[0]+" · "+r[1]+" · Lv."+r[2],readings::Number(r[0]));
            }
            for (int n:known) levels.emplace_back("Lv."+to_string(n),n);
            out+=pick(3,say("场次与对手","場次與對手","対戦相手"),foes);
            if (rows.size()==90) out+=pick(1,say("地区","地區","エリア"),{
                {say("新芽山谷","新芽山谷","芽吹の谷")+" · 1–40",1},{say("弗利斯","弗利斯","フリス")+" · 41–90",2}});
            out+=pick(2,say("推荐等级","推薦等級","推奨レベル"),levels);
        } else if (mode==2 || mode==6) {
            ListByName types;
            for (int i=1;i<=(mode==6?6:7);++i) types.emplace_back(LeagueKind(i),i);
            if (mode==2) out+=pick(8,say("段位","段位","ランク"),{{"マスター",4},{"レジェンド",5}});
            out+=pick(9,say("打法","打法","戦い方"),types);
        } else if (mode==3) {
            ListByName tags,prices;
            for (int i=0;i<9;++i) tags.emplace_back(LeagueElement(i),i+1);
            for (int n=1;n<=5;++n) prices.emplace_back(to_string(n),n);
            out+=pick(11,say("分组属性","分組屬性","属性"),tags)+pick(10,say("费用","費用","コスト"),prices)+
                pick(14,say("排序","排序","並び順"),{{say("倍率从高到低","倍率由高至低","威力順"),1},
                {say("每费倍率","每費倍率","威力 / コスト"),2}});
        }
        if (Battles()) {
            auto pets=CombatOptions(*Battles(),1,true);
            out+=pick(4,mode<=2?say("必须包含","必須包含","必須キボ"):Label("kibo"),pets);
            if (mode<=2) out+=pick(5,say("同时包含","同時包含","さらに含む"),pets)+
                pick(6,say("排除","排除","除外"),pets)+pick(7,say("同时排除","同時排除","さらに除外"),pets);
            if (mode==3 || mode==4) out+=pick(15,say("对决定位","對決定位","タイプ"),BattleNames(*Battles(),combat::Arena,1,199));
        }
        out+="</div></fieldset><div><button type=submit>"+say("筛选","篩選","絞り込む")+"</button>"+
            Choice(LeagueURL(mode),say("全部显示","全部顯示","すべて表示"),false)+"</div></form>";
        return out;
    }
    string LeagueElement(int i,bool original=false) const {
        constexpr string_view cn[]{"火","风","地","木","冰","水","雷","光","暗"};
        constexpr string_view tw[]{"火","風","地","木","冰","水","雷","光","暗"};
        constexpr string_view jp[]{"火","風","地","木","氷","水","雷","光","闇"};
        return string((original || lang==2?jp:lang==1?tw:cn)[i]);
    }
    string LeagueEight(const CombatFields& ids,int lead,int kind=0,const LeagueRows* roles=nullptr) const {
        auto b=Battles();
        int sum=0;
        std::map<int,int> tags;
        bool valid=b!=nullptr;
        string out="<ol class=match-eight>";
        auto draft=toolbox::Initial(toolbox::duel);
        for (int n=0;n<8;++n) {
            int id=ids[n];draft[n]=id;
            bool ok=b && b->pets.contains(id);
            valid=valid && ok;
            out+="<li"+string(n+1==lead?" class=match-first":"")+">"+Companion(id)+"<small>";
            if (ok) {
                const auto& u=b->pets.at(id);
                int price=Fee(id,u);sum+=price;
                out+=to_string(price)+say(" 费"," 費"," コスト");
                for (auto t:u.elements) if (t) ++tags[t];
            } else out+="#"+to_string(id);
            if (roles) out+=" · "+Escape((*roles)[n][3]);
            else if (lead==n+1) out+=" · "+say("首发","首發","先発");
            out+="</small></li>";
        }
        out+="</ol><nav class=atlas-links>";
        if (valid) {
            draft[9]=std::max(1,lead);
            out+=Choice(DraftURL("duel",draft),say("带入编队","帶入編隊","編成を調整")+" · "+to_string(sum)+
                say(" 费"," 費"," コスト")+" →",false);
            if (!lead) out+="<small>"+say("未标首发，带入后可改。","未標首發，帶入後可改。","先発未指定。編成で変更できます。")+"</small>";
        }
        if (kind>0 && kind<=6 && !roles) out+=Choice(LeagueURL(6,0,kind),LeagueKind(kind),false);
        if (kind>0 && roles) out+=Choice(LeagueURL(2,0,kind),LeagueTab(2)+" →",false);
        out+="</nav>";
        if (valid && !tags.empty()) {
            out+="<details class=atlas-skill><summary>"+say("属性构成与应对","屬性組成與應對","属性と対策")+"</summary>"+
                "<p>"+say("选择对手属性进入编队，查看克制关系。双属性分别计入。","選擇對手屬性進入編隊，查看剋制關係。雙屬性分別計入。",
                "相手の属性を選び、編成で相性を確認します。複合属性は双方に数えます。")+"</p><nav class=atlas-links>";
            for (auto [el,n]:tags) {
                auto foe=toolbox::Initial(toolbox::duel);foe[15]=el;
                out+=Choice(DraftURL("duel",foe),Escape(BattleLabel(combat::Element,el))+" × "+to_string(n),false);
            }
            out+="</nav></details>";
        }
        return out;
    }
    string LeagueResults(const LeagueRows& rows,const CombatFields& v) const {
        int mode=v[0];
        std::vector<std::size_t> visible;
        std::set<int> unique;
        auto skillScore=[&](std::size_t n){auto& r=rows[n];return double(readings::Number(r[4]))/
            (v[14]==2?std::max(1,readings::Number(r[5])):1);};
        for (std::size_t n=0;n<rows.size();++n) {
            auto& r=rows[n];
            if (mode==1) {
                int num=readings::Number(r[0]);
                if ((v[3] && v[3]!=num) || (v[2] && v[2]!=readings::Number(r[2])) ||
                    (rows.size()==90 && v[1] && v[1]!=(num<=40?1:2))) continue;
            }
            if (mode==2 && ((v[8] && v[8]!=readings::Number(r[1])) || (v[9] && v[9]!=LeagueGroup(r[2])))) continue;
            if (mode<3) {
                auto has=[&](int id){return id && std::find(r.end()-8,r.end(),to_string(id))!=r.end();};
                if ((v[4] && !has(v[4])) || (v[5] && !has(v[5])) || has(v[6]) || has(v[7])) continue;
            } else {
                int id=readings::Number(r[mode==3?2:1]);
                if (id!=v[4] && v[4]) continue;
                if (mode==3 && ((v[11] && r[0]!=LeagueElement(v[11]-1,true)) || (v[10] && v[10]!=readings::Number(r[5])))) continue;
                if (v[15] && (!Battles() || !Battles()->pets.contains(id) || !HasCode(Battles()->pets.at(id).arena,v[15]))) continue;
                unique.insert(id);
            }
            visible.push_back(n);
        }
        if (mode==3 && v[14]) std::stable_sort(visible.begin(),visible.end(),[&](auto i,auto j){return skillScore(i)>skillScore(j);});
        int size=mode<=2?6:18;
        int count=int(visible.size()),pages=std::max(1,(count+size-1)/size),page=std::min(pages,v[12]);
        auto nav=[&](){
            if (pages<=1) return ""s;
            string part="<nav class=atlas-links>";
            auto next=v;
            if (page>1) {next[12]=page-1;part+=Choice(DraftURL("arena",next,"contenders"),say("上一页","上一頁","前へ"),false);}
            part+="<span>"+to_string(page)+" / "+to_string(pages)+"</span>";
            if (page<pages) {next[12]=page+1;part+=Choice(DraftURL("arena",next,"contenders"),say("下一页","下一頁","次へ"),false);}
            return part+"</nav>";
        };
        string out="<section id=contenders><h3>"+LeagueTab(mode)+" · "+to_string(count)+" / "+to_string(rows.size())+"</h3>";
        if (!count) return out+"<p>"+say("没有符合全部条件的记录。","沒有符合全部條件的紀錄。","条件に一致する記録がありません。")+"</p>"+
            Choice(LeagueURL(mode),say("取消筛选","取消篩選","条件を解除"),false)+"</section>";
        if (mode==3) out+="<p>"+to_string(unique.size())+" "+Label("kibo")+" · "+say(
            "双属性分别列出。倍率来自对决特殊技能，实际伤害还取决于攻击和目标。","雙屬性分別列出。倍率來自對決特殊技能，實際傷害還取決於攻擊和目標。",
            "複合属性は属性ごとに掲載。特殊スキルの倍率です。実際のダメージは攻撃力や相手によって変わります。")+"</p>";
        if (mode==4) out+="<p>"+say("按攻略样本中的选用人数分档。分母是参与人数，与阵容套数分开。",
            "依攻略樣本中的選用人數分級。分母是參與人數，與陣容套數分開。","攻略掲載の採用人数です。分母は編成数ではなく調査人数です。")+"</p>";
        out+=nav();
        for (int i=(page-1)*size;i<std::min(count,page*size);++i) {
            auto& r=rows[visible[i]];
            if (mode<=2) {
                CombatFields ids{};
                for (int j=0;j<8;++j) ids[j]=readings::Number(r[r.size()-8+j]);
                int lead=mode==2?readings::Number(r[3]):0;
                out+="<section class=match-sheet><h4>#"+Escape(r[0])+" · ";
                if (mode==1) out+=Escape(r[1])+" · Lv."+Escape(r[2]);
                else {
                    out+=string(r[1]=="5"?"レジェンド":"マスター")+" · "+Escape(LeagueKind(LeagueGroup(r[2])));
                    if (lang==2 || LeagueGroup(r[2])!=7) out+=" <small>"+Escape(r[2])+"</small>";
                }
                out+="</h4>"+LeagueEight(ids,lead,mode==2?LeagueGroup(r[2]):0);
                if (mode==1 && v[3] && count==1) {
                    out+="<nav class=atlas-links>";
                    for (int delta:{-1,1}) {
                        auto to=toolbox::Initial(toolbox::contest);
                        to[3]=v[3]+delta;
                        if (to[3]<1 || to[3]>int(rows.size())) continue;
                        out+=Choice(DraftURL("arena",to,"contenders"),
                            (delta>0?say("下一场","下一場","次の試合"):say("上一场","上一場","前の試合"))+" #"+to_string(to[3]),false);
                    }
                    out+="</nav>";
                }
                out+="</section>";
                continue;
            }
            int id=readings::Number(r[mode==3?2:1]);
            out+="<div class=match-unit>"+Companion(id)+"<div>";
            if (mode==3) {
                string element=Escape(r[0]);
                for (int e=0;e<9;++e) if (r[0]==LeagueElement(e,true)) element=LeagueElement(e);
                out+=element+" #"+Escape(r[1])+" · "+Escape(r[3])+" · <b>"+Escape(r[4])+"%</b> · "+Escape(r[5])+say(" 费"," 費"," コスト");
                if (v[14]==2) out+=" · "+Decimal(skillScore(visible[i]),1)+say("% / 费","% / 費","% / コスト");
            } else out+="<b>"+Escape(r[0])+"</b> · "+Escape(r[2])+" / "+Escape(r[3])+say(" 人"," 人"," 人");
            out+="</div>"+Choice(LeagueURL(2,id),LeagueTab(2)+" →",false)+"</div>";
        }
        return out+nav()+"</section>";
    }
    string LeagueDesk() const {
        const auto v=f.plan.mode=="arena"?f.plan.values:toolbox::Initial(toolbox::contest);
        int mode=v[0];
        string out="<section class=league-guide id=arena><h2>"+LeagueName()+"</h2>"+LeagueLinks(mode);
        auto* rows=LeagueList(mode,mode==6?1:0);
        if (!rows) return out+"<p>"+say("等待资料核对。","等待資料核對。","確認中です。")+"</p></section>";
        if (mode==5) out+=LeagueRanking(*rows,v);
        else if (mode==6) {
            out+=LeagueFilters(v,*rows)+"<div id=contenders>";
            int found=0;
            for (int i=1;i<=6;++i) {
                if (v[9] && i!=v[9]) continue;
                auto* list=LeagueList(6,i);
                if (!list) continue;
                CombatFields ids{};
                int lead=0;
                for (int j=0;j<8;++j) {
                    ids[j]=readings::Number((*list)[j][1]);
                    if ((*list)[j][3]=="先発") lead=j+1;
                }
                if (v[4] && std::find(ids.begin(),ids.begin()+8,v[4])==ids.begin()+8) continue;
                ++found;
                out+="<section class=match-sheet><h3>"+Escape(LeagueKind(i))+"</h3>"+LeagueEight(ids,lead,i,list)+"</section>";
            }
            if (!found) out+="<p>"+say("没有匹配的示例。","沒有符合的範例。","該当の編成がありません。")+"</p>";
            out+="</div>";
        } else out+=LeagueFilters(v,*rows)+LeagueResults(*rows,v);
        return out+"<p class=atlas-meta>"+Credit("アズプロ.com")+" · "+say(
            "对手、技能、段位和位置保留日文原名。攻略样本与玩家日报分开。","對手、技能、段位與位置保留日文原名。攻略樣本與玩家日報分開。",
            "公開攻略の参考値です。サーバーごとの日報とは別に集計しています。")+"</p>"+LeagueLinks(mode)+"</section>";
    }
