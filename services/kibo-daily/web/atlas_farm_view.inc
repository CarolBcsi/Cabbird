    string SourcePath(std::size_t i,string_view key) const {
        return Link(journey::sources[i].book,0,JourneySite(i),key);
    }
    const journey::Entry* TitleKey(std::size_t channel,string_view key) const {
        if (auto& list=data.journey.shelf[channel])
            for (const auto& x:list->rows) if (x.key==key) return &x;
        return nullptr;
    }
    std::size_t StaffEdition() const {return lang==3?journey::StaffEN:journey::StaffJP;}
    std::size_t EstateEdition() const {return lang==2?journey::EstateJP:journey::EstateCN;}
    std::size_t StudyEdition() const {return lang==3?journey::StudyEN:journey::StudyJP;}
    string LevelsJump(bool pet) const {
        const auto site=StudyEdition();
        auto key=pet?"kibo":"character";
        if (!TitleKey(site,key)) return {};
        return "<nav class=atlas-links>"+Choice(SourcePath(site,key),
            say("计算升级所需经验","計算升級所需經驗","レベルアップに必要な経験値")+" →",false)+"</nav>";
    }
    int FruitId(const journey::Entry& row) const {
        if (row.icon.empty() || row.details.empty() || row.details.back().section!="@fruit") return 0;
        int found=0;
        if (const auto& p=data.library.guide[StudyEdition()==journey::StudyJP][library::Item])
            for (const auto& [id,x]:p->rows) if (x.icon==row.icon && x.name==row.details.back().label) {
                if (found) return 0;
                found=id;
            }
        return found;
    }
    string GrowthSheet(const journey::Entry& row) const {
        const bool fruit=row.details.back().section=="@fruit";
        const int total=static_cast<int>(row.details.size())-(fruit?1:0);
        if (total<2) return {};
        const int left=f.studyFrom?f.studyFrom:1,right=f.studyTo?f.studyTo:total;
        auto box=[&](const string& name,int level,const string& title) {
            return "<label>"+title+"<input type=number inputmode=numeric name="+name+" min=1 max="+
                to_string(total)+" required value="+to_string(level)+"></label>";
        };
        auto extra=[&] {
            auto props=Hidden("region",f.region)+Hidden("book","study")+Hidden("ref",row.key)+Hidden("list","guide")+ViewFields(f);
            if (!f.edition.empty()) props+=Hidden("edition",f.edition);
            if (!f.q.empty()) props+=Hidden("q",f.q);
            if (f.atlasPick) props+=Hidden("pick",(f.atlasPick<0?"a"s:""s)+to_string(std::abs(f.atlasPick)));
            return props;
        };
        string out="<section class=study-leaf id=levels><form method=get class=study-form action=\"/atlas#levels\">"+extra()+
            box("lv",left,say("当前等级","目前等級","現在のレベル"))+
            box("target",right,say("目标等级","目標等級","目標レベル"))+
            "<label>"+say("本级已有经验","本級已有經驗","現在の経験値")+
            "<input type=number min=0 max=10000000 inputmode=numeric name=earned value="+to_string(f.studyEarned)+
            "></label><button>"+say("计算","計算","計算する")+"</button></form>";
        const auto& levels=row.details;
        const auto& a=levels.at(static_cast<std::size_t>(std::clamp(left,1,total)-1));
        const auto& b=levels.at(static_cast<std::size_t>(std::clamp(right,1,total)-1));
        const auto num=[](const string& s) {return library::detail::Positive(s);};
        if (left>right || right>total || left>total) out+="<p role=alert>"+say(
            "目标等级应在当前等级与资料上限之间。","目標等級應介於目前等級與資料上限之間。",
            "現在のレベル以上、掲載上限までの目標を選んでください。")+"</p>";
        else if (f.studyEarned && (a.value.empty() || f.studyEarned>=num(a.value)))
            out+="<p role=alert>"+say("本级已有经验应小于升级所需经验。","本級已有經驗應小於升級所需經驗。",
                "現在の経験値は次のレベルに必要な値未満で入力してください。")+" "+a.value+"</p>";
        else {
            int need=std::max(0,num(b.section)-num(a.section)-f.studyEarned);
            out+="<div class=study-sum><span>Lv."+to_string(left)+" → Lv."+to_string(right)+"</span><strong>"+
                 to_string(need)+" EXP</strong>";
            if (b.id>0) out+="<span>"+say("玩家等级","玩家等級","プレイヤー")+" Lv."+to_string(b.id)+"</span>";
            out+="</div>";
            if (row.key=="character" && need>0 && need<=999999999) {
                auto v=toolbox::Initial(toolbox::experience);
                v[0]=left;v[1]=right;v[2]=f.studyEarned;
                // Different guide editions can use a different level curve.
                // Carry the exact displayed total when the curves disagree.
                const auto regional=toolbox::Crystals(v,CharacterCurve());
                if (!regional.valid || regional.need!=need) v[3]=need;
                out+="<nav class=atlas-links>"+Choice(DraftURL("xp",v),
                    say("用这份经验算结晶","用這份經驗算結晶","この経験値から結晶数を計算")+" →",false)+"</nav>";
            }
            if (fruit) {
                auto& ticket=row.details.back();
                auto amount=num(ticket.value);
                if (amount>0) {
                    const int id=FruitId(row);
                    auto info=MaterialRef(library::Item,id,ticket.label);
                    string name=Escape(ticket.label);
                    if (id && lang<2) if (auto* r=library::Find(Sheet("table"),library::Item,id))
                        name=Escape(Ink(r->name));
                    out+="<p class=study-fruit>"+Photo(JourneyImage(StudyEdition(),row),52)+
                        (info.href.empty()?name:Choice(info.href,name,false))+" × "+
                        to_string((need+amount-1)/amount)+" · "+to_string(amount)+" EXP"+
                        say("／个，按单一种类向上取整。","／個，以單一種類無條件進位。","／個。この果実だけを使う場合の必要数。")+"</p>";
                }
            }
        }
        out+="<nav class=atlas-links>"+Choice(AtlasUrl(f,row.key=="kibo"?"kibo":"hero"),Label(row.key=="kibo"?"kibo":"hero"),false)+
            Choice(SourcePath(StudyEdition(),fruit?"character":"kibo"),(fruit?Label("hero"):Label("kibo"))+" EXP →",false)+"</nav>";
        out+="<details class=\"forge-values atlas-skill\"><summary>"+say("逐级经验","逐級經驗","経験値一覧")+" · "+
            to_string(total)+"</summary><div tabindex=0 role=region aria-label=\"EXP\"><table><thead><tr><th>Lv.</th><th>"+
            say("升下一级","升下一級","次まで")+"</th><th>"+say("累计","累計","累計")+"</th><th>"+
            say("玩家等级","玩家等級","プレイヤー Lv.")+"</th></tr></thead><tbody>";
        for (int i=0;i<total;++i) {
            auto& item=levels[i];
            out+="<tr"+(i+1==left || i+1==right?" class=goal"s:""s)+"><th scope=row>"+Escape(item.label)+
                "</th><td>"+(item.value.empty()?"—":Escape(item.value))+"</td><td>"+Escape(item.section)+
                "</td><td>"+(item.id?to_string(item.id):"—")+"</td></tr>";
        }
        return out+"</tbody></table></div></details></section>";
    }
    // Compare exact public facility keys, never the position of two articles
    // in different-language indexes. A workshop can have several jobs.
    static string BuildingKey(string_view station) {
        static constexpr std::pair<string_view,string_view> counterparts[]{
            {"blast-furnace","furnace"},{"resonance-pedestal","resonance-station"},
            {"alchemy-table","alchemy-station"},{"field-hut","farming-hut"},
            {"windcopper-mine","wind-copper-mine"},{"hatching-station","hatching-stake"},
            {"flour-mill","mill"},{"refinery","smelting-shop"},{"tannery","tanning-shop"},
            {"kitchen","cooking-shop"},{"elemental-stone-furnace","elemental-furnace"}
        };
        for (auto [key,value]:counterparts) if (station==key) return "building-"+string(value);
        return "building-"+string(station);
    }
    static string_view JobName(int job) {
        for (const auto& entry:workTitles) if (entry.id==job) return entry.cn;
        return {};
    }
    const journey::Entry* JobRecord(int job) const {
        if (auto& p=data.journey.shelf[StaffEdition()]) for (const auto& e:p->rows)
            if (e.key.starts_with("job-") && !e.details.empty() && e.details.front().work &&
                e.details.front().work->job==job) return &e;
        return nullptr;
    }
    string JobTitle(const journey::Detail& v) const {
        if (lang<2 && v.work && !JobName(v.work->job).empty()) return Ink(JobName(v.work->job));
        return v.section;
    }
    string ArticleName(std::size_t i,const journey::Entry& e) const {
        if (journey::GoodsSource(i) || i==journey::RanchJP || i==journey::RanchEN)
            return SaleName(library::detail::Positive(e.key),e.title);
        if (lang<2 && (i==journey::LibraryJP || i==journey::LibraryEN)) {
            if (auto name=BookTitle(BookNotes(e.key));!name.empty()) return name;
        }
        if (journey::StudySource(i)) return (lang==3?e.title:Label(e.key=="kibo"?"kibo":"hero"))+" EXP";
        if (journey::StaffSource(i) && lang<2) {
            if (e.key.starts_with("job-") && !e.details.empty()) return JobTitle(e.details.front());
            if (auto* site=TitleKey(journey::EstateCN,BuildingKey(e.slug))) return Ink(site->title);
        }
        return LocalText(i,e.title);
    }
    string ArticleGroup(std::size_t i,const journey::Entry& e) const {
        if (lang<2 && (i==journey::LibraryJP || i==journey::LibraryEN))
            return BookGroup(BookNotes(e.key),&e);
        if (lang<2 && i==journey::StarsJP) {
            if (e.group=="緑色") return Ink("绿色");
            if (e.group=="青色") return Ink("蓝色");
        }
        if (journey::GoodsSource(i)) if (const auto* b=SaleBook()) {
            auto it=b->goods.find(library::detail::Positive(e.key));
            if (it!=b->goods.end()) return SaleGroup(*b,it->second.group);
        }
        if (journey::StaffSource(i)) {
            if (e.key.starts_with("job-")) return lang==3?"Work types":say("工种","工種","作業タイプ");
            return lang==3?"Stations":say("设施","設施","施設");
        }
        return LocalText(i,e.group);
    }
    string JobLinks(string_view category={}) const {
        if (auto& p=data.journey.shelf[StaffEdition()]) for (const auto& e:p->rows) {
            if (!e.key.starts_with("job-") || e.details.empty()) continue;
            const auto& v=e.details.front();
            if (!category.empty() && v.work && (JobName(v.work->job)==category || v.section==category))
                return Choice(TravelLink(StaffEdition(),e),Escape(JobTitle(v))+" · "+Label("work")+" →",false);
        }
        return Choice(AtlasUrl(f,"work"),Label("work")+" →",false);
    }
    string StaffSheet(std::size_t i,const journey::Entry& row) const {
        using namespace journey;
        const bool job=row.key.starts_with("job-");
        string links;
        if (!job && i==SaleStaff()) links+=MadeHere(row.title);
        if (!job && lang!=3) if (auto* e=TitleKey(EstateEdition(),BuildingKey(row.slug)))
            links+=Choice(TravelLink(EstateEdition(),*e),Label("farm")+" · "+Escape(LocalText(EstateEdition(),e->title))+" →",false);
        std::map<int,std::vector<const Detail*>> roles;
        std::set<int> pets;
        for (const auto& v:row.details) if (v.work) {
            roles[v.work->job].push_back(&v);
            pets.insert(v.id);
        }
        if (job && !roles.empty()) if (auto& p=data.journey.shelf[i]) for (const auto& site:p->rows) {
            if (site.key.starts_with("site-") && std::any_of(site.details.begin(),site.details.end(),[&](auto& v){
                return v.work && roles.contains(v.work->job);}))
                links+=Choice(TravelLink(i,site),Escape(ArticleName(i,site)),false);
        }
        if (row.key=="site-kibo-ranch") links+=Choice(AtlasUrl(f,"ranch"),Label("ranch")+" →",false);
        if (row.key=="site-hatching-station") links+=Choice(AtlasUrl(f,"egg"),Label("egg")+" →",false);
        string out="<nav class=atlas-links>"+links+"</nav><fieldset class=staff-sheet><legend>"+
            say("世界等级","世界等級","ワールドレベル")+"</legend>";
        for (int world=1;world<=4;++world) {
            auto id="world-"+to_string(world);
            out+="<input type=radio name=world id="+id+" value="+to_string(world)+(world==4?" checked":"")+
                "><label for="+id+">"+to_string(world)+(world==4?"–7":"")+"</label>";
        }
        out+="<p class=atlas-meta>"+Label("kibo")+" "+to_string(pets.size())+" · "+
            say("工种记录 ","工種紀錄 ","適性データ ")+to_string(row.details.size())+" · "+
            say("估值和速度随世界等级切换。基础范围仅列世界 1。空缺表示来源未列。",
                "估值和速度隨世界等級切換。基礎範圍僅列世界 1。空缺表示來源未列。",
                "推定値と速度はワールドレベルごとに切り替わります。基礎範囲は Lv.1 のみ。空欄は未掲載。")+"</p>";
        auto cell=[](const std::array<string,4>& a) {
            string result;
            for (const auto& text:a) result+="<span>"+(text.empty()?"—":Escape(text))+"</span>";
            return "<td class=staff-range>"+result+"</td>";
        };
        for (auto& [kind,actors]:roles) {
            auto title=JobTitle(*actors.front());
            auto* role=JobRecord(kind);
            out+="<h3>"+(!job && role?Choice(TravelLink(i,*role),Escape(title)+" ↗",false):Escape(title))+" · "+
                to_string(actors.size())+"</h3><nav class=atlas-links>"+
                (station::Column(kind)>=0?Choice(StaffBranch(station::Column(kind)+1,0,2),StaffTitle()+" →",false):""s)+Choice(SearchFor("talent",
                    lang<2?string(JobName(kind)):lang==2?title:""),Label("talent")+" →",false)+
                Choice(SearchFor("home",lang<2?string(JobName(kind)):""),Label("home")+" →",false)+"</nav>";
            const bool speed=std::any_of(actors.begin(),actors.end(),[](auto* v){
                return std::any_of(v->work->speed.begin(),v->work->speed.end(),[](const auto& x){return !x.empty();});});
            out+="<div class=staff-picks hidden><div class=staff-picked></div><small>"+
                say("拖动握柄换位，左滑或点减号移除。可用左右键调整顺序。","拖曳握柄換位，左滑或按減號移除。可用左右鍵調整順序。",
                    "グリップで移動、左スワイプかマイナスで解除。左右キーでも並べ替え。")+"</small></div>"
                "<div class=staff-list role=region tabindex=0 aria-label=\""+Escape(title)+"\" data-add=\""+
                say("对照","對照","比較")+"\" data-drop=\""+say("移出对照","移出對照","比較から外す")+
                "\" data-remove=\""+say("移除","移除","解除")+"\" data-grip=\""+say("拖动或按左右键换位","拖曳或按左右鍵換位","ドラッグまたは左右キーで移動")+
                "\"><table><thead><tr><th>"+
                Label("kibo")+"</th><th>"+say("作业估值","作業估值","作業推定値")+"</th>"+
                (speed?"<th>"+say("速度","速度","速度")+"</th>":""s)+"<th>"+say("基础 · 1","基礎 · 1","基礎 · 1")+
                "</th><th>"+say("体型","體型","サイズ")+"</th></tr></thead><tbody>";
            for (auto* v:actors) {
                const auto& w=*v->work;
                auto pet=atlas::Find(data.pets,v->id,f.region)?PetAnchor(v->id):Escape(v->label);
                out+="<tr data-pet="+to_string(v->id)+"><th scope=row>"+pet+"</th>"+cell(w.best)+(speed?cell(w.speed):"")+
                    "<td>"+to_string(w.baseMin)+"–"+to_string(w.baseMax)+"</td><td>"+to_string(w.size)+"</td></tr>";
            }
            out+="</tbody></table></div>";
            out+="<details class=atlas-skill><summary>"+say("查看捕获和孵化的实际评分","查看捕獲和孵化的實際評分",
                "捕獲・孵化時の評価集計")+"</summary>"+LaborRoutes(f,0,kind)+"</details>";
        }
        return out+"<div class=staff-stack aria-live=polite aria-relevant=additions data-removed=\""+
            say("已移出对照","已移出對照","比較から外しました")+"\" data-undo=\""+
            say("撤销","復原","元に戻す")+"\"></div></fieldset>";
    }
    static bool HasSupply(string_view value,string_view name) {
        if (name.empty()) return false;
        for (;;) {
            auto at=value.find("、");
            auto part=value.substr(0,at);
            if (part.substr(0,part.find(" ×"))==name) return true;
            if (at==value.npos) return false;
            value.remove_prefix(at+string_view("、").size());
        }
    }
    static bool FoodName(string_view name,string_view meal) {
        if (meal.empty()) return false;
        if (name==meal) return true;
        if (!name.ends_with(meal)) return false;
        auto prefix=name.substr(0,name.size()-meal.size());
        return prefix=="普通" || prefix=="完美" || prefix=="优质" || prefix=="劣质";
    }
    string EstateSheet(std::size_t i,const journey::Entry& row) const {
        using namespace journey;
        auto local=[&](const string& s){return Escape(LocalText(i,s));};
        string dl,links;
        std::set<string> used;
        auto add=[&](string url,string name) {
            if (!url.empty() && used.insert(url).second) links+=Choice(url,name,false);
        };
        const auto& group=data.journey.shelf[i]->rows;
        if (auto& p=data.journey.shelf[StaffEdition()]) for (auto& site:p->rows)
            if (site.key.starts_with("site-") && BuildingKey(site.slug)==row.key)
                add(TravelLink(StaffEdition(),site),Label("work")+" · "+Escape(ArticleName(StaffEdition(),site))+" →");
        for (auto& e:group) if (e.key!=row.key) {
            if (e.title==row.title || std::any_of(e.details.begin(),e.details.end(),[&](auto& other) {
                return (other.section=="@related" && other.label==row.key) ||
                       (other.section=="@facts" && HasSupply(other.value,row.title));
            })) add(TravelLink(i,e),local(e.group)+" · "+local(e.title));
        }
        if (i==EstateCN) {
            if (auto& food=data.journey.shelf[FoodCN]) for (auto& e:food->rows) {
                if (FoodName(row.title,e.title)) add(TravelLink(FoodCN,e),Label("food")+" · "+local(e.title)+" →");
            }
        }
        auto item=MaterialRef(library::Item,0,row.title);
        add(item.href,Photo(item.image,36)+Label("item")+" · "+local(row.title));
        auto supply=[&](const string& text) {
            string out;
            std::size_t at=0;
            while (at<text.size()) {
                auto end=text.find("、",at);
                auto part=text.substr(at,end-at);
                auto name=part.substr(0,part.find(" ×"));
                string href;
                for (auto& other:group) if (other.key!=row.key && other.title==name) {
                    href=TravelLink(i,other);break;
                }
                if (href.empty() && name.size()>=6 && name.size()<100) href=MaterialRef(library::Item,0,name).href;
                out+=(at?"、":""s)+(href.empty()?local(part):Choice(href,local(part)+" ↗",false));
                if (end==string::npos) break;
                at=end+string_view("、").size();
            }
            return out;
        };
        for (auto& v:row.details) {
            if (v.section=="@related") {
                if (auto* e=TitleKey(i,v.label)) add(TravelLink(i,*e),local(e->group)+" · "+local(e->title));
                continue;
            }
            if (v.label=="@note") continue;
            auto value=supply(v.value);
            if (v.label=="工种" || v.label=="适用工种") value=JobLinks(v.value);
            dl+="<div><dt>"+local(v.label)+"</dt><dd>"+value+"</dd></div>";
        }
        string out;
        if (i==EstateJP) out+="<p class=atlas-meta>出典の解放条件や数値には中国版の情報が含まれます。日本版との差にご注意ください。</p>";
        if (!row.tag.empty()) out+="<p class=farm-line>"+local(row.tag)+"</p>";
        if (!dl.empty()) out+="<section class=journey-page><dl>"+dl+"</dl></section>";
        if (!links.empty()) out+="<nav class=\"atlas-links farm-links\">"+links+"</nav>";
        return out;
    }
