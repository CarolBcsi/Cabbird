    static constexpr std::array<string_view,11> vocabularyBooks{
        "hero","kibo","anima","gear","egg","factor","talent","item","achieve","reading","vehicle"};
    string LookupTitle() const {return say("多语名称","多語名稱","多言語名検索");}
    string NamesURL(string_view kind={},int id=0,string_view term={}) const {
        auto v=toolbox::Initial(toolbox::names);
        for (int i=0;i<int(vocabularyBooks.size());++i) if (kind==vocabularyBooks[i]) v[0]=i+1;
        auto dest=f;
        dest.book="tools";dest.page=1;dest.atlasPick=dest.entry=0;
        dest.reference.clear();dest.collection.clear();dest.site.clear();dest.topic.clear();dest.original.clear();
        dest.q=id?to_string(id):string(term);dest.plan={};dest.plan.mode="names";dest.plan.values=v;
        dest.plan.calculated=bool(v[0]);
        auto url=AtlasUrl(dest,"tools",0,true);
        url.replace(url.rfind('#')+1,string::npos,id || !term.empty()?"spellings":"names");
        return url;
    }
    string NameStrip(const readings::Object& o,const readings::WordList& terms,const string& needle,int first) const {
        string media,lines,credits;
        int languages=0;
        auto url=LocalTarget(o);
        if (o.book=="kibo" && !url.empty()) media=Portrait(f,o.id,48,true);
        else if (o.book=="hero" || o.book=="anima") media=Photo(web::heroes::detail::Image(data.heroes,o.id,false),52);
        if (media.empty()) for (auto idx:o.articles) {
            auto& link=data.matches->links[idx];
            if (!link.historical && link.note && !link.note->image.empty()) {media=Photo(link.note->image,48);break;}
        }
        auto list=[&](int n) {
            string labels;
            for (auto& word:terms) if (int(word.language)==n) {
                bool hit=!needle.empty() && word.term.find(needle)!=string::npos;
                if (!labels.empty()) labels+="<span aria-hidden=true> / </span>";
                labels+=hit?"<mark>"+Escape(word.name)+"</mark>":Escape(word.name);
                if (word.credits.empty()) continue;
                credits+="<li><b>"+Escape(word.name)+"</b> · ";
                for (std::size_t j=0;j<word.credits.size();++j)
                    credits+=(j?"、":""s)+Escape(word.credits[j]);
                credits+="</li>";
            }
            if (labels.empty()) return;
            ++languages;
            lines+="<div><dt>"+LanguageName(readings::languages[n])+"</dt><dd>"+labels+"</dd></div>";
        };
        list(first);
        for (int i=0;i<int(std::size(readings::languages));++i) if (i!=first) list(i);
        auto title=Escape(o.Name(lang));
        if (title.empty()) title=Escape(terms.front().name);
        string tagline=Label(o.book)+" · #"+to_string(o.id);
        string heading=media+"<span><b>"+title+"</b><small>"+tagline+"</small></span>";
        string out="<article class=name-strip><header>"+(url.empty()?heading:
            "<a href=\""+url+"\">"+heading+"</a>")+"</header><dl>"+lines+"</dl>";
        if (!credits.empty()) out+="<details><summary>"+to_string(languages)+" "+say("种语言 · 查看来源","種語言 · 查看來源","言語 · 出典")+
            "</summary><ul>"+credits+"</ul></details>";
        if (o.book=="kibo" && !url.empty()) out+="<nav class=atlas-links>"+MapLinks(o.book,o.id)+"</nav>";
        if (o.book=="anima") out+="<nav class=atlas-links>"+Choice(SoulURL(o.id),SoulName()+" →",false)+"</nav>";
        if (o.book=="hero") out+="<nav class=atlas-links>"+Develop({o.id,0,0})+"</nav>";
        return out+"</article>";
    }
    string NamesDesk() const {
        if (!data.matches || data.matches->words.empty()) return Empty();
        const auto& v=f.plan.values;
        auto needle=readings::Phrase(f.q);
        auto number=readings::Number(needle);
        ListByName kinds,locales;
        for (int i=0;i<int(vocabularyBooks.size());++i) kinds.emplace_back(Label(vocabularyBooks[i]),i+1);
        for (int i=0;i<int(std::size(readings::languages));++i) locales.emplace_back(LanguageName(readings::languages[i]),i+1);
        auto all=say("不限","不限","すべて");
        auto hint=say("输入原名、别名或编号","輸入原名、別名或編號","原名・別名・番号を入力");
        string out="<section class=tool-budget id=names><h2>"+LookupTitle()+"</h2><p>"+
            say("按编号归并不同拼法。部分站点沿用外语名称，展开可核对各自写法。",
            "按編號合併不同拼法。部分站點沿用外語名稱，展開可核對各自寫法。",
            "同じ番号の表記をまとめています。他言語の名称を使うサイトもあります。出典を開くと確認できます。")+
            "</p><form method=get class=\"tool-form name-fields\" action=\"/atlas#spellings\">"+ToolInputs("names")+
            "<label><span>"+say("查名称","查名稱","名前を探す")+"</span><input type=search name=q maxlength=80 value=\""+
            Escape(f.q)+"\" placeholder=\""+hint+"\" enterkeyhint=search></label>"+
            DraftSelect("domain",v[0],say("分类","分類","分類"),kinds,all)+
            DraftSelect("spelling",v[1],say("检索语言","檢索語言","検索する言語"),locales,all)+
            DraftSelect("translation",v[2],say("需有对应名称","需有對應名稱","対照する言語"),locales,all)+
            DraftSelect("literal",v[3],say("匹配方式","查詢方式","検索方法"),
                {{say("完整名称","完整名稱","完全一致"),1}},say("包含关键词","包含關鍵字","部分一致"))+
            "<div><button type=submit>"+say("查找","查找","検索")+"</button>"+
            Choice(NamesURL(),say("清空","清除","クリア"),false)+"</div></form>";
        std::vector<std::pair<int,const readings::Object*>> found;
        for (auto& [key,terms]:data.matches->words) {
            if (v[0] && vocabularyBooks[v[0]-1]!=key.first) continue;
            int weight=4;
            bool translated=!v[2];
            for (auto& word:terms) {
                if (int(word.language)==v[2]-1) translated=true;
                if (v[1] && int(word.language)!=v[1]-1) continue;
                if (number && key.second==number) weight=0;
                if (word.term==needle) weight=0;
                else if (!v[3] || needle.empty()) {
                    auto pos=word.term.find(needle);
                    if (pos!=string::npos) weight=std::min(weight,pos?2:1);
                }
            }
            if (weight>=4 || !translated) continue;
            auto* o=data.matches->Get(key.first,key.second);
            if (!o) continue;
            auto index=std::find(vocabularyBooks.begin(),vocabularyBooks.end(),o->book)-vocabularyBooks.begin();
            found.emplace_back(weight*100+int(index),o);
        }
        std::stable_sort(found.begin(),found.end(),[](auto& a,auto& b){return a.first<b.first;});
        constexpr int perPage=12;
        int count=int(found.size()),last=std::max(1,(count+perPage-1)/perPage);
        int page=std::clamp(int(f.page),1,last);
        auto go=[&](int n,string label) {
            auto dest=f;dest.page=n;
            auto u=AtlasUrl(dest,"tools",0,true);
            u.replace(u.rfind('#')+1,string::npos,"spellings");
            return Choice(u,label,n==page);
        };
        auto nav=[&] {
            string links;
            if (page>1) links+=go(page-1,"← "+say("上一页","上一頁","前へ"));
            if (page>3) links+=go(1,"1");
            if (last>1) for (int n=std::max(1,page-2);n<=std::min(last,page+2);++n) links+=go(n,to_string(n));
            if (page<last-2) links+=go(last,to_string(last));
            if (page<last) links+=go(page+1,say("下一页","下一頁","次へ")+" →");
            return links.empty()?links:"<nav class=atlas-links>"+links+"</nav>";
        };
        out+="<section id=spellings><h3 role=status>"+Format(count)+say(" 项"," 項"," 件")+
            (last>1?" · "+to_string(page)+" / "+to_string(last):""s)+"</h3>"+nav();
        if (found.empty()) {
            out+="<p>"+say("可缩短关键词或取消语言限制。","可縮短關鍵字或取消語言限制。","キーワードを短くするか言語を変えてください。")+"</p>"+
                Choice(NamesURL({},0,f.q),all+" →",false);
        }
        out+="<div class=name-list>";
        for (int i=(page-1)*perPage;i<std::min(count,page*perPage);++i) {
            auto& obj=*found[i].second;
            out+=NameStrip(obj,data.matches->words.at({obj.book,obj.id}),needle,v[2]?v[2]-1:int(lang));
        }
        return out+"</div>"+nav()+"</section></section>";
    }
