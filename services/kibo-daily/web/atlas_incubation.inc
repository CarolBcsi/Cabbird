// Use the original egg ID, not probList. Each pool is conditional.
// Guarantees are independent of its relative weights.
inline bool ReadWeights(View input,Weights& out,int maxKey=999999999,bool zero=false) {
    if (input.empty() || input.size()>16384 || !out.empty()) return false;
    for (;;) {
        const auto end=input.find('|');
        auto pair=input.substr(0,end);
        const auto sep=pair.find('#');
        if (sep==pair.npos || out.size()>=512) return false;
        const auto key=pair.substr(0,sep);
        const int id=Positive(key),weight=Positive(pair.substr(sep+1));
        if ((!id && !(zero && key=="0")) || id>maxKey || !weight || !out.emplace(id,weight).second) return false;
        if (end==input.npos) return true;
        input.remove_prefix(end+1);
    }
}
inline Text WeightText(const Weights& weights) {
    Text out;
    for (auto [key,value]:weights) {
        if (!out.empty()) out+='|';
        out+=std::to_string(key)+"#"+std::to_string(value);
    }
    return out;
}
inline bool CheckEgg(const Incubation& egg,const Incubator& farm,std::vector<int>& pool) {
    if (egg.seconds<=0 || egg.seconds>366*86400 || egg.groups.empty() || egg.groups.size()>4 ||
        egg.traits.empty() || egg.quantities.empty()) return false;
    for (auto [id,_]:egg.traits) if (!farm.labels.contains(id)) return false;
    std::set<int> all,seen;
    for (const auto& [id,weights]:egg.groups) {
        if (id<=0 || weights.empty() || !seen.insert(id).second) return false;
        for (auto [pet,_]:weights) all.insert(pet);
    }
    if (all.empty() || all.size()>512) return false;
    pool.assign(all.begin(),all.end());
    return true;
}
inline bool AddLabel(Incubator& farm,int id,Text title,Text text) {
    return id>0 && id<=512 && Label(title) && !text.empty() && Plain(text,720) &&
        farm.labels.emplace(id,std::make_pair(std::move(title),std::move(text))).second;
}
inline bool EggPools(Source& source,const Json& eggs,const Json& groups,const Json& pools,
                     const Json& traits,const char* lang) {
    auto farm=std::make_shared<Incubator>();
    const auto& labels=traits.at("texts").at(lang);
    for (const auto& row:traits.at("rows")) {
        if (!AddLabel(*farm,Number(row.at("id")),LabelAt(labels,row.at("affixname")),
                      LabelAt(labels,row.at("affixtxt")))) return false;
    }
    std::map<int,Weights> kinds;
    for (const auto& pool:pools.at("rows")) {
        const auto id=Number(pool.at("id"));
        if (id<=0 || !ReadWeights(String(pool.at("poolTypeProb")),kinds[id])) return false;
    }
    for (const auto& r:eggs.at("rows")) {
        int id=Number(r.at("id"));
        if (id<=0 || !source.rows.contains(id)) return false;
        auto& egg=farm->eggs[id];
        egg.seconds=Number(r.at("eggTime"));
        if (!ReadWeights(String(r.at("affixquantityweight")),egg.quantities,32,true) ||
            !ReadWeights(String(r.at("affixweight")),egg.traits,512)) return false;
    }
    for (const auto& group:groups.at("rows")) {
        const int id=Number(group.at("id"));
        auto it=source.rows.find(id);
        if (it==source.rows.end()) continue;
        auto& egg=farm->eggs.at(id);
        if (!egg.groups.empty()) return false;
        for (int i=1;i<=4;++i) {
            const int key=Number(group.at("kipopool"+std::to_string(i)));
            if (!key) continue;
            if (!kinds.contains(key)) return false;
            egg.groups.emplace_back(key,kinds.at(key));
        }
        const auto rule=String(group.at("guaranteegroup4"));
        if (!rule.empty() && !ReadWeights(rule,egg.guarantees)) return false;
        if (!CheckEgg(egg,*farm,it->second.pool)) return false;
    }
    for (const auto& [_,row]:source.rows) if (row.pool.empty()) return false;
    source.hatch=std::move(farm);
    return true;
}

inline bool ValidRule(const EggRule& r,const Incubation& egg) {
    auto bounded=[](const Weights& a,int limit,int maximum=999999999) {
        if (a.empty() || a.size()>std::size_t(limit)) return false;
        for (auto [id,n]:a) if (id<0 || id>maximum || n<=0 || n>10000000) return false;
        return true;
    };
    if (r.builder<1 || r.probabilities<1 || r.sumMin<1 || r.sumMax<r.sumMin || r.sumMax>600 ||
        r.gradeMin<1 || r.gradeMax<r.gradeMin || r.gradeMax>100 ||
        r.sumMin<6*r.gradeMin || r.sumMax>6*r.gradeMax ||
        r.limit<0 || r.limit>100000 || r.guarantee<0 || (r.limit>0)!=(r.guarantee>0) ||
        (r.repeat!=0 && r.repeat!=1) || (r.limit>0 && egg.guarantees.empty()) ||
        !bounded(r.chances,4) || !bounded(r.amount,32,31) || !bounded(r.quality,32,32) ||
        !bounded(r.innate,32,32) || !bounded(r.appearances,32,31) ||
        r.chances.size()!=egg.groups.size()) return false;
    int sum=0;
    for (const auto& [key,group]:egg.groups) {
        if (group.empty() || !r.chances.contains(key)) return false;
        sum+=r.chances.at(key);
    }
    return sum==10000;
}
inline bool ExtraWeights(View seq,Weights& values) {
    // The builder tables retain explicitly disabled grades with weight 0.
    if (seq.empty() || seq.size()>2048) return false;
    for (;;) {
        auto next=seq.find('|');
        auto pair=seq.substr(0,next);
        auto split=pair.find('#');
        if (split==pair.npos) return false;
        auto key=pair.substr(0,split),value=pair.substr(split+1);
        auto n=Positive(key),w=Positive(value);
        if ((!n && key!="0") || (!w && value!="0")) return false;
        if (w && !values.emplace(n,w).second) return false;
        if (next==seq.npos) return !values.empty();
        seq.remove_prefix(next+1);
    }
}
inline bool ParseRange(View s,int& low,int& high) {
    auto middle=s.find('|');
    if (middle==s.npos) return false;
    low=Positive(s.substr(0,middle));
    high=Positive(s.substr(middle+1));
    return low>0 && high>=low;
}
template<class Load> inline bool EggRules(Source& source,const Json& eggs,const Json& members,Load& load) {
    if (!source.hatch) return false;
    using Index=std::map<int,const Json*>;
    auto keyed=[](const Json& a,const char* key) {
        Index index;
        for (const auto& v:a.at("rows")) {
            auto n=Number(v.at(key));
            if (n>0 && !index.emplace(n,&v).second) return Index{};
        }
        return index;
    };
    const auto chances=load("egg_prob_list"),guarantees=load("egg_guarantee"),
        rule=load("pet_builder_rule"),builders=load("pet_builder");
    auto probability=keyed(chances,"probList"),pool=keyed(members,"id"),byId=keyed(guarantees,"guaranteeId"),
        buildKey=keyed(rule,"id"),build=keyed(builders,"ID");
    auto next=std::make_shared<Incubator>(*source.hatch);
    next->rules.clear();
    for (auto& row:eggs.at("rows")) {
        int id=Number(row.at("id"));
        int list=Number(row.at("probList")),key=Number(row.at("petBuilderRuleId"));
        if (!next->eggs.contains(id) || !probability.contains(list) || !pool.contains(id) ||
            !buildKey.contains(key) || next->rules.contains(id)) return false;
        auto& r=next->rules[id];
        auto& egg=next->eggs.at(id);
        r.probabilities=list;
        r.builder=Number(buildKey.at(key)->at("petBuilderId"));
        if (!build.contains(r.builder)) return false;
        auto& builder=*build.at(r.builder);
        if (!ParseRange(String(builder.at("talent")),r.sumMin,r.sumMax) ||
            !ParseRange(String(builder.at("talentRange")),r.gradeMin,r.gradeMax) ||
            !ExtraWeights(String(builder.at("geneNum")),r.amount) ||
            !ExtraWeights(String(builder.at("geneQuality")),r.quality) ||
            !ExtraWeights(String(builder.at("talentdnaQuality")),r.innate) ||
            !ExtraWeights(String(row.at("petProb")),r.appearances)) return false;
        auto& map=*pool.at(id);
        auto& weights=*probability.at(list);
        // Four slots in current eggs correspond to SSR, SR, R5, R3.
        // Reject other distributions instead of assigning leftover weight.
        constexpr std::array fields{"probability_SSR","probability_SR","probability_R5","probability_R3"};
        for (std::size_t i=0;i<fields.size();++i) {
            auto group=Number(map.at("kipopool"+std::to_string(i+1))),weight=Number(weights.at(fields[i]));
            if ((group>0)!=(weight>0) || (group>0 && !r.chances.emplace(group,weight).second)) return false;
        }
        if (!egg.guarantees.empty()) {
            r.guarantee=Positive(String(map.at("guaranteegrouprule")));
            if (!byId.contains(r.guarantee)) return false;
            auto& g=*byId.at(r.guarantee);
            if (Number(g.at("guaranteeType"))!=3 || Number(g.at("guarantee"))!=1) return false;
            r.limit=Number(g.at("guaranteeCount"));
            r.repeat=Number(g.at("isRepeatable"));
        }
        if (!ValidRule(r,egg)) return false;
    }
    if (next->rules.size()!=next->eggs.size()) return false;
    source.hatch=std::move(next);
    return true;
}
inline Json EncodeRule(int id,const EggRule& r) {
    return Json::array({id,r.probabilities,r.guarantee,r.limit,r.repeat,r.builder,r.sumMin,r.sumMax,
        r.gradeMin,r.gradeMax,WeightText(r.chances),WeightText(r.amount),WeightText(r.quality),
        WeightText(r.innate),WeightText(r.appearances)});
}
inline bool ReadRule(Incubator& farm,const Json& row) {
    if (!row.is_array() || row.size()!=15) return false;
    int id=Number(row[0]);
    if (!farm.eggs.contains(id) || farm.rules.contains(id)) return false;
    auto& r=farm.rules[id];
    r.probabilities=Number(row[1]);r.guarantee=Number(row[2]);r.limit=Number(row[3]);r.repeat=Number(row[4]);
    r.builder=Number(row[5]);r.sumMin=Number(row[6]);r.sumMax=Number(row[7]);r.gradeMin=Number(row[8]);r.gradeMax=Number(row[9]);
    return ReadWeights(String(row[10]),r.chances) && ReadWeights(String(row[11]),r.amount,31,true) &&
           ReadWeights(String(row[12]),r.quality,32) && ReadWeights(String(row[13]),r.innate,32) &&
           ReadWeights(String(row[14]),r.appearances,31,true) && ValidRule(r,farm.eggs.at(id));
}

inline Json SaveHatch(const Incubator& farm) {
    Json labels=Json::array(),eggs=Json::array();
    for (const auto& [id,p]:farm.labels) labels.push_back(Json::array({id,p.first,p.second}));
    for (const auto& [id,egg]:farm.eggs) {
        Json groups=Json::array();
        for (const auto& [key,weights]:egg.groups) groups.push_back(Json::array({key,WeightText(weights)}));
        eggs.push_back(Json::array({id,egg.seconds,WeightText(egg.quantities),WeightText(egg.traits),
                                    WeightText(egg.guarantees),std::move(groups)}));
    }
    auto data=Json::array({std::move(labels),std::move(eggs)});
    if (!farm.rules.empty()) {
        auto more=Json::array();
        for (auto& [id,rule]:farm.rules) more.push_back(EncodeRule(id,rule));
        data.push_back(std::move(more));
    }
    return data;
}
inline bool RestoreHatch(Source& source,const Json& data) {
    if (!data.is_array() || (data.size()!=2 && data.size()!=3) || !data[0].is_array() || data[0].size()>512 ||
        !data[1].is_array() || data[1].size()!=source.rows.size()) return false;
    auto farm=std::make_shared<Incubator>();
    for (const auto& r:data[0]) {
        if (!r.is_array() || r.size()!=3 || !AddLabel(*farm,Number(r[0]),Text(String(r[1])),Text(String(r[2]))))
            return false;
    }
    for (const auto& r:data[1]) {
        if (!r.is_array() || r.size()!=6 || !r[5].is_array() || r[5].size()>4 || !r[4].is_string()) return false;
        const auto id=Number(r[0]);
        auto it=source.rows.find(id);
        if (it==source.rows.end() || farm->eggs.contains(id)) return false;
        auto& egg=farm->eggs[id];
        egg.seconds=Number(r[1]);
        if (!ReadWeights(String(r[2]),egg.quantities,32,true) || !ReadWeights(String(r[3]),egg.traits,512)) return false;
        if (!String(r[4]).empty() && !ReadWeights(String(r[4]),egg.guarantees)) return false;
        for (const auto& g:r[5]) {
            if (!g.is_array() || g.size()!=2) return false;
            Weights weights;
            if (!ReadWeights(String(g[1]),weights)) return false;
            egg.groups.emplace_back(Number(g[0]),std::move(weights));
        }
        std::vector<int> pool;
        if (!CheckEgg(egg,*farm,pool) || pool!=it->second.pool) return false;
    }
    if (data.size()==3) {
        if (!data[2].is_array() || data[2].size()!=farm->eggs.size()) return false;
        for (const auto& rule:data[2]) if (!ReadRule(*farm,rule)) return false;
    }
    source.hatch=std::move(farm);
    return true;
}
