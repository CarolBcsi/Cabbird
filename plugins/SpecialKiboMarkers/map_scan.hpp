#pragma once
#include "cabbird/sdk/il2cpp.hpp"
#include "cabbird/sdk/localization.hpp"
#include <array>
#include <cstdint>
#include <memory>
#include <string>

namespace special_kibo {
enum class ScanPhase { Idle, Preparing, Scanning, Suspended, Complete, NoPoints, MapChanged,
                       Failed, CleanupFailed, Unavailable };

// Only value data crosses from the Game callback to the window.
struct ScanSnapshot {
    ScanPhase phase{};
    std::int32_t map{};
    std::size_t completed{}, total{}, missing{};

    std::string Message(const cabbird::sdk::Localizer& text) const {
        switch (phase) {
        case ScanPhase::Idle: return {};
        case ScanPhase::Preparing: return text.Text("scan.preparing", "Preparing map areas");
        case ScanPhase::Suspended: return text.Text("scan.suspended", "Scan paused while loading");
        case ScanPhase::NoPoints: return text.Text("scan.no-points", "No map coordinates available");
        case ScanPhase::MapChanged: return text.Text("scan.map-changed", "Map changed");
        case ScanPhase::Failed: return text.Text("scan.failed", "Scan failed, check the log");
        case ScanPhase::CleanupFailed: return text.Text("scan.cleanup-failed", "Could not clear the previous scan");
        case ScanPhase::Unavailable: return text.Text("scan.unavailable", "Map markers unavailable");
        case ScanPhase::Scanning:
        case ScanPhase::Complete: break;
        }
        const auto scene = std::to_string(map);
        const auto done = std::to_string(completed);
        const auto count = std::to_string(total);
        const std::array<std::string_view, 3> progress{scene, done, count};
        if (phase == ScanPhase::Scanning)
            return text.Format("scan.progress", "Map {0} - {1}/{2} areas scanned", progress);
        if (!missing) return text.Format("scan.complete", "Map {0} - completed {1}/{2} areas", progress);
        const auto omitted = std::to_string(missing);
        const std::array<std::string_view, 4> partial{scene, done, count, omitted};
        return text.Format("scan.partial", "Map {0} - {1}/{2} areas, {3} points without coordinates", partial);
    }
};

class MapScan final {
public:
    MapScan(const cabbird::sdk::Host&, const cabbird::sdk::Localizer&);
    ~MapScan();
    void Tick(const cabbird::sdk::il2cpp::Context&) noexcept;
    CabbirdStatusV1 Cleanup(const cabbird::sdk::il2cpp::Context&) noexcept;
    [[nodiscard]] bool Stopped() const noexcept;
    [[nodiscard]] bool InProgress() const noexcept;
    [[nodiscard]] ScanSnapshot Snapshot() const noexcept; // Game only
private:
    struct Impl;
    std::unique_ptr<Impl> impl_;
};
} // namespace special_kibo
