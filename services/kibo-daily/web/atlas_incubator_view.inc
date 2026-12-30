    string EggPlannerURL(int egg=0,int pet=0) const {
        return IncubatorURL(f,egg,pet);
    }
    static std::int64_t SumWeights(const library::Weights& weights) {
        std::int64_t total=0;
        for (auto [id,w]:weights) total+=w;
        return total;
    }
    static string Odds(double p,bool finite=false) {
        if (p<=0) return "0%";
        if (p>=1 && !finite) return "100%";
        if (p<.0000005) return "&lt;0.0001%";
        if (p>=.9999995 && (p<1 || finite)) return "&gt;99.9999%";
        return Decimal(100*p,p<.001 || p>.999 ? 4 : 2)+"%";
    }
    static double Chance(const library::Incubation& egg,const library::EggRule& table,const std::set<int>& goals) {
        double p=0;
        bool all=true;
        for (auto& [pool,weights]:egg.groups) {
            std::int64_t matches=0;
            for (auto [id,n]:weights) if (goals.contains(id)) matches+=n;else all=false;
            const auto sum=SumWeights(weights);
            if (sum>0 && matches) p+=(table.chances.at(pool)/10000.)*(double(matches)/double(sum));
        }
        return all?1.0:std::min(p,1.0);
    }
    string EggRanges(const library::EggRule& rule) const {
        auto grade=[](int n)->string {
            constexpr std::array titles{"","F","E","D","C","B","A","S"};
            return n>=3 && n<=7 ? string(titles[n]):"#"+to_string(n);
        };
        auto compact=[](int a,int b){return to_string(a)+(a!=b?"–"+to_string(b):""s);};
        auto out="<dl class=\"atlas-facts hatch-range\">"+
            Summary(say("单项资质","單項資質","各個体値"),grade(rule.gradeMin)+"–"+grade(rule.gradeMax))+
            Summary(say("六维总值","六維總值","合計値"),compact(rule.sumMin,rule.sumMax))+
            Summary(say("普通因子数","一般因子數","一般因子数"),
                compact(rule.amount.begin()->first,rule.amount.rbegin()->first));
        if (rule.innate.contains(5)) out+=Summary(
            say("先天因子 III 权重占比","先天因子 III 權重占比","先天因子 III の重み"),
            Odds(double(rule.innate.at(5))/double(SumWeights(rule.innate))));
        return out+"</dl>";
    }
    string EggParameters(int id,const library::Incubation& egg,const library::EggRule& rule) const {
        auto fractions=[](const library::Weights& weights) {
            string result;
            auto total=SumWeights(weights);
            for (auto [key,w]:weights) {
                if (!result.empty()) result+=" · ";
                result+="#"+to_string(key)+"　"+to_string(w)+" / "+to_string(total)+" ("+Odds(double(w)/double(total))+")";
            }
            return result;
        };
        string out="<details class=atlas-skill><summary>"+say("分池与出生资质","分池與出生資質","抽選と孵化時の個体値")+
            "</summary>"+EggRanges(rule)+"<dl class=atlas-facts>"+
            Summary(say("分池权重","分池權重","抽選の重み"),fractions(rule.chances))+
            Summary(say("普通因子数量","一般因子數量","一般因子の個数"),fractions(rule.amount))+
            Summary(say("普通因子品质","一般因子品質","一般因子の質"),fractions(rule.quality))+
            Summary(say("先天因子品质","先天因子品質","先天因子の質"),fractions(rule.innate))+
            Summary(say("外观分组编号","外觀分組編號","外見グループ番号"),fractions(rule.appearances))+"</dl>";
        if (rule.limit && !egg.guarantees.empty()) {
            out+="<p>"+say("保底组","保底組","確定グループ")+" #"+to_string(rule.guarantee)+
                " · "+to_string(rule.limit)+say(" 次"," 次"," 回");
            if (rule.repeat) out+=say(" · 可重复"," · 可重複"," · 繰り返し");
            for (auto [target,_]:egg.guarantees) out+=" "+PetAnchor(target,false);
            out+="</p>";
        }
        return out+"<p class=atlas-meta>"+say("概率组","機率組","抽選グループ")+" #"+to_string(rule.probabilities)+
            " · "+say("生成规则","生成規則","生成ルール")+" #"+to_string(rule.builder)+" · "+
            ((id>=40003001 && id<=40003006) || (id>=30102001 && id<=30102009) ||
                (id>=30202001 && id<=30202009) || id==30101001 || id==30201001 || id==20101001 || id==20201001?
                Choice(TrailURL(id/10000==3020 || id==20201001?101000:100000,id),WalkTitle(),false):""s)+
            Choice(EggPlannerURL(id),say("按库存试算","依庫存試算","手持ちで計算")+" →",false)+"</p></details>";
    }
    string HatchTime(std::int64_t seconds) const {
        auto days=seconds/86400;
        return (days ? Format(days)+say(" 天 "," 天 "," 日 "):""s)+EggDuration(int(seconds%86400));
    }
    string HatchForm(const library::Incubator& farm,const std::set<int>& available,
                     const web::planner::Values& values) const {
        using namespace web::planner;
        auto select=[&](int at,const string& name,const auto& options) {
            string result="<label><span>"+name+"</span><select name="+hatch[at].key+"><option value=0>"+
                say("不限","不限","指定なし")+"</option>";
            for (auto& [label,id]:options) result+="<option value="+to_string(id)+(values[at]==id?" selected"s:""s)+">"+
                Escape(label)+" · "+to_string(id)+"</option>";
            return result+"</select></label>";
        };
        std::vector<std::pair<string,int>> pets,eggs;
        for (auto id:available) pets.emplace_back(PetTitle(id),id);
        for (auto& [id,egg]:farm.eggs) eggs.emplace_back(PlaceTitle("egg",id),id);
        std::sort(pets.begin(),pets.end());
        std::sort(eggs.begin(),eggs.end());
        auto field=[&](int at,const string& name){return ToolField(values,at,name,hatch);};
        auto goal=say("目标奇波","目標奇波","狙うキボ");
        string out="<form class=\"tool-form hatch-form\" action=\"/atlas#estimate\" method=get>"+ToolInputs("hatch")+
            "<fieldset><legend>"+say("可以选择多个目标，任意一种都算","可以選多個目標，任一種皆可","複数選択時はどれか1種を入手")+
            "</legend><div>"+select(0,goal,pets)+select(6,goal+" 2",pets)+select(7,goal+" 3",pets)+
            select(1,say("只看一类蛋","只看一類蛋","タマゴ指定"),eggs)+"</div></fieldset><fieldset><legend>"+
            say("单种蛋试算","單種蛋試算","同じタマゴで試算")+"</legend><div>"+
            field(2,say("试算个数","試算個數","個数"))+field(3,say("同时孵化数","同時孵化數","同時孵化数"))+
            field(4,say("每批分钟数","每批分鐘數","1回の所要分"))+field(5,say("目标概率 %","目標機率 %","目標確率 %"))+
            "</div><small>"+say("时间填 0 采用图鉴基础值。已派驻奇波可填游戏中看到的分钟数。",
                "時間填 0 採用圖鑑基礎值。已派駐奇波可填遊戲顯示的分鐘數。",
                "時間は0で基本値。配置済みならゲームで確認した所要分を入力してください。")+"</small></fieldset>";
        out+="<details class=hatch-stock><summary>"s+
            say("混合库存","混合庫存","手持ちのタマゴ")+" · "+to_string(eggs.size())+
            say(" 种可填"," 種可填"," 種類")+(f.plan.stock.empty()?""s:" · "+say("已填","已填","記入済み")+to_string(f.plan.stock.size()))+"</summary><p class=atlas-meta>"+
            say("填写后另算整批库存，留空的蛋不计入。","填寫後另算整批庫存，未填的蛋不計入。",
                "手持ち分は別に計算します。空欄は対象外です。")+"</p><div>";
        for (auto& [name,id]:eggs) {
            auto found=f.plan.stock.find(id);
            auto* row=Linked(library::Egg,id);
            out+="<label>"+(row?Photo(IconPath(library::Egg,id,*row),38):""s)+"<span>"+Escape(name)+
                "<small>#"+to_string(id)+"</small></span><input type=number inputmode=numeric min=0 max=10000 step=1 name=bag"+
                to_string(id)+(found==f.plan.stock.end()?" placeholder=0":" value="+to_string(found->second))+"></label>";
        }
        return out+"</div></details><div><button type=submit>"+say("开始试算","開始試算","試算する")+"</button>"+
            Choice(ToolAddress("hatch"),say("重置","重設","リセット"),false)+"</div></form>";
    }
    string EggLink(int id) const {
        const auto* row=Linked(library::Egg,id);
        return "<a href=\""+AtlasUrl(f,"egg",id)+"\">"+(row?Photo(IconPath(library::Egg,id,*row),42):""s)+
            "<span>"+Escape(PlaceTitle("egg",id))+"</span></a>";
    }
    string HatchNumbers(int id,const library::Incubator& farm,const std::set<int>& aims,double p,int member=0) const {
        const auto& v=f.plan.values;
        const auto& egg=farm.eggs.at(id);
        const auto& rule=farm.rules.at(id);
        auto result=web::planner::Attempts(v,egg.seconds,p);
        auto report=TopicFilter(f,-5);report.egg=id;
        if (aims.size()==1) report.species=*aims.begin();
        string out="<li class=hatch-row><header>"+(member?PetAnchor(member):EggLink(id))+
            "<span>"+say("单枚","單枚","1個")+" <b>"+Odds(p)+"</b></span></header><dl>"+
            Summary(to_string(v[2])+say(" 枚至少一次"," 枚至少一次","個で1回以上"),Odds(result.any,p<1))+
            Summary(say("达到","達到","目標 ")+to_string(v[5])+"%",Format(result.forGoal)+say(" 枚"," 枚","個"))+
            Summary(Format(result.batches)+say(" 批耗时"," 批耗時"," 回の所要時間"),HatchTime(result.seconds))+"</dl>";
        out+="<details><summary>"+say("计算明细与实测","計算明細與實測","計算の内訳と集計")+"</summary><p>";
        bool first=true;
        for (const auto& [pool,weights]:egg.groups) {
            if (!first) out+=" + ";
            first=false;
            std::int64_t common=0;
            for (auto [pet,n]:weights) if (aims.contains(pet)) common+=n;
            out+="#"+to_string(pool)+"　"+Odds(rule.chances.at(pool)/10000.)+" × "+Format(common)+" / "+Format(SumWeights(weights));
        }
        out+=" = "+Odds(p)+"</p><nav class=atlas-links>"+Choice(Url(report,"view"),
            (aims.size()==1?say("孵化实测","孵化實測","孵化集計"):say("原蛋实测","原蛋實測","タマゴ別集計")),false);
        if (member) out+=Choice(EggPlannerURL(0,member),say("比较原蛋","比較原蛋","タマゴを比較"),false);
        else out+=Choice(EggPlannerURL(id),say("全部候选","全部候選","全ての候補"),false);
        out+=MapLinks("egg",id)+"</nav>";
        if (!member) out+=EggParameters(id,egg,rule);
        out+="</details>";
        if (!member && rule.limit) out+="<p class=atlas-meta>"+say("另有保底组","另有保底組","確定グループあり")+" #"+
            to_string(rule.guarantee)+" · "+to_string(rule.limit)+say(" 次，细节见上方明细"," 次，細節見上方明細",
                " 回、内訳を確認してください")+"</p>";
        return out+"</li>";
    }
    using PercentList=std::vector<std::pair<double,int>>;
    static void Descending(PercentList& rows) {
        std::sort(rows.begin(),rows.end(),[](auto a,auto b){
            return a.first==b.first ? a.second<b.second : a.first>b.first;
        });
    }
    string StockEstimate(const library::Incubator& farm,const std::set<int>& aims) const {
        auto& bag=f.plan.stock;
        auto& v=f.plan.values;
        std::set<int> candidates;
        std::set<int> lengths;
        std::int64_t units=0,total=0;
        string list;
        for (auto [id,n]:bag) {
            const auto& egg=farm.eggs.at(id);
            for (const auto& group:egg.groups) for (auto [pet,w]:group.second) candidates.insert(pet);
            const int seconds=v[4]?v[4]*60:egg.seconds;
            lengths.insert(seconds);
            total+=std::int64_t(n)*seconds;
            units+=n;
            list+="<li>"+EggLink(id)+" × "+Format(n)+"</li>";
        }
        const auto parallel=lengths.size()==1;
        const auto seconds=parallel?((units+v[3]-1)/v[3])* *lengths.begin():total;
        string out="<section class=hatch-mix><h3>"+say("这批库存","這批庫存","手持ち分")+" · "+Format(units)+say(" 枚"," 枚","個")+
            "</h3><p>"+(parallel?Format(v[3])+say(" 个孵化位"," 個孵化位","枠"):say("合计工时","合計工時","延べ時間"))+
            " · "+HatchTime(seconds)+"</p><details><summary>"+say("查看库存","查看庫存","手持ちを確認")+
            "</summary><ul>"+list+"</ul></details>";
        auto chance=[&](const std::set<int>& goals) {
            double logMiss=0,mean=0;
            bool certain=false;
            for (auto [id,n]:bag) {
                auto p=Chance(farm.eggs.at(id),farm.rules.at(id),goals);
                if (p>=1) certain=true;
                else logMiss+=n*std::log1p(-p);
                mean+=p*n;
            }
            double p=certain?1:-std::expm1(logMiss);
            return std::tuple{p,mean,certain};
        };
        if (!aims.empty()) {
            auto [p,mean,certain]=chance(aims);
            out+="<dl class=atlas-facts>"+Summary(say("目标至少一次","目標至少一次","目標を1回以上"),Odds(p,!certain))+
                Summary(say("目标期望只数","目標期望隻數","期待匹数"),Decimal(mean,3))+"</dl>";
        }
        if (aims.size()!=1) {
            PercentList rows;
            std::map<int,bool> certain;
            for (int pet:aims.empty()?candidates:aims) {
                auto [p,mean,guaranteed]=chance({pet});
                rows.emplace_back(p,pet);certain[pet]=guaranteed;
            }
            Descending(rows);
            out+="<h4>"+say("每种至少一次","每種至少一次","種類別に1回以上")+"</h4><ul class=hatch-possibilities>";
            for (auto [p,pet]:rows)
                out+="<li>"+PetAnchor(pet)+"<b>"+Odds(p,!certain[pet])+"</b></li>";
            out+="</ul>";
        }
        return out+"</section>";
    }
    string HatchResults(const library::Incubator& farm,const std::set<int>& available) const {
        auto& v=f.plan.values;
        int shell=v[1];
        std::set<int> aims;
        for (int pet:{v[0],v[6],v[7]}) if (pet) aims.insert(pet);
        if ((shell && !farm.rules.contains(shell)) ||
            std::any_of(aims.begin(),aims.end(),[&](int pet){return !available.contains(pet);}) ||
            std::any_of(f.plan.stock.begin(),f.plan.stock.end(),[&](auto& p){return !farm.rules.contains(p.first);}))
            return "<p>"+say("所选编号在本服没有可核对的蛋池，请重新选择。",
                "所選編號在本服沒有可核對的蛋池，請重新選擇。","このサーバーで確認できない番号があります。選び直してください。")+"</p>";
        string out;
        if (!aims.empty()) {
            out+="<div class=atlas-path>"+say("任一目标","任一目標","いずれかの目標");
            for (auto pet:aims) out+=PetAnchor(pet);
            out+="</div>";
        }
        if (!f.plan.stock.empty()) out+=StockEstimate(farm,aims);
        if (!shell && aims.empty()) {
            if (!out.empty()) return out;
            return "<p>"+say("请先选择一个目标、一种蛋或填写库存。","請先選擇一個目標、一種蛋或填寫庫存。",
                "目標かタマゴを選ぶか、手持ちを入力してください。")+"</p>";
        }
        PercentList rows;
        if (shell && aims.empty()) {
            const auto& egg=farm.eggs.at(shell);
            const auto& rule=farm.rules.at(shell);
            out+="<h3>"+say("单种蛋","單種蛋","同じタマゴ")+" · "+EggLink(shell)+"</h3>"+
                "<nav class=atlas-links>"+MapLinks("egg",shell)+"</nav>"+EggParameters(shell,egg,rule);
            for (auto pet:available) {
                auto p=Chance(egg,rule,{pet});
                if (p>0) rows.emplace_back(p,pet);
            }
        } else if (!shell) out+="<h3>"+say("各类蛋分别试算","各類蛋分別試算","タマゴ別の試算")+"</h3>";
        if (!aims.empty()) for (auto& [id,rule]:farm.rules) {
            if (shell && id!=shell) continue;
            auto p=Chance(farm.eggs.at(id),rule,aims);
            if (p>0) rows.emplace_back(p,id);
        }
        if (rows.empty()) {
            return out+"<p>"+say("本服这类蛋未收录所选目标。","本服此類蛋未收錄所選目標。",
                "このタマゴの候補に目標が含まれていません。")+"</p>";
        }
        Descending(rows);
        out+="<p class=atlas-meta>"+to_string(rows.size())+(aims.empty()?say(" 种候选"," 種候選"," 種類の候補"):
            say(" 种原蛋"," 種原蛋"," 種類のタマゴ"))+" · "+say("按单枚机会从高到低","依單枚機會從高到低",
                "1個あたりの確率順")+"</p><ol class=hatch-results>";
        for (auto [p,id]:rows) out+=aims.empty()?HatchNumbers(shell,farm,{id},p,id):HatchNumbers(id,farm,aims,p);
        return out+"</ol>";
    }
    string HatchPlanner() const {
        const bool jp=f.region=="jp" || (f.region=="global" && lang==2);
        const auto& record=data.library.game[jp][library::Egg];
        auto report=TopicFilter(f,-5);
        const auto see=Choice(ToolAddress("eggrun"),WalkTitle()+" →",false)+Choice(AtlasUrl(f,"egg"),Label("egg")+" →",false)+Choice(Url(report,"view"),SourceName(report)+" →",false);
        string out="<section id=incubator><h2>"+say("孵化试算","孵化試算","孵化シミュレーター")+"</h2>";
        if (!record || !record->hatch || record->hatch->rules.empty() ||
            record->hatch->eggs.size()!=record->hatch->rules.size())
            return out+"<p>"+say("本服分池权重待核对。","本服分池權重待核對。","抽選の重みを確認中です。")+
                "</p><nav class=atlas-links>"+see+"</nav></section>";
        const auto& farm=*record->hatch;
        std::set<int> available;
        for (auto& [id,egg]:farm.eggs)
            for (auto& [pool,weights]:egg.groups) for (auto [pet,n]:weights) available.insert(pet);
        out+="<p class=atlas-meta>"+(jp?"JP "s:"CN "s)+Revision(jp)+" · "+to_string(farm.rules.size())+
            say(" 种原蛋"," 種原蛋"," 種類のタマゴ")+" · "+to_string(available.size())+say(" 种奇波"," 種奇波"," 種類のキボ")+"</p>";
        out+="<p>"+say("选奇波找合适的蛋，选蛋看全部候选。有库存可以单独算整批。",
            "選奇波找合適的蛋，選蛋看所有候選。可另外試算整批庫存。","キボからタマゴを探すか、タマゴから候補を確認できます。手持ちは別に計算します。")+"</p>";
        out+=HatchForm(farm,available,f.plan.values);
        if (f.plan.calculated) {
            auto saved=AtlasUrl(f,"tools",0,true);
            saved.replace(saved.rfind('#'),string::npos,"#estimate");
            out+="<section id=estimate><h3>"+say("试算结果","試算結果","試算結果")+
            "</h3><p class=atlas-meta>"+Choice(saved,say("这份方案的链接","此試算的連結","この試算のリンク")+"",false)+" · "+say("各次独立计算，未计入保底、词缀或其他加成。库存与单种试算分开列出。",
                "每次獨立計算，未計入保底、詞綴或其他加成。庫存與單種試算分開列出。",
                "独立試行を仮定し確定枠・特性・補正は除外。手持ちと種類別は別々に集計します。")+
            "</p>"+HatchResults(farm,available)+"</section>";
        } else {
            out+="<nav class=atlas-links>";
            for (int id:{40003007,20101001}) if (farm.rules.contains(id))
                out+=Choice(EggPlannerURL(id),Escape(PlaceTitle("egg",id))+" →",false);
            out+="</nav>";
        }
        out+="<details class=atlas-skill><summary>"+say("怎么算","怎麼算","計算方法")+
            "</summary><p>"+say("先看每个池被选中的机会，再乘目标的池内权重占比，各池结果相加。同个目标只算一次。多枚蛋先将未命中的机会连乘，再从 1 中减去。孵化时间按所有位置不间断工作计算。",
                "先看每個池被選中的機會，再乘目標的池內權重占比，各池結果相加。相同目標只計一次。把未命中的機會連乘，再從 1 中減去。孵化時間依所有位置連續工作計算。",
                "プール別の抽選確率に候補の重みの比率を掛け、合計します。重複する目標は1回だけ数えます。1から全て外す確率の積を引きます。時間は空きがない場合の目安です。")+
            "</p><p class=atlas-meta>"+Attribution("https://github.com/X-Zero-L/AzurPromiliaData","X-Zero-L")+" · "+
            Attribution("https://promilia.ennead.cc/eggs/guide","Ennead")+" · "+
            Attribution("https://www.hideoutgacha.com/games/azur-promilia/egg-planner","Hideout")+" · "+
            Attribution("https://hohzuki-tries.com/azurpromilia-kibo-eggs/","ほおずきラボ")+"</p></details>";
        return out+"<nav class=atlas-links>"+see+"</nav></section>";
    }
