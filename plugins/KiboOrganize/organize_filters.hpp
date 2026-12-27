#pragma once

#include "cabbird/plugin_support/spatial.hpp"

#include <algorithm>
#include <array>
#include <cstdint>
#include <map>
#include <span>
#include <string>
#include <string_view>
#include <vector>

namespace kiboorganize {
using cabbird::plugins::Json;

constexpr int Unknown = -1;
// The first seven selectors keep the original settings keys and skip values.
enum class Field {
    Home, Element, Species, Race, LevelBand, Stage, Labor,
    Form, StarColor, Feature, Skin, Family, Tier, Evolves, Catchable, Mount, Speed,
    Score, Rating, Health, Attack, Defense, Critical, Break, Overlimit, Fed,
    TalentCount, LaborCount, GeneCount, Favor, SoulStage, SoulNode, Locked, Protected,
    Hero, Roulette, Display, Work, Paused, Hungry, CatchItem, CatchLevel, Mutates, Battle, FreeWork, Satiety, State,
    AltVariant, HomeSize, Recommended,
    // Multi-valued selectors start here.
    Mark, Talent, TalentGroup, TalentLevel, TalentLabor, Gene, GeneQuality, GeneType, Innate, Skill,
    RaceTag, BattleTag, DuelTag, GeneElement, GeneLevel, SkillLevel, FlashGene,
    Count
};
inline constexpr auto fieldNames = std::to_array<const char*>({
    "src", "el", "pet", "race", "lv", "stage", "labor",
    "form", "starColor", "feature", "skin", "family", "tier", "evolves", "catchable", "mount", "speed",
    "score", "rating", "health", "attack", "defense", "critical", "break", "overlimit", "fed",
    "talentCount", "laborCount", "geneCount", "favor", "soulStage", "soulNode", "locked", "protected",
    "hero", "roulette", "display", "work", "paused", "hungry", "catchItem", "catchLevel", "mutates", "battle",
    "freeWork", "satiety", "state", "altVariant", "homeSize", "recommended",
    "mark", "talent", "talentGroup", "talentLevel", "talentLabor",
    "gene", "geneQuality", "geneType", "innate", "skill", "raceTag", "battleTag", "duelTag", "geneElement",
    "geneLevel", "skillLevel", "flashGene"
});
constexpr int Id(Field f) { return static_cast<int>(f); }
static_assert(fieldNames.size() == Id(Field::Count));
constexpr const char* Key(Field f) { return fieldNames[Id(f)]; }
constexpr bool Multiple(Field f) {
    return f == Field::Labor || f == Field::Element || (f >= Field::Mark && f < Field::FlashGene);
}

// JP pet_learningenum.attributeEnum, in the order of the individual filters.
inline constexpr std::array<int, 6> aptitudeKeys{5, 1, 3, 7, 230, 229};
inline constexpr std::array<const char*, 9> grades{"F", "E", "D", "C", "B", "A", "S", "SS", "SSS"};

// Keep the columns from each source row together as well as their distinct
// values. A different talent at level III cannot make a level I talent match.
template <Field... Columns>
struct Records {
    static constexpr std::array columns{Columns...};
    using Row = std::array<int, sizeof...(Columns)>;
    std::vector<Row> rows;
};

struct Traits {
    std::array<int, Id(Field::Mark) - Id(Field::Form)> singles;
    std::array<std::vector<int>, Id(Field::Count) - Id(Field::Mark)> lists;
    Records<Field::Talent, Field::TalentGroup, Field::TalentLevel, Field::TalentLabor> talents;
    Records<Field::Gene, Field::GeneQuality, Field::GeneType, Field::GeneElement, Field::GeneLevel> genes;
    Records<Field::Skill, Field::SkillLevel> skills;
    Traits() { singles.fill(Unknown); }

    int& scalar(Field f) { return singles[Id(f) - Id(Field::Form)]; }
    std::vector<int>& list(Field f) { return lists[Id(f) - Id(Field::Mark)]; }
    // Null lists stay unknown. A reported empty list is explicitly represented by 0.
    std::span<const int> values(Field f) const {
        if (f < Field::Mark) return {&singles[Id(f) - Id(Field::Form)], 1};
        const auto& entries = lists[Id(f) - Id(Field::Mark)];
        return entries.empty() ? std::span<const int>{&Unknown, 1} : std::span<const int>{entries};
    }
    int value(Field f) const { return values(f).front(); }
    void add(Field f, int entry) {
        auto& v = list(f);
        if (std::ranges::find(v, entry) == v.end()) v.push_back(entry);
    }
    template<class Group>
    void record(Group& group, typename Group::Row row) {
        group.rows.push_back(row);
        for (std::size_t i{}; i < row.size(); ++i) add(Group::columns[i], row[i]);
    }
    // Protocal.Cs.PetSpecialType is authoritative. Neither a material nor
    // a missing special value can establish a form.
    void setForm(int type, int material) {
        if (type < 0 || type > 5) return;
        scalar(Field::Form) = type;
        if (type == 0) add(Field::Mark, 0);
        if (type == 1 || type == 3) add(Field::Mark, 1);
        if (type == 2 || type == 3 || type == 5) add(Field::Mark, 2);
        if (type == 4 || type == 5) {
            add(Field::Mark, 4);
            if (material >= 1001 && material <= 1015) scalar(Field::StarColor) = material;
        } else scalar(Field::StarColor) = 0;
    }
};

struct Filters {
    std::map<Field, std::vector<int>> selected;
    std::vector<int> matchAll;
    int minLabor{}, minLevel{}, maxLevel{}, minScore{}, maxScore{}, minSpeed{};
    int minGrade{}, dimensions{1};
    bool operator==(const Filters&) const = default;

    bool all(Field f) const { return std::ranges::find(matchAll, Id(f)) != matchAll.end(); }
    bool valid() const {
        return minLabor >= 0 && minLevel >= 0 && maxLevel >= 0 && minScore >= 0 && maxScore >= 0 &&
            minSpeed >= 0 && minGrade >= 0 && minGrade <= 9 && dimensions >= 1 && dimensions <= 6 &&
            std::ranges::all_of(matchAll, [](int f) {
                return f >= 0 && f < Id(Field::Count) && Multiple(static_cast<Field>(f));
            });
    }
    template<class Group>
    bool sameRow(const Group& group, Field key, int value, int skip) const {
        const auto& columns = Group::columns;
        const auto own = std::ranges::find(columns, key);
        if (own == columns.end() || group.rows.empty()) return true;
        return std::ranges::any_of(group.rows, [&](const auto& row) {
            if (row[own - columns.begin()] != value) return false;
            for (std::size_t i{}; i < columns.size(); ++i) {
                if (columns[i] == key || Id(columns[i]) == skip) continue;
                const auto other = selected.find(columns[i]);
                if (other == selected.end() || other->second.empty()) continue;
                if (std::ranges::find(other->second, row[i]) == other->second.end()) return false;
            }
            return true;
        });
    }
    bool related(const Traits& facts, Field key, int value, int skip) const {
        return sameRow(facts.talents, key, value, skip) && sameRow(facts.genes, key, value, skip) &&
               sameRow(facts.skills, key, value, skip);
    }
    bool matches(const Traits& facts, int skip) const {
        for (const auto& [field, wanted] : selected) {
            if (Id(field) == skip || wanted.empty()) continue;
            const auto actual = facts.values(field);
            const auto has = [&](int value) {
                return std::ranges::find(actual, value) != actual.end() && related(facts, field, value, skip);
            };
            if (all(field) ? !std::ranges::all_of(wanted, has) : !std::ranges::any_of(wanted, has)) return false;
        }
        if (minScore || maxScore) {
            const auto score = facts.value(Field::Score);
            if (score < minScore || (maxScore && score > maxScore)) return false;
        }
        if (minSpeed && (facts.value(Field::Mount) != 1 || facts.value(Field::Speed) < minSpeed)) return false;
        if (minGrade) {
            int count{};
            for (int f = Id(Field::Health); f <= Id(Field::Overlimit); ++f)
                if (facts.value(static_cast<Field>(f)) >= minGrade) ++count;
            if (count < dimensions) return false;
        }
        return true;
    }
};

// Save by stable field name. New members are optional for existing users.
inline void to_json(Json& j, const Filters& f) {
    j = {{"matchAll", Json::array()}, {"minLabor", f.minLabor}, {"minLevel", f.minLevel},
         {"maxLevel", f.maxLevel}, {"minScore", f.minScore}, {"maxScore", f.maxScore},
         {"minSpeed", f.minSpeed}, {"minGrade", f.minGrade}, {"dimensions", f.dimensions}};
    for (const auto id : f.matchAll) j["matchAll"].push_back(fieldNames.at(id));
    for (const auto& [field, choice] : f.selected) if (!choice.empty()) j[Key(field)] = choice;
}
inline void from_json(const Json& j, Filters& f) {
    f.matchAll.clear();
    for (const auto& key : j.value("matchAll", std::vector<std::string>{})) {
        const auto found = std::ranges::find(fieldNames, key);
        f.matchAll.push_back(static_cast<int>(found - fieldNames.begin()));
    }
    f.minLabor = j.value("minLabor", 0);
    f.minLevel = j.value("minLevel", 0);
    f.maxLevel = j.value("maxLevel", 0);
    f.minScore = j.value("minScore", 0);
    f.maxScore = j.value("maxScore", 0);
    f.minSpeed = j.value("minSpeed", 0);
    f.minGrade = j.value("minGrade", 0);
    f.dimensions = j.value("dimensions", 1);
    f.selected.clear();
    for (int i = Id(Field::Form); i < Id(Field::Count); ++i) {
        const auto field = static_cast<Field>(i);
        const auto it = j.find(Key(field));
        if (it != j.end() && !it->empty()) f.selected[field] = it->get<std::vector<int>>();
    }
}
inline Json FilterSchema() {
    Json props = Json::object();
    for (int i = Id(Field::Form); i < Id(Field::Count); ++i)
        props[fieldNames[i]] = Json{{"type", "array"}, {"items", Json{{"type", "integer"}, {"minimum", Unknown}}}};
    Json multiple = Json::array();
    for (int i{}; i < Id(Field::Count); ++i)
        if (Multiple(static_cast<Field>(i))) multiple.push_back(fieldNames[i]);
    props["matchAll"] = Json{{"type", "array"}, {"items", Json{{"enum", std::move(multiple)}}}};
    for (const auto* key : {"minLabor", "minLevel", "maxLevel", "minSpeed", "minScore", "maxScore"})
        props[key] = Json{{"type", "integer"}, {"minimum", 0}, {"maximum", INT32_MAX}};
    props["minGrade"] = Json{{"type", "integer"}, {"minimum", 0}, {"maximum", 9}};
    props["dimensions"] = Json{{"type", "integer"}, {"minimum", 1}, {"maximum", 6}};
    return Json{{"type", "object"}, {"properties", std::move(props)}, {"additionalProperties", false}};
}

inline bool ContainsName(std::string_view value, std::string_view term) {
    const auto lower = [](unsigned char c) { return c >= 'A' && c <= 'Z' ? c + ('a' - 'A') : c; };
    return std::ranges::search(value, term, [&](char a, char b) { return lower(a) == lower(b); }).begin() != value.end();
}
inline bool MatchesName(std::string_view query, std::string_view name, std::string_view nickname, int species) {
    if (query.empty()) return true;
    const auto id = std::to_string(species);
    while (!query.empty()) {
        // The separators are input syntax, independent of the active UI locale.
        const auto comma = query.find(','), wide = query.find("\uFF0C"), list = query.find("\u3001");
        const auto cut = std::min({comma, wide, list});
        auto term = query.substr(0, cut);
        const auto start = term.find_first_not_of(" \t");
        if (start != term.npos) {
            term = term.substr(start, term.find_last_not_of(" \t") - start + 1);
            if (ContainsName(name, term) || ContainsName(nickname, term) || id.find(term) != id.npos) return true;
            // Player search alias for the four JP pet rows named 小浮蝶, 浮蝶, 幻蝶 and 森彩灵蝶.
            if (term == "\u8774\u8776" && (species == 500043 || species == 500044 ||
                                           species == 500045 || species == 500185)) return true;
        }
        if (cut == query.npos) break;
        query.remove_prefix(cut + (cut == comma ? 1 : 3));
    }
    return false;
}
} // namespace kiboorganize
