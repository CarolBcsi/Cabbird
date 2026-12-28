\set ON_ERROR_STOP on
-- Run with psql -X -qAt against each frozen database. Compare the two
-- complete outputs locally. No row contents or connection details are printed.
BEGIN ISOLATION LEVEL REPEATABLE READ READ ONLY;
SET LOCAL search_path = pg_catalog;
SET LOCAL bytea_output = 'hex';
SET LOCAL datestyle = 'ISO, YMD';

SELECT to_regclass('kibo_special.hourly') IS NOT NULL AS has_hourly,
       to_regclass('kibo_special.draws') IS NOT NULL AS has_draws \gset
WITH entries(name, item) AS (
    SELECT 'budget', to_jsonb(t) FROM kibo_special.budget t
    UNION ALL SELECT 'cold_hatches', to_jsonb(t) FROM kibo_special.cold_hatches t
    UNION ALL SELECT 'cold_rainbow', to_jsonb(t) FROM kibo_special.cold_rainbow t
    UNION ALL SELECT 'cold_receipts', to_jsonb(t) FROM kibo_special.cold_receipts t
    UNION ALL SELECT 'cold_terms', to_jsonb(t) FROM kibo_special.cold_terms t
    UNION ALL SELECT 'cold_wild', to_jsonb(t) FROM kibo_special.cold_wild t
\if :has_hourly
    UNION ALL SELECT 'hourly', to_jsonb(t) FROM kibo_special.hourly t
\endif
\if :has_draws
    UNION ALL SELECT 'draws', to_jsonb(t) FROM kibo_special.draws t
\endif
    UNION ALL SELECT 'field_daily', to_jsonb(t) FROM kibo_special.field_daily t
    UNION ALL SELECT 'focus_daily', to_jsonb(t) FROM kibo_special.focus_daily t
    UNION ALL SELECT 'hatch_budget', to_jsonb(t) FROM kibo_special.hatch_budget t
    UNION ALL SELECT 'hatch_keys', to_jsonb(t) FROM kibo_special.hatch_keys t
    UNION ALL SELECT 'hatch_terms', to_jsonb(t) FROM kibo_special.hatch_terms t
    UNION ALL SELECT 'hatches', to_jsonb(t) FROM kibo_special.hatches t
    UNION ALL SELECT 'published', to_jsonb(t) FROM kibo_special.published t
    UNION ALL SELECT 'rainbow', to_jsonb(t) FROM kibo_special.rainbow t
    UNION ALL SELECT 'rosters', to_jsonb(t) FROM kibo_special.rosters t
    UNION ALL SELECT 'snapshots', to_jsonb(t) FROM kibo_special.snapshots t
), summaries AS (
    SELECT name, count(*) AS n,
           bit_xor(('x'||encode(sha256(convert_to(item::text,'UTF8')),'hex'))::bit(256)) AS checksum
    FROM entries GROUP BY name
)
SELECT name, n, encode(sha256(convert_to(checksum::text, 'UTF8')), 'hex')
FROM summaries ORDER BY name COLLATE "C";

WITH daily AS (
    SELECT game_day, region, count(*) AS reports,
           count(*) FILTER (WHERE changed) AS pending, count(receipt) AS archived,
           count(payload) AS bodies, count(previous_payload) AS corrections,
           count(*) FILTER (WHERE (receipt IS NULL)=(payload IS NULL) OR octet_length(receipt)<>32
                                OR (receipt IS NOT NULL AND (changed OR previous_payload IS NOT NULL))) AS malformed
    FROM kibo_special.snapshots
    GROUP BY game_day, region
    UNION ALL
    SELECT game_day, region, sum(cardinality(tokens)), 0, sum(cardinality(tokens)), 0, 0, 0
    FROM kibo_special.cold_receipts
    GROUP BY game_day, region
), totals AS (
    SELECT game_day, region, sum(reports) AS reports, sum(pending) AS pending,
           sum(archived) AS archived, sum(bodies) AS bodies,
           sum(corrections) AS corrections, sum(malformed) AS malformed
    FROM daily GROUP BY game_day, region
), checks AS (
    SELECT * FROM totals
    UNION ALL
    SELECT game_day, '!report-budget', b.reports, n, 0, 0, 0, 1
    FROM kibo_special.budget AS b
    FULL JOIN (SELECT game_day, sum(reports) AS n FROM totals GROUP BY game_day) AS t USING (game_day)
    WHERE b.reports IS DISTINCT FROM n
    UNION ALL
    SELECT game_day, '!hatch-budget', b.used, n, 0, 0, 0, 1
    FROM kibo_special.hatch_budget AS b
    FULL JOIN (SELECT game_day, count(*) AS n FROM kibo_special.hatch_keys GROUP BY game_day) AS t USING (game_day)
    WHERE b.used IS DISTINCT FROM n
)
SELECT * FROM checks ORDER BY game_day, region COLLATE "C";
COMMIT;
