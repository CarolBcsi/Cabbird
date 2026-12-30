    using SaleValues=toolbox::Values;
    using Bag=exchange::Quantities;
    using Coins=exchange::Money;
    string SaleTitle() const {return say("家园交易","家園交易","ホームの売却");}
    std::size_t SaleEdition() const {
        std::size_t a=lang==3?journey::GoodsEN:journey::GoodsJP;
        std::size_t b=lang==3?journey::GoodsJP:journey::GoodsEN;
        auto ready=[&](std::size_t i){return data.journey.shelf[i] && data.journey.shelf[i]->market;};
        return !ready(a) && (ready(b) || !data.journey.shelf[a])?b:a;
    }
    const exchange::Board* SaleBook() const {
        auto& shelf=data.journey.shelf[SaleEdition()];
        return shelf?shelf->market.get():nullptr;
    }
    string SaleName(int id,const string& original) const {
        if (lang<2) if (auto* item=Linked(library::Item,id)) return TitleFor(library::Item,id,*item);
        return original;
    }
    string SaleGroup(const exchange::Board& b,int group) const {
        static constexpr std::array names{"","料理","粉和泥","工艺品","加工材料","矿石·皮肉","作物","牧场与奇波产物"};
        if (lang<2 && group>=1 && group<int(names.size())) return Ink(names[group]);
        return b.groups.at(group);
    }
    string ProductTag(const exchange::Board& b,int id) const {
        static constexpr std::array tags{"矿石","石料","木材","动物材料","皮革","金麦","丰盈玉米","脆心红萝",
            "新月薯","狼椒","红茄","糖心包菜","派派","水灵瓜","金沙南瓜"};
        if (lang<2 && id>=114 && id<114+int(tags.size())) return Ink(tags[id-114]);
        return b.tags.at(id);
    }
    string SaleTags(const exchange::Board& b,const exchange::Ids& tags) const {
        string value;
        for (int t:tags) value+=(value.empty()?"":" · "s)+ProductTag(b,t);
        return value;
    }
    string OfferName(const exchange::Board& b,int id) const {
        return (b.first==id?say("首次","首次","初回")+" · ":""s)+SaleTags(b,b.events.at(id));
    }
    std::size_t SaleStaff() const {return SaleEdition()==journey::GoodsEN?journey::StaffEN:journey::StaffJP;}
    const journey::Entry* SaleSite(const string& station) const {
        if (!station.empty()) if (auto& p=data.journey.shelf[SaleStaff()])
            for (auto& e:p->rows) if (e.key.starts_with("site-") && e.title==station) return &e;
        return nullptr;
    }
    string SaleStation(const string& station,bool link) const {
        if (auto* e=SaleSite(station)) {
            auto title=ArticleName(SaleStaff(),*e);
            return link?Choice(TravelLink(SaleStaff(),*e),Escape(title)+" →",false):title;
        }
        return link?Escape(station):station;
    }
    static string SaleDelta(Coins n) {
        return (n<0?"−"s:n>0?"+"s:""s)+Format(std::abs(n));
    }
    static int BagCount(const Bag& bag,int id) {
        auto it=bag.find(id);
        return it!=bag.end()?it->second:0;
    }
    static std::int64_t SaleClock() {
        using namespace std::chrono;
        return duration_cast<seconds>(system_clock::now().time_since_epoch()).count();
    }
    const exchange::Market* SaleSheet() const {
        return exchange::Current(data.market.get(),f.region,SaleClock())?data.market.get():nullptr;
    }
    static string SaleDate(int stamp) {
        auto text=to_string(stamp);
        if (text.size()!=8) return {};
        return text.substr(0,4)+"-"+text.substr(4,2)+"-"+text.substr(6);
    }
    string ShopTag(int id,string_view base) const {
        auto* active=SaleSheet();
        if (active && active->today.contains(id))
            return Realm(f)+" · "+say("今日收购 ","今日收購 ","本日の買取 ")+Format(active->today.at(id).sold);
        return say("参考基价 ","參考基價 ","参考基本価格 ")+string(base);
    }
    bool ShopScope(const SaleValues& v) const {
        return (!v[15] || v[15]==exchange::RealmCode(f.region)) &&
               (!v[16] || v[16]==exchange::SaleDay(f.region,SaleClock()));
    }
    string SaleURL(const SaleValues& v,const Bag& stock,string_view section="ledger",bool keep=false,bool reset=false) const {
        auto dest=f;
        dest.entry=dest.atlasPick=0;dest.page=1;dest.reference.clear();dest.collection.clear();
        if (!keep) dest.q.clear();
        dest.book="tools";dest.plan={"sell",v,true,stock};
        if (!reset && !f.plan.privateStock && f.plan.mode=="sell" && ShopScope(f.plan.values) && v[14]!=3)
            dest.plan.prices=f.plan.prices;
        dest.plan.values[15]=exchange::RealmCode(f.region);
        dest.plan.values[16]=exchange::SaleDay(f.region,SaleClock());
        auto url=AtlasUrl(dest,"tools",0,true);
        url.replace(url.rfind('#')+1,string::npos,section);
        return url;
    }
    string SaleFrom(int id) const {
        const auto* book=SaleBook();
        if (!book || !book->goods.contains(id)) return {};
        auto v=toolbox::Initial(toolbox::market);
        v[0]=id;
        string links=Choice(SaleURL(v,{}),SaleTitle()+" · "+ShopTag(id,Format(book->goods.at(id).price))+" →",false);
        links+=Choice(DeliveryURL(id),DeliveryTitle()+" →",false);
        auto goods=v;goods[17]=2;
        links+=Choice(SaleURL(goods,{},"item-"+to_string(id),false,true),DeskName(2)+" →",false);
        if (std::any_of(book->goods.begin(),book->goods.end(),[&](const auto& row){
            const auto& order=row.second.order;
            return row.first!=id && std::find(order.begin(),order.end(),id)!=order.end();
        })) {
            v[0]=0;v[9]=id;
            links+=Choice(SaleURL(v,{},"prices"),say("能做什么","能做什麼","加工先")+" →",false);
        }
        return links;
    }
    string MadeHere(const string& station) const {
        if (auto* book=SaleBook()) for (const auto& [id,p]:book->goods) if (p.station==station) {
            auto v=toolbox::Initial(toolbox::market);
            v[12]=id;
            return Choice(SaleURL(v,{},"prices"),SaleTitle()+" · "+say("出品","出品","生産品")+" →",false);
        }
        return {};
    }
    struct SalesDesk {
        const exchange::Board& book;
        SaleValues v;
        exchange::Offer offer;
        Bag bag;
        std::map<int,const journey::Entry*> pages;
        std::map<int,string> titles;
        std::map<string,int> factories;
        std::set<int> inputs;
        string note;
        const exchange::Market* forecast{};
        bool expired{};
    };
    static void ResetTags(SaleValues& v) {
        std::fill(v.begin()+toolbox::firstRaise,v.begin()+toolbox::market.size(),0);
    }
    SalesDesk SaleSettings(const exchange::Board& book) const {
        auto v=f.plan.calculated?f.plan.values:toolbox::Initial(toolbox::market);
        bool stale=!ShopScope(v);
        if (stale) {
            auto clean=toolbox::Initial(toolbox::market);
            for (int keep:{0,1,6,7,9,12,17}) clean[keep]=v[keep];
            v=clean;
        }
        if (v[4]==501) v[4]=book.percent;
        SalesDesk s{book,v,{},{},{},{},{},{},{}};
        for (auto& row:data.journey.shelf[SaleEdition()]->rows) {
            int id=library::detail::Positive(row.key);
            s.pages[id]=&row;
            s.titles[id]=SaleName(id,row.title);
        }
        for (const auto& [id,p]:book.goods) {
            if (!p.station.empty()) s.factories.try_emplace(p.station,id);
            for (const auto& row:p.recipe) s.inputs.insert(row.first);
        }
        auto skip=[&](int id) {s.note+=" #"+to_string(id);};
        auto check=[&](int i,const auto& map) {
            if (s.v[i] && !map.contains(s.v[i])) {skip(s.v[i]);s.v[i]=0;}
        };
        check(0,book.goods);check(2,book.events);check(3,book.tags);
        check(6,book.groups);check(9,s.inputs);check(12,book.goods);
        if (s.v[12]) {
            auto& station=book.goods.at(s.v[12]).station;
            if (station.empty()) {skip(s.v[12]);s.v[12]=0;}
            else s.v[12]=s.factories.at(station);
        }
        for (auto [id,amount]:f.plan.stock) {
            if (book.goods.contains(id)) s.bag[id]=amount;
            else skip(id);
        }
        s.offer={s.v[2],s.v[3],s.v[4],s.v[5]==1};
        auto* live=SaleSheet();
        if (s.v[14]==2 && !live) s.v[14]=0;
        if (s.v[14]==3 && (!live || live->tomorrow.empty())) s.v[14]=0;
        if (s.v[14]<2) {
            for (auto i=toolbox::firstRaise;i<toolbox::market.size();++i) if (s.v[i]) {
                int key=114+int(i-toolbox::firstRaise);
                if (book.tags.contains(key)) s.offer.selected.push_back(key);
                else s.v[i]=0;
            }
            if (!s.offer.selected.empty()) s.v[2]=s.v[3]=s.offer.event=s.offer.tag=0;
            if (s.v[2] || s.v[3] || !s.offer.selected.empty()) s.v[14]=1;
        }
        if (s.v[14]>=2) {
            ResetTags(s.v);
            s.v[2]=s.v[3]=s.v[5]=0;
            s.v[4]=book.percent;
            s.offer={};
        }
        if (live && s.v[14]!=1 && s.v[14]!=3) s.offer.daily=live;
        if (s.v[14]==3) {
            s.forecast=live;
            s.offer={};
        } else if (!stale) {
            for (auto [key,amount]:f.plan.prices)
                if (book.goods.contains(key)) s.offer.overrides[key]=amount;
                else skip(key);
        }
        s.expired=stale;
        if (stale) s.bag.clear();
        s.v[15]=exchange::RealmCode(f.region);
        s.v[16]=exchange::SaleDay(f.region,SaleClock());
        return s;
    }
    string SaleJump(const SalesDesk& s,int id,const string& text) const {
        auto v=s.v;v[0]=id;
        if (f.plan.mode=="delivery") return Choice(SaleURL(v,{},"ledger",false,true),text,false);
        return Choice(SaleURL(v,s.bag,"ledger",true),text,v[0]==s.v[0]);
    }
    string MarketHeading(const SalesDesk& s) const {
        auto* live=SaleSheet();
        string out="<section class=daily-quotes id=quotes><header><h3>"+Realm(f)+" · "+
            say("行商手记","行商手記","行商の手記")+"</h3><time>"+SaleDate(s.v[16])+"</time></header>";
        if (s.expired) out+="<p role=status>"+say("服区或日期已变，已清除之前的行情、手填单价和库存。",
            "伺服器或日期已變，已清除之前的行情、手填單價和庫存。",
            "サーバーまたは日付が変わったため、前の相場・入力単価・在庫を解除しました。")+"</p>";
        auto go=[&](int option,int only,const string& label) {
            auto v=s.v;
            for (int k:{2,3,6,9,12,26}) v[k]=0;
            if (v[7]>=6) v[7]=0;
            ResetTags(v);
            v[8]=only;v[14]=option;v[17]=0;
            return Choice(SaleURL(v,s.bag,"prices",false,true),label,false);
        };
        if (live) {
            auto tally=[&](auto& items) {
                return std::count_if(items.begin(),items.end(),[&](auto& row){return s.book.goods.contains(row.first);});
            };
            auto display=[&](const auto& items) {
                auto hits=tally(items);
                return to_string(hits)+(hits==std::ptrdiff_t(items.size())?""s:" / "+to_string(items.size()));
            };
            out+="<div><section><small>"+say("今日涨价","今日漲價","本日の値上がり")+" · "+display(live->today)+
                "</small><strong>"+Escape(Ink(live->theme))+"</strong>"+
                go(2,1,say("查今日收购价","查今日收購價","本日の買取価格")+" →")+"</section>";
            if (!live->tomorrow.empty()) out+="<section><small>"+
                say("明日预告","明日預告","明日の予告")+" · "+display(live->tomorrow)+"</small><strong>"+
                Escape(Ink(live->preview))+"</strong>"+go(3,0,say("看明日候选","看明日候選","明日の候補")+" →")+"</section>";
            out+="</div><p class=atlas-meta>"+Credit(say("星原档案室 · 国服","星原檔案室 · 國服","星原档案室 · 中国版"))+
                " · "+to_string(live->version)+" · "+HourStamp(int((live->timestamp+8*3600)%86400)/60)+" UTC+8 · "+
                say("未列入涨价清单的商品按参考基价试算，明日涨幅待公布。","未列入漲價清單的商品按參考基價試算，明日漲幅待公布。",
                    "対象外は基本価格で試算。翌日の上昇率は未発表です。")+"</p>";
        } else {
            out+="<p>"+say("暂无本服今日行情。可按游戏里显示的单价填写，或选畅销组合试算。未填写的商品按参考基价计算。",
                "暫無本服今日行情。可填入遊戲內的單價，或選暢銷組合試算。未填商品按參考基價計算。",
                "このサーバーの本日の相場は未確認です。ゲーム内の単価か売れ筋を指定して試算できます。未入力分は参考基本価格です。")+"</p>";
            if (f.region=="cn") out+="<small role=status>"+say(
                "国服零点换日。今日报价还在等来源更新，本站会自动重试。昨日价格不参与计算。",
                "國服零點換日。今日報價尚待來源更新，本站會自動重試。昨日價格不參與計算。",
                "中国版は現地の午前0時に日付が変わります。本日の価格は更新待ちです。自動で再取得し、前日の価格は使いません。")+"</small>";
            if (f.region=="jp") out+="<small>"+say("日服按日本时间 01:00 切换行情。","日服按日本時間 01:00 切換行情。",
                "日本版の相場は日本時間 01:00 に切り替わります。")+"</small>";
            if (f.region=="global") out+="<small>"+say("国际服试算日期暂按 UTC+8。","國際服試算日期暫按 UTC+8。",
                "グローバル版の試算日は UTC+8 表示です。")+"</small>";
        }
        if (!s.offer.overrides.empty()) out+="<nav class=atlas-links>"+
            Choice(SaleURL(s.v,s.bag,s.v[0]?"ledger":"prices",true,true),
                say("清空手填单价","清空手填單價","入力単価を消去")+" · "+to_string(s.offer.overrides.size()),false)+"</nav>";
        return out+"<nav class=atlas-links>"+Choice(ToolAddress("shops"),ShopTitle()+" →",false)+"</nav></section>";
    }
    string PriceFields(const SalesDesk& s) const {
        if (s.forecast) return {};
        if (!s.v[0]) {
            string hidden;
            for (auto [key,n]:s.offer.overrides) hidden+=Hidden("ask"+to_string(key),to_string(n));
            return hidden;
        }
        auto& ordered=s.book.goods.at(s.v[0]).order;
        string out="<details class=local-price"+(s.offer.overrides.empty()?""s:" open"s)+"><summary>"+
            say("填游戏内实际售价","填遊戲內實際售價","ゲーム内の単価を入力")+" · "+Realm(f)+"</summary>"+
            "<p class=atlas-meta>"+say("填写最终单价，不再加成。留空恢复参考值。输入仅用于本次试算，链接包含手填数字。",
                "填寫最終單價，不再加成。留空恢復參考值。輸入僅用於試算，連結包含手填數字。",
                "最終単価を直接使用し、上乗せはしません。空欄で元に戻ります。入力値は試算用の URL に含まれます。")+"</p><div>";
        int slots=32-int(s.offer.overrides.size());
        std::set<int> items(ordered.begin(),ordered.end());
        for (auto [id,amount]:s.offer.overrides) items.insert(id);
        auto add=[&](int id) {
            auto it=s.offer.overrides.find(id);
            bool filled=it!=s.offer.overrides.end();
            if (!filled && slots<=0) return;
            if (!filled) --slots;
            auto estimate=s.offer;estimate.overrides.clear();
            out+="<label><span>"+Escape(s.titles.at(id))+"</span><input type=number inputmode=numeric min=1 max=10000000 step=1 name=ask"+
                to_string(id)+" value=\""+(filled?to_string(it->second):""s)+"\" placeholder=\""+
                to_string(exchange::Price(s.book,id,estimate))+"\"></label>";
        };
        add(s.v[0]);
        for (auto id:items) if (id!=s.v[0]) add(id);
        out+="</div>";
        if (items.size()>32) out+="<p>"+say("最多同时填 32 项。","最多同時填 32 項。","最大32件まで入力できます。")+"</p>";
        return out+"<button formaction=\"/atlas#ledger\">"+say("按实价重算","按實價重算","入力単価で再計算")+"</button></details>";
    }
    string SalePicker(const SalesDesk& s) const {
        auto v=s.v;
        ResetTags(v);
        v[2]=v[3]=0;
        auto out="<details class=sale-picker"+(s.offer.selected.empty()?""s:" open"s)+"><summary>"+
            say("自选涨价品类","自選漲價品類","値上がりの分類を選択")+" · "+
            (s.offer.selected.empty()?say("可多选","可複選","複数可"):Escape(SaleTags(s.book,s.offer.selected)))+"</summary><p>"+
            say("勾选后优先按自选品类模拟，命中多项只加一次。查看本服今日或明日候选时会清空选择。",
                "勾選後優先按自選類別試算，符合多項只加一次。查看本服今日或明日候選時會清空選擇。",
                "選択した分類を優先し、重複しても値上がりは一度だけです。本日の相場や明日の候補に切り替えると解除されます。")+"</p><div>";
        for (auto i=toolbox::firstRaise;i<toolbox::market.size();++i) {
            auto id=114+int(i-toolbox::firstRaise);
            if (!s.book.tags.contains(id)) continue;
            out+="<label><input type=checkbox name=\""s+toolbox::market[i].key+"\" value=1"+(s.v[i]?" checked":"")+
                 "><span>"+Escape(ProductTag(s.book,id))+"</span></label>";
        }
        return out+"</div><nav class=atlas-links>"+Choice(SaleURL(v,s.bag,"counter",true),
            say("清除自选","清除自選","選択を解除"),false)+"</nav></details>";
    }
    string SaleQuick(const SalesDesk& s) const {
        auto v=s.v;
        ResetTags(v);
        v[3]=0;v[14]=1;
        auto out="<details class=sale-days><summary>"+say("按行商手记一键试算","依行商手記快速試算","行商手記の組み合わせで試算")+"</summary><nav class=atlas-links>";
        for (auto& [id,ids]:s.book.events) {
            v[2]=id;
            out+=Choice(SaleURL(v,s.bag,"prices",true),Escape(OfferName(s.book,id)),s.offer.event==id && !s.offer.tag);
        }
        return out+"</nav></details>";
    }
    string SaleControls(const SalesDesk& s) const {
        const auto& b=s.book;const auto& v=s.v;
        ListByName events,tags,groups,materials,sites;
        for (const auto& e:b.events) events.emplace_back(OfferName(b,e.first),e.first);
        for (const auto& e:b.tags) tags.emplace_back(ProductTag(b,e.first),e.first);
        for (const auto& g:b.groups) groups.emplace_back(SaleGroup(b,g.first),g.first);
        for (auto key:s.inputs) materials.emplace_back(s.titles.at(key),key);
        std::sort(materials.begin(),materials.end());
        for (const auto& [key,id]:s.factories) sites.emplace_back(SaleStation(key,false),id);
        auto all=say("全部","全部","すべて");
        auto out="<form id=counter class=\"tool-form sale-form\" action=\"/atlas#prices\" method=get>"+ToolInputs("sell");
        out+=Hidden("goods",to_string(v[0]))+Hidden("realm",to_string(v[15]))+Hidden("asof",to_string(v[16]));
        out+=PriceFields(s)+SaleQuick(s);
        ListByName types{{say("手动模拟","手動模擬","手動試算"),1}};
        if (auto* live=SaleSheet()) {
            types.emplace_back(say("本服今日","本服今日","本日の相場"),2);
            if (!live->tomorrow.empty()) types.emplace_back(say("明日候选 · 仅基价","明日候選 · 僅基價","明日の候補・基本価格"),3);
        }
        if (!v[0]) {
            for (auto [id,n]:s.bag) out+=Hidden("bag"+to_string(id),to_string(n));
            out+=Hidden("quota",to_string(v[10]))+Hidden("minutes",to_string(v[11]));
        }
        out+="<fieldset><legend>"+say("对照游戏里的畅销品","對照遊戲裡的暢銷品","ゲーム内の売れ筋を選択")+
            "</legend><div>"+DraftSelect("quote",v[14],say("价格依据","價格依據","価格の参照先"),types,
                say("自动 · 选择组合后模拟","自動 · 選擇組合後模擬","自動・イベント指定時は試算"))+
            DraftSelect("offer",v[2],say("活动组合","活動組合","イベント"),events,say("平日原价","平日原價","通常価格"))+
            DraftSelect("tag",v[3],say("只模拟一类","只模擬一類","単独指定を優先"),tags,say("按所选组合","依所選組合","イベントに従う"))+
            ToolField(v,4,say("模拟加价 %","模擬加價 %","試算の上昇率 %"),toolbox::market)+
            DraftSelect("round",v[5],say("模拟取整","模擬取整","試算の端数"),{{say("向上取整","無條件進位","切り上げ"),1}},
                say("四舍五入","四捨五入","四捨五入"))+"</div>"+SalePicker(s)+"</fieldset><fieldset><legend>"+
            say("找商品","找商品","商品を探す")+"</legend><div><label><span>"+say("名称、材料或编号","名稱、材料或編號","商品名、素材、番号")+
            "</span><input name=q type=search maxlength=40 value=\""+Escape(f.q)+"\"></label>"+
            DraftSelect("family",v[6],say("品类","品類","分類"),groups,all)+
            DraftSelect("uses",v[9],say("用到的材料","用到的材料","使用素材"),materials,all)+
            DraftSelect("factory",v[12],say("加工设施","加工設施","製造施設"),sites,all)+
            DraftSelect("only",v[8],say("筛选","篩選","条件"),{
                {say("仅畅销","僅暢銷","売れ筋のみ"),1},{say("加工更划算","加工更划算","加工で増益"),2},
                {say("库存够用","庫存夠用","在庫で足りる"),3},{say("仅原料","僅原料","原料のみ"),4}},all)+
            DraftSelect("sort",v[7],say("排序","排序","並べ替え"),{
                {say("相比原料多卖","相較原料多賣","原料との差額"),1},{say("每分钟增值","每分鐘增值","毎分の増益"),2},
                {say("用时最短","用時最短","最短時間"),3},{say("活动涨幅金额","活動漲幅金額","上乗せ額"),4},
                {say("还缺最少","還缺最少","不足数が少ない"),5},
                {say("末道增值","末道增值","仕上げの利益"),6},{say("末道单位工时增值","末道單位工時增值","仕上げ時間あたりの利益"),7},
                {say("成品与配料售价比","成品與配料售價比","完成品と材料の売値の比"),8}},say("售价最高","售價最高","売値が高い"))+
            DraftSelect("dish",v[26],say("料理品质","料理品質","料理の品質"),
                {{"★ 1",1},{"★ 2",2},{"★ 3",3},{"★ 4",4},{"★ 5",5}},all)+
            ToolField(v,1,say("出售数量","出售數量","売却数"),toolbox::market)+
            ToolField(v,13,say("目标收入 · 0 跳过","目標收入 · 0 略過","売上目標 · 0 で省略"),toolbox::market)+"</div></fieldset>"+
            "<div class=draft-btn><button type=submit>"+say("更新报价","更新報價","売値を更新")+"</button>"+
            (v[0]?"<button formaction=\"/atlas#ledger\">"+say("重算备料","重算備料","材料を再計算")+"</button>":""s)+
            Choice(ToolAddress("sell"),say("重置","重設","リセット"),false)+"</div>";
        return out;
    }
    struct SaleLine {
        int id{},rate{};
        exchange::Quote price;
        std::int64_t work{},shortage{},extra{};
        double perMinute{};
        exchange::FinishValue finish;
    };
    std::vector<SaleLine> SaleRows(const SalesDesk& s) const {
        const auto& v=s.v;const auto& b=s.book;
        std::vector<SaleLine> list;
        for (const auto& [id,p]:b.goods) {
            if (s.forecast && !s.forecast->tomorrow.contains(id)) continue;
            if (v[6] && p.group!=v[6]) continue;
            if (v[26] && p.group==1 && exchange::joint::Quality(b,id)!=v[26]) continue;
            if (v[7]>=6 && p.recipe.empty()) continue;
            if (v[12] && p.station!=b.goods.at(v[12]).station) continue;
            if (v[9] && (id==v[9] || std::find(p.order.begin(),p.order.end(),v[9])==p.order.end())) continue;
            int rate=exchange::Rate(b,id,s.offer);
            if ((v[8]==1 && !rate && !s.forecast && !exchange::Listed(s.offer,id)) || (v[8]==4 && !p.recipe.empty())) continue;
            if (!query.empty() && !Match(SaleGroup(b,p.group)) && !Match(SaleTags(b,p.tags)) &&
                !Match(SaleStation(p.station,false)) && std::none_of(p.order.begin(),p.order.end(),[&](int k) {
                    return Match(s.titles.at(k)) || Match(s.pages.at(k)->title) || Match(to_string(k));
                })) continue;
            auto full=exchange::Make(b,id,v[1]);
            auto plan=s.bag.empty()?full:exchange::Make(b,id,v[1],s.bag);
            auto q=exchange::Compare(b,id,v[1],s.offer,full,plan);
            if ((v[8]==2 && q.gross<=q.raw) || (v[8]==3 && !plan.missing.empty())) continue;
            Coins shortage=0;
            for (const auto& part:plan.missing) shortage+=part.second;
            list.push_back({id,rate,q,plan.seconds,shortage,q.gross-exchange::Base(b,id,s.offer)*v[1],
                full.seconds?double(q.gross-q.raw)*60.0/double(full.seconds):0.0,exchange::FinishStep(p,q,v[1])});
        }
        std::stable_sort(list.begin(),list.end(),[&](auto& x,auto& y) {
            auto delta=[](const SaleLine& row){return row.price.gross-row.price.raw;};
            if (v[7]==1 && delta(x)!=delta(y)) return delta(x)>delta(y);
            if (v[7]==2 && x.perMinute!=y.perMinute) return x.perMinute>y.perMinute;
            if (v[7]==3 && x.work!=y.work) return x.work<y.work;
            if (v[7]==4 && x.extra!=y.extra) return x.extra>y.extra;
            if (v[7]==5 && x.shortage!=y.shortage) return x.shortage<y.shortage;
            if (v[7]==6 && x.finish.extra!=y.finish.extra) return x.finish.extra>y.finish.extra;
            if (v[7]==7 && x.finish.speed!=y.finish.speed) return x.finish.speed>y.finish.speed;
            if (v[7]==8 && x.finish.ratio!=y.finish.ratio) return x.finish.ratio>y.finish.ratio;
            return x.price.gross>y.price.gross;
        });
        return list;
    }
    string SaleList(const SalesDesk& s,const std::vector<SaleLine>& list) const {
        const auto& b=s.book;const auto& v=s.v;
        auto selected=s.offer.tag?ProductTag(b,s.offer.tag):s.offer.event?OfferName(b,s.offer.event):
            say("平日原价","平日原價","通常価格");
        if (!s.offer.selected.empty()) selected=SaleTags(b,s.offer.selected);
        if (s.offer.daily) selected=say("当日收购试算","當日收購試算","本日の買取試算");
        if (s.forecast) selected=say("明日候选 · 暂按基价","明日候選 · 暫按基價","明日の候補 · 基本価格");
        auto out="<section id=prices><h3>"+Escape(selected)+" · "+to_string(list.size())+" / "+to_string(b.goods.size())+
            "</h3><nav class=atlas-links>"+Choice("#counter",say("调整条件","調整條件","条件変更"),false);
        if (v[7]<6) {
            auto finish=v;
            finish[7]=6;
            if (finish[8]==4) finish[8]=0;
            out+=Choice(SaleURL(finish,s.bag,"prices",true),say("只看末道收益","只看末道收益","仕上げの利益")+" →",false);
        } else {
            auto base=v;
            base[7]=1;
            out+=Choice(SaleURL(base,s.bag,"prices",true),say("比较全程收益","比較全程收益","全工程の利益")+" →",false);
        }
        if (v[0]) out+=Choice("#ledger",Escape(s.titles.at(v[0]))+" ×"+Format(v[1])+" →",false);
        if (v[0] && !s.bag.empty()) out+=Choice("#warehouse",say("库存","庫存","在庫")+" · "+to_string(s.bag.size()),false);
        out+="</nav>";
        if (list.empty()) return out+"<p>"+say("没有符合的商品。试试减少条件或先填入库存。","沒有符合的商品。試試減少條件或先填入庫存。",
            "該当する商品がありません。絞り込み条件を減らすか在庫を入力してください。")+"</p></section>";
        if (v[7]>=6) out+="<p class=atlas-meta>"+say("末道只算最后一次加工。增值等于成品售价减去配料直接卖出的金额。工时取配方值，按批数计算。",
            "末道只計最後一次加工。增值等於成品售價減去配料直接賣出的金額。工時取配方值，依批數計算。",
            "最終工程のみの比較です。完成品の売値から材料の売値を引き、レシピに記載された時間と製作回数で計算します。")+"</p>";
        else out+="<p class=atlas-meta>"+say("点商品看配方。增值与每分钟收益按从原料开始加工算，缺料和剩余工时会扣除库存。",
            "點商品看配方。增值與每分鐘收益按從原料開始加工計算，缺料和剩餘工時會扣除庫存。",
            "商品からレシピへ。増益と毎分の値は原料から加工した場合です。不足と残り作業時間には在庫を反映します。")+"</p>";
        constexpr std::size_t size=15;
        auto pages=(list.size()+size-1)/size,page=std::min(pages,std::size_t(std::max(f.page,1)));
        out+="<ol class=sale-list>";
        auto diff=say("加工增值","加工增值","加工差額");
        auto shortage=say("缺","缺","不足");
        for (auto i=(page-1)*size;i<list.size() && i<page*size;++i) {
            auto& row=list[i];auto id=row.id;auto& p=b.goods.at(id);
            auto title=Escape(s.titles.at(id)),tags=Escape(SaleTags(b,p.tags));
            auto earn=s.offer.overrides.contains(id)?say("手填","手填","入力"):
                exchange::Listed(s.offer,id)?say("今日","今日","本日"):
                row.rate?say("模拟","模擬","試算"):say("基价","基價","基本価格");
            auto icon=JourneyPhoto(SaleEdition(),*s.pages.at(id),54);
            auto tag=Escape(SaleGroup(b,p.group));
            auto meta=tag+(tags.empty()?"":" · "+tags);
            auto body=icon+"<span><b>"+title+"</b><small>"+meta+"</small></span>"+
                "<span><small>"+earn+" ×"+Format(v[1])+(row.rate?" · +"+to_string(row.rate)+"%":""s)+
                "</small><strong>"+Format(row.price.gross)+"</strong></span>";
            if (v[7]>=6) {
                auto& step=row.finish;
                auto small=[&](string label,string value) {return "<span><small>"+label+"</small>"+value+"</span>";};
                body+=small(say("配料直卖","配料直賣","材料の売値"),Format(row.price.direct))+
                      small(say("末道增值","末道增值","仕上げの利益"),SaleDelta(step.extra))+
                      "<span class=sale-figure>"+say("末道工时","末道工時","製作時間")+" "+Format(step.work)+" · "+
                      say("单位增值","單位增值","時間あたり")+" "+Decimal(step.speed,2)+" · "+
                      say("售价比","售價比","倍率")+" "+Decimal(step.ratio,2)+"×</span>";
            } else body+="<span><small>"+diff+"</small>"+(p.recipe.empty()?"—":SaleDelta(row.price.gross-row.price.raw))+
                "</span><span><small>"+shortage+" "+Format(row.shortage)+"</small>"+(row.work?HatchTime(row.work):"—"s)+"</span>";
            if (v[7]==2 || v[7]==4) body+="<span class=sale-figure>"+(v[7]==4?
                say("活动","活動","上乗せ")+" "+SaleDelta(row.extra):
                say("每分钟","每分鐘","毎分")+" "+(p.recipe.empty()?"—":Decimal(row.perMinute,2)))+"</span>";
            if (v[13]) body+="<span class=sale-figure>"+say("达标需卖","達標需賣","目標に必要")+" ×"+
                Format((v[13]+row.price.each-1)/row.price.each)+"</span>";
            out+="<li>"+SaleJump(s,id,body)+"</li>";
        }
        out+="</ol>";
        if (pages>1) {
            auto links=Pager("tools",page,pages);
            for (auto at=links.find("#entries");at!=string::npos;at=links.find("#entries",at+7)) links.replace(at,8,"#prices");
            out+=links;
        }
        return out+"</section>";
    }
    string SaleScenarios(const SalesDesk& s,int id) const {
        auto out="<details class=\"atlas-skill sale-events\"><summary>"+
            say("模拟各轮售价","模擬各輪售價","各イベントの試算")+" · "+to_string(s.book.events.size())+"</summary><ul>";
        const auto& b=s.book;
        auto base=b.goods.at(id).price;
        for (const auto& row:b.events) {
            int event=row.first;
            auto v=s.v;ResetTags(v);v[2]=event;v[3]=0;v[14]=1;
            exchange::Offer offer{event,0,v[4],s.offer.up};
            int rate=exchange::Rate(b,id,offer);
            auto price=exchange::Price(b,id,offer);
            out+="<li>"+Choice(SaleURL(v,s.bag,"ledger",true,true),"<span>"+Escape(OfferName(b,event))+
                "</span><span>"+(rate?"+"+to_string(rate)+"% · ":""s)+Format(price*v[1])+
                " <small>"+SaleDelta((price-base)*v[1])+"</small></span>",s.offer.event==event && !s.offer.tag && s.offer.selected.empty())+"</li>";
        }
        return out+"</ul></details>";
    }
    string SaleSteps(const SalesDesk& s,int id,const exchange::Batch& plan) const {
        return SaleSteps(s,s.book.goods.at(id).order,plan);
    }
    string SaleSteps(const SalesDesk& s,const exchange::Ids& order,const exchange::Batch& plan) const {
        if (plan.runs.empty()) return {};
        auto out="<h4>"+say("按顺序制作","按順序製作","生産手順")+"</h4><ol class=sale-steps>";
        for (auto it=order.rbegin();it!=order.rend();++it) {
            int key=*it,n=BagCount(plan.runs,key);
            if (!n) continue;
            const auto& p=s.book.goods.at(key);
            out+="<li><div>"+SaleStation(p.station,true)+" · "+HatchTime(Coins(p.seconds)*n)+
                "</div><b>"+Escape(s.titles.at(key))+" ×"+Format(Coins(n)*p.output)+"</b>";
            if (p.output>1) out+=" · "+Format(n)+say(" 次"," 次"," 回");
            if (auto spare=BagCount(plan.surplus,key))
                out+=" · "+say("余","餘","余り")+" "+Format(spare);
            out+="<nav>";
            for (auto [part,count]:p.recipe) out+=SaleJump(s,part,Escape(s.titles.at(part))+" ×"+Format(Coins(count)*n));
            out+="</nav></li>";
        }
        out+="</ol>";
        if (plan.stations.size()>1) {
            out+="<dl class=atlas-facts>";
            for (auto& [station,time]:plan.stations) out+=Summary(Escape(SaleStation(station,false)),HatchTime(time));
            out+="</dl><small>"+say("累计各设施工时。并行加工和派驻加速可缩短实际用时。","累計各設施工時。並行加工和派駐加速可縮短實際用時。",
                "全施設の作業時間の合計です。並行作業や配置効果により実際の時間は短くなります。")+"</small>";
        }
        return out;
    }
    string GatheringLinks(int id) const {
        string destinations;
        const auto* jp=JapaneseMap();
        if (jp && std::any_of(jp->pins.begin(),jp->pins.end(),[&](auto& p) {
            return p.layer==maps::Gather && maps::Associated(jp,p,id);
        })) destinations+=Choice(MapTarget("item",id,"jp"),say("日服地图","日服地圖","日本マップ"),false);
        if (data.world && Spots("item").contains(id)) {
            destinations+=Choice(MapTarget("item",id,"cn"),say("国服地图","陸服地圖","中国マップ"),false);
            destinations+=Choice(FieldURL("item",id),say("地点","地點","地点")+" · "+Format(Spots("item").at(id).size()),false);
        }
        return destinations;
    }
    string SaleWarehouse(const SalesDesk& s,const exchange::Batch& plan) const {
        const auto& v=s.v;
        auto empty=s.bag.empty();
        auto out="<section id=warehouse><fieldset><legend>"+say("备料单","備料單","材料表")+" ×"+Format(v[1])+
            " · "+Choice("#counter",say("改数量","改數量","数量変更"),false)+"</legend><div>"+
            ToolField(v,10,say("剩余额度 · 家园币","剩餘額度 · 家園幣","残りの売却枠 · コイン"),toolbox::market)+
            ToolField(v,11,say("可用工时 · 分钟","可用工時 · 分鐘","作業時間 · 分"),toolbox::market)+
            "</div></fieldset><p class=atlas-meta>"+say("额度和工时填 0 可跳过。按成品、半成品、原料依次扣库存。手填数值随网址保留，分享前可清空。",
                "額度和工時填 0 可略過。依成品、半成品、原料順序扣庫存。手填數值隨網址保留，分享前可清空。",
                "枠と時間は 0 で省略。完成品、中間素材、原料の順に消費します。入力した在庫は URL に残ります。共有前に消去できます。")+
            "</p><ul class=sale-bag>";
        auto rows=s.book.goods.at(v[0]).order;
        for (auto [key,n]:s.bag) if (std::find(rows.begin(),rows.end(),key)==rows.end()) rows.push_back(key);
        int available=64-static_cast<int>(s.bag.size());
        bool limit=false;
        for (auto key:rows) {
            int need=BagCount(plan.demand,key),stock=BagCount(s.bag,key),missing=BagCount(plan.missing,key);
            auto& p=s.book.goods.at(key);
            auto item=Escape(s.titles.at(key));int used=BagCount(plan.used,key);
            auto icon=JourneyPhoto(SaleEdition(),*s.pages.at(key),42);
            auto routes=p.recipe.empty()?GatheringLinks(key):""s;
            out+="<li><div>"+icon+"<span>"+(Linked(library::Item,key)?Labelled(library::Item,key,s.titles.at(key)):item)+
                "</span></div><span>"+
                say("需","需","必要")+" "+Format(need)+(used?" · "+say("抵","抵","使用")+" "+Format(used):""s)+"</span>"+
                "<span>"+(missing?"<b>"+say("缺","缺","不足")+" "+Format(missing)+"</b>":
                  need>used?say("制作","製作","生産")+" "+Format(need-used):need?say("已备齐","已備齊","準備済み"):
                  say("未使用","未使用","未使用"))+"</span>";
            if (stock || available>0) {
                out+="<label><span>"+say("库存","庫存","在庫")+"</span><input type=number inputmode=numeric min=0 max=100000000 step=1 name=bag"+
                    to_string(key)+" aria-label=\""+item+" · "+say("库存","庫存","在庫")+"\" value=\""+(stock?to_string(stock):""s)+
                    "\" placeholder=\"0\"></label>";
                if (!stock) --available;
            } else limit=true;
            if (!routes.empty()) out+="<nav class=sale-routes>"+routes+"</nav>";
            out+="</li>";
        }
        out+="</ul>";
        if (limit) out+="<p>"+say("一次可填 64 种库存。先删去不用的数量并重算。","一次可填 64 種庫存。先刪去不用的數量並重算。",
            "在庫は 64 種まで。不要な数量を消して再計算してください。")+"</p>";
        out+="<div class=draft-btn><button type=submit formaction=\"/atlas#ledger\">"+say("按库存重算","依庫存重算","在庫で再計算")+"</button>"+
            "<button formaction=\"/atlas#prices\">"+say("比较其他商品","比較其他商品","他の商品と比較")+"</button>";
        if (!empty) out+=Choice(SaleURL(v,{},"warehouse",true),say("清空库存","清空庫存","在庫を消去"),false);
        return out+"</div></section>";
    }
    string SaleLimits(const SalesDesk& s,const exchange::Batch& plan,Coins each) const {
        int id=s.v[0],quota=s.v[10],minutes=s.v[11];
        string goal;
        if (s.v[13]) {
            auto amount=(s.v[13]+each-1)/each;
            auto units=s.v;units[1]=int(std::min<Coins>(amount,10000));
            goal="<p class=sale-limit>"+say("目标收入","目標收入","売上目標")+" "+Format(s.v[13])+" · "+
                say("至少卖出","至少賣出","必要数")+" <b>"+Format(amount)+"</b> · "+
                say("可得","可得","売上")+" "+Format(amount*each)+" "+
                Choice(SaleURL(units,s.bag,"ledger",true),amount>10000?
                    say("先备一万份","先備一萬份","まず 1 万個分を準備"):say("按目标备料","依目標備料","必要な材料を確認"),false)+"</p>";
        }
        if (!quota && !minutes) return goal;
        auto v=s.v;
        int maxUnits=v[1];
        string text;
        if (quota) {
            maxUnits=std::min(maxUnits,int(quota/each));
            text=say("可用额度","可用額度","売却枠")+" "+Format(quota);
        }
        if (minutes) {
            text+=(text.empty()?"":" · "s)+say("可用工时","可用工時","作業時間")+" "+HatchTime(60*minutes);
            if (plan.seconds>60*minutes) {
                int low=0,high=maxUnits;
                while (low<high) {
                    int middle=(low+high+1)/2;
                    if (exchange::Make(s.book,id,middle,s.bag).seconds<=60*minutes) low=middle;
                    else high=middle-1;
                }
                maxUnits=low;
            }
        }
        text+=" · "+say("备齐原料后可卖","備齊原料後可賣","原料が揃えば売却可能")+" <b>"+Format(maxUnits)+" / "+Format(v[1])+"</b>";
        if (maxUnits && maxUnits!=v[1]) {
            v[1]=maxUnits;
            text+=" "+Choice(SaleURL(v,s.bag,"ledger",true),say("按此数量备料","依此數量備料","この数量で再計算")+" →",false);
        }
        return goal+"<p class=sale-limit>"+text+"</p>";
    }
    string SaleLedger(const SalesDesk& s) const {
        const auto& b=s.book;const int id=s.v[0],n=s.v[1];
        if (!id) return {};
        const auto& entry=*s.pages.at(id);
        auto& p=b.goods.at(id);
        const auto all=exchange::Make(b,id,n);
        const auto plan=exchange::Make(b,id,n,s.bag);
        auto q=exchange::Compare(b,id,n,s.offer,all,plan);
        auto rate=exchange::Rate(b,id,s.offer);
        auto alt=s.offer;alt.up=!alt.up;
        auto other=exchange::Price(b,id,alt);
        auto title=Escape(s.titles.at(id));
        auto basis=s.offer.overrides.contains(id)?say("手填实价","手填實價","入力単価"):
            exchange::Listed(s.offer,id)?say("本服今日","本服今日","本日の相場"):
            s.forecast?say("明日候选 · 基价","明日候選 · 基價","明日の候補・基本価格"):
            rate?say("手动模拟","手動模擬","手動試算"):say("参考基价","參考基價","参考基本価格");
        auto out="<section id=ledger><header class=sale-cover>"+JourneyPhoto(SaleEdition(),entry,98)+
            "<div><small>"+Realm(f)+" · "+basis+" · "+Escape(SaleGroup(b,p.group))+" · #"+to_string(id)+"</small><h3>"+title+" ×"+Format(n)+
            "</h3><span>"+(lang<2?Escape(entry.title)+(p.tags.empty()?"":" · "s):""s)+Escape(SaleTags(b,p.tags))+
            "</span></div><div><small>"+say("预计收入 · 家园币","預計收入 · 家園幣","売却額 · 輝くコイン")+"</small><strong>"+Format(q.gross)+
            "</strong></div></header>";
        out+="<p class=sale-formula>";
        if (s.offer.overrides.contains(id))
            out+=basis+" <b>"+Format(q.each)+"</b> × "+Format(n)+" = "+Format(q.gross);
        else out+=say("单价","單價","単価")+" "+Format(exchange::Base(b,id,s.offer))+" × "+Format(100+rate)+"% → <b>"+
            Format(q.each)+"</b> · "+(exchange::Listed(s.offer,id) || s.offer.up?say("向上取整","無條件進位","切り上げ"):say("四舍五入","四捨五入","四捨五入"));
        if (other!=q.each) {
            auto v=s.v;v[5]=!v[5];
            out+=" · "+Choice(SaleURL(v,s.bag,"ledger",true),(v[5]?say("向上取整","無條件進位","切り上げ"):
                say("四舍五入","四捨五入","四捨五入"))+" "+Format(other),false);
        }
        out+="</p><nav class=atlas-links>"+Choice("#warehouse",say("填写库存","填寫庫存","在庫を入力"),false)+
            Choice("#prices",say("换个商品","換個商品","商品を選択"),false)+
            Choice(TravelLink(SaleEdition(),entry),Label("trade")+" →",false);
        if (Linked(library::Item,id)) out+=Choice(AtlasUrl(f,"item",id),Label("item")+" →",false);
        if (s.inputs.contains(id)) {
            auto v=s.v;v[0]=v[6]=v[8]=v[12]=0;v[9]=id;
            out+=Choice(SaleURL(v,s.bag,"prices"),say("能做什么","能做什麼","加工先")+" →",false);
        }
        out+=Locate("item",id)+"</nav>";
        if (!p.recipe.empty()) {
            auto step=exchange::FinishStep(p,q,n);
            out+="<dl class=sale-compare>"+Summary(say("原料直卖","原料直賣","原料で売却"),Format(q.raw))+
                Summary(say("直接卖半成品和配料","直接賣半成品和配料","最終工程の材料売却"),Format(q.direct))+
                Summary(say("相比原料增值","相較原料增值","原料との差額"),SaleDelta(q.gross-q.raw))+
                Summary(say("全程工时","全程工時","合計作業時間"),HatchTime(all.seconds))+
                Summary(say("末道增值","末道增值","仕上げの利益"),SaleDelta(step.extra))+
                Summary(say("末道工时","末道工時","製作時間"),Format(step.work))+
                Summary(say("单位工时增值","單位工時增值","時間あたりの利益"),Decimal(step.speed,2))+
                Summary(say("成品与配料售价比","成品與配料售價比","完成品と材料の売値の比"),Decimal(step.ratio,2)+"×")+"</dl>";
            if (!plan.used.empty()) out+="<p>"+say("用到的库存","用到的庫存","使用する在庫")+" "+Format(q.reserved)+
                " · "+say("缺料市值","缺料市值","不足素材の売値")+" "+Format(q.missing)+" · "+
                say("继续加工增值","繼續加工增值","ここからの増益")+" <b>"+SaleDelta(q.Margin())+"</b> · "+
                say("剩余工时","剩餘工時","残り作業時間")+" "+(plan.seconds?HatchTime(plan.seconds):"0"s)+"</p>";
            out+="<small>"+say("同一轮按各自售价比较。未计采集、种植或额外产出。","同一輪按各自售價比較。未計採集、種植或額外產出。",
                "同じイベントの売値で比較。採集・栽培・追加生産分は含みません。")+"</small>";
        }
        out+=SaleLimits(s,plan,q.each)+SaleScenarios(s,id)+SaleWarehouse(s,plan)+SaleSteps(s,id,plan);
        return out+"</section>";
    }
#include "atlas_joint_view.inc"
    string SalePlanner() const {
        auto out="<section class=market-desk id=market><h2>"+SaleTitle()+"</h2>";
        auto* b=SaleBook();
        if (!b) return out+"<p>"+say("价目表准备中，请先查看交易图鉴。","價目表準備中，請先查看交易圖鑑。","価格表を準備中です。売却図鑑をご覧ください。")+
            "</p>"+Choice(AtlasUrl(f,"trade"),Label("trade")+" →",false)+"</section>";
        auto s=SaleSettings(*b);
        if (s.v[17]==1) {
            s.offer={};s.offer.daily=SaleSheet();s.bag.clear();
            return out+TradeNav(s)+MarketHeading(s)+MarketBoard(s)+"</section>";
        }
        if (s.v[17]>=2) {
            if (s.forecast) {s.forecast=nullptr;s.offer.daily=SaleSheet();s.v[14]=0;}
            return out+TradeNav(s)+JointDesk(s)+"</section>";
        }
        auto list=SaleRows(s);
        out+=TradeNav(s)+MarketHeading(s);
        auto tabs=Choice(AtlasUrl(f,"trade"),Label("trade"),false)+Choice(AtlasUrl(f,"farm"),Label("farm"),false)+
            Choice(AtlasUrl(f,"work"),Label("work"),false)+Choice(AtlasUrl(f,"food"),Label("food"),false)+
            Choice(AtlasUrl(f,"ranch"),Label("ranch"),false);
        out+="<p>"+say("按游戏中显示的畅销组合选一轮，也可以自选多类试算。商品命中多个标签只加一次。首次特价单独计算。",
            "依遊戲中顯示的暢銷組合選一輪，也可自選多類試算。商品符合多個標籤只加一次。首次特價另計。",
            "ゲーム内の売れ筋に合わせるか、複数の分類を指定してください。複数のタグが一致しても上昇は 1 回です。初回の特別価格は別計算です。")+"</p>";
        if (!s.note.empty()) out+="<p role=status>"+say("没有收录，已跳过","沒有收錄，已略過","未収録のため除外")+s.note+"</p>";
        auto checked=std::chrono::sys_seconds{std::chrono::seconds{data.journey.shelf[SaleEdition()]->checked}};
        out+="<p class=atlas-meta>"+Credit("Ennead · "+string(journey::sources[SaleEdition()].locale))+" · "+Day(std::chrono::floor<std::chrono::days>(checked))+
            " UTC · "+Credit("アズプロ.com")+" "+say("两站取整不同，请对照游戏单价。","兩站取整不同，請對照遊戲單價。","端数処理が異なるため、ゲーム内の単価とご照合ください。")+
            "</p><nav class=atlas-links>"+Choice("#prices",say("看报价","看報價","売値一覧")+" ↓",false)+
            (s.v[0]?Choice("#ledger",Escape(s.titles.at(s.v[0]))+" ↓",false):""s)+tabs+"</nav>";
        out+=SaleControls(s)+SaleLedger(s)+"</form>"+SaleList(s,list);
        out+="<h3>"+say("备货与卖出时机","備貨與賣出時機","仕入れと売却時期")+"</h3><p>"+
            say("把行商手记中的今日组合和明日预告分别代入。原料也在涨价时，先比较加工增值。赶不上交货时，可在备料单里缩短可用工时，再按算出的数量备货。",
                "把行商手記中的今日組合和明日預告分別代入。原料也在漲價時，先比較加工增值。趕不上交貨時，可在備料單裡縮短可用工時，再按算出的數量備貨。",
                "行商の手記で今日の相場と翌日の予報を調べ、それぞれで比較します。原料も高騰したときは加工差額を確認。納品に間に合わない場合は作業時間を短くして生産量を調整できます。")+
            "</p><p class=atlas-meta>"+Credit("CD喜德 · 繁中")+" "+
            say("两批货的储备与卖出时机","兩批貨的儲備與賣出時機","2回分の在庫と売却タイミング")+
            "</p>"+ArticlePlayer(say,"https://www.youtube.com/watch?v=dvNQwJsR1xw");
        return out+"</section>";
    }
