
    string BookRows(library::Kind k) const {
        const auto& key=library::paths[k];
        auto which=f.collection.empty() || f.book=="all" ? Primary(k) : f.collection;
        if (f.collection.empty() && (!Sheet(which)[k] ||
                (f.entry && !library::Find(Sheet(which),k,f.entry)))) {
            for (auto other:{"table","guide","wiki"}) {
                if (Sheet(other)[k] && (!f.entry || library::Find(Sheet(other),k,f.entry))) {
                    which=other;
                    break;
                }
            }
        }
        const auto& sheet=Sheet(which)[k];
        string lead=f.book=="all" ? ""s : SheetMenu(k,which);
        if (!sheet) return f.book=="all" ? ""s : lead+Empty();
        const bool fromGuide=which=="guide";
        const bool guideJP=lang==2 || (lang<2 && f.region=="jp");
        if (f.entry || !f.reference.empty()) {
            const auto id=f.entry;
            auto* row=library::Find(Sheet(which),k,id);
            if (!f.reference.empty()) {
                auto note=sheet->notes.find(f.reference);
                if (note!=sheet->notes.end()) row=&note->second;
            }
            if (!row) return lead+Empty();
            auto icon=IconPath(k,id,*row);
            string out=lead+"<section class=\"atlas-focus atlas-stock\">";
            if (!icon.empty()) out+="<figure class=atlas-media>"+Photo(icon,132)+"</figure>";
            out+="<div><h2>"+Escape(row->name)+"</h2><p class=atlas-meta>"+
                SheetName(which)+(id ? " · #"+to_string(id) : ""s)+"</p>";
            if (!row->category.empty()) out+="<p>"+Escape(row->category)+"</p>";
            if (k==library::Talent || (k==library::Factor && fromGuide)) out+="<p>Lv."+to_string(row->rank)+"</p>";
            if (k==library::Factor && id) out+="<p>"+say("因子评分","因子評分","因子スコア")+" "+to_string(row->score)+"</p>";
            if (!row->effect.empty()) {
                auto prefix=fromGuide && k==library::Gear ? say("主属性上限","主屬性上限","メインステータス上限")+"  " :
                    fromGuide && k==library::Item ? say("获取来源","取得來源","入手方法")+"  " : ""s;
                out+="<p>"+prefix+Escape(row->effect)+"</p>";
            }
            out+="</div></section>";
            if (k==library::Egg) {
                auto target=TopicFilter(f,-5);
                target.egg=id;
                out+="<nav class=atlas-links>"+Choice(Url(target,"view"),say("看这颗蛋的孵化统计",
                    "看這顆蛋的孵化統計","このタマゴの孵化集計"),false)+"</nav>";
                if (fromGuide) out+="<p>"+say("攻略列出部分候选，总数","攻略列出部分候選，總數",
                    "攻略の抜粋です。候補数")+" "+to_string(row->extra)+"</p>";
                else out+="<p>"+say("蛋池候选，出现顺序不代表概率。","蛋池候選，出現順序不代表機率。",
                    "孵化候補です。表示順は確率を示しません。")+"</p>";
            }
            if (!row->pool.empty()) {
                out+="<div class=atlas-path>";
                for (int pet:row->pool) out+=PetAnchor(pet);
                out+="</div>";
            }
            if (k==library::Talent || (k==library::Factor && fromGuide)) {
                out+="<h3>"+say("各等级效果","各等級效果","レベルごとの効果")+"</h3><ul class=atlas-notes>";
                for (const auto& [n,r]:sheet->rows) if (r.group==row->group) {
                    auto effect=r.effect;
                    if (effect.empty()) if (auto* p=library::Find(Sheet("table"),k,n);p)
                        effect=SheetName("table")+" · "+p->effect;
                    out+="<li>"+Choice(Link(key,n,which),Escape(r.name)+" · "+to_string(r.rank),n==id)+
                        "<span>"+Escape(effect)+"</span></li>";
                }
                out+="</ul>";
                if (k==library::Talent) out+="<nav class=atlas-links>"+Choice(Url(TopicFilter(f,-5),"talents"),
                    say("孵化天赋分布","孵化天賦分布","孵化才能の内訳"),false)+"</nav>";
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
                return Outbound(url,text+"</small>");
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
            if (!originals.empty()) out+="<div class=atlas-aliases>"+originals+"</div>";
            return out;
        }
        std::vector<Card> list;
        auto card=[&](const library::Row& row,int id,string_view ref) {
            if (!Match(row.name) && !Match(row.category) && !Match(row.effect) && !Match(ref) &&
                (!id || !Match(to_string(id)))) {
                bool found=false;
                for (const auto* records:{&data.library.game,&data.library.guide})
                    for (const auto& shelf:*records)
                        if (auto* r=library::Find(shelf,k,id);r && Match(r->name)) found=true;
                if (!found) return;
            }
            auto meta=row.category;
            if (k==library::Talent) meta+=" · Lv."+to_string(row.rank);
            else if (id) meta+=(meta.empty() ? "" : " · "s)+"#"+to_string(id);
            if (meta.empty()) meta=SheetName(which);
            list.push_back({Link(key,id,which,ref),row.name,meta,Photo(IconPath(k,id,row))});
        };
        for (const auto& [id,row]:sheet->rows) card(row,id,{});
        for (const auto& [ref,row]:sheet->notes) card(row,0,ref);
        return lead+Cards(key,list);
    }

    string Heroes(bool anima) const {
        auto book=anima ? "anima" : "hero";
        auto region=f.region;
        if (f.entry) {
            auto out=web::heroes::Render(data.heroes,anima,f.entry,region,language,f.language,f.theme);
            if (out.empty()) return Empty();
            auto next=TopicFilter(f,12);
            next.category=anima ? 9 : 1;
            next.item=f.entry;
            string stats="<nav class=atlas-links>"+Choice(Url(next,"view"),say("查抽卡统计","查抽卡統計","ガチャ集計"),false);
            if (anima) {
                next.source=13;
                stats+=Choice(Url(next,"view"),say("查记忆拆封","查記憶拆封","記憶開封の集計"),false);
            } else if (const auto* v=Growth();v && v->outfits.contains(f.entry)) {
                out+="<h3>"+say("分阶段装备","分階段裝備","育成段階別の装備")+"</h3><p class=atlas-meta>"+
                    SheetName("table")+" · "+say("游戏推荐方案","遊戲推薦方案","ゲーム内の推奨例")+"</p>";
                for (auto& group:v->outfits.at(f.entry)) {
                    out+="<details class=atlas-skill><summary>Lv."+to_string(group.level)+" · "+Escape(group.name)+
                        "</summary><div class=atlas-path>";
                    for (int id:group.gear) {
                        auto* row=Linked(library::Gear,id);
                        if (row) out+="<a href=\""+AtlasUrl(f,"gear",id)+"\">"+Photo(IconPath(library::Gear,id,*row),58)+
                            "<span>"+Escape(row->name)+"</span></a>";
                    }
                    out+="</div></details>";
                }
            }
            return stats+"</nav>"+out;
        }
        std::vector<Card> list;
        for (const auto& item:web::heroes::List(data.heroes,anima,language,f.q,region))
            list.push_back({Link(book,item.id),item.name,"#"+to_string(item.id),Photo(item.icon)});
        return Cards(book,list)+(f.book=="all" ? ""s : web::heroes::Notes(data.heroes,anima,region,language));
    }
    string Badges() const {
        const auto* v=Growth();
        if (!v) return f.book=="all" ? ""s : Empty();
        if (f.entry) {
            auto it=v->badges.find(f.entry);
            if (it==v->badges.end()) return Empty();
            const auto& badge=it->second;
            auto group=f;
            group.q=badge.group;
            group.page=1;
            return "<section class=atlas-focus><div><h2>"+Escape(badge.name)+"</h2><p class=atlas-meta>"+
                Escape(badge.category)+" · "+Choice(AtlasUrl(group,"achieve",0,true),Escape(badge.group),false)+
                " · +"+to_string(badge.points)+"</p><p>"+Escape(badge.objective)+"</p></div></section>";
        }
        std::vector<Card> rows;
        for (const auto& [id,b]:v->badges) {
            if (!Match(b.category) && !Match(b.group) && !Match(b.name) && !Match(b.objective) && !Match(to_string(id))) continue;
            rows.push_back({Link("achieve",id),b.name,b.group+" · +"+to_string(b.points),{}});
        }
        return (f.book=="all" ? ""s : "<p class=atlas-meta>"+SheetName("table")+" · "+
            say("可搜索成就条件和分组","可搜尋成就條件和群組","達成条件やグループでも検索できます")+"</p>")+Cards("achieve",rows);
    }
