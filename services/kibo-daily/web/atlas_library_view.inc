#include "atlas_hatch_view.inc"

    string Grades(string_view text) const {
        string out;
        constexpr string_view gap="　",divider=" · ";
        while (!text.empty()) {
            const auto end=text.find(gap);
            const auto item=text.substr(0,end);
            const auto mid=item.find(divider);
            if (mid==string_view::npos) out+="<div><dd>"+Escape(item)+"</dd></div>";
            else out+=Summary(Escape(item.substr(0,mid)),Escape(item.substr(mid+divider.size())));
            if (end==string_view::npos) break;
            text.remove_prefix(end+gap.size());
        }
        return "<dl class=family-grades>"+out+"</dl>";
    }
    string BookRows(library::Kind k) const {
        const auto& key=library::paths[k];
        auto which=f.collection.empty() || f.book=="all" ? Primary(k) : f.collection;
        if (f.collection.empty() && (!Sheet(which)[k] ||
                (f.entry && !library::Find(Sheet(which),k,f.entry)))) {
            for (auto other:{"table","guide","wiki","hub"}) {
                if (Sheet(other)[k] && (!f.entry || library::Find(Sheet(other),k,f.entry))) {
                    which=other;
                    break;
                }
            }
        }
        const auto& sheet=Sheet(which)[k];
        string lead=f.book=="all" ? ""s : SheetMenu(k,which);
        if (!sheet) {
            if (f.book=="all") return {};
            return lead+(k==library::Egg && f.entry ? PendingRecord("egg",f.entry):Empty());
        }
        const bool fromGuide=which=="guide";
        const bool guideJP=lang==2;
        if (f.entry || !f.reference.empty()) {
            const auto id=f.entry;
            auto* row=library::Find(Sheet(which),k,id);
            if (!f.reference.empty()) {
                auto note=sheet->notes.find(f.reference);
                if (note!=sheet->notes.end()) row=&note->second;
            }
            if (!row) return lead+(k==library::Egg && id?PendingRecord("egg",id):Empty());
            const auto* sourceRow=row;
            library::Row translated;
            if (which=="table" || (lang==1 && which=="hub")) {
                translated=*row;
                translated.name=TitleFor(k,id,*row);
                translated.category=Ink(row->category);
                translated.effect=which=="table"?LocalEffect(k,id,*row):Ink(row->effect);
                if (which=="table" && lang<3) if (auto* local=LocalName(k,id);local && !local->category.empty())
                    translated.category=Ink(local->category);
                row=&translated;
            }
            auto icon=IconPath(k,id,*row);
            string out=lead+"<section class=\"atlas-focus atlas-stock\">";
            if (!icon.empty()) out+="<figure class=atlas-media>"+Photo(icon,132)+"</figure>";
            out+="<div><h2>"+Escape(row->name)+"</h2><p class=atlas-meta>"+
                SheetName(which)+(id ? " · #"+to_string(id) : ""s)+"</p>";
            if (!row->category.empty()) out+="<p>"+Escape(row->category)+"</p>";
            if (k==library::Talent || (k==library::Factor && fromGuide)) out+="<p>Lv."+to_string(row->rank)+"</p>";
            if (k==library::Factor && id) out+="<p>"+say("因子评分","因子評分","因子スコア")+" "+Confirmed("factor",id,"factorScore",to_string(row->score))+"</p>";
            if (k==library::Factor && which=="wiki" && !row->effect.empty())
                out+=Grades(row->effect);
            else if (!row->effect.empty()) {
                auto prefix=fromGuide && k==library::Gear ? say("主属性上限","主屬性上限","メインステータス上限")+"  " :
                    fromGuide && k==library::Item ? say("获取来源","取得來源","入手方法")+"  " : ""s;
                out+="<p>"+prefix+Escape(row->effect)+"</p>";
            }
            if (k==library::Item || k==library::Egg) {
                auto place=Locate(key,id);
                if (!place.empty()) out+="<nav class=atlas-links>"+place+"</nav>";
            }
            if (which=="table" && lang<3 && bool(lang==2)!=Japanese() && !sourceRow->effect.empty() &&
                row->effect!=Ink(sourceRow->effect)) {
                out+="<details class=atlas-skill><summary>"+SheetName(which)+" · "+
                    say("原文","原文","原文")+"</summary><p>"+Escape(sourceRow->effect)+"</p></details>";
            }
            out+="</div></section>";
            if (k==library::Egg) out+=EggStudy(id,*row,fromGuide);
            else if (!row->pool.empty()) {
                out+="<div class=atlas-path>";
                for (int pet:row->pool) out+=PetAnchor(pet);
                out+="</div>";
            }
            if (k==library::Talent || (k==library::Factor && fromGuide)) {
                out+="<h3>"+say("各等级效果","各等級效果","レベルごとの効果")+"</h3><ul class=atlas-notes>";
                for (const auto& [n,r]:sheet->rows) if (r.group==row->group) {
                    auto effect=which=="table"?LocalEffect(k,n,r):r.effect;
                    if (effect.empty()) if (auto* p=library::Find(Sheet("table"),k,n);p)
                        effect=SheetName("table")+" · "+p->effect;
                    out+="<li>"+Choice(Link(key,n,which),Escape(which=="table"?TitleFor(k,n,r):Ink(r.name))+" · "+to_string(r.rank),n==id)+
                        "<span>"+Escape(Ink(effect))+"</span></li>";
                }
                out+="</ul>";
                if (k==library::Talent) {
                    out+="<details class=atlas-skill><summary>"+
                        say("查看获取时的家园天赋分布","查看取得時的家園天賦分佈","入手時の才能の内訳")+
                        "</summary>"+LaborRoutes(f,0,0,true)+"</details>";
                    for (const auto& job:workTitles) if (job.id==row->extra)
                        out+="<details class=atlas-skill><summary>"+say(job.cn,job.tw,job.ja)+
                            say(" · 捕捉和孵化评分"," · 捕捉和孵化評分"," · 捕獲・孵化時の作業評価")+
                            "</summary>"+LaborRoutes(f,0,job.id)+"</details>";
                }
            }
            if (k==library::Factor && row->extra>0 && which=="table")
                out+="<p>"+say("突变目标","突變目標","変異先")+" · "+Labelled(k,row->extra)+"</p>";
            if (id && (k==library::Talent || k==library::Factor)) {
                string links;
                if (const auto* v=Growth()) for (const auto& [pet,p]:v->pets) {
                    auto contains=[](const auto& ids,int needle){return std::find(ids.begin(),ids.end(),needle)!=ids.end();};
                    const bool found=k==library::Talent ? contains(p.jobs,row->group) : contains(p.recommended,id) ||
                        contains(p.innate,id) || contains(p.special,id);
                    if (found && atlas::Find(data.pets,pet,f.region)) links+=PetAnchor(pet,false);
                }
                if (!links.empty()) out+="<details class=atlas-skill><summary>"+say("关联奇波","關聯奇波","関連キボ")+
                    "</summary><div class=atlas-links>"+links+"</div></details>";
            }
            string originals;
            auto origin=[&](const string& site,const library::Row& r,const string& url) {
                auto text="<b>"+Escape(r.name)+"</b><small>"+site;
                if (!r.category.empty()) text+=" · "+Escape(r.category);
                return Attribution(url,text+"</small>");
            };
            if (id) for (bool jp:{false,true}) {
                if (auto* r=library::Find(data.library.game[jp],k,id))
                    originals+=origin(jp?"JP":"CN",*r,"https://github.com/X-Zero-L/AzurPromiliaData/blob/main/"+
                        string(jp?"JP":"CN")+"/tables/"+string(library::tables[k])+".json");
                if (auto* r=library::Find(data.library.guide[jp],k,id))
                    originals+=origin(jp ? "Ennead · 日本語" : "Ennead · EN",*r,
                        library::GuideUrl(k,jp)+"/"+r->slug);
            }
            if (k==library::Item || k==library::Factor || k==library::Gear) {
                for (std::size_t i=0;i<library::languages.size();++i) {
                    if (const auto& src=data.library.wiki[i][k]) {
                        const auto* item=library::Find(data.library.wiki[i],k,id);
                        if (!f.reference.empty() && which=="wiki" && src->notes.contains(f.reference))
                            item=&src->notes.at(f.reference);
                        if (item) originals+=origin("Wiki · "+string(library::languages[i]),*item,library::WikiUrl(k,i));
                    }
                }
            }
            if (fromGuide && !id && !row->slug.empty())
                originals+=origin(SheetName(which),*row,library::GuideUrl(k,guideJP)+"/"+row->slug);
            if (!originals.empty()) out+="<details class=atlas-skill><summary>"+
                say("各版名称对照","各版名稱對照","各版の名称を比較")+
                "</summary><div class=atlas-aliases>"+originals+"</div></details>";
            if (k==library::Item || k==library::Gear) {
                if (k==library::Item) if (auto trade=SaleFrom(id);!trade.empty()) out+="<nav class=atlas-links>"+trade+"</nav>";
                if (auto trial=StrikeLink(k==library::Gear?"gear":"item",id);!trial.empty()) out+="<nav class=atlas-links>"+trial+"</nav>";
                if (k==library::Gear) out+=BlueprintFrom(id);
                if (k==library::Item && id>=1600031 && id<=1600035)
                    out+="<nav class=atlas-links>"+TideLink(id)+"</nav>";
                if (k==library::Item && id>=400000 && id<=400003)
                    out+="<nav class=atlas-links>"+Choice(ToolAddress("xp"),ExperienceName()+" →",false)+"</nav>"+LevelsJump(false);
                if (k==library::Item) out+=DropSources(id);
                out+=Workshop(k,id,*row,which);
                out+=JourneyRelations(key,id,row->name);
            }
            if (k==library::Factor) out+=BreedingGuide();
            if (k==library::Talent) out+=WorkLinks(row->category);
            return out;
        }
        std::vector<Card> list;
        const bool byTag=which=="hub" && !f.q.empty() && Categories(k).contains(f.q);
        auto card=[&](const library::Row& row,int id,string_view ref) {
            if (byTag && !InTag(row,f.q)) return;
            auto name=which=="table" || (lang==1 && which=="hub") ? TitleFor(k,id,row) : row.name;
            auto* local=which=="table"?LocalName(k,id):nullptr;
            if (!Match(name) && !Match(row.name) && !Match(row.category) && !Match(row.effect) && !Match(ref) &&
                (!local || (!Match(Ink(local->category)) && !Match(Ink(local->effect)))) &&
                (lang!=1 || (!Match(Ink(row.category)) && !Match(Ink(row.effect)))) &&
                (!id || !Match(to_string(id)))) {
                bool found=false;
                for (const auto* records:{&data.library.game,&data.library.guide})
                    for (const auto& shelf:*records)
                        if (auto* r=library::Find(shelf,k,id);r && Match(r->name)) found=true;
                if (!found && !HubMatch(k,id)) return;
            }
            auto meta=which=="table" ? Ink(local && !local->category.empty()?local->category:row.category) : row.category;
            if (k==library::Talent) meta+=" · Lv."+to_string(row.rank);
            else if (id) meta+=(meta.empty() ? "" : " · "s)+"#"+to_string(id);
            if (which=="hub") meta=to_string(row.rank)+"★ · "+Ink(meta);
            if (meta.empty()) meta=SheetName(which);
            list.push_back({Link(key,id,which,ref),name,meta,Photo(IconPath(k,id,row)),
                k==library::Talent ? &row : nullptr});
        };
        for (const auto& [id,row]:sheet->rows) card(row,id,{});
        for (const auto& [ref,row]:sheet->notes) card(row,0,ref);
        if (f.book=="all" && !query.empty() && (k==library::Item || k==library::Gear)) {
            const auto& hub=Sheet("hub")[k];
            if (hub) {
                auto primary=which;
                which="hub";
                for (const auto& [id,row]:hub->rows) if (!sheet->rows.contains(id)) card(row,id,{});
                for (const auto& [ref,row]:hub->notes) card(row,0,ref);
                which=primary;
            }
        }
        if (f.book!="all" && which=="hub") lead+=HubTopics(k);
        if (f.book!="all" && k==library::Gear && which!="hub") lead+=SetPicker();
        if (f.book!="all" && k==library::Factor) lead+=BreedingGuide();
        if (f.book!="all" && k==library::Talent) lead+=WorkLinks();
        return lead+Cards(key,list);
    }

    string Heroes(bool anima) const {
        auto book=anima ? "anima" : "hero";
        auto region=f.region;
        if (f.entry) {
            std::map<string_view,int> names;
            auto materials=[&](string_view parts,string_view source) {
                auto& rows=data.library.game[source=="jp"][library::Item];
                if (names.empty() && rows) for (const auto& [id,item]:rows->rows) {
                    auto [pos,unique]=names.try_emplace(item.name,id);
                    if (!unique) pos->second=0;
                }
                string links;
                while (!parts.empty()) {
                    auto end=parts.find(" · ");
                    auto token=parts.substr(0,end);
                    auto split=token.rfind(" × ");
                    auto name=token.substr(0,split);
                    int id=name.starts_with("#")?readings::Number(name.substr(1)):names.contains(name)?names.at(name):0;
                    if (!links.empty()) links+=" · ";
                    if (id && rows && rows->rows.contains(id) && split!=token.npos)
                        links+=Labelled(library::Item,id)+Escape(token.substr(split));
                    else links+=Escape(Ink(token));
                    if (end==parts.npos) break;
                    parts.remove_prefix(end+string_view(" · ").size());
                }
                return links;
            };
            auto out=web::heroes::Render(data.heroes,anima,f.entry,region,language,f.language,f.theme,materials,
                Confirmed(anima?"anima":"hero",f.entry,"stars",{}));
            if (out.empty()) return CommunityPreview(book,f.entry);
            auto next=TopicFilter(f,12);
            next.category=anima ? 9 : 1;
            next.item=f.entry;
            string stats="<nav class=atlas-links>"+Choice(Url(next,"view"),say("查抽卡统计","查抽卡統計","ガチャ集計"),false);
            stats+=Choice(ToolAddress(),say("限定观测预算","限定觀測預算","限定観測の計画"),false);
            if (anima) {
                next.source=13;
                stats+=Choice(SoulURL(f.entry),SoulName()+" →",false);
                out+=SoulPreview(f.entry);
                stats+=Choice(Url(next,"view"),say("查记忆拆封","查記憶拆封","記憶開封の集計"),false);
            } else if (const auto* v=Growth();v && v->outfits.contains(f.entry)) {
                out+="<h3>"+say("分阶段装备","分階段裝備","育成段階別の装備")+"</h3><p class=atlas-meta>"+
                    SheetName("table")+" · "+say("游戏推荐方案","遊戲推薦方案","ゲーム内の推奨例")+"</p>";
                for (auto& group:v->outfits.at(f.entry)) {
                    out+="<details class=atlas-skill><summary>Lv."+to_string(group.level)+" · "+Escape(Ink(group.name))+
                        "</summary><div class=atlas-path>";
                    for (int id:group.gear) {
                        auto* row=Linked(library::Gear,id);
                        if (row) out+="<a href=\""+AtlasUrl(f,"gear",id)+"\">"+Photo(IconPath(library::Gear,id,*row),58)+
                            "<span>"+Escape(TitleFor(library::Gear,id,*row))+"</span></a>";
                    }
                    out+="</div></details>";
                }
            }
            if (!anima) stats+=Choice(RateURL(f.entry),RatingTitle()+" →",false)+Develop({f.entry,0,0})+Choice(ToolAddress("xp"),ExperienceName()+" →",false);
            return stats+BattleJump(f.entry)+(anima ? ""s : RelatedPlans(f.entry))+"</nav>"+BattleDetails(f.entry)+out+(anima ? ""s : SourceEntity(f.entry)+PartnerNote(f.entry)+LevelsJump(false)+CharacterTraining(f.entry)+JourneyRelations("hero",f.entry));
        }
        std::vector<Card> list;
        for (const auto& item:web::heroes::List(data.heroes,anima,language,f.q,region))
            list.push_back({Link(book,item.id),item.name,"#"+to_string(item.id),Photo(item.icon)});
        if (data.matches) for (const auto& [key,subject]:data.matches->objects) {
            if (key.first!=book || subject.articles.empty() || !Match(subject.search) ||
                web::heroes::detail::Game(data.heroes,"cn",key.second) ||
                web::heroes::detail::Game(data.heroes,"jp",key.second) ||
                web::heroes::detail::Fallback(key.second) ||
                web::heroes::detail::SourceAt(data.heroes,anima?2:0,key.second)) continue;
            auto* wiki=Preferred(subject,"wiki");
            auto name=wiki ? wiki->note->title : string(subject.Name(lang));
            auto img=key.second==101006 && wiki ? Photo("https://azurpromiliawiki.net/img/avatar/101006.webp") : ""s;
            list.push_back({Link(book,key.second),name,say("社区预览","社群預覽","先行情報")+" · #"+to_string(key.second),img});
        }
        return Cards(book,list)+(f.book=="all" ? ""s : web::heroes::Notes(data.heroes,anima,region,language));
    }
    string BadgeSource() const {
        using namespace web::honors;
        const auto& reference=data.honors;
        string out="<details class=atlas-skill><summary>"+say("核对各站收录与版本","核對各站收錄與版本","各サイトの収録範囲を比較")+
            "</summary><nav class=atlas-links>";
        string count=reference.archived ? " "+to_string(reference.archived) : ""s;
        out+=Attribution("https://nod.wiki/zh-cn/azur-promilia/wiki?az=world-achievement","Nod Wiki");
        out+=Attribution(string(archive),"星原档案室"+count+"")+Attribution(string(archiveJP),"星原資料室 · 日本語");
        constexpr std::array names{"蓝色星原 Wiki","藍色星原 Wiki","Hideout Guides"};
        for (std::size_t i=0;i<links.size();++i) {
            const auto& g=reference.guides[i];
            auto rows=g ? " "+to_string(g->badges.size()) : ""s;
            out+=Attribution(string(links[i]),string(names[i])+rows+"");
        }
        return out+"</nav><p class=atlas-meta>"+say("各站版本不同。这里只计可核对的条目，同一成就的多语名称只计一次。档案室日文页采用中国版资料。",
            "各站版本不同。只計可核對的條目，同一成就的多語名稱只計一次。資料室日文頁採中國版資料。",
            "掲載版はサイトごとに異なり、同じ実績の別言語名は重複集計しません。星原資料室の日本語版は中国版の資料です。")+
            "</p></details>";
    }
    string Milestones(int points) const {
        const auto& book=data.honors.guides;
        auto guide=book[lang==1 ? 1 : lang==3 ? 2 : 0];
        const auto* v=Growth();
        std::map<int,string> rewards;
        if (guide && lang!=2) rewards=guide->rewards;
        const bool published=v && !v->prizes.empty();
        if (published) for (const auto& [threshold,items]:v->prizes) {
            if (lang==3 && rewards.contains(threshold)) continue;
            string names;
            for (const auto& [_,item]:items)
                names+=(names.empty() ? "" : " · "s)+Ink(item.first)+" ×"+Format(item.second);
            rewards[threshold]=names;
        }
        if (rewards.empty() && guide) rewards=guide->rewards;
        if (rewards.empty()) return {};
        const int value=f.achievementPoints;
        const auto unit=say(" 点"," 點"," pt");
        const auto selected=library::detail::Positive(query);
        const auto next=rewards.upper_bound(value);
        const bool checked=value>=0;
        string out="<details class=\"atlas-skill honor-plan\" id=milestones"+
            string(checked || rewards.contains(selected) ? " open" : "")+"><summary>"+
            say("按成就点查下一档奖励","按成就點查下一檔獎勵","次のポイント報酬を調べる")+
            " · "+to_string(rewards.size())+"</summary>";
        out+="<form method=get class=prize-lookup action=\"/atlas#milestones\">"+
            Hidden("region",f.region)+Hidden("book","achieve")+Hidden("edition",language)+Hidden("lang",f.language);
        if (f.collection=="journal") out+=Hidden("list","journal");
        if (!f.theme.empty()) out+=Hidden("theme",f.theme);
        if (f.period!=7) out+=Hidden("period",to_string(f.period));
        if (!f.day.empty()) out+=Hidden("day",f.day);
        if (f.demo) out+=Hidden("demo","1");
        if (!f.q.empty()) out+=Hidden("q",f.q);
        if (f.page>1) out+=Hidden("page",to_string(f.page));
        out+="<label>"+say("当前成就点","目前成就點","現在の実績ポイント")+
            "<input name=points type=number min=0 max=1000000 required inputmode=numeric value=\""+
            (checked ? to_string(value) : ""s)+"\"></label><button type=submit>"+say("查看","查看","確認")+"</button>";
        if (checked) {
            auto reset=f;reset.achievementPoints=-1;
            out+=Choice(AtlasUrl(reset,"achieve",0,true),say("清空","清空","クリア"),false);
        }
        out+="</form>";
        if (checked) {
            out+="<div class=prize-next role=status>";
            if (next==rewards.end())
                out+=say("已达到资料中的最高档","已達到資料中的最高檔","掲載された最高ラインに到達")+" · "+
                    Format(rewards.rbegin()->first)+unit;
            else out+=say("还差 ","還差 ","あと ")+"<b>"+Format(next->first-value)+unit+"</b> · "+
                Format(next->first)+unit+"<strong>"+Escape(next->second)+"</strong>";
            out+="</div>";
        }
        out+="<p class=atlas-meta>"+(published && lang!=3 ? SheetName("table") :
            (lang==3 ? "Hideout Guides"s : "蓝色星原 Wiki"s))+" · "+
            say("按成就点对照奖励，未读取领取记录。","按成就點對照獎勵，未讀取領取紀錄。",
                "ポイントに応じた参考報酬です。受け取り履歴は参照しません。")+"</p>";
        if (rewards.rbegin()->first>points) out+="<p class=atlas-meta>"+
            say("最高奖励档高于目前收录条目的点数合计。","最高獎勵高於目前收錄條目的點數合計。",
                "最高報酬には収録実績の合計より多くのポイントが必要です。")+"</p>";
        out+="<dl class=prize-map>";
        for (const auto& [pt,items]:rewards) {
            const bool hot=checked ? next!=rewards.end() && pt==next->first : pt==selected;
            out+=string(hot ? "<div class=next>" : "<div>")+"<dt>"+Format(pt)+unit+"</dt><dd>"+Escape(items)+"</dd></div>";
        }
        out+="</dl>";
        if (published) out+=Credit("X-Zero-L · AzurPromiliaData");
        return out+"</details>";
    }
    string BadgeRelations(int id) const {
        // Use the Chinese objective only to join languages on the same
        // published ID. Visible titles still come from the selected edition.
        const auto& cn=data.growth.volumes[0];
        if (!cn || !cn->badges.contains(id)) return {};
        const auto& text=cn->badges.at(id).objective;
        auto has=[&](string_view token){return text.find(token)!=string::npos;};
        string choices,subjects;
        for (auto& job:workTitles) if (has(string(job.cn)+"工种评分")) {
            if (station::Column(job.id)>=0) choices+=Choice(StaffBranch(station::Column(job.id)+1,0,2),StaffTitle(),false);
            if (const auto* r=JobRecord(job.id))
                choices+=Choice(Link("work",0,"guide",r->key),say(job.cn,job.tw,job.ja)+" · "+Label("work"),false);
            choices+=Choice(AtlasUrl(f,"talent"),Label("talent"),false);
            subjects+="<details class=atlas-skill><summary>"+
                say("看获取时的工种评分","查看取得時的工種評分","入手時の作業スコアを見る")+
                " · "+say(job.cn,job.tw,job.ja)+"</summary>"+LaborRoutes(f,0,job.id)+"</details>";
        }
        if (id/10000==402 || id/10000==501 || id/10000==503 || id/10000==104) {
            std::map<string,int> names;
            for (const auto& pet:atlas::All(data.pets,f.region)) {
                auto name=atlas::Title(data.pets,pet,f.region,"zh-CN");
                if (name.size()<6 || !has(name)) continue;
                if (!names.emplace(name,pet.id).second) names[name]=0;
            }
            for (const auto& [name,pet]:names) if (pet) {
                const bool nested=std::any_of(names.begin(),names.end(),[&](const auto& other){
                    return other.first!=name && other.first.find(name)!=string::npos;
                });
                if (!nested) choices+=PetAnchor(pet,false);
            }
        }
        if (has("使用") || has("携带") || has("角色")) {
            for (auto& c:web::heroes::List(data.heroes,false,"zh-CN",{},"cn")) {
                if (c.name.size()<6 || !has(c.name)) continue;
                auto title=Ink(c.name);
                for (auto& other:web::heroes::List(data.heroes,false,language,{},f.region))
                    if (other.id==c.id) {title=other.name;break;}
                choices+=Choice(AtlasUrl(f,"hero",c.id),Escape(title),false);
            }
        }
        auto link=[&](string_view key){choices+=Choice(AtlasUrl(f,key),Label(key),false);};
        if (has("阅读") || has("书籍")) link("reading");
        if (has("装备") || has("武器")) link("gear");
        if (has("派驻") || has("工种评分")) link("home");
        if (has("交易站") || has("出售") || has("卖出")) link("trade");
        if (has("孵化") || has("奇波蛋")) link("egg");
        if (has("料理") || has("烹饪")) link("food");
        if (has("制作") || has("制造") || has("打造") || has("建筑")) link("farm");
        if (has("收集") || has("采集") || has("野外") || has("挖掘")) link("field");
        if (has("因子")) link("factor");
        if (has("升级") || has("升至")) link("study");
        if (has("编队")) link("team");
        if (has("通关") || has("挑战")) link("stage");
        if (has("星结") && has("奇波") && choices.empty()) link("kibo");
        if (has("失手击倒") || has("星结") || has("孵化")) {
            const bool hatched=has("孵化"),down=has("失手击倒");
            auto next=TopicFilter(f,hatched?-5:down?7:-2);
            choices+=Choice(Url(next,"view"),say("玩家实测","玩家實測","投稿集計")+" · "+SourceName(next),false);
        }
        if (choices.empty()) return {};
        return "<nav class=\"atlas-links badge-jumps\">"+choices+"</nav>"+subjects;
    }
    string BadgeHint(int id) const {
        if (lang>=2) return {};
        string tip,links;
        switch (id) {
            case 1040001: case 1040002:
                tip="这两项都需要找阅读物。可先查附近的书，再对照收藏里的缺项。";
                links=Locate("place",6)+Choice(AtlasUrl(f,"reading"),Label("reading")+" →",false);
                break;
            case 1040003:
                tip="玩家反馈计数看云游商店首页的精品。先核对页面和成就进度，以免多花货币。";
                links=Choice(AtlasUrl(f,"trade"),Label("trade")+" →",false);
                break;
            case 1040005:
                tip="玩家在新芽山谷西南的菜鸡首领处测试过，记录的是全队战败次数。";
                links=Choice(MapTarget(),Label("map")+" →",false);
                break;
            case 1040006:
                tip="从菜单打开帕米邮局，再点几下画面上咕咕的帽子。";
                break;
            case 2010010: case 2010011: case 2010012:
                tip="留意宿舍服饰专属的交互选项。有些服饰要进入对应场景才能看到。";
                break;
            case 2040003: case 2040004:
                tip="拿到金色作物却没涨进度时，试着在田里手动收获，再确认成就计数。";
                links=Choice(PlanURL("home",0,"staff"),Ink("家园派驻")+" →",false);
                break;
            default: return {};
        }
        return "<aside class=field-hint><b>"+Ink("玩家实测线索")+"</b><p>"+Escape(Ink(tip))+
            "</p><nav class=atlas-links>"+links+Attribution("https://www.taptap.cn/moment/878385765464146400",
                "洛可可 · TapTap")+"</nav></aside>";
    }
#include "atlas_medals.inc"
    string Badges() const {
        const auto* v=Growth();
        auto guide=data.honors.guides[lang==1 ? 1 : lang==3 ? 2 : 0];
        if (!v && !guide) return f.book=="all" ? ""s : BadgeSource()+Empty();
        auto source=lang==2 ? web::honors::archiveJP : web::honors::archive;
        auto label=lang==2 ? "星原資料室 · 日本語" : lang==1 ? "星原檔案室" : "星原档案室";
        using Badge=web::growth::Badge;
        auto localized=[&](int id,const Badge& b) {
            if (lang!=2 && guide && guide->badges.contains(id)) {
                auto named=guide->badges.at(id);
                named.medal=b.medal;named.target=b.target;named.points=b.points;
                return named;
            }
            if (lang==2 && data.growth.volumes[1] && data.growth.volumes[1]->badges.contains(id)) {
                auto named=data.growth.volumes[1]->badges.at(id);
                named.medal=b.medal;named.target=b.target;named.points=b.points;
                return named;
            }
            return Badge{Ink(b.name),Ink(b.objective),Ink(b.group),Ink(b.category),b.points,b.medal,b.target};
        };
        auto browse=[&](const string& q,const string& caption,const string& meta={}) {
            auto group=f;
            group.q=q;group.page=1;
            auto url=AtlasUrl(group,"achieve",0,true);
            url.replace(url.rfind('#'),string::npos,"#entries");
            return Choice(url,Escape(caption)+(meta.empty() ? ""s:"<small>"+Escape(meta)+"</small>"),q==f.q);
        };
        auto& badges=v ? v->badges : guide->badges;
        if (f.entry) {
            auto it=badges.find(f.entry);
            if (it==badges.end()) return Empty()+BadgeSource();
            auto b=localized(it->first,it->second);
            auto extra=(!guide || !guide->badges.contains(it->first));
            string out="<section class=\"atlas-focus medal\"><div><h2>"+Escape(b.name)+"</h2><p class=atlas-meta>"+
                MedalTag(b.medal)+" "+browse(b.category,b.category)+" · "+browse(b.group,b.group)+" · +"+to_string(b.points)+
                say(" 成就点"," 成就點"," 実績ポイント")+"</p><p>"+Escape(b.objective)+
                "</p><nav class=atlas-links>"+Attribution(string(source)+"/"+to_string(f.entry),string(label)+" #"+to_string(f.entry)+"");
            if (!extra && lang!=2) {
                auto ref=lang==1 ? 1 : lang==3 ? 2 : 0;
                out+=Attribution(string(web::honors::links[ref]),lang==3?"Hideout Guides":"Wiki");
            }
            out+="</nav></div></section>";
            out+="<nav class=atlas-links>"+Choice(CheckURL(true,{},f.entry),say("在清单中勾选","在清單中勾選","チェックリストへ")+" →",false)+"</nav>";
            return out+BadgeRelations(f.entry)+BadgeConnections(f.entry)+BadgePlan(f.entry,b)+BadgeHint(f.entry)+BadgeSource();
        }
        std::vector<Card> rows;
        std::map<string,std::pair<int,int>> totals;
        std::array<int,4> medals{};
        const bool ledger=f.collection=="journal";
        std::vector<std::pair<int,Medal>> marks;
        int sum=0,rank=0;
        for (int i=1;i<=3;++i)
            if (f.q==("★"+to_string(i))) rank=i;
        for (const auto& [id,entry]:badges) {
            const auto b=localized(id,entry);
            auto& group=totals[b.category];++group.first;group.second+=b.points;
            sum+=b.points;
            if (b.medal>=1 && b.medal<=3) ++medals[b.medal];
            auto matched=[&](auto& row) {
                return Match(row.name) || Match(row.objective) || Match(row.category) || Match(row.group);
            };
            if (rank && rank!=b.medal) continue;
            bool byMedal=rank!=0;
            if (!byMedal && !Match(to_string(id)) && !matched(b) && !matched(entry)) {
                bool found=false;
                for (auto& e:data.growth.volumes) if (e && e->badges.contains(id) && matched(e->badges.at(id))) found=true;
                for (auto& e:data.honors.guides) if (e && e->badges.contains(id) && matched(e->badges.at(id))) found=true;
                if (!found) continue;
            }
            if (ledger) marks.emplace_back(id,b);
            else rows.push_back({Link("achieve",id),b.name,b.group+" · +"+to_string(b.points),MedalTag(b.medal)});
        }
        if (f.book=="all") return Cards("achieve",rows);
        string intro="<header class=honor-intro><h2>"+say("已收录 ","已收錄 ","収録 ")+to_string(badges.size())+
            say(" 项，共 "," 項，共 "," 件、合計 ")+Format(sum)+say(" 点"," 點"," pt")+"</h2><p>"+
            say("每项的分值不同。可按名称、条件、分类或编号查找。","每項分值不同。可按名稱、條件、分類或編號查找。",
                "実績ごとにポイントが異なります。実績名・条件・分類・番号で検索できます。")+"</p></header>";
        intro+="<nav class=\"atlas-links honor-modes\">"+Choice(CheckURL(false,f.q),say("图鉴","圖鑑","図鑑"),!ledger)+
            Choice(CheckURL(true,f.q),Icon(Glyph::BookOpen)+say("勾选清单","勾選清單","チェックリスト"),ledger);
        for (int n:{3,2,1}) if (medals[n]) intro+=Choice(CheckURL(ledger,"★"+to_string(n)),MedalTag(n)+" "+to_string(medals[n]),rank==n);
        intro+="</nav>";
        string nav="<nav class=honor-groups>"+browse("",say("全部","全部","すべて"));
        for (auto& [name,n]:totals) nav+=browse(name,name,to_string(n.first)+say(" 项"," 項"," 件")+" · "+to_string(n.second)+say(" 点"," 點"," pt"));
        nav+="</nav>";
        if (ledger) return intro+nav+Milestones(sum)+BadgeJournal(marks)+BadgeSource();
        if (rows.empty() && guide && guide->rewards.contains(library::detail::Positive(query)))
            return intro+nav+Milestones(sum)+BadgeSource();
        return intro+nav+Milestones(sum)+Cards("achieve",rows)+BadgeSource();
    }
