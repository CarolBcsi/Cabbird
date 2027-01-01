    string MakeName() const {return say("制作备料","製作備料","製作材料");}
    string ResearchName() const {return say("科技路线","科技路線","技術ルート");}
    string TechAddress(int id) const {
        auto v=toolbox::Initial(toolbox::research);
        v[0]=id;
        return DraftURL("tech",v);
    }
    string MakeAddress(Leaf key,int n=1) const {
        auto v=toolbox::Initial(toolbox::production);
        v[0]=key.second;v[1]=int(key.first);v[2]=std::clamp(n,1,1000000);
        return DraftURL("make",v);
    }
    string LifeOption(int value,const string& label,bool selected) const {
        return "<option value="+to_string(value)+(selected?" selected>":">")+Escape(label)+"</option>";
    }
    string PerBatch(int item,int qty) const {
        return "<span>"+SupplyLink(item)+" × "+to_string(qty)+"</span>";
    }
    string RecipeSummary(Leaf key,const life::Formula& item) const {
        string out="<section class=batch-facts><h3>"+say("单次用量","單次用量","1回分の材料")+"</h3>";
        if (key.first==life::Meal) out+=FoodNotice();
        if (key.first==life::Forge && item.time>0)
            out+="<p>"+say("委托时长","委託時長","依頼時間")+" "+to_string(item.time)+say(" 分钟"," 分鐘"," 分")+"</p>";
        string fixed;
        for (auto [id,n]:item.inputs) fixed+=PerBatch(id,n);
        for (auto [id,n]:item.coins) fixed+=PerBatch(life::coinBase+id,n);
        if (!fixed.empty()) out+="<div class=life-parts>"+fixed+"</div>";
        int group=0;
        for (auto& options:item.choices) {
            out+="<p class=atlas-meta>"+say("任选一种","任選一種","いずれか一種")+" · "+to_string(++group)+"</p><div class=life-parts>";
            for (auto [kind,id,n]:options) out+=PerBatch(kind==10?id+life::coinBase:id,n);
            out+="</div>";
        }
        if (!item.locate.empty()) {
            out+="<p class=atlas-meta>"+say("定向额外消耗","定向額外消耗","指定時の追加費用")+"</p><div class=life-parts>";
            for (auto [id,n]:item.locate) out+=PerBatch(id,n);
            out+="</div>";
        }
        return out+"</section>";
    }
    string FoodNotice() const {
        return "<p class=atlas-meta>"+say("每组按同一品质备料。数量按基础配方估算，成品品质以实际料理为准。",
            "每組按同一品質備料。數量按基礎配方估算，成品品質以實際料理為準。",
            "各組は同品質の材料として計算します。数量は基本レシピに基づき、完成品の品質は保証されません。")+"</p>";
    }
    string PlanMessage() const {
        return "<p id=estimate class=atlas-meta>"+say("当前资料无法计算这个选择，请重新选择本服条目。",
            "目前資料無法計算這個選擇，請重新選擇本服條目。","選択中のデータで計算できません。項目を選び直してください。")+"</p>";
    }
    string TechPlan() const {
        auto* v=LifeBook();
        if (!v) return PlanMessage();
        auto values=f.plan.calculated?f.plan.values:toolbox::Initial(toolbox::research);
        std::set<Leaf> goals,learned;
        for (int i=0;i<3;++i) if (values[i]) goals.emplace(life::Tech,values[i]);
        for (auto [id,amount]:f.plan.stock) if (amount>0 && v->Find({life::Tech,id})) learned.emplace(life::Tech,id);
        life::Path path,full;
        bool ok=life::Research(*v,goals,learned,path) && life::Research(*v,goals,{},full);
        string out="<section class=life-planner><h2>"+ResearchName()+"</h2>"+LifeSource()+
            "<p>"+say("可选一到三个目标。共用的前置只算一次。勾选已学科技后，这条分支的前置也会扣除。",
            "可選一至三個目標。共用前置只算一次。勾選已學科技後，該分支的前置也會扣除。",
            "目標は3つまで。共通の前提技術は1回だけ計上します。習得済みの技術とその前提は除外します。")+"</p>"+
            "<form method=get action=\"/atlas#estimate\" class=\"tool-form life-form\">"+ToolInputs("tech")+
            "<fieldset><legend>"+say("研究目标","研究目標","研究目標")+"</legend><div>";
        for (int i=0;i<3;++i) {
            out+="<label><span>"+say("目标","目標","目標")+" "+to_string(i+1)+"</span><select name="+
                toolbox::research[i].key+">"+LifeOption(0,say("未选","未選","未選択"),!values[i]);
            for (const auto& [key,row]:v->records) if (key.first==life::Tech)
                out+=LifeOption(key.second,LifeName(key),values[i]==key.second);
            out+="</select></label>";
        }
        out+=ToolField(values,3,say("已有科技点","已有科技點","所持技術点"),toolbox::research)+"</div></fieldset>";
        auto submit="<div><button type=submit>"+say("计算路线","計算路線","ルート計算")+"</button>"+
            Choice(ToolAddress("tech"),say("清空","清空","リセット"),false)+
            Choice(LifeUrl({life::Tech,0}),LifeSection(life::Tech),false)+"</div>";
        out+=submit;
        if (!ok) out+=PlanMessage();
        else if (!goals.empty()) {
            auto lacking=std::max<std::int64_t>(0,path.points-values[3]);
            out+="<section class=budget-result id=estimate role=status><h3>"+to_string(path.sequence.size())+
                say(" 项待学"," 項待學"," 件未習得")+" · <span>"+to_string(path.points)+say(" 科技点"," 科技點"," 技術点")+"</span></h3><p>"+
                (lacking?say("还差 ","還差 ","不足 ")+to_string(lacking)+say(" 点"," 點"," 点"):
                         say("现有点数足够","現有點數足夠","所持ポイントで足ります"))+"</p><p class=atlas-meta>"+
                say("按前置关系排序。点数足够时仍需核对等级和任务条件。","依前置關係排序，點數足夠時仍須核對等級與任務條件。",
                    "前提順の一覧です。ポイントのほかにレベルや任務の条件もご確認ください。")+"</p></section>";
            std::set<Leaf> remaining(path.sequence.begin(),path.sequence.end());
            out+="<ol class=life-route>";
            for (auto k:full.sequence) {
                const auto& row=v->records.at(k);
                bool take=remaining.contains(k),done=learned.contains(k);
                auto text=take?to_string(row.points)+say(" 点"," 點"," 点"):
                    done?say("已学","已學","習得済み"):say("前置已满足","前置已滿足","前提達成");
                out+="<li"+(take?""s:" class=done"s)+"><div><strong>"+LifeLink(k)+"</strong><small>"+text+"</small>";
                if (!row.links.empty()) out+="<span>"+say("前置　","前置　","前提　")+LifeBreadcrumbs(row.links)+"</span>";
                out+="</div><label><input type=checkbox name=bag"+to_string(k.second)+" value=1"+(done?" checked":"")+">"+
                    say("已学","已學","習得済")+"</label></li>";
            }
            out+="</ol>"+submit;
        } else if (f.plan.calculated) out+="<p id=estimate>"+say("先选择至少一个目标。","先選擇至少一個目標。","目標を選択してください。")+"</p>";
        return out+"</form></section>";
    }

    string UsesTitle() const {return say("按材料查用途","按材料查用途","素材からレシピを探す");}
    string UsesAddress(int id) const {
        auto v=toolbox::Initial(toolbox::production);v[13]=id;
        return DraftURL("make",v,"uses");
    }
    string UsesDesk(int id) const {
        auto* lifeBook=LifeBook();
        auto* market=SaleBook();
        if (!lifeBook) return PlanMessage();
        std::set<int> materials;
        string lines;
        int hits=0;
        auto add=[&](Leaf k,int n,string qualifier) {
            auto& r=lifeBook->formulas.at(k);
            auto* row=lifeBook->Find(k);
            string station;
            if (row) for (auto facility:row->links) if (facility.first==life::Building && facility!=k)
                station+=LifeLink(facility);
            ++hits;
            lines+="<li><div>"+LifeIcon(k,42)+LifeLink(k)+"</div><span>"+qualifier+" ×"+Format(n)+
                " → ×"+Format(r.output)+"</span><nav>"+station+Choice(MakeAddress(k,r.output),MakeName()+" →",false)+"</nav></li>";
        };
        for (auto& [key,r]:lifeBook->formulas) {
            for (auto [part,n]:r.inputs) {
                materials.insert(part);
                if (part==id) add(key,n,LifeSection(key.first));
            }
            for (auto [part,n]:r.locate) {
                materials.insert(part);
                if (part==id) add(key,n,say("定向追加","定向追加","指定時に追加"));
            }
            for (auto& choices:r.choices) for (auto [type,part,n]:choices) if (type==3) {
                materials.insert(part);
                if (part==id) add(key,n,say("可选","可選","選択素材"));
            }
        }
        if (market) for (auto& [target,p]:market->goods) {
            for (auto [part,_]:p.recipe) materials.insert(part);
            if (!p.recipe.contains(id)) continue;
            if (auto it=lifeBook->formulas.find({life::Make,target});it!=lifeBook->formulas.end() &&
                it->second.inputs==p.recipe && it->second.output==p.output) continue;
            ++hits;
            auto values=toolbox::Initial(toolbox::market);
            values[0]=target;values[1]=p.output;
            lines+="<li><div>"+SupplyLink(target,true)+"</div><span>"+Label("trade")+" ×"+
                Format(p.recipe.at(id))+" → ×"+Format(p.output)+"</span><nav>"+SaleStation(p.station,true)+
                Choice(SaleURL(values,{},"ledger",false,true),SaleTitle(),false)+
                Choice(DeliveryURL(target),DeliveryTitle()+" →",false)+"</nav></li>";
        }
        ListByName pick;
        for (auto material:materials) pick.emplace_back(SupplyName(material)+" · "+to_string(material),material);
        std::sort(pick.begin(),pick.end());
        string out="<section class=\"life-planner market-desk\" id=uses><h2>"+UsesTitle()+"</h2><form class=tool-form action=\"/atlas#uses\" method=get>"+
            ToolInputs("make")+"<fieldset><div>"+DraftSelect("component",id,say("材料","材料","素材"),pick,"",false)+
            "<button type=submit>"+say("查配方","查配方","レシピを検索")+"</button></div></fieldset></form>";
        if (!materials.contains(id)) return out+PlanMessage()+"</section>";
        out+="<div class=life-intro>"+SupplyLink(id,true)+"<span> · "+Format(hits)+say(" 种用法"," 種用法"," 件の用途")+
            "</span></div><p class=atlas-meta>"+say("单次材料用量 → 成品产量。可选材料只取其中一种。展开配方查看其他材料。",
                "單次材料用量 → 成品產量。可選材料只取其中一種。展開配方檢視其他材料。",
                "1回の消費数 → 生産数。選択素材は候補のうち1種類です。ほかの素材は各レシピで確認できます。")+
            "</p><nav class=atlas-links>"+GatheringLinks(id)+Choice(ToolAddress("make"),MakeName(),false)+
            Choice(ToolAddress("delivery"),DeliveryTitle(),false)+"</nav><ol class=sale-steps>"+lines+"</ol>";
        return out+LifeSource()+"</section>";
    }
    // Only public recipe data goes to the tab planner. Do not include
    // submitted bag quantities or derive an item ID from a forge/meal key.
    string SharedRecipe(Leaf key,const life::Volume& book,const life::Formula& recipe,
                        const std::array<int,8>& choice,bool directed,bool expand) const {
        using Json=encounter::Json;
        std::map<int,string> names;
        std::set<int> expanded;
        Json parts=Json::array();
        bool overflow=false;
        auto recipeData=[&](auto& self,int product,const life::Formula& r,bool main,unsigned depth)->Json {
            Json costs=Json::array();
            auto add=[&](int id,int qty) {
                if (overflow) return;
                if (names.size()>=256 || depth>=32) {overflow=true;return;}
                costs.push_back({id,qty});
                if (!names.contains(id)) names.emplace(id,SupplyName(id));
                if (!expand || !expanded.insert(id).second) return;
                auto sub=book.formulas.find({life::Make,id});
                if (sub!=book.formulas.end() && sub->second.choices.empty()) {
                    auto child=self(self,id,sub->second,false,depth+1);
                    parts.push_back(std::move(child));
                }
            };
            for (auto [id,n]:r.inputs) add(id,n);
            for (auto [id,n]:r.coins) add(life::coinBase+id,n);
            if (main) {
                if (directed) for (auto [id,n]:r.locate) add(id,n);
                for (std::size_t i=0;i<r.choices.size();++i) {
                    const auto& group=r.choices[i];
                    if (i>=choice.size() || choice[i]<1 || std::size_t(choice[i])>group.size()) {overflow=true;break;}
                    auto [kind,id,n]=group[choice[i]-1];
                    add(kind==10?life::coinBase+id:id,n);
                }
            }
            return Json{{"product",product},{"output",r.output},{"costs",std::move(costs)}};
        };
        const int product=key.first==life::Make?key.second:key.first==life::Coin?life::coinBase+key.second:0;
        auto root=recipeData(recipeData,product,recipe,true,0);
        if (overflow || names.empty()) return {};
        Json config{{"version",book.version},{"edition",BattleJP()?"jp":"cn"},
                    {"method",int(key.first)},{"id",key.second},{"title",LifeName(key)},
                    {"recipe",std::move(root)},{"parts",std::move(parts)},{"names",names},
                    {"directed",directed},{"deep",expand},{"choices",choice}};
        auto value=config.dump();
        if (value.size()>49152) return {};
        return " data-supply-plan=\""+Escape(value)+"\"";
    }
    string ProductionPlan() const {
        auto* v=LifeBook();
        if (!v || v->formulas.empty()) return PlanMessage();
        auto a=f.plan.calculated?f.plan.values:toolbox::Initial(toolbox::production);
        if (a[13]) return UsesDesk(a[13]);
        Leaf key{life::Kind(a[1]),a[0]};
        auto pos=v->formulas.find(key);
        string out="<section class=life-planner><h2>"+MakeName()+"</h2><nav class=atlas-links>";
        out+=Choice(UsesAddress(300000),UsesTitle(),false)+Choice(ToolAddress("delivery"),DeliveryTitle(),false)+
            Choice(ParticleURL(key.first==life::Coin?key.second:700,a[2]),ParticleTitle(),false)+
            Choice(ToolAddress("weave"),WeaveTitle(),false);
        for (auto kind:{life::Make,life::Meal,life::Building,life::Saddle,life::Forge,life::Coin}) {
            auto it=v->formulas.lower_bound({kind,0});
            if (it!=v->formulas.end() && it->first.first==kind)
                out+=Choice(MakeAddress(it->first,a[2]),LifeSection(kind),kind==key.first && pos!=v->formulas.end());
        }
        out+="</nav>";
        if (pos==v->formulas.end()) return out+PlanMessage()+"</section>";
        auto& recipe=pos->second;
        auto method=ToolInputs("make")+Hidden("method",to_string(key.first));
        out+="<form class=\"tool-form life-picker\" method=get action=\"/atlas#recipe\">"+method+
            "<fieldset><legend>"+LifeSection(key.first)+"</legend><div><label><span>"+
            say("目标","目標","目標")+"</span><select name=recipe>";
        for (auto& [k,_]:v->formulas) if (k.first==key.first)
            out+=LifeOption(k.second,LifeName(k),key==k);
        out+="</select></label>"+Hidden("quantity",to_string(a[2]))+"<button type=submit>"+
            say("切换目标","切換目標","目標を変更")+"</button></div></fieldset></form>";
        out+="<div class=life-intro id=recipe>"+LifeIcon(key,70)+"<div><h3>"+LifeLink(key)+"</h3><p class=atlas-meta>"+
            say("每次产出","每次產出","1回の生産量")+" × "+to_string(recipe.output)+"</p></div></div>"+LifeSource()+
            "<details class=atlas-skill><summary>"+say("查看配方","檢視配方","材料の詳細")+"</summary>"+
            RecipeSummary(key,recipe)+"</details>";
        if (key.first==life::Meal) out+=FoodNotice();
        out+="<form class=\"tool-form life-form\" method=get action=\"/atlas#estimate\">"+method+Hidden("recipe",to_string(key.second))+
            "<fieldset><legend>"+say("制作计划","製作計畫","製作計画")+"</legend><div>"+
            ToolField(a,2,say("需要多少","需要多少","目標数"),toolbox::production);
        int group=0;
        for (auto& options:recipe.choices) {
            int selected=a[5+group];
            ++group;
            out+="<label><span>"+say("可选材料","可選材料","選択材料")+" "+to_string(group)+"</span><select name=opt"+
                to_string(group)+">"+LifeOption(0,say("请选择","請選擇","選んでください"),!selected);
            int i=0;
            for (auto [kind,id,n]:options) {
                ++i;
                out+=LifeOption(i,SupplyName(kind==10?id+life::coinBase:id)+" × "+to_string(n),i==selected);
            }
            out+="</select></label>";
        }
        auto check=[](string name,bool on,string title) {
            return "<label class=life-check><input type=checkbox name="+name+" value=1"+(on?" checked":"")+">"+title+"</label>";
        };
        if (!recipe.locate.empty()) out+=check("directed",a[3],say("定向委托","定向委託","指定依頼"));
        out+=check("deep",a[4],say("继续拆分半成品","繼續拆分半成品","中間素材も製作"))+"</div></fieldset>";
        auto submit="<div><button type=submit>"+say("更新用量","更新用量","再計算")+"</button>"+
            Choice(MakeAddress(key),say("清空库存与选择","清空庫存與選擇","所持数と選択をリセット"),false)+"</div>";
        out+=submit;
        std::array<int,8> choice{};
        std::copy_n(a.begin()+5,8,choice.begin());
        auto bill=life::Estimate(*v,key,a[2],f.plan.stock,choice,a[3]!=0,a[4]!=0);
        if (!bill.valid) return out+PlanMessage()+"</form></section>";
        auto shared=bill.incomplete?string{}:SharedRecipe(key,*v,recipe,choice,a[3]!=0,a[4]!=0);
        out+="<section class=budget-result id=estimate role=status"+shared+"><h3>"+to_string(bill.batches)+
            say(" 次制作"," 次製作"," 回製作")+" · "+say("产出 ","產出 ","生産数 ")+to_string(bill.output)+"</h3>";
        if (bill.incomplete) out+="<p class=life-hint>"+say("还有材料未选择，下方只合计已确定的部分。",
            "尚有材料未選擇，下方只合計已確定的部分。","未選択の材料があります。確定分のみの合計です。")+"</p>";
        if (a[4]) out+="<p>"+say("先用库存，再按整批制作。下层配方有多种选材时，保留缺口供你选择。",
            "先用庫存，再按整批製作。下層配方有多種選材時，保留缺口供你選擇。",
            "所持分を先に使い、残りを製作します。選択材料がある中間素材は不足分を表示します。")+"</p>";
        out+="</section>";
        // Retain only genuine component stock when an alternate ingredient
        // hides an earlier choice, or after collapsing a sub-recipe.
        std::size_t emitted=bill.order.size();
        for (auto [id,count]:f.plan.stock) {
            if (emitted>=80) break;
            if (bill.lines.contains(id) || count<=0) continue;
            const bool component=v->uses.contains(id) || (id>=life::coinBase && v->Find({life::Coin,id-life::coinBase}));
            if (component) {out+=Hidden("bag"+to_string(id),to_string(count));++emitted;}
        }
        if (!bill.order.empty()) {
            auto need=say("所需","所需","必要数"),owned=say("库存","庫存","所持数"),
                 make=say("批数","批數","回数"),missing=say("还差","還差","不足");
            bool crafts=std::any_of(bill.lines.begin(),bill.lines.end(),[](const auto& line){return line.second.crafts>0;});
            out+=string(crafts?"<div class=life-cost>":"<div class=\"life-cost direct\">")+"<div class=life-head><span>"+say("材料","材料","材料")+"</span><span>"+
                need+"</span><span>"+owned+"</span><span>"+make+"</span><span>"+missing+"</span></div>";
            for (auto id:bill.order) {
                auto& l=bill.lines.at(id);
                auto amount=f.plan.stock.contains(id)?f.plan.stock.at(id):0;
                out+="<div class=life-line><div>"+SupplyLink(id,true);
                if (bill.stop.contains(id)) {
                    auto component=v->dishes.contains(id)?v->dishes.at(id):Leaf{life::Make,id};
                    out+=Choice(MakeAddress(component,int(std::min<std::int64_t>(l.shortfall,1000000))),
                        say("选材料 →","選材料 →","材料を選ぶ →"),false);
                } else if (auto providers=v->mentions.find(id);providers!=v->mentions.end()) {
                    for (auto origin:providers->second) if (origin.first==life::Crop) {
                        out+=Choice(LifeUrl(origin),LifeSection(life::Crop)+" →",false);break;
                    }
                }
                out+="</div><span data-col=\""+need+"\">"+to_string(l.requested)+"</span><label data-col=\""+owned+
                    "\"><input type=number inputmode=numeric name=bag"+to_string(id)+" min=0 max=100000000 step=1 value="+
                    to_string(amount)+" aria-label=\""+Escape(SupplyName(id))+" · "+owned+"\"></label><span data-col=\""+
                    make+"\">"+(l.crafts?to_string(l.crafts):"—")+"</span><strong data-col=\""+missing+"\">"+to_string(l.shortfall)+"</strong></div>";
            }
            out+="</div>"+submit;
        }
        return out+"</form></section>";
    }
