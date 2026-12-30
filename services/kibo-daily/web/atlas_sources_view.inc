    string SourceEntry() const {
        auto dest=f;
        dest.book="sources";dest.entry=0;dest.page=1;
        dest.reference.clear();dest.collection.clear();dest.atlasPick=0;
        if (f.book!="all") dest.q.clear();
        auto text=say("按站点和原文语言查找","按站點和原文語言查詢","出典・原文の言語で探す");
        if (!dest.q.empty()) text=say("在各站查找","在各站查詢","資料室で検索")+"「"+Escape(dest.q)+"」";
        return "<div class=reading-invite>"+Choice(AtlasUrl(dest,"sources",0,true),
            Icon(Glyph::BookOpen)+Label("sources")+" · "+text+" →",false)+"</div>";
    }
    static string LanguageName(string_view key) {
        constexpr std::array names{"简中","繁中","日本語","English","한국어","Français","Español","Português","Indonesia","Tiếng Việt"};
        for (std::size_t i=0;i<std::size(readings::languages);++i)
            if (key==readings::languages[i]) return names[i];
        return {};
    }
    static string DayLabel(int day) {
        if (!day) return {};
        auto digits=to_string(day);
        return digits.substr(0,4)+"-"+digits.substr(4,2)+"-"+digits.substr(6,2);
    }
    string SourceTime(std::int64_t time) const {
        if (!time) return {};
        using namespace std::chrono;
        auto zone=f.region=="jp" ? 9 : f.region=="cn" ? 8 : 0;
        auto stamp=sys_seconds{seconds{time}}+hours{zone};
        auto day=floor<days>(stamp);
        auto minutes=duration_cast<std::chrono::minutes>(stamp-day).count();
        auto digits=[](std::int64_t n){return (n<10?"0"s:""s)+to_string(n);};
        return Day(day)+" "+digits(minutes/60)+":"+digits(minutes%60)+" UTC"+(zone?"+"+to_string(zone):""s);
    }
    string SourceFields() const {
        string out;
        if (!f.site.empty()) out+=Hidden("site",f.site);
        if (!f.topic.empty()) out+=Hidden("topic",f.topic);
        if (!f.original.empty()) out+=Hidden("original",f.original);
        return out;
    }
    string SourceAddress(string_view site={},string_view topic={},string_view original={},string_view question={}) const {
        auto next=f;
        next.book="sources";next.entry=0;next.page=1;next.atlasPick=0;
        next.reference.clear();next.collection.clear();
        next.site=site;next.topic=topic;next.original=original;next.q=question;
        auto url=AtlasUrl(next,"sources",0,true);
        url.replace(url.rfind('#'),string::npos,"#entries");
        return url;
    }
    string SourceFilters() const {
        string out="<form action=\"/atlas#entries\" method=get class=source-select>"+Hidden("book","sources")+
            Hidden("region",f.region)+ViewFields(f);
        if (!f.edition.empty()) out+=Hidden("edition",f.edition);
        if (f.language=="zh-CN" && (f.edition=="zh-TW" || f.edition=="ja-JP")) out+=Hidden("lang",f.language);
        if (f.period!=7) out+=Hidden("period",to_string(f.period));
        if (!f.day.empty()) out+=Hidden("day",f.day);
        if (!f.q.empty()) out+=Hidden("q",f.q);
        if (f.collection=="tables") out+=Hidden("list","tables");
        auto begin=[&](string_view param,const string& label) {
            out+="<label><span>"+label+"</span><select name="+string(param)+"><option value=\"\">"+
                say("全部","全部","すべて")+"</option>";
        };
        auto option=[&](string_view key,string_view text,string_view selected) {
            out+="<option value=\""+Escape(key)+"\""+(key==selected?" selected"s:""s)+">"+Escape(text)+"</option>";
        };
        begin("site",say("来源","來源","出典"));
        for (const auto& site:readings::sites) option(site.key,site.name,f.site);
        out+="</select></label>";
        begin("topic",say("主题","主題","テーマ"));
        for (const auto topic:readings::topics) option(topic,Label(topic),f.topic);
        out+="</select></label>";
        begin("original",say("原文语言","原文語言","原文の言語"));
        for (auto key:readings::languages) option(key,LanguageName(key),f.original);
        out+="</select></label><button type=submit>"+say("筛选","篩選","絞り込み")+"</button>";
        if (!f.site.empty() || !f.topic.empty() || !f.original.empty() || !f.q.empty())
            out+=Choice(SourceAddress(),say("重置","重設","リセット"),false);
        return out+"</form>";
    }
    string SourceScope(string_view key) const {
        if (key=="bwiki") return say("角色、装备、灵子与书籍","角色、裝備、靈子與書籍","キャラ・装備・アニマ・書籍");
        if (key=="owl") return say("奇波搭档、灵子与兑换码","奇波搭檔、靈子與兌換碼","キボ・アニマ・交換コード");
        if (key=="nod") return say("成就、因子与道具","成就、因子與道具","実績・因子・アイテム");
        if (key=="moligod") return say("源千代的 15 种配队","源千代的 15 種配隊","源千代の編成例 15 種");
        if (key=="gamsgo" || key=="apdb" || key=="game735" || key=="ldplayer" || key=="eog")
            return say("队伍与奇波搭配","隊伍與奇波搭配","編成とキボの組み合わせ");
        if (key=="gameswiki") return say("新芽山谷探索","新芽山谷探索","Sprout Valley 探索");
        if (key=="ggameker") return say("三人编队与替补","三人編隊與替補","3人編成と交代候補");
        if (key=="wikiru") return say("料理、农场研究与属性相性","料理、農場研究與屬性相性","料理・農園研究・属性相性");
        if (key=="archive") return say("国服图鉴、家园、关卡与教学","國服圖鑑、家園、關卡與教學","中国版図鑑・ホーム・戦闘・チュートリアル");
        if (key=="ali") return say("角色图鉴","角色圖鑑","キャラ図鑑");
        if (key=="ghzs" || key=="hohzuki")
            return say("奇波养成与资质","奇波養成與資質","キボの育成と個体値");
        if (key=="vgtip" || key=="oslink") return say("奇波收集","奇波收集","キボ収集");
        if (key=="gamers") return say("开服与家园入门","開服與家園入門","序盤とホームの基本");
        if (key=="gamer") return say("测试与开发资讯","測試與開發資訊","テストと開発のお知らせ");
        if (key=="azupuro") return say("地图与采集","地圖與採集","マップと採集");
        if (key=="huginn") return say("装备与输出循环","裝備與輸出循環","装備とローテーション");
        if (key=="ale") return say("材料、关卡与机制","材料、關卡與機制","素材・ステージ・検証");
        if (key=="piglife") return say("奖励、活动与角色","獎勵、活動與角色","報酬・イベント・キャラ");
        if (key=="azuwiki" || key=="handbook") return say("奇波、装备与灵子","奇波、裝備與靈子","キボ・装備・アニマ");
        if (key=="tools") return say("养成工具与队伍","養成工具與隊伍","育成ツールと編成");
        return say("图鉴与攻略","圖鑑與攻略","図鑑と攻略");
    }

    struct SiteTotals {
        std::size_t urls{},ready{},total{},waiting{},details{},parsed{},delayed{};
        std::int64_t checked{},changed{},retry{};
        bool offline{};
        unsigned references{};
        int added{},edited{},removed{};
    };
    SiteTotals SiteInfo(string_view key) const {
        SiteTotals info;
        for (std::size_t i=0;i<std::size(readings::feeds);++i) {
            const auto& feed=readings::feeds[i];
            if (!key.empty() && key!=feed.site) continue;
            auto& state=data.sources.parts[i];
            if (!readings::Primary(feed)) {
                ++info.details;
                if (state.edition) ++info.parsed;
                if (state.failures) {
                    ++info.delayed;
                    auto next=readings::Due(feed,state);
                    if (!info.retry || info.retry>next) info.retry=next;
                }
                continue;
            }
            ++info.total;
            if (!state.edition && data.matches && data.matches->sources.parts[i].edition) {
                info.offline=true;
                info.urls+=data.matches->counts[i];
                if (state.reference) ++info.references;
            }
            if (state.failures) {
                ++info.waiting;
                auto next=readings::Due(feed,state);
                if (!info.retry || info.retry>next) info.retry=next;
            }
            if (state.edition) {
                ++info.ready;
                info.urls+=data.matches?data.matches->counts[i]:state.edition->pages.size();
                info.checked=std::max(info.checked,state.checked);
                if (state.edition->changed>info.changed) {
                    info.changed=state.edition->changed;info.added=info.edited=info.removed=0;
                }
                if (state.edition->changed==info.changed) {
                    info.added+=state.edition->additions;
                    info.edited+=state.edition->revisions;
                    info.removed+=state.edition->removed;
                }
            }
        }
        return info;
    }
    string StatusLabel(const SiteTotals& info) const {
        if (info.references) return to_string(info.references)+say(" 栏沿用 12 月 30 日核验资料"," 欄沿用 12 月 30 日核驗資料"," 件は 12 月 30 日の確認値");
        if (info.offline) return say("显示 2026-12-29 核对的配队","顯示 2026-12-29 核對的配隊","2026-12-29 確認の編成例");
        if (!info.total) return say("专题收录 · 手动核对","專題收錄 · 手動核對","個別収録・手動確認");
        if (info.waiting) return info.ready ? say("沿用上次目录","沿用上次目錄","前回分を表示") :
            say("等待重试","等待重試","再取得待ち");
        if (!info.ready) return say("目录准备中","目錄準備中","準備中");
        if (info.total>info.ready) return to_string(info.ready)+" / "+to_string(info.total)+
            say(" 份目录"," 份目錄"," 件の目録");
        return say("目录已更新","目錄已更新","目録取得済み");
    }
    string Station(const readings::Site& site,const SiteTotals& info,bool featured) const {
        auto address=string(site.origin)+string(site.landing);
        auto home=SourceAddress(site.key);
        auto path=ArticleURL(address);
        if (featured && (info.ready || info.offline) && data.matches) {
            // A site home is not an article. Open its best matching actual
            // record and keep the current list filters for the return path.
            int best=-1;
            for (auto& entry:data.matches->links) {
                if (entry.site->key!=site.key || !entry.note || entry.note->fields.empty()) continue;
                if (!f.topic.empty() && entry.page->topic!=f.topic) continue;
                if (!f.original.empty() && entry.page->language!=f.original) continue;
                if (!f.q.empty() && !Match(entry.words) && (!entry.object || !Match(entry.object->search))) continue;
                auto score=(entry.page->language==readings::languages[lang]?4:0)+(entry.object?2:0)+(entry.note->image.empty()?0:1);
                if (score<=best) continue;
                best=score;
                path=ArticleURL(string(site.origin)+entry.page->path);
                if (best==7) break;
            }
            if (best<0) path=home;
        }
        if (!featured) return "<li>"+Choice(home,"<b>"+Escape(site.name)+"</b><small>"+SourceScope(site.key)+
            "</small>",false)+"<span>"+(info.ready?to_string(info.urls)+" "+say("条","條","件"):StatusLabel(info))+
            (info.waiting && info.ready?" · "+StatusLabel(info):""s)+"</span>"+"</li>";
        auto out="<div class=source-feature><div><h3>"+Escape(site.name)+"</h3><p>"+SourceScope(site.key)+
            "</p><p>"+Choice(path,say("站内查看","站內查看","ここで読む")+" →",false)+
            "</p></div><div class=source-history><b>"+StatusLabel(info)+"</b>";
        if (info.details) out+="<p>"+say("分项资料","分項資料","詳細資料")+" "+to_string(info.parsed)+" / "+to_string(info.details)+
            (info.delayed ? " · "+say("待重试","待重試","再確認予定")+" "+to_string(info.delayed):""s)+"</p>";
        if (info.checked) out+="<p>"+say("最近核对","最近核對","最終確認")+" "+SourceTime(info.checked)+"</p>";
        if (info.changed) out+="<p>"+say("目录变动","目錄變動","目録の変更")+" "+SourceTime(info.changed)+"</p>";
        if (info.added || info.edited || info.removed)
            out+="<p>"+say("新增","新增","追加")+" "+to_string(info.added)+" · "+say("更新","更新","更新")+
                " "+to_string(info.edited)+" · "+say("移出","移出","除外")+" "+to_string(info.removed)+"</p>";
        if (info.retry) out+="<p>"+say("下次重试","下次重試","再確認予定")+" "+SourceTime(info.retry)+"</p>";
        return out+"</div></div>";
    }
    string SourceDigest() const {
        std::size_t ready=0,scheduled=0;
        string entries;
        for (auto& site:readings::sites) {
            auto info=SiteInfo(site.key);
            if (info.total) ++scheduled;
            if (info.ready) ++ready;
            entries+=Station(site,info,false);
        }
        const auto totals=SiteInfo({});
        string count=to_string(std::size(readings::sites));
        string out="<section class=source-toc id=sources><div class=source-heading><h2>"+say("各地资料站","各地資料站","各地の資料室")+
            "</h2><span>"+say("已读目录","已讀目錄","目録取得済み")+" "+to_string(ready)+" / "+to_string(scheduled)+
            say(" 家"," 家"," サイト")+" · "+to_string(totals.urls)+say(" 条记录"," 筆記錄"," 件の記録")+"</span></div>";
        out+="<details><summary>"+say("浏览全部","瀏覽全部","サイト一覧")+" "+count+say(" 家来源"," 家來源"," 件")+
            "</summary><ul class=source-directory>"+entries+"</ul><p class=atlas-meta>"+
            say("各语言的目录、图鉴和表格记录分开计数。同一对象可合并查看。手动核对的专题不参与自动更新。",
                "各語言的目錄、圖鑑和表格記錄分開計數。同一對象可合併查看。手動核對的專題不參與自動更新。",
                "言語別の目録・図鑑・表の件数です。同じ対象の情報はまとめて表示します。手動確認の特集は自動更新対象外です。")+
            "</p></details></section>";
        if (const auto* selected=readings::Find(f.site)) out+=Station(*selected,SiteInfo(f.site),true);
        return out;
    }
    string Original(const readings::Link& link,bool languageOnly=false) const {
        auto label=LanguageName(link.page->language);
        if (!languageOnly) label=Escape(link.site->name)+" · "+label;
        return Credit(label);
    }
    string FactLabel(string_view key) const {
        if (key.ends_with(" · dps")) return Escape(key.substr(0,key.size()-3))+say("输出","輸出","火力");
        if (key.ends_with(" · break")) return Escape(key.substr(0,key.size()-5))+say("破韧","破韌","ブレイク");
        if (key.ends_with(" · support")) return Escape(key.substr(0,key.size()-7))+say("辅助","輔助","サポート");
        if (key=="dex") return say("图鉴序号","圖鑑序號","図鑑番号");
        if (key=="st") return say("阶段","階段","段階");
        if (key=="rar") return say("稀有度","稀有度","レア度");
        if (key=="type") return say("类别","類別","分類");
        if (key=="publication") return say("发布日期","發布日期","公開日");
        if (key=="signature") return say("对应角色","對應角色","対応キャラ");
        if (key=="role") return say("定位","定位","役割");
        if (key=="elements") return say("元素","元素","属性");
        if (key=="partners") return say("推荐搭档","推薦搭檔","おすすめキャラ");
        if (key=="tags") return say("属性与定位","屬性與定位","属性・役割");
        if (key=="guideStars") return say("攻略站星级","攻略站星級","攻略サイトの星評価");
        if (key=="stars") return say("星级","星級","レア度");
        if (key=="statFocus") return say("词条优先级","詞條優先順序","推奨ステータス");
        if (key=="gearSet") return say("推荐套装","建議套裝","推奨セット");
        if (key=="rankOpinion") return say("作者评级","作者評級","参考評価");
        if (key=="evolutionPath") return say("进化路线与消耗","進化路線與消耗","進化条件と必要素材");
        if (key=="workStart") return say("世界等级1·初始工种","世界等級1·初始工種","世界レベル1・初期作業値");
        if (key=="levelMultiplier") return say("技能倍率·1至12级","技能倍率·1到12級","スキル倍率・Lv.1→12");
        if (key=="mainEffect") return say("推荐主词条","建議主詞條","推奨主効果");
        if (key=="mainDps") return say("主力输出","主力輸出","メイン火力");
        if (key=="breaker") return say("破韧","破韌","ブレイカー");
        if (key=="assistance") return say("辅助人选","輔助人選","サポート候補");
        if (key=="reserve") return say("候选成员","候選成員","編成候補");
        if (key=="featuredUnit") return say("当期目标","當期目標","ピックアップ");
        if (key=="listedEnd") return say("原表截止时间","原表截止時間","掲載終了日時");
        if (key=="pityCap") return say("保底上限","保底上限","天井");
        if (key=="spawnLocations") return say("出现点位","出現點位","出現地点");
        if (key=="varieties") return say("奇波种类","奇波種類","キボの種類");
        if (key=="uniqueRegional") return say("区域限定种类","區域限定種類","地域固有種");
        if (key=="rerollTier") return say("初始抽取建议","首抽建議","リセマラ評価");
        if (key=="normalFactor") return say("普通·捕获倍率","普通·捕獲倍率","通常・捕獲倍率");
        if (key=="eliteFactor") return say("精英·捕获倍率","精英·捕獲倍率","エリート・捕獲倍率");
        if (key=="bossFactor") return say("首领·捕获倍率","首領·捕獲倍率","ボス・捕獲倍率");
        if (key=="poolRate") return say("基础概率","基礎機率","基本確率");
        if (key=="jpName") return say("日文名","日文名","日本語名");
        if (key=="setFour") return say("四件套效果","四件套效果","4セット効果");
        if (key=="rotationOrder") return say("上场顺序","上場順序","出場順");
        if (key=="skillOrder") return say("操作顺序","操作順序","スキルの順番");
        if (key=="ultOrder") return say("终结技就绪","終結技就緒","必殺技使用可");
        if (key=="noUltOrder") return say("终结技未就绪","終結技未就緒","必殺技使用不可");
        if (key=="fieldGuide") return say("栖息地记录","棲息地紀錄","生息地の記録");
        if (key=="stopOrder") return say("路线顺序","路線順序","巡回順");
        if (key=="planVersion") return say("养成表版本","養成表版本","育成表の版");
        if (key=="usedIn") return say("各角色全阶需求","各角色全階需求","全段階の必要数");
        if (key=="lineup") return say("队伍成员","隊伍成員","編成メンバー");
        if (key=="budget") return say("培养条件","培養條件","育成条件");
        if (key=="recommendedLevel") return say("推荐等级","推薦等級","推奨レベル");
        if (key=="unlockLevel") return say("解锁等级","解鎖等級","解放レベル");
        if (key=="regionName") return say("区域","區域","エリア");
        if (key=="enemies") return say("敌人","敵人","出現する敵");
        if (key=="skillCount") return say("技能数","技能數","スキル数");
        if (key=="foodEffects") return say("效果分类","效果分類","効果の種類");
        if (key=="factorScore") return say("因子评分","因子評分","因子スコア");
        if (key=="limits") return say("数量与条件","數量與條件","数量と条件");
        if (key=="alias") return say("其他名称","其他名稱","別名");
        if (key=="stageCost") return say("等级与消耗","等級與消耗","レベルと消費");
        if (key=="stageItems") return say("奖励与掉落","獎勵與掉落","報酬とドロップ");
        if (key=="regionHeroes") return say("相关角色","相關角色","関連キャラ");
        if (key=="eggReference") return say("原蛋与参考占比","原蛋與參考占比","入手元の卵と参考割合");
        if (key=="eventKind") return say("活动类型","活動類型","イベント");
        if (key=="mount") return say("骑乘","騎乘","騎乗");
        if (key=="schedule") return say("日程","日程","日程");
        if (key=="archiveVersion") return say("资料版本","資料版本","掲載版");
        if (key=="rarity") return say("稀有度","稀有度","レア度");
        if (key=="category") return say("类别","類別","分類");
        if (key=="combatRole") return say("实战定位","實戰定位","戦闘タイプ");
        if (key=="weapon") return say("武器","武器","武器");
        if (key=="faction") return say("阵营","陣營","所属");
        if (key=="race") return say("种族","種族","種族");
        if (key=="birthday") return say("生日","生日","誕生日");
        if (key=="availability") return say("获取类型","取得類型","入手区分");
        if (key=="release") return say("首次登场","首次登場","初登場");
        if (key=="releaseVersion") return say("首发版本","首發版本","登場バージョン");
        if (key=="skills") return say("技能","技能","スキル");
        if (key=="constellation") return say("星赐","星賜","星の祝福");
        if (key=="line") return say("系谱","系譜","系統");
        if (key=="height") return say("身高","身高","身長");
        if (key=="job") return say("家园工作","家園工作","ホーム作業");
        if (key=="loot") return say("掉落","掉落","ドロップ");
        if (key=="traits") return say("特性","特性","特性");
        if (key=="areaCount") return say("区域与点位数","區域與點位數","地域と地点数");
        if (key=="base") return say("初始属性","初始屬性","初期値");
        if (key=="set") return say("套装","套裝","セット");
        if (key=="levelLimit") return say("等级上限","等級上限","上限レベル");
        if (key=="profession") return say("职业","職業","職業");
        if (key=="affixes") return say("词条","詞條","追加効果");
        if (key=="dish") return say("料理用途","料理用途","料理の用途");
        if (key=="satiety") return say("奇波饱食度","奇波飽食度","キボ満腹度");
        if (key=="obtain") return say("获取途径","取得途徑","入手方法");
        if (key=="catalogId") return say("资料编号","資料編號","資料番号");
        if (key=="slot") return say("部位","部位","部位");
        if (key=="attribute") return say("属性","属性","属性");
        if (key=="growth") return say("成长阶段","成長階段","成長段階");
        if (key=="size") return say("体型","體型","サイズ");
        if (key=="grade") return say("品级","品級","グレード");
        if (key=="evolves") return say("下一形态","下一形態","次の進化");
        return Escape(key);
    }
    string SourceChip(const readings::Link& link,bool shortLabel=false) const {
        auto path=string(link.site->origin)+link.page->path;
        return Choice(ArticleURL(path),Original(link,shortLabel),false);
    }
    string Formation(const std::array<int,3>& people,string marker={}) const {
        auto dest=f;
        dest.book="tools";dest.reference.clear();dest.collection.clear();dest.q.clear();
        dest.page=1;dest.entry=dest.atlasPick=0;
        dest.plan={};dest.plan.mode="squad";dest.plan.values=toolbox::Initial(toolbox::squad);
        for (int i=0;i<3;++i) dest.plan.values[i*3]=people[i];
        dest.plan.calculated=true;
        return Choice(AtlasUrl(dest,"tools",0,true),say("试配","試配","編成へ")+marker+" →",false);
    }
    string CastOrder(string_view value) const {
        auto label=[&](string_view key) {
            if (key=="ult") return say("终结技","終結技","必殺技");
            if (key=="skill") return say("主动技能","主動技能","アクティブ");
            if (key=="heavy") return say("重击","重擊","重撃");
            if (key=="combo") return say("普攻接重击","普攻接重擊","通常から重撃");
            if (key=="hold") return say("长按攻击","長按攻擊","攻撃長押し");
            if (key=="skill2") return say("主动技能×2","主動技能×2","アクティブ×2");
            if (key=="hit") return say("攻击","攻擊","攻撃");
            if (key=="skills") return say("技能","技能","スキル");
            if (key=="lance") return say("投枪","投槍","投槍");
            if (key=="charged") return say("满蓄力重击","滿蓄力重擊","最大チャージ重撃");
            if (key=="basic5") return say("普攻×5","普攻×5","通常攻撃×5");
            if (key=="basic2") return say("普攻×2","普攻×2","通常攻撃×2");
            if (key=="shot12") return say("射击×12","射擊×12","射撃×12");
            if (key=="skillPlusUlt") return say("主动技能＋终结技","主動技能＋終結技","スキル＋必殺技");
            if (key=="heavyOrUlt") return say("重击或终结技","重擊或終結技","重撃か必殺技");
            if (key=="kiboMark") return say("奇波上印","奇波上印","キボで印を付与");
            if (key=="allKibo") return say("主动技能＋终结技＋奇波","主動技能＋終結技＋奇波","スキル＋必殺技＋キボ");
            if (key=="holdEnter") return say("入场长按攻击","入場長按攻擊","登場時に攻撃長押し");
            if (key=="swapCarry") return say("换主输出","換主輸出","メイン火力に交代");
            if (key=="fillFan") return say("长按攒满扇能","長按存滿扇能","長押しで扇ゲージを最大に");
            if (key=="skillOrHeavy") return say("主动技能和重击、顺序不限","主動技能和重擊、順序不限","スキルと重撃・順不同");
            if (key=="ult12") return say("开场或12发后开终结技","開場或12發後開終結技","開幕か12発後に必殺技");
            if (key=="emptyClip") return say("射空弹匣","射空彈匣","撃ち切る");
            if (key=="loopLance") return say("循环两次普攻接投枪","反覆兩次普攻接投槍","通常2回と投槍を反復");
            if (key=="breakUlt") return say("破甲时开终结技","破甲時開終結技","ブレイク時に必殺技");
            if (key=="charge4") return say("最多4次蓄力重击","最多4次蓄力重擊","チャージ重撃を最大4回");
            return string{};
        };
        string line;
        while (!value.empty()) {
            auto p=value.find('/');
            auto step=label(value.substr(0,p));
            if (step.empty()) return say("待校对","待核對","確認中");
            if (!line.empty()) line+="<span aria-hidden=true> → </span>";
            line+=step;
            if (p==value.npos) break;
            value.remove_prefix(p+1);
        }
        return line;
    }
    // Use the original labels on the publisher's page. A position in a
    // lineup additionally links to the selected edition of the hero.
    string PartyName(const readings::Object* hero,string_view fallback) const {
        if (!hero || hero->book!="hero") return Escape(fallback);
        auto title=hero->Name(lang);
        if (lang==1 && hero->name[1].empty() && !hero->name[0].empty()) return Escape(Ink(hero->name[0]));
        return Escape(title.empty()?fallback:title);
    }
    string FieldLinks(string_view value,string_view field,bool trialOnly=false) const {
        if (trialOnly && !data.matches) return {};
        const auto whole=value;
        if (readings::One(field,{"skillOrder","ultOrder","noUltOrder"})) return CastOrder(value);
        if (!data.matches) return Escape(value);
        auto& index=*data.matches;
        // Resolve roster names in their own namespace. Some hero names also
        // occur as items. A bare match across books would be ambiguous.
        auto scoped=[&](string_view kind,string_view key)->const readings::Object* {
            auto it=index.named.find({kind,key});
            return it==index.named.end()?nullptr:it->second;
        };
        bool people=field=="reserve" || field=="rotationOrder" || field=="usedIn" || field=="lineup" || field=="partners" || field=="signature" || field=="五星" || field=="四星" ||
            (value.find(" · ")!=string_view::npos && scoped("hero",value.substr(0,value.find(" · "))));
        std::array<int,3> team{};
        bool avatar=false;
        unsigned count=0,part=0;
        string out;
        while (!value.empty()) {
            string_view delimiter;
            auto end=string_view::npos;
            for (string_view sep:{" · ","→","、","＋"}) {
                auto where=value.find(sep);
                if (where<end) { end=where;delimiter=sep; }
            }
            auto word=value.substr(0,end);
            auto times=word.find("×");
            auto name=readings::Trim(word.substr(0,times));
            auto object=index.names.find(name);
            auto type=people || field=="关联角色"?"hero":field=="奇波" || field=="对应奇波" || field=="evolves"?"kibo":
                readings::One(field,{"提交材料","制作材料","击杀掉落","采集产物","牧场产物","升级奖励","等级奖励"})?"item":
                field=="loot" || field=="stageItems" || field.starts_with("突破 ") || field.starts_with("星賜 ")?
                "item":field=="eggReference"?"egg":"";
            auto* match=*type ? scoped(type,name) : object!=index.names.end()?object->second:nullptr;
            if (!match && field=="lineup") match=readings::OtherSpelling(index,whole,name);
            auto dest=match ? LocalTarget(*match) : ""s;
            if (dest.empty() && *type) {
                auto target=index.glossary.find({type,name});
                if (target!=index.glossary.end() && target->second) {
                    auto* article=target->second;
                    auto url=string(article->site->origin)+article->page->path;
                    if (to_string(ArticleNumber(url))!=f.reference) dest=ArticleURL(url);
                }
            }
            if (people && (name=="星临者" || name=="星臨者" || name=="Starborn")) {
                auto avatarName=PartyName(index.Get("hero",199001),name);
                out+=Choice(SearchFor("hero",avatarName),avatarName,false);
                if (times!=string_view::npos) out+=Escape(word.substr(times));
                if (count<3) { team[count++]=199001; avatar=true; }
            } else if (!dest.empty()) {
                out+=Choice(dest,people?PartyName(match,name):Escape(name),false);
                if (match && match->book=="hero" && count<3) team[count++]=match->id;
                if (times!=string_view::npos) out+=Escape(word.substr(times));
            } else {
                if (name=="星临者" || name=="星臨者") {
                    // Do not assume which of the two protagonists is in use.
                    out+=Choice(SearchFor("hero",string(name)),Escape(name),false);
                    if (times!=string_view::npos) out+=Escape(word.substr(times));
                } else out+=Escape(word);
            }
            ++part;
            if (end==string_view::npos) break;
            out+=delimiter=="→"?" → ":delimiter;
            value.remove_prefix(end+delimiter.size());
        }
        if (trialOnly) out.clear();
        if (field!="reserve" && field!="usedIn" && field!="alias" && count==3 && part==3 && team[0]!=team[1] && team[0]!=team[2] && team[1]!=team[2]) {
            out+="<span class=party-trial>"+Formation(team,avatar?" ♀":"");
            if (avatar) {
                for (int& n:team) if (n==199001) n=199002;
                out+=Formation(team," ♂");
            }
            out+="</span>";
        }
        return out;
    }
    string ReadingPeriod(const readings::Note& note,bool compact) const {
        std::int64_t start{},end{};
        for (const auto& [key,val]:note.fields) {
            if (key=="eventStart") start=readings::EventTime(val);
            else if (key=="eventEnd") end=readings::EventTime(val);
        }
        if (!start || end<=start) return {};
        using namespace std::chrono;
        const auto now=duration_cast<seconds>(system_clock::now().time_since_epoch()).count();
        string line;
        if (now>=end) line=say("已结束","已結束","終了");
        else {
            const bool running=now>=start;
            auto remaining=(running?end:start)-now;
            line=running?say("剩余 ","剩餘 ","残り "):say("距开始 ","距開始 ","開始まで ");
            if (remaining>=86400) line+=to_string(remaining/86400)+say(" 天 "," 天 "," 日 ");
            if (remaining>=3600) line+=to_string(remaining/3600%24)+say(" 小时"," 小時"," 時間");
            else line+=to_string((remaining+59)/60)+say(" 分钟"," 分鐘"," 分");
        }
        if (compact) return line+" · "+SourceTime(now<start?start:end);
        return Summary(say("活动时间","活動時間","開催時間"),Escape(line)+"<br>"+SourceTime(start)+"<br>— "+SourceTime(end));
    }
    string EventList(const readings::Link& entry) const {
        if (!data.matches || entry.site->key!="handbook" || !entry.page->path.ends_with("events/")) return {};
        string rows;
        for (const auto& [title,range]:entry.note->fields) {
            auto address=Escape(title),dates=Escape(range);
            for (const auto& link:data.matches->links) {
                if (link.site!=entry.site || !link.note || link.note->title!=title ||
                    !link.page->path.starts_with(entry.page->path) || link.page==entry.page) continue;
                address=Choice(ArticleURL(string(entry.site->origin)+link.page->path),address+"&nbsp;→",false);
                auto clock=ReadingPeriod(*link.note,true);
                if (!clock.empty()) {
                    auto sep=clock.find(" · ");
                    if (sep==string::npos) dates=Escape(clock);
                    else dates="<b>"+Escape(clock.substr(0,sep))+"</b><time>"+Escape(clock.substr(sep+4))+"</time>";
                }
                break;
            }
            rows+=Summary(address,dates);
        }
        return "<dl class=\"atlas-facts source-facts calendar-facts\">"+rows+"</dl>";
    }
    string NoteFields(const readings::Note& note,const readings::Link* source) const {
        if (note.fields.empty()) return {};
        string fields=ReadingPeriod(note,false);
        for (const auto& [key,value]:note.fields) {
            if (key=="eventStart" || key=="eventEnd") continue;
            if (source && source->object && !source->historical && data.matches) {
                auto& obj=*source->object;
                auto [field,display]=readings::NormalizeFact(obj,*source,key,value);
                auto* decision=data.matches->Decision(obj.book,obj.id,field);
                if (decision && readings::NumericFact(field,display) && decision->value!=display) {
                    fields+=Summary(FactLabel(field),Escape(decision->value)+"<small class=fact-result>"+
                        Agreement(decision->agreed,decision->families)+"</small>");
                    continue;
                }
            }
            fields+=Summary(FactLabel(key),FieldLinks(value,key));
        }
        return "<dl class=\"atlas-facts source-facts\">"+fields+"</dl>";
    }
    int ReadingPriority(string_view locale) const {
        if (locale==readings::languages[lang]) return 0;
        if (lang<2 && (locale=="zh" || locale=="tw")) return 1;
        if (locale=="en") return 2;
        if (locale=="ja") return 3;
        if (locale=="zh") return 4;
        return locale=="tw"?5:6;
    }
    const readings::Link* Preferred(const readings::Object& subject,string_view publisher) const {
        const readings::Link* best=nullptr;
        for (auto i:subject.articles) {
            auto& row=data.matches->links[i];
            if (row.site->key!=publisher || !row.note) continue;
            if (row.note->fields.empty()) continue;
            auto relevant=[&](const readings::Link& r) {
                auto g=FactEdition(r);
                return std::tuple(g.channel!=web::evidence::Channel::Test,g.region==f.region,
                    g.channel==web::evidence::Channel::Public,-ReadingPriority(r.page->language));
            };
            if (!best || relevant(row)>relevant(*best)) best=&row;
        }
        return best;
    }
#include "atlas_crosscheck.inc"
#include "atlas_lab_view.inc"
    string CommunityPreview(string_view book,int id) const {
        const auto* obj=data.matches ? data.matches->Get(book,id) : nullptr;
        if (!obj || obj->articles.empty()) return PendingRecord(book,id);
        auto* page=Preferred(*obj,"wiki");
        string photo;
        if (page && id==101006 && book=="hero") photo="<figure class=atlas-media>"+
            Photo("https://azurpromiliawiki.net/img/art/101006.webp",260)+"</figure>";
        auto title=page ? page->note->title : string(obj->Name(lang));
        auto out="<section class=\"atlas-focus community-preview\">"+photo+"<div><p class=atlas-meta>"+
            say("社区预览","社群預覽","コミュニティ先行情報")+" · #"+to_string(id)+"</p><h2>"+Escape(title)+"</h2><p>"+
            say("所选版本尚未核实该条目。下列资料来自社区，不代表已实装。",
                "所選版本尚未核實此條目。下列資料來自社群，不代表已實裝。",
                "選んだバージョンでは未確認です。コミュニティの情報で、実装を保証するものではありません。")+"</p>";
        if (page) out+=Original(*page)+NoteFields(*page->note,page);
        return out+"</div></section>";
    }
#include "atlas_fieldnotes_view.inc"
    string RelatedSources() const {
        int id=f.book=="reading"?readings::Number(f.reference):f.entry;
        if (!id) return {};
        auto related=PetLinks(f.book,id)+LifeRelations(f.book,id)+ReviewBacklinks(f.book,id);
        if (f.book=="hero" || f.book=="kibo") related+=CombinedTeams(nullptr,id);
        auto* target=data.matches?data.matches->Get(f.book,id):nullptr;
        if (!target) return related;
        related+=RateBacklinks(*target)+LabBacklinks(*target)+GuideBacklinks(*target);
        auto preset=readings::One(target->book,{"hero","anima","kibo"})?TeamShelf(nullptr,id):""s;
        if (target->articles.empty()) return preset+related;
        string items;
        std::map<string_view,std::vector<const readings::Link*>> bySite;
        for (auto index:target->articles) {
            auto& link=data.matches->links[index];
            bySite[link.site->key].push_back(&link);
        }
        for (const auto& [key,articles]:bySite) {
            auto site=articles.front()->site;
            items+="<li>"+Credit(Escape(site->name))+"<div>";
            for (bool preferred:{true,false})
                for (auto* article:articles) {
                    if ((article->page->language==readings::languages[lang])!=preferred) continue;
                    items+=(article->note || article->guide || !article->entryKey.empty()) ? SourceChip(*article,true) : Original(*article,true);
                }
            items+="</div></li>";
        }
        return preset+related+Comparison(*target)+"<details class=reading-elsewhere><summary>"+say("对照其他资料","對照其他資料","ほかの資料で確認")+
            " · "+to_string(bySite.size())+say(" 个来源"," 個來源"," サイト")+"</summary><ul>"+items+
            "</ul>"+Choice(SourceAddress({}, {}, {},to_string(id)),
                say("查看全部资料","查看所有資料","全ての資料を表示")+" →",false)+"</details>";
    }

    string ReadingComparisons(const readings::Link& origin) const {
        if (!data.matches || origin.object || !origin.note) return {};
        string links;
        for (auto& alt:data.matches->links) {
            if (&alt==&origin || alt.group!=origin.group || !alt.note) continue;
            auto target=ArticleURL(string(alt.site->origin)+alt.page->path);
            auto label=Escape(alt.note->title)+" · "+Escape(alt.site->name)+" "+LanguageName(alt.page->language);
            links+=Choice(target,label,false);
        }
        if (links.empty()) return {};
        return "<section class=reading-elsewhere><h3>"+say("同一条目的其他资料","同一條目的其他資料","同じ項目の関連資料")+
            "</h3><nav class=atlas-links>"+links+"</nav></section>";
    }
    string LocalTarget(const readings::Object& obj) const {
        if (obj.book=="kibo" && !atlas::Find(data.pets,obj.id,f.region)) return {};
        if (obj.book=="reading") return Link("reading",0,"guide",to_string(obj.id));
        return AtlasUrl(f,obj.book,obj.id);
    }
    string LocalMaterial(int id) const {
        if (!id || !data.matches) return {};
        auto it=data.matches->translated.find(id);
        if (it==data.matches->translated.end()) return {};
        if (lang==1 && it->second[1].empty()) return Ink(it->second[0]);
        return string(it->second[lang]);
    }
    string HistoryTitle() const {return say("旧版资料","舊版資料","旧版資料");}
    string TableBrowse() const {
        if (!data.matches || !data.matches->tablePages) return {};
        auto all=f;
        all.book="sources";all.collection.clear();all.reference.clear();all.within.clear();all.atlasPick=0;
        all.entry=0;all.page=1;
        auto tab=all;
        tab.collection="tables";
        const auto only=f.collection=="tables";
        auto route=[&](const Filter& next) {
            auto url=AtlasUrl(next,"sources",0,true);
            if (auto i=url.find('#');i!=string::npos) url.erase(i);
            return url+"#guide-tables";
        };
        auto url=route(only?all:tab);
        string label=only?say("查看全部资料","查看全部資料","すべての資料へ"):say("只看攻略速查表","只看攻略速查表","攻略データ表を見る");
        string tools="<div class=history-quick id=guide-tables>"+Choice(url,label+" →",false);
        if (only) {
            tools+="<small>"+say("可按角色、物品或装备名称反查。点表内的名称可打开图鉴。",
                "可按角色、物品或裝備名稱反查。點表內的名稱可開啟圖鑑。",
                "キャラ・アイテム・装備名から検索できます。表内の名前から図鑑を開けます。")+"</small>";
        } else {
            tools+="<small>"+say("配装、灵子、星祝、讨伐和工种","配裝、靈子、星祝、討伐和工種",
                "装備・アニマ・星祝・討伐・作業")+"</small>";
        }
        return tools+"</div>";
    }
    string HistoryQuick() const {
        if (!data.matches || !data.matches->archived) return {};
        string word=say("历史资料","歷史資料","旧データ");
        auto only=f.q==word;
        string title=only?say("返回全部资料","返回全部資料","すべての資料へ"):HistoryTitle();
        auto text=say("现版已收录的条目会自动替换测试版。其余旧记录仅供查找，不能证明现服已实装。",
            "現版已收錄的條目會自動取代測試版。其餘舊記錄僅供查找，無法證明目前已實裝。",
            "現行図鑑の項目を優先し、未収録の旧版資料は検索用に残しています。実装を示すものではありません。");
        auto url=only?SourceAddress():SourceAddress({},{},{},word);
        return "<div class=history-quick>"+Choice(url,title+" →",false)+"<small>"+text+"</small></div>";
    }
    string HistoricalHits() const {
        if (!data.matches || f.q.empty()) return {};
        auto needle=readings::SearchText(f.q);
        std::map<std::size_t,const readings::Link*> found;
        for (auto& row:data.matches->links) {
            if (!row.historical || !row.note || row.words.find(needle)==string::npos) continue;
            auto& previous=found[row.group];
            if (!previous || ReadingPriority(previous->page->language)>ReadingPriority(row.page->language)) previous=&row;
        }
        if (found.empty()) return {};
        string out="<section class=history-results><h3>"+HistoryTitle()+" · "+to_string(found.size())+"</h3><nav class=atlas-links>";
        int shown=0;
        for (auto& [_,row]:found) {
            if (shown++>=8) break;
            auto title=Escape(row->note->title)+" · "+GameLabel(FactEdition(*row));
            out+=Choice(ArticleURL(string(row->site->origin)+row->page->path),title,false);
        }
        if (found.size()>8) out+=Choice(SourceAddress({},{},{},f.q),say("查看全部","查看全部","すべて表示")+" →",false);
        return out+"</nav></section>";
    }
    string SourceTitle(const readings::Link& link) const {
        if (link.site->key=="ldplayer") if (auto* a=rosters::Find(link.page->path)) return RosterTitle(*a);
        if (link.manual.first!=web::life::Count && LifeBook() && LifeBook()->Find(link.manual))
            return Escape(LifeName(link.manual));
        auto material=LocalMaterial(link.material);
        if (!material.empty()) return Escape(material);
        if (auto* obj=link.object) {
            auto title=string(obj->Name(lang));
            if (lang==1 && obj->name[1].empty() && !obj->name[0].empty()) title=Ink(obj->name[0]);
            if (obj->book=="hero" && (obj->id==199001 || obj->id==199002))
                title+=obj->id==199001 ? " ♀" : " ♂";
            return Escape(title);
        }
        if (!link.chapterTitle.empty()) return Escape(link.chapterTitle);
        if (link.guide) return Escape(link.guide->title);
        if (auto* route=GuideTask(link)) return TaskHeading(route->first)+" · "+TaskHeading(route->second);
        if (link.note) return Escape(link.note->title);
        string_view unused;
        auto subject=readings::Subject(*link.site,link.page->path,unused);
        auto leaf=subject.substr(subject.rfind('/')+1);
        if (readings::Number(leaf)) return Label(link.page->topic)+" #"+string(leaf);
        auto title=readings::Unescape(leaf);
        std::replace(title.begin(),title.end(),'-',' ');
        std::replace(title.begin(),title.end(),'_',' ');
        if (!title.empty() && title.front()>='a' && title.front()<='z') title.front()=char(title.front()-'a'+'A');
        return Escape(title);
    }
    struct ResultGroup {
        const readings::Link* first{};
        unsigned count{};
        std::size_t next{};
    };
#include "atlas_shelf_view.inc"
    string SourceResults() const {
        if (!data.matches || data.matches->links.empty()) return "<p class=atlas-meta>"+
            say("正在更新目录，可以先查看图鉴与攻略。","正在更新目錄，可以先查看圖鑑與攻略。",
                "目録を更新中です。図鑑や攻略もご覧ください。")+"</p>";
        const auto& index=*data.matches;
        const auto phrase=readings::SearchText(f.q);
        auto wanted=readings::languages[lang];
        std::vector<ResultGroup> results(index.groups);
        std::vector<std::size_t> ordered;
        std::map<string_view,bool> publisherMatches,topicMatches;
        for (auto& site:readings::sites)
            publisherMatches[site.key]=Match(site.name) || Match(site.key) || Match(site.origin) || Match(SourceScope(site.key));
        for (auto topic:readings::topics) topicMatches[topic]=Match(topic) || Match(Label(topic));
        auto fits=[&](const readings::Link& row) {
            auto& site=*row.site;
            auto& page=*row.page;
            if (!f.site.empty() && f.site!=site.key) return false;
            if (f.collection=="tables") {if (!row.guide) return false;}
            else if (!f.collection.empty() && (!row.shelf || (f.collection!=row.shelf->key && f.collection!=row.shelf->parent))) return false;
            if (!f.topic.empty() && f.topic!=page.topic) return false;
            if (!f.original.empty() && f.original!=page.language) return false;
            return phrase.empty() || publisherMatches[site.key] || topicMatches[page.topic] ||
                row.words.find(phrase)!=string::npos || (row.object && row.object->search.find(phrase)!=string::npos);
        };
        std::size_t urls=0;
        for (const auto& link:index.links) {
            if (!fits(link)) continue;
            auto& group=results[link.group];
            if (!group.first) {
                ordered.push_back(link.group);
                group.first=&link;
            } else if (link.page->language==wanted && group.first->page->language!=wanted) group.first=&link;
            else if (link.guide && group.first->guide && ReadingPriority(link.page->language)<ReadingPriority(group.first->page->language))
                group.first=&link;
            ++group.count;
            ++urls;
        }
        if (ordered.empty()) {
            string found;
            for (auto& site:readings::sites) if ((f.site.empty() || f.site==site.key) &&
                    !readings::HasFeed(site.key) && publisherMatches[site.key])
                found+=Station(site,SiteInfo(site.key),false);
            if (!found.empty()) return f.site.empty()?"<ul class=source-directory>"+found+"</ul>":""s;
            return "<p class=source-empty>"+say("这组条件没有匹配的目录条目。","這組條件沒有相符的目錄項目。",
                "該当する目録項目はありません。")+" "+Choice(SourceAddress(),say("查看全部","查看全部","すべて表示"),false)+"</p>";
        }
        // Show the selected original language first, then unmatched originals.
        // Prefer exact object hits over incidental matches in dates and slugs.
        auto rank=[&](std::size_t i) {
            auto& row=*results[i].first;
            if (!phrase.empty()) {
                if (row.guide && phrase==readings::SearchText(row.guide->title)) return 0;
                if (row.note && phrase==readings::SearchText(row.note->title)) return 0;
                if (row.object && (readings::Number(phrase)==row.object->id ||
                    std::any_of(row.object->name.begin(),row.object->name.end(),
                        [&](const auto& word){return phrase==readings::SearchText(word);}))) return 0;
            }
            int offset=row.page->language==wanted ? 1 : 6;
            if (row.guide || !row.entryKey.empty()) return offset;
            if (!f.site.empty() || !f.topic.empty() || !phrase.empty()) {
                string_view original;
                auto path=readings::Subject(*row.site,row.page->path,original);
                if (path.find('/')==string_view::npos && !row.object && !row.note) return offset+4;
                if (row.note || row.object) return offset;
                return offset+1;
            }
            if (row.note && !row.object && (row.words.starts_with("guides ") || row.page->topic=="guides" ||
                row.page->topic=="news")) return offset;
            return offset+(row.object ? 3 : row.note ? 1 : row.page->topic=="guides" ? 2 : 4);
        };
        std::vector<unsigned char> ranks(results.size());
        for (auto group:ordered) ranks[group]=static_cast<unsigned char>(rank(group));
        std::stable_sort(ordered.begin(),ordered.end(),[&](auto a,auto b){return ranks[a]<ranks[b];});
        constexpr std::size_t batch=24;
        auto pages=(ordered.size()+batch-1)/batch;
        auto page=std::clamp<std::size_t>(f.page,1,pages);
        auto first=(page-1)*batch,last=std::min(page*batch,ordered.size());
        std::vector<string> other(last-first);
        for (auto i=first;i<last;++i) results[ordered[i]].next=i-first+1;
        for (const auto& link:index.links) {
            auto& group=results[link.group];
            if (group.next && group.first!=&link && fits(link)) other[group.next-1]+=SourceChip(link);
        }
        string out="<div class=source-count><b>"+to_string(ordered.size())+say(" 组资料"," 組資料"," 項目")+"</b> · "+
            to_string(urls)+say(" 条记录"," 筆記錄"," 件の記録")+"<span>"+say("按对象合并 · 日期来自原站目录",
            "依對象合併 · 日期來自原站目錄","同一対象を集約 · 日付は各サイトの目録より")+"</span></div><ol class=source-rows>";
        for (auto i=first;i<last;++i) {
            auto& group=results[ordered[i]];
            auto& row=*group.first;
            auto topic=row.page->topic;
            auto title=SourceTitle(row);
            auto detail=row.object ? LocalTarget(*row.object) : ""s;
            auto source=string(row.site->origin)+row.page->path;
            string media;
            if (row.note && !row.note->image.empty()) media=Photo(row.note->image,52);
            else if (row.object && row.object->book=="kibo" && !detail.empty()) media=Portrait(f,row.object->id,48,true);
            out+="<li><div class=source-kicker>"+Choice(SourceAddress(f.site,topic,f.original,f.q),Label(topic),false);
            if (row.shelf && ShelfTitle(*row.shelf)!=Label(topic)) out+="<span class=shelf-subject>"+Choice(ShelfURL(row.shelf->key),ShelfTitle(*row.shelf),false)+"</span>";
            if (row.historical)
                out+="<span class=historical-note>"+HistoryTitle()+" · "+GameLabel(FactEdition(row))+"</span>";
            if (row.guide) out+="<span class=field-count>"+to_string(row.guide->Rows())+say(" 行速查"," 列速查"," 行の表")+"</span>";
            if (row.page->day) out+="<time>"+DayLabel(row.page->day)+"</time>";
            out+="</div><div class=source-body>"+media+"<div><strong>"+
                Choice(detail.empty() || row.guide || !row.entryKey.empty() || (row.note && !row.note->fields.empty())?ArticleURL(source):detail,title,false)+"</strong><div class=source-by>";
            if (!detail.empty()) out+=Choice(detail,Label(row.object->book)+" #"+to_string(row.object->id),false);
            out+=ShelfSummary(row)+SourceChip(row)+
                "</div></div></div>";
            if (group.count>1) out+="<details><summary>"+say("另","另","ほか ")+to_string(group.count-1)+
                say(" 份资料"," 份資料"," 件")+"</summary><div class=source-more>"+other[i-first]+"</div></details>";
            out+="</li>";
        }
        out+="</ol>";
        if (pages>1) out+=Pager("sources",page,pages);
        return out;
    }
#include "atlas_document.inc"
    string SourceRoom() const {
        if (!f.reference.empty()) return DocumentPage();
        const bool tables=f.collection=="tables";
        return "<div class=reading-room>"+(tables?""s:SourceDigest())+SourceFilters()+
            (tables || f.collection.empty()?TableBrowse():""s)+(tables?""s:ShelfNavigation())+
            (f.collection.empty()?HistoryQuick():""s)+SourceResults()+"</div>";
    }
