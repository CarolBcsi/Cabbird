    using RideEntry=web::fieldbook::Entry;
    using RideRange=web::fieldbook::Range;
    string RidingTitle() const {return say("骑乘比较","騎乘比較","騎乗比較");}
    string Movement(int n) const {
        if (lang<2) switch (n) {
            case 1:return Ink("陆行");
            case 2:return Ink("飞行");
            case 3:return Ink("游泳");
            case 5:return Ink("滑翔翼");
        }
        return WildAlbum()->terms[web::fieldbook::Movement].at(n);
    }
    string LocationTitle(int id) const {
        if (lang<2) switch (id) {
            case 100:return Ink("新芽山谷");
            case 101:return Ink("弗利斯城邦");
            case 200:return Ink("夏露露村");
        }
        return WildAlbum()->terms[web::fieldbook::Place].at(id);
    }
    string RideWords(const combat::Codes& ids,bool areas=false) const {
        string out;
        for (int id:ids) {
            if (!out.empty()) out+=" · ";
            out+=Escape(areas?LocationTitle(id):Movement(id));
        }
        return out;
    }
    string RideAction(int id) const {
        auto* p=FieldEntry(id);
        if (!p || p->movement.empty()) return {};
        auto v=toolbox::Initial(toolbox::mounts);v[0]=id;
        return Choice(DraftURL("mount",v),RidingTitle()+" · "+RideWords(p->movement)+" →",false);
    }
    string FieldTraits(int id) const {
        auto* p=FieldEntry(id);
        if (!p) return {};
        auto& labels=WildAlbum()->terms;
        auto term=[&](web::fieldbook::Table key,int number) {
            const auto& words=labels[key];
            return words.contains(number)?Escape(words.at(number)):""s;
        };
        string result,work;
        auto factors=[&](const combat::Codes& ids) {
            string list;
            for (int key:ids) {
                if (!list.empty()) list+="、";
                auto title=term(web::fieldbook::Factor,key);
                if (Linked(library::Factor,key)) list+=Labelled(library::Factor,key);
                else list+=title;
            }
            return list;
        };
        for (auto& [job,r]:p->work) {
            auto text=lang<2 && !JobName(job).empty()?Ink(JobName(job)):labels[web::fieldbook::Job].at(job);
            if (!work.empty()) work+=" · ";
            work+=Choice(SearchFor("work",text),Escape(text),false)+" "+to_string(r[0])+(r[0]!=r[1]?"–"+to_string(r[1]):""s);
        }
        auto origin=term(web::fieldbook::Family,p->race);
        if (p->branch) origin+=" · "+term(web::fieldbook::Family,p->branch);
        result+=Summary(say("分类","分類","分類"),origin);
        result+=Summary(say("体型","體型","サイズ"),term(web::fieldbook::Size,p->size));
        result+=Summary(say("工种范围","工種區間","作業範囲"),work);
        result+=Summary(say("固有因子","固有因子","固有因子"),factors(p->inborn));
        result+=Summary(say("闪光因子","閃光因子","色違い因子"),factors(p->shining));
        result+=Summary(say("分布","分布","生息地"),RideWords(p->maps,true));
        string title=say("种族、工种与因子","種族、工種與因子","種族・作業・因子");
        string ride=RideAction(id);
        if (!ride.empty()) {
            result+=Summary(say("常态速度","常態速度","騎乗速度"),to_string(p->base[0])+" · "+
                (p->fixedSpeed?say("固定","固定","固定"):to_string(p->base[1])+"–"+to_string(p->base[2])));
            ride="<nav class=atlas-links>"+ride+"</nav>";
        }
        return ride+"<details class=atlas-skill><summary>"+title+" · "+Escape(Confirmed("kibo",id,"dex",p->number))+
            "</summary><p class=atlas-meta>"+Credit("Ennead · "+Escape(p->name))+" "+
            say("图鉴的种族范围。获得时的个人记录另见玩家实测。","圖鑑的種族範圍。取得時的個人記錄另見玩家實測。",
                "図鑑の種族範囲です。入手時の記録は投稿集計で確認できます。")+
            "</p><dl class=atlas-facts>"+result+"</dl></details>";
    }
    static RideRange RideValues(const RideEntry& p,int basis,int fullness) {
        auto range=basis==1?p.shown:p.base;
        for (auto& n:range) {
            if (basis==2) n=n*110/100;
            if (fullness<30) n=n*(fullness<10?5:8)/10;
        }
        return range;
    }
    string SpeedValue(RideRange range) const {
        return "<b>"+to_string(range[0])+"</b> <small>"+(range[1]==range[2]?
            say("固定","固定","固定"):to_string(range[1])+"–"+to_string(range[2]))+"</small>";
    }
    string RidePair(const CombatFields& v) const {
        string out;
        if (!v[0] && !v[1]) return {};
        std::array<int,2> speed{};
        for (int i=0;i<2;++i) {
            auto id=v[i];
            if (!id) continue;
            auto* p=FieldEntry(id);
            if (!p || p->movement.empty()) {
                out+="<p>#"+to_string(id)+" · "+say("暂无骑乘资料","暫無騎乘資料","騎乗データなし")+"</p>";
                continue;
            }
            const auto range=RideValues(*p,v[6],v[7]);
            speed[i]=range[0];
            out+="<section><h4><small>"+(i?"B"s:"A"s)+"</small>"+Companion(id)+"</h4><p>"+RideWords(p->movement)+"</p>"+
                "<dl class=atlas-facts>"+Summary(say("当前估计","目前估計","見込み"),SpeedValue(range));
            for (int level=0;level<3;++level) out+=Summary(level?"+"+to_string(level*5)+"%":
                say("基础","基礎","基本"),SpeedValue(RideValues(*p,level,100)));
            if (!i && v[8]) {
                const auto full=RideValues(*p,v[6],100);
                if (v[8]<full[1] || v[8]>full[2])
                    out+=Summary(say("面板","面板","表示値"),say("超出范围，核对训练档位。","超出範圍，核對訓練階段。","範囲外です。訓練段階をご確認ください。"));
                else {
                    const int ratio=v[7]<10?50:v[7]<30?80:100;
                    out+=Summary(say("面板换算","面板換算","表示値から換算"),to_string(v[8])+" × "+
                        to_string(ratio)+"% ≈ <b>"+to_string(v[8]*ratio/100)+"</b>");
                }
            }
            out+="</dl><nav class=atlas-links>"+MapLinks("kibo",id)+
                Choice(EggPlannerURL(0,id),Label("egg")+" →",false)+BattleJump(id)+"</nav></section>";
        }
        string delta;
        if (v[0] && v[0]==v[1]) delta=say("两处选了同一种奇波。","兩處選了同一種奇波。","同じキボを選んでいます。");
        else if (speed[0] && speed[1]) {
            int gap=speed[0]-speed[1];
            delta=say("常态值差","常態值差","標準値の差")+" · A − B = "+(gap>0?"+":""s)+to_string(gap);
            auto a=RideValues(*FieldEntry(v[0]),v[6],v[7]),b=RideValues(*FieldEntry(v[1]),v[6],v[7]);
            if (a[1]<=b[2] && b[1]<=a[2] && (a[1]!=a[2] || b[1]!=b[2]))
                delta+=" · "+say("速度区间有交集，还需看个体。","速度區間有交集，還需看個體。","個体差で範囲が重なります。");
        }
        return (delta.empty()?""s:"<p class=ride-diff>"+delta+"</p>")+"<div class=ride-pair>"+out+"</div>";
    }
    string Riding() const {
        const auto* a=WildAlbum();
        string out="<section id=mount><h2>"+RidingTitle()+"</h2>";
        if (!a) return out+"<p>"+say("骑乘资料待核对。","騎乘資料待核對。","騎乗データを確認中です。")+"</p></section>";
        const auto& v=f.plan.values;
        std::vector<int> ids;
        std::set<int> modes,lands;
        ListByName rides,movement,areas;
        for (const auto& [id,p]:a->pets) {
            if (p.movement.empty()) continue;
            modes.insert(p.movement.begin(),p.movement.end());
            lands.insert(p.maps.begin(),p.maps.end());
            auto title=MemberTitle(id);
            rides.emplace_back(title+" · "+Confirmed("kibo",id,"dex",p.number),id);
            if (!HasCode(p.movement,v[2]) || !HasCode(p.maps,v[5]) ||
                (v[4] && p.fixedSpeed!=(v[4]==1))) continue;
            if (!query.empty() && !Match(title) && !Match(Confirmed("kibo",id,"dex",p.number)) && !Match(p.name) && !Match(to_string(id))) continue;
            ids.push_back(id);
        }
        for (int m:modes) movement.emplace_back(Movement(m),m);
        for (int k:lands) areas.emplace_back(LocationTitle(k),k);
        std::sort(rides.begin(),rides.end());
        if (v[3]!=3) std::stable_sort(ids.begin(),ids.end(),[&](int x,int y){
            return RideValues(a->pets.at(x),v[6],v[7])[v[3]]>RideValues(a->pets.at(y),v[6],v[7])[v[3]];
        });
        const auto all=say("全部","全部","すべて");
        out+="<p>"+say("选两只比较，或从下方清单直接加入。数值先列常态值，再列个体范围。筛选仅影响清单。","選兩隻比較，或從下方清單直接加入。數值先列常態值，再列個體範圍。篩選僅影響清單。",
            "2匹を選ぶか下のリストから追加します。速度は標準値と個体差の範囲です。絞り込みはリストだけに適用します。")+"</p>";
        out+="<form id=roster class=\"tool-form ride-form\" action=\"/atlas#estimate\" method=get>"+ToolInputs("mount")+
            "<fieldset><legend>"+say("比较条件","比較條件","比較条件")+"</legend><div>"+
            DraftSelect("ride",v[0],"A · "+Label("kibo"),rides)+DraftSelect("other",v[1],"B · "+Label("kibo"),rides)+
            DraftSelect("basis",v[6],say("骑乘训练","騎乘訓練","騎乗訓練"),{{"+5% · Lv.35",1},{"+10% · Lv.60",2}},
                say("无加成","無加成","なし"))+ToolField(v,7,say("饱腹度 %","飽腹度 %","満腹度 %"),toolbox::mounts)+
            ToolField(v,8,say("A 面板速度 · 0 跳过","A 面板速度 · 0 跳過","A 表示速度 · 0 で省略"),toolbox::mounts)+
            "</div></fieldset><fieldset><legend>"+say("清单筛选","清單篩選","一覧の絞り込み")+"</legend><div>"+
            DraftSelect("move",v[2],say("移动方式","移動方式","移動方法"),movement,all)+
            DraftSelect("area",v[5],say("出没地区","出沒地區","生息地"),areas,all)+
            DraftSelect("fixed",v[4],say("速度类型","速度類型","速度タイプ"),{
                {say("固定","固定","固定"),1},{say("可变","可變","個体差あり"),2}},all)+
            DraftSelect("order",v[3],say("排序","排序","並び順"),{
                {say("下限优先","下限優先","下限順"),1},{say("上限优先","上限優先","上限順"),2},
                {say("编号","編號","番号"),3}},say("常态值优先","常態值優先","標準値順"))+
            "<label><span>"+say("名称或编号","名稱或編號","名前・番号")+"</span><input name=q type=search maxlength=40 value=\""+
            Escape(f.q)+"\"></label></div></fieldset><div class=draft-btn><button type=submit>"+
            say("比较骑乘","比較騎乘","速度を比較")+"</button>"+
            Choice(ToolAddress("mount"),say("清空","清空","クリア"),false)+"</div></form>";
        auto ratio=v[7]<10?50:v[7]<30?80:100;
        out+="<div id=estimate><h3>"+say("骑乘速度","騎乘速度","騎乗速度")+"</h3><p class=ride-conditions><span>"+
             say("训练加成","訓練加成","訓練ボーナス")+" +"+to_string(v[6]*5)+"%</span><span>"+
             say("饱腹修正","飽腹修正","満腹度補正")+" × "+to_string(ratio)+"%</span></p>"+RidePair(v)+
            "<p class=atlas-meta>"+Credit("Ennead · "+string(a==data.fieldbooks[1].get()?"JP":"EN"))+" "+
            say("图鉴按满腹列出面板值。饱腹低于 30% 时按八成、低于 10% 时按五成试算。最低档覆盖上一档。移动速度以单独档位换算并向下取整，实际表现需在游戏内确认。",
                "圖鑑按滿腹列出面板值。飽腹低於 30% 時按八成、低於 10% 時按五成試算。最低檔覆蓋上一檔。移動速度以單獨檔位換算並向下取整，實際表現需在遊戲內確認。",
                "図鑑の表示値は満腹時。満腹度 30% 未満は 8 割、10% 未満は 5 割のみを適用し端数は切り捨てます。実際の速度はゲーム内でご確認ください。")+"</p>";
        out+="<h3 id=mounts>"+say("可骑乘","可騎乘","騎乗可能")+" · "+to_string(ids.size())+" / "+to_string(rides.size())+"</h3>";
        if (ids.empty()) out+="<p>"+say("没有匹配项，试试放宽筛选。","沒有符合項，試試放寬篩選。","該当なし。条件を変えてください。")+"</p>";
        out+="<ol class=ride-list>";
        for (int id:ids) {
            const auto& p=a->pets.at(id);
            out+="<li id=ride-"+to_string(id)+"><div>"+Companion(id)+"</div><div>"+
                SpeedValue(RideValues(p,v[6],v[7]))+"<small>"+RideWords(p.movement)+"</small></div><nav>";
            for (int slot:{0,1}) {
                auto next=v;
                if (!slot && next[0]!=id) next[8]=0;
                next[slot]=id;
                auto url=DraftURL("mount",next);
                if (!f.q.empty()) url.insert(url.rfind('#'),"&amp;q="+Encode(f.q));
                out+=Choice(url,string(v[slot]==id?"✓ ":"＋ ")+(slot?"B":"A"),v[slot]==id);
            }
            out+="</nav></li>";
        }
        return out+"</ol></div></section>";
    }
