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

inline Json SaveHatch(const Incubator& farm) {
    Json labels=Json::array(),eggs=Json::array();
    for (const auto& [id,p]:farm.labels) labels.push_back(Json::array({id,p.first,p.second}));
    for (const auto& [id,egg]:farm.eggs) {
        Json groups=Json::array();
        for (const auto& [key,weights]:egg.groups) groups.push_back(Json::array({key,WeightText(weights)}));
        eggs.push_back(Json::array({id,egg.seconds,WeightText(egg.quantities),WeightText(egg.traits),
                                    WeightText(egg.guarantees),std::move(groups)}));
    }
    return Json::array({std::move(labels),std::move(eggs)});
}
inline bool RestoreHatch(Source& source,const Json& data) {
    if (!data.is_array() || data.size()!=2 || !data[0].is_array() || data[0].size()>512 ||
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
    source.hatch=std::move(farm);
    return true;
}
