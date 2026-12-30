    // Published teams can only complete missing slots. The actual choices
    // never depend on the order in which pages were refreshed.
    bool AvailableTeam(const readings::LabParty& row) const {
        const auto* b=Battles();
        if (!b || !data.matches) return false;
        for (int i=0;i<9;++i) {
            int id=row.ids[i];
            if (i<3?!b->heroes.contains(id):i<6?!b->pets.contains(id):!b->spirits.contains(id)) return false;
            const auto* obj=data.matches->Get(i<3?"hero":i<6?"kibo":"anima",id);
            if (!obj) return false;
            if (obj->name[2]==row.names[i]) continue;
            bool alias=false;
            for (auto index:obj->articles) {
                auto& original=data.matches->links[index];
                if (original.note && original.page->language=="ja" && original.note->title==row.names[i]) {alias=true;break;}
            }
            if (!alias) return false;
        }
        return true;
    }
    string TeamShelf(const CombatFields* keep=nullptr,int only=0) const {
        if (!data.matches || data.matches->publishedTeams.empty()) return {};
        string list;
        int count=0;
        bool filled=keep && std::any_of(keep->begin(),keep->begin()+9,[](int id){return id!=0;});
        for (auto& row:data.matches->publishedTeams) {
            auto& ids=row.ids;
            if (only && std::find(ids.begin(),ids.end(),only)==ids.end()) continue;
            bool valid=AvailableTeam(row);
            if (keep && !valid) continue;
            auto initial=keep?*keep:toolbox::Initial(toolbox::squad);
            string actions;
            CombatFields preview{};
            if (valid) for (bool swap:{false,true}) {
                CombatFields trial{};
                if (!toolbox::FillParty(initial,ids,swap,trial)) continue;
                bool first=actions.empty();
                if (first) preview=trial;
                auto label=filled?say("补齐","補齊","空欄を補完"):say("试配","試配","編成へ");
                auto order=!first?say("互换搭档","互換搭檔","キボ入替"):say("图示搭档","圖示搭檔","表示順");
                actions+=Choice(DraftURL("squad",trial),label+" · "+order+" →",false);
            }
            if (keep && actions.empty()) continue;
            auto slot=[&](int column,int position) {
                return valid?preview[3*column+position]:ids[column+3*position];
            };
            auto name=valid?Escape(MemberTitle(slot(0,0))):Escape(row.names[0]);
            list+="<details class=\"atlas-skill lab-party\""+(!keep && count==0?" open"s:""s)+"><summary>"+
                name+" · "+(valid?Escape(MemberTitle(slot(1,0)))+" / "+Escape(MemberTitle(slot(2,0))):say(
                    "本服待核对","本服待核對","確認中"))+"</summary>";
            ++count;
            if (!valid) {
                list+="<p class=atlas-meta>"+say("本服资料未能核对整队，保留原表名称。","本服資料未能核對整隊，保留原表名稱。",
                    "編成を照合できないため、原表の名前を表示します。")+"</p>";
            }
            list+="<div class=lab-slots>";
            int teammate=0;
            for (int i=0;i<3;++i) {
                bool lead=slot(i,0)==ids[0] || (ids[0]==199001 && slot(i,0)==199002);
                list+="<section><b>"+(!lead?say("队友","隊友","仲間")+" "+to_string(++teammate):say("主攻","主攻","メイン"))+"</b>";
                for (int j=i;j<9;j+=3) {
                    int id=slot(i,j/3);
                    if (valid) list+=Companion(id);
                    else list+="<span>"+Escape(row.names[j])+"</span>";
                }
                list+="</section>";
            }
            list+="</div>";
            if (valid) {
                list+="<nav class=\"atlas-links fill-actions\">"+actions;
                if (!keep) list+=Develop({ids[0],ids[1],ids[2]});
                list+="</nav>";
            }
            list+="</details>";
        }
        if (list.empty()) return {};
        auto help=say("上排角色搭配下方的奇波和灵子。主攻的奇波固定，队友的两只奇波可以互换。预览按队伍位置排列。「补齐」仅填空位，已选内容、候补和对手保留。",
            "上排角色搭配下方的奇波和靈子。主攻的奇波固定，兩名隊友的奇波可互換。「補齊」只填入空位，保留已選內容、候補和對手。",
            "各キャラの下にキボとアニマを表示します。主軸以外のキボ2体は入れ替え可能。補完しても選択中の枠・控え・敵は変わりません。");
        auto title=filled?say("可补齐的队伍","可補齊的隊伍","空欄を埋められる編成"):say("完整配队参考","完整配隊參考","編成例");
        auto content="<p class=atlas-meta>"+help+" "+Credit("ほおずきラボ")+"</p>"+list;
        if (!keep && !only) return "<section class=lab-parties>"+content+"</section>";
        return "<details class=\"atlas-skill lab-parties\"><summary>"+title+" · "+to_string(count)+"</summary>"+content+"</details>";
    }

    string LabSearch() const {
        auto prompt=say("查本页的名称、材料或数值","查本頁的名稱、材料或數值","名前・素材・数値で絞り込み");
        string out="<form class=\"atlas-search lab-search\" method=get action=\"/atlas#sheet-match\">"+
            Hidden("region",f.region)+Hidden("book","sources")+Hidden("ref",f.reference)+
            ViewFields(f)+SourceFields();
        if (!f.edition.empty()) out+=Hidden("edition",f.edition);
        if (f.language=="zh-CN" && (f.edition=="zh-TW" || f.edition=="ja-JP")) out+=Hidden("lang",f.language);
        if (f.period!=7) out+=Hidden("period",to_string(f.period));
        if (!f.day.empty()) out+=Hidden("day",f.day);
        if (!f.q.empty()) out+=Hidden("q",f.q);
        if (f.page>1) out+=Hidden("page",to_string(f.page));
        if (f.collection=="tables") out+=Hidden("list","tables");
        if (f.site=="archive" && !f.collection.empty() && f.collection!="tables") out+=Hidden("list",f.collection);
        out+="<input id=lab-term name=within type=search autocomplete=off enterkeyhint=search value=\""+
            Escape(f.within)+"\" aria-label=\""+prompt+"\" placeholder=\""+prompt+
            "\" maxlength=20><button type=submit>"+say("筛选","篩選","絞り込む")+"</button>";
        if (!f.within.empty()) {
            auto clean=f;
            clean.within.clear();clean.atlasPick=0;
            out+=Choice(AtlasUrl(clean,"sources",0,true),say("全部","全部","全件"),false);
        }
        return out+"</form>";
    }
    string LabBacklinks(const readings::Object& obj) const {
        auto it=data.matches->labReferences.find({obj.book,obj.id});
        if (it==data.matches->labReferences.end()) return {};
        auto term=obj.Name(lang);
        string out;
        for (auto* doc:it->second) {
            auto clean=f;
            clean.book="sources";clean.site=doc->site->key;clean.topic.clear();clean.original.clear();
            clean.reference=to_string(ArticleNumber(string(doc->site->origin)+doc->page->path));
            clean.within=term.empty() || term.size()>78 ? to_string(obj.id) : string(term);
            clean.entry=clean.atlasPick=0;clean.q.clear();clean.page=1;clean.collection.clear();
            out+=Choice(AtlasUrl(clean,"sources",0,true),Escape(doc->note->title),false);
        }
        auto title=say("相关日文攻略表","相關日文攻略表","関連する攻略データ");
        return "<details class=\"atlas-skill lab-related\"><summary>"+title+" · "+to_string(it->second.size())+
               "</summary><nav class=atlas-links>"+out+"</nav></details>";
    }
    bool LabHit(string_view line,const string& term,string_view columns={}) const {
        if (term.empty() || web::heroes::detail::Fold(line).find(term)!=string::npos) return true;
        if (!data.matches || columns.empty()) return false;
        bool found=false;
        readings::LabSubjects(*data.matches,line,columns,[&](const auto& obj) {
            if (web::heroes::detail::Fold(obj.search).find(term)!=string::npos) found=true;
        });
        return found;
    }

    static std::vector<string_view> LabSplit(string_view line) {
        std::vector<string_view> items;
        while (!line.empty()) {
            auto end=line.find('|');
            items.push_back(line.substr(0,end));
            if (end==string_view::npos) break;
            line.remove_prefix(end+1);
        }
        return items;
    }
    string LabCell(string_view raw,bool first,string_view heading) const {
        if (raw=="—") return "<span class=atlas-meta>—</span>";
        if (!data.matches) return Escape(raw);
        string out;
        readings::LabTokens(*data.matches,raw,heading,[&](string_view word,const readings::Object* obj,string_view mark){
            if (obj && !LocalTarget(*obj).empty()) {
                if (readings::One(obj->book,{"kibo","hero","anima"})) {
                    if (first && word==raw) out+=Companion(obj->id);
                    else out+=Choice(LocalTarget(*obj),Escape(MemberTitle(obj->id)),false);
                } else {
                    auto label=obj->Name(lang);
                    out+=Choice(LocalTarget(*obj),Escape(label.empty()?word:label),false);
                }
            } else if (word=="星臨者") out+=Choice(SearchFor("hero",string(word)),Escape(word),false);
            else out+=Escape(word);
            out+=mark;
        });
        return out;
    }
    string LabGuide(const readings::Note& note) const {
        string out="<div class=lab-guide>";
        auto& fields=note.fields;
        int rowCount=0,tables=0;
        for (auto& [key,_]:fields) {if (key=="sheet") ++tables;if (key=="row") ++rowCount;}
        out+="<p class=atlas-meta>"+say("日本版攻略资料","日版攻略資料","日本版の攻略データ")+" · "+
            to_string(tables)+say(" 组"," 組"," 表")+" · "+to_string(rowCount)+say(" 条"," 條"," 件")+"</p>";
        if (note.title=="日課と週間の更新" || note.title=="2026年12月の交換品")
            out+="<p class=atlas-meta>"+say("日文原表使用日本时间，05:00 对应游戏时钟 04:00。",
                "日文原表用日本時間，05:00 對應遊戲時鐘 04:00。","日本時間 05:00 はゲーム内時刻の 04:00 です。")+"</p>";
        auto shortcut=[&](string_view mode,const string& title){return Choice(ToolAddress(mode),title+" →",false);};
        string tools;
        auto includes=[&](string_view part){return note.title.find(part)!=string::npos;};
        if (includes("タマゴ") || includes("入手")) tools+=Choice(EggPlannerURL(),say("孵化试算","孵化試算","孵化の試算")+" →",false);
        if (includes("編成") || includes("装備") || includes("ダメージ") || includes("アニマ"))
            tools+=shortcut("squad",SquadName())+shortcut("train",TrainName());
        if (includes("ファイト")) tools+=shortcut("duel",DuelName());
        if (includes("売値") || includes("生産")) tools+=shortcut("sell",SaleTitle())+Choice(Link("work"),Label("work")+" →",false);
        if (includes("ステラカード")) tools+=Choice(LifeUrl({life::Card,0}),LifeSection(life::Card)+" →",false)+shortcut("make",MakeName());
        if (includes("生産")) tools+=Choice(LifeUrl({life::Crop,0}),LifeSection(life::Crop)+" →",false)+shortcut("tech",ResearchName());
        if (includes("出現") || includes("日課")) tools+=Choice(MapTarget(),Label("map")+" →",false);
        if (!tools.empty()) out+="<nav class=atlas-links>"+tools+"</nav>";
        auto term=web::heroes::detail::Fold(f.within);
        out+="<div id=sheet-match>"+LabSearch();
        string groups;
        std::size_t i=0,visible=0;
        while (i+2<fields.size()) {
            if (fields[i].first!="sheet" || fields[i+1].first!="columns") break;
            const auto& title=fields[i].second;
            auto heads=LabSplit(fields[i+1].second);
            std::size_t start=i+2,end=start;
            while (end<fields.size() && fields[end].first=="row") ++end;
            if (heads.empty() || start==end) break;
            bool all=LabHit(title,term) || LabHit(fields[i+1].second,term);
            std::vector<std::size_t> kept;
            for (auto r=start;r<end;++r)
                if (all || LabHit(fields[r].second,term,fields[i+1].second)) kept.push_back(r);
            if (kept.empty()) {i=end;continue;}
            const auto& preview=fields[kept.front()].second;
            auto hint=preview.substr(0,preview.find('|'));
            if (hint.size()>57 || title.find(hint)!=string::npos) hint.clear();
            auto label="<span>"+Escape(title);
            if (!hint.empty()) label+=" <small>"+Escape(hint)+"</small>";
            string fragment;
            fragment+="<details class=\"atlas-skill lab-unit\""+((!visible || (!term.empty() && visible<12))?" open"s:""s)+"><summary>"+label+
                "</span><small class=lab-count>"+to_string(kept.size())+"</small></summary><table><thead><tr>";
            for (auto head:heads) fragment+="<th scope=col>"+Escape(head)+"</th>";
            fragment+="</tr></thead><tbody>";
            for (auto r:kept) {
                auto line=LabSplit(fields[r].second);
                if (line.size()!=heads.size()) continue;
                fragment+="<tr>";
                for (std::size_t col=0;col<line.size();++col) {
                    auto value=LabCell(line[col],col==0 && end-start<=14,heads[col]);
                    if (col==1 && heads[0]=="主軸" && heads[1].find("仲間")!=string_view::npos) {
                        auto plus=line[1].find("＋");
                        if (plus!=string_view::npos && line[1].rfind("＋")==plus) {
                            value+=FieldLinks(string(line[0])+" · "+string(line[1]),"lineup",true);
                        }
                    }
                    fragment+="<td data-col=\""+Escape(heads[col])+"\">"+value+"</td>";
                }
                fragment+="</tr>";
            }
            fragment+="</tbody></table></details>";
            groups+=fragment;
            visible+=kept.size();
            i=end;
        }
        if (!term.empty()) out+="<p class=atlas-meta>"+(visible?say(
            "匹配 "+to_string(visible)+" 条","匹配 "+to_string(visible)+" 條",to_string(visible)+" 件見つかりました"):
            say("本页没有匹配的行。可以输入名称或原表中的数值。","本頁沒有符合的資料。可以輸入名稱或原表中的數值。",
                "このページに一致する行がありません。名前または表の数値で検索できます。"))+"</p>";
        return out+groups+"</div></div>";
    }
