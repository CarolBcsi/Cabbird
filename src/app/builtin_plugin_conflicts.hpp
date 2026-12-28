#pragma once

#include "cabbird/plugin_manifest.hpp"

namespace cabbird {

// Stock v2 rejects extra manifest properties. Keep the local enablement
// policy in the host, in addition to the plugins' own load-time checks.
inline void ApplyBuiltinConflicts(PluginManifest& manifest) {
    if (manifest.id == "carolbicsi.appearance-suite") {
        manifest.conflicts = {"cabbird.appearance-tools", "cabbird.special-dorm-outfit", "cabbird.dorm-outfit", "cabbird.model-swap", "cabbird.parts-hide"};
        return;
    }
    if (manifest.id == "carolbicsi.kibo-release-suite") {
        manifest.conflicts = {"cabbird.kibo-release", "carolbicsi.home-inventory"};
        return;
    }
    if (manifest.id == "sakuya.route-capture") {
        manifest.conflicts = {"lienchu.work-kibo", "sakuya.boss-kibo"};
        return;
    }
    if (manifest.id == "lienchu.work-kibo") {
        manifest.conflicts = {"sakuya.route-capture", "sakuya.boss-kibo"};
        return;
    }
    if (manifest.id == "sakuya.boss-kibo") {
        manifest.conflicts = {"sakuya.route-capture", "lienchu.work-kibo"};
        return;
    }
}

} // namespace cabbird
