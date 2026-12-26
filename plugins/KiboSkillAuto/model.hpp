// SPDX-License-Identifier: AGPL-3.0-only
// Original: mayuzumi (#281, 3df2634) | Native C++ port: CarolBicsi
#pragma once
#include <algorithm>
#include <array>
#include <cmath>
#include <charconv>
#include <string_view>
#include <cstdint>
#include <map>
#include <optional>
#include <set>
#include <string>
#include <vector>

namespace ksa {
using Guid = std::uint64_t;
struct Task { int id{}, count{}; bool complete{}; };
struct TaskRow { int id{}, next{}, condition{}, species{}, target{}; };
// JP iconography_task: condition|species|stage target. This describes a
// task definition, not a player's progress or a complete handbook snapshot.
inline std::optional<TaskRow> SkillDefinition(int id, int next, std::string_view condition) {
    if (!condition.starts_with("13081|") || id <= 0 || next < 0) return std::nullopt;
    condition.remove_prefix(6);
    const auto* end = condition.data() + condition.size();
    TaskRow row{id, next, 13081};
    const auto species = std::from_chars(condition.data(), end, row.species);
    if (species.ec != std::errc{} || row.species <= 0 || species.ptr == end || *species.ptr != '|')
        return std::nullopt;
    const auto target = std::from_chars(species.ptr + 1, end, row.target);
    if (target.ec != std::errc{} || target.ptr != end || row.target <= 0) return std::nullopt;
    return row;
}
struct Pet { int species{}; Guid guid{}; std::string name; bool working{}; };
struct Entry {
    int species{}, task{}, count{}, target{}, remaining{}, working{};
    std::string name;
    bool done{};
    std::vector<Guid> available;
    int codex{};
    bool Missing() const { return !done && available.empty() && !working; }
};
struct Slot { int species{}, count{}, target{}, simulatedRemaining{}; Guid guid{}; std::string name; };
struct Batch { int index{}, runs{}; std::vector<Slot> slots; };
struct Summary { int catalog{}, done{}, todo{}, missing{}, pets{}, idle{}, working{}, batches{}, runs{}; };
struct Plan { std::vector<Batch> preview; int batches{}, runs{}; };

// Follow the final task stage; an intermediate complete flag is not completion
// of the final 50-cast task. Hash/dictionary enumeration order is irrelevant.
inline int ChainTarget(const std::map<int, TaskRow>& rows, int id) {
    int species{}, target{};
    while (id) {
        auto it = rows.find(id);
        if (it == rows.end()) return 0;
        const auto& row = it->second;
        if (row.id != id || row.condition != 13081 || row.species <= 0 ||
            (species && row.species != species) || row.target <= target) return 0;
        species = row.species;
        target = row.target; // Strictly increasing stages rule out cycles
        id = row.next;
    }
    return target;
}

// The task table retains historical chains. A species owns only the chains
// reachable from its current TDPet.iconographyTaskId, not every matching row.
inline bool BindSkillChains(std::map<int,TaskRow>& rows, const std::map<int,std::vector<int>>& roots) {
    std::set<int> active;
    for (const auto& [species, ids] : roots) {
        for (int id : ids) {
            const auto found = rows.find(id);
            if (found == rows.end()) return false;
            if (found->second.condition != 13081) continue;
            if (found->second.species != species || !ChainTarget(rows,id)) return false;
            for (; id; id = rows.at(id).next)
                if (!active.insert(id).second) return false;
        }
    }
    if (active.empty()) return false;
    // Keep known non-active IDs distinguishable from unknown task data.
    for (auto& [id,row] : rows)
        if (row.condition == 13081 && !active.contains(id)) row = TaskRow{id};
    return true;
}

inline std::optional<Task> SelectTask(const std::vector<Task>& tasks, const std::map<int, TaskRow>& rows, int species) {
    std::optional<Task> best; bool bestDone{};
    for (const auto& t : tasks) {
        auto row = rows.find(t.id);
        if (row == rows.end() || row->second.condition != 13081 || row->second.species != species) continue;
        const int target = ChainTarget(rows, t.id);
        if (!target || t.count < 0) continue;
        const bool done = t.count >= target || (t.complete && !row->second.next);
        if (!best || (done != bestDone ? done : t.count != best->count ? t.count > best->count : t.id > best->id)) {
            best = t; bestDone = done;
        }
    }
    return best;
}
inline std::vector<Entry> Catalog(const std::map<int, std::vector<Task>>& tasks,
        const std::map<int, TaskRow>& rows, const std::vector<Pet>& pets, bool excludeWorking) {
    std::vector<Entry> result;
    for (const auto& [id, list] : tasks) {
        const auto selected = SelectTask(list, rows, id); if (!selected) continue;
        Entry e; e.species = id; e.task = selected->id; e.count = selected->count;
        e.target = ChainTarget(rows, selected->id);
        e.done = e.count >= e.target || (selected->complete && !rows.at(selected->id).next);
        e.remaining = e.done ? 0 : std::max(0, e.target - e.count);
        for (const auto& p : pets) if (p.species == id) {
            if (e.name.empty()) e.name = p.name;
            if (p.working) ++e.working;
            if (p.guid && (!p.working || !excludeWorking)) e.available.push_back(p.guid);
        }
        // Lua orders GUID strings lexically, while retaining full UInt64 values
        std::sort(e.available.begin(), e.available.end(), [](Guid a, Guid b) { return std::to_string(a) < std::to_string(b); });
        e.available.erase(std::unique(e.available.begin(), e.available.end()), e.available.end());
        if (e.name.empty()) e.name = "Pet#" + std::to_string(id);
        result.push_back(std::move(e));
    }
    std::sort(result.begin(), result.end(), [](const Entry& a, const Entry& b) {
        if (a.done != b.done) return !a.done;
        if (a.available.empty() != b.available.empty()) return !a.available.empty();
        return a.remaining != b.remaining ? a.remaining > b.remaining : a.species < b.species;
    });
    return result;
}
inline Plan BuildPlan(const std::vector<Entry>& entries, bool duplicate) {
    std::map<int, int> remaining; std::vector<const Entry*> pool; Plan plan;
    for (const auto& e : entries) if (!e.done && e.remaining > 0 && !e.available.empty()) {
        remaining[e.species] = e.remaining; pool.push_back(&e);
    }
    for (int iteration = 0; iteration < 300; ++iteration) {
        std::vector<const Entry*> active;
        for (auto* e : pool) if (remaining[e->species] > 0) active.push_back(e);
        if (active.empty()) break;
        std::sort(active.begin(), active.end(), [&](const Entry* a, const Entry* b) {
            // PR #353 keeps three different species in catalog order. The
            // existing multi-copy mode still optimizes the longest task first.
            if (!duplicate && (a->codex || b->codex))
                return a->codex != b->codex ? a->codex < b->codex : a->species < b->species;
            return remaining[a->species] != remaining[b->species] ? remaining[a->species] > remaining[b->species] : a->species < b->species;
        });
        Batch batch; std::map<int, int> copies; std::set<Guid> used;
        const auto push = [&](const Entry& e, Guid guid) {
            if (!guid || !used.insert(guid).second) return false;
            batch.slots.push_back({e.species, e.count, e.target, remaining[e.species], guid, e.name});
            ++copies[e.species]; return true;
        };
        if (duplicate) {
            const auto& lead = *active.front(); int taken{};
            const int maximum = std::min({3, static_cast<int>(lead.available.size()), remaining[lead.species]});
            for (auto guid : lead.available) if (taken < maximum && push(lead, guid)) ++taken;
            const int leadRuns = (remaining[lead.species] + std::max(1, taken) - 1) / std::max(1, taken);
            // Only push() may insert a copy count: the run calculation divides
            // by every value in copies, including any unselected candidates.
            const auto usedCopies = [&](int species) {
                const auto it = copies.find(species);
                return it == copies.end() ? 0 : it->second;
            };
            while (batch.slots.size() < 3) {
                const Entry* best{}; int difference = INT32_MAX;
                for (auto* e : active) {
                    const int usedCount = usedCopies(e->species);
                    if (usedCount >= static_cast<int>(e->available.size()) || remaining[e->species] <= usedCount) continue;
                    const int diff = std::abs(remaining[e->species] - leadRuns);
                    if (diff < difference) { difference = diff; best = e; }
                }
                if (!best) break;
                int added{};
                const int takenForBest = usedCopies(best->species);
                const int count = std::min({3 - static_cast<int>(batch.slots.size()),
                    static_cast<int>(best->available.size()) - takenForBest, remaining[best->species] - takenForBest});
                for (auto guid : best->available) if (added < count && push(*best, guid)) ++added;
                if (!added) break;
            }
        } else {
            for (std::size_t i{}; i < std::min<std::size_t>(3, active.size()); ++i) push(*active[i], active[i]->available.front());
        }
        if (batch.slots.empty()) break;
        int runs = INT32_MAX;
        for (auto [id, count] : copies) runs = std::min(runs, std::max(1, (remaining[id] + count - 1) / count));
        for (auto [id, count] : copies) remaining[id] = std::max(0, remaining[id] - runs * count);
        batch.index = ++plan.batches; batch.runs = runs; plan.runs += runs;
        if (plan.preview.size() < 60) plan.preview.push_back(std::move(batch));
    }
    return plan;
}
struct FormationSlot { Guid hero{}, pet{}; };
// Keep unused hero slots, but clear a pet moved into an active slot elsewhere
inline std::vector<FormationSlot> WearPets(std::vector<FormationSlot> current, const Batch& batch) {
    std::set<Guid> assigned;
    for (std::size_t i{}; i < batch.slots.size() && i < current.size(); ++i)
        if (current[i].hero) assigned.insert(batch.slots[i].guid);
    for (std::size_t i{}; i < current.size(); ++i) {
        if (i < batch.slots.size() && current[i].hero) current[i].pet = batch.slots[i].guid;
        else if (assigned.contains(current[i].pet)) current[i].pet = 0;
    }
    return current;
}
struct Dungeon { int id{}, dungeon{}, level{}, mode{}; std::string kind, name, source; };
inline bool MatchesDungeon(const Dungeon& row, std::string_view keyword) {
    if (keyword.empty() || row.name.find(keyword) != std::string::npos ||
        std::to_string(row.id) == keyword || std::to_string(row.dungeon) == keyword) return true;
    // JP dungeon_material 101 (silver), identified by both table keys.
    // Preserve the original search term when the client renders Japanese text.
    if (row.kind != "material" || row.id < 10101 || row.id > 10106) return false;
    constexpr int dungeons[] = {3580, 3710, 3820, 31290, 31410, 31810};
    return row.dungeon == dungeons[row.id - 10101] &&
        (keyword == "\u94f6\u5149\u95ea\u95ea" || keyword == "\u9280\u5149\u9583\u9583");
}
inline void SortDungeons(std::vector<Dungeon>& rows) {
    std::stable_sort(rows.begin(), rows.end(), [](const Dungeon& a, const Dungeon& b) {
        const int la = a.level > 0 ? a.level : 9999, lb = b.level > 0 ? b.level : 9999;
        return la != lb ? la < lb : a.id < b.id;
    });
}
inline std::vector<int> EnterModes(int selected, int working, const std::string& kind) {
    if (selected) return {selected};
    std::vector<int> modes;
    const auto push = [&](int v) { if (v > 0 && std::find(modes.begin(), modes.end(), v) == modes.end()) modes.push_back(v); };
    push(working);
    for (auto m : kind == "entrust" ? std::array{2,1,3} : std::array{1,2,3}) push(m);
    return modes;
}
struct Scene {
    bool dungeon{}, abyss{}, loaded{}, controlled{}, proxyReady{true}, popup{}, exiting{};
    int controlIndex{-1}, entity{}, trigger{}, dungeonId{};
    Guid hero{}, pet{};
    std::array<float, 3> position{};
};
struct Skill {
    std::optional<float> cooldown; int id{}, currentId{}, currentSlot{};
};
inline bool CastConfirmed(const Skill& skill, const Skill& before) {
    if (!before.id || skill.id != before.id) return false;
    if (skill.cooldown && before.cooldown && *skill.cooldown > *before.cooldown + .01f &&
        *skill.cooldown > -1e6f) return true;
    return (skill.currentSlot == 5 && before.currentSlot != 5) ||
           (before.id && skill.currentId == before.id && before.currentId != before.id);
}
inline bool Visible(const Entry& e, int view, std::string filter) {
    if (view == 4 && !e.Missing()) return false;
    if ((view == 0 && (e.done || e.available.empty())) || (view == 1 && (e.done || !e.available.empty())) || (view == 2 && !e.done)) return false;
    const auto lower = [](std::string s) { for (auto& c : s) if (c >= 'A' && c <= 'Z') c += 'a' - 'A'; return s; };
    filter = lower(std::move(filter));
    return filter.empty() || lower(e.name).find(filter) != std::string::npos || std::to_string(e.species).find(filter) != std::string::npos;
}
} // namespace ksa
