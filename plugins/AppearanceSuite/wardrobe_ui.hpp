#pragma once

#include "list_ui.hpp"
#include "../AppearanceTools/world_dorm.hpp"
#include <vector>

namespace cabbird::plugins::appearance_ui {

template<class Action>
struct Wardrobe {
    Lookup heroes, outfits;
    int expanded{};
    Action pending{Action::None};

    template<class Context>
    void Draw(Context& c) {
        using sdk::StringView;
        const auto* ui = c.ui;
        const auto& text = c.text;
        const bool ready = !c.busy.load() && c.action.load() == Action::None;
        if (!ready) pending = Action::None;
        const auto request = [&](const std::string& label, Action action, bool enabled = true) {
            if (ui->button_enabled(ui->user, StringView(label), 0, 0, ready && enabled)) {
                if (action == Action::Refresh) {
                    pending = Action::None;
                    c.action.store(action);
                } else pending = action;
            }
        };
        request(text.Text("restore", "Restore wardrobe"), Action::RestoreWardrobe);
        ui->same_line(ui->user, 0, -1);
        request(text.Text("refresh", "Refresh characters"), Action::Refresh);
        ui->same_line(ui->user, 0, -1);
        request(text.Text("clear", "Clear local records"), Action::Clear);

        auto& file = c.record_file_input;
        if (ui->input_text(ui->user, StringView(Field(ui, text.Text("record-file", "Record file"),
                            "##appearance-record-file")), file.data(), file.size(), 0)) {
            pending = Action::None;
            if (file[0]) c.settings.file = file.data();
        }
        request(text.Text("save", "Export records"), Action::Save, file[0] != 0);
        ui->same_line(ui->user, 0, -1);
        request(text.Text("load", "Import records"), Action::Load, file[0] != 0);
        if (pending != Action::None) {
            const std::string_view args[]{file.data()};
            const auto question = pending == Action::Clear
                ? text.Text("records.clear", "Clear local wardrobe, hero, Kibo and dorm outfit selections?")
                : pending == Action::RestoreWardrobe
                ? text.Text("records.restore", "Clear local wardrobe selections and restore the original outfit?")
                : pending == Action::Save
                ? text.Format("records.save", "Export to {0}? A file with this name will be replaced", args)
                : text.Format("records.load", "Replace local outfits and unlock settings with the records in {0}?", args);
            const auto result = Confirm(ui, text, question, text.Text("records.confirm", "Confirm"));
            if (result == Decision::Confirm) c.action.store(pending);
            if (result != Decision::Pending) pending = Action::None;
        }
        if (!c.action_error.empty()) Wrapped(ui, StringView(c.action_error));
        BrowseDorm(ui, text, appearance::world_dorm::ReadOptions());
    }

    void BrowseDorm(const CabbirdUiServiceV1* ui, const sdk::Localizer& text,
                    const std::vector<appearance::world_dorm::ChoiceRow>& rows) {
        namespace dorm = appearance::world_dorm;
        if (rows.empty()) return;
        ui->separator(ui->user);
        const bool searching = heroes.Search(ui, text, text.Text("dorm.find", "Find a dorm character"), "##dorm-hero");
        std::vector<const dorm::ChoiceRow*> matches;
        for (const auto& row : rows) if (heroes.Matches(row.label)) matches.push_back(&row);
        if (matches.empty()) return NoMatch(ui, text);
        if (searching && matches.size() == 1 && expanded != matches.front()->hero) {
            expanded = matches.front()->hero;
            outfits = {};
        }
        const auto outfit = [&](const dorm::ChoiceRow& row, const dorm::Choice& option) {
            if (!option.item) return text.Text("dorm.default", "Default");
            if (option.item == UINT32_MAX) return text.Text("dorm.normal", "Normal outfit");
            return Distinguish(text, row.options, option,
                [](const auto& entry) -> std::string_view { return entry.label; },
                [](const auto& entry) { return entry.item; });
        };
        Page(ui, text, matches, heroes.page, "dorm-heroes", [&](const auto* row) {
            const auto id = std::to_string(row->hero);
            const std::string_view args[]{id};
            const auto name = row->label.empty() ? text.Format("character.id", "Hero {0}", args)
                : Distinguish(text, rows, *row, [](const auto& entry) -> std::string_view { return entry.label; },
                    [](const auto& entry) { return entry.hero; });
            const auto at = std::find_if(row->options.begin(), row->options.end(),
                [&](const auto& entry) { return entry.item == row->selected; });
            const auto current = at == row->options.end() ? text.Text("dorm.unavailable", "Outfit unavailable")
                : outfit(*row, *at);
            const std::string_view title[]{name, current};
            const auto label = text.Format("dorm.current", "{0} · {1}", title)
                + (expanded == row->hero ? "  -" : "  +") + "###dorm-hero-" + id;
            if (Choose(ui, label, expanded == row->hero)) {
                expanded = expanded == row->hero ? 0 : row->hero;
                outfits = {};
                if (at != row->options.end())
                    outfits.page = static_cast<std::size_t>(at - row->options.begin()) / pageSize;
            }
            if (expanded != row->hero) return;
            if (row->options.size() > pageSize || outfits.query[0])
                outfits.Search(ui, text, text.Text("dorm.look", "Find an outfit"), "##dorm-outfit");
            std::vector<const dorm::Choice*> choices;
            for (const auto& entry : row->options)
                if (!outfits.query[0] || outfits.Matches(outfit(*row, entry))) choices.push_back(&entry);
            if (choices.empty()) NoMatch(ui, text);
            Page(ui, text, choices, outfits.page, "dorm-options", [&](const auto* entry) {
                const auto button = outfit(*row, *entry) + "##dorm-" + id + '-' + std::to_string(entry->item);
                if (Choose(ui, button, row->selected == entry->item)) dorm::Select(row->hero, entry->item);
            });
            ui->separator(ui->user);
        });
    }
};

}  // namespace cabbird::plugins::appearance_ui
