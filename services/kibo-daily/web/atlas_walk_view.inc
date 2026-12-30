    using WalkGuide=readings::facts::Guide;
    using WalkPlan=web::walk::Path;
    string WalkTitle() const {return say("捡蛋路线","撿蛋路線","タマゴ回収");}
    string FeedTitle() const {return say("喂食场","餵食場","餌やり場");}
    string WalkEggsTitle() const {return say("野外蛋池","野外蛋池","フィールドのタマゴ");}
    string GiftTitle() const {return say("兑换与自选","兌換與自選","交換と選択");}
    string TrailURL(int plane=0,int goal=0) const {
        auto v=toolbox::Initial(toolbox::walks);
        if (plane==101000) v[0]=plane;
        if (goal) v[2]=goal;
        return DraftURL("eggrun",v,"eggrun");
    }
    string TrailStart(CombatFields v,const maps::Pin& p) const {
        v[4]=readings::Number(p.key);
        return DraftURL("eggrun",v,"walkboard");
    }
    string WalkPlace(const string& jp) const {
        if (lang<2 && data.world) {
            string result;
            for (auto& [id,both]:data.world->regions) if (both[1]==jp && !both[0].empty()) {
                if (!result.empty() && result!=both[0]) return jp+" (JP)";
                result=both[0];
            }
            if (!result.empty()) return Ink(result);
        }
        return jp+(lang==2?""s:" (JP)"s);
    }
    string WalkWorld(const std::vector<string>& row) const {
        auto zone=Zone(data.maps.editions[1].get(),readings::Number(row[0]),true);
        return zone.empty() || zone.starts_with('#')?row[1]+" (JP)":zone;
    }
    using WalkNames=std::map<string,std::vector<int>,std::less<>>;
    WalkNames WalkLabels(int plane) const {
        WalkNames names;
        for (auto& [key,obj]:data.matches->objects) if (obj.book=="egg" && !obj.name[2].empty())
            names[obj.name[2]].push_back(obj.id);
        // The two areas use the same short Japanese element labels for
        // different egg IDs. Match the full label and the local pool.
        if (plane==100000 || plane==101000) {
            // Rare eggs have two IDs with identical names even inside a
            // single area. Use the ID of the ground pool (1501 or 1502)
            // only, never apply that identification to farm/shop items.
            const int group=plane==100000?1501:1502;
            std::set<int> ground;
            if (auto& jp=data.maps.editions[1];jp && jp->pools.contains(group)) {
                for (auto& fact:jp->pools.at(group)) if (fact.tag=="egg" && fact.id) ground.insert(fact.id);
            } else ground.insert(plane==100000?30101001:30201001);
            for (auto& [label,ids]:names) if (ids.size()>1) {
                std::vector<int> choices;
                for (int id:ids) if (ground.contains(id)) choices.push_back(id);
                if (choices.size()==1) ids=std::move(choices);
            }
            int id=plane==100000?30102000:30202000;
            for (auto element:{"火","水","氷","風","木","地","雷","光","闇"}) {
                ++id;
                auto found=names.find("普通のキボのタマゴ・"s+element);
                if (found!=names.end() && std::find(found->second.begin(),found->second.end(),id)!=found->second.end())
                    names["普通のタマゴ・"s+element]={id};
            }
        }
        return names;
    }
    string WalkName(int id,const string& original) const {
        auto* object=data.matches->Get("egg",id);
        if (object && !object->name[lang].empty()) return string(object->name[lang]);
        return original+(lang==2?""s:" (JP)"s);
    }
    string EggTicket(const string& original,const WalkNames& names) const {
        auto it=names.find(original);
        if (it==names.end()) return Escape(original)+(lang==2?""s:" (JP)"s);
        auto label=Escape(WalkName(it->second.front(),original));
        if (it->second.size()==1) return Choice(AtlasUrl(f,"egg",it->second.front()),label,false);
        label+=" · "+say("同名候选","同名候選","同名候補");
        for (int id:it->second) label+=" "+Choice(AtlasUrl(f,"egg",id),"#"+to_string(id),false);
        return label;
    }
    string FeedMaterial(const string& original) const {
        static const std::map<string,int> materials{
            {"軟らかい木",300000},{"硬い木",300001},{"風銅鉱",303000},{"空鉄鉱",303007},
            {"ぼろぼろの獣の皮",302001},{"綺麗な獣の皮",302002},{"新鮮な獣肉",308000},
            {"新鮮な鳥肉",308003},{"精巧な貝殻",502002}
        };
        auto it=materials.find(original);
        if (it!=materials.end() && Linked(library::Item,it->second))
            return Choice(AtlasUrl(f,"item",it->second),Escape(PlaceTitle("item",it->second)),false);
        if (original=="輝くコイン" && lang<2) return Ink("家园币");
        return Escape(original)+(lang==2?""s:" (JP)"s);
    }
    string WalkSupply(const WalkGuide& g,const WalkNames& names,const WalkPlan& path,const CombatFields& v) const {
        auto plane=to_string(path.plane);
        string out="<section id=worksites><h3>"+FeedTitle()+"</h3><p>"+say(
            "建成后看农园的每日增量。蛋的数字为平均值，未计入地面捡蛋。",
            "建成後顯示農園的每日增量。蛋的數字為平均值，未計入地面撿蛋。",
            "建設後の農園の増加分です。タマゴは一日平均で、地上の回収分には含みません。")+"</p><div class=walk-farms>";
        std::map<string,int> totals;
        for (auto& r:g.sheets[5].rows) if (r[0]==plane) {
            auto visit=v;visit[3]=1;visit[4]=readings::Number(r[1]);
            auto special=r[5]=="高個体値"?say("高资质","高資質","高個体値"):
                r[5]=="輝く"?say("闪光","閃光","輝く"):Escape(r[5]);
            out+="<section><h4>"+Escape(WalkPlace(r[2]))+" · "+special+"</h4>";
            string eggs,cost,extra;
            for (auto& item:g.sheets[6].rows) if (item[0]==r[1]) {
                const auto& name=item[2];
                int count=readings::Number(item[3]);
                if (item[1]=="タマゴ")
                    eggs+="<li>"+EggTicket(name,names)+" × "+Decimal(count*.01,2)+"</li>";
                else if (item[1]=="建設") {
                    cost+="<li>"+FeedMaterial(name)+" × "+to_string(count/100)+"</li>";
                    totals[name]+=count/100;
                } else if (item[1]=="上限")
                    extra+="<li>"+say("存放上限","存放上限","保管上限")+" +"+to_string(count/100)+"</li>";
                else extra+="<li>"+FeedMaterial(name)+" +"+to_string(count/100)+"</li>";
            }
            out+="<h5>"+say("每天增加","每日增加","一日あたり")+"</h5><ul>"+eggs+extra+"</ul><h5>"+
                say("建造材料","建造材料","建設素材")+"</h5><ul>"+cost+"</ul>";
            if (path.visited) out+=Choice(DraftURL("eggrun",visit,"walkboard"),
                say("从这里出发","從這裡出發","ここから出発")+" →",false);
            out+="</section>";
        }
        out+="</div><p>"+say("本区全部建成需","本區全部建成需","このエリアの建設合計");
        for (auto& [name,n]:totals) out+=" · "+FeedMaterial(name)+" × "+to_string(n);
        out+="</p></section><section id=trade-eggs><h3>"+GiftTitle()+" · JP</h3><p>"+
            say("同名条目按解锁等级、兑换单价和限购周期分列。","同名條目依解鎖等級、兌換單價和限購週期分列。",
                "解放レベル、単価、交換期間ごとに分けています。")+"</p>";
        string last;
        for (auto& r:g.sheets[7].rows) {
            if (r[0]!=last) {
                if (!last.empty()) out+="</ul>";
                last=r[0];
                out+="<h4>"+FeedMaterial(last)+"</h4><ul class=walk-trade>";
            }
            auto period=r[4]=="週"?say("每周","每週","毎週"):r[4]=="月"?say("每月","每月","毎月"):
                r[4]=="通算"?say("累计","累計","通算"):say("自选","自選","選択");
            out+="<li>"+EggTicket(r[1],names)+"<span>";
            if (readings::Number(r[2])) out+="Lv. "+r[2]+" · ";
            if (readings::Number(r[3])) out+=r[3]+" / "+say("个","個","個")+" · ";
            out+=period;
            if (readings::Number(r[5])) out+=" × "+r[5];
            out+="</span></li>";
        }
        return out+"</ul><nav class=atlas-links>"+Choice(ToolAddress("shops"),ShopTitle(),false)+
            Choice("#eggrun",WalkTitle()+" ↑",false)+"</nav></section>";
    }
    string WalkMap(const WalkGuide& g,const WalkPlan& path,const CombatFields& v) const {
        if (!path.visited) return "<p>"+say("全部路段均已跳过。取消任意一段的勾选即可出发。",
            "已略過全部路段。取消任一勾選即可出發。","全区間をスキップしています。チェックを外してください。")+"</p>";
        auto selected=f;
        selected.page=1;selected.plan={};selected.plan.mode="eggrun";selected.plan.values=v;
        selected.survey={};auto& m=selected.survey;
        m.plane=path.plane;m.route=true;m.base="jp";
        maps::Sheet custom;
        maps::Trail tr;
        tr.plane=path.plane;
        for (auto& z:g.sheets[0].rows) custom.names.emplace(readings::Number(z[0]),WalkWorld(z));
        string list;
        auto add=[&](const web::walk::Stop& stop,string caption,int part) {
            maps::Pin p;
            p.plane=m.plane;p.layer=maps::Eggs;
            p.x=int(std::lround(stop.x*10000/2048));p.y=int(std::lround(stop.y*10000/2048));
            p.key=to_string(stop.id);p.name=caption;
            if (!stop.id) p.kind="move";
            else if (stop.site()) {
                p.kind="feed";
                for (auto& site:g.sheets[5].rows) if (site[1]==p.key)
                    p.name=FeedTitle()+" · "+WalkPlace(site[2]);
            } else {
                p.kind="random";
                p.name=to_string(part)+" · "+caption+" · "+Decimal(stop.h,1)+" m";
                p.facts.push_back({"height",Decimal(stop.h,1)+" m",0});
                p.facts.push_back({"position","#"+p.key,0});
            }
            tr.stops.push_back(custom.pins.size());
            custom.pins.push_back(std::move(p));
        };
        if (!path.here) add(path.origin,WalkPlace(path.departure),0);
        for (auto& leg:path.legs) {
            auto pos=to_string(tr.stops.size()+1);
            auto label=WalkPlace(leg.warp);
            for (auto& stop:leg.path) add(stop,label,leg.part);
            list+="<li>"+Choice("#point-"+pos,pos+"–"+to_string(tr.stops.size())+" · "+Escape(label),false)+
                "<span>"+to_string(int(std::lround(leg.metres)))+" m · ≈ "+
                Decimal((leg.high-leg.low+1)*double(path.filled)/path.total,1)+say(" 枚"," 枚"," 個")+"</span></li>";
        }
        maps::Set spots;
        for (auto& p:custom.pins) maps::Include(spots,p);
        string out="<p class=walk-first>"+say("出发","出發","出発")+" · "+
            Escape(custom.pins.front().name)+"<span>"+say("单圈直线距离","單圈直線距離","1周の直線距離")+
            " "+Decimal(path.metres/1000,2)+" km</span></p>";
        out+="<div class=survey>"+MapDeck(selected,&custom,spots,&tr)+"</div>";
        out+="<ul class=walk-trade>"+list+"</ul><p class=atlas-meta>"+say(
            "路段显示地图编号、米数和平均捡蛋数。距离计入地面点之间的高差，传送点和喂食场只用平面距离。",
            "各段顯示地圖編號、公尺數和平均撿蛋數。距離計入地面點的高差，傳送點與餵食場只用平面距離。",
            "地図の番号・距離・平均個数を表示。地上の地点間は高低差込み、転送地点と餌やり場は水平距離です。")+"</p>";
        // A display-only clock is available when every corresponding ground
        // point on Ennead supplies the same interval. Do not apply farm times.
        std::map<string,int> timers;
        if (auto& sheet=data.maps.editions[1]) for (auto& p:sheet->pins)
            if (p.plane==m.plane && p.layer==maps::Eggs && p.kind=="random")
                for (auto& field:p.facts) if (field.tag=="seconds") timers[p.key]=readings::Number(field.value);
        int seconds=0;
        for (auto& p:custom.pins) if (p.kind=="random") {
            auto t=timers[p.key];
            if (t<60 || (seconds && t!=seconds)) {seconds=0;break;}
            seconds=t;
        }
        if (seconds) {
            out+="<p>"+say("地面蛋拾取后参考间隔","地面蛋拾取後參考間隔","拾った後の再出現の目安")+
                " · "+HatchTime(seconds)+"</p><div class=walk-clock hidden data-seconds="+to_string(seconds)+
                " data-ready=\""+say("已到预计刷新时间","已到預計刷新時間","再出現の目安を過ぎました")+"\">"+
                "<button type=button data-finish>"+say("本轮捡完，开始计时","本輪撿完，開始計時","回収完了・計測開始")+
                "</button><button type=button data-clock-clear hidden>"+say("停止计时","停止計時","タイマーを止める")+
                "</button><time></time><span role=status></span><label><input type=checkbox data-auto-clear>"+
                say("到时清除本区已看标记","到時清除本區已看標記","時間になったらこのエリアの印を消す")+
                "</label><p class=atlas-meta>"+say("按最后拾取时间估算，页面打开时提醒。启用地图的本机记住可保留计时。",
                    "依最後拾取時間估算，頁面開啟時提醒。啟用地圖的本機記住可保留計時。",
                    "最後の回収から計算し、ページを開いたときに表示します。地図の記憶を有効にするとタイマーも残ります。")+"</p></div>";
        }
        return out;
    }
    struct WalkRate {
        string caption,original;
        int id{};
        double rate{};
    };
    string WalkPool(const WalkPlan& path,const CombatFields& v,const std::vector<WalkRate>& pool) const {
        string out="<section id=walk-pool><h3>"+WalkEggsTitle()+" · Lv. "+to_string(v[1])+"</h3><p>"+
            say("每种蛋在已出蛋的位置中所占的比例，以及所选路线跑完后预计能捡到的总数。选中名称可重新计算。",
                "各種蛋在已出蛋位置的佔比，及所選路線跑完後預計撿到的總數。選取名稱可重新計算。",
                "タマゴがある地点での割合と、選択ルート全周の平均個数です。名前を選んで再計算できます。")+
            "</p><ul class=walk-pool>";
        for (auto& r:pool) {
            auto pick=v;pick[2]=r.id;
            string item=Escape(r.caption),photo;
            if (r.id) {
                item=Choice(DraftURL("eggrun",pick,"walkboard"),item,r.id==v[2]);
                if (auto* row=Linked(library::Egg,r.id)) photo=Photo(IconPath(library::Egg,r.id,*row),40);
            }
            out+="<li"+(r.id==v[2]?" class=walk-active"s:""s)+"><span>"+photo+"</span>"+item+
                "<span>"+Odds(r.rate)+"</span><span>≈ "+Decimal(path.Expected(r.rate,v[5]),3)+"</span></li>";
        }
        return out+"</ul></section>";
    }
    string WalkDesk() const {
        auto* guide=data.matches && data.matches->sources.guides ?
            data.matches->sources.guides->Find("azupuro","eggs/route/"):nullptr;
        string out="<section id=eggrun><h2>"+WalkTitle()+"</h2>";
        if (!guide || guide->sheets.size()!=8) return out+"<p>"+say(
            "路线资料暂缺，可先查分布。","路線資料暫缺，可先查分布。","ルート未取得。分布図をご利用ください。")+
            Choice(AtlasUrl(f,"map"),Label("map"),false)+"</p></section>";
        const auto& g=*guide;
        auto v=f.plan.calculated?f.plan.values:toolbox::Initial(toolbox::walks);
        auto path=web::walk::Plan(g,v);
        auto plane=to_string(v[0]);
        auto names=WalkLabels(path.plane);
        auto rows=[&](int i)->const auto& {return g.sheets[i].rows;};
        int maximum=0;
        for (auto& r:rows(4)) if (r[0]==plane) maximum=std::max(maximum,readings::Number(r[1]));
        if (v[1]<1 || v[1]>maximum) v[1]=1;
        ListByName levels,types,warps;
        std::vector<WalkRate> pool;
        for (int l=1;l<=maximum;++l) levels.emplace_back("Lv. "+to_string(l),l);
        for (auto& r:rows(4)) if (r[0]==plane && readings::Number(r[1])==v[1]) {
            auto it=names.find(r[2]);
            int id=it==names.end() || it->second.size()!=1 ? 0:it->second.front();
            auto name=id?WalkName(id,r[2]):r[2]+" (JP)";
            pool.push_back({name,r[2],id,readings::Number(r[3])*.0001});
            if (id) types.emplace_back(name,id);
        }
        auto target=std::find_if(pool.begin(),pool.end(),[&](auto& r){return r.id && r.id==v[2];});
        const bool changed=target==pool.end();
        if (changed && !types.empty()) {
            v[2]=types.front().second;
            target=std::find_if(pool.begin(),pool.end(),[&](auto& r){return r.id==v[2];});
        }
        string start;
        for (auto& z:rows(0)) if (z[0]==plane) start=WalkPlace(z[4]);
        int index=0;
        for (auto& w:rows(1)) if (w[0]==plane) warps.emplace_back(WalkPlace(w[1]),++index);
        out+="<nav class=atlas-links>";
        for (auto& z:rows(0)) {
            auto next=toolbox::Initial(toolbox::walks);
            next[0]=readings::Number(z[0]);next[1]=v[1];next[2]=v[2];next[3]=v[3];next[5]=v[5];
            if (plane!=z[0] && (next[2]/10000==3010 || next[2]/10000==3020 || next[2]/10000==2010 || next[2]/10000==2020))
                next[2]+=(next[0]==101000?100000:-100000);
            out+=Choice(DraftURL("eggrun",next,"eggrun"),Escape(WalkWorld(z)),plane==z[0]);
        }
        auto see=[&](string_view anchor,const string& text){return Choice("#"+string(anchor),text,false);};
        out+=see("walkboard",Label("map")+" ↓")+see("walk-pool",WalkEggsTitle())+see("worksites",FeedTitle())+
            see("trade-eggs",GiftTitle())+"</nav><p class=atlas-meta>"+
            say("每轮有 ","每輪有 ","毎回 ")+to_string(path.total)+say(" 个候选点，其中 "," 個候選點，其中 "," 地点のうち ")+
            to_string(path.filled)+say(" 处有蛋。路线按日文公开地图编号，跨区服只作参考。",
                " 處有蛋。路線依日文公開地圖編號，跨伺服器僅供參考。"," 地点に出現します。日本語の公開地図を参照しています。")+
            " "+Credit("アズプロ.com · Ennead")+"</p>";
        if (changed) out+="<p>"+say("这个蛋池没有对应编号，请核对目标。","這個蛋池沒有對應編號，請確認目標。",
            "対応するタマゴがありません。目標を選び直してください。")+"</p>";
        out+="<form class=\"tool-form walk-form\" method=get action=\"/atlas#walkboard\">"+ToolInputs("eggrun")+
            Hidden("zone",plane)+"<fieldset><legend>"+say("这次怎么走","這次怎麼走","回収の設定")+"</legend><div>"+
            DraftSelect("difficulty",v[1],say("世界难度","世界難度","ワールド難易度"),levels,{},false);
        if (!types.empty()) out+=DraftSelect("seeking",v[2],Label("egg"),types,{},false);
        out+=ToolField(v,5,say("独立刷新轮数","獨立刷新輪數","再出現ごとの周回数"),toolbox::walks)+
            DraftSelect("depart",v[26],say("传送起点","傳送起點","最初の転送地点"),warps,
                say("推荐路线","建議路線","推奨ルート")+" · "+Escape(start))+
            DraftSelect("feeds",v[3],FeedTitle(),{{say("只捡地面蛋","只撿地面蛋","地上のみ"),0},
                {say("顺路经过","順路經過","立ち寄る"),1}},{},false)+"</div></fieldset>";
        if (path.here) out+="<label class=walk-skip><input type=checkbox name=beginat checked value="+to_string(v[4])+"><span>"+
            say("已在选定地点，优先从这里出发","已在選定地點，優先從這裡出發","選択地点から直接出発")+" #"+to_string(v[4])+"</span></label>";
        out+="<details class=walk-options><summary>"+say("跳过路段","略過路段","区間スキップ")+" · "+
            to_string(path.total-path.visited)+" / "+to_string(path.total)+"</summary><div>";
        int part=0;
        for (auto& r:rows(3)) if (r[0]==plane && ++part<=20)
            out+="<label class=walk-skip><input type=checkbox name=skip"+to_string(part)+" value=1"+(v[part+5]?" checked"s:""s)+
                "><span>"+to_string(part)+" · "+Escape(WalkPlace(r[3]))+" ("+to_string(readings::Number(r[2])-readings::Number(r[1])+1)+")</span></label>";
        out+="</div></details><div><button type=submit>"+say("重算路线","重算路線","再計算")+"</button>"+
            Choice(TrailURL(path.plane),say("重置","重設","リセット"),false)+"</div></form><section id=walkboard>";
        if (target!=pool.end()) {
            auto& r=*target;
            auto report=TopicFilter(f,-5);report.egg=r.id;
            auto saved=DraftURL("eggrun",v,"walkboard");
            out+="<h3>"+Escape(r.caption)+" · "+to_string(v[5])+say(" 轮"," 輪"," 周")+"</h3><dl class=atlas-facts>"+
                Summary(say("每轮查看","每輪查看","1周の確認地点"),to_string(path.visited)+" / "+to_string(path.total))+
                Summary(say("单蛋占比","單蛋佔比","1個あたり"),Odds(r.rate))+
                Summary(say("平均枚数","平均枚數","目標の平均個数"),Decimal(path.Expected(r.rate,v[5]),3))+
                Summary(say("至少一枚","至少一枚","1個以上の確率"),Odds(path.AtLeastOne(r.rate,v[5]),true))+
                "</dl><p class=atlas-meta>"+say("假设每轮重新随机分配位置，每个蛋独立抽取种类。仅作估算，重复走未刷新的点不会增加次数。",
                    "假設每輪重抽位置，每顆蛋獨立抽取種類。僅供估算，重走未刷新的點不增加次數。",
                    "出現地点の重複なし・種類は独立とした目安です。再出現前の周回は加算しません。")+
                "</p><nav class=atlas-links>"+EggTicket(r.original,names)+Choice(EggPlannerURL(r.id),
                    say("孵化试算","孵化試算","孵化計算"),false)+Choice(Url(report,"view"),say("社区孵化统计","社群孵化統計","孵化の集計"),false)+
                Choice(saved,say("路线链接","路線連結","ルートのリンク"),false)+see("eggrun",say("调整条件","調整條件","条件変更"))+"</nav>";
        }
        return out+WalkMap(g,path,v)+"</section>"+WalkPool(path,v,pool)+WalkSupply(g,WalkLabels(0),path,v)+"</section>";
    }
