#pragma once

#include "protocol.hpp"
#include "web/features.hpp"

#include <deque>
#include <mutex>
#include <set>

namespace kibo::notices {

// The receipt is a random per-incident retry key, never a player token.
// Keep only separate marginal totals. It is deliberately impossible to
// query an individual's usage, notification, reason and duration together.
inline constexpr auto schema=R"sql(
CREATE TABLE IF NOT EXISTS kibo_special.notice_receipts (
    region text NOT NULL, receipt uuid NOT NULL, game_day date NOT NULL,
    PRIMARY KEY (region,receipt)
);
CREATE INDEX IF NOT EXISTS notice_retention ON kibo_special.notice_receipts (game_day);
CREATE TABLE IF NOT EXISTS kibo_special.notice_totals (
    region text NOT NULL, game_day date NOT NULL, tally bigint[] NOT NULL,
    PRIMARY KEY (region,game_day)
);
-- Marginal counts only. Code zero is the number of reports opting in.
-- There is deliberately no column connecting a feature to a receipt.
CREATE TABLE IF NOT EXISTS kibo_special.notice_signals (
    region text NOT NULL, game_day date NOT NULL, code smallint NOT NULL,
    enabled bigint NOT NULL, used bigint NOT NULL,
    PRIMARY KEY (region,game_day,code)
);
)sql";

// A single statement commits both the receipt and all counters. A retry
// (even after a lost response or concurrent POST) cannot increment either.
inline constexpr auto save=R"sql(
WITH accepted AS (
    INSERT INTO kibo_special.notice_receipts(region,receipt,game_day)
    VALUES ($1,$2::uuid,$3::date)
    ON CONFLICT DO NOTHING RETURNING 1
), updated AS (
    INSERT INTO kibo_special.notice_totals AS t(region,game_day,tally)
    SELECT $1,$3::date,$4::bigint[] FROM accepted
    ON CONFLICT (region,game_day) DO UPDATE SET
        tally=ARRAY(SELECT t.tally[i]+EXCLUDED.tally[i] FROM generate_subscripts(t.tally,1) AS i ORDER BY i)
        WHERE t.tally[1]<$5::int
    RETURNING 1
), signals AS (
    INSERT INTO kibo_special.notice_signals AS g(region,game_day,code,enabled,used)
    SELECT $1,$3::date,(bit->>0)::smallint,((bit->>1)::int & 1),(((bit->>1)::int & 2) >> 1)
    FROM updated CROSS JOIN jsonb_array_elements($6::jsonb) AS r(bit)
    ORDER BY (bit->>0)::smallint
    ON CONFLICT (region,game_day,code) DO UPDATE SET
        enabled=g.enabled+EXCLUDED.enabled, used=g.used+EXCLUDED.used
)
SELECT EXISTS(SELECT FROM accepted), EXISTS(SELECT FROM updated)
)sql";

inline constexpr auto read=R"sql(
SELECT game_day::text, array_to_json(tally) FROM kibo_special.notice_totals
WHERE region=$1 AND game_day BETWEEN $2::date-($3::int-1) AND $2::date AND tally[1]>=$4::int
ORDER BY game_day DESC
)sql";

inline constexpr auto readSignals=R"sql(
SELECT s.game_day::text,s.code,s.enabled,s.used
FROM kibo_special.notice_signals s JOIN kibo_special.notice_totals t USING(region,game_day)
WHERE s.region=$1 AND s.game_day BETWEEN $2::date-($3::int-1) AND $2::date AND t.tally[1]>=$4::int
ORDER BY s.game_day DESC,s.code
)sql";

using namespace std::chrono;
inline std::string Day(sys_days d) {
    const year_month_day ymd{d};
    return std::to_string(int(ymd.year()))+"-"+std::to_string(100u+unsigned(ymd.month())).substr(1)+"-"+
        std::to_string(100u+unsigned(ymd.day())).substr(1);
}

struct Submission {
    std::string region, receipt, day;
    int slot{};
    bool recent{};
    std::string metrics;
    std::string signals{"[]"};
};

inline Submission Parse(std::string_view body) {
    if (body.size()>8192) throw InvalidRequest{};
    const auto j=ParseDocument(body);
    if (!j.is_object() || j.size()!=(j.contains("signals") ? 12u : 11u)) throw InvalidRequest{};
    for (const auto* key:{"v","region","receipt","day","slot","start","term","reason","context","recent","activity"})
        if (!j.contains(key)) throw InvalidRequest{};
    Integer(j["v"],1,1);
    if (!j["region"].is_string() || !j["receipt"].is_string() || !j["day"].is_string() ||
        !j["recent"].is_boolean()) throw InvalidRequest{};
    Submission s;
    s.region=j["region"].get<std::string>();
    CheckRegion(s.region);
    s.receipt=j["receipt"].get<std::string>();
    if (s.receipt.size()!=32 || s.receipt.find_first_not_of("0123456789abcdef")!=std::string::npos)
        throw InvalidRequest{};
    s.day=j["day"].get<std::string>();
    if (Day(ParseDay(s.day))!=s.day) throw InvalidRequest{};
    s.slot=Integer(j["slot"],0,7);
    s.recent=j["recent"].get<bool>();
    const auto& activity=j["activity"];
    const bool opted=!activity.is_null();
    if (opted && (!activity.is_array() || activity.size()!=8)) throw InvalidRequest{};
    if (j.contains("signals")) {
        const auto& rows=j["signals"];
        if (!opted || !rows.is_array() || rows.empty() || rows.size()>catalog::activities.size())
            throw InvalidRequest{};
        std::set<int> unique;
        for (const auto& row:rows) {
            if (!row.is_array() || row.size()!=2) throw InvalidRequest{};
            const int code=Integer(row[0],160,4096);
            if (!catalog::FindActivity(code) || !unique.insert(code).second) throw InvalidRequest{};
            Integer(row[1],1,3);
        }
        auto counts=rows;
        counts.push_back({0,1});
        s.signals=counts.dump();
    }
    s.metrics=opted ? "{1,1" : "{1,0";
    auto add=[&](bool flag) { s.metrics+=flag ? ",1" : ",0"; };
    const auto group=[&](int value,int count) {
        for (int i=0;i<count;++i) add(i==value);
    };
    group(Integer(j["term"],0,11),12);
    group(Integer(j["reason"],0,5),6);
    group(Integer(j["context"],0,2),3);
    group(s.slot,8);
    group(Integer(j["start"],-1,7)+1,9);
    for (int bit:{1,2}) for (int i=0;i<8;++i)
        add(opted && (Integer(activity[i],0,3)&bit));
    s.metrics+='}';
    return s;
}

// A burst is an observation of independent submission networks, never an
// estimate of banned users. Only newly committed, prompt reports qualify.
// Retain at most the last five distinct transient peer keys in memory.
class Pulse {
    static constexpr std::size_t networks=5; // publication and corroboration are independent
    struct Entry { std::size_t peer; steady_clock::time_point seen; };
    std::deque<Entry> peers_;
    std::mutex mutex_;
    sys_seconds until_{};
public:
    void Observe(std::size_t peer,steady_clock::time_point now,sys_seconds utc) {
        std::lock_guard lock(mutex_);
        while (!peers_.empty() && peers_.front().seen<=now-minutes{30}) peers_.pop_front();
        if (std::any_of(peers_.begin(),peers_.end(),[&](const auto& p){ return p.peer==peer; })) return;
        if (peers_.size()>=networks) peers_.pop_front();
        peers_.push_back({peer,now});
        if (peers_.size()==networks && utc>=until_) until_=utc+minutes{30};
    }

    std::int64_t Until(sys_seconds utc) {
        std::lock_guard lock(mutex_);
        return until_>utc ? until_.time_since_epoch().count() : 0;
    }
};

inline void Add(NoticeStats& out,const std::string& day,const Json& counts) {
    const auto n=counts.at(0).get<std::int64_t>();
    const auto participants=counts.at(1).get<std::int64_t>();
    if (n<minReports) return;
    out.days.emplace_back(day,n);
    out.reports+=n;
    out.participation+=participants;
    std::size_t index=2;
    const auto merge=[&](auto& group) {
        for (auto& cell:group) cell+=counts.at(index++).get<std::int64_t>();
    };
    merge(out.terms);
    merge(out.reasons);
    merge(out.contexts);
    merge(out.times);
    merge(out.starts);
    merge(out.enabled);
    merge(out.used);
}

inline std::string Describe(const Filter& f,const NoticeStats& d) {
    return Json{{"v",1},{"region",f.region},{"period",f.period},{"through",d.through},
        {"published",d.reports!=0},{"reports",d.reports},{"terms",d.terms},{"reasons",d.reasons},
        {"contexts",d.contexts},{"times",d.times},{"starts",d.starts},{"participation",d.participation},
        {"enabled",d.enabled},{"used",d.used},{"until",d.advisoryUntil},
        {"named",d.named},{"features",d.features}}.dump();
}

} // namespace kibo::notices
