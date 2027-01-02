#pragma once

#include "stats.hpp"

#include <nlohmann/json.hpp>

#include <algorithm>
#include <array>
#include <charconv>
#include <chrono>
#include <limits>
#include <map>
#include <set>
#include <string>
#include <string_view>
#include <vector>

namespace kibo {

using Json = nlohmann::json;

struct InvalidRequest {};

struct Snapshot {
    std::string day;
    std::string region;
    std::string report;
    int revision;
    std::string rows;
    std::string hatchKeys;
    std::int64_t dayNumber{};
    bool draft{}; // /early mode=1, may be revised after rollover
};

inline int ParseNumber(std::string_view value, int min, int max) {
    int n{};
    const auto result = std::from_chars(value.data(), value.data() + value.size(), n);
    if (result.ec != std::errc{} || result.ptr != value.data() + value.size() || n < min || n > max)
        throw InvalidRequest{};
    return n;
}

inline std::chrono::sys_days ParseDay(std::string_view value) {
    using namespace std::chrono;
    if (value.size() != 10 || value[4] != '-' || value[7] != '-') throw InvalidRequest{};
    year_month_day date{
        year{ParseNumber(value.substr(0, 4), 1, 9999)},
        month{static_cast<unsigned>(ParseNumber(value.substr(5, 2), 1, 12))},
        day{static_cast<unsigned>(ParseNumber(value.substr(8, 2), 1, 31))}};
    if (!date.ok()) throw InvalidRequest{};
    return sys_days{date};
}

inline void CheckRegion(std::string_view value) {
    if (value != "jp" && value != "cn" && value != "global") throw InvalidRequest{};
}

inline int Integer(const Json& value, int min, int max) {
    if (!value.is_number_integer() || (value.is_number_unsigned() && value.get<Json::number_unsigned_t>() >
        static_cast<Json::number_unsigned_t>(std::numeric_limits<int>::max())) ||
        value < min || value > max) throw InvalidRequest{};
    return value.get<int>();
}

inline Json ParseRainbow(const Json& metadata, int count) {
    if (!metadata.is_array() || metadata.size() != 3 || !metadata[2].is_array() ||
        metadata[2].size() > static_cast<std::size_t>(count)) throw InvalidRequest{};
    const int read = Integer(metadata[0], 0, count);
    const int colored = Integer(metadata[1], 0, read);
    std::map<int, int> entries;
    int remaining = colored;
    for (const auto& pair : metadata[2]) {
        if (!pair.is_array() || pair.size() != 2) throw InvalidRequest{};
        const int id = Integer(pair[0], 1, std::numeric_limits<int>::max());
        const int n = Integer(pair[1], 1, remaining);
        if (!entries.emplace(id, n).second) throw InvalidRequest{};
        remaining -= n;
    }
    // JP introduction 215611653227520 allows one flash factor per individual.
    if (remaining != 0) throw InvalidRequest{};
    if (!read) return nullptr;
    Json traits = Json::array();
    for (auto [id, qty] : entries) traits.push_back({id, qty});
    return Json::array({read, colored, std::move(traits)});
}

// Wire order is crowns followed by six complete nine-level axes. Store
// nonzero bins only. The axis totals must describe the same set of Kibo.
inline Json ParseAttributes(const Json& values, int count) {
    if (!values.is_array() || values.size() != 7) throw InvalidRequest{};
    Json bins = Json::array();
    int axisTotal = 0;
    for (std::size_t group = 0; group < values.size(); ++group) {
        const auto& histogram = values[group];
        const std::size_t width = group ? 9 : 6;
        if (!histogram.is_array() || (!histogram.empty() && histogram.size() != width))
            throw InvalidRequest{};
        int total = 0;
        for (std::size_t i = 0; i < histogram.size(); ++i) {
            const int n = Integer(histogram[i], 0, count - total);
            if (n) bins.push_back({(group ? 6 + (group - 1) * 9 : 0) + i, n});
            total += n;
        }
        if (group == 1) axisTotal = total;
        if (group > 1 && (total != axisTotal || histogram.empty() != values[1].empty()))
            throw InvalidRequest{};
    }
    return bins;
}

inline constexpr std::array deathFloor{0, 1, 10, 50, 100, 300};

// A complete pair has at most one species with a strict majority in its
// first window. The second window can have other species, or no known IDs.
inline Json ParseFocus(const Json& values, const Json& rows, const Json& pairs) {
    if (!values.is_array() || values.size() > 4096) throw InvalidRequest{};
    struct Band {
        int pairs{}, with{}, renewed{};
        int used{}, following{}, seen{}, same{};
    };
    std::array<Band, 6> bands{};
    for (const auto& p : pairs)
        bands[p[0].get<int>()] = {p[1], p[2], p[3]};

    struct SpeciesBudget { int deaths{}, renewed{}; };
    std::map<int, SpeciesBudget> available;
    for (const auto& r : rows) {
        if (r[1] == 7) available[r[0].get<int>()].deaths += r[3].get<int>();
        if (r[1] == 9) available[r[0].get<int>()].renewed += r[3].get<int>();
    }
    Json out = Json::array();
    std::set<std::pair<int, int>> keys;
    for (const auto& row : values) {
        if (!row.is_array() || row.size() != 6) throw InvalidRequest{};
        const int species = Integer(row[0], 1, std::numeric_limits<int>::max());
        const int band = Integer(row[1], 2, 5);
        auto& b = bands[band];
        auto& budget = available[species];
        const int n = Integer(row[2], 0, b.pairs - b.used);
        const int following = Integer(row[3], 0, n ? b.renewed - b.following : 0);
        const int same = Integer(row[4], 0, following);
        const int seen = Integer(row[5], same, budget.renewed);
        budget.deaths -= n * (deathFloor[band] / 2 + 1);
        budget.renewed -= seen;
        if ((!n && !seen) || budget.deaths < 0 || (following && --b.with < 0) ||
            !keys.emplace(species, band).second) throw InvalidRequest{};
        b.used += n;
        b.following += following;
        b.seen += seen;
        b.same += same;
        out.push_back(row);
    }
    for (auto& row : out) {
        const auto& b = bands[row[1].get<int>()];
        // Other species must supply every observation outside the diagonal.
        const int different = row[3].get<int>() + row[5].get<int>() - 2 * row[4].get<int>();
        if (b.seen != b.following || different > b.following - b.same) throw InvalidRequest{};
        // Internal flag: this report had no pair dominated by another species.
        row.push_back(static_cast<int>(row[2] == b.used));
    }
    for (int band = 2; band <= 5; ++band) {
        const auto& b = bands[band];
        if (b.used) out.push_back({0, band, b.used, b.following, 0, 0, 0});
    }
    std::sort(out.begin(), out.end());
    return out;
}

// Only integer aggregates leave the client. Durations, event ordering and
// paired windows describe one report, never separate player identities.
inline Json AttachField(const Json& root, Json rows, const std::array<int, 10>& totals) {
    const auto& field = root["field"];
    if (!field.is_array() || (field.size() != 4 && field.size() != 5)) throw InvalidRequest{};
    if (field.size() == 5) Integer(field[4], 2, 2);
    const int minutes = Integer(field[0], 0, 1440);
    const int deaths = Integer(field[1], 0, totals[7]);
    const int renewed = totals[9];
    const int before = Integer(field[2], renewed ? 0 : -1, renewed ? deaths : -1);
    const int after = Integer(field[3], 0, deaths ? renewed : 0);
    if ((before > 0 && after != renewed) || (before == 0 && after == renewed))
        throw InvalidRequest{};

    Json pairs = Json::array();
    if (root.contains("pairs")) {
        const auto& values = root["pairs"];
        std::set<int> seen;
        int available = minutes / 30;
        int observed = renewed;
        int budget = deaths;
        if (!values.is_array() || values.size() > deathFloor.size()) throw InvalidRequest{};
        for (const auto& row : values) {
            if (!row.is_array() || row.size() != 4) throw InvalidRequest{};
            const int band = Integer(row[0], 0, 5);
            const int n = Integer(row[1], 1, available);
            const int with = Integer(row[2], 0, n);
            const int count = Integer(row[3], with, observed);
            budget -= deathFloor[band] * n;
            if (!seen.insert(band).second || budget < 0 || (!with && count)) throw InvalidRequest{};
            available -= n;
            observed -= count;
            pairs.push_back(row);
        }
        std::sort(pairs.begin(), pairs.end());
    }
    Json result;
    if (root.contains("focus")) {
        auto focus = ParseFocus(root["focus"], rows, pairs);
        if (!focus.empty()) result["focus"] = std::move(focus);
    }
    result["field"] = {minutes, deaths, before, after, totals[8], totals[3], renewed};
    if (field.size() == 5) result["field"].push_back(2);
    result["rows"] = std::move(rows);
    result["pairs"] = std::move(pairs);
    return result;
}

// Approved overworld configuration IDs only. Zero means no public map was known.
inline int PublicWorld(const Json& v) {
    const int id = Integer(v, 0, 200);
    if (id && id != 100 && id != 101 && id != 200) throw InvalidRequest{};
    return id;
}

inline void AttachTime(const Json& root, Json& data, std::map<std::array<int, 5>, int>& available) {
    const auto attach = [&](const char* name, Json values) {
        if (values.empty()) return;
        if (data.is_array()) {
            Json rows = std::move(data);
            data = {{"rows", std::move(rows)}};
        }
        std::sort(values.begin(), values.end());
        data[name] = std::move(values);
    };
    if (root.contains("hours")) {
        const auto& values = root["hours"];
        if (!values.is_array() || values.size() > 4096) throw InvalidRequest{};
        std::set<std::array<int, 8>> keys;
        for (const auto& item : values) {
            if (!item.is_array() || item.size() != 9) throw InvalidRequest{};
            const int species = Integer(item[0], 0, std::numeric_limits<int>::max());
            const int source = Integer(item[1], 3, 9);
            const int kind = Integer(item[2], source == 6 ? 0 : 1, 5);
            const int egg = Integer(item[3], 0, std::numeric_limits<int>::max());
            const int affix = Integer(item[4], -1, 4095);
            const int world = PublicWorld(item[5]);
            const int hour = Integer(item[6], 0, 23);
            const int basis = Integer(item[7], 0, source == 6 ? 2 : 1);
            if ((source != 3 && source != 5 && source != 6 && source != 8 && source != 9) ||
                (source == 6 && world) ||
                !keys.insert({species,source,kind,egg,affix,world,hour,basis}).second)
                throw InvalidRequest{};
            auto it = available.find({species,source,kind,egg,affix});
            if (it == available.end()) throw InvalidRequest{};
            it->second -= Integer(item[8], 1, it->second);
        }
        attach("hours", values);
    }
    if (root.contains("watch")) {
        const auto& values = root["watch"];
        if (!values.is_array() || values.size() > 512) throw InvalidRequest{};
        std::set<std::pair<int, int>> keys;
        std::array<int, 24> seconds{};
        for (const auto& item : values) {
            if (!item.is_array() || item.size() != 3) throw InvalidRequest{};
            const int world = PublicWorld(item[0]);
            const int hour = Integer(item[1], 0, 23);
            if (!keys.emplace(world, hour).second) throw InvalidRequest{};
            seconds[hour] += Integer(item[2], 1, 3600 - seconds[hour]);
        }
        attach("watch", values);
    }
}

// A daily draw row has no account, receipt, event timestamp or record ID.
// The previous SSR interval is only known if the client observed both ends.
inline void AttachDraws(const Json& root, Json& data, std::set<std::array<int,3>>& reserved) {
    if (!root.contains("draws")) return;
    auto rows=root["draws"];
    if (!rows.is_array() || rows.size()>4096) throw InvalidRequest{};
    if (rows.empty()) return;
    int remaining=100000;
    std::set<std::array<int,8>> keys;
    for (const auto& r:rows) {
        if (!r.is_array() || r.size()!=9) throw InvalidRequest{};
        const int type=Integer(r[0],1,memoryType), pool=Integer(r[1],1,std::numeric_limits<int>::max());
        const int category=Integer(r[2],1,9), item=Integer(r[3],1,std::numeric_limits<int>::max());
        const int rarity=Integer(r[4],0,4), featured=Integer(r[5],-1,rarity==4 ? 1 : -1);
        const int gap=Integer(r[6],0,rarity==4 ? 10000 : 0), hour=Integer(r[7],0,23);
        remaining-=Integer(r[8],1,remaining);
        if ((type==memoryType && (!IsMemory(pool) || category!=9 || featured!=-1 || gap!=0)) ||
            (category!=1 && category!=9) ||
            !keys.insert({type,pool,category,item,rarity,featured,gap,hour}).second) throw InvalidRequest{};
        // The existing dimensional budget is atomic with intake. Tags below
        // -2 are disjoint from egg, unknown species and rainbow-factor keys.
        reserved.insert({category==1 ? pool : -pool,-2-type,item});
    }
    std::sort(rows.begin(),rows.end());
    if (data.is_array()) {
        Json wild=std::move(data);
        data={{"rows",std::move(wild)}};
    }
    data["draws"]=std::move(rows);
}

inline Snapshot ParseReport(const Json& root, const std::string& region, bool bundled) {
    const bool hasField = root.contains("field");
    const bool hasPairs = root.contains("pairs");
    const bool hasFocus = root.contains("focus");
    if (root.size() != (bundled ? 4u : 6u) + hasField + hasPairs + hasFocus +
            root.contains("hours") + root.contains("watch") + root.contains("draws") + root.contains("series") + root.contains("talents") + root.contains("labor") ||
        (hasPairs && !hasField) || (hasFocus && !hasPairs) ||
        !root.contains("rows") ||
        !root.contains("day") || !root.contains("report") ||
        !root.contains("revision") || !root["rows"].is_array() || root["rows"].size() > 4096 ||
        !root["report"].is_string() || !root["day"].is_string())
        throw InvalidRequest{};
    Snapshot out{root["day"].get<std::string>(), region,
                 root["report"].get<std::string>(),
                 Integer(root["revision"], 1, std::numeric_limits<int>::max()), {}, {}};
    out.dayNumber = ParseDay(out.day).time_since_epoch().count();
    if (out.report.size() != 32 || out.report.find_first_not_of("0123456789abcdef") != std::string::npos)
        throw InvalidRequest{};

    struct Row {
        std::array<int, 5> key; // species, source, type, egg (0 unknown), affix (-1 unread)
        int count;
        std::array<int, 9> grades{};
        Json rainbow = nullptr;
        Json attributes = nullptr;
    };
    std::vector<Row> rows;
    std::set<std::array<int, 3>> hatchKeys;
    std::array<int, 10> totals{};
    rows.reserve(root["rows"].size());
    int remaining = 100000;
    for (const auto& r : root["rows"]) {
        if (!r.is_array() || r.size() < 4 || r.size() > 8) throw InvalidRequest{};
        Row row{{Integer(r[0], 0, std::numeric_limits<int>::max()), Integer(r[1], 0, 9),
                 Integer(r[2], 0, 5), 0, -1}, Integer(r[3], 1, remaining)};
        remaining -= row.count;
        totals[row.key[1]] += row.count;
        const bool captured = row.key[1] == 1 || row.key[1] == 5;
        const bool hatched = row.key[1] == 2 || row.key[1] == 6;
        const bool observed = row.key[1] == 3 || row.key[1] == 8 || row.key[1] == 9;
        if (row.key[0] == 0 && !observed) throw InvalidRequest{};
        if (!captured && !hatched && ((!row.key[2] && row.key[1] != 7) || r.size() != 4)) throw InvalidRequest{};
        if (r.size() == 8) {
            if (row.key[1] != 6 || !r[7].is_array() || r[7].size() != 2) throw InvalidRequest{};
            row.key[3] = Integer(r[7][0], 1, std::numeric_limits<int>::max());
            row.key[4] = Integer(r[7][1], -1, 4095);
        }
        if (hatched) hatchKeys.insert({row.key[3], row.key[4], row.key[0]});
        // Catalogs provide names, never an upload whitelist. Reserve new
        // dimensions against the existing daily key budget. Real hatch
        // masks are >= -1, so the internal -2 namespace cannot collide.
        if (row.key[0] && std::none_of(catalog::names.begin(), catalog::names.end(),
                [&](const auto& x) { return x.id == row.key[0]; }))
            hatchKeys.insert({0, -2, row.key[0]});
        if (r.size() > 4) {
            if (!r[4].is_array()) throw InvalidRequest{};
            if (r.size() >= 7 && !(r.size() == 8 && r[6].is_array() && r[6].empty()))
                row.attributes = ParseAttributes(r[6], row.count);
            if (r.size() >= 6 && !(r.size() >= 7 && r[5].is_array() && r[5].empty())) {
                const int kind = row.key[2];
                if (kind != 2 && kind != 3 && kind != 5) throw InvalidRequest{};
                row.rainbow = ParseRainbow(r[5], row.count);
                if (!row.rainbow.is_null()) {
                    for (const auto& pair : row.rainbow[2]) {
                        const int id = pair[0];
                        if (std::none_of(catalog::rainbow.begin(), catalog::rainbow.end(),
                                [id](const auto& x) { return x.id == id; }))
                            hatchKeys.insert({-id, -2, row.key[0]});
                    }
                }
            }
            if (r[4].size() != row.grades.size() && !(r.size() > 5 && r[4].empty()))
                throw InvalidRequest{};
            int known = row.count;
            for (std::size_t i = 0; i < r[4].size(); ++i) {
                row.grades[i] = Integer(r[4][i], 0, known);
                known -= row.grades[i];
            }
        }
        rows.push_back(std::move(row));
    }
    std::sort(rows.begin(), rows.end(), [](const Row& a, const Row& b) { return a.key < b.key; });
    Json canonical = Json::array();
    std::map<std::array<int, 5>, int> timed;
    for (std::size_t i = 0; i < rows.size(); ++i) {
        const auto& row = rows[i];
        if (i && rows[i - 1].key == row.key) throw InvalidRequest{};
        if (root.contains("hours")) timed.emplace(row.key, row.count);
        Json r = {row.key[0], row.key[1], row.key[2], row.count};
        if (std::any_of(row.grades.begin(), row.grades.end(), [](int n) { return n != 0; }))
            r.push_back(row.grades);
        if (!row.rainbow.is_null()) {
            if (r.size() == 4) r.push_back(Json::array());
            r.push_back(row.rainbow);
        }
        if (!row.attributes.empty()) {
            while (r.size() < 6) r.push_back(Json::array());
            r.push_back(row.attributes);
        }
        if (row.key[3]) {
            while (r.size() < 7) r.push_back(Json::array());
            r.push_back(Json::array({row.key[3], row.key[4]}));
        }
        canonical.push_back(std::move(r));
    }
    if (hasField) canonical = AttachField(root, std::move(canonical), totals);
    AttachTime(root, canonical, timed);
    AttachDraws(root, canonical, hatchKeys);
    if (root.contains("talents")) {
        const auto& groups = root.at("talents");
        if (!groups.is_array() || groups.empty() || groups.size() > rows.size()) throw InvalidRequest{};
        std::set<std::array<int, 5>> seen;
        auto samples = Json::array();
        for (const auto& group : groups) {
            if (!group.is_array() || group.size() != 7 || !group[6].is_array()) throw InvalidRequest{};
            const std::array key{Integer(group[0], 1, std::numeric_limits<int>::max()), Integer(group[1], 1, 6),
                                 Integer(group[2], 0, 5), Integer(group[3], 0, std::numeric_limits<int>::max()), Integer(group[4], -1, 4095)};
            const auto pos = std::lower_bound(rows.begin(), rows.end(), key,
                [](const Row& r, const auto& k) { return r.key < k; });
            if ((key[1] != 1 && key[1] != 2 && key[1] != 5 && key[1] != 6) ||
                pos == rows.end() || pos->key != key || !seen.insert(key).second) throw InvalidRequest{};
            const int read = Integer(group[5], 1, pos->count);
            int slots = 16 * read;
            std::map<int, int> ordered;
            for (const auto& bin : group[6]) {
                if (!bin.is_array() || bin.size() != 2) throw InvalidRequest{};
                const int id = Integer(bin[0], 10000000, 99999999);
                const int count = Integer(bin[1], 1, std::min(slots, read));
                slots -= count;
                if (!ordered.emplace(id, count).second) throw InvalidRequest{};
                // Negative species keys cannot collide with eggs, draws or factors.
                hatchKeys.insert({-id, -2, -key[0]});
            }
            if (slots > 15 * read) throw InvalidRequest{};
            auto bins = Json::array();
            for (const auto& [id, count] : ordered) bins.push_back({id, count});
            samples.push_back({key[0], key[1], key[2], key[3], key[4], read, std::move(bins)});
        }
        std::sort(samples.begin(), samples.end());
        if (canonical.is_array()) {
            Json original = std::move(canonical);
            canonical = {{"rows", std::move(original)}};
        }
        canonical["talents"] = std::move(samples);
    }
    // A job can occur once per Kibo. Only the score histogram (and the
    // number of Kibo with a complete reading) crosses the network. No rows
    // pair a score with an individual, other jobs or an upgrade timeline.
    if (root.contains("labor")) {
        const auto& groups=root.at("labor");
        if (!groups.is_array() || groups.empty() || groups.size()>rows.size()) throw InvalidRequest{};
        std::set<std::array<int,5>> seen;
        auto samples=Json::array();
        for (const auto& group:groups) {
            if (!group.is_array() || group.size()!=7 || !group[6].is_array()) throw InvalidRequest{};
            const std::array key{Integer(group[0],1,std::numeric_limits<int>::max()),Integer(group[1],1,6),
                Integer(group[2],0,5),Integer(group[3],0,std::numeric_limits<int>::max()),Integer(group[4],-1,4095)};
            const auto pos=std::lower_bound(rows.begin(),rows.end(),key,[](const Row& r,const auto& k){return r.key<k;});
            if ((key[1]!=1 && key[1]!=2 && key[1]!=5 && key[1]!=6) ||
                pos==rows.end() || pos->key!=key || !seen.insert(key).second) throw InvalidRequest{};
            const int read=Integer(group[5],1,pos->count);
            int allocated=0;
            std::array<int,12> perJob{};
            std::map<std::pair<int,int>,int> sorted;
            for (const auto& v:group[6]) {
                if (!v.is_array() || v.size()!=3) throw InvalidRequest{};
                const int job=Integer(v[0],1,11),score=Integer(v[1],1,10000);
                if (job==8 || job==10) throw InvalidRequest{};
                const int count=Integer(v[2],1,read-perJob[job]);
                if (!sorted.emplace(std::pair{job,score},count).second) throw InvalidRequest{};
                perJob[job]+=count;
                allocated+=count;
                // Draw keys use positive item IDs. Limit distinct job/score
                // pairs per day without charging each species a second time.
                hatchKeys.insert({-job,-3,-score});
            }
            if (allocated<read) throw InvalidRequest{};
            auto bins=Json::array();
            for (const auto& [entry,n]:sorted) bins.push_back({entry.first,entry.second,n});
            samples.push_back({key[0],key[1],key[2],key[3],key[4],read,std::move(bins)});
        }
        std::sort(samples.begin(),samples.end());
        if (canonical.is_array()) {
            Json original=std::move(canonical);
            canonical={{"rows",std::move(original)}};
        }
        canonical["labor"]=std::move(samples);
    }
    if (root.contains("series")) {
        // A fresh installation has a different observation series even when
        // it resolves to the same daily token. Never publish the nonce.
        const auto& series = root.at("series");
        if (!series.is_string() || series.get_ref<const std::string&>().size() != 32 ||
            series.get_ref<const std::string&>().find_first_not_of("0123456789abcdef") != std::string::npos)
            throw InvalidRequest{};
        if (canonical.is_array()) {
            auto rows = std::move(canonical);
            canonical = Json{{"rows", std::move(rows)}};
        }
        canonical["series"] = series;
    }
    out.rows = canonical.dump();
    out.hatchKeys = Json(hatchKeys).dump();
    return out;
}

inline Json ParseDocument(std::string_view body) {
    // A raw NUL makes the reader silently ignore the rest of the request.
    if (body.find('\0') != std::string_view::npos) throw InvalidRequest{};
    using Event = Json::parse_event_t;
    std::array<std::set<std::string>, 2> keys;
    auto validate = [&keys](int depth, Event event, Json& value) {
        if (depth > 8) throw InvalidRequest{};
        if (event == Event::object_start) {
            if (depth != 0 && depth != 2) throw InvalidRequest{};
            keys[depth / 2].clear();
        }
        if (event == Event::key && !keys[depth / 2].insert(value.get<std::string>()).second)
            throw InvalidRequest{};
        return true;
    };
    return Json::parse(body, validate, false);
}

inline std::vector<Snapshot> ParseSubmission(std::string_view body, bool early = false) {
    auto root = ParseDocument(body);
    if (!root.contains("v") || !root.contains("region") || !root["region"].is_string())
        throw InvalidRequest{};
    Integer(root["v"], 2, 2);
    const auto region = root["region"].get<std::string>();
    CheckRegion(region);
    std::vector<Snapshot> reports;
    if (!root.contains("days")) {
        const bool draft=root.contains("mode");
        if (draft) {
            if (!early) throw InvalidRequest{};
            Integer(root["mode"],1,1);
            root.erase("mode");
        }
        reports.push_back(ParseReport(root, region, false));
        reports.back().draft=draft;
    } else {
        if (early) throw InvalidRequest{};
        const auto& days = root["days"];
        if (root.size() != 3 || !days.is_array() || days.size() < 2 || days.size() > 60)
            throw InvalidRequest{};
        reports.reserve(days.size());
        for (const auto& day : days) {
            auto report = ParseReport(day, region, true);
            if (!reports.empty() && reports.back().day >= report.day) throw InvalidRequest{};
            reports.push_back(std::move(report));
        }
    }
    return reports;
}

inline void ValidateSearchTerm(const std::string& value) {
    if (value.size() > 80 || std::any_of(value.begin(), value.end(),
        [](unsigned char c) { return c < 32 || c == 127; })) throw InvalidRequest{};
    try {
        (void)Json(value).dump(); // reject malformed UTF-8 before rendering
    } catch (const Json::exception&) {
        throw InvalidRequest{};
    }
}

template <class Params>
Filter ParseFilter(const Params& params, bool page) {
    Filter f;
    for (const auto& [key, value] : params) {
        if (params.count(key) != 1) throw InvalidRequest{};
        if (key == "demo" && value == "1") {
            f.demo = true;
        } else if (page && key == "lang") {
            if (value != "zh-CN" && value != "zh-TW" && value != "ja-JP") throw InvalidRequest{};
            f.language = value;
        } else if (page && key == "theme") {
            if (value != "light" && value != "dark") throw InvalidRequest{};
            f.theme = value;
        } else if (key == "region") {
            CheckRegion(value);
            f.region = value;
        } else if (key == "source") {
            f.source = ParseNumber(value, -7, 13);
        } else if (key == "from") {
            if (!value.empty()) ParseDay(value);
            f.from = value;
        } else if (key == "type") {
            f.gachaType = ParseNumber(value, 0, memoryType);
        } else if (key == "pool") {
            f.pool = ParseNumber(value, 0, std::numeric_limits<int>::max());
        } else if (key == "itemType") {
            f.category = ParseNumber(value, 0, 9);
        } else if (key == "item") {
            f.item = ParseNumber(value, 0, std::numeric_limits<int>::max());
        } else if (key == "egg") {
            f.egg = ParseNumber(value, 0, std::numeric_limits<int>::max());
        } else if (key == "affix") {
            f.affix = ParseNumber(value, -2, 4095);
        } else if (key == "period") {
            f.period = ParseNumber(value, 0, 30);
            if (f.period != 0 && f.period != 1 && f.period != 7 && f.period != 30)
                throw InvalidRequest{};
        } else if (key == "species") {
            if (!value.empty()) f.species = ParseNumber(value, 0, std::numeric_limits<int>::max());
        } else if (key == "day") {
            if (!value.empty()) ParseDay(value);
            f.day = value;
            f.explicitDay=true;
        } else if (page && key == "rank") {
            f.rank = ParseNumber(value, -3, 5);
        } else if (page && key == "page") {
            f.page = ParseNumber(value, 1, 9999);
        } else if (page && key == "workJob") {
            f.workJob = ParseNumber(value, 1, 11);
            if (f.workJob==8 || f.workJob==10) throw InvalidRequest{};
        } else if (page && key == "workPage") {
            f.workPage = ParseNumber(value, 1, 9999);
        } else if (page && key == "apt") {
            f.aptitude = ParseNumber(value, 0, 6);
        } else if (page && (key == "q" || key == "e")) {
            ValidateSearchTerm(value);
            (key == "q" ? f.q : f.eggQuery) = value;
        } else {
            throw InvalidRequest{};
        }
    }
    if (params.count("workJob") != params.count("workPage")) throw InvalidRequest{};
    if (IsRewardSource(f.source)) {
        if (f.source==13) {
            if ((f.gachaType && f.gachaType!=memoryType) || (f.pool && !IsMemory(f.pool)) ||
                (f.category && f.category!=9)) throw InvalidRequest{};
            f.gachaType=memoryType;
            if (f.item) f.category=9;
        } else if (f.gachaType==memoryType) throw InvalidRequest{};
        if (!f.from.empty()) {
            if (!f.day.empty() && f.from>f.day) throw InvalidRequest{};
            f.period=0;
        }
        if ((f.pool && !f.gachaType) || (f.item && !f.category) ||
            (f.category && f.category != 1 && f.category != 9) || f.species || f.aptitude)
            throw InvalidRequest{};
    } else if (params.count("from") || params.count("type") || params.count("pool") || params.count("itemType") || params.count("item")) {
        throw InvalidRequest{};
    }
    if (f.source != -5 && (f.egg || f.affix != -2 || params.count("e"))) throw InvalidRequest{};
    if (!IsHatchSource(f.source)) {
        if (f.source == -4 || (f.source != 10 && (f.rank == 0 || f.rank == -2))) f.rank = -1;
        if (f.aptitude == 6) f.aptitude = 0;
    }
    if (!HasKindPanels(f)) f.aptitude = 0;
    return f;
}

inline Json Describe(const Counts& c, int source, bool compact = false) {
    Json data{{"published", c.published}};
    const bool hatch = IsHatchSource(source);
    const bool includesOrdinary = hatch || source == 10;
    if (!compact && (hatch || source == -4 || source == -2 || source == 1 || source == 5)) {
        data["grades"] = c.grades;
        data["crowns"] = c.crowns;
        data["axes"] = c.axes;
        data["maskedGrades"] = c.maskedGrades;
        data["maskedCrowns"] = c.maskedCrowns;
        data["maskedAxes"] = c.maskedAxes;
    }
    if (source == -4) return data;
    std::int64_t n = includesOrdinary ? c.counts[0] : 0;
    for (std::size_t i = 1; i < c.counts.size(); ++i) n += c.counts[i];
    Json shares = Json::array();
    for (std::size_t i = 0; i < c.counts.size(); ++i) {
        if (n && (i || includesOrdinary)) shares.push_back(static_cast<double>(c.counts[i]) / static_cast<double>(n));
        else shares.push_back(nullptr);
    }
    data.update({{"reports", c.reports}, {"active", c.active},
                 {"counts", c.counts}, {"players", c.players}, {"shares", std::move(shares)}});
    if (includesOrdinary) data["special"] = c.special;
    if (!compact) data.update({{"frequency", c.frequency}, {"tail", c.tail}});
    return data;
}

inline void to_json(Json& j, const FieldCounts& c) {
    j = {{"published", c.published}};
    if (c.published) j.update({{"reports", c.reports}, {"minutes", c.minutes}, {"deaths", c.deaths},
        {"twoPassReports", c.twoPassReports}, {"initial", c.initial}, {"later", c.later}, {"renewed", c.renewed},
        {"reportsWithRenewed", c.reportsWithRenewed},
        {"reportsWithRenewedAfterDeath", c.reportsWithRenewedAfterDeath},
        {"renewedAfterDeath", c.renewedAfterDeath}, {"deathsBeforeRenewed", c.deathsBeforeRenewed}});
}

inline void to_json(Json& j, const PairCounts& c) {
    j = {{"published", c.published}};
    if (c.published) j.update({{"reports", c.reports}, {"pairs", c.pairs},
        {"withRenewed", c.withRenewed}, {"renewed", c.renewed}});
}

inline void to_json(Json& j, const FocusCounts& c) {
    j = {{"species", c.species}, {"band", c.band}, {"reports", c.reports}, {"pairs", c.pairs},
         {"following", c.following}, {"same", c.same}, {"otherReports", c.otherReports},
         {"otherPairs", c.otherPairs}, {"otherFollowing", c.otherFollowing}, {"otherSame", c.otherSame}};
}

inline void to_json(Json& j, const FieldDay& day) {
    j = {{"day", day.day}, {"data", day.data}};
}

inline void to_json(Json& j,const DrawGroup& g) {
    j={{"type",g.type},{"pool",g.pool},{"itemType",g.category},{"item",g.item},
       {"reports",g.reports},{"pulls",g.pulls},{"denominator",g.denominator},
       {"rarity",g.rarity},{"featured",g.featured},{"intervals",g.intervals},{"gapSum",g.gapSum}};
    if (g.type==memoryType) {
        j={{"pool",g.pool},{"itemType",9},{"item",g.item},{"reports",g.reports},
           {"opened",g.pulls},{"denominator",g.denominator},{"rarity",g.rarity}};
    }
    if (g.reportsLowerBound) j["reportsLowerBound"]=true;
    if (g.sourceReports) j["sourceReports"]=g.sourceReports;
    if (g.sourceReportsLowerBound) j["sourceReportsLowerBound"]=true;
    if (g.hour>=0) j["hour"]=g.hour;
    if (!g.day.empty()) j["day"]=g.day;
    if (!g.firstObserved.empty()) {
        j["firstObserved"]=g.firstObserved;
        j["lastObserved"]=g.lastObserved;
    }
}

inline std::string DescribeDraws(const Stats& s) {
    const auto& f=s.filter;
    const auto& d=s.draws;
    Json j={{"v",2},{"region",f.region},{"source",f.source},{"minReports",minReports},
        {"day",f.day},{"lastClosedDay",s.lastClosedDay},{"period",f.period},
        {"from",f.from},{"type",f.gachaType},{"pool",f.pool},{"itemType",f.category},{"item",f.item},
        {"total",d.total},{"types",d.types},{"pools",d.pools},{"categories",d.categories},
        {"items",d.items},{"hours",d.hours},{"days",d.days}};
    if (f.source==13) {
        j.erase("types");
        j.erase("categories");
        j["itemType"]=9;
        if (!d.total.pulls) j["total"]=nullptr;
    }
    if (f.demo) j["demo"]=true;
    return j.dump();
}

inline std::string Describe(const Stats& s) {
    if (IsRewardSource(s.filter.source)) return DescribeDraws(s);
    const int source = s.filter.source;
    Json days = Json::array(), species = Json::array();
    for (const auto& d : s.days) days.push_back({{"day", d.day}, {"data", Describe(d.data, source)}});
    const bool hatch = IsHatchSource(source);
    for (const auto& k : s.species)
        species.push_back({{"id", k.id}, {"data", Describe(k.data, source, hatch)}});
    Json result{{"v", 2}, {"region", s.filter.region}, {"source", source},
                {"speciesId", s.filter.species}, {"minReports", minReports},
                {"day", s.filter.day}, {"lastClosedDay", s.lastClosedDay}, {"period", s.filter.period},
                {"total", Describe(s.total, source)}, {"days", std::move(days)},
                {"species", std::move(species)}};
    for (const auto& [id, counts] : s.weekly)
        result["weeklyCatches"].push_back({{"species", id}, {"counts", counts}});
    for (std::size_t i = 0; i < s.talents.size(); ++i) {
        const auto& group = s.talents[i];
        if (!group.read) continue;
        auto bins = Json::array();
        for (const auto& [id, n] : group.bins) bins.push_back({id, n});
        result["talents"].push_back({{"kind", i}, {"read", group.read}, {"counts", std::move(bins)}});
    }
    for (std::size_t i=0;i<s.labor.size();++i) {
        const auto& group=s.labor[i];
        if (!group.read) continue;
        auto bins=Json::array();
        for (const auto& [job,values]:group.scores) for (const auto& [score,n]:values)
            bins.push_back({job,score,n});
        result["labor"].push_back({{"kind",i},{"read",group.read},{"counts",std::move(bins)}});
    }
    if (s.total.reports && source!=-4) {
        auto& distributions=result["perReport"]=Json::array();
        for (std::size_t k=0;k<7;++k) {
            if (!k && !hatch && source!=10) continue;
            const auto d=PerReport(s,k);
            auto bins=Json::array();
            for (const auto& [n,count]:d.exact) bins.push_back({n,count});
            distributions.push_back({{"kind",k},{"exact",std::move(bins)},{"ranges",d.ranges},{"unsplit",d.unsplit}});
        }
    }
    if (s.filter.demo) result["demo"] = true;
    if (HasTimeline(source)) {
        auto& hours = result["hours"] = Json::array();
        for (const auto& h : s.hours) hours.push_back({{"world",h.world},{"hour",h.hour},{"basis",h.basis},
            {"count",h.quantity},{"reports",h.reports},{"types",h.kinds}});
        if (source==9) {
            auto& watch = result["watch"] = Json::array();
            for (const auto& t : s.watch) watch.push_back({{"world",t.world},{"hour",t.hour},{"seconds",t.seconds},
                {"reports",t.reports},{"matched",t.renewed},{"matchedSeconds",t.matchedSeconds}});
        }
    }
    if (source == -4) return result.dump();
    if (hatch) {
        result["egg"] = s.filter.egg;
        result["affix"] = s.filter.affix;
        result["ordinary"] = Describe(s.ordinary, -4);
        auto list = [source](const std::vector<Species>& entries) {
            Json out = Json::array();
            for (const auto& k : entries) out.push_back({{"id", k.id}, {"data", Describe(k.data, source, true)}});
            return out;
        };
        result["eggs"] = list(s.eggs);
        result["affixes"] = list(s.affixes);
    } else {
        result["field"] = {{"total", s.field.total}, {"durations", s.field.durations},
                           {"deaths", s.field.deaths}, {"grid", s.field.grid},
                           {"pairs", s.field.pairs}, {"focus", s.field.focus}, {"days", s.field.days}};
        result["observed"] = Describe(s.observed, 3);
        result["caught"] = Describe(s.caught, -2);
        result["defeated"] = Describe(s.defeated, 7);
        // Keep the v2 special-only field intact. These are separate
        // populations, not additions to the discovery or capture total.
        result["allDefeats"] = Describe(s.allDefeats, 10, true);
        result["respawns"] = Describe(s.respawns, 9, true);
        if (s.observed.published) result["field"]["recovered"] = s.field.recovered;
        if (source != -2 && source != 1 && source != 5) return result.dump();
    }
    if (HasKindPanels(s.filter)) {
        auto& panels = result["byKind"] = Json::array();
        for (const auto& group : s.byKind) panels.push_back(Describe(group, -4));
    }
    Json rainbow = Json::array();
    for (const auto& r : s.rainbow) {
        Json terms = Json::array();
        for (std::size_t i = 0; i < r.carries.size(); ++i)
            terms.push_back({catalog::rainbow[i].id, r.carries[i]});
        for (auto [id, count] : r.extra) terms.push_back({id, count});
        rainbow.push_back({{"kind", r.kind}, {"read", r.read}, {"colored", r.colored},
                           {"carries", std::move(terms)}});
    }
    result["rainbow"] = std::move(rainbow);
    return result.dump();
}

} // namespace kibo
