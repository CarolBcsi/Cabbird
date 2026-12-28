#pragma once
#include "protocol.hpp"
#include <libpq-fe.h>

namespace kibo::draw {

// Fold a report before adding it to the day. A report pulling N times on
// several banners still contributes just once to each relevant group.
using Key = std::array<int,5>; // type, pool, category, item, hour (-1 all)
using Metrics = std::array<std::int64_t,22>;

inline constexpr char save[] = R"sql(
INSERT INTO kibo_special.draws AS old (region,gacha,pool,category,item,game_day,hour,metrics)
SELECT $2,t,p,c,i,$1::date,h,m
FROM json_to_recordset($3::json) AS entry(t smallint,p int,c smallint,i int,h smallint,m bigint[])
ON CONFLICT (region,gacha,pool,category,item,game_day,hour) DO UPDATE SET
    metrics=ARRAY(SELECT old.metrics[n]+EXCLUDED.metrics[n] FROM generate_subscripts(old.metrics,1) AS n)
)sql";

template<class Database>
void Apply(Database& db,const std::string& day,const std::string& region,const PGresult* input) {
    std::map<Key,Metrics> batch;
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
            if (rows.size()>=512) send();
        }
        if (!rows.empty()) send();
        batch.clear();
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
                for (int h:{-1,hour}) {
                    const Key key{t,p,c,id,h};
                    auto& m=batch[key];
                    if (seen.insert(key).second) m[0]+=sign;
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

// Require independent support at the selected day/hour/subject before
// combining periods. Always use the banner's full published volume as
// denominator, including days that did not produce this particular item.
inline const std::string read=[] {
    std::string q=R"sql(
WITH clock AS (
    SELECT ((statement_timestamp() AT TIME ZONE 'UTC') +
           ($9::int-240) * interval '1 minute')::date-1 AS closed
), boundary AS (
    SELECT coalesce(NULLIF($2,'')::date,closed) AS until, closed FROM clock
), totals AS (
    SELECT d.gacha,d.pool,d.hour,sum(d.metrics[2]) AS volume
    FROM kibo_special.draws d CROSS JOIN boundary
    WHERE d.region=$1 AND (d.gacha=32765)=($4::smallint=32765) AND d.category=0 AND d.item=0 AND d.metrics[1]>=$8::int
      AND d.game_day<=until AND ($3::int=0 OR d.game_day>until-$3::int)
      AND d.game_day>=coalesce(NULLIF($10,'')::date,'-infinity'::date)
      AND (d.hour=-1 OR (d.gacha=$4::smallint AND d.pool=$5::int))
    GROUP BY d.gacha,d.pool,d.hour
), visible AS (
    SELECT d.*,ref.metrics[2] AS denominator,
           d.gacha=$4::smallint AND d.pool=$5::int AS banner,
           d.category=$6::smallint AND d.item=$7::int AS subject
    FROM kibo_special.draws d
    JOIN kibo_special.draws ref ON ref.region=d.region AND ref.game_day=d.game_day
      AND ref.gacha=d.gacha AND ref.pool=d.pool AND ref.hour=d.hour AND ref.category=0 AND ref.item=0
    CROSS JOIN boundary
    WHERE d.region=$1 AND (d.gacha=32765)=($4::smallint=32765) AND d.game_day<=until AND ($3::int=0 OR d.game_day>until-$3::int)
      AND d.game_day>=coalesce(NULLIF($10,'')::date,'-infinity'::date)
      AND d.metrics[1]>=$8::int
      AND ((d.gacha=$4::smallint AND d.pool=$5::int AND
             ((d.category=$6::smallint AND d.item=$7::int) OR
              (d.hour=-1 AND d.category>0 AND (d.item=0 OR $6::smallint=0 OR d.category=$6::smallint))))
        OR (d.hour=-1 AND d.category=$6::smallint AND d.item=$7::int AND d.gacha>0
            AND (d.pool=0 OR $4::smallint=0 OR d.gacha=$4::smallint)))
), grouped AS (
    SELECT family,gacha,pool,category,item,hour,date,min(game_day) AS first_seen,max(game_day) AS last_seen,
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
)
SELECT until::text,closed::text,family,gacha,pool,category,item,hour,date::text,
       CASE WHEN family=5 THEN denominator ELSE volume END,array_to_json(m),first_seen::text,last_seen::text
FROM boundary LEFT JOIN ranked ON (family>=5 OR ordinal<=512)
LEFT JOIN totals USING(gacha,pool,hour)
ORDER BY family,date DESC,(hour+20)%24,m[2] DESC,gacha,pool,category,item
)sql";
    return q;
}();

template<class Database>
void Read(Database& db,Stats& stats,const std::string& minimum,int offset) {
    auto& f=stats.filter;
    auto result=db.Query(read.c_str(),{f.region,f.day,std::to_string(f.period),std::to_string(f.gachaType),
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
