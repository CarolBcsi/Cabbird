#pragma once

#include "cabbird/sdk/services/ui.h"

#include <cstddef>

namespace cabbird::plugins {

// Keep labels, glass and textures together behind settings and confirmations.
// Older hosts keep their existing foreground API.
class HudLayer {
public:
    explicit HudLayer(const CabbirdUiServiceV1& ui) noexcept : ui_(ui) {
        if (ui.struct_size >= offsetof(CabbirdUiServiceV1, overlay_behind_windows) +
                              sizeof(ui.overlay_behind_windows) && ui.overlay_behind_windows)
            previous_ = ui.overlay_behind_windows(ui.user, 1);
    }
    ~HudLayer() {
        if (previous_ >= 0) ui_.overlay_behind_windows(ui_.user, previous_);
    }
    HudLayer(const HudLayer&) = delete;
    HudLayer& operator=(const HudLayer&) = delete;

private:
    const CabbirdUiServiceV1& ui_;
    int previous_{-1};
};

} // namespace cabbird::plugins
