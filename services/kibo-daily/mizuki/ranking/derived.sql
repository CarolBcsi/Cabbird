-- Refresh a server-day as a unit when a qualifying daily claim changes.
-- Suppress that day's derived places until the new set commits.
CREATE TABLE IF NOT EXISTS kibo_rank.loadouts (
  owner bytea NOT NULL REFERENCES kibo_rank.members ON DELETE CASCADE,
  slot smallint NOT NULL CHECK (slot IN (0,1)),
  participate boolean NOT NULL DEFAULT false,
  snapshot jsonb NOT NULL,
  PRIMARY KEY(owner,slot)
);
-- Opted-in same-scope result pairs, strictly private and slot-bound.
ALTER TABLE kibo_rank.loadouts ADD COLUMN IF NOT EXISTS clears jsonb NOT NULL DEFAULT '[]'::jsonb;
CREATE UNIQUE INDEX IF NOT EXISTS one_active_loadout ON kibo_rank.loadouts(owner) WHERE participate;

-- Two explicit private previews, isolated from acquisition and scoring.
CREATE TABLE IF NOT EXISTS kibo_rank.companion_views (
  owner bytea NOT NULL REFERENCES kibo_rank.members ON DELETE CASCADE,
  slot smallint NOT NULL CHECK (slot IN (0,1)),
  snapshot jsonb NOT NULL CHECK(jsonb_typeof(snapshot)='object'),
  PRIMARY KEY(owner,slot)
);

CREATE TABLE IF NOT EXISTS kibo_rank.targets (
  owner bytea NOT NULL REFERENCES kibo_rank.members ON DELETE CASCADE,
  d date NOT NULL, kind text NOT NULL CHECK (kind IN ('B','C','D')),
  source integer NOT NULL, item integer NOT NULL, created timestamptz NOT NULL DEFAULT now(),
  PRIMARY KEY (owner,d,kind)
);
ALTER TABLE kibo_rank.targets ADD COLUMN IF NOT EXISTS chosen_rule text NOT NULL DEFAULT '';

CREATE TABLE IF NOT EXISTS kibo_rank.recalculate (
  region text NOT NULL, d date NOT NULL, generation bigint NOT NULL,
  queued_at timestamptz NOT NULL DEFAULT now(), PRIMARY KEY (region,d)
);
CREATE SEQUENCE IF NOT EXISTS kibo_rank.generation;
CREATE TABLE IF NOT EXISTS kibo_rank.comparisons (
  region text NOT NULL, owner bytea NOT NULL, d date NOT NULL,
  code text NOT NULL, cohort text NOT NULL, rule text NOT NULL,
  score numeric NOT NULL, summary jsonb NOT NULL,
  PRIMARY KEY (region,d,owner,code,cohort),
  FOREIGN KEY (owner,region) REFERENCES kibo_rank.members(owner,region) ON DELETE CASCADE
);
CREATE INDEX IF NOT EXISTS peer_lookup ON kibo_rank.comparisons(region,code,cohort,rule,score);
CREATE INDEX IF NOT EXISTS peer_owner ON kibo_rank.comparisons(owner,code,cohort);
CREATE INDEX IF NOT EXISTS peer_dates ON kibo_rank.claims(region,game_day,channel) WHERE fresh;
ALTER TABLE kibo_rank.members ADD COLUMN IF NOT EXISTS projection text NOT NULL DEFAULT '';
ALTER TABLE kibo_rank.members ADD COLUMN IF NOT EXISTS preference_rules text NOT NULL DEFAULT '';
ALTER TABLE kibo_rank.members ADD COLUMN IF NOT EXISTS dirty_channels integer NOT NULL DEFAULT 0;
CREATE INDEX IF NOT EXISTS outdated ON kibo_rank.members(region,projection);
-- Only rows that depend on other acquisitions are stored here. The
-- provisional per-profile breakdown must never become a public result.
CREATE TABLE IF NOT EXISTS kibo_rank.grade_sets (
  region text NOT NULL, owner bytea NOT NULL, code text NOT NULL, cohort text NOT NULL,
  rule text NOT NULL, candidates jsonb NOT NULL, score numeric, summary jsonb,
  PRIMARY KEY(owner,code,cohort),
  FOREIGN KEY (owner,region) REFERENCES kibo_rank.members(owner,region) ON DELETE CASCADE
);
CREATE INDEX IF NOT EXISTS grade_lists ON kibo_rank.grade_sets(region,code,cohort,rule,score);
CREATE TABLE IF NOT EXISTS kibo_rank.grade_queue (
  region text NOT NULL, code text NOT NULL, cohort text NOT NULL,
  generation bigint NOT NULL, queued_at timestamptz NOT NULL DEFAULT now(),
  PRIMARY KEY(region,code,cohort)
);
CREATE INDEX IF NOT EXISTS grade_work ON kibo_rank.grade_queue(region,queued_at);
CREATE TABLE IF NOT EXISTS kibo_rank.grade_distributions (
  region text NOT NULL, code text NOT NULL, cohort text NOT NULL, rule text NOT NULL, bins jsonb NOT NULL,
  PRIMARY KEY(region,code,cohort)
);
CREATE OR REPLACE FUNCTION kibo_rank.queue_grades() RETURNS trigger
LANGUAGE plpgsql SET search_path=pg_catalog AS $$
DECLARE affected record;
BEGIN
  IF TG_OP='DELETE' THEN affected=OLD; ELSE affected=NEW; END IF;
  INSERT INTO kibo_rank.grade_queue(region,code,cohort,generation)
    VALUES(affected.region,affected.code,affected.cohort,nextval('kibo_rank.generation'))
    ON CONFLICT(region,code,cohort) DO UPDATE SET generation=excluded.generation;
  RETURN NULL;
END $$;
CREATE OR REPLACE TRIGGER grade_updates AFTER DELETE OR INSERT OR UPDATE OF candidates,rule ON kibo_rank.grade_sets
FOR EACH ROW EXECUTE FUNCTION kibo_rank.queue_grades();
CREATE OR REPLACE VIEW kibo_rank.visible AS
  SELECT region,owner,code,cohort,rule,score,
      CASE WHEN code='B01' THEN summary-'counts' ELSE summary END AS summary FROM kibo_rank.results
  UNION ALL
  SELECT t.region,t.owner,f.code,
    CASE WHEN f.idx=0 THEN t.cohort||'/'||(t.summary->>'n') ELSE t.cohort END,
    t.rule,v.amount::numeric(20,9),
    jsonb_build_object('order','high','value',v.amount,'day',t.summary->>'day','n',t.summary->'n') ||
    CASE WHEN f.idx=0 THEN jsonb_build_object('types',v.amount)
       ELSE jsonb_build_object('amount',v.amount,'form',f.idx,
           'share',v.amount::float8/nullif((t.summary->>'n')::float8,0)) END
  FROM kibo_rank.results t
  CROSS JOIN (VALUES ('B08',0),('B03',1),('B05',2),('B06',3),('B04',4),('B07',5)) AS f(code,idx)
  CROSS JOIN LATERAL (SELECT (t.summary->'counts'->>f.idx)::integer AS amount) v
  WHERE t.code='B01' AND t.summary ? 'counts'
  UNION ALL
  SELECT region,owner,code,cohort,rule,score,summary FROM kibo_rank.comparisons AS c
  WHERE NOT EXISTS (SELECT 1 FROM kibo_rank.recalculate AS r WHERE r.region=c.region AND r.d=c.d)
  UNION ALL
  SELECT g.region,g.owner,g.code,g.cohort,g.rule,g.score,g.summary FROM kibo_rank.grade_sets g
  WHERE g.score IS NOT NULL AND NOT EXISTS (
    SELECT 1 FROM kibo_rank.grade_queue AS q WHERE (q.region,q.code,q.cohort)=(g.region,g.code,g.cohort));

CREATE OR REPLACE FUNCTION kibo_rank.queue_peers() RETURNS trigger
LANGUAGE plpgsql SET search_path=pg_catalog AS $$
DECLARE affected record;
BEGIN
  IF TG_OP='UPDATE' AND NEW.fresh=OLD.fresh AND NEW.revision=OLD.revision THEN
    IF (NEW.packed AND NOT OLD.packed) OR NEW.facts=OLD.facts OR
      (OLD.packed AND NOT NEW.packed AND OLD.facts ? 'bundle'
       AND OLD.facts->>'proof'=encode(sha256(convert_to(NEW.facts::text,'UTF8')),'hex'))
      THEN RETURN NULL; END IF;
  END IF;
  IF TG_OP='DELETE' THEN affected=OLD; ELSE affected=NEW; END IF;
  IF TG_OP='UPDATE' AND NOT NEW.fresh THEN
    UPDATE kibo_rank.members SET dirty_channels=dirty_channels | (1 << NEW.channel::integer) WHERE owner=NEW.owner;
    IF NEW.channel=0 THEN
      DELETE FROM kibo_rank.grade_sets WHERE owner=NEW.owner
        AND candidates @> jsonb_build_array(jsonb_build_object('day',NEW.game_day::text));
    END IF;
  END IF;
  IF affected.channel IN (0,2) THEN
    INSERT INTO kibo_rank.recalculate(region,d,generation)
    SELECT affected.region,affected.game_day+s,nextval('kibo_rank.generation')
    FROM generate_series(0,CASE WHEN affected.channel=2 THEN 1 ELSE 0 END) s
    ON CONFLICT(region,d) DO UPDATE SET generation=excluded.generation;
  END IF;
  RETURN NULL;
END $$;
CREATE OR REPLACE TRIGGER queue_peers AFTER INSERT OR DELETE OR UPDATE ON kibo_rank.claims
FOR EACH ROW EXECUTE FUNCTION kibo_rank.queue_peers();

-- A preference influences the preference-only board even when the voter
-- opts out before sending that day's report.
CREATE OR REPLACE FUNCTION kibo_rank.queue_ballots() RETURNS trigger
LANGUAGE plpgsql SET search_path=pg_catalog AS $$
BEGIN
  INSERT INTO kibo_rank.recalculate(region,d,generation)
  SELECT OLD.region,d,nextval('kibo_rank.generation') FROM kibo_rank.targets
  WHERE owner=OLD.owner AND kind='B'
  ON CONFLICT(region,d) DO UPDATE SET generation=excluded.generation;
  RETURN OLD;
END $$;
CREATE OR REPLACE TRIGGER queue_ballots BEFORE DELETE ON kibo_rank.members
FOR EACH ROW EXECUTE FUNCTION kibo_rank.queue_ballots();
-- A queue change affects visibility and the cache key, but the scores
-- still have their previous publication time. Each writing transaction
-- advances one shard per region, including when it also publishes scores.
CREATE TABLE IF NOT EXISTS kibo_rank.editions (
  region text NOT NULL, shard smallint NOT NULL, tick bigint NOT NULL,
  published timestamptz, PRIMARY KEY(region,shard)
);
-- Keep existing times and counters. A new queue-only shard has no result
-- time yet. Seed pre-edition installations once, never on later restarts.
ALTER TABLE kibo_rank.editions ALTER COLUMN published DROP NOT NULL;
INSERT INTO kibo_rank.editions(region,shard,tick,published)
SELECT m.region,-1,0,max(m.changed_at) FROM kibo_rank.members m
WHERE NOT EXISTS (SELECT FROM kibo_rank.editions e WHERE e.region=m.region)
GROUP BY m.region
ON CONFLICT DO NOTHING;
CREATE OR REPLACE FUNCTION kibo_rank.mark_edition() RETURNS trigger
LANGUAGE plpgsql SET search_path=pg_catalog AS $$
DECLARE area text; flag text; prior text; scored boolean;
BEGIN
  IF TG_TABLE_NAME='claims' AND TG_OP='UPDATE' THEN
    IF NEW.packed AND NOT OLD.packed AND NEW.fresh=OLD.fresh AND NEW.revision=OLD.revision THEN RETURN NULL; END IF;
  END IF;
  IF current_setting('kibo_rank.restore',true)='checked' AND TG_TABLE_NAME IN ('claims','results')
    THEN RETURN NULL; END IF;
  area := CASE WHEN TG_OP='DELETE' THEN OLD.region ELSE NEW.region END;
  flag := 'kibo_rank.published_' || area;
  prior := current_setting(flag,true);
  IF prior='scored' THEN RETURN NULL; END IF;
  scored := TG_TABLE_NAME IN ('results','comparisons');
  IF TG_TABLE_NAME='grade_sets' THEN
    scored := CASE WHEN TG_OP='DELETE' THEN OLD.score IS NOT NULL ELSE NEW.score IS NOT NULL END;
  END IF;
  IF prior='queued' AND NOT scored THEN RETURN NULL; END IF;
  PERFORM set_config(flag,CASE WHEN scored THEN 'scored' ELSE 'queued' END,true);
  INSERT INTO kibo_rank.editions AS e(region,shard,tick,published)
    VALUES(area,(txid_current()%256)::smallint,1,CASE WHEN scored THEN clock_timestamp() END)
    ON CONFLICT(region,shard) DO UPDATE SET
      tick=e.tick+CASE WHEN prior='queued' THEN 0 ELSE 1 END,
      published=greatest(e.published,excluded.published);
  RETURN NULL;
END $$;
DO $$
DECLARE tab text;
BEGIN
  FOREACH tab IN ARRAY ARRAY['results','comparisons','grade_sets','grade_queue','recalculate','claims'] LOOP
    EXECUTE format('CREATE OR REPLACE TRIGGER edition AFTER INSERT OR UPDATE OR DELETE ON kibo_rank.%I
      FOR EACH ROW EXECUTE FUNCTION kibo_rank.mark_edition()',tab);
  END LOOP;
END $$;
REVOKE ALL ON ALL TABLES IN SCHEMA kibo_rank FROM PUBLIC;
REVOKE ALL ON ALL SEQUENCES IN SCHEMA kibo_rank FROM PUBLIC;
