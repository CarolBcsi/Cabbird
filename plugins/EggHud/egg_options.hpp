// SPDX-License-Identifier: AGPL-3.0-only
#pragma once

#include "cabbird/plugin_support/responsive_list.hpp"
#include "cabbird/plugin_support/world_hud.hpp"
#include <atomic>
#include <bit>
#include <cstdint>
#include <map>
#include <set>

namespace egg_hud {
struct Choices {
    std::map<int, std::string> species, additional;
    bool operator==(const Choices&) const = default;
};

class Options {
    using Json = cabbird::plugins::Json;
    using Localizer = cabbird::sdk::Localizer;
    struct Label { const char* key; const char* english; };
    static constexpr Label names[]{
        {"egg.bloom", "Bloom Egg"}, {"egg.blaze", "Blaze Egg"}, {"egg.sapphire", "Sapphire Egg"},
        {"egg.snow", "Snow Egg"}, {"egg.wind", "Windwing Egg"}, {"egg.thunder", "Thunder Egg"},
    };
    static constexpr Label filters[]{
        {"filter.bloom", "Bloom · Fox Cub"}, {"filter.blaze", "Blaze · Fire Whelp"},
        {"filter.sapphire", "Sapphire · Whelp"}, {"filter.snow", "Snow · Snowball"},
        {"filter.wind", "Windwing · Hippogriff"}, {"filter.thunder", "Thunder · Mantis"},
    };
    static constexpr Label elements[]{
        {"element.fire", "Fire"}, {"element.water", "Water"}, {"element.ice", "Ice"},
        {"element.wind", "Wind"}, {"element.wood", "Wood"}, {"element.earth", "Earth"},
        {"element.thunder", "Thunder"}, {"element.light", "Light"}, {"element.dark", "Dark"},
    };
    static constexpr Label regions[]{
        {"region.enzan", "Ordinary Enzan Egg"}, {"region.enzan_rare", "Rare Enzan Egg"},
        {"region.fertile", "Ordinary Fertile Egg"}, {"region.fertile_rare", "Rare Fertile Egg"},
    };
    static constexpr int rareRegion = 1 << 1;

    // Text is fixed during Load. Only the Render thread updates the measured widths.
    struct Control {
        std::string text;
        float scale{-1}, width{};
        operator std::string_view() const noexcept { return text; }
    };
    struct Group { std::string title; Control all, clear; };
    Control search_, resetSearch_, noMatches_;
    std::array<char, 96> speciesSearch_{}; // Render only, narrows the list without changing the selected eggs.
    Control range_, font_, icons_, iconsShort_, names_, namesShort_, debug_, debugShort_;
    Control advanced_, advancedShort_, lock_, lockShort_, nextEgg_, all_, clear_, high_;
    Group specialGroup_, elementGroup_, regionGroup_, speciesGroup_, additionalGroup_;
    std::array<std::string, std::size(names)> eggNames_;
    std::array<std::string, std::size(elements)> elementNames_;
    std::array<std::string, std::size(regions)> regionNames_;
    std::array<Control, std::size(filters)> specialButtons_;
    std::array<Control, std::size(elements)> elementButtons_;
    std::array<Control, 2> regionButtons_;

    // The SDK exposes the outer width. Estimate margins and control sizes from the UI font.
    struct Layout {
        const CabbirdUiServiceV1& ui;
        float width{430}, scale{}, room{}, gap{};
        bool buttons{};

        explicit Layout(const CabbirdUiServiceV1& service) : ui(service) {
            float height{}, tw{}, th{};
            if (ui.get_window_size) ui.get_window_size(ui.user, &width, &height);
            ui.overlay_measure_text(ui.user, cabbird::sdk::StringView("M"), 0, &tw, &th);
            scale = th / 13.f;
            room = width - 24.f - std::ceil(10.f * scale);
            gap = std::round(8.f * scale / 3.f);
            buttons = ui.struct_size >= offsetof(CabbirdUiServiceV1, button_selected) + sizeof(ui.button_selected)
                && ui.button_selected;
        }
        float Measure(std::string_view label) const {
            float tw{}, th{};
            ui.overlay_measure_text(ui.user, cabbird::sdk::StringView(label.substr(0, label.find("##"))), 0, &tw, &th);
            return std::ceil(tw);
        }
        float Measure(Control& label) const {
            if (label.scale != scale) {
                label.width = Measure(label.text);
                label.scale = scale;
            }
            return label.width;
        }
        float ToggleWidth(Control& label) const { return Measure(label) + std::ceil(48.f * scale); }
        float ButtonWidth(auto& label) const { return Measure(label) + std::ceil(20.f * scale); }
    };

public:
    static constexpr int allRare = (1 << std::size(filters)) - 1;
    static constexpr int allElement = (1 << std::size(elements)) - 1;
    static constexpr int allRegion = 3;
    static constexpr float maxRange = 50000.f;
    // Species bits follow the item IDs, with the unused 551125 slot excluded.
    static constexpr std::uint64_t allSpecies = ((1ULL << 37) - 1) & ~(1ULL << 25);

    struct Settings {
        int advanced{}, lock{};
        int rare{allRare}, element{allElement}, region{allRegion};
        std::uint64_t species{allSpecies};
        // New egg types are keyed by the verified spawner, never by a scan index.
        // An all-selection includes future types, a cleared selection does not.
        bool otherAll{true};
        std::set<int> otherExceptions;
        bool AllKnown() const {
            return rare == allRare && element == allElement && region == allRegion && species == allSpecies;
        }
        bool Selected(int id) const { return otherAll != otherExceptions.contains(id); }
        bool operator==(const Settings&) const = default;
    };

    std::string_view Name(int index) const { return eggNames_[index]; }
    std::string_view ElementName(int index) const { return elementNames_[index]; }
    std::string_view RegionName(int index) const { return regionNames_[index]; }

    void PrepareLabels(const Localizer& text) {
        using cabbird::plugins::Format;
        range_ = {text.Text("range.label", "Range (m)")};
        font_ = {text.Text("font.label", "Label size (%)")};
        icons_ = {text.Text("icons.label", "Show portraits and egg icons")};
        iconsShort_ = {text.Text("icons.short", "Icons")};
        names_ = {text.Text("names.label", "Show egg names")};
        namesShort_ = {text.Text("names.short", "Names")};
        debug_ = {text.Text("debug.label", "Log scan results")};
        debugShort_ = {text.Text("debug.short", "Log")};
        advanced_ = {text.Text("settings.advanced", "Advanced filters")};
        advancedShort_ = {text.Text("settings.advanced_short", "Filter")};
        lock_ = {text.Text("settings.lock", "Lock onto one egg")};
        lockShort_ = {text.Text("settings.lock_short", "Lock")};
        nextEgg_ = {text.Text("action.next", "Next egg")};
        all_ = {text.Text("action.all", "Select all")};
        clear_ = {text.Text("action.clear", "Clear")};
        high_ = {text.Text("action.rare", "High rarity")};
        search_ = {text.Text("filter.search", "Egg or species")};
        resetSearch_ = {text.Text("filter.reset", "Clear search")};
        noMatches_ = {text.Text("filter.none", "No matching names on this map")};
        const auto all = text.Text("action.group", "Select group");
        const auto none = text.Text("action.clear_group", "Clear group");
        specialGroup_ = {text.Text("filter.rare", "Special eggs"), {all + "##rare"}, {none + "##rare"}};
        elementGroup_ = {text.Text("filter.common", "Common eggs"), {all + "##element"}, {none + "##element"}};
        regionGroup_ = {text.Text("filter.region", "Regional eggs"), {all + "##region"}, {none + "##region"}};
        speciesGroup_ = {text.Text("filter.species", "Species eggs"),
                         {text.Text("action.species_all", "Select all species") + "##species"},
                         {text.Text("action.species_none", "Clear all species") + "##species"}};
        additionalGroup_ = {text.Text("filter.additional", "Other eggs on this map"),
                            {all + "##additional"}, {none + "##additional"}};
        for (std::size_t i{}; i < std::size(names); ++i) {
            eggNames_[i] = text.Text(names[i].key, names[i].english);
            specialButtons_[i] = {text.Text(filters[i].key, filters[i].english)};
        }
        for (std::size_t i{}; i < std::size(elements); ++i) {
            elementButtons_[i] = {text.Text(elements[i].key, elements[i].english)};
            elementNames_[i] = Format(text, "egg.element", "Common Egg · {0}", {elementButtons_[i].text});
        }
        for (std::size_t i{}; i < std::size(regions); ++i)
            regionNames_[i] = text.Text(regions[i].key, regions[i].english);
        regionButtons_[0] = {text.Text("region.normal", "Normal")};
        regionButtons_[1] = {text.Text("region.rare", "Rare")};
    }
    static std::string SpeciesName(const Localizer& text, std::string_view name) {
        // Inventory names already include these in-game suffixes. Some spawners supply just a species.
        if (name.empty() || name.ends_with("\u86cb") || name.ends_with("\u30bf\u30de\u30b4") ||
            name.ends_with("\u5375") || name.ends_with(" Egg")) return std::string(name);
        return cabbird::plugins::Format(text, "egg.species", "{0} Egg", {name});
    }

    static void ExtendSchema(Json& schema) {
        auto& fields = schema["properties"];
        for (const auto key : {"advanced", "lock_nearest", "special_only"})
            fields[key] = cabbird::plugins::ToggleSchema();
        const auto mask = [](std::uint64_t maximum) {
            return Json{{"type", "integer"}, {"minimum", 0}, {"maximum", maximum}};
        };
        fields["egg_mask"] = mask(127);
        fields["egg_mask_v2"] = mask(511);
        fields["rare_mask"] = mask(allRare);
        fields["element_mask"] = mask(allElement);
        fields["region_mask"] = mask(7);
        fields["region_mask_v2"] = mask(15);
        fields["species_mask"] = mask(allSpecies);
        fields["other_all"] = cabbird::plugins::ToggleSchema();
        fields["other_spawners"] = Json{{"type", "array"}, {"uniqueItems", true}, {"items",
            {{"type", "integer"}, {"minimum", 1}, {"maximum", std::numeric_limits<int>::max()}}}};
        fields["species_search"] = Json{{"type", "string"}, {"maxLength", 95}};
    }
    void LoadSettings(const Json& value) {
        using cabbird::plugins::Toggle;
        const auto query = value.value("species_search", std::string{});
        speciesSearch_.fill(0);
        if (query.size() < speciesSearch_.size()) std::copy(query.begin(), query.end(), speciesSearch_.begin());
        // Packed selections used bit 6 for every non-special egg before the two groups split out.
        const int legacy = value.value("egg_mask", 127);
        const int mask = value.value("egg_mask_v2", legacy & 64 ? legacy | 384 : legacy);
        // Either region can contribute each of the two shared selections.
        int region = value.value("region_mask", mask & 64 ? allRegion : 0);
        if (const auto it = value.find("region_mask_v2"); it != value.end()) {
            region = it->get<int>();
            region |= region >> 2;
        }
        Settings settings{value.value("advanced", 0), value.value("lock_nearest", 0),
                          value.value("rare_mask", mask & allRare),
                          value.value("element_mask", mask & (1 << 7) ? allElement : 0),
                          region & allRegion,
                          value.value("species_mask", mask & (1 << 8) ? allSpecies : std::uint64_t{})};
        if (value.value("special_only", 0) == 1) {
            settings.element = 0;
            settings.region &= rareRegion;
            settings.species = 0;
        }
        // Older partial masks excluded unrecognized eggs. Preserve that behavior.
        settings.otherAll = value.value("other_all", static_cast<int>(settings.AllKnown())) == 1;
        if (const auto it = value.find("other_spawners"); it != value.end())
            settings.otherExceptions = it->get<std::set<int>>();
        if (Toggle(settings.advanced) && Toggle(settings.lock) &&
            !(settings.rare & ~allRare) && !(settings.element & ~allElement) &&
            !(settings.region & ~allRegion) && !(settings.species & ~allSpecies))
            settings_.store(std::make_shared<const Settings>(std::move(settings)));
    }
    void SaveSettings(Json& value) const {
        const auto settings = Snapshot();
        value["advanced"] = settings.advanced;
        value["lock_nearest"] = settings.lock;
        value.erase("special_only");
        value.erase("egg_mask");
        value.erase("egg_mask_v2");
        value.erase("region_mask_v2");
        value["rare_mask"] = settings.rare;
        value["element_mask"] = settings.element;
        value["region_mask"] = settings.region;
        value["species_mask"] = settings.species;
        value["other_all"] = static_cast<int>(settings.otherAll);
        value["other_spawners"] = settings.otherExceptions;
        value["species_search"] = speciesSearch_.data();
    }

    Settings Snapshot() const { return *settings_.load(); }
    bool TakeNext() noexcept { return next_.exchange(false); }

    bool DrawControls(const CabbirdUiServiceV1& ui, const Localizer&, bool hasIcons, float& range, float& font,
                      int& icons, int& showNames, int& debug, bool canAdvance, const Choices& choices, float footerHeight) {
        using cabbird::sdk::StringView;
        const Layout layout(ui);
        const auto slider = [&](Control& label, std::string_view id, float& value, float low, float high) {
            // Sliders consume 65% of the body. Move long labels onto their own line.
            const bool separate = ui.text_wrapped && ui.set_next_item_width &&
                layout.Measure(label) + std::ceil(18.f * layout.scale) > (layout.width - 24.f) * 0.35f;
            if (separate) {
                ui.text_wrapped(ui.user, StringView(label));
                ui.set_next_item_width(ui.user, -1.f);
            }
            return ui.slider_float(ui.user, separate ? StringView(id) : StringView(label), &value, low, high) != 0;
        };
        bool changed = slider(range_, "##egg-range", range, 50.f, maxRange);
        changed |= slider(font_, "##egg-font", font, 75.f, 220.f);
        const auto fits = [&](Control& icon, Control& name) {
            return layout.ToggleWidth(name) + (hasIcons ? layout.ToggleWidth(icon) + 8 * layout.scale : 0) <= layout.room;
        };
        const bool full = fits(icons_, names_);
        auto& icon = full ? icons_ : iconsShort_;
        auto& name = full ? names_ : namesShort_;
        const bool pair = hasIcons && ui.same_line;
        const bool inlinePair = pair && (full || fits(icon, name));
        if (pair && !inlinePair && layout.buttons) {
            const float half = std::floor((layout.room - layout.gap) / 2);
            if (ui.button_selected(ui.user, StringView(icon), half, 0, icons, 1)) { icons ^= 1; changed = true; }
            ui.same_line(ui.user, 0, layout.gap);
            if (ui.button_selected(ui.user, StringView(name), half, 0, showNames, 1)) { showNames ^= 1; changed = true; }
        } else {
            if (hasIcons) changed |= ui.checkbox(ui.user, StringView(icon), &icons) != 0;
            if (inlinePair) ui.same_line(ui.user, 0, -1);
            changed |= ui.checkbox(ui.user, StringView(name), &showNames) != 0;
        }
        const auto fit = [&](Control& label, Control& compact) -> Control& {
            return layout.ToggleWidth(label) > layout.room ? compact : label;
        };
        changed |= ui.checkbox(ui.user, StringView(fit(debug_, debugShort_)), &debug) != 0;
        const auto before = Snapshot();
        auto settings = before;
        if (ui.separator) ui.separator(ui.user);
        ui.checkbox(ui.user, StringView(fit(advanced_, advancedShort_)), &settings.advanced);
        if (settings.advanced) {
            auto& lock = fit(lock_, lockShort_);
            ui.checkbox(ui.user, StringView(lock), &settings.lock);
            if (settings.lock && (ui.button_enabled || (canAdvance && ui.button))) {
                if (ui.same_line && layout.ToggleWidth(lock) + 8 * layout.scale + layout.ButtonWidth(nextEgg_) <= layout.room)
                    ui.same_line(ui.user, 0, -1);
                if (ui.button_enabled ? ui.button_enabled(ui.user, StringView(nextEgg_), 0, 0, canAdvance)
                                      : ui.button(ui.user, StringView(nextEgg_), 0, 0)) next_.store(true);
            }
            changed |= DrawGroups(layout, choices, settings, footerHeight);
        }
        if (settings == before) return changed;
        settings_.store(std::make_shared<const Settings>(std::move(settings)));
        return true;
    }

private:
    bool DrawGroups(const Layout& layout, const Choices& choices, Settings& settings, float footerHeight) {
        using cabbird::sdk::StringView;
        const auto& ui = layout.ui;
        float used{}, room = layout.room;
        const auto fits = [&](float occupied, float button) {
            return occupied > 0 && ui.same_line && occupied + layout.gap + button <= room;
        };
        const auto item = [&](auto& label, int selected = -1) {
            if (selected >= 0 && !layout.buttons) return ui.checkbox(ui.user, StringView(label), &selected);
            const float button = layout.ButtonWidth(label);
            if (fits(used, button)) {
                ui.same_line(ui.user, 0, layout.gap);
                used += layout.gap;
            } else used = 0;
            used += button;
            const float size = button > room ? -1.f : 0.f;
            if (selected < 0) return ui.button(ui.user, StringView(label), size, 0);
            return ui.button_selected(ui.user, StringView(label), size, 0, selected, 1);
        };
        if (ui.button) {
            if (item(all_)) settings = {settings.advanced, settings.lock};
            if (item(clear_)) settings = {settings.advanced, settings.lock, 0, 0, 0, 0, false};
            if (item(high_)) settings = {settings.advanced, settings.lock, allRare, 0, rareRegion, 0, false};
        }
        const auto group = [&](Group& labels, auto& mask, auto full, auto visible) {
            if (ui.text_wrapped) ui.text_wrapped(ui.user, StringView(labels.title));
            else if (ui.text) ui.text(ui.user, StringView(labels.title));
            used = 0;
            // Select all includes species not present on this map.
            const bool checked = visible ? (mask & visible) == visible : mask == full;
            if (ui.button ? item(checked ? labels.clear : labels.all) : item(labels.all, checked))
                mask = checked ? 0 : full;
        };
        const auto fixed = [&](Group& labels, auto& buttons, int& mask, int full) {
            group(labels, mask, full, full);
            int bit = 1;
            for (auto& label : buttons) {
                if (item(label, (mask & bit) != 0)) mask ^= bit;
                bit <<= 1;
            }
        };
        fixed(specialGroup_, specialButtons_, settings.rare, allRare);
        fixed(elementGroup_, elementButtons_, settings.element, allElement);
        fixed(regionGroup_, regionButtons_, settings.region, allRegion);
        std::uint64_t visible{};
        for (const auto& entry : choices.species) visible |= 1ULL << entry.first;
        group(speciesGroup_, settings.species, allSpecies, visible);
        bool changed{};
        if (ui.input_text && (!choices.species.empty() || !choices.additional.empty() || speciesSearch_[0])) {
            if (ui.set_next_item_width)
                ui.set_next_item_width(ui.user, std::max(60.f, room - layout.Measure(search_) - 22.f * layout.scale));
            changed = ui.input_text(ui.user, StringView(search_), speciesSearch_.data(), speciesSearch_.size(), 0) != 0;
            if (speciesSearch_[0] && ui.button && ui.button(ui.user, StringView(resetSearch_), 0, 0)) {
                speciesSearch_[0] = 0;
                changed = true;
            }
        }
        const auto matches = [&](const std::string& label) {
            if (!speciesSearch_[0]) return true;
            const auto name = std::string_view(label).substr(0, label.find("##"));
            return ui.filter_match ? ui.filter_match(ui.user, StringView(speciesSearch_.data()), StringView(name)) != 0
                                   : name.find(speciesSearch_.data()) != name.npos;
        };
        std::uint64_t listed{};
        for (const auto& [index, label] : choices.species)
            if (matches(label)) listed |= 1ULL << index;
        const auto additional = std::count_if(choices.additional.begin(), choices.additional.end(),
            [&](const auto& entry) { return matches(entry.second); });
        const auto count = std::popcount(listed) + additional;
        if (!count && speciesSearch_[0] && ui.text_wrapped) ui.text_wrapped(ui.user, StringView(noMatches_));
        // A wide panel can fit dozens of species on a few lines. Keep the
        // result count next to those buttons instead of at the window bottom.
        bool child = count > 10 && ui.begin_child && ui.end_child;
        if (child && layout.buttons && !additional) {
            constexpr int inlineRows = 6;
            int rows{};
            float occupied{};
            for (const auto& [index, label] : choices.species) {
                if (!(listed & (1ULL << index))) continue;
                const auto width = layout.ButtonWidth(label);
                if (fits(occupied, width)) occupied += layout.gap + width;
                else {
                    if (++rows > inlineRows) break;
                    occupied = width;
                }
            }
            child = rows > inlineRows;
        }
        const bool draw = !child || cabbird::plugins::BeginResponsiveList(&ui, "egg-species", 0, footerHeight);
        struct End { const CabbirdUiServiceV1* ui; ~End() { if (ui) ui->end_child(ui->user); } } end{child ? &ui : nullptr};
        if (!draw) return changed;
        used = 0;
        if (child) room -= 28.f * layout.scale;
        for (const auto& [index, label] : choices.species) {
            const auto bit = 1ULL << index;
            if (!(listed & bit)) continue;
            if (item(label, (settings.species & bit) != 0)) settings.species ^= bit;
        }
        if (additional) {
            if (ui.text_wrapped) ui.text_wrapped(ui.user, StringView(additionalGroup_.title));
            else if (ui.text) ui.text(ui.user, StringView(additionalGroup_.title));
            used = 0;
            const bool checked = std::all_of(choices.additional.begin(), choices.additional.end(),
                [&](const auto& entry) { return settings.Selected(entry.first); });
            if (ui.button ? item(checked ? additionalGroup_.clear : additionalGroup_.all)
                          : item(additionalGroup_.all, checked)) {
                settings.otherAll = !checked;
                settings.otherExceptions.clear();
            }
            for (const auto& [id, label] : choices.additional) {
                if (!matches(label)) continue;
                if (item(label, settings.Selected(id)) && !settings.otherExceptions.erase(id))
                    settings.otherExceptions.insert(id);
            }
        }
        return changed;
    }

    std::atomic<std::shared_ptr<const Settings>> settings_{std::make_shared<const Settings>()};
    std::atomic_bool next_{};
};
} // namespace egg_hud
