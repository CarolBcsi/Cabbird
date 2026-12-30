    // Book numbers identify series. Keep a numberless contribution separate
    // from the numbered series even if the publisher's label is similar.
    const readings::WorldBook* BookNotes(string_view key) const {
        if (!data.matches) return nullptr;
        auto it=data.matches->books.find(key);
        return it==data.matches->books.end()?nullptr:&it->second;
    }
    string BookTerm(const readings::WorldBook* notes,string_view label) const {
        if (!notes) return {};
        for (auto* note:{notes->chinese,notes->roster}) if (note)
            for (const auto& [term,value]:note->fields) if (term==label) return Ink(value);
        return {};
    }
    string BookTitle(const readings::WorldBook* notes) const {
        if (!notes) return {};
        auto* primary=notes->chinese?notes->chinese:notes->roster;
        return primary?Ink(primary->title):string{};
    }
    string BookImage(const readings::WorldBook* notes,int width) const {
        if (!notes) return {};
        for (auto* note:{notes->chinese,notes->roster}) if (note && !note->image.empty())
            return Photo(note->image,width);
        return {};
    }
    static int SeriesNo(string_view key) {
        if (key.find_first_not_of("0123456789")!=string_view::npos) return 0;
        return library::detail::Positive(string(key));
    }
    string BookArea(const readings::WorldBook* notes) const {
        auto name=BookTerm(notes,"分区");
        if (name.empty() || name==Ink("未关联系列") || name==Ink("未关联分区") || name==Ink("阅读物"))
            name=BookTerm(notes,"地区");
        return name;
    }
    string BookGroup(const readings::WorldBook* notes,const journey::Entry* row) const {
        auto name=BookArea(notes);
        if (row && (lang>=2 || name.empty())) name=row->group;
        if (lang<2) {
            if (name=="芽吹の谷" || name=="Sprout Valley") return Ink("新芽山谷");
            if (name=="フリス" || name=="Fleece") return Ink("弗利斯");
            if (name=="アニマの物語" || name=="Anima stories") return Ink("灵子故事");
            if (name=="その他" || name=="Other") name.clear();
        }
        if (!name.empty()) return name;
        return lang==3?"Other titles":say("其他书目","其他書目","その他の書籍");
    }
    static bool HasBook(const maps::Pin& p,int number) {
        return number>0 && p.layer==maps::Discovery && p.kind=="readable" &&
            std::any_of(p.facts.begin(),p.facts.end(),[&](auto& v){return v.tag=="reading" && v.id==number;});
    }
    string BookMap(int number) const {
        auto* sheet=JapaneseMap();
        if (!sheet || number<=0) return {};
        int count=0;
        for (const auto& p:sheet->pins) if (HasBook(p,number)) ++count;
        if (!count) return {};
        auto next=f;next.survey={};next.page=1;next.entry=number;next.q.clear();
        next.survey.base="jp";next.survey.layer="find";next.survey.kind="readable";
        auto address=MapURL(next);
        address.replace(address.rfind('#'),string::npos,"#book-marks");
        return "<a class=book-locations href=\""+address+"\">"+
            (lang==3?"Find on map"s:say("在地图找书","在地圖找書","マップで探す"))+
            " · "+to_string(count)+(lang==3?(count==1?" location":" locations"):say(" 处"," 處","か所"))+" →</a>";
    }
    string BookSources(string_view key,const readings::WorldBook* notes,const journey::Entry* row=nullptr) const {
        const int number=SeriesNo(key);
        string out="<section class=\"journey-page volume-notes\"><h3>"+
            (lang==3?"Collection guide"s:say("在哪收集","在哪收集","入手方法"))+"</h3>";
        string links=BookMap(number),place,volumes,theme;
        auto area=BookGroup(notes,row);
        auto add=[&](string s) {
            if (s.empty()) return;
            theme+=(theme.empty()?""s:" · "s)+Choice(SearchFor("reading",s),Escape(s),false);
        };
        if (row) {
            for (const auto& v:row->details) {
                if (v.section=="@volume") volumes=v.value;
                if (v.section=="@theme" && (lang>=2 || !notes)) add(v.label);
                if (v.section!="@place") continue;
                if (v.value=="map") place=lang==3?"Exploration":say("野外探索","野外探索","フィールド探索");
                if (v.value=="scene") place=lang==3?"Scene":say("剧情场景","劇情場景","シーン");
                if (v.value=="shop") {
                    place=lang==3?"Shop":say("商店购买","商店購買","ショップ");
                    links+=Choice(ToolAddress("shops"),ShopTitle()+" →",false);
                }
                if (v.value=="anima") {
                    place=lang==3?"Unlock through Anima":say("灵子解锁","靈子解鎖","アニマで解放");
                    links+=Choice(AtlasUrl(f,"anima"),Label("anima")+" →",false);
                } else if (!v.label.empty() && v.label!=place) {
                    auto location=v.label;
                    if (lang<2 && v.value=="shop") {
                        if (location=="村長のよいもの · シャルル村") location=Ink("夏露露村 · 村长处");
                        if (location=="メムメム商店 · 芽吹の谷") location=Ink("新芽山谷 · メムメム商店");
                        if (location=="リュドミラ厳選イトーン作品 · 都市国家フリス") location=Ink("弗利斯 · リュドミラ厳選イトーン作品");
                    }
                    place+=(place.empty()?""s:" · "s)+Escape(location);
                }
            }
        }
        if (place.empty()) place=lang==3?"Location unconfirmed":say("地点待确认","地點待確認","場所未確認");
        auto field=[&](const string& name,const string& value) {
            if (!value.empty()) out+="<div><dt>"+name+"</dt><dd>"+value+"</dd></div>";
        };
        if (!links.empty()) out+="<nav class=atlas-links>"+links+"</nav>";
        out+="<dl>";
        field(lang==3?"Source":say("获取方式","取得方式","入手先"),place);
        if (!area.empty()) field(lang==3?"Region":say("分区","分區","エリア"),Choice(SearchFor("reading",area),Escape(area),false));
        if (theme.empty()) {
            std::set<string> seen;
            for (auto tag:{BookTerm(notes,"标签"),BookTerm(notes,"分类")}) {
                for (string_view sep:{" · ","，","、",", "}) {
                    for (auto pos=tag.find(sep);pos!=string::npos;pos=tag.find(sep)) tag.replace(pos,sep.size(),",");
                }
                for (std::size_t p=0;p<tag.size();) {
                    auto end=tag.find(',',p);
                    auto name=tag.substr(p,end-p);
                    if (seen.insert(name).second) add(name);
                    if (end==string::npos) break;
                    p=end+1;
                }
            }
        }
        field(lang==3?"Themes":say("题材","題材","分類"),theme);
        const auto parts=BookTerm(notes,"卷数");
        if (volumes.empty()) volumes=parts.substr(parts.find_last_of('/')+1);
        field(lang==3?"Volumes":say("卷数","卷數","巻数"),Escape(volumes));
        out+="</dl>";
        string credits;
        if (notes) {
            if (notes->chinese) credits=Ink("星原档案室");
            if (notes->roster || notes->homonym) credits+=credits.empty()?"BWIKI":" · BWIKI";
            if (notes->homonym) out+="<p class=atlas-meta>"+(lang==3?"BWIKI has no ID to distinguish this title from its namesake."s:say(
                "BWIKI 中的同名记录没有编号，未合并。","BWIKI 中的同名紀錄沒有編號，未合併。","BWIKI の同名書誌は番号がないため未統合です。"))+"</p>";
            if (notes->chinese && notes->roster && notes->chinese->title!=notes->roster->title)
                out+="<p class=atlas-meta>BWIKI · "+(lang==3?"Also listed as "s:say("另载为","另載為","別表記"))+
                    "「"+Escape(Ink(notes->roster->title))+"」</p>";
        }
        if (number>0) credits=(credits.empty()?""s:credits+" · ")+"#"+to_string(number);
        if (!credits.empty()) out+="<small class=atlas-meta>"+credits+"</small>";
        out+="<nav class=atlas-links>";
        if (number && data.matches && data.matches->Get("reading",number))
            out+=Choice(NamesURL("reading",number),LookupTitle()+" →",false);
        return out+Choice(AtlasUrl(f,"reading"),Label("reading")+" →",false)+"</nav></section>";
    }
    string LibraryShelf() const {
        const bool all=f.book=="all";
        const auto preferred=lang==3?journey::LibraryEN:journey::LibraryJP;
        using Row=const journey::Entry*;
        struct Series {Row ja{},en{};const readings::WorldBook* published{};};
        std::map<string,Series,std::less<>> shelf;
        if (data.matches) for (auto& [k,item]:data.matches->books) shelf[k].published=&item;
        for (auto channel:{journey::LibraryJP,journey::LibraryEN})
            if (auto& items=data.journey.shelf[channel])
                for (const auto& row:items->rows) {
                    auto& entry=shelf[row.key];
                    (channel==journey::LibraryJP?entry.ja:entry.en)=&row;
                }
        std::vector<Card> results;
        std::set<string> areas;
        for (auto& [key,series]:shelf) {
            auto notes=series.published;
            const auto feed=(preferred==journey::LibraryJP && series.ja) || !series.en?journey::LibraryJP:journey::LibraryEN;
            auto* r=feed==journey::LibraryJP?series.ja:series.en;
            auto title=BookTitle(notes);
            if (r && (lang>=2 || title.empty())) title=r->title;
            if (title.empty()) continue;
            if (!all && !f.reference.empty()) {
                if (f.reference!=key || f.collection!="guide") continue;
                if (r) return JourneyOpen(feed,*r);
                string media=BookImage(notes,104);
                return "<section class=\"atlas-focus journey-title\">"+
                    (media.empty()?""s:"<figure class=atlas-media>"+media+"</figure>")+
                    "<div><p class=atlas-meta>"+say("中文书目","中文書目","中国語の書誌")+"</p><h2>"+
                    Escape(title)+"</h2></div></section>"+BookSources(key,notes);
            }
            auto group=BookGroup(notes,r);
            areas.insert(group);
            auto match=[&] {
                if (Match(title) || Match(key) || Match(group)) return true;
                for (auto row:{series.en,series.ja}) if (row) {
                    if (Match(row->title) || Match(row->tag) || Match(row->group)) return true;
                    for (auto& line:row->details)
                        if (Match(line.label) || Match(line.value)) return true;
                }
                if (notes) for (auto item:{notes->chinese,notes->roster,notes->homonym}) if (item) {
                    if (Match(item->title) || Match(Ink(item->title))) return true;
                    for (auto& p:item->fields) if (Match(p.second) || Match(Ink(p.second))) return true;
                }
                return false;
            };
            if (!match()) continue;
            string meta=group;
            auto append=[&](const string& s) {if (!s.empty()) meta+=(meta.empty()?"":" · "s)+s;};
            if (SeriesNo(key)>0) append("#"+key);
            if (!r) append(say("中文书目","中文書目","中国語"));
            auto media=r?JourneyPhoto(feed,*r,58):string{};
            if (media.empty()) media=BookImage(notes,58);
            results.push_back({Link("reading",0,"guide",key),title,meta,media});
        }
        if (all || results.empty()) return Cards("reading",results);
        string lead="<nav class=\"atlas-links journey-jump\">"+Choice(AtlasUrl(f,"reading"),
            say("全部","全部","すべて"),f.q.empty());
        for (const auto& area:areas) lead+=Choice(SearchFor("reading",area),Escape(area),f.q==area);
        return lead+"</nav>"+Cards("reading",results);
    }
