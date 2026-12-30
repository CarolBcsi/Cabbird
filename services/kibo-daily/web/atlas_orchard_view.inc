    string FarmTitle() const {return say("农园名册","農園名冊","農園キボ一覧");}
    web::farmplan::Profile FarmData() const {
        web::farmplan::Profile result;
        if (data.matches && data.matches->sources.guides)
            if (auto* g=data.matches->sources.guides->Find("ale",web::farmplan::path))
                web::farmplan::Decode(*g,result);
        return result;
    }
    string FarmLabel(int i) const {
        constexpr std::array<string_view,16> cn{"采矿","浇水与元素","播种与采收","牧场与喂食","果园","烹饪与冶炼","手工与锻造",
            "蛋","蜂蜜","鳞片","奶","角与绒毛","火原石","覆苔土","核心与零件","元素砂"};
        constexpr std::array<string_view,7> jp{"採鉱","水やり・元素","種まき・収穫","世話・給餌","果樹園","調理・製錬","手工・鍛造"};
        constexpr std::array<string_view,16> en{"Mining","Watering & elements","Sowing & harvest","Tending & feed","Orchard","Cooking & smelting",
            "Craft & forge","Egg","Honey","Scales","Milk","Horn & fluff","Fire ore","Mossy soil","Cores & parts","Elemental sand"};
        if (lang==3) return string(en[i]);
        if (lang==2) return string(i<7?jp[i]:web::farmplan::goods[i-7]);
        return Ink(cn[i]);
    }
    string FarmTip(int i) const {
        switch (i) {
        case 0:return say("风铜矿样例中，采矿间隔缩短Ⅱ参考 57 分，Ⅲ参考 54 分。Ⅲ达到 50 分也可先留。",
            "風銅礦樣例中，採礦間隔縮短Ⅱ參考 57 分，Ⅲ參考 54 分。Ⅲ達 50 分也可先留。",
            "風銅鉱の目安は採鉱間隔短縮Ⅱで評価 57、Ⅲで 54。Ⅲなら 50 も候補。");
        case 1:return say("浇水看成熟时间，祭坛看水素材翻倍，元素炉看加工速度或返还。换属性时换掉祭坛这只。",
            "澆水看成熟時間，祭壇看水素材加倍，元素爐看加工速度或返還。換屬性時替換祭壇這隻。",
            "水やりは成熟時間、祭壇は水素材の倍増、石炉は時間短縮か返還で比較。祭壇の属性に合わせて交代。");
        case 2:return say("分开负责播种与采收。前者缩短成熟时间，后者增加种子。",
            "分開負責播種與採收。前者縮短成熟時間，後者增加種子。","種まきは成熟までの時間、収穫は種の追加で選びます。");
        case 3:return say("一只管牧场效率，一只看投喂产出间隔或翻倍。两只都算工作位。",
            "一隻管牧場效率，一隻看餵食產出間隔或加倍。兩隻都算工作位。","牧場は効率、給餌は間隔と倍増。どちらも作業用に数えます。");
        case 4:return say("区域首领。比较伐木间隔和双倍产出。","區域首領。比較伐木間隔和雙倍產出。","地域ボス。伐採の間隔と倍増を比較。");
        case 5:return say("按最常开的灶台或冶炼设施选对应天赋。","按常用的灶台或冶煉設施選對應天賦。","調理と製錬のどちらをよく使うかで選択。");
        default:return say("作者连续加工试算以 70 分为基准，65 分约为 91%，68 分约为 96%。",
            "作者連續加工試算以 70 分為基準，65 分約為 91%，68 分約為 96%。","連続加工の参考値は鍛造評価 70 に対して、65 で約 91%、68 で約 96%。");
        }
    }
    string FarmStart(CombatFields v,int node) const {
        v[web::farmplan::Start]=node;
        return DraftURL("roster",v,"orchard");
    }
    string FarmMap(const web::farmplan::Profile& profile,CombatFields v) const {
        namespace fp=web::farmplan;
        auto selected=f;
        selected.page=1;selected.entry=0;selected.q.clear();selected.survey={};
        selected.plan.mode="roster";selected.plan.values=v;
        auto& map=selected.survey;
        map.plane=100+v[fp::Zone];map.base="jp";map.layer="kibo";map.route=true;map.start=v[fp::Start];
        maps::Sheet custom;
        string out="<section id=orchard class=survey><h3>"+say("捕捉路线","捕捉路線","捕獲ルート")+
            "</h3><nav class=atlas-links>";
        for (int k:{0,1}) {
            v[fp::Zone]=k;v[fp::Start]=0;
            auto name=data.world?Location(100000+1000*k,true):string(k?"フリス":"芽吹の谷");
            custom.names.emplace(100+k,name);
            out+=Choice(DraftURL("roster",v,"orchard"),Escape(name),map.plane==100+k);
        }
        out+="</nav>";
        for (int i=0;i<16;++i) {
            int plane=(i<7 || i==14)?101:100;
            if (plane!=map.plane || !profile.x[i] || !profile.y[i]) continue;
            maps::Pin p;
            p.object=fp::units[i].id;p.layer=maps::Kibo;p.plane=plane;p.x=profile.x[i];p.y=profile.y[i];
            p.key="farm-"+to_string(p.object);p.name=PetTitle(p.object);p.kind="farm";
            custom.pins.push_back(std::move(p));
        }
        if (custom.pins.size()!=8)
            return out+"<p>"+say("点位更新中，可从每种奇波查看已核实的地图。","地點更新中，可從各奇波查看現有地圖。",
                "地点を確認中です。各キボの図鑑で別の地図を確認できます。")+"</p></section>";
        maps::Set spots;
        for (auto& p:custom.pins) maps::Include(spots,p);
        out+="<p>"+say("每个名字取一个候选点。点下方名字可让路线从它开始，更多位置在各自图鉴内。",
            "每個名字取一個候選地點。點下方名字可讓路線從它開始，更多位置在各自圖鑑內。",
            "各種につき 1 地点を掲載。名前を選ぶと出発地点になります。ほかの場所は各図鑑へ。")+"</p><nav class=atlas-links>";
        for (auto& p:custom.pins) {
            int node=spots.at({p.x,p.y}).node;
            out+=Choice(FarmStart(selected.plan.values,node),Escape(p.name),map.start==node);
        }
        out+="</nav>"+MapDeck(selected,&custom,spots)+
            "<button type=button hidden data-route-png>"+say("保存路线图","儲存路線圖","ルート画像を保存")+"</button>"+
            "<small class=atlas-meta>Project ALE · JP</small></section>";
        return out;
    }
    string FarmJump(int id) const {
        auto ix=web::farmplan::Index(id);
        if (ix<0) return {};
        auto v=toolbox::Initial(toolbox::farmRoster);
        v[web::farmplan::Zone]=(ix<7 || ix==14);
        return Choice(DraftURL("roster",v,"yard-"+to_string(id)),FarmTitle(),false);
    }
    string FarmOutputs(int id) const {
        std::size_t source=lang==2?journey::RanchJP:journey::RanchEN;
        auto& s=data.journey.shelf[source];
        string result;
        if (s) for (auto& r:s->rows) {
            if (std::any_of(r.details.begin(),r.details.end(),[&](auto& d){return BackMatch("kibo",id,{},d);}))
                result+=Choice(TravelLink(source,r),Escape(ArticleName(source,r)),false);
        }
        return result;
    }
    string FarmRoster() const {
        namespace fp=web::farmplan;
        auto v=f.plan.calculated?f.plan.values:toolbox::Initial(toolbox::farmRoster);
        auto profile=FarmData();
        auto p=fp::Make(profile,v);
        string out="<section id=yard><header><h2>"+FarmTitle()+"</h2><nav class=atlas-links>"+
            Choice("#yard-work",say("工作","工作","作業"),false)+Choice("#grazing",say("放牧","放牧","放牧"),false)+
            Choice("#orchard",say("捕捉路线","捕捉路線","捕獲ルート"),false)+
            Choice(StaffBranch(0,0,3),StaffTitle(),false)+Choice(AtlasUrl(f,"ranch"),Label("ranch"),false)+
            Choice(AtlasUrl(f,"farm"),Label("farm"),false)+"</nav></header>";
        out+="<p>"+say("这里采用 Project ALE 的农园搭配示例。先补齐常用岗位，再对照同种奇波的天赋与资质。下方的放牧只数另算。",
            "依 Project ALE 的農園搭配舉例。先補常用職缺，再比較同種奇波的天賦和資質。下方的放牧數量另計。",
            "フリス到達後の配置例です。まず普段使う施設を埋め、同じ種類の適性と才能を比較します。放牧分は別に計算します。")+"</p>";
        ListByName pens,goals;
        for (int i=0;i<3;++i)
            pens.emplace_back(to_string(fp::spaces[i])+say(" 格"," 格"," 枠")+(i?" · Lv."+to_string(profile.levels[i-1]):""s),i);
        for (int i=7;i<16;++i) goals.emplace_back(FarmLabel(i),i-6);
        auto check=[&](int col,string key,string name){
            return "<label><input type=checkbox name="+key+" value=1"+(v[col]?" checked"s:""s)+">"+name+"</label>";
        };
        auto submit=say("核对缺口","核對缺口","不足を確認");
        out+="<form class=\"tool-form yard-form\" method=get action=\"/atlas#tally\">"+
            ToolInputs("roster")+Hidden("plot",to_string(v[fp::Zone]))+Hidden("first",to_string(v[fp::Start]))+
            "<div class=yard-select>"+DraftSelect("pen",v[fp::Size],say("放牧空位","放牧空位","放牧枠"),pens,{},false)+
            DraftSelect("goods",v[fp::Focus],say("优先补充","優先補充","優先素材"),goals,say("按原方案","依原方案","基本配置"))+
            "</div><div class=yard-pair>"+check(fp::Forge,"forge",say("手工和锻造同时开","手工和鍛造同時開","手工と鍛造を並行"))+
            check(fp::Water,"water",say("停用水祭坛","暫停水祭壇","水の祭壇なし"))+
            "<button type=submit>"+submit+"</button>"+Choice(ToolAddress("roster"),say("重置","重設","リセット"),false)+"</div>"+
            "<section id=tally><dl>";
        auto report=[&](const string& label,int value){
            out+="<div><dt>"+label+"</dt><dd>"+to_string(value)+"</dd></div>";
        };
        report(say("工作","工作","作業"),p.workers);
        report(say("放牧","放牧","放牧"),fp::spaces[v[fp::Size]]);
        report(say("合计","合計","合計"),p.total);
        report(say("可上岗","可上工","配置可能"),p.ready);
        report(say("待补","待補","不足"),p.missing);
        out+="</dl>";
        if (p.missing) {
            out+="<nav class=yard-missing>";
            for (int i=0;i<16;++i) if (p.gap[i]) {
                auto id=fp::units[i].id;
                out+=Choice("#yard-"+to_string(id),Escape(PetTitle(id))+" ×"+to_string(p.gap[i]),false);
            }
            out+="</nav>";
        }
        out+="<p class=atlas-meta>"+say("每只只计一个位置。持有量只用来算缺口，会写入本页地址。专职孵化或替换成其他属性的岗位请另留名额。",
            "每隻只算一個位置。持有數供試算，會寫入本頁網址。專職孵化及替換成其他屬性的工作請另留名額。",
            "1 匹を 1 枠とし、入力した所持数は URL に含まれます。孵化や別属性での担当は個別に確保してください。")+"</p></section>";
        for (int i=0;i<16;++i) {
            auto unit=fp::units[i];
            auto id=unit.id;
            if (i==0) out+="<h3 id=yard-work>"+say("七种工作奇波","七種工作奇波","作業用 7 種")+"</h3>";
            if (i==7) {
                out+="<h3 id=grazing>"+say("九种放牧产出","九種放牧產出","放牧用 9 系統")+"</h3><p>"+
                    (v[fp::Focus]?say("每组先放一只，剩下的位置都补给所选的素材。这是本站试排方案。",
                    "每組先放一隻，其餘位置全給所選素材。這是本站的試排方案。","各系統に 1 匹を置き、残りを優先素材に割り当てる当サイトの試算です。"):
                    say("初始空位多留给蛋、蜂蜜和鳞片。18 和 36 格按九组均分。",
                    "初始空位多留給蛋、蜂蜜和鱗片。18 和 36 格按九組均分。","初期配置は卵・ハチミツ・鱗を多めに。18 枠と 36 枠は均等配分です。"))+"</p>";
            }
            auto branch=v;branch[fp::Zone]=(i<7 || i==14);
            auto start=profile.x[i] && profile.y[i]?profile.x[i]*10001+profile.y[i]+1:0;
            auto owned=say("已有","已有","所持");
            out+="<section class=yard-unit id=yard-"+to_string(id)+"><div>"+Member(id)+"<strong>"+FarmLabel(i)+" × "+
                to_string(p.need[i])+"</strong></div><div><label>"+owned+"<input type=number inputmode=numeric min=0 max=999 name="+
                string(toolbox::farmRoster[fp::IndexOwned+i].key)+" value="+to_string(v[fp::IndexOwned+i])+" aria-label=\""+
                Escape(PetTitle(id))+" · "+owned+"\"></label><span>"+
                (p.gap[i]?say("缺 ","缺 ","不足 ")+to_string(p.gap[i]):p.extra[i]?say("余 ","餘 ","余り ")+to_string(p.extra[i]):
                 say("正好","正好","充足"))+"</span></div><div>";
            if (i<7) out+="<p>"+FarmTip(i)+"</p>";
            if (i==7) out+="<p class=atlas-meta>"+say("这里选图鉴 13 号。13A 另列，不合并两者的工作资质。",
                "此處選圖鑑 13 號。13A 另列，不合併兩者的工作資質。","No.13 と 13A は適性が異なるため別に扱います。")+"</p>";
            out+="<nav class=atlas-links>";
            if (start) out+=Choice(FarmStart(branch,start),say("从这里出发","從這裡出發","ここから出発"),false);
            out+=Choice(StaffBranch(0,id),StaffTitle(),false);
            if (i>=7) out+=FarmOutputs(id);
            else out+=Choice(StaffBranch(unit.role+1,0,2),JobLabel(unit.role)+say("候选","候選","候補"),false);
            auto daily=TopicFilter(f,3);daily.species=id;
            out+=Choice(Url(daily,"view"),say("野外日报","野外日報","フィールド日報"),false)+"</nav></div></section>";
        }
        out+="<div class=yard-pair><button type=submit>"+submit+"</button>"+
            Choice(StaffBranch(0,0,3),say("将基础工作名单带入排班","帶入基本工作名單","基本の作業用キボを配置へ"),false)+
            Choice(ToolAddress("make"),MakeName(),false)+Choice(AtlasUrl(f,"work"),Label("work"),false)+"</div></form>";
        return out+FarmMap(profile,v)+"</section>";
    }
