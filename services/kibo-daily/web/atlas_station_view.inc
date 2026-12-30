    using Roster=std::map<int,station::Scores>;
    string StaffTitle() const {return say("家园排班","家園排班","農園の配置");}
    string StaffBranch(int role=0,int pet=0,int scenario=0,int world=4) const {
        auto v=toolbox::Initial(toolbox::placement);
        v[0]=world;v[1]=role;v[2]=pet;v[3]=scenario;
        return DraftURL("staff",v,scenario?"picks":"staff");
    }
    string JobLabel(int col) const {
        auto& value=station::roles[col];
        return lang==3?string(value.en):say(value.cn,value.tw,value.ja);
    }
    Roster StaffProfiles(int world) const {
        Roster profiles;
        auto preferred=StaffEdition();
        for (std::size_t i:{preferred,std::size_t(preferred==journey::StaffJP?journey::StaffEN:journey::StaffJP)}) {
            auto& book=data.journey.shelf[i];
            if (!book) continue;
            for (auto& entry:book->rows) if (entry.key.starts_with("job-")) {
                for (auto& v:entry.details) if (v.work && station::Species(v.id) && v.id>0) {
                    int column=station::Column(v.work->job);
                    if (column<0) continue;
                    int value=station::Score(v.work->best[std::min(4,world)-1]);
                    if (value<0) continue;
                    auto& fields=profiles.try_emplace(v.id,station::None()).first->second;
                    if (fields[column]<0) fields[column]=value;
                }
            }
        }
        return profiles;
    }
    static string StaffName(int index) {
        return (index>=0 && index<9?"0"s:""s)+to_string(index+1);
    }
    station::Party StationStart(const CombatFields& v,const Roster& refs) const {
        station::Party p;p.world=v[0];
        int chosen=v[1]?v[1]-1:0;
        if (v[2]) {
            p.list.push_back({v[2],station::None(),true});
            if (!v[1] && refs.contains(v[2])) {
                auto& a=refs.at(v[2]);
                chosen=int(std::max_element(a.begin(),a.end())-a.begin());
            }
        } else if (v[3]==1) {
            p.list.resize(2);
            p.list[0].scores[0]=500;p.list[0].scores[2]=400;p.list[1].scores[0]=400;
        } else if (v[3]==3) {
            auto profile=FarmData();
            for (std::size_t i=0;i<web::farmplan::staff;++i)
                for (int j=0;j<profile.base[i];++j)
                    p.list.push_back({web::farmplan::units[i].id,station::None(),true});
            p.slots={station::Slot{2,profile.base[0],0},{8,1,0},{7,profile.base[1]-1,1},
                {0,profile.base[2],0},{6,profile.base[3],0},{1,profile.base[4],0},
                {9,profile.base[5],1},{11,profile.base[6],1},{10,0,1},{4,0,1}};
            return p;
        } else if (v[3]==2) {
            for (auto& [id,a]:refs) if (a[chosen]>=0) p.list.push_back({id,station::None(),true});
            if (p.list.size()>station::Limit) {p.list.clear();p.problem="limit";}
        }
        std::vector<int> order{chosen};
        if (!v[2] && v[3]!=2 && chosen!=2) order.push_back(2);
        if (data.matches) for (auto& link:data.matches->links) {
            if (link.site->key!="ale" || link.page->path!=station::Page || !link.note) continue;
            auto& rows=link.note->fields;
            for (auto i=station::Categories;i<rows.size();++i) {
                auto col=station::Count(rows[i].second,int(station::Categories))-1;
                if (col>=0 && std::find(order.begin(),order.end(),col)==order.end()) order.push_back(col);
            }
            break;
        }
        for (int i=0;i<int(station::Categories);++i) if (std::find(order.begin(),order.end(),i)==order.end()) order.push_back(i);
        for (int i=0;i<int(station::Facilities);++i) {
            int slots=i==0?(v[3]==2?3:1):i==1 && !v[2] && !v[1] && v[3]!=2?1:0;
            p.slots[i]={order[i],slots,1};
        }
        return p;
    }
    string PlacementNav(const station::Party& p,const Roster& references) const {
        int total=0;
        for (auto site:p.slots) total+=site.space;
        string text="<header class=posting-head><div><h2>"+StaffTitle()+"</h2><p>"+
            say("候选 ","候選 ","候補 ")+"<b>"+to_string(p.list.size())+"</b> / 200　"+
            say("需求 ","需求 ","必要枠 ")+"<b>"+to_string(total)+"</b>　"+
            say("图鉴 ","圖鑑 ","図鑑 ")+to_string(references.size())+"</p></div>";
        int first=0;
        for (auto& m:p.list) if (m.species && atlas::Find(data.pets,m.species,f.region)) {first=m.species;break;}
        if (first) text+=Portrait(f,first,100,true);
        text+="</header><nav class=\"atlas-links trial-jump\">"+
            Choice(ToolAddress("roster"),FarmTitle(),false)+Choice("#picks",say("排班结果","排班結果","配置結果"),false)+Choice("#postings",say("设施与空位","設施與空位","施設・枠数"),false)+
            Choice("#recruit",say("添加奇波","增加奇波","キボを追加"),false)+Choice("#crew",say("编辑名单","編輯名單","一覧の編集"),false)+
            Choice("#hiring",say("查工种","查工種","適性を調べる"),false)+"</nav>";
        return text;
    }
    string StationOptions(const station::Party& p) const {
        ListByName jobs,tiers{{say("优先","優先","最優先"),1},{say("常规","一般","通常"),2},{say("稍后","稍後","後回し"),3}},worlds;
        for (int n=0;n<int(station::Categories);++n) jobs.emplace_back(JobLabel(n),n+1);
        for (int n=1;n<=7;++n) worlds.emplace_back(to_string(n),n);
        string out="<section id=postings><h3>"+say("设施与空位","設施與空位","施設と必要枠")+"</h3><p class=atlas-meta>"+
            say("同一工种可以设多处。填 0 暂停该设施。每组先看能到岗几只，再看该组总分。高优先组先选，其他组可能因此缺人。",
                "同一工種可以設多處。填 0 停用該設施。每組先看能到崗幾隻，再看該組總分。高優先組先選，其他組可能因此缺人。",
                "同じ作業を複数の施設に指定できます。0 枠は対象外です。優先度ごとに配置数、次に評価合計を最大にします。優先度の低い施設に空きが出る場合があります。")+"</p>";
        out+="<div class=post-level>"+DraftSelect("world",p.world,say("世界等级","世界等級","ワールドレベル"),worlds,{},false)+
            "<small>"+say("4–7 共用同档估值。手填实测分不随等级变。","4–7 共用同檔估值。手填實測分不隨等級變。",
            "4～7 の推定値は共通です。手入力の評価は変わりません。")+"</small></div>";
        int start=2;
        for (int i=2;i<int(station::Facilities);++i) if (p.slots[i].space) start=i+1;
        for (int i=0;i<int(station::Facilities);++i) {
            if (i==start) out+="<details class=extra-posts><summary>"+say("展开其他设施","展開其他設施","施設を追加")+" · "+to_string(10-start)+"</summary>";
            auto& s=p.slots[i];
            auto id=to_string(i+1);
            out+="<fieldset class=post-line><legend>"+say("设施 ","設施 ","施設 ")+StaffName(i)+"</legend><div>"+
                DraftSelect("job"+id,s.role+1,say("工种","工種","作業"),jobs,{},false)+
                "<label><span>"+say("空位","空位","枠数")+"</span><input type=number inputmode=numeric name=slots"+id+
                " required min=0 max=12 value="+to_string(s.space)+"></label>"+
                DraftSelect("tier"+id,s.priority+1,say("优先度","優先度","優先度"),tiers,{},false)+"</div></fieldset>";
        }
        if (start<10) out+="</details>";
        return out+"<button type=submit>"+say("重新排班","重新排班","再計算")+"</button></section>";
    }

    string StationRecruit(const Roster& profiles,const station::Entry* prev) const {
        ListByName opts;
        for (auto& [pet,a]:profiles) if (pet>0) opts.emplace_back(PetTitle(pet)+" · "+to_string(pet),pet);
        std::sort(opts.begin(),opts.end());
        auto sel=prev?prev->species:0;
        auto copies=prev?prev->copies:1;
        string out="<section id=recruit><h3>"+say("添加奇波","新增奇波","キボを追加")+"</h3><p class=atlas-meta>"+
            say("选图鉴种类后，可直接用参考上限排班。同种多只分别占位。要按实测值排班，只填这只可以胜任的工种，其他留空。0 分表示能上岗。",
                "選圖鑑種類後，可直接用參考上限排班。同種多隻分別佔位。要按實測值排班，只填這隻能勝任的工種，其他留空。0 分表示能上工。",
                "種類を選ぶと図鑑の参考上限で計算します。同種も別々に配置。実測値を使う場合は可能な作業だけ入力します。0 点でも配置できます。")+
            "</p><div class=worker-choice>"+DraftSelect("pickpet",sel,Label("kibo"),opts,say("自定义评分","自訂評分","評価を手入力"))+
            "<label><span>"+say("数量","數量","匹数")+"</span><input type=number inputmode=numeric min=1 max=200 required name=copies value="+to_string(copies)+"></label></div>";
        out+="<details class=worker-marks"s+(prev && std::any_of(prev->scores.begin(),prev->scores.end(),[](auto& x){return !x.empty();})?" open":"")+
            "><summary>"+say("按实测分值排班","依實測分值排班","実測値を指定")+"</summary><div>";
        for (int i=0;i<int(station::Categories);++i) {
            auto n=to_string(i+1);
            out+="<label><span>"+n+" · "+JobLabel(i)+"</span><input name=rate"+n+
                " type=number inputmode=decimal min=0 step=0.01 max=10000"+
                (prev && !prev->scores[i].empty()?" value=\""+Escape(prev->scores[i])+"\"":""s)+"></label>";
        }
        return out+"</div></details><button type=submit name=insert value=1>"+say("加入并排班","加入並排班","追加して配置")+"</button></section>";
    }
    string StationMember(const station::Member& m,int pos,bool portrait) const {
        string who=m.species?(atlas::Find(data.pets,m.species,f.region)?PetAnchor(m.species,portrait):"#"+to_string(m.species)):
            say("自定义","自訂","手入力");
        return "<span class=post-who><small>№ "+StaffName(pos)+"</small>"+who+"</span>";
    }
    string StationResult(const station::Party& p,const station::Plan& plan) const {
        string out="<section id=picks aria-live=polite><h3>"+say("排班结果","排班結果","配置結果")+"</h3>";
        if (!p.problem.empty()) {
            auto reason=p.problem=="limit"?say("最多 200 只。","最多 200 隻。","上限は 200 匹です。"):
                p.problem=="token"?say("请改正问号处的输入。每行一只，例如 0 1=5 3=4。","請改正問號處的輸入。每行一隻，例如 0 1=5 3=4。","「?」の部分を修正してください。1 行に 1 匹、例 0 1=5 3=4。"):
                p.problem=="line"?say("请检查编号及工种分值。","請確認編號及工種分值。","番号と評価を確認してください。"):
                p.problem=="header"?say("请粘贴完整的备份首行。","請貼上完整的備份首行。","バックアップの先頭行を確認してください。"):
                p.problem=="empty"?say("先选一种奇波，或至少填一项工种评分。","先選一種奇波，或至少填一項工種評分。","種類を選ぶか作業の評価を入力してください。"):
                say("名单中没有这个序号。","清單中沒有這個序號。","この番号は一覧にありません。");
            auto line=p.errorRow?say("第 ","第 ","")+to_string(p.errorRow)+say(" 行 · "," 行 · "," 行目 · "):""s;
            return out+"<p role=alert id=staff-error>"+line+reason+"</p>"+
                Choice(p.problem=="empty"?"#recruit":p.errorRow?"#staff-roster":"#crew",say("修改","修改","修正"),false)+"</section>";
        }
        if (p.list.empty()) return out+"<p>"+say("按家园的空位选工种，再添加一只奇波。也可以先试双岗示例，看看谁适合去采矿。",
            "按家園的空位選工種，再加入一隻奇波。也可以先試雙崗範例，看看誰適合去採礦。",
            "空き枠に合わせて作業を選び、キボを追加します。まずは 2 施設の例で採掘の担当を確認できます。")+"</p><nav class=atlas-links>"+
            Choice("#recruit",say("添加第一只","加入第一隻","1 匹目を追加"),false)+Choice(StaffBranch(0,0,1),say("试双岗示例","試雙崗範例","2 施設の例"),false)+"</nav></section>";
        int placed=0,places=0;
        for (int i=0;i<int(station::Facilities);++i) {placed+=plan.used[i];places+=p.slots[i].space;}
        out+="<p class=post-count><b>"+to_string(placed)+"</b> "+say("在岗","在崗","配置済み")+"　"+
            to_string(p.list.size()-placed)+" "+say("候补","候補","待機")+"　"+to_string(places-placed)+" "+
            say("空位","空位","空き枠")+"</p>";
        out+="<nav class=atlas-links>"+Choice("#postings",say("调整设施","調整設施","施設を変更"),false)+
            Choice("#recruit",say("添加奇波","加入奇波","キボを追加"),false)+
            Choice("#crew",say("名单与备份","名單與備份","一覧・保存"),false)+"</nav>";
        if (places==0) out+=Choice("#postings",say("设置需要的空位","設定需要的空位","必要枠を設定"),false);
        auto label=[&](int n){return n==0?say("优先","優先","最優先"):n==1?say("常规","一般","通常"):say("稍后","稍後","後回し");};
        for (int t=0;t<station::Priorities;++t) {
            bool first=true;
            for (int i=0;i<int(station::Facilities);++i) {
                auto s=p.slots[i];
                if (!s.space || s.priority!=t) continue;
                if (first) {
                    out+="<p class=post-tier><b>"+label(t)+"</b> <span>"+say("合计 ","合計 ","合計 ")+station::Figure(int(plan.total[t*2+1]))+
                        say(" 分"," 分"," 点")+"</span></p><div class=post-pairs>";
                    first=false;
                }
                out+="<article class=post-match><h4>"+StaffName(i)+" · "+JobLabel(s.role)+" <small>"+to_string(plan.used[i])+" / "+to_string(s.space)+"</small></h4>";
                for (int n=0;n<int(p.list.size());++n) if (plan.site[n]==i) {
                    auto& m=p.list[n];
                    out+="<div class=post-assigned>"+StationMember(m,n,true)+"<span><b>"+station::Figure(m.scores[s.role])+"</b><small>"+
                        (m.reference?say("参考上限","參考上限","参考上限"):say("手填","手填","入力値"))+"</small></span></div>";
                }
                if (plan.used[i]<s.space) out+="<a href=#recruit>＋ "+say("缺 ","缺 ","あと ")+to_string(s.space-plan.used[i])+
                    say(" 只"," 隻"," 匹")+"</a>";
                out+="</article>";
            }
            if (!first) out+="</div>";
        }
        return out+"<p class=atlas-meta>"+say("每只只去一处。分值用于比较同组方案，产速和产量还会受设施和天赋等影响。",
            "每隻只去一處。分值用於比較同組方案，產速和產量還會受設施與天賦等影響。",
            "1 匹につき 1 か所です。点数は同じ優先度での比較用です。生産速度や数量は施設や才能にも左右されます。")+"</p></section>";
    }

    string StationCrew(const station::Party& p,const station::Plan& plan,const station::Entry* form) const {
        string rows,out="<section id=crew><h3>"+say("编辑名单","編輯名單","一覧の編集")+" · "+to_string(p.list.size())+"</h3>";
        if (!p.list.empty() && p.problem.empty()) {
            out+="<details class=post-list"+(p.list.size()<=8?" open"s:""s)+"><summary>"+say("查看全部与候补","查看全部與候補","全員と待機中のキボ")+"</summary>";
            for (int i=0;i<int(p.list.size());++i) {
                auto& m=p.list[i];
                rows+=station::Line(m)+"\n";
                auto where=plan.site[i];
                string rates;
                for (int k=0;k<int(station::Categories);++k) if (m.scores[k]>=0) {
                    if (!rates.empty()) rates+=" · ";
                    rates+=JobLabel(k)+" "+station::Figure(m.scores[k]);
                }
                out+="<div class=worker-row><div>"+StationMember(m,i,false)+" <strong>"+
                    (where>=0?StaffName(where)+" · "+JobLabel(p.slots[where].role):say("候补","候補","待機"))+
                    "</strong><p class=atlas-meta>"+(rates.empty()?say("未收录评分，可手填","未收錄評分，可手填","評価未収録・手入力可"):
                    (m.reference?say("参考上限","參考上限","参考上限"):say("手填","手填","入力値"))+" · "+rates)+
                    "</p></div><button type=submit value="+to_string(i+1)+" name=omit aria-label=\""+
                    say("移除","移除","外す")+" "+StaffName(i)+"\">"+say("移除","移除","外す")+"</button></div>";
            }
            out+="</details>";
        } else if (form) rows=form->roster;
        out+="<details class=post-edit"s+(!p.problem.empty() || p.list.empty()?" open":"")+"><summary>"+
            say("批量填写或恢复备份","批次輸入或還原備份","一括入力・復元")+"</summary><p>"+
            say("每行一只。只填图鉴编号使用参考上限。手填示例 0 1=5 3=4 表示未选种类、耕作 5 分、采矿 4 分。恢复时用备份全文替换下框，再排班。",
                "每行一隻。只填圖鑑編號使用參考上限。手填範例 0 1=5 3=4 表示未選種類、耕作 5 分、採礦 4 分。還原時用備份全文取代下框，再排班。",
                "1 行に 1 匹。図鑑番号だけなら参考上限を使用。0 1=5 3=4 は種類未指定、農業 5 点、採掘 4 点です。復元はバックアップ全文で下欄を置き換えて再計算します。")+"</p><p class=atlas-meta>";
        for (int i=0;i<int(station::Categories);++i) out+=(i?"　"s:""s)+to_string(i+1)+" "+JobLabel(i);
        out+="</p><label><span>"+say("名单与备份","名單與備份","一覧・バックアップ")+
            "</span><textarea id=staff-roster spellcheck=false name=workers maxlength=32000 rows=6"+
            (p.errorRow?" aria-invalid=true aria-describedby=staff-error"s:""s)+" placeholder=\"0 1=5 3=4\">"+Escape(rows)+
            "</textarea></label><button type=submit>"+say("应用名单","套用名單","一覧を反映")+"</button></details>";
        return out+"<button type=submit name=backup value=1>"+say("下载排班备份","下載排班備份","バックアップを保存")+
            "</button><p class=atlas-meta>"+say("备份含等级、设施和名单。参考值随图鉴刷新，手填分数保持原值。","備份含等級、設施和名單。參考值隨圖鑑更新，手填分數保持原值。",
            "レベル・施設・一覧を保存します。参考値は図鑑更新により変わります。入力値はそのままです。")+"</p></section>";
    }
    string StationHiring(const station::Party& p,const Roster& refs) const {
        string out="<section id=hiring><h3>"+say("按工种开新方案","依工種開新方案","作業から新規作成")+"</h3><p>"+
            say("用图鉴候选试排三个空位。换方案前可先下载当前排班。",
                "用圖鑑候選試排三個空位。換方案前可先下載目前排班。",
                "図鑑の候補から 3 枠に配置します。切替前に今の配置を保存できます。")+"</p><div class=post-hiring>";
        for (int i=0;i<int(station::Categories);++i) {
            auto job=station::roles[i].source;
            auto n=std::count_if(refs.begin(),refs.end(),[&](auto& pair){return pair.second[i]>=0;});
            out+="<div><a href=\""+StaffBranch(i+1,0,n?2:0,p.world)+"\"><b>"+JobLabel(i)+"</b> "+
                (n?to_string(n):say("手填","手填","手入力"))+" →</a>";
            if (auto* role=job?JobRecord(job):nullptr)
                out+="<a href=\""+TravelLink(StaffEdition(),*role)+"\">"+say("看各档评分","看各檔評分","評価の比較")+"</a>";
            out+="</div>";
        }
        out+="</div><nav class=atlas-links>"+Choice(AtlasUrl(f,"work"),Label("work"),false)+
            Choice(AtlasUrl(f,"home"),Label("home"),false)+Choice(AtlasUrl(f,"talent"),Label("talent"),false)+
            Choice(StaffBranch(0,0,1),say("双岗示例","雙崗範例","2 施設の例"),false)+
            Choice(StaffBranch(),say("新建空白排班","新增空白排班","新規作成"),false)+"</nav>";
        return out+"<details class=atlas-skill><summary>"+say("对照实际获取时的工种评分","對照實際取得時的工種評分","入手時の実績と比較")+
            "</summary>"+LaborRoutes(f)+"</details><small class=atlas-meta>Project ALE · Ennead</small></section>";
    }
    string StationDesk() const {
        auto v=f.plan.mode=="staff"?f.plan.values:toolbox::Initial(toolbox::placement);
        auto* form=f.plan.staff.get();
        auto p=form?station::Prepare(*form,v[0]):station::Party{};
        auto refs=StaffProfiles(form?p.world:v[0]);
        if (!form) p=StationStart(v,refs);
        for (auto& m:p.list) if (m.reference && refs.contains(m.species)) m.scores=refs.at(m.species);
        auto plan=station::Optimize(p.slots,p.list);
        string out="<section id=staff>"+PlacementNav(p,refs);
        if (!form && v[3]==1 && !v[2]) out+="<p>"+say("示例用两只手填奇波。让第二只去耕作，第一只就能补上采矿。把耕作改成优先，看看排班如何变。",
            "範例用兩隻手填奇波。讓第二隻去耕作，第一隻就能補上採礦。把耕作改成優先，看看排班如何變。",
            "手入力の例です。2 匹目に農業を任せると、1 匹目が採掘に入れます。農業を最優先に変えてみましょう。")+"</p>";
        if (!form && v[3]==3) out+="<p>"+say("已带入农园工作名单，不含放牧。按图鉴工种分配，手工与锻造先按共用一只试算。天赋效果和实际分数请按持有个体调整。",
            "已帶入農園工作名單，不含放牧。依圖鑑工種分配，手工和鍛造先共用一隻。天賦效果與分數請依持有個體調整。",
            "農園の作業用キボだけを読み込みました。手工と鍛造は兼任。適性値は図鑑の目安です。手持ちに合わせて調整してください。")+"</p>";
        if (!form && v[3]==2) out+="<p>"+say("试排使用图鉴参考上限，按当前世界等级每个种类各取一只。",
            "試排使用圖鑑參考上限，依目前世界等級每個種類各取一隻。","図鑑の参考上限を使い、今のワールドレベルで各種 1 匹を候補にしました。")+"</p>";
        out+=StationResult(p,plan)+"<form class=\"tool-form post-form\" method=post autocomplete=off action=\"/atlas/placement#picks\">"+
            ToolInputs("staff")+"<p class=atlas-meta>"+say("计算时仅向本站提交这张表单，名单不写入数据库。请勿填写账号或 UID。不会操作游戏。",
                "計算時僅向本站提交這份表單，名單不寫入資料庫。請勿填入帳號或 UID。不會操作遊戲。",
                "計算用のフォームは当サイトへ送信され、一覧はデータベースに保存されません。アカウントや UID は不要です。ゲーム内の操作は行いません。")+"</p>"+
            StationOptions(p)+StationRecruit(refs,form && (!p.problem.empty() || (!form->add && !form->remove))?form:nullptr)+
            StationCrew(p,plan,form)+"</form>"+StationHiring(p,refs);
        return out+"</section>";
    }
