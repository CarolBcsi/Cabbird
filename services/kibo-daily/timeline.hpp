#pragma once

#include "protocol.hpp"
#include <libpq-fe.h>

namespace kibo::timeline {

// The single publisher applies signed deltas in its existing transaction.
// Each daily block only contains nonempty [slot, amount, contributors] triples.
// Keep those sparse even after late arrivals and corrections.
inline constexpr char save[] = R"sql(
INSERT INTO kibo_special.hourly AS old (region,source,species,egg,affix,game_day,world,cells)
SELECT $2,s,p,e,a,$1::date,w,b
FROM json_to_recordset($3::json) AS entry(s smallint,p int,e int,a smallint,w smallint,b bigint[])
ON CONFLICT (region,source,species,egg,affix,game_day,world) DO UPDATE SET
    cells=ARRAY(
        SELECT unnest(ARRAY[c[i],sum(c[i+1])::bigint,sum(c[i+2])::bigint])
        FROM (SELECT old.cells || EXCLUDED.cells AS c) combined
        CROSS JOIN LATERAL generate_series(1,cardinality(c),3) i
        GROUP BY c[i] HAVING sum(c[i+2])<>0 ORDER BY c[i]
    )
)sql";

using Key = std::array<int,5>; // source, species, egg, affix, map (-1 all, 0 unspecified)
struct Cell {
    std::int64_t amount{};
    int reports{};
};
using Batch = std::map<Key, std::map<int, Cell>>;

template<class Database>
void Apply(Database& db, const std::string& day, const std::string& region, const PGresult* input) {
    Batch batch;
    const auto flush = [&] {
        Json blocks = Json::array();
        for (const auto& [key, cells] : batch) {
            Json bins = Json::array();
            for (const auto& [slot, change] : cells) {
                if (!change.amount && !change.reports) continue;
                bins.push_back(slot);
                bins.push_back(change.amount);
                bins.push_back(change.reports);
            }
            if (bins.empty()) continue;
            const auto [source,species,egg,affix,world] = key;
            blocks.push_back({{"s",source},{"p",species},{"e",egg},{"a",affix},{"w",world},{"b",std::move(bins)}});
        }
        if (!blocks.empty()) db.Query(save, {day, region, blocks.dump()});
        batch.clear();
    };
    for (int i=0; i<PQntuples(input); ++i) {
        if (PQgetisnull(input,i,4) && PQgetisnull(input,i,5)) continue;
        const int sign = std::stoi(PQgetvalue(input,i,2));
        std::map<Key,std::map<int,int>> report;
        std::set<std::pair<int,int>> covered;
        // Slots 0..20 hold three time bases by (six types + total). The
        // remaining slots track coverage and same-hour, same-map respawns.
        if (!PQgetisnull(input,i,5)) {
            for (const auto& row : Json::parse(PQgetvalue(input,i,5))) {
                const int world=row[0], hour=row[1], seconds=row[2];
                covered.emplace(world,hour);
                for (int w : {-1,world}) report[{-9,0,0,-2,w}][hour*24+21] += seconds;
            }
        }
        if (!PQgetisnull(input,i,4)) {
            for (const auto& row : Json::parse(PQgetvalue(input,i,4))) {
                const int pet=row[0], source=row[1], kind=row[2], egg=row[3], affix=row[4];
                const int world=row[5], hour=row[6], basis=row[7], n=row[8];
                const auto add = [&](int s,int e,int a,int w) {
                    const auto put = [&](int species) {
                        auto& cells = report[{s,species,e,a,w}];
                        cells[hour*24+basis*7+kind] += n;
                        cells[hour*24+basis*7+6] += n;
                        if (s==9 && covered.contains({world,hour})) cells[hour*24+22] += n;
                    };
                    put(0);
                    if (pet) put(pet);
                };
                if (source==6) {
                    add(egg ? -5 : -6,0,-2,-1);
                    if (egg) {
                        add(-5,egg,-2,-1);
                        add(-5,0,affix,-1);
                        add(-5,egg,affix,-1);
                    }
                } else {
                    for (int w : {-1,world}) {
                        add(source==3 ? 11 : source,0,-2,w);
                        if (source!=5) add(3,0,-2,w);
                    }
                }
            }
        }
        // Count one contribution for the hour even if several species or
        // multiple records from the same report fed the broader grouping.
        for (const auto& [key, cells] : report) {
            auto& dest = batch[key];
            for (auto [slot, amount] : cells) {
                dest[slot].amount += sign*amount;
                dest[slot].reports += sign;
            }
        }
        if (batch.size()>=2048) flush();
    }
    if (!batch.empty()) flush();
}

// Thresholds apply per server day, before combining days. Publish matching
// seconds for normalized rates only when that day's numerator is public or
// zero. A missing watch interval never counts as exposure.
inline constexpr char read[] = R"sql(
WITH blocks AS (
    SELECT game_day,world,cells FROM kibo_special.hourly
    WHERE region=$1 AND source=$2::smallint AND species=$3::int AND egg=$4::int AND affix=$5::smallint
      AND game_day <= $6::date AND ($7::int=0 OR game_day > $6::date-$7::int)
    UNION ALL
    SELECT game_day,world,cells FROM kibo_special.hourly
    WHERE $2::smallint=9 AND region=$1 AND source=-9 AND species=0 AND egg=0 AND affix=-2
      AND game_day <= $6::date AND ($7::int=0 OR game_day > $6::date-$7::int)
), slots AS MATERIALIZED (
    SELECT game_day,world,cells[i]::int/24 AS hour,cells[i]::int%24 AS slot,
           cells[i+1] AS amount,cells[i+2] AS reports
    FROM blocks CROSS JOIN LATERAL generate_series(1,cardinality(cells),3) i
), activity AS (
    SELECT world,hour,slot/7 AS basis,slot%7 AS kind,
        CASE WHEN min(reports)<$8::int AND slot%7<>6 THEN -1
             ELSE sum(amount) FILTER (WHERE reports>=$8::int) END AS n,
        sum(reports) FILTER (WHERE reports>=$8::int) AS support
    FROM slots WHERE slot<21 GROUP BY world,hour,slot
), coverage AS (
    SELECT a.world,a.hour,-1 AS basis,0 AS kind,sum(a.amount) AS n, sum(a.reports) AS support,
        sum(coalesce(b.amount,0)) FILTER (WHERE b.reports IS NULL OR b.reports>=$8::int) AS matched,
        sum(a.amount) FILTER (WHERE b.reports IS NULL OR b.reports>=$8::int) AS seconds
    FROM slots a LEFT JOIN slots b ON b.world=a.world AND b.hour=a.hour AND b.game_day=a.game_day AND b.slot=22
    WHERE a.slot=21 AND a.reports>=$8::int GROUP BY a.world,a.hour
)
SELECT world,hour,basis,kind,n,support,NULL,NULL FROM activity WHERE n IS NOT NULL
UNION ALL
SELECT * FROM coverage
ORDER BY 1,2,3,4
)sql";

template<class Database>
void Read(Database& db, Stats& stats, const std::string& minimum) {
    const auto& f = stats.filter;
    auto result = db.Query(read,{f.region,std::to_string(f.source==-2 ? 5 : f.source),std::to_string(f.species),
        std::to_string(f.egg),std::to_string(f.affix),f.day,std::to_string(f.period),minimum});
    std::array<std::int64_t,6> bins{};
    std::array<int,3> last{-1,-1,-1};
    for (int i=0; i<PQntuples(result.get()); ++i) {
        const auto value = [&](int col) {
            return PQgetisnull(result.get(),i,col) ? 0LL : std::stoll(PQgetvalue(result.get(),i,col));
        };
        const int world=static_cast<int>(value(0)), hour=static_cast<int>(value(1));
        const int basis=static_cast<int>(value(2)), kind=static_cast<int>(value(3));
        if (basis<0) {
            stats.watch.push_back({world,hour,value(4),value(5),value(6),value(7)});
            continue;
        }
        const std::array key{world,hour,basis};
        if (last!=key) { bins.fill(0); last=key; }
        if (kind==6) stats.hours.push_back({world,hour,basis,value(4),value(5),bins});
        else bins.at(kind)=value(4);
    }
}

} // namespace kibo::timeline
