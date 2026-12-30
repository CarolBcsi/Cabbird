#pragma once
#include "atlas_petlab.hpp"
#include "atlas_vitals.hpp"

#include <memory>

namespace kibo::web::vitals {
inline bool DexForm(const petlab::Pet& p,Numbers& raw) {
    for (int i=0;i<Stats;++i) {
        auto it=std::find_if(p.templateValues.begin(),p.templateValues.end(),[i](auto a){return a.first==keys[i];});
        if (it==p.templateValues.end() || it->second<(i==Critical?0:1) || it->second>100000) return false;
        raw[i]=it->second;
    }
    return true;
}
inline bool DexTiers(const petlab::Source& src,Scale& rates) {
    for (int i=0;i<Trainable;++i) {
        auto it=std::find_if(src.talent.begin(),src.talent.end(),[i](auto& a){return a.attr==keys[i];});
        if (it==src.talent.end() || it->tiers.size()!=Ranks) return false;
        for (int j=0;j<Ranks;++j) {
            auto values=it->tiers[j];
            if (values[0]!=values[1] || values[0]<(i==Critical?0:1) || values[0]>(i==Critical?20000:500) ||
                (j && values[0]<=rates[i][j-1])) return false;
            rates[i][j]=values[0];
        }
    }
    return true;
}

struct Panel {
    evidence::Edition game;
    // Values as published on the CN guide, before any potential bonus.
    // They are whole points except for percentages in basis points.
    std::vector<Numbers> levels;
    bool operator==(const Panel&) const = default;
};
struct Inspect {
    std::shared_ptr<const Panel> panel;
    Text etag,modified;
    std::int64_t checked{},attempted{},retry{};
};
struct Collection {
    std::map<int,Inspect> rows;
    std::int64_t pause{};
    int resource{};
    const Panel* Find(int id) const {
        auto it=rows.find(id);
        return it==rows.end()?nullptr:it->second.panel.get();
    }
};
inline Numbers Project(const Numbers& raw,const Numbers& growth) {
    Numbers result{};
    for (int i=0;i<Stats;++i)
        result[i]=int(std::int64_t(raw[i])*growth[i]/((i==Critical || i==Stats-1)?1:10000));
    return result;
}
// The checked backup is immutable and never changes the fetch queue, ETags
// or last-checked times. A newer live edition always supersedes it.
namespace archive {
#include "atlas_panel_archive.inc"
inline constexpr int release=36293921;
inline const std::map<int,Panel>& Pages() {
    static const auto pages=[] {
        std::map<int,Panel> result;
        for (auto& [id,code]:archived) {
            auto& value=result[id];
            value.game={"cn","1.0.0.30",release,evidence::Channel::Public};
            value.levels.reserve(std::size(dictionary));
            for (auto& step:dictionary) value.levels.push_back(Project(code,step));
        }
        return result;
    }();
    return pages;
}
} // namespace archive

inline const Panel* Reference(const Collection& book,int id) {
    const auto* fresh=book.Find(id);
    if (fresh && fresh->game.resource>=archive::release) return fresh;
    const auto& pages=archive::Pages();
    auto it=pages.find(id);
    return it!=pages.end()?&it->second:fresh;
}
inline bool Aligns(const Panel& cn,const Data& d,const Numbers& raw) {
    if (cn.levels.empty() || cn.levels.size()!=d.curve.size()) return false;
    for (std::size_t i=0;i<cn.levels.size();++i) if (Project(raw,d.curve[i])!=cn.levels[i]) return false;
    return true;
}
struct Comparison {
    bool jp{},dex{},different{},split{},matchA{},matchB{},current{},corroborated{};
    Numbers alt{};
    Scale extra{};
    const petlab::Source* source{};
    evidence::Choice choice;
    // Explicit switches (0 or 1) only affect this calculation. 2 is automatic.
    bool UseOther(int mode) const {
        if (choice.Consensus() && different) return choice.value==1;
        return dex && (!jp || mode==1 || (mode==2 && choice.value==1));
    }
};
inline Comparison Compare(int id,View region,const Data& d,const std::array<const petlab::Source*,6>& pool,
                          const Panel* panel,int knownBuild) {
    Comparison r;
    r.jp=d.units.contains(id);
    r.current=panel && panel->game.resource>=knownBuild && panel->game.channel==evidence::Channel::Public;
    if (r.jp && panel) r.matchA=Aligns(*panel,d,d.units.at(id).base);
    // Translations share one vote, including when they disagree. Select a
    // reproducible representative for presentation across all three regions.
    struct Copy {Numbers raw;Scale scale;const petlab::Source* source;};
    std::vector<Copy> copies;
    for (int pick:{0,1,2}) {
        auto src=pool[pick];
        if (!src || src==r.source || !src->pets.contains(id)) continue;
        Numbers raw{};
        Scale scale{};
        if (!DexForm(src->pets.at(id),raw) || !DexTiers(*src,scale)) continue;
        auto& g=src->game;
        copies.push_back({raw,scale,src});
        bool matches=panel && Aligns(*panel,d,raw);
        if (r.source) {
            auto& old=r.source->game;
            if (raw!=r.alt || scale!=r.extra) r.split=true;
            auto priority=[&](const evidence::Edition& v,bool same) {
                return std::tuple(v.channel!=evidence::Channel::Test,!v.historical,
                    v.channel==evidence::Channel::Public,r.current && same);
            };
            auto a=priority(old,r.matchB), b=priority(g,matches);
            if (evidence::Earlier(g,old) || (!evidence::Earlier(old,g) && b<=a)) continue;
        }
        r.alt=raw;r.extra=scale;r.source=src;r.matchB=matches;
    }
    r.dex=r.source!=nullptr;
    r.different=r.jp && r.dex && (d.units.at(id).base!=r.alt || d.rates!=r.extra);
    std::vector<evidence::Observation> readings;
    if (r.jp) readings.push_back({0,"azupuro",{"jp",d.revision,0,evidence::Channel::Unknown}});
    for (auto& copy:copies) {
        int value=r.jp && copy.raw==d.units.at(id).base && copy.scale==d.rates?0:
            copy.raw==r.alt && copy.scale==r.extra?1:2;
        readings.push_back({value,"dex",copy.source->game});
    }
    // Whole-number panels cannot distinguish every pair of source templates.
    // A CN base panel never validates talent multipliers or an entire JP client.
    if (r.current && (r.matchA || r.matchB) && (!r.different || (r.matchA!=r.matchB && d.rates==r.extra))) {
        r.corroborated=true;
        readings.push_back({r.matchA?0:1,"archive",panel->game});
    }
    r.choice=evidence::Select(region,readings);
    if (r.choice.value>1 || (r.current && !r.choice.Consensus() && !(r.matchA || r.matchB)))
        r.choice={-1,evidence::Reason::Unsettled,true};
    return r;
}
} // namespace kibo::web::vitals
