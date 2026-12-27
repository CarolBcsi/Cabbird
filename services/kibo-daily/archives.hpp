#pragma once

namespace kibo::sql {

// Keep tiny day roots indexed. History retains the exact SQL row types,
// including private counts below the publication threshold. A single row
// per day/source (and per egg for hatches) lets PostgreSQL compress the many
// repeated zero bins together. No extension or application unpack is needed.
inline constexpr char archiveSchema[] = R"sql(
ALTER TABLE kibo_special.rosters ADD COLUMN IF NOT EXISTS packed boolean NOT NULL DEFAULT false;
CREATE TABLE IF NOT EXISTS kibo_special.cold_wild (
    region text NOT NULL, source smallint NOT NULL, game_day date NOT NULL,
    cells kibo_special.published[] NOT NULL, PRIMARY KEY (region,source,game_day)
);
CREATE TABLE IF NOT EXISTS kibo_special.cold_rainbow (
    region text NOT NULL, source smallint NOT NULL, game_day date NOT NULL,
    cells kibo_special.rainbow[] NOT NULL, PRIMARY KEY (region,source,game_day)
);
CREATE TABLE IF NOT EXISTS kibo_special.cold_hatches (
    region text NOT NULL, source smallint NOT NULL, game_day date NOT NULL, egg integer NOT NULL,
    cells kibo_special.hatches[] NOT NULL, PRIMARY KEY (region,source,game_day,egg)
);
CREATE TABLE IF NOT EXISTS kibo_special.cold_terms (
    region text NOT NULL, source smallint NOT NULL, game_day date NOT NULL, egg integer NOT NULL,
    cells kibo_special.hatch_terms[] NOT NULL, PRIMARY KEY (region,source,game_day,egg)
);
-- Project indexed keys from the outer table, so date/source predicates can
-- be applied before expanding a block. Roots stay on the original path.
CREATE OR REPLACE VIEW kibo_special.all_wild AS
    SELECT * FROM kibo_special.published
    UNION ALL
    SELECT c.region,c.source,c.game_day,p.species,p.metrics,p.attributes
    FROM kibo_special.cold_wild c CROSS JOIN LATERAL unnest(c.cells) p;
CREATE OR REPLACE VIEW kibo_special.all_rainbow AS
    SELECT * FROM kibo_special.rainbow
    UNION ALL
    SELECT c.region,c.source,p.species,c.game_day,p.kind,p.trait,p.quantity,p.contributors
    FROM kibo_special.cold_rainbow c CROSS JOIN LATERAL unnest(c.cells) p;
CREATE OR REPLACE VIEW kibo_special.all_hatches AS
    SELECT * FROM kibo_special.hatches
    UNION ALL
    SELECT c.region,c.source,c.game_day,c.egg,p.affix,p.species,p.panel,p.metrics,p.attributes
    FROM kibo_special.cold_hatches c CROSS JOIN LATERAL unnest(c.cells) p;
CREATE OR REPLACE VIEW kibo_special.all_terms AS
    SELECT * FROM kibo_special.hatch_terms
    UNION ALL
    SELECT c.region,c.source,c.game_day,c.egg,p.affix,p.species,p.kind,p.trait,p.quantity,p.contributors
    FROM kibo_special.cold_terms c CROSS JOIN LATERAL unnest(c.cells) p;
REVOKE ALL ON ALL TABLES IN SCHEMA kibo_special FROM PUBLIC;
)sql";

// One statement under the same publisher lock as the aggregate update.
// The first pass packs a complete date. Once packed, the detail tables only
// receive the new batch's signed deltas. Merge just the affected blocks in
// this transaction, never rewriting a day on an idempotent replay.
inline constexpr char archiveDay[] = R"sql(
WITH wild AS (
    DELETE FROM kibo_special.published p
    WHERE game_day=$1::date AND region=$2 AND species<>0 RETURNING p AS item
), packed_wild AS (
    INSERT INTO kibo_special.cold_wild AS prev (region,source,game_day,cells)
    SELECT $2,(item).source,$1::date,array_agg(item ORDER BY (item).species)
    FROM wild GROUP BY (item).source
    ON CONFLICT (region,source,game_day) DO UPDATE SET cells=ARRAY(
        SELECT CASE WHEN a.species IS NULL THEN b WHEN b.species IS NULL THEN a ELSE
            ROW(a.region,a.source,a.game_day,a.species,
                ARRAY(SELECT a.metrics[i]+b.metrics[i] FROM generate_subscripts(a.metrics,1) i),
                CASE WHEN a.attributes IS NULL THEN b.attributes WHEN b.attributes IS NULL THEN a.attributes
                     ELSE ARRAY(SELECT a.attributes[i]+b.attributes[i] FROM generate_subscripts(a.attributes,1) i) END
            )::kibo_special.published END
        FROM unnest(prev.cells) a FULL JOIN unnest(EXCLUDED.cells) b USING (species)
        ORDER BY species
    )
), factors AS (
    DELETE FROM kibo_special.rainbow p
    WHERE game_day=$1::date AND region=$2 RETURNING p AS item
), packed_factors AS (
    INSERT INTO kibo_special.cold_rainbow AS prev (region,source,game_day,cells)
    SELECT $2,(item).source,$1::date,array_agg(item ORDER BY (item).species,(item).kind,(item).trait)
    FROM factors GROUP BY (item).source
    ON CONFLICT (region,source,game_day) DO UPDATE SET cells=ARRAY(
        SELECT CASE WHEN a.species IS NULL THEN b WHEN b.species IS NULL THEN a ELSE
            ROW(a.region,a.source,a.species,a.game_day,a.kind,a.trait,
                a.quantity+b.quantity,a.contributors+b.contributors)::kibo_special.rainbow END
        FROM unnest(prev.cells) a FULL JOIN unnest(EXCLUDED.cells) b USING (species,kind,trait)
        ORDER BY species,kind,trait
    )
), hatches AS (
    DELETE FROM kibo_special.hatches p
    WHERE game_day=$1::date AND region=$2 AND NOT (egg=0 AND affix=-2 AND species=0 AND panel=-1)
    RETURNING p AS item
), packed_hatches AS (
    INSERT INTO kibo_special.cold_hatches AS prev (region,source,game_day,egg,cells)
    SELECT $2,(item).source,$1::date,(item).egg,array_agg(item ORDER BY (item).species,(item).affix,(item).panel)
    FROM hatches GROUP BY (item).source,(item).egg
    ON CONFLICT (region,source,game_day,egg) DO UPDATE SET cells=ARRAY(
        SELECT CASE WHEN a.species IS NULL THEN b WHEN b.species IS NULL THEN a ELSE
            ROW(a.region,a.source,a.game_day,a.egg,a.affix,a.species,a.panel,
                ARRAY(SELECT a.metrics[i]+b.metrics[i] FROM generate_subscripts(a.metrics,1) i),
                CASE WHEN a.attributes IS NULL THEN b.attributes WHEN b.attributes IS NULL THEN a.attributes
                     ELSE ARRAY(SELECT a.attributes[i]+b.attributes[i] FROM generate_subscripts(a.attributes,1) i) END
            )::kibo_special.hatches END
        FROM unnest(prev.cells) a FULL JOIN unnest(EXCLUDED.cells) b USING (species,affix,panel)
        ORDER BY species,affix,panel
    )
), terms AS (
    DELETE FROM kibo_special.hatch_terms p
    WHERE game_day=$1::date AND region=$2 RETURNING p AS item
), packed_terms AS (
    INSERT INTO kibo_special.cold_terms AS prev (region,source,game_day,egg,cells)
    SELECT $2,(item).source,$1::date,(item).egg,array_agg(item ORDER BY (item).species,(item).affix,(item).kind,(item).trait)
    FROM terms GROUP BY (item).source,(item).egg
    ON CONFLICT (region,source,game_day,egg) DO UPDATE SET cells=ARRAY(
        SELECT CASE WHEN a.species IS NULL THEN b WHEN b.species IS NULL THEN a ELSE
            ROW(a.region,a.source,a.game_day,a.egg,a.affix,a.species,a.kind,a.trait,
                a.quantity+b.quantity,a.contributors+b.contributors)::kibo_special.hatch_terms END
        FROM unnest(prev.cells) a FULL JOIN unnest(EXCLUDED.cells) b USING (species,affix,kind,trait)
        ORDER BY species,affix,kind,trait
    )
)
UPDATE kibo_special.rosters SET packed=true WHERE game_day=$1::date AND region=$2 AND NOT packed
)sql";

} // namespace kibo::sql
