\set ON_ERROR_STOP on
BEGIN;
SELECT btrim(pg_read_file('/run/kibo-db/app-password'), E'\r\n') AS app_password \gset
CREATE ROLE kibo_service LOGIN NOSUPERUSER NOCREATEDB NOCREATEROLE NOREPLICATION NOBYPASSRLS
    PASSWORD :'app_password';
\unset app_password
REVOKE ALL ON DATABASE kibo FROM PUBLIC;
GRANT CONNECT ON DATABASE kibo TO kibo_service;
REVOKE ALL ON SCHEMA public FROM PUBLIC;
CREATE SCHEMA kibo_special AUTHORIZATION kibo_service;
REVOKE ALL ON SCHEMA kibo_special FROM PUBLIC;
CREATE SCHEMA kibo_rank AUTHORIZATION kibo_service;
REVOKE ALL ON SCHEMA kibo_rank FROM PUBLIC;
COMMIT;
