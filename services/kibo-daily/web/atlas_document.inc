    // The address comes only from the current reference list. Readers pass
    // a public lookup number, never a network destination or an open redirect.
    static std::uint64_t ArticleNumber(string_view url) {
        return readings::ReferenceNumber(url);
    }
    string ArticleURL(string_view address) const {
        auto next=f;
        next.within.clear();
        next.reference=to_string(ArticleNumber(address));
        next.entry=next.atlasPick=0;
        if (f.book!="sources") {
            next.collection.clear();
            next.q.clear();next.page=1;
            next.site.clear();next.topic.clear();next.original.clear();
        }
        next.book="sources";
        return AtlasUrl(next,"sources",0,true);
    }
    struct Document {
        string url,title,credit;
        Subject group=Start;
        const readings::Link* source{};
    };
    static Subject Group(string_view topic,string_view url) {
        if (topic=="field") return Exploration;
        if (topic=="achieve" || topic=="stage") return Challenge;
        if (topic=="team" || topic=="hero" || topic=="gear" || topic=="anima") return Party;
        if (topic=="food" || topic=="home" || topic=="item") return Ranch;
        if (topic=="factor" || topic=="egg" || topic=="kibo") return Training;
        return Category(url);
    }
    Document SelectArticle() const {
        std::uint64_t key{};
        auto end=f.reference.data()+f.reference.size();
        auto parsed=std::from_chars(f.reference.data(),end,key);
        Document result;
        if (parsed.ptr!=end || parsed.ec!=std::errc{}) return result;
        if (data.matches) {
            if (auto it=data.matches->replacedPage.find(key);it!=data.matches->replacedPage.end() && it->second)
                key=it->second;
            for (const auto& row:data.matches->links) {
                auto url=string(row.site->origin)+row.page->path;
                if (ArticleNumber(url)!=key) continue;
                result={url,SourceTitle(row),Escape(row.site->name)+" · "+LanguageName(row.page->language),
                        Group(row.page->topic,url),&row};
                break;
            }
        }
        auto selected=f;
        selected.q.clear();
        // A language switch must preserve a publisher-specific article even
        // when another edition offers a different set of recommendations.
        for (std::size_t pass=0;pass<4;++pass) {
            auto edition=(lang+pass)%4;
            selected.edition=library::languages[edition];
            auto links=AtlasView(selected,data).Reading();
            for (std::size_t i=0;i<links.size();++i) for (const auto& row:links[i]) {
                if (ArticleNumber(row.link)==key) {
                    result.url=row.link;
                    result.credit=Escape(row.credit);
                    result.title=Escape(row.title);
                    result.group=static_cast<Subject>(i);
                    return result;
                }
            }
        }
        if (!result.url.empty()) return result;
        for (const auto& s:atlas::sections) for (auto locale:library::languages) {
            auto url=atlas::SectionUrl(s,locale);
            if (ArticleNumber(url)==key)
                return {url,Escape(lang==3?s.en:lang==2?s.ja:lang==1?s.tw:s.zh),Escape(s.site),Category(url),nullptr};
        }
        for (const auto& site:readings::sites) {
            auto url=string(site.origin)+string(site.landing);
            if (ArticleNumber(url)==key) return {url,SourceScope(site.key),Escape(site.name),Category(url),nullptr};
        }
        return {};
    }
    string GuideLead(const Document& doc) const {
        switch (doc.group) {
        case Party: return say(
            "先按主力角色筛选三人队，查看每位角色的奇波选择。配装页可对比不同阶段的装备和灵子，再从角色技能查看触发条件。",
            "先依主力角色篩選三人隊，查看每位角色的奇波選擇。配裝頁可比較不同階段的裝備和靈子，再從角色技能查看觸發條件。",
            "メインキャラで3人編成を絞り込み、各キャラのキボ候補を確認できます。装備例では段階別の装備とアニマ、キャラ詳細ではスキルの発動条件を確認できます。");
        case Training: return say(
            "先核对蛋池与进化分支，再看因子和家园天赋。孵化日报按原蛋比较实测结果，资质取获得时的记录。",
            "先核對蛋池與進化分支，再看因子和家園天賦。孵化日報依原蛋比較實測結果，資質取獲得時的紀錄。",
            "タマゴの候補と進化先を確認し、因子とホーム才能を比較します。孵化日報では元のタマゴごとに入手時の個体値を確認できます。");
        case Ranch: return say(
            "从要生产的物品查配方和材料，再按工种选派驻奇波。工种资质和天赋分别对照，结合实际获得记录选人。",
            "從要生產的道具查配方和材料，再依工種選派駐奇波。工種資質和天賦分別對照，結合實際獲得紀錄選人。",
            "作りたいアイテムの材料とレシピから、作業に合うキボを探せます。入手時の適性と才能を別々に確認できます。");
        case Exploration: return say(
            "按地区或目标查找点位，打开全图确认路线。野外日报可按物种和日期核对实际遇见与捕获，图鉴点位不计入遇见次数。",
            "依地區或目標查詢點位，開啟全圖確認路線。野外日報能依物種和日期核對實際遇見與捕獲，圖鑑點位不計入遇見次數。",
            "地域や目標から場所を探し、全体図でルートを確認します。野外日報で種類と日付別の遭遇・捕獲を確認できます。地図の地点は遭遇数に含みません。");
        case Challenge: return say(
            "对照成就的达成条件和点数，再按关卡检查敌人、难度和奖励。相同名称的不同阶段要分别查看。",
            "核對成就的達成條件和點數，再依關卡檢查敵人、難度和獎勵。同名的不同階段需分別查看。",
            "実績条件とポイントを確認し、ステージごとの敵・難易度・報酬を調べられます。同名の別段階は個別に確認します。");
        default: return say(
            "先核对所在服区和活动时间。查看当前兑换码和官方公告，再从角色、奇波和社区日报查适合自己的玩法。",
            "先核對所在伺服器和活動時間。查看當前兌換碼和官方公告，再從角色、奇波和社群日報查適合自己的玩法。",
            "サーバーとイベント期間を確認し、コードや公式のお知らせをチェック。キャラ・キボ図鑑とコミュニティの日報も活用できます。");
        }
    }
    // Two editorial references without a reliable feed. Compare their
    // published observations separately from the current live map.
    string ReferenceTools(string_view site) const {
        if (site=="ggameker") return CombinedTeams(nullptr,0,int(rosters::Other));
        if (site!="gameswiki") return {};
        auto map=f;
        map.q.clear();map.book="map";map.survey={};map.page=1;
        map.entry=map.atlasPick=0;map.reference.clear();map.collection.clear();
        auto go=[&](string_view layer,const string& label) {
            map.survey.layer=layer;
            return Choice(AtlasUrl(map,"map",0,true),label+" →",false);
        };
        return "<p class=atlas-meta>"+say("新芽山谷 · 2026-12-22 资料快照。不同地图收录范围有差异，数字单独列出。",
            "新芽山谷 · 2026-12-22 資料快照。各地圖收錄範圍有差異，數字單獨列出。",
            "Sprout Valley・2026-12-22 時点。収録範囲が異なるため、各マップの件数は別に示します。")+
            "</p><dl class=atlas-facts>"+Summary(say("分类","分類","種類"),"63")+
            Summary(say("点位","點位","地点"),"4,572")+
            Summary(say("可追踪点位","可追蹤點位","追跡可能"),"234")+
            Summary(say("传送 · 主节点 / 简易节点 / 锚点","傳送 · 主節點 / 簡易節點 / 錨點","移動・主要 / 簡易 / 転送地点"),"5 / 7 / 28")+
            Summary(say("宝箱 · 金 / 铁 / 木","寶箱 · 金 / 鐵 / 木","宝箱・金 / 鉄 / 木"),"31 / 10 / 25")+
            "</dl><nav class=atlas-links>"+go("chest",say("找宝箱","找寶箱","宝箱を探す"))+
            go("kibo",say("奇波栖息地","奇波棲息地","キボの生息地"))+go("item",say("采集路线","採集路線","採集ルート"))+"</nav>";
    }
    // Follow names only within the same chapter and edition. If an old
    // reference has no current match, leave its own facts visible.
    void ArticleTarget(const readings::Link& source,Filter& target) const {
        if (!source.note || source.object || source.historical) return;
        auto site=source.site->key;
        auto name=string_view(source.note->title);
        auto topic=source.page->topic;
        if (topic=="factor" || topic=="item") {
            auto k=topic=="factor"?library::Factor:library::Item;
            const auto& wiki=Sheet("wiki")[k];
            if (wiki && wiki->notes.contains(name)) {
                target.book=topic;
                target.collection="wiki";
                target.reference=name;
                return;
            }
            const auto& hub=data.workshop.pages[k];
            if (hub) {
                string_view found;
                for (auto& [id,row]:hub->notes) if (row.name==name) {
                    if (!found.empty()) return;
                    found=id;
                }
                if (!found.empty()) {
                    target.book=topic;
                    target.collection="hub";
                    target.reference=found;
                    return;
                }
            }
        }
        if (!readings::One(topic,{"stage","home","food"})) return;
        string_view key;
        std::size_t index{};
        for (std::size_t i=0;i<journey::Count;++i) {
            if (!EditionVisible(i) || !data.journey.shelf[i]) continue;
            if (topic=="stage" && (i>journey::Routes || (i==journey::Routes)!=(site=="hub"))) continue;
            if (topic=="home" && !journey::EstateSource(i)) continue;
            if (topic=="food" && i!=journey::FoodCN && i!=journey::FoodBW) continue;
            for (auto& row:data.journey.shelf[i]->rows) {
                bool match=row.title==name;
                if (!match && topic=="stage" && !row.tag.empty())
                    match=name==row.title+" "+row.tag || name==row.tag+" · "+row.title;
                if (!match && topic=="home" && site=="hub") match=source.page->path.ends_with("/"+row.key+"/");
                if (!match && topic=="food" && site=="azuwiki" && name.ends_with(row.title))
                    match=std::any_of(row.details.begin(),row.details.end(),[&](auto& fact) {
                        return fact.section==name || fact.section.starts_with(string(name)+" · ");
                    });
                if (!match) continue;
                if (!key.empty() && (index==i || topic!="food")) return;
                if (key.empty()) { key=row.key;index=i; }
            }
        }
        if (!key.empty()) {
            target.book=journey::sources[index].book;
            target.collection=JourneySite(index);
            target.reference=key;
        }
    }
#include "atlas_guide_tasks.inc"
    string DocumentPage() const {
        // Bookmarked test records resolve inside this guide. Never forward
        // a test figure or a publisher's article into the current page.
        if (data.matches) {
            std::uint64_t id{};
            auto end=f.reference.data()+f.reference.size();
            auto parsed=std::from_chars(f.reference.data(),end,id);
            auto it=data.matches->replaced.find(id);
            if (parsed.ec==std::errc{} && parsed.ptr==end && it!=data.matches->replaced.end() && it->second) {
                auto& obj=*it->second;
                auto target=f;
                target.book=string(obj.book);
                target.entry=obj.id;target.atlasPick=0;target.page=1;
                target.reference.clear();target.collection.clear();target.within.clear();target.q.clear();
                target.site.clear();target.topic.clear();target.original.clear();
                auto uri=LocalTarget(obj);
                auto message=say("这个旧条目已有现版图鉴。","這個舊條目已有現版圖鑑。","この旧版項目は現行図鑑に統合されました。");
                auto title=Escape(obj.Name(lang))+" · #"+to_string(obj.id);
                auto header="<div class=history-quick><small>"+message+"</small>";
                if (uri.empty()) return header+Choice(SourceAddress({},{},{},to_string(obj.id)),title,false)+"</div>";
                return header+Choice(uri,title+" →",false)+"</div>"+AtlasView(target,data).Content();
            }
        }
        auto d=SelectArticle();
        if (d.url.empty()) return Empty()+SourceEntry();
        const auto topic=d.source ? d.source->page->topic : string_view{};
        auto needle=web::heroes::detail::Fold(d.url+" "+d.title);
        auto has=[&](string_view s){return needle.find(s)!=string::npos;};
        auto any=[&](std::initializer_list<string_view> keys) {return std::any_of(keys.begin(),keys.end(),has);};
        const bool pulls=any({"/banners/","pity","gacha","pull","抽取","抽卡","保底","天井","ガチャ","观测","觀測","预算","預算"});
        auto group=d.group;
        const auto* record=d.source?d.source->note:nullptr;
        if (any({"/map/","/map.html","-map","locations","点位","地図","地图","地圖"})) group=Exploration;
        if (any({"achievement","成就","実績","dungeon","abyss"})) group=Challenge;
        auto tools=f;
        tools.book=group==Exploration?"field":group==Party?"team":group==Challenge?"achieve":
            group==Training?"kibo":group==Ranch?"home":"kibo";
        tools.reference.clear();tools.collection.clear();tools.q.clear();
        tools.page=1;tools.entry=0;tools.atlasPick=0;
        if (!topic.empty() && !readings::One(topic,{"guides","tools","news"})) tools.book=topic;
        if (any({"redeem","gift-code","/codes","兑换码","兌換碼","交換コード"})) tools.book="codes";
        else if (any({"food","cook","料理","食谱","食譜","recipe"})) tools.book="food";
        else if (any({"egg","孵","タマゴ"})) tools.book="egg";
        else if (any({"talent","天赋","天賦","才能"})) tools.book="talent";
        else if (any({"factor","gene-","因子"})) tools.book="factor";
        else if (any({"stage","abyss","dungeon","关卡","關卡","深渊","深淵"})) tools.book="stage";
        else if (any({"homestead","housing","farming","家园","家園","农场","農場"})) tools.book="farm";
        else if (any({"lingzi","anima","灵子","靈子","アニマ"})) tools.book="anima";
        else if (any({"work","派驻","派駐","自动化","自動化"})) tools.book="work";
        else if (any({"build","配装","配裝"})) tools.book="build";
        else if (any({"team","party","配队","配隊","組隊","編成"})) tools.book="team";
        else if (any({"equipment","gear","装备","裝備","装備"})) tools.book="gear";
        else if (any({"trade","sell-","售卖","售价"})) tools.book="trade";
        else if (any({"growth","经验","經驗","レベル","level","exp-calculator"})) tools.book="study";
        if (any({"tutorial","教程","教學","チュートリアル"})) tools.book="tutorial";
        if (any({"vehicles","载具","載具","乗り物"})) tools.book="vehicle";
        if (any({"enemy/","enemies","敵人圖鑑","敌人图鉴","敵図鑑"})) tools.book="enemy";
        if (group==Exploration) tools.book=any({"map","地図","地图","地圖"})?"map":"field";
        if (auto* subject=d.source ? d.source->object : nullptr) {
            tools.book=subject->book;
            if (subject->book=="reading") {
                tools.collection="guide";
                tools.reference=to_string(subject->id);
            } else tools.entry=subject->id;
        }
        if (d.source) ArticleTarget(*d.source,tools);
        const auto fallback=tools.book;
        if (!tools.entry && (pulls || (tools.book=="kibo" && group==Start))) tools.book="hero";
        // Prefer a named character over a generic build or party list.
        if (!tools.entry && data.matches && (tools.book=="team" || tools.book=="build" || tools.book=="hero")) {
            auto text=readings::SearchText(needle);
            for (auto& [key,o]:data.matches->objects) {
                if (o.book!="hero" || o.id==199002) continue;
                if (std::none_of(o.name.begin(),o.name.end(),[&](auto& name) {
                    return name.size()>=4 && text.find(readings::SearchText(name))!=string::npos;
                })) continue;
                if (tools.book!="hero") {
                    const auto& plans=data.tactics.shelves[SourceNumber()];
                    if (!plans || std::none_of(plans->pages.begin(),plans->pages.end(),[&](const auto& p){
                        return Covers(tools.book,p) && Contains(p,o.id);
                    })) tools.book="hero";
                }
                group=Party;
                tools.entry=o.id;
                break;
            }
        }
        if (!tools.entry && !pulls && tools.book=="hero") tools.book=fallback;
        if (!tools.entry && d.url=="https://moligod.cn/t/01a2a323-cf06-7ced-887d-c1eee26c3476") {
            tools.book="team";tools.entry=104001;group=Party;
        }
        if (!tools.entry && any({"egg-planner","egg-calculator","hatch","tamago","孵化","タマゴ"})) {
            group=Training;tools.book="tools";tools.plan={};tools.plan.mode="hatch";
            tools.plan.values=web::planner::Initial(web::planner::hatch);
        }
        if (!tools.entry && any({"team-builder","squad-planner","team-building","配队工具","配隊工具","編成シミュ"})) {
            group=Party;tools.book="tools";tools.plan={};tools.plan.mode="squad";
            tools.plan.values=toolbox::Initial(toolbox::squad);
        }
        if (!tools.entry && any({"kibo-duel","kibo-fight","kiboduel","奇波对决","奇波對決","キボファイト"})) {
            group=Party;tools.book="tools";tools.plan={};tools.plan.mode="duel";
            tools.plan.values=toolbox::Initial(toolbox::duel);
        }
        if (any({"ascension-calculator","character-progression-lookup","talent-planner"})) {
            group=Training;tools.book="tools";tools.entry=0;tools.plan={};tools.plan.mode="train";
            tools.plan.values=toolbox::Initial(toolbox::training);
        }
        if (any({"exp-calculator","character-exp","exp-calculation"})) {
            group=Training;tools.book="tools";tools.entry=0;tools.plan={};tools.plan.mode="xp";
            tools.plan.values=toolbox::Initial(toolbox::experience);
        }
        if (d.source && d.source->site->key=="azupuro" && d.source->page->path=="capture/" && CaptureBook()) {
            group=Training;tools.book="tools";tools.entry=0;tools.plan={};tools.plan.mode="catch";
            tools.plan.values=toolbox::Initial(toolbox::capture);
        }
        if (d.source && d.source->site->key=="badagyeol") {
            auto path=string_view(d.source->page->path);
            if (path=="map/" || path=="routes/" || path.starts_with("routes/")) {
                group=Exploration;tools.book="map";tools.survey={};tools.entry=0;tools.survey.base="kr";
                if (path.starts_with("routes/") && path.size()>8 && path.back()=='/') {
                    path.remove_prefix(7);path.remove_suffix(1);
                    if (maps::TripId(path)) tools.survey.course=path;
                }
            } else if (record && path.starts_with("guide/") && data.matches) {
                // A thumbnail alone is not evidence of the article's subject.
                // Use the longest confirmed name in the original Korean title.
                const readings::Object* selected=nullptr;
                std::size_t length=0;
                bool tied=false;
                for (auto& [key,object]:data.matches->named) {
                    auto [kind,label]=key;
                    if (!object || (kind!="hero" && kind!="kibo") || label.size()<6 ||
                        label.size()<length || record->title.find(label)==string::npos) continue;
                    if (length==label.size() && object!=selected) {tied=true;continue;}
                    selected=object;length=label.size();tied=false;
                }
                if (selected && !tied) {tools.book=selected->book;tools.entry=selected->id;}
                else if (path.starts_with("guide/f-")) {
                    group=Exploration;tools.book="map";tools.survey={};tools.entry=0;tools.survey.base="kr";
                }
            }
        }
        if (has("thegameswiki.com/azur-promilia/map")) {group=Exploration;tools.book="map";}
        if (has("ggameker.tw/app-game/azurpromilia-team")) {group=Party;tools.book="team";}
        bool chapter=d.source && ChapterTarget(*d.source,tools);
        const bool strikeLink=d.source && d.source->site->key=="hideout" &&
            any({"rotation-simulator","damage-calculator"});
        if (strikeLink) {
            group=Party;tools.book="tools";tools.entry=0;tools.plan={};tools.plan.mode="strike";
            tools.plan.values=toolbox::Initial(toolbox::strike);
            if (has("rotation-simulator")) {
                tools.plan.values[49]=5;
                tools.plan.values[web::encounter::Mode]=1;
                tools.plan.calculated=true;
            }
        }
        d.group=group;
        string out="<header class=reading-document><p class=atlas-meta>"+Credit(d.credit);
        if (d.source && d.source->page->day) out+=" · "+DayLabel(d.source->page->day);
        if (d.source && d.source->historical) out+=" · <strong class=historical-note>"+HistoryTitle()+" · "+
            say("现版未核实","現版未核實","現行版では未確認")+"</strong>";
        if (d.source) {
            auto site=d.source->site->key;
            string_view langKey;
            auto subject=readings::Subject(*d.source->site,d.source->page->path,langKey);
            if (site=="ale") {
                int tab=subject=="kibos/capture/success-rate"?1:subject=="verification/attack-formula"?2:
                        subject=="damage-formula/verification"?3:0;
                if (tab) return out+"</p></header>"+AtlasView(TaskFilter("verify:"+to_string(tab)),data).VerifyDesk();
            }
            if (!d.source->historical) {
                if (site=="ale" && subject=="guides/healers")
                    return out+"</p></header>"+AtlasView(TaskFilter("heal"),data).HealDesk();
                if (site=="ale" && subject=="guides/tide")
                    return out+"</p></header>"+AtlasView(TaskFilter("runs"),data).TideDesk();
                if (site=="meta" && subject=="guides/gear-craft")
                    return out+"</p></header>"+AtlasView(TaskFilter("weave"),data).WeaveDesk();
                if (site=="meta" && subject=="guides/equipment")
                    out+="</p><nav class=atlas-links>"+Choice(ToolAddress("weave"),WeaveTitle()+" →",false)+
                        Choice(Link("gear"),Label("gear"),false)+Choice(ToolAddress("fit"),FitTitle(),false)+"</nav><p>";
            }
            if (site=="ale" && subject=="kibos/usage")
                return out+"</p></header>"+AtlasView(TaskFilter("kibo"),data).PetUses(0);
            if (site=="ale" && subject=="materials/reverse-lookup")
                return out+"</p></header>"+AtlasView(TaskFilter("make"),data).UsesDesk(300000);
            if (site=="ale" && subject=="materials/delivery-quest-calculator")
                return out+"</p></header>"+AtlasView(TaskFilter("delivery"),data).DeliveryDesk();
            if (site=="ale" && subject=="farm/kibo-roster" && !d.source->historical)
                return out+"</p></header>"+AtlasView(TaskFilter("roster"),data).FarmRoster();
            int board=site=="kibosoku" && subject=="archives/saikyou-chara-tier"?31:
                site=="apdb" && subject=="tier-list"?11:site=="tools" && subject=="tier-list"?8:
                site=="yuan" && subject=="community/tier-list"?7:site=="ale" && subject=="characters/tier"?10:
                site=="apcodes" && subject=="tier-list"?12:site=="azuwiki" && subject=="tierlist"?14:0;
            if (board) {
                auto dest=f;dest.book="tools";dest.reference.clear();dest.q.clear();dest.plan={};dest.plan.mode="rating";
                dest.plan.values=toolbox::Initial(toolbox::ratingPlan);dest.plan.calculated=true;
                dest.plan.values[0]=board;dest.plan.values[1]=board==8?9:8;
                // The incoming source page targets a specific character.
                // Resolve the shared ID first; RatingDesk checks membership.
                dest.plan.values[2]=readings::Number(f.within);
                return out+"</p></header>"+AtlasView(dest,data).RatingDesk(true);
            }
        }
        if (d.source && d.source->site->key=="piglife") {
            auto part=web::island::Section(d.source->page->path);
            if (part) {
                if (d.source->note && !d.source->note->fields.empty()) {
                    out+=" · "+Choice(IslandURL(part,0,"note-"+to_string(ArticleNumber(d.url))),IslandLabel(part)+" →",false);
                } else if (auto path=string_view(d.source->page->path).substr(string_view("azur-promilia/").size());
                    std::count(path.begin(),path.end(),'/')<=1 || path.starts_with("spirits/") || path.starts_with("rewards/")) {
                    auto form=f;form.reference.clear();form.q.clear();form.book="tools";form.plan={};
                    form.plan.mode="island";form.plan.calculated=true;
                    form.plan.values=toolbox::Initial(toolbox::islandPlan);form.plan.values[0]=part;
                    auto key=d.source->page->path;
                    if (key.ends_with("/permanent/")) form.plan.values[1]=1;
                    if (key.ends_with("/limited/")) form.plan.values[1]=2;
                    if (key.ends_with("/login/")) form.plan.values[1]=3;
                    if (key.ends_with("/three/")) form.plan.values[1]=4;
                    if (key.ends_with("/four/")) form.plan.values[1]=5;
                    if (key.ends_with("/five/")) form.plan.values[1]=6;
                    return out+"</p></header>"+AtlasView(form,data).IslandDesk();
                }
            }
        }
        if (d.source && d.source->site->key=="archive" && d.source->game && data.matches) {
            const auto& src=data.sources.parts[d.source->feed];
            if (src.reference && !src.edition) out+=" · "+say("核验存档","核驗存檔","確認済みの記録")+" · 2026-12-30";
            auto& part=data.matches->sources.parts[d.source->feed];
            if (part.edition && part.edition->package)
                out+=" · "+say("数据基线","資料基線","基準データ")+" "+to_string(part.edition->package);
            if (d.source->game->resource)
                out+=" · "+say("来源核对至","來源核對至","出典の確認版")+" "+to_string(d.source->game->resource);
            if (d.source->game->resource && d.source->game->resource<CheckedBuild())
                out+=" · "+say("已有较新版本，待复核","已有較新版本，待複核","新版の再確認待ち");
        }
        if (d.source && d.source->note && d.source->note->retained)
            out+=" · "+say("沿用上次核验","沿用上次核驗","前回の確認値");
        if (d.source)
            if (auto version=GameLabel(FactEdition(*d.source));!version.empty()) out+=" · "+version;
        auto lead=pulls ? say(
            "角色和灵子的累计进度分开算。填入目标和已有资源，查看按上限估算的缺口，再到抽卡日报核对本服观测结果。",
            "角色和靈子的累計進度分開算。填入目標和已有資源，依上限估算差額，再到抽卡日報核對本服觀測結果。",
            "キャラとアニマの累計は別々です。目標と手持ちから天井までの不足分を計算し、ガチャ日報で同じサーバーの集計を確認できます。") : GuideLead(d);
        if (d.source && d.source->site->key=="archive" && d.source->page->path.starts_with("probability?topic="))
            if (int part=odds::Index(d.source->page->path);part>=0) {
                auto detail=f;
                detail.q.clear();detail.page=1;
                return out+"</p></header>"+AtlasView(detail,data).RatesPlanner(part);
            }
        if (d.source) {
            const auto key=d.source->site->key;
            string_view langCode;
            auto path=readings::Subject(*d.source->site,d.source->page->path,langCode);
            if (!d.source->historical && key=="ale" && d.source->guide && d.source->object &&
                d.source->object->book=="anima" && path.starts_with("progression/spirits/")) {
                int id=d.source->object->id;
                return out+"</p></header><nav class=atlas-links>"+Companion(id)+
                    Choice(SoulURL(id),SoulName()+" →",false)+"</nav>"+SoulPreview(id)+GuideTables(*d.source);
            }
            if (!d.source->historical && key=="azupuro" && (path=="kibo-duel" || path.starts_with("kibo-duel/"))) {
                int part=LeaguePart(path);
                if (part>0) {
                    auto v=toolbox::Initial(toolbox::contest);
                    v[0]=part;
                    if (part==6) v[9]=LeagueStyle(path);
                    if (!f.within.empty() && readings::Number(f.within)>=500000) v[4]=readings::Number(f.within);
                    auto view=f;
                    view.book="tools";view.plan={};view.plan.mode="arena";view.plan.values=v;
                    view.q.clear();view.collection.clear();view.reference.clear();view.within.clear();
                    view.site.clear();view.topic.clear();view.original.clear();view.page=1;view.entry=view.atlasPick=0;
                    return out+"</p></header><div id=sheet-match>"+AtlasView(view,data).LeagueDesk()+"</div>";
                }
            }
            if (key=="azupuro" && path=="eggs/route") {
                auto dest=f;dest.book="tools";dest.plan={};dest.plan.mode="eggrun";
                return out+"</p></header>"+AtlasView(dest,data).WalkDesk();
            }
            if ((key=="hub" && path=="tools/pull-simulator") || (key=="azupuro" && path=="gacha") ||
                (key=="kibosoku" && path=="tools/gacha-sim")) return out+"</p></header>"+ObserveDesk();
            if (key=="hub" && path=="tools/pull-history") return out+"</p></header>"+ReviewDesk();
            if ((key=="hub" && path=="tools/pull-planner") || (key=="tools" && path=="gacha-planner") ||
                (key=="apcodes" && path=="tools/pity-calculator"))
                return out+"</p></header>"+PullBudget();
            if (d.source->site->key=="azupuro" && d.source->page->path=="iv/") return out+"</p></header>"+VitalDesk();
            if (d.source->site->key=="ale" && d.source->page->path==station::Page) return out+"</p></header>"+StationDesk();
            int plan=web::routine::Index(d.source->site->key,d.source->page->path);
            if (plan>=0) return out+"</p></header>"+RoutineDesk(plan);
        }
        if (d.source && d.source->site->key=="hub") {
            int part=web::marks::Section(d.source->page->path);
            if (part>=0 || d.source->page->path=="ko/tools/elemental-marks/")
                return out+"</p></header>"+ElementDesk(part==4);
        }
        if (d.source && d.source->site->key=="dex")
            if (int kind=lab::Tool(d.source->page->path);kind>=0) {
                auto detail=f;detail.q.clear();detail.page=1;
                detail.edition=kind%3==2?"zh-TW":kind%3==1?"ja-JP":"en-US";
                AtlasView page(detail,data);
                return out+"</p></header>"+(kind<3?page.GrowthDesk():page.BreedingDesk());
            }
        if (d.source && d.source->site->key=="ldplayer")
            if (auto* article=rosters::Find(d.source->page->path))
                return out+"</p>"+TaiwanGuide(*article,record)+"</header>";
        if (d.source && !d.source->shelf && d.source->manual.first!=web::life::Count && LifeBook() && LifeBook()->Find(d.source->manual))
            return out+"</p>"+LifeDetails(d.source->manual,true)+"</header>"+
                (d.source->site->key=="nod" && d.source->guide?FieldTie(*d.source->guide)+GuideTables(*d.source):""s);
        if (d.source) if (auto* route=GuideTask(*d.source))
            return out+"</p></header>"+NativeTask(*route);
        out+="</p><h2>"+d.title+"</h2>";
        if (d.source && (d.source->guide || chapter || strikeLink)) {
            auto jump=AtlasUrl(tools,tools.book,tools.entry,true);
            auto topicName=Label(tools.book);
            if (strikeLink) {
                bool cycle=has("rotation-simulator");
                topicName=cycle?say("连招模拟","連招模擬","コンボ試算"):say("伤害试算","傷害試算","ダメージ試算");
                if (auto hash=jump.find('#');hash!=string::npos) jump.erase(hash);
                jump+=cycle?"#rotation":"#result";
            }
            out+="<nav class=atlas-links>"+Choice(jump,topicName+" →",false);
            if (tools.book=="hero" && tools.entry) out+=Develop({tools.entry,0,0});
            if (tools.book=="kibo" && tools.entry) out+=MapLinks("kibo",tools.entry);
            out+="</nav></header>";
            if (web::client::Known(d.source->site->key,d.source->page->path)) {
                auto v=toolbox::Initial(toolbox::devices);
                v[0]=web::client::Server(d.source->site->key);
                out+="<nav class=atlas-links>"+Choice(DraftURL("device",v,"device"),ClientTitle()+" →",false)+"</nav>";
            }
            if (d.source->site->key=="nod" && d.source->guide) out+=FieldTie(*d.source->guide);
            if (d.source->guide) out+=GuideTables(*d.source);
            if ((chapter && (tools.book!="blessing" || !d.source->guide)) || strikeLink) out+=AtlasView(tools,data).Content();
            else if (record && !record->fields.empty()) out+=NoteFields(*record,d.source);
            if (pulls) out+=PullBudget();
            return out+ReadingComparisons(*d.source);
        }
        if (d.source && d.source->shelf) out+=ShelfActions(*d.source);
        if (tools.book=="map" && !tools.survey.course.empty())
            out+="<nav class=atlas-links>"+Choice(KrTrip(tools.survey.course),
                say("打开这条路线","開啟這條路線","ルートを開く")+" →",false)+"</nav>";
        if (tools.book=="kibo" && tools.entry && d.source && d.source->site->key=="badagyeol")
            out+="<nav class=atlas-links>"+MapLinks("kibo",tools.entry)+"</nav>";
        if (d.source && d.source->material && record && !LocalMaterial(d.source->material).empty() &&
            record->title!=LocalMaterial(d.source->material)) out+="<p class=atlas-meta>"+Escape(record->title)+"</p>";
        if (tools.book=="hero" && tools.entry) {
            auto jump=Develop({tools.entry,0,0});
            if (!jump.empty()) out+="<nav class=atlas-links>"+jump+"</nav>";
        }
        if (record && !record->image.empty()) out+="<figure class=source-cover>"+Photo(record->image,d.source && d.source->shelf && d.source->shelf->key=="guide"?480:122)+"</figure>";
        if (d.source && d.source->shelf) {
            auto key=d.source->shelf->key;
            if (key=="orders") out+=OrderCompare(*d.source);
            if (key=="shops") out+="<p class=atlas-meta>"+
                say("国服商店购入参考。限购和刷新请以本服为准，标价为 0 的项目请核对兑换条件。",
                    "國服商店購入參考。限購和更新請以本服為準，標價為 0 的項目請核對兌換條件。",
                    "中国版の購入情報です。購入制限と更新はプレイ中のサーバーで、価格 0 の商品は交換条件をご確認ください。")+
                "</p><nav class=atlas-links>"+Choice(ToolAddress("sell"),say("另查收购行情","另查收購行情","買取相場を調べる")+" →",false)+"</nav>";
            if (key=="guide") out+=TutorialSteps(*d.source);
            if (key=="task" || key=="guide") out+="<small class=atlas-meta>"+
                say("目录按国服核对。流程和演示可能沿用早期版本，画面仅供参考。",
                    "目錄按國服核對。流程和演示可能沿用早期版本，畫面僅供參考。",
                    "中国版の目録です。手順と図解には旧版の内容が含まれる場合があります。")+"</small>";
        }
        if (has("ggameker.tw/app-game/azurpromilia-team")) out+=ReferenceTools("ggameker");
        else if (has("thegameswiki.com/azur-promilia/map")) out+=ReferenceTools("gameswiki");
        else if (record && !record->fields.empty()) {
            if (d.source->site->key=="hohzuki" && record->fields.front().first=="sheet")
                return out+LabGuide(*record)+"<nav class=atlas-links>"+Choice(SourceAddress("hohzuki"),say(
                    "更多日文专题","更多日文專題","ほかのテーマ")+" →",false)+"</nav></header>";
            if (d.source->site->key=="hohzuki" && record->fields.front().first=="squad")
                return out+TeamShelf()+"<nav class=atlas-links>"+Choice(ToolAddress("squad"),SquadName()+" →",false)+"</nav></header>";
            out+=KiboChoices(*d.source)+SheetContext(*d.source);
            auto events=EventList(*d.source);
            out+=events.empty()?NoteFields(*record,d.source):events;
            if (d.source->site->key=="handbook" && d.source->page->path.ends_with("tools/type-matchup/"))
                out+="<p class=atlas-meta>"+say("箭头指向被克制的属性，双向箭头表示互克。未列出的关系尚无资料。",
                    "箭頭指向被剋制的屬性，雙向箭頭表示互剋。未列出的關係尚無資料。",
                    "矢印は有利な相手を示し、両矢印は相互に有利です。未掲載の組合せは不明です。")+"</p>";
            if (d.source->site->key=="gamers")
                out+="<p class=atlas-meta>"+say("开服记录，当前是否可用请核对兑换码页。",
                    "開服記錄，現在是否可用請核對兌換碼頁。","リリース時の記録です。現在の利用状況はコード一覧で確認してください。")+"</p>";
        } else out+="<p>"+lead+"</p>";
        if (topic=="news" && d.source && d.source->site->key=="handbook") {
            auto path=string_view(d.source->page->path);
            auto groupKey=path.find('/');
            string locale;
            if (groupKey!=string::npos && groupKey<=5) locale=string(path.substr(0,groupKey+1));
            string home=string(d.source->site->origin)+locale;
            out+="<nav class=atlas-links>";
            if (d.url!=home+"events/") out+=Choice(ArticleURL(home+"events/"),say("活动日历","活動日曆","イベント日程")+" →",false);
            if (d.url!=home+"banners/") out+=Choice(ArticleURL(home+"banners/"),say("卡池排期","卡池排程","ガチャ日程")+" →",false);
            out+=Choice(NewsUrl(f)+"#view",say("官方资讯","官方資訊","公式情報")+" →",false);
            out+=Choice(Link("codes"),Label("codes")+" →",false);
            auto draws=TopicFilter(f,12);
            out+=Choice(Url(draws,"view"),SourceName(draws)+" →",false)+"</nav></header>";
            if (pulls || has("banner") || has("moonlit") || has("bladesheath")) out+=PullBudget();
            return out;
        }
        if (d.source && d.source->shelf && !tools.entry && tools.reference.empty() && !pulls) {
            // A generic first page (e.g. the Kibo directory under a controls
            // tutorial) is not a related entry. Show its actual section.
            auto key=d.source->shelf->key;
            out+="<nav class=atlas-links>";
            if (key=="orders") out+=Choice(ShelfURL("products"),say("查生产材料","查生產材料","製造素材を調べる")+" →",false);
            if (key=="guide") out+=Choice(Link("tutorial"),Label("tutorial")+" →",false);
            if (key=="levels") out+=Choice(ShelfURL("orders"),say("查各等级订单","查各等級訂單","レベル別注文")+" →",false);
            out+="</nav></header>";
            if (d.source->manual.first!=web::life::Count && LifeBook() && LifeBook()->Find(d.source->manual))
                out+=LifeDetails(d.source->manual,false);
            return out;
        }
        out+=Route(group)+"<nav class=atlas-links>";
        for (int source:{3,-5,12,13}) {
            if (pulls && source<12) continue;
            if (record && !record->fields.empty() && !pulls) {
                if (source<12 && group!=Training && !readings::One(topic,{"kibo","egg","factor","home","field"})) continue;
                if (source>=12 && !readings::One(topic,{"hero","anima","team","news"})) continue;
            }
            if (source==13 && tools.book=="hero") continue;
            auto report=TopicFilter(f,source);
            if (tools.book=="kibo" && tools.entry && source<12) report.species=tools.entry;
            if (tools.book=="egg" && tools.entry && source==-5) report.egg=tools.entry;
            if ((tools.book=="hero" || tools.book=="anima") && tools.entry && source>=12) {
                report.category=tools.book=="hero"?1:9;
                if (source==12 || tools.book=="anima") report.item=tools.entry;
            }
            out+=Choice(Url(report,"view"),SourceName(report)+" →",false);
        }
        out+="</nav></header>"+ArticlePlayer(say,d.url);
        if (d.source) out+=ReadingComparisons(*d.source);
        if (pulls) out+=PullBudget();
        auto target=AtlasUrl(tools,tools.book,tools.entry,true);
        auto page=AtlasView(tools,data);
        out+="<h3 class=source-caption>"+say("站内对照","站內對照","関連情報")+" · "+
             Choice(target,Label(tools.book)+" →",false)+"</h3>"+page.Content()+page.RelatedSources();
        out+="<section id=sources><h3>"+say("同主题资料","同主題資料","同じテーマの資料")+"</h3><nav class=atlas-links>";
        auto clean=f;
        clean.q.clear();
        const auto more=AtlasView(clean,data).Reading();
        std::size_t used=0;
        for (auto& post:more[group]) {
            if (post.link==d.url) continue;
            out+=Choice(ArticleURL(post.link),Escape(post.title),false);
            if (++used>=6) break;
        }
        return out+Choice(AtlasUrl(f,"guides"),Label("guides")+" →",false)+"</nav></section>";
    }
