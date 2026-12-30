    string VitalTitle() const { return say("六维试算与反查","六維試算與反查","ステータス試算・逆算"); }
    string VitalStat(int i) const {
        constexpr std::array<std::array<string_view,3>,7> terms{{
            {"生命","生命","HP"},{"攻击","攻擊","攻撃力"},{"防御","防禦","防御力"},
            {"破韧值","破韌值","ブレイク値"},{"暴击率","暴擊率","会心率"},
            {"超限强度","超限強度","EX強度"},{"暴击伤害","暴擊傷害","会心ダメージ"}
        }};
        return say(terms[i][0],terms[i][1],terms[i][2]);
    }
    static bool DexForm(const lab::Pet& p,vitals::Numbers& raw) { return vitals::DexForm(p,raw); }
    static bool DexTiers(const lab::Source& s,vitals::Scale& rates) { return vitals::DexTiers(s,rates); }
    bool VitalAvailable(int id) const {
        if (!data.matches || !data.matches->assessment) return false;
        if (data.matches->assessment->units.contains(id)) return true;
        auto* dex=PetData(false);
        vitals::Numbers raw{};
        vitals::Scale rates{};
        return dex && dex->pets.contains(id) && DexForm(dex->pets.at(id),raw) && DexTiers(*dex,rates);
    }
    string VitalJump(int id,int level=60,int grade=3) const {
        if (!VitalAvailable(id)) return {};
        auto& d=*data.matches->assessment;
        auto v=toolbox::Initial(toolbox::potential);
        v[0]=id;v[1]=v[2]=std::clamp(level,1,int(d.curve.size()));
        std::fill(v.begin()+10,v.begin()+16,grade);
        return Choice(DraftURL("iv",v,"iv"),VitalTitle(),false);
    }
    string VitalName(const vitals::Data& d,const lab::Source* dex,int id) const {
        auto name=PetTitle(id);
        if (!name.empty() && name[0]!='#') return name;
        if (dex && dex->pets.contains(id)) return dex->pets.at(id).name;
        return d.units.contains(id)?d.units.at(id).name:"#"+to_string(id);
    }
    string VitalAudit(const vitals::Data& d,const lab::Source* dex,const CombatFields& v) const {
        std::set<int> species;
        for (auto& [id,_]:d.units) species.insert(id);
        for (int i=0;i<3;++i) if (auto* site=data.matches->laboratories[i])
            for (auto& [id,_]:site->pets) species.insert(id);
        int both=0,only=0,different=0,verified=0,stored=0,old=0,pending=0;
        std::array<string,3> lists;
        for (auto id:species) {
            auto* panel=vitals::Reference(data.panels,id);
            auto compare=vitals::Compare(id,f.region,d,data.matches->laboratories,panel,CheckedBuild());
            if (!compare.jp && !compare.dex) continue;
            int group=-1;
            if (compare.different || compare.split) {++different;group=0;}
            else if (!compare.jp || !compare.dex) {++only;group=1;}
            else ++both;
            if (panel) {
                if (compare.current && (compare.matchA || compare.matchB)) {
                    ++verified;
                    if (panel!=data.panels.Find(id)) ++stored;
                } else {
                    if (!compare.current) ++old;
                    else ++pending;
                    if (group<0) group=2;
                }
            }
            if (group<0) continue;
            auto target=toolbox::Initial(toolbox::potential);
            target[0]=id;target[1]=v[1];target[2]=v[2];
            auto label=VitalName(d,dex,id);
            if (group==1) label+=compare.dex?" · PromiliaDex":" · アズプロ.com";
            lists[group]+=Choice(DraftURL("iv",target,"judge"),Escape(label),id==v[0]);
        }
        auto count=[](const string& text,int n){return text+" "+to_string(n);};
        auto title=say("版本核对","版本核對","データの照合")+" · "+
            count(say("模板一致","範本一致","一致"),both)+"　"+count(say("差异","差異","差異"),different)+"　"+
            count(say("单一来源","單一來源","単独掲載"),only);
        string out="<details class=\"atlas-skill iv-audit\"><summary>"+title+"</summary><p>"+
            count(say("国服基础值逐级吻合","國服基礎值逐級吻合","中国版の各レベルと一致"),verified)+" · "+
            count(say("其中使用核验存档","其中使用核驗存檔","うち確認済みの記録"),stored)+"　"+
            count(say("已有新版本","已有新版本","新版あり"),old)+"　"+count(say("基础值待核","基礎值待核","基礎値を確認中"),pending)+"</p>";
        out+="<p class=atlas-meta>"+say(
            "按奇波编号核对。同站多种语言只算一方。两站模板一致，仅代表基础值和档位系数相同。国服核验另按原站面板逐级比较。切换奇波保留等级并清空当前读数。",
            "按奇波編號核對。同站多種語言只算一方。兩站範本一致，僅代表基礎值和檔位係數相同。國服核驗另按原站面板逐級比較。切換奇波保留等級並清空目前讀數。",
            "キボの番号で比較し、同じサイトの翻訳は一つにまとめます。一致は基礎値とランク係数についての判定です。中国版の表示は別途全レベルで照合します。キボを変えるとレベルのみ残ります。")+"</p>";
        const string groups[]{say("资料有差异","資料有差異","差のある資料"),say("仅一站提供","僅一站提供","単独掲載"),
            say("面板待复核","面板待複核","再確認中")};
        for (int i=0;i<3;++i) if (!lists[i].empty())
            out+="<h4>"+groups[i]+"</h4><nav class=atlas-links>"+lists[i]+"</nav>";
        return out+"</details>";
    }
    string VitalEntry(const vitals::Data& d,const lab::Source* dex,const CombatFields& v,bool settled) const {
        ListByName opts,ranks;
        for (auto& [id,m]:d.units) opts.emplace_back(VitalName(d,dex,id)+" · "+to_string(id),id);
        if (dex) for (auto& [id,m]:dex->pets) {
            vitals::Numbers raw{};
            if (!d.units.contains(id) && DexForm(m,raw)) opts.emplace_back(TrialPet(m)+" · "+to_string(id),id);
        }
        std::sort(opts.begin(),opts.end());
        for (int i=0;i<vitals::Ranks;++i) ranks.emplace_back(vitals::grades[i],i+1);
        string base="<section id=iv class=pet-study><h2>"+VitalTitle()+"</h2><p>"+
            say("选奇波、等级和六项资质，即可比较两个等级的属性。想反查资质时，再填任意面板读数。仅计算奇波自身，先扣除伙伴、因子、图鉴和星魂等额外加成。",
                "選奇波、等級和六項資質，即可比較兩個等級的屬性。要反查資質時，再填任一面板讀數。僅計算奇波自身，先扣除夥伴、因子、圖鑑與星魂等額外加成。",
                "キボとレベル、6 項目のランクを選ぶと 2 つのレベルで比較できます。逆算する場合のみ現在値を入力します。キャラ、因子、図鑑、星魂などの補正を除いてください。")+
            "</p><form class=\"tool-form iv-form\" method=get action=\"/atlas#judge\">"+ToolInputs("iv");
        auto limit=to_string(d.curve.size());
        auto level=[&](int idx,const string& label){
            return "<label><span>"+label+"</span><input type=number inputmode=numeric name="+toolbox::potential[idx].key+
                " min=1 max="+limit+" required value="+to_string(v[idx])+"></label>";
        };
        base+="<div class=iv-pet>"+DraftSelect("pet",v[0],Label("kibo")+" · "+to_string(opts.size()),opts,{},false)+
            level(1,say("当前等级","目前等級","現在の Lv"))+level(2,say("试算等级","試算等級","比較先 Lv"))+"</div>";
        base+="<fieldset><legend>"+say("当前数值和目标档位","目前數值與目標檔位","現在の値と目標ランク")+"</legend><div class=iv-values>";
        for (int i=0;i<vitals::Trainable;++i) {
            auto spec=toolbox::potential[4+i];
            auto name=VitalStat(i);
            bool rate=i==vitals::Critical;
            base+="<div><label><span>"+name+(rate?" (%)":"")+"</span><input type=number name="+spec.key+
                (rate?" inputmode=decimal step=0.01 max=1000":" inputmode=numeric step=1 max=9999999")+
                " min=0 value=\""+toolbox::Display(spec,v[4+i])+"\" placeholder=\""+say("可留空","可留空","任意")+
                "\"></label>"+DraftSelect(toolbox::potential[10+i].key,v[10+i],name+say("资质","資質","ランク"),ranks,{},false)+"</div>";
        }
        base+="</div></fieldset><div class=iv-actions>";
        if (!settled) base+=DraftSelect("basis",v[3],say("参考来源","參考來源","参照元"),
            {{say("自动核对","自動核對","自動照合"),2},{"アズプロ.com",0},{"PromiliaDex",1}},{},false);
        else base+="<span>"+say("自动核对 · 已排除异常值","自動核對 · 已排除異常值","自動照合・外れ値を除外")+"</span>";
        base+="<button type=submit>"+
            say("计算六维","計算六維","試算する")+"</button></div></form>";
        auto clear=v;
        std::fill(clear.begin()+4,clear.begin()+10,-1);
        auto sample=toolbox::Initial(toolbox::potential);
        sample[4]=4496;sample[5]=152;sample[8]=1836;
        return base+"<nav class=atlas-links>"+Choice(DraftURL("iv",clear,"iv"),say("清空读数","清空讀數","入力をクリア"),false)+
            Choice(DraftURL("iv",sample,"judge"),say("试填示例","試填範例","入力例"),false)+
            Choice("#forecast",say("六维面板","六維面板","試算一覧"),false)+
            Choice("#chart",say("查九档数值","查九檔數值","早見表"),false)+"</nav>";
    }
    string VitalProfiles(const CombatFields& v,const vitals::Data& d,const vitals::Numbers& raw,
                         const vitals::Scale& rates) const {
        const auto& now=d.curve[v[1]-1];
        const auto& next=d.curve[v[2]-1];
        bool inputs=false;
        int exact=0,entered=0;
        string answers,charts,forecast;
        for (int i=0;i<vitals::Trainable;++i) {
            auto first=vitals::Values(raw,now,rates,i);
            auto target=vitals::Values(raw,next,rates,i);
            bool rate=i==vitals::Critical;
            auto display=[rate](int n) {return vitals::Print(n,rate);};
            auto code="iv-"+to_string(vitals::keys[i]);
            int actual=v[4+i],desired=v[10+i]-1;
            auto& goal=vitals::grades[desired];
            forecast+="<a href=\"#"+code+"\" class=iv-reading><span>"+VitalStat(i)+" <b>"+string(goal)+"</b></span><strong>"+
                display(first[desired])+(v[1]!=v[2]?" → "+display(target[desired]):""s)+"</strong><small>Lv. "+
                to_string(v[2])+" · "+string(vitals::grades[0])+"–"+string(vitals::grades[vitals::Ranks-1])+
                "　"+display(target.front())+" – "+display(target.back())+"</small></a>";
            vitals::Match match;
            if (actual>=0) {
                inputs=true;++entered;
                match=vitals::Nearest(first,actual);
                if (!match.distance) ++exact;
                string ranks,options;
                for (auto pos:match.ranks) {
                    if (!ranks.empty()) ranks+=" / ";
                    ranks+=vitals::grades[pos];
                    auto value=display(first[pos]);
                    if (options.empty()) options=value;
                    else if (options!=value) options+=" / "+value;
                }
                string note;
                if (match.distance) note=say("最接近","最接近","最も近い値")+" "+options+" · "+
                    say("相差 ","相差 ","差 ")+(rate?web::fixed::Figure(match.distance)+say(" 个百分点"," 個百分點"," ポイント"):display(match.distance));
                else note=match.ranks.size()==1?say("数值吻合","數值吻合","一致"):
                    say("取整后多档相同","取整後多檔相同","丸め後の値が一致");
                answers+="<a href=\"#"+code+"\" class=iv-reading><span>"+VitalStat(i)+" <b>"+display(actual)+
                    "</b></span><strong>"+ranks+"</strong><small>"+note+"</small></a>";
            }
            string points;
            for (int k=0;k<vitals::Ranks;++k) {
                bool found=std::find(match.ranks.begin(),match.ranks.end(),k)!=match.ranks.end();
                auto rank=string(vitals::grades[k]);
                points+="<li"+(found?" class=iv-at"s:""s)+"><span>"+rank+
                    (found?" ◆":"")+"</span><b>"+display(first[k])+"</b></li>";
            }
            charts+="<article id="+code+" class=iv-track><h4>"+VitalStat(i)+
                "</h4><ol>"+points+"</ol><p><span>Lv. "+to_string(v[2])+"　"+string(goal)+"</span><strong>"+
                display(target[desired])+"</strong></p></article>";
        }
        string title=say("读数吻合","讀數吻合","一致")+" "+to_string(exact)+" / "+to_string(entered);
        auto out=inputs?"<h4>"+title+"</h4><div class=iv-matches>"+answers+"</div>":""s;
        if (entered>exact) out+="<p class=atlas-meta>"+say(
            "有读数未吻合。请核对额外加成、等级和资料版本，最接近的档位仅供参考。",
            "有讀數未吻合。請核對額外加成、等級及資料版本，最接近的檔位僅供參考。",
            "一致しない値があります。補正・レベル・バージョンを確認してください。近いランクは参考値です。")+"</p>";
        out+="<h3 id=forecast>"+say("六维面板","六維面板","試算一覧")+" · Lv. "+to_string(v[1])+
            (v[1]!=v[2]?" → "+to_string(v[2]):""s)+"</h3><div class=\"iv-matches iv-forecast\">"+forecast+"</div>";
        out+="<h3 id=chart>Lv. "+to_string(v[1])+" · "+say("九档对照","九檔對照","理解度の早見表")+
            "</h3><p class=atlas-meta>"+(inputs?say("◆ 标出吻合或最接近的档位。","◆ 標出吻合或最接近的檔位。","◆ は一致または最も近い値です。"):""s)+
            say("每项末行是目标等级和档位的试算值。","每項末行為目標等級與檔位的試算值。","最終行は目標レベルとランクでの試算値です。")+
            "</p><div class=iv-tracks>"+charts+"</div><p class=atlas-meta>"+VitalStat(6)+" "+vitals::Print(raw[6],true)+" · "+
            say("固定值，不参与反查。","固定值，不參與反查。","固定値のため逆算の対象外です。")+"</p>";
        return out+"<nav class=atlas-links>"+Choice("#iv",say("修改试算","修改試算","条件を変更"),false)+"</nav>";
    }
#include "atlas_evidence_view.inc"
    string VitalDesk() const {
        auto* src=data.matches?data.matches->assessment:nullptr;
        if (!src) return "<section id=iv><h3>"+VitalTitle()+"</h3><p>"+
            say("等级曲线暂未载入。先查图鉴的基础属性。","等級曲線暫未載入。先查圖鑑的基礎屬性。","成長曲線を読み込み中です。図鑑の基礎値をご覧ください。")+
            "</p>"+Choice(ToolAddress("grow"),GrowTitle(),false)+"</section>";
        auto& d=*src;
        auto v=f.plan.mode=="iv"?f.plan.values:toolbox::Initial(toolbox::potential);
        auto* dex=PetData(false);
        int id=v[0];
        bool exists=atlas::Find(data.pets,id,f.region)!=nullptr;
        auto review=vitals::Compare(id,f.region,d,data.matches->laboratories,vitals::Reference(data.panels,id),CheckedBuild());
        bool jp=review.jp,other=review.dex,selected=review.UseOther(v[3]);
        const auto& alt=review.alt;
        const auto& extra=review.extra;
        auto name=VitalName(d,dex,id);
        if (review.choice.Consensus()) v[3]=2;
        auto out=VitalEntry(d,dex,v,review.choice.Consensus())+"<section id=judge><header class=pulse-lead>";
        if (exists) out+="<figure>"+Portrait(f,id,124,true)+"</figure>";
        out+="<div><h3>"+Escape(name)+"<small> · #"+to_string(id)+"</small></h3><nav class=atlas-links>";
        if (exists) out+=Choice(AtlasUrl(f,"kibo",id),Label("kibo")+say("图鉴","圖鑑","図鑑"),false);
        if (dex && dex->pets.contains(id)) {
            auto grow=toolbox::Initial(toolbox::growth);
            grow[0]=id;grow[2]=std::min(int(dex->levels.size()),v[2]);grow[1]=std::min(v[1],grow[2]);
            out+=Choice(DraftURL("grow",grow),GrowTitle(),false);
        }
        auto* eggs=PetData(true);
        if (eggs && eggs->pets.contains(id)) out+=Choice(PetStudyURL(id,true),BreedTitle(),false);
        if (exists) {
            auto wild=TopicFilter(f,3),hatch=TopicFilter(f,-5);
            wild.species=hatch.species=id;
            out+=Choice(Url(wild,"view"),say("野外实测","野外實測","フィールド集計"),false)+
                Choice(Url(hatch,"view"),say("孵化实测","孵化實測","孵化集計"),false);
        }
        if (id==500003 || id==500004 || id==500093 || id==500047)
            out+=Choice(ToolAddress("heal"),HealTitle(),false);
        out+="</nav></div></header>";
        if (!jp && !other) return out+"<p role=alert>"+say("这个编号没有可核对的六维模板。","這個編號沒有可核對的六維範本。","この番号の基礎値は未収録です。")+
            "</p>"+Choice(ToolAddress("iv"),VitalTitle(),false)+"</section></section>";
        if (v[1]>int(d.curve.size()) || v[2]>int(d.curve.size()))
            return out+"<p role=alert>Lv. 1–"+to_string(d.curve.size())+"</p></section></section>";
        auto& raw=selected?alt:d.units.at(id).base;
        auto& rates=selected?extra:d.rates;
        out+=VitalEvidence(v,d,review,selected);
        if (!jp || !other)
            out+="<p class=atlas-meta>"+say("仅此来源有完整模板。","僅此來源有完整範本。","完全な基礎値はこの参照元のみです。")+"</p>";
        else if (review.different && !review.choice.Consensus()) {
            auto second=v;second[3]=selected?0:1;
            out+="<p class=iv-conflict>"+say("两站的数值有差异，当前按所选来源计算。","兩站的數值有差異，目前依所選來源計算。","参照元で値が異なります。選んだ資料で計算しました。")+
                " "+Choice(DraftURL("iv",second,"judge"),(selected?"アズプロ.com":"PromiliaDex")+say(" 试算 →"," 試算 →"," で計算 →"),false)+"</p>";
            string rows;
            if (alt.back()!=d.units.at(id).base.back())
                rows+=LabRow({VitalStat(6),vitals::Print(d.units.at(id).base.back(),true),vitals::Print(alt.back(),true)},false);
            for (int i=0;i<vitals::Trainable;++i) {
                if (alt[i]==d.units.at(id).base[i] && d.rates[i]==extra[i]) continue;
                auto a=vitals::Values(d.units.at(id).base,d.curve[v[1]-1],d.rates,i);
                auto b=vitals::Values(alt,d.curve[v[1]-1],extra,i);
                int rank=v[10+i]-1;
                rows+=LabRow({VitalStat(i)+" · "+string(vitals::grades[rank]),vitals::Print(a[rank],i==vitals::Critical),vitals::Print(b[rank],i==vitals::Critical)},false);
            }
            out+=LabGrid(LabHead({"Lv. "+to_string(v[1]),"アズプロ.com","PromiliaDex"}),rows);
        } else if (!review.different) out+="<p class=atlas-meta>"+say("两站基础模板和九档系数一致。","兩站基礎範本與九檔係數一致。","両サイトの基礎値と 9 段階の係数は一致しています。")+"</p>";
        out+=VitalProfiles(v,d,raw,rates);
        out+=VitalAudit(d,dex,v);
        out+="<details class=atlas-skill><summary>"+say("计算方法与资料范围","計算方式與資料範圍","計算方法と対象範囲")+"</summary><p>"+
            say("暴击率按档位加算。其他五项用模板值乘成长曲线和档位系数，恰好在两整数正中时取偶数。总评级与对决属性另有口径。反查不改写日报。",
                "暴擊率按檔位加算。其他五項用範本值乘成長曲線和檔位係數，恰好在兩整數正中時取偶數。總評級與對決屬性另計。反查不會更改日報。",
                "会心率はランクごとに加算します。ほかの 5 項目は基礎値に成長曲線と係数を掛け、中間値は偶数へ丸めます。総合ランクとキボファイトは別計算です。日報は変更されません。")+"</p>"+
            "<p class=atlas-meta>アズプロ.com · "+to_string(d.units.size())+"　"+say("未提供模板","未提供範本","基礎値未収録")+" · "+to_string(d.pending.size())+"</p>";
        for (int pet:d.pending) {
            if (atlas::Find(data.pets,pet,f.region)) out+=PetAnchor(pet,false)+" ";
            else out+="#"+to_string(pet)+" ";
        }
        return out+"</details></section></section>";
    }
