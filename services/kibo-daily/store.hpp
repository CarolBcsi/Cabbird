#pragma once

#include "protocol.hpp"
#include "web/talents.hpp"
#include "notices.hpp"
#include "queries.hpp"
#include "hatches.hpp"
#include "timeline.hpp"
#include "draws.hpp"

#include <libpq-fe.h>

#include <chrono>
#include <condition_variable>
#include <cstdio>
#include <cstdlib>
#include <filesystem>
#include <fstream>
#include <functional>
#include <iostream>
#include <map>
#include <memory>
#include <mutex>
#include <numeric>
#include <random>
#include <stop_token>
#include <string>
#include <tuple>
#include <utility>
#include <vector>

namespace kibo {

inline std::string Environment(const char* key, const char* fallback = "") {
    const char* value = std::getenv(key);
    return value && *value ? value : fallback;
}

inline bool ReadOnlyMode() {
    const auto value = Environment("KIBO_READ_ONLY", "0");
    if (value != "0" && value != "1") throw InvalidRequest{};
    return value == "1";
}

struct QuotaReached {};
struct DatabaseError {};
using Result = std::unique_ptr<PGresult, decltype(&PQclear)>;

// Render blueprints prompt for environment values on first deployment, but
// cannot create uploaded secret files. libpq accepts a path for the root CA.
// Write only the public certificate, never the password, and remove the file
// as soon as the synchronous TLS handshake has finished.
class RootCertificate {
    std::string path_ = Environment("PGSSLROOTCERT", "system");
    bool temporary_{};

    void Remove() const {
        if (temporary_) std::remove(path_.c_str());
    }

public:
    RootCertificate() {
        auto pem = Environment("DATABASE_CA_PEM");
        if (pem.empty()) return;
        if (!pem.starts_with("-----BEGIN CERTIFICATE-----") ||
            pem.find("-----END CERTIFICATE-----") == pem.npos || pem.find("PRIVATE KEY") != pem.npos)
            throw DatabaseError{};
        for (auto pos = pem.find("\\n"); pos != pem.npos; pos = pem.find("\\n", pos + 1))
            pem.replace(pos, 2, "\n");
        std::random_device random;
        const auto name = "kibo-ca-" + std::to_string(random()) + "-" + std::to_string(random()) + ".pem";
        path_ = (std::filesystem::temp_directory_path() / name).string();
        auto* file = std::fopen(path_.c_str(), "wbx");
        if (!file) throw DatabaseError{};
        temporary_ = true;
        const auto written = std::fwrite(pem.data(), 1, pem.size(), file);
        if (std::fclose(file) || written != pem.size()) {
            Remove();
            throw DatabaseError{};
        }
    }

    RootCertificate(const RootCertificate&) = delete;
    RootCertificate& operator=(const RootCertificate&) = delete;
    ~RootCertificate() { Remove(); }
    const char* Path() const { return path_.c_str(); }
};

class Connection {
    bool demo_{};
    std::unique_ptr<PGconn, decltype(&PQfinish)> db_{nullptr, &PQfinish};
    struct Prepared {
        const char* statement;
        const char* name;
        bool ready{};
    };
    // Only these fixed, process-lifetime SQL strings use named statements.
    // Switching day, region or species then transmits the new parameters only.
    std::array<Prepared, 9> prepared_{{
        {draw::save, "daily_draw_save"}, {draw::read.c_str(), "daily_draw_read"},
        {timeline::save, "daily_time_save"}, {timeline::read, "daily_time_read"},
        {sql::distribution, "daily_distribution"}, {sql::save, "daily_save"}, {sql::archiveDay, "daily_archive"},
        {sql::read.c_str(), "daily_wild"}, {sql::readHatches.c_str(), "daily_eggs"}
    }};

    void Connect() {
        const auto url = Environment(demo_ ? "KIBO_DEMO_URL" : "DATABASE_URL");
        const RootCertificate ca;
        if (url.empty()) throw DatabaseError{};
        std::string password = Environment("DATABASE_PASSWORD");
        if (auto file = Environment("DATABASE_PASSWORD_FILE"); !file.empty()) {
            std::ifstream secret(file);
            if (!std::getline(secret, password) || password.empty()) throw DatabaseError{};
        }
        // Values following dbname override any weaker options from the URI.
        const char* keys[]{"dbname", "sslmode", "sslrootcert", "gssencmode", "connect_timeout",
                           "ssl_min_protocol_version", "password", nullptr};
        const char* values[]{url.c_str(), "verify-full", ca.Path(), "disable", "5", "TLSv1.2",
                             password.empty() ? nullptr : password.c_str(), nullptr};
        db_.reset(PQconnectdbParams(keys, values, 1));
        for (auto& command : prepared_) command.ready = false;
        if (!db_ || PQstatus(db_.get()) != CONNECTION_OK || !PQsslInUse(db_.get()) ||
            (std::string_view(PQdb(db_.get())) == "kibo_demo") != demo_) {
            db_.reset();
            throw DatabaseError{};
        }
        PQsetNoticeProcessor(db_.get(), [](void*, const char*) {}, nullptr);
        Query("SET search_path = pg_catalog; SET datestyle = 'ISO, YMD'; "
              "SET statement_timeout = '30s'; SET lock_timeout = '5s'");
        if (ReadOnlyMode()) Query("SET default_transaction_read_only=on");
        if (demo_) {
            auto allowed = Query("SELECT 1 FROM pg_database WHERE datname = current_database() "
                                 "AND shobj_description(oid,'pg_database') = 'cabbird.synthetic.v1'");
            if (PQntuples(allowed.get()) != 1) {
                db_.reset();
                throw DatabaseError{};
            }
        }
    }

public:
    explicit Connection(bool demo = false) : demo_(demo) {}

    Result Query(const char* sql, const std::vector<std::string>& args = {}) {
        if (!db_) Connect();
        if (PQstatus(db_.get()) != CONNECTION_OK) {
            // Never reconnect halfway through a transaction or while this
            // session owns the publisher lock. Restart the whole operation.
            db_.reset();
            throw DatabaseError{};
        }
        std::vector<const char*> values;
        for (const auto& arg : args) values.push_back(arg.c_str());
        Result result{nullptr, &PQclear};
        const int count = static_cast<int>(args.size());
        auto command = std::find_if(prepared_.begin(), prepared_.end(),
            [sql](const Prepared& p) { return p.statement == sql; });
        if (command != prepared_.end()) {
            if (!command->ready) {
                result.reset(PQprepare(db_.get(), command->name, sql, count, nullptr));
                command->ready = result && PQresultStatus(result.get()) == PGRES_COMMAND_OK;
            }
            if (command->ready)
                result.reset(PQexecPrepared(db_.get(), command->name, count, values.data(), nullptr, nullptr, 0));
        } else {
            result.reset(args.empty() ? PQexec(db_.get(), sql)
                : PQexecParams(db_.get(), sql, count, nullptr, values.data(), nullptr, nullptr, 0));
        }
        if (result && (PQresultStatus(result.get()) == PGRES_COMMAND_OK ||
                       PQresultStatus(result.get()) == PGRES_TUPLES_OK)) return result;
        if (result) {
            const char* key = PQresultErrorField(result.get(), PG_DIAG_CONSTRAINT_NAME);
            if (key && (std::string_view(key) == "daily_reports" || std::string_view(key) == "daily_bytes" ||
                        std::string_view(key) == "daily_hatches"))
                throw QuotaReached{};
            const char* state = PQresultErrorField(result.get(), PG_DIAG_SQLSTATE);
            if (state) std::cerr << "Database request failed, SQLSTATE " << state << '\n';
        }
        // A dropped connection or aborted transaction must not poison the next request.
        db_.reset();
        throw DatabaseError{};
    }
};

// This is a standalone web process. Each bounded HTTP worker owns its libpq
// session. No plugin, game or Core entry point links this translation unit.
inline Connection& WorkerConnection(bool demo) {
    struct Session {
        Connection connection;
        std::chrono::steady_clock::time_point lastUsed{};
    };
    thread_local Session live, examples;
    auto& [connection, lastUsed] = demo ? examples : live;
    // A managed database can suspend an idle backend. Discard a stale
    // HTTP worker session before the first request after inactivity.
    const auto now = std::chrono::steady_clock::now();
    if (lastUsed == std::chrono::steady_clock::time_point{} || now - lastUsed >= std::chrono::minutes(4))
        connection = Connection{demo};
    lastUsed = now;
    return connection;
}

// pg_database_size excludes WAL and other databases. A mounted filesystem
// can in turn expose more space than the provider's account quota. Apply
// both limits independently and never infer a local path for a hosted DB.
class StorageBudget {
    using Clock = std::chrono::steady_clock;
    static constexpr std::uint64_t mib = 1048576;
    const std::filesystem::path volume_ = Environment("KIBO_VOLUME_PATH");
    const std::uint64_t reserve_ = mib * ParseNumber(Environment("KIBO_MIN_FREE_MIB", "96"), 1, 10485760);
    const std::uint64_t limit_ = mib * ParseNumber(Environment("KIBO_DB_LIMIT_MIB", "0"), 0, 10485760);
    const std::uint64_t warn_ = mib * ParseNumber(Environment("DB_WARN_MIB", "380"), 1, 10485760);
    std::mutex mutex_;
    Clock::time_point measureAt_{}, warnAt_{};
    std::size_t received_{}, processed_{};
    bool volumeFull_{}, databaseFull_{};

public:
    bool Available(Connection& db, std::size_t bytes = 0, std::size_t reports = 0, bool monitor = false) {
        using namespace std::chrono_literals;
        if (volume_.empty() && !limit_ && !monitor) return true;
        std::lock_guard lock(mutex_);
        if (!volume_.empty()) {
            std::error_code error;
            const auto space = std::filesystem::space(volume_, error);
            const bool known = volume_.is_absolute() && !error && space.available != std::uintmax_t(-1);
            const bool blocked = !known || space.available < reserve_;
            if (blocked != volumeFull_) {
                volumeFull_ = blocked;
                std::cerr << (blocked ? "Volume write protection enabled, " : "Volume write protection cleared, ");
                if (known) std::cerr << space.available / mib << " MiB available\n";
                else std::cerr << "space unavailable\n";
            }
            if (blocked) return false;
        }
        if (!limit_ && !monitor) return true;
        // Share measurements between workers. Counters only trigger the
        // next sample during a burst, never estimate actual free space.
        const auto now = Clock::now();
        if (now >= measureAt_ || received_ >= 2 * mib || processed_ >= 1000) {
            auto size = db.Query("SELECT pg_database_size(current_database())");
            const auto used = std::stoull(PQgetvalue(size.get(), 0, 0));
            const bool blocked = limit_ && used >= limit_;
            if (blocked != databaseFull_) {
                databaseFull_ = blocked;
                std::cerr << (blocked ? "Database write protection enabled, " : "Database write protection cleared, ")
                          << used / mib << " MiB used\n";
            } else if (used >= warn_ && now >= warnAt_) {
                std::cerr << "Database storage warning, " << used / mib << " MiB used\n";
                warnAt_ = now + 15min;
            }
            received_ = processed_ = 0;
            measureAt_ = now + (limit_ ? 15s : 15min);
        }
        if (limit_ && !databaseFull_) {
            received_ += bytes;
            processed_ += reports;
        }
        return !databaseFull_;
    }

    void Require(Connection& db, std::size_t bytes = 0, std::size_t reports = 0, bool monitor = false) {
        if (!Available(db, bytes, reports, monitor)) throw QuotaReached{};
    }
};

inline Counts DecodeCounts(const char* data, int source) {
    const auto values = Json::parse(data).get<std::vector<std::int64_t>>();
    const bool list = IsHatchSource(source) && values.size() == 15;
    if (!list && values.size() != 40 && values.size() != 100) throw DatabaseError{};
    Counts result;
    result.published = true;
    if (source != -4) {
        result.reports = values[0];
        result.active = values[1];
        result.special = values[2];
        std::copy_n(values.begin() + 3, 6, result.counts.begin());
        std::copy_n(values.begin() + 9, 6, result.players.begin());
        if (list) return result;
        std::copy_n(values.begin() + 15, 6, result.frequency.begin());
        result.frequency[0] = result.reports - result.active;
        std::copy_n(values.begin() + 33, 7, result.tail.begin());
    }
    auto masked = [](std::int64_t n) { return n != 0 && n < minReports; };
    result.maskedGrades = masked(values[30]);
    result.maskedCrowns = masked(values[31]);
    result.maskedAxes = masked(values[32]);
    if (!result.maskedGrades) std::copy_n(values.begin() + 21, 9, result.grades.begin());
    if (values.size() == 100) {
        if (!result.maskedCrowns) std::copy_n(values.begin() + 40, 6, result.crowns.begin());
        if (!result.maskedAxes) {
            for (std::size_t i = 0; i < result.axes.size(); ++i)
                std::copy_n(values.begin() + 46 + i * 9, 9, result.axes[i].begin());
        }
    }
    return result;
}

inline void DecodeField(FieldStats& stats, const std::string& day, const char* data) {
    const auto tuple = Json::parse(data);
    const int duration = tuple.at(0), band = tuple.at(1);
    const auto& m = tuple.at(2);
    if (duration == -6) { stats.recovered=m.at(0); return; }
    if (duration == -5) {
        stats.captureGaps.push_back({tuple.at(3),band,m.at(0),m.at(1)});
        return;
    }
    if (duration == -4) {
        stats.byInitialStars[band]={m.at(0),m.at(1),m.at(2),m.at(3),m.at(4),m.at(5)};
        return;
    }
    if (duration == -3) {
        stats.focus.push_back({tuple.at(3), band, m.at(0), m.at(1), m.at(2), m.at(3),
                               m.at(4), m.at(5), m.at(6), m.at(7)});
        return;
    }
    if (duration == -2) {
        stats.pairs.at(band) = {true, m.at(0), m.at(1), m.at(2), m.at(3)};
        return;
    }
    const FieldCounts cell{true, m.at(0), m.at(1), m.at(2), m.at(3), m.at(4),
                          m.at(5), m.at(6), m.at(7), m.at(8), m.at(9),
                          tuple.size()>3 ? tuple.at(3).get<std::int64_t>() : 0};
    if (!day.empty()) stats.days.push_back({day, cell});
    else if (duration < 0 && band < 0) stats.total = cell;
    else if (duration < 0) stats.deaths.at(band) = cell;
    else if (band < 0) stats.durations.at(duration) = cell;
    else stats.grid.at(duration).at(band) = cell;
}

inline void DecodeRainbow(Stats& stats, const char* data) {
    for (const auto& tuple : Json::parse(data)) {
        const auto kind = tuple.at(0).get<int>();
        const auto id = tuple.at(1).get<int>();
        const auto n = tuple.at(2).get<std::int64_t>();
        for (auto& group : stats.rainbow) {
            if (group.kind != kind) continue;
            if (id == 0) group.read = n;
            else if (id == -1) group.colored = n;
            else {
                const auto& labels = catalog::rainbow;
                auto found = std::find_if(labels.begin(), labels.end(),
                    [id](const auto& x) { return x.id == id; });
                if (found == labels.end()) group.extra.emplace_back(id, n);
                else group.carries[found - labels.begin()] = n;
            }
        }
    }
    for (auto& group : stats.rainbow) {
        if (group.read < 0) group.colored = -1;
        auto& terms = group.carries;
        if (group.colored < 0) {
            terms.fill(-1);
            group.extra.clear();
            continue;
        }
        // A rare new ID is itself data. Do not disclose its identity as
        // a placeholder in a list of otherwise public numeric identifiers.
        auto& extra = group.extra;
        const auto hidden = std::erase_if(extra, [](const auto& pair) { return pair.second < 0; });
        std::sort(extra.begin(), extra.end());
        if (hidden + std::count(terms.begin(), terms.end(), -1) == 1) {
            // There is at most one rainbow factor per individual. Revealing
            // every other cell would disclose a lone masked cell by subtraction.
            auto* largest = &*std::max_element(terms.begin(), terms.end());
            for (auto& pair : extra)
                if (pair.second > *largest) largest = &pair.second;
            if (*largest > 0) *largest = -1;
        }
    }
}

class Store {
    using Clock = std::chrono::steady_clock;
    using Key = std::tuple<std::string, int, std::string, int, int, int, int, int, int, int, int, std::string>;
    struct Cached {
        Clock::time_point expires, accessed;
        Stats stats;
    };

    const std::string maxReports_ = std::to_string(ParseNumber(
        Environment("REPORT_LIMIT", "20000"), 1, 100000000));
    const std::string maxBytes_ = std::to_string(1048576LL * ParseNumber(
        Environment("PAYLOAD_LIMIT_MIB", "64"), 1, 1048576));
    const std::string maxHatches_ = std::to_string(ParseNumber(
        Environment("HATCH_KEY_LIMIT", "4096"), 1, 10000000));
    const bool demo_;
    const std::string firstDay_ = Environment(demo_ ? "KIBO_DEMO_FIRST_DAY" : "FIRST_GAME_DAY", "2026-11-26");
    StorageBudget storage_;
    const std::chrono::minutes idleCheck_{ParseNumber(
        Environment("KIBO_IDLE_CHECK_MINUTES", "0"), 0, 1440)};
    const std::string minimum_ = std::to_string(minReports);
    // Defaults mirror RarityScan's per-client reset profiles. These are
    // deployment clocks, never an offset or zone received from a player.
    const std::array<int, 3> offsets_{
        ParseNumber(Environment("JP_UTC_MINUTES", "480"), -720, 840),
        ParseNumber(Environment("CN_UTC_MINUTES", "480"), -720, 840),
        ParseNumber(Environment("GLOBAL_UTC_MINUTES", "480"), -720, 840)};
    const std::string clockList_ = "{" + std::to_string(offsets_[0]) + "," +
        std::to_string(offsets_[1]) + "," + std::to_string(offsets_[2]) + "}";
    int Offset(const std::string& region) const {
        return offsets_[region == "jp" ? 0 : region == "cn" ? 1 : 2];
    }
    struct SummaryCache {
        std::mutex mutex;
        Clock::time_point expires{};
        std::string through;
        std::map<std::pair<int, int>, std::string> reports;
    };
    struct FrontCache {
        std::mutex mutex;
        Clock::time_point expires{};
        std::shared_ptr<const FrontPage> page;
    };
    std::array<FrontCache, 3> fronts_;

    std::array<SummaryCache, 3> summaries_;
    std::mutex cacheMutex_;
    std::map<Key, Cached> cache_;
    std::uint64_t generation_{};
    std::mutex signalMutex_;
    std::condition_variable_any signal_;
    unsigned requests_{};

    void Invalidate() {
        std::lock_guard lock(cacheMutex_);
        ++generation_;
        cache_.clear();
    }

    static constexpr int receiptThreshold = 512;

    std::int64_t PackCold(Connection& db, std::stop_token stop, bool manual) {
        auto candidates = db.Query(sql::coldDays, {manual ? "1" : std::to_string(receiptThreshold)});
        std::int64_t total{};
        int previous{};
        for (int i = 0; i < PQntuples(candidates.get()) && !stop.stop_requested(); ++i) {
            const std::string day = PQgetvalue(candidates.get(), i, 0);
            const std::string region = PQgetvalue(candidates.get(), i, 1);
            while (!stop.stop_requested()) {
                storage_.Require(db, 0, previous);
                db.Query("BEGIN");
                auto lock = db.Query("SELECT pg_try_advisory_xact_lock(1729584092,"
                                     "$1::date-date '1970-01-01')", {day});
                if (PQgetvalue(lock.get(), 0, 0)[0] != 't') {
                    db.Query("ROLLBACK");
                    if (manual) throw DatabaseError{};
                    break;
                }
                auto result = db.Query(sql::compact, {day, region});
                const int n = std::stoi(PQgetvalue(result.get(), 0, 0));
                db.Query("COMMIT");
                total += n;
                previous = n;
                if (n < 16384) break;
            }
        }
        return total;
    }

    Clock::time_point Refresh(Connection& db, std::stop_token stop, bool& compact) {
        db.Query(sql::recoverDiscoveries);
        auto days = db.Query(sql::pending, {clockList_});
        const auto wake = Clock::now() + std::chrono::seconds(std::stoi(PQgetvalue(days.get(), 0, 4)));
        for (int i = 0; i < PQntuples(days.get()) && !stop.stop_requested(); ++i) {
            if (PQgetisnull(days.get(), i, 0)) break;
            const std::string day = PQgetvalue(days.get(), i, 0);
            const std::string region = PQgetvalue(days.get(), i, 1);
            const bool expired = PQgetvalue(days.get(), i, 2)[0] == 't';
            const bool rewardsOnly = PQgetvalue(days.get(), i, 6)[0]=='t';
            const bool packed = PQgetvalue(days.get(), i, 5)[0] == 't';
            int remaining = std::stoi(PQgetvalue(days.get(), i, 3));
            if (expired && remaining >= receiptThreshold) compact = true;
            while (remaining > 0 && !stop.stop_requested()) {
                // Keep the final batch above the publication threshold when possible.
                const int n = remaining < 500 + minReports ? remaining : 500;
                storage_.Require(db, 0, n);
                db.Query("BEGIN");
                auto done = db.Query(sql::publish, {day, region, std::to_string(n), expired ? "true" : "false",
                                                   rewardsOnly ? "true" : "false"});
                int applied = std::stoi(PQgetvalue(done.get(), 0, 0));
                if (applied) {
                    hatch::Apply(db, day, region, done.get());
                    timeline::Apply(db, day, region, done.get());
                    draw::Apply(db, day, region, done.get());
                }
                // Existing history and this batch must be merged before the
                // privacy thresholds are evaluated by a concurrent reader.
                if (applied && packed) db.Query(sql::archiveDay, {day, region});
                db.Query("COMMIT");
                if (!applied) break;
                remaining -= applied;
                Invalidate();
            }
            if (expired && !stop.stop_requested()) {
                int expiredCount{};
                while (!stop.stop_requested()) {
                    storage_.Require(db, 0, expiredCount);
                    auto archived = db.Query(sql::expire, {day, region});
                    expiredCount = std::stoi(PQcmdTuples(archived.get()));
                    if (expiredCount >= receiptThreshold) compact = true;
                    if (expiredCount < 4096) break;
                }
                if (!packed && !remaining && !stop.stop_requested()) {
                    storage_.Require(db, 0, expiredCount);
                    db.Query(sql::archiveDay, {day, region});
                }
            }
        }
        return wake;
    }

    static void SortByCount(std::vector<Species>& rows) {
        std::sort(rows.begin(), rows.end(), [](const Species& a, const Species& b) {
            const auto sum = [](const Counts& c) {
                return std::accumulate(c.counts.begin(), c.counts.end(), std::int64_t{});
            };
            const auto x = sum(a.data), y = sum(b.data);
            return x == y ? a.id < b.id : x > y;
        });
    }

    void LoadHatches(Stats& s) {
        auto& f = s.filter;
        auto result = WorkerConnection(demo_).Query(sql::readHatches.c_str(), {
            f.region, std::to_string(f.source), f.day, std::to_string(f.species), std::to_string(f.period),
            minimum_, std::to_string(f.egg), std::to_string(f.affix), std::to_string(Offset(f.region))});
        for (int i = 0; i < PQntuples(result.get()); ++i) {
            f.day = PQgetvalue(result.get(), i, 0);
            s.lastClosedDay = PQgetvalue(result.get(), i, 7);
            if (PQgetisnull(result.get(), i, 5)) continue;
            const std::string date = PQgetvalue(result.get(), i, 1);
            const int family = std::stoi(PQgetvalue(result.get(), i, 2));
            const int id = std::stoi(PQgetvalue(result.get(), i, 3));
            const int panel = std::stoi(PQgetvalue(result.get(), i, 4));
            const auto counts = DecodeCounts(PQgetvalue(result.get(), i, 5), panel < 0 ? f.source : -4);
            if (family == 1) s.species.push_back({id, counts});
            else if (family == 2) s.eggs.push_back({id, counts});
            else if (family == 3) s.affixes.push_back({id, counts});
            else if (!date.empty()) s.days.push_back({date, counts});
            else if (panel == 0) s.ordinary = counts;
            else if (panel > 0) s.byKind.at(panel - 1) = counts;
            else s.total = counts;
            if (!PQgetisnull(result.get(), i, 6)) DecodeRainbow(s, PQgetvalue(result.get(), i, 6));
        }
        SortByCount(s.species);
        SortByCount(s.eggs);
        SortByCount(s.affixes);
    }

    Stats LoadGroups(const Filter& f, bool includeList) {
        Stats s;
        s.filter = f;
        s.filter.q.clear();
        s.filter.eggQuery.clear();
        if (IsHatchSource(f.source)) {
            LoadHatches(s);
            return s;
        }
        // The private 31..35, 21..25 and 51..55 groups are never HTTP
        // sources. They only provide the selected species' capture panels.
        const int panelBase = HasKindPanels(f) ? (f.source == -2 ? 20 : f.source == 1 ? 30 : 50) : 0;
        auto result = WorkerConnection(demo_).Query(sql::read.c_str(), {f.region, std::to_string(f.source), f.day,
            std::to_string(f.species), std::to_string(f.period), minimum_, std::to_string(panelBase),
            includeList ? "true" : "false", std::to_string(Offset(f.region))});
        for (int i = 0; i < PQntuples(result.get()); ++i) {
            s.filter.day = PQgetvalue(result.get(), i, 0);
            s.lastClosedDay = PQgetvalue(result.get(), i, 6);
            if (PQgetisnull(result.get(), i, 4)) continue;
            const std::string date = PQgetvalue(result.get(), i, 1);
            if (PQgetisnull(result.get(), i, 2)) {
                DecodeField(s.field, date, PQgetvalue(result.get(), i, 4));
                continue;
            }
            const int source = std::stoi(PQgetvalue(result.get(), i, 2));
            const int id = std::stoi(PQgetvalue(result.get(), i, 3));
            if (panelBase && source > panelBase && source <= panelBase + 5) {
                s.byKind[source - panelBase - 1] = DecodeCounts(PQgetvalue(result.get(), i, 4), -4);
                continue;
            }
            const auto counts = DecodeCounts(PQgetvalue(result.get(), i, 4), source);
            if (!PQgetisnull(result.get(), i, 5)) DecodeRainbow(s, PQgetvalue(result.get(), i, 5));
            if (!date.empty()) {
                s.days.push_back({date, counts});
                continue;
            }
            if (id == f.species) {
                if (source == f.source) s.total = counts;
                if (source == 3) s.observed = counts;
                if (source == -2) s.caught = counts;
                if (source == 7) s.defeated = counts;
                if (source == 10) s.allDefeats = counts;
                if (source == 5) s.confirmedCatches = counts;
                if (source == 9) s.respawns = counts;
            }
            if (source == f.source && id != 0 && counts.active) s.species.push_back({id, counts});
        }
        SortByCount(s.species);
        // The final SQL sort groups dates, leaving ties among focus rows.
        // A different plan after archiving must not churn the public ETag.
        std::sort(s.field.focus.begin(), s.field.focus.end(), [](const FocusCounts& a, const FocusCounts& b) {
            return std::tie(a.species, a.band) < std::tie(b.species, b.band);
        });
        return s;
    }

    Stats Load(const Filter& f, bool includeList) {
        if (IsRewardSource(f.source)) {
            Stats s;
            s.filter = f;
            if (hasDraws_) draw::Read(WorkerConnection(demo_), s, minimum_, Offset(f.region),hasDates_);
            else {
                using namespace std::chrono;
                const auto now=system_clock::now()+minutes(Offset(f.region));
                s.lastClosedDay=notices::Day(floor<days>(now)-days{1});
                if (f.day.empty() || f.day>s.lastClosedDay) s.filter.day=s.lastClosedDay;
            }
            return s;
        }
        // Counts, per-report quantities and the hourly breakdown must
        // describe the same revision, even during an early correction.
        auto& db=WorkerConnection(demo_);
        db.Query("BEGIN ISOLATION LEVEL REPEATABLE READ READ ONLY");
        try {
            auto stats = LoadGroups(f, includeList);
            if (hasQuantities_ && stats.total.active>1 && f.source!=-4) {
                auto bins=db.Query(sql::distribution,{f.region,std::to_string(f.source),
                    std::to_string(f.species),std::to_string(f.egg),std::to_string(f.affix),
                    stats.filter.day,std::to_string(f.period)});
                for (int i=0;i<PQntuples(bins.get());++i)
                    stats.quantities.at(std::stoi(PQgetvalue(bins.get(),i,0)))
                        .emplace(std::stoll(PQgetvalue(bins.get(),i,1)),std::stoll(PQgetvalue(bins.get(),i,2)));
            }
            if (hasWeekly_ && !stats.filter.day.empty() &&
                (f.source == -2 || f.source == -4 || f.source == 5 || f.source == 3)) {
                auto bins = db.Query(sql::weeklyCounts, {f.region, stats.filter.day,
                    std::to_string(f.period), std::to_string(f.species)});
                for (int i = 0; i < PQntuples(bins.get()); ++i) {
                    auto& entry = stats.weekly[std::stoi(PQgetvalue(bins.get(), i, 0))];
                    entry.at(std::stoi(PQgetvalue(bins.get(), i, 1))) = std::stoll(PQgetvalue(bins.get(), i, 2));
                }
            }
            if (hasLabor_ && stats.total.published && (IsHatchSource(f.source) ||
                f.source == -4 || f.source == -3 || f.source == -2 || f.source == 1 ||
                f.source == 2 || f.source == 5 || f.source == 6)) {
                auto rows=db.Query(sql::laborTotals, {f.region,std::to_string(f.source),
                    std::to_string(f.species),std::to_string(f.egg),std::to_string(f.affix),
                    stats.filter.day,std::to_string(f.period)});
                for (int i=0;i<PQntuples(rows.get());++i) {
                    auto& group=stats.labor.at(std::stoi(PQgetvalue(rows.get(),i,0)));
                    const auto job=std::stoi(PQgetvalue(rows.get(),i,1));
                    const auto score=std::stoi(PQgetvalue(rows.get(),i,2));
                    const auto n=std::stoll(PQgetvalue(rows.get(),i,3));
                    if (!job) group.read=n;
                    else group.scores[job].emplace(score,n);
                }
            }
            if (hasTalents_ && stats.total.published && (IsHatchSource(f.source) ||
                f.source == -4 || f.source == -3 || f.source == -2 || f.source == 1 ||
                f.source == 2 || f.source == 5 || f.source == 6)) {
                auto rows = db.Query(sql::talentTotals, {f.region, std::to_string(f.source),
                    std::to_string(f.species), std::to_string(f.egg), std::to_string(f.affix),
                    stats.filter.day, std::to_string(f.period)});
                for (int i = 0; i < PQntuples(rows.get()); ++i) {
                    auto& counts = stats.talents.at(std::stoi(PQgetvalue(rows.get(), i, 0)));
                    const int id = std::stoi(PQgetvalue(rows.get(), i, 1));
                    const auto n = std::stoll(PQgetvalue(rows.get(), i, 2));
                    if (!id) counts.read = n;
                    else if (counts.bins.size() < 512 || catalog::FindTalent(id)) counts.bins.emplace(id, n);
                }
            }
            if (hasTimeline_ && HasTimeline(f.source))
                timeline::Read(db, stats, minimum_);
            db.Query("COMMIT");
            return stats;
        } catch (...) {
            db=Connection{demo_};
            throw;
        }
    }
    static int RegionIndex(const std::string& name) { return name=="jp" ? 0 : name=="cn" ? 1 : 2; }
    struct NoticeCache {
        notices::Pulse pulse;
        std::mutex mutex;
        std::chrono::sys_days cleaned{};
        Clock::time_point expires{};
        std::array<NoticeStats,3> stats{};
    };
    std::array<NoticeCache,3> notices_;
    bool hasDates_{true}, hasTalents_{true}, hasWeekly_{true}, hasLabor_{true};
    bool hasTimeline_{true}, hasDraws_{true}, hasNotices_{true}, hasSignals_{true}, hasQuantities_{true};

public:
    explicit Store(bool readOnly, bool demo = false) : demo_(demo) {
        ParseDay(firstDay_);
        Connection db{demo_};
        if (readOnly || !storage_.Available(db)) {
            // Migration and cut-over checks must not consume queued reports,
            // alter the schema or update even a single anonymous receipt.
            // During read-only migration an older volume may predate hourly data.
            auto table = db.Query("SELECT to_regclass('kibo_special.hourly'),to_regclass('kibo_special.draws'),"
                                  "to_regclass('kibo_special.notice_totals'),to_regclass('kibo_special.quantities'),"
                                  "to_regclass('kibo_special.talents'),to_regclass('kibo_special.weekly_species'),"
                                  "to_regclass('kibo_special.notice_signals'),to_regclass('kibo_special.labor')");
            hasLabor_ = !PQgetisnull(table.get(), 0, 7);
            hasSignals_ = !PQgetisnull(table.get(), 0, 6);
            hasWeekly_ = !PQgetisnull(table.get(), 0, 5);
            hasTalents_ = !PQgetisnull(table.get(), 0, 4);
            hasQuantities_ = !PQgetisnull(table.get(), 0, 3);
            hasNotices_ = !PQgetisnull(table.get(), 0, 2);
            hasDraws_ = !PQgetisnull(table.get(), 0, 1);
            if (hasDraws_) hasDates_=draw::HasDates(db);
            hasTimeline_ = !PQgetisnull(table.get(), 0, 0);
            db.Query("SELECT receipt FROM kibo_special.snapshots LIMIT 0; "
                     "SELECT packed FROM kibo_special.rosters LIMIT 0; "
                     "SELECT 1 FROM kibo_special.all_wild LIMIT 0; "
                     "SELECT 1 FROM kibo_special.all_hatches LIMIT 0");
            return;
        }
        db.Query("BEGIN; SELECT pg_advisory_xact_lock(1729584091, 1)");
        // A schema owner does not need CREATE on the database if an
        // administrator already provisioned the private schema.
        auto existing = db.Query("SELECT to_regnamespace('kibo_special')");
        if (PQgetisnull(existing.get(), 0, 0)) db.Query("CREATE SCHEMA kibo_special");
        db.Query(sql::schema);
        db.Query(sql::archiveSchema);
        draw::MigrateDates(db);
        if (!demo_) db.Query(notices::schema);
        db.Query("COMMIT");
    }

    std::int64_t Compact() {
        Connection db{demo_};
        storage_.Require(db);
        auto lock = db.Query("SELECT pg_try_advisory_lock(1729584091, 2)");
        if (PQgetvalue(lock.get(), 0, 0)[0] != 't') throw DatabaseError{};
        auto dates = db.Query(sql::pending, {clockList_});
        for (int i = 0; i < PQntuples(dates.get()); ++i) {
            if (PQgetisnull(dates.get(), i, 0)) break;
            if (PQgetvalue(dates.get(), i, 2)[0] == 't' && PQgetvalue(dates.get(), i, 3)[0] == '0' &&
                PQgetvalue(dates.get(), i, 5)[0] == 'f') {
                storage_.Require(db);
                db.Query(sql::archiveDay, {PQgetvalue(dates.get(), i, 0), PQgetvalue(dates.get(), i, 1)});
            }
        }
        return PackCold(db, {}, true);
    }

    int ReportNotice(const notices::Submission& s,std::size_t peer,const std::function<void()>& publish={}) {
        using namespace std::chrono;
        if (demo_ || !hasNotices_) throw InvalidRequest{};
        const auto now=floor<seconds>(system_clock::now());
        const auto local=now+minutes(Offset(s.region));
        const auto today=floor<days>(local);
        const auto day=ParseDay(s.day);
        const auto bucket=day+hours(3*s.slot);
        if (day<today-days{29} || s.day<firstDay_ || bucket>local) throw InvalidRequest{};
        auto& db=WorkerConnection(false);
        storage_.Require(db,512+32*s.signals.size(),1);
        auto& region=notices_[RegionIndex(s.region)];
        try {
            db.Query("BEGIN");
            auto result=db.Query(notices::save,{s.region,s.receipt,s.day,s.metrics,maxReports_,s.signals,std::to_string(s.retentionDays)});
            const bool inserted=PQgetvalue(result.get(),0,0)[0]=='t';
            if (inserted && PQgetvalue(result.get(),0,1)[0]!='t') throw QuotaReached{};
            db.Query("COMMIT");
            if (inserted) {
                if (s.recent && local-bucket<hours{3}+minutes{5}) {
                    region.pulse.Observe(peer,Clock::now(),now,s.band);
                    if (publish) publish(); // Commit is durable. Never wait for cache cleanup or a web reader.
                }
                std::lock_guard lock(region.mutex);
                region.expires={};
                if (region.cleaned<today) {
                    db.Query("DELETE FROM kibo_special.notice_receipts WHERE region=$1 AND (expire_on<=$2::date OR (expire_on IS NULL AND game_day<$2::date-29))",
                             {s.region,notices::Day(today)});
                    region.cleaned=today;
                }
            }
        } catch (...) {
            db=Connection{};
            throw;
        }
        return 204;
    }

    // Background checks must never load the bulletin, refresh a guide or
    // query PostgreSQL. Pulse is the same short-lived signal as the website.
    std::int64_t AlertUntil(const std::string& region) {
        using namespace std::chrono;
        if (demo_ || !hasNotices_) return 0;
        return notices_[RegionIndex(region)].pulse.Until(floor<seconds>(system_clock::now()));
    }

    NoticeWindow ReportWindow(const std::string& region) {
        using namespace std::chrono;
        if (demo_ || !hasNotices_) return {};
        return notices_[RegionIndex(region)].pulse.Read(floor<seconds>(system_clock::now()));
    }

    NoticeStats Notices(const Filter& f) {
        using namespace std::chrono;
        const auto now=floor<seconds>(system_clock::now());
        const auto day=notices::Day(floor<days>(now+minutes(Offset(f.region))));
        if (demo_ || !hasNotices_) {
            NoticeStats empty;
            empty.through=day;
            return empty;
        }
        auto& region=notices_[RegionIndex(f.region)];
        std::lock_guard lock(region.mutex);
        const auto tick=Clock::now();
        if (region.expires<=tick || region.stats[0].through!=day) {
            auto result=WorkerConnection(false).Query(notices::read,{f.region,day,"30",minimum_});
            std::array<NoticeStats,3> data{};
            for (auto& item:data) item.through=day;
            for (int i=0;i<PQntuples(result.get());++i) {
                const std::string date=PQgetvalue(result.get(),i,0);
                const auto age=ParseDay(day)-ParseDay(date);
                const auto counts=Json::parse(PQgetvalue(result.get(),i,1));
                notices::Add(data[2],date,counts);
                if (age<days{7}) notices::Add(data[1],date,counts);
                if (date==day) notices::Add(data[0],date,counts);
            }
            if (hasSignals_ && data[2].participation) {
                auto counts=WorkerConnection(false).Query(notices::readSignals,{f.region,day,"30",minimum_});
                const auto today=ParseDay(day);
                for (int i=0;i<PQntuples(counts.get());++i) {
                    const auto age=today-ParseDay(PQgetvalue(counts.get(),i,0));
                    const int code=std::stoi(PQgetvalue(counts.get(),i,1));
                    const auto enabled=std::stoll(PQgetvalue(counts.get(),i,2));
                    const auto used=std::stoll(PQgetvalue(counts.get(),i,3));
                    const auto add=[&](NoticeStats& totals) {
                        if (!code) totals.named+=enabled;
                        else if (catalog::FindActivity(code)) {
                            auto& value=totals.features[code];
                            value[0]+=enabled;
                            value[1]+=used;
                        }
                    };
                    if (age==days{0}) add(data[0]);
                    if (age<days{7}) add(data[1]);
                    add(data[2]);
                }
            }
            region.stats=std::move(data);
            region.expires=tick+seconds{60};
        }
        auto answer=region.stats[f.period==1 ? 0 : f.period==7 ? 1 : 2];
        answer.advisoryUntil=region.pulse.Until(now);
        answer.window=region.pulse.Read(now);
        return answer;
    }

    int Save(const std::vector<Snapshot>& reports, bool early = false) {
        if (early && (demo_ || reports.size() != 1)) throw InvalidRequest{};
        const auto& s = reports.front();
        const bool bundled = reports.size() > 1;
        std::string extra;
        if (bundled) {
            Json days = Json::array();
            for (std::size_t i = 1; i < reports.size(); ++i) {
                const auto& d = reports[i];
                days.push_back({{"game_day", d.day}, {"token", d.report}, {"revision", d.revision},
                                {"payload", d.rows}, {"hatches", Json::parse(d.hatchKeys)}});
            }
            extra = days.dump();
        }
        // Acquire shared locks in ascending order before taking the INSERT
        // statement's snapshot. A concurrent cold move is observed on one
        // side or the other, never in a gap. Only parsed integer days enter
        // this lock list; all report contents are bound parameters.
        std::string begin = "BEGIN ISOLATION LEVEL READ COMMITTED; "
            "SELECT pg_advisory_xact_lock_shared(1729584092,d) FROM unnest(ARRAY[";
        for (std::size_t i = 0; i < reports.size(); ++i) {
            if (i) begin += ',';
            begin += std::to_string(reports[i].dayNumber);
        }
        begin += "]) AS days(d) ORDER BY d";
        auto& db = WorkerConnection(demo_);
        storage_.Require(db, s.rows.size() + extra.size());
        int status{};
        try {
            db.Query(begin.c_str());
            auto result = db.Query(sql::save, {s.day, s.region, s.report,
                std::to_string(s.revision), s.rows, maxReports_, maxBytes_, s.hatchKeys, maxHatches_,
                std::to_string(Offset(s.region)), firstDay_, extra, early ? "true" : "false",
                s.draft ? "true" : "false"});
            status = std::stoi(PQgetvalue(result.get(), 0, 0));
            db.Query(status == 204 ? "COMMIT" : "ROLLBACK");
        } catch (...) {
            // Closing a failed transaction releases its locks and rolls the
            // entire bundle back, including quota failures in the last day.
            db = Connection{demo_};
            throw;
        }
        if (status == 204) {
            std::lock_guard guard(signalMutex_);
            const auto before = requests_;
            requests_ += static_cast<unsigned>(reports.size());
            if (!before || (before < minReports && requests_ >= minReports)) signal_.notify_one();
        }
        return status;
    }

    std::chrono::seconds CacheDuration(const std::string& region,
                                      std::chrono::seconds maximum = std::chrono::seconds{60}) const {
        using namespace std::chrono;
        const auto local=system_clock::now()+minutes(Offset(region));
        const auto remaining=[](auto t) { return duration_cast<seconds>(floor<days>(t)+days{1}-t); };
        return std::min({maximum,remaining(local),remaining(local-hours{4})});
    }

    // Cache anonymous public totals separately from the live dashboard.
    // Publishing another batch must not make every game client hit Postgres.
    std::string Summary(const Filter& f) {
        const auto encode = [&](const std::string& day, int source, int period,
                                std::int64_t reports, std::int64_t active,
                                std::array<std::int64_t, 6> counts,bool lowerBound=false) {
            Json result={{"v", 1}, {"region", f.region}, {"through", day}, {"period", period},
                         {"source", source}, {"reports", reports}, {"active", active},
                         {"published", reports != 0}, {"counts", counts}};
            // Earlier clients require exactly nine fields on Kibo queries.
            if (lowerBound) result["reportsLowerBound"]=true;
            return result.dump();
        };
        if (IsRewardSource(f.source)) {
            const auto page=Front(f);
            std::array<std::int64_t,6> counts{};
            std::int64_t reports{};
            bool lowerBound{};
            for (const auto& d:page->days) if (d.source==f.source && d.age<f.period) {
                reports+=d.reports;
                lowerBound|=d.reportsLowerBound;
                for (std::size_t i=0;i<counts.size();++i) counts[i]+=d.kinds[i];
            }
            return encode(page->rewardsThrough,f.source,f.period,reports,reports,counts,lowerBound);
        }
        auto& cache = summaries_[f.region == "jp" ? 0 : f.region == "cn" ? 1 : 2];
        std::lock_guard lock(cache.mutex);
        const auto now = Clock::now();
        if (cache.expires <= now) {
            // Start the lifetime before reading the date to avoid caching
            // yesterday's clock across the region's 04:00 reset.
            const auto ttl = CacheDuration(f.region, std::chrono::seconds{300});
            auto result = WorkerConnection(demo_).Query(sql::summary.c_str(), {
                f.region, std::to_string(Offset(f.region)), minimum_, ""});
            if (PQntuples(result.get()) < 1) throw DatabaseError{};
            cache.through = PQgetvalue(result.get(), 0, 0);
            cache.reports.clear();
            for (int i = 0; i < PQntuples(result.get()); ++i) {
                if (PQgetisnull(result.get(), i, 1)) continue;
                const int source = std::stoi(PQgetvalue(result.get(), i, 1));
                const int period = std::stoi(PQgetvalue(result.get(), i, 2));
                cache.reports.emplace(std::pair{source, period}, encode(cache.through, source, period,
                    std::stoll(PQgetvalue(result.get(), i, 3)), std::stoll(PQgetvalue(result.get(), i, 4)),
                    Json::parse(PQgetvalue(result.get(), i, 5)).get<std::array<std::int64_t, 6>>()));
            }
            cache.expires = now + ttl;
        }
        const auto it = cache.reports.find({f.source, f.period});
        return it == cache.reports.end() ? encode(cache.through, f.source, f.period, 0, 0, {}) : it->second;
    }

    // One bounded snapshot per server, shared by all languages and periods.
    // Each store has either a real server clock or a fixed demonstration day.
    std::shared_ptr<const FrontPage> Front(const Filter& f) {
        auto& cache = fronts_[f.region == "jp" ? 0 : f.region == "cn" ? 1 : 2];
        std::lock_guard lock(cache.mutex);
        const auto now = Clock::now();
        if (cache.page && now < cache.expires) return cache.page;
        const auto ttl = CacheDuration(f.region);
        auto result = WorkerConnection(demo_).Query(sql::FrontQuery(hasDraws_,hasDates_).c_str(), {
            f.region, std::to_string(Offset(f.region)), minimum_, demo_ ? f.day : ""});
        const auto rows = PQntuples(result.get());
        if (!rows) throw DatabaseError{};
        auto page = std::make_shared<FrontPage>();
        page->through = PQgetvalue(result.get(), 0, 0);
        page->rewardsThrough = PQgetvalue(result.get(), 0, 7);
        page->days.reserve(rows);
        for (int i = 0; i < rows; ++i) {
            if (PQgetisnull(result.get(), i, 1)) continue;
            auto cell = [&](int col) { return PQgetvalue(result.get(), i, col); };
            auto& d = page->days.emplace_back();
            d.source = std::stoi(cell(1));
            d.age = std::stoi(cell(2));
            d.reports = std::stoll(cell(3));
            d.events = std::stoll(cell(4));
            d.highRarity = std::stoll(cell(5));
            d.reportsLowerBound=cell(8)[0]=='t';
            d.active=std::stoll(cell(9));
            if (!PQgetisnull(result.get(), i, 6))
                d.kinds = Json::parse(cell(6)).get<decltype(d.kinds)>();
        }
        if (hasWeekly_ && !page->through.empty()) {
            auto bins = WorkerConnection(demo_).Query(sql::weeklyHighlights, {f.region, page->through});
            for (int i = 0; i < PQntuples(bins.get()); ++i) {
                auto& row = page->weekly.emplace_back();
                for (int k = 0; k < 3; ++k) row[k] = std::stoll(PQgetvalue(bins.get(), i, k));
            }
        }
        if (hasLabor_ && !page->through.empty()) {
            auto jobs=WorkerConnection(demo_).Query(sql::laborHighlights,{f.region,page->through});
            for (int i=0;i<PQntuples(jobs.get());++i) {
                auto& row=page->labor.emplace_back();
                for (int k=0;k<7;++k) row[k]=std::stoll(PQgetvalue(jobs.get(),i,k));
            }
        }
        if (hasTalents_ && !page->through.empty()) {
            auto bins = WorkerConnection(demo_).Query(sql::talentHighlights, {f.region, page->through});
            for (int i = 0; i < PQntuples(bins.get()); ++i) {
                auto& row = page->talents.emplace_back();
                for (int k = 0; k < 4; ++k) row[k] = std::stoll(PQgetvalue(bins.get(), i, k));
            }
        }
        cache.expires = now + ttl;
        return cache.page = std::move(page);
    }

    // The plugin reads one server at a time. Send only published daily
    // aggregates and derive all three windows locally. No player key,
    // selected filter, device ID, images or per-session state is required.
    std::string Brief(Filter f) {
        auto page=Front(f);
        Json rows=Json::array();
        for (const auto& r:page->days)
            rows.push_back({r.source,r.age,r.reports,r.active,r.kinds,r.reportsLowerBound});
        f.period=30;
        const auto bulletin=Notices(f);
        Json noticesByPeriod=Json::array(), features=Json::array();
        for (int days:{1,7,30}) {
            f.period=days;
            const auto n=days==30 ? bulletin : Notices(f);
            if (n.reports) noticesByPeriod.push_back({days,n.reports,n.terms,n.reasons,n.contexts,n.times,
                n.starts,n.participation,n.enabled,n.used});
            if (n.named) {
                std::vector<std::array<std::int64_t,3>> list;
                for (const auto& [code,counts]:n.features) list.push_back({code,counts[0],counts[1]});
                std::sort(list.begin(),list.end(),[](const auto& a,const auto& b) {
                    if (a[2]!=b[2]) return a[2]>b[2];
                    if (a[1]!=b[1]) return a[1]>b[1];
                    return a[0]<b[0];
                });
                if (list.size()>10) list.resize(10);
                features.push_back({days,n.named,n.features.size(),std::move(list)});
            }
        }
        Json digest{{"v",1},{"region",f.region},{"game",page->through},{"civil",page->rewardsThrough},
                    {"days",std::move(rows)},{"today",bulletin.through},{"notices",bulletin.days},
                    {"detail",std::move(noticesByPeriod)},{"until",bulletin.advisoryUntil},
                    {"window",bulletin.window.Wire()}};
        if (!features.empty()) digest["moduleHighlights"]=std::move(features);
        if (!page->weekly.empty()) digest["weekly"] = page->weekly;
        if (!page->labor.empty()) digest["labor"]=page->labor;
        if (!page->talents.empty()) {
            digest["talents"] = page->talents;
            std::set<int> named;
            for (const auto& row : page->talents) {
                const int id = static_cast<int>(row[2]);
                if (!id || !named.insert(id).second) continue;
                const auto cn = catalog::ResolveTalent(f.directory.get(), id, 0);
                const auto jp = catalog::ResolveTalent(f.directory.get(), id, 2);
                if (cn.name.empty() || jp.name.empty()) continue;
                const auto tw = catalog::ResolveTalent(f.directory.get(), id, 1);
                const std::array labels{cn.Title(id,true), tw.Title(id,true), jp.Title(id,true)};
                // Clients reject the entire digest on an invalid label. Skip a
                // partial or unsafe translation, keeping its numeric readings.
                if (std::any_of(labels.begin(),labels.end(),[](const auto& label) {
                        return label.empty() || label.size()>144 || label.find_first_of("<>{}%#")!=std::string::npos ||
                            std::any_of(label.begin(),label.end(),[](unsigned char c){ return c<32 || c==127; });
                    })) continue;
                digest["talentNames"].push_back({id,labels[0],labels[1],labels[2]});
            }
        }
        auto text = digest.dump();
        if (text.size() > 65536) {
            digest.erase("talentNames");
            text = digest.dump();
        }
        return text;
    }

    Stats Read(const Filter& f) {
        const Key key{f.region, f.source, f.day, f.period, f.species, f.egg, f.affix,
                      f.gachaType, f.pool, f.category, f.item, f.from};
        std::uint64_t generation;
        std::vector<Species> list;
        std::string listDay;
        auto expires = Clock::time_point::max();
        {
            std::lock_guard lock(cacheMutex_);
            generation = generation_;
            auto it = cache_.find(key);
            const auto now = Clock::now();
            if (it != cache_.end() && it->second.expires > now) {
                it->second.accessed = now;
                Stats s = it->second.stats;
                auto through = std::move(s.filter.day);
                s.filter = f;
                s.filter.day = std::move(through);
                return s;
            }
            // Selecting one species leaves the date, source and complete
            // list unchanged. A capped list can depend on the selected ID,
            // so only reuse lists strictly below the 511-row cutoff.
            for (const auto& [other, item] : cache_) {
                if (IsHatchSource(f.source) || IsRewardSource(f.source)) break; // egg and mask lists also depend on species
                const auto& [region, source, day, period, species, egg, affix, type, pool, category, itemId, from] = other;
                if (region != f.region || source != f.source || day != f.day || period != f.period ||
                    item.expires <= now || item.stats.species.empty() || item.stats.species.size() >= 511)
                    continue;
                list = item.stats.species;
                listDay = item.stats.filter.day;
                expires = item.expires;
                break;
            }
        }
        auto s = Load(f, list.empty());
        bool refreshList = !list.empty() && s.filter.day != listDay;
        if (!list.empty() && f.species != 0) {
            // A second service replica can commit a correction without
            // changing this process' generation. Keep card and list in sync.
            auto selected = std::find_if(list.begin(), list.end(),
                [&](const Species& row) { return row.id == f.species; });
            refreshList |= selected == list.end() ? s.total.published : selected->data != s.total;
        }
        {
            std::lock_guard lock(cacheMutex_);
            if (!list.empty() && generation != generation_) refreshList = true;
            if (generation == generation_ && !refreshList) {
                if (!list.empty()) s.species = std::move(list);
                const auto now = Clock::now();
                if (cache_.size() >= 48 && !cache_.contains(key)) {
                    // Sorting by the query key would evict the same popular
                    // source whenever a new species was selected.
                    auto oldest = std::min_element(cache_.begin(), cache_.end(),
                        [](const auto& a, const auto& b) { return a.second.accessed < b.second.accessed; });
                    cache_.erase(oldest);
                }
                cache_.insert_or_assign(key, Cached{std::min(expires, now + CacheDuration(f.region)), now, s});
            }
        }
        if (refreshList) s = Load(f, true);
        s.filter.q = f.q;
        s.filter.eggQuery = f.eggQuery;
        return s;
    }

    void Run(std::stop_token stop) {
        using namespace std::chrono_literals;
        Connection db{demo_};
        Clock::time_point nextCompact{};
        auto retry = 5s;
        while (!stop.stop_requested()) {
            {
                std::lock_guard guard(signalMutex_);
                requests_ = 0;
            }
            auto maintenance = Clock::time_point{};
            try {
                storage_.Require(db, 0, 0, true);
                auto lock = db.Query("SELECT pg_try_advisory_lock(1729584091, 2)");
                if (PQgetvalue(lock.get(), 0, 0)[0] == 't') {
                    bool compact = Clock::now() >= nextCompact;
                    maintenance = Refresh(db, stop, compact);
                    if (compact && !stop.stop_requested()) {
                        PackCold(db, stop, false);
                        nextCompact = Clock::now() + 15min;
                    }
                    db.Query("SELECT pg_advisory_unlock(1729584091, 2)");
                }
                retry = 5s;
            } catch (const QuotaReached&) {
                // Drop advisory locks and leave every pending revision intact.
                db = Connection{demo_};
                std::unique_lock guard(signalMutex_);
                signal_.wait_for(guard, stop, 5min, [this] { return requests_ != 0; });
                continue;
            } catch (...) {
                db = Connection{demo_};
                std::cerr << "Daily publication deferred for " << retry.count()
                          << "s. Pending revisions stay queued.\n";
                std::unique_lock guard(signalMutex_);
                signal_.wait_for(guard, stop, retry, [] { return false; });
                retry = std::min(retry * 2, 300s);
                continue;
            }
            std::unique_lock guard(signalMutex_);
            if (maintenance != Clock::time_point{} && !requests_) {
                // A single instance only needs to wake at rollover or on a
                // new delivery. Replicas may also check for work left by a
                // peer which exited between committing and publishing.
                guard.unlock();
                db = Connection{demo_};
                guard.lock();
                if (idleCheck_.count()) maintenance = std::min(maintenance, Clock::now() + idleCheck_);
                signal_.wait_until(guard, stop, maintenance, [this] { return requests_ != 0; });
                if (!requests_) continue;
            }
            // Coalesce bursts without sleeping past a regional day boundary.
            const auto now = Clock::now();
            if (maintenance == Clock::time_point{}) maintenance = now + 60s;
            signal_.wait_until(guard, stop, std::min(maintenance, now + 5s), [] { return false; });
            signal_.wait_until(guard, stop, std::min(maintenance, now + 60s),
                [this] { return requests_ >= static_cast<unsigned>(minReports); });
        }
    }
};

} // namespace kibo
