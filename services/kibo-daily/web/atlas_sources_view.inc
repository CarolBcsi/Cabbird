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
        if (key=="bwiki") return say("中文维基与料理","中文維基與料理","中国語Wikiと料理");
        if (key=="archive") return say("成就档案","成就檔案","実績資料");
        if (key=="owl") return Label("codes");
        if (key=="nod") return say("成就、因子与道具","成就、因子與道具","実績・因子・アイテム");
        if (key=="moligod") return say("源千代的 15 种配队","源千代的 15 種配隊","源千代の編成例 15 種");
        if (key=="gamsgo" || key=="apdb" || key=="game735" || key=="ldplayer" || key=="eog")
            return say("队伍与奇波搭配","隊伍與奇波搭配","編成とキボの組み合わせ");
        if (key=="gameswiki") return say("开服活动","開服活動","リリースイベント");
        if (key=="ali") return say("角色图鉴","角色圖鑑","キャラ図鑑");
        if (key=="d3" || key=="ghzs" || key=="ggameker" || key=="hohzuki")
            return say("奇波养成与资质","奇波養成與資質","キボの育成と個体値");
        if (key=="vgtip" || key=="oslink") return say("奇波收集","奇波收集","キボ収集");
        if (key=="gamers") return say("开服与家园入门","開服與家園入門","序盤とホームの基本");
        if (key=="gamer") return say("测试与开发资讯","測試與開發資訊","テストと開発のお知らせ");
        if (key=="gamege" || key=="azupuro") return say("地图与采集","地圖與採集","マップと採集");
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
        int added{},edited{},removed{};
    };
    SiteTotals SiteInfo(string_view key) const {
        SiteTotals info;
        for (std::size_t i=0;i<std::size(readings::feeds);++i) {
            const auto& feed=readings::feeds[i];
            if (!key.empty() && key!=feed.site) continue;
            auto& state=data.sources.parts[i];
            if (feed.kind!=readings::Kind::Map) {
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
            if (state.failures) {
                ++info.waiting;
                auto next=readings::Due(feed,state);
                if (!info.retry || info.retry>next) info.retry=next;
            }
            if (state.edition) {
                ++info.ready;
                info.urls+=state.edition->pages.size();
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
        if (!info.total) return say("原站入口","原站入口","原文へ");
        if (info.waiting) return info.ready ? say("沿用上次目录","沿用上次目錄","前回分を表示") :
            say("等待重试","等待重試","再取得待ち");
        if (!info.ready) return say("目录准备中","目錄準備中","準備中");
        if (info.total>info.ready) return to_string(info.ready)+" / "+to_string(info.total)+
            say(" 份目录"," 份目錄"," 件の目録");
        return say("目录已更新","目錄已更新","目録取得済み");
    }
    string Station(const readings::Site& site,const SiteTotals& info,bool featured) const {
        auto address=string(site.origin)+string(site.landing);
        const auto external=Outbound(address,
            say("访问原站","前往原站","サイトへ")+" ↗");
        auto home=SourceAddress(site.key);
        if (!featured) return "<li>"+Choice(home,"<b>"+Escape(site.name)+"</b><small>"+SourceScope(site.key)+
            "</small>",false)+"<span>"+(info.ready?to_string(info.urls)+" "+say("页","頁","件"):StatusLabel(info))+
            (info.waiting && info.ready?" · "+StatusLabel(info):""s)+"</span>"+external+"</li>";
        auto out="<div class=source-feature><div><h3>"+Escape(site.name)+"</h3><p>"+SourceScope(site.key)+
            "</p><p>"+Choice(ArticleURL(address),say("站内查看","站內查看","ここで読む")+" →",false)+
            " · "+external+"</p></div><div class=source-history><b>"+StatusLabel(info)+"</b>";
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
            say(" 家"," 家"," サイト")+" · "+to_string(totals.urls)+say(" 个网址"," 個網址"," URL")+"</span></div>";
        out+="<details><summary>"+say("浏览全部","瀏覽全部","サイト一覧")+" "+count+say(" 家来源"," 家來源"," 件")+
            "</summary><ul class=source-directory>"+entries+"</ul><p class=atlas-meta>"+
            say("以公开目录为准，跨语言网址分别计数。原站入口只提供导读，暂未同步目录。",
                "以公開目錄為準，跨語言網址分別計數。原站入口只提供導讀，暫未同步目錄。",
                "公開サイトマップの言語別URL数です。「原文へ」は目録の自動取得対象外です。")+
            "</p></details></section>";
        if (const auto* selected=readings::Find(f.site)) out+=Station(*selected,SiteInfo(f.site),true);
        return out;
    }
    string Original(const readings::Link& link,bool languageOnly=false) const {
        auto label=LanguageName(link.page->language);
        if (!languageOnly) label=Escape(link.site->name)+" · "+label;
        return Outbound(string(link.site->origin)+link.page->path,label+" ↗","reading-original");
    }
    string FactLabel(string_view key) const {
        if (key=="dex") return say("图鉴序号","圖鑑序號","図鑑番号");
        if (key=="st") return say("阶段","階段","段階");
        if (key=="rar") return say("稀有度","稀有度","レア度");
        if (key=="type") return say("类别","類別","分類");
        if (key=="tags") return say("属性与定位","屬性與定位","属性・役割");
        if (key=="stars") return say("星级","星級","レア度");
        return Escape(key);
    }
    string NoteFields(const readings::Note& note) const {
        if (note.fields.empty()) return {};
        string fields;
        for (const auto& [key,value]:note.fields) fields+=Summary(FactLabel(key),Escape(value));
        return "<dl class=\"atlas-facts source-facts\">"+fields+"</dl>";
    }
    const readings::Link* Preferred(const readings::Object& subject,string_view publisher) const {
        const readings::Link* best=nullptr;
        for (auto i:subject.articles) {
            auto& row=data.matches->links[i];
            if (row.site->key!=publisher || !row.note) continue;
            if (row.page->language==readings::languages[lang]) return &row;
            if (!best || row.page->language=="en" || (lang<2 && row.page->language=="zh")) best=&row;
        }
        return best;
    }
    string Comparison(const readings::Object& subject) const {
        if (subject.book!="kibo") return {};
        string content;
        for (auto site:{"hub","dex"}) {
            auto* row=Preferred(subject,site);
            if (!row || row->note->fields.empty()) continue;
            content+="<section><h4>"+Escape(row->note->title)+"</h4>"+Original(*row)+NoteFields(*row->note)+"</section>";
        }
        if (content.empty()) return {};
        return "<section class=reading-compare><h3>"+say("战斗、家园与骑乘","戰鬥、家園與騎乘","戦闘・ホーム・騎乗")+
            "</h3><div>"+content+"</div><nav class=atlas-links>"+
            RelatedPlans(subject.id)+Locate("kibo",subject.id)+"</nav></section>";
    }
    string CommunityPreview(string_view book,int id) const {
        const auto* obj=data.matches ? data.matches->Get(book,id) : nullptr;
        if (!obj || obj->articles.empty()) return Empty();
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
        if (page) out+=Original(*page)+NoteFields(*page->note);
        return out+"</div></section>";
    }
    string RelatedSources() const {
        int id=f.book=="reading"?readings::Number(f.reference):f.entry;
        if (!id || !data.matches) return {};
        auto* target=data.matches->Get(f.book,id);
        if (!target || target->articles.empty()) return {};
        string items;
        std::map<string_view,std::vector<const readings::Link*>> bySite;
        for (auto index:target->articles) {
            auto& link=data.matches->links[index];
            bySite[link.site->key].push_back(&link);
        }
        for (const auto& [key,articles]:bySite) {
            auto site=articles.front()->site;
            items+="<li>"+Choice(SourceAddress(key),Escape(site->name),false)+"<div>";
            for (bool preferred:{true,false})
                for (auto* article:articles) {
                    if ((article->page->language==readings::languages[lang])!=preferred) continue;
                    items+=Original(*article,true);
                }
            items+="</div></li>";
        }
        return Comparison(*target)+"<details class=reading-elsewhere><summary>"+say("对照其他资料","對照其他資料","ほかの資料で確認")+
            " · "+to_string(bySite.size())+say(" 个来源"," 個來源"," サイト")+"</summary><ul>"+items+
            "</ul>"+Choice(SourceAddress({}, {}, {},to_string(id)),
                say("查看全部原文","查看所有原文","すべての原文")+" →",false)+"</details>";
    }

    string LocalTarget(const readings::Object& obj) const {
        if (obj.book=="kibo" && !atlas::Find(data.pets,obj.id,f.region)) return {};
        if (obj.book=="reading") return Link("reading",0,"guide",to_string(obj.id));
        return AtlasUrl(f,obj.book,obj.id);
    }
    string SourceTitle(const readings::Link& link) const {
        if (auto* obj=link.object) {
            auto title=string(obj->Name(lang));
            if (lang==1 && obj->name[1].empty() && !obj->name[0].empty()) title=Ink(obj->name[0]);
            if (obj->book=="hero" && (obj->id==199001 || obj->id==199002))
                title+=obj->id==199001 ? " ♀" : " ♂";
            return Escape(title);
        }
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
    string SourceResults() const {
        if (!data.matches || data.matches->links.empty()) return "<p class=atlas-meta>"+
            say("正在检查公开目录，可先从上方进入原站。","正在檢查公開目錄，可先從上方前往原站。",
                "公開目録を確認中です。上の一覧から原文を開けます。")+"</p>";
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
            if (row.object && !phrase.empty() && (readings::Number(phrase)==row.object->id ||
                phrase==readings::SearchText(row.object->Name(lang)))) return 0;
            int offset=row.page->language==wanted ? 1 : 6;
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
            if (group.next && group.first!=&link && fits(link)) other[group.next-1]+=Original(link);
        }
        string out="<div class=source-count><b>"+to_string(ordered.size())+say(" 组资料"," 組資料"," 項目")+"</b> · "+
            to_string(urls)+say(" 个网址"," 個網址"," URL")+"<span>"+say("按对象合并 · 日期来自原站目录",
            "依對象合併 · 日期來自原站目錄","同一対象を集約 · 日付は各サイトの目録より")+"</span></div><ol class=source-rows>";
        for (auto i=first;i<last;++i) {
            auto& group=results[ordered[i]];
            auto& row=*group.first;
            auto topic=row.page->topic;
            auto title=SourceTitle(row);
            auto detail=row.object ? LocalTarget(*row.object) : ""s;
            auto source=string(row.site->origin)+row.page->path;
            string media;
            if (row.object && row.object->book=="kibo" && !detail.empty()) media=Portrait(f,row.object->id,48,true);
            out+="<li><div class=source-kicker>"+Choice(SourceAddress(f.site,topic,f.original,f.q),Label(topic),false);
            if (row.page->day) out+="<time>"+DayLabel(row.page->day)+"</time>";
            out+="</div><div class=source-body>"+media+"<div><strong>"+
                Choice(detail.empty()?ArticleURL(source):detail,title,false)+"</strong><div class=source-by>";
            if (!detail.empty()) out+=Choice(detail,Label(row.object->book)+" #"+to_string(row.object->id),false);
            out+=Choice(detail.empty()?ArticleURL(source):detail,Escape(row.site->name)+" · "+
                LanguageName(row.page->language),false)+Outbound(source,say("原文","原文","原文")+" ↗","reading-original")+
                "</div></div></div>";
            if (group.count>1) out+="<details><summary>"+say("另","另","ほか ")+to_string(group.count-1)+
                say(" 个链接"," 個連結"," 件")+"</summary><div class=source-more>"+other[i-first]+"</div></details>";
            out+="</li>";
        }
        out+="</ol>";
        if (pages>1) out+=Pager("sources",page,pages);
        return out;
    }
#include "atlas_document.inc"
    string SourceRoom() const {
        if (!f.reference.empty()) return DocumentPage();
        return "<div class=reading-room>"+SourceDigest()+SourceFilters()+SourceResults()+"</div>";
    }
