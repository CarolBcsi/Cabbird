#pragma once

#include "atlas_data.hpp"

#include <nlohmann/json.hpp>

#include <array>
#include <deque>
#include <map>
#include <memory>
#include <set>
#include <utility>

namespace kibo::atlas {

namespace detail {

using Json = nlohmann::json;
using Words = std::map<int, std::string>;
enum Dictionary : unsigned { Species, Places, Races, Jobs, Skills, DictionaryCount };

inline Dictionary DictionaryFor(Field field) {
    if (field == Habitat) return Places;
    if (field == Race) return Races;
    if (field == Work) return Jobs;
    return Skills;
}

// Only immutable snapshots are shared by the request thread and the catalog
// worker. The deque owns each string_view in rows. Never copy it separately.
struct Region {
    std::vector<Pet> rows;
    std::deque<std::string> storage;
    std::array<Words, DictionaryCount> labels;

    Region() = default;
    Region(const Region&) = delete;
    Region& operator=(const Region&) = delete;

    std::string_view Keep(std::string s) {
        if (s.empty()) return {};
        return storage.emplace_back(std::move(s));
    }
};

struct Article {
    std::string name, path;
};
using Articles = std::map<int, Article>;

inline bool Label(std::string_view value) {
    if (value.empty() || value.size() > 160 || value == "0") return false;
    for (unsigned char c : value)
        if (c < 32 || c == 127 || c == '<' || c == '>') return false;
    return true;
}

inline bool ArticlePath(Source source, int id, std::string_view path) {
    if (source == GuideJP || source == GuideEN) {
        // Unlisted IDs can have an English name but no linked article.
        return path.empty() || (path.size() < 130 && path.starts_with(std::to_string(id) + "-") &&
            path.back() != '-' && path.find_first_not_of("abcdefghijklmnopqrstuvwxyz0123456789-") == path.npos);
    }
    if (source == Bwiki)
        return Label(path) && path.find_first_of("/\\#?:%\"&.") == path.npos;
    return path == "k";
}

inline int Number(const Json& value, int limit = 999999999) {
    if (!value.is_number_integer() || value < 0 || value > limit) return -1;
    return value.get<int>();
}

inline bool Numeric(std::string_view text, std::size_t maxLength) {
    return !text.empty() && text.size() <= maxLength &&
        text.find_first_not_of("0123456789") == text.npos;
}

inline bool Codex(std::string_view text) {
    if (text.empty()) return true;
    if (text.back() >= 'A' && text.back() <= 'Z') text.remove_suffix(1);
    return Numeric(text, 8);
}

inline std::string_view Word(const Region* region, Dictionary kind, int id) {
    if (!region) return {};
    const auto& labels = region->labels[kind];
    const auto pos = labels.find(id);
    return pos == labels.end() ? std::string_view{} : pos->second;
}

inline std::string_view String(const Json& v) {
    return v.get_ref<const std::string&>();
}

inline bool Valid(const Region& region) {
    if (region.rows.size() < 200 || region.rows.size() > 4096) return false;
    int last{}, listed{};
    for (const auto& pet : region.rows) {
        if (pet.id <= last || pet.previous < 0 || pet.next < 0 || pet.level < 0 ||
            pet.first < 0 || pet.second < -1 || pet.stage < 0 || pet.rarity < 0 ||
            !Codex(pet.number) || (pet.listed && pet.number.empty()) ||
            !Label(Word(&region, Species, pet.id))) return false;
        last = pet.id;
        listed += pet.listed;
        for (const auto ids : pet.fields)
            if (ids.size() > 512 || !EachId(ids, [](int) {})) return false;
        if (pet.previous) {
            const auto* previous = ById(region.rows, pet.previous);
            if (!previous || previous->next != pet.id) return false;
        }
        const auto* step = &pet;
        for (int depth = 0; step->next; ++depth) {
            const auto* next = ById(region.rows, step->next);
            if (!next || next->previous != step->id || depth >= 15) return false;
            step = next;
        }
    }
    return listed >= 200 && ById(region.rows, 500023);
}

inline bool CompleteTerms(const Region& region, bool global) {
    if (region.labels[Species].size() != region.rows.size() ||
        region.labels[Jobs].empty() || region.labels[Races].empty() ||
        region.labels[Places].empty() || (!global && region.labels[Skills].empty())) return false;
    for (const auto& pet : region.rows) {
        if (!pet.listed) continue;
        for (unsigned field = 0; field < FieldCount; ++field) {
            const auto kind = DictionaryFor(static_cast<Field>(field));
            if ((global && kind == Skills) || (!global && kind == Places)) continue;
            bool known = true;
            EachId(pet.fields[field], [&](int id) {
                if (!region.labels[kind].contains(id)) known = false;
            });
            if (!known) return false;
        }
    }
    return true;
}

// The same pet.json body is passed to both the label index and the atlas.
// Parse one additional bounded document at a time; only referenced IDs survive.
inline Json Table(std::string_view input, std::string_view expected) {
    if (input.empty() || input.size() > 4 * 1024 * 1024) return {};
    auto doc = Json::parse(input, nullptr, false);
    if (!doc.is_object() || String(doc.at("name")) != expected || !doc.at("rows").is_array() ||
        doc.at("rows").empty() || doc.at("rows").size() > 32768) return {};
    return doc;
}

inline std::string Text(const Json& labels, const Json& key) {
    const auto ref = String(key);
    if (!Numeric(ref, 20)) return {};
    const auto it = labels.find(ref);
    return it != labels.end() && it->is_string() && Label(String(*it)) ? it->get<std::string>() : std::string{};
}

inline bool Normalize(std::string_view text, Field field, std::string& result) {
    if (text.size() > 1024) return false;
    std::set<int> seen;
    while (!text.empty()) {
        const auto end = text.find_first_of(field == Habitat ? "|#" : "|");
        auto id = text.substr(0, end);
        if (field >= Trait) {
            // Slot#skill or slot#skill#level. The slot is never a skill ID.
            const auto pos = id.find('#');
            if (pos == id.npos || !Numeric(id.substr(0, pos), 8)) return false;
            id.remove_prefix(pos + 1);
            const auto level = id.find('#');
            if (level != id.npos && !Numeric(id.substr(level + 1), 8)) return false;
            id = id.substr(0, level);
        }
        int key{};
        if (!Numeric(id, 9) || std::from_chars(id.data(), id.data() + id.size(), key).ec != std::errc{} ||
            key <= 0) return false;
        if (seen.insert(key).second) Append(result, id, "|");
        if (end == text.npos) break;
        text.remove_prefix(end + 1);
        if (text.empty()) return false;
    }
    return true;
}

inline bool SpeciesRows(Region& out, const Json& doc, const char* locale) {
    const auto& labels = doc.at("texts").at(locale);
    if (!labels.is_object() || doc.at("rows").size() > 4096) return false;
    constexpr std::array fields{"iconographyMapPos", "race", "", "fPropertyskillList",
                                "signatureSkillList", "skillList", "breakSkillList"};
    for (const auto& row : doc.at("rows")) {
        Pet p{};
        p.id = Number(row.at("id"));
        const auto show = Number(row.at("iconographyshow"), 1);
        const auto code = Number(row.at("iconographyNum"), 99999999);
        if (p.id <= 0 || show < 0 || code < 0) return false;
        p.listed = show == 1;
        p.stage = Number(row.at("petStage"), 100);
        p.rarity = Number(row.at("petrare"), 100);
        if (code) p.number = out.Keep(std::to_string(code) + row.at("iconographyNumSuffix").get<std::string>());
        auto element = String(row.at("element"));
        const auto split = element.find('|');
        const auto first = element.substr(0, split);
        if (!Numeric(first, 3)) return false;
        std::from_chars(first.data(), first.data() + first.size(), p.first);
        p.second = -1;
        if (split != element.npos) {
            element.remove_prefix(split + 1);
            if (!Numeric(element, 3)) return false;
            std::from_chars(element.data(), element.data() + element.size(), p.second);
        }
        for (unsigned f = 0; f < FieldCount; ++f) {
            if (f == Work) continue;
            std::string ids;
            if (!Normalize(String(row.at(fields[f])), static_cast<Field>(f), ids)) return false;
            p.fields[f] = out.Keep(std::move(ids));
        }
        auto title = Text(labels, row.at("name"));
        if (title.empty() || !out.labels[Species].emplace(p.id, std::move(title)).second) return false;
        out.rows.push_back(p);
    }
    std::sort(out.rows.begin(), out.rows.end(), [](const auto& a, const auto& b) { return a.id < b.id; });
    return true;
}

inline bool Relations(Region& out, const Json& doc, bool rank) {
    std::map<int, Pet*> byId;
    for (auto& pet : out.rows) byId.emplace(pet.id, &pet);
    std::set<int> seen;
    for (const auto& row : doc.at("rows")) {
        const int id = Number(row.at(rank ? "petId" : "id"));
        if (id <= 0 || !seen.insert(id).second) return false;
        if (!byId.contains(id)) continue; // Older CN tables may omit a JP-only ID.
        auto& pet = *byId.at(id);
        if (rank) {
            pet.next = Number(row.at("nextPetId"));
            pet.level = Number(row.at("levelNeed"), 9999);
            if (pet.next) {
                if (!byId.contains(pet.next) || byId.at(pet.next)->previous) return false;
                byId.at(pet.next)->previous = id;
            }
        } else {
            std::string ids;
            if (!Normalize(String(row.at("laborType")), Work, ids)) return false;
            pet.fields[Work] = out.Keep(std::move(ids));
        }
    }
    return seen.size() >= 200;
}

inline bool Terms(Region& out, const Json& doc, const char* locale, Dictionary kind) {
    std::set<int> needed;
    for (const auto& pet : out.rows)
        for (unsigned i = 0; i < FieldCount; ++i)
            if (DictionaryFor(static_cast<Field>(i)) == kind)
                EachId(pet.fields[i], [&](int id) { needed.insert(id); });

    const auto& labels = doc.at("texts").at(locale);
    if (!labels.is_object()) return false;
    auto& target = out.labels[kind];
    for (const auto& row : doc.at("rows")) {
        const int id = Number(row.at(kind == Races ? "ID" : "id"));
        if (!needed.contains(id)) continue;
        auto name = Text(labels, row.at(kind == Races ? "raceType" : "name"));
        if (name.empty()) continue; // Unnamed habitat points retain their numeric IDs.
        if (!target.emplace(id, std::move(name)).second) return false;
    }
    // A syntactically valid error or truncated dictionary must not replace
    // a complete set. Unnamed placeholders exist among unlisted species.
    return !target.empty() && target.size() * 5 >= needed.size() * 4;
}

} // namespace detail

struct Pets {
    std::shared_ptr<const detail::Region> cn, jp, global;
    std::array<std::shared_ptr<const detail::Articles>, detail::SourceCount> articles{};
};

template<class FetchTable>
inline bool UpdatePets(Pets& pets, bool japanese, std::string_view body, FetchTable fetch) {
    using namespace detail;
    auto next = std::make_shared<Region>();
    const auto* locale = japanese ? "ja-JP" : "zh-CN";
    try {
        if (!SpeciesRows(*next, Table(body, "pet"), locale)) return false;
        if (!Relations(*next, Table(fetch("pet_rank"), "pet_rank"), true) ||
            !Relations(*next, Table(fetch("pet_home_talent"), "pet_home_talent"), false) ||
            !Valid(*next)) return false;
        constexpr std::pair<const char*, Dictionary> sources[]{
            {"pet_race", Races}, {"home_labor_type", Jobs}, {"world_borthpos", Places}, {"skill", Skills}};
        for (auto [table, dictionary] : sources)
            if (!Terms(*next, Table(fetch(table), table), locale, dictionary)) return false;
    } catch (const Json::exception&) { return false; }
    if (!CompleteTerms(*next, false)) return false;
    (japanese ? pets.jp : pets.cn) = std::move(next);
    return true;
}


namespace detail {

inline Source SourceId(std::string_view key) {
    constexpr std::array<std::string_view, SourceCount> keys{
        "bwiki", "zh-cn", "zh-tw", "ja", "en", "ennead", "ennead-en"};
    for (unsigned i = 0; i < keys.size(); ++i)
        if (keys[i] == key) return static_cast<Source>(i);
    return SourceCount;
}

inline std::string_view Between(std::string_view text, std::string_view prefix, std::string_view suffix) {
    auto first = text.find(prefix);
    if (first == text.npos) return {};
    first += prefix.size();
    const auto last = text.find(suffix, first);
    return last == text.npos ? std::string_view{} : text.substr(first, last - first);
}

inline std::string Decode(std::string_view text) {
    std::string out;
    out.reserve(text.size());
    while (!text.empty()) {
        if (text.starts_with("&quot;")) { out += '"'; text.remove_prefix(6); }
        else if (text.starts_with("&amp;")) { out += '&'; text.remove_prefix(5); }
        else if (text.starts_with("&#x27;")) { out+=char(39);text.remove_prefix(6); }
        else if (text.starts_with("&#39;")) { out += '\''; text.remove_prefix(5); }
        else { out += text.front(); text.remove_prefix(1); }
    }
    return out;
}

inline bool Insert(Articles& articles, Source source, int id, Article article) {
    return id > 0 && id <= 999999999 && articles.size() < 4096 && Label(article.name) &&
        ArticlePath(source, id, article.path) && articles.emplace(id, std::move(article)).second;
}

inline bool Cards(Articles& out, Source source, std::string_view page) {
    const bool bw = source == Bwiki;
    const auto prefix = bw ? std::string("<img alt=\"Tex icon pet ") :
        std::string("href=\"/").append(WikiLanguage(sourceLanguages[source])).append("k/");
    while (!page.empty()) {
        const auto start = page.find(prefix);
        if (start == page.npos) break;
        page.remove_prefix(start + prefix.size());
        auto end = page.find(bw ? "</div>" : "</a>");
        if (end == page.npos) return false;
        auto card = page.substr(0, end);
        page.remove_prefix(end);
        int id{};
        const auto [ptr, error] = std::from_chars(card.data(), card.data() + card.size(), id);
        if (error != std::errc{} ||
            !card.substr(static_cast<std::size_t>(ptr - card.data())).starts_with(bw ? ".png\"" : "/\"")) continue;
        const auto name = bw ? Between(card, "<span class=\"kibo-name\">", "</span>") :
                               Between(card, "<b>", "</b>");
        if (name.empty()) continue;
        // Read the link in the same card; BWIKI's duplicate species names
        // can map to distinct article names, e.g. 苗鸡（特殊）.
        const auto path = bw ? Between(card, "<a href=\"/ap/", "\"") : std::string_view("k");
        if (!Insert(out, source, id, {Decode(name), Decode(path)})) return false;
    }
    return true;
}

inline bool GuideTerms(Words& words, const Json& packed) {
    const auto& values = packed.at(1);
    if (!values.is_array() || values.empty() || values.size() > 4096) return false;
    for (const auto& entry : values) {
        const auto& data = entry.at(1);
        int id = Number(data.at("id").at(1));
        const auto name = String(data.at("name").at(1));
        if (id <= 0 || !Label(name) || !words.emplace(id, name).second) return false;
    }
    return true;
}

// International names and numeric fields come from the English list. Keep
// CN/JP-only data as reference by ID. Do not create a species by a name match.
inline bool GlobalRow(Region& out, int id, const Json& row, const std::string& name) {
    Pet pet{};
    if (const auto* ref = ById(snapshot, id)) pet = *ref;
    pet.id = id;
    pet.listed = row.at("inCodex").at(1).get<bool>();
    pet.rarity = Number(row.at("rarity").at(1), 100);
    const auto& number = row.at("codexLabel").at(1);
    pet.number = number.is_null() ? std::string_view{} : out.Keep(number.get<std::string>());
    const auto& elements = row.at("elements").at(1);
    if (!elements.is_array() || elements.empty() || elements.size() > 2) return false;
    pet.first = Number(elements.at(0).at(1), 999);
    pet.second = elements.size() == 2 ? Number(elements.at(1).at(1), 999) : -1;
    std::string race, workTypes, maps;
    for (const char* key : {"classId", "familyId"}) {
        const auto& value = row.at(key).at(1);
        if (!value.is_null()) Append(race, std::to_string(Number(value)), "|");
    }
    const auto& jobs = row.at("work").at(1);
    const auto& areas = row.at("maps").at(1);
    if (!jobs.is_array() || !areas.is_array() || jobs.size() > 64 || areas.size() > 64) return false;
    for (const auto& job : jobs)
        Append(workTypes, std::to_string(Number(job.at(1).at("workType").at(1))), "|");
    for (const auto& area : areas)
        Append(maps, std::to_string(Number(area.at(1))), "|");
    pet.fields[Race] = out.Keep(std::move(race));
    pet.fields[Work] = out.Keep(std::move(workTypes));
    pet.fields[Habitat] = out.Keep(std::move(maps));
    out.rows.push_back(pet);
    return out.labels[Species].emplace(id, name).second;
}

inline bool GuideCards(Articles& out, Region* global, std::string_view page) {
    const Source source = global ? GuideEN : GuideJP;
    const auto begin = page.find("{&quot;kibo&quot;:[1,");
    if (begin == page.npos) return false;
    const auto end = page.find('"', begin);
    if (end == page.npos) return false;
    const auto doc = Json::parse(Decode(page.substr(begin, end - begin)), nullptr, false);
    if (!doc.is_object() || doc.at("locale").at(1) != (global ? "en" : "ja")) return false;
    const auto& values = doc.at("kibo").at(1);
    if (!values.is_array() || values.size() > 4096) return false;
    if (global) {
        const auto& lookups = doc.at("lookups").at(1);
        if (!GuideTerms(global->labels[Races], lookups.at("races")) ||
            !GuideTerms(global->labels[Jobs], lookups.at("workTypes")) ||
            !GuideTerms(global->labels[Places], doc.at("maps"))) return false;
    }

    std::set<std::string_view> anchorSlugs;
    const std::string_view prefix = global ? "href=\"/kibo/" : "href=\"/ja/kibo/";
    for (;;) {
        const auto found = page.find(prefix);
        if (found == page.npos) break;
        page.remove_prefix(found + prefix.size());
        const auto close = page.find('"');
        if (close == page.npos || anchorSlugs.size() >= 4096) return false;
        anchorSlugs.insert(page.substr(0, close));
        page.remove_prefix(close);
    }
    for (const auto& item : values) {
        const auto& row = item.at(1);
        const int id = Number(row.at("id").at(1));
        auto name = row.at("name").at(1).get<std::string>();
        auto path = row.at("slug").at(1).get<std::string>();
        if (!anchorSlugs.contains(path)) path.clear();
        if (row.at("inCodex").at(1).get<bool>() && path.empty()) return false;
        if (global && !GlobalRow(*global, id, row, name)) return false;
        if (!Insert(out, source, id, {std::move(name), std::move(path)})) return false;
    }
    if (!global) return true;
    std::sort(global->rows.begin(), global->rows.end(), [](const auto& a, const auto& b) { return a.id < b.id; });
    return Valid(*global) && CompleteTerms(*global, true);
}

inline bool Complete(const Articles& values) {
    return values.size() >= 180 && values.size() <= 4096 && values.contains(500023);
}

inline const Region* Get(const Pets& pets, std::string_view region) {
    if (region == "jp") return pets.jp.get();
    if (region == "cn") return pets.cn.get();
    if (region == "global") return pets.global.get();
    return nullptr;
}

struct ArticleRef { std::string_view name, path; };

inline ArticleRef ArticleAt(const Pets& pets, Source source, int id) {
    if (auto& data = pets.articles[source]) {
        auto match = data->find(id);
        if (match != data->end()) return {match->second.name, match->second.path};
        return {};
    }
    if (const auto* link = ById(sourceLinks, id))
        return {link->titles[source], Path(*link, source)};
    return {};
}

} // namespace detail

inline bool UpdatePetLinks(Pets& pets, std::string_view key, std::string_view page) {
    using namespace detail;
    const auto source = SourceId(key);
    if (source == SourceCount || page.empty() || page.size() > 4 * 1024 * 1024) return false;
    // A partial HTTP body may still contain hundreds of complete cards.
    // Accept deletions only from a complete catalog, never a truncated prefix.
    const auto terminal = source == Bwiki || source >= GuideJP ? "</html>" : "</main>";
    if (page.find(terminal) == page.npos) return false;
    auto next = std::make_shared<Articles>();
    std::shared_ptr<Region> global;
    try {
        if (source == GuideEN || source == GuideJP) {
            if (source == GuideEN) global = std::make_shared<Region>();
            if (!GuideCards(*next, global.get(), page)) return false;
        } else if (!Cards(*next, source, page)) return false;
    } catch (const Json::exception&) { return false; }
    if (!Complete(*next)) return false;
    pets.articles[source] = std::move(next);
    if (global) pets.global = std::move(global);
    return true;
}

inline std::span<const Pet> All(const Pets& pets, std::string_view region) {
    if (const auto* data = detail::Get(pets, region)) return data->rows;
    return All(region);
}

inline const Pet* Find(const Pets& pets, int id, std::string_view region) {
    return detail::ById(All(pets, region), id);
}

inline std::string Title(const Pets& pets, const Pet& pet, std::string_view region, std::string_view language) {
    using namespace detail;
    if (language == "en-US" || language == "zh-TW") {
        const auto direct = ArticleAt(pets, language == "en-US" ? GuideEN : WikiTW, pet.id);
        if (!direct.name.empty()) return std::string(direct.name);
        if (language == "en-US") {
            auto alt = ArticleAt(pets, WikiEN, pet.id);
            if (!alt.name.empty()) return std::string(alt.name);
        }
    }
    const auto locale = language == "ja-JP" ? "jp" : "cn";
    if (auto value = Word(Get(pets, locale), Species, pet.id); !value.empty()) return std::string(value);
    if (auto value = Word(Get(pets, region), Species, pet.id); !value.empty()) return std::string(value);
    return std::string(GameName(pet.id, language));
}

inline Details Describe(const Pets& pets, const Pet& pet, std::string_view region, std::string_view language) {
    using namespace detail;
    auto result = Render(pet, language,
        [&](int id) {
            const auto* target = Find(pets, id, region);
            return target ? Title(pets, *target, region, language) : std::string{};
        },
        [&](int id) { return Find(pets, id, region); },
        [&](Field field, int key) -> std::string_view {
            const auto dictionary = DictionaryFor(field);
            const auto* terms = Get(pets, region);
            const auto* fallback = Lookup(field, key);
            // Global habitat IDs name maps. CN and JP use world_borthpos
            // points instead. Never join these different namespaces by ID.
            if (region == "global" && field == Habitat) return Word(terms, Places, key);
            if (language == "en-US" && (field == Race || field == Work)) {
                auto value = Word(pets.global.get(), dictionary, key);
                if (!value.empty()) return value;
                if (fallback && !fallback->en.empty()) return fallback->en;
            }
            const auto* local = language == "ja-JP" ? pets.jp.get() : pets.cn.get();
            if (auto word = Word(local, dictionary, key); !word.empty()) return word;
            if (fallback) return Localized(*fallback, language);
            return Word(terms, dictionary, key);
        },
        [&](Source source) { return Url(source, pet.id, ArticleAt(pets, source, pet.id).path); });
    if (region == "global" && !pets.global) {
        const auto* maps = ById(globalMaps, pet.id);
        result.habitats = maps ? maps->names : std::string_view{};
    }
    return result;
}

inline std::vector<Alias> Aliases(const Pets& pets, int id) {
    using namespace detail;
    std::vector<Alias> out;
    out.reserve(SourceCount + 2);
    for (bool japanese : {false, true}) {
        const auto region = japanese ? "jp" : "cn";
        if (!Find(pets, id, region)) continue;
        const auto language = japanese ? "ja-JP" : "zh-CN";
        const auto* source = Get(pets, region);
        const auto name = source ? Word(source, Species, id) : GameName(id, language);
        if (!name.empty()) out.push_back({japanese ? "TDPet JP" : "TDPet CN", language, std::string(name),
            std::string("https://github.com/X-Zero-L/AzurPromiliaData/blob/main/") +
            (japanese ? "JP" : "CN") + "/tables/pet.json"});
    }
    for (unsigned i = 0; i < SourceCount; ++i) {
        const auto source = static_cast<Source>(i);
        const auto entry = ArticleAt(pets, source, id);
        if (entry.name.empty()) continue;
        const auto site = source == Bwiki ? "BWIKI" : source >= GuideJP ? "Ennead" : "Azur Promilia Wiki";
        out.push_back({site, std::string(sourceLanguages[i]), std::string(entry.name),
                       Url(source, id, entry.path)});
    }
    return out;
}


namespace detail {

// A cache contains only short labels, IDs and validated relative article
// segments. Never save a remote document, credential, URL or executable text.
inline Json Pack(const Region& region) {
    auto packed = Json::array();
    auto rows = Json::array();
    for (const auto& p : region.rows) {
        auto item = Json::array({p.id, p.listed, p.stage, p.rarity, p.first, p.second,
            std::string(p.number), p.previous, p.next, p.level});
        for (auto ids : p.fields) item.emplace_back(std::string(ids));
        rows.emplace_back(std::move(item));
    }
    packed.emplace_back(std::move(rows));
    for (const auto& labels : region.labels) {
        auto table = Json::array();
        for (const auto& [id, text] : labels) table.push_back(Json::array({id, text}));
        packed.emplace_back(std::move(table));
    }
    return packed;
}

inline bool Unpack(Region& next, const Json& packed) {
    if (!packed.is_array() || packed.size() != DictionaryCount + 1) return false;
    const auto& rows = packed.at(0);
    if (!rows.is_array() || rows.size() > 4096) return false;
    for (const auto& row : rows) {
        if (!row.is_array() || row.size() != 10 + FieldCount) return false;
        Pet p{Number(row.at(0)), row.at(1).get<bool>(), Number(row.at(2), 100), Number(row.at(3), 100),
            Number(row.at(4), 999), -1, next.Keep(row.at(6).get<std::string>()), Number(row.at(7)),
            Number(row.at(8)), Number(row.at(9), 9999), {}};
        if (row.at(5) != -1) {
            p.second = Number(row.at(5), 999);
            if (p.second < 0) return false;
        }
        for (unsigned i = 0; i < FieldCount; ++i)
            p.fields[i] = next.Keep(row.at(i + 10).get<std::string>());
        next.rows.push_back(p);
    }
    for (unsigned i = 0; i < DictionaryCount; ++i) {
        const auto& table = packed.at(i + 1);
        if (!table.is_array() || table.size() > 16384) return false;
        for (const auto& pair : table) {
            if (!pair.is_array() || pair.size() != 2) return false;
            const int id = Number(pair.at(0));
            const auto value = String(pair.at(1));
            if (id <= 0 || !Label(value) || !next.labels[i].emplace(id, value).second) return false;
        }
    }
    return Valid(next);
}

} // namespace detail

inline nlohmann::json SavePets(const Pets& pets) {
    using namespace detail;
    Json out{{"version", 1}};
    if (pets.cn) out["cn"] = Pack(*pets.cn);
    if (pets.jp) out["jp"] = Pack(*pets.jp);
    if (pets.global) out["global"] = Pack(*pets.global);
    auto& articles = out["articles"] = Json::array();
    for (unsigned i = 0; i < SourceCount; ++i) {
        if (!pets.articles[i]) continue;
        auto rows = Json::array();
        for (const auto& [id, article] : *pets.articles[i])
            rows.push_back(Json::array({id, article.name, article.path}));
        articles.push_back(Json::array({i, std::move(rows)}));
    }
    return out;
}

inline bool ReadPets(Pets& pets, const nlohmann::json& data) {
    using namespace detail;
    Pets next;
    try {
        if (!data.is_object() || data.at("version") != 1) return false;
        for (std::string_view key : {"cn", "jp", "global"}) {
            const auto packed = data.find(key);
            if (packed == data.end()) continue;
            auto region = std::make_shared<Region>();
            if (!Unpack(*region, *packed) || !CompleteTerms(*region, key == "global")) return false;
            if (key == "cn") next.cn = std::move(region);
            else if (key == "jp") next.jp = std::move(region);
            else next.global = std::move(region);
        }
        const auto& sources = data.at("articles");
        if (!sources.is_array() || sources.size() > SourceCount) return false;
        for (const auto& source : sources) {
            if (!source.is_array() || source.size() != 2) return false;
            int i = Number(source.at(0), SourceCount - 1);
            if (i < 0 || next.articles[i]) return false;
            const auto& rows = source.at(1);
            if (!rows.is_array() || rows.size() > 4096) return false;
            auto values = std::make_shared<Articles>();
            for (const auto& row : rows) {
                if (!row.is_array() || row.size() != 3 || !Insert(*values, static_cast<Source>(i),
                    Number(row.at(0)), {row.at(1).get<std::string>(), row.at(2).get<std::string>()})) return false;
            }
            if (!Complete(*values)) return false;
            next.articles[i] = std::move(values);
        }
        if (bool(next.global) != bool(next.articles[GuideEN])) return false;
        if (next.global) {
            const auto& names = *next.articles[GuideEN];
            if (names.size() != next.global->rows.size()) return false;
            for (const auto& p : next.global->rows) {
                const auto it = names.find(p.id);
                if (it == names.end() || it->second.name != Word(next.global.get(), Species, p.id)) return false;
            }
        }
    } catch (const Json::exception&) { return false; }
    pets = std::move(next);
    return true;
}

} // namespace kibo::atlas
