    string PetBill(const lab::Source& d,const lab::Bill& bill) const {
        string text;
        for (auto& [key,count]:bill) {
            auto [kind,id]=key;
            text+="<span class=pulse-supply>";
            const auto& map=kind==10?d.coin:d.item;
            if ((kind==3 && Linked(library::Item,id)) ||
                (kind==10 && LifeBook() && LifeBook()->Find({life::Coin,id}))) {
                text+=SupplyLink(kind==10?life::coinBase+id:id,true);
            } else text+=ReferenceName(map,id);
            text+=" × "+Format(count)+"</span>";
        }
        return text.empty()?"—":text;
    }
    string PetStats(const lab::Source& d,const lab::Pairs& values,bool scale=false) const {
        string list;
        for (auto [id,qty]:values) {
            if (!list.empty()) list+="<wbr> · ";
            list+=ReferenceName(d.attribute,id)+" <b>"+
                (scale && d.percent.contains(id) && d.percent.at(id)?RateNumber(double(qty)/100)+"%":to_string(qty))+"</b>";
        }
        return list.empty()?"—":list;
    }
    string TrialGrade(const lab::Source& d,const lab::Pet& p,const CombatFields& v) const {
        auto& bands=d.bands.at(p.group);
        auto selected=v[6]?lab::Ids{v[6]}:lab::MatchScore(bands,v[7]);
        string rows,hint;
        for (int i=0;i<int(bands.size());++i) {
            auto& band=bands[i];
            bool active=std::find(selected.begin(),selected.end(),i+1)!=selected.end();
            string name=to_string(i+1)+(band.label.empty()?""s:" · "+Escape(band.label));
            string limits=Format(band.lo)+" – "+Format(band.hi);
            rows+=LabRow({name,limits,RateNumber(band.scale)},active);
            if (active) hint+=(hint.empty()?""s:" / "s)+name+"　"+limits;
        }
        if (selected.empty()) hint=say("该分数不在已列区间内。","該分數不在已列區間內。","該当する区間がありません。");
        if (selected.size()>1) hint+=say("（区间重叠）","（區間重疊）","（区間重複）");
        auto grade=say("评级","評級","グレード");
        return DisclosurePanel(grade+" · "+hint,
            LabGrid(LabHead({grade,say("分数区间","分數區間","スコア範囲"),say("参数","參數","係数")}),rows));
    }
    string TrialEvolution(const lab::Source& d,const lab::Pet& pet) const {
        const lab::Pet* p=&pet;
        string chain,prior;
        for (auto& [id,earlier]:d.pets) if (earlier.next==p->id)
            prior+=Choice(PetStudyURL(id,false),"← "+Escape(TrialPet(earlier)),false);
        while (p->next) {
            auto& next=d.pets.at(p->next);
            string cost=PetBill(d,p->costs);
            chain+="<li><a href=\""+PetStudyURL(next.id,false)+"\">"+Portrait(f,next.id,56,true)+
                "<span><b>"+Escape(TrialPet(next))+"</b><small>Lv. "+to_string(p->level)+"</small></span></a>"+
                (cost=="—"?""s:"<span>"+cost+"</span>")+"</li>";
            p=&next;
        }
        if (chain.empty() && prior.empty()) return {};
        return "<h3>"+say("进化路径","進化路徑","進化ルート")+"</h3><nav class=atlas-links>"+prior+
            "</nav>"+(chain.empty()?""s:"<ol class=pulse-path>"+chain+"</ol>");
    }
    string TrialNodes(const lab::Source& d,const lab::Pet& p,const CombatFields& v,const lab::Plan& plan) const {
        auto& slots=d.trees.at(p.soul);
        auto title=say("源脉","源脈","源脈");
        auto cost=say("消耗","消耗","消費");
        int i=0,gate=0;
        string table,ribbon;
        for (auto& node:slots) {
            ++i;gate=std::max(gate,node.level);
            auto prices=node.prices;
            if (node.bond) prices[{3,p.bond}]+=node.bond;
            bool picked=i>v[4] && i<=v[5];
            auto n=to_string(i);
            auto dest=v;
            dest[5]=i;
            if (i<v[4]) dest[5]=v[4];
            string key=to_string(node.group)+" · "+to_string(node.node);
            table+=LabRow({"<a href=\""+DraftURL("grow",dest,"pulse")+"\">"+n+"　"+key+"</a>",
                gate?to_string(gate):"—",PetBill(d,prices),PetStats(d,node.extra,true),to_string(node.skills)},picked);
            auto label=title+" "+n+" · Lv."+to_string(gate);
            ribbon+="<li class=\"pulse-mark"s+(picked?" planned":i<=v[4]?" learned":"")+"\"><a title=\""+label+
                "\" aria-label=\""+label+"\" href=\""+DraftURL("grow",dest,"pulse")+"\">"+n+"</a></li>";
        }
        auto totals=v[5]?PetStats(d,plan.bonuses,true):"—";
        auto stop=say("累计技能","累計技能","累計スキル");
        string out="<section id=pulse><h3>"+title+"　"+to_string(v[4])+" → "+to_string(v[5])+"</h3>";
        if (plan.level>v[2]) out+="<p class=rate-aside>"+say("所选路径需要更高等级，经验已算到","所選路徑需要更高等級，經驗已算到",
            "選択したノードに必要なレベルまで経験値を再計算しました。")+" Lv."+to_string(plan.level)+"</p>";
        auto next=v;next[5]=plan.reachable;
        out+="<nav class=atlas-links>"+Choice(DraftURL("grow",next,"pulse"),say("按目标等级选到第 ","按目標等級選到第 ","目標レベルで選択 #")+
              to_string(plan.reachable)+say(" 格"," 格",""),v[5]==plan.reachable)+"</nav><ol class=pulse-nodes>"+ribbon+"</ol>";
        out+="<dl class=atlas-facts>"+Summary(say("还需材料","還需材料","必要素材"),PetBill(d,plan.costs))+
            Summary(say("累计加成","累計加成","累計ボーナス"),totals)+Summary(stop,to_string(plan.skills))+"</dl>";
        return out+DisclosurePanel(say("逐格查看条件和用量","逐格查看條件和用量","ノードごとの条件と消費"),
            LabGrid(LabHead({say("序号 · 组与格","序號 · 組與格","順番・群と位置"),"Lv.",cost,
                     say("本格属性","本格屬性","獲得値"),stop}),table))+"</section>";
    }
    string TrialAttributes(const lab::Source& d,const lab::Pet& p,const CombatFields& v) const {
        string rows,focus;
        auto name=say("属性","屬性","ステータス");
        for (auto id:p.attrs) focus+=(focus.empty()?""s:" · "s)+ReferenceName(d.attribute,id);
        for (auto& a:d.talent) {
            const auto& t=a.tiers[v[8]-1];
            rows+=LabRow({ReferenceName(d.attribute,a.attr),to_string(t[0])+" / "+to_string(t[1]),
                to_string(t[2])+" / "+to_string(t[3]),to_string(t[4])},
                std::find(p.attrs.begin(),p.attrs.end(),a.attr)!=p.attrs.end());
        }
        auto out="<h3 id=potential>"+say("六维资质","六維資質","素質")+ " · "+to_string(v[8])+"</h3><p class=atlas-meta>"+
            say("表中推荐属性","表中推薦屬性","推奨ステータス")+"　"+(focus.empty()?"—":focus)+"</p>"+
            LabGrid(LabHead({name,say("通常","通常","通常")+" A / B",say("对决","對決","キボファイト")+" A / B",
                say("下一阶经验","下一階經驗","次の段階まで")}),rows);
        if (data.matches && data.matches->assessment) {
            auto& measured=*data.matches->assessment;
            auto review=vitals::Compare(p.id,f.region,measured,data.matches->laboratories,
                vitals::Reference(data.panels,p.id),CheckedBuild());
            if (review.choice.Consensus()) {
                vitals::Numbers original{};
                const auto& selected=review.UseOther(2)?review.alt:measured.units.at(p.id).base;
                if (!vitals::DexForm(p,original) || selected!=original)
                    return out+VitalJump(p.id,v[2],v[8])+"<p class=iv-majority>"+
                        say("基础模板有差异，已按多站共同值核对。请在六维反查中查看逐级属性。",
                            "基礎範本有差異，已按多站共同值核對。請在六維反查中查看逐級屬性。",
                            "基礎値の差を複数の出典で確認しました。各レベルの数値は素質の逆算でご覧ください。")+"</p>";
            }
        }
        return out+VitalJump(p.id,v[2],v[8])+"<p class=atlas-meta>"+say("上表保留两列原值。普通六维试算采用日站公开成长曲线，对决另计。",
            "上表保留兩欄原值。一般六維試算採日站公開成長曲線，對決另計。",
            "表は資料の両方の値を示します。通常の能力値の計算には公開成長曲線を使います。キボファイトは対象外です。")+"</p>"+
            DisclosurePanel(say("成长、基础属性与模板原值","成長、基礎屬性與範本原值","成長値・基礎値・テンプレート係数"),
                "<dl class=atlas-facts>"+Summary(say("成长","成長","成長"),PetStats(d,p.growth))+
                Summary(say("基础","基礎","基礎"),PetStats(d,p.base))+
                Summary(say("模板","範本","テンプレート"),PetStats(d,p.templateValues))+"</dl>");
    }
    string TrialTraining(const lab::Source& d,const lab::Pet& p,const CombatFields& v) const {
        auto& stages=d.training.at(p.rarityForTraining);
        string rows,price,pressure;
        for (int i=0;i<int(stages.size());++i) {
            std::int64_t sum=0;
            string list;
            for (auto n:stages[i]) {sum+=n;list+=(list.empty()?""s:" · "s)+to_string(n);}
            rows+=LabRow({to_string(i+1),list,Format(sum)},i+1==v[9]);
        }
        for (auto& [i,pair]:d.trainingCost)
            price+=LabRow({to_string(i),PetBill(d,pair[0]),PetBill(d,pair[1])},v[9]==i);
        auto step=say("阶段","階段","段階");
        auto title=say("训练消耗","訓練消耗","訓練費用");
        string out="<h3 id=training>"+title+"</h3>";
        if (auto i=d.trainingCost.find(v[9]);i!=d.trainingCost.end())
            out+="<dl class=atlas-facts>"+Summary(say("推荐属性","推薦屬性","推奨"),PetBill(d,i->second[0]))+
                 Summary(say("其他属性","其他屬性","その他"),PetBill(d,i->second[1]))+"</dl>";
        out+=DisclosurePanel(say("逐阶消耗与训练权重","逐階消耗與訓練權重","段階別の費用とウェイト"),
            LabGrid(LabHead({step,say("推荐","推薦","推奨"),say("其他","其他","その他")}),price)+
            "<p class=atlas-meta>"+say("训练稀有度","訓練稀有度","訓練レア度")+" "+to_string(p.rarityForTraining)+"</p>"+
            LabGrid(LabHead({step,say("1–9 阶相对权重","1–9 階相對權重","段階 1–9 の相対ウェイト"),
                say("合计","合計","合計")}),rows));
        auto label=say("等级差","等級差","レベル差");
        string value;
        for (int i=1;i<=int(d.pressure.size());++i) {
            auto [a,b]=d.pressure[i-1];
            if (i==v[10]) value=" · "+to_string(i)+"　× "+RateNumber(a,6);
            pressure+=LabRow({to_string(i),RateNumber(a,6),RateNumber(b,6)},i==v[10]);
        }
        return out+DisclosurePanel(say("等级压制","等級壓制","レベル補正")+value,
            LabGrid(LabHead({label,say("数值倍率","數值倍率","数値倍率"),say("削韧倍率","削韌倍率","ブレイク倍率")}),pressure),v[10]!=0);
    }
    string GrowthDesk() const {
        auto* src=PetData(false);
        if (!src) return MissingPetData();
        auto& d=*src;
        auto v=f.plan.mode=="grow"?f.plan.values:toolbox::Initial(toolbox::growth);
        auto field=[&](int i,const string& caption) {return ToolField(v,i,caption,toolbox::growth);};
        auto list=[&](int i,int n,const string& label,const string& zero) {
            ListByName steps;
            for (int j=1;j<=n;++j) steps.emplace_back(to_string(j),j);
            return DraftSelect(toolbox::growth[i].key,v[i],label,steps,zero,!zero.empty());
        };
        string out="<section id=grow class=\"tool-budget pet-study\"><h2>"+GrowTitle()+"</h2>"+PetByline(d)+
            "<form class=\"tool-form pulse-form\" method=get action=\"/atlas#estimate\">"+ToolInputs("grow")+
            "<fieldset><legend>"+say("经验与源脉计划","經驗與源脈計畫","経験値と源脈")+"</legend><div>"+
            DraftSelect("pet",v[0],Label("kibo"),TrialPets(d),{},false)+field(1,say("当前等级","目前等級","現在のレベル"))+
            field(2,say("目标等级","目標等級","目標レベル"))+field(3,say("本级已有经验","本級已有經驗","現在レベル内の経験値"))+
            field(4,say("已开源脉数","已開源脈數","解放済みノード数"))+
            field(5,say("计划开到第几格","計畫開到第幾格","目標ノード数"))+"</div></fieldset>"+
            "<fieldset><legend>"+say("评级与资质","評級與資質","グレードと素質")+"</legend><div>"+
            list(6,9,say("评级","評級","グレード"),say("用分数反查","用分數反查","スコアで検索"))+
            field(7,say("反查分数","反查分數","検索スコア"))+list(8,9,say("资质阶级","資質階級","素質ランク"),{})+
            list(9,9,say("训练阶段","訓練階段","訓練段階"),{})+
            list(10,int(d.pressure.size()),say("等级差","等級差","レベル差"),say("不比较","不比較","指定なし"))+
            "</div></fieldset><div><button type=submit>"+say("查看养成计划","查看養成計畫","必要量を確認")+"</button>"+
            Choice(ToolAddress("grow"),say("重置","重設","リセット"),false)+"</div></form><div id=estimate>";
        if (!d.pets.contains(v[0])) return out+MissingPetData()+"</div></section>";
        auto& pet=d.pets.at(v[0]);
        out+=TrialSpecies(pet,false);
        auto plan=lab::Calculate(d,pet,v[1],v[2],v[3],v[4],v[5]);
        if (!plan.valid) {
            int limit=int(d.levels.size());
            auto n=int(d.trees.at(pet.soul).size());
            string bounds="Lv. 1–"+to_string(limit)+" · "+say("源脉","源脈","源脈")+" 0–"+to_string(n);
            if (v[1]<=limit) bounds+=" · EXP 0–"+Format(std::max(0,d.levels[v[1]-1][0]-1));
            return out+"<p class=rate-aside role=alert>"+say("请核对起止等级、已有经验和源脉前置等级。","請核對起訖等級、已有經驗和源脈前置等級。",
                "開始・目標レベル、経験値と解放済みノードの条件をご確認ください。")+" "+bounds+"</p></div></section>";
        }
        out+="<nav class=\"atlas-links trial-jump\">"+Choice("#pulse",say("源脉","源脈","源脈"),false)+
            Choice("#potential",say("六维资质","六維資質","素質"),false)+Choice("#training",say("训练","訓練","訓練"),false)+"</nav>";
        out+="<dl class=pulse-totals><div><dt>Lv. "+to_string(v[1])+" → "+to_string(plan.level)+
            "</dt><dd>"+Format(plan.experience)+" <small>EXP</small></dd></div><div><dt>"+say("从 1 级累计","從 1 級累計","Lv.1 からの合計")+
            "</dt><dd>"+Format(d.levels[plan.level-1][1])+"</dd></div><div><dt>"+say("最低星识等级","最低星識等級","必要星識レベル")+
            "</dt><dd>"+to_string(plan.player)+"</dd></div></dl>";
        return out+TrialGrade(d,pet,v)+TrialEvolution(d,pet)+TrialNodes(d,pet,v,plan)+TrialAttributes(d,pet,v)+
            TrialTraining(d,pet,v)+"</div></section>";
    }
