// Materialize only public timing and damage coefficients. Personal panels
// stay in the score worker; no per-player process or extra network route.
#include "web/atlas_encounter_sync.hpp"
#include "web/atlas_rotation.hpp"
#include <ctime>
#include <iostream>

namespace {
using namespace kibo::web::encounter;
Json Window(const Book& book, Setting s, Target t, const Text& sequence) {
    if (sequence.empty() || !rotation::Valid(sequence)) return nullptr;
    // Standard single target, always in its initial phase. Stagger does
    // not feed back into damage or shorten the comparison window.
    t.breakSeconds=0;
    constexpr int unit=10000;
    s.crit=0;s.critical=unit;
    s.power=s.health=s.defense=s.poise=unit;
    const auto trial=rotation::Simulate(book,s,t,sequence);
    if (trial.truncated || !trial.missed.empty() || trial.hits.empty() ||
        trial.duration<=0 || trial.duration>180 || trial.hits.size()>1000) return nullptr;
    Json rows=Json::array();
    for (const auto& h:trial.hits) {
        const auto& v=h.value;
        if (h.extra || h.broken || !v.measured || v.chance!=0 || v.unrounded<0 ||
            v.uncappedStance<0 || !std::isfinite(v.unrounded+v.uncappedStance) ||
            (v.scale!=1 && v.scale!=3 && v.scale!=5)) return nullptr;
        rows.push_back({v.scale,v.unrounded/unit,v.uncappedStance/unit});
    }
    return {{"actions",sequence},{"seconds",trial.duration},{"end",trial.energy[0]},{"hits",rows}};
}
Json Project(const Book& book) {
    Setting s;
    Target t=Opponent(book,s.raid,s.enemy,s.foeLevel);
    if (!t.foe || t.id!=s.enemy || t.fallback || !t.stance ||
        At(t.foe->at("base"),215,-1)>=0 || At(t.foe->at("base"),216,-1)>=0) return nullptr;
    Json templates=Json::object();
    for (auto& [actor,source]:book.heroes) {
        s.actor=actor;
        const auto& clock=book.Times(actor);
        auto burst=Window(book,s,t,rotation::Preset(clock));
        auto chain=rotation::Chain(clock);
        auto steady=Window(book,s,t,chain+"s"+chain+"h"+chain);
        // Some skills spawn unmeasured follow-up hits. Use an entirely
        // measured action sequence or omit that window, never drop hits.
        if (steady.is_null()) steady=Window(book,s,t,chain+"s"+chain);
        if (steady.is_null()) steady=Window(book,s,t,chain);
        if (burst.is_null()) burst=Window(book,s,t,chain+"u"+chain);
        if (!burst.is_null() || !steady.is_null())
            templates[std::to_string(actor)]={{"burst",burst},{"steady",steady}};
    }
    return {{"version",Label(book.base->doc.at("meta"),"game")},{"enemy",t.id},
            {"stage",t.stage},{"level",t.level},{"gauge",t.stance},{"skill",s.skill},{"actorLevel",s.level},
            {"templates",templates}};
}
}
int main(int argc,char** argv) try {
    if (argc!=2) return 2;
    feed::Refresh cache;
    if (!cache.Load(argv[1],std::time(nullptr)) || !cache.ready || !cache.ready->complete()) return 2;
    auto model=Project(*cache.ready);
    if (model.is_null() || model.at("templates").empty()) return 2;
    std::cout<<model.dump()<<'\n';
    return std::cout?0:2;
} catch (...) {return 2;}
