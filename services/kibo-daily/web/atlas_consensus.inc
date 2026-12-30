inline evidence::Edition FactEdition(const Link& row) {
    auto g=row.game?*row.game:evidence::Edition{};
    // A footer's last verified resource can include several older field
    // baselines. It is not a version stamp for an individual field.
    if (row.site->key=="archive") g.resource=0;
    return row.note?evidence::Marked(row.note->fields,g):g;
}
inline bool NumericFact(View key,View value) {
    if (key=="コスト") return !value.empty() && value.size()<=2 && value.front()!='0' && value.find_first_not_of("0123456789")==value.npos;
    if (key=="dex") return !value.empty() && value.size()<=4 && value.front()>='0' && value.front()<='9' &&
        value.find_first_not_of("0123456789ABCDEFGHIJKLMNOPQRSTUVWXYZ")==value.npos;
    if (!One(key,{"stars","st","rar","height","factorScore","skillCount","levelLimit"})) return false;
    if (key=="height") {
        if (!value.ends_with("cm")) return false;
        value.remove_suffix(2);
    }
    if (key=="factorScore" && value.starts_with("-")) value.remove_prefix(1);
    return !value.empty() && value.size()<10 && value.find_first_not_of("0123456789")==value.npos;
}
inline Text StarValue(View value) {
    for (View prefix:{"☆","★","星"}) if (value.starts_with(prefix)) {value.remove_prefix(prefix.size());break;}
    for (View suffix:{"☆","★","星","-Star","星级","星級","성","星灵子","星靈子"}) if (value.ends_with(suffix)) {
        value.remove_suffix(suffix.size());break;
    }
    return value.size()==1 && value.front()>='1' && value.front()<='9'?Text(value):Text{};
}
inline std::pair<View,Text> NormalizeFact(const Object& subject,const Link& row,View key,View value) {
    // Keep signs, decimals, units and form suffixes. Only the fixed-width
    // numeric component of a codex label can be safely zero-padded.
    View field=key;
    Text display(value);
    if (subject.book=="kibo") {
        if (One(key,{"骑乘","騎乘","騎乗","骑乘类型"})) field="mount";
        if (One(key,{"家园","家園","家园工种","生産"})) field="job";
        if (One(key,{"战斗","戰鬥","戦闘","战斗定位"})) field="combatRole";
        if (One(key,{"元素","属性"})) field="elements";
        if (One(key,{"阶段","成長段階","growth"})) field="st";
        if (One(key,{"种族","種族"})) field="race";
        if (key=="体型") field="size";
        if (key=="No." || key=="图鉴序号") field="dex";
    }
    if (subject.book=="kibo" && (field=="dex" || key=="catalogId")) {
        auto number=View(value);
        bool prefix=Starts(number,"No.") || Starts(number,"NO.") || Starts(number,"#");
        number=Trim(number);
        if ((field=="dex" || prefix) && !number.empty() && number.size()<=4) {
            auto digits=number.find_first_not_of("0123456789");
            if (digits==number.npos) digits=number.size();
            if (digits && digits<=3 && (digits==number.size() || (digits+1==number.size() &&
                number.back()>='A' && number.back()<='Z'))) {
                field="dex";
                display=Text(3-digits,'0')+Text(number);
            }
        }
    }
    if (subject.book=="kibo" && field=="stars" && row.site->key=="meta") field="guideStars";
    if (field=="评级分" && subject.book=="factor") field="factorScore";
    if (One(subject.book,{"hero","anima","gear"}) && One(field,{"stars","rarity","稀有度","レアリティ","品级"})) {
        if (auto stars=StarValue(display);!stars.empty()) {
            field="stars";
            display=stars;
        }
    }
    return {field,std::move(display)};
}

// Both released catalogues form a single evidence family. Look at the
// actual ID and unit in each one, independent of the reader's locale.
inline Text RegionalFact(const Directory& data,const Object& obj,View field,View region) {
    if (region!="cn" && region!="jp") return {};
    bool jp=region=="jp";
    if (!data.revisions[jp].version) return {};
    if (obj.book=="kibo" && atlas::detail::Get(data.pets,region)) {
        auto* pet=atlas::Find(data.pets,obj.id,region);
        if (!pet) return {};
        if (field=="コスト") {
            auto& roster=data.battles[jp];
            if (roster && roster->pets.contains(obj.id)) return std::to_string(roster->pets.at(obj.id).cost);
        }
        if (field=="dex" && pet->listed) {
            auto n=pet->number;
            auto end=n.find_first_not_of("0123456789");
            auto digits=end==n.npos?n.size():end;
            if (digits && digits<=3 && (digits==n.size() || (digits+1==n.size() && n.back()>='A' && n.back()<='Z')))
                return Text(3-digits,'0')+Text(n);
        }
        if (field=="st" && pet->stage>0) return std::to_string(pet->stage);
        if (field=="rar" && pet->rarity>0) return std::to_string(pet->rarity);
    }
    if (field=="stars" && (obj.book=="hero" || obj.book=="anima")) {
        auto& sheet=jp?data.heroes.jp:data.heroes.cn;
        if (sheet && sheet->rows.contains(obj.id)) {
            if (int stars=heroes::Stars(obj.book=="anima",sheet->rows.at(obj.id).rarity)) return std::to_string(stars);
        }
    }
    if (obj.book=="factor" && field=="factorScore")
        if (auto* r=library::Find(data.library.game[jp],library::Factor,obj.id)) return std::to_string(r->score);
    return {};
}
template<class Record>
inline void CatalogFacts(const Directory& data,const Object& subject,View key,Record record) {
    // Regional cost tables are the same publisher. The two translations
    // of the field guide also get just one vote. Only roster cost belongs
    // here, never the cost to deploy a skill or pay an upgrade.
    if (subject.book=="kibo" && key=="コスト") {
        for (auto& album:data.fieldbooks) if (album && album->pets.contains(subject.id))
            record(std::to_string(album->pets.at(subject.id).fee),View("ennead"),evidence::Edition{});
    }
    for (View region:{"cn","jp"}) {
        auto value=RegionalFact(data,subject,key,region);
        if (NumericFact(key,value))
            record(value,View("catalog"),evidence::Edition{Text(region),{},int(data.revisions[region=="jp"].version),evidence::Channel::Public});
    }
}

// Each immutable refresh builds its own decisions. Retiring or correcting
// an outlier requires no persistent blocklist or edits to a source snapshot.
inline void ReviewValues(const Directory& data,Matches& matches) {
    matches.consensus.clear();
    for (auto& [entity,subject]:matches.objects) {
        if (subject.articles.empty() || !One(subject.book,{"kibo","hero","gear","anima","item","factor","egg"})) continue;
        struct Ballot {
            std::vector<Text> variants;
            std::vector<evidence::Observation> observations;
            void Add(const Text& value,View family,const evidence::Edition& game) {
                auto index=std::find(variants.begin(),variants.end(),value)-variants.begin();
                if (index==std::ptrdiff_t(variants.size())) variants.push_back(value);
                observations.push_back({int(index),family,game});
            }
        };
        std::map<View,Ballot> fields;
        for (auto index:subject.articles) {
            auto& row=matches.links[index];
            if (!row.note || row.historical || row.manual.first!=life::Count) continue;
            auto game=FactEdition(row);
            for (auto& [key,value]:row.note->fields) {
                auto [field,display]=NormalizeFact(subject,row,key,value);
                if (NumericFact(field,display)) fields[field].Add(display,row.site->key,game);
            }
        }
        for (auto& [key,vote]:fields) {
            CatalogFacts(data,subject,key,[&](const auto& value,View source,auto game){vote.Add(value,source,game);});
            if (vote.variants.size()<2) continue;
            auto decision=evidence::Select({},vote.observations);
            if (decision.Consensus())
                matches.consensus.emplace(std::pair{entity,key},ConsensusValue{
                    vote.variants[decision.value],decision.agreed,decision.families});
        }
    }
}
