// Public comparison tables. Key each summary by a publisher reference when
// available. A row without its own resource stays local to its parent table.
inline bool ContributorTable(const Feed& feed,View html,Edition& out) {
    const bool pets=feed.site=="kibosoku" && feed.path.ends_with("kibo/");
    const bool tw=feed.site=="piglife";
    auto table=Block(html,"<table","</table>");
    auto columns=Block(table,"<tr","</tr>");
    std::vector<Text> labels;
    while (!columns.empty()) {
        auto cell=Block(columns,"<th","</th>");
        if (cell.empty()) break;
        labels.emplace_back(TextOnly(cell));
    }
    if (labels.size()<2 || labels.size()>30) return false;
    while (!table.empty()) {
        auto row=Block(table,"<tr","</tr>");
        if (row.empty()) break;
        std::vector<Text> values;
        Text href;
        while (!row.empty()) {
            auto cell=Block(row,"<td","</td>");
            if (cell.empty()) break;
            auto link=AtTag(cell,"<a href=");
            if (values.size()==(pets?1u:0u)) href=Attribute(link,"href");
            values.emplace_back(TextOnly(cell.substr(0,cell.find("<button"))));
        }
        if (values.size()!=labels.size()) continue;
        Note n;
        n.title=values[pets?1:0];
        for (unsigned i=0;i<labels.size();++i) {
            if (i==(pets?1u:0u)) continue;
            View key=labels[i],value=values[i];
            if (tw) {
                // Only factual table cells, never story text or update copy.
                if (One(key,{"人物簡介","任務流程","調整內容","辨識特徵與相關資訊","地點特色","12 月 17 日修正說明"})) continue;
                if (value.size()>192 || value.find("http")!=View::npos) continue;
            }
            Field(n,key,value);
        }
        if (href.empty()) {
            View serial=values[0];
            if (!serial.empty() && serial.back()>='A' && serial.back()<='Z') serial.remove_suffix(1);
            if (pets && Number(serial)) {
                auto id="no-"+values[0];
                ListedRow(feed,out,std::move(n),id);
            }
        } else if (href.starts_with("/"+Text(feed.path))) Add(feed,out,href,std::move(n));
    }
    return true;
}

inline Text NumericField(const Json& row,const char* key) {
    auto it=row.find(key);
    if (it==row.end()) return {};
    if (it->is_number_integer()) return it->dump();
    if (it->is_string()) return Text(Trim(it->get_ref<const Text&>()));
    return {};
}
inline bool AleCards(const Feed& feed,View html,Edition& out) {
    while (!html.empty()) {
        auto card=Block(html,"<article id=\"material-","</article>");
        if (card.empty()) break;
        auto header=Between(card,"<h2>","</h2>");
        auto url=Attribute(AtTag(header,"<a "),"href");
        Note item;
        item.title=TextOnly(header);
        Field(item,"category",AfterTag(card,"<small","</small>"));
        auto type=AfterTag(card,"<p","</p>");
        if (type.size()<=72) Field(item,"tags",type);
        auto slug=Attribute(card,"id");
        if (slug.starts_with("material-cbt3-")) Field(item,"archiveVersion","CBT3");
        if (url.starts_with("/azur-promilia/materials/")) Add(feed,out,url,std::move(item));
    }
    return true;
}
// Validate both remote tables and restored snapshots. Partial tables must
// never be interpreted as free stages. The final stage has no promotion.
inline bool ValidCourse(const Edition& edition) {
    const auto& course=edition.training;
    if (course.items.empty() || course.items.size()>1200 || course.routes.size()<18 || course.routes.size()>120)
        return false;
    for (const auto& [id,name]:course.items)
        if (id<=0 || id>999999999 || name.empty() || !Plain(name,175)) return false;
    for (const auto& [key,rows]:course.routes) {
        if (!key.starts_with("azur-promilia/characters/") || !edition.notes.contains(key) ||
            rows.empty() || rows.size()>12*36) return false;
        std::array<bool,12> gifts{},ranks{};
        int step=0,last=0;
        for (auto [level,item,gift,rank]:rows) {
            if (level<1 || level>12 || !course.items.contains(item) || gift<0 || gift>100000000 ||
                rank<0 || rank>100000000 || (!gift && !rank) ||
                level<step || (level==step && item<=last)) return false;
            step=level;last=item;
            if (gift) gifts[level-1]=true;
            if (rank) ranks[level-1]=true;
        }
        for (int i=0;i<12;++i) if (!gifts[i] || ranks[i]!=(i<11)) return false;
    }
    return true;
}
inline bool AleGrowth(const Feed& feed,View raw,Edition& out) {
    auto cast=Rows(raw,"characters"),items=Rows(raw,"materials");
    if (!cast.is_array() || !items.is_array() || cast.size()>120 || items.size()>1000) return false;
    constexpr View start="\"items\":";
    auto data=AtTag(raw,start);
    if (data.empty()) return false;
    data.remove_prefix(start.size());
    auto names=TakeContainer(data,'{');
    if (!names.is_object() || names.empty() || names.size()>1200) return false;
    auto& course=out.training;
    std::map<int,Text> slugs;
    for (auto& [key,row]:names.items()) {
        int id=Number(key);
        auto title=LexValue(row,"name"),href=LexValue(row,"href");
        if (!id || title.empty() || !href.starts_with("/azur-promilia/materials/") ||
            !course.items.try_emplace(id,title).second) return false;
        Note item;
        item.title=title;
        Field(item,"catalogId",key);
        if (auto words=row.find("aliases");words!=row.end() && words->is_array()) {
            Text part;
            for (const auto& word:*words) if (word.is_string()) {
                auto& text=word.get_ref<const Text&>();
                if (!Plain(text,175) || text.find("、")!=Text::npos) continue;
                if (part.size()+text.size()+3>530) {Field(item,"alias",part);part.clear();}
                if (!part.empty()) part+="、";
                part+=text;
            }
            Field(item,"alias",part);
        }
        if (!Add(feed,out,href,std::move(item))) return false;
        slugs.emplace(id,href.substr(1));
    }
    std::map<int,std::vector<Text>> used;
    for (const auto& person:cast) {
        auto href=LexValue(person,"href");
        if (!href.starts_with("/azur-promilia/characters/")) return false;
        Note n;
        n.title=LexValue(person,"name");
        Field(n,"planVersion",LexValue(person,"version"));
        auto stages=person.find("stages");
        if (stages==person.end() || !stages->is_array() || stages->size()!=12) return false;
        auto& route=course.routes[Text(href.substr(1))];
        std::map<int,std::int64_t> totals;
        for (const auto& stage:*stages) {
            int step=Number(NumericField(stage,"stage"));
            if (step<1 || step>12) return false;
            std::map<int,std::array<int,2>> costs;
            auto nodes=stage.find("nodes");
            if (nodes==stage.end() || !nodes->is_array() || nodes->empty() || nodes->size()>32) return false;
            for (auto& node:*nodes) {
                if (!node.is_string()) return false;
                int id=Number(node.get_ref<const Text&>());
                if (!course.items.contains(id)) return false;
                ++costs[id][0]; // repeated nodes consume multiple copies
            }
            unsigned type=0;
            for (auto key:{"gifts","ascension"}) {
                auto unit=stage.find(key);
                if (unit==stage.end() || !unit->is_object() || unit->size()>32) return false;
                for (auto& [keyId,amount]:unit->items()) {
                    int id=Number(keyId);
                    if (!course.items.contains(id) || !amount.is_number_unsigned() ||
                        amount==0 || amount>99999999) return false;
                    costs[id][type]+=amount.get<int>();
                }
                ++type;
            }
            Text gifts,advance;
            for (auto [id,cost]:costs) {
                route.push_back({step,id,cost[0],cost[1]});
                totals[id]+=cost[0]+cost[1];
                if (cost[0]) Join(gifts,course.items.at(id)+"×"+std::to_string(cost[0]));
                if (cost[1]) Join(advance,course.items.at(id)+"×"+std::to_string(cost[1]));
            }
            if (gifts.size()>540 || advance.size()>540) return false;
            Field(n,"星賜 "+std::to_string(step),gifts);
            Field(n,"突破 "+std::to_string(step),advance);
        }
        for (auto [id,count]:totals) used[id].emplace_back(n.title+"×"+std::to_string(count));
        if (!Add(feed,out,href,std::move(n))) return false;
    }
    if (!ValidCourse(out)) return false;
    for (auto& [id,users]:used) Parts(out.notes.at(slugs.at(id)),"usedIn",users);
    for (const auto& item:items) {
        auto uses=item.find("usages");
        if (uses==item.end() || !uses->is_array()) continue;
        Note n;
        n.title=LexValue(item,"name");
        std::map<Text,std::vector<Text>> plans;
        for (const auto& use:*uses) {
            auto hero=LexValue(use,"characterName"),tier=LexValue(use,"stageLabel");
            auto amount=NumericField(use,"amount");
            if (!hero.empty() && !tier.empty() && Number(amount))
                plans[Text(hero)].push_back(Text(tier)+"×"+amount);
        }
        for (auto& [hero,plan]:plans) Parts(n,hero,plan);
        auto key=LexValue(item,"id");
        if (key.starts_with("item-") && !n.fields.empty() && n.fields.size()<=36)
            Add(feed,out,"/azur-promilia/materials/usage-"+Text(key),std::move(n));
    }
    return true;
}


inline bool AleMatrix(const Feed& feed,View html,Edition& out) {
    const bool elements=feed.path.ends_with("/damage-formula");
    unsigned index=0;
    std::set<Text> seen;
    while (!html.empty()) {
        auto table=Block(html,"<table","</table>");
        if (table.empty()) break;
        ++index;
        auto header=Block(table,"<tr","</tr>");
        std::vector<Text> labels;
        while (!header.empty()) {
            auto cell=Block(header,"<th","</th>");
            if (cell.empty()) break;
            labels.emplace_back(TextOnly(cell));
        }
        if (labels.size()!=(elements?10u:4u)) continue;
        while (!table.empty()) {
            auto row=Block(table,"<tr","</tr>");
            if (row.empty()) break;
            auto id=Attribute(row,"data-product");
            auto name=Block(row,"<th","</th>");
            Note n;
            n.title=TextOnly(name.substr(0,name.find("<span")));
            if (n.title.empty()) continue;
            if (elements) {
                if (std::find(labels.begin()+1,labels.end(),n.title)==labels.end()) continue;
                n.title+=" → 防御属性別の相性";
            } else {
                Field(n,"loot",AfterTag(name,"class=\"reward\"","</span>"));
                if (index==3) n.title="星虹 · "+n.title;
            }
            if (!seen.insert(n.title).second) continue;
            for (std::size_t i=1;i<labels.size();++i) {
                auto cell=Block(row,"<td","</td>");
                if (cell.empty()) break;
                if (auto sub=cell.find("</span>");sub!=View::npos && cell.find("mobile-label")<sub)
                    cell.remove_prefix(sub+7);
                auto value=TextOnly(cell);
                if (elements && (value.empty() || value.size()>8 ||
                    value.find_first_not_of("0123456789.")!=Text::npos)) break;
                Field(n,labels[i],value);
            }
            if (n.fields.size()+1<labels.size()) continue;
            if (id.empty()) id=CaptionId(n.title);
            Add(feed,out,"/"+Text(feed.path)+"/"+id,std::move(n));
        }
    }
    return true;
}
inline bool AleProfiles(const Feed& feed,View html,Edition& out) {
    if (feed.path.ends_with("/materials")) return AleCards(feed,html,out);
    if (feed.path.ends_with("/damage-formula") || feed.path.ends_with("/gacha-costs")) return AleMatrix(feed,html,out);
    auto raw=Frames(html);
    if (feed.path.ends_with("/character-progression-lookup")) return AleGrowth(feed,raw,out);
    const bool cast=feed.path.ends_with("/characters"),pets=feed.path.ends_with("/kibos");
    auto rows=Rows(raw,cast?"characters":pets?"kibos":"items");
    if (!rows.is_array() || rows.size()>1200) return false;
    std::map<Text,Text> links;
    if (pets) {
        while (!html.empty()) {
            auto card=Block(html,"id=\"kibo-cbt3-pet-",">");
            if (card.empty()) break;
            links.emplace(Attribute(card,"id"),Attribute(card,"href"));
        }
    }
    for (const auto& row:rows) {
        if (!row.is_object()) return false;
        Note n;
        auto id=NumericField(row,"id");
        n.title=LexValue(row,cast||pets?"displayName":"name");
        if (n.title.empty() || id.empty()) continue;
        Text href;
        if (cast) {
            href="/azur-promilia/characters/"+id;
            if (LexValue(row,"sourceStatus")=="wiki_beta") Field(n,"archiveVersion","Wiki β");
            Field(n,"stars",LexValue(row,"catalogRarityLabel"));
            Field(n,"profession",LexValue(row,"professionLabel"));
            LexNames(n,"elements",row,"elementLabels");
            Field(n,"skillCount",NumericField(row,"skillCount"));
            Text alias;
            Join(alias,LexValue(row,"nameZh")); Join(alias,LexValue(row,"nameEn"));
            Field(n,"alias",alias);
        } else if (pets) {
            auto link=links.find("kibo-"+id);
            if (link==links.end()) continue;
            href=link->second;
            if (!href.starts_with("/azur-promilia/kibos/")) continue;
            Field(n,"archiveVersion","CBT3");
            Field(n,"catalogId",LexValue(row,"kiboNumber"));
            auto table=row.find("wikiBeta");
            if (table!=row.end()) {
                Text types;
                Join(types,LexValue(*table,"primaryElementZh"));
                Join(types,LexValue(*table,"secondaryElementZh"));
                Field(n,"elements",types);
                Field(n,"growth",LexValue(*table,"growthStageZh"));
            }
            LexNames(n,"alias",row,"aliases");
        } else if (feed.path.ends_with("/dungeons")) {
            href=LexValue(row,"href");
            if (!href.starts_with("/azur-promilia/dungeons/")) continue;
            Field(n,"regionName",LexValue(row,"area"));
            Field(n,"recommendedLevel",NumericField(row,"level"));
            Field(n,"unlockLevel",NumericField(row,"unlockLevel"));
            Field(n,"stageCost",LexValue(row,"cost"));
            LexNames(n,"enemies",row,"enemyNames");
            auto drops=row.find("rewards");
            if (drops!=row.end() && drops->is_array()) {
                std::vector<Text> list;
                for (const auto& drop:*drops) {
                    auto name=LexValue(drop,"name");
                    if (!name.empty()) list.emplace_back(Text(name)+Text(LexValue(drop,"quantity")));
                }
                Parts(n,"stageItems",list);
            }
        } else if (feed.path.ends_with("/equipment")) {
            href=LexValue(row,"href");
            if (!href.starts_with("/azur-promilia/progression/equipment/")) continue;
            Field(n,"slot",LexValue(row,"slot"));
            Field(n,"stars",NumericField(row,"rarity"));
            Field(n,"set",LexValue(row,"set"));
            Field(n,"profession",LexValue(row,"profession"));
            Field(n,"attribute",LexValue(row,"stats"));
            LexNames(n,"alias",row,"aliases");
        } else if (feed.path.ends_with("/food") && Number(id)>0) {
            href="/azur-promilia/food/"+id;
            Field(n,"stars",NumericField(row,"rarity"));
            Field(n,"category",LexValue(row,"category"));
            Field(n,"alias",LexValue(row,"nameCn"));
            LexNames(n,"foodEffects",row,"foodEffects");
        }
        if (!n.fields.empty()) Add(feed,out,href,std::move(n));
    }
    return true;
}

inline bool EnglishProfiles(const Feed& feed,View html,Edition& out) {
    const bool teams=feed.path.ends_with("/teams/");
    if (feed.path.ends_with("/characters/") || teams) {
        while (!html.empty()) {
            auto card=Block(html,teams?"<article class=\"aptm-card":"<article class=\"apch-card\"","</article>");
            if (card.empty()) break;
            Note n;
            n.title=AfterTag(card,"<h3","</h3>");
            Field(n,"archiveVersion","β");
            if (teams) {
                auto names=NamesIn(card,"class=\"aptm-mem__name\">","</span>");
                if (names.empty()) continue;
                Field(n,"lineup",names);
                Field(n,"budget",AfterTag(card,"class=\"aptm-badge ","</span>"));
            } else {
                Field(n,"rarity",Attribute(card,"data-rarity"));
                Field(n,"profession",Attribute(card,"data-role"));
                Field(n,"elements",Attribute(card,"data-elements"));
            }
            ListedRow(feed,out,std::move(n),Attribute(card,"id"));
        }
        return true;
    }
    if (feed.path.ends_with("/tier-lists/")) {
        Note n;
        n.title=PageTitle(html);
        Field(n,"archiveVersion","β");
        while (!html.empty()) {
            auto panel=NextPanel(html,"<div class=\"aptl-panel\"");
            auto name=Attribute(panel,"id");
            if (!name.starts_with("aptl-panel-")) break;
            auto publisher=name.substr(11);
            while (!panel.empty()) {
                auto row=NextPanel(panel,"<div class=\"aptl-row ");
                if (row.empty()) break;
                auto rank=Between(row,"class=\"aptl-row__label\">","<");
                auto heroes=NamesIn(row,"class=\"aptl-entry__name\">","</span>");
                if (!rank.empty() && rank.size()<5) Field(n,publisher+" · "+rank,heroes);
            }
        }
        return n.fields.size()>1 && Add(feed,out,"/"+Text(feed.path),std::move(n));
    }
    Note n;
    n.title=PageTitle(html);
    Field(n,"archiveVersion","β");
    const bool kibo=feed.path.ends_with("/kibo/"),skills=feed.path.ends_with("/mechanics/");
    unsigned index=0;
    while (!html.empty()) {
        auto table=Block(html,"<table","</table>");
        if (table.empty()) break;
        if (++index==1 && (kibo || skills)) continue;
        Block(table,"<tr","</tr>");
        while (!table.empty()) {
            auto row=Block(table,"<tr","</tr>");
            if (row.empty()) break;
            std::vector<Text> cells;
            while (!row.empty()) {
                auto cell=Block(row,"<td","</td>");
                if (cell.empty()) break;
                cells.emplace_back(TextOnly(cell));
            }
            if (cells.size()<2 || cells.size()>5) continue;
            Text v=skills?cells.back():cells[1];
            if (feed.path.ends_with("/endgame/") && cells.size()>=3) Join(v,cells[2]);
            if (!v.empty() && v.size()<=85) Field(n,cells.front(),v);
        }
    }
    return n.fields.size()>1 && Add(feed,out,"/"+Text(feed.path),std::move(n));
}
