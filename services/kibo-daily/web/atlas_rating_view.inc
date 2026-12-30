    string RatingTitle() const {return say("角色分榜","角色分榜","評価の比較");}
    string RateURL(int hero=0,int board=7,int other=8,int job=0,string_view mark="rating") const {
        auto v=toolbox::Initial(toolbox::ratingPlan);
        v[0]=board;v[1]=other;v[2]=hero;v[3]=job;
        if (f.plan.mode=="rating" && mark=="rank-board") {v[4]=f.plan.values[4];v[5]=f.plan.values[5];}
        return DraftURL("rating",v,mark);
    }
    string Critic(int index) const {
        if (index==8) return "Promilia Tools · "+say("综合","綜合","総合");
        if (index==9) return "Promilia Tools · "+say("首领","首領","ボス");
        if (index==31) return string(web::ratings::BoardName(index));
        if (index>14) {
            if (data.matches && data.matches->sources.guides) {
                auto& src=web::ratings::sources[0];
                auto* g=data.matches->sources.guides->Find(src.site,src.path);
                if (g && index>=15 && index-7<int(g->sheets.size())) return g->sheets[index-7].name;
            }
            return "—";
        }
        return string(web::ratings::authors[index-1]);
    }
    string RatingScope(int index) const {
        switch (index) {
        case 1:return say("开服初期的主线推进","開服初期的主線推進","リリース初期の攻略");
        case 2:return say("深渊成型队。五星 0 定弦，四星 6 定弦，星临者 4 定弦。","深淵成型隊。五星 0 定弦，四星 6 定弦，星臨者 4 定弦。","高難度の完成編成。★5 は無凸、★4 は 6 凸、主人公は 4 凸。");
        case 3:return say("公测评价沿用三测标准，后期表现待核。","公測評價沿用三測標準，後期表現待核。","正式版をテスト時の指標で評価。終盤は未確認。");
        case 4:return say("从开荒到深渊满星，兼顾队伍成本与泛用性。","從開荒到深淵滿星，兼顧隊伍成本與泛用性。","序盤から高難度までの育成負担と汎用性を考慮。");
        case 5:return say("开服首日个人判断，部分角色只依据测试经验。","開服首日個人判斷，部分角色只依據測試經驗。","リリース初日の評価。一部はテスト時の使用経験。");
        case 6:return say("按开服组队的泛用性评价。","依開服組隊的泛用性評價。","初期の編成で使える場面の多さ。");
        case 7:return say("1.0 下半，源千代登场后的组队选择。","1.0 下半，源千代登場後的組隊選擇。","Ver.1.0 後半、源千代の登場後の編成。");
        case 8:return say("主线、探索与前期培养","主線、探索與前期培養","序盤の攻略・育成");
        case 9:return say("高难首领与击破表现","高難首領與擊破表現","高難度ボス・ブレイク");
        case 10:return say("日服同职责横评。技能 1 级，排除定弦、装备及灵子加成。","日服同職責橫評。技能 1 級，排除定弦、裝備及靈子加成。","日本版の同じ役割内で比較。スキル Lv.1、凸・装備・アニマ効果なし。");
        case 11:return say("1.0 版无定弦表现、属性与队伍适配","1.0 版無定弦表現、屬性與隊伍適配","Ver.1.0 の無凸・属性・編成相性");
        case 13:return say("1.0 版本个人评价，发布于 12 月 26 日。","1.0 版本個人評價，發表於 12 月 26 日。","Ver.1.0 の個人評価。12 月 26 日公開。");
        case 14:return say("开荒适用性评分。SSR、SR、R 起分为 3、1.8、0.8，每种职责加 0.5，最多四种。输出加 1，治疗或防御加 0.5，限定加 0.5。5.5、4.5、3.5 分依次为 T0、T1、T2 的下限。",
            "開荒適用性評分。SSR、SR、R 起分為 3、1.8、0.8，每種職責加 0.5，最多四種。輸出加 1，治療或防禦加 0.5，限定加 0.5。5.5、4.5、3.5 分依序為 T0、T1、T2 的下限。",
            "序盤の汎用性。SSR・SR・R の基礎点は 3・1.8・0.8。役割ごとに 0.5（最大 4 種）、攻撃 1、回復または防御 0.5、限定 0.5 を加算。5.5、4.5、3.5 点が T0、T1、T2 の下限。");
        case 31:return say("日本社区阶段性评价。诺诺和芃芃合列一档，未定档者留空。","日本社群階段性評價。諾諾與芃芃合列一檔，未定檔者留空。","日本コミュニティの暫定評価。ノノとポンポンは同じ掲載枠で、評価保留は空欄です。");
        default:if(index>14) return say("藍色星原 Wiki 新增的个人评价。","藍色星原 Wiki 新增的個人評價。","藍色星原 Wiki の追加評価。");
            return say("按公开的职业和技能作初评，缺少全面实测。","依公開的職業與技能初評，缺少全面實測。","公開情報による初期評価。実測は限定的。");
        }
    }
    string ReviewScope(int who) const {
        string result="<h4>"+Escape(Critic(who))+"</h4><p>"+RatingScope(who)+"</p>";
        if (who<=7 || who==13) result+="<span class=atlas-meta>藍色星原 Wiki · Bilibili</span>"+
            ArticlePlayer(say,"https://www.bilibili.com/video/"+string(web::ratings::films[who==13?7:who-1])+"/");
        return result;
    }
    string RatingDesk(bool fromGuide=false) const {
        namespace rt=web::ratings;
        auto v=f.plan.calculated?f.plan.values:toolbox::Initial(toolbox::ratingPlan);
        int left=v[0],right=v[1],hero=v[2],role=v[3];
        if (hero==199002) hero=199001;
        if (right==left) right=0;
        string text="<section id=rating><h2>"+RatingTitle()+"</h2>";
        auto fallback=fromGuide?"<p id=sheet-match>"s:"<p>"s;
        if (!data.matches || !data.matches->sources.guides)
            return text+fallback+say("评价资料待更新","評價資料待更新","評価データを確認中")+"</p></section>";
        std::array<std::map<int,string_view>,32> grades;
        std::array<const web::sources::facts::Sheet*,32> sheets{};
        const auto& index=*data.matches;
        ListByName critics,people,jobs;
        std::map<int,int> professions;
        constexpr std::array<string_view,10> signs{"无","火","风","地","木","冰","水","雷","光","暗"};
        constexpr std::array<string_view,10> signsJp{"無","火","風","地","木","氷","水","雷","光","闇"};
        constexpr std::array<string_view,3> labels{"SSR","SR","R"};
        ListByName affinities,qualities;
        for (int i=0;i<int(signs.size());++i)
            affinities.emplace_back(lang==2?string(signsJp[i]):Ink(signs[i]),i+1);
        for (int i=0;i<int(labels.size());++i) qualities.emplace_back(labels[i],i+1);
        std::map<int,std::array<string_view,3>> overview;
        for (auto& entry:rt::sources) {
            auto* group=index.sources.guides->Find(entry.site,entry.path);
            if (!group || !rt::Valid(entry,*group)) continue;
            for (int offset=0;offset<int(group->sheets.size());++offset) {
                int id=rt::BoardId(entry,offset);
                auto& sheet=group->sheets[offset];
                sheets[id]=&sheet;critics.emplace_back(Critic(id),id);
                for (auto& row:sheet.rows) if (auto* h=readings::RatedHero(index,entry.site,row[0])) {
                    auto [it,ok]=grades[id].emplace(h->id,row[1]);
                    if (!ok && it->second!=row[1]) it->second={};
                    professions.emplace(h->id,0);
                    if (id==14) overview.emplace(h->id,std::array<string_view,3>{row[3],row[4],row[5]});
                }
            }
        }
        if (critics.empty()) return text+fallback+say("暂无可比资料","暫無可比資料","比較資料はありません")+"</p></section>";
        if (!sheets[left]) left=critics.front().second;
        if (!sheets[right] || right==left) right=0;
        if (!professions.contains(hero)) hero=0;
        for (auto& [id,job]:professions) {
            people.emplace_back(TierName(id),id);
            auto* b=Battles();
            if (!b || !b->heroes.contains(id)) continue;
            job=b->heroes.at(id).career;
            if (job && std::none_of(jobs.begin(),jobs.end(),[&](auto& p){return p.second==job;}))
                jobs.emplace_back(BattleLabel(combat::Profession,job),job);
        }
        if (!role || std::none_of(jobs.begin(),jobs.end(),[&](auto& q){return q.second==role;})) role=0;
        const int element=sheets[14]?v[4]:0,rarity=sheets[14]?v[5]:0;
        auto extra=[&](int id) {
            auto it=overview.find(id);
            if (it==overview.end()) return string{};
            auto [type,rank,weight]=it->second;
            auto tag=Ink(type);
            if (type=="无/无") tag=Ink("无");
            if (lang==2) {
                tag.clear();
                for (int i=0;i<int(signs.size());++i) if (type.find(signs[i])!=type.npos) {
                    if (!tag.empty()) tag+="/";
                    tag+=signsJp[i];
                }
            }
            return "<small>"+Escape(tag)+" · "+Escape(rank)+" · "+Escape(weight)+"</small>";
        };
        auto grade=[&](int board,int id) {
            auto p=grades[board].find(id);
            return p==grades[board].end() || p->second.empty() ? "—"s:string(p->second);
        };
        std::sort(people.begin(),people.end());
        text+="<p>"+say("选两份评价并排看。各榜保留原分档，横线表示该作者未评或没有可核实的同名角色。选角色可看所有评价。",
            "選兩份評價並排查看。各榜保留原分級，橫線表示未評或缺乏可核實的對應角色。選角色可看所有評價。",
            "評価基準の異なる二つの表を比較します。横線は評価なし・対応未確認。キャラを選ぶと全評価を確認できます。")+
            "</p><form method=get action=\"/atlas#rank-board\" class=tool-form>"+ToolInputs("rating")+"<div>"+
            DraftSelect("reviewer",left,say("按此榜排列","依這份榜排列","並び順の基準"),critics,{},false)+
            DraftSelect("against",right,say("旁列对照","並排對照","比較対象"),critics,say("单独看","單獨看","比較なし"))+
            DraftSelect("focus",hero,Label("hero"),people,say("所有角色","所有角色","全員"))+
            DraftSelect("position",role,say("职责筛选","職責篩選","役割"),jobs,say("所有职责","所有職責","すべて"))+
            (sheets[14]?DraftSelect("element",element,say("属性","屬性","属性"),affinities,say("全部","全部","すべて"))+
            DraftSelect("classrank",rarity,say("稀有度","稀有度","レアリティ"),qualities,say("全部","全部","すべて")):""s)+
            "</div><div><button type=submit>"+say("查看评价","查看評價","表示")+"</button>"+
            Choice(RateURL(),say("重置","重設","リセット"),false)+"</div></form><section id=rank-board>";
        if (fromGuide) text+="<div id=sheet-match>";
        if (element || rarity || left==14 || right==14)
            text+="<p class=atlas-meta>"+say("属性、稀有度筛选和开荒分采用 AzuPro Wiki 的分类，不改变图鉴。双属性任一符合即计入。",
                "屬性、稀有度篩選和開荒分採用 AzuPro Wiki 的分類，不改動圖鑑。雙屬性任一符合即計入。",
                "属性・レアリティ・序盤の点数は AzuPro Wiki の分類です。複合属性はどちらかで一致します。")+"</p>";
        if (hero) {
            text+="<section class=rank-person><h3>"+(hero==101006?Choice(AtlasUrl(f,"hero",hero),
                Photo("https://azurpromiliawiki.net/img/avatar/101006.webp",56)+Escape(TierName(hero)),false):Member(hero))+
                "</h3><nav class=atlas-links>"+
                Choice(PlanURL("team",hero),say("配队示例","組隊範例","編成例"),false)+
                Choice(PlanURL("build",hero),say("配装示例","配裝範例","装備例"),false)+
                Develop({hero,0,0})+BattleJump(hero);
            if (hero==199001) text+=Choice(AtlasUrl(f,"hero",199002),say("另一形态","另一形態","別形態"),false);
            text+=Choice(RateURL(0,left,right,role,"rank-board"),say("收起","收起","閉じる"),false)+"</nav><dl>";
            for (auto& [name,i]:critics) text+="<div><dt>"+Choice(RateURL(hero,i,left==i?right:left,role,"rank-board"),
                Escape(name),i==left)+"</dt><dd>"+Escape(grade(i,hero))+(i==14?extra(hero):""s)+"</dd></div>";
            text+="</dl></section>";
        }
        text+="<div class=rank-notes><section>"+ReviewScope(left)+"</section>";
        if (right) text+="<section>"+ReviewScope(right)+"</section>";
        text+="</div><nav class=atlas-links>";
        if (auto share=TierFrom(left,*sheets[left]);!share.empty())
            text+=Choice(share,say("用这份榜单自定义","以這份榜單自訂","この表を編集"),false);
        if (right) text+=Choice(RateURL(hero,right,left,role,"rank-board"),say("交换两榜","交換兩榜","入れ替える"),false);
        text+=Choice(ToolAddress("squad"),SquadName(),false)+Choice(ToolAddress("strike"),StrikeTitle(),false)+
            Choice(AtlasUrl(f,"hero"),Label("hero"),false)+"</nav>";
        std::map<int,string> rows;
        auto& sheet=*sheets[left];
        int shown=0;
        for (auto& row:sheet.rows) {
            auto* h=readings::RatedHero(index,rt::SourceOf(left).site,row[0]);
            int id=h?h->id:0;
            if (role && (!id || role!=professions.at(id))) continue;
            if (element || rarity) {
                auto it=overview.find(id);if(it==overview.end()) continue;
                if (element && it->second[0].find(signs[element-1])==string_view::npos) continue;
                if (rarity && it->second[1]!=labels[rarity-1]) continue;
            }
            ++shown;
            auto& out=rows[rt::Level(row[1])];
            out+="<li"+(hero && hero==id?" class=rank-pick"s:""s)+">";
            if (id) {
                auto img=Photo(id==101006?"https://azurpromiliawiki.net/img/avatar/101006.webp":
                    web::heroes::detail::Image(data.heroes,id,false),56);
                out+=Choice(RateURL(id,left,right,role,"rank-board"),img+"<span>"+Escape(TierName(id))+
                    "<small>"+Escape(professions.at(id)?BattleLabel(combat::Profession,professions.at(id)):row[2])+"</small>"+(left==14 || right==14?extra(id):""s)+"</span>",hero==id);
            } else out+="<span>"+Escape(row[0])+"<small>"+Escape(row[2])+"</small></span>";
            if (right) out+="<em>"+Escape(grade(right,id))+"</em>";
            out+="</li>";
        }
        text+="<h3>"+Escape(Critic(left))+" · "+to_string(shown)+"</h3>";
        if (right) text+="<p class=atlas-meta>"+say("右侧分档来自 ","右側分級來自 ","右側の評価は ")+Escape(Critic(right))+"</p>";
        if (rows.empty()) text+="<p>"+say("这个组合暂无匹配角色。可取消一项筛选。","這個組合沒有相符角色。可取消一個篩選條件。","該当するキャラがいません。絞り込みを減らしてください。")+"</p>";
        for (auto& [level,items]:rows) text+="<div class=rank-line><b>"+Escape(rt::tiers[level])+"</b><ul>"+items+"</ul></div>";
        text+="<p class=atlas-meta>"+say("左榜未收录的角色仍可在上方单独查询。星临者的两种形态在原榜占一个位置。",
            "左榜未收錄的角色仍可在上方單獨查詢。星臨者兩種型態共用一個位置。",
            "左の表にないキャラも上の選択欄で個別に確認できます。主人公の二つの姿は同じ評価です。")+"</p>";
        if (fromGuide) text+="</div>";
        return text+"</section></section>";
    }
