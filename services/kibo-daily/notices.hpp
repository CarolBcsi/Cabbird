#pragma once

#include "protocol.hpp"
#include "web/features.hpp"

#include <deque>
#include <mutex>
#include <set>

namespace kibo::notices {

// The receipt is a per-incident retry key, never a player token.
// Keep only separate marginal totals. It is deliberately impossible to
// query an individual's usage, notification, reason and duration together.
inline constexpr auto schema=R"sql(
CREATE TABLE IF NOT EXISTS kibo_special.notice_receipts (
    region text NOT NULL, receipt uuid NOT NULL, game_day date NOT NULL,
    PRIMARY KEY (region,receipt)
);
ALTER TABLE kibo_special.notice_receipts ADD COLUMN IF NOT EXISTS expire_on date;
CREATE INDEX IF NOT EXISTS notice_retention ON kibo_special.notice_receipts (game_day);
CREATE INDEX IF NOT EXISTS notice_expiry ON kibo_special.notice_receipts(region,expire_on);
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
    INSERT INTO kibo_special.notice_receipts(region,receipt,game_day,expire_on)
    VALUES ($1,$2::uuid,$3::date,CASE WHEN $7::int=0 THEN 'infinity'::date ELSE $3::date+$7::int END)
    ON CONFLICT DO NOTHING RETURNING 1
), updated AS (
    INSERT INTO kibo_special.notice_totals AS t(region,game_day,tally)
    SELECT $1,$3::date,$4::bigint[] FROM accepted
    ON CONFLICT (region,game_day) DO UPDATE SET
        tally=ARRAY(SELECT coalesce(t.tally[i],0)+EXCLUDED.tally[i] FROM generate_subscripts(EXCLUDED.tally,1) AS i ORDER BY i)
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
    int slot{}, band{}, retentionDays{30};
    bool recent{};
    std::string metrics;
    std::string signals{"[]"};
};

inline Submission Parse(std::string_view body) {
    if (body.size()>8192) throw InvalidRequest{};
    const auto j=ParseDocument(body);
    if (!j.is_object() || j.size()!=11u+j.count("estimate")+j.count("signals")+j.count("band")+j.count("hold")) throw InvalidRequest{};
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
    if (j.contains("hold")) {
        // Coarse retention only. Never accept the exact deadline or an arbitrary TTL.
        constexpr int days[]{30, 370, 3662, 36602, 0};
        s.retentionDays=days[Integer(j["hold"],0,4)];
    }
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
    const int term=Integer(j["term"],0,11);
    group(term,12);
    // Legacy week-to-month bins straddle 30 days. Keep the conservative
    // lower bound for longer bins and never promote an ambiguous report.
    s.band=term==0 || term==6 ? 0 : term<6 ? 1 : term==7 ? 2 : term==8 ? 3 : 4;
    if (j.contains("band")) {
        const int band=Integer(j["band"],0,4);
        if (band!=s.band && !(term==6 && (band==1 || band==2)) &&
            !(term==7 && band==3)) throw InvalidRequest{};
        s.band=band;
    }
    group(Integer(j["reason"],0,5),6);
    group(Integer(j["context"],0,2),3);
    group(s.slot,8);
    group(Integer(j["start"],-1,7)+1,9);
    for (int bit:{1,2}) for (int i=0;i<8;++i)
        add(opted && (Integer(activity[i],0,3)&bit));
    const int estimate=j.contains("estimate") ? Integer(j["estimate"],1,5) : 0;
    if (estimate && term) throw InvalidRequest{};
    for (int i=1;i<=5;++i) add(i==estimate);
    s.metrics+='}';
    return s;
}

// Report receipts are deduplicated before Observe. Keep at most 1800
// per-second totals and five transient network keys for the old burst rule.
// A second receipt on one network counts towards duration mix, never quorum.
class Pulse {
    static constexpr std::size_t networks=5;
    struct Entry { std::size_t peer; steady_clock::time_point seen; };
    struct Bin {
        sys_seconds second;
        int total{},month{},year{},decade{},unclear{};
    };
    std::deque<Entry> peers_;
    std::deque<Bin> bins_;
    std::mutex mutex_;
    sys_seconds until_{}, window_{};
    void Trim(sys_seconds utc) {
        while (!bins_.empty() && bins_.front().second<=utc-minutes{30}) bins_.pop_front();
    }
public:
    void Observe(std::size_t peer,steady_clock::time_point now,sys_seconds utc,int band=0) {
        std::lock_guard lock(mutex_);
        // Concurrent commits can enter in the reverse order within a second.
        if (!bins_.empty() && utc<bins_.back().second) utc=bins_.back().second;
        Trim(utc);
        if (bins_.empty() || utc>=window_+minutes{30}) window_=utc;
        if (bins_.empty() || bins_.back().second!=utc) bins_.push_back({utc});
        auto& bin=bins_.back();
        ++bin.total;
        bin.month+=band>=2;
        bin.year+=band>=3;
        bin.decade+=band>=4;
        bin.unclear+=!band;
        while (!peers_.empty() && peers_.front().seen<=now-minutes{30}) peers_.pop_front();
        if (std::any_of(peers_.begin(),peers_.end(),[&](const auto& p){return p.peer==peer;})) return;
        if (peers_.size()>=networks) peers_.pop_front();
        peers_.push_back({peer,now});
        if (peers_.size()==networks && utc>=until_) until_=utc+minutes{30};
    }

    NoticeWindow Read(sys_seconds utc) {
        std::lock_guard lock(mutex_);
        Trim(utc);
        NoticeWindow out;
        if (bins_.empty()) return out;
        out.id=window_.time_since_epoch().count();
        out.until=(bins_.back().second+minutes{30}).time_since_epoch().count();
        for (const auto& b:bins_) {
            out.total+=b.total;
            out.month+=b.month;
            out.year+=b.year;
            out.decade+=b.decade;
            out.unclear+=b.unclear;
        }
        out.concentrated=until_>utc;
        out.level=1;
        if (out.month || out.concentrated) out.level=2;
        if (out.year || (out.month>=3 && 2LL*out.month>=out.total)) out.level=3;
        if (out.decade || (out.year>=2 && 3LL*out.year>=out.total)) out.level=4;
        return out;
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
    if (counts.size()>=index+out.estimates.size()) merge(out.estimates);
}

inline std::string Describe(const Filter& f,const NoticeStats& d) {
    return Json{{"v",1},{"region",f.region},{"period",f.period},{"through",d.through},
        {"published",d.reports!=0},{"reports",d.reports},{"terms",d.terms},{"estimates",d.estimates},{"reasons",d.reasons},
        {"contexts",d.contexts},{"times",d.times},{"starts",d.starts},{"participation",d.participation},
        {"enabled",d.enabled},{"used",d.used},{"until",d.advisoryUntil},{"window",d.window.Wire()},
        {"named",d.named},{"features",d.features}}.dump();
}

} // namespace kibo::notices
