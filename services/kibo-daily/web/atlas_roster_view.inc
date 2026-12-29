    string RosterTitle(const rosters::Article& a) const {
        return say(a.zh,a.tw,a.ja);
    }
    string RosterURL(rosters::Feature key) const {
        if (key==rosters::Other) return ArticleURL("https://ggameker.tw/app-game/azurpromilia-team/");
        for (const auto& a:rosters::articles) if (a.key==key)
            return ArticleURL("https://www.ldplayer.tw/blog/azur-promilia-"+string(a.slug)+".html");
        return {};
    }
    string HeroCaption(int id) const {return Escape(MemberTitle(id));}
    string FormationNote(const rosters::Group& g) const {
        auto key=rosters::Sorted(g.order);
        auto is=[&](int a,int b,int c) {return key==rosters::Sorted({a,b,c});};
        if (g.features.contains(rosters::Teams)) {
            if (is(101010,199008,199001)) return say(
                "风光爆发　星临者起手，枫糖补光印。小玉上场后看两种印记是否齐全，再开星决技。",
                "風光爆發　星臨者起手，楓糖補光印。小玉上場後看兩種印記是否齊全，再開星決技。",
                "風と光の印を準備。バフと光の印を付けてからアタッカーに交代し、両方の印を確認します。");
            if (is(109001,108003,107002)) return say(
                "雷系清群　米砂重击聚怪，米蒂补雷印和会心，末音接爆发。换掉米砂时先靠走位把怪聚齐。",
                "雷系清群　米砂重擊聚怪，米蒂補雷印和會心，末音接爆發。換掉米砂時先靠走位把怪聚齊。",
                "複数の敵を集め、雷の印と会心バフを付けてから攻撃役に交代。集敵役がいなければ位置取りを調整します。");
            if (is(103002,101003,199001)) return say(
                "持续射击　星临者先给增益，寒悠悠铺火印。红宝石把奇波特技留到爆发段，再用强化普攻消耗印记。",
                "持續射擊　星臨者先給增益，寒悠悠鋪火印。紅寶石把奇波特技留到爆發段，再用強化普攻消耗印記。",
                "長期戦ではバフの後に炎の印を付け、キボの特技と必殺技を合わせます。強化通常攻撃で印を消費します。");
            if (is(108001,101003,199001)) return say(
                "推图火队　把寒悠悠的增益放在交接前，炎晶甲补火印，忒拉拉用重击和星鸣技收尾。",
                "推圖火隊　把寒悠悠的增益放在交接前，炎晶甲補火印，忒拉拉用重擊和星鳴技收尾。",
                "序盤の連戦向け。交代の直前にバフを使い、キボで炎の印を補ってから重撃とスキルを重ねます。");
            if (is(109002,107003,108002)) return say(
                "水系破势　璐璐卡保血线，阿比削架势并减防。等敌人失衡，再让夏儿打满蓄力。",
                "水系破勢　璐璐卡保血線，阿比削架勢並減防。等敵人失衡，再讓夏兒打滿蓄力。",
                "水属性チームでボスに挑む場合。回復を確保し、防御を下げてブレイクを狙います。ダウンに合わせて最大まで溜めて攻撃します。");
            if (is(101008,101007,108005)) return say(
                "护盾蓄力　卡塔露先开盾，芃芃给增益，佩佩攒印后重击。长战掉血快时可换入治疗。",
                "護盾蓄力　卡塔露先開盾，芃芃給增益，佩佩攢印後重擊。長戰掉血快時可換入治療。",
                "先にシールドとバフを張り、印を溜めてから重撃へ。長期戦では回復役への交代も検討します。");
        }
        if (g.features.contains(rosters::Chiyo)) {
            if (is(104001,112001,101014)) return say(
                "暗印速攻　先用姬瑟贝露破势，兰香子追加暗印，源千代在增伤期间用普攻触发鬼手。",
                "暗印速攻　先用姬瑟貝露破勢，蘭香子追加暗印，源千代在增傷期間用普攻觸發鬼手。",
                "短期決戦用。ブレイクと闇の印を揃え、ダメージ上昇中に通常攻撃で鬼手を発動します。");
            if (is(104001,112001,108002)) return say(
                "破势续航　璐璐卡提供治疗和暴击增益，换源千代前先核对暗印和业火余量。",
                "破勢續航　璐璐卡提供治療和暴擊增益，換源千代前先核對暗印和業火餘量。",
                "ブレイクと回復を両立。会心バフの間に、業火の残量と闇の印を確認して攻撃を続けます。");
            if (is(104001,101014,108002)) return say(
                "日常探索　有暗印和回复，缺专职破坏。对首领时提前为破势安排奇波。",
                "日常探索　有暗印和回復，缺專職破壞。對首領時提前為破勢安排奇波。",
                "普段の探索向け。闇の印と回復は揃うので、ボス戦のブレイクはキボで補います。");
        }
        if (g.features.contains(rosters::Xiaoyu) && is(101010,199008,107002)) return say(
            "风光续航　米砂负责聚怪和回复，枫糖补光印，等敌人集中后再交出小玉的范围伤害。",
            "風光續航　米砂負責聚怪和回復，楓糖補光印，等敵人集中後再交出小玉的範圍傷害。",
            "集敵と回復を優先した編成。光の印を補ってから、敵が集まった所で範囲攻撃を使います。");
        return {};
    }
    string TeamOptions(const rosters::Group& g,const CombatFields& initial,bool edit,bool compact) const {
        CombatFields trial{};
        if (!rosters::Complete(initial,g.order,trial)) return {};
        auto* b=Battles();
        if (!b) return {};
        for (int i=0;i<9;i+=3) if (!b->heroes.contains(trial[i])) return {};
        const bool ready=edit && trial==initial;
        auto hero=[&](int id){return Companion(id,!compact || ready);};
        string name,actors;
        int avatar=-1;
        for (int i=0;i<9;i+=3) {
            auto id=trial[i];
            if (i) name+=" · ";
            name+=HeroCaption(id);
            if (rosters::Canonical(id)==199001) avatar=i;
            actors+="<span>"+hero(id);
            if (g.leads.contains(rosters::Canonical(id))) actors+="<small class=roster-lead>"+say("主攻","主攻","メイン")+"</small>";
            actors+="</span>";
        }
        string sources;
        for (auto key:g.sites) if (auto* source=readings::Find(key)) {
            if (!sources.empty()) sources+=" · ";
            sources+=Escape(source->name);
            if (key=="eog" && g.archive) sources+=" β";
        }
        string out="<details class=\"atlas-skill roster-line\""+(ready?" open"s:""s)+"><summary>"+name+" <small>"+
            to_string(g.sites.size())+say(" 处"," 處"," 件")+"</small></summary><div class=roster-actors>"+actors+"</div>";
        auto note=FormationNote(g);
        if (!note.empty()) out+="<p class=roster-hint>"+note+"</p>";
        auto group=[&](string label,const auto& values,bool pets) {
            string rows;
            for (int id:values) {
                if (pets?!b->pets.contains(id):!b->heroes.contains(id)) continue;
                rows+="<span>"+hero(id);
                // Add a candidate only to an empty position chosen by the player.
                // Under no circumstances assign Kibo in publication order.
                if (ready && pets && id!=trial[1] && id!=trial[4] && id!=trial[7]) {
                    for (int at=0;at<9;at+=3) if (!trial[at+1]) {
                        auto choice=trial;
                        choice[at+1]=id;choice[22]=0;
                        rows+=Choice(DraftURL("squad",choice,"formations"),say("交给","交給","装備先")+" "+HeroCaption(trial[at]),false);
                    }
                }
                if (ready && pets) for (int at=0;at<9;at+=3) if (trial[at+1]==id) {
                    auto choice=trial;
                    choice[at+1]=0;choice[22]=0;
                    rows+=Choice(DraftURL("squad",choice,"formations"),
                        HeroCaption(trial[at])+say(" · 移除"," · 移除"," · 外す"),false);
                }
                rows+="</span>";
            }
            if (!rows.empty()) out+="<h4>"+label+"</h4><div class=\"roster-choices"+(ready && pets?" roster-slot"s:""s)+"\">"+rows+"</div>";
        };
        group(say("奇波候选","奇波候選","キボ候補"),g.pets,true);
        group(say("替换奇波","替換奇波","キボの代案"),g.otherPets,true);
        group(say("替补角色","替補角色","交代候補"),g.reserve,false);
        if (!g.unmatched.empty()) {
            out+="<p class=atlas-meta>"+say("本服编号待核对","本服編號待核對","未照合の名前");
            for (auto& n:g.unmatched) out+=" · "+Escape(n);
            out+="</p>";
        }
        out+="<nav class=\"atlas-links roster-play\">";
        if (ready) out+=Choice("#estimate",say("查看当前阵容","查看目前陣容","編成を確認")+" ↑",false);
        if (trial!=initial) {
            auto action=edit && (initial[0]||initial[3]||initial[6]) ? say("补齐角色","補齊角色","キャラ補完"):
                say("试配","試配","編成へ");
            bool both=avatar>=0 && initial[avatar]==0 && b->heroes.contains(199002);
            out+=Choice(DraftURL("squad",trial),action+(both?" ♀":"")+" →",false);
            if (both) {
                trial[avatar]=199002;
                out+=Choice(DraftURL("squad",trial),action+" ♂ →",false);
                trial[avatar]=199001;
            }
        }
        out+=Develop({trial[0],trial[3],trial[6]});
        if (edit) for (auto key:g.features) {
            string text;
            for (auto& a:rosters::articles) if (a.key==key) text=RosterTitle(a);
            if (key==rosters::Other) text=say("开服替补","開服替補","交代候補");
            if (!text.empty()) out+=Choice(RosterURL(key),text+" →",false);
        }
        return out+"</nav><p class=atlas-meta>"+Credit(sources)+"</p></details>";
    }
    string CombinedTeams(const CombatFields* keep=nullptr,int only=0,int feature=-1) const {
        if (!data.matches || !Battles()) return {};
        auto initial=keep?*keep:toolbox::Initial(toolbox::squad);
        std::vector<const rosters::Group*> rows;
        for (auto& [_,g]:data.matches->roster) {
            if (only && !g.Includes(only)) continue;
            if (feature>=0 && !g.features.contains(rosters::Feature(feature))) continue;
            rows.push_back(&g);
        }
        std::stable_sort(rows.begin(),rows.end(),[](auto* a,auto* b){return a->sites.size()>b->sites.size();});
        string items;
        int n=0;
        for (auto* g:rows) {
            auto row=TeamOptions(*g,initial,keep!=nullptr,feature<0);
            if (row.empty()) continue;
            items+=row;++n;
        }
        if (!n) return {};
        auto help=keep && initial[0] && initial[3] && initial[6] ?
            say("点选奇波旁的角色即可搭档。若该位置已有奇波，请先移除或在下方修改阵容。",
                "點選奇波旁的角色即可搭檔。若位置已有奇波，請先移除或在下方修改陣容。",
                "キボの横にあるキャラを選んで編成します。交代する時は先に外すか下の編成欄で変更できます。") :
            say("三位角色相同的组合合并显示，来源数不代表强度。奇波是全队候选。先补齐角色，展开对应组合，再选交给谁。",
            "三位角色相同的組合合併顯示，來源數不代表強度。奇波是全隊候選。先補齊角色，展開對應組合，再選交給誰。",
            "同じ3人の編成をまとめました。掲載数は強さの指標ではありません。キャラを揃えて該当編成を開くと、キボの装備先を選べます。");
        auto inner="<section class=roster-shelf><p class=atlas-meta>"+help+"</p>"+items+"</section>";
        if (feature>=0) return inner;
        const bool expanded=keep && initial[0] && initial[3] && initial[6];
        return "<details id=formations class=\"atlas-skill roster-matches\""+(expanded?" open"s:""s)+"><summary>"+say("多站配队与替补","多站組隊與替補","編成と交代候補")+
            " · "+to_string(n)+"</summary>"+inner+"</details>";
    }
    string ReviewGrades(const readings::Note* note,bool kibo) const {
        string out="<p class=atlas-meta>"+say("这是该攻略发布时的分档。点开名称比较本服技能与定位，未列出的成员没有据此评级。",
            "這是攻略發表時的分檔。點名稱對照本服技能與定位，未列出的成員沒有據此評級。",
            "掲載時点の独自評価です。名前から現在のスキルを確認できます。未掲載の仲間には評価を付けていません。")+"</p>";
        int count=0;
        auto line=[&](string_view label,string items) {
            if (items.empty()) return;
            ++count;
            out+="<section class=roster-rank><h3>"+Escape(label)+"</h3><div class=roster-actors>"+items+"</div></section>";
        };
        if (note && data.matches) for (auto& [key,value]:note->fields) {
            if (!key.starts_with("T")) continue;
            string actors;
            readings::GuideWords(value,[&](string_view name){
                auto id=readings::GuideId(*data.matches,kibo?"kibo":"hero",name);
                if (id) actors+=Member(id);
                else actors+="<span>"+Escape(name)+"</span>";
                return true;
            });
            line(key,actors);
        }
        if (!count) for (auto& r:kibo?rosters::petRanks:rosters::heroRanks) {
            string actors;
            for (int id:r.members) if (id) actors+=Member(id);
            line(r.label,actors);
        }
        return out;
    }
    string ReviewCodes(const readings::Note* n) const {
        string out="<p>"+say("在游戏设置的兑换入口输入序号，先核对服区。下面是开服资料，过期、渠道限制和已兑换状态以游戏回执为准。",
            "在遊戲設定的兌換入口輸入序號，先核對伺服器。下方是開服資料，期限、通路限制與是否已兌換以遊戲回覆為準。",
            "ゲーム設定の入力欄を使います。初期の記録です。期限・対象・使用状況はゲーム内で確認してください。")+"</p>";
        for (int pass=0;pass<2;++pass) for (auto region:{"jp","cn","global"}) {
            auto dst=f;
            dst.region=region;dst.book="codes";dst.reference.clear();dst.collection.clear();dst.q.clear();
            dst.page=1;dst.entry=dst.atlasPick=0;
            bool active=f.region==region;
            if (pass==int(active)) continue;
            auto base=Choice(AtlasUrl(dst,"codes"),Realm(dst)+" · "+Label("codes")+" →",false);
            string list;
            if (n) for (const auto& [key,value]:n->fields) if ((key=="tw"?"global":key)==region)
                readings::GuideWords(value,[&](string_view code) {
                    if (code.size()<4 || code.size()>48 ||
                        code.find_first_not_of("ABCDEFGHIJKLMNOPQRSTUVWXYZabcdefghijklmnopqrstuvwxyz0123456789-_")!=string_view::npos)
                        return true;
                    const auto& rows=data.codes.rows;
                    auto found=std::find_if(rows.begin(),rows.end(),[&](auto& r){return r.region==region && r.code==code;});
                    string link="<code>"+Escape(code)+"</code>";
                    if (found!=rows.end()) {
                        dst.q=code;
                        auto label=found->archived?say("存档","存檔","記録"):say("核对期限","核對期限","期限を確認");
                        link+=Choice(AtlasUrl(dst,"codes",0,true),label+" →",false);
                    }
                    list+="<li>"+link+"</li>";
                    return true;
                });
            out+="<details class=\"atlas-skill roster-gifts\""+(active?" open"s:""s)+"><summary>"+Realm(dst)+
                "</summary><nav class=atlas-links>"+base+"</nav><ul>"+list+"</ul></details>";
        }
        return out;
    }
    string FactorPicks(const readings::Note* note) const {
        string out="<p>"+say("战斗先看定位，再看因子效果与资质。派驻另看工种和家园天赋。日报只统计获得时的记录。",
            "戰鬥先看定位，再看因子效果與資質。配置另看工種與家園天賦。日報統計取得當時的記錄。",
            "戦闘は役割に合わせて因子と適性を、配置は作業とホーム特性を確認します。日報は入手時点の記録です。")+"</p>";
        const string labels[]{say("输出","輸出","火力"),say("击破","擊破","ブレイク"),
                              say("辅助","輔助","支援"),say("恢复","恢復","回復")};
        const string_view fields[]{"輸出","擊破","輔助","恢復"};
        for (int i=0;i<4;++i) {
            out+="<h3>"+labels[i]+"</h3>";
            auto add=[&](const auto& ids) {
                string links;
                for (int id:ids) if (id && Linked(library::Factor,id)) links+=Labelled(library::Factor,id);
                if (!links.empty()) out+="<nav class=\"atlas-links roster-factor\">"+links+"</nav>";
            };
            if (note && data.matches) {
                for (auto& [name,value]:note->fields) if (name==fields[i]) readings::GuideWords(value,[&](string_view title){
                    auto found=data.matches->factorNames.find(title);
                    if (found==data.matches->factorNames.end()) out+="<p>"+Escape(title)+"</p>";
                    else add(found->second);
                    return true;
                });
            } else for (auto& row:rosters::factorExamples[i]) add(row);
        }
        out+="<nav class=atlas-links>";
        for (auto key:{"kibo","factor","talent","work","egg"}) out+=Choice(Link(key),Label(key)+" →",false);
        for (int source:{3,-5}) {
            auto dest=TopicFilter(f,source);
            out+=Choice(Url(dest,"view"),SourceName(dest)+" →",false);
        }
        return out+"</nav>";
    }
    string ReviewPath() const {
        string out="<ol class=roster-steps>";
        auto step=[&](string title,string text,string links) {
            out+="<li><h3>"+title+"</h3><p>"+text+"</p><nav class=atlas-links>"+links+"</nav></li>";
        };
        auto jump=[&](string key){return Choice(Link(key),Label(key)+" →",false);};
        step(say("先选要走的区域","先選要走的區域","探索エリアを選択"),
            say("从任务附近选一条顺路的路线，标记已收集点，回城前查缺少的素材。",
                "從任務附近挑一條順路的路線，標記已收集點，回城前查欠缺的素材。",
                "任務近くのルートを選び、採取済みの地点を記録して、戻る前に不足分を確認します。"),
            Choice(MapTarget(),Label("map")+" →",false)+jump("field")+jump("achieve"));
        step(say("确定第一队","確定第一隊","最初の編成"),
            say("先定一名主攻，再按印记、破坏和恢复需求补队友。对照角色和灵子的预算后再排养成次序。",
                "先選主攻，再按印記、破壞與恢復需求補齊。核對角色與靈子的預算後安排養成。",
                "中心メンバーを選び、印・ブレイク・回復を補います。キャラとアニマの予算も確認しましょう。"),
            Choice(RosterURL(rosters::Summons),say("开局角色","開局角色","序盤の仲間"),false)+
            Choice(ToolAddress("squad"),SquadName(),false)+Choice(ToolAddress("pull"),say("观测预算","觀測預算","ガチャ予算"),false)+jump("study"));
        step(say("给奇波分工","為奇波分工","キボの役割"),
            say("查目标的出没位置或原蛋，备好星结卡。战斗看因子，家园看擅长的工种，移动看骑乘方式。",
                "查出沒位置或原蛋，備好星結卡。戰鬥看因子，家園看工種，移動看騎乘方式。",
                "出現場所やタマゴと必要なカードを確認。戦闘は因子、ホームは作業、移動は騎乗で比較します。"),
            jump("kibo")+Choice(LifeUrl({life::Card,0}),LifeSection(life::Card),false)+
            Choice(RosterURL(rosters::Pets),Label("factor"),false)+Choice(EggPlannerURL(),Label("egg"),false)+Choice(ToolAddress("mount"),RidingTitle(),false));
        step(say("安排家园生产","安排家園生產","ホームの生産"),
            say("从食谱或目标道具反查材料和设施，安排派驻，再扣库存计算生产量。",
                "由食譜或道具回查材料與設施，安排配置，再扣庫存試算產量。",
                "レシピや道具から素材と施設を調べ、キボを配置して所持分を引きます。"),
            jump("work")+jump("life")+Choice(ToolAddress("make"),MakeName(),false)+Choice(ToolAddress("tech"),ResearchName(),false));
        return out+"</ol>";
    }
    string ReviewBacklinks(string_view book,int id) const {
        if (!data.matches) return {};
        string out;
        auto add=[&](rosters::Feature feature,string label={}) {
            for (const auto& article:rosters::articles) if (article.key==feature) {
                if (label.empty()) label=RosterTitle(article);
                out+=Choice(RosterURL(feature),label+" →",false);
            }
        };
        if (book=="hero" || book=="kibo") {
            auto feature=book=="hero"?rosters::HeroReview:rosters::PetReview;
            auto found=data.matches->reviews.find(feature);
            if (found!=data.matches->reviews.end()) {
                for (auto& [key,line]:found->second->note->fields) if (key.starts_with("T")) {
                    readings::GuideWords(line,[&](string_view name) {
                        if (readings::GuideId(*data.matches,book,name)!=rosters::Canonical(id)) return true;
                        add(feature,say("开服评价","開服評價","初期評価")+" · "+Escape(key));
                        return false;
                    });
                }
            }
            if (book=="hero" && id==101010) add(rosters::Xiaoyu);
            if (book=="hero" && id==104001) add(rosters::Chiyo);
        }
        if (book=="anima" && (id==10164 || id==10086)) add(rosters::Chiyo);
        if ((book=="anima" && (id==10083 || id==10084)) || (book=="gear" && id==1372411)) add(rosters::Xiaoyu);
        if (book=="factor") {
            for (auto& family:rosters::factorExamples) for (auto& group:family)
                if (std::find(group.begin(),group.end(),id)!=group.end()) add(rosters::Pets);
        }
        return out.empty()?out:"<nav class=\"atlas-links roster-reading\">"+out+"</nav>";
    }
    string FeaturedBuild(rosters::Feature mode,const readings::Note* note) const {
        bool dark=mode==rosters::Chiyo;
        int hero=dark?104001:101010;
        string out="<div class=roster-focus>"+Member(hero)+"<nav class=atlas-links>"+Develop({hero,0,0})+
            Choice(PlanURL("build",hero),Label("build")+" →",false)+"</nav></div>";
        if (dark) {
            out+="<p>"+say("鬼手伤害随普攻等级提升。先核对普攻，再看爆发和业火循环。姬瑟贝露负责破坏，兰香子补暗印，带璐璐卡可换取治疗。",
                "鬼手傷害隨普攻等級提升。先查普攻，再看爆發與業火循環。姬瑟貝露負責破壞，蘭香子補暗印，璐璐卡提供治療。",
                "通常攻撃のレベルと鬼手の倍率、業火の循環を確認。ブレイク、闇の印、回復のどれを補うかで仲間を選びます。")+"</p>";
            if (note) for (auto& [key,value]:note->fields) if (key=="priority") {
                string order;
                readings::GuideWords(value,[&](string_view step){
                    string name=Escape(step);
                    if (step=="普攻") name=say("普攻","普攻","通常攻撃");
                    if (step=="星決技") name=say("星决技","星決技","星決技");
                    if (step=="星鳴技") name=say("星鸣技","星鳴技","星鳴技");
                    if (step=="星攜技") name=say("星携技","星攜技","星携技");
                    if (!order.empty()) order+=" → ";
                    order+=name;return true;
                });
                out+="<p>"+say("升级参考","升級參考","強化順")+"　"+order+"</p>";
            }
        } else out+="<p>"+say("把风、光两种印记分别记数。比较各三层时与提前释放星决技的差别。枫糖补光印，另一位可以选米砂或星临者。",
            "分別確認風、光印記。比較各三層與提前放星決技的差別。楓糖補光印，另一位可選米砂或星臨者。",
            "風と光の印を別々に確認し、各3つで発動した時と早めに使った時を比べます。光の印を付与する味方と組み合わせます。")+"</p>";
        out+="<h3>"+Label("anima")+"</h3><div class=roster-actors>";
        bool linked=false;
        if (dark && note && data.matches) for (auto& [key,value]:note->fields) if (key=="anima") {
            int id=readings::GuideId(*data.matches,"anima",value);
            out+=id?Companion(id):"<span>"+Escape(value)+"</span>";
            linked=true;
        }
        if (!linked) for (int id:dark?rosters::chiyoAnima:rosters::xiaoyuAnima) if (id) out+=Companion(id);
        out+="</div>";
        if (!dark) out+="<h3>"+Label("gear")+"</h3><nav class=atlas-links>"+
            Labelled(library::Gear,1372411)+LifeLink({life::Set,7})+"</nav>";
        return out;
    }
    string TaiwanGuide(const rosters::Article& article,const readings::Note* n) const {
        string stamp=string(article.day);
        if (n) for (auto& [key,value]:n->fields) if (key=="checked") stamp=value;
        string out="<section class=roster-review><h2>"+RosterTitle(article)+"</h2><p class=atlas-meta>"+
            (n?say("资料更新","資料更新","更新日"):say("上次核对","上次核對","確認時点"))+" · "+Escape(stamp)+"</p>";
        auto mode=article.key;
        if (mode==rosters::HeroReview || mode==rosters::PetReview) out+=ReviewGrades(n,mode==rosters::PetReview);
        if (mode==rosters::Pets) out+=FactorPicks(n);
        if (mode==rosters::Gifts) out+=ReviewCodes(n);
        if (mode==rosters::Start) out+=ReviewPath();
        if (mode==rosters::Chiyo || mode==rosters::Xiaoyu) out+=FeaturedBuild(mode,n);
        if (mode==rosters::Summons) {
            out+="<p>"+say("以下为开服时的候选。先核对当前卡池，再用现有角色补齐队伍。","以下為開服時的候選，請先查目前卡池，再用現有角色補齊隊伍。","初期の候補です。現在のガチャと手持ちを確認しましょう。")+
                "</p><div class=roster-actors>";
            if (n && data.matches) {
                for (auto& [field,name]:n->fields) if (field=="starter") {
                    auto id=readings::GuideId(*data.matches,"hero",name);
                    out+=id?Member(id):"<span>"+Escape(name)+"</span>";
                }
            } else for (int id:rosters::firstChoice) out+=Member(id);
            auto pulls=TopicFilter(f,12);
            out+="</div><nav class=atlas-links>"+Choice(ToolAddress("pull"),say("观测预算","觀測預算","ガチャ予算"),false)+
                Choice(Url(pulls,"view"),SourceName(pulls)+" →",false)+"</nav>";
        }
        if (mode==rosters::Teams || mode==rosters::Summons || mode==rosters::Chiyo || mode==rosters::Xiaoyu)
            out+=CombinedTeams(nullptr,0,int(mode));
        out+="<nav class=atlas-links>"+Choice(ToolAddress("squad"),SquadName()+" →",false)+
            Choice(SourceAddress("ldplayer"),say("其他专题","其他專題","その他のテーマ")+" →",false)+"</nav></section>";
        return out;
    }
