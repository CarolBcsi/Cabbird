#pragma once

#include <windows.h>
#include <cstdint>
#include <string>

namespace cabbird::keys {

enum class Legend {
    LeftMouse, RightMouse, MiddleMouse, BackMouse, ForwardMouse, Left, Right, Up, Down, Space, Numpad, Unknown,
};

// Keep physical keycap identifiers intact. OEM keys depend on the active layout,
// and navigation keys share scan codes with the keypad without the extended bit.
template<class Translate>
std::string Name(std::uint32_t vk, Translate text) {
    if (vk >= '0' && vk <= '9') return std::string(1, static_cast<char>(vk));
    if (vk >= 'A' && vk <= 'Z') return std::string(1, static_cast<char>(vk));
    if (vk >= VK_F1 && vk <= VK_F24) return "F" + std::to_string(vk - VK_F1 + 1);
    if (vk >= VK_NUMPAD0 && vk <= VK_DIVIDE) {
        constexpr char keys[] = "0123456789*+,-./";
        static_assert(sizeof(keys) - 1 == VK_DIVIDE - VK_NUMPAD0 + 1);
        return text(Legend::Numpad) + " " + keys[vk - VK_NUMPAD0];
    }
    switch (vk) {
    case VK_LBUTTON: return text(Legend::LeftMouse);
    case VK_RBUTTON: return text(Legend::RightMouse);
    case VK_MBUTTON: return text(Legend::MiddleMouse);
    case VK_XBUTTON1: return text(Legend::BackMouse);
    case VK_XBUTTON2: return text(Legend::ForwardMouse);
    case VK_LEFT: return text(Legend::Left);
    case VK_RIGHT: return text(Legend::Right);
    case VK_UP: return text(Legend::Up);
    case VK_DOWN: return text(Legend::Down);
    case VK_SPACE: return text(Legend::Space);
    case VK_BACK: return "Backspace";
    case VK_TAB: return "Tab";
    case VK_RETURN: return "Enter";
    case VK_PAUSE: return "Pause";
    case VK_CAPITAL: return "Caps Lock";
    case VK_ESCAPE: return "Esc";
    case VK_PRIOR: return "Page Up";
    case VK_NEXT: return "Page Down";
    case VK_END: return "End";
    case VK_HOME: return "Home";
    case VK_SNAPSHOT: return "Print Screen";
    case VK_INSERT: return "Insert";
    case VK_DELETE: return "Delete";
    case VK_NUMLOCK: return "Num Lock";
    case VK_SCROLL: return "Scroll Lock";
    }
    if (vk > 0 && vk < 0xff) {
        const auto scan = MapVirtualKeyW(vk, MAPVK_VK_TO_VSC_EX);
        if (scan) {
            const auto parameter = static_cast<LONG>(((scan & 0xffu) << 16u) |
                ((scan & 0xff00u) == 0xe000u ? 1u << 24u : 0u));
            wchar_t label[64]{};
            const int count = GetKeyNameTextW(parameter, label, 64);
            if (count > 0) {
                char utf8[256]{};
                const int size = WideCharToMultiByte(CP_UTF8, 0, label, count, utf8, sizeof(utf8), nullptr, nullptr);
                if (size > 0) return std::string(utf8, size);
            }
        }
    }
    return text(Legend::Unknown);
}

}  // namespace cabbird::keys
