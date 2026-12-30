    string DeskName(int id) const {
        switch(id) {
        case 1:return say("今日大盘","今日大盤","相場の全体像");
        case 2:return say("联合规划","聯合規劃","まとめて計画");
        case 3:return say("工艺品","工藝品","工芸品");
        case 4:return say("农产与料理","農產與料理","農産物と料理");
        default:return say("行情与单品","行情與單品","相場と単品");
        }
    }
    string TradeNav(const SalesDesk& s) const {
        string out="<nav class='trade-nav atlas-links'>";
        for (int i=0;i<=4;++i) {
            auto v=toolbox::Initial(toolbox::market);
            Bag stock;
            if (!f.plan.privateStock && s.v[14]!=3 && i!=1) {
                for (int key:{0,1,2,3,4,5,10,11,14}) v[key]=s.v[key];
                for (auto i=toolbox::firstRaise;i<toolbox::market.size();++i) v[i]=s.v[i];
                stock=s.bag;
            }
            v[17]=i;
            out+=Choice(SaleURL(v,stock,i>=2?"joint":i?"board":"quotes",false,i==1),DeskName(i),i==s.v[17]);
        }
        return out+"</nav>";
    }
    string JointTitle(const SalesDesk& s,int id) const {
        auto v=toolbox::Initial(toolbox::market);
        v[0]=id;
        return Choice(SaleURL(v,{},"ledger",false,true),Escape(s.titles.at(id)),false);
    }
    string JointRule(int id) const {
        switch (id) {
        case 1:return say("单件增值","單件增值","1 個の増益");
        case 2:return say("工时效率","工時效率","作業効率");
        case 3:return say("原料回报","原料回報","素材の効率");
        case 4:return say("成品单价","成品單價","完成品の単価");
        default:return say("直接卖库存","直接賣庫存","在庫のまま");
        }
    }
    string JointInputs(const SalesDesk& s) const {
        auto v=s.v;
        if (f.region=="cn" && !v[10] && (!f.plan.privateStock || s.expired)) v[10]=10000000;
        auto field=[&](int i,const string& title){return ToolField(v,i,title,toolbox::market);};
        string out="<form id=stockroom autocomplete=off method=post action=\"/atlas/trade#plan\">"+ToolInputs("sell");
        for (int i:{2,3,4,5,14,15,16}) out+=Hidden(toolbox::market[i].key,to_string(v[i]));
        for (auto i=toolbox::firstRaise;i<toolbox::market.size();++i)
            if (v[i]) out+=Hidden(toolbox::market[i].key,"1");
        ListByName strategies;
        for (int i=0;i<5;++i) strategies.emplace_back(JointRule(i),i+1);
        out+="<fieldset><legend>"+say("本次条件","本次條件","今回の条件")+"</legend><div class=joint-options>"+
            DraftSelect("desk",v[17],say("加工范围","加工範圍","加工対象"),
                {{DeskName(2),2},{DeskName(3),3},{DeskName(4),4}},"",false)+
            DraftSelect("method",v[23],say("出售顺序","出售順序","優先条件"),strategies,
                say("自动比较","自動比較","自動比較"))+
            field(10,say("周售额上限","週售額上限","週間売上上限"))+
            field(18,say("本周已卖金额","本週已賣金額","今週の売上済額"))+
            field(19,say("最多卖几件","最多賣幾件","販売数の上限"))+
            field(11,say("总工时上限 · 分钟","總工時上限 · 分鐘","作業上限・分"))+
            field(20,say("每种保留 %","每種保留 %","種類ごとの確保 %"))+
            DraftSelect("unprocessed",v[22],say("剩下的材料","剩下的材料","残った材料"),
                {{say("只卖成品","只賣成品","完成品のみ"),1}},
                say("一并出售","一併出售","一緒に売る"))+
            DraftSelect("quality",v[21],say("料理最低品质","料理最低品質","料理の最低品質"),
                {{"★ 1",1},{"★ 2",2},{"★ 3",3},{"★ 4",4},{"★ 5",5}},say("含未分级","含未分級","等級なしを含む"))+
            field(24,say("估算天数 · 1–7","估算天數 · 1–7","試算日数・1～7"));
        if (f.region=="cn" && data.shops) out+=DraftSelect("weekend",v[25],say("按天重复","按天重複","日ごとの繰り返し"),
            {{say("本周剩余","本週剩餘","今週の残り"),1}},say("指定天数","指定天數","指定日数"));
        out+="</div><p class=atlas-meta>"+say("上限填 0 表示不限。保留量向上取整，已卖金额默认按 0 估算。工时含半成品，按各设施合计。",
            "上限填 0 表示不限。保留量無條件進位，已賣金額預設按 0 估算。工時含半成品，依各設施合計。",
            "上限の 0 は無制限。確保分は切り上げ、売上済額は初期値 0 です。中間品を含む全施設の作業時間を合算します。")+"</p></fieldset>";
        out+="<fieldset><legend>"+say("仓库与收购价","倉庫與收購價","倉庫と買取単価")+"</legend><p>"+
            say("展开类目，填手头数量。单价留空沿用当日行情或基价，填入实价后不再叠加涨幅。",
                "展開類別，填入現有數量。單價留空沿用當日行情或基本價，填入實價後不再疊加漲幅。",
                "種類を開いて在庫数を入力してください。空欄の単価は本日の相場か基本価格です。入力した価格には上乗せしません。")+"</p>";
        if (s.v[14]==1) out+="<p class=sale-limit>"+say("沿用单品试算条件","沿用單品試算條件","単品の試算設定")+
            (!s.offer.selected.empty()?" · "+Escape(SaleTags(s.book,s.offer.selected)):s.v[3]?" · "+Escape(ProductTag(s.book,s.v[3])):s.v[2]?" · "+Escape(OfferName(s.book,s.v[2])):""s)+
            " · "+Format(s.v[4])+"%</p>";
        out+=StockBins(s);
        auto fresh=toolbox::Initial(toolbox::market);fresh[17]=v[17];
        return out+"</fieldset><p class=atlas-meta>"+say("库存和价格仅发往本站本次计算，不进入分享链接。换页前请先结算。",
            "庫存和價格僅傳送至本站供本次計算，不進入分享連結。換頁前請先結算。",
            "在庫と単価はこの計算だけに送信され、共有 URL には残りません。移動前に計算してください。")+
            "</p><div class='draft-btn joint-submit'><button type=submit>"+say("比较出售方案","比較出售方案","売却案を比較")+
            "</button>"+Choice(SaleURL(fresh,{},"joint",false,true),say("重新填写","重新填寫","入力をリセット"),false)+"</div></form>";
    }
    string StockBins(const SalesDesk& s,const Bag* orders=nullptr) const {
        string out="<div class=bin-search hidden><label>"+say("找商品或编号","找商品或編號","品名・番号を検索")+
            "<input type=search autocomplete=off></label><label><input type=checkbox>"+
            say("只看已填","只看已填","入力済みのみ")+"</label><output></output></div>";
        auto qty=say("库存","庫存","在庫");
        auto ask=orders?say("交付","交付","納品"):say("实价","實價","単価");
        auto defaults=s.offer;
        defaults.overrides.clear();
        exchange::Ids groups{5,6,7,4,2,3,1};
        if (orders) groups={3,1,2,4,5,6,7};
        for (const auto& [group,_]:s.book.groups)
            if (std::find(groups.begin(),groups.end(),group)==groups.end()) groups.push_back(group);
        for (int group:groups) {
            if (!s.book.groups.contains(group)) continue;
            string body;
            int size=0,entered=0;
            bool open=false;
            for (const auto& [id,p]:s.book.goods) {
                if (p.group!=group) continue;
                auto name=Escape(s.titles.at(id)),key=to_string(id);
                auto n=BagCount(s.bag,id),price=BagCount(orders?*orders:s.offer.overrides,id);
                ++size;
                if (n || price) ++entered;
                if (id==s.v[0]) open=true;
                auto entry=[&](const string& param,int amount,const string& max,const string& label,const string& hint) {
                    return "<input type=number inputmode=numeric step=1 min="+(param=="bag" || orders?"0"s:"1"s)+
                        " max="+max+" name="+param+key+" aria-label=\""+name+" · "+label+"\" placeholder="+hint+
                        (amount?" value="+to_string(amount):""s)+">";
                };
                body+="<div id=item-"+key+(id==s.v[0]?" class=chosen-stock"s:""s)+"><span>"+name+"<small> #"+key+
                    (!orders && exchange::Listed(defaults,id)?" · +"+to_string(exchange::Rate(s.book,id,defaults))+"%":""s)+"</small></span>"+
                    entry("bag",n,"1000000",qty,"0")+(orders?entry("want",price,"10000",ask,"0"):entry("ask",price,"10000000",ask,to_string(exchange::Price(s.book,id,defaults))))+"</div>";
            }
            if (!size) continue;
            out+="<details class=stock-bin"+(open || (entered>0 && s.bag.size()<32)?" open"s:""s)+"><summary>"+
                Escape(SaleGroup(s.book,group))+" <small>"+Format(size)+(entered?" · "+say("已填 ","已填 ","入力済み ")+Format(entered):""s)+
                "</small></summary><div class=stock-grid><div><b>"+say("商品","商品","商品")+"</b><b>"+qty+"</b><b>"+ask+
                "</b></div>"+body+"</div></details>";
        }
        return out;
    }
    string JointReport(const SalesDesk& s) const {
        const auto& v=s.v;
        auto out="<section id=plan><nav class=atlas-links>"+Choice("#stockroom",
            say("调整库存与条件","調整庫存與條件","在庫と条件を変更")+" ↓",false)+"</nav>";
        if (s.expired) return out+"<p role=status>"+say("已跨日或切服，请按当前行情重新填写。","已跨日或切服，請按目前行情重新填寫。",
            "日付かサーバーが変わりました。現在の条件で再入力してください。")+"</p></section>";
        if (s.bag.empty()) {
            if (f.plan.privateStock) out+="<p role=status>"+say("需要至少一种有库存的商品。","需要至少一種有庫存的商品。",
                "在庫数を 1 種類以上入力してください。")+"</p>";
            if (s.book.goods.contains(9001801)) {
                const int sample=v[17]==3?1200001:9001801;
                if (s.book.goods.contains(sample)) {
                    auto v2=toolbox::Initial(toolbox::market);v2[17]=v[17];
                    auto kit=exchange::Make(s.book,sample,11);
                    if (!kit.missing.empty()) out+="<nav class=atlas-links>"+Choice(SaleURL(v2,kit.missing,"plan",false,true),
                        say("试用 11 份","試用 11 份","11 個分の例")+" · "+Escape(s.titles.at(sample))+" →",false)+"</nav>";
                }
            }
            return out+"</section>";
        }
        exchange::joint::Options opt;
        opt.keep=v[20];opt.stars=v[21];opt.raw=!v[22];
        opt.category=v[17]==3?3:v[17]==4?1:0;
        if (v[10]) opt.cap=std::max(0,v[10]-v[18]);
        if (v[19]) opt.pieces=v[19];
        if (v[11]) opt.seconds=60LL*v[11];
        auto study=exchange::joint::Simulate(s.book,s.offer,opt,s.bag);
        auto selected=v[23]?std::size_t(v[23]-1):study.best;
        const auto& chosen=study.results[selected];
        auto timeLabel=[&](Coins sec){return sec?HatchTime(sec):say("无加工","無加工","加工なし");};
        auto head=say("本次可卖","本次可賣","今回の売上");
        out+="<header class=joint-score><span>"+head+" · "+JointRule(int(selected))+"</span>"+
            "<strong>"+Format(chosen.cash)+"</strong><p>"+Format(chosen.items)+say(" 件"," 件"," 個")+" · "+timeLabel(chosen.work)+
            " · "+say("加工增值 ","加工增值 ","加工差額 ")+SaleDelta(chosen.Gain())+"</p></header>";
        if (!opt.cap) out+="<p role=status>"+say("本周额度已用完。","本週額度已用完。","今週の上限に達しました。")+"</p>";
        else if (!chosen.items) out+="<p role=status>"+say("本次没有符合条件的商品。检查保留比例、素材、品质和剩余额度。",
            "本次沒有符合條件的商品。檢查保留比例、素材、品質和剩餘額度。",
            "条件に合う品がありません。確保率、素材、品質、残りの上限を確認してください。")+"</p>";
        if (v[10]) out+="<p class=sale-limit>"+say("周额度","週額度","週間上限")+" "+Format(v[10])+
            " · "+say("已卖","已賣","売却済み")+" "+Format(v[18])+" · "+say("本次卖完还剩","本次賣完還剩","今回の売却後の残り")+
            " <b>"+Format(opt.cap-chosen.cash)+"</b></p>";
        Coins days=v[24];
        string until;
        if (v[25] && f.region=="cn" && data.shops) {
            auto cut=web::shopping::Boundary(*data.shops,1,SaleClock());
            days=(cut.seconds+86399)/86400;
            until=" · "+SaleDate(cut.next)+" 04:00 UTC+8";
        }
        if (days>1 || !until.empty()) {
            auto total=chosen.cash*days;
            out+="<p class=joint-repeat>"+say("每天补齐同样库存，按本次价格重复 ","每天補齊同樣庫存，按本次價格重複 ",
                "同じ在庫と単価が毎日揃う場合の ")+Format(days)+say(" 天"," 天"," 日分")+" · "+Format(total)+until;
            if (v[10]) out+=" · "+(total>opt.cap?say("超出剩余额度 ","超出剩餘額度 ","残り枠の超過額 ")+Format(total-opt.cap):
                say("仍可卖 ","仍可賣 ","売却可能残額 ")+Format(opt.cap-total));
            out+="</p>";
        }
        out+="<section class=joint-compare><h4>"+say("同一份库存的五种卖法","同一份庫存的五種賣法","同じ在庫の 5 案")+
            "</h4><p class=atlas-meta>"+say("默认选总售额最高的方案。增值等于售价减去用掉的库存按原样出售的金额，未扣种植与采集成本。",
            "預設選總售額最高的方案。增值等於售價減去用掉的庫存照原樣出售的金額，未扣種植與採集成本。",
            "初期選択は 5 案で売上が最大のもの。差額は消費した在庫の売値を引いた額で、栽培・採集費用は含みません。")+"</p>";
        for (std::size_t i=0;i<study.results.size();++i) {
            const auto& plan=study.results[i];
            out+="<button form=stockroom name=pickmethod value="+to_string(i+1)+(i==selected?" aria-pressed=true"s:" aria-pressed=false"s)+
                "><span>"+JointRule(int(i))+"</span><strong>"+Format(plan.cash)+"</strong><span>"+SaleDelta(plan.Gain())+
                "</span><small>"+timeLabel(plan.work)+"</small></button>";
        }
        out+="</section>";
        if (!chosen.sold.empty()) {
            out+="<section class=joint-receipt><h4>"+say("出售清单","出售清單","売却明細")+"</h4>";
            for (const auto& line:chosen.sold) {
                auto note=line.crafted?say("制作","製作","加工"):say("库存","庫存","在庫");
                if (s.offer.overrides.contains(line.item)) note+=" · "+say("手填","手填","入力値");
                else if (exchange::Listed(s.offer,line.item)) note+=" · "+say("今日","今日","本日");
                out+="<div>"+JointTitle(s,line.item)+"<b>"+Format(line.count)+" × "+Format(line.unit)+" = "+Format(line.unit*line.count)+
                    "</b><small>"+note+(line.crafted?" · "+timeLabel(line.work)+" · "+SaleDelta(line.unit*line.count-line.source):""s)+"</small></div>";
            }
            out+="</section>";
        }
        if (!chosen.stations.empty()) {
            out+="<h4>"+say("工位占用","工位佔用","設備の作業時間")+"</h4><nav class=atlas-links>";
            for (const auto& [name,sec]:chosen.stations) out+=SaleStation(name,true)+" "+timeLabel(sec)+" ";
            out+="</nav>";
        }
        auto list=[&](const string& title,const auto& inventory,bool opened) {
            if (inventory.empty()) return string{};
            auto html="<details class=joint-details"+(opened?" open"s:""s)+"><summary>"+title+" · "+Format(inventory.size())+
                "</summary><ul>";
            for (auto [id,n]:inventory) html+="<li>"+JointTitle(s,id)+" × "+Format(n)+"</li>";
            return html+"</ul></details>";
        };
        out+=list(say("加工批次","加工批次","加工回数"),chosen.runs,true)+
            list(say("用掉的库存","用掉的庫存","消費した在庫")+" · "+Format(chosen.inputs),chosen.used,true)+
            list(say("本次剩余","本次剩餘","未使用分"),chosen.left,false)+
            list(say("另行保留","另行保留","確保分")+" · "+Format(study.held),study.reserved,false);
        return out+"</section>";
    }
    string JointDesk(const SalesDesk& s) const {
        auto message=s.offer.daily?say("今日行情","今日行情","本日の相場")+" · "+Escape(s.offer.daily->theme):
            s.v[14]==1?say("手动试算","手動試算","手動試算"):say("暂无本服日价，使用参考基价","暫無本服日價，使用參考基價","本日の価格は未確認、基本価格を使用");
        string out="<section id=joint><h3>"+DeskName(s.v[17])+"</h3><small>"+Realm(f)+" · "+SaleDate(s.v[16])+" · "+
            message+" · "+Credit(s.offer.daily?"星原档案室 · Ennead":"Ennead")+"</small>";
        if (!s.note.empty()) out+="<p role=status>"+say("未收录，已跳过","未收錄，已略過","未収録のため除外")+s.note+"</p>";
        out+=JointReport(s)+JointInputs(s);
        return out+"<nav class=atlas-links>"+Choice(ToolAddress("shops"),ShopTitle()+" →",false)+
            Choice(AtlasUrl(f,"farm"),Label("farm"),false)+Choice(AtlasUrl(f,"ranch"),Label("ranch"),false)+
            Choice(AtlasUrl(f,"work"),Label("work"),false)+"</nav><script defer src=\"/assets/map.js?v="+
            web::MapRevision()+"\"></script></section>";
    }
    string MarketBoard(const SalesDesk& s) const {
        auto v=toolbox::Initial(toolbox::market);
        const auto& b=s.book;
        const auto* live=s.offer.daily;
        int family=s.v[6];
        auto out="<section id=board><header><h3>"+DeskName(1)+" · "+Realm(f)+"</h3><small>"+
            (live?say("今日收购与基价","今日收購與基價","本日の買取・基本価格"):say("基价分析","基本價分析","基本価格の分析"))+
            " · "+SaleDate(s.v[16])+"</small></header>";
        string links;
        auto ranked=[&](int sort,int only,const string& title) {
            auto look=v;
            look[6]=family;look[7]=sort;look[8]=only;
            return Choice(SaleURL(look,{},"prices",false,true),title+" →",false);
        };
        if (live) links+=ranked(4,1,say("今日多卖","今日多賣","上乗せ額"));
        links+=ranked(0,0,say("售价","售價","売値"))+ranked(1,2,say("加工增值","加工增值","加工差額"))+
            ranked(2,2,say("每分钟增值","每分鐘增值","毎分の増益"));
        out+="<nav class=atlas-links>"+links+"</nav>";
        v[17]=1;
        out+="<nav class='board-filter atlas-links'>"+Choice(SaleURL(v,{},"board",false,true),say("全部","全部","すべて"),!family);
        for (auto [key,title]:b.groups) {
            v[6]=key;
            out+=Choice(SaleURL(v,{},"board",false,true),Escape(SaleGroup(b,key)),family==key);
        }
        out+="</nav>";
        struct Mark {int id{};Coins now{},cost{},work{},rise{};Coins gain() const {return now-cost;}};
        std::vector<Mark> chart;
        int total=0,today=0,preview=0,green=0;
        for (auto& [id,p]:b.goods) {
            if (family && family!=p.group) continue;
            ++total;
            if (exchange::Listed(s.offer,id)) ++today;
            if (live && live->tomorrow.contains(id)) ++preview;
            auto prep=exchange::Make(b,id,1);
            auto price=exchange::Price(b,id,s.offer);
            auto cost=exchange::Value(b,prep.missing,s.offer);
            if (price>cost) ++green;
            chart.push_back({id,price,cost,prep.seconds,price-exchange::Base(b,id,s.offer)});
        }
        auto metric=[&](int n,const string& label) {return "<span><b>"+Format(n)+"</b> "+label+"</span>";};
        out+="<div class=board-brief>"+metric(total,say("商品","商品","商品"))+metric(green,say("加工后更值钱","加工後更值錢","加工で増益"));
        if (live) out+=metric(today,say("今日涨价","今日漲價","本日値上がり"))+metric(preview,say("明日候选","明日候選","明日の候補"));
        out+="</div>";
        bool work=std::any_of(chart.begin(),chart.end(),[](const auto& p){return p.work>0;});
        auto x=work?say("总工时 · 秒","總工時 · 秒","作業時間・秒"):say("基价","基價","基本価格");
        auto y=work?say("加工增值","加工增值","加工差額"):say("收购价","收購價","買取価格");
        out+="<p>"+(work?say("每个点是一件成品。越靠左越快，越靠上比原料直接出售多赚得越多。",
                "每個點是一件成品。越靠左越快，越靠上比直接出售原料多賺得越多。",
                "1 点は完成品 1 個。左ほど短時間で、上ほど素材売却との差額が大きくなります。"):
            say("按一件商品比较基价与收购价。","依一件商品比較基本價與收購價。","1 個の基本価格と買取価格を比較します。"))+"</p>";
        std::stable_sort(chart.begin(),chart.end(),[&](auto& a,auto& c){
            if (work && a.gain()!=c.gain()) return a.gain()>c.gain();
            if (a.rise!=c.rise) return a.rise>c.rise;
            return a.now>c.now;
        });
        string rows,caption;
        std::set<int> labels;
        auto key=toolbox::Initial(toolbox::market);
        key[17]=2;
        int index=0;
        for (const auto& m:chart) {
            if (work && !m.work) continue;
            auto group=b.goods.at(m.id).group;
            if (labels.insert(group).second) caption+="<span data-family="+to_string(group)+">"+Escape(SaleGroup(b,group))+"</span>";
            if (!index) out+="<div class=market-plane><canvas hidden data-x=\""+x+"\" data-y=\""+y+
                "\" aria-hidden=true></canvas><output hidden></output></div>";
            auto n=work?m.work:m.now-m.rise;
            auto more=work?m.gain():m.now;
            string facts=work?HatchTime(m.work)+" · "+SaleDelta(m.gain()):Format(n)+" → "+Format(m.now);
            int tier=group==1?exchange::joint::Quality(b,m.id):0;
            auto relation=tier?" data-set="+to_string(m.id-tier)+" data-grade="+to_string(tier):""s;
            rows+="<li"+relation+" data-x="+to_string(n)+" data-y="+to_string(more)+" data-family="+to_string(group)+">"+
                JointTitle(s,m.id)+"<span>"+facts+"</span><small>"+(work?Format(m.now)+" − "+Format(m.cost):
                    m.rise?SaleDelta(m.rise):say("基价","基價","基本価格"))+"</small></li>";
            ++index;
        }
        if (!index) return out+"</section>";
        out+="<div class=market-key>"+caption+"</div><p class=atlas-meta>"+x+" × "+y+
            " · "+say("刻度按平方根展开。选点查看，点品名核算。","刻度按平方根展開。選點檢視，點品名試算。","平方根目盛。点で確認、品名から試算できます。")+
            (labels.contains(1)?say("同一条线从前到后依次为一至五星。","同一條線從前到後依序為一至五星。","同じ線の手前から奥へ★1～5。"):""s)+"</p>"+
            "<nav class=atlas-links>"+Choice(SaleURL(key,{},"joint",false,true),DeskName(2)+" →",false)+"</nav>"+
            "<details class=market-lines open><summary>"+say("逐件比较","逐件比較","品目ごとの比較")+" · "+Format(index)+
            "</summary><ol>"+rows+"</ol></details>";
        return out+"<script defer src=\"/assets/map.js?v="+web::MapRevision()+"\"></script></section>";
    }
