    using RegionLabels=std::vector<std::pair<int,string>>;
    string RegionTitle() const {return say("探索手册","探索手冊","探索手帳");}
    string ExploreBook(int district=100001,string_view mark="regions") const {
        auto v=toolbox::Initial(toolbox::regions);
        if (district) v[0]=district;
        return DraftURL("regions",v,mark);
    }
    int RegionId(string name) const {
        if (name=="弗利斯") name="弗利斯城邦";
        if (data.world) {
            for (auto& [id,p]:data.world->planes) if (LocationCN(id,true)==name) return id;
            for (auto& [id,n]:data.world->regions) if (n[0]==name) return id;
        }
        return 0;
    }
    string LocationCN(int id,bool plane=false) const {
        if (!data.world) return {};
        if (plane && data.world->planes.contains(id)) return data.world->planes.at(id).name[0];
        if (data.world->regions.contains(id)) return data.world->regions.at(id)[0];
        return {};
    }
    string RegionLabel(int id,const string& fallback) const {
        auto name=id && data.world?Location(id,id%1000==0):string{};
        return Escape(name.empty() || name.starts_with('#') ? Ink(fallback):name);
    }
    string LookupZone(const string& caption,int plane,int district=0) const {
        auto next=f;next.q.clear();next.page=1;next.entry=0;next.plan={};next.survey={};
        next.survey.base="cn";next.survey.plane=plane;next.survey.area=district;
        return Choice(MapURL(next),caption,false);
    }
    string RegionEntry(const WalkGuide& g) const {
        auto name=g.title.substr(0,g.title.find(" · "));
        auto id=RegionId(name);
        if (!id && g.sheets[0].name=="地区") for (auto& row:g.sheets[0].rows)
            if (row[0]=="所属地区") id=RegionId(row[1]);
        if (!id) return {};
        auto& part=g.sheets[0].name;
        auto where=part=="探索等级" || part=="星瞳收集"?"travel-prizes":part=="据点建设"?"travel-sites":
                   part=="探索目标"?"region-goals":"regions";
        return Choice(ExploreBook(id,where),RegionTitle()+" · "+RegionLabel(id,name)+" →",false);
    }
    string FieldTie(const WalkGuide& g) const {
        auto& key=g.sheets[0].name;
        string link;
        if (key=="地区" || key=="探索目标" || key=="探索等级" || key=="星瞳收集" || key=="据点建设")
            link=RegionEntry(g);
        else if (key=="同调属性" || key=="装备升星") link=Choice(ToolAddress("fit"),FitTitle(),false)+
            Choice(AtlasUrl(f,"gear"),Label("gear"),false);
        else if (key=="骑乘好感") link=Choice(ToolAddress("mount"),RidingTitle(),false);
        else if (key=="普通") link=Choice(ToolAddress("catch"),CatchName(),false);
        else if (key=="采集产出") link=Choice(ToolAddress("eggrun"),WalkTitle(),false)+Choice(ToolAddress("staff"),StaffTitle(),false);
        else if (key=="制作配方" || key=="锻造委托") link=Choice(ToolAddress("make"),MakeName(),false);
        return link.empty()?string{}:"<nav class=atlas-links>"+link+"</nav>";
    }
    string RegionThing(string_view label) const {
        auto sep=label.find("×");
        auto term=label.substr(0,sep);
        auto* match=readings::GuideName(*data.matches,term);
        if (!match || (match->book!="item" && match->book!="kibo" && match->book!="gear"))
            return Escape(Ink(label));
        auto name=string(match->Name(lang));
        auto result=Choice(AtlasUrl(f,match->book,match->id),Escape(name.empty()?Ink(term):name),false);
        if (sep!=label.npos) result+=Escape(label.substr(sep));
        return result;
    }
    string TravelItems(string_view list,std::map<string,std::int64_t>* totals=nullptr) const {
        string out;
        while (!list.empty()) {
            auto at=list.find('/');
            auto part=list.substr(0,at);
            if (!out.empty()) out+=" · ";
            out+=RegionThing(part);
            auto n=part.find("×");
            if (totals && n!=part.npos) (*totals)[string(part.substr(0,n))]+=readings::Number(part.substr(n+2));
            if (at==list.npos) break;
            list.remove_prefix(at+1);
        }
        return out;
    }
    string RegionRewards(const WalkGuide& g,const CombatFields& v,bool eyes) const {
        auto& rows=g.sheets.front().rows;
        auto from=std::min<int>(int(rows.size()),v[eyes?3:1]);
        const int stock=v[eyes?4:2];
        int cumulative=0,remaining=0;
        string lines;
        for (auto& row:rows) {
            auto lv=readings::Number(row[0]),cost=readings::Number(row[1]);
            cumulative+=cost;
            if (lv>from) remaining+=cost;
            auto status=lv<=from?say("已完成","已完成","済"):remaining<=stock?say("可达","可達","到達可能"):
                say("还差 ","還差 ","あと ")+Format(remaining-stock);
            lines+="<li"+(lv==from+1?" class=travel-next"s:""s)+"><div><b>Lv. "+Escape(row[0])+"</b><span>+"+
                Format(cost)+" · "+say("累计 ","累計 ","累計 ")+Format(cumulative)+"</span><strong>"+status+
                "</strong></div><p>"+TravelItems(row[2])+"</p>";
            if (row.size()>3 && row[3]!="—") lines+="<p class=atlas-meta>"+Escape(Ink(row[3]))+"</p>";
            lines+="</li>";
        }
        return "<section><h4>"+(eyes?say("星瞳","星瞳","星瞳"):say("探索经验","探索經驗","探索経験値"))+
            " · "+Format(cumulative)+"</h4><ol>"+lines+"</ol></section>";
    }
    string RegionTargets(int district,const std::vector<const WalkGuide*>& tasks) const {
        string groups,links;
        int total=0;std::int64_t xp=0;
        for (auto* guide:tasks) {
            auto& g=*guide;
            auto group=g.title.substr(g.title.find(" · ")+string_view(" · ").size());
            int count=0;
            string rows;
            for (auto& r:g.sheets.front().rows) {
                const auto units=readings::Number(r[2]),gain=readings::Number(r[1]);
                count+=units;xp+=units*gain;
                const auto& label=r[3]=="—"?r[0]:r[3];
                string checked,link=RegionThing(label);
                auto* pet=readings::GuideName(*data.matches,label,"奇波");
                if (pet && pet->book=="kibo") {
                    int id=pet->id;
                    if (auto it=Spots("kibo").find(id);it!=Spots("kibo").end() &&
                        std::any_of(it->second.begin(),it->second.end(),[&](auto& site){return site.region==district;})) {
                        auto dst=f;dst.q.clear();dst.page=1;dst.entry=id;dst.plan={};dst.survey={};
                        dst.survey.base="cn";dst.survey.plane=district/1000*1000;dst.survey.area=district;dst.survey.layer="kibo";
                        link+=" "+Choice(MapURL(dst),Label("map"),false);
                    }
                    auto reports=TopicFilter(f,3);reports.species=id;
                    link+=" "+Choice(Url(reports,"view"),say("日报","日報","日報"),false);
                }
                auto key=to_string(ArticleNumber(g.title+"|"+r[0]+"|"+r[3]));
                for (int i=1;i<=units;++i) {
                    string suffix=units==1?""s:" "+to_string(i);
                    checked+="<label><input type=checkbox data-ink="+key+"-"+to_string(i)+
                        " autocomplete=off aria-label=\""+Escape(Ink(group+" · "+label+suffix))+"\">"+suffix+"</label>";
                }
                rows+="<li style=\"--xp:"+to_string(gain)+"\"><div>"+checked+"</div><div>"+link;
                if (r[4]!="—") rows+="<small>"+Escape(Ink(r[4]))+"</small>";
                rows+="</div><span>+"+to_string(gain)+(units>1?" × "+to_string(units):""s)+"</span></li>";
            }
            total+=count;
            auto part="steps-"+to_string(total);
            links+=Choice("#"+part,Ink(group)+" · "+to_string(count),false);
            groups+="<section class=travel-group id="+part+"><h4>"+Escape(Ink(group))+" · "+to_string(count)+
                "</h4><ul>"+rows+"</ul></section>";
        }
        if (groups.empty()) return {};
        return "<section id=region-goals class=agenda data-agenda=\"regions-"+Escape(f.region)+"-"+to_string(district)+
            "\"><h3>"+say("逐项探索","逐項探索","探索リスト")+" · "+to_string(total)+"</h3>"+
            TaskSettings(false,true)+"<nav class=atlas-links>"+links+"</nav>"+groups+"<p class=travel-sum>"+say("已勾选","已勾選","チェック済み")+
            " <b></b> / "+to_string(total)+"　"+say("经验","經驗","経験値")+" <b></b> / "+
            Format(xp)+"</p><p class=atlas-meta>"+say(
                "只合计本区清单所列目标。单独核对游戏内的探索等级和星瞳，避免重复计入已领经验。",
                "只合計本區清單所列目標。請另行確認遊戲中的探索等級及星瞳，避免重複計入已領經驗。",
                "このエリアのリスト内のみの合計です。既に獲得した分を二重計上しないよう、ゲーム内の値を確認してください。")+
            "</p></section><script defer src=\"/assets/map.js?v="+web::MapRevision()+"\"></script>";
    }
    string RegionDesk() const {
        string out="<section id=regions><h2>"+RegionTitle()+"</h2>";
        if (!data.world || !data.matches || !data.matches->sources.guides)
            return out+"<p>"+say("地区资料待更新","地區資料待更新","エリア情報を更新中")+"</p></section>";
        auto v=f.plan.calculated?f.plan.values:toolbox::Initial(toolbox::regions);
        using Guides=std::map<string,const WalkGuide*>;
        Guides areas,rewards;
        std::map<int,std::vector<const WalkGuide*>> goals;
        std::map<string,const WalkGuide*> stations;
        for (auto& [key,rev]:data.matches->sources.guides->cards) {
            if (key.first!="nod" || rev->guide.sheets.empty()) continue;
            auto& g=rev->guide;
            auto& kind=g.sheets.front().name;
            if (kind=="地区") areas[g.title]=&g;
            if (kind=="据点建设") stations[g.title]=&g;
            if (kind=="探索目标") {
                int id=RegionId(g.title.substr(0,g.title.find(" · ")));
                if (id) goals[id].push_back(&g);
            }
            if (kind=="探索等级" || kind=="星瞳收集")
                rewards[to_string(RegionId(g.title.substr(0,g.title.find(" · "))))+kind]=&g;
        }
        if (goals.empty()) return out+"<p>"+say("探索目标待核对","探索目標待核對","探索目標を確認中")+"</p></section>";
        auto found=goals.find(v[0]);
        if (found==goals.end()) found=goals.lower_bound(v[0]/1000*1000);
        if (found==goals.end() || found->first/1000!=v[0]/1000) found=goals.begin();
        auto district=found->first,plane=district/1000*1000;
        if (v[0]/1000!=plane/1000) v=toolbox::Initial(toolbox::regions);
        v[0]=district;
        const auto local=LocationCN(district);
        auto& tasks=found->second;
        auto title=RegionLabel(district,local);
        std::sort(tasks.begin(),tasks.end(),[](auto* a,auto* b){
            if (a->Rows()!=b->Rows()) return a->Rows()<b->Rows();
            return a->title<b->title;
        });
        out+="<p class=atlas-meta>"+Credit("Nod Wiki · CN")+" · "+say(
            "按简中公开资料整理。地区与目标按名称核对，更新中断时保留上一次可用资料。",
            "依簡中公開資料整理。按名稱核對地區和目標，更新中斷時保留前次可用資料。",
            "中国語版の資料です。名前でエリアと目標を照合し、取得できない間は前回の資料を表示します。")+"</p>";
        int last=0;
        for (auto& [id,available]:goals) {
            auto p=id/1000*1000;
            if (last!=p) {
                if (last) out+="</nav>";
                last=p;
                out+="<nav class=atlas-links><b>"+RegionLabel(p,LocationCN(p,true))+"</b>";
            }
            auto dest=plane==p?v:toolbox::Initial(toolbox::regions);dest[0]=id;
            out+=Choice(DraftURL("regions",dest,"regions"),RegionLabel(id,LocationCN(id)),id==district);
        }
        out+="</nav><h3>"+title+"</h3>";
        if (auto i=areas.find(local);i!=areas.end()) {
            string children;
            for (auto& row:i->second->sheets[0].rows) if (row[0]=="下辖地区") {
                if (!children.empty()) children+=" · ";
                children+=RegionLabel(RegionId(row[1]),row[1]);
            }
            if (!children.empty()) out+="<p>"+children+"</p>";
        }
        out+="<nav class=atlas-links>"+LookupZone(Label("map"),plane,district)+
            Choice(TrailURL(plane),WalkTitle(),false)+Choice("#region-goals",say("探索清单","探索清單","リスト"),false)+
            Choice("#travel-sites",say("据点材料","據點材料","拠点素材"),false)+
            Choice("#travel-prizes",say("等级与星瞳","等級與星瞳","報酬"),false)+
            Choice("#travel-places",say("全部地区","全部地區","全エリア"),false)+"</nav>";
        out+=RegionTargets(district,tasks);
        string siteList;
        std::map<string,std::int64_t> cost;
        for (auto& [key,g]:stations) if (key.starts_with(local+" · ")) {
            auto site=key.substr(local.size()+string_view(" · ").size());
            for (auto& row:g->sheets.front().rows) {
                siteList+="<li><strong>"+Escape(Ink(site))+" · Lv."+Escape(row[0])+"</strong><span>"+
                    TravelItems(row[1],&cost)+"</span></li>";
            }
        }
        out+="<section id=travel-sites><h3>"+title+" · "+say("建设据点","建設據點","拠点建設")+"</h3><ul class=walk-trade>"+
            siteList+"</ul><p>"+say("本区所列材料合计","本區所列材料合計","掲載素材の合計");
        for (auto& [key,number]:cost) out+=" · "+RegionThing(key)+" × "+Format(number);
        out+="</p><nav class=atlas-links>"+Choice(ToolAddress("make"),MakeName(),false)+
            Choice(ToolAddress("staff"),StaffTitle(),false)+"</nav></section>";
        auto prize=[&](bool stars)->const WalkGuide* {
            auto p=rewards.find(to_string(plane)+(stars?"星瞳收集":"探索等级"));
            return p==rewards.end()?nullptr:p->second;
        };
        auto* xp=prize(false);auto* stars=prize(true);
        int maxLv=xp?int(xp->sheets.front().rows.size()):0;
        int maxEyes=stars?int(stars->sheets.front().rows.size()):0;
        v[1]=std::min(v[1],maxLv);v[3]=std::min(v[3],maxEyes);
        auto values=[](int n){ListByName a;for(int i=0;i<=n;++i)a.emplace_back("Lv. "+to_string(i),i);return a;};
        out+="<section id=travel-prizes><h3>"+RegionLabel(plane,LocationCN(plane,true))+" · "+
            say("等级与星瞳","等級與星瞳","レベルと星瞳")+"</h3><p>"+
            say("填入已领的档位和当前尚未消耗的数量，算到每个档位还差多少。",
                "填入已領的檔位和目前尚未消耗的數量，計算到各檔還差多少。",
                "受け取り済みの段階と未使用分を入力すると、次の段階までの不足分を確認できます。")+
            "</p><form method=get class=tool-form action=\"/atlas#travel-prizes\">"+ToolInputs("regions")+
            Hidden("sector",to_string(district))+"<fieldset><legend>"+say("当前进度","目前進度","現在の進捗")+"</legend><div>"+
            DraftSelect("reached",v[1],say("已领探索等级","已領探索等級","受取済み探索Lv."),values(maxLv),{},false)+
            ToolField(v,2,say("剩余经验","剩餘經驗","残り経験値"),toolbox::regions)+
            DraftSelect("stareye",v[3],say("已领星瞳等级","已領星瞳等級","受取済み星瞳Lv."),values(maxEyes),{},false)+
            ToolField(v,4,say("持有星瞳","持有星瞳","所持する星瞳"),toolbox::regions)+
            "</div></fieldset><div><button type=submit>"+say("计算差额","計算差額","計算")+"</button>"+
            Choice(ExploreBook(district,"travel-prizes"),say("重置","重設","リセット"),false)+
            "</div></form><div class=travel-rewards>";
        if (xp) out+=RegionRewards(*xp,v,false);
        if (stars) out+=RegionRewards(*stars,v,true);
        out+="</div></section><section id=travel-places><h3>"+say("地区索引","地區索引","エリア一覧")+" · "+
            to_string(areas.size())+"</h3><ul class=walk-trade>";
        for (auto& [n,g]:areas) {
            auto id=RegionId(n);int parent=0;
            string detail;
            for (auto& r:g->sheets[0].rows) if (r[0]!="下辖地区") {
                if (!detail.empty()) detail+=" · ";
                if (r[0]=="所属地区") {parent=RegionId(r[1]);detail+=RegionLabel(parent,r[1]);}
                else detail+=Escape(Ink(r[1]));
            }
            auto caption=RegionLabel(id,n);
            if (id && goals.contains(id)) caption=Choice(ExploreBook(id),caption,false);
            else if (parent && goals.contains(parent))
                caption=Choice(ExploreBook(parent),caption,false);
            else if (id && (id==100000 || id==101000 || id==200000))
                caption=LookupZone(caption,id);
            out+="<li><strong>"+caption+"</strong><span>"+detail+"</span></li>";
        }
        return out+"</ul>"+Choice("#regions",RegionTitle()+" ↑",false)+"</section></section>";
    }
