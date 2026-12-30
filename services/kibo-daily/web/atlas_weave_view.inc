    string WeaveTitle() const {return say("锻造品级","鍛造品級","鍛造の品質");}
    const readings::facts::Guide* PracticeSource(string_view site,string_view path) const {
        auto docs=data.matches?data.matches->sources.guides:nullptr;
        return docs?docs->Find(site,path):nullptr;
    }
    struct WeaveRecord {
        int top{},id{};
        string label,korean;
        const std::vector<string>* row=nullptr;
    };
    std::map<int,WeaveRecord> Blueprints(int filter=0) const {
        std::map<int,WeaveRecord> out;
        auto* g=PracticeSource("meta","azurpromilia/guides/gear-craft/");
        auto* bag=PracticeSource("meta","azurpromilia/guides/equipment/");
        if (!g || !bag || g->sheets.empty() || bag->sheets.empty()) return out;
        std::map<string,int> caps;
        for (auto& r:g->sheets.front().rows) if (r.size()==2) caps.emplace(r[0],readings::Number(r[1]));
        for (auto& r:bag->sheets.front().rows) {
            if (r.size()!=10) continue;
            auto cap=caps.find(r[0]);
            if (cap==caps.end() || (cap->second!=4 && cap->second!=5)) continue;
            int id=r[2]=="—"?0:readings::Number(r[2]);
            if (filter && filter!=id) continue;
            int key=id;
            // These four names currently have no reference number. Use only
            // a local form value outside the range of the seven-digit IDs.
            if (!id) {
                unsigned u=0;
                for (unsigned char b:r[0]) u=31*u+b;
                key=10000000+int(u%80000000);
            }
            auto* row=id?Linked(library::Gear,id):nullptr;
            auto title=row?TitleFor(library::Gear,id,*row):Ink(r[1]);
            if (!out.emplace(key,WeaveRecord{cap->second,id,title,r[0],&r}).second) return {};
        }
        return out;
    }
    string BlueprintFrom(int id) const {
        if (!id || Blueprints(id).empty()) return {};
        auto v=toolbox::Initial(toolbox::weavePlan);v[0]=id;
        return "<nav class=atlas-links>"+Choice(DraftURL("weave",v,"weave"),WeaveTitle()+" →",false)+"</nav>";
    }
    string WeaveDesk() const {
        auto v=f.plan.mode=="weave" && f.plan.calculated?f.plan.values:toolbox::Initial(toolbox::weavePlan);
        string out="<section id=weave class=working-desk><h2>"+WeaveTitle()+"</h2><p>"+
            say("用织造图纸指定装备时，选好图纸，填入奇波的锻造评分。未派驻时填 0。装备星数和能锻出的最高品级分开显示。",
                "用織造圖紙指定裝備時，選好圖紙，填入奇波的鍛造評分。未派駐時填 0。裝備星數和可鍛造的最高品級分開顯示。",
                "設計図で指定する装備とキボの鍛造スコアを選びます。未配置は 0。装備の星数と鍛造の最高品質を分けて表示します。")+"</p>";
        const auto book=Blueprints();
        if (book.empty()) return out+PlanMessage()+"</section>";
        auto pos=book.find(v[0]);
        ListByName options,targets;
        auto label=[&](int i){
            constexpr std::array<string_view,5> japanese{"初級","上級","精良","英雄","伝説"};
            return say(web::workshop::ranks[5-i],Ink(string(web::workshop::ranks[5-i])),japanese[i-1]);
        };
        for (auto& [key,r]:book)
            options.emplace_back(r.label+" · "+label(r.top)+(r.id?"":" · KR"),key);
        std::sort(options.begin(),options.end());
        for (int i=2;i<=5;++i) targets.emplace_back(label(i)+" +",i);
        auto none=say("未派驻","未派駐","未配置");
        out+="<form class=\"tool-form work-form\" method=get action=\"/atlas#odds\">"+ToolInputs("weave")+
            "<div class=bench-settings>"+DraftSelect("pattern",v[0],Label("gear")+" · "+to_string(book.size()),options,{},false)+
            ToolField(v,1,say("锻造评分","鍛造評分","鍛造スコア"),toolbox::weavePlan)+
            DraftSelect("quality",v[2],say("最低目标","最低目標","目標の下限"),targets,{},false)+
            ToolField(v,3,say("制作次数","製作次數","製作回数"),toolbox::weavePlan)+
            "</div><div class=bench-actions><button type=submit>"+say("计算品级","計算品級","品質を試算")+"</button>"+
            Choice(ToolAddress("staff"),StaffTitle(),false)+"</div></form>";
        if (pos==book.end()) return out+"<p id=odds role=alert>"+say("图纸已变更，请重新选择。","圖紙已變更，請重新選擇。","設計図を選び直してください。")+"</p></section>";
        const auto& spec=pos->second;
        auto cap=spec.top;
        auto weights=web::work::Weights(cap,v[1]),base=web::work::Weights(cap,0);
        auto pct=[](double p) {return p>0 && p<0.000005?"&lt;0.001%"s:
            p<1 && p>0.999995?"&gt;99.999%"s:Decimal(p*100.,3)+"%";};
        double rate=web::work::Fraction(weights,v[2],cap),idle=web::work::Fraction(base,v[2],cap);
        auto peak=web::work::Fraction(weights,cap,cap);
        auto control=web::work::Fraction(base,cap,cap);
        out+="<h3 id=odds>"+Escape(spec.label)+" · "+say("最高","最高","上限")+" "+label(cap)+"</h3>"+
            "<p class=atlas-meta>"+Escape(spec.korean)+" · "+Escape(spec.row->at(3))+"</p>";
        if (cap<v[2]) out+="<p class=iv-conflict role=status>"+say("图纸达不到所选品级。","圖紙達不到所選品級。","この設計図では目標の品質は出ません。")+"</p>";
        else if (v[1] && peak<control) out+="<p class=iv-conflict>"+say(
            "以最高品级为目标时，当前评分的概率低于不派驻。","以最高品級為目標時，目前評分的機率低於不派駐。","最高品質の確率は未配置のほうが高くなります。")+"</p>";
        auto many=web::work::Once(rate,v[3]);
        out+="<dl class=\"atlas-facts blend-tally\">"+
            Summary(label(v[2])+" + · "+say("单次","單次","1 回"),pct(rate))+
            Summary(none,pct(idle))+Summary("× "+to_string(v[3])+" · "+say("至少一次","至少一次","1 回以上"),many==1 && rate<1?"&gt;99.999%"s:pct(many))+
            Summary(say("期望件数","期望件數","期待個数"),Decimal(rate*v[3],2))+"</dl>";
        std::vector<BenchLine> rows;
        for (int i=cap;i>=1;--i) {
            auto now=web::work::Fraction(weights,i,i),before=web::work::Fraction(base,i,i);
            rows.push_back({{label(i),pct(now),pct(before),(now>before?"+"s:""s)+Decimal((now-before)*100.,3)},i==v[2]});
        }
        out+=BenchTable({say("品级","品級","品質"),say("当前","目前","現在"),none,say("差值（百分点）","差值（百分點）","差（ポイント）")},rows);
        out+="<nav class=atlas-links>";
        auto alt=v;
        for (int x:{0,1,10,50,100}) {
            alt[1]=x;
            out+=Choice(DraftURL("weave",alt,"odds"),x?to_string(x):none,x==v[1]);
        }
        if (spec.id && Linked(library::Gear,spec.id))
            out+=Choice(AtlasUrl(f,"gear",spec.id),Escape(spec.label)+" →",false);
        out+=Choice(ToolAddress("fit"),FitTitle(),false)+"</nav><p class=atlas-meta>"+
            say("多次结果假定每次独立且评分不变。期望值不保证实际产出。","多次結果假設每次獨立且評分不變。期望值不保證實際產出。",
                "各回が独立でスコアが一定の場合の試算です。期待値は獲得保証ではありません。")+
            " <small class=source-credit>MetaHub · KR</small></p>";
        return out+"</section>";
    }
