    string VerifyTitle(int topic=0) const {
        if (topic==1) return say("捕获率对照","捕獲率對照","捕獲率の比較");
        if (topic==2) return say("换装攻击力","換裝攻擊力","装備と攻撃力");
        if (topic==3) return say("单段伤害反推","單段傷害反推","単発ダメージから逆算");
        return say("实测对照","實測對照","実測値の検算");
    }
    string VerifyURL(int topic) const {
        auto v=toolbox::Initial(toolbox::verification);v[0]=topic;
        return DraftURL("verify",v,"verify");
    }
    static string VerifySign(double x,int places=2) {
        return (x>0?"+"s:""s)+HitValue(x,places);
    }
    string VerifyCapture(const CombatFields& v) const {
        auto row=[&](int i,int negative) {
            return web::measurement::Capture{v[i],v[i+1],negative?-v[i+2]:v[i+2],v[i+3]};
        };
        auto a=row(2,v[33]),b=row(6,v[34]);
        auto note=say("请将面板三项抄全，没加成时填 0。","請將面板三項抄全，沒有加成時填 0。","内訳3項目を入力し、加算なしは 0 にしてください。");
        if (v[2]<0 || v[3]<0 || v[4]<0) return "<p>"+note+"</p>";
        const auto pct=say(" 个百分点"," 個百分點","ポイント");
        auto show=[&](const web::measurement::Capture& r,string_view label) {
            string out="<h4>"+string(label)+"</h4><dl class=atlas-facts>"+
                Summary(say("分项合计","分項合計","内訳の合計"),HitValue(r.base/100.,2)+" + "+HitValue(r.bonus/100.,2)+" "+
                    (r.level>=0?"+ "s:"− "s)+HitValue(std::abs(r.level)/100.,2)+" = "+HitValue(r.Total()/100.,2)+"%")+
                Summary(say("按显示范围计算","依顯示範圍計算","表示範囲に補正"),HitValue(r.Preview()/100.,2)+"%");
            if (r.shown>=0) out+=Summary(say("显示值减试算","顯示值減試算","画面と計算の差"),VerifySign((r.shown-r.Preview())/100.)+pct);
            return out+"</dl>";
        };
        string out=show(a,"A");
        if (v[6]<0 && v[7]<0 && v[8]<0 && v[9]<0) return out;
        if (v[6]<0 || v[7]<0 || v[8]<0) return out+"<p>B · "+note+"</p>";
        out+=show(b,"B");
        out+="<h4>B − A</h4><dl class=atlas-facts>"+Summary(say("卡片","卡片","カード"),VerifySign((b.base-a.base)/100.)+pct)+
            Summary(say("低生命","低生命","低 HP"),VerifySign((b.bonus-a.bonus)/100.)+pct)+
            Summary(say("星识","星識","星識"),VerifySign((b.level-a.level)/100.)+pct)+
            Summary(say("试算变化","試算變化","計算の変化"),VerifySign((b.Preview()-a.Preview())/100.)+pct);
        if (a.shown>=0 && b.shown>=0)
            out+=Summary(say("实测显示变化","實測顯示變化","表示値の変化"),VerifySign((b.shown-a.shown)/100.)+pct);
        out+="</dl>";
        if ((v[1]!=1 && a.base!=b.base) || (v[1]!=2 && a.bonus!=b.bonus) || (v[1]!=3 && a.level!=b.level))
            out+="<p class=life-hint>"+say("其他分项也变了，差值不能全归给当前条件。",
                "其他分項也變了，差值不能全歸給目前條件。","ほかの内訳も変わっています。差を一つの条件だけには帰せません。")+"</p>";
        return out;
    }
    string VerifyAttack(const CombatFields& v) const {
        const auto note=say("请输入角色基础攻击力。","請輸入角色基礎攻擊力。","キャラの基礎攻撃力を入力してください。");
        if (v[10]<0) return "<p>"+note+"</p>";
        auto row=[&](int i){return web::measurement::Attack{v[i],v[i+1],v[i+2],v[i+3],v[i+4]};};
        auto a=row(10),b=row(15);
        auto show=[&](const web::measurement::Attack& r,string_view label) {
            string out="<h4>"+string(label)+"</h4><dl class=atlas-facts>"+
                Summary(say("计算过程","計算過程","計算過程"),Format(r.Base())+" × (1 + "+web::fixed::Figure(r.percent)+"%) + "+
                        Format(r.flat)+" = "+HitValue(r.Units()/10000.,3))+
                Summary(say("取整对比 · 舍尾 / 四舍五入","取整比較 · 捨尾 / 四捨五入","切り捨て / 四捨五入"),Format(r.Units()/10000)+" / "+Format(r.Rounded()));
            if (r.shown>=0) out+=Summary(say("面板减四舍五入","面板減四捨五入","表示値 − 四捨五入"),VerifySign(double(r.shown-r.Rounded())));
            return out+"</dl>";
        };
        auto out=show(a,"A");
        if (v[15]<0) return v[16]||v[17]||v[18]||v[19]>=0?out+"<p>B · "+note+"</p>":out;
        out+=show(b,"B")+"<h4>B − A</h4><dl class=atlas-facts>"+
            Summary(say("基础值变化","基礎值變化","基礎値の変化"),VerifySign(double(b.Base()-a.Base())))+
            Summary(say("固定值变化","固定值變化","固定値の変化"),VerifySign(b.flat-a.flat))+
            Summary(say("试算面板变化","試算面板變化","予測する変化"),VerifySign(double(b.Rounded()-a.Rounded())));
        if (a.shown>=0 && b.shown>=0) out+=Summary(say("实测面板变化","實測面板變化","実測の変化"),VerifySign(b.shown-a.shown));
        return out+"</dl>";
    }
    string VerifyDamage(const CombatFields& v) const {
        if (v[20]<0 || v[21]<0 || v[22]<0 || v[31]<0)
            return "<p>"+say("填入等级、攻击力、倍率和一段伤害，再看防御区间。",
                "填入等級、攻擊力、倍率與單段傷害，再看防禦區間。","レベル・攻撃力・倍率・1ヒットのダメージを入力してください。")+"</p>";
        web::measurement::Hit h{v[20],v[21],v[22],v[23],v[24],v[25],v[26],v[27],v[28],v[29],v[30],v[31]};
        auto bounds=h.Infer();
        auto edge=[](double x) {
            if (x<=9e14) return HitValue(x,3);
            int power=0;
            while (x>=10) {x/=10;++power;}
            return HitValue(x,3)+" × 10^"+to_string(power);
        };
        auto range=(bounds.positive?"("s:"["s)+edge(bounds.low)+", "+(bounds.unbounded?"∞)"s:edge(bounds.high)+"]");
        string out="<dl class=atlas-facts>"+Summary(say("单段倍率","單段倍率","1ヒットの倍率"),HitValue(h.ratio/100./h.count,3)+"%")+
            Summary(say("等级系数","等級係數","レベル係数"),HitValue(h.Factor()))+
            Summary(say("防御前伤害 · 不含固定值","防禦前傷害 · 不含固定值","防御計算前・固定加算を除く"),HitValue(h.Raw(),3))+
            Summary(say("目标防御范围 · 近似","目標防禦範圍 · 近似","対象の防御範囲・概算"),bounds.possible?
                (h.ratioPen==10000?say("穿透 100% 时无法反推","穿透 100% 時無法反推","貫通 100% では特定できません"):range):
                say("该条件下无解","此條件下無解","条件に合う値がありません"));
        if (v[32]>=0) {
            auto defense=v[32]/100.;
            auto hit=h.Predict(defense);
            out+=Summary(say("穿透后防御","穿透後防禦","貫通後の防御"),HitValue(h.Effective(defense),3))+
                Summary(say("代回单段伤害","代回單段傷害","1ヒットの予測"),HitValue(hit,3)+" → "+HitValue(hit))+
                Summary(say("实测减试算","實測減試算","実測との差"),VerifySign(h.shown-std::round(hit)));
        }
        return out+"</dl><p class=atlas-meta>"+say("按实测整数前后 0.5 反推。左圆括号不含端点，方括号含端点。若各段倍率不同，请只填一段，段数填 1。",
            "按實測整數前後 0.5 反推。左圓括號不含端點，方括號含端點。若各段倍率不同，請只填一段，段數填 1。",
            "整数の前後 0.5 から逆算。丸括弧は端を含まず、角括弧は含みます。各段の倍率が違う場合は1ヒット分で入力します。")+"</p>";
    }
    string VerifyDesk() const {
        const auto& specs=toolbox::verification;
        auto v=f.plan.calculated?f.plan.values:toolbox::Initial(specs);
        const int topic=v[0];
        auto field=[&](int n,const string& title,bool required=false) {
            const auto& a=specs[n];
            const auto range=toolbox::Display(a,a.minimum)+" – "+toolbox::Display(a,a.maximum);
            return "<label><span>"+title+(a.decimal && n!=32?" · %"s:""s)+"</span><input type=number placeholder=\""+range+"\" "+
                (required || a.initial!=-1?"required "s:""s)+(a.decimal?"step=0.01 inputmode=decimal ":"step=1 inputmode=numeric ")+
                "name="+a.key+" min="+toolbox::Display(a,a.minimum)+" max="+toolbox::Display(a,a.maximum)+
                " value=\""+toolbox::Display(a,v[n])+"\" aria-describedby=range-"+a.key+"><small class=field-range id=range-"+a.key+">"+
                range+"</small></label>";
        };
        auto neg=[&](int n){
            return "<label class=life-check><input type=checkbox name="s+specs[n].key+" value=1"+(v[n]?" checked":"")+">"+
                say("星识为扣减","星識為扣減","星識がマイナス")+"</label>";
        };
        string out="<section id=verify class=tool-budget><h2>"+VerifyTitle()+"</h2><nav class=atlas-links>";
        for (int n:{1,2,3}) out+=Choice(VerifyURL(n),VerifyTitle(n),n==topic);
        out+="</nav><small class=atlas-meta>"+Credit("ProjectALE")+" · "+
            say("测试期公式假设，供核对当前游戏读数。手填数值随网址保留。",
                "測試期公式假設，供核對目前遊戲讀數。手填數值隨網址保留。",
                "テスト時の仮説を現在の表示値で確認します。入力値は URL に残ります。")+"</small>";
        string form="<form class=\"tool-form"s+(topic==1?" compare-card":"")+"\" method=get action=\"/atlas#comparison\">"+ToolInputs("verify")+Hidden("test",to_string(topic));
        const string first=say("A · 初始读数","A · 初始讀數","A · 変更前");
        const string second=say("B · 改变后，可选","B · 改變後，可選","B · 変更後、任意");
        if (topic==1) {
            out+="<p>"+say("同一目标只改变一个条件。三项相加后按 0% 到 100% 对照。面板读数不能当作实际捕获频率。",
                "同一目標只改變一個條件。三項相加後以 0% 到 100% 對照。面板讀數不能當作實際捕獲頻率。",
                "同じ対象で条件を一つだけ変え、3項の合計を 0～100% で比較します。表示値と実際の捕獲頻度は別です。")+"</p>";
            auto card=say("卡片","卡片","カード"),hp=say("低生命加成","低生命加成","低 HP ボーナス"),star=say("星识影响","星識影響","星識の影響");
            form+="<fieldset><legend>"+say("对照条件","對照條件","比較条件")+"</legend><div>"+
                DraftSelect("vary",v[1],say("本次改变","本次改變","変えた条件"),{{card,1},{hp,2},{star,3}},"",false)+"</div></fieldset>";
            for (int i:{2,6}) form+="<fieldset><legend>"+(i==2?first:second)+"</legend><div>"+
                field(i,card,i==2)+field(i+1,hp,i==2)+field(i+2,star,i==2)+
                field(i+3,say("画面成功率 · 可选","畫面成功率 · 可選","表示成功率・任意"))+neg(i==2?33:34)+"</div></fieldset>";
        } else if (topic==2) {
            out+="<p>"+say("角色与灵子的基础攻击相加，乘以一加百分比加成，再加固定攻击。只填已生效的词条。面板小数精度也会影响结果。",
                "角色與靈子的基礎攻擊相加，乘以一加百分比加成，再加固定攻擊。只填已生效的詞條。面板小數精度也會影響結果。",
                "キャラとアニマの基礎攻撃力の合計に割合を適用し、固定値を加算。解放済みの効果のみ入力します。表示の桁数でも差が出ます。")+"</p>";
            for (int i:{10,15}) form+="<fieldset><legend>"+(i==10?first:second)+"</legend><div>"+
                field(i,say("角色基础攻击","角色基礎攻擊","キャラ基礎攻撃"),i==10)+
                field(i+1,say("灵子基础攻击","靈子基礎攻擊","アニマ基礎攻撃"))+
                field(i+2,say("百分比加成合计","百分比加成合計","割合の合計"))+
                field(i+3,say("固定加成合计","固定加成合計","固定値の合計"))+
                field(i+4,say("面板攻击 · 可选","面板攻擊 · 可選","表示攻撃力・任意"))+"</div></fieldset>";
        } else {
            out+="<p>"+say("只录一个伤害数字。多段等倍率技能填总倍率与段数。其余乘区填最终倍率，例如增伤 20% 填 120。",
                "只錄一個傷害數字。多段等倍率技能填總倍率與段數。其餘乘區填最終倍率，例如增傷 20% 填 120。",
                "ダメージ1回分を記録。等倍率の連撃は合計倍率と段数を入力します。補正は最終倍率です。20% 増なら 120。")+"</p>";
            form+="<fieldset><legend>"+VerifyTitle(topic)+"</legend><div>"+
                field(20,say("攻击者等级","攻擊者等級","攻撃側 Lv"),true)+field(21,say("面板攻击力","面板攻擊力","表示攻撃力"),true)+
                field(22,say("技能总倍率","技能總倍率","合計倍率"),true)+field(23,say("等倍率段数","等倍率段數","均等ヒット数"))+
                field(31,say("单段实测伤害","單段實測傷害","1ヒットの実測値"),true)+"</div></fieldset>"+
                "<fieldset><legend>"+say("伤害修正","傷害修正","ダメージ補正")+"</legend><div>"+
                field(24,say("属性倍率","屬性倍率","属性倍率"))+field(25,say("伤害倍率","傷害倍率","ダメージ倍率"))+
                field(26,say("暴击倍率","暴擊倍率","会心倍率"))+field(27,say("击破倍率","擊破倍率","ブレイク倍率"))+
                field(28,say("固定穿透","固定穿透","固定貫通"))+field(29,say("百分比穿透","百分比穿透","割合貫通"))+
                field(30,say("固定追加伤害","固定追加傷害","固定加算"))+
                field(32,say("代回防御 · 可选","代回防禦 · 可選","確認する防御値・任意"))+"</div></fieldset>";
        }
        out+=form+"<div class=draft-btn><button type=submit>"+say("核对读数","核對讀數","検算")+"</button>"+
            Choice(VerifyURL(topic),say("重新填写","重新填寫","入力し直す"),false)+"</div></form>";
        if (f.plan.calculated && (topic==1?v[2]>=0:topic==2?v[10]>=0:v[20]>=0 || v[31]>=0))
            out+="<section class=budget-result id=comparison role=status><h3>"+VerifyTitle(topic)+"</h3>"+
                (topic==1?VerifyCapture(v):topic==2?VerifyAttack(v):VerifyDamage(v))+"</section>";
        return out+"<nav class=atlas-links>"+(topic==1?Choice(ToolAddress("catch"),CatchName(),false)+
            Choice(ToolAddress("rates"),RatesName(),false):Choice(ToolAddress("strike"),StrikeTitle(),false)+
            Choice(ToolAddress("fit"),FitTitle(),false))+"</nav></section>";
    }
