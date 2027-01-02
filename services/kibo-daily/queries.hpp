#pragma once

#include "archives.hpp"
#include "draws.hpp"
#include "web/catalog.hpp"

#include <string>

namespace kibo::sql {

// Only the application role owns this schema. The database's public API does
// not need USAGE on it. No PL/pgSQL functions, extensions or schedulers.
inline constexpr char schema[] = R"sql(
REVOKE ALL ON SCHEMA kibo_special FROM PUBLIC;
CREATE TABLE IF NOT EXISTS kibo_special.snapshots (
    game_day date NOT NULL,
    region text NOT NULL,
    token uuid NOT NULL,
    revision integer NOT NULL,
    payload text,
    receipt bytea,
    previous_payload text,
    previous_size integer,
    changed boolean NOT NULL DEFAULT true,
    PRIMARY KEY (game_day, region, token)
) WITH (toast_tuple_target = 512, fillfactor = 80);
ALTER TABLE kibo_special.snapshots ADD COLUMN IF NOT EXISTS receipt bytea, ALTER COLUMN payload DROP NOT NULL;
ALTER TABLE kibo_special.snapshots ADD COLUMN IF NOT EXISTS awaiting_close boolean NOT NULL DEFAULT false;
ALTER TABLE kibo_special.snapshots ADD COLUMN IF NOT EXISTS revisable boolean NOT NULL DEFAULT false;
-- An older folded revision did not contribute to the exact distribution.
-- On replacement only subtract a predecessor that was actually counted.
ALTER TABLE kibo_special.snapshots ADD COLUMN IF NOT EXISTS detailed boolean NOT NULL DEFAULT false;
CREATE TABLE IF NOT EXISTS kibo_special.quantities (
    region text NOT NULL, source smallint NOT NULL, species integer NOT NULL,
    egg integer NOT NULL, affix smallint NOT NULL, game_day date NOT NULL,
    kind smallint NOT NULL, quantity bigint NOT NULL, reports bigint NOT NULL,
    PRIMARY KEY (region,source,species,egg,affix,game_day,kind,quantity)
) WITH (fillfactor=85);
CREATE INDEX IF NOT EXISTS live_payloads ON kibo_special.snapshots(region, game_day, token)
    WHERE payload IS NOT NULL AND NOT changed;
CREATE INDEX IF NOT EXISTS pending ON kibo_special.snapshots(game_day, region, token) WHERE changed;
CREATE INDEX IF NOT EXISTS sealed ON kibo_special.snapshots(game_day, region, token) WHERE receipt IS NOT NULL;
-- Immutable chunks for closed reports. A token is still compared in full,
-- never by its one-byte lookup bucket. Later arrivals create new chunks.
CREATE TABLE IF NOT EXISTS kibo_special.cold_receipts (
    game_day date NOT NULL,
    region text NOT NULL,
    bucket smallint NOT NULL,
    part uuid NOT NULL,
    tokens uuid[] NOT NULL,
    revisions integer[] NOT NULL,
    fingerprints bytea[] NOT NULL,
    CHECK (cardinality(tokens)=cardinality(revisions) AND cardinality(tokens)=cardinality(fingerprints)),
    PRIMARY KEY (game_day, region, bucket, part)
);
CREATE TABLE IF NOT EXISTS kibo_special.budget (
    game_day date PRIMARY KEY,
    report_limit integer NOT NULL,
    byte_limit bigint NOT NULL,
    reports integer NOT NULL CONSTRAINT daily_reports CHECK (reports <= report_limit),
    bytes bigint NOT NULL CONSTRAINT daily_bytes CHECK (bytes <= byte_limit)
);
CREATE TABLE IF NOT EXISTS kibo_special.published (
    region text NOT NULL,
    source smallint NOT NULL,
    game_day date NOT NULL,
    species integer NOT NULL,
    -- Metrics 1..3 hold report totals, 4..21 type and frequency counts,
    -- 22..30 grades, 31..33 panel contributors and 34..40 the expanded tail.
    metrics bigint[] NOT NULL CHECK (cardinality(metrics) = 40),
    attributes bigint[] CHECK (cardinality(attributes) = 60),
    PRIMARY KEY (region, source, game_day, species)
) WITH (toast_tuple_target = 512, fillfactor = 85);
CREATE INDEX IF NOT EXISTS history ON kibo_special.published(region, source, species, game_day DESC);
CREATE INDEX IF NOT EXISTS latest_day ON kibo_special.published(region, game_day DESC) WHERE species=0;
CREATE TABLE IF NOT EXISTS kibo_special.rainbow (
    region text NOT NULL,
    source smallint NOT NULL,
    species integer NOT NULL,
    game_day date NOT NULL,
    kind smallint NOT NULL,
    trait integer NOT NULL,
    quantity bigint NOT NULL,
    contributors integer NOT NULL,
    PRIMARY KEY (region, source, species, game_day, kind, trait)
);
CREATE INDEX IF NOT EXISTS rainbow_expiry ON kibo_special.rainbow(game_day, region);
CREATE TABLE IF NOT EXISTS kibo_special.rosters (
    game_day date NOT NULL,
    region text NOT NULL,
    ids integer[] NOT NULL, -- retained for pre-budget installations
    PRIMARY KEY (game_day, region)
);
-- One bounded set for hatch groups and unlisted IDs. Real hatch masks
-- start at -1. With mask -2, egg=0 reserves a species and egg<0 reserves
-- the corresponding positive trait ID for that species.
-- One sparse set per real acquisition group. Talent zero records the
-- number of individuals with a complete, nonempty talent list.
CREATE TABLE IF NOT EXISTS kibo_special.weekly_species (
    region text NOT NULL, game_day date NOT NULL, species integer NOT NULL,
    kind smallint NOT NULL, quantity bigint NOT NULL,
    PRIMARY KEY (region, game_day, species, kind)
);
CREATE TABLE IF NOT EXISTS kibo_special.talents (
    region text NOT NULL, source smallint NOT NULL, game_day date NOT NULL,
    species integer NOT NULL, egg integer NOT NULL, affix smallint NOT NULL,
    kind smallint NOT NULL, talent integer NOT NULL, quantity bigint NOT NULL,
    PRIMARY KEY (region, source, game_day, species, egg, affix, kind, talent)
);
-- The zero job is the distinct count of complete initial readings in this
-- source group. No identifier or per-player history exists in this table.
CREATE TABLE IF NOT EXISTS kibo_special.labor (
    region text NOT NULL, source smallint NOT NULL, game_day date NOT NULL,
    species integer NOT NULL, egg integer NOT NULL, affix smallint NOT NULL,
    kind smallint NOT NULL, job smallint NOT NULL, score smallint NOT NULL, quantity bigint NOT NULL,
    PRIMARY KEY (region, source, game_day, species, egg, affix, kind, job, score)
);
CREATE TABLE IF NOT EXISTS kibo_special.hatch_keys (
    game_day date NOT NULL,
    region text NOT NULL,
    egg integer NOT NULL,
    affix smallint NOT NULL,
    species integer NOT NULL,
    PRIMARY KEY (game_day, region, egg, affix, species)
);
CREATE TABLE IF NOT EXISTS kibo_special.hatch_budget (
    game_day date PRIMARY KEY,
    key_limit integer NOT NULL,
    used integer NOT NULL CONSTRAINT daily_hatches CHECK (used <= key_limit)
);
CREATE TABLE IF NOT EXISTS kibo_special.hatches (
    region text NOT NULL,
    source smallint NOT NULL,
    game_day date NOT NULL,
    egg integer NOT NULL,
    affix smallint NOT NULL,
    species integer NOT NULL,
    panel smallint NOT NULL, -- -1 all, 0..5 aptitude by hatched type
    metrics bigint[] NOT NULL CHECK (cardinality(metrics) = 40),
    attributes bigint[] CHECK (cardinality(attributes) = 60),
    PRIMARY KEY (region, source, game_day, egg, affix, species, panel)
) WITH (toast_tuple_target = 512, fillfactor = 85);
CREATE INDEX IF NOT EXISTS hatch_history ON kibo_special.hatches
    (region, source, egg, affix, species, game_day DESC, panel);
CREATE INDEX IF NOT EXISTS hatch_eggs ON kibo_special.hatches
    (region, source, species, affix, game_day DESC) WHERE panel=-1 AND egg<>0;
CREATE INDEX IF NOT EXISTS hatch_affixes ON kibo_special.hatches
    (region, source, species, egg, game_day DESC) WHERE panel=-1 AND affix<>-2;
CREATE TABLE IF NOT EXISTS kibo_special.hatch_terms (
    region text NOT NULL,
    source smallint NOT NULL,
    game_day date NOT NULL,
    egg integer NOT NULL,
    affix smallint NOT NULL,
    species integer NOT NULL,
    kind smallint NOT NULL,
    trait integer NOT NULL,
    quantity bigint NOT NULL,
    contributors integer NOT NULL,
    PRIMARY KEY (region, source, egg, affix, species, game_day, kind, trait)
);
CREATE INDEX IF NOT EXISTS hatch_term_expiry ON kibo_special.hatch_terms(game_day, region);
-- A replacement may reverse a pre-feature snapshot. Mark participation
-- separately so it cannot subtract another report from the same cohort.
ALTER TABLE kibo_special.snapshots ADD COLUMN IF NOT EXISTS stars_folded boolean NOT NULL DEFAULT false;
ALTER TABLE kibo_special.snapshots ADD COLUMN IF NOT EXISTS discovery_folded boolean NOT NULL DEFAULT false;
CREATE TABLE IF NOT EXISTS kibo_special.discovery_credit (
    region text NOT NULL, game_day date NOT NULL, species int NOT NULL, kind smallint NOT NULL,
    quantity bigint NOT NULL, PRIMARY KEY(region,game_day,species,kind)
);
CREATE TABLE IF NOT EXISTS kibo_special.star_daily (
    game_day date NOT NULL, region text NOT NULL, initial integer NOT NULL,
    reports bigint NOT NULL, defeats bigint NOT NULL, renewed bigint NOT NULL,
    star_renewed bigint NOT NULL, with_renewal bigint NOT NULL, before_first bigint NOT NULL,
    PRIMARY KEY (region,game_day,initial)
);
CREATE TABLE IF NOT EXISTS kibo_special.field_daily (
    game_day date NOT NULL,
    region text NOT NULL,
    duration smallint NOT NULL, -- -2 paired windows, -1 all, 0..3 duration bands
    deaths smallint NOT NULL,   -- -1 all, 0..5 death bands
    metrics bigint[] NOT NULL CHECK (cardinality(metrics)=CASE WHEN duration=-2 THEN 4 ELSE 10 END),
    PRIMARY KEY (region, game_day, duration, deaths)
);
-- Old rows retain their original counts. Zero means no explicit two-pass receipts.
ALTER TABLE kibo_special.field_daily ADD COLUMN IF NOT EXISTS two_pass bigint NOT NULL DEFAULT 0;
-- One sparse block per day and query slice. Empty hours and missing species
-- cost no rows. No timestamps or report tokens are retained in this table.
CREATE TABLE IF NOT EXISTS kibo_special.hourly (
    region text NOT NULL,
    source smallint NOT NULL,
    species integer NOT NULL,
    egg integer NOT NULL,
    affix smallint NOT NULL,
    game_day date NOT NULL,
    world smallint NOT NULL,
    cells bigint[] NOT NULL CHECK (cardinality(cells)%3=0),
    PRIMARY KEY (region,source,species,egg,affix,game_day,world)
);
CREATE TABLE IF NOT EXISTS kibo_special.focus_daily (
    game_day date NOT NULL,
    region text NOT NULL,
    band smallint NOT NULL,
    species integer NOT NULL, -- 0 is the internal total across all targets
    -- reports, pairs, following, same, seen, reports exclusive to this target
    metrics bigint[] NOT NULL CHECK (cardinality(metrics)=6),
    PRIMARY KEY (region, game_day, band, species)
);
CREATE TABLE IF NOT EXISTS kibo_special.draws (
    region text NOT NULL,
    gacha smallint NOT NULL,
    pool int NOT NULL,
    category smallint NOT NULL,
    item int NOT NULL,
    game_day date NOT NULL,
    hour smallint NOT NULL,
    metrics bigint[] NOT NULL,
    PRIMARY KEY (region, gacha, pool, category, item, game_day, hour)
);
REVOKE ALL ON ALL TABLES IN SCHEMA kibo_special FROM PUBLIC;
)sql";

// The single-day hot path and bundled backfill use one prepared statement.
// A bundle is enclosed in a transaction by the caller. Lock in day order so
// overlapping uploads always touch the same daily budgets in the same order.
inline constexpr char save[] = R"sql(
WITH boundary AS MATERIALIZED (
    SELECT ((clock_timestamp() AT TIME ZONE 'UTC') +
           ($10::integer-240) * interval '1 minute')::date - 1 AS closed
), supplied AS (
    SELECT $1::date AS game_day, $3::uuid AS token, $4::int AS revision, $5::text AS payload, $8::json AS hatches
    UNION ALL
    SELECT * FROM json_to_recordset(NULLIF($12::text,'')::json)
        AS extra(game_day date, token uuid, revision integer, payload text, hatches json)
), admitted AS (
    SELECT * FROM supplied
    WHERE NOT EXISTS (
        SELECT 1 FROM supplied, boundary
        WHERE game_day < $11::date OR
              CASE WHEN $13::boolean THEN game_day <> closed + 1 ELSE game_day > closed END)
), archived AS (
    SELECT a.game_day, c.revisions[p]=a.revision AND
        c.fingerprints[p]=sha256(uuid_send(a.token)||convert_to(a.payload,'UTF8')) AS identical
    FROM admitted a JOIN kibo_special.cold_receipts c
        ON c.game_day=a.game_day AND c.region=$2 AND c.bucket=get_byte(sha256(uuid_send(a.token)),0)
    CROSS JOIN LATERAL (SELECT array_position(c.tokens,a.token) AS p) AS ordinal
    WHERE p IS NOT NULL
), written AS (
    -- An early snapshot stays out of the normal changed queue until rollover.
    INSERT INTO kibo_special.snapshots AS old
        (game_day, region, token, revision, payload, changed, awaiting_close, revisable)
    SELECT game_day, $2, token, revision, payload, NOT $13::boolean, $13::boolean, $14::boolean FROM admitted
    WHERE game_day NOT IN (SELECT game_day FROM archived) ORDER BY game_day
    ON CONFLICT (game_day, region, token) DO UPDATE SET
        previous_size = octet_length(old.payload),
        -- An unpublished draft has contributed nothing. Only a published
        -- version can be subtracted. Never debit an intermediate revision.
        previous_payload = CASE WHEN old.changed THEN old.previous_payload
                                WHEN old.awaiting_close THEN NULL
                                WHEN old.payload <> EXCLUDED.payload OR (old.revisable AND NOT EXCLUDED.awaiting_close)
                                    THEN old.payload END,
        changed = old.changed OR (NOT old.awaiting_close AND old.payload IS NOT NULL
                                  AND (old.payload <> EXCLUDED.payload OR
                                       (old.revisable AND NOT EXCLUDED.awaiting_close))),
        -- A final post seals the draft once it is published, including a
        -- replay after a lost 204 (the identical signed pair sums to zero).
        awaiting_close = old.awaiting_close OR (old.revisable AND NOT EXCLUDED.awaiting_close),
        revisable = old.revisable AND EXCLUDED.awaiting_close,
        revision = EXCLUDED.revision,
        payload = CASE WHEN old.payload IS NOT NULL THEN EXCLUDED.payload END
    WHERE (NOT EXCLUDED.awaiting_close OR old.revisable=EXCLUDED.revisable) AND (
           (old.payload IS NOT NULL AND old.revision < EXCLUDED.revision
            -- Only the original incremental journal can replace its own
            -- snapshot. Complete draw histories and legacy clients omit
            -- series. An omitted nonce cannot replace an existing one.
            AND (old.payload::jsonb->>'series') IS NOT DISTINCT FROM (EXCLUDED.payload::jsonb->>'series')
            AND (old.revisable OR (NOT old.awaiting_close AND old.game_day=(SELECT closed FROM boundary))))
        OR (old.revision = EXCLUDED.revision AND
            (old.payload = EXCLUDED.payload OR
             (old.payload IS NULL AND old.receipt = sha256(uuid_send(old.token)||convert_to(EXCLUDED.payload,'UTF8'))))))
    RETURNING game_day, previous_size, octet_length(payload) AS bytes
), status AS (
    SELECT CASE WHEN NOT EXISTS (SELECT 1 FROM admitted) THEN 422
                WHEN (SELECT count(*) FROM written)+(SELECT count(*) FROM archived WHERE identical)
                     <>(SELECT count(*) FROM supplied) THEN 409
                ELSE 204 END AS code
), added AS (
    INSERT INTO kibo_special.hatch_keys (game_day, region, egg, affix, species)
    SELECT game_day, $2, (g->>0)::int, (g->>1)::int, (g->>2)::int
    FROM written JOIN supplied USING (game_day) CROSS JOIN LATERAL json_array_elements(hatches) AS g
    WHERE bytes IS NOT NULL AND (SELECT code FROM status)=204
    ORDER BY 1, 3, 4, 5
    ON CONFLICT DO NOTHING RETURNING game_day
), reserved AS (
    INSERT INTO kibo_special.hatch_budget AS b (game_day, key_limit, used)
    SELECT game_day, $9::int, count(*) FROM added GROUP BY game_day ORDER BY game_day
    ON CONFLICT (game_day) DO UPDATE SET
        key_limit = greatest(b.used, EXCLUDED.key_limit), used = b.used + EXCLUDED.used
), accounted AS (
    INSERT INTO kibo_special.budget AS b (game_day, report_limit, byte_limit, reports, bytes)
    SELECT game_day, $6::int, $7::bigint, (previous_size IS NULL)::integer, bytes - coalesce(previous_size, 0)
    FROM written WHERE bytes IS NOT NULL AND (SELECT code FROM status)=204 ORDER BY game_day
    ON CONFLICT (game_day) DO UPDATE SET
        report_limit = greatest(b.reports, EXCLUDED.report_limit),
        byte_limit = greatest(b.bytes, EXCLUDED.byte_limit),
        reports = b.reports + EXCLUDED.reports, bytes = b.bytes + EXCLUDED.bytes
)
SELECT code FROM status
)sql";

inline constexpr char pending[] = R"sql(
WITH clocks AS MATERIALIZED (
    SELECT region, (statement_timestamp() AT TIME ZONE 'UTC') +
           (minutes-240) * interval '1 minute' AS shifted
    FROM unnest(ARRAY['jp','cn','global'],$1::integer[]) AS c(region,minutes)
), boundary AS (
    SELECT ceil(min(extract(epoch FROM least(
        date_trunc('day',shifted)+interval '1 day'-shifted,
        date_trunc('day',shifted+interval '4 hours')+interval '20 hours'-shifted))))::int AS wake
    FROM clocks
), work AS (
    SELECT game_day, region, game_day < shifted::date-1 AS expired,
           count(*) FILTER (WHERE changed OR awaiting_close) AS n
    FROM kibo_special.snapshots JOIN clocks USING (region)
    WHERE (game_day < shifted::date OR
          (game_day < (shifted+interval '4 hours')::date AND
           payload::jsonb ? 'draws' AND payload::jsonb->'rows'='[]'::jsonb
           AND NOT payload::jsonb ?| ARRAY['watch','field'])) AND (changed OR
          (payload IS NOT NULL AND NOT changed AND (awaiting_close OR (NOT revisable AND game_day < shifted::date-1))))
    GROUP BY game_day, region, shifted
), dates AS (
    SELECT w.*, coalesce(r.packed,false) AS packed
    FROM work w LEFT JOIN kibo_special.rosters r USING (game_day,region)
    UNION ALL
    -- Includes older databases upgraded after their last payload was erased,
    -- or a publisher interrupted between receipt cleanup and daily packing.
    SELECT game_day, region, true, 0, false
    FROM kibo_special.rosters r JOIN clocks USING (region)
    WHERE NOT packed AND game_day < shifted::date-1
      AND NOT EXISTS (SELECT 1 FROM work w WHERE w.game_day=r.game_day AND w.region=r.region)
)
SELECT game_day::text, dates.region, expired, n, wake, packed, game_day>=shifted::date AS rewards_only
FROM boundary LEFT JOIN dates ON true LEFT JOIN clocks ON dates.region=clocks.region
ORDER BY expired, game_day DESC, dates.region
)sql";

// Fold only changed reports. A correction subtracts the last accounted
// version, even after multiple replacements. The caller applies hatch deltas
// in this same transaction before committing the queue acknowledgement.
inline constexpr char weeklyCounts[] = R"sql(
SELECT species,kind,sum(quantity) FROM kibo_special.weekly_species
WHERE region=$1 AND game_day<=$2::date AND ($3::int=0 OR game_day>$2::date-$3::int)
  AND ($4::int=0 OR species=$4::int) AND quantity>0
GROUP BY species,kind ORDER BY species,kind
)sql";

inline constexpr char weeklyHighlights[] = R"sql(
SELECT days,species,sum(quantity) FROM kibo_special.weekly_species CROSS JOIN (VALUES (1),(7),(30)) p(days)
WHERE region=$1 AND game_day<=$2::date AND game_day>$2::date-30 AND game_day>$2::date-days AND quantity>0
GROUP BY days,species ORDER BY days,species
)sql";

inline constexpr char laborTotals[] = R"sql(
SELECT kind,job,score,sum(quantity) FROM kibo_special.labor
WHERE region=$1 AND (source=$2::int OR ($2::int=-2 AND source IN (1,5))
                     OR ($2::int=-3 AND source IN (-5,-6,-7) AND kind<>0)
                     OR ($2::int IN (2,6) AND kind<>0 AND
                         (($2::int=2 AND source=-7) OR ($2::int=6 AND source IN (-5,-6)))))
  AND ($3::int=0 OR species=$3::int) AND ($4::int=0 OR egg=$4::int) AND ($5::int=-2 OR affix=$5::int)
  AND game_day<=$6::date AND ($7::int=0 OR game_day>$6::date-$7::int) AND quantity>0
GROUP BY kind,job,score ORDER BY kind,job,score
)sql";

inline constexpr char laborHighlights[] = R"sql(
SELECT CASE WHEN source IN (1,5) THEN -2 ELSE source END AS topic,
       days,job,sum(quantity),sum(quantity*score),min(score),max(score)
FROM kibo_special.labor CROSS JOIN (VALUES (1),(7),(30)) p(days)
WHERE region=$1 AND game_day<=$2::date AND game_day>$2::date-30
      AND game_day>$2::date-days AND quantity>0 AND job>0
GROUP BY topic,days,job ORDER BY topic,days,job
)sql";

inline constexpr char talentTotals[] = R"sql(
SELECT kind,talent,sum(quantity) FROM kibo_special.talents
WHERE region=$1 AND (source=$2::int OR ($2::int=-2 AND source IN (1,5))
                     OR ($2::int=-3 AND source IN (-5,-6,-7) AND kind<>0)
                     OR ($2::int IN (2,6) AND kind<>0 AND
                         (($2::int=2 AND source=-7) OR ($2::int=6 AND source IN (-5,-6)))))
  AND ($3::int=0 OR species=$3::int) AND ($4::int=0 OR egg=$4::int) AND ($5::int=-2 OR affix=$5::int)
  AND game_day<=$6::date AND ($7::int=0 OR game_day>$6::date-$7::int) AND quantity>0
GROUP BY kind,talent ORDER BY kind, talent=0 DESC, sum(quantity) DESC, talent
)sql";

// Top entries per reporting window travel inside the existing cached digest.
inline constexpr char talentHighlights[] = R"sql(
WITH grouped AS (
    SELECT CASE WHEN source IN (1,5) THEN -2 ELSE source END AS topic,
           days, talent, sum(quantity) AS n
    FROM kibo_special.talents CROSS JOIN (VALUES (1),(7),(30)) p(days)
    WHERE region=$1 AND game_day<=$2::date AND game_day>$2::date-30
        AND game_day>$2::date-days AND quantity>0
    GROUP BY topic,days,talent
), ranked AS (
    SELECT *, row_number() OVER (PARTITION BY topic, days ORDER BY talent=0 DESC, n DESC, talent) AS sequence
    FROM grouped
)
SELECT topic, days, talent, n FROM ranked WHERE sequence<=4 ORDER BY topic,days,sequence
)sql";

// Run under the publisher lock. Re-fold only the requested published
// snapshots with retained evidence. Never edit receipts or a pending revision.
inline constexpr char recoverDiscoveries[] = R"sql(
UPDATE kibo_special.snapshots SET previous_payload=payload,changed=true
WHERE region='jp' AND game_day=DATE '2026-12-30' AND payload IS NOT NULL
  AND NOT discovery_folded AND NOT changed AND NOT awaiting_close AND detailed
  AND EXISTS (SELECT 1 FROM jsonb_array_elements(coalesce(payload::jsonb->'rows',payload::jsonb)) r
              WHERE r->>1='5' AND r->>2='4' AND r->>0 IN ('500043','500360'))
)sql";

inline constexpr char publish[] = R"sql(
WITH locked AS MATERIALIZED (
    SELECT token, payload, previous_payload, detailed, stars_folded, discovery_folded
    FROM kibo_special.snapshots
    WHERE game_day = $1::date AND region = $2 AND
          (changed OR (payload IS NOT NULL AND NOT changed AND awaiting_close))
          AND (NOT $5::boolean OR
               (payload::jsonb ? 'draws' AND payload::jsonb->'rows'='[]'::jsonb
                AND NOT payload::jsonb ?| ARRAY['watch','field']))
    ORDER BY token LIMIT $3::int FOR UPDATE
), picked AS MATERIALIZED (
    -- Bound raw bytes as well as report count. Compressed, many-row
    -- corrections can otherwise exceed the statement timeout as a batch.
    SELECT token, payload, previous_payload, detailed, stars_folded, discovery_folded
    FROM (
        SELECT *, sum(octet_length(payload) + coalesce(octet_length(previous_payload), 0))
                     OVER (ORDER BY token) AS bytes FROM locked
    ) sized WHERE bytes <= 2097152
), bodies AS (
    SELECT token, payload::jsonb AS payload, 1 AS sign, true AS detailed, true AS stars, true AS recover FROM picked
    UNION ALL
    SELECT token, previous_payload::jsonb, -1, detailed, stars_folded, discovery_folded FROM picked WHERE previous_payload IS NOT NULL
), credits AS MATERIALIZED (
    -- Minimum distinct encounters per report. A confirmed wild catch
    -- proves one discovery, never a particular wave, location or hour.
    SELECT token, sign, species, kind, sum(CASE WHEN src=5 THEN qty ELSE -qty END) AS n
    FROM bodies CROSS JOIN LATERAL (
        SELECT (r->>0)::int species,(r->>1)::int src,(r->>2)::int kind,(r->>3)::int qty
        FROM jsonb_array_elements(coalesce(payload->'rows',payload)) r
        WHERE r->>1 IN ('3','8','9','5') AND r->>2<>'0'
    ) items
    WHERE recover AND species>0
      AND ($1::date>DATE '2026-12-30' OR ($1::date=DATE '2026-12-30' AND $2='jp'
           AND kind=4 AND species IN (500043,500360)))
      AND NOT EXISTS (SELECT 1 FROM jsonb_array_elements(coalesce(payload->'rows',payload)) u
                      WHERE u->>0='0' AND u->>1 IN ('3','8','9') AND (u->>2)::int=kind)
    GROUP BY token,sign,species,kind HAVING sum(CASE WHEN src=5 THEN qty ELSE -qty END)>0
), credited AS (
    INSERT INTO kibo_special.discovery_credit AS c(region,game_day,species,kind,quantity)
    SELECT $2,$1::date,species,kind,sum(n*sign) FROM credits
    GROUP BY species,kind HAVING sum(n*sign)<>0
    ON CONFLICT(region,game_day,species,kind) DO UPDATE SET quantity=c.quantity+EXCLUDED.quantity
), inputs AS (
    SELECT token, coalesce(payload->'rows',payload) || coalesce(extra,'[]'::jsonb) AS payload,
           payload->'field' AS field, payload->'pairs' AS pairs, payload->'focus' AS focus,
           payload->'hours' AS hours, payload->'watch' AS watch, payload->'draws' AS draws,
           payload->'talents' AS talents, payload->'labor' AS labor,
           -- A draws-only report is not a zero Kibo report. Existing reports
           -- without draws keep their old denominator, including explicit zeros.
           (payload->'draws' IS NULL OR payload->'rows' <> '[]'::jsonb
             OR payload ? 'field' OR payload ? 'watch') AS kibo, sign, detailed, stars FROM bodies
    LEFT JOIN (SELECT token,sign,jsonb_agg(jsonb_build_array(species,3,kind,n)) extra
               FROM credits GROUP BY token,sign) additions USING(token,sign)
), per_report AS (
    SELECT sign, detailed, cells.*, n1+n2+n3+n4+n5 AS specials, n0+n1+n2+n3+n4+n5 AS matched
    FROM inputs CROSS JOIN LATERAL (
        SELECT scope AS source, coalesce(species, 0) AS species,
               coalesce(sum(qty) FILTER (WHERE kind=0 AND scope=10), 0) AS n0,
               coalesce(sum(qty) FILTER (WHERE kind=1), 0) AS n1,
               coalesce(sum(qty) FILTER (WHERE kind=2), 0) AS n2,
               coalesce(sum(qty) FILTER (WHERE kind=3), 0) AS n3,
               coalesce(sum(qty) FILTER (WHERE kind=4), 0) AS n4,
               coalesce(sum(qty) FILTER (WHERE kind=5), 0) AS n5,
               sum((grade->>0)::int) FILTER (WHERE scope<>-1) AS g0, sum((grade->>1)::int) FILTER (WHERE scope<>-1) AS g1,
               sum((grade->>2)::int) FILTER (WHERE scope<>-1) AS g2, sum((grade->>3)::int) FILTER (WHERE scope<>-1) AS g3,
               sum((grade->>4)::int) FILTER (WHERE scope<>-1) AS g4, sum((grade->>5)::int) FILTER (WHERE scope<>-1) AS g5,
               sum((grade->>6)::int) FILTER (WHERE scope<>-1) AS g6, sum((grade->>7)::int) FILTER (WHERE scope<>-1) AS g7,
               sum((grade->>8)::int) FILTER (WHERE scope<>-1) AS g8,
               bool_or(scope<>-1 AND grade->0 IS NOT NULL) AS read_grades,
               bool_or(scope<>-1 AND coalesce(first_slot<6, false)) AS read_crowns,
               bool_or(scope<>-1 AND coalesce(last_slot>=6, false)) AS read_axes
        FROM (
            SELECT (item->>0)::int AS species, (item->>1)::int AS source,
                   (item->>2)::int AS kind, (item->>3)::int AS qty,
                   CASE WHEN item->>1 IN ('1','5') THEN item->4 END AS grade,
                   CASE WHEN item->>1 IN ('1','5') THEN (item->6->0->>0)::int END AS first_slot,
                   CASE WHEN item->>1 IN ('1','5') THEN (item->6->-1->>0)::int END AS last_slot
            FROM jsonb_array_elements(payload) AS item
            WHERE item->>2<>'0' OR item->>1 IN ('1','5','7')
        ) AS entries
        CROSS JOIN LATERAL (VALUES
            (CASE WHEN source=7 THEN 10 WHEN kind=0 THEN -4 WHEN source IN (8,9) THEN 3 ELSE source END),
            (CASE WHEN source=3 THEN 11 WHEN source IN (8,9) THEN source
                  WHEN source=7 THEN CASE WHEN kind<>0 THEN 7 END WHEN kind<>0 THEN -1 END),
            (CASE WHEN kind<>0 AND source IN (1,5) THEN -2 WHEN source IN (2,6) THEN -3 END),
            (CASE WHEN kind<>0 AND source IN (1,5) THEN (CASE source WHEN 1 THEN 30 ELSE 50 END)+kind END),
            (CASE WHEN kind<>0 AND source IN (1,5) THEN 20+kind END)
        ) AS scopes(scope)
        WHERE scope IS NOT NULL
        GROUP BY scope, ROLLUP(species)
        -- A map marker may lack a species. Keep it in the report subtotal,
        -- never as a detail row at the same key as the ROLLUP subtotal.
        HAVING GROUPING(species)=1 OR species<>0
    ) AS cells
), exact_distribution AS (
    -- One input per report / source / species, after ROLLUP. The legacy
    -- frequency vector already contains totals 0..4. For single types,
    -- zeros and ones follow from the active and positive report counts.
    INSERT INTO kibo_special.quantities AS q (region,source,species,egg,affix,game_day,kind,quantity,reports)
    SELECT $2, source, species, 0, -2, $1::date, kind, qty, sum(sign)
    FROM per_report CROSS JOIN LATERAL (VALUES
        (6,matched),(0,n0),(1,n1),(2,n2),(3,n3),(4,n4),(5,n5)
    ) AS amounts(kind,qty)
    WHERE detailed AND source BETWEEN -3 AND 11 AND qty>=CASE WHEN kind=6 THEN 5 ELSE 2 END
    GROUP BY source, species, kind, qty HAVING sum(sign)<>0
    ORDER BY source, species, kind, qty
    ON CONFLICT (region,source,species,egg,affix,game_day,kind,quantity) DO UPDATE
        SET reports=q.reports+EXCLUDED.reports
), buckets AS (
    SELECT source, species,
           ARRAY[sum(sign), sum(sign * (specials>0)::int),
                 sum(sign*n0), sum(sign*n1), sum(sign*n2), sum(sign*n3), sum(sign*n4), sum(sign*n5),
                 sum(sign * (n0>0)::int), sum(sign * (n1>0)::int), sum(sign * (n2>0)::int),
                 sum(sign * (n3>0)::int), sum(sign * (n4>0)::int), sum(sign * (n5>0)::int),
                 sum(sign * (matched=0)::int), sum(sign * (matched=1)::int),
                 sum(sign * (matched=2)::int), sum(sign * (matched=3)::int),
                 sum(sign * (matched=4)::int), sum(sign * (matched>=5)::int),
                 coalesce(sum(sign*g0),0), coalesce(sum(sign*g1),0), coalesce(sum(sign*g2),0),
                 coalesce(sum(sign*g3),0), coalesce(sum(sign*g4),0), coalesce(sum(sign*g5),0),
                 coalesce(sum(sign*g6),0), coalesce(sum(sign*g7),0), coalesce(sum(sign*g8),0),
                 sum(sign*read_grades::int), sum(sign*read_crowns::int), sum(sign*read_axes::int),
                 sum(sign*(matched BETWEEN 5 AND 9)::int), sum(sign*(matched BETWEEN 10 AND 14)::int),
                 sum(sign*(matched BETWEEN 15 AND 19)::int), sum(sign*(matched BETWEEN 20 AND 29)::int),
                 sum(sign*(matched BETWEEN 30 AND 49)::int), sum(sign*(matched BETWEEN 50 AND 99)::int),
                 sum(sign*(matched>=100)::int)]::bigint[] AS measures
    FROM per_report GROUP BY source, species
), enrolled AS (
    -- Every accepted species must be folded, including late arrivals and
    -- corrections. Capacity is charged atomically on intake, not by
    -- discarding detail after acknowledging a report.
    INSERT INTO kibo_special.rosters AS r (game_day, region, ids)
    VALUES ($1::date, $2, '{}')
    ON CONFLICT DO NOTHING
), deltas AS (
    SELECT source, species, ARRAY[0::bigint] || measures AS metrics
    FROM buckets WHERE species<>0
    UNION ALL
    SELECT s, 0, ARRAY[n] || coalesce(measures, array_fill(0::bigint, ARRAY[39]))
    FROM (SELECT sum(sign) AS n FROM inputs WHERE kibo) AS size CROSS JOIN generate_series(-4,11) AS s
    LEFT JOIN buckets ON source = s AND species = 0 WHERE n IS NOT NULL
), bins AS (
    -- Histograms are additive like quantities. Keep their sparse payload
    -- separate from the per-report distinct counts and the five special types.
    SELECT scope AS source, coalesce(species,0) AS species, (bin->>0)::int AS slot,
           sum(sign * (bin->>1)::int) AS amount
    FROM (
        SELECT sign, (item->>0)::int AS species, (item->>1)::int AS source,
               (item->>2)::int AS kind, item->6 AS attributes
        FROM inputs CROSS JOIN LATERAL jsonb_array_elements(payload) AS item
        WHERE item->6 IS NOT NULL AND item->>1 IN ('1','5')
    ) AS metadata
    CROSS JOIN LATERAL (VALUES
        (CASE WHEN kind=0 THEN -4 ELSE source END),
        (CASE WHEN kind<>0 THEN -2 END),
        (CASE WHEN kind<>0 THEN (CASE source WHEN 1 THEN 30 ELSE 50 END)+kind END),
        (CASE WHEN kind<>0 THEN 20+kind END)
    ) AS scopes(scope)
    CROSS JOIN LATERAL jsonb_array_elements(attributes) AS bin
    WHERE scope IS NOT NULL
    GROUP BY scope, slot, ROLLUP(species)
), histograms AS (
    SELECT source, species, jsonb_object_agg(slot, amount) AS amounts
    FROM bins GROUP BY source, species
), recorded AS (
    INSERT INTO kibo_special.published AS p (game_day, region, source, species, metrics, attributes)
    SELECT $1::date, $2, source, species, metrics,
        CASE WHEN amounts IS NOT NULL THEN ARRAY(
            SELECT coalesce((amounts->>i::text)::bigint,0) FROM generate_series(0,59) AS i
        ) END
    FROM deltas LEFT JOIN histograms USING (source, species) ORDER BY source, species
    ON CONFLICT (region, source, game_day, species) DO UPDATE SET
        metrics = ARRAY(SELECT p.metrics[i] + EXCLUDED.metrics[i] FROM generate_series(1,40) AS i),
        attributes = CASE
            WHEN p.attributes IS NULL THEN EXCLUDED.attributes
            WHEN EXCLUDED.attributes IS NULL THEN p.attributes
            ELSE ARRAY(SELECT p.attributes[i] + EXCLUDED.attributes[i] FROM generate_series(1,60) AS i)
        END
), rainbow_reports AS (
    -- 0 = number fully read, -1 = number with a rainbow factor. One
    -- contributor per report and cell, even across sources and species.
    SELECT token, sign, scope AS source, coalesce(species, 0) AS species, kind, trait, sum(n) AS qty
    FROM (
        SELECT token, sign, (item->>0)::int AS species, (item->>1)::int AS source,
               (item->>2)::int AS kind, item->5 AS info
        FROM inputs CROSS JOIN LATERAL jsonb_array_elements(payload) AS item
        WHERE item->5->0 IS NOT NULL AND item->>1 IN ('1','5')
    ) AS metadata
    CROSS JOIN LATERAL (VALUES
        (source), (-2)
    ) AS scopes(scope)
    CROSS JOIN LATERAL (
        SELECT 0 AS trait, (info->>0)::int AS n
        UNION ALL SELECT -1, (info->>1)::int
        UNION ALL SELECT (pair->>0)::int, (pair->>1)::int FROM jsonb_array_elements(info->2) AS pair
    ) AS factors
    WHERE scope IS NOT NULL AND n > 0
    GROUP BY token, sign, scope, kind, trait, ROLLUP(species)
), rainbow_written AS (
    INSERT INTO kibo_special.rainbow AS r (region, source, species, game_day, kind, trait, quantity, contributors)
    SELECT $2, source, species, $1::date, kind, trait, sum(sign * qty), sum(sign)
    FROM rainbow_reports
    GROUP BY source, species, kind, trait ORDER BY source, species, kind, trait
    ON CONFLICT (region, source, species, game_day, kind, trait) DO UPDATE SET
        quantity = r.quantity + EXCLUDED.quantity,
        contributors = r.contributors + EXCLUDED.contributors
)sql" R"sql(), weekly_written AS (
    -- Confirmed wild catches only. A map sighting or hatch cannot consume a
    -- weekly spawn. New species can be added independently of variant types.
    INSERT INTO kibo_special.weekly_species AS dest(region,game_day,species,kind,quantity)
    SELECT $2,$1::date,(item->>0)::int,(item->>2)::int,sum(sign*(item->>3)::int)
    FROM inputs CROSS JOIN LATERAL jsonb_array_elements(payload) item
    WHERE item->>1='5' AND item->>0 IN ('500220','500313')
    GROUP BY 3,4 HAVING sum(sign*(item->>3)::int)<>0 ORDER BY 3,4
    ON CONFLICT (region, game_day, species, kind)
    DO UPDATE SET quantity = dest.quantity + EXCLUDED.quantity
), talent_values AS (
    SELECT CASE WHEN g->>1='6' THEN CASE WHEN g->>3='0' THEN -6 ELSE -5 END
                WHEN g->>1='2' THEN -7 WHEN g->>2='0' THEN -4 ELSE (g->>1)::int END AS source,
           (g->>0)::int AS species, (g->>3)::int AS egg, (g->>4)::int AS affix,
           (g->>2)::int AS kind, t.id, sign * t.qty AS n
    FROM inputs CROSS JOIN LATERAL jsonb_array_elements(talents) g
    CROSS JOIN LATERAL (
        SELECT 0 AS id, (g->>5)::int AS qty
        UNION ALL SELECT (v->>0)::int, (v->>1)::int FROM jsonb_array_elements(g->6) v
    ) t
), talent_written AS (
    INSERT INTO kibo_special.talents AS dest (region,source,game_day,species,egg,affix,kind,talent,quantity)
    SELECT $2, source, $1::date, species, egg, affix, kind, id, sum(n)
    FROM talent_values GROUP BY source, species, egg, affix, kind, id HAVING sum(n)<>0
    ORDER BY source, species, egg, affix, kind, id
    ON CONFLICT (region, source, game_day, species, egg, affix, kind, talent)
    DO UPDATE SET quantity = dest.quantity + EXCLUDED.quantity
), labor_values AS (
    SELECT CASE WHEN g->>1='6' THEN CASE WHEN g->>3='0' THEN -6 ELSE -5 END
                WHEN g->>1='2' THEN -7 WHEN g->>2='0' THEN -4 ELSE (g->>1)::int END AS source,
           (g->>0)::int AS species,(g->>3)::int AS egg,(g->>4)::int AS affix,
           (g->>2)::int AS kind, t.job, t.score, sign * t.qty AS n
    FROM inputs CROSS JOIN LATERAL jsonb_array_elements(labor) g
    CROSS JOIN LATERAL (
        SELECT 0 AS job, 0 AS score, (g->>5)::int AS qty
        UNION ALL SELECT (v->>0)::int, (v->>1)::int, (v->>2)::int FROM jsonb_array_elements(g->6) v
    ) t
), labor_written AS (
    INSERT INTO kibo_special.labor AS dest (region,source,game_day,species,egg,affix,kind,job,score,quantity)
    SELECT $2, source, $1::date, species, egg, affix, kind, job, score, sum(n)
    FROM labor_values GROUP BY source, species, egg, affix, kind, job, score HAVING sum(n)<>0
    ORDER BY source, species, egg, affix, kind, job, score
    ON CONFLICT (region, source, game_day, species, egg, affix, kind, job, score)
    DO UPDATE SET quantity = dest.quantity + EXCLUDED.quantity
), star_sample AS (
    SELECT sign, initial, star_renewed, (field->>1)::int AS defeats,
           (field->>6)::int AS renewed, (field->>2)::int AS before_first
    FROM inputs CROSS JOIN LATERAL (
        SELECT coalesce(sum((v->>3)::int) FILTER (WHERE v->>1='8'),0)::int AS initial,
               coalesce(sum((v->>3)::int) FILTER (WHERE v->>1='9'),0)::int AS star_renewed
        FROM jsonb_array_elements(payload) v WHERE v->>2='4'
    ) counts
    WHERE stars AND field IS NOT NULL AND (field->>5)::int=0
), star_written AS (
    INSERT INTO kibo_special.star_daily AS t
        (game_day,region,initial,reports,defeats,renewed,star_renewed,with_renewal,before_first)
    SELECT $1::date,$2,initial,sum(sign),sum(sign*defeats),sum(sign*renewed),
           sum(sign*star_renewed),sum(sign*(renewed>0)::int),sum(sign*greatest(0,before_first))
    FROM star_sample GROUP BY initial ORDER BY initial
    ON CONFLICT (region,game_day,initial) DO UPDATE SET
        reports=t.reports+EXCLUDED.reports, defeats=t.defeats+EXCLUDED.defeats,
        renewed=t.renewed+EXCLUDED.renewed, star_renewed=t.star_renewed+EXCLUDED.star_renewed,
        with_renewal=t.with_renewal+EXCLUDED.with_renewal, before_first=t.before_first+EXCLUDED.before_first
), field_samples AS (
    SELECT sign, CASE WHEN field->>7='2' THEN sign ELSE 0 END AS two_pass, (field->>0)::int AS minutes, (field->>1)::int AS deaths,
           (field->>2)::int AS before_first, (field->>3)::int AS after_death,
           (field->>4)::int AS initial, (field->>5)::int AS later, (field->>6)::int AS renewed,
           width_bucket((field->>0)::int, ARRAY[0,15,60,180])-1 AS duration,
           width_bucket((field->>1)::int, ARRAY[0,1,10,50,100,300])-1 AS band
    FROM inputs WHERE field IS NOT NULL
), field_delta AS (
    -- At most one field record per report. Compute marginal and crossed
    -- groups before applying the disclosure threshold separately per day.
    SELECT coalesce(duration,-1) AS duration, coalesce(band,-1) AS band,
           ARRAY[sum(sign), sum(sign*minutes), sum(sign*deaths), sum(sign*initial),
                 sum(sign*later), sum(sign*renewed), sum(sign*(renewed>0)::int),
                 sum(sign*(after_death>0)::int), sum(sign*after_death),
                 sum(sign*greatest(0,before_first))] AS metrics, sum(two_pass) AS two_pass
    FROM field_samples GROUP BY CUBE(duration,band) HAVING count(*)>0
    UNION ALL
    -- A paired-window row is unique per report and band. Several windows
    -- from the same report still contribute only one unit of support.
    SELECT -2, (item->>0)::int,
           ARRAY[sum(sign),sum(sign*(item->>1)::int),sum(sign*(item->>2)::int),sum(sign*(item->>3)::int)], 0
    FROM inputs CROSS JOIN LATERAL jsonb_array_elements(pairs) AS item
    GROUP BY (item->>0)::int
), field_written AS (
    INSERT INTO kibo_special.field_daily AS f (game_day,region,duration,deaths,metrics,two_pass)
    SELECT $1::date, $2, duration, band, metrics, two_pass FROM field_delta ORDER BY duration,band
    ON CONFLICT (region,game_day,duration,deaths) DO UPDATE SET
        two_pass=f.two_pass+EXCLUDED.two_pass,
        metrics=ARRAY(SELECT f.metrics[i]+EXCLUDED.metrics[i] FROM generate_subscripts(f.metrics,1) AS i)
), focus_delta AS (
    SELECT (item->>0)::int AS species, (item->>1)::int AS band,
           ARRAY[sum(sign*((item->>2)::int>0)::int),sum(sign*(item->>2)::int),
                 sum(sign*(item->>3)::int),sum(sign*(item->>4)::int),
                 sum(sign*(item->>5)::int),sum(sign*(item->>6)::int)] AS metrics
    FROM inputs CROSS JOIN LATERAL jsonb_array_elements(focus) AS item
    GROUP BY (item->>0)::int,(item->>1)::int
), focus_written AS (
    INSERT INTO kibo_special.focus_daily AS f (game_day,region,band,species,metrics)
    SELECT $1::date, $2, band, species, metrics FROM focus_delta
    ORDER BY band,species
    ON CONFLICT (region,game_day,band,species) DO UPDATE SET
        metrics=ARRAY(SELECT f.metrics[i]+EXCLUDED.metrics[i] FROM generate_subscripts(f.metrics,1) AS i)
), cleared AS (
    UPDATE kibo_special.snapshots AS s SET detailed=true, stars_folded=true, discovery_folded=true, changed=false, awaiting_close=false, previous_payload=NULL, previous_size=NULL,
        receipt=CASE WHEN NOT s.revisable AND ($4::boolean OR s.awaiting_close)
                     THEN sha256(uuid_send(s.token)||convert_to(s.payload,'UTF8')) END,
        payload=CASE WHEN s.revisable OR (NOT $4::boolean AND NOT s.awaiting_close) THEN s.payload END
    WHERE s.game_day = $1::date AND s.region = $2 AND s.token = ANY(ARRAY(SELECT token FROM picked))
    RETURNING 1
)
SELECT (SELECT count(*) FROM cleared), (SELECT coalesce(sum(sign),0) FROM inputs WHERE kibo), h.sign, h.rows, h.hours, h.watch, h.draws, h.detailed
FROM (SELECT 1) AS root LEFT JOIN (
    SELECT sign, eggs.rows, hours, watch, draws, detailed
    FROM inputs CROSS JOIN LATERAL (
        SELECT json_agg(item) AS rows FROM jsonb_array_elements(payload) AS item
        WHERE item->>1 IN ('2','6')
    ) AS eggs
    WHERE eggs.rows IS NOT NULL OR hours IS NOT NULL OR watch IS NOT NULL OR draws IS NOT NULL
) AS h ON true
)sql";

// Replace each folded report with a receipt in the same unique row. A
// concurrent retry can never see a gap between deletion and deduplication.
// Keep private aggregate cells: historical arrivals may lift their support.
inline constexpr char expire[] = R"sql(
WITH folded AS (
    SELECT ctid AS row_id FROM kibo_special.snapshots
    WHERE game_day=$1::date AND region=$2 AND payload IS NOT NULL AND NOT changed AND NOT awaiting_close AND NOT revisable
    ORDER BY token LIMIT 4096 FOR UPDATE
)
UPDATE kibo_special.snapshots s SET
    receipt=sha256(uuid_send(s.token)||convert_to(s.payload,'UTF8')),
    payload=NULL, previous_size=NULL
WHERE s.ctid=ANY(ARRAY(SELECT row_id FROM folded))
)sql";

inline constexpr char coldDays[] = R"sql(
SELECT game_day::text, region FROM kibo_special.snapshots WHERE receipt IS NOT NULL
GROUP BY game_day,region HAVING count(*) >= $1::integer ORDER BY game_day,region
)sql";

// Only the publisher holding an exclusive lock on this date can move
// receipts. A failed insert restores the original rows in this transaction.
inline constexpr char compact[] = R"sql(
WITH moved AS (
    DELETE FROM kibo_special.snapshots s
    -- These physical identifiers are held under row locks for this one
    -- statement. A TID scan avoids a large self-join while estimates lag
    -- behind the first day's burst of newly sealed receipts.
    WHERE s.ctid=ANY(ARRAY(
        SELECT ctid FROM kibo_special.snapshots
        WHERE game_day=$1::date AND region=$2 AND receipt IS NOT NULL
        ORDER BY token LIMIT 16384 FOR UPDATE
    ))
    RETURNING token,revision,receipt
), packed AS (
    INSERT INTO kibo_special.cold_receipts (game_day,region,bucket,part,tokens,revisions,fingerprints)
    SELECT $1::date,$2,get_byte(sha256(uuid_send(token)),0),min(token::text)::uuid,
           array_agg(token ORDER BY token),array_agg(revision ORDER BY token),array_agg(receipt ORDER BY token)
    FROM moved GROUP BY 3
)
SELECT count(*) FROM moved
)sql";

// Shared public daily and period layout for observations and hatches.
inline void AppendMetrics(std::string& query) {
    // Use native sums per column. Unnesting all 100 cells would multiply
    // the number of rows read for every all-time dashboard request.
    for (int i = 2; i <= 40; ++i) {
        const auto value = "m[" + std::to_string(i) + "]";
        if (i >= 31 && i <= 33) {
            // A single masked day also masks its period. Otherwise
            // subtracting other periods could reveal that day's values.
            query += ",max(CASE WHEN " + value + "<>0 AND " + value + "<$6::int THEN 1 ELSE 0 END)";
        } else {
            query += ",sum(" + value + ")";
        }
    }
    query += "] || CASE WHEN bool_or(cardinality(m)>40) THEN ARRAY[";
    for (int i = 41; i <= 100; ++i) {
        if (i != 41) query += ',';
        query += "coalesce(sum(m[" + std::to_string(i) + "]),0)";
    }
    query += "] ELSE ARRAY[]::numeric[] END AS data";
}

// The ID list is compiled into this binary. Include its decimal integers
// once in the prepared statement rather than resending them for each filter.
// Request data always goes through the separate libpq parameters.
inline std::string CatalogIds(const auto& rows) {
    std::string ids = "{";
    for (const auto& row : rows) {
        if (ids.size() > 1) ids += ',';
        ids += std::to_string(row.id);
    }
    return ids + "}";
}

inline std::string ReadPrefix() {
    return "WITH catalog AS (SELECT unnest('" + CatalogIds(catalog::names) + "'::int[]) AS id),"
           "labels AS (SELECT unnest('" + CatalogIds(catalog::rainbow) + "'::int[]) AS id),";
}

// Keep read/colored totals and all named IDs first. Limit an untrusted
// stream of new, currently unlabeled IDs without losing them in storage.
inline constexpr char rankFactors[] = R"sql(
), ranked_factors AS (
    SELECT *, row_number() OVER (PARTITION BY kind ORDER BY
        (trait<=0) DESC, (trait IN (SELECT id FROM labels)) DESC, n DESC, trait) AS slot
    FROM factors
), results AS (
)sql";

// Hold the denominator once per (day, region, source), including empty
// reports. Hide low-support cells before aggregating periods or species.
inline const std::string read = [] {
    std::string query = ReadPrefix() + R"sql(
clock AS (
    SELECT ((statement_timestamp() AT TIME ZONE 'UTC') +
            ($9::int-240) * interval '1 minute')::date-1 AS closed
), boundary AS (
    SELECT coalesce(NULLIF($3, '')::date, closed) AS until, closed FROM clock
), days AS MATERIALIZED (
    -- Read one indexed root per day first. A one-day dashboard should not
    -- join the full history of every species before checking its date.
    SELECT game_day, source, metrics[1] AS reports,
           ($5::int=0 OR game_day>(SELECT until FROM boundary)-$5::int) AS in_period
    FROM kibo_special.published
    WHERE region=$1 AND species=0 AND metrics[1] >= $6::int
      AND (source=$2::smallint OR ($2::smallint<>-4 AND source IN (-2,3,5,7,9,10)))
      AND game_day <= (SELECT until FROM boundary)
      AND ($5::int=0 OR game_day>(SELECT until FROM boundary)-30)
), visible AS (
    SELECT d.game_day, d.source, p.species, p.metrics || p.attributes AS m, d.reports
    FROM days d CROSS JOIN LATERAL (
        -- Trend and comparison cards need the selected species only.
        SELECT species, metrics, attributes FROM kibo_special.all_wild
        WHERE region=$1 AND source=d.source AND game_day=d.game_day AND species=$4::int
          AND (d.source=$2::smallint OR d.in_period)
        UNION ALL
        -- Only the active source and requested period need the full list.
        SELECT species, metrics, attributes FROM kibo_special.all_wild
        WHERE $8::boolean AND d.in_period AND d.source=$2::smallint AND region=$1
          AND source=$2::smallint AND game_day=d.game_day AND species<>$4::int
    ) p
    WHERE p.metrics[2] >= $6::int OR (p.species=0 AND d.source<>-4 AND p.metrics[2]=0)
    UNION ALL
    -- A species can have a catch but no scan. Use published days as
    -- denominators only when no suppression can hide a missing row.
    SELECT d.game_day,d.source,$4::int,array_fill(0::bigint,ARRAY[40]),d.reports
    FROM days d
    WHERE $4::int>0 AND $6::int=1 AND d.source<>-4 AND (d.source=$2::smallint OR d.in_period)
      AND EXISTS (SELECT 1 FROM days j JOIN kibo_special.all_wild a
                  ON a.game_day=j.game_day AND a.source=j.source
                  WHERE j.in_period AND a.region=$1 AND a.species=$4::int AND a.metrics[2]>0)
      AND NOT EXISTS (SELECT 1 FROM kibo_special.all_wild p
                      WHERE p.region=$1 AND p.source=d.source AND p.game_day=d.game_day
                        AND p.species=$4::int AND p.metrics[2]>0)
    UNION ALL
    -- Private by-kind capture groups have no all-species row. A group
    -- with a contributing report also has a report that day.
    SELECT game_day, source, species, metrics || attributes, 0::bigint
    FROM kibo_special.all_wild
    WHERE $7::int<>0 AND region=$1 AND species=$4::int
      AND source BETWEEN $7::int+1 AND $7::int+5 AND metrics[2]>=$6::int
      AND game_day<=(SELECT until FROM boundary)
      AND ($5::int=0 OR game_day>(SELECT until FROM boundary)-$5::int)
), period AS (
    SELECT source, species, ARRAY[sum(reports))sql";
    AppendMetrics(query);
    query += R"sql(
    FROM visible, boundary
    WHERE $5::int=0 OR game_day > until - $5::int
    GROUP BY source, species
), factors AS (
    SELECT kind, trait, CASE WHEN min(contributors) < $6::int THEN -1 ELSE sum(quantity) END AS n
    FROM kibo_special.all_rainbow AS r
    WHERE r.region=$1 AND r.source=$2::smallint AND r.species=$4::int
      AND quantity<>0 AND r.game_day=ANY(ARRAY(
          SELECT game_day FROM visible CROSS JOIN boundary
          WHERE source=$2::smallint AND species=$4::int AND ($5::int=0 OR game_day > until - $5::int)
      ))
    GROUP BY kind, trait
)sql";
    query += rankFactors;
    query += R"sql(
    -- Bound response size. Keep all catalog species first, then the most
    -- frequent new IDs. An explicit selection always keeps its own totals.
    (SELECT '' AS game_day, source, species, array_to_json(data) AS data
     FROM period WHERE species<>0 AND species<>$4::int AND source=$2::smallint
     ORDER BY species IN (SELECT id FROM catalog) DESC,
              data[4]+data[5]+data[6]+data[7]+data[8]+data[9] DESC, species
     LIMIT CASE WHEN $4::int=0 THEN 512 ELSE 511 END)
    UNION ALL
    SELECT '', source, species, array_to_json(data)
    FROM period WHERE species=0 OR species=$4::int
    UNION ALL
    SELECT game_day::text, source, species, array_to_json(ARRAY[reports] || m[2:100])
    FROM visible, boundary
    WHERE source=$2::smallint AND species=$4::int AND game_day > until - 30
),compare_totals AS (
    SELECT coalesce(sum(CASE WHEN source=-2 THEN 1 ELSE -1 END *
        (data[5]+data[6]+data[7]+data[8]+data[9])),0) AS excess
    FROM period WHERE species=$4::int AND source IN (3,-2)
), capture_gaps AS (
    -- Only run this indexed comparison when catches exceed sightings.
    -- Match public groups, not individuals. Never pair different variants.
    SELECT p.species,k,
           coalesce(sum(p.metrics[k+4]) FILTER (WHERE d.source=3),0) AS seen,
           coalesce(sum(p.metrics[k+4]) FILTER (WHERE d.source=-2),0) AS caught
    FROM days d JOIN kibo_special.all_wild p ON p.game_day=d.game_day AND p.source=d.source
    CROSS JOIN generate_series(1,5) k
    WHERE (SELECT excess FROM compare_totals)>0 AND d.in_period AND d.source IN (3,-2)
      AND p.region=$1 AND p.species>0 AND ($4::int=0 OR p.species=$4::int)
      AND p.metrics[2]>=$6::int AND p.metrics[k+4]>0
    GROUP BY p.species,k
), field_visible AS (
    SELECT game_day, duration, deaths, metrics AS m, two_pass, until, closed
    FROM kibo_special.field_daily CROSS JOIN boundary
    WHERE region=$1 AND $2::smallint<>-4 AND metrics[1]>=$6::int
      AND game_day<=until AND ($5::int=0 OR game_day>until-30)
), focus_visible AS (
    -- The comparison population is all reports with at least one pair for
    -- a different target. A mixed report contributes once on each side.
    SELECT f.band, f.species, f.metrics AS m, t.metrics AS total, until, closed
    FROM kibo_special.focus_daily f JOIN kibo_special.focus_daily t
        USING (region,game_day,band)
    CROSS JOIN boundary
    WHERE f.region=$1 AND $2::smallint<>-4 AND t.species=0 AND f.species<>0
      AND f.metrics[1]>=$6::int AND t.metrics[1]-f.metrics[6]>=$6::int
      AND f.game_day<=until AND ($5::int=0 OR f.game_day>until-$5::int)
), focus_summary AS (
    SELECT until,closed,band,species,
           ARRAY[sum(m[1]),sum(m[2]),sum(m[3]),sum(m[4]),
                 sum(total[1]-m[6]),sum(total[2]-m[2]),sum(total[3]-m[3]),sum(m[5]-m[4])] AS metrics
    FROM focus_visible GROUP BY until,closed,band,species
    ORDER BY species=$4::int DESC,species IN (SELECT id FROM catalog) DESC,species,band LIMIT 2048
)
SELECT until::text, game_day, source, species, data,
    CASE WHEN game_day='' AND source=$2::smallint AND species=$4::int
         THEN (SELECT json_agg(json_build_array(kind, trait, n)) FROM ranked_factors WHERE slot<=512) END, closed::text
FROM boundary LEFT JOIN results ON true
UNION ALL
SELECT until::text, '', NULL, NULL, json_build_array(duration, deaths,
       ARRAY[sum(m[1]),sum(m[2]),sum(m[3]),sum(m[4]),sum(m[5]),sum(m[6]),
             sum(m[7]),sum(m[8]),sum(m[9]),sum(m[10])],sum(two_pass)), NULL, closed::text
FROM field_visible WHERE $5::int=0 OR game_day>until-$5::int
GROUP BY until,closed,duration,deaths
UNION ALL
SELECT until::text, game_day::text, NULL, NULL, json_build_array(duration,deaths,m,two_pass), NULL, closed::text
FROM field_visible WHERE duration=-1 AND deaths=-1 AND game_day>until-30
UNION ALL
SELECT until::text, '', NULL, NULL, json_build_array(-3,band,metrics,species), NULL, closed::text
FROM focus_summary
UNION ALL
SELECT until::text, '', NULL, NULL, json_build_array(-6,0,json_build_array(sum(c.quantity))), NULL, closed::text
FROM boundary CROSS JOIN kibo_special.discovery_credit c
JOIN days d ON d.game_day=c.game_day AND d.source=3 AND d.in_period
WHERE c.region=$1 AND ($4::int=0 OR c.species=$4::int) AND $6::int=1
GROUP BY until,closed HAVING sum(c.quantity)>0
UNION ALL
SELECT until::text, '', NULL, NULL, json_build_array(-5,k,json_build_array(seen,caught),species), NULL, closed::text
FROM boundary CROSS JOIN (SELECT * FROM capture_gaps WHERE caught>seen ORDER BY caught-seen DESC,species,k LIMIT 12) gap
UNION ALL
SELECT until::text, '', NULL, NULL, json_build_array(-4,initial,
       ARRAY[sum(reports),sum(defeats),sum(renewed),sum(star_renewed),sum(with_renewal),sum(before_first)]),
       NULL, closed::text
FROM kibo_special.star_daily CROSS JOIN boundary
WHERE region=$1 AND $2::smallint IN (3,9,10) AND $4::int=0 AND reports>=$6::int
  AND game_day<=until AND ($5::int=0 OR game_day>until-$5::int)
GROUP BY until,closed,initial
ORDER BY 2 DESC
)sql";
    return query;
}();

// For each selector vary only its own dimension, retaining all other
// filters. No join can pair a result from one egg with another egg's mask.
inline const std::string readHatches = [] {
    std::string query = ReadPrefix() + R"sql(
clock AS (
    SELECT ((statement_timestamp() AT TIME ZONE 'UTC') +
            ($9::int-240) * interval '1 minute')::date-1 AS closed
), boundary AS (
    SELECT coalesce(NULLIF($3,'')::date, closed) AS until, closed FROM clock
), days AS MATERIALIZED (
    SELECT game_day, metrics[1] AS reports, ($5::int=0 OR game_day>until-$5::int) AS in_period
    FROM kibo_special.hatches CROSS JOIN boundary
    WHERE region=$1 AND source=$2::smallint AND egg=0 AND affix=-2 AND species=0 AND panel=-1
      AND metrics[1]>=$6::int AND game_day<=until AND ($5::int=0 OR game_day>until-30)
), visible AS MATERIALIZED (
    SELECT d.*, h.family, h.id, h.panel, h.m
    FROM days d CROSS JOIN LATERAL (
        SELECT 0 AS family, 0 AS id, panel, metrics || attributes AS m
        FROM kibo_special.all_hatches
        WHERE region=$1 AND source=$2::smallint AND game_day=d.game_day
          AND egg=$7::int AND affix=$8::int AND species=$4::int AND (d.in_period OR panel=-1)
          AND (metrics[2]>=$6::int OR (panel=-1 AND metrics[2]=0 AND egg=0 AND affix=-2 AND species=0))
        UNION ALL
        SELECT 1, species, -1, metrics[1:15] FROM kibo_special.all_hatches
        WHERE d.in_period AND region=$1 AND source=$2::smallint AND game_day=d.game_day
          AND egg=$7::int AND affix=$8::int AND species<>0 AND panel=-1 AND metrics[2]>=$6::int
        UNION ALL
        SELECT 2, egg, -1, metrics[1:15] FROM kibo_special.all_hatches
        WHERE $2::smallint=-5 AND d.in_period AND region=$1 AND source=-5 AND game_day=d.game_day
          AND egg<>0 AND affix=$8::int AND species=$4::int AND panel=-1 AND metrics[2]>=$6::int
        UNION ALL
        SELECT 3, affix, -1, metrics[1:15] FROM kibo_special.all_hatches
        WHERE $2::smallint=-5 AND d.in_period AND region=$1 AND source=-5 AND game_day=d.game_day
          AND egg=$7::int AND affix<>-2 AND species=$4::int AND panel=-1 AND metrics[2]>=$6::int
    ) h
), focus AS (
    SELECT panel, ARRAY[sum(reports))sql";
    AppendMetrics(query);
    query += R"sql(
    FROM visible WHERE family=0 AND in_period GROUP BY panel
), lists AS (
    SELECT family, id, ARRAY[sum(reports), sum(m[2]), sum(m[3]),
        sum(m[4]), sum(m[5]), sum(m[6]), sum(m[7]), sum(m[8]), sum(m[9]),
        sum(m[10]), sum(m[11]), sum(m[12]), sum(m[13]), sum(m[14]), sum(m[15])] AS data
    FROM visible WHERE family<>0 GROUP BY family, id
), ranked AS (
    SELECT *, row_number() OVER (PARTITION BY family ORDER BY
        (id=CASE family WHEN 1 THEN $4::int WHEN 2 THEN $7::int ELSE $8::int END) DESC,
        (family=1 AND id IN (SELECT id FROM catalog)) DESC,
        data[4]+data[5]+data[6]+data[7]+data[8]+data[9] DESC, id) AS position
    FROM lists
), factors AS (
    SELECT kind, trait, CASE WHEN min(contributors)<$6::int THEN -1 ELSE sum(quantity) END AS n
    -- Pass the already public dates to the block index. Joining the expanded
    -- view directly can decompress the entire archive once per visible day.
    FROM kibo_special.all_terms AS r
    WHERE r.region=$1 AND r.source=$2::smallint AND r.egg=$7::int AND r.affix=$8::int
      AND r.species=$4::int AND quantity<>0 AND r.game_day=ANY(ARRAY(
          SELECT game_day FROM visible WHERE family=0 AND panel=-1 AND in_period
      ))
    GROUP BY kind, trait
)sql";
    query += rankFactors;
    query += R"sql(
    SELECT '' AS date, 0 AS family, 0 AS id, panel, array_to_json(data) AS data FROM focus
    UNION ALL
    SELECT game_day::text, family, id, panel, array_to_json(ARRAY[reports] || m[2:100])
    FROM visible CROSS JOIN boundary WHERE family=0 AND panel=-1 AND game_day>until-30
    UNION ALL
    SELECT '', family, id, -1, array_to_json(data) FROM ranked WHERE position<=512
)
SELECT until::text, date, family, id, panel, data,
    CASE WHEN date='' AND family=0 AND panel=-1
         THEN (SELECT json_agg(json_build_array(kind, trait, n)) FROM ranked_factors WHERE slot<=512) END, closed::text
FROM boundary LEFT JOIN results ON true ORDER BY date DESC
)sql";
    return query;
}();

// The in-game numeric view needs only the public day roots. Project the
// same report and active-day thresholds as read/readHatches before summing.
// A single round trip serves all period and source buttons for this region.
inline constexpr char distribution[] = R"sql(
SELECT kind,quantity,sum(reports)
FROM kibo_special.quantities
WHERE region=$1 AND source=$2::smallint AND species=$3::int AND egg=$4::int AND affix=$5::smallint
    AND game_day<=$6::date AND ($7::int=0 OR game_day>$6::date-$7::int)
GROUP BY kind,quantity HAVING sum(reports)>0
)sql";

inline constexpr char publicRoots[] = R"sql(
WITH wall AS (
    SELECT coalesce(nullif($4,'')::date, ((statement_timestamp() AT TIME ZONE 'UTC') +
            ($2::int-240) * interval '1 minute')::date-1) AS closed,
           coalesce(nullif($4,'')::date, ((statement_timestamp() AT TIME ZONE 'UTC') +
            $2::int * interval '1 minute')::date-1) AS civil
), roots AS (
    SELECT game_day, source, metrics[1:9] AS m
    FROM kibo_special.published, wall
    WHERE region=$1 AND species=0 AND source IN (-2,3,8,9,10,11)
      AND game_day>closed-30 AND game_day<=closed
    UNION ALL
    SELECT game_day, source, metrics[1:9] AS m
    FROM kibo_special.hatches, wall
    WHERE region=$1 AND species=0 AND source IN (-5,-6,-7) AND egg=0 AND affix=-2 AND panel=-1
      AND game_day>closed-30 AND game_day<=closed
), visible AS (
    SELECT game_day, source, m FROM roots
    WHERE m[1]>=$3::int AND (m[2]=0 OR m[2]>=$3::int)
)
)sql";

inline const std::string summary = std::string(publicRoots) + R"sql(
, totals AS (
    SELECT source, n, sum(m[1]) AS reports, sum(m[2]) AS active,
           array_to_json(ARRAY[sum(m[4]),sum(m[5]),sum(m[6]),sum(m[7]),sum(m[8]),sum(m[9])]) AS counts
    FROM visible CROSS JOIN wall CROSS JOIN (VALUES (1),(7),(30)) AS windows(n)
    WHERE game_day>closed-n
    GROUP BY source, n
)
SELECT closed::text, source, n, reports, active, counts FROM wall LEFT JOIN totals ON true
)sql";

// The home page never reads player records, item lists or per-hour data.
// Reuse the game summary's eligibility check. Rewards have their own roots
// and support rule (draw::read), including a separate rollup for openings.
inline std::string FrontQuery(bool hasDraws,bool ready) {
    std::string sql = publicRoots;
    sql += R"sql(
, cards AS (
    SELECT game_day, source, m[1] AS reports,
           (CASE WHEN source IN (-5,-6,-7,10) THEN m[4] ELSE 0 END)+m[5]+m[6]+m[7]+m[8]+m[9] AS volume, 0 AS top_rarity,
           array_to_json(m[4:9]) AS kinds, false AS lower_bound, m[2] AS active
    FROM visible
)sql";
    if (hasDraws) sql += R"sql(
    UNION ALL
    SELECT game_day, CASE gacha WHEN 0 THEN 12 ELSE 13 END,
           metrics[1], metrics[2], metrics[7], array_to_json(metrics[3:7] || ARRAY[0::bigint]), coalesce(metrics[23],0)>0, metrics[1]
    FROM ()sql"+draw::Dates(ready)+R"sql() d, wall
    WHERE region=$1 AND gacha IN (0,32765) AND pool=0 AND category=0 AND item=0
      AND metrics[1]>=$3::int AND game_day>civil-30 AND game_day<=civil
)sql";
    return sql + R"sql(
)
SELECT closed::text, source, (CASE WHEN source IN (12,13) THEN civil ELSE closed END)-game_day,
       reports, volume, top_rarity, kinds, civil::text, lower_bound, active
FROM wall LEFT JOIN cards ON true ORDER BY source, game_day
)sql";
}

} // namespace kibo::sql
