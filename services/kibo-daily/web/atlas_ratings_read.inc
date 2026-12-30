// Tier labels remain scoped to the named reviewer. Never include them
// in numerical agreement checks or collapse a missing assessment to last.
inline Guide RankTables(const ratings::Source& src,View html) {
    Guide g{"角色分档 · "+Text(src.site=="yuan"?"藍色星原 Wiki":ratings::BoardName(src.start)),{}};
    for (int i=0;i<src.count;++i)
        g.sheets.push_back({Text(ratings::BoardName(ratings::BoardId(src,i))),{"角色","分档","定位"},{}});
    auto append=[&](int i,Text name,Text grade,Text role) {
        if (g.sheets[i].rows.size()<111)
            g.sheets[i].rows.push_back({std::move(name),std::move(grade),role.empty()?Text("—"):std::move(role)});
    };
    if (src.site=="azuwiki") {
        auto& sheet=g.sheets[0];
        sheet.columns={"角色","分档","职业","属性","稀有度","前期参考分"};
        for (auto s=Next(html,"section",0);s!=View::npos;s=Next(html,"section",s+1)) {
            auto outer=html.substr(s);
            auto rank=Slice(outer.substr(0,outer.find('>')),"data-tier=\"","\"");
            if (rank.empty()) continue;
            auto content=Inside(html,"section",s);
            for (auto p=Next(content,"article",0);p!=View::npos;p=Next(content,"article",p+1)) {
                auto tag=content.substr(p);tag=tag.substr(0,tag.find('>'));
                if (!tag.starts_with("<article class=\"tier-card\"")) continue;
                auto unit=Inside(content,"article",p);
                auto name=First(unit,"h3");
                auto meta=Plain(Slice(unit,"class=\"tier-meta\">","</div>"));
                auto space=meta.rfind(' ');
                if (space==Text::npos || sheet.rows.size()>=110) return {};
                sheet.rows.push_back({name,Text(rank),Text(Slice(tag,"data-prof=\"","\"")),
                    Text(Slice(tag,"data-el=\"","\"")),Text(Slice(tag,"data-rarity=\"","\"")),meta.substr(space+1)});
            }
        }
    } else if (src.site=="tools") {
        for (auto p=Next(html,"a",0);p!=View::npos;p=Next(html,"a",p+1)) {
            auto part=html.substr(p);
            auto tag=part.substr(0,part.find('>'));
            if (tag.find("class=\"tier-unit-card\"")==View::npos) continue;
            auto card=Inside(html,"a",p);
            auto row=Slice(card,"class=\"tier-unit-name\">","</div>");
            auto name=Plain(row.substr(0,row.find("<span")));
            auto role=Text(Slice(tag,"data-role=\"","\""));
            append(0,name,Text(Slice(tag,"data-tier-overall=\"","\"")),role);
            append(1,name,Text(Slice(tag,"data-tier-boss=\"","\"")),role);
            if (p>=html.size()) break;
        }
    } else if (src.site=="apdb") {
        Text mark;
        for (auto p=Next(html,"div",0);p!=View::npos;p=Next(html,"div",p+1)) {
            auto row=html.substr(p);
            if (row.starts_with("<div class=\"tier-badge ")) mark=First(row,"div");
            if (!row.starts_with("<div class=\"tier-unit\"")) continue;
            auto name=First(row.substr(0,row.find("class=\"tu-meta")), "strong");
            auto role=Text(Slice(row.substr(0,row.find('>')),"data-role-cat=\"","\""));
            append(0,name,mark,role);
        }
    } else {
        bool active=false;
        for (auto t=Next(html,"table",0);t!=View::npos && !active;t=Next(html,"table",t+1)) {
            auto table=Inside(html,"table",t);
            if (table.empty()) break;
            for (auto p=Next(table,"tr",0);p!=View::npos;p=Next(table,"tr",p+1)) {
                auto row=Inside(table,"tr",p);if(row.empty())continue;
                std::vector<Text> values;
                for (std::size_t q=0;q<row.size() && values.size()<=26;++q) {
                    if (Tag(row,q,"td")) values.push_back(Plain(Inside(row,"td",q)));
                    else if (Tag(row,q,"th")) values.push_back(Plain(Inside(row,"th",q)));
                }
                if (!active) {
                    if (src.site=="kibosoku")
                        active=values.size()==4 && values[0]=="Tier" && values[1]=="キャラ" && values[2]=="役割・属性";
                    if (src.site=="apcodes") active=values.size()==7 && values[0]=="Character" && values[6]=="Tier";
                    if (src.site=="ale") active=values.size()==2 && values[0]=="Tier" && values[1]=="キャラクター";
                    if (src.site=="yuan" && values.size()>=10 && values.size()<=26 && values[0]=="角色" && values[1]=="職業") {
                        active=true;
                        for (int i=0;i<src.count;++i) if (values[2+i]!=ratings::authors[ratings::BoardId(src,i)-1]) return {};
                        for (std::size_t i=2+src.count;i<values.size();++i)
                            g.sheets.push_back({values[i],{"角色","分档","定位"},{}});
                    }
                    continue;
                }
                if (src.site=="kibosoku" && values.size()==4) {
                    auto grade=values[0]=="評価保留"?Text("—"):values[0];
                    if (values[2].find("CBT")!=Text::npos) values[2]="—";
                    if (values[1]=="ノノ・ポンポン") {
                        append(0,"ノノ",grade,values[2]);
                        append(0,"ポンポン",grade,values[2]);
                    } else append(0,values[1],grade,values[2]);
                }
                if (src.site=="apcodes" && values.size()==7) append(0,values[0],values[6],values[2]);
                if (src.site=="yuan") {
                    if (values.size()!=2+g.sheets.size()) return {};
                    for(int i=0;i<int(g.sheets.size());++i) append(i,values[0],values[2+i],values[1]);
                }
                if (src.site=="ale" && values.size()==2) {
                    for (auto n=Next(row,"li",0);n!=View::npos;n=Next(row,"li",n+1)) {
                        auto unit=Plain(Inside(row,"li",n));
                        for (View role:{"猛攻","爆発","破壊","増幅","付与"}) if (unit.starts_with(role)) {
                            auto name=unit.substr(role.size());
                            if (name.starts_with(' ')) name.erase(0,1);
                            append(0,name,values[0],Text(role));
                        }
                    }
                }
            }
        }
    }
    return Validate(g) && ratings::Valid(src,g)?g:Guide{};
}
