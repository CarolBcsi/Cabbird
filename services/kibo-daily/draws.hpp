#pragma once
#include "protocol.hpp"
#include <libpq-fe.h>

namespace kibo::draw {

// Preserve the original 04:00 receipt and its -1 subtotal for retries and
// compatibility. Each hour belongs to exactly one civil date. -2 is the
// civil subtotal, -3 is mapped to -2 on the following date when writing.
// Deduplicate contributions independently for both sides of midnight.
using Key = std::array<int,5>; // type, pool, category, item, hour (-1 all)
using Metrics = std::array<std::int64_t,22>;

inline constexpr char save[] = R"sql(
INSERT INTO kibo_special.draws AS old (region,gacha,pool,category,item,game_day,hour,metrics)
SELECT $2,t,p,c,i,$1::date+(h=-3)::int,greatest(h,-2),m
FROM json_to_recordset($3::json) AS entry(t smallint,p int,c smallint,i int,h smallint,m bigint[])
ON CONFLICT (region,gacha,pool,category,item,game_day,hour) DO UPDATE SET
    metrics=ARRAY(SELECT old.metrics[n]+coalesce(EXCLUDED.metrics[n],0) FROM generate_subscripts(old.metrics,1) AS n)
)sql";

template<class Database>
void Apply(Database& db,const std::string& day,const std::string& region,const PGresult* input) {
    std::map<Key,Metrics> batch;
    // Only the -1 rows carry these extra counters. The original 22
    // metrics and the legacy -2 uncertainty flag retain their offsets.
    // Existing narrow rows stay narrow, so a partial upgrade cannot
    // mistake missing historical counts for zeros.
    std::map<Key,std::array<std::int64_t,2>> sides;
    const auto flush=[&] {
        Json rows=Json::array();
        const auto send=[&] {
            db.Query(save,{day,region,rows.dump()});
            rows.clear();
        };
        for (const auto& [key,m]:batch) {
            if (std::none_of(m.begin(),m.end(),[](std::int64_t n){return n!=0;})) continue;
            const auto [type,pool,category,item,hour]=key;
            rows.push_back({{"t",type},{"p",pool},{"c",category},{"i",item},{"h",hour},{"m",m}});
            if (hour==-1) {
                const auto split=sides[key];
                auto& metrics=rows.back()["m"];
                metrics.push_back(split[0]);
                metrics.push_back(split[1]);
            }
            if (rows.size()>=512) send();
        }
        if (!rows.empty()) send();
        batch.clear();
        sides.clear();
    };
    for (int i=0;i<PQntuples(input);++i) {
        if (PQgetisnull(input,i,6)) continue;
        const int sign=std::stoi(PQgetvalue(input,i,2));
        std::set<Key> seen;
        for (const auto& r:Json::parse(PQgetvalue(input,i,6))) {
            const int type=r[0],pool=r[1],category=r[2],item=r[3],rarity=r[4];
            const int featured=r[5],gap=r[6],hour=r[7],count=r[8];
            const std::int64_t n=sign*count;
            const auto add=[&](int t,int p,int c,int id) {
                for (int h:{-1,hour,hour<4 ? -3 : -2}) {
                    const Key key{t,p,c,id,h};
                    auto& m=batch[key];
                    if (seen.insert(key).second) {
                        m[0]+=sign;
                        if (h<-1) sides[{t,p,c,id,-1}][h==-3 ? 0 : 1]+=sign;
                    }
                    m[1]+=n;
                    m[2+rarity]+=n;
                    if (rarity==4 && type!=memoryType) {
                        m[8+featured]+=n;
                        m[10+std::min(10,(gap+9)/10)]+=n;
                        m[21]+=n*gap;
                    }
                }
            };
            for (const auto [t,p]:{std::pair{type,pool},std::pair{type,0},std::pair{0,0}}) {
                if (!t && type==memoryType) continue;
                add(t,p,0,0);
                add(t,p,category,0);
                add(t,p,category,item);
            }
        }
        if (batch.size()>=4096) flush();
    }
    if (!batch.empty()) flush();
}

// Reconstruct existing civil subtotals only from published hours. Do not
// replay payloads, change receipts or assume every hour came from a new
// report. A legacy split with indeterminate overlap is a lower bound.
inline const std::string legacyDates=[] {
    std::string q=R"sql(
WITH sides AS (
    SELECT h.region,h.gacha,h.pool,h.category,h.item,h.game_day,
           h.hour<4 AS early, max(h.metrics[1]) AS supporters,
           count(*) AS slots, ARRAY[
)sql";
    for (std::size_t i=2;i<=Metrics{}.size();++i) {
        if (i>2) q+=',';
        q+="sum(h.metrics["+std::to_string(i)+"])::bigint";
    }
    q+=R"sql(] AS volumes
    FROM kibo_special.draws h
    WHERE h.hour>=0 AND h.metrics[2]>0
    GROUP BY h.region,h.gacha,h.pool,h.category,h.item,h.game_day,h.hour<4
), pieces AS (
    SELECT h.region,h.gacha,h.pool,h.category,h.item,h.game_day+h.early::int AS date,
           CASE WHEN h.volumes[1]=t.metrics[2] THEN t.metrics[1] ELSE h.supporters END AS reports,
           h.volumes, (h.volumes[1]<>t.metrics[2] AND h.supporters<t.metrics[1] AND h.slots>1)::int AS uncertain
    FROM sides h JOIN kibo_special.draws t USING(region,gacha,pool,category,item,game_day)
    WHERE t.hour=-1
)
SELECT region,gacha,pool,category,item,date AS game_day, -2::smallint AS hour,
       ARRAY[sum(reports)::bigint)sql";
    for (std::size_t i=1;i<Metrics{}.size();++i)
        q+=",sum(volumes["+std::to_string(i)+"])::bigint";
    return q+R"sql(,max(uncertain)::bigint] AS metrics
FROM pieces GROUP BY region,gacha,pool,category,item,date
)sql";
}();

template<class Database>
bool HasDates(Database& db) {
    auto r=db.Query("SELECT EXISTS(SELECT 1 FROM kibo_special.draws WHERE hour=-2) "
                    "OR NOT EXISTS(SELECT 1 FROM kibo_special.draws WHERE hour>=0)");
    return PQgetvalue(r.get(),0,0)[0]=='t';
}

template<class Database>
void MigrateDates(Database& db) {
    if (HasDates(db)) return;
    db.Query("LOCK TABLE kibo_special.draws IN SHARE ROW EXCLUSIVE MODE");
    db.Query(("INSERT INTO kibo_special.draws (region,gacha,pool,category,item,game_day,hour,metrics) "+
              legacyDates).c_str());
}

// A read-only inspection of an older database uses the same calculation
// without migrating anything. For normal reads this is an indexed scan.
inline std::string Dates(bool ready) {
    return ready ? "SELECT * FROM kibo_special.draws WHERE hour=-2" : legacyDates;
}

// Require independent support at the selected day/hour/subject before
// combining periods. Always use the banner's full published volume as
// denominator, including days that did not produce this particular item.
inline std::string ReadQuery(bool ready) {
    std::string q=R"sql(
WITH clock AS (
    SELECT ((statement_timestamp() AT TIME ZONE 'UTC') +
           $9::int * interval '1 minute')::date-1 AS closed
), boundary AS (
    SELECT least(coalesce(NULLIF($2,'')::date,closed),closed) AS until, closed FROM clock
), dates AS NOT MATERIALIZED (
)sql"+Dates(ready)+R"sql(
), calendar AS NOT MATERIALIZED (
    SELECT region,gacha,pool,category,item,game_day,-1 AS hour,metrics FROM dates
    UNION ALL
    SELECT region,gacha,pool,category,item,game_day+(hour<4)::int,hour,metrics
    FROM kibo_special.draws WHERE region=$1 AND hour>=0
), scoped AS MATERIALIZED (
    -- The key guarantees just one category=0/item=0 total per pool,
    -- date and hour. Carry it along once, before filtering by subject.
    -- Rejoining both sides of the midnight projection can rescan every
    -- hourly row for every result, even for a one-day report.
    SELECT d.*,max(d.metrics[2]) FILTER (WHERE d.category=0 AND d.item=0)
               OVER (PARTITION BY d.gacha,d.pool,d.game_day,d.hour) AS denominator,
           d.gacha=$4::smallint AND d.pool=$5::int AS banner,
           d.category=$6::smallint AND d.item=$7::int AS subject
    FROM calendar d CROSS JOIN boundary
    WHERE d.region=$1 AND (d.gacha=32765)=($4::smallint=32765)
      AND d.game_day<=until AND ($3::int=0 OR d.game_day>until-$3::int)
      AND d.game_day>=coalesce(NULLIF($10,'')::date,'-infinity'::date)
      AND (d.hour=-1 OR (d.gacha=$4::smallint AND d.pool=$5::int))
      AND ((d.category=0 AND d.item=0)
        OR (d.gacha=$4::smallint AND d.pool=$5::int AND
             ((d.category=$6::smallint AND d.item=$7::int) OR
              (d.hour=-1 AND d.category>0 AND (d.item=0 OR $6::smallint=0 OR d.category=$6::smallint))))
        OR (d.hour=-1 AND d.category=$6::smallint AND d.item=$7::int AND d.gacha>0
            AND (d.pool=0 OR $4::smallint=0 OR d.gacha=$4::smallint)))
), totals AS (
    SELECT gacha,pool,hour,sum(metrics[2]) AS volume
    FROM scoped WHERE category=0 AND item=0 AND metrics[1]>=$8::int
    GROUP BY gacha,pool,hour
), visible AS (
    SELECT * FROM scoped
    WHERE denominator IS NOT NULL AND metrics[1]>=$8::int
), grouped AS (
    SELECT family,gacha,pool,category,item,hour,date,min(game_day) AS first_seen,max(game_day) AS last_seen,
           bool_or(coalesce(metrics[23],0)>0) AS lower_bound,
           sum(denominator) AS denominator,ARRAY[
)sql";
    for (std::size_t i=1;i<=Metrics{}.size();++i) {
        if (i>1) q+=',';
        q+="sum(metrics["+std::to_string(i)+"])";
    }
    q+=R"sql(] AS m
    FROM visible CROSS JOIN LATERAL (VALUES
        (0,banner AND subject AND hour=-1,NULL::date),
        (1,gacha>0 AND pool=0 AND subject AND hour=-1,NULL::date),
        (2,pool>0 AND subject AND hour=-1 AND ($4::smallint=0 OR gacha=$4::smallint),NULL::date),
        (3,banner AND category>0 AND item=0 AND hour=-1,NULL::date),
        (4,banner AND item>0 AND hour=-1 AND ($6::smallint=0 OR category=$6::smallint),NULL::date),
        (5,banner AND subject AND hour=-1,game_day),
        (6,banner AND subject AND hour>=0,NULL::date)
    ) AS groups(family,keep,date)
    WHERE keep GROUP BY family,gacha,pool,category,item,hour,date
), ranked AS (
    SELECT *,row_number() OVER(PARTITION BY family ORDER BY
       (item=$7::int AND pool=$5::int AND category=$6::smallint) DESC,
       m[2] DESC,gacha,pool,category,item) AS ordinal
    FROM grouped
), subjects AS (
    -- Use only the subjects selected for the response. Each spans two
    -- possibly clipped game days and zero or more complete game days.
    SELECT DISTINCT gacha,pool,category,item,first_seen,last_seen
    FROM ranked WHERE family<5 AND ordinal<=512 AND first_seen<last_seen AND $8::int=1
), portions AS (
    SELECT s.*,t.game_day,t.metrics[1] AS full_count,t.metrics[2] AS volume,
           CASE WHEN t.game_day<s.first_seen THEN t.metrics[23]
                WHEN t.game_day=s.last_seen THEN t.metrics[24]
                ELSE t.metrics[1] END AS exact_count
    FROM subjects s JOIN kibo_special.draws t USING (gacha,pool,category,item)
    WHERE t.region=$1 AND t.hour=-1 AND t.metrics[1]>0
      AND t.game_day BETWEEN s.first_seen-1 AND s.last_seen
), receipts AS (
    SELECT p.gacha,p.pool,p.category,p.item,p.first_seen,p.last_seen,
           sum(coalesce(p.exact_count,CASE WHEN e.volume=p.volume THEN p.full_count ELSE e.supporters END,0)) AS original,
           bool_or(p.exact_count IS NULL AND e.volume<>p.volume AND e.supporters<p.full_count AND e.slots>1) AS uncertain
    FROM portions p LEFT JOIN LATERAL (
        -- Historical rows lack counts for either side of midnight. Use
        -- the whole count only for a complete side, never sum hour counts.
        SELECT sum(h.metrics[2]) AS volume,max(h.metrics[1]) AS supporters,count(*) AS slots
        FROM kibo_special.draws h
        WHERE p.exact_count IS NULL AND h.region=$1 AND h.gacha=p.gacha AND h.pool=p.pool
          AND h.category=p.category AND h.item=p.item AND h.game_day=p.game_day
          AND h.hour>=0 AND (h.hour<4)=(p.game_day<p.first_seen) AND h.metrics[2]>0
    ) e ON true
    GROUP BY p.gacha,p.pool,p.category,p.item,p.first_seen,p.last_seen
)
SELECT until::text,closed::text,family,gacha,pool,category,item,hour,date::text,
       CASE WHEN family=5 THEN denominator ELSE volume END,array_to_json(m),first_seen::text,last_seen::text,lower_bound,
       CASE WHEN family>=5 OR first_seen=last_seen THEN m[1] ELSE original END,
       CASE WHEN family>=5 OR first_seen=last_seen THEN lower_bound ELSE coalesce(uncertain,false) END
FROM boundary LEFT JOIN ranked ON (family>=5 OR ordinal<=512)
LEFT JOIN totals USING(gacha,pool,hour)
LEFT JOIN receipts USING(gacha,pool,category,item,first_seen,last_seen)
ORDER BY family,date DESC,hour,m[2] DESC,gacha,pool,category,item
)sql";
    return q;
}
inline const auto read=ReadQuery(true);

template<class Database>
void Read(Database& db,Stats& stats,const std::string& minimum,int offset,bool ready) {
    auto& f=stats.filter;
    auto result=db.Query(ready ? read.c_str() : ReadQuery(false).c_str(),{f.region,f.day,std::to_string(f.period),std::to_string(f.gachaType),
        std::to_string(f.pool),std::to_string(f.category),std::to_string(f.item),minimum,std::to_string(offset),f.from});
    auto& s=stats.draws;
    for (int i=0;i<PQntuples(result.get());++i) {
        const auto get=[&](int column){return PQgetvalue(result.get(),i,column);};
        f.day=get(0);
        stats.lastClosedDay=get(1);
        if (PQgetisnull(result.get(),i,2)) continue;
        DrawGroup row;
        row.type=std::stoi(get(3));
        row.pool=std::stoi(get(4));
        row.category=std::stoi(get(5));
        row.item=std::stoi(get(6));
        row.hour=std::stoi(get(7));
        row.day=get(8);
        row.denominator=std::stoll(get(9));
        const auto m=Json::parse(get(10)).template get<Metrics>();
        row.reports=m[0];
        row.reportsLowerBound=get(13)[0]=='t';
        if (!PQgetisnull(result.get(),i,14)) row.sourceReports=std::stoll(get(14));
        row.sourceReportsLowerBound=get(15)[0]=='t';
        row.pulls=m[1];
        std::copy_n(m.begin()+2,5,row.rarity.begin());
        std::copy_n(m.begin()+7,3,row.featured.begin());
        std::copy_n(m.begin()+10,11,row.intervals.begin());
        row.gapSum=m[21];
        switch (std::stoi(get(2))) {
            case 0:s.total=row;break;
            case 1:s.types.push_back(row);break;
            case 2:
                row.firstObserved=get(11);
                row.lastObserved=get(12);
                s.pools.push_back(row);
                break;
            case 3:s.categories.push_back(row);break;
            case 4:s.items.push_back(row);break;
            case 5:s.days.push_back(row);break;
            case 6:s.hours.push_back(row);break;
        }
    }
}

} // namespace kibo::draw
