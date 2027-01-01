// SPDX-License-Identifier: AGPL-3.0-only
#pragma once
#include "kibo_appearance.hpp"
#include <algorithm>
#include <array>
#include <chrono>
#include <cmath>
#include <cstdint>
#include <map>
#include <memory>
#include <optional>
#include <set>
#include <compare>
#include <string>
#include <string_view>
#include <vector>
#include <utility>

namespace damage_stats {
// The host's entity_id identifies the managed object only while it lives.
// One dungeon can recycle that object across waves. Keep the positive
// gameplay identity/config pair separate from untagged host addresses.
inline std::uint64_t BattleTargetId(std::uint64_t address,int entity,int config) {
    if (entity<=0 || config<=0) return address;
    return (std::uint64_t{1}<<63) | (std::uint64_t(entity)<<32) | std::uint32_t(config);
}

struct HitKey {
    std::uint64_t id;
    int version;
    std::uint32_t index;
    bool operator==(const HitKey&) const = default;
};

class HitWindow {
    bool primed{};
    std::vector<HitKey> previous;
public:
    std::vector<std::size_t> Update(const std::vector<HitKey>& current) {
        std::vector<std::size_t> fresh;
        if (primed) {
            for (std::size_t i = 0; i < current.size(); ++i) {
                if (std::find(previous.begin(), previous.end(), current[i]) == previous.end())
                    fresh.push_back(i);
            }
        }
        previous = current;
        primed = true;
        return fresh;
    }
};

struct LiveDetail {
    double damage{};
    unsigned hits{};
    std::string target;
};
enum class SourceKind { Unknown, Hero, Pet };
struct LiveSource {
    std::string actor;
    int skill{};
    std::string target;
    SourceKind kind{};
    std::uint64_t targetId{};
    std::uint64_t petGuid{};
    auto operator<=>(const LiveSource&) const = default;
};
struct LiveTotals {
    int player{};
    std::string name;
    double hero{}, pet{};
    int latestSkill{};
    bool local{};
    void Credit(SourceKind kind, int skill, double amount) {
        if (kind == SourceKind::Hero) hero += amount;
        if (kind == SourceKind::Pet) pet += amount;
        if (skill > 0) latestSkill = skill;
        total += amount;
        ++hits;
    }
    double total{};
    double observedDamage{}, teamDamage{};
    unsigned hits{};
};
struct LiveRow : LiveTotals {
    std::map<LiveSource, LiveDetail> sources;
};

inline constexpr std::size_t kDamageBins = 40;
inline constexpr auto kIdleTimeout = std::chrono::seconds(15);
// Include the last hit in the last bin. Use the same boundaries for live data and replays.
inline std::size_t DamageBin(std::uint64_t offset, std::uint64_t duration) {
    return (std::min)(static_cast<std::size_t>(double(offset) * kDamageBins / double(duration)), kDamageBins - 1);
}
struct Fight {
    unsigned number{};
    double seconds{}, total{};
    std::vector<LiveRow> rows;
    std::int64_t started{};
    std::array<std::uint64_t,kDamageBins> curve{};
    bool from_archive{};
    int map{}, dungeon{};
    std::string Location() const {
        return dungeon > 0 ? "dungeon:" + std::to_string(dungeon) : std::to_string(map);
    }
    std::chrono::steady_clock::time_point lastDamage{};
    // Three players, each with up to three heroes and three companions.
    // Keep owner identity even when the same hero appears on both teams.
    struct Portrait {
        SourceKind kind{};
        int config{};
        bool linked{};
        unsigned form{};
        KiboColors colors;
        int player{};
    };
    std::array<Portrait,18> lineup{};
    bool hasDetails{true};
    bool VisibleOnMeter(std::chrono::steady_clock::time_point now) const {
        return !from_archive && now - lastDamage < kIdleTimeout;
    }
};
using Fights = std::vector<std::shared_ptr<const Fight>>;
struct HitTraits {
    int type{-1},element{-1},category{-1};
};
// Use the final scoreboard only for a closed team with a confirmed counter
// after every player's last scoring hit. A lagging partial score is not final.
template<class Id> struct ClosingScores {
    std::map<Id,std::uint64_t> last;
    void Hit(const Id& id) { last[id]=0; }
    void Score(const Id& id,std::uint64_t total,bool confirmed) { last[id]=confirmed ? total : 0; }
    std::uint64_t Total() const {
        if (last.size()<2 || last.size()>3) return 0;
        std::uint64_t sum{};
        for (const auto& [_,value]:last) {
            if (!value || value>INT32_MAX) return 0;
            sum+=value;
        }
        return sum;
    }
};
struct LiveHit {
    std::int64_t time;
    int player, skill;
    std::string actor, target;
    double amount;
    SourceKind kind{};
    std::string playerName;
    std::uint64_t targetId{};
    std::uint64_t observedExecution{};
    bool teamUpdate{};
    double credited{};
    std::uint64_t petGuid{};
    HitTraits traits;
    int bossDamage{-1}; // Subtotal of the same official score, never a second hit.
};
struct Participant {
    int player{};
    std::string name;
    SourceKind kind{};
    // A species name is not an individual. Never serialize this value.
    std::uint64_t petGuid{};
    auto operator<=>(const Participant&) const = default;
};
struct StatusEffect {
    int id{}, stacks{};
    std::string name;
    Participant from;
};
using ActiveEffects = std::map<std::uint64_t, StatusEffect>;
struct Observation {
    enum Type { Baseline, Add, Change, Remove, Action, Stop, UnownedHit } type;
    std::int64_t time{};
    Participant actor;
    std::uint64_t instance{};
    StatusEffect effect;
    int skill{};
    HitTraits traits;
};
// The card and the live reader must agree on what constitutes all six axes.
inline constexpr std::array<std::uint32_t,6> kAptitudeAxes{1,3,5,7,229,230};
struct PetBuild {
    struct Aptitude { std::uint32_t attribute, level, initial; std::int32_t value; };
    struct Skill { std::uint32_t id, level, slot; };
    struct Definition {
        std::string name;
        int levelOrRarity{};
    };
    std::vector<Aptitude> aptitudes;
    std::vector<std::uint32_t> talents;
    std::vector<Skill> genes, skills;
    std::optional<std::uint32_t> rank, grade;
    std::optional<int> special;
    bool identified{}, matchedPeer{};
    KiboColors colors;
    int crown{};
    std::optional<std::uint32_t> skin;
    std::uint64_t guid{}; // In-memory only, never exported.
    std::map<std::uint32_t,Definition> talentDefinitions, geneDefinitions;
    std::vector<unsigned> elements;

    bool SixAxes() const {
        return std::all_of(kAptitudeAxes.begin(),kAptitudeAxes.end(),[&](auto id) {
            return std::count_if(aptitudes.begin(),aptitudes.end(),[&](const auto& axis) {
                return axis.attribute==id;
            })==1;
        });
    }
    void Merge(PetBuild incoming) {
        if (!incoming.identified || (matchedPeer && !incoming.matchedPeer)) return;
        // The first confirmed peer record replaces unverified fields. A
        // partial match must not make earlier talents or scores exportable.
        if (!identified || (!matchedPeer && incoming.matchedPeer) ||
            (guid && incoming.guid && guid!=incoming.guid)) {
            *this=std::move(incoming);
            return;
        }
        if (incoming.guid) guid=incoming.guid;
        if (incoming.special) {
            if (special!=incoming.special) colors={};
            special=incoming.special;
            if (incoming.colors.alternate) colors.alternate=incoming.colors.alternate;
            if (incoming.colors.material) colors.material=incoming.colors.material;
        }
        if (incoming.rank) rank=incoming.rank;
        if (incoming.grade) grade=incoming.grade;
        if (incoming.skin) skin=incoming.skin;
        if (incoming.crown) crown=incoming.crown;
        if (!incoming.talents.empty()) {
            talents=std::move(incoming.talents);
            talentDefinitions=std::move(incoming.talentDefinitions);
        }
        if (!incoming.genes.empty()) {
            genes=std::move(incoming.genes);
            geneDefinitions=std::move(incoming.geneDefinitions);
        }
        if (!incoming.elements.empty()) elements=std::move(incoming.elements);
        if (!incoming.skills.empty()) skills=std::move(incoming.skills);
        for (const auto& axis:incoming.aptitudes) {
            auto it=std::find_if(aptitudes.begin(),aptitudes.end(),[&](const auto& a){return a.attribute==axis.attribute;});
            if (it==aptitudes.end()) aptitudes.push_back(axis);
            else *it=axis;
        }
    }
};
struct UnitDescription {
    std::int64_t time{};
    Participant actor;
    int level{}, config{};
    std::vector<std::pair<std::string, std::int64_t>> attributes;
    PetBuild pet;
};
// Public team formation data can exist even when the combat log only
// supplies cumulative player damage. A slot is not a pet GUID or a hit.
struct PartySlot {
    int position{}, hero{}, heroLevel{}, pet{}, petLevel{};
    std::optional<int> form;
    KiboColors colors;
    int clothing{};
    bool operator==(const PartySlot&) const = default;
};
// A roster account and its combat owner can have different IDs. Only use
// formation evidence when the match is unique in BOTH directions.
struct TeamSignature {
    std::set<int> heroes,pets;
    bool Covers(const TeamSignature& seen) const {
        return seen.heroes.size()>=2 && !seen.pets.empty() &&
            std::includes(heroes.begin(),heroes.end(),seen.heroes.begin(),seen.heroes.end()) &&
            std::includes(pets.begin(),pets.end(),seen.pets.begin(),seen.pets.end());
    }
};
template<class Id>
std::map<Id,Id> MatchPeers(const std::map<Id,TeamSignature>& slots,const std::map<Id,TeamSignature>& observed) {
    std::map<Id,Id> matches;
    for (const auto& [owner,seen]:observed) {
        const auto fits=[&](const auto& row){return row.second.Covers(seen);};
        if (std::count_if(slots.begin(),slots.end(),fits)!=1) continue;
        const auto& [account,team]=*std::find_if(slots.begin(),slots.end(),fits);
        if (std::count_if(observed.begin(),observed.end(),[&](const auto& p){return team.Covers(p.second);})==1)
            matches.emplace(account,owner);
    }
    return matches;
}
struct Recording {
    std::vector<LiveHit> hits;
    std::string reason;
    int map{};
    std::map<std::uint64_t, std::string> targetLabels;
    std::vector<Observation> observations;
    std::map<int, std::string> names;
    std::vector<UnitDescription> units;
    int local_player_id{};
    // A pair is a simultaneous observation, never a claim about a slot number.
    std::map<Participant, Participant> partners;
    int dungeon{};
    std::map<Participant,int> positions;
    std::map<Participant,int> outfits;
    // Preserve unmatched hits as evidence, not additional players or damage.
    std::set<int> unresolved;
    std::uint64_t settledTotal{};
};

class Meter {
public:
    using Clock = std::chrono::steady_clock;
    void IdentifyDungeon(int id) { if (!dungeon && id>0) dungeon=id; }
    void Scene(int id, int instance = 0) {
        // A loading world (including world 0) can still belong to the same
        // active dungeon. Its team counters are not a new baseline.
        if (instance>0 && instance==dungeon) {
            if (id>0) world=id;
            return;
        }
        if (world != id || dungeon != instance) {
            Finish("map_change");
            teamCounters.clear();
            world = id;
            dungeon = instance;
        }
    }
    // A new attempt in the same scene resets every counter. Neither one
    // stale row nor a partial team sample is an end-of-attempt signal.
    bool TeamReset(unsigned members,unsigned zeros) {
        if (members<2 || zeros!=members || teamCounters.size()!=members) return false;
        Finish("team_reset");
        teamCounters.clear();
        return true;
    }
    // A team row is cumulative for the dungeon, not per poll or per HUD fight.
    bool TeamTotal(Clock::time_point now,int player,int total,const std::string& name,bool local,int boss=-1) {
        if (player<=0 || total<=0) return false;
        auto& prior=teamCounters[player];
        if (total<=prior) return false;
        const auto change=total-prior;
        prior=total;
        Record(now,player,{},0,change,{},SourceKind::Unknown,name,0,local,true);
        if (boss>=0 && boss<=total) hits.back().bossDamage=boss;
        return true;
    }
    void UnownedHit(Clock::time_point now,int skill,double damage,HitTraits traits) {
        if (!Active() || !std::isfinite(damage) || damage<0.5 || damage>1e12) return;
        observations.push_back({Observation::UnownedHit,started+std::chrono::duration_cast<std::chrono::nanoseconds>(now-first).count(),
            {},static_cast<std::uint64_t>(std::round(damage)),{},skill,traits});
    }
    void Record(Clock::time_point now, int player, const std::string& actor, int skill, double damage,
                const std::string& target = {}, SourceKind kind = SourceKind::Unknown,
                const std::string& playerName = {}, std::uint64_t targetId = 0, bool local = false, bool teamUpdate = false,
                std::uint64_t petGuid = 0, HitTraits traits = {}) {
        // The archive stores whole points per hit. Use the same unit for
        // rankings, source totals and the live graph before aggregating.
        if (player <= 0 || !std::isfinite(damage) || damage < 0 || damage > 1e12) return;
        damage = std::round(damage);
        Expire(now);
        if (players.empty()) {
            if (!damage) return;
            first = now;
            ++number;
            started = std::chrono::duration_cast<std::chrono::nanoseconds>(
                std::chrono::system_clock::now().time_since_epoch()).count();
        }
        // Entity labels can arrive after the first hit and several monsters
        // can have the same name. Keep identity separate from display text.
        if (targetId) {
            auto& label = targets[targetId];
            if (!label.ordinal) label.ordinal = targets.size();
            if (label.name.empty() && !target.empty()) {
                label.name = target;
                ++targetCounts[target];
            }
        }
        const auto fallback = targetId ? std::string{} : target;
        hits.push_back({started + std::chrono::duration_cast<std::chrono::nanoseconds>(now - first).count(),
                        player, skill, actor, fallback, damage, kind, playerName, targetId});
        hits.back().petGuid=petGuid;
        hits.back().traits=traits;
        // A fully absorbed hit belongs in the event log, but cannot open or
        // prolong an encounter, contribute damage or count as a scoring hit.
        if (!damage) return;
        if (skill > 0) {
            const auto it = states.find({player,actor,kind,petGuid});
            if (it != states.end() && it->second.sampleTime == hits.back().time && it->second.skill == skill)
                hits.back().observedExecution = it->second.execution;
        }
        last = now;
        auto& row = players[player];
        row.player = player;
        row.local |= local;
        if (!playerName.empty()) row.name = playerName;
        // Team counters and individual events describe the same damage.
        // Keep both streams, but only advance the curve by the new high water.
        const auto before=row.total;
        if (teamUpdate) row.teamDamage+=damage;
        else {
            row.Credit(kind, skill, damage);
            row.observedDamage+=damage;
        }
        row.total=(std::max)(row.observedDamage,row.teamDamage);
        hits.back().teamUpdate=teamUpdate;
        hits.back().credited=row.total-before;
        if (teamUpdate) return;
        auto& detail = row.sources[{actor, skill, fallback, kind, targetId, petGuid}];
        detail.damage += damage;
        ++detail.hits;
    }
    bool Active() const { return !hits.empty(); }
    std::int64_t CurrentStart() const { return Active()?started:0; }
    unsigned Number() const { return number; }
    void Battle(bool active, Clock::time_point = Clock::now()) {
        if (!Active()) return;
        if (active) {
            wasInBattle = true;
            // A persistent battle flag is not damage and must not keep the HUD alive.
        }
        else if (wasInBattle) Finish("battle_end");
    }
    void Pair(const Participant& hero, const Participant& pet) {
        if (hero.kind!=SourceKind::Hero || pet.kind!=SourceKind::Pet || hero.player!=pet.player ||
            hero.name.empty() || pet.name.empty() || !players.contains(hero.player)) return;
        // A swap or ambiguous identity invalidates the link for this encounter.
        for (const auto& [a,b]:{std::pair{hero,pet},std::pair{pet,hero}}) {
            auto [it,inserted]=partners.try_emplace(a,b);
            if (!inserted && it->second!=b) it->second={};
        }
    }
    bool TeamRoster(int player,const std::vector<PartySlot>& slots) {
        if (!players.contains(player) || slots.empty() || slots.size()>3) return false;
        auto& prior=party[player];
        if (prior==slots) return false;
        prior=slots;
        return true;
    }
    // GetPlayerData can confirm the combat identity after roster scores have
    // already arrived. A second independent score owner is not an alias.
    bool ResolvePlayer(int account,int owner) {
        if (account<=0 || owner<=0) return false;
        if (account==owner) return true;
        if (teamCounters.contains(owner)) return false;
        MergePlayer(account,owner);
        return true;
    }
    std::map<int,int> ReconcilePeers(unsigned members,const std::map<int,int>& deployed={}) {
        // Only an independently complete scoreboard can bound the party.
        const bool complete=members>=2 && teamCounters.size()==members &&
            std::count_if(players.begin(),players.end(),[](const auto& p){return p.second.teamDamage>0;})==members &&
            std::any_of(players.begin(),players.end(),[](const auto& p){return p.second.teamDamage>0 && p.second.local;});
        if (completeTeam!=complete) { completeTeam=complete; curvePrefixes={}; }
        if (!complete || players.size()<=members) return {};
        std::map<int,TeamSignature> slots,seen;
        bool local=false;
        for (const auto& [id,row]:players) {
            if (row.local) {
                if (local || !row.teamDamage) return {};
                local=true;
            } else if (row.teamDamage && !row.hits) {
                if (!party.contains(id)) return {};
                for (const auto& s:party.at(id)) {
                    slots[id].heroes.insert(s.hero);
                    if (s.pet) slots[id].pets.insert(s.pet);
                }
            }
        }
        if (!local || slots.empty()) return {};
        for (const auto& [actor,state]:states) {
            if (!state.config) continue;
            if (slots.contains(actor.player)) return {}; // not a scoreboard-only row
            if (teamCounters.contains(actor.player) || !players.contains(actor.player)) continue;
            auto& sig=seen[actor.player];
            (actor.kind==SourceKind::Hero ? sig.heroes : sig.pets).insert(state.config);
        }
        std::map<int,int> matches;
        // A verified deployment is stronger than even a unique set of
        // species, and distinguishes peers using exactly the same lineup.
        for (const auto& [account,owner]:deployed) {
            if (!slots.contains(account) || !players.contains(owner) || players.at(owner).local ||
                teamCounters.contains(owner) || std::count_if(deployed.begin(),deployed.end(),
                    [&](const auto& p){return p.second==owner;})!=1) continue;
            matches.emplace(account,owner);
            slots.erase(account);
            seen.erase(owner);
        }
        matches.merge(MatchPeers(slots,seen));
        for (auto [account,owner]:matches) MergePlayer(account,owner);
        return matches;
    }
    unsigned FormationCount(bool peersOnly=false) const {
        unsigned n=0;
        for (const auto& [id,slots]:party)
            if (!peersOnly || !players.at(id).local) n+=static_cast<unsigned>(slots.size());
        return n;
    }
    void PairConfigs(int player,int heroId,int petId) {
        if (heroId<=0 || petId<=0) return;
        const Participant* hero{};
        const Participant* pet{};
        for (const auto& [actor,state]:states) {
            if (actor.player!=player) continue;
            if (actor.kind==SourceKind::Hero && state.config==heroId) {
                if (hero) return;
                hero=&actor;
            }
            if (actor.kind==SourceKind::Pet && state.config==petId) {
                if (pet) return;
                pet=&actor;
            }
        }
        if (hero && pet) Pair(*hero,*pet);
    }
    void Describe(Clock::time_point now, const Participant& actor, int level, int config,
                  std::vector<std::pair<std::string, std::int64_t>> attributes = {}, PetBuild pet = {}) {
        if (!Active() || !players.contains(actor.player) || actor.kind == SourceKind::Unknown || level <= 0 || config <= 0) return;
        auto& previous = states[actor];
        if (previous.config!=config || previous.level!=level) {
            previous.form=0;
            previous.colors={};
            // A level change starts a new combat snapshot. Carry only the
            // verified pet record, never the previous HP or other attributes.
            if (previous.config==config && actor.kind==SourceKind::Pet && actor.petGuid &&
                (pet.guid==actor.petGuid || (!pet.guid && !pet.identified))) {
                const auto prior=std::find_if(units.rbegin(),units.rend(),[&](const auto& item) {
                    return item.actor==actor && item.config==config;
                });
                if (prior!=units.rend() && prior->pet.identified && prior->pet.guid==actor.petGuid &&
                    (prior->pet.matchedPeer || players.at(actor.player).local)) {
                    auto merged=prior->pet;
                    merged.Merge(std::move(pet));
                    pet=std::move(merged);
                }
            }
        }
        const bool hasForm=pet.identified && pet.special && *pet.special>=0 && *pet.special<=5;
        if (hasForm) {
            previous.form=static_cast<unsigned>(*pet.special);
            previous.colors=KiboColors::From(previous.form,pet.colors.alternate,pet.colors.material);
        }
        if (previous.level == level && previous.config == config) {
            if (pet.identified) for (auto it=units.rbegin(); it!=units.rend(); ++it) {
                if (it->actor != actor || it->config != config) continue;
                it->pet.Merge(std::move(pet));
                if (it->pet.special) {
                    previous.form=static_cast<unsigned>(*it->pet.special);
                    previous.colors=it->pet.colors;
                }
                if (it->attributes.empty()) it->attributes=std::move(attributes);
                break;
            }
            return;
        }
        previous.level = level;
        previous.config = config;
        units.push_back({started + std::chrono::duration_cast<std::chrono::nanoseconds>(now - first).count(),
                         actor, level, config, std::move(attributes), std::move(pet)});
    }
    void Observe(Clock::time_point now, const Participant& actor, const ActiveEffects* effects, int skill, int frame) {
        if (!Active() || !players.contains(actor.player)) return;
        const auto time = started + std::chrono::duration_cast<std::chrono::nanoseconds>(now - first).count();
        auto& previous = states[actor];
        if (skill >= 0) {
            if (previous.skill != skill || (skill && frame < previous.frame)) {
                if (previous.skill > 0)
                    observations.push_back({Observation::Stop, time, actor, previous.execution, {}, previous.skill});
                if (skill > 0) {
                    previous.execution = ++execution;
                    observations.push_back({Observation::Action, time, actor, previous.execution, {}, skill});
                }
            }
            previous.skill = skill;
            previous.frame = frame;
            previous.sampleTime = time;
            // A matching live skill sample is weaker than an explicit cast
            // reference. Never attach delayed hits to the last cached cast.
            if (skill > 0) {
                for (auto hit = hits.rbegin(); hit != hits.rend() && hit->time == time; ++hit) {
                    if (hit->amount > 0 && hit->skill == skill && hit->player == actor.player &&
                        hit->kind == actor.kind && hit->actor == actor.name && hit->petGuid == actor.petGuid)
                        hit->observedExecution = previous.execution;
                }
            }
        }
        // Missing metadata is not an empty buff list. Leave the interval open.
        if (!effects) return;
        for (const auto& [instance, old] : previous.effects) {
            const auto next = effects->find(instance);
            if (next == effects->end() || next->second.id != old.id)
                observations.push_back({Observation::Remove, time, actor, instance, old});
        }
        for (const auto& [instance, effect] : *effects) {
            const auto prior = previous.effects.find(instance);
            if (prior == previous.effects.end() || prior->second.id != effect.id)
                observations.push_back({previous.observed ? Observation::Add : Observation::Baseline,
                                        time, actor, instance, effect});
            else if (prior->second.stacks != effect.stacks ||
                     (!effect.from.name.empty() && prior->second.from != effect.from))
                observations.push_back({Observation::Change, time, actor, instance, effect});
        }
        previous.effects = *effects;
        previous.observed = true;
    }
    void ResolveName(int id, const std::string& name, bool local) {
        if (auto it = players.find(id); it != players.end()) {
            if (!name.empty()) it->second.name = name;
            it->second.local |= local;
        }
    }
    std::vector<LiveRow> Snapshot(bool details = true) const {
        std::vector<LiveRow> rows;
        rows.reserve(players.size());
        for (const auto& pair : players) {
            if (Unresolved(pair.first)) continue;
            // The HUD uses totals and latest skill only. Leave the per-target
            // breakdown in the meter until the report is visible or finalized.
            auto& row = rows.emplace_back();
            static_cast<LiveTotals&>(row) = pair.second;
            if (!details) continue;
            row.sources = pair.second.sources;
            for (auto& [key, detail] : row.sources)
                detail.target = key.targetId ? TargetLabel(key.targetId) : key.target;
        }
        std::sort(rows.begin(), rows.end(), [](const auto& a, const auto& b) {
            return a.total != b.total ? a.total > b.total : a.player < b.player;
        });
        return rows;
    }
    Fights History(bool details = true) const {
        auto result = history;
        if (!players.empty()) result.push_back(Current(details));
        return result;
    }
private:
    bool completeTeam{};
    bool Unresolved(int id) const { return completeTeam && id>0 && !teamCounters.contains(id); }
    void MergePlayer(int account,int owner) {
        if (auto it=players.find(account);it!=players.end()) {
            auto source=std::move(it->second);
            players.erase(it);
            auto& row=players[owner];
            row.player=owner;
            if (!source.name.empty()) row.name=std::move(source.name);
            row.local|=source.local;
            row.hero+=source.hero;
            row.pet+=source.pet;
            row.hits+=source.hits;
            for (auto& [key,value]:source.sources) {
                auto& detail=row.sources[key];
                detail.damage+=value.damage;
                detail.hits+=value.hits;
                if (detail.target.empty()) detail.target=std::move(value.target);
            }
        }
        if (auto counter=teamCounters.extract(account);!counter.empty()) {
            counter.key()=owner;
            teamCounters.insert(std::move(counter));
        }
        if (auto slots=party.extract(account);!slots.empty()) {
            party[owner]=std::move(slots.mapped());
        }
        // Rebuild the high-water curve in event order, not by subtracting
        // an overlap from the last bin. Leave all detailed hits intact.
        double team{},detail{};
        int latestSkill{};
        for (auto& hit:hits) {
            if (hit.player==account) hit.player=owner;
            if (hit.player!=owner) continue;
            const auto before=(std::max)(team,detail);
            (hit.teamUpdate ? team : detail)+=hit.amount;
            hit.credited=(std::max)(team,detail)-before;
            if (!hit.teamUpdate && hit.amount>0 && hit.skill>0) latestSkill=hit.skill;
        }
        if (auto it=players.find(owner);it!=players.end()) {
            it->second.teamDamage=team;
            it->second.observedDamage=detail;
            it->second.total=(std::max)(team,detail);
            it->second.latestSkill=latestSkill;
        }
        const auto relabel=[&](Participant& actor) { if (actor.player==account) actor.player=owner; };
        for (auto& unit:units) relabel(unit.actor);
        for (auto& event:observations) { relabel(event.actor); relabel(event.effect.from); }
        decltype(states) remappedStates;
        for (auto& [actor,state]:states) {
            auto key=actor;
            relabel(key);
            for (auto& [_,effect]:state.effects) relabel(effect.from);
            const auto it=remappedStates.find(key);
            if (it==remappedStates.end()) remappedStates.emplace(std::move(key),std::move(state));
            else if (state.sampleTime>it->second.sampleTime) it->second=std::move(state);
        }
        states=std::move(remappedStates);
        decltype(partners) remappedPartners;
        for (const auto& [pet,hero]:partners) {
            auto a=pet,b=hero;
            relabel(a); relabel(b);
            const auto [it,inserted]=remappedPartners.emplace(std::move(a),b);
            if (!inserted && it->second!=b) it->second={};
        }
        partners=std::move(remappedPartners);
        curvePrefixes={};
    }
    std::string TargetLabel(std::uint64_t id) const {
        const auto& label = targets.at(id);
        if (label.name.empty()) return "#" + std::to_string(label.ordinal);
        if (targetCounts.at(label.name) == 1) return label.name;
        return label.name + " #" + std::to_string(label.ordinal);
    }
    // Add only missing formation members to a report snapshot. Never add
    // placeholder actors to live combat states: a later real observation
    // must win, including for a pet that appears twice on the same team.
    void CompleteParty(Recording& view,std::int64_t time) const {
        if (!view.unresolved.empty()) {
            std::erase_if(view.units,[&](const auto& u){return view.unresolved.contains(u.actor.player);});
            std::erase_if(view.observations,[&](const auto& e){
                return view.unresolved.contains(e.actor.player) || view.unresolved.contains(e.effect.from.player);
            });
        }
        for (const auto& [player,slots]:party) {
            const auto seen=view.units.size();
            for (const auto& slot:slots) {
                Participant hero,pet;
                bool ambiguous=false;
                const auto repeated=std::count_if(slots.begin(),slots.end(),
                    [&](const auto& s){return s.pet==slot.pet;})>1;
                for (std::size_t i=0;i<seen;++i) {
                    const auto& u=view.units[i];
                    if (u.actor.player!=player) continue;
                    if (u.actor.kind==SourceKind::Hero && u.config==slot.hero) hero=u.actor;
                }
                if (!hero.player) {
                    hero={player,std::to_string(slot.hero),SourceKind::Hero};
                    view.units.push_back({time,hero,slot.heroLevel,slot.hero});
                }
                view.positions[hero]=slot.position;
                if (slot.clothing>0) view.outfits[hero]=slot.clothing;
                if (!slot.pet) continue;
                bool paired=false;
                for (std::size_t i=0;i<seen;++i) {
                    const auto& u=view.units[i];
                    if (u.actor.player!=player || u.actor.kind!=SourceKind::Pet) continue;
                    auto link=view.partners.find(u.actor);
                    if (link!=view.partners.end()) {
                        if (link->second==hero) paired=true;
                        continue;
                    }
                    if (u.config!=slot.pet) continue;
                    if (repeated || (pet.player && pet!=u.actor) || partners.contains(u.actor)) ambiguous=true;
                    pet=u.actor;
                }
                if (paired || ambiguous || (partners.contains(hero) && !partners.at(hero).player)) continue;
                if (!pet.player) {
                    auto name=std::to_string(slot.pet);
                    if (repeated) name+=" #"+std::to_string(slot.hero);
                    pet={player,std::move(name),SourceKind::Pet};
                    auto& u=view.units.emplace_back(UnitDescription{time,pet,slot.petLevel,slot.pet});
                    if (slot.form) {
                        u.pet.identified=u.pet.matchedPeer=true;
                        u.pet.special=slot.form;
                        u.pet.colors=slot.colors;
                    }
                }
                view.partners.emplace(pet,hero);
            }
        }
    }
    void CopyParticipants(Recording& recording) const {
        int local{};
        for (const auto& [id, row] : players) {
            if (Unresolved(id)) { recording.unresolved.insert(id); continue; }
            if (!row.name.empty()) recording.names.emplace(id, row.name);
            // A conflicting local flag cannot identify the recording player.
            if (row.local) local = local ? -1 : id;
        }
        if (local > 0) recording.local_player_id = local;
        for (const auto& [pet,hero]:partners)
            if (!Unresolved(pet.player) && pet.kind==SourceKind::Pet && hero.kind==SourceKind::Hero && partners.at(hero)==pet)
                recording.partners.emplace(pet,hero);
    }
    std::shared_ptr<const Fight> Current(bool details = true) const {
        // Keep DPS and the curve aligned with the log, independently of the HUD timeout.
        const auto duration=hits.empty() ? 0 : hits.back().time-started;
        Fight fight{number, static_cast<double>(duration) / 1e9, 0, Snapshot(details)};
        fight.hasDetails = details;
        fight.started = started;
        fight.map = world;
        fight.dungeon = dungeon;
        fight.lastDamage = last;
        std::size_t slot{};
        if (!party.empty()) {
            Recording view;
            CopyParticipants(view);
            view.units.reserve(states.size()+2*FormationCount());
            for (const auto& [actor,state]:states) if (state.config) {
                auto& u=view.units.emplace_back(UnitDescription{0,actor,state.level,state.config});
                u.pet.special=state.form;
                u.pet.colors=state.colors;
            }
            CompleteParty(view,0);
            std::stable_sort(view.units.begin(),view.units.end(),[&](const auto& a,const auto& b){
                const auto rank=[&](const auto& u){
                    const auto it=view.positions.find(u.actor);
                    return std::pair{u.actor.player,it==view.positions.end()?INT32_MAX:it->second};
                };
                return rank(a)<rank(b);
            });
            const auto push=[&](const UnitDescription& u,bool linked=false) {
                if (slot<fight.lineup.size()) fight.lineup[slot++]={u.actor.kind,u.config,linked,
                    unsigned(u.pet.special.value_or(0)),u.pet.colors,u.actor.player};
            };
            for (const auto& h:view.units) if (h.actor.kind==SourceKind::Hero) {
                push(h);
                for (const auto& p:view.units) {
                    if (p.actor.kind!=SourceKind::Pet) continue;
                    auto link=view.partners.find(p.actor);
                    if (link!=view.partners.end() && link->second==h.actor) push(p,true);
                }
            }
            for (const auto& p:view.units) if (p.actor.kind==SourceKind::Pet) {
                const auto link=view.partners.find(p.actor);
                if (link==view.partners.end() || std::none_of(view.units.begin(),view.units.end(),
                    [&](const auto& u){return u.actor==link->second;})) push(p);
            }
        } else {
            const auto append=[&](const Participant& actor,const auto& state,bool linked=false) {
                if (!Unresolved(actor.player) && state.config && slot<fight.lineup.size())
                    fight.lineup[slot++]={actor.kind,state.config,linked,state.form,state.colors,actor.player};
            };
            for (const auto& [actor,state] : states) {
                if (actor.kind!=SourceKind::Hero || !state.config) continue;
                append(actor,state);
                auto it=partners.find(actor);
                if (it==partners.end() || it->second.kind!=SourceKind::Pet || partners.at(it->second)!=actor) continue;
                if (auto pet=states.find(it->second);pet!=states.end()) append(pet->first,pet->second,true);
            }
            for (const auto& [actor,state] : states) {
                if (actor.kind!=SourceKind::Pet) continue;
                auto it=partners.find(actor);
                if (it==partners.end() || it->second.kind!=SourceKind::Hero || partners.at(it->second)!=actor ||
                    !states.contains(it->second) || !states.at(it->second).config) append(actor,state);
            }
        }
        if (duration > 0) {
            // Hits arrive in clock order. As duration grows each bin's right edge
            // can only move forward. Start at the later of its cached prefix and
            // the preceding bin's new prefix, so a cold snapshot needs just one pass.
            CurvePrefix previous{};
            for (std::size_t bin = 0; bin < kDamageBins; ++bin) {
                auto& edge = curvePrefixes[bin];
                if (edge.count < previous.count) edge = previous;
                while (edge.count < hits.size() && DamageBin(hits[edge.count].time - started, duration) <= bin) {
                    if (!Unresolved(hits[edge.count].player))
                        edge.damage += static_cast<std::uint64_t>(hits[edge.count].credited);
                    ++edge.count;
                }
                fight.curve[bin] = edge.damage - previous.damage;
                previous = edge;
            }
        }
        for (const auto& row : fight.rows) fight.total += row.total;
        return std::make_shared<const Fight>(std::move(fight));
    }
public:
    void Expire(Clock::time_point now) {
        // The HUD still fades after 15 s. In a dungeon the scene, not a
        // cutscene, loading pause or boss immunity window, ends the report.
        if (!dungeon && !players.empty() && now - last >= kIdleTimeout) Finish("timeout");
    }
    std::vector<Recording> Take() { return std::exchange(completed, {}); }
    // Only requested by an open report. The HUD keeps using the lightweight Fight.
    std::shared_ptr<const Recording> Preview(std::int64_t start) const {
        if (!Active() || started != start) return {};
        auto view = std::make_shared<Recording>();
        view->map = world;
        view->dungeon = dungeon;
        view->hits = hits;
        for (const auto& [id, _] : targets) view->targetLabels.emplace(id, TargetLabel(id));
        CopyParticipants(*view);
        for (const auto& event : observations)
            if (event.type==Observation::UnownedHit || event.time <= hits.back().time) view->observations.push_back(event);
        for (const auto& unit : units)
            if (unit.time <= hits.back().time) view->units.push_back(unit);
        CompleteParty(*view,hits.back().time);
        return view;
    }
    bool Forget(std::int64_t start) {
        return std::erase_if(history, [start](const auto& fight) { return fight->started == start; }) != 0;
    }
    bool DiscardExpired(std::chrono::system_clock::time_point now) {
        const auto cutoff = std::chrono::duration_cast<std::chrono::nanoseconds>(
            (now - std::chrono::hours(24)).time_since_epoch()).count();
        return std::erase_if(history, [&](const auto& fight) {
            return fight->started + static_cast<std::int64_t>(fight->seconds * 1e9) <= cutoff;
        }) != 0;
    }
    void Finish(const char* reason) {
        if (players.empty()) return;
        if (history.size() == 32) history.erase(history.begin());
        std::uint64_t settled{};
        if (dungeon>0 && completeTeam && std::string_view(reason)=="map_change") {
            ClosingScores<int> scores;
            for (const auto& hit:hits) {
                if (Unresolved(hit.player)) continue;
                if (hit.teamUpdate) scores.Score(hit.player,teamCounters.at(hit.player),hit.bossDamage>=0);
                else if (hit.amount>0) scores.Hit(hit.player);
            }
            settled=scores.Total();
            if (settled) {
                for (auto& [id,row]:players) if (!Unresolved(id)) row.total=row.teamDamage;
                for (auto& hit:hits) hit.credited=hit.teamUpdate ? hit.amount : 0;
                curvePrefixes={};
            }
        }
        history.push_back(Current());
        // Resolve each name once. The archive worker joins it to the hits.
        auto& recording = completed.emplace_back(Recording{std::exchange(hits, {}), reason, world, {}});
        recording.dungeon = dungeon;
        recording.settledTotal=settled;
        curvePrefixes = {};
        for (const auto& entry : targets)
            recording.targetLabels.emplace(entry.first, TargetLabel(entry.first));
        CopyParticipants(recording);
        for (auto& event : observations)
            if (event.type==Observation::UnownedHit || event.time <= recording.hits.back().time)
                recording.observations.push_back(std::move(event));
        for (auto& unit : units)
            if (unit.time <= recording.hits.back().time) recording.units.push_back(std::move(unit));
        CompleteParty(recording,recording.hits.back().time);
        completeTeam=false;
        party.clear();
        units.clear();
        observations.clear();
        states.clear();
        partners.clear();
        execution = 0;
        wasInBattle = false;
        players.clear();
        targets.clear();
        targetCounts.clear();
    }
private:
    std::int64_t started{};
    std::vector<LiveHit> hits;
    struct CurvePrefix { std::size_t count{}; std::uint64_t damage{}; };
    mutable std::array<CurvePrefix, kDamageBins> curvePrefixes{};
    struct UnitState {
        int skill{}, frame{};
        int level{}, config{};
        unsigned form{}; KiboColors colors;
        std::int64_t sampleTime{};
        std::uint64_t execution{};
        ActiveEffects effects;
        bool observed{};
    };
    std::map<Participant, UnitState> states;
    std::map<Participant, Participant> partners;
    std::vector<Observation> observations;
    std::vector<UnitDescription> units;
    bool wasInBattle{};
    std::uint64_t execution{};
    std::vector<Recording> completed;
    unsigned number{};
    Clock::time_point first{};
    Fights history;
    int world{}, dungeon{};
    Clock::time_point last{};
    std::map<int,std::vector<PartySlot>> party;
    std::map<int,int> teamCounters;
    std::map<int, LiveRow> players;
    struct Target { std::string name; std::size_t ordinal{}; };
    std::map<std::uint64_t, Target> targets;
    std::map<std::string, std::size_t> targetCounts;
};
} // namespace damage_stats
