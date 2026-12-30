    // Resolve a publisher chapter to its exact in-site record. Tier pages use
    // their scene key so the next/previous difficulty controls stay available.
    bool ChapterTarget(const readings::Link& link,Filter& to) const {
        if (link.historical || link.chapter>=journey::Count || link.entryKey.empty()) return false;
        auto i=link.chapter;
        auto& src=journey::sources[i];
        to.book=src.book;
        to.entry=to.atlasPick=0;
        to.reference=link.entryKey;to.page=1;to.q.clear();to.within.clear();
        to.collection=JourneySite(i);
        to.site.clear();to.topic.clear();to.original.clear();
        if (!EditionVisible(i)) to.edition=src.locale;
        return true;
    }
    string TableAddress(const readings::Link& link,string_view term={}) const {
        auto next=f;
        next.book="sources";next.site=link.site->key;next.topic.clear();next.original.clear();
        next.reference=to_string(ArticleNumber(string(link.site->origin)+link.page->path));
        next.within=term;
        next.entry=next.atlasPick=0;next.q.clear();next.page=1;next.collection.clear();
        auto url=AtlasUrl(next,"sources",0,true);
        if (auto hash=url.find('#');hash!=string::npos) url.erase(hash);
        return url+"#sheet-match";
    }
    string GuideBacklinks(const readings::Object& obj) const {
        auto it=data.matches->tables.find({obj.book,obj.id});
        if (it==data.matches->tables.end()) return {};
        std::map<std::size_t,const readings::Link*> byArticle;
        auto priority=[&](const readings::Link* v){
            auto l=v->page->language;
            if (l==readings::languages[lang]) return 0;
            if (lang<2 && (l=="zh" || l=="tw")) return 1;
            if (l=="ja" || l=="en") return 2;
            return 3;
        };
        for (auto [link,n]:it->second) {
            auto& winner=byArticle[link->group];
            if (!winner || priority(link)<priority(winner)) winner=link;
        }
        string rows;
        for (auto [group,page]:byArticle) {
            if (!page || !page->guide) continue;
            auto& title=page->guide->title;
            auto url=TableAddress(*page,to_string(obj.id));
            rows+="<li>"+Choice(url,Escape(title),false)+"<small>"+Escape(page->site->name)+
                " · "+LanguageName(page->page->language)+"</small></li>";
        }
        if (rows.empty()) return {};
        auto label=say("查相关攻略表","查相關攻略表","関連データ表を見る");
        return "<details class=\"atlas-skill guide-index\"><summary>"+label+" · "+to_string(byArticle.size())+
            "</summary><ol>"+rows+"</ol></details>";
    }
    string GuideCell(string_view value,string_view col) const {
        if (value=="—") return "<span class=atlas-meta>—</span>";
        auto* obj=readings::GuideName(*data.matches,value,col);
        if (!obj) return Escape(value);
        auto target=LocalTarget(*obj);
        if (target.empty()) return Escape(value);
        auto label=Escape(value);
        if (auto local=obj->Name(lang);!local.empty() && value.find(local)==value.npos)
            label+="<small>"+Escape(local)+"</small>";
        return Choice(target,label,false);
    }
    string TableEdition(const readings::Link& link) const {
        string out;
        for (auto& alt:data.matches->links) {
            if (!alt.guide || alt.group!=link.group || alt.site!=link.site || &link==&alt || alt.historical) continue;
            auto path=ArticleURL(string(alt.site->origin)+alt.page->path);
            if (auto hash=path.find('#');hash!=string::npos) path.erase(hash);
            out+=Choice(path+"#sheet-match",LanguageName(alt.page->language),false);
        }
        return out;
    }
    string FieldTeam(const std::vector<string>& row,const std::vector<string>& heads) const {
        if (row.size()!=3 || heads.size()!=3 || !readings::LineupHead(heads.front()) || !Battles()) return {};
        auto v=toolbox::Initial(toolbox::squad);
        std::set<int> ids;
        for (int i=0;i<3;++i) {
            auto* hero=readings::GuideName(*data.matches,row[i],heads[i]);
            if (!hero || hero->book!="hero" || !Battles()->heroes.contains(hero->id) || !ids.insert(hero->id).second) return {};
            v[i*3]=hero->id;
        }
        string note;
        if (v[0]==101010 && (heads[0].starts_with("1 · ") || (ids.contains(199008) && ids.contains(199001)))) {
            const bool heals=ids.contains(107002),maple=ids.contains(199008),lead=ids.contains(199001);
            if (heals) note=lead?say("保留星临者，补续航","保留星臨者，補續航","星臨者と回復を両立"):
                say("补治疗和印记","補治療與印記","回復と刻印付与");
            else if (!maple && !lead) note=say("枫糖、星临者双替补","楓糖、星臨者雙替補","メイプルと星臨者の代案");
            else if (!maple) note=say("缺枫糖时替换光位","缺楓糖時替換光位","メイプル不在時の代案");
            else if (!lead) note=say("星临者不在时补风伤","星臨者不在時補風傷","星臨者不在時の風編成");
            else note=say("风光印记配合","風光印記配合","風と光の刻印");
        }
        if (!note.empty()) note="<small>"+note+"</small>";
        return note+Choice(DraftURL("squad",v),say("带入配队","帶入組隊","編成に反映")+" →",false);
    }
    string GuideTables(const readings::Link& link) const {
        if (!link.guide || !data.matches || link.historical) return {};
        const auto& guide=*link.guide;
        auto& sheets=guide.sheets;
        const auto term=readings::SearchText(f.within);
        auto exact=readings::Number(term);
        auto contains=[&](string_view s,string_view col={}) {
            if (term.empty() || readings::SearchText(s).find(term)!=string::npos) return true;
            const auto* o=readings::GuideName(*data.matches,s,col);
            return o && (o->id==exact || o->search.find(term)!=string::npos);
        };
        struct Hit { unsigned sheet,row; };
        std::vector<Hit> hits;
        std::vector<std::size_t> starts;
        constexpr std::size_t step=36;
        const bool titleHit=contains(guide.title);
        for (unsigned n=0;n<sheets.size();++n) {
            auto& s=sheets[n];
            bool all=titleHit || contains(s.name);
            for (auto& c:s.columns) if (contains(c)) all=true;
            std::vector<Hit> group;
            for (unsigned j=0;j<s.rows.size();++j) {
                auto& r=s.rows[j];
                bool match=all;
                for (std::size_t k=0;!match && k<r.size();++k) match=contains(r[k],s.columns[k]);
                if (match) group.push_back({n,j});
            }
            if (group.empty()) continue;
            if (starts.empty() || (group.size()<=step && hits.size()-starts.back()+group.size()>step))
                starts.push_back(hits.size());
            for (auto item:group) {
                if (hits.size()-starts.back()>=step) starts.push_back(hits.size());
                hits.push_back(item);
            }
        }
        auto page=std::min(std::size_t(std::max(1,f.atlasPick)),starts.size());
        auto jump=[&](std::size_t p) {
            auto next=f;
            next.atlasPick=int(p);
            auto url=AtlasUrl(next,"sources",0,true);
            url.erase(url.find('#'));
            return url+"#sheet-match";
        };
        auto nav=[&]() {
            if (starts.size()<2) return string{};
            string html="<nav class=\"atlas-links table-pages\">";
            if (page>1) html+=Choice(jump(page-1),"← "+say("上一页","上一頁","前へ"),false);
            html+="<b>"+to_string(page)+" / "+to_string(starts.size())+"</b>";
            if (page<starts.size()) html+=Choice(jump(page+1),say("下一页","下一頁","次へ")+" →",false);
            return html+"</nav>";
        };
        auto more=TableEdition(link);
        string out="<section class=field-tables id=sheet-match><div class=field-intro><div><small>"+
            LanguageName(link.page->language)+" · "+to_string(sheets.size())+say(" 组"," 組"," 組")+"</small><h3>"+
            say("攻略速查","攻略速查","攻略データ")+" <em>"+to_string(hits.size())+
            (term.empty()?""s:" / "+to_string(guide.Rows()))+say(" 行"," 列"," 行")+"</em></h3></div>"+
            "<nav class=\"atlas-links field-versions\">"+more+"</nav></div>";
        if (auto& docs=data.sources.guides) {
            auto it=docs->cards.find({string(link.site->key),link.page->path});
            if (it!=docs->cards.end() && it->second->checked) {
                auto& value=*it->second;
                out+="<p class=atlas-meta>"+say("表格核对","表格核對","確認日時")+" · "+SourceTime(value.checked);
                if (value.day && link.page->day>value.day) out+=" · "+
                    say("来源已有更新，暂用上次核验值","來源已有更新，暫用上次核驗值","更新確認中。前回の値を表示中");
                out+="</p>";
            }
        }
        if (link.site->key!="ennead") out+="<small class=atlas-meta>"+
            say("以下为攻略参考，搭配与评价来自作者。属性以同版本图鉴为准。","以下為攻略參考，搭配與評價來自作者。屬性以同版本圖鑑為準。",
                "編成・評価は攻略サイトの見解です。数値は同じバージョンの図鑑で確認できます。")+"</small>";
        if (guide.Rows()>8 || !term.empty()) out+=LabSearch();
        if (hits.empty()) return out+"<p class=atlas-meta>"+say("没有匹配项，试试材料名或角色名。","沒有符合的項目，試試材料名或角色名。","素材名やキャラ名を変えてお試しください。")+"</p></section>";
        if (starts.size()>4) {
            out+="<details class=field-toc><summary>"+say("跳至分组","跳至分組","グループに移動")+"</summary><nav>";
            for (std::size_t p=0;p<starts.size();++p) {
                auto h=hits[starts[p]];auto& s=sheets[h.sheet];
                string label=s.name;
                if (s.rows.size()>step && !s.rows[h.row].empty()) label+=" · "+s.rows[h.row].front();
                out+=Choice(jump(p+1),to_string(p+1)+" · "+Escape(label),p+1==page);
            }
            out+="</nav></details>";
        }
        out+=nav();
        auto end=page<starts.size()?starts[page]:hits.size();
        for (auto i=starts[page-1];i<end;) {
            auto n=hits[i].sheet;
            const auto& s=sheets[n];
            auto columns=s.columns.size();
            auto title=GuideCell(s.name,{});
            out+="<article class=field-sheet><h4>"+title+"</h4>";
            if (columns==1) {
                out+="<ul class=field-list>";
                for (;i<end && hits[i].sheet==n;++i)
                    out+="<li>"+GuideCell(s.rows[hits[i].row][0],s.columns[0])+"</li>";
                out+="</ul></article>";
                continue;
            }
            out+="<div class=field-scroll tabindex=0 role=region aria-label=\""+Escape(s.name)+"\"><table";
            if (columns>3) out+=" class=guide-wide";
            out+="><thead><tr>";
            for (auto& head:s.columns) out+="<th scope=col>"+Escape(head)+"</th>";
            out+="</tr></thead><tbody>";
            for (;i<end && hits[i].sheet==n;++i) {
                auto& row=s.rows[hits[i].row];
                out+="<tr>";
                for (std::size_t j=0;j<columns;++j) {
                    auto value=GuideCell(row[j],s.columns[j]);
                    out+=j?"<td data-label=\""+Escape(s.columns[j])+"\">"+value+"</td>":"<th scope=row>"+value+"</th>";
                }
                out+="</tr>";
                if (auto next=FieldTeam(row,s.columns);!next.empty())
                    out+="<tr class=field-lineup><td colspan=3>"+next+"</td></tr>";
            }
            out+="</tbody></table></div></article>";
        }
        return out+nav()+"</section>";
    }
    string StarStage(string_view raw) const {
        const auto i=LevelSite();
        const auto& levels=data.journey.shelf[i];
        if (!levels) return {};
        if (raw.starts_with("ボス挑戦-")) raw.remove_prefix(string_view("ボス挑戦-").size());
        if (raw.starts_with("Boss Challenge - ")) raw.remove_prefix(string_view("Boss Challenge - ").size());
        static constexpr string_view roman[]{"I","II","III","IV","V","VI","VII","VIII","IX","X"};
        static constexpr string_view tier[]{"Ⅰ","Ⅱ","Ⅲ","Ⅳ","Ⅴ","Ⅵ","Ⅶ","Ⅷ","Ⅸ","Ⅹ"};
        for (auto& level:levels->rows) {
            if (level.title.empty() || !raw.starts_with(level.title)) continue;
            auto suffix=raw.substr(level.title.size());
            if (suffix.starts_with(' ')) suffix.remove_prefix(1);
            for (std::size_t k=0;k<std::size(tier);++k)
                if (suffix==roman[k]) {suffix=tier[k];break;}
            if (!suffix.empty() && suffix==level.tag) return Choice(TravelLink(i,level),
                Escape(FamilyTitle(level)+" "+level.tag)+" →",false);
        }
        return {};
    }
    string StarName(string_view s) const {
        if (lang>=2) return string(s);
        if (s=="ボス") return Ink("首领挑战");
        if (s=="ボックス") return Ink("可开出此星祝的礼盒");
        if (s=="キャラクター") return Ink("适用角色与升阶");
        if (s=="授与コスト") return Ink("授予消耗");
        if (s=="宝箱") return Ink("宝箱");
        if (s=="合成素材として使用") return Ink("可用于合成");
        if (s=="ショップ") return Ink("商店");
        if (s=="トラベルログ") return Ink("游记");
        if (s=="依頼") return Ink("委托");
        if (s=="探索・その他") return Ink("探索");
        if (s=="ユニ") return Ink("尤尼");
        if (s=="プレミアム漫遊記レベル35") return Ink("高级漫游记 35 级");
        if (s=="初クリア報酬フィールドボスの宝箱") return Ink("野外首领首通宝箱");
        if (s=="フリスの探索で獲得") return Ink("弗利斯");
        if (s=="芽吹の谷の探索で獲得") return Ink("新芽山谷");
        if (s.starts_with("メインストーリー依頼") && s.rfind(' ')!=string_view::npos)
            return Ink("主线委托")+string(s.substr(s.rfind(' ')));
        if (s.starts_with("昇臨度")) return Ink("升阶 ")+string(s.substr(string_view("昇臨度").size()));
        return string(s);
    }
    string StarTable(const journey::Entry& row,std::size_t i,std::set<int>& shown) const {
        if (f.book!="blessing" || !data.matches || (i!=journey::StarsJP && i!=journey::StarsEN)) return {};
        auto path=(i==journey::StarsJP?"ja/star-blessings/":"star-blessings/")+row.slug;
        auto it=data.matches->tablePaths.find({"ennead",path});
        if (it==data.matches->tablePaths.end()) return {};
        auto& article=*it->second;
        auto render=[&](string_view section,const string& value,const string& col) {
            if (section=="ボス" || section=="Bosses")
                if (auto target=StarStage(value);!target.empty()) return target;
            if (section=="キャラクター" || section=="Characters") {
                for (const auto& v:row.details)
                    if (v.role==journey::Character && v.id && v.label==value) {
                        shown.insert(v.id);return JourneyEntity(i,v);
                    }
            }
            if (section=="合成素材として使用" || section=="Used to fuse") {
                for (auto& item:data.journey.shelf[i]->rows)
                    if (item.title==value && item.key!=row.key)
                        return Choice(TravelLink(i,item),Escape(item.title)+" →",false);
            }
            if (auto name=StarName(value);name!=value) return Escape(name);
            if (lang<2) if (auto* object=readings::GuideName(*data.matches,value,col)) {
                auto href=LocalTarget(*object);
                if (!href.empty() && !object->Name(lang).empty()) return Choice(href,Escape(object->Name(lang)),false);
            }
            return GuideCell(value,col);
        };
        string out="<section class=star-sources><h3>"+say("升阶与获取途径","升階與取得途徑","昇臨と入手方法")+"</h3><dl>";
        for (auto& s:article.guide->sheets) {
            out+="<dt>"+Escape(StarName(s.name))+"</dt><dd>";
            for (auto& line:s.rows) {
                out+="<span>";
                for (std::size_t j=0;j<line.size();++j) out+=(j?" · ":"")+render(s.name,line[j],s.columns[j]);
                out+="</span>";
            }
            out+="</dd>";
        }
        return out+"</dl></section>";
    }
