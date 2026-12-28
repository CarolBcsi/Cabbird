#pragma once

#include "protocol.hpp"

#include <libpq-fe.h>

#include <algorithm>
#include <array>
#include <cstdint>
#include <map>
#include <numeric>
#include <string>
#include <tuple>
#include <utility>
#include <vector>

namespace kibo::hatch {

// Values here are batch deltas, including negative corrections. Replacing
// an earlier report does not require rebuilding any other reporter's panels.
inline constexpr char saveGroups[] = R"sql(
INSERT INTO kibo_special.hatches AS h
    (region, source, game_day, egg, affix, species, panel, metrics, attributes)
SELECT $2, s, $1::date, e, a, p, k, m, x
FROM json_to_recordset($3::json) AS rows(s smallint,e int,a smallint,p int,k smallint,m bigint[],x bigint[])
ON CONFLICT (region, source, game_day, egg, affix, species, panel) DO UPDATE SET
    metrics = ARRAY(SELECT h.metrics[i] + EXCLUDED.metrics[i] FROM generate_series(1,40) AS i),
    attributes = CASE
        WHEN h.attributes IS NULL THEN EXCLUDED.attributes
        WHEN EXCLUDED.attributes IS NULL THEN h.attributes
        ELSE ARRAY(SELECT h.attributes[i] + EXCLUDED.attributes[i] FROM generate_series(1,60) AS i)
    END
)sql";

inline constexpr char saveQuantities[] = R"sql(
INSERT INTO kibo_special.quantities AS old(region,source,species,egg,affix,game_day,kind,quantity,reports)
SELECT $2,s,p,e,a,$1::date,k,n,r
FROM json_to_recordset($3::json) AS rows(s smallint,p int,e int,a smallint,k smallint,n bigint,r bigint)
ON CONFLICT (region,source,species,egg,affix,game_day,kind,quantity) DO UPDATE
    SET reports=old.reports+EXCLUDED.reports
)sql";

inline constexpr char saveTerms[] = R"sql(
INSERT INTO kibo_special.hatch_terms AS t
    (region, source, game_day, egg, affix, species, kind, trait, quantity, contributors)
SELECT $2, s, $1::date, e, a, p, k, id, n, r
FROM json_to_recordset($3::json) AS rows(s smallint,e int,a smallint,p int,k smallint,id int,n bigint,r int)
ON CONFLICT (region, source, egg, affix, species, game_day, kind, trait) DO UPDATE SET
    quantity = t.quantity + EXCLUDED.quantity, contributors = t.contributors + EXCLUDED.contributors
)sql";

using Key = std::array<int, 5>; // source, egg, affix, species, aptitude panel (-1 all)
using Term = std::pair<int, int>; // special type, trait (0 read, -1 colored, positive ID)
struct Support {
    std::int64_t quantity{};
    int reports{};
};

struct Group {
    std::array<std::int64_t, 40> m{}; // same layout as the field observation table
    std::array<std::int64_t, 60> attributes{};
    std::map<Term, Support> terms;

    void MergeReport(const Group& report, int sign) {
        // One daily report may mention several species, egg IDs or masks
        // inside the same subtotal. Count it just once, after combining.
        const auto& cells = report.m;
        const auto count = std::accumulate(cells.begin() + 3, cells.begin() + 9, std::int64_t{});
        m[1] += sign;
        if (count > cells[3]) m[2] += sign;
        for (std::size_t i = 3; i < 9; ++i) {
            m[i] += sign * cells[i];
            if (cells[i]) m[i + 6] += sign;
        }
        m[15 + static_cast<std::size_t>(std::min<std::int64_t>(count, 5))] += sign;
        if (count >= 5) {
            constexpr std::array limits{10, 15, 20, 30, 50, 100};
            const auto slot = std::upper_bound(limits.begin(), limits.end(), count) - limits.begin();
            m[33 + slot] += sign;
        }
        for (std::size_t i = 21; i < 33; ++i) m[i] += sign * cells[i];
        if (cells[31] || cells[32]) {
            for (std::size_t i = 0; i < attributes.size(); ++i)
                attributes[i] += sign * report.attributes[i];
        }
        for (const auto& [key, value] : report.terms) {
            auto& slot = terms[key];
            slot.quantity += sign * value.quantity;
            slot.reports += sign;
        }
    }
};

// The input is the server's canonical representation. Optional axes are
// already sparse and the wire-level checks ran before the 204 response.
inline void FoldRow(std::map<Key, Group>& report, const Json& row) {
    const int species = row[0], kind = row[2], n = row[3];
    const bool matched = row.size() == 8;
    const int source = matched ? -5 : row[1] == 6 ? -6 : -7;
    const int egg = matched ? row[7][0].get<int>() : 0;
    const int mask = matched ? row[7][1].get<int>() : -2;
    std::vector<std::pair<int, int>> grades, attributes, traits;
    if (row.size() >= 5) {
        for (std::size_t i = 0; i < row[4].size(); ++i) {
            const int amount = row[4][i];
            if (amount) grades.emplace_back(21 + static_cast<int>(i), amount);
        }
    }
    if (row.size() >= 6 && !row[5].empty()) {
        const auto& terms = row[5];
        traits.emplace_back(0, terms[0].get<int>());
        if (terms[1] != 0) traits.emplace_back(-1, terms[1].get<int>());
        for (const auto& term : terms[2]) traits.emplace_back(term[0].get<int>(), term[1].get<int>());
    }
    if (row.size() >= 7) {
        for (const auto& bin : row[6]) attributes.emplace_back(bin[0].get<int>(), bin[1].get<int>());
    }
    // Only materialize combinations actually received. An unmatched egg
    // never goes into the matched egg or affix denominators.
    const auto add = [&](int e, int a, int p, int panel) {
        Group& g = report[{source, e, a, p, panel}];
        g.m[3 + kind] += n;
        if (!grades.empty()) g.m[30] = 1;
        for (auto [i, amount] : grades) g.m[i] += amount;
        for (auto [i, amount] : attributes) {
            g.m[i < 6 ? 31 : 32] = 1;
            g.attributes[i] += amount;
        }
        if (panel == -1) {
            for (auto [id, amount] : traits) g.terms[{kind, id}].quantity += amount;
        }
    };
    for (int p : {0, species}) {
        for (int panel : {-1, kind}) {
            add(0, -2, p, panel);
            if (matched) {
                add(egg, -2, p, panel);
                add(0, mask, p, panel);
                add(egg, mask, p, panel);
            }
        }
    }
}

template <class Database>
void Apply(Database& db, const std::string& day, const std::string& region, const PGresult* input) {
    std::map<Key, Group> batch;
    std::map<std::tuple<int,int,int,int,int,std::int64_t>,int> quantities;
    const int added = std::stoi(PQgetvalue(input, 0, 1));
    for (int source : {-5, -6, -7}) batch[{source, 0, -2, 0, -1}].m[0] = added;
    auto flush = [&] {
        Json groups = Json::array(), terms = Json::array();
        auto send = [&](Json& rows, const char* query) {
            if (rows.empty()) return;
            db.Query(query, {day, region, rows.dump()});
            rows.clear();
        };
        const auto nonzero = [](const auto& cells) {
            return std::any_of(cells.begin(), cells.end(), [](std::int64_t v) { return v != 0; });
        };
        for (const auto& [key, delta] : batch) {
            const auto [s, e, a, p, k] = key;
            const bool attributes = nonzero(delta.attributes);
            if (attributes || nonzero(delta.m)) {
                Json entry = {{"s",s},{"e",e},{"a",a},{"p",p},{"k",k},{"m",delta.m}};
                if (attributes) entry["x"] = delta.attributes;
                groups.push_back(std::move(entry));
                if (groups.size() >= 512) send(groups, saveGroups);
            }
            for (const auto& [term, value] : delta.terms) {
                if (!value.quantity && !value.reports) continue;
                terms.push_back({{"s",s},{"e",e},{"a",a},{"p",p},{"k",term.first},{"id",term.second},
                                 {"n",value.quantity},{"r",value.reports}});
                if (terms.size() >= 1024) send(terms, saveTerms);
            }
        }
        send(groups, saveGroups);
        send(terms, saveTerms);
        Json bins=Json::array();
        for (const auto& [key,n]:quantities) if (n) {
            const auto& [s,e,a,p,k,count]=key;
            bins.push_back({{"s",s},{"e",e},{"a",a},{"p",p},{"k",k},{"n",count},{"r",n}});
            if (bins.size()>=512) send(bins,saveQuantities);
        }
        send(bins,saveQuantities);
        quantities.clear();
        batch.clear();
    };
    for (int i = 0; i < PQntuples(input); ++i) {
        if (PQgetisnull(input, i, 3)) continue;
        const int sign = std::stoi(PQgetvalue(input, i, 2));
        std::map<Key, Group> report;
        for (const auto& row : Json::parse(PQgetvalue(input, i, 3))) FoldRow(report, row);
        const bool detailed=PQgetvalue(input,i,7)[0]=='t';
        for (const auto& [key, group] : report) {
            batch[key].MergeReport(group, sign);
            const auto [s,e,a,p,panel]=key;
            if (panel!=-1 || !detailed) continue;
            std::int64_t total{};
            for (int k=0;k<6;++k) {
                const auto n=group.m[3+k];
                total+=n;
                if (n>=2) quantities[{s,e,a,p,k,n}]+=sign;
            }
            if (total>=5) quantities[{s,e,a,p,6,total}]+=sign;
        }
        if (batch.size() >= 8192) flush(); // bound memory, still inside the same transaction
    }
    flush();
}

} // namespace kibo::hatch
