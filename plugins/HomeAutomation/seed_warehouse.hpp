#pragma once
#include "../shared/activity_provider.hpp"

#include "home_native.hpp"

namespace cabbird::plugins::home {

constexpr std::int64_t kWarehouseRequestGapMs = 150;
constexpr std::int64_t kWarehouseStepTimeoutMs = 3000;
constexpr std::int64_t kWarehouseClearDeadlineMs = 30000;
constexpr std::int64_t kWarehouseRefillDeadlineMs = 120000;

struct WarehouseSnapshot {
    std::uint32_t owner{}, cabin{};
    std::vector<WarehouseSlot> cells;
    bool operator==(const WarehouseSnapshot&) const = default;
};

struct WarehouseCommand {
    WarehouseSnapshot seen;
    std::vector<WarehouseSlot> target; // Empty only for an explicit clear.

    bool AppendOnly() const {
        const auto& cells = seen.cells;
        return !target.empty() && cells.size() <= target.size() &&
            std::equal(cells.begin(), cells.end(), target.begin(),
                [](const auto& a, const auto& b) { return a.item == b.item && a.count == b.count; });
    }
};

enum class WarehouseResult { Idle, Busy, Done, Changed, Timeout, Unavailable, Cancelled };

struct WarehouseDisplay {
    WarehouseSnapshot current;
    bool readable{};
    WarehouseResult result{};
    std::vector<CabinLogEntry> added, skipped;
};

// Game owns one request at a time. Confirm the actual item and quantity
// against the full previous list before advancing, including after a delete.
class WarehouseRun {
public:
    bool Busy() const { return display.result == WarehouseResult::Busy; }
    WarehouseDisplay display;

    void Begin(WarehouseCommand request, std::int64_t now) {
        plan = std::move(request);
        clearing = !plan.AppendOnly();
        cursor = clearing ? 0 : plan.seen.cells.size();
        waiting = false;
        next = now;
        deadline = now + (plan.target.empty() ? kWarehouseClearDeadlineMs : kWarehouseRefillDeadlineMs);
        display.added.clear();
        display.skipped.clear();
        const bool valid = plan.seen.owner && plan.seen.cabin && plan.seen.cells.size() <= kSeedWarehouseSlots &&
            plan.target.size() <= kSeedWarehouseSlots && std::all_of(plan.target.begin(), plan.target.end(),
                [](const auto& cell) { return cell.item > 0 && cell.count > 0; });
        display.result = valid ? WarehouseResult::Busy : WarehouseResult::Unavailable;
    }

    template<class ReadStack, class Send>
    void Tick(std::int64_t now, ReadStack&& bag, Send&& send) {
        if (!Busy()) return;
        if (now >= deadline || (waiting && now >= stepDeadline && !display.readable)) {
            display.result = WarehouseResult::Timeout;
            return;
        }
        if (!display.readable || now < next) return;
        const auto& current = display.current;
        auto& before = plan.seen;
        if (current.owner != before.owner || current.cabin != before.cabin) {
            display.result = WarehouseResult::Changed;
            return;
        }
        const auto& cells = current.cells;
        if (waiting) {
            if (cells == before.cells) {
                if (now >= stepDeadline) display.result = WarehouseResult::Timeout;
                return;
            }
            if (clearing) {
                if (!std::equal(before.cells.begin() + 1, before.cells.end(), cells.begin(), cells.end())) {
                    display.result = WarehouseResult::Changed;
                    return;
                }
            } else {
                if (cells.size() != before.cells.size() + 1 ||
                    !std::equal(before.cells.begin(), before.cells.end(), cells.begin()) ||
                    cells.back().item != pending.item || cells.back().count != pending.count) {
                    display.result = WarehouseResult::Changed;
                    return;
                }
                display.added.push_back({pending.item, pending.count, plan.target[cursor].count});
                ++cursor;
            }
            cabbird::plugins::usage::Used(8192);
            before = current;
            waiting = false;
        } else if (cells != before.cells) {
            display.result = WarehouseResult::Changed;
            return;
        }
        if (clearing && (cells.empty() || plan.AppendOnly())) {
            if (plan.target.empty()) {
                display.result = WarehouseResult::Done;
                return;
            }
            clearing = false;
            cursor = cells.size();
        }
        if (clearing) pending = cells.front();
        else {
            if (cursor >= plan.target.size() || cells.size() >= kSeedWarehouseSlots) {
                display.result = WarehouseResult::Done;
                return;
            }
            const auto& requested = plan.target[cursor];
            pending = bag(requested.item, requested.count);
            if (pending.count < 0 || pending.count > requested.count ||
                (pending.count && pending.item != requested.item)) {
                display.result = WarehouseResult::Unavailable;
                return;
            }
            if (!pending.count) {
                display.skipped.push_back({requested.item, 0, requested.count});
                ++cursor;
                return;
            }
        }
        send(pending, !clearing);
        waiting = true;
        stepDeadline = now + kWarehouseStepTimeoutMs;
        next = now + kWarehouseRequestGapMs;
    }

private:
    WarehouseCommand plan;
    WarehouseSlot pending;
    bool clearing{}, waiting{};
    std::size_t cursor{};
    std::int64_t next{}, deadline{}, stepDeadline{};
};

} // namespace cabbird::plugins::home
