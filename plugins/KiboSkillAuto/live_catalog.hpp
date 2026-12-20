// SPDX-License-Identifier: AGPL-3.0-only
// Original: mayuzumi (#281, 3df2634) | Native C++ port: CarolBicsi
#pragma once
#include "model.hpp"
#include "cabbird/plugin_support/xlua_values.hpp"

namespace ksa {
using TaskLists = std::map<int, std::vector<Task>>;
struct Account {
    std::uint32_t player{};
    std::uint64_t display{};
    bool operator==(const Account&) const = default;
    explicit operator bool() const { return player && display; }
};

struct CatalogRead {
    TaskLists tasks;
    std::set<int> incomplete;
};

// Each current stage represents one chain, not one counter per stage.
// Require all currently linked chains, never combine their progress.
inline bool CoversChains(const std::map<int,TaskRow>& rows, int species, const std::vector<Task>& list) {
    std::set<int> ends, seen;
    for (const auto& [id,row] : rows) {
        if (row.condition != 13081 || row.species != species) continue;
        if (!ChainTarget(rows,id)) return false;
        if (!row.next) ends.insert(id);
    }
    if (ends.empty()) return false;
    for (const auto& task : list) {
        const auto found = rows.find(task.id);
        if (found == rows.end() || found->second.condition != 13081 ||
            found->second.species != species || !seen.insert(task.id).second || task.count < 0) return false;
        int id = task.id;
        while (rows.at(id).next) id = rows.at(id).next;
        ends.erase(id);
    }
    return ends.empty();
}

// Values and all object references stay inside this Game callback. Numeric and
// string keys both occur in store maps; aliases for one ID are ambiguous.
template<class Values>
CatalogRead ReadCatalog(Values& x, const std::map<int,TaskRow>& rows, const std::set<int>& candidates, bool focused = false) {
    using cabbird::plugins::native::Require;
    auto* store = x.GetGlobal("L_CatalogStore");
    Require(x.IsTable(store) && x.IsFunction(x.Get(store,"getAllCatalog")), "Live catalog store unavailable");
    auto result = x.CallMethod(store,"getAllCatalog");
    Require(!result.empty() && x.IsTable(result.front()), "Live catalog unavailable");
    auto* details = x.Get(result.front(),"petCatalog");
    auto* statuses = x.Get(result.front(),"petCatalogMap");
    Require(x.IsTable(details) && x.IsTable(statuses), "Live catalog maps unavailable");

    const auto integer = [&](auto* value) {
        Require(value != nullptr, "Missing catalog number");
        const auto number = x.Integer(value);
        Require(number <= INT32_MAX, "Invalid catalog number");
        return static_cast<int>(number);
    };
    const auto index = [&](auto* table) {
        std::map<int,decltype(table)> entries;
        if (focused) {
            // Progress polling is bounded by the three slots. Do not enumerate
            // two full maps on every cast or retain managed keys across ticks.
            for (const auto id : candidates) {
                auto* numeric = x.Get(table,x.Box(id));
                auto* text = x.Get(table,std::to_string(id));
                Require(!numeric || !text, "Ambiguous catalog key");
                if (numeric || text) entries.emplace(id,numeric ? numeric : text);
            }
            return entries;
        }
        for (auto* key : x.Keys(table)) {
            int id{};
            if (x.Type(key) == "System.String") {
                const auto text = x.Text(key);
                auto parsed = std::from_chars(text.data(),text.data()+text.size(),id);
                Require(parsed.ec == std::errc{} && parsed.ptr == text.data()+text.size(), "Invalid catalog key");
            } else id = integer(key);
            Require(id > 0 && entries.emplace(id,x.Get(table,key)).second, "Ambiguous catalog key");
        }
        return entries;
    };
    const auto detailRows = index(details), statusRows = index(statuses);
    CatalogRead read;
    read.incomplete = candidates;
    for (const auto& [species,row] : detailRows) {
        if (!x.IsTable(row)) continue;
        auto* tasks = x.Get(row,"tasks");
        if (!x.IsTable(tasks)) continue;
        std::vector<Task> list;
        bool valid = true;
        for (auto* taskKey : x.Keys(tasks)) {
            auto* raw = x.Get(tasks,taskKey);
            if (!x.IsTable(raw)) { valid = false; break; }
            auto* taskId = x.Get(raw,"task_id");
            if (!taskId) { valid = false; break; }
            int id = integer(taskId);
            auto it = rows.find(id);
            if (it == rows.end()) { valid = false; break; }
            if (it->second.condition != 13081) continue;
            auto* count = x.Get(raw,"count");
            auto* complete = x.Get(raw,"complete");
            if (!count || x.Type(complete) != "System.Boolean") { valid = false; break; }
            list.push_back({id,integer(count),x.Boolean(complete)});
        }
        if (!valid || list.empty() || !CoversChains(rows,species,list)) continue;
        const auto status = statusRows.find(species);
        if (status == statusRows.end()) continue;
        // Map membership corroborates detail coverage, not ownership or progress.
        (void)integer(status->second);
        read.tasks.emplace(species,std::move(list));
        read.incomplete.erase(species);
    }
    return read;
}
} // namespace ksa
