#pragma once

#include "cabbird/plugin_support/hotkey_label.hpp"
#include "cabbird/sdk/services/ui.h"

#include <algorithm>

namespace cabbird::plugins {

inline bool IsLockKey(std::uint32_t vk) {
    return vk == VK_CAPITAL || vk == VK_NUMLOCK || vk == VK_SCROLL;
}

inline void SizeHotkeyPrompt(const CabbirdUiServiceV1* ui) {
    if (!ui->set_next_window_size) return;
    float width{}, height{}, em{};
    if (ui->struct_size >= offsetof(CabbirdUiServiceV1, overlay_measure_text) + sizeof(ui->overlay_measure_text)) {
        if (ui->overlay_viewport_size) ui->overlay_viewport_size(ui->user, &width, &height);
        if (ui->overlay_measure_text) {
            float unused{};
            ui->overlay_measure_text(ui->user, sdk::StringView("M"), 0, &unused, &em);
        }
    }
    // Wrapped text cannot determine its own initial width. Refit the height
    // when feedback appears while keeping the keys and cancel action together.
    float desired = (std::max)(360.f, 27.f * em);
    if (width > 48.f) desired = (std::min)(desired, width - 32.f);
    ui->set_next_window_size(ui->user, desired, 0, 0);
}

inline void ShowReservedKey(const CabbirdUiServiceV1* ui, const sdk::Localizer& text, std::uint32_t vk) {
    const auto key = KeyName(text, vk);
    const std::string_view args[]{key};
    const auto line = ui->text_wrapped ? ui->text_wrapped : ui->text;
    line(ui->user, sdk::StringView(text.Format("hotkeys.reserved", "{0} cannot be bound here, try another key", args)));
}

inline void DrawHotkeyHelp(const CabbirdUiServiceV1* ui, const sdk::Localizer& text, std::uint32_t reserved) {
    if (reserved) ShowReservedKey(ui, text, reserved);
    const auto line = ui->text_wrapped ? ui->text_wrapped : ui->text;
    line(ui->user, sdk::StringView(text.Text("hotkeys.cancel", "Esc to cancel")));
    line(ui->user, sdk::StringView(text.Text("hotkeys.remove", "Backspace or Delete to unbind")));
}

}  // namespace cabbird::plugins
