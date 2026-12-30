#pragma once

#include "protocol.hpp"
#include "web/directory.hpp"
#include "web/atlas_text.hpp"

namespace kibo::peers {

// A read-only, bounded view of the same published counts as /wild and /hatch.
// The request never includes an individual's grades, jobs, traits or result.
template<class Params>
Filter Selection(const Params& params) {
    for (const auto& [key,value]:params)
        if (key!="region" && key!="period" && key!="source" && key!="species" &&
            key!="egg" && key!="affix") throw InvalidRequest{};
    auto f=ParseFilter(params,false);
    if (!params.count("region") || !params.count("source") || !params.count("period") || !f.period ||
        (f.source!=-2 && f.source!=-4 && f.source!=1 && f.source!=5 && !IsHatchSource(f.source)) ||
        (!f.species && !f.egg) || (params.count("species") && !f.species) ||
        (params.count("egg") && (!f.egg || f.source!=-5)) || (params.count("affix") && !f.egg))
        throw InvalidRequest{};
    return f;
}

inline std::string Label(std::string_view text) {
    if (text.size()>120 || text.find_first_of("<>{}%#")!=text.npos ||
        std::any_of(text.begin(),text.end(),[](unsigned char c){return c<32 || c==127;})) return {};
    return std::string(text);
}

inline std::array<std::string,3> Names(const Filter& f,int id) {
    auto* ref=web::FindName(id);
    auto name=[&](bool jp) {
        if (f.directory) {
            auto live=f.directory->Title(web::Subject::Kibo,id,jp);
            if (!live.empty()) return Label(live);
        }
        return ref?Label(jp?ref->ja:ref->zh):std::string{};
    };
    auto cn=name(false);
    return {cn,ref && !ref->tw.empty()?Label(ref->tw):Label(web::Traditional(cn)),name(true)};
}

inline std::string Describe(const Stats& s) {
    const auto& f=s.filter;
    Json result{{"v",1},{"region",f.region},{"period",f.period},{"day",f.day},{"source",f.source},
                {"species",f.species},{"egg",f.egg},{"affix",f.affix},{"published",s.total.published},
                {"counts",s.total.counts}};
    if (!s.total.published) return result.dump();
    if (!f.species) {
        // Keep the full denominator. Do not turn the most common outcomes
        // into 100% when there are additional species beyond this shortlist.
        auto& rows=result["outcomes"]=Json::array();
        for (const auto& row:s.species) {
            if (!row.data.published || row.id<=0) continue;
            if (rows.size()==32) { result["more"]=true; break; }
            rows.push_back({row.id,row.data.counts,Names(f,row.id)});
        }
        return result.dump();
    }
    auto& bands=result["bands"]=Json::array();
    auto add=[&](int kind,const Counts& c) {
        if (!c.published) return;
        bands.push_back({kind,c.grades,c.crowns,c.axes});
    };
    if (f.source==-4) add(0,s.total);
    else {
        add(6,s.total);
        if (IsHatchSource(f.source)) add(0,s.ordinary);
        for (int k=1;k<=5;++k) add(k,s.byKind[k-1]);
    }
    // Never truncate a histogram. A future oversized group can still be
    // explored on the website, while the six axes remain usable here.
    auto& jobs=result["jobs"]=Json::array();
    auto& traits=result["traits"]=Json::array();
    for (int k=0;k<6;++k) {
        const auto& group=s.labor[k];
        for (const auto& [job,scores]:group.scores) {
            auto list=Json::array();
            for (auto [score,n]:scores) list.push_back({score,n});
            jobs.push_back({k,job,std::move(list)});
        }
        const auto& t=s.talents[k];
        if (!t.read) continue;
        auto list=Json::array();
        for (auto [id,n]:t.bins) list.push_back({id,n});
        traits.push_back({k,t.read,std::move(list)});
    }
    if (jobs.dump().size()>26000) { jobs.clear(); result["jobsOmitted"]=true; }
    if (traits.dump().size()>22000) { traits.clear(); result["traitsOmitted"]=true; }
    return result.dump();
}
} // namespace kibo::peers
