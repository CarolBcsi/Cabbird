    using Slot=web::shopping::Slot;
    using ShopList=web::shopping::Catalogue;
    string ShopTitle() const {return say("商店限购","商店限購","購入制限");}
    string CycleName(int cycle) const {
        return cycle==2?say("每月","每月","月ごと"):cycle==1?say("每周","每週","週ごと"):say("每日","每日","毎日");
    }
    string ShopURL(int cycle,int id=0,bool filter=false) const {
        auto dest=f;
        dest.entry=dest.atlasPick=0;dest.page=1;
        dest.collection.clear();dest.reference.clear();
        dest.book="tools";dest.plan={"shops",toolbox::Initial(toolbox::shoppingList),true,{}};
        auto& v=dest.plan.values;
        v[0]=cycle;v[1]=id;
        if (filter && f.plan.mode=="shops") v[5]=f.plan.values[5];
        else dest.q.clear();
        auto url=AtlasUrl(dest,"tools",0,true);
        url.replace(url.rfind('#')+1,string::npos,id?"checkout":"shops");
        return url;
    }
    const readings::Link* ShopRecord(string_view path) const {
        if (!data.matches) return nullptr;
        auto row=data.matches->byShelfPath.find(path);
        return row!=data.matches->byShelfPath.end()?row->second:nullptr;
    }
    string ShopItem(string_view path,const string& title) const {
        auto* row=ShopRecord(path);
        if (!row || !row->page || !row->site) return Escape(Ink(title));
        auto url=ArticleURL(string(row->site->origin)+row->page->path);
        auto caption=Escape(Ink(title));
        if (url.empty() || !url.starts_with('/')) return caption;
        return Choice(url,caption+" →",false);
    }
    string BuyLinks(string_view path) const {
        if (!data.shops) return {};
        string links;
        std::set<int> tiers;
        for (auto& offer:data.shops->offers) {
            if (offer.path!=path && "home/shop-"+to_string(offer.id)!=path) continue;
            if (!tiers.insert(offer.id).second) continue;
            links+=Choice(ShopURL(offer.cycle,offer.id),CycleName(offer.cycle)+
                say("限购 ","限購 ","上限 ")+Format(offer.limit)+" · "+Format(offer.price)+" "+
                Escape(Ink(offer.currency))+" →",false);
        }
        return links;
    }
    string ShopChecks(const string& key,int next,const string& item) const {
        auto label=Escape(Ink(item));
        return "<span class=shop-checks><label><input type=checkbox autocomplete=off data-ink=\"paid-"+key+
            "\" data-stroke=\""+to_string(next)+"\"><span>"+say("已买","已買","購入済み")+
            "<span class=shop-sr> "+label+"</span></span></label><label><input type=checkbox autocomplete=off data-ink=\"mute-"+
            key+"\"><span>"+say("不提醒","不提醒","対象外")+"<span class=shop-sr> "+label+"</span></span></label></span>";
    }
    string ShopTabs(const ShopList& shop,int cycle,std::int64_t now) const {
        std::array<int,3> counts{};
        for (auto& g:shop.daily) counts[0]+=g.count;
        for (auto& o:shop.offers) ++counts[o.cycle];
        auto out="<nav class=shop-tabs aria-label=\""+say("刷新周期","更新週期","更新周期")+"\">";
        for (int i=0;i<3;++i) {
            auto reset=web::shopping::Boundary(shop,i,now);
            auto hours=reset.seconds/3600,minutes=reset.seconds/60%60;
            auto wait=(hours>=24?Format(hours/24)+say(" 天 "," 天 "," 日 "):""s)+
                (hours?Format(hours%24)+say("时","時","時間"):""s)+
                Format(minutes)+say(" 分"," 分"," 分");
            if (hours>=24) wait=Format(hours/24)+say("天","天","日")+Format(hours%24)+say("时","時","時間");
            if (!(hours || minutes)) wait=say("不足 1 分","不足 1 分","1 分未満");
            auto label="<span>"+CycleName(i)+" <b>"+to_string(counts[i])+
                "</b></span><small>"+SaleDate(reset.next).substr(5)+" · "+HourStamp(shop.hour*60)+
                "</small><small>"+say("还剩 ","還剩 ","あと ")+wait+"</small>";
            out+=Choice(ShopURL(i),label,cycle==i);
        }
        return out+"</nav>";
    }
    string ShopCalculator(const Slot& offer,int rank,int next) const {
        auto v=f.plan.values;
        bool stale=(v[6] && v[6]!=next) || (v[7] && v[7]!=exchange::RealmCode(f.region));
        if (stale) v[2]=v[3]=v[4]=0;
        auto unit=Escape(Ink(offer.currency));
        auto n=offer.id;
        auto out="<section id=checkout class=shop-line><small>"+CycleName(offer.cycle)+" · "+Escape(Ink(offer.store))+
            " · #"+to_string(n)+"</small><h3>"+ShopItem(offer.path,offer.name)+"</h3>";
        auto put=[&](int i,const string& key) {return ToolField(v,i,key,toolbox::shoppingList);};
        out+="<p>"+Format(offer.price)+" "+unit+say(" 换 "," 換 "," で ")+Format(offer.pack)+
            say(" 件 · 限购 "," 件 · 限購 "," 個 ・ 上限 ")+Format(offer.limit)+say(" 份"," 份"," 回");
        if (offer.level) out+=" · "+say("星识","星識","星識")+" Lv."+Format(offer.level);
        out+="</p><form class=tool-form action=\"/atlas#shop-total\" method=get>"+ToolInputs("shops")+
            Hidden("cycle",to_string(offer.cycle))+Hidden("slot",to_string(n))+Hidden("rank",to_string(rank))+
            Hidden("until",to_string(next))+Hidden("realm",to_string(exchange::RealmCode(f.region)));
        if (!f.q.empty()) out+=Hidden("q",f.q);
        out+="<fieldset><legend>"+say("兑换试算","兌換試算","交換シミュレーション")+"</legend><div>"+
            put(2,say("持有","持有","所持")+" · "+unit)+put(3,say("本期已买份数","本期已買份數","今期の購入回数"))+
            put(4,say("还想换几份","還想換幾份","追加希望回数"))+
            "</div></fieldset><div class=atlas-links><button>"+say("算花费","計算花費","計算")+"</button>"+
            Choice(ShopURL(offer.cycle,n,true),say("清零","清零","クリア"),false)+
            Choice("#st"+to_string(n),say("回到该档","回到該檔","一覧に戻る"),false)+"</div></form>";
        out+="<div id=shop-total>";
        if (stale) out+="<p role=status>"+say("已换期或换服，上次试算已清空。","已換期或換服，上次試算已清空。",
            "期間またはサーバーが変わったため試算をリセットしました。")+"</p>";
        if (v[3]>offer.limit) {
            out+="<p role=alert>"+say("已买份数超过本期上限，请检查。","已買份數超過本期上限，請檢查。",
                "購入回数が上限を超えています。")+"</p>";
        } else {
            const int left=offer.limit-v[3];
            int quantity=v[4]?std::min(left,v[4]):left;
            auto cost=std::int64_t(offer.price)*quantity;
            auto can=std::min(quantity,v[2]/offer.price);
            if (rank && rank<offer.level) can=0;
            out+="<div role=status><p>"+say("余量 ","餘量 ","残り ")+Format(left)+say(" 份"," 份"," 回")+" · "+
                say("计划换 ","計畫換 ","予定 ")+Format(quantity)+say(" 份"," 份"," 回")+
                " · "+Format(std::int64_t(quantity)*offer.pack)+say(" 件"," 件"," 個")+"</p>";
            if (v[4]>left) out+="<p>"+say("超出余量，按剩余上限试算。","超出餘量，按剩餘上限試算。","残り回数までで計算しました。")+"</p>";
            if (rank && rank<offer.level) out+="<p>"+say("当前输入的星识等级未解锁。","目前輸入的星識等級未解鎖。","指定した星識レベルでは未解放です。")+"</p>";
            out+="<strong>"+say("需 ","需 ","必要 ")+Format(cost)+" "+unit+"</strong><p>"+
                say("现在可换 ","現在可換 ","今交換できる回数 ")+Format(can)+say(" 份"," 份"," 回")+" · "+
                (cost>v[2]?say("还差 ","還差 ","不足 "):say("余下 ","餘下 ","残額 "))+Format(std::abs(cost-v[2]))+
                " "+unit+"</p></div>";
        }
        out+="</div><small>"+say("目标填 0 按剩余额度算。试算数值随网址保留，勾选不会更改数量。",
            "目標填 0 按剩餘額度計算。試算數值隨網址保留，勾選不會更改數量。",
            "希望回数が 0 なら残りすべてです。試算値は URL に残ります。チェックは試算に影響しません。")+"</small>";
        if (auto* source=ShopRecord("home/shop-"+to_string(n));source && source->note)
            out+="<nav class=atlas-links>"+ShopItem(source->page->path,say("家园商店档案","家園商店檔案","ショップの資料"))+"</nav>";
        return out+"</section>";
    }
    string ShopDays(const ShopList& list,int next) const {
        auto out="<p>"+say("来源公布了各商店的每日档数。能对上的商品可查购入价，每档可买份数以游戏为准。",
            "來源公布了各商店的每日檔數。能對上的商品可查購入價，每檔可買份數以遊戲為準。",
            "日次は店舗ごとの枠数を掲載しています。照合済みの商品の価格を確認できます。購入上限はゲーム内でご確認ください。")+"</p>";
        for (auto& group:list.daily) {
            string rows;
            if (data.matches) for (auto [path,row]:data.matches->byShelfPath) {
                if (!row || !row->shelf || row->shelf->key!="shops" || !row->note) continue;
                auto& note=*row->note;
                if (readings::FactOf(note,"限购周期")!="每日") continue;
                auto tag=readings::FactOf(note,"店铺");
                auto match=group.title;
                for (auto pos=match.find(" · ");pos!=string::npos;pos=match.find(" · ")) match.replace(pos,4,"-");
                if (tag.empty() || !(match==tag || match.ends_with("-"+string(tag)))) continue;
                auto price=readings::FactOf(note,"硬币售价");
                auto unlock=readings::FactOf(note,"解锁等级");
                auto unit=readings::FactOf(note,"支付资源");
                rows+="<li>"+ShopItem(path,note.title)+"<small>"+Escape(unlock)+" · "+
                    (!price.empty() && price!="0"?Escape(price)+" "+Escape(Ink(unit)):
                     say("兑换条件待核","兌換條件待核","交換条件は未確認"))+"</small></li>";
            }
            auto key="day-"+to_string(group.shop);
            out+="<section class=shop-day><header><h4>"+Escape(Ink(group.title))+" · "+Format(group.count)+
                say(" 档"," 檔"," 枠")+"</h4>"+ShopChecks(key,next,group.title)+"</header>";
            if (!rows.empty()) out+="<ul>"+rows+"</ul>";
            out+="</section>";
        }
        return out;
    }
    string ShopGoods(const ShopList& shop,int cycle,int next) const {
        auto v=f.plan.values;
        using Rows=std::vector<const Slot*>;
        std::map<string,Rows> groups;
        std::vector<string> order;
        const Slot* selected{};
        int count{};
        for (const auto& slot:shop.offers) {
            if (cycle!=slot.cycle) continue;
            if (v[1]==slot.id) selected=&slot;
            else if ((v[5] && slot.level>v[5]) || (!query.empty() && !Match(slot.store) && !Match(slot.currency) && !Match(Ink(slot.store)) &&
                !Match(Ink(slot.name)) && !Match(Ink(slot.currency)) &&
                !Match(slot.name) && !Match(to_string(slot.id)) && !Match(slot.path))) continue;
            if (!groups.contains(slot.store)) order.push_back(slot.store);
            groups[slot.store].push_back(&slot);++count;
        }
        string out;
        if (selected) out+=ShopCalculator(*selected,v[5],next);
        else if (v[1]) out+="<p role=status>"+say("本期没有这档商品，已回到清单。","本期沒有這檔商品，已回到清單。",
            "この期間に該当する商品がないため一覧を表示します。")+"</p>";
        out+="<form action=\"/atlas#shops\" method=get class=\"tool-form shop-find\">"+ToolInputs("shops")+
            Hidden("cycle",to_string(cycle))+"<fieldset><legend>"+say("筛选商店与商品","篩選商店與商品","ショップと商品を検索")+
            " · "+to_string(count)+"</legend><div><label><span>"+say("商品、店铺、货币或编号","商品、店鋪、貨幣或編號","商品・店舗・通貨・番号")+
            "</span><input type=search name=q maxlength=40 value=\""+Escape(f.q)+"\"></label>"+
            ToolField(v,5,say("星识等级 · 0 不限","星識等級 · 0 不限","星識レベル・0 は全て"),toolbox::shoppingList)+
            "</div></fieldset><div class=atlas-links><button>"+say("查找","查找","検索")+"</button>"+
            Choice(ShopURL(cycle),say("显示全部","顯示全部","すべて表示"),false)+"</div></form>";
        if (!count) return out+"<p>"+say("没有匹配的档位。可以改用商品编号，或清除等级限制。","沒有符合的檔位。可以改用商品編號，或清除等級限制。",
            "一致する商品はありません。商品番号を使うか、レベル条件を解除してください。")+"</p>";
        out+="<nav class=\"atlas-links shop-toc\">";
        for (auto& group:order) out+=Choice("#shop"+to_string(groups.at(group).front()->id),
            Escape(Ink(group))+" <small>"+to_string(groups.at(group).size())+"</small>",false);
        out+="</nav>";
        out+="<label class=shop-focus><input autocomplete=off type=checkbox>"+say("只看未处理","只看未處理","未確認のみ")+"</label>";
        for (auto& group:order) {
            auto& rows=groups.at(group);
            std::map<string,std::int64_t> sums;
            string lines;
            for (auto* slot:rows) {
                auto& o=*slot;
                sums[o.currency]+=std::int64_t(o.price)*o.limit;
                auto key=to_string(o.id);
                auto* entry=ShopRecord(o.path);
                string icon;
                if (entry && entry->note && !entry->note->image.empty()) icon=Photo(entry->note->image,52);
                auto label=o.name+(o.pack<=1?""s:" ×"+Format(o.pack));
                auto qty=Format(o.limit)+say(" 份"," 份"," 回");
                auto terms=Escape(Ink(o.currency))+" · "+Format(o.price);
                lines+="<li id=st"+key+"><div class=shop-id>"+icon+"<div>"+ShopItem(o.path,label)+
                    "<small>"+(o.level?say("星识 Lv.","星識 Lv.","星識 Lv.")+to_string(o.level)+" · ":""s)+"#"+key+"</small></div></div>"+
                    "<div class=shop-cost><span>"+terms+"</span><b>"+say("限购 ","限購 ","上限 ")+qty+"</b></div>"+
                    ShopChecks(o.key,next,label+" #"+key)+
                    Choice(ShopURL(cycle,o.id,true),say("试算","試算","計算")+" →",false)+"</li>";
            }
            out+="<form class=shop-group id=shop"+to_string(rows.front()->id)+
                " data-sheet><header><h4>"+Escape(Ink(group))+"</h4><span>"+to_string(rows.size())+say(" 档"," 檔"," 枠")+
                "</span></header><ul>"+lines+"</ul><footer><span>"+say("以上各档买满","以上各檔買滿","全枠の上限合計");
            for (auto& [currency,total]:sums) out+=" · "+Escape(Ink(currency))+" <b>"+Format(total)+"</b>";
            out+="</span><button type=reset data-uncheck>"+say("重置本组","重設此組","この組を解除")+"</button></footer></form>";
        }
        return out;
    }
    string ShopDesk() const {
        auto links="<nav class=atlas-links>"+Choice(ToolAddress("sell"),SaleTitle()+" →",false)+
            Choice(ToolAddress("routine"),RoutineTitle()+" →",false)+
            Choice(ShelfURL("shops"),say("商店图鉴","商店圖鑑","ショップ図鑑")+" →",false)+"</nav>";
        auto text="<section id=shops class=\"tool-budget pet-study agenda shops\" data-agenda=\"shops-"+Escape(f.region)+
            "\"><h2>"+ShopTitle()+" · "+say("国服","國服","中国版")+"</h2>";
        if (!data.shops) return text+"<p>"+say("限购表暂不可用。","限購表暫不可用。","購入制限は取得できませんでした。")+"</p>"+links+"</section>";
        auto& shop=*data.shops;
        auto now=SaleClock();
        auto cycle=f.plan.values[0];
        auto next=web::shopping::Boundary(shop,cycle,now).next;
        text+="<p>"+say("北京时间 · 下次刷新","北京時間 · 下次更新","中国標準時・次回の更新")+" · UTC+8</p>"+ShopTabs(shop,cycle,now);
        if (f.region!="cn") text+="<p class=shop-warning>"+Realm(f)+" · "+say(
            "暂无该服限购表，下方仅为国服参考。勾选按当前服区单独保存。",
            "暫無該服限購表，下方僅為國服參考。勾選依目前伺服器分開儲存。",
            "このサーバーの購入制限は未確認です。中国版の参考情報を表示中。チェックはサーバーごとに保存します。")+"</p>";
        text+="<small class=atlas-meta>"+Credit(say("星原档案室 · 国服公测","星原檔案室 · 國服公測","星原档案室 · 中国版"))+
            " · "+to_string(shop.edition)+" · "+say("余时以打开页面时为准。","餘時以開啟頁面時為準。","残り時間はページを開いた時点の値です。")+"</small>";
        text+=links+TaskSettings(true);
        text+=cycle?ShopGoods(shop,cycle,next):ShopDays(shop,next);
        return text+"<script defer src=\"/assets/map.js?v="+web::MapRevision()+"\"></script></section>";
    }
