    using Leaf=web::life::Key;
    using LeafRow=web::life::Row;
    const web::life::Volume* LifeBook() const { return data.lifeGuide[BattleJP()].get(); }
    string LifeSection(web::life::Kind k) const {
        switch (k) {
        case life::Tech:return say("家园科技","家園科技","ホーム技術");
        case life::Building:return say("建筑","建築","施設");
        case life::Crop:return say("作物","作物","作物");
        case life::Gather:return say("采集产出","採集產出","採集品");
        case life::Meal:return say("食谱","食譜","レシピ");
        case life::Food:return say("食物效果","食物效果","食事効果");
        case life::Make:return say("制作","製作","製作");
        case life::Card:return say("星结卡","星結卡","ステラカード");
        case life::Tool:return say("采集工具","採集工具","採集道具");
        case life::Collect:return say("野外采集","野外採集","フィールド採取");
        case life::Coin:return say("货币","貨幣","通貨");
        case life::Quest:return say("任务道具","任務道具","任務アイテム");
        case life::Set:return say("装备套装","裝備套裝","装備セット");
        case life::Star:return say("奇波星魂","奇波星魂","キボ星魂");
        case life::Saddle:return say("鞍具","鞍具","サドル");
        case life::Forge:return say("锻造委托","鍛造委託","鍛造依頼");
        default:return Label("life");
        }
    }
    string LifeSource(bool linked=false) const {
        auto* v=LifeBook();
        if (!v) return {};
        auto credit=Credit("AzurPromiliaData · "+string(BattleJP()?"JP":"CN")+" · "+to_string(v->version));
        if (linked) credit=say("资料由分服图鉴补充","資料由分服圖鑑補充","サーバー別の図鑑で補足")+" · "+credit;
        if ((lang==2)!=BattleJP()) credit+=" · "+(lang==2?say("日文对照","日文對照","日本語対照"):
            say("中文对照","中文對照","中国語対照"));
        if (lang==3) credit+=" · "+say("无英文条目时保留原名","無英文條目時保留原名","英語表記がない場合は原名を表示");
        if (data.revisions[BattleJP()].version && data.revisions[BattleJP()].version!=v->version)
            credit+=" · "+say("上次完整资料","上次完整資料","前回の確認分");
        return "<p class=atlas-meta>"+credit+"</p>";
    }
    const LeafRow* LifeTranslation(Leaf key) const {
        const auto& edition=data.lifeGuide[lang==2];
        const auto* local=edition?edition->Find(key):nullptr;
        const auto* native=LifeBook()?LifeBook()->Find(key):nullptr;
        if (!native) return nullptr;
        return local && local->item==native->item ? local : native;
    }
    string LifeName(Leaf key) const {
        auto* label=LifeTranslation(key);
        if (!label) return "#"+to_string(key.second);
        string name=Ink(label->name);
        if ((lang==1 || lang==3) && label->item && data.matches) {
            auto* o=data.matches->Get("item",label->item);
            if (o && !o->name[lang].empty()) name=o->name[lang];
        }
        if (key.first==life::Forge) name+=" · "+say("难度","難度","難易度")+" "+to_string(LifeBook()->Find(key)->level);
        return name;
    }
    string LifeUrl(Leaf key,bool keep=false) const {
        auto dest=f;
        dest.book="life";dest.entry=key.second;dest.atlasPick=0;
        dest.reference.clear();dest.collection.clear();dest.within.clear();
        if (key.first!=life::Count) dest.collection=life::slugs[key.first];
        if (!keep) dest.q.clear();
        dest.page=1;
        auto target=AtlasUrl(dest,"life",key.second,true);
        target.replace(target.rfind('#'),string::npos,"#entries");
        return target;
    }
    string LifeLink(Leaf key,bool show=false) const {
        if (!LifeBook() || !LifeBook()->Find(key)) return {};
        string name=Escape(LifeName(key));
        if (show) name=LifeSection(key.first)+" · "+name;
        return Choice(LifeUrl(key),name,false);
    }
    string LifeIcon(Leaf key,int size=52) const {
        const auto* v=LifeBook();
        auto* r=v?v->Find(key):nullptr;
        if (!r) return {};
        if (key.first==life::Saddle) return Portrait(f,key.second,size,true);
        int item=r->item;
        if (!item && (key.first==life::Meal || key.first==life::Crop)) {
            for (auto& [tag,value]:r->facts) {
                if (tag=="product") {item=life::ReadInt(value);break;}
                if (tag=="cropItem") {
                    string_view parts=value;
                    life::Take(parts,'|');
                    item=life::ReadInt(parts);
                    break;
                }
            }
        }
        if (item) if (auto* row=Linked(library::Item,item))
            return Photo(IconPath(library::Item,item,*row),size);
        return {};
    }
    string SupplyName(int id) const {
        if (id>=life::coinBase) return LifeName({life::Coin,id-life::coinBase});
        if (auto* row=Linked(library::Item,id)) return TitleFor(library::Item,id,*row);
        return "#"+to_string(id);
    }
    string SupplyLink(int id,bool image=false) const {
        if (id>=life::coinBase) return LifeLink({life::Coin,id-life::coinBase});
        auto* r=Linked(library::Item,id);
        if (!r) return "#"+to_string(id);
        auto text=Escape(SupplyName(id));
        auto href=MaterialRef(library::Item,id,r->name);
        if (image && !href.image.empty()) text=Photo(href.image,34)+text;
        return Choice(href.href,text,false);
    }
    string LifeBreadcrumbs(const std::vector<Leaf>& list) const {
        string out;
        for (auto key:list) {
            if (!out.empty()) out+="　";
            out+=LifeLink(key);
        }
        return out;
    }
    string LifeRelations(string_view book,int id,Leaf current={life::Count,0}) const {
        const auto* v=LifeBook();
        if (!v || id<=0) return {};
        std::set<Leaf> related;
        if (book=="item") {
            if (auto it=v->mentions.find(id);it!=v->mentions.end()) related=it->second;
            if (auto it=v->uses.find(id);it!=v->uses.end()) related.insert(it->second.begin(),it->second.end());
        }
        if (book=="gear" && v->gearSet.contains(id)) related.emplace(life::Set,v->gearSet.at(id));
        if (book=="kibo") {
            if (v->planForPet.contains(id)) related.emplace(life::Star,v->planForPet.at(id));
            if (v->Find({life::Saddle,id})) related.emplace(life::Saddle,id);
        }
        related.erase(current);
        if (related.empty()) return {};
        auto title=book=="item"?say("获取、制作与用途","取得、製作與用途","入手・製作・用途"):
            book=="kibo"?say("星魂与鞍具","星魂與鞍具","星魂・サドル"):LifeSection(life::Set);
        string out="<details class=\"atlas-skill life-relations\"><summary>"+title+
            " · "+to_string(related.size())+"</summary>";
        if (book=="item" && v->uses.contains(id)) out+="<nav class=atlas-links>"+Choice(UsesAddress(id),UsesTitle()+" →",false)+"</nav>";
        auto last=life::Count;
        for (auto k:related) {
            if (last!=k.first) {
                if (last!=life::Count) out+="</nav>";
                out+="<h4>"+LifeSection(k.first)+"</h4><nav class=atlas-links>";
            }
            last=k.first;
            out+=LifeLink(k);
        }
        return out+"</nav></details>";
    }
    string LifeValues(Leaf key,const LeafRow& row) const {
        string facts;
        if (row.item) facts+=Summary(Label("item"),SupplyLink(row.item,true));
        if (key.first==life::Tech)
            facts+=Summary(say("本项科技点","本項科技點","必要技術点"),to_string(row.points));
        if (key.first==life::Gather && row.level>0)
            facts+=Summary(say("解锁等级","解鎖等級","解放レベル"),to_string(row.level));
        if (key.first==life::Saddle) facts+=Summary(Label("kibo"),Companion(key.second));
        for (auto& [field,value]:row.facts) {
            auto text=Escape(value);
            if (field=="toolPower") facts+=Summary(say("采集力","採集力","採取威力"),text);
            if (field=="toolEndurance") facts+=Summary(say("耐久","耐久","耐久"),text);
            if (field=="toolCost" && value!="0") {
                facts+=Summary(say("每次消耗","每次消耗","1回の消費"),text);
                for (auto& [name,size]:row.facts) if (name=="toolEndurance" && life::ReadInt(value)>0 && life::ReadInt(size)>0)
                    facts+=Summary(say("按基础耐久可用","按基礎耐久可用","基本耐久での回数"),
                        to_string(life::ReadInt(size)/life::ReadInt(value))+say(" 次"," 次"," 回"));
            }
            if (field=="queue") facts+=Summary(say("生产队列","生產佇列","生産キュー"),text);
            if (field=="slots") facts+=Summary(say("槽位","欄位","スロット"),text);
            if (field=="rarity") facts+=Summary(say("稀有度","稀有度","レア度"),text);
            if (field=="max") facts+=Summary(say("持有上限","持有上限","所持上限"),text);
            if (field=="setSize") facts+=Summary(say("套装件数","套裝件數","セット発動数"),text);
            if (field=="satiety") facts+=Summary(say("奇波饱腹回复","奇波飽腹回復","キボの満腹回復"),text);
            if (field=="yield") facts+=Summary(say("单次显示产量","單次顯示產量","表示産出数"),text);
            if (field=="fixed") facts+=Summary(say("捕获方式","捕獲方式","捕獲判定"),
                    say("固定判定","固定判定","固定判定"));
            if (field=="capture") facts+=Summary(say("捕捉系数","捕捉係數","捕獲係数"),text+" · "+
                    say("需要结合目标和条件计算","須配合目標與條件計算","対象や状況で捕獲率は変わります"));
            if (field=="seed") {
                string_view columns=value;
                auto rank=life::ReadInt(life::Take(columns,'|'));
                auto seconds=life::ReadInt(life::Take(columns,'|'));
                if (rank<0 || seconds<0) continue;
                auto amount=to_string(seconds/60)+say(" 分"," 分"," 分")+(seconds%60?" "+to_string(seconds%60)+say(" 秒"," 秒"," 秒"):"");
                if (!columns.empty()) {
                    auto unit=Escape(Ink(columns));
                    if (columns=="多个" || columns=="複数" || columns=="複数個") unit=say("多个","多個","複数");
                    else if (columns.ends_with("个") || columns.ends_with("個")) {
                        auto n=life::ReadInt(columns.substr(0,columns.size()-3));
                        if (n>=0) unit=to_string(n)+say(" 个"," 個"," 個");
                    }
                    amount+=" · "+unit;
                }
                string products;
                std::set<int> seen;
                for (auto& [label,record]:row.facts) if (label=="cropItem") {
                    string_view parts=record;
                    if (life::ReadInt(life::Take(parts,'|'))!=rank) continue;
                    auto id=life::ReadInt(parts);
                    if (seen.insert(id).second) products+=SupplyLink(id);
                }
                if (!products.empty()) amount+="<nav class=atlas-links>"+products+"</nav>";
                facts+=Summary(rank?"★ "+to_string(rank):say("基础","基礎","基本"),amount);
            }
        }
        if (facts.empty()) return {};
        if (key.first==life::Crop)
            facts="<div class=life-hint>"+say("幼苗各阶段总时间与资料所列产量","幼苗各階段總時間與資料所列產量",
                "苗の各段階の合計時間と表示収穫数")+"</div><dl>"+facts+"</dl>";
        else facts="<dl>"+facts+"</dl>";
        return "<div class=life-spec>"+facts+"</div>";
    }
    string LifeStars(int id) const {
        const auto& v=*LifeBook();
        const auto& stars=v.stars.at(id);
        string out;
        int active=0;
        for (const auto& cost:stars) {
            if (active!=cost.branch) {
                if (active) out+="</details>";
                active=cost.branch;
                out+="<details class=\"atlas-skill life-star\""+(out.empty()?" open"s:""s)+"><summary>"+
                    say("阶段","階段","段階")+" "+to_string(active);
                if (cost.level) out+=" · Lv."+to_string(cost.level);
                out+="</summary>";
            }
            string need;
            for (auto& [item,n]:cost.inputs) need+=SupplyLink(item)+" × "+to_string(n)+"　";
            for (auto& [coin,n]:cost.coins) need+=SupplyLink(coin+life::coinBase)+" × "+to_string(n)+"　";
            if (cost.sameKind) need+=say("对应奇波道具","對應奇波道具","対応キボのアイテム")+" × "+to_string(cost.sameKind);
            out+="<p>"+say("节点","節點","ノード")+" "+to_string(cost.node)+"　"+
                 (need.empty()?say("未列消耗","未列消耗","記載なし"):need)+"</p>";
        }
        if (active) out+="</details>";
        string species;
        for (const auto& [pet,plan]:v.planForPet) if (id==plan)
            species+=Choice(AtlasUrl(f,"kibo",pet),Escape(MemberTitle(pet)),false);
        if (!species.empty()) out+="<details class=atlas-skill><summary>"+say("适用奇波","適用奇波","対象キボ")+
            "</summary><nav class=atlas-links>"+species+"</nav></details>";
        return out;
    }
    // Keep prerequisite, place and outcome links separate. Some keys (for
    // example a recipe) have all three at once.
    string LifeConnections(Leaf key,const LeafRow& row) const {
        string out;
        std::vector<Leaf> before,locations,other;
        for (auto target:row.links) {
            if (target.first==life::Tech) before.push_back(target);
            else if (target.first==life::Building) locations.push_back(target);
            else other.push_back(target);
        }
        auto section=[&](const string& title,const string& links) {
            if (!links.empty()) out+="<h3>"+title+"</h3><nav class=atlas-links>"+links+"</nav>";
        };
        if (!before.empty()) section(say("前置科技","前置科技","前提技術"),LifeBreadcrumbs(before));
        if (!locations.empty()) section(key.first==life::Gather?say("采集设施","採集設施","採取施設"):
            say("制作设施","製作設施","製作施設"),LifeBreadcrumbs(locations));
        if (key.first==life::Meal) {
            string results;
            for (auto& [tag,value]:row.facts) if (tag=="product") {
                auto item=life::ReadInt(value);
                Leaf food{life::Food,item};
                results+=LifeBook()->Find(food)?LifeLink(food):SupplyLink(item);
            }
            section(say("成品与效果","成品與效果","完成品・効果"),results);
        } else if (!other.empty()) section(say("产出","產出","産出"),LifeBreadcrumbs(other));
        if (auto found=LifeBook()->next.find(key);found!=LifeBook()->next.end()) {
            std::map<life::Kind,std::vector<Leaf>> buckets;
            for (auto leaf:found->second) buckets[leaf.first].push_back(leaf);
            for (auto& [kind,list]:buckets) {
                auto label=key.first==life::Food?say("对应食谱","對應食譜","関連レシピ"):
                    kind==life::Tech?say("后续科技","後續科技","次の技術"):
                    say("相关","相關","関連")+" · "+LifeSection(kind);
                string links=LifeBreadcrumbs(list);
                if (list.size()>10) out+="<details class=atlas-skill><summary>"+label+" · "+to_string(list.size())+
                    "</summary><nav class=atlas-links>"+links+"</nav></details>";
                else section(label,links);
            }
        }
        return out;
    }
    string LifeId(Leaf key) const {
        if (key.first==life::Meal && key.second>=life::mealOffset)
            return say("配方","配方","レシピ")+" #"+to_string(key.second-life::mealOffset);
        return "#"+to_string(key.second);
    }
    string LifeDetails(Leaf key,bool source=false) const {
        auto* v=LifeBook();
        auto* r=v?v->Find(key):nullptr;
        if (!r) return Empty();
        auto* local=LifeTranslation(key);
        auto title=Escape(LifeName(key));
        string out="<div class=life-sheet><div class=life-intro>"+LifeIcon(key,92)+"<div><p class=atlas-meta>"+
            LifeSection(key.first)+" · "+LifeId(key)+"</p><h2>"+title+"</h2></div></div>";
        out+=LifeSource(source);
        if (key.first==life::Star) out+=LifeStars(key.second);
        auto prose=[&](const LeafRow& row) {
            string text;
            if (!row.description.empty()) text+="<p>"+Escape(Ink(row.description))+"</p>";
            if (!row.summary.empty()) text+="<p class=atlas-meta>"+Escape(Ink(row.summary))+"</p>";
            return text;
        };
        out+=prose(*local);
        if (local!=r && (local->name!=r->name || local->description!=r->description))
            out+="<details class=atlas-skill><summary>"+say("服区原文","伺服器原文","サーバーの原文")+" · "+
                Escape(r->name)+"</summary>"+prose(*r)+"</details>";
        string actions;
        if (source) actions+=Choice(LifeUrl(key),Label("life")+" →",false);
        if (data.matches) {
            auto link=data.matches->relatedShelf.find(key);
            if (link!=data.matches->relatedShelf.end()) {
                auto* ref=link->second;
                actions+=Choice(ArticleURL(string(ref->site->origin)+ref->page->path),
                    say("国服资料","國服資料","中国版資料")+" · "+ShelfTitle(*ref->shelf)+" →",false);
            }
        }
        if (key.first==life::Tech) actions+=Choice(TechAddress(key.second),ResearchName()+" →",false);
        if (key.first==life::Saddle) actions+=Choice(ToolAddress("mount"),RidingTitle()+" →",false);
        if (key.first==life::Crop || key.first==life::Building || key.first==life::Gather)
            actions+=Choice(Link("work"),Label("work")+" →",false)+Choice(ToolAddress("sell"),SaleTitle()+" →",false);
        if (key.first==life::Collect && r->item) actions+=MapLinks("item",r->item);
        if (key.first==life::Card) {
            if (CaptureBook() && odds::CardSlot(key.second)>=0)
                actions+=Choice(CatchURL(126,key.second),CatchName()+" →",false);
            if (RatesEdition(0)) actions+=Choice(RatesURL(0,key.second==10?0:5),RatesName()+" →",false);
            auto report=TopicFilter(f,3);
            actions+=Choice(Url(report,"view"),SourceName(report)+" →",false);
        }
        if (key.first==life::Meal) actions+=Choice(SearchFor("food",local->name),Label("food")+" →",false);
        Leaf recipe=key;
        if (r->item && !v->formulas.contains(recipe)) {
            recipe=v->dishes.contains(r->item)?v->dishes.at(r->item):Leaf{life::Make,r->item};
        }
        if (v->formulas.contains(recipe)) actions+=Choice(MakeAddress(recipe),MakeName()+" →",false);
        if (!actions.empty()) out+="<nav class=atlas-links>"+actions+"</nav>";
        out+=LifeValues(key,*r);
        out+=LifeConnections(key,*r);
        if (auto it=v->formulas.find(recipe);it!=v->formulas.end()) out+=RecipeSummary(recipe,it->second);
        if (key.first==life::Set) {
            string links;
            for (auto& [id,group]:v->gearSet)
                if (group==key.second && Linked(library::Gear,id)) links+=Labelled(library::Gear,id);
            if (!links.empty()) out+="<h3>"+Label("gear")+"</h3><nav class=atlas-links>"+links+"</nav>";
        }
        if (r->item) out+=LifeRelations("item",r->item,key);
        if (!source && data.matches) {
            const auto& path=life::references[key.first];
            if (!path.empty()) {
                auto address=string(path)+to_string(key.second);
                for (const auto& article:data.matches->links) {
                    if (article.manual!=key || !article.page->path.ends_with(address)) continue;
                    out+="<p class=atlas-meta>"+say("对照目录","對照目錄","参照目録")+" · "+Credit(Escape(article.site->name))+"</p>";
                    break;
                }
            }
        }
        return out+"</div>";
    }
    string LifeGuide() const {
        const auto* v=LifeBook();
        auto active=life::Section(f.collection);
        bool all=f.book=="all";
        if (!v) {
            if (all) return {};
            return "<p class=atlas-meta>"+say("本服资料正在整理。可以先查道具与派驻。",
                "本服資料正在整理，可先查道具與配置。","このサーバーのデータを準備中です。")+"</p><nav class=atlas-links>"+
                Choice(Link("item"),Label("item"),false)+Choice(Link("work"),Label("work"),false)+"</nav>";
        }
        if (!all && f.entry) return LifeDetails({active,f.entry});
        string out;
        if (!all) {
            out="<section class=life-directory><nav class=atlas-links>"+
                Choice(LifeUrl({life::Count,0},true),say("全部","全部","すべて"),active==life::Count);
            for (int i=0;i<life::Count;++i) {
                auto kind=life::Kind(i);
                if (v->totals[i]) out+=Choice(LifeUrl({kind,0},true),LifeSection(kind),active==kind);
            }
            out+="</nav><nav class=atlas-links>"+Choice(ToolAddress("make"),MakeName()+" →",false)+
                Choice(ToolAddress("tech"),ResearchName()+" →",false)+"</nav>"+LifeSource()+"</section>";
            if (active==life::Count && query.empty()) {
                out+="<div class=life-chapters>";
                for (auto k:{life::Make,life::Tech,life::Card,life::Meal,life::Saddle,life::Building,life::Crop,
                             life::Forge,life::Gather,life::Food,life::Quest,life::Star,life::Set,life::Collect,life::Tool,life::Coin}) {
                    auto link=LifeUrl({k,0});
                    string preview,illustration;
                    std::set<string> names;
                    for (auto it=v->records.lower_bound({k,0});it!=v->records.end() && it->first.first==k && names.size()<3;++it) {
                        auto name=LifeName(it->first);
                        if (names.insert(name).second) preview+=LifeLink(it->first);
                        if (illustration.empty()) illustration=LifeIcon(it->first,42);
                    }
                    out+="<section><h3>"+Choice(link,"<span>"+illustration+LifeSection(k)+"</span><small>"+to_string(v->totals[k])+" →</small>",false)+
                        "</h3><nav class=atlas-links>"+preview+"</nav></section>";
                }
                return out+"</div>";
            }
        }
        std::vector<Card> rows;
        std::vector<Leaf> ids;
        for (const auto& [key,row]:v->records) {
            if (!all && active!=life::Count && active!=key.first) continue;
            if (!query.empty()) {
                bool hit=Match(to_string(key.second)) || Match(LifeSection(key.first)) ||
                    Match(row.name) || Match(row.description) || Match(row.summary) || Match(LifeName(key));
                if (!hit) for (auto& book:data.lifeGuide) {
                    auto* ref=book?book->Find(key):nullptr;
                    if (ref && (Match(ref->name) || Match(ref->description))) {hit=true;break;}
                }
                if (!hit) continue;
            }
            auto meta=LifeSection(key.first)+" · "+LifeId(key);
            if (key.first==life::Gather && row.level>0) meta+=" · Lv."+to_string(row.level);
            ids.push_back(key);
            rows.push_back({LifeUrl(key,true),LifeName(key),meta,{}});
        }
        auto begin=all||rows.empty()?0u:std::min((rows.size()-1)/24,std::size_t(f.page-1))*24;
        for (auto i=begin;i<std::min(rows.size(),begin+(all?4:24));++i) {
            rows[i].photo=LifeIcon(ids[i]);
        }
        return out+Cards("life",rows);
    }
