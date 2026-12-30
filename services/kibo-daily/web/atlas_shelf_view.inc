    string ShelfTitle(const readings::ShelfSection& group) const {
        return string(lang==2?group.ja:lang==1?group.tw:group.zh);
    }
    string ShelfURL(string_view section,string_view search={}) const {
        auto next=f;
        next.book="sources"; next.page=1; next.atlasPick=0; next.entry=0;
        next.site="archive"; next.original.clear(); next.topic.clear(); next.reference.clear();
        next.within.clear();next.q=search;next.collection=section;
        auto url=AtlasUrl(next,"sources",0,true);
        url.replace(url.rfind('#'),string::npos,"#shelves");
        return url;
    }
    string ShelfNavigation() const {
        if (!data.matches || data.matches->shelfCounts.empty() || (!f.site.empty() && f.site!="archive")) return {};
        auto& counts=data.matches->shelfCounts;
        auto* chosen=readings::ShelfByKey(f.collection);
        string_view active=chosen?chosen->Module():string_view{};
        auto entries=[&](string_view parent) {
            string links;
            for (auto& group:readings::shelfSections) {
                if (group.parent!=parent) continue;
                auto it=counts.find(group.key);
                if (it==counts.end() || !it->second) continue;
                auto label=ShelfTitle(group)+" <small>"+to_string(it->second)+"</small>";
                links+=Choice(ShelfURL(group.key),label,(parent.empty()?active:f.collection)==group.key);
            }
            return links;
        };
        string section=chosen?ShelfTitle(*chosen):""s;
        auto title=say("国服资料分册","國服資料分冊","中国版資料・分冊");
        string out="<section id=shelves><details class=shelf-books"+(f.site=="archive" && !chosen?" open"s:""s)+
            "><summary>"+title+(section.empty()?""s:" · "+section)+
            "</summary><nav>"+entries({})+"</nav></details>";
        if (chosen) {
            auto sub=entries(active);
            if (!sub.empty()) {
                auto all=Choice(ShelfURL(active),say("全部","全部","すべて"),chosen->parent.empty());
                out+="<nav class=shelf-children>"+all+sub+"</nav>";
            }
            out+="<div class=shelf-current><strong>"+section+"</strong>"+Choice(ShelfURL({}),
                say("切换分册","切換分冊","ほかの分冊へ")+" →",false)+"</div>";
            auto dest=f;dest.page=1;dest.q.clear();
            out+="<form class=shelf-search method=get action=\"/atlas#shelves\">"+Hidden("book","sources")+Hidden("region",f.region)+
                Hidden("site","archive")+Hidden("list",f.collection)+ViewFields(dest);
            if (!f.edition.empty()) out+=Hidden("edition",f.edition);
            if (f.language=="zh-CN" && (f.edition=="zh-TW" || f.edition=="ja-JP")) out+=Hidden("lang",f.language);
            if (f.period!=7) out+=Hidden("period",to_string(f.period));
            if (!f.day.empty()) out+=Hidden("day",f.day);
            auto hint=say("在这册里查找","在這冊裡查找","分冊内を検索");
            out+="<input name=q type=search maxlength=60 aria-label=\""+hint+"\" placeholder=\""+hint+
                "\" value=\""+Escape(f.q)+"\"><button type=submit>"+say("查找","查找","検索")+"</button>";
            if (!f.q.empty()) out+=Choice(ShelfURL(f.collection),say("清除","清除","解除"),false);
            out+="</form>";
        }
        return out+"</section>";
    }
    string ShelfSummary(const readings::Link& row) const {
        if (!row.shelf || !row.note) return {};
        string info;
        auto add=[&](string_view key,string_view suffix={}) {
            auto v=readings::FactOf(*row.note,key);
            if (v.empty() || v.size()>150) return;
            if (!info.empty()) info+=" · ";
            info+=Escape(Ink(string(v)))+string(suffix);
        };
        auto section=row.shelf->key;
        if (section=="orders") {add("提交材料");add("硬币奖励",say(" 硬币"," 硬幣"," コイン"));}
        else if (section=="food") {add("烹饪效果");add("持续时间");}
        else if (section=="kiboduel") {add("对决区域");add("对手等级");}
        else if (section=="pet") {add("元素");add("阶段");add("家园工种");}
        else if (section=="equipment") {add("部位");add("职业");add("主属性");add("套装");}
        else if (section=="enemy") {add("类型");add("元素");}
        else if (section=="guide") {add("操作");add("相关机制");}
        else if (section=="task") {add("任务类型");add("关联角色");add("活动");}
        else if (section=="achievement") {add("册别");add("系列");add("奖章");}
        else if (section=="seeds") {add("适用田地");add("种植时长");}
        else if (section=="products") {add("产出类型");add("制作材料");}
        else if (section=="levels") {add("累计经验",say(" 经验"," 經驗"," EXP"));add("新增特权");}
        else if (section=="abyss") {add("标签");add("克制属性");}
        else if (section=="reading") {add("分区");add("标签");}
        else if (section=="hero" || section=="soulessence") {add("稀有度");add("职业");add("元素");add("属性");}
        else if (row.shelf->Module()=="dungeon") {add("关卡");add("体力",say(" 体力"," 體力"," スタミナ"));add("奖励预览");}
        else if (row.shelf->Module()=="items") {add("品质与用途");add("解锁所需");}
        else {add("项目");add("标签");add("移动方式");}
        return info.empty()?""s:"<span class=shelf-summary>"+info+"</span>";
    }
    struct Offer {
        string_view material;
        int quantity{},coins{};
        explicit operator bool() const {return quantity && coins && !material.empty();}
        static Offer Read(const readings::Link& row) {
            if (!row.shelf || row.shelf->key!="orders" || !row.note) return {};
            auto ingredients=readings::FactOf(*row.note,"提交材料");
            auto pos=ingredients.find("×");
            if (pos==string_view::npos || ingredients.find("、")!=string_view::npos) return {};
            return {readings::Trim(ingredients.substr(0,pos)),readings::Number(ingredients.substr(pos+string_view("×").size())),
                readings::Number(readings::FactOf(*row.note,"硬币奖励"))};
        }
        string Price() const {
            if (!*this) return {};
            auto value=(std::int64_t(coins)*100+quantity/2)/quantity;
            return to_string(value/100)+"."+(value%100<10?"0":"")+to_string(value%100);
        }
    };
    string OrderCompare(const readings::Link& current) const {
        auto offer=Offer::Read(current);
        if (!offer || !data.matches) return {};
        struct Rate {Offer offer; const readings::Link* link;};
        std::vector<Rate> rates;
        for (auto& [path,link]:data.matches->byShelfPath) {
            if (!path.starts_with("home/order-") || !link->game || !current.game || *link->game!=*current.game) continue;
            auto other=Offer::Read(*link);
            if (other && other.material==offer.material) rates.push_back({other,link});
        }
        std::stable_sort(rates.begin(),rates.end(),[](const Rate& a,const Rate& b) {
            return std::int64_t(a.offer.coins)*b.offer.quantity>std::int64_t(b.offer.coins)*a.offer.quantity;
        });
        auto unit=say(" 硬币 / 件"," 硬幣 / 件"," コイン / 個");
        string out="<section class=order-compare><h3>"+say("订单折算 · ","訂單折算 · ","注文単価 · ")+Escape(offer.material)+" · "+offer.Price()+unit+"</h3>";
        out+="<p class=atlas-meta>"+say("仅按硬币奖励除以交付数量。同材料的单品订单按单价排序，签章另列，请核对解锁等级。",
            "僅按硬幣獎勵除以交付數量。同材料單品訂單依單價排序，簽章另列，請核對解鎖等級。",
            "コイン報酬を納品個数で割った値です。単一素材の注文を単価順に表示します。スタンプと解放レベルは別にご確認ください。")+"</p>";
        if (SaleBook()) {
            int found=0;
            for (auto& good:data.journey.shelf[SaleEdition()]->rows) {
                auto id=library::detail::Positive(good.key);
                if (!id || !SaleBook()->goods.contains(id)) continue;
                auto* obj=data.matches->Get("item",id);
                if (!obj || obj->name[0]!=offer.material) continue;
                if (found) {found=0;break;}
                found=id;
            }
            auto v=toolbox::Initial(toolbox::market);v[0]=found;v[1]=std::min(10000,offer.quantity);
            auto label=say("另查商店售价","另查商店售價","売却価格を確認");
            if (found) label+=" · "+Escape(offer.material)+" ×"+to_string(v[1]);
            out+="<nav class=atlas-links>"+Choice(found?SaleURL(v,{}):ToolAddress("sell"),Realm(f)+" · "+label+" →",false)+"</nav>";
        }
        if (rates.size()>1) {
            out+="<ol>";
            for (auto& [r,link]:rates) {
                bool here=link==&current;
                auto& note=*link->note;
                auto name=Escape(note.title);
                if (!here) name=Choice(ArticleURL(string(link->site->origin)+link->page->path),name,false);
                out+=string("<li")+(here?" aria-current=true":"")+"><div>"+name+
                    "<small>"+Escape(readings::FactOf(note,"解锁等级"))+" · "+Escape(readings::FactOf(note,"标签"))+
                    "</small></div><span>"+to_string(r.coins)+" ÷ "+to_string(r.quantity)+"</span><strong>"+
                    r.Price()+"</strong></li>";
            }
            out+="</ol>";
        }
        return out+"</section>";
    }
    string TutorialSteps(const readings::Link& row) const {
        if (!data.matches || !row.note) return {};
        auto& name=row.note->title;
        std::vector<const readings::Link*> pages;
        for (auto& [path,link]:data.matches->byShelfPath)
            if (path.starts_with("guide/") && link->note->title==name) pages.push_back(link);
        std::sort(pages.begin(),pages.end(),[](auto* a,auto* b) {
            auto id=[](auto* r){return readings::Number(string_view(r->page->path).substr(6));};
            return id(a)<id(b);
        });
        string out;
        auto path=string_view(row.page->path);
        if (name=="星鸣技" && path=="guide/103") out=say("切到要操作的角色，按 E 释放该角色的星鸣技。","切到要操作的角色，按 E 釋放該角色的星鳴技。","操作キャラを選び、E キーで固有のスキルを発動します。");
        if (path=="guide/104" && name=="星决蓄能与星决技") out=say("攻击和完美闪避都能积攒星决能量，等待也会恢复。蓄满后按 R。","攻擊和完美閃避都能積攢星決能量，等待也會恢復。蓄滿後按 R。","攻撃・ジャスト回避・時間経過でゲージが溜まります。満タンで R キーを押します。");
        if (name=="暗焰兽" && path.starts_with("guide/1850")) out=say("先看暗焰兽如何蓄力。身上出现护盾时集中破盾，场上出现能量球时击破全部三颗。及时完成对应动作可以打断蓄力。","先看暗焰獸如何蓄力。身上出現護盾時集中破盾，場上出現能量球時擊破全部三顆。及時完成對應動作可以打斷蓄力。","チャージ中の行動に注目。シールドなら集中攻撃で破壊し、エネルギー球なら 3 個すべてを壊すと大技を中断できます。");
        if (name=="家园建造" && path.starts_with("guide/40")) out=say("走到高亮的可建造区，从快捷栏选已做好的建筑，移到目标位置，再调方向并放置。","走到高亮的可建造區，從快捷欄選已做好的建築，移到目標位置，再調方向並放置。","建築可能エリアに入り、ショートカットから作成済みの建物を選びます。位置と向きを調整して設置します。");
        if (name=="奇波与属性" && path.starts_with("guide/50")) out=say("按 Tab 集中精神，确认隐秘之物对应的属性。让主属性吻合的奇波靠近，再施放技能。","按 Tab 集中精神，確認隱秘之物對應的屬性。讓主屬性吻合的奇波靠近，再施放技能。","Tab で集中して隠された対象の属性を確認します。主属性が合うキボを近くに呼び、スキルを使います。");
        if (name=="耕作模式" && path=="guide/1000") out=say("在家园可建造区域内按 E 进入耕作模式。","在家園可建造區域內按 E 進入耕作模式。","ホームの建築可能エリアで E キーを押して耕作モードに入ります。");
        if (name=="奇波解谜网格" && path=="guide/8801") out=say("长按 Q 打开奇波解谜网格。","長按 Q 開啟奇波解謎網格。","Q キーを長押ししてキボの謎解きグリッドを開きます。");
        if (name=="集中" && path=="guide/9101") out=say("按 Tab 集中精神，查看附近的特殊物件。","按 Tab 集中精神，查看附近的特殊物件。","Tab で集中して、周囲の特殊なオブジェクトを探します。");
        if (!out.empty()) out="<p class=shelf-instruction>"+out+"</p>";
        if (pages.size()>1) {
            out+="<nav class=\"atlas-links shelf-steps\"><strong>"+say("同题图解","同題圖解","関連図解")+"</strong>";
            int i=0;
            for (auto* step:pages) out+=Choice(ArticleURL(string(step->site->origin)+step->page->path),to_string(++i),step==&row);
            out+="</nav>";
        }
        return out;
    }
    string ShelfActions(const readings::Link& row) const {
        auto& part=*row.shelf;
        string links=Choice(ShelfURL(part.key),ShelfTitle(part)+" →",false);
        if (row.page) links+=BuyLinks(row.page->path);
        if (part.key=="shops") {
            auto cycle=row.note?readings::FactOf(*row.note,"限购周期"):string_view{};
            links+=Choice(ShopURL(cycle=="每日"?0:cycle=="每月"?2:1),ShopTitle()+" →",false);
        }
        if (row.manual.first!=web::life::Count && LifeBook() && LifeBook()->Find(row.manual))
            links+=Choice(LifeUrl(row.manual),Label("life")+" · "+Escape(LifeName(row.manual))+" →",false);
        if (row.object && !LocalTarget(*row.object).empty())
            links+=Choice(LocalTarget(*row.object),Label(row.object->book)+" #"+to_string(row.object->id),false);
        if (part.key=="saddles" && data.matches) {
            auto id=readings::Number(string_view(row.page->path).substr(6));
            auto* pet=data.matches->Get("kibo",id);
            if (pet && pet->name[0]+"鞍具"==row.note->title && !LocalTarget(*pet).empty())
                links+=Choice(LocalTarget(*pet),Label("kibo")+" · "+Escape(pet->Name(lang)),false);
        }
        if (part.key=="pet" && row.object && data.matches) {
            auto it=data.matches->byShelfPath.find("items/"+to_string(row.object->id));
            if (it!=data.matches->byShelfPath.end() && it->second->shelf && it->second->shelf->key=="saddles" &&
                it->second->note->title==row.object->name[0]+"鞍具")
                links+=Choice(ArticleURL(string(it->second->site->origin)+it->second->page->path),ShelfTitle(*it->second->shelf),false);
        }
        if (part.key=="kiboduel") links+=Choice(ToolAddress("duel"),say("对决试配","對決試配","対決編成")+" →",false);
        if (part.key=="products") links+=Choice(ToolAddress("make"),say("制作清单","製作清單","製作リスト")+" →",false);
        if (part.key=="guide" || part.key=="enemy") {
            auto name=string_view(row.note->title);
            auto related=part.key=="guide"?"enemy":"guide";
            if (data.matches && std::any_of(data.matches->byShelfPath.begin(),data.matches->byShelfPath.end(),[&](auto& p) {
                    return p.second->shelf && p.second->shelf->key==related && p.second->note->title==name;
                }))
                links+=Choice(ShelfURL(related,name),ShelfTitle(*readings::ShelfByKey(related))+" →",false);
        }
        return "<nav class=\"atlas-links shelf-actions\">"+links+"</nav>";
    }
