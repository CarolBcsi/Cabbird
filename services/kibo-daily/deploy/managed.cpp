// Provision only the two private schemas of a dedicated managed PostgreSQL.
// Run before dropping the provider's environment. No password in argv,
// SQL text, a diagnostic, a repository file or a build layer.
#include <libpq-fe.h>
#include <chrono>
#include <cstdio>
#include <cstdlib>
#include <iostream>
#include <memory>
#include <stdexcept>
#include <string>

namespace {
using Db = std::unique_ptr<PGconn,decltype(&PQfinish)>;
using Result = std::unique_ptr<PGresult,decltype(&PQclear)>;
const char* step = "configuration";
void check(bool ok) { if (!ok) throw std::runtime_error(step); }

Result query(PGconn* db, const char* sql, const char* value = nullptr) {
    Result result(value ? PQexecParams(db,sql,1,nullptr,&value,nullptr,nullptr,0) : PQexec(db,sql), PQclear);
    check(result != nullptr);
    const auto status = PQresultStatus(result.get());
    if (status != PGRES_COMMAND_OK && status != PGRES_TUPLES_OK) {
        if (const auto* code=PQresultErrorField(result.get(),PG_DIAG_SQLSTATE))
            std::cerr << "Database SQLSTATE " << std::string(code,5) << '\n';
        check(false);
    }
    return result;
}
bool yes(PGconn* db, const char* command) {
    auto row=query(db,command);
    check(PQntuples(row.get())==1 && PQnfields(row.get())==1);
    return std::string(PQgetvalue(row.get(),0,0))=="t";
}
Db connect(const char* user,const char* password) {
    const char* keys[]={"host","port","dbname","user","password","sslmode","sslrootcert",
                        "ssl_min_protocol_version","gssencmode","connect_timeout","application_name",nullptr};
    const char* values[]={std::getenv("PGHOST"),std::getenv("PGPORT"),std::getenv("PGDATABASE"),
                          user,password,"verify-full",std::getenv("PGSSLROOTCERT"),"TLSv1.2",
                          "disable","12","daily-provision",nullptr};
    Db db(PQconnectdbParams(keys,values,0),PQfinish);
    check(db && PQstatus(db.get())==CONNECTION_OK && PQsslInUse(db.get()) && PQserverVersion(db.get())>=160000);
    PQsetNoticeProcessor(db.get(),[](void*,const char*){},nullptr);
    query(db.get(),"SET search_path = pg_catalog; SET statement_timeout='15s'; SET lock_timeout='8s'");
    return db;
}
void provision() {
    std::string password;
    check(std::getline(std::cin,password) && password.size()==64 &&
          password.find_first_not_of("abcdef0123456789")==std::string::npos);
    for (const char* name : {"PGHOST","PGPORT","PGDATABASE","PGUSER","PGPASSWORD","PGSSLROOTCERT"})
        check(std::getenv(name) && *std::getenv(name));
    step="provider connection";
    auto owner=connect(std::getenv("PGUSER"),std::getenv("PGPASSWORD"));
    auto* db=owner.get();
    step="database owner";
    check(yes(db,"SELECT datdba=current_user::regrole AND current_user<>'kibo_service'"
                 " FROM pg_database WHERE datname=current_database()"));
    query(db,"BEGIN; SELECT pg_advisory_xact_lock(1729584091,3)");
    const bool setup=!yes(db,"SELECT EXISTS(SELECT FROM pg_roles WHERE rolname='kibo_service')");
    if(setup) {
        step="create restricted role";
        check(yes(db,"SELECT NOT EXISTS(SELECT FROM pg_namespace WHERE nspname IN ('kibo_special','kibo_rank'))"));
        query(db,"CREATE ROLE kibo_service LOGIN NOSUPERUSER NOCREATEDB NOCREATEROLE NOINHERIT CONNECTION LIMIT 18");
        std::unique_ptr<char,decltype(&PQfreemem)> scram(
            PQencryptPasswordConn(db,password.c_str(),"kibo_service","scram-sha-256"),PQfreemem);
        check(scram!=nullptr);
        query(db,"SELECT set_config('daily.verifier',$1,true)",scram.get());
        query(db,"DO $role$ BEGIN EXECUTE format('ALTER ROLE kibo_service PASSWORD %L',"
                 "current_setting('daily.verifier')); END $role$");
        step="schema ownership";
        query(db,"GRANT kibo_service TO CURRENT_USER WITH INHERIT FALSE, SET TRUE;"
                 "DO $grant$ BEGIN EXECUTE format('GRANT CONNECT ON DATABASE %I TO kibo_service',"
                 "current_database()); END $grant$;"
                 "CREATE SCHEMA kibo_special AUTHORIZATION kibo_service;"
                 "CREATE SCHEMA kibo_rank AUTHORIZATION kibo_service;"
                 "SET LOCAL ROLE kibo_service;"
                 "REVOKE ALL ON SCHEMA kibo_special,kibo_rank FROM PUBLIC;"
                 "RESET ROLE");
    }
    // Do not take over an existing role, reset a password, or reassign tables.
    step="role boundaries";
    check(yes(db,"SELECT rolcanlogin AND NOT (rolsuper OR rolcreatedb OR rolcreaterole OR rolreplication OR rolbypassrls)"
                 " AND NOT EXISTS (SELECT FROM pg_auth_members WHERE member=r.oid)"
                 " AND (SELECT count(*)=2 FROM pg_namespace WHERE nspname IN ('kibo_special','kibo_rank')"
                 " AND nspowner=r.oid) FROM pg_roles r WHERE rolname='kibo_service'"));
    query(db,"COMMIT");
    owner.reset();
    step="restricted connection";
    auto service=connect("kibo_service",password.c_str());
    auto start=std::chrono::steady_clock::now();
    check(yes(service.get(),"SELECT NOT has_database_privilege(current_database(),'CREATE') AND"
              " NOT has_schema_privilege('public','CREATE') AND has_schema_privilege('kibo_rank','CREATE')"
              " AND has_schema_privilege('kibo_special','CREATE') AND"
              " EXISTS (SELECT FROM pg_stat_ssl WHERE pid=pg_backend_pid() AND ssl)"));
    const auto rtt=std::chrono::duration_cast<std::chrono::milliseconds>(
        std::chrono::steady_clock::now()-start).count();
    std::cout<<"Managed PostgreSQL verify-full, restricted schemas "<<(setup?"created":"retained")
             <<", check "<<rtt<<"ms\n";
}
}
int main() {
    try { provision(); return 0; }
    catch(...) { std::cerr<<"Managed database unavailable at "<<step<<'\n'; return 1; }
}
