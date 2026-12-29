// Read the publisher's public catalogue as bounded JSON arrays. Only item
// facts are retained. Neither embedded code nor descriptions are executed.
inline View LexValue(const Json& row,const char* key) {
    const auto it=row.find(key);
    if (it==row.end() || !it->is_string()) return {};
    auto word=Trim(it->get_ref<const Text&>());
    return word=="?" || word=="?月?日" || word=="$undefined" ? View{}:word;
}
inline void LexNames(Note& entry,View label,const Json& data,const char* key) {
    auto it=data.find(key);
    if (it==data.end()) return;
    if (it->is_string()) { Field(entry,label,LexValue(data,key));return; }
    if (!it->is_array()) return;
    std::vector<Text> names;
    for (const auto& row:*it) {
        View name=row.is_string()?View(row.get_ref<const Text&>()):LexValue(row,"n");
        if (name.empty() || std::find(names.begin(),names.end(),name)!=names.end()) continue;
        names.emplace_back(name);
    }
    Parts(entry,label,names);
}
inline void LexStats(Note& entry,View label,const Json& data,const char* key) {
    auto it=data.find(key);
    if (it==data.end()) return;
    Text line;
    for (auto stat:{"hp","atk","def","attr"}) {
        auto amount=LexValue(*it,stat);
        if (!amount.empty()) Join(line,Text(stat)+" "+Text(amount));
    }
    Field(entry,label,line);
}
inline void LexDetail(Note& n,View section,const Json& data) {
    const auto value=[&](auto key){return LexValue(data,key);};
    Field(n,"archiveVersion",value("version"));
    Field(n,"rarity",value("rarity"));
    Field(n,"category",value("type"));
    if (section=="chars") {
        Field(n,"combatRole",value("combatRole"));
        Field(n,"weapon",value("weapon"));
        Field(n,"faction",value("faction"));
        Field(n,"race",value("race"));
        Field(n,"birthday",value("birthday"));
        Field(n,"availability",value("charType"));
        Field(n,"release",value("releaseDate"));
        Field(n,"releaseVersion",value("releaseVersion"));
        LexNames(n,"skills",data,"skills");
        LexNames(n,"constellation",data,"starborn");
    } else if (section=="chipo") {
        Field(n,"line",value("series"));
        Field(n,"race",value("race"));
        Field(n,"height",value("height"));
        Field(n,"job",value("job"));
        LexNames(n,"loot",data,"drops");
        LexNames(n,"traits",data,"traits");
        LexNames(n,"skills",data,"skills");
        auto locations=data.find("areas");
        if (locations!=data.end() && locations->is_array()) {
            std::vector<Text> places;
            for (const auto& area:*locations) {
                if (!area.is_array() || area.size()!=3 || !area.at(1).is_string() || !area.at(2).is_number_unsigned()) continue;
                places.push_back(area.at(1).get<Text>()+"×"+area.at(2).dump());
            }
            Parts(n,"areaCount",places);
        }
    } else if (section=="reison") {
        Field(n,"partners",value("related"));
        Field(n,"skills",value("skill"));
        LexStats(n,"base",data,"base");
        LexStats(n,"Lv.100",data,"lv100");
    } else if (section=="equip") {
        Field(n,"set",value("set"));
        Field(n,"levelLimit",value("maxLevel"));
        Field(n,"profession",value("prof"));
        auto stats=data.find("stats");
        if (stats!=data.end() && stats->is_array())
            for (const auto& stat:*stats) {
                auto a=LexValue(stat,"a"),b=LexValue(stat,"b");
                if (!a.empty() && !b.empty()) Field(n,LexValue(stat,"n"),Text(a)+" → "+Text(b));
            }
        LexNames(n,"affixes",data,"affixes");
    } else if (section=="dishes") {
        Field(n,"dish",value("dtype"));
        Field(n,"satiety",value("kiboSat"));
    } else if (section=="items") LexNames(n,"tags",data,"tags");
    LexNames(n,"obtain",data,"sources");
}

// Each section is bounded and released before parsing the next one.
// A truncated or mixed-language response must never replace a complete copy.
inline bool Lexicon(const Feed& feed,View body,Edition& out) {
    if (!Starts(body,"window.AZU = {\"db\":{")) return false;
    auto end=body.find("},\"ui\":{");
    if (end==View::npos) return false;
    body=body.substr(0,end);
    constexpr View groups[]{"chars","chipo","reison","equip","dishes","items"};
    for (View locale:{"zh","en","ja","zh-tw","ko"}) {
        if (!Starts(body,"\""+Text(locale)+"\":{")) return false;
        Text prefix=locale=="zh"?"/":"/"+Text(locale)+"/";
        for (auto section:groups) {
            if (!Starts(body,"\""+Text(section)+"\":")) return false;
            auto rows=TakeArray(body);
            if (section!="items" && !Starts(body,",")) return false;
            if (!rows.is_array() || rows.empty() || rows.size()>3000) return false;
            std::map<View,View> next;
            if (section=="chipo") for (const auto& row:rows)
                next.emplace(LexValue(row,"id"),LexValue(row,"n"));
            for (const auto& row:rows) {
                auto key=LexValue(row,"id");
                if (key.empty() || key.size()>90 || key.find_first_not_of("0123456789abcdefghijklmnopqrstuvwxyzABCDEFGHIJKLMNOPQRSTUVWXYZ_-")!=View::npos) return false;
                const auto value=[&](auto attr){return LexValue(row,attr);};
                Note n;
                n.title=value("n");
                if (auto detail=row.find("detail"); detail!=row.end() && detail->is_object()) {
                    LexDetail(n,section,*detail);
                    if (section!="dishes") Field(n,"catalogId",LexValue(*detail,"bid"));
                }
                LexNames(n,"elements",row,"eln");
                Field(n,"profession",value("profn"));
                Field(n,"slot",value("typn"));
                Field(n,"attribute",value("statn"));
                Field(n,"growth",value("stagen"));
                Field(n,"size",value("sizen"));
                Field(n,"grade",value("r"));
                if (auto it=next.find(value("evo"));it!=next.end()) Field(n,"evolves",it->second);
                Text path=prefix+Text(section=="dishes"?"food":section)+"/"+Text(key);
                if (section!="dishes" && section!="items") path+=".html";
                if (!Add(feed,out,path,std::move(n))) return false;
            }
        }
        if (!Starts(body,"}") || (locale!="ko" && !Starts(body,","))) return false;
    }
    return body.empty();
}
