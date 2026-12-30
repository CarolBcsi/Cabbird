    string DeliveryTitle() const {return say("多单备料","多單備料","まとめて納品");}
    string DeliveryURL(int id) const {
        auto v=toolbox::Initial(toolbox::deliveryPlan);v[0]=id;
        return DraftURL("delivery",v,"item-"+to_string(id));
    }
    string DeliveryReport(const SalesDesk& s) const {
        const auto& wanted=f.plan.orders;
        if (!f.plan.privateStock) return {};
        string out="<section id=plan role=status><nav class=atlas-links>"+Choice("#stockroom",
            say("修改交付量和库存","修改交付量和庫存","納品数と在庫を変更")+" ↓",false)+"</nav>";
        if (wanted.empty()) return out+"<p>"+say("请在交付栏填入目标件数。","請在交付欄填入目標件數。","納品欄に目標数を入力してください。")+"</p></section>";
        auto order=exchange::DeliveryOrder(s.book,wanted);
        if (order.empty() || s.bag.size()!=f.plan.stock.size()) return out+"<p>"+say("商品清单已变化，请核对数量后重算。",
            "商品清單已變動，請核對數量後重算。","商品一覧が更新されました。数量を確認し、再計算してください。")+"</p></section>";
        auto bill=exchange::Fulfil(s.book,order,wanted,s.bag);
        auto status=!bill.missing.empty()?say("待补材料","待補材料","不足素材"):
            bill.runs.empty()?say("库存已够交付","庫存已夠交付","在庫で納品できます"):say("材料已齐，制作后交付","材料已齊，製作後交付","素材が揃いました。製作後に納品できます");
        out+="<h3>"+status+"</h3><dl class=sale-compare>"+
            Summary(say("交付种类","交付種類","納品の種類"),Format(wanted.size()))+
            Summary(say("缺料种类","缺料種類","不足の種類"),Format(bill.missing.size()))+
            Summary(say("总工时","總工時","合計作業時間"),HatchTime(bill.seconds))+"</dl>";
        out+="<ul class=sale-bag>";
        for (int priority:{1,0}) for (int key:order) {
            int gap=BagCount(bill.missing,key),need=BagCount(bill.demand,key),used=BagCount(bill.used,key);
            if (!need || (gap>0)!=priority) continue;
            auto n=BagCount(wanted,key);
            auto id=to_string(key);
            auto item=Linked(library::Item,key)?Labelled(library::Item,key,s.titles.at(key)):
                SaleJump(s,key,Escape(s.titles.at(key)));
            out+="<li data-need="+id+"><div>"+JourneyPhoto(SaleEdition(),*s.pages.at(key),42)+"<span>"+item+
                (n?"<small> · "+say("交付 ","交付 ","納品 ")+Format(n)+"</small>":""s)+"</span></div><span>"+
                say("共需 ","共需 ","必要 ")+Format(need)+" · "+say("抵 ","抵 ","使用 ")+Format(used)+"</span><span>"+
                (gap?"<b>"+say("缺 ","缺 ","不足 ")+Format(gap)+"</b>":
                 need>used?say("制作 ","製作 ","生産 ")+Format(BagCount(bill.runs,key)*s.book.goods.at(key).output):
                 say("已备齐","已備齊","準備済み"))+"</span>"+Choice("#item-"+id,say("改数量","改數量","変更"),false);
            if (gap) if (auto routes=GatheringLinks(key);!routes.empty()) out+="<nav class=sale-routes>"+routes+"</nav>";
            out+="</li>";
        }
        return out+"</ul>"+SaleSteps(s,order,bill)+"</section>";
    }
    string DeliveryDesk() const {
        auto* book=SaleBook();
        if (!book) return PlanMessage();
        auto v=toolbox::Initial(toolbox::market);
        if (f.plan.mode=="delivery") v[0]=f.plan.values[0];
        SalesDesk s{*book,v,{},{},{},{},{},{},{}};
        for (auto& row:data.journey.shelf[SaleEdition()]->rows) {
            int id=library::detail::Positive(row.key);
            s.pages[id]=&row;
            s.titles[id]=SaleName(id,row.title);
        }
        for (auto [id,n]:f.plan.stock) if (book->goods.contains(id)) s.bag[id]=n;
        string out="<section class=market-desk id=delivery><section id=joint><h2>"+DeliveryTitle()+"</h2><p>"+
            say("把各订单要交的数量填在同一张清单上，同种相加。先用成品，再合并半成品与原料需求，整批制作。",
            "把各訂單要交的數量填在同一張清單上，同種相加。先用成品，再合併半成品與原料需求，整批製作。",
            "同じ品の納品数は合計して入力。完成品の在庫を使い、中間品と原料の需要をまとめてロット単位で製作します。")+
            "</p><small>"+Credit("Ennead · ProjectALE")+" · "+say("配方取自交易图鉴，按游戏内当前订单填写。",
            "配方取自交易圖鑑，依遊戲內當前訂單填寫。","売却図鑑のレシピを使います。ゲーム内の現在の依頼を確認してください。")+"</small>";
        out+=DeliveryReport(s);
        auto submit="<div class='draft-btn joint-submit'><button type=submit>"+say("合并算缺口","合併算缺口","不足をまとめて計算")+
            "</button>"+Choice(ToolAddress("delivery"),say("清空重填","清空重填","入力をリセット"),false)+"</div>";
        return out+"<form id=stockroom autocomplete=off method=post action=\"/atlas/trade#plan\">"+ToolInputs("delivery")+
            "<fieldset><legend>"+say("交付清单","交付清單","納品リスト")+" · "+Format(book->goods.size())+"</legend><p class=atlas-meta>"+
            say("每种最多一万件，合计十万件。留空按 0 算，库存和交付量只用于这次计算，不写入网址。",
            "每種最多一萬件，合計十萬件。留空以 0 計算，庫存與交付量只用於本次計算，不寫入網址。",
            "各品 1 万個、合計 10 万個まで。空欄は 0。在庫と納品数はこの計算のみに使用し、URL に残りません。")+
            "</p>"+submit+StockBins(s,&f.plan.orders)+"</fieldset>"+submit+"</form><nav class=atlas-links>"+
            Choice(ToolAddress("make"),MakeName(),false)+Choice(ToolAddress("sell"),SaleTitle(),false)+
            Choice(AtlasUrl(f,"trade"),Label("trade"),false)+"</nav><script defer src=\"/assets/map.js?v="+
            web::MapRevision()+"\"></script></section></section>";
    }
