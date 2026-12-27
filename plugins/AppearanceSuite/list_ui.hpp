#pragma once

#include "../shared/appearance_layout.hpp"
#include "cabbird/plugin_support/page_controls.hpp"
#include <algorithm>
#include <array>
#include <cctype>
#include <string>
#include <string_view>

namespace cabbird::plugins::appearance_ui {

// Page numbers and the text used to find a row belong to this open picker.
// The selected model, hero, outfit and part filters stay in the component settings.
inline constexpr std::size_t pageSize = 8;
struct Lookup {
    std::array<char, 128> query{};
    std::size_t page{};

    bool Matches(std::string_view value) const {
        if (!query[0]) return true;
        const std::string_view needle(query.data());
        return std::search(value.begin(), value.end(), needle.begin(), needle.end(),
            [](unsigned char a, unsigned char b) { return std::tolower(a) == std::tolower(b); }) != value.end();
    }

    bool Search(const CabbirdUiServiceV1* ui, const sdk::Localizer& text,
                std::string_view title, const char* id) {
        if (!ui->input_text) return false;
        bool changed = ui->input_text(ui->user, sdk::StringView(Field(ui, title, id)), query.data(), query.size(), 0) != 0;
        if (query[0] && ui->button(ui->user, sdk::StringView(text.Text("hotkeys.clear_search", "Clear search") + id), 0, 0)) {
            query[0] = 0;
            changed = true;
        }
        if (changed) page = 0;
        return changed;
    }
};

inline void NoMatch(const CabbirdUiServiceV1* ui, const sdk::Localizer& text) {
    Wrapped(ui, sdk::StringView(text.Text("list.none", "No matches. Try another name or clear the search")));
}

inline bool Choose(const CabbirdUiServiceV1* ui, const std::string& label, bool selected) {
    return ui->button_selected
        ? ui->button_selected(ui->user, sdk::StringView(label), -1, 0, selected, 1) != 0
        : ui->button(ui->user, sdk::StringView(label), -1, 0) != 0;
}

inline std::string Variant(const sdk::Localizer& text, std::string_view label, std::size_t index, std::size_t count) {
    if (count < 2) return std::string(label);
    const auto number = std::to_string(index + 1), total = std::to_string(count);
    const std::string_view args[]{label, number, total};
    return text.Format("list.same", "{0} (variant {1}/{2})", args);
}

// Number only equal names, in stable game-key order across the entire category.
// Neither searching nor changing pages may rename the selected row.
template<class Rows, class Row, class Name, class Identity>
std::string Distinguish(const sdk::Localizer& text, const Rows& rows, const Row& row,
                        Name name, Identity identity) {
    const std::string_view label = name(row);
    std::size_t before{}, count{};
    for (const auto& other : rows) {
        if (name(other) != label) continue;
        ++count;
        if (identity(other) < identity(row)) ++before;
    }
    return Variant(text, label, before, count);
}

template<class Rows, class Visit>
void Page(const CabbirdUiServiceV1* ui, const sdk::Localizer& text, const Rows& rows,
          std::size_t& page, std::string_view scope, Visit visit) {
    DrawPageControls(ui, text, rows.size(), pageSize, page, scope);
    const auto first = page * pageSize, end = (std::min)(first + pageSize, rows.size());
    for (auto i = first; i < end; ++i) visit(rows[i]);
}

enum class Decision { Pending, Confirm, Cancel };

inline Decision Confirm(const CabbirdUiServiceV1* ui, const sdk::Localizer& text,
                        const std::string& question, const std::string& action) {
    Wrapped(ui, sdk::StringView(question));
    if (ui->button(ui->user, sdk::StringView(action), 0, 0)) return Decision::Confirm;
    if (ui->same_line) ui->same_line(ui->user, 0, -1);
    if (ui->button(ui->user, sdk::StringView(text.Text("confirm.cancel", "Cancel")), 0, 0)) return Decision::Cancel;
    return Decision::Pending;
}

}  // namespace cabbird::plugins::appearance_ui
