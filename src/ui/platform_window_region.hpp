#pragma once

#include <Windows.h>
#include <imgui_internal.h>

#include <algorithm>
#include <array>
#include <cmath>
#include <cstring>
#include <limits>
#include <map>
#include <vector>

namespace cabbird {

using PlatformWindowRect = std::array<long, 4>;

// Normalize the rectangle union into disjoint rectangles before handing
// it to GDI. Repeated CombineRgn rebuilds an ever-growing region for every
// triangle in a skeleton overlay; ExtCreateRegion accepts the whole union once.
inline HRGN CreatePlatformWindowRegion(const std::vector<PlatformWindowRect>& rectangles) {
    struct Edge { long y, left, right; int delta; };
    std::vector<Edge> edges;
    edges.reserve(rectangles.size() * 2);
    for (const auto& r : rectangles) {
        if (r[0] >= r[2] || r[1] >= r[3]) continue;
        edges.push_back({r[1], r[0], r[2], 1});
        edges.push_back({r[3], r[0], r[2], -1});
    }
    if (edges.empty()) return CreateRectRgn(0, 0, 0, 0);
    std::sort(edges.begin(), edges.end(), [](const Edge& a, const Edge& b) { return a.y < b.y; });
    std::map<std::pair<long, long>, int> active;
    std::vector<RECT> bands;
    std::vector<std::pair<long, long>> spans;
    std::vector<std::size_t> previous, current;
    for (std::size_t index = 0; index < edges.size();) {
        const long top = edges[index].y;
        do {
            const auto& edge = edges[index++];
            const auto key = std::make_pair(edge.left, edge.right);
            auto entry = active.try_emplace(key, 0).first;
            if ((entry->second += edge.delta) == 0) active.erase(entry);
        } while (index < edges.size() && edges[index].y == top);
        if (index == edges.size()) break;
        const long bottom = edges[index].y;
        spans.clear();
        for (const auto& [span, count] : active) {
            if (!spans.empty() && span.first <= spans.back().second) {
                spans.back().second = std::max(spans.back().second, span.second);
            } else {
                spans.push_back(span);
            }
        }
        // Extend each unchanged run independently. A moving marker at one end
        // of a scan line should not split all the other rectangles on it.
        current.clear();
        std::size_t prior{};
        for (const auto& [left, right] : spans) {
            while (prior < previous.size() && bands[previous[prior]].left < left) ++prior;
            if (prior < previous.size()) {
                auto& r = bands[previous[prior]];
                if (r.left == left && r.right == right) {
                    r.bottom = bottom;
                    current.push_back(previous[prior]);
                    continue;
                }
            }
            current.push_back(bands.size());
            bands.push_back({left, top, right, bottom});
        }
        previous.swap(current);
    }
    const auto bytes = sizeof(RGNDATAHEADER) + bands.size() * sizeof(RECT);
    std::vector<DWORD> storage(bytes / sizeof(DWORD));
    auto* data = reinterpret_cast<RGNDATA*>(storage.data());
    data->rdh = {sizeof(RGNDATAHEADER), RDH_RECTANGLES, static_cast<DWORD>(bands.size()),
        static_cast<DWORD>(bands.size() * sizeof(RECT)), bands.front()};
    for (const auto& r : bands) {
        data->rdh.rcBound.left = std::min(data->rdh.rcBound.left, r.left);
        data->rdh.rcBound.right = std::max(data->rdh.rcBound.right, r.right);
        data->rdh.rcBound.bottom = std::max(data->rdh.rcBound.bottom, r.bottom);
    }
    std::memcpy(data->Buffer, bands.data(), bands.size() * sizeof(RECT));
    return ExtCreateRegion(nullptr, static_cast<DWORD>(bytes), data);
}

// SetWindowRgn clips pixels as well as input. Include the foreground/background
// geometry used by windowless plugins, not just ImGui windows. Standalone glass
// uses the solid fallback, so its surfaces are part of this geometry too.
inline std::vector<PlatformWindowRect> BuildPlatformWindowRegions(const ImGuiContext& context) {
    std::vector<PlatformWindowRect> regions;
    const ImGuiViewportP& viewport = *context.Viewports[0];
    const ImRect bounds(viewport.Pos, {viewport.Pos.x + viewport.Size.x, viewport.Pos.y + viewport.Size.y});
    const auto pixels = [&](const ImVec2& min, const ImVec2& max) {
        // Clipped coordinates relative to the viewport are nonnegative.
        return PlatformWindowRect{
            static_cast<long>(min.x - viewport.Pos.x),
            static_cast<long>(min.y - viewport.Pos.y),
            static_cast<long>(std::ceil(max.x - viewport.Pos.x)),
            static_cast<long>(std::ceil(max.y - viewport.Pos.y))};
    };
    for (const ImGuiWindow* window : context.Windows) {
        if (!window->Active || window->Hidden ||
            (window->Flags & ImGuiWindowFlags_ChildWindow) != 0) continue;
        ImRect rect = window->Rect();
        rect.ClipWith(bounds);
        if (rect.Max.x > rect.Min.x && rect.Max.y > rect.Min.y)
            regions.push_back(pixels(rect.Min, rect.Max));
    }
    for (int layer = 0; layer != 2; ++layer) {
        if (viewport.BgFgDrawListsLastFrame[layer] != context.FrameCount) continue;
        const ImDrawList& list = *viewport.BgFgDrawLists[layer];
        for (const ImDrawCmd& command : list.CmdBuffer) {
            if (command.UserCallback != nullptr) continue;
            ImRect clip(command.ClipRect);
            clip.ClipWith(bounds);
            if (clip.Max.x <= clip.Min.x || clip.Max.y <= clip.Min.y) continue;
            // Keep small overlays exact and bound dense geometry to 16-pixel cells.
            constexpr unsigned kDenseCommandElements = 4096;
            constexpr long kRegionCellSize = 16;
            const bool dense = command.ElemCount >= kDenseCommandElements;
            int columns{};
            int rows{};
            const long empty = (std::numeric_limits<long>::max)();
            std::vector<PlatformWindowRect> cells;
            if (dense) {
                columns = static_cast<int>(std::ceil(viewport.Size.x / kRegionCellSize));
                rows = static_cast<int>(std::ceil(viewport.Size.y / kRegionCellSize));
                cells.assign(static_cast<std::size_t>(columns) * rows, PlatformWindowRect{empty, empty, 0, 0});
            }
            ImRect covered{};
            for (unsigned index = 0; index + 2 < command.ElemCount; index += 3) {
                ImVec2 min = clip.Max;
                ImVec2 max = clip.Min;
                for (unsigned corner = 0; corner != 3; ++corner) {
                    const ImVec2 point = list.VtxBuffer[command.VtxOffset +
                        list.IdxBuffer[command.IdxOffset + index + corner]].pos;
                    min.x = std::min(min.x, point.x);
                    min.y = std::min(min.y, point.y);
                    max.x = std::max(max.x, point.x);
                    max.y = std::max(max.y, point.y);
                }
                min.x = std::max(min.x, clip.Min.x);
                min.y = std::max(min.y, clip.Min.y);
                max.x = std::min(max.x, clip.Max.x);
                max.y = std::min(max.y, clip.Max.y);
                if (max.x <= min.x || max.y <= min.y) continue;
                // A marker's background often covers every following stroke.
                // The prior bounds already contribute these pixels to the union.
                if (covered.Contains(ImRect(min, max))) continue;
                covered = ImRect(min, max);
                const auto rect = pixels(min, max);
                if (!dense) {
                    regions.push_back(rect);
                    continue;
                }

                // Round once per triangle. Cell boundaries are integer pixels
                // and the right and bottom edges of the rectangle are exclusive.
                const long firstColumn = rect[0] / kRegionCellSize;
                const long lastColumn = std::min(columns - 1L, (rect[2] - 1) / kRegionCellSize);
                const long firstRow = rect[1] / kRegionCellSize;
                const long lastRow = std::min(rows - 1L, (rect[3] - 1) / kRegionCellSize);
                for (long row = firstRow; row <= lastRow; ++row) {
                    const long cellTop = row * kRegionCellSize;
                    const long top = std::max(rect[1], cellTop);
                    const long bottom = std::min(rect[3], cellTop + kRegionCellSize);
                    for (long column = firstColumn; column <= lastColumn; ++column) {
                        const long cellLeft = column * kRegionCellSize;
                        const auto slot = static_cast<std::size_t>(row) * columns + column;
                        auto& cell = cells[slot];
                        cell[0] = std::min(cell[0], std::max(rect[0], cellLeft));
                        cell[1] = std::min(cell[1], top);
                        cell[2] = std::max(cell[2], std::min(rect[2], cellLeft + kRegionCellSize));
                        cell[3] = std::max(cell[3], bottom);
                    }
                }
            }
            // Rejoin touching cells only when their full edges match. This
            // keeps a large filled surface from reaching GDI as hundreds of
            // separate grid pieces, without including pixels in the gaps.
            if (!dense) continue;
            constexpr auto noRegion = (std::numeric_limits<std::size_t>::max)();
            std::vector<std::size_t> above(columns, noRegion);
            for (int row = 0; row < rows; ++row) {
                const auto* line = cells.data() + static_cast<std::size_t>(row) * columns;
                for (int column = 0; column < columns;) {
                    const int first = column++;
                    auto run = line[first];
                    if (run[0] == empty) continue;
                    while (column < columns && line[column][0] == run[2] &&
                           line[column][1] == run[1] && line[column][3] == run[3]) {
                        run[2] = line[column++][2];
                    }
                    if (above[first] != noRegion) {
                        auto& prior = regions[above[first]];
                        if (prior[3] == run[1] && prior[0] == run[0] && prior[2] == run[2]) {
                            prior[3] = run[3];
                            continue;
                        }
                    }
                    above[first] = regions.size();
                    regions.push_back(run);
                }
            }
        }
    }
    std::sort(regions.begin(), regions.end());
    regions.erase(std::unique(regions.begin(), regions.end()), regions.end());
    return regions;
}

} // namespace cabbird
