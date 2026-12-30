    string GeneName(int id,const lab::DNA& gene) const {
        if (auto* row=Linked(library::Factor,id)) {
            auto name=TitleFor(library::Factor,id,*row);
            if (!name.empty()) return name;
        }
        return gene.name;
    }
    string TrialShell(int id,const lab::Egg& egg) const {
        if (auto* row=Linked(library::Egg,id)) {
            auto name=TitleFor(library::Egg,id,*row);
            if (!name.empty()) return name;
        }
        return egg.name;
    }
    string PetIndex(const lab::Source& d,const lab::Ids& pets) const {
        if (pets.empty()) return "—";
        string first,other;
        std::size_t shown=0;
        for (int id:pets) if (d.pets.contains(id)) {
            string name=TrialPet(d.pets.at(id));
            auto tile=Choice(PetStudyURL(id,true),Portrait(f,id,44,true)+"<span>"+Escape(name)+
                "<small>#"+to_string(id)+"</small></span>",false);
            (pets.size()>8 && ++shown>4?other:first)+=tile;
        }
        string out="<nav class=gene-pets>"+first+"</nav>";
        if (!other.empty()) out+="<details class=atlas-skill><summary>"+say("其余 ","其餘 ","ほか ")+
            to_string(pets.size()-4)+say(" 只"," 隻"," 体")+"</summary><nav class=gene-pets>"+other+"</nav></details>";
        return out;
    }
    string GeneIndex(const lab::Source& d,const lab::Ids& group,const CombatFields& v) const {
        string out;
        for (int id:group) {
            auto& gene=d.factors.at(id);
            if ((v[3] && gene.rarity!=v[3]) || (v[4] && gene.type!=v[4])) continue;
            auto dest=v;dest[2]=id;
            auto* row=Linked(library::Factor,id);
            auto image=row?Photo(IconPath(library::Factor,id,*row),32):""s;
            out+=Choice(DraftURL("breed",dest,"gene"),image+"<span>"+Escape(GeneName(id,gene))+
                " <small>"+to_string(gene.rarity)+"★</small></span>",id==v[2]);
        }
        if (group.empty()) return "—";
        return out.empty()?say("此筛选下没有匹配项","此篩選下沒有符合項目","該当なし"):
            "<nav class=\"atlas-links gene-index\">"+out+"</nav>";
    }
    string GeneSection(const lab::Source& d,const lab::Pet& p,const CombatFields& v) const {
        auto out="<h3>"+say("因子组合","因子組合","因子の組み合わせ")+"</h3><dl class=atlas-facts>"+
            Summary(say("天赋","天賦","天賦"),GeneIndex(d,p.innate,v))+
            Summary(say("特殊","特殊","特殊"),GeneIndex(d,p.extra,v))+
            Summary(say("资料推荐","資料推薦","資料の推奨"),GeneIndex(d,p.recommended,v))+"</dl>";
        string work,skills,drops;
        for (auto i:p.work) for (auto& name:d.work.at(i)) work+=(work.empty()?""s:" · "s)+Escape(name);
        for (auto& rec:p.home) skills+=(skills.empty()?""s:" · "s)+ReferenceName(d.home,rec[0])+
            " Lv."+to_string(rec[1])+"–"+to_string(rec[2]);
        for (auto& line:p.drops)
            drops+=LabRow({to_string(line[0]),to_string(line[1]),to_string(line[2]),to_string(line[3])});
        auto role=say("可派驻设施","可派駐設施","作業施設");
        string panel="<dl class=atlas-facts>"+Summary(say("体型","體型","サイズ"),Escape(p.size))+
            Summary(role,work)+Summary(Label("talent"),skills);
        if (p.colors || !p.star.empty()) panel+=Summary(say("星彩配色","星彩配色","星彩カラー"),
            Escape(p.star)+" · "+to_string(p.colors));
        panel+="</dl>";
        if (!drops.empty()) panel+=LabGrid(LabHead({say("稀有度","稀有度","レア度"),"Mod",
            say("相对权重","相對權重","相対ウェイト"),say("池编号","池編號","プール ID")}),drops);
        auto wild=TopicFilter(f,3);wild.species=p.id;
        panel+="<p class=atlas-meta>"+say("这里只列图鉴范围。日报另记获取时实际读到的天赋与工种。","這裡只列圖鑑範圍。日報另記取得時實際讀到的天賦與工種。",
            "図鑑上の範囲です。入手時の実測値は日報へ。")+"</p>"+LaborRoutes(wild);
        return out+DisclosurePanel(say("家园天赋、设施与因子掉落","家園天賦、設施與因子掉落","ホーム才能・施設・因子ドロップ"),panel);
    }
    string GeneMatches(const lab::Source& d,const CombatFields& v) const {
        auto id=v[2];
        auto& dna=d.factors.at(id);
        auto names=[&](auto& index){return index.contains(id)?PetIndex(d,index.at(id)):"—"s;};
        string out="<section id=gene><h3>"+Escape(GeneName(id,dna))+" · "+to_string(dna.rarity)+"★</h3><p class=atlas-meta>#"+
            to_string(id)+" · "+ReferenceName(d.dnaType,dna.type)+(dna.kind==1?say(" · 天赋"," · 天賦"," · 天賦"):
            say(" · 通用"," · 通用"," · 汎用"))+(dna.element?" · "+ReferenceName(d.element,dna.element):""s)+
            " · "+say("评分","評分","スコア")+" "+to_string(dna.score)+"</p>";
        string values,fruit;
        for (auto& [name,value]:dna.stats) values+=(values.empty()?""s:" · "s)+Escape(name)+" "+
            (value.second?RateNumber(value.first/100.)+"%":to_string(value.first));
        for (auto& name:dna.fruit) fruit+=(fruit.empty()?""s:" · "s)+Escape(name);
        auto change=[&](int code) {
            auto next=v;next[2]=code;
            return Choice(DraftURL("breed",next,"gene"),Escape(GeneName(code,d.factors.at(code))),false);
        };
        string chain;
        for (auto& [key,prev]:d.factors) if (prev.upgrade==id) chain+=change(key)+" → ";
        if (dna.upgrade || !chain.empty()) chain+=Escape(GeneName(id,dna));
        if (dna.upgrade) chain+=" → "+change(dna.upgrade);
        out+="<dl class=atlas-facts>"+Summary(say("属性","屬性","ステータス"),values)+
            Summary(say("对应果实","對應果實","対応する実"),fruit)+Summary(say("进阶","進階","上位因子"),chain)+
            Summary(say("天赋因子","天賦因子","天賦キボ"),names(d.inheritable))+
            Summary(say("特殊因子","特殊因子","特殊因子のキボ"),names(d.special))+
            Summary(say("推荐给","推薦給","推奨キボ"),names(d.suggested))+"</dl>";
        if (Linked(library::Factor,id)) out+="<nav class=atlas-links>"+Choice(AtlasUrl(f,"factor",id),
            say("因子效果与获取","因子效果與取得","効果と入手方法")+" →",false)+"</nav>";
        return out+"</section>";
    }
    string GeneChain(const lab::Source& d,const CombatFields& v,const ListByName& genes) const {
        string rows,bases;
        lab::Ids selected;
        std::set<int> chosen;
        for (int id:{v[2],v[5],v[6]}) if (id && d.factors.contains(id) && chosen.insert(id).second)
            selected.push_back(d.factors.at(id).type);
        int hits=0;
        for (auto& [pattern,effects]:d.chains) {
            string needs,bonus;
            if (std::all_of(pattern.begin(),pattern.end(),[&](int n){return n==pattern.front();}))
                needs=ReferenceName(d.dnaType,pattern.front())+" × "+to_string(pattern.size());
            else for (int n:pattern) needs+=(needs.empty()?""s:" + "s)+ReferenceName(d.dnaType,n);
            for (auto& t:effects) bonus+=(bonus.empty()?""s:" · "s)+Escape(t);
            bool match=lab::MatchesChain(selected,pattern);
            hits+=match;
            rows+=LabRow({to_string(pattern.size()),needs,bonus,match?"✓":"—"},match);
        }
        for (auto& b:d.inherit)
            bases+=LabRow({Escape(b.stat),Escape(b.channel),Escape(b.destination),to_string(b.adjustment)});
        string out="<section id=chain><h3>"+say("连锁对照","連鎖對照","チェイン照合")+" · "+to_string(hits)+
            " / "+to_string(d.chains.size())+"</h3>";
        if (v[2]) {
            out+="<form class=\"tool-form pulse-form\" method=get action=\"/atlas#chain\">"+ToolInputs("breed");
            for (int i:{0,1,2,3,4,7}) if (v[i]!=toolbox::breed[i].initial || i==0)
                out+=Hidden(toolbox::breed[i].key,to_string(v[i]));
            out+="<fieldset><legend>"+Escape(GeneName(v[2],d.factors.at(v[2])))+"</legend><div>"+
                DraftSelect("extra1",v[5],Label("factor")+" 2",genes)+DraftSelect("extra2",v[6],Label("factor")+" 3",genes)+
                "</div></fieldset><div><button type=submit>"+say("对照连锁","對照連鎖","チェインを照合")+"</button></div></form>";
        }
        return out+"<p class=atlas-meta>"+say("只对照不同因子的类型。未公布连锁加成值和遗传概率。","只對照不同因子的類型。未公布連鎖加成值和遺傳機率。",
            "異なる因子の種類だけを照合します。ボーナス値と遺伝率は未公表です。")+"</p>"+
            LabGrid(LabHead({say("数量","數量","数"),say("组合","組合","組み合わせ"),say("提升","提升","上昇"),
                say("匹配","符合","一致")}),rows)+DisclosurePanel(say("属性遗传对应","屬性遺傳對應","ステータス継承"),
                LabGrid(LabHead({say("属性","屬性","能力"),say("类别","類別","種別"),Label("kibo"),say("修正值","修正值","補正値")}),bases))+"</section>";
    }
    string TrialEggFacts(const lab::Source& d,int level) const {
        string affixes,worlds,scales,appearance,pools;
        for (auto& a:d.affixes) affixes+=LabRow({Escape(a.label),Escape(a.amount),to_string(a.type)});
        for (auto& world:d.worlds) if (!level || (level>=world.low && level<=world.high))
            worlds+=LabRow({Escape(world.label),to_string(world.low)+"–"+to_string(world.high),to_string(world.tier),Format(world.size)});
        for (auto& [name,scale]:d.sizes) scales+=(scales.empty()?""s:" · "s)+Escape(name)+" "+to_string(scale)+"%";
        for (auto& s:d.appearance) appearance+=(appearance.empty()?""s:" · "s)+Escape(s);
        for (auto& [id,row]:d.pools)
            pools+=LabRow({"#"+to_string(id),Format(row[0]),Format(row[1]),Format(row[2]),Format(row[3])});
        auto detail=LabGrid(LabHead({say("原蛋词条","原蛋詞條","タマゴ特性"),say("资料标注","資料標註","記載値"),
            say("类型","類型","種類")}),affixes)+"<dl class=atlas-facts>"+Summary(say("体型比例","體型比例","大きさ"),scales)+
            Summary(say("外观描述","外觀描述","外見"),appearance)+"</dl>";
        auto title=say("世界难度与因子池","世界難度與因子池","ワールド難易度と因子プール");
        string compare=worlds.empty()?"<p>"+say("所选等级没有对应范围。","所選等級沒有對應範圍。","対象レベルの資料はありません。")+"</p>":
            LabGrid(LabHead({say("难度","難度","難易度"),"Lv.",say("池阶","池階","ティア"),say("条目","項目","件数")}),worlds);
        return DisclosurePanel(say("蛋的词条、体型与外观","蛋的詞條、體型與外觀","タマゴ特性・サイズ・外見"),detail)+
            DisclosurePanel(title,compare+LabGrid(LabHead({say("池编号","池編號","プール"),say("天赋","天賦","天賦"),
                say("通用","通用","汎用"),say("有权重","有權重","有効"),say("权重为零","權重為零","重み 0")}),pools),level>0);
    }
    string TrialEggRule(const lab::Source& d,int id,int pet) const {
        auto& e=d.eggs.at(id);
        auto& rule=d.rules.at(e.rule);
        string out="<section id=shell><h3>"+Escape(TrialShell(id,e))+"</h3><p class=atlas-meta>#"+to_string(id)+" · "+
            HatchTime(e.time)+" · "+say("孵化规则","孵化規則","孵化ルール")+" #"+to_string(e.rule)+" · "+
            say("因子池","因子池","因子プール")+" #"+to_string(rule.pool)+"</p>";
        bool match=std::find(e.pets.begin(),e.pets.end(),pet)!=e.pets.end();
        if (pet && !match && !e.pets.empty()) out+="<p class=rate-aside>"+say("这颗蛋的候选里没有所选奇波。下方只对照蛋的资料。",
            "這顆蛋的候選裡沒有所選奇波。下方只對照蛋的資料。","候補に選択したキボが含まれていません。以下はタマゴ単独の情報です。")+"</p>";
        out+="<dl class=atlas-facts>"+Summary(say("列出候选","列出候選","孵化候補"),
            e.pets.empty()?say("本来源未列候选，可查其他图鉴与本服孵化记录。","本來源未列候選，可查其他圖鑑與本服孵化紀錄。",
                "この出典には候補の記載がありません。図鑑や孵化集計もご確認ください。"):PetIndex(d,e.pets));
        if (!e.aura.empty()) out+=Summary(say("气息","氣息","気配"),PetIndex(d,e.aura));
        auto range=[](const lab::Ids& v){return to_string(v.front())+"–"+to_string(v.back());};
        out+=Summary(say("天赋总值","天賦總值","合計値"),range(rule.talent))+
             Summary(say("单项区间","單項區間","各項目の範囲"),range(rule.span))+"</dl>";
        auto hatch=TopicFilter(f,-5);hatch.egg=id;
        out+="<nav class=atlas-links>";
        if (Linked(library::Egg,id)) out+=Choice(AtlasUrl(f,"egg",id),say("原蛋图鉴","原蛋圖鑑","タマゴ図鑑"),false);
        out+=Choice(EggPlannerURL(id,match?pet:0),say("孵化试算","孵化試算","孵化の試算"),false)+
             Choice(Url(hatch,"view"),say("本服实测","本服實測","孵化集計"),false)+"</nav>";
        auto show=[&](const string& name,const lab::Pairs& terms) {
            std::int64_t sum=0;
            string values;
            for (auto [key,weight]:terms) sum+=weight;
            for (auto [key,weight]:terms) {
                if (!values.empty()) values+=" · ";
                values+="#"+to_string(key)+"　<b>"+Format(weight)+"</b> / "+Format(sum);
            }
            return Summary(name,values);
        };
        auto& odds=d.rates.at(e.prob);
        static constexpr std::array labels{"SSR","SR","R5","R4","R3","R2","R1","非 UP SSR","非 UP SR"};
        string raw;
        for (std::size_t i=0;i<odds.size();++i) raw+=(raw.empty()?""s:" · "s)+labels[i]+" "+to_string(odds[i]);
        string facts="<dl class=atlas-facts>"+Summary(say("稀有度原值","稀有度原值","レア度の記載値"),raw)+
            show(say("变体","變體","変種"),e.variant)+show(say("词条","詞條","特性"),e.affix)+
            show(say("词条数","詞條數","特性数"),e.count)+show(say("天赋品质","天賦品質","天賦ランク"),rule.odds[0])+
            show(say("因子数量","因子數量","因子数"),rule.odds[1])+show(say("因子品质","因子品質","因子ランク"),rule.odds[2])+
            show(say("特殊因子","特殊因子","特殊因子"),rule.odds[3])+show(say("状态组","狀態組","状態グループ"),rule.odds[4])+
            Summary(say("突变参数","突變參數","変異パラメータ"),to_string(rule.mutation))+"</dl>";
        return out+DisclosurePanel(say("按组查看相对权重","按組查看相對權重","グループ別相対ウェイト"),
            "<p class=atlas-meta>"+say("每组分别列出编号、权重与组内总和。保留零权重。","每組分別列出編號、權重與組內總和。保留零權重。",
                "番号、ウェイトとグループ内の合計を示します。重み 0 の項目も掲載しています。")+"</p>"+facts)+"</section>";
    }
    string BreedingDesk() const {
        auto* source=PetData(true);
        if (!source) return MissingPetData();
        auto& d=*source;
        auto v=f.plan.mode=="breed"?f.plan.values:toolbox::Initial(toolbox::breed);
        ListByName eggs,genes,families,rarities;
        std::set<int> seen;
        for (auto& [id,egg]:d.eggs) eggs.emplace_back(TrialShell(id,egg)+" · "+to_string(id),id);
        for (auto& [id,g]:d.factors) {
            genes.emplace_back(GeneName(id,g)+" · "+to_string(id),id);
            seen.insert(g.rarity);
        }
        for (auto& [id,name]:d.dnaType) families.emplace_back(name,id);
        for (int n:seen) rarities.emplace_back(to_string(n)+"★",n);
        std::sort(genes.begin(),genes.end());
        std::sort(eggs.begin(),eggs.end());
        auto all=say("全部","全部","すべて");
        string out="<section id=breed class=\"tool-budget pet-study\"><h2>"+BreedTitle()+"</h2>"+PetByline(d)+
            "<form class=\"tool-form pulse-form\" method=get action=\"/atlas#estimate\">"+ToolInputs("breed")+
            "<fieldset><legend>"+say("按奇波、原蛋或因子查询","按奇波、原蛋或因子查詢","キボ・タマゴ・因子から検索")+"</legend><div>"+
            DraftSelect("pet",v[0],Label("kibo"),TrialPets(d),say("只查蛋或因子","只查蛋或因子","タマゴ・因子のみ"))+
            DraftSelect("shell",v[1],Label("egg"),eggs,say("跟随所选奇波","隨所選奇波","キボに合わせる"))+
            DraftSelect("gene",v[2],say("因子反查","因子反查","因子の逆引き"),genes)+
            DraftSelect("star",v[3],say("因子品级","因子品級","因子のレア度"),rarities,all)+
            DraftSelect("family",v[4],say("因子类型","因子類型","因子タイプ"),families,all)+
            ToolField(v,7,say("世界等级 · 0 查全部","世界等級 · 0 查全部","ワールド Lv. · 0 ですべて"),toolbox::breed)+
            "</div></fieldset><div><button type=submit>"+say("查看繁育资料","查看繁育資料","調べる")+"</button>"+
            Choice(ToolAddress("breed"),say("重置","重設","リセット"),false)+"</div></form><div id=estimate>";
        if ((v[0] && !d.pets.contains(v[0])) || (v[1] && !d.eggs.contains(v[1])) ||
            (v[2] && !d.factors.contains(v[2])) || (v[3] && !seen.contains(v[3])) || (v[4] && !d.dnaType.contains(v[4])) ||
            (v[5] && !d.factors.contains(v[5])) || (v[6] && !d.factors.contains(v[6])))
            return out+MissingPetData()+"</div></section>";
        int shell=v[1];
        out+="<nav class=\"atlas-links trial-jump\">";
        if (v[2]) out+=Choice("#gene",Escape(GeneName(v[2],d.factors.at(v[2]))),false);
        if (shell || (v[0] && !d.pets.at(v[0]).eggs.empty())) out+=Choice("#shell",Label("egg"),false);
        out+=Choice("#chain",say("连锁对照","連鎖對照","チェイン照合"),false)+
             Choice("#catalog",say("因子目录","因子目錄","因子一覧"),false)+"</nav>";
        if (v[0]) {
            auto& pet=d.pets.at(v[0]);
            out+=TrialSpecies(pet,true)+GeneSection(d,pet,v);
            string links;
            for (auto id:pet.eggs) {
                auto next=v;next[1]=id;
                if (!shell) shell=id;
                links+=Choice(DraftURL("breed",next,"shell"),Escape(TrialShell(id,d.eggs.at(id))),id==shell);
            }
            if (!links.empty()) out+="<nav class=atlas-links>"+links+"</nav>";
            else out+="<p class=atlas-meta>"+say("本来源未列这种奇波的专属蛋。","本來源未列這種奇波的專屬蛋。","この出典には専用タマゴの記載がありません。")+
                " "+Choice(EggPlannerURL(0,pet.id),say("比较候选池","比較候選池","候補を比較"),false)+"</p>";
        }
        if (v[2]) out+=GeneMatches(d,v);
        if (shell) out+=TrialEggRule(d,shell,v[0]);
        out+=GeneChain(d,v,genes)+TrialEggFacts(d,v[7]);
        lab::Ids catalog;
        for (auto& [id,g]:d.factors)
            if ((!v[3] || g.rarity==v[3]) && (!v[4] || g.type==v[4])) catalog.push_back(id);
        int pages=std::max(1,(int(catalog.size())+17)/18);
        int page=std::min(pages,v[8]);
        int first=18*(page-1);
        lab::Ids visible(catalog.begin()+first,catalog.begin()+std::min(first+18,int(catalog.size())));
        string pager;
        if (pages>1) {
            for (int i=1;i<=pages;++i) {
                auto next=v;next[8]=i;
                pager+=Choice(DraftURL("breed",next,"catalog"),to_string(i),i==page);
            }
            pager="<nav class=atlas-pages>"+pager+"</nav>";
        }
        out+="<div id=catalog>"+DisclosurePanel(say("因子目录","因子目錄","因子一覧")+" · "+to_string(catalog.size())+" / "+to_string(d.factors.size()),
            GeneIndex(d,visible,v)+pager,true)+"</div>";
        return out+"</div></section>";
    }
