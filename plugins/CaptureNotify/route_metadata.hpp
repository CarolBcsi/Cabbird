#pragma once

#include <cstdint>
#include <set>
#include <string>
#include <utility>
#include <vector>

namespace capture_notify {

struct SpeciesRouteRow {
    int familyId{};
    int lineId{};
    std::uint32_t kindMask{};
    std::set<int> elements;
};

struct SpeciesMeta {
    std::uint32_t petId{};
    int familyId{};
    int lineId{};
    std::uint32_t kindMask{};
    std::set<int> elements;
    std::string zhName;
    std::string jaName;
    std::vector<SpeciesRouteRow> routeRows;
};

// A live species row describes a pet, not a spawn point. Only the route
// dataset can attest to a point type or the route's evolution-line grouping.
struct ObservedSpecies {
    std::string name;
    int familyId{};
    std::set<int> elements;
};

struct ObservedFilter {
    int mode{-1};
    int element{};
    std::uint32_t kinds{};
    bool byLine{};
    std::set<int> groups;

    bool Matches(const ObservedSpecies& pet) const {
        if ((kinds & 15u) != 15u) return false;
        if (mode == 0) return !byLine && pet.familyId > 0 && groups.contains(pet.familyId);
        if (mode == 1) return element > 0 && pet.elements.contains(element);
        return mode == 2;
    }
};

inline void AddRouteRow(SpeciesMeta& species, SpeciesRouteRow row) {
    species.kindMask |= row.kindMask;
    species.elements.insert(row.elements.begin(), row.elements.end());
    if (species.familyId <= 0) species.familyId = row.familyId;
    if (species.lineId <= 0) species.lineId = row.lineId;
    species.routeRows.push_back(std::move(row));
}

inline bool MatchesRoute(const SpeciesMeta& species, int routeMode, int routeElement,
                         std::uint32_t routeKinds, bool byLine, const std::set<int>& selectedGroups) {
    for (const auto& row : species.routeRows) {
        if ((row.kindMask & routeKinds) == 0) continue;
        if (routeMode == 0) {
            if (byLine && (row.lineId <= 0 || row.kindMask == 8u)) continue;
            if (selectedGroups.contains(byLine ? row.lineId : row.familyId)) return true;
        } else if (routeMode == 1) {
            if (row.elements.contains(routeElement)) return true;
        } else if (routeMode == 2) {
            return true;
        }
    }
    return false;
}

}  // namespace capture_notify
