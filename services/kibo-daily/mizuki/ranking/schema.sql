REVOKE ALL ON SCHEMA kibo_rank FROM PUBLIC;

-- Opt-in participation is separate from the anonymous daily report.
-- No user names, UIDs, bearer credentials, raw report tokens or event logs.
-- A non-linkable digest rejects retries of an erased credential. The
-- plugin rotates the local credential after a successful erase.
CREATE TABLE IF NOT EXISTS kibo_rank.retired (
  digest bytea PRIMARY KEY CHECK(octet_length(digest)=32)
);
CREATE TABLE IF NOT EXISTS kibo_rank.members (
  owner bytea PRIMARY KEY CHECK (octet_length(owner)=32),
  region text NOT NULL CHECK (region IN ('cn','jp','global')),
  accepted_at timestamptz NOT NULL DEFAULT now(),
  changed_at timestamptz NOT NULL DEFAULT now(),
  UNIQUE (owner,region)
);
-- The user can admit a second installation without moving the primary
-- credential. A single short-lived admission per profile, never a game id.
CREATE TABLE IF NOT EXISTS kibo_rank.admissions (
  owner bytea PRIMARY KEY REFERENCES kibo_rank.members ON DELETE CASCADE,
  digest bytea NOT NULL UNIQUE CHECK(octet_length(digest)=32),
  expiry timestamptz NOT NULL
);
CREATE INDEX IF NOT EXISTS admissions_expiry ON kibo_rank.admissions(expiry);
CREATE TABLE IF NOT EXISTS kibo_rank.devices (
  device bytea PRIMARY KEY CHECK(octet_length(device)=32),
  owner bytea NOT NULL REFERENCES kibo_rank.members ON DELETE CASCADE,
  stop bytea NOT NULL CHECK(octet_length(stop)=32),
  admitted bytea NOT NULL CHECK(octet_length(admitted)=32),
  CHECK (owner<>device)
);
CREATE INDEX IF NOT EXISTS devices_owner ON kibo_rank.devices(owner);
CREATE TABLE IF NOT EXISTS kibo_rank.claims (
  owner bytea NOT NULL,
  region text NOT NULL,
  game_day date NOT NULL,
  channel smallint NOT NULL CHECK (channel BETWEEN 0 AND 2),
  stamp bytea NOT NULL UNIQUE CHECK(octet_length(stamp)=32),
  revision integer NOT NULL CHECK(revision>0),
  facts jsonb NOT NULL,
  fresh boolean NOT NULL DEFAULT true,
  PRIMARY KEY (owner,game_day,channel),
  FOREIGN KEY (owner,region) REFERENCES kibo_rank.members(owner,region) ON DELETE CASCADE
);
-- The archive contains individual contributions only. It never backs an
-- authorization decision. Keep the receipt, date and revision directly
-- queryable; deleting a member also destroys access to their disk blocks.
CREATE TABLE IF NOT EXISTS kibo_rank.history_parts (
  id text PRIMARY KEY CHECK(id ~ '^[0-9a-f]{32}$'),
  owner bytea NOT NULL REFERENCES kibo_rank.members ON DELETE CASCADE,
  secret bytea NOT NULL CHECK(octet_length(secret)=32),
  checksum bytea NOT NULL CHECK(octet_length(checksum)=32),
  recovery bytea NOT NULL CHECK(octet_length(recovery) BETWEEN 1 AND 4194304),
  stored timestamptz NOT NULL DEFAULT now()
);
CREATE INDEX IF NOT EXISTS history_owner ON kibo_rank.history_parts(owner);
ALTER TABLE kibo_rank.claims ADD COLUMN IF NOT EXISTS packed boolean NOT NULL DEFAULT false;
CREATE INDEX IF NOT EXISTS history_queue ON kibo_rank.claims(game_day,owner) WHERE fresh AND NOT packed;
CREATE INDEX IF NOT EXISTS linked_part ON kibo_rank.claims((facts->>'bundle')) WHERE facts ? 'bundle';

CREATE TABLE IF NOT EXISTS kibo_rank.sessions (
  digest bytea PRIMARY KEY CHECK(octet_length(digest)=32),
  owner bytea NOT NULL REFERENCES kibo_rank.members ON DELETE CASCADE,
  purpose smallint NOT NULL CHECK(purpose IN (0,1)),
  expiry timestamptz NOT NULL,
  UNIQUE(owner,purpose)
);
CREATE INDEX IF NOT EXISTS expiry_idx ON kibo_rank.sessions(expiry);
-- A code only starts a browser request. The issuing device must inspect
-- and approve that particular request. Expiration, replacement, sign-out
-- and device removal invalidate both the challenge and permissions.
CREATE TABLE IF NOT EXISTS kibo_rank.reviews (
  digest bytea PRIMARY KEY REFERENCES kibo_rank.sessions(digest) ON DELETE CASCADE ON UPDATE CASCADE,
  issuer bytea NOT NULL CHECK(octet_length(issuer)=32),
  browser bytea UNIQUE CHECK(octet_length(browser)=32),
  requested timestamptz,
  challenge text CHECK(challenge ~ '^[0-9]{6}$'),
  active boolean NOT NULL DEFAULT false,
  choices boolean NOT NULL DEFAULT false,
  CHECK((browser IS NULL)=(challenge IS NULL) AND (browser IS NULL)=(requested IS NULL))
);
ALTER TABLE kibo_rank.reviews ADD COLUMN IF NOT EXISTS withdrawal bytea
  CHECK(withdrawal IS NULL OR octet_length(withdrawal)=32);
CREATE UNIQUE INDEX IF NOT EXISTS reviews_withdrawal ON kibo_rank.reviews(withdrawal)
  WHERE withdrawal IS NOT NULL;
-- Optional publication is independent of a ranking membership. Only a
-- frozen, user-approved projection is ever returned to the public reader.
ALTER TABLE kibo_rank.reviews ADD COLUMN IF NOT EXISTS publish boolean NOT NULL DEFAULT false;
CREATE TABLE IF NOT EXISTS kibo_rank.showcase (
  card bytea PRIMARY KEY CHECK(octet_length(card)=16),
  owner bytea NOT NULL,
  region text NOT NULL,
  code text NOT NULL CHECK(code ~ '^[A-E][0-9]{2}$'),
  cohort text NOT NULL,
  rule text NOT NULL,
  snapshot jsonb NOT NULL CHECK(octet_length(snapshot::text)<=8192),
  fingerprint bytea NOT NULL CHECK(octet_length(fingerprint)=32),
  downloadable boolean NOT NULL,
  issued timestamptz NOT NULL DEFAULT clock_timestamp(),
  expiry timestamptz NOT NULL DEFAULT clock_timestamp()+interval '30 days',
  UNIQUE(owner,code,cohort),
  FOREIGN KEY(owner,region) REFERENCES kibo_rank.members(owner,region) ON DELETE CASCADE
);
CREATE INDEX IF NOT EXISTS showcase_region ON kibo_rank.showcase(region,issued DESC,card);
CREATE INDEX IF NOT EXISTS showcase_board ON kibo_rank.showcase(region,code,issued DESC,card);
CREATE INDEX IF NOT EXISTS showcase_expiry ON kibo_rank.showcase(expiry);

CREATE TABLE IF NOT EXISTS kibo_rank.results (
  region text NOT NULL, owner bytea NOT NULL, code text NOT NULL, cohort text NOT NULL,
  rule text NOT NULL, score numeric NOT NULL, summary jsonb NOT NULL,
  PRIMARY KEY (owner,code,cohort),
  FOREIGN KEY (owner,region) REFERENCES kibo_rank.members(owner,region) ON DELETE CASCADE
);
CREATE INDEX IF NOT EXISTS standings ON kibo_rank.results(region,code,cohort,rule,score);

-- A correction must immediately hide affected personal rankings. Do not
-- wait for a profile sync to correct public results. Compaction does not
-- alter a revision, so archived proofs remain usable.
CREATE OR REPLACE FUNCTION kibo_rank.invalidate_revision() RETURNS trigger
LANGUAGE plpgsql SET search_path=pg_catalog AS $$
DECLARE member bytea; kind smallint;
BEGIN
  UPDATE kibo_rank.claims SET fresh=false
    WHERE region=NEW.region AND game_day=NEW.game_day AND revision<>NEW.revision
      AND stamp=sha256(convert_to(NEW.region||'/'||to_char(NEW.game_day,'YYYY-MM-DD')||'/','UTF8')||uuid_send(NEW.token))
    RETURNING owner,channel INTO member,kind;
  -- A new revision invalidates the dependent evidence immediately. Keep
  -- unrelated days and character panels available during reconciliation.
  IF FOUND THEN
    DELETE FROM kibo_rank.results WHERE owner=member AND
      ((kind=0 AND left(code,1) IN ('B','C') AND
          (NOT (summary ? 'day') OR summary->>'day'=NEW.game_day::text)) OR
       (kind=1 AND left(code,1)='A') OR
       (kind=2 AND left(code,1)='D' AND
          (NOT (summary ? 'day') OR summary->>'day' IN (NEW.game_day::text,(NEW.game_day+1)::text))));
  END IF;
  RETURN NEW;
END $$;
CREATE OR REPLACE TRIGGER retire_rank AFTER UPDATE OF revision ON kibo_special.snapshots
FOR EACH ROW WHEN (OLD.revision IS DISTINCT FROM NEW.revision) EXECUTE FUNCTION kibo_rank.invalidate_revision();
REVOKE ALL ON ALL TABLES IN SCHEMA kibo_rank FROM PUBLIC;
