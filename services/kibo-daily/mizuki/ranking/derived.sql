-- Refresh a server-day as a unit when a qualifying daily claim changes.
-- Suppress that day's derived places until the new set commits.
CREATE TABLE IF NOT EXISTS kibo_rank.loadouts (
  owner bytea NOT NULL REFERENCES kibo_rank.members ON DELETE CASCADE,
  slot smallint NOT NULL CHECK (slot IN (0,1)),
  participate boolean NOT NULL DEFAULT false,
  snapshot jsonb NOT NULL,
  PRIMARY KEY(owner,slot)
);
CREATE UNIQUE INDEX IF NOT EXISTS one_active_loadout ON kibo_rank.loadouts(owner) WHERE participate;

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
CREATE INDEX IF NOT EXISTS outdated ON kibo_rank.members(region,projection);
CREATE OR REPLACE VIEW kibo_rank.visible AS
  SELECT region,owner,code,cohort,rule,score,summary FROM kibo_rank.results
  UNION ALL
  SELECT region,owner,code,cohort,rule,score,summary FROM kibo_rank.comparisons AS c
  WHERE NOT EXISTS (SELECT 1 FROM kibo_rank.recalculate AS r WHERE r.region=c.region AND r.d=c.d);

CREATE OR REPLACE FUNCTION kibo_rank.queue_peers() RETURNS trigger
LANGUAGE plpgsql SET search_path=pg_catalog AS $$
DECLARE affected record;
BEGIN
  IF TG_OP='UPDATE' AND NEW.fresh=OLD.fresh AND NEW.revision=OLD.revision AND NEW.facts=OLD.facts THEN RETURN NULL; END IF;
  IF TG_OP='DELETE' THEN affected=OLD; ELSE affected=NEW; END IF;
  IF TG_OP='UPDATE' AND NOT NEW.fresh THEN
    UPDATE kibo_rank.members SET projection='' WHERE owner=NEW.owner;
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
REVOKE ALL ON ALL TABLES IN SCHEMA kibo_rank FROM PUBLIC;
REVOKE ALL ON ALL SEQUENCES IN SCHEMA kibo_rank FROM PUBLIC;
