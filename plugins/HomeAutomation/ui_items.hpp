#pragma once

// Shared item art and responsive card grid for the workshop, cooking and mill tabs.
// Icons are package PNGs drawn at 64 px with the rarity stroke already baked into the file; a
// missing file is remembered as failed so a card without art never re-requests it every frame.
#include "cabbird/plugin_support/page_controls.hpp"
#include "cabbird/plugin_support/responsive_list.hpp"
#include "cabbird/plugin_support/spatial.hpp"
#include "cabbird/sdk/services/ui.h"
#include "cabbird/sdk/services/ui_resources.h"

#include <algorithm>
#include <charconv>
#include <cstddef>
#include <cstdio>
#include <cstring>
#include <map>
#include <span>
#include <vector>
#include <string>
#include <string_view>

namespace cabbird::plugins::ui_items {
// A target is seven digits wide whatever the window is: the field no longer stretches.
inline constexpr float kNumberWidth = 88.f;

class Icons {
public:
    void Bind(const CabbirdHostApiV1* host) {
        const auto* service = Query<CabbirdTextureServiceV1>(host, CABBIRD_TEXTURE_SERVICE_V1_ID);
        if (service && service->struct_size >= sizeof(CabbirdTextureServiceV1) && service->request &&
            service->state && service->draw && service->release)
            textures_ = service;
    }
    bool Draw(int item) {
        if (textures_ == nullptr) return false;
        if (items_.size() >= kItemLimit && !items_.contains(item)) return false;
        auto [entry, added] = items_.try_emplace(item);
        if (added) {
            const auto path = "assets/icons/" + std::to_string(item) + ".png";
            CabbirdTextureRequestV1 request{sizeof(request)};
            request.relative_path = StringView(path);
            request.format = CABBIRD_TEXTURE_FORMAT_V1_AUTO;
            CabbirdGenerationHandleV1 handle{};
            if (Succeeded(textures_->request(textures_->user, &request, &handle))) {
                entry->second.handle = handle;
                entry->second.state = 1;
            } else entry->second.state = 3;
        }
        return Ready(entry->second) &&
            Succeeded(textures_->draw(textures_->user, entry->second.handle, 64.0f, 64.0f, 0xFFFFFFFFu));
    }
    // Any other package image at its native size, e.g. the outlined price badges.
    bool DrawAsset(const std::string& relative_path) {
        if (textures_ == nullptr || (assets_.size() >= kBadgeLimit && !assets_.contains(relative_path))) return false;
        auto [entry, added] = assets_.try_emplace(relative_path);
        if (added) {
            CabbirdTextureRequestV1 request{sizeof(request)};
            request.relative_path = StringView(relative_path);
            request.format = CABBIRD_TEXTURE_FORMAT_V1_AUTO;
            CabbirdGenerationHandleV1 handle{};
            if (Succeeded(textures_->request(textures_->user, &request, &handle))) {
                entry->second.handle = handle;
                entry->second.state = 1;
            } else entry->second.state = 3;
        }
        return Ready(entry->second) &&
            Succeeded(textures_->draw(textures_->user, entry->second.handle, 0.0f, 0.0f, 0xFFFFFFFFu));
    }
    void Release() {
        if (textures_ != nullptr) {
            for (auto& entry : items_)
                if (entry.second.state == 1 || entry.second.state == 2)
                    static_cast<void>(textures_->release(textures_->user, entry.second.handle));
            for (auto& entry : assets_)
                if (entry.second.state == 1 || entry.second.state == 2)
                    static_cast<void>(textures_->release(textures_->user, entry.second.handle));
        }
        items_.clear();
        assets_.clear();
    }

private:
    // The current package has 739 item images and 99 price badges. Never
    // retain more handles or failed path records than the package needs.
    static constexpr std::size_t kItemLimit = 1024, kBadgeLimit = 99;
    struct Art { CabbirdGenerationHandleV1 handle{}; int state{}; };  // 0 new, 1 queued, 2 ready, 3 failed
    bool Ready(Art& art) {
        if (art.state != 1) return art.state == 2;
        CabbirdTextureStateV1 state{sizeof(state)};
        if (!Succeeded(textures_->state(textures_->user, art.handle, &state))) return false;
        if (state.flags & CABBIRD_TEXTURE_STATE_V1_FAILED) {
            if (Succeeded(textures_->release(textures_->user, art.handle))) {
                art.handle = {};
                art.state = 3;
            }
        } else if (state.flags & CABBIRD_TEXTURE_STATE_V1_READY) art.state = 2;
        return art.state == 2;
    }
    const CabbirdTextureServiceV1* textures_{};
    std::map<int, Art> items_;
    std::map<std::string, Art> assets_;
};

// As many columns as the window has room for, never one long list on a wide window.
inline int Columns(float width, float card_width) {
    if (!(width > 0.f)) width = 760.f;
    return std::max(1, static_cast<int>((width - 48.f) / std::max(160.f, card_width)));
}
inline int Columns(const CabbirdUiServiceV1* ui, float card_width) {
    float width = 760.f, height = 0.f;
    if (ui->get_window_size) ui->get_window_size(ui->user, &width, &height);
    return Columns(width, card_width);
}
// A plain digit-only field, seven digits wide, without the step buttons of input_uint32 so the
// number itself stays visible in a narrow card.
inline bool NumberField(const CabbirdUiServiceV1* ui, const std::string& id, int& value,
                        std::int64_t maximum, float width = kNumberWidth) {
    char buffer[16]{};
    std::snprintf(buffer, sizeof(buffer), "%d", std::max(0, value));
    ui->set_next_item_width(ui->user, width);
    if (!ui->input_text(ui->user, StringView(id), buffer, sizeof(buffer), CABBIRD_UI_TEXT_INPUT_V1_DIGITS))
        return false;
    // Fifteen digits fit in int64_t. An int overflow used to clear a target
    // (or make a finite hatch selection unlimited).
    std::int64_t parsed{};
    const auto* end = buffer + std::strlen(buffer);
    if (end != buffer && std::from_chars(buffer, end, parsed).ptr != end) return false;
    value = static_cast<int>(std::clamp<std::int64_t>(parsed, 0, maximum));
    return true;
}

template<class T>
std::span<const T> Page(const CabbirdUiServiceV1* ui, const sdk::Localizer& text,
                        const std::vector<T>& entries, std::size_t size, std::size_t& index,
                        std::string_view scope) {
    DrawPageControls(ui, text, entries.size(), size, index, scope);
    const auto first = index * size;
    return std::span<const T>(entries).subspan(first, std::min(size, entries.size() - first));
}

// Grow the page as well as the viewport on large displays. Keep a record
// offset so resizing on a later page keeps that record on the current page.
template<class T>
std::span<const T> WindowPage(const CabbirdUiServiceV1* ui, const sdk::Localizer& text,
                              const std::vector<T>& entries, std::size_t minimum, std::size_t& offset,
                              std::string_view scope, int rowHeight, float cardWidth = 0.f) {
    float width{}, height{};
    if (ui->get_window_size) ui->get_window_size(ui->user, &width, &height);
    const int columns = cardWidth > 0.f ? Columns(width, cardWidth) : 1;
    const int rows = 1 + std::max(0, static_cast<int>(height) - 240) / rowHeight;
    const auto size = std::clamp<std::size_t>(rows * columns, minimum, 64);
    auto page = offset / size;
    const auto result = Page(ui, text, entries, size, page, scope);
    if (page != offset / size || offset >= entries.size()) offset = page * size;
    return result;
}

template<class Body>
void Grid(const CabbirdUiServiceV1* ui, const char* id, float card_width, std::size_t count, Body&& body) {
    const auto columns = static_cast<std::size_t>(Columns(ui, card_width));
    if (!ui->begin_table(ui->user, StringView(id), static_cast<int>(columns), 0, 0, 0))
        return;
    for (std::size_t start = 0; start < count; start += columns) {
        ui->table_next_row(ui->user);
        for (std::size_t column = 0; column < columns; ++column) {
            if (!ui->table_next_column(ui->user)) continue;
            const auto index = start + column;
            if (index < count) body(index);
        }
    }
    ui->end_table(ui->user);
}

// Star grade shown next to a mill product; the mill's product quality is the star level.
inline std::string Stars(int quality) {
    std::string result;
    for (int i = 0; i < std::clamp(quality, 0, 5); ++i) result += "\xE2\x98\x85";
    return result;
}
} // namespace cabbird::plugins::ui_items
