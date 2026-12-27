#pragma once

#include "cabbird/i18n.hpp"
#include "cabbird/windows_key_name.hpp"

namespace cabbird {

template<class Text>
std::string HostKeyName(std::uint32_t key, Text text) {
    return keys::Name(key, [&](keys::Legend legend) {
        switch (legend) {
        case keys::Legend::LeftMouse: return std::string(text(MessageId::KeyLeftMouse));
        case keys::Legend::RightMouse: return std::string(text(MessageId::KeyRightMouse));
        case keys::Legend::MiddleMouse: return std::string(text(MessageId::KeyMiddleMouse));
        case keys::Legend::BackMouse: return std::string(text(MessageId::KeyBackMouse));
        case keys::Legend::ForwardMouse: return std::string(text(MessageId::KeyForwardMouse));
        case keys::Legend::Left: return std::string(text(MessageId::KeyLeft));
        case keys::Legend::Right: return std::string(text(MessageId::KeyRight));
        case keys::Legend::Up: return std::string(text(MessageId::KeyUp));
        case keys::Legend::Down: return std::string(text(MessageId::KeyDown));
        case keys::Legend::Space: return std::string(text(MessageId::KeySpace));
        case keys::Legend::Numpad: return std::string(text(MessageId::KeyNumpad));
        default: return std::string(text(MessageId::SettingsVirtualKey));
        }
    });
}

}  // namespace cabbird
