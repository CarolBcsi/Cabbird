#pragma once

#include "cabbird/sdk/localization.hpp"
#include "cabbird/windows_key_name.hpp"

namespace cabbird::plugins {

inline std::string KeyName(const sdk::Localizer& text, std::uint32_t vk) {
    return keys::Name(vk, [&](keys::Legend legend) {
        switch (legend) {
        case keys::Legend::LeftMouse: return text.Text("hotkeys.mouse-left", "Left mouse button");
        case keys::Legend::RightMouse: return text.Text("hotkeys.mouse-right", "Right mouse button");
        case keys::Legend::MiddleMouse: return text.Text("hotkeys.mouse-middle", "Middle mouse button");
        case keys::Legend::BackMouse: return text.Text("hotkeys.mouse-back", "Mouse side 1 (Back)");
        case keys::Legend::ForwardMouse: return text.Text("hotkeys.mouse-forward", "Mouse side 2 (Forward)");
        case keys::Legend::Left: return text.Text("hotkeys.left", "Left arrow");
        case keys::Legend::Right: return text.Text("hotkeys.right", "Right arrow");
        case keys::Legend::Up: return text.Text("hotkeys.up", "Up arrow");
        case keys::Legend::Down: return text.Text("hotkeys.down", "Down arrow");
        case keys::Legend::Space: return text.Text("hotkeys.space", "Space");
        case keys::Legend::Numpad: return text.Text("hotkeys.numpad", "Numpad");
        default: return text.Text("hotkeys.unknown", "Unrecognized key - rebind");
        }
    });
}

}  // namespace cabbird::plugins
