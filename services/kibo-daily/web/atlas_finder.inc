
    string LookupButton() const {
        return "<button type=button class=find-more popovertarget=atlas-finder>"+Icon(Glyph::Compass)+
               say("跨类查找","跨類查詢","横断検索")+"</button>";
    }
    string IdeaList() const {
        string out="<datalist id=atlas-ideas>";
        std::set<string> used;
        auto option=[&](const string& title,string_view book) {
            if (title.empty() || title.size()>80 || title.starts_with('#') || !used.insert(title).second) return;
            out+="<option value=\""+Escape(title)+"\">"+Label(book)+"</option>";
        };
        for (auto id:{500002,500003,500004,500313,500023}) option(PetTitle(id),"kibo");
        for (const auto& hero:web::heroes::List(data.heroes,false,language,{},f.region))
            if (hero.id!=199001 && hero.id!=199002) option(hero.name,"hero");
        auto include=[&](library::Kind k) {
            if (auto p=Sheet(Primary(k))[k]) {
                int count{};
                for (const auto& [id,row]:p->rows) {
                    if (++count>6) break;
                    option(TitleFor(k,id,row),library::paths[k]);
                }
            }
        };
        include(library::Egg);include(library::Talent);
        for (std::size_t i=0;i<journey::Count;++i)
            if (auto& p=data.journey.shelf[i];p && journey::Available(i,language))
                for (std::size_t j=0;j<std::min<std::size_t>(3,p->rows.size());++j)
                    option(ArticleName(i,p->rows[j]),journey::sources[i].book);
        return out+"</datalist>";
    }
    string Finder() const {
        string label=say("搜索全部图鉴","搜尋全部圖鑑","図鑑をまとめて検索");
        string out="<section popover=auto class=atlas-finder id=atlas-finder aria-label=\""+label+
            "\"><header><input id=finder-height type=checkbox aria-label=\""+
            say("展开查找面板","展開查找面板","検索パネルを広げる")+
            "\"><label for=finder-height><span>"+say("展开","展開","拡大")+"</span><span>"+
            say("收起","收起","縮小")+"</span></label><h2>"+label+
            "</h2><button type=button popovertarget=atlas-finder popovertargetaction=hide aria-label=\""+
            say("关闭","關閉","閉じる")+"\">×</button></header><form class=finder-entry method=get action=\"/atlas#entries\">"+
            Hidden("book","all")+Hidden("region",f.region)+ViewFields(f);
        if (!f.edition.empty()) out+=Hidden("edition",f.edition);
        out+="<input autofocus name=q type=search list=atlas-ideas autocomplete=off enterkeyhint=search maxlength=80 placeholder=\""+
            say("名称或编号","名稱或編號","名前か番号")+
            "\" title=\""+say("名称、技能、地点或编号","名稱、技能、地點或編號","名前・スキル・地名・番号")+
            "\" aria-label=\""+label+"\" value=\""+Escape(f.q)+"\"><button type=submit>"+
            say("查找","查詢","検索")+"</button></form><p>"+say("常用入口","常用入口","ショートカット")+
            "</p><nav class=finder-grid>";
        for (auto [topic,glyph]:{std::pair{"kibo",Glyph::PawPrint},{"hero",Glyph::Sparkles},{"tools",Glyph::Menu},
            {"map",Glyph::Compass},{"field",Glyph::MapPin},{"egg",Glyph::Egg},
            {"anima",Glyph::Gem},{"item",Glyph::Archive},{"gear",Glyph::Sparkles},
            {"factor",Glyph::PawPrint},{"talent",Glyph::PawPrint},{"life",Glyph::BookOpen},
            {"achieve",Glyph::Gem},{"guides",Glyph::BookOpen},{"codes",Glyph::Sparkles},
            {"team",Glyph::Radio},{"build",Glyph::Sparkles},{"home",Glyph::House},
            {"stage",Glyph::Compass},{"study",Glyph::Sparkles},{"work",Glyph::PawPrint},{"farm",Glyph::House},
            {"food",Glyph::Egg},{"trade",Glyph::Archive},{"tutorial",Glyph::BookOpen},{"enemy",Glyph::Compass},{"vehicle",Glyph::MapPin},
            {"blessing",Glyph::Sparkles},{"ranch",Glyph::PawPrint},{"reading",Glyph::BookOpen}})
            out+=Choice(AtlasUrl(f,topic),Icon(glyph)+(string_view(topic)=="field" ?
                say("位置一览","位置一覽","場所一覧") : Label(topic)),false);
        out+="</nav><p>"+say("查位置与进化","查位置與進化","場所と進化を調べる")+"</p><nav class=atlas-path>";
        for (int id:{500002,500023,500313})
            if (atlas::Find(data.pets,id,f.region)) out+=PetAnchor(id);
        return out+"</nav></section>";
    }
    string EditionNote() const {
        if (f.book=="codes" || f.book=="guides" || f.book=="sources") return {};
        string note;
        if (lang==1) note="採用繁中攻略原名，缺少的欄位由簡體資料轉寫，用詞可能不同。";
        if (f.book!="field" && (f.region=="global" || (lang<2 && f.region=="jp") || (lang==2 && f.region=="cn")))
            note+=say("当前服区统计不变。其他版本的养成资料仅供对照。",
                      "目前伺服器統計不變，其他版本的培養資料僅供比對。",
                      "集計は選択したサーバーのままです。他の版の育成値は参考情報です。");
        if (note.empty()) return {};
        return "<details class=edition-note><summary>"+Realm(f)+" · "+
            (lang==3?"EN":lang==2?"日本語":lang==1?"繁中":"简中")+" · "+
            say("资料差异","資料差異","版による違い")+"</summary><p>"+note+"</p></details>";
    }
    string TryOthers() const {
        auto next=f;
        next.book="all";next.entry=next.atlasPick=0;
        next.page=1;next.collection.clear();next.reference.clear();
        string out;
        if (!f.q.empty() && f.book!="all")
            out=Choice(AtlasUrl(next,"all",0,true),"→ "+say("在全部图鉴里查找","搜尋全部圖鑑","図鑑全体で探す")+
                       "「"+Escape(f.q)+"」",false);
        return out+Choice(AtlasUrl(f,f.book),say("返回","返回","戻る")+" · "+Label(f.book),false);
    }
