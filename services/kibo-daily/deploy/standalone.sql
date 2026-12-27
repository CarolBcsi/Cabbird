\set ON_ERROR_STOP on
SELECT 'CREATE DATABASE kibo' WHERE NOT EXISTS (SELECT 1 FROM pg_database WHERE datname='kibo') \gexec
\connect kibo
SELECT NOT EXISTS (SELECT 1 FROM pg_roles WHERE rolname='kibo_service') AS provision \gset
\if :provision
\ir init.sql
\endif
