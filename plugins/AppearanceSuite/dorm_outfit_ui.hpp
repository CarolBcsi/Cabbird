#pragma once

#include "list_ui.hpp"
#include <vector>

namespace cabbird::plugins::appearance_ui {

template<class HeroRow>
bool DrawDormOutfits(const CabbirdUiServiceV1* ui, const sdk::Localizer& text, Lookup& heroes,
                     const std::vector<HeroRow>& rows, std::vector<int>& selected) {
    if (rows.empty()) {
        Wrapped(ui, sdk::StringView(text.Text("dorm-outfit.empty", "No characters with a dorm outfit are available")));
        return false;
    }
    heroes.Search(ui, text, text.Text("dorm-outfit.find", "Find a character"), "##wear-dorm-outfit");
    std::vector<const HeroRow*> matches;
    for (const auto& row : rows) if (heroes.Matches(row.name)) matches.push_back(&row);
    if (matches.empty()) NoMatch(ui, text);
    bool changed{};
    Page(ui, text, matches, heroes.page, "wear-dorm", [&](const auto* row) {
        const auto label = Distinguish(text, rows, *row,
            [](const auto& item) -> std::string_view { return item.name; },
            [](const auto& item) { return item.hero; });
        const auto at = std::find(selected.begin(), selected.end(), row->hero);
        int on = at != selected.end();
        if (ui->checkbox(ui->user, sdk::StringView(label + "##hero-" + std::to_string(row->hero)), &on)) {
            if (on) selected.push_back(row->hero);
            else selected.erase(at);
            changed = true;
        }
    });
    return changed;
}

}  // namespace cabbird::plugins::appearance_ui
