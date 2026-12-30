    string CatchName() const { return say("捕获试算","捕獲試算","捕獲の試算"); }
    string RatesName() const { return say("概率手册","機率手冊","確率早見表"); }
    string RatesTopic(int i) const {
        auto t=odds::topics[i];
        return say(t.zh,t.tw,t.ja);
    }
    const readings::Edition* RatesEdition(int i) const {
        return data.matches && i>=0 && i<int(std::size(odds::topics)) ? data.matches->releases[i] : nullptr;
    }
    const odds::Book* CaptureBook() const {
        auto* e=RatesEdition(0);
        return e && e->release->catchRates ? &*e->release->catchRates : nullptr;
    }
    string RatesURL(int section,int sheet=0,string_view word={},int page=1,int score=30) const {
        auto dest=f;
        dest.entry=dest.atlasPick=0;dest.page=page;dest.reference.clear();dest.collection.clear();dest.q=word;
        dest.book="tools";dest.plan={};dest.plan.mode="rates";dest.plan.calculated=true;
        dest.plan.values={section,sheet,score};
        auto link=AtlasUrl(dest,"tools",0,true);
        link.replace(link.rfind('#'),string::npos,page==1 && word.empty()?"#notice":"#rates");
        return link;
    }
    string CatchURL(int code=126,int card=9) const {
        auto v=toolbox::Initial(toolbox::capture);
        v[0]=code;v[1]=card;
        return DraftURL("catch",v,"capture");
    }
    string RatesCredit(int i) const {
        auto* e=RatesEdition(i);
        auto prefix=say("韩服公示","韓服公示","韓国版公表値");
        if (!e) return "<p class=atlas-meta>"+prefix+" · "+say("暂未取得本期数值。","暫未取得本期數值。","データ未取得")+"</p>";
        return "<p class=atlas-meta>"+Credit(prefix+" · "+DayLabel(e->pages.front().day)+" · Nexon / "+
            say("星原档案室","星原檔案室","星原档案室"))+" "+say(
            "仅供跨服参考。本站玩家样本另计。","僅供跨服參考。本站玩家樣本另計。","選択中のサーバーの実測集計とは別の参考値です。")+"</p>";
    }
    static string RateNumber(double value,int places=4) {
        auto n=Decimal(value,places);
        if (places>0) {
            while (n.ends_with('0')) n.pop_back();
            if (n.ends_with('.')) n.pop_back();
        }
        return n;
    }
    static string RatePct(double p) {
        if (p>0 && p<.000001) return "&lt;0.0001%";
        if (p<1 && p>.999999) return "&gt;99.9999%";
        return RateNumber(std::clamp(p,0.,1.)*100)+"%";
    }
    static string KCode(int code) {
        return (code<10?"K00"s:code<100?"K0"s:"K"s)+to_string(code);
    }
    string CatchKind(const odds::Target& t) const {
        if (t.variant=="普通") return say("普通","普通","通常");
        if (t.variant=="精英") return say("精英","精英","エリート");
        if (t.variant=="幻兽") return say("幻兽","幻獸","幻獣");
        if (t.variant=="首领奇波（两阶段血条）") return say("首领 · 两阶段","首領 · 兩階段","ボス・2 段階");
        if (t.variant=="首领奇波（血条不分段）") return say("首领 · 单阶段","首領 · 單階段","ボス・1 段階");
        return say("首领","首領","ボス");
    }
    string RateLabel(const readings::Object* obj,string_view word) const {
        if (!obj) return Ink(word);
        if (lang==1 && obj->name[1].empty()) return Ink(obj->Name(0));
        return string(obj->Name(lang));
    }
    string CatchPet(const odds::Target& t) const {
        auto* o=readings::RateObject(*data.matches,"kibo",t.name);
        return RateLabel(o,t.name)+" · "+CatchKind(t);
    }
    string CatchCard(const odds::Book& b,int i) const {
        auto name=LifeName({life::Card,odds::cardIds[i]});
        return name.empty() || name.starts_with('#')?Ink(b.cards[i].name):name;
    }
    string CatchLinks(const odds::Target& t,int card) const {
        auto* obj=readings::RateObject(*data.matches,"kibo",t.name);
        auto report=TopicFilter(f,3);
        string out;
        if (obj && !LocalTarget(*obj).empty()) {
            report.species=obj->id;
            out+=Choice(LocalTarget(*obj),Label("kibo")+" →",false)+MapLinks("kibo",obj->id)+
                Choice(EggPlannerURL(0,obj->id),say("查孵化","查孵化","孵化を調べる"),false);
        } else out+=Choice(SearchFor("kibo",t.name),Label("kibo")+" →",false);
        if (LifeBook() && LifeBook()->Find({life::Card,card})) out+=LifeLink({life::Card,card});
        out+=Choice(Url(report,"view"),say("野外日报","野外日報","フィールド日報"),false)+
            Choice(RatesURL(0,8,t.name),say("捕获参数","捕獲參數","捕獲パラメータ"),false);
        return "<nav class=atlas-links>"+out+"</nav>";
    }
    string CatchResults(const odds::Book& book,const odds::Target& target,const toolbox::Values& v) const {
        int slot=odds::CardSlot(v[1]),n=v[10],last=std::min(999,n+v[12]-1);
        odds::Conditions cond{slot,v[2],v[3],v[4],v[5],v[6],v[7]*100,v[8],v[9]};
        auto p=odds::Calculate(book,target,cond);
        auto* obj=readings::RateObject(*data.matches,"kibo",target.name);
        auto art=obj && !LocalTarget(*obj).empty()?Portrait(f,obj->id,100,true):""s;
        string out="<section id=estimate class=catch-result><header>"+art+"<div><h3>"+Escape(CatchPet(target))+
            "</h3><p>"+Escape(CatchCard(book,slot))+" · Lv."+to_string(v[6])+" · HP "+to_string(v[7])+"%</p></div></header>";
        if (p.state==odds::Estimate::Unknown) out+="<p>"+say(
            "这名首领缺少剩余血量上限，暂不能判断能否出卡。",
            "這名首領缺少剩餘血量上限，暫不能判斷能否出卡。",
            "このボスは残り HP の上限が不明で、カードを使えるか判定できません。")+"</p>";
        else if (p.state==odds::Estimate::Blocked) {
            auto threshold=to_string(target.ceiling)+"%";
            auto next=v;next[7]=target.ceiling;
            out+="<p>"+say("剩余血量高于 ","剩餘血量高於 ","残り HP が ")+threshold+
                say("，还不能出卡。","，還不能出卡。"," を超えるため、カードは使えません。")+"</p><nav class=atlas-links>"+
                Choice(DraftURL("catch",next),say("按上限试算","按上限試算","上限で計算")+" · "+threshold,false)+"</nav>";
        } else if (p.state==odds::Estimate::Ready) {
            double miss=0;
            int reach=0;
            for (int j=n;j<=999;++j) {
                double one=p.At(j);
                if (one<1) miss+=std::log1p(-one);
                if (one>=1 || -std::expm1(miss)+1e-13>=v[11]/100.) {
                    reach=j-n+1;break;
                }
            }
            out+="<dl class=rate-readout>"+
                Summary(say("第 ","第 ","")+to_string(n)+say(" 投成功"," 投成功"," 投目の成功率"),RatePct(p.At(n)))+
                Summary(say("接下来 ","接下來 ","次の ")+to_string(last-n+1)+say(" 投内至少一次"," 投內至少一次"," 投で 1 回以上"),
                    RatePct(p.Across(n,last)))+
                Summary(say("从现在到 ","從現在到 ","ここから ")+to_string(v[11])+"%",
                    reach?to_string(reach)+say(" 投"," 投"," 投"):say("范围内未达","範圍內未達","範囲内で未達"))+"</dl>";
            if (!p.bondFactor) out+="<p>"+say("连结力与目标等级差过大。","連結力與目標等級差過大。","連結力と相手のレベル差が大きすぎます。")+"</p>";
            if (last-n+1<v[12] || !reach) out+="<p class=atlas-meta>"+say("最多算到第 999 投。","最多算到第 999 投。","999 投目までの試算です。")+"</p>";
            out+="<p class=atlas-meta>"+say("按此前同档投卡均失败、之后条件不变估算。累计达到目标概率也可能落空。",
                "按此前同檔投卡均失敗、之後條件不變估算。累計達到目標機率也可能落空。",
                "同ランクは前回まですべて失敗し、条件が変わらない場合の目安です。成功は保証されません。")+"</p>";
            auto rule=p.rule.enabled?say("前 ","前 ","最初の ")+to_string(p.rule.free)+
                say(" 投不变，之后每次 ×"," 投不變，之後每次 ×"," 投の後は毎回 ×")+RateNumber(p.rule.multiplier):
                say("此组合无修正","此組合無修正","この組み合わせは補正なし");
            out+="<details class=atlas-skill><summary>"+say("逐投概率与计算依据","逐投機率與計算依據","各投の成功率と根拠")+"</summary>"+
                "<dl class=atlas-facts>"+Summary(say("卡能力","卡能力","カード能力"),to_string(p.power))+
                Summary(say("目标难度","目標難度","対象の難易度"),to_string(p.challenge))+
                Summary(say("捕获系数","捕獲係數","捕獲係数"),RateNumber(target.factor/10000.))+
                Summary(say("连结倍率","連結倍率","連結倍率"),RateNumber(p.bondFactor))+
                Summary(say("连续失败","連續失敗","失敗補正"),rule)+
                Summary(say("首投","首投","初回"),RatePct(p.first))+
                Summary(say("首投至本投累计","首投至本投累計","初回からの累計"),RatePct(p.Across(1,n)))+"</dl>";
            out+="<ol class=catch-steps start="+to_string(n)+">";
            for (int j=n;j<=std::min(last,n+11);++j) out+="<li><b>"+RatePct(p.At(j))+"</b><small>"+
                say("累计","累計","累計")+" "+RatePct(p.Across(n,j))+"</small></li>";
            out+="</ol><nav class=atlas-links>"+Choice(RatesURL(0,6,book.cards[slot].name),say("地区加成","地區加成","地域補正"),false)+
                Choice(RatesURL(0,7,book.cards[slot].name),say("失败修正","失敗修正","失敗補正"),false)+"</nav></details>";
            out+="<details class=atlas-skill><summary>"+say("换卡比较首投","換卡比較首投","カード別の初回成功率")+
                "</summary><div class=rate-cards>";
            for (int i=0;i<9;++i) {
                auto next=v;next[1]=odds::cardIds[i];next[10]=1;
                cond.card=i;
                auto alt=odds::Calculate(book,target,cond);
                out+=Choice(DraftURL("catch",next),Escape(CatchCard(book,i))+" <b>"+RatePct(alt.first)+"</b>",i==slot);
            }
            out+="</div></details>";
        }
        if (auto it=book.colors.find(target.name);it!=book.colors.end()) {
            int group=it->second;
            out+="<p class=rate-aside>"+Choice(RatesURL(0,group+2),say("另用幻彩卡","另用幻彩卡","幻彩カード使用時のみ"),false)+
                " · "+say("异色 ","異色 ","色違い ")+RatePct(book.awards[group][0]/100.)+" · "+
                say("星彩 ","星彩 ","星彩 ")+RatePct(book.awards[group][1]/100.)+" "+
                say("（捕获成功后）","（捕獲成功後）","（捕獲成功後）")+"</p>";
        }
        return out+CatchLinks(target,v[1])+"</section>";
    }
    string CatchPlanner() const {
        auto book=CaptureBook();
        string out="<section id=capture class=tool-budget><h2>"+CatchName()+"</h2>"+RatesCredit(0)+
            "<nav class=atlas-links>"+Choice(VerifyURL(1),VerifyTitle(1),false)+"</nav>";
        if (!book) return out+"</section>";
        auto v=f.plan.values;
        auto* target=odds::FindTarget(*book,v[0]);
        ListByName pets,cards;
        for (auto& [code,t]:book->targets) {
            auto label=CatchPet(t);
            string numbers;
            for (int id:t.numbers) numbers+=(numbers.empty()?""s:" / "s)+KCode(id);
            pets.emplace_back(label+" · "+numbers,code);
        }
        std::sort(pets.begin(),pets.end());
        if (target) v[0]=target->numbers.front();
        for (int i=0;i<9;++i) cards.emplace_back(CatchCard(*book,i)+" · "+to_string(book->cards[i].power),odds::cardIds[i]);
        auto field=[&](int index,const string& text) {return ToolField(v,index,text,toolbox::capture);};
        out+="<form class=\"tool-form catch-form\" method=get action=\"/atlas#estimate\">"+ToolInputs("catch")+
            "<fieldset><legend>"+say("这次遇见","這次遇見","今回の遭遇")+"</legend><div>"+
            DraftSelect("kcode",v[0],Label("kibo"),pets,{},false)+
            DraftSelect("card",v[1],say("星结卡 · 基础能力","星結卡 · 基礎能力","カード・基本能力"),cards,{},false)+
            field(6,say("目标等级","目標等級","相手のレベル"))+field(7,say("剩余血量 %","剩餘血量 %","残り HP %"))+
            field(8,say("连结力","連結力","連結力"))+field(9,say("图志等级","圖誌等級","図鑑レベル"))+
            "</div></fieldset><fieldset><legend>"+say("地区与加成","地區與加成","地域と補正")+"</legend><div>"+
            DraftSelect("zone",v[2],say("地区","地區","地域"),{{Ink("新芽山谷"),0},{Ink("弗利斯"),1}},{},false)+
            field(3,say("当前世界等级","目前世界等級","現在の世界レベル"))+
            field(4,say("探索等级","探索等級","探索レベル"))+
            DraftSelect("meal",v[5],say("幸运甜糕","幸運甜糕","料理効果"),{{"+5",1}},say("未使用","未使用","なし"))+
            "</div></fieldset><fieldset><legend>"+say("同一场战斗 · 同一只奇波","同一場戰鬥 · 同一隻奇波","同じ戦闘・同じ個体")+
            "</legend><div>"+field(10,say("同档第几投","同檔第幾投","同ランクの何投目"))+
            field(12,say("含本投还剩几张","含本投還剩幾張","今回を含む残り枚数"))+
            field(11,say("目标概率 %","目標機率 %","目標確率 %"))+"</div></fieldset>"+
            "<p class=atlas-meta>"+say("换档分别记投数。捕获成功或战斗结束后从第 1 投重新算。探索达 8 级自动加 3。",
                "換檔分別記投數。捕獲成功或戰鬥結束後從第 1 投重新算。探索達 8 級自動加 3。",
                "投数はカードのランク別です。捕獲成功・戦闘終了でリセット。探索 Lv.8 以上で能力 +3。")+
            "</p><div class=draft-btn><button type=submit>"+say("试算捕获","試算捕獲","成功率を計算")+"</button>"+
            Choice(ToolAddress("catch"),say("重置","重設","リセット"),false)+
            Choice(RatesURL(0,8),say("按名字找参数","按名字找參數","名前で探す"),false)+"</div></form>";
        if (!target) return out+"<p id=estimate>"+say("当前公示没有该编号，请重新选择。","目前公示沒有該編號，請重新選擇。",
            "該当する番号がありません。選び直してください。")+"</p></section>";
        if (!f.plan.calculated) out+="<p class=atlas-meta>"+say("以下为示例，可在上方替换条件。",
            "以下為範例，可在上方替換條件。","下は入力例です。条件を変更してください。")+"</p>";
        return out+CatchResults(*book,*target,v)+"</section>";
    }
