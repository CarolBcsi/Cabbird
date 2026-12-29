
    using StrategyPage=strategy::Page;
    using StrategyIds=strategy::Ids;
    int SourceNumber() const {
        return lang<2 && f.dexGuides ? 4:static_cast<int>(lang);
    }
    bool Strategy() const {return f.book=="team" || f.book=="build" || f.book=="home";}
    string MemberTitle(int id) const {
        if (strategy::Kibo(id)) return PetTitle(id);
        auto name=web::heroes::detail::Name(data.heroes,id,language,f.region);
        return name.empty()?"#"+to_string(id):name;
    }
    string Member(int id,bool icon=true) const {
        const bool pet=strategy::Kibo(id);
        string visual;
        if (icon) visual=pet ? Portrait(f,id,52,true):Photo(web::heroes::detail::Image(data.heroes,id,false),56);
        const auto name=Escape(MemberTitle(id));
        if (pet && !atlas::Find(data.pets,id,f.region)) return "<span>"+name+"</span>";
        return "<a class=teammate href=\""+AtlasUrl(f,pet?"kibo":"hero",id)+"\">"+visual+
            "<span>"+name+"</span></a>";
    }
    string Members(const StrategyIds& ids,bool art=true) const {
        string out;
        for (auto id:ids) {
            if (!out.empty()) out+="<small class=or>"+say("或","或","or")+"</small>";
            out+=Member(id,art);
        }
        return out;
    }
    string SourceEntity(int id) const {
        bool pet=strategy::Kibo(id);
        if (id==199002) id=199001;
        string out;
        auto source=[&](std::size_t edi) {
            auto& shelf=data.tactics.shelves[edi];
            if (!shelf) return;
            auto& list=pet?shelf->kibo:shelf->characters;
            auto it=list.find(id);
            if (it==list.end()) return;
            out+=Attribution(string(strategy::base[edi])+(pet?"kibo/":"characters/")+it->second+"/",
                (edi==4?"PromiliaDex · 繁中 · "s:edi>1?"PromiliaDex · "s:"Yuanaruru · "s)+Escape(MemberTitle(id))+"");
            if (pet) return;
            for (auto suffix:{"-teams","-build"}) {
                auto key=it->second+suffix;
                if (edi>1 && shelf->articles.contains(key)) out+=Attribution(strategy::Article(static_cast<int>(edi),key),
                    (edi==4?"繁中 · "s:""s)+Escape(shelf->articles.at(key))+"");
                if (edi<4 && shelf->hub.contains(key))
                    out+=Attribution(strategy::Hub(edi)+key+"/","AzuPro Hub · "+Escape(shelf->hub.at(key))+"");
            }
        };
        source(lang);
        if (lang<2) source(4);
        return out.empty()?""s:"<p class=source-jump>"+out+"</p>";
    }
    static bool Full(const StrategyPage& p) {
        for (int i=0;i<3;++i) if (p.pets[i].empty() || p.people[i].empty()) return false;
        return true;
    }
    static bool Covers(string_view book,const StrategyPage& p,string_view mode={}) {
        using namespace strategy;
        if (book=="team") {
            if (mode=="partner") return p.topic==Affiliate;
            return p.topic==Squad && (mode!="full" || Full(p));
        }
        if (book=="build") return p.topic==Outfit;
        if (book=="home") {
            if (mode=="job") return p.topic==Job;
            if (mode=="priority") return p.topic==Facility;
            if (mode=="staff") return p.topic==Staff;
            return p.topic==Staff || p.topic==Job || p.topic==Facility;
        }
        return false;
    }
    bool Contains(const StrategyPage& p,int id,string_view mode={}) const {
        if (!id) return true;
        if (id==199002) id=199001;
        if (mode=="lead") return !p.people[0].empty() && p.people[0][0]==id;
        return strategy::Has(p,id);
    }
    string PlanURL(string_view topic,int id,string_view mode={},bool queryToo=false) const {
        auto next=f;
        next.book=topic;next.entry=id;next.page=1;next.atlasPick=0;
        next.collection=mode;next.reference.clear();
        if (!queryToo) next.q.clear();
        auto url=AtlasUrl(next,topic,id,true);
        url.replace(url.rfind('#'),string::npos,"#entries");
        return url;
    }
    string RelatedPlans(int id) const {
        auto& shelf=data.tactics.shelves[lang];
        if (!shelf) return {};
        string out;
        for (auto key:{"team","build","home"}) {
            auto n=std::count_if(shelf->pages.begin(),shelf->pages.end(),[&](const auto& p) {
                return Covers(key,p) && Contains(p,id);
            });
            if (n) out+=Choice(PlanURL(key,id),Label(key)+" · "+to_string(n),false);
        }
        return out;
    }
    string PartnerNote(int id) const {
        const int edition=lang<2?4:static_cast<int>(lang);
        auto& shelf=data.tactics.shelves[edition];
        if (!shelf) return {};
        string out;
        for (const auto& p:shelf->pages) {
            if (!Contains(p,id)) continue;
            if (p.topic==strategy::Affiliate) {
                const auto partner=p.pets[0].empty()?Escape(p.fields[1]):Members(p.pets[0],false);
                out+="<p>"+say("角色搭档","角色夥伴","パートナーキボ")+" · "+
                    Members(p.people[0],false)+" × "+partner+" · "+Attribution(strategy::Article(edition,p.article),
                    "PromiliaDex")+"</p>";
            } else if (p.topic==strategy::Evolve) {
                out+="<p>"+Members(p.pets[0],false)+" → "+Members(p.pets[1],false)+
                     " · "+Escape(p.fields[0])+" · "+Escape(p.fields[1])+
                     " · "+Attribution(strategy::Article(edition,p.article),"PromiliaDex")+"</p>";
            }
        }
        return out;
    }
    bool FindPlan(const StrategyPage& p) const {
        if (query.empty() || Match(p.credit) || Match(p.video) || Match(p.condition)) return true;
        for (auto& s:p.fields) if (Match(s)) return true;
        auto found=[&](const StrategyIds& group) {
            for (auto id:group) {
                if (Match(to_string(id)) || Match(MemberTitle(id))) return true;
                if (strategy::Hero(id)) {
                    for (auto original:library::languages)
                        if (Match(web::heroes::detail::Name(data.heroes,id,original,f.region))) return true;
                } else for (auto& name:atlas::Aliases(data.pets,id)) if (Match(name.name)) return true;
            }
            return false;
        };
        for (int i=0;i<3;++i) if (found(p.people[i]) || found(p.pets[i])) return true;
        return found(p.shared);
    }
    string SearchPlans() const {
        const auto& book=data.tactics.shelves[lang];
        if (!book || query.empty()) return {};
        string out;
        for (auto topic:{"team","build","home"}) {
            std::size_t n=0;
            for (const auto& p:book->pages)
                if (Covers(topic,p) && FindPlan(p)) ++n;
            if (n) out+=Choice(PlanURL(topic,0,{},true),Label(topic)+" · "+to_string(n)+" →",false);
        }
        if (out.empty()) return {};
        return "<h2>"+say("相关攻略","相關攻略","関連攻略")+"</h2><nav class=atlas-links>"+out+"</nav>";
    }
    string OriginalPage(const StrategyPage& p) const {
        auto source=strategy::Article(SourceNumber(),p.article);
        if (SourceNumber()<2 && !p.people[0].empty()) source+="#"+Encode(MemberTitle(p.people[0][0]));
        auto name=SourceNumber()>1 ? "PromiliaDex" : "Yuanaruru";
        auto out=Attribution(source,string(name)+"");
        if (SourceNumber()<2 && !p.credit.empty()) {
            auto author=Escape(p.credit);
            out=Credit(author)+"　"+out;
            if (!p.video.empty()) out+=ArticlePlayer(say,"https://www.bilibili.com/video/"+p.video+"/");
        }
        return out;
    }

    string Alternatives(const StrategyIds& group,const string& name,const string& form,const string& field) const {
        if (group.empty()) return {};
        if (group.size()==1) return "<input type=hidden form="+form+" name="+field+" value="+to_string(group.front())+">"+Members(group);
        string out="<div class=alternates role=group aria-label=\""+
            say("更换候选","換候選","候補を変更")+"\">";
        const auto toggle=name+"-toggle";
        out+="<input type=checkbox id="+toggle+" class=offer-choice><label for="+toggle+"><span>"+
             say("候选","候選","候補")+" "+to_string(group.size())+"</span><span>"+
             say("收起","收合","閉じる")+"</span>"+Icon(Glyph::ChevronDown)+"</label>";
        for (std::size_t i=0;i<group.size();++i) {
            auto ident=name+"-"+to_string(i);
            // A native radio group allows arrow, tap and no-script selection.
            out+="<input type=radio form="+form+" name="+field+" value="+to_string(group[i])+" id="+ident+(i==0?" checked":"")+
                "><label for="+ident+">"+Escape(MemberTitle(group[i]))+"</label>"+Member(group[i]);
        }
        return out+"</div>";
    }
    string TeamLine(const StrategyPage& p,std::size_t number) const {
        const bool partner=p.topic==strategy::Affiliate;
        string title=partner?say("角色搭档","角色夥伴","パートナーキボ"):
            Full(p)?say("三人各有奇波","三人各有奇波","キボ指定あり"):
            (!p.shared.empty()?say("奇波候选","奇波候選","キボ候補"):
            say("角色组合","角色組合","キャラ編成"));
        auto form="draft-"+to_string(number);
        string out="<article class=party><header><b>"+title+"</b>";
        if (!p.condition.empty()) out+="<span>"+Escape(p.condition)+"</span>";
        out+="</header><div class=\"lineup"+string(partner?" pair":"")+"\">";
        for (int i=0;i<(partner?1:3);++i) {
            auto label=partner ? Label("hero"):i==0 ? say("主位","主位","中心") : i==1 ?
                say("二号位","二號位","2枠目"):say("三号位","三號位","3枠目");
            const auto& group=p.people[i];
            auto name="swap-"+to_string(number)+"-"+to_string(i);
            out+="<div class=seat><small>"+label+"</small><div>"+
                (group.empty() ? Escape(p.fields[i]):Alternatives(group,name,form,"h"+to_string(i+1)))+"</div>";
            if (!p.pets[i].empty()) {
                out+="<div class=carry>"+Alternatives(p.pets[i],name+"-k",form,"k"+to_string(i+1))+"</div>";
                if (SourceNumber()<2 && !p.fields[i+3].empty() &&
                    (p.fields[i+3].find("（")!=string::npos || p.fields[i+3].find("×")!=string::npos))
                    out+="<small>"+Escape(p.fields[i+3])+"</small>";
            } else if (partner) out+="<div class=carry>"+Escape(p.fields[1])+"</div>";
            else if (SourceNumber()<2 && !p.fields[i+3].empty()) out+="<div class=carry>"+Escape(p.fields[i+3])+"</div>";
            out+="</div>";
        }
        out+="</div>";
        if (partner) out+="<p>"+Escape(p.fields[0])+"</p>";
        else if (!p.shared.empty()) {
            out+="<p class=party-options>"+say("未指定位置","未指定位置","枠指定なし")+" · "+Members(p.shared,false)+"</p>";
        } else if (SourceNumber()<2 && !p.fields[0].empty()) out+="<p>"+Escape(p.fields[0])+"</p>";
        if (p.article=="team-comps-guide" && !p.fields[3].empty())
            out+="<p>"+Label("gear")+" · "+Escape(p.fields[3])+"</p>";
        return out+"<footer>"+OriginalPage(p)+"<form method=get class=draft-copy id="+form+
            " action=\"/atlas#estimate\">"+ToolInputs("squad")+"<button type=submit>"+
            say("带入配队","帶入組隊","編成に取り込む")+" →</button></form></footer></article>";
    }
    string KitLine(const StrategyPage& p) const {
        const std::array<string,6> labels{say("套装","套裝","セット"),say("上装","上裝","胴防具"),
            say("下装","下裝","脚防具"),say("耳环","耳環","イヤリング"),say("戒指","戒指","指輪"),
            say("武器","武器","武器")};
        string out="<article class=\"party outfit\"><header>"+Members(p.people[0])+"<span>"+
            Escape(p.condition)+"</span></header><dl>";
        for (auto j:{0,5,1,2,3,4}) {
            auto name=p.fields[j];
            if (name.empty() || name=="—") continue;
            auto content=Escape(name);
            if (!j) content=SetChoice(name);
            if (j) for (auto source:{"table","guide","wiki","hub"}) {
                auto& sheet=Sheet(source)[library::Gear];
                if (!sheet) continue;
                int target=0;
                for (const auto& [code,r]:sheet->rows) if (r.name==name || (lang==1 && Ink(r.name)==name)) {
                    if (target) {target=0;break;}
                    target=code;
                }
                if (!target) continue;
                content=Choice(Link("gear",target,source),Escape(name),false);
                break;
            }
            out+=Summary(labels[j],content);
        }
        return out+"</dl><footer>"+OriginalPage(p)+"</footer></article>";
    }
    string StaffLine(const StrategyPage& p) const {
        using namespace strategy;
        auto topic=p.fields[0];
        auto jump=f;jump.book="home";jump.page=1;jump.q=topic;jump.entry=jump.atlasPick=0;
        jump.collection.clear();jump.reference.clear();
        string out="<article class=\"party staff\"><header>"+
            Choice(AtlasUrl(jump,"home",0,true),Escape(topic),false);
        if (p.topic==Facility) out+="<b>"+Escape(p.fields[1])+"</b>";
        if (p.topic==Job) out+=Members(p.shared);
        out+="</header><dl>";
        if (p.topic==Facility) out+=Summary(say("类别","類別","種類"),Escape(p.fields[2]));
        if (p.topic==Job) {
            out+=Summary(say("初始评分","初始評分","初期評価"),Escape(p.fields[1]));
            if (p.fields[2]!="—") out+=Summary(say("其他工作","其他工作","他の仕事"),Escape(p.fields[2]));
        }
        if (p.topic==Staff) {
            auto phased=SourceNumber()<2 && p.condition!="facility";
            for (int i=0;i<2;++i) {
                auto caption=i==0 ? (phased?say("前期","前期","序盤"):say("首选","首選","おすすめ")) :
                    (phased?say("后期","後期","後半"):say("备选","備選","候補"));
                if (p.fields[i+1].empty() || p.fields[i+1]=="—") continue;
                string detail;
                if (SourceNumber()<2) {
                    string_view rest=p.fields[i+1];
                    for (auto id:p.pets[i]) {
                        auto name=MemberTitle(id);
                        auto found=rest.find(name);
                        if (found==rest.npos) continue;
                        detail+=Escape(rest.substr(0,found))+Member(id,false);
                        rest.remove_prefix(found+name.size());
                    }
                    detail+=Escape(rest);
                } else detail=p.pets[i].empty() ? Escape(p.fields[i+1]):Members(p.pets[i],false);
                out+=Summary(caption,detail);
            }
            if (!p.fields[3].empty()) out+=Summary(say("初始评分","初始評分","作業スコア"),Escape(p.fields[3]));
        }
        return out+"</dl><footer>"+OriginalPage(p)+"</footer></article>";
    }


    string WorkLinks(string_view category={}) const {
        auto next=f;next.book="home";next.collection.clear();
        next.entry=0;next.page=1;next.atlasPick=0;next.reference.clear();
        next.q=category;
        if (lang>=2) next.q.clear();
        return "<nav class=atlas-links>"+JobLinks(category)+Choice(AtlasUrl(next,"home",0,true),
            say("查派驻与工作评分","查派駐與工作評分","配置・作業スコア")+" →",false)+
            Attribution(lang==2?"https://promilia.wiki/ja/home/talents":"https://promilia.wiki/home/talents",
                say("工种天赋对照","工種天賦對照","仕事の才能一覧")+"")+"</nav>";
    }
    string FactorTerms(string_view fields,const std::map<string,string>& aliases) const {
        const string_view splitter=lang==3?", ":"、";
        string out;
        while (!fields.empty()) {
            auto end=fields.find(splitter);
            auto name=string(fields.substr(0,end));
            auto fact=Escape(name);
            // Two publishers' independently localized English names can
            // refer to different traits. Resolve Chinese script variants and
            // exact domestic names only. Do not translate or zip by position.
            if (auto it=aliases.find(name);it!=aliases.end() && !it->second.empty())
                fact=Choice(Link("factor",0,"wiki",it->second),Escape(it->second),false);
            out+=(out.empty() ? ""s : string(splitter))+fact;
            if (end==fields.npos) break;
            fields.remove_prefix(end+splitter.size());
        }
        return out;
    }
    string BreedingGuide() const {
        const auto edition=lang<2 ? 4:static_cast<int>(lang);
        auto& source=data.tactics.shelves[edition];
        if (!source) return {};
        string entries;
        std::map<string,string> aliases;
        if (lang<2) if (auto& index=data.library.wiki[lang][library::Factor];index) {
            for (const auto& record:index->notes) {
                auto label=FamilyName(record.first);
                auto [it,unique]=aliases.emplace(label,record.first);
                if (!unique) it->second.clear();
            }
        }
        for (auto& page:source->pages) if (page.topic==strategy::Breeding) {
            bool exclusive=page.condition=="shining";
            auto title=Escape(page.fields[0]);
            auto a=exclusive?say("闪光因子","閃光因子","輝く因子"):say("优先","優先","優先");
            string more=page.fields[2].empty() ? ""s :
                Summary(say("其次","其次","次点"),FactorTerms(page.fields[2],aliases));
            entries+="<section><h4>"+title+"</h4><dl>"+
                Summary(a,FactorTerms(page.fields[1],aliases))+more+"</dl></section>";
        }
        if (entries.empty()) return {};
        auto name=say("按战斗职责挑因子","依戰鬥職責挑因子","役割別のおすすめ因子");
        return "<details id=factor-guide class=\"atlas-skill priority\"><summary>"+name+
            "</summary><p class=atlas-meta>"+Attribution(strategy::Article(edition,"kibo-breeding-dna-guide"),
            (lang<2?"PromiliaDex · 繁中"s:"PromiliaDex"s))+" · "+
            say("按职责列出优先考虑的组合。名字可点时可查各品质效果。","依職責列出優先考慮的組合。點選名稱可查不同品質的效果。",
                "役割別の候補です。編成や用途によって優先度は変わります。")+"</p><div>"+
            entries+"</div></details>";
    }
    string Strategies() const {
        auto& shelf=data.tactics.shelves[SourceNumber()];
        bool team=f.book=="team",build=f.book=="build";
        if (!shelf || shelf->pages.empty()) {
            auto edi=SourceNumber();
            auto key=edi<2 ? (team?"teams":build?"builds":"housing") :
                (team?"team-comps-guide":build?"character-builds-guide":"homestead-kibo-jobs");
            return "<p class=atlas-empty>"+say("这份攻略尚未同步，请稍后再试。",
                "這份攻略尚未同步，請稍後再試。","この攻略はまだ同期されていません。後ほどご確認ください。")+
                "</p><nav class=atlas-links>"+Attribution(strategy::Article(edi,key),Label(f.book)+"")+
                Choice(PlanURL(f.book,f.entry,f.collection,true),say("重新查看","重新查看","再表示"),false)+"</nav>";
        }
        string mode=f.collection;
        std::vector<const StrategyPage*> plans;
        std::set<int> roles;
        std::set<string> tasks;
        std::size_t assigned{};
        for (const auto& p:shelf->pages) {
            if (!Covers(f.book,p,mode)) continue;
            if (team || build) roles.insert(p.people[0][0]);
            else if (p.topic!=strategy::Facility && p.condition!="facility") tasks.insert(p.fields[0]);
            if (!Contains(p,f.entry,mode) || !FindPlan(p)) continue;
            plans.push_back(&p);
            if (Full(p)) ++assigned;
        }
        if (team) std::stable_partition(plans.begin(),plans.end(),[](auto p){return Full(*p);});
        if (!team && !build) std::stable_sort(plans.begin(),plans.end(),[](auto l,auto r) {
            auto rank=[](auto p){return p->topic==strategy::Staff?0:p->topic==strategy::Facility?1:2;};
            return rank(l)<rank(r);
        });
        auto title=team ? say("三人配队","三人組隊","パーティ編成"):
            build ? say("角色配装","角色配裝","キャラ装備例") : say("家园工作与派驻","家園工作與派駐","ホームの仕事と配置");
        if (mode=="partner") title=say("角色搭档","角色夥伴","パートナーキボ");
        auto origin=SourceNumber()<2?"Yuanaruru": SourceNumber()==4?"PromiliaDex · 繁中":"PromiliaDex";
        auto hint=mode=="partner" ? say("这里列出角色设定中的搭档，战斗搭配请看配队。","這裡列出角色設定的夥伴，戰鬥搭配請看組隊。",
            "設定上のパートナーです。戦闘編成は編成例から探せます。") :
            team ? say("点名字切换候选，点头像查图鉴。未标奇波的位置由作者留空。",
                "點名字切換候選，點頭像查圖鑑。未標奇波的位置由作者留空。",
                "名前で候補を切り替え、顔アイコンで図鑑へ。キボの空欄は指定なしです。") :
            build ? say("点装备查效果与获取途径。不同作者的练度和使用条件各异。",
                "點裝備可查效果與取得方式。不同作者的練度及使用條件各異。",
                "装備名から効果や入手方法を確認できます。育成段階ごとの例です。") :
            SourceNumber()<2 ? say("前后期与替补按作者建议列出。T0 至 T2 只指建设顺序。",
                "前後期及替補依作者建議列出。T0 至 T2 僅指建設順序。","T0〜T2 は建設の順番です。") :
                say("按工种查看派驻候选和作业分。","依工種查詢派駐候選與工作評分。","仕事ごとにおすすめと作業スコアを確認できます。");
        string out;
        if (lang<2 && data.tactics.shelves[4]) {
            auto picker=[&](bool dex) {
                auto next=f;
                next.dexGuides=dex;next.page=1;
                next.collection.clear();
                auto path=AtlasUrl(next,next.book,next.entry,true);
                path.replace(path.rfind('#'),string::npos,"#entries");
                return Choice(path,dex?"PromiliaDex · 繁中"s:"Yuanaruru"s,dex==f.dexGuides);
            };
            out+="<nav class=plan-modes>"+picker(false)+picker(true)+"</nav>";
        }
        out+="<header class=plan-heading><h2>"+title+" <small>"+to_string(plans.size())+"</small></h2>";
        if (f.entry) out+="<nav>"+Member(f.entry)+Choice(PlanURL(f.book,0,mode,true),
            say("清除筛选","清除篩選","解除")+" ×",false)+"</nav>";
        out+="<p class=atlas-meta>"+string(origin)+" · "+hint+"</p></header>";
        if (team) out+="<nav class=atlas-links>"+Choice(ToolAddress("squad"),SquadName()+" →",false)+
            Choice(ToolAddress("duel"),DuelName()+" →",false)+"</nav>";
        if (!build) out+="<nav class=plan-modes>";
        auto filter=[&](string_view option,const string& label) {
            return Choice(PlanURL(f.book,f.entry,option,true),label,mode==option);
        };
        if (!build) out+=filter("",say("全部","全部","すべて"));
        if (team) {
            if (strategy::Hero(f.entry)) out+=filter("lead",say("主位","主位","中心"));
            out+=filter("full",say("三个奇波位齐全","三個奇波位齊全","全枠キボ指定"));
            if (SourceNumber()>=2) out+=filter("partner",say("设定搭档","設定夥伴","パートナー"));
        } else if (!build) {
            out+=filter("staff",say("派驻","派駐","配置"));
            if (SourceNumber()<2) {
                out+=filter("job",say("作业分","工作評分","作業スコア"));
                out+=filter("priority",say("建设顺序","建設順序","建設順"));
            }
        }
        if (!build) out+="</nav>";
        if (!roles.empty()) {
            out+="<details class=plan-picker"+string(!f.entry && query.empty() ? " open":"")+"><summary>"+
                (build?Label("hero"):say("按主位查找","按主位查詢","中心キャラから探す"))+
                " · "+to_string(roles.size())+"</summary><nav>";
            for (auto id:roles) {
                auto key=mode.empty() && team ? "lead"s:mode;
                out+=Choice(PlanURL(f.book,id,key),Photo(web::heroes::detail::Image(data.heroes,id,false),44)+
                    "<span>"+Escape(MemberTitle(id))+"</span>",id==f.entry);
            }
            out+="</nav></details>";
        }
        if (!tasks.empty()) {
            out+="<nav class=plan-modes>";
            for (auto& task:tasks) {
                auto next=f;next.q=task;next.page=1;next.entry=0;
                out+=Choice(AtlasUrl(next,f.book,0,true),Escape(task),f.q==task);
            }
            out+="</nav>";
        }
        if (plans.empty()) return out+Empty();
        if (team && mode.empty() && assigned>0) out+="<p class=atlas-meta>"+say("三位均标注所带奇波的方案","三位均標示所帶奇波的方案","全員のキボ指定あり")+
            " · "+to_string(assigned)+"</p>";
        const std::size_t batch=team ? 6:build ? 8:12;
        auto pages=(plans.size()-1)/batch+1;
        auto page=std::min<std::size_t>(f.page,pages);
        auto begin=(page-1)*batch,end=std::min(begin+batch,plans.size());
        auto nav=pages>1?Pager(f.book,page,pages,f.entry):""s;
        out+=nav+"<div class=\"plans "+f.book+"\">";
        for (auto i=begin;i<end;++i) {
            const auto& p=*plans[i];
            out+=team?TeamLine(p,i):build?KitLine(p):StaffLine(p);
        }
        return out+"</div>"+nav;
    }
