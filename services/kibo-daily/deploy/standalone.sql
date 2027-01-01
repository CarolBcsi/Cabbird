\set ON_ERROR_STOP on
SELECT 'CREATE DATABASE kibo' WHERE NOT EXISTS (SELECT 1 FROM pg_database WHERE datname='kibo') \gexec
\connect kibo
SELECT NOT EXISTS (SELECT 1 FROM pg_roles WHERE rolname='kibo_service') AS provision \gset
\if :provision
\ir init.sql
\endif

-- Runtime accounts have no general permission to create schemas.
-- Provision this dedicated namespace also for posts from earlier versions.
CREATE SCHEMA IF NOT EXISTS kibo_rank AUTHORIZATION kibo_service;
REVOKE ALL ON SCHEMA kibo_rank FROM PUBLIC;

-- A presentation dataset is always a separate database. No request can
-- provision or erase it. Removal requires the explicit operator mode,
-- a fixed name, and the ownership marker placed on initial creation.
\if :remove_demo
SELECT 'DROP DATABASE kibo_demo' FROM pg_database
WHERE datname = 'kibo_demo' AND shobj_description(oid, 'pg_database') = 'cabbird.synthetic.v1' \gexec
\endif
\if :demo
SELECT NOT EXISTS (SELECT 1 FROM pg_database WHERE datname='kibo_demo') AS create_demo \gset
\if :create_demo
CREATE DATABASE kibo_demo;
COMMENT ON DATABASE kibo_demo IS 'cabbird.synthetic.v1';
\endif
SELECT EXISTS (SELECT 1 FROM pg_database WHERE datname='kibo_demo'
   AND shobj_description(oid, 'pg_database') = 'cabbird.synthetic.v1') AS owned \gset
\if :owned
\connect kibo_demo
REVOKE ALL ON DATABASE kibo_demo FROM PUBLIC;
GRANT CONNECT ON DATABASE kibo_demo TO kibo_service;
REVOKE ALL ON SCHEMA public FROM PUBLIC;
CREATE SCHEMA IF NOT EXISTS kibo_special AUTHORIZATION kibo_service;
REVOKE ALL ON SCHEMA kibo_special FROM PUBLIC;
\else
\echo 'The preview database name is occupied'
\endif
\endif
