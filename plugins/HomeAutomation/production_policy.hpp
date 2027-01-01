#pragma once

#include <algorithm>
#include <cstdint>
#include <map>
#include <vector>

namespace cabbird::plugins::home_production {

constexpr double kSupplyRecheckSeconds = 25.0;

struct Capacity {
    int id{}, queued{}, max{}, left{};
};

struct Policy {
    bool balance{};
    const std::map<int, int>* basicByAdvanced{};
};

struct Assignment {
    std::size_t index{};
    int units{};
};

// The order still goes through the usual per-building lock and receipt.
// Only split a known quantity, then recompute against the next live queue.
template<class Allowed>
Assignment Choose(const std::vector<Capacity>& sites, int units, Allowed&& allowed, Policy policy) {
    if (units <= 0) return {};
    Assignment result;
    std::vector<int> loads;
    for (std::size_t i{}; i < sites.size(); ++i) {
        const auto& site = sites[i];
        if (site.queued < 0 || site.queued >= site.max || site.left < 0 || !allowed(site.id)) continue;
        if (policy.basicByAdvanced) {
            const auto lower = policy.basicByAdvanced->find(site.id);
            if (lower != policy.basicByAdvanced->end() && allowed(lower->second) &&
                std::any_of(sites.begin(), sites.end(), [&](const Capacity& other) {
                    return other.id == lower->second && other.max > 0;
                })) continue;
        }
        if (!policy.balance) return {i, units};
        if (loads.empty() || site.left < sites[result.index].left) result.index = i;
        loads.push_back(site.left);
    }
    if (loads.empty()) return {};
    // Ignore queues too far ahead to catch up with the available stock.
    std::sort(loads.begin(), loads.end());
    std::int64_t total = units, count{};
    for (int load : loads) {
        if (count && total <= count * load) break;
        total += load;
        ++count;
    }
    result.units = static_cast<int>((total + count - 1) / count - loads.front());
    return result;
}

inline bool WaitForSupply(bool enabled, bool pendingTargets, bool refused, bool knownShortage) noexcept {
    return enabled && pendingTargets && !refused && knownShortage;
}

} // namespace cabbird::plugins::home_production
