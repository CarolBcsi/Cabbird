#pragma once

#include <windows.h>

#include <algorithm>
#include <chrono>
#include <cwchar>
#include <memory>
#include <cstdint>
#include <vector>

namespace cabbird::plugins::mill {
struct ProductionEntry {
    std::uint32_t guid{}, product{};
    std::uint64_t units{};
};

template<class Runtime, class Entries>
std::vector<ProductionEntry> Snapshot(Runtime& r, const Entries& entries) {
    std::vector<ProductionEntry> queue;
    queue.reserve(entries.size());
    for (auto* entry : entries) {
        queue.push_back({r.template Read<std::uint32_t>(entry, "guid", "System.UInt32"),
                         r.template Read<std::uint32_t>(entry, "productId", "System.UInt32"),
                         static_cast<std::uint64_t>(r.template Read<std::uint32_t>(entry, "totalCount", "System.UInt32")) +
                             r.template Read<std::uint32_t>(entry, "finishCount", "System.UInt32")});
    }
    return queue;
}

// A stock change may come from another producer. Confirm only additional units
// of the requested product in the destination building, including finished ones.
inline bool OrderAdded(const std::vector<ProductionEntry>& before, const std::vector<ProductionEntry>& after,
                       std::uint32_t product, std::uint32_t units) {
    if (units == 0) return false;
    std::uint64_t added{};
    for (const auto& entry : after) {
        if (entry.product != product) continue;
        const auto old = std::find_if(before.begin(), before.end(), [&](const auto& previous) {
            return previous.guid == entry.guid && previous.product == product;
        });
        const auto previous = old == before.end() ? 0 : old->units;
        if (entry.units > previous) added += entry.units - previous;
    }
    return added >= units;
}

// Mill, workshop and AE2 live in separate DLLs on the same game thread. A
// recursive mutex would let the second producer in. A per-building timer
// lets one producer proceed, without waiting or retaining game objects.
// The final close releases it. Expiry also covers a paused producer.
struct CloseTimer {
    void operator()(HANDLE handle) const noexcept { CloseHandle(handle); }
};
using ProductionSlot = std::unique_ptr<void, CloseTimer>;

inline ProductionSlot TryProductionSlot(std::uint32_t building, double waitSeconds) {
    wchar_t name[96]{};
    swprintf_s(name, L"Local\\Cabbird.Production.v1.%lu.%u", GetCurrentProcessId(), building);
    ProductionSlot slot{CreateWaitableTimerW(nullptr, FALSE, name)};
    if (!slot) return {};
    if (GetLastError() == ERROR_ALREADY_EXISTS && WaitForSingleObject(slot.get(), 0) != WAIT_OBJECT_0)
        return {};
    LARGE_INTEGER due{};
    due.QuadPart = -static_cast<LONGLONG>(waitSeconds * 10000000.0);
    if (!SetWaitableTimer(slot.get(), &due, 0, nullptr, nullptr, FALSE)) return {};
    return slot;
}

struct PendingCollection {
    std::chrono::steady_clock::time_point sent;
    ProductionSlot slot;
};
} // namespace cabbird::plugins::mill
