    // Hub is an independent Chinese reference, even when the currently
    // selected source for the base item is in Japanese or English.
    string WorkshopLink(library::Kind k,string_view phrase) const {
        auto next=f;
        next.book=library::paths[k];
        next.entry=0;next.atlasPick=0;next.page=1;
        next.reference.clear();next.q=phrase;next.collection="hub";
        auto url=AtlasUrl(next,next.book,0,true);
        url.replace(url.rfind('#'),string::npos,"#entries");
        return url;
    }
    bool HubMatch(library::Kind k,int id) const {
        auto* row=library::Find(Sheet("hub"),k,id);
        if (!row) return false;
        if (Match(row->name) || Match(row->category) || Match(Ink(row->category))) return true;
        if (k!=library::Gear || !data.workshop.bench) return false;
        auto& records=data.workshop.bench->gear;
        auto it=records.find(id);
        if (it!=records.end()) for (auto& attribute:it->second.labels)
            if (Match(attribute) || Match(Ink(attribute))) return true;
        return false;
    }
    string SetChoice(const string& title) const {
        if (data.workshop.bench) for (auto& [name,_]:data.workshop.bench->bonuses)
            if (title==name || title==Ink(name) || title.starts_with(name+" ") || title.starts_with(Ink(name)+" "))
                return Choice(WorkshopLink(library::Gear,name),Escape(title),false);
        return Escape(title);
    }
    string SetPicker() const {
        const auto& b=data.workshop.bench;
        if (!b) return {};
        string list;
        for (const auto& [name,_]:b->bonuses)
            list+=Choice(WorkshopLink(library::Gear,name),Escape(Ink(name)),f.q==name);
        return "<details class=\"atlas-skill set-catalog\"><summary>"+
            say("按套装查装备","依套裝查裝備","装備セットを探す")+" · "+to_string(b->bonuses.size())+
            "</summary><nav class=atlas-links>"+list+"</nav></details>";
    }
    static string Topic(const library::Row& row) {
        return row.category.substr(0,row.category.find(" · "));
    }
    bool InTag(const library::Row& item,const string& tag) const {
        auto it=data.workshop.tags.find(item.slug);
        if (it==data.workshop.tags.end()) return false;
        return it->second.contains(tag);
    }
    std::map<string,int> Categories(library::Kind k) const {
        std::map<string,int> totals;
        if (auto& s=Sheet("hub")[k];s) {
            auto count=[&](const auto& lookup) {
                for (const auto& [_,r]:lookup) {
                    auto it=data.workshop.tags.find(r.slug);
                    if (it!=data.workshop.tags.end())
                        for (const auto& name:it->second) ++totals[name];
                }
            };
            count(s->rows);count(s->notes);
            totals.erase("");
        }
        return totals;
    }
    string HubTopics(library::Kind k) const {
        auto groups=Categories(k);
        if (groups.empty()) return {};
        string out="<details class=\"atlas-skill journey-filter\"><summary>"+
            (groups.contains(f.q)?Escape(Ink(f.q)):say("按分类查找","依分類查找","カテゴリで探す"))+
            " · "+to_string(groups.size())+"</summary><nav class=atlas-links>"+
            Choice(WorkshopLink(k,{}),say("全部","全部","すべて"),f.q.empty());
        for (const auto& [key,count]:groups)
            out+=Choice(WorkshopLink(k,key),Escape(Ink(key))+" "+to_string(count),key==f.q);
        return out+"</nav></details>"+(k==library::Gear?SetPicker():""s);
    }

    string Suits(int id,const web::workshop::Bench& b,const web::workshop::GearDetail& spec) const {
        if (spec.set.empty()) return {};
        auto effects=b.bonuses.find(spec.set);
        if (effects==b.bonuses.end()) return {};
        auto out="<section class=gear-outfit><h3>"+Choice(WorkshopLink(library::Gear,spec.set),
            Escape(Ink(spec.set))+" →",false)+"</h3>";
        for (const auto& value:effects->second) out+="<p>"+Escape(Ink(value))+"</p>";
        out+="<nav class=forge-members>";
        for (auto& [other,gear]:b.gear) {
            if (other==id || gear.set!=spec.set) continue;
            auto row=library::Find(Sheet("hub"),library::Gear,other);
            if (!row) continue;
            auto* local=Linked(library::Gear,other);
            out+="<a href=\""+AtlasUrl(f,"gear",other)+"\">"+Photo(IconPath(library::Gear,other,*row),54)+
                "<span>"+Escape(local?TitleFor(library::Gear,other,*local):Ink(row->name))+
                "<small>"+to_string(row->rank)+"★ · "+Escape(Ink(Topic(*row)))+"</small></span></a>";
        }
        return out+"</nav></section>";
    }
    string WornBy(int id) const {
        const auto& plans=data.tactics.shelves[SourceNumber()];
        if (!plans) return {};
        std::set<string> names;
        for (auto source:{"table","guide","wiki","hub"})
            if (auto row=library::Find(Sheet(source),library::Gear,id)) {
                names.insert(row->name);names.insert(Ink(row->name));
            }
        names.erase("");
        std::map<int,string> uses;
        for (const auto& p:plans->pages) {
            if (p.topic!=strategy::Outfit) continue;
            for (std::size_t i=1;i<p.fields.size();++i) if (names.contains(p.fields[i]))
                for (int member:p.people[0]) uses.try_emplace(member,p.fields[i]);
        }
        if (uses.empty()) return {};
        string out="<h3>"+say("使用这件装备的搭配","使用這件裝備的搭配","装備例のあるキャラ")+"</h3><nav class=forge-members>";
        for (const auto& [member,name]:uses) {
            auto next=f;
            next.book="build";next.q=name;next.entry=member;next.page=1;next.atlasPick=0;
            next.collection.clear();next.reference.clear();
            out+="<a href=\""+AtlasUrl(next,"build",member,true)+"\">"+
                 Photo(web::heroes::detail::Image(data.heroes,member,false),52)+
                 "<span>"+Escape(MemberTitle(member))+"</span></a>";
        }
        return out+"</nav>";
    }
    string Enhancement(int id,const web::workshop::Bench& b,const web::workshop::GearDetail& spec) const {
        const auto& track=b.tracks.at(spec.track);
        string heading=say("强化数值","強化數值","強化値");
        auto label=say("强化等级","強化等級","強化段階");
        string details,tabs,head="<th scope=col>"+label+"</th>";
        for (const auto& name:spec.labels) head+="<th scope=col>"+Escape(Ink(name))+"</th>";
        for (std::size_t n=0;n<track.grade.size();++n) {
            auto index=to_string(n);
            auto title=Escape(Ink(string(web::workshop::ranks[n])));
            const auto& levels=track.grade[n];
            tabs+="<input type=radio name=temper id=temper-"+index+" aria-controls=steps-"+index+
                (n?""s:" checked"s)+"><label for=temper-"+index+">"+title+"</label>";
            string summary;
            for (std::size_t j=0;j<spec.labels.size();++j)
                summary+="<div><dt>"+Escape(Ink(spec.labels[j]))+"</dt><dd>"+Escape(levels.front()[j])+
                    " → <strong>"+Escape(levels.back()[j])+"</strong></dd></div>";
            details+="<div id=steps-"+index+" class=temper-sheet><dl>"+summary+
                "</dl><details class=\"atlas-skill forge-values\"><summary>"+label+" · +0 – +"+
                to_string(levels.size()-1)+"</summary><div tabindex=0 role=region aria-label=\""+title+" "+heading+
                "\"><table><thead><tr>"+head+"</tr></thead><tbody>";
            for (std::size_t i=0;i<levels.size();++i) {
                details+="<tr><th scope=row>+"+to_string(i)+"</th>";
                for (auto& v:levels[i]) details+="<td>"+Escape(v)+"</td>";
                details+="</tr>";
            }
            details+="</tbody></table></div></details></div>";
        }
        auto art=spec.art.empty()?""s:Photo(string(web::workshop::media)+spec.art,192);
        return "<section class=gear-growth id=enhance><header><h3>"+heading+" · +0 – +"+to_string(track.grade[0].size()-1)+
            "</h3>"+Attribution(web::workshop::Article(true,to_string(id)),"AzuPro Hub · 简中")+
            "</header><div class=forge-face>"+art+"<div class=temper role=group aria-label=\""+
            say("品级","品級","グレード")+"\">"+tabs+details+"</div></div></section>";
    }
    string Workshop(library::Kind k,int id,const library::Row& row,const string& which) const {
        const auto* note=which=="hub"?&row:library::Find(Sheet("hub"),k,id);
        if (!note && k==library::Item && !id && Sheet("hub")[k]) {
            // No reverse ID link for homonyms. Only link an article by its
            // exact, non-translated title when the source has a single match.
            for (const auto& [_,entry]:Sheet("hub")[k]->notes) if (entry.name==row.name) {
                if (note) return {};
                note=&entry;
            }
        }
        if (!note) return {};
        if (k==library::Gear && data.workshop.bench) {
            const auto& bench=*data.workshop.bench;
            auto it=bench.gear.find(id);
            if (it==bench.gear.end()) return {};
            return Enhancement(id,bench,it->second)+Suits(id,bench,it->second)+WornBy(id);
        }
        string out="<nav class=\"atlas-links hub-article\"><span>"+to_string(note->rank)+"★</span>";
        if (auto it=data.workshop.tags.find(note->slug);it!=data.workshop.tags.end())
            for (const auto& tag:it->second) out+=Choice(WorkshopLink(k,tag),Escape(Ink(tag)),false);
        out+=Attribution(web::workshop::Article(false,note->slug),"AzuPro Hub · 简中")+"</nav>";
        if (which!="hub" && !note->effect.empty()) out+="<p>"+Escape(Ink(note->effect))+"</p>";
        if (!id) out+="<p class=atlas-meta>"+say("按文章名称收录，未匹配唯一道具编号。","以文章名稱收錄，未比對到唯一道具編號。",
            "記事名で掲載。対応するアイテム番号は未確定です。")+"</p>";
        return out;
    }
