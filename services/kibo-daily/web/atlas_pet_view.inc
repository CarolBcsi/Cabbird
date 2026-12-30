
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
            result+=alias.url.empty() ? "<span>"+title+"</span>" : Attribution(alias.url,title);
        }
        return result.empty() ? ""s : "<details class=atlas-skill><summary>"+
            say("各站原名与出处","各站原名與出處","各サイトの表記と出典")+
            "</summary><div class=atlas-aliases>"+result+"</div></details>";
    }

    static library::Kind Kind(string_view key) {
        auto it=std::find(library::paths.begin(),library::paths.end(),key);
        return static_cast<library::Kind>(it-library::paths.begin());
    }
    bool Japanese() const { return f.region=="jp" || (f.region=="global" && lang==2); }
    const library::Row* LocalName(library::Kind k,int id) const {
        if (!id) return nullptr;
        if (lang==1) if (auto* a=library::Find(data.library.wiki[1],k,id)) return a;
        if (lang==3) {
            if (auto* a=library::Find(data.library.guide[0],k,id)) return a;
            if (auto* a=library::Find(data.library.wiki[3],k,id)) return a;
        }
        return library::Find(data.library.game[lang==2],k,id);
    }
    // A translated title is keyed by object ID. A localized effect can
    // replace its local-language counterpart only with unchanged numbers,
    // level, signs and units. Never substitute a translated pool or cost.
    static string EffectNumbers(string_view text) {
        string result;
        bool in=false;
        for (char c:text) {
            if ((c>='0' && c<='9') || c=='%' || c=='-' || c=='+' || c=='.' || c=='/') {
                result+=c;
                in=true;
            } else if (in) {
                result+=' ';
                in=false;
            }
        }
        if (in) result+=' ';
        return result;
    }
    string LocalEffect(library::Kind k,int id,const library::Row& r) const {
        if (lang<3 && bool(lang==2)!=Japanese()) {
            auto* a=library::Find(data.library.game[lang==2],k,id);
            if (a && !a->effect.empty() && a->rank==r.rank && a->group==r.group && a->score==r.score &&
                EffectNumbers(a->effect)==EffectNumbers(r.effect)) return Ink(a->effect);
        }
        return Ink(r.effect);
    }
    const library::Shelf& Sheet(string_view name) const {
        if (name=="hub") return data.workshop.pages;
        if (name=="guide") return data.library.guide[lang==2];
        if (name=="wiki") return data.library.wiki[lang];
        return data.library.game[Japanese()];
    }
    string SheetName(string_view name) const {
        if (name=="hub") return "AzuPro Hub · 简中";
        if (name=="guide") return lang==2 ? "Ennead · 日本語" : "Ennead · EN";
        if (name=="wiki") return "Wiki · "+language;
        return (Japanese()?"JP · "s:"CN · "s)+Revision(Japanese());
    }
    string Primary(library::Kind k) const {
        if (k==library::Talent || (f.region!="global" && data.library.game[Japanese()][k])) return "table";
        if (lang==1 && k==library::Gear) return "wiki";
        if (lang==3) return "guide";
        return "table";
    }
    string SheetMenu(library::Kind k,const string& which) const {
        string out;
        for (auto name:{"table","guide","wiki","hub"}) {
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
        if (auto* local=LocalName(k,id);local && !local->name.empty()) return Ink(local->name);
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
        if (k==library::Talent) {
            if (const auto* job=JobRecord(row.extra);job && !job->icon.empty() && library::detail::Icon(job->icon))
                return string(web::guideHost)+job->icon;
        }
        if (journey::KitchenPhoto(row.icon)) return string(web::workshop::media)+row.icon;
        if (auto* r=library::Find(Sheet("guide"),k,id);r && !r->icon.empty())
            return string(web::guideHost)+r->icon;
        if (auto* alt=library::Find(Sheet("hub"),k,id);alt && !alt->icon.empty())
            return string(web::workshop::media)+alt->icon;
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
    string CompareStages(const std::vector<int>& stages) const {
        if (stages.size()<2 || stages.size()>5) return {};
        string portraits,names,options;
        for (auto id:stages) {
            auto url=PortraitUrl(f,id);
            if (url.empty()) return {};
            // Keep the alternate tied to the exact same species. The
            // comparison should survive an unavailable illustration host.
            string original;
            const auto* entry=data.Lookup(id);
            if (entry && entry->portrait) original=string(web::guideHost)+web::PetPath(id);
            else if (entry && entry->wiki) original=string(web::artworkHost)+"/img/kibo/"+to_string(id)+".webp";
            portraits+=original.empty() || original==url ? Photo(url,204) : Photo(original,204,url);
            names+="<a href=\""+AtlasUrl(f,"kibo",id)+"\">"+Escape(PetTitle(id))+"</a>";
        }
        auto count=stages.size();
        auto pick=[&](std::size_t a,std::size_t b,bool checked) {
            auto key="pair-"+to_string(a)+"-"+to_string(b);
            return "<input type=radio class=sr name=stage-pair id="+key+" data-before="+to_string(a)+
                " data-after="+to_string(b)+(checked?" checked":"")+"><label for="+key+">"+
                to_string(a+1)+" ↔ "+to_string(b+1)+"</label>";
        };
        if (count>2) {
            for (std::size_t i=1;i<count;++i) options+=pick(i-1,i,false);
            options+=pick(0,count-1,true);
        }
        auto title=say("形态对照","形態對照","進化の比較");
        auto hint=say("左右拖动或按方向键对照","左右拖曳或用方向鍵對照","ドラッグまたは左右キーで比較");
        return "<section class=stage-compare hidden aria-label=\""+title+"\"><header><b>"+title+
            "</b><div role=group aria-label=\""+title+"\">"+options+"</div></header>"+
            "<div class=stage-slit>"+portraits+"<i aria-hidden=true>↔</i><input type=range min=0 max=100 value=50"
            " aria-label=\""+hint+"\"></div><nav>"+names+"</nav><small>"+hint+"</small></section>";
    }
    string Evolve(const atlas::Pet& pet) const {
        auto* first=&pet;
        for (int i=0;i<16 && first->previous;++i) {
            auto* prev=atlas::Find(data.pets,first->previous,f.region);
            if (!prev) break;
            first=prev;
        }
        if (first==&pet && !first->next) return {};
        std::vector<int> stages;
        string out="<h3 id=evolution>"+say("进化路线","進化路線","進化ルート")+"</h3><div class=\"atlas-path stages\">";
        for (int i=0;i<16 && first;++i) {
            const auto& row=*first;
            if (std::find(stages.begin(),stages.end(),row.id)!=stages.end()) break;
            stages.push_back(row.id);
            auto target=AtlasUrl(f,"kibo",row.id);
            target.replace(target.rfind('#'),string::npos,"#evolution");
            out+="<a href=\""+target+"\""+(row.id==pet.id?" aria-current=step":"")+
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
        return out+"</div>"+CompareStages(stages);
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
    string PetUses(int id) const {
        auto title=say("这只奇波适合做什么","這隻奇波適合做什麼","このキボの使い道");
        string out=id?"<details class=atlas-skill id=pet-use><summary>"+title+"</summary>":
            "<section class=guide-task id=pet-use><h2>"+say("奇波怎么用","奇波怎麼用","キボの使い道")+"</h2>";
        auto panel=[&](const string& name,const string& note,const string& links) {
            out+="<h3>"+name+"</h3><p>"+note+"</p><nav class=atlas-links>"+links+"</nav>";
        };
        auto squad=toolbox::Initial(toolbox::squad);
        if (Battles() && Battles()->pets.contains(id)) squad[1]=id;
        panel(say("和谁并肩作战","和誰並肩作戰","戦闘と支援"),
            say("先看冒险技能的目标和触发条件。主攻手需要队友增益时，核对持续时间和轮换顺序。准备打协同攻击时，再找能削减架势的搭档。",
                "先看冒險技能的目標與觸發條件。主攻手需要隊友增益時，核對持續時間與輪換順序。準備打協同攻擊時，再找能削減架勢的搭檔。",
                "冒険スキルの対象と発動条件を確認。支援効果の持続と交代の順序を揃え、協力攻撃には体勢を削れる仲間を選びます。"),
            Choice(DraftURL("squad",squad),SquadName(),false)+Choice(ToolAddress("elements"),ElementTitle(),false)+
            Choice(AtlasUrl(f,"kibo"),Label("kibo"),false));
        auto rides=RideAction(id);
        for (int movement:{1,2,3,5}) {
            auto v=toolbox::Initial(toolbox::mounts);v[2]=movement;
            if (WildAlbum() && WildAlbum()->terms[web::fieldbook::Movement].contains(movement))
                rides+=Choice(DraftURL("mount",v),Escape(Movement(movement)),false);
        }
        panel(say("赶路和解谜","趕路和解謎","移動と探索"),
            say("平路比陆行，跨谷时分清飞行和滑翔，过水单看游泳。出发前查鞍具材料和饱食度，解谜再看机关要求的属性。",
                "平路比陸行，跨谷時分清飛行和滑翔，過水單看游泳。出發前查鞍具材料與飽食度，解謎再看機關要求的屬性。",
                "平地は地上移動、谷は飛行と滑空、水辺は泳ぎを比較。鞍の材料と満腹度、仕掛けに必要な属性も確認します。"),
            rides+Choice(ShelfURL("saddles"),LifeSection(life::Saddle),false));
        panel(say("安排农园分工","安排農園分工","農園での分担"),
            say("先看设施要什么工种。田里备好种子，分别安排播种、浇水和采收。加工先备料，采集先比间隔。同种个体也要分开看当前工种评分和专长。",
                "先看設施要什麼工種。田裡備好種子，分別安排播種、澆水與採收。加工先備料，採集先比間隔。同種個體也要分開看目前工種評分與專長。",
                "施設の職種を確認し、種を用意して種まき・水やり・収穫を分担。加工は材料、採集は間隔を比較。同種でも個体ごとに職種評価と特技を見ます。"),
            Choice(StaffBranch(0,id),StaffTitle(),false)+(web::farmplan::Index(id)>=0?FarmJump(id):Choice(ToolAddress("roster"),FarmTitle(),false))+
            Choice(ToolAddress("delivery"),DeliveryTitle(),false)+Choice(AtlasUrl(f,"work"),Label("work"),false));
        auto daily=TopicFilter(f,3);daily.species=id;
        panel(say("捕获前后怎么比较","捕獲前後怎麼比較","捕獲前後の比較"),
            say("瞄准时只换一项条件，比较换卡或降低生命后的显示值。留作战斗、骑乘和派驻的个体可分别记录。日报仅统计获取时读到的资质。",
                "瞄準時只換一項條件，比較換卡或降低生命後的顯示值。留作戰鬥、騎乘與派駐的個體可分別記錄。日報只統計取得時讀到的資質。",
                "カードか HP を一つずつ変えて表示値を比較し、戦闘・騎乗・作業の候補を分けます。日報は入手時に読めた適性のみ集計します。"),
            Choice(ToolAddress("catch"),CatchName(),false)+Choice(Url(daily,"view"),say("野外日报","野外日報","フィールド日報"),false)+
            (id?Locate("kibo",id):Choice(TaskURL("map:kibo"),Label("map"),false)));
        return out+"<small>"+Credit("ProjectALE")+"</small>"+(id?"</details>":"</section>");
    }
    string Pets() const {
        if (f.entry) {
            const auto* pet=atlas::Find(data.pets,f.entry,f.region);
            if (!pet) return PendingRecord("kibo",f.entry)+Original(f.entry);
            auto details=atlas::Describe(data.pets,*pet,f.region,language);
            auto wild=TopicFilter(f,3),hatch=TopicFilter(f,-5);
            wild.species=hatch.species=f.entry;
            auto out="<section class=\"atlas-focus atlas-pet\"><figure class=atlas-media>"+
                Portrait(f,f.entry,180)+"</figure><div><h2>"+Escape(PetTitle(f.entry))+"</h2><p class=atlas-meta>"+
                Element(f,pet->first)+Element(f,pet->second)+" #"+to_string(f.entry)+
                (pet->number.empty() ? ""s : " · No.&nbsp;"+Escape(Confirmed("kibo",pet->id,"dex",pet->number)))+"</p>";
            if (!pet->listed) out+="<p>"+say("资料表条目，游戏图鉴未列出。","資料表條目，遊戲圖鑑未列出。",
                "データ上の項目で、ゲーム内図鑑には未掲載です。")+"</p>";
            if (pet->id==500313) out+="<p>"+say("每周特殊来源，变种另计。","每週特殊來源，變種另計。",
                "週ごとの特別な入手枠です。特殊個体は別集計です。")+"</p>";
            out+="<nav class=atlas-links>"+Locate("kibo",f.entry)+RelatedPlans(f.entry)+PetTools(f.entry)+Choice(StaffBranch(0,f.entry),StaffTitle(),false)+FarmJump(f.entry)+BattleJump(f.entry)+Choice(Url(wild,"view"),say("野外日报","野外日報","フィールド日報"),false)+
                Choice(Url(hatch,"view"),say("孵化统计","孵化統計","孵化集計"),false)+"</nav></div></section>";
            out+="<dl class=atlas-facts>"+Summary(say("栖息地","棲息地","生息地"),Escape(Ink(details.habitats)))+
                Summary(say("种族","種族","種族"),Escape(Ink(details.races)))+Summary(say("作业","作業","作業"),Escape(Ink(details.work)))+
                Summary(say("特性","特性","特性"),Escape(Ink(details.traits)))+Summary(say("技能","技能","スキル"),Escape(Ink(details.skills)))+"</dl>";
            out+=PetUses(f.entry)+CheckedPanel(f.entry,0,false)+WorkAtStart(f.entry);
            out+="<details class=atlas-skill><summary>"+say("获取时的天赋、工种和资质","取得時的天賦、工種與資質",
                "入手時の才能・適性・素質")+" · "+say("玩家实测","玩家實測","投稿集計")+"</summary>"+LaborRoutes(wild)+"</details>";
            out+=BattleDetails(f.entry)+FieldTraits(f.entry)+Evolve(*pet)+Raising(f.entry);
            if (const auto& eggs=Sheet("table")[library::Egg]) {
                string choices;
                for (const auto& [key,row]:eggs->rows)
                    if (std::find(row.pool.begin(),row.pool.end(),f.entry)!=row.pool.end()) {
                        if (!choices.empty()) choices+=" · ";
                        choices+=Labelled(library::Egg,key,row.name+" #"+to_string(key));
                    }
                if (!choices.empty()) out+="<h3>"+say("可孵出的原蛋","可孵出的原蛋","孵化候補のタマゴ")+"</h3><p>"+choices+"</p><nav class=atlas-links>"+
                    Choice(EggPlannerURL(0,f.entry),say("比较原蛋与孵化机会","比較原蛋與孵化機會","タマゴと孵化確率を比較")+" →",false)+"</nav>";
            }
            return out+LevelsJump(true)+EncounterLinks(f.entry)+JourneyRelations("kibo",f.entry)+SourceEntity(f.entry)+PartnerNote(f.entry)+Original(f.entry);
        }
        std::vector<Card> list;
        const auto pets=atlas::All(data.pets,f.region);
        for (bool visible:{true,false}) for (const auto& pet:pets) {
            if (pet.listed!=visible) continue;
            auto name=PetTitle(pet.id);
            if (!query.empty() && !Match(name) && !Match(to_string(pet.id)) && !Match(Confirmed("kibo",pet.id,"dex",pet.number))) {
                bool found=false;
                for (const auto& alias:atlas::Aliases(data.pets,pet.id))
                    if (Match(alias.name)) {found=true;break;}
                if (!found) {
                    auto detail=atlas::Describe(data.pets,pet,f.region,language);
                    if (!Match(detail.skills) && !Match(detail.habitats) && !Match(detail.work) && !Match(detail.traits)) continue;
                }
            }
            auto note=pet.listed ? "No. "+Confirmed("kibo",pet.id,"dex",pet.number) : say("表内条目","表內條目","図鑑外");
            if (pet.stage>0) note+=" · "+Confirmed("kibo",pet.id,"st",to_string(pet.stage))+say(" 阶"," 階","段階");
            if (pet.id==500313) note=say("每周特殊来源","每週特殊來源","週更新");
            list.push_back({Link("kibo",pet.id),name,note,Portrait(f,pet.id,68,true)});
        }
        return Cards("kibo",list);
    }
