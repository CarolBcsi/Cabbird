#pragma once

#include <algorithm>
#include <cstdint>
#include <string>
#include <unordered_map>
#include <utility>
#include <vector>

namespace cabbird::plugins::appearance::grade {
using Id = std::uint32_t;
using Attributes = std::unordered_map<Id, std::int64_t>;
using Switch = std::pair<Id, Id>;

struct Tier {
    Attributes attributes;
    std::vector<Id> effects;
};
using Rows = std::unordered_map<Id, Tier>;

struct Effects {
    std::vector<Id> elements;
    std::vector<Switch> switches;
};

inline bool Accumulate(const Rows& rows, Id through, int sign, Attributes& delta, std::string& error) {
    // mainAttr is per tier, in the same integer units used by FightAttr.
    // Tier zero has no bonus. Trial heroes borrow a different hero's modules.
    for (Id i = 1; i <= through; ++i) {
        const auto row = rows.find(i);
        if (row == rows.end()) {
            error = "Hero tuning attribute tier is missing";
            return false;
        }
        for (const auto& [id, amount] : row->second.attributes) delta[id] += sign * amount;
    }
    return true;
}

template<class T>
inline bool Difference(const std::vector<T>& from, const std::vector<T>& to, std::vector<T>& added) {
    // Grade effects describe a complete set at each tier. Never stack all six
    // sets or discard an existing effect when a new table changes this contract.
    for (const auto& item : from)
        if (std::find(to.begin(), to.end(), item) == to.end()) return false;
    for (const auto& item : to)
        if (std::find(from.begin(), from.end(), item) == from.end() &&
            std::find(added.begin(), added.end(), item) == added.end()) added.push_back(item);
    return true;
}

inline bool Project(const Rows& source, Id source_grade, const Rows& target, Id maximum,
                    const Effects& current, const Effects& full, Attributes& delta, Effects& added,
                    std::string& error) {
    if (source_grade > maximum || !source.contains(source_grade) || !target.contains(maximum)) {
        error = "Hero tuning grade is outside the active table";
        return false;
    }
    if (!Difference(current.elements, full.elements, added.elements) ||
        !Difference(current.switches, full.switches, added.switches)) {
        error = "Hero tuning effects are not cumulative";
        return false;
    }
    return Accumulate(source, source_grade, -1, delta, error) &&
           Accumulate(target, maximum, 1, delta, error);
}

struct OwnedEffect {
    Id config;
    std::uint64_t unique;
};

// A live effect can outlast a HeroData refresh. Match both identities before
// releasing it and never take ownership of an existing native effect.
template<class Runtime>
bool UpdateElements(Runtime& runtime, const std::vector<Id>& wanted, std::vector<OwnedEffect>& owned,
                    std::string& error) {
    for (auto it = owned.begin(); it != owned.end();) {
        if (std::find(wanted.begin(), wanted.end(), it->config) != wanted.end()) {
            ++it;
            continue;
        }
        if (!runtime.Release(*it, error)) return false;
        it = owned.erase(it);
    }
    for (Id id : wanted) {
        std::uint64_t unique{};
        if (!runtime.Find(id, unique, error)) return false;
        auto it = std::find_if(owned.begin(), owned.end(), [id](const auto& item) { return item.config == id; });
        if (it != owned.end() && it->unique != unique) owned.erase(it);
        if (unique) continue;
        if (!runtime.Add(id, error)) return false;
        if (!runtime.Find(id, unique, error)) return false;
        if (!unique) {
            error = "Hero tuning element did not become active: " + std::to_string(id);
            return false;
        }
        owned.push_back({id, unique});
    }
    return true;
}
} // namespace cabbird::plugins::appearance::grade
