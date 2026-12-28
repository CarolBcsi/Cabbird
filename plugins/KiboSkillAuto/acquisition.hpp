// SPDX-License-Identifier: AGPL-3.0-only
// Acquisition and routes: z1364525045 (#353) | Native C++ port: CarolBicsi
#pragma once
#include "model.hpp"
#include "capture_points.generated.hpp"
#include <memory>
#include <stdexcept>

namespace ksa {
enum class Source { Regular, HatchOnly, Gift, Weekly, Periodic };

inline Source Origin(int species, std::string_view suffix) {
    if (suffix == "A" || suffix == "B") return Source::Gift;
    if (species == 500537 || species == 500364) return Source::Weekly;
    if (species == 500220 || species == 500313) return Source::Periodic;
    // PR #353's hatch-only list includes evolved forms and excludes gifts.
    constexpr int only[] = {
        500020,500026,500054,500055,500056,500069,500070,500079,500080,500081,
        500110,500111,500167,500168,500244,500245,500246,500258,500259,500260,
        500261,500262,500263,500319,500320,500609,500610,500611,500764,500765,
        500766,500871
    };
    return std::binary_search(std::begin(only),std::end(only),species) ? Source::HatchOnly : Source::Regular;
}
inline bool Manual(Source kind) {
    return kind == Source::Gift || kind == Source::Weekly || kind == Source::Periodic;
}
inline bool ValidPoint(const CapturePoint& point) {
    if (point.scene==200) return false;
    if (point.kind == 'f' && !point.hasAppear) return true;
    return (point.petId == 500304 || point.petId == 500211) && (point.kind == 'w' || point.kind == 'f');
}
struct Breed {
    int number{};
    std::string name;
    Source kind{};
    bool world{};
};
struct Rank {
    int parent{}, level{};
    std::vector<std::pair<int,int>> items;
};
struct EggRate {
    int id{};
    double fraction{};
};
struct SourceBook {
    std::map<int,Breed> species;
    std::map<int,Rank> ranks; // keyed by the resulting form
    std::map<int,std::string> eggs;
    std::map<int,std::string> choices;
    std::map<int,std::vector<EggRate>> rates;

    // A conditional spawn can already be nearby. Only NextPoint requires a
    // fixed destination. Analyze still excludes manual and hatch-only species.
    void IndexWorldSpecies() {
        for (const auto& point : kCapturePoints)
            if (auto it = species.find(point.petId); it != species.end()) it->second.world = true;
    }

    // JP egg_prob_list selects the pool. egg_pooltype then weights the
    // possible species within it. Pity and other account modifiers are not base odds.
    void AddPool(int egg,int basisPoints,const std::vector<std::vector<int>>& weights) {
        int total{};
        for (const auto& pair : weights) {
            if (pair.size() != 2 || pair[0] <= 0 || pair[1] <= 0 || pair[1] > INT32_MAX - total)
                throw std::runtime_error("Invalid Kibo egg pool weights");
            total += pair[1];
        }
        if (!total || basisPoints <= 0 || basisPoints > 10000)
            throw std::runtime_error("Invalid Kibo egg pool probability");
        for (const auto& pair : weights) {
            auto& entries = rates[pair[0]];
            auto it = std::find_if(entries.begin(),entries.end(),[&](const EggRate& x){return x.id == egg;});
            const double chance = (basisPoints / 10000.) * pair[1] / total;
            if (it == entries.end()) entries.push_back({egg,chance});
            else it->fraction += chance;
        }
    }
};
struct Egg {
    std::uint32_t guid{}, id{}, card{}, stake{};
    bool idle{};
};
struct EggHint {
    int id{};
    double fraction{};
    int owned{}, idle{};
    std::string name, choice;
};
struct Gap {
    Source kind{};
    bool world{};
    std::string name, base, parent;
    int species{}, number{}, level{}, idleEggs{}, ownedEggs{};
    std::vector<Guid> sources;
    std::vector<EggHint> hints;
};
struct Acquisition {
    std::map<int,Gap> missing;
    int evolvable{}, heldEggs{}, withEggs{}, hatchOnly{}, capturable{}, gifts{}, weekly{}, periodic{};
    const Gap* Find(int id) const {
        const auto it = missing.find(id);
        return it == missing.end() ? nullptr : &it->second;
    }
};

template<class CanEvolve>
inline Acquisition Analyze(const SourceBook& book,const std::vector<Entry>& entries,
                           const std::vector<Egg>& eggs,CanEvolve eligible) {
    Acquisition result;
    std::map<int,const Entry*> catalog;
    std::map<int,std::pair<int,int>> stock;
    for (const auto& entry : entries) catalog.emplace(entry.species,&entry);
    for (const auto& egg : eggs) {
        auto& [all,idle] = stock[static_cast<int>(egg.id)];
        ++all;
        if (egg.idle) ++idle;
    }
    for (const auto& entry : entries) {
        if (!entry.Missing()) continue;
        const auto& info = book.species.at(entry.species);
        auto& gap = result.missing[entry.species];
        gap.species = entry.species;
        gap.name = entry.name;
        gap.number = entry.codex;
        gap.kind = info.kind;
        result.gifts += info.kind == Source::Gift;
        result.weekly += info.kind == Source::Weekly;
        result.periodic += info.kind == Source::Periodic;
        if (Manual(info.kind)) continue;
        gap.world = info.world && info.kind != Source::HatchOnly;
        result.capturable += gap.world;
        result.hatchOnly += info.kind == Source::HatchOnly;
        if (auto rank = book.ranks.find(entry.species); rank != book.ranks.end()) {
            const auto& rule = rank->second;
            const auto& parent = book.species.at(rule.parent);
            gap.parent = parent.name;
            gap.level = rule.level;
            auto previous = catalog.find(rule.parent);
            if (previous != catalog.end() && !Manual(parent.kind)) {
                const auto& source = *previous->second;
                // Never remove the last usable copy of an unfinished task.
                if (source.done || source.available.size() > 1)
                    for (Guid guid : source.available)
                        if (eligible(guid,rule)) gap.sources.push_back(guid);
            }
        }
        result.evolvable += !gap.sources.empty();
        int stage = entry.species;
        std::set<int> visited;
        while (!book.rates.contains(stage) && book.ranks.contains(stage)) {
            if (!visited.insert(stage).second) throw std::runtime_error("Invalid Kibo evolution chain");
            stage = book.ranks.at(stage).parent;
        }
        if (!book.rates.contains(stage)) continue;
        if (stage != entry.species) gap.base = book.species.at(stage).name;
        for (auto rate : book.rates.at(stage)) {
            auto [owned,idle] = stock[rate.id];
            const auto box = book.choices.find(rate.id);
            gap.hints.push_back({rate.id,rate.fraction,owned,idle,book.eggs.at(rate.id),
                                 box == book.choices.end() ? std::string{} : box->second});
            // A base-form egg is a hint, never a direct acquisition of a higher form.
            if (stage == entry.species) {
                gap.ownedEggs += owned;
                gap.idleEggs += idle;
            }
        }
        std::sort(gap.hints.begin(),gap.hints.end(),[](const EggHint& a,const EggHint& b) {
            return a.fraction != b.fraction ? a.fraction > b.fraction : a.id < b.id;
        });
        result.heldEggs += gap.ownedEggs > 0;
        result.withEggs += gap.idleEggs > 0;
    }
    return result;
}

inline const CapturePoint* NextPoint(const Acquisition& plan,int scene,const std::array<float,3>& pos,
                                     const std::set<int>& attempted,const std::set<int>& visited,
                                     bool otherMap = false) {
    const CapturePoint* best{};
    double closest{};
    for (int i = 0; i < kCapturePointCount; ++i) {
        const auto& p = kCapturePoints[i];
        if ((otherMap ? p.scene == scene : p.scene != scene) || !ValidPoint(p) ||
            visited.contains(i) || attempted.contains(p.petId)) continue;
        const auto* gap = plan.Find(p.petId);
        if (!gap || !gap->world || Manual(gap->kind)) continue;
        if (otherMap) return &p; // Distances do not compare across maps. Re-scan after arrival.
        const double x = p.x - pos[0], z = p.z - pos[2], squared = x*x + z*z;
        if (!best || p.hasAppear < best->hasAppear || (p.hasAppear == best->hasAppear && squared < closest)) {
            best = &p;
            closest = squared;
        }
    }
    return best;
}
} // namespace ksa
