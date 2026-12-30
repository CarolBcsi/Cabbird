    string ParticleTitle() const {return say("微粒换算","微粒換算","微粒子の変換");}
    string ParticleURL(int target,int need) const {
        auto v=toolbox::Initial(toolbox::particlePlan);
        if (target>=700 && target<709) v[0]=target;
        v[1]=std::clamp(need,1,1000000);
        return DraftURL("particles",v,"particles");
    }
    string ParticleDesk() const {
        auto* book=LifeBook();
        if (!book) return PlanMessage();
        auto v=f.plan.mode=="particles" && f.plan.calculated ? f.plan.values : toolbox::Initial(toolbox::particlePlan);
        auto it=book->formulas.find({life::Coin,v[0]});
        if (it==book->formulas.end()) return PlanMessage();
        web::work::Stock stock{},keep{};
        ListByName items,policies{{say("优先保留光、暗","優先保留光、暗","光・闇を温存"),0},
            {say("优先少消耗","優先少消耗","消費量の少ない順"),1}};
        auto own=say("持有","持有","所持"),save=say("预留","預留","確保");
        string fields;
        for (int i=0;i<web::work::count;++i) {
            Leaf key{life::Coin,web::work::first+i};
            if (!book->Find(key)) return PlanMessage();
            string name=LifeName(key);
            items.emplace_back(name,key.second);
            policies.emplace_back(say("先用","先用","優先")+" · "+name,key.second);
            stock[i]=v[3+i];keep[i]=v[12+i];
            fields+="<fieldset><legend>"+Escape(name)+"</legend><div>"+ToolField(v,3+i,own,toolbox::particlePlan)+
                ToolField(v,12+i,save,toolbox::particlePlan)+"</div></fieldset>";
        }
        if (v[2]!=0 && v[2]!=1 && (v[2]<700 || v[2]>708)) v[2]=0;
        const int goal=v[0]-web::work::first;
        auto blend=web::work::Blend(it->second,goal,v[1],stock,keep,v[2]);
        auto current=Leaf{life::Coin,v[0]};
        string out="<section class=\"life-planner working-desk\" id=particles><h2>"+ParticleTitle()+"</h2><p>"+
            say("先用目标微粒的可用库存，再按配方补齐。每种微粒单独凑整，预留部分不会动用。",
                "先用目標微粒的可用庫存，再按配方補齊。每種微粒分別湊整，預留部分不會動用。",
                "目標の微粒子は手持ちから使い、足りない分だけ補います。確保分と変換に足りない端数は残します。")+
            "</p><form class=\"tool-form mixing-form\" method=get action=\"/atlas#blend\">"+ToolInputs("particles")+
            "<div class=bench-settings>"+DraftSelect("target",v[0],say("目标元素","目標元素","目標の属性"),items,{},false)+
            ToolField(v,1,say("所需总数","所需總數","必要数"),toolbox::particlePlan)+
            DraftSelect("usefirst",v[2],say("消耗顺序","消耗順序","変換の順番"),policies,{},false)+
            "</div><div class=blend-stocks>"+fields+"</div><div class=bench-actions><button type=submit>"+
            say("计算用量","計算用量","必要数を計算")+"</button>"+Choice(ToolAddress("particles"),say("清空库存","清空庫存","リセット"),false)+
            "</div></form><h3 id=blend>"+LifeLink(current)+" × "+to_string(v[1])+"</h3>";
        out+="<dl class=\"atlas-facts blend-tally\">"+
            Summary(say("直接使用","直接使用","手持ちから"),to_string(blend.ready))+
            Summary(say("换得","換得","変換分"),to_string(blend.converted))+
            Summary(say("还缺","還缺","不足"),to_string(blend.missing))+
            Summary(say("最多可用","最多可用","変換後の最大数"),to_string(blend.possible))+"</dl>";
        std::vector<BenchLine> rows;
        for (int i=0;i<web::work::count;++i) {
            auto rate=blend.rate[i];
            string conversion=i==goal?say("直接使用","直接使用","そのまま"):rate?to_string(rate)+" → 1":"—";
            rows.push_back({{LifeLink({life::Coin,web::work::first+i}),conversion,to_string(blend.used[i]),
                rate?to_string(blend.used[i]/rate):"—",to_string(blend.left[i])},blend.used[i]>0});
        }
        out+=BenchTable({say("来源","來源","素材"),say("比例","比例","比率"),say("取用","取用","使用"),
            say("换得","換得","変換後"),say("剩余","剩餘","残数")},rows);
        return out+"<nav class=atlas-links>"+Choice("#particles",say("修改库存","修改庫存","所持数を変更"),false)+
            Choice(MakeAddress(current,std::max(1,v[1]-blend.ready)),MakeName(),false)+
            Choice(UsesAddress(life::coinBase+v[0]),UsesTitle(),false)+"</nav></section>";
    }
