
    const web::growth::Volume* Growth() const {
        const bool jp=Japanese();
        return data.growth.volumes[jp].get();
    }
    string ScopeNote() const {
        if (f.region=="global") return say("国际服缺少独立游戏表。标有 CN 或 JP 的养成数值只供对照。",
            "國際服缺少獨立遊戲表。標有 CN 或 JP 的養成數值僅供比對。",
            "グローバル版の独自データは未収録です。CN・JP の育成値は参考情報です。");
        return (Japanese() ? "JP " : "CN ")+Revision(Japanese());
    }

    string PetTitle(int id) const {
        const auto* pet=atlas::Find(data.pets,id,f.region);
        auto title=pet ? atlas::Title(data.pets,*pet,f.region,language) : ""s;
        if (title.empty()) return "#"+to_string(id);
        if (lang==1 && atlas::detail::ArticleAt(data.pets,atlas::detail::WikiTW,id).name.empty()) return Ink(title);
        return title;
    }
    string PetAnchor(int id,bool image=true) const {
        return "<a href=\""+AtlasUrl(f,"kibo",id)+"\">"+(image?Portrait(f,id,44,true):""s)+
            "<span>"+Escape(PetTitle(id))+"</span></a>";
    }
    string Original(int id) const {
        auto names=atlas::Aliases(data.pets,id);
        std::stable_partition(names.begin(),names.end(),[&](const auto& a){return a.language==language;});
        string result;
        for (const auto& alias:names) {
            auto title="<b lang=\""+Escape(alias.language)+"\">"+Escape(alias.name)+"</b> <small>"+
                        Escape(alias.source)+" · "+Escape(alias.language)+"</small>";
            result+=alias.url.empty() ? "<span>"+title+"</span>" : Outbound(alias.url,title);
        }
        return result.empty() ? ""s : "<details class=atlas-skill><summary>"+
            say("各站原名与出处","各站原名與出處","各サイトの表記と出典")+
            "</summary><div class=atlas-aliases>"+result+"</div></details>";
    }

    static library::Kind Kind(string_view key) {
        auto it=std::find(library::paths.begin(),library::paths.end(),key);
        return static_cast<library::Kind>(it-library::paths.begin());
    }
    bool Japanese() const { return lang==2 || (lang==3 && f.region=="jp"); }
    const library::Shelf& Sheet(string_view name) const {
        if (name=="guide") return data.library.guide[lang==2];
        if (name=="wiki") return data.library.wiki[lang];
        return data.library.game[Japanese()];
    }
    string SheetName(string_view name) const {
        if (name=="guide") return lang==2 ? "Ennead · 日本語" : "Ennead · EN";
        if (name=="wiki") return "Wiki · "+language;
        return Japanese() ? "JP · 日本語" : lang==1 ? "CN · 繁體轉寫" : "CN · 简中";
    }
    string Primary(library::Kind k) const {
        if (k==library::Talent) return "table";
        if (lang==1 && k==library::Gear) return "wiki";
        if (lang==3) return "guide";
        return "table";
    }
    string SheetMenu(library::Kind k,const string& which) const {
        string out;
        for (auto name:{"table","guide","wiki"}) {
            const auto& source=Sheet(name)[k];
            if (!source && name!=which) continue;
            auto next=f;
            next.collection=name;
            if (name!=which) {
                next.reference.clear();
                next.atlasPick=0;
            }
            next.page=1;
            if (f.entry && !library::Find(Sheet(name),k,f.entry)) next.entry=0;
            out+=Choice(AtlasUrl(next,next.book,next.entry,true),SheetName(name)+
                (source ? "  "+to_string(source->rows.size()+source->notes.size()) : ""s),which==name);
        }
        return "<div class=atlas-locale><div>"+out+"</div></div>";
    }
    const library::Row* Linked(library::Kind k,int id) const {
        for (auto sheet:{Primary(k),"table"s,"guide"s,"wiki"s})
            if (const auto* r=library::Find(Sheet(sheet),k,id)) return r;
        return nullptr;
    }
    string TitleFor(library::Kind k,int id,const library::Row& row) const {
        if (lang!=1) return row.name;
        const auto& src=data.library.wiki[lang][k];
        if (src && k==library::Item) {
            auto it=src->notes.find(row.name);
            if (it!=src->notes.end()) return it->second.name;
        }
        if (auto* local=library::Find(data.library.wiki[lang],k,id)) return local->name;
        return Ink(row.name);
    }
    string Labelled(library::Kind k,int id,const string& hint={}) const {
        string title=Ink(hint);
        if (title.empty()) if (const auto* row=Linked(k,id)) title=TitleFor(k,id,*row);
        if (title.empty()) title="#"+to_string(id);
        return "<a href=\""+AtlasUrl(f,library::paths[k],id)+"\">"+Escape(title)+"</a>";
    }
    string IconPath(library::Kind k,int id,const library::Row& row) const {
        if (!f.directory) return {};
        if (auto* r=library::Find(Sheet("guide"),k,id);r && !r->icon.empty())
            return string(web::guideHost)+r->icon;
        if (!row.slug.empty() && !row.icon.empty()) return string(web::guideHost)+row.icon;
        return {};
    }
    string FactorList(const std::vector<int>& ids) const {
        string out;
        for (int k:ids) {
            if (!out.empty()) out+="、";
            out+=Labelled(library::Factor,k);
        }
        return out;
    }
    string JobList(const std::vector<int>& ids) const {
        const auto& source=Sheet("table")[library::Talent];
        if (!source) return {};
        string out;
        for (int group:ids) {
            const library::Row* top=nullptr;
            int key=0;
            for (const auto& [id,row]:source->rows)
                if (row.group==group && (!top || row.rank>top->rank)) {top=&row;key=id;}
            if (!top) continue;
            out+="<li>"+Labelled(library::Talent,key,top->category+" · "+top->name)+
                 " <small>Lv."+to_string(top->rank)+"</small><span>"+Escape(Ink(top->effect))+"</span></li>";
        }
        return out.empty()? ""s : "<ul class=atlas-notes>"+out+"</ul>";
    }
    string Evolve(const atlas::Pet& pet) const {
        auto* first=&pet;
        for (int i=0;i<16 && first->previous;++i) {
            auto* prev=atlas::Find(data.pets,first->previous,f.region);
            if (!prev) break;
            first=prev;
        }
        if (first==&pet && !first->next) return {};
        string out="<h3>"+say("进化路线","進化路線","進化ルート")+"</h3><div class=atlas-path>";
        for (int i=0;i<16 && first;++i) {
            const auto& row=*first;
            out+="<a href=\""+AtlasUrl(f,"kibo",row.id)+"\""+(row.id==pet.id?" aria-current=page":"")+
                ">"+Portrait(f,row.id,88,true)+"<b>"+Escape(PetTitle(row.id))+"</b></a>";
            first=atlas::Find(data.pets,row.next,f.region);
            if (!first) break;
            out+="<div class=atlas-cost><strong>→</strong>";
            if (row.level>0) out+="<span>Lv."+to_string(row.level)+"</span>";
            if (auto* v=Growth();v && v->pets.contains(row.id)) {
                auto& detail=v->pets.at(row.id);
                for (const auto& [id,n]:detail.items)
                    out+="<span>"+Labelled(library::Item,id)+" × "+to_string(n)+"</span>";
                if (detail.gold) out+="<span>"+say("金币","金幣","コイン")+" × "+to_string(detail.gold)+"</span>";
            }
            out+="</div>";
        }
        return out+"</div>";
    }
    string Raising(int id) const {
        const auto* v=Growth();
        if (!v || !v->pets.contains(id)) return {};
        auto& p=v->pets.at(id);
        string stats;
        for (const auto& name:p.stats) stats+=(stats.empty() ? "" : " · ")+Escape(Ink(name));
        auto rows=Summary(say("推荐属性","推薦屬性","推奨能力"),stats)+
            Summary(say("天生因子","天生因子","先天因子"),FactorList(p.innate))+
            Summary(say("推荐因子","推薦因子","推奨因子"),FactorList(p.recommended))+
            Summary(say("特殊因子","特殊因子","特殊因子"),FactorList(p.special));
        if (rows.empty() && p.jobs.empty()) return {};
        string out="<h3>"+say("培养方向","培養方向","育成の目安")+"</h3><p class=atlas-meta>"+
            say("游戏表列出的适配项，排列不代表强度。","遊戲表列出的適配項，排列不代表強度。","ゲームデータ上の候補です。強さ順ではありません。")+
            " "+ScopeNote()+"</p><dl class=atlas-facts>"+rows+"</dl>";
        if (auto jobs=JobList(p.jobs);!jobs.empty())
            out+="<details class=atlas-skill><summary>"+say("可选家园天赋与满级效果","可選家園天賦與滿級效果",
                "ホーム才能の候補と最大時の効果")+"</summary>"+jobs+"</details>";
        return out;
    }
    string Pets() const {
        if (f.entry) {
            const auto* pet=atlas::Find(data.pets,f.entry,f.region);
            if (!pet) return Empty()+Original(f.entry);
            auto details=atlas::Describe(data.pets,*pet,f.region,language);
            auto wild=TopicFilter(f,3),hatch=TopicFilter(f,-5);
            wild.species=hatch.species=f.entry;
            auto out="<section class=\"atlas-focus atlas-pet\"><figure class=atlas-media>"+
                Portrait(f,f.entry,180)+"</figure><div><h2>"+Escape(PetTitle(f.entry))+"</h2><p class=atlas-meta>"+
                Element(f,pet->first)+Element(f,pet->second)+" #"+to_string(f.entry)+
                (pet->number.empty() ? ""s : " · No.&nbsp;"+Escape(pet->number))+"</p>";
            if (!pet->listed) out+="<p>"+say("资料表条目，游戏图鉴未列出。","資料表條目，遊戲圖鑑未列出。",
                "データ上の項目で、ゲーム内図鑑には未掲載です。")+"</p>";
            if (pet->id==500313) out+="<p>"+say("每周特殊来源，变种另计。","每週特殊來源，變種另計。",
                "週ごとの特別な入手枠です。特殊個体は別集計です。")+"</p>";
            out+="<nav class=atlas-links>"+Locate("kibo",f.entry)+RelatedPlans(f.entry)+Choice(Url(wild,"view"),say("野外日报","野外日報","フィールド日報"),false)+
                Choice(Url(hatch,"view"),say("孵化统计","孵化統計","孵化集計"),false)+"</nav></div></section>";
            out+="<dl class=atlas-facts>"+Summary(say("栖息地","棲息地","生息地"),Escape(Ink(details.habitats)))+
                Summary(say("种族","種族","種族"),Escape(Ink(details.races)))+Summary(say("作业","作業","作業"),Escape(Ink(details.work)))+
                Summary(say("特性","特性","特性"),Escape(Ink(details.traits)))+Summary(say("技能","技能","スキル"),Escape(Ink(details.skills)))+"</dl>";
            out+=Evolve(*pet)+Raising(f.entry);
            if (const auto& eggs=Sheet("table")[library::Egg]) {
                string choices;
                for (const auto& [key,row]:eggs->rows)
                    if (std::find(row.pool.begin(),row.pool.end(),f.entry)!=row.pool.end()) {
                        if (!choices.empty()) choices+=" · ";
                        choices+=Labelled(library::Egg,key,row.name+" #"+to_string(key));
                    }
                if (!choices.empty()) out+="<h3>"+say("可孵出的原蛋","可孵出的原蛋","孵化候補のタマゴ")+"</h3><p>"+choices+"</p>";
            }
            return out+SourceEntity(f.entry)+PartnerNote(f.entry)+Original(f.entry);
        }
        std::vector<Card> list;
        const auto pets=atlas::All(data.pets,f.region);
        for (bool visible:{true,false}) for (const auto& pet:pets) {
            if (pet.listed!=visible) continue;
            auto name=PetTitle(pet.id);
            if (!query.empty() && !Match(name) && !Match(to_string(pet.id)) && !Match(pet.number)) {
                bool found=false;
                for (const auto& alias:atlas::Aliases(data.pets,pet.id))
                    if (Match(alias.name)) {found=true;break;}
                if (!found) {
                    auto detail=atlas::Describe(data.pets,pet,f.region,language);
                    if (!Match(detail.skills) && !Match(detail.habitats) && !Match(detail.work) && !Match(detail.traits)) continue;
                }
            }
            auto note=pet.listed ? "No. "+string(pet.number) : say("表内条目","表內條目","図鑑外");
            if (pet.stage>0) note+=" · "+to_string(pet.stage)+say(" 阶"," 階","段階");
            if (pet.id==500313) note=say("每周特殊来源","每週特殊來源","週更新");
            list.push_back({Link("kibo",pet.id),name,note,Portrait(f,pet.id,68,true)});
        }
        return Cards("kibo",list);
    }
