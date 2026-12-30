    const web::handbook::Volume* Handbook() const {
        auto& local=data.handbooks[lang==2];
        return local ? local.get() : data.handbooks[lang!=2].get();
    }
    string ManualImage(string_view key,int id) const {
        auto& cn=data.handbooks[0];
        if (!data.gallery || !cn) return {};
        auto it=data.gallery->images.find({string(key),id});
        if (it==data.gallery->images.end() || it->second.path.empty()) return {};
        auto same=[&](const auto& rows) {
            auto row=rows.find(id);
            return row!=rows.end() && row->second.name==it->second.name;
        };
        if (key=="tutorial" ? !same(cn->lessons) : key=="vehicle" ? !same(cn->vehicles) : !same(cn->enemies)) return {};
        return "https://promilia.wiki/"+it->second.path;
    }
    string HandbookNote(bool image=false) const {
        auto jp=Handbook()==data.handbooks[1].get();
        return "<p class=atlas-meta>"+Credit("AzurPromiliaData · "+string(jp ? "JP " : "CN ")+Revision(jp))+
            (image ? " · "+Credit(say("配图 · 星原档案室（国服）","配圖 · 星原檔案室（國服）","画像 · 星原資料室（中国版）")) : ""s)+"</p>";
    }
    string LessonType(const web::handbook::Lesson& a) const {
        auto* b=Handbook();
        if (b && a.section && b->headings.contains(a.section)) return Ink(b->headings.at(a.section));
        if (a.name.find("角色训练")!=string::npos || a.name.find("キャラ")!=string::npos)
            return say("角色训练","角色訓練","キャラ練習");
        return say("专项说明","專項說明","個別ガイド");
    }
    string LessonName(const web::handbook::Lesson& a) const {
        auto text=Ink(a.name);
        if (a.position>1 && a.topic==a.name) text+=" · "+to_string(a.position);
        return text;
    }
    string ManualPath(string_view key,int n) const {
        auto link=AtlasUrl(f,key,n);
        link.replace(link.rfind('#'),string::npos,"#entries");
        return link;
    }
    string HandbookTopics() const {
        string links;
        for (const auto& [id,title]:Handbook()->headings) {
            (void)id;
            links+=Choice(SearchFor("tutorial",Ink(title)),Escape(Ink(title)),query==web::heroes::detail::Fold(Ink(title)));
        }
        if (!query.empty()) links+=Choice(AtlasUrl(f,"tutorial"),say("全部教程","全部教學","すべて表示"),false);
        return "<nav class=atlas-links>"+links+"</nav>";
    }
    string LessonPlayers(int id) const {
        const auto& cn=data.handbooks[0];
        if (!cn || !cn->lessons.contains(id) || !data.heroes.cn) return {};
        const auto& cnName=cn->lessons.at(id).name;
        auto start=cnName.find("·");
        if (start==string::npos || !cnName.starts_with("角色训练")) return {};
        auto name=cnName.substr(start+string("·").size());
        name.resize(std::min(name.size(),name.find("·")));
        for (const auto& [key,a]:data.heroes.cn->rows)
            if (a.name==name && !web::heroes::detail::Anima(key)) return Member(key)+GearLesson(key);
        return {};
    }
    string GearLesson(int id) const {
        auto link=PlanURL("build",id);
        auto& plans=data.tactics.shelves[SourceNumber()];
        if (plans && std::any_of(plans->pages.begin(),plans->pages.end(),[&](auto& p){return Covers("build",p) && Contains(p,id);}))
            return Choice(link,Label("build"),false);
        return {};
    }
    string CharacterTraining(int hero) const {
        if (!data.handbooks[0] || !data.heroes.cn || !data.heroes.cn->rows.contains(hero)) return {};
        auto prefix="角色训练·"+data.heroes.cn->rows.at(hero).name+"·";
        string links;
        for (auto& [id,item]:data.handbooks[0]->lessons) {
            if (!item.name.starts_with(prefix)) continue;
            auto it=Handbook()->lessons.find(id);
            if (it!=Handbook()->lessons.end())
                links+=Choice(ManualPath("tutorial",id),Escape(LessonName(it->second))+" · "+to_string(id),false);
        }
        return links.empty()?""s:"<nav class=atlas-links>"+links+"</nav>";
    }
    string LessonApplication(int id,const web::handbook::Lesson& a) const {
        string out=LessonPlayers(id);
        if ((id>=5701 && id<=5705) || id==5801) out+=Choice(ElementURL(1),ElementTitle(),false);
        for (const auto& el:web::marks::list) if (id==el.lesson || id==el.lesson+1)
            out+=Choice(ElementURL(el.id),ElementTitle()+" →",false);
        const auto& cn=data.handbooks[0];
        if (cn && cn->lessons.contains(id)) {
            const auto& z=cn->lessons.at(id);
            auto text=z.topic+" "+z.name+" "+z.steps[0];
            auto has=[&](std::initializer_list<string_view> terms) {
                for (auto term:terms) if (text.find(term)!=string::npos) return true;
                return false;
            };
            auto add=[&](string_view key){out+=Choice(AtlasUrl(f,key),Label(key),false);};
            if (has({"每日","每周","原初之流","活跃度","危机讨伐","每日委托","通行证","往厄残影"}))
                out+=Choice(ToolAddress("routine"),RoutineTitle()+" →",false);
            if (has({"奇波","捕捉","星结"})) {
                add("kibo");add("field");
                auto wild=TopicFilter(f,3);
                out+=Choice(Url(wild,"view"),SourceName(wild),false);
            }
            if (has({"蛋","孵化"})) {
                add("egg");
                auto hatch=TopicFilter(f,-5);
                out+=Choice(Url(hatch,"view"),SourceName(hatch),false);
            }
            if (has({"因子"})) add("factor");
            if (has({"天赋","资质"})) add("talent");
            if (has({"坐骑","载具","骑乘","飞行"})) add("vehicle");
            if (has({"装备","武器"})) add("gear");
            if (has({"料理","食物","烹饪"})) add("food");
            if (has({"行商","售卖","交易"})) add("trade");
            if (has({"建筑","建造","加工","生产","派驻","农田","耕作","家园"})) {add("work");add("home");out+=Choice(ToolAddress("staff"),StaffTitle()+" →",false);}
            if (has({"敌人","攻击","元素","伤害","印记","反制","首领"})) {add("enemy");add("team");}
            if (has({"关卡","副本","挑战"})) add("stage");
            if (has({"角色","队伍"}) && out.empty()) add("hero");
            if (has({"采集","探索","野外","地图","传送","区域","宝箱","矿石","坐标"})) add("map");
        }
        if (out.empty() && a.topic.empty()) return {};
        return "<nav class=atlas-links>"+out+(a.topic.empty() ? ""s :
            Choice(SearchFor("tutorial",Ink(a.topic)),Escape(Ink(a.topic)),false))+"</nav>";
    }
    string Lesson(int id,const web::handbook::Lesson& a) const {
        auto art=ManualImage("tutorial",id);
        string out="<section class=manual-entry><p class=atlas-meta>"+Escape(LessonType(a))+" · #"+to_string(id)+"</p><h2>"+
            Escape(LessonName(a))+"</h2>";
        if (!art.empty()) out+="<figure class=manual-art><img loading=lazy decoding=async referrerpolicy=no-referrer alt=\""+
            Escape(Ink(a.name))+"\" src=\""+Escape(art)+"\"></figure>";
        const bool variants=!a.steps[1].empty() || !a.steps[2].empty();
        if (variants) {
            const std::array labels{say("键鼠","鍵鼠","キーボード"),say("触屏","觸控","タッチ"),say("手柄","手把","コントローラー")};
            out+="<div class=manual-controls>";
            for (std::size_t k=0;k<3;++k) {
                const auto key="control-"+to_string(id)+"-"+to_string(k);
                out+="<input type=radio class=sr name=manual-input id="+key+(k?""s:" checked"s)+
                    "><label for="+key+">"+labels[k]+"</label><p>"+Escape(Ink(a.steps[k].empty()?a.steps[0]:a.steps[k]))+"</p>";
            }
            out+="</div>";
        } else out+="<p>"+Escape(Ink(a.steps[0]))+"</p>";
        out+=LessonApplication(id,a);
        if (a.course) {
            std::map<int,int> group;
            for (const auto& [key,item]:Handbook()->lessons) if (item.course==a.course) group.emplace(item.position,key);
            if (group.size()>1) {
                out+="<h3>"+Escape(Ink(a.topic))+"</h3><nav class=atlas-links>";
                for (auto [n,key]:group) out+=Choice(ManualPath("tutorial",key),to_string(n)+" · "+
                    Escape(Ink(Handbook()->lessons.at(key).name)),key==id);
                out+="</nav>";
            }
        }
        auto pos=Handbook()->lessons.find(id);
        out+="<nav class=atlas-links>";
        if (pos!=Handbook()->lessons.begin()) {
            auto& before=*std::prev(pos);
            out+=Choice(ManualPath("tutorial",before.first),"← "+Escape(LessonName(before.second)),false);
        }
        if (auto next=std::next(pos);next!=Handbook()->lessons.end())
            out+=Choice(ManualPath("tutorial",next->first),Escape(LessonName(next->second))+" →",false);
        return out+"</nav>"+HandbookNote(!art.empty())+"</section>";
    }
    string Tutorials() const {
        auto* b=Handbook();
        if (!b) return f.book=="all" ? ""s:Empty();
        if (f.entry) return b->lessons.contains(f.entry) ? Lesson(f.entry,b->lessons.at(f.entry)) : Empty();
        auto heading=std::find_if(b->headings.begin(),b->headings.end(),[&](auto& item){
            return query==web::heroes::detail::Fold(Ink(item.second));
        });
        std::vector<Card> list;
        for (auto& [id,a]:b->lessons) {
            if (heading!=b->headings.end()) {
                if (a.section!=heading->first) continue;
            } else if (!Match(to_string(id)) && !Match(Ink(a.name)) && !Match(Ink(a.topic)) &&
                !Match(LessonType(a)) && !Match(Ink(a.steps[0])) && !Match(Ink(a.steps[1])) && !Match(Ink(a.steps[2]))) continue;
            auto meta=LessonType(a);
            if (a.course && a.topic!=a.name) meta+=" · "+Ink(a.topic);
            auto image=ManualImage("tutorial",id);
            list.push_back({Link("tutorial",id),LessonName(a),meta+" · #"+to_string(id),
                image.empty()?Icon(Glyph::BookOpen):Photo(image)});
        }
        auto out=Cards("tutorial",list);
        if (f.book=="all") return out;
        return HandbookTopics()+out+HandbookNote(true);
    }
#include "atlas_encounters.inc"
    string FoeFamily(int n) const {
        if (n==3) return say("普通","普通","通常");
        if (n==2) return say("精英","精英","精鋭");
        if (n==1) return say("首领","首領","ボス");
        return say("分类","分類","分類")+" "+to_string(n);
    }
    string FoeElements(const web::handbook::Opponent& a,bool icons=false) const {
        string list;
        for (auto n:a.elements) {
            constexpr std::array jp{"無","火","風","地","木","氷","水","雷","光","闇"};
            if (!list.empty()) list+=" · ";
            if (icons) list+=Element(f,n);
            list+=lang==2 ? string(jp.at(n)):Ink(catalog::elements[n]);
        }
        return list;
    }
    string FoePortrait(int id,const web::handbook::Opponent& a,int width=68) const {
        if (a.species && atlas::Find(data.pets,a.species,f.region)) return Portrait(f,a.species,width,true);
        auto path=ManualImage("enemy",id);
        if (!path.empty()) return Photo(path,width);
        string symbols;
        for (int n:a.elements) symbols+=Element(f,n);
        return "<span class=manual-emblem>"+symbols+"</span>";
    }
    string EncounterLinks(int species) const {
        auto* b=Handbook();
        if (!b || !species) return {};
        string links;
        for (const auto& [id,foe]:b->enemies) if (foe.species==species)
            links+=Choice(ManualPath("enemy",id),Escape(Ink(foe.name))+" · "+FoeFamily(foe.family)+" #"+to_string(id),false);
        if (links.empty()) return {};
        return "<details class=atlas-skill><summary>"+Label("enemy")+" · "+say("战斗形态","戰鬥形態","出現パターン")+
            "</summary><nav class=atlas-links>"+links+"</nav></details>";
    }
    string FoeIndex(int id,const web::handbook::Opponent& foe) const {
        string out="<section class=\"atlas-focus atlas-pet\"><figure class=atlas-media>"+FoePortrait(id,foe,152)+
            "</figure><div><h2>"+Escape(Ink(foe.name))+"</h2><p class=atlas-meta>"+FoeFamily(foe.family)+" · "+
            FoeElements(foe,true)+" · #"+to_string(id)+"</p>";
        if (!foe.overview.empty()) out+="<p>"+Escape(Ink(foe.overview))+"</p>";
        auto species=foe.species;
        out+="<nav class=atlas-links>";
        if (species && atlas::Find(data.pets,species,f.region)) {
            auto wild=TopicFilter(f,3);wild.species=species;
            out+=PetAnchor(species)+Locate("kibo",species)+Choice(Url(wild,"view"),SourceName(wild),false)+BattleJump(species);
        }
        out+=Choice(SearchFor("tutorial",lang==2?"戦闘":Ink("战斗")),Label("tutorial"),false);
        out+=Choice(AtlasUrl(f,"team"),Label("team"),false)+"</nav></div></section>";
        out+=PossibleItems(foe)+FoeActions(foe);
        string alternatives;
        for (auto& [n,a]:Handbook()->enemies) if (a.name==foe.name && n!=id) {
            alternatives+=Choice(ManualPath("enemy",n),FoeFamily(a.family)+" · "+FoeElements(a)+" #"+to_string(n),false);
        }
        if (!alternatives.empty()) out+="<h3>"+say("同名敌人","同名敵人","同名の敵")+
            "</h3><nav class=atlas-links>"+alternatives+"</nav>";
        if (auto trial=StrikeLink("enemy",id);!trial.empty()) out+="<nav class=atlas-links>"+trial+"</nav>";
        out+=JourneyRelations("enemy",id);
        if (species) out+=JourneyRelations("kibo",species);
        return out+HandbookNote(!ManualImage("enemy",id).empty());
    }
    string Foes() const {
        auto* b=Handbook();
        if (!b) return f.book=="all"?""s:Empty();
        if (f.entry) return b->enemies.contains(f.entry)?FoeIndex(f.entry,b->enemies.at(f.entry)):Empty();
        std::vector<Card> list;
        std::map<int,int> totals;
        for (auto& [id,a]:b->enemies) {
            ++totals[a.family];
            auto meta=FoeFamily(a.family)+" · "+FoeElements(a);
            if (!Match(Ink(a.name)) && !Match(meta) && !Match(to_string(id)) &&
                !(a.species && Match(to_string(a.species))) && !Match(Ink(a.overview)) &&
                !std::any_of(a.actions.begin(),a.actions.end(),[&](auto& s){return !s.name.empty() && Match(Ink(s.name));}) &&
                !Drops(a,[&](auto& d){return Match(SupplyName(d)) || Match(to_string(d.item));})) continue;
            list.push_back({Link("enemy",id),Ink(a.name),meta+" · #"+to_string(id),FoePortrait(id,a)});
        }
        auto out=Cards("enemy",list);
        if (f.book=="all") return out;
        string links;
        for (auto [family,n]:totals) links+=Choice(SearchFor("enemy",FoeFamily(family)),FoeFamily(family)+" · "+to_string(n),f.q==FoeFamily(family));
        if (!query.empty()) links+=Choice(AtlasUrl(f,"enemy"),say("显示全部","顯示全部","すべて表示"),false);
        links+=Choice(AtlasUrl(f,"stage"),Label("stage"),false);
        return "<nav class=atlas-links>"+links+"</nav>"+out+HandbookNote();
    }
    string Vehicles() const {
        auto* b=Handbook();
        if (!b) return f.book=="all"?""s:Empty();
        std::vector<Card> list;
        std::set<string> categories;
        for (const auto& [id,a]:b->vehicles) {
            if (f.entry && f.entry!=id) continue;
            auto path=ManualImage("vehicle",id);
            auto meta=Ink(a.travel.empty()?a.kind:a.travel);
            if (!meta.empty()) categories.insert(meta);
            if (f.entry) {
                string out="<section class=\"atlas-focus atlas-pet\"><figure class=atlas-media>"+Photo(path,156)+
                    "</figure><div><h2>"+Escape(Ink(a.name))+"</h2><p class=atlas-meta>"+Escape(Ink(a.kind))+" · "+
                    to_string(a.rank)+"★ · #"+to_string(id)+"</p><p>"+Escape(Ink(a.overview))+"</p></div></section>";
                out+="<dl class=atlas-facts>"+Summary(say("移动方式","移動方式","移動タイプ"),Escape(meta))+
                    Summary(say("特性","特性","特徴"),Escape(Ink(a.features)))+"</dl><nav class=atlas-links>";
                for (auto key:{80002,80010}) if (b->lessons.contains(key)) out+=Choice(ManualPath("tutorial",key),
                    Escape(LessonName(b->lessons.at(key)))+" · #"+to_string(key),false);
                out+=Choice(AtlasUrl(f,"map"),Label("map"),false);
                return out+"</nav>"+HandbookNote(!path.empty());
            }
            if (!Match(to_string(id)) && !Match(Ink(a.name)) && !Match(Ink(a.kind)) && !Match(meta) &&
                !Match(Ink(a.overview)) && !Match(Ink(a.features))) continue;
            list.push_back({Link("vehicle",id),Ink(a.name),meta+" · "+to_string(a.rank)+"★",path.empty()?Icon(Glyph::Compass):Photo(path)});
        }
        auto out=Cards("vehicle",list);
        if (f.book=="all" || f.entry) return out;
        string links;
        for (auto& kind:categories) links+=Choice(SearchFor("vehicle",kind),Escape(kind),f.q==kind);
        if (!query.empty()) links+=Choice(AtlasUrl(f,"vehicle"),say("显示全部","顯示全部","すべて表示"),false);
        return "<nav class=atlas-links>"+links+"</nav>"+out+HandbookNote(true);
    }
