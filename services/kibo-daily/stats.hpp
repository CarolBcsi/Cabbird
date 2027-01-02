#pragma once

#include "web/catalog.hpp"
#include "web/atlas_planner.hpp"
#include "web/atlas_explore_filter.hpp"

#include <array>
#include <cstdint>
#include <map>
#include <memory>
#include <numeric>
#include <string>
#include <utility>
#include <vector>

namespace kibo {

inline constexpr int minReports = 1;
// Separate reporting family in the existing nine-column envelope.
// Memory openings are never included in the all-gacha rollup.
inline constexpr int memoryType = 32765;
inline bool IsMemory(int id) { return id>=1810001 && id<=1810003; }
inline bool IsRewardSource(int source) { return source==12 || source==13; }

namespace web { struct Directory; }

struct Filter {
    std::string region = "jp";
    int source = 3;  // -7..-5 hatches, -4 ordinary captures, -3..-1 special unions, 0..11 field
    int species = 0; // 0 all
    std::string day;
    std::string q;   // display-only species search, never part of a database query
    int period = 1;  // 1, 7, 30 calendar days, or 0 for all days through day
    std::string artOrigin; // deployment setting, never a query parameter
    int rank = -1;   // -3 active reports, -2 specials, -1 all, 0..5 individual types
    int page = 1;
    int workJob{}, workPage{1}; // presentation only, independent of the species pager
    bool hasArt = true; // computed from the server's asset inventory or CDN
    int aptitude = 0; // 0 all, 1..5 by special type, 6 ordinary hatches
    int egg = 0;      // 0 all matched eggs
    int affix = -2;   // -2 all masks, -1 unread, 0 none, 1..4095 exact combination
    std::string eggQuery; // display-only egg or candidate species search
    std::shared_ptr<const web::Directory> directory{}; // optional display labels, never persisted with reports
    bool demo{}; // an independently provisioned, synthetic catalog
    bool hasDemo{};
    // Directory filter fields apply only to the catalog route.
    std::string book, edition, collection, reference, within;
    std::string site, topic, original;
    web::planner::Model plan;
    web::explore::Choice survey;
    bool dexGuides{}; // Supplementary traditional Chinese edition of the public guides.
    int studyFrom{},studyTo{},studyEarned{};
    int badgeProgress{-1},badgePace{};
    int achievementPoints{-1}; // optional comparison against published milestones
    int atlasPick{}; // 1-based position in a paged list, negative for cross-category search.
    bool allLifeSections{}; // Back link from a typed result to the whole handbook.
    int entry{};
    bool notices{}; // Community bulletin page, never an observation source.
    std::string language{"zh-CN"};
    std::string theme; // Presentation only, empty follows the system.
    std::string from; // optional inclusive first game day of a banner comparison
    bool explicitDay{};
    int gachaType{}, pool{}, category{}, item{}; // sources 12/13, zero selects all
};

inline bool IsHatchSource(int source) {
    return source == -5 || source == -6 || source == -7;
}

inline const char* TopicPath(int source) {
    if (source == 12) return "/draws";
    if (source == 13) return "/memory";
    return IsHatchSource(source) ? "/hatch" : "/wild";
}

inline bool HasKindPanels(const Filter& filter) {
    return IsHatchSource(filter.source) ||
        (filter.species != 0 && (filter.source == 1 || filter.source == 5 || filter.source == -2));
}

struct Counts {
    std::int64_t reports{}; // all reports, including empty ones, for the published days
    std::int64_t active{};  // reports with at least one matching entry
    std::int64_t special{}; // reports with at least one matching special
    std::array<std::int64_t, 6> counts{};    // individual Kibo, indexed by PetSpecialType
    std::array<std::int64_t, 6> players{};   // one report can have several types
    std::array<std::int64_t, 6> frequency{}; // per-report matches, all types on hatch pages
    std::array<std::int64_t, 9> grades{};    // only known grades, F through SSS
    std::array<std::int64_t, 6> crowns{};    // pet_talent ID 1..6
    std::array<std::array<std::int64_t, 9>, 6> axes{}; // six complete Comprehension level histograms
    bool published{}; // ordinary captures expose the three histograms only
    bool maskedGrades{}, maskedCrowns{}, maskedAxes{}; // at least one positive, low-support day
    std::array<std::int64_t, 7> tail{}; // 5–9, 10–14, 15–19, 20–29, 30–49, 50–99, 100+

    bool operator==(const Counts&) const = default;
};

struct Daily {
    std::string day;
    Counts data;
};

struct Species {
    int id{};
    Counts data;
};

struct Rainbow {
    int kind{};
    // -1 suppresses a positive small sample. read == 0 means no complete
    // observation, whereas read > 0 and colored == 0 is an observed zero.
    std::int64_t read{}, colored{};
    std::array<std::int64_t, catalog::rainbow.size()> carries{};
    // New game versions can supply more numeric IDs before names are known.
    std::vector<std::pair<int, std::int64_t>> extra{};
};

struct FieldCounts {
    bool published{};
    std::int64_t reports{}, minutes{}, deaths{}, initial{}, later{}, renewed{};
    std::int64_t reportsWithRenewed{}, reportsWithRenewedAfterDeath{}, renewedAfterDeath{}, deathsBeforeRenewed{};
    std::int64_t twoPassReports{};
};

struct FieldDay {
    std::string day;
    FieldCounts data;
};

struct PairCounts {
    bool published{};
    std::int64_t reports{}, pairs{}, withRenewed{}, renewed{};
};

struct FocusCounts {
    int species{}, band{};
    std::int64_t reports{}, pairs{}, following{}, same{};
    std::int64_t otherReports{}, otherPairs{}, otherFollowing{}, otherSame{};
};

struct StarGroup {
    std::int64_t reports{}, defeats{}, renewed{}, starRenewed{}, withRenewal{}, beforeFirst{};
};
struct FieldStats {
    struct Gap { int species{},kind{}; std::int64_t seen{},caught{}; };
    std::int64_t recovered{};
    std::vector<Gap> captureGaps;
    std::map<int,StarGroup> byInitialStars;
    FieldCounts total;
    std::array<FieldCounts, 4> durations{}; // 0..14, 15..59, 60..179, 180+ minutes
    std::array<FieldCounts, 6> deaths{};    // 0, 1..9, 10..49, 50..99, 100..299, 300+
    std::array<std::array<FieldCounts, 6>, 4> grid{};
    std::vector<FieldDay> days;
    std::array<PairCounts, 6> pairs{};      // same death bands in the first 15 minutes
    std::vector<FocusCounts> focus;         // both cohorts met the daily disclosure threshold
};

struct Hourly {
    int world{}, hour{}, basis{};
    std::int64_t quantity{}, reports{};
    // Suppressed types stay distinct from observed zeroes.
    std::array<std::int64_t, 6> kinds{};
};
struct Coverage {
    int world{}, hour{};
    std::int64_t seconds{}, reports{}, renewed{}, matchedSeconds{};
};

inline bool HasTimeline(int source) {
    return source == 3 || source == 8 || source == 9 || source == 11 ||
           source == -2 || source == 5 || source == -5 || source == -6;
}

// A day/pool/item/hour group contributes at most one report per daily token.
// Counts are independent of Kibo participation even in mixed submissions.
struct DrawGroup {
    int type{}, pool{}, category{}, item{}, hour{-1};
    std::string day;
    std::string firstObserved, lastObserved; // selected, published days only, not an event schedule
    std::int64_t reports{}, pulls{}, denominator{};
    std::int64_t sourceReports{}; // original receipts, not civil-day participations
    bool sourceReportsLowerBound{};
    bool reportsLowerBound{};
    std::array<std::int64_t,5> rarity{}; // unknown, 1, R (3★), SR (4★), SSR (5★)
    std::array<std::int64_t,3> featured{}; // not classified, lost, featured
    std::array<std::int64_t,11> intervals{}; // unknown, 1..10, ..., 81..90, 91+
    std::int64_t gapSum{};
};

struct DrawStudy {
    DrawGroup total;
    std::vector<DrawGroup> types, pools, categories, items, days, hours;
};

using QuantityBins=std::map<std::int64_t,std::int64_t>;

struct LaborCounts {
    std::int64_t read{};
    std::map<int,QuantityBins> scores;  // job, original score, individual count
};

struct TalentCounts {
    std::int64_t read{};
    std::map<int, std::int64_t> bins;
};

struct Stats {
    Filter filter;
    Counts total;                 // selected period, source and species
    std::array<TalentCounts, 6> talents{};
    std::array<LaborCounts,6> labor{};
    std::map<int, std::array<std::int64_t, 6>> weekly{};
    std::vector<Daily> days;      // published days within the last 30 calendar days, newest first
    std::vector<Species> species; // selected period and source, before display-only filtering
    Counts observed;              // same period and species, source 3 only
    Counts caught;                // same period and species, union of sources 1 and 5
    Counts confirmedCatches;
    Counts respawns;
    Counts allDefeats;            // ordinary and special, source 10
    Counts defeated;              // same period and species, source 7 only
    std::array<Counts, 5> byKind{}; // captured or hatched, indexed by special type minus one
    std::array<Rainbow, 3> rainbow{{{2}, {3}, {5}}};
    std::vector<Species> eggs;      // matched eggs at selected species, affix and time
    std::vector<Species> affixes;   // observed masks at selected species, egg and time
    Counts ordinary;                // aptitude panels for ordinary hatches
    std::string lastClosedDay;      // region's most recent completed game day, even on historical pages
    DrawStudy draws;
    FieldStats field;               // whole overworld, independent of selected species
    std::vector<Hourly> hours;       // only selected source, species, egg and affix
    std::vector<Coverage> watch;     // matched denominator available for confirmed renewals
    std::array<QuantityBins,7> quantities; // 0..5 individual kinds, 6 all matches
};

struct Distribution {
    QuantityBins exact;
    // Older published days cannot always be split. Keep each unresolved
    // range separate from exact cells, with no invented midpoint.
    std::array<std::int64_t,7> ranges{};
    std::int64_t unsplit{};
};

inline Distribution PerReport(const Stats& stats,std::size_t k) {
    const auto& c=stats.total;
    Distribution out;
    if (!c.reports) return out;
    out.exact=stats.quantities.at(k);
    const bool total=k==6;
    const auto active=total ? c.active : c.players.at(k);
    auto qty=total ? std::accumulate(c.counts.begin(),c.counts.end(),std::int64_t{}) : c.counts.at(k);
    if (c.reports>active) out.exact[0]=c.reports-active;
    if (total) {
        for (int n=1;n<5;++n) if (c.frequency[n]) out.exact[n]=c.frequency[n];
        out.ranges=c.tail;
    }
    auto left=active;
    constexpr std::array<int,7> edges{5,10,15,20,30,50,100};
    for (const auto& [n,count]:out.exact) {
        if (!n) continue;
        left-=count;
        qty-=n*count;
        if (total && n>=5) {
            std::size_t i=0;
            while (i+1<edges.size() && n>=edges[i+1]) ++i;
            out.ranges[i]-=count;
        }
    }
    // The sum and the number of reports can uniquely determine the missing
    // values, for example a single report with 13 observations.
    if (left==1 && qty>0) {
        ++out.exact[qty];
        out.ranges={};
    } else if (!total && left==qty) {
        if (left>0) out.exact[1]=left;
    } else if (total) {
        std::int64_t minimum{},known{};
        for (std::size_t i=0;i<edges.size();++i) {
            minimum+=edges[i]*out.ranges[i];
            known+=out.ranges[i];
        }
        if (known==left && qty==minimum) {
            for (std::size_t i=0;i<edges.size();++i) if (out.ranges[i]) out.exact[edges[i]]+=out.ranges[i];
            out.ranges={};
        } else out.unsplit=left-known;
    } else out.unsplit=left;
    return out;
}

// Published observations only, indexed by age (0 = last closed game day).
// Keep missing groups distinct from a published day with zero events.
struct PublicDay {
    int source{}, age{};
    std::int64_t reports{}, events{}, highRarity{};
    std::array<std::int64_t, 6> kinds{};
    bool reportsLowerBound{};
    std::int64_t active{};
};

struct FrontPage {
    std::string through;
    std::vector<PublicDay> days;
    std::string rewardsThrough;
    std::vector<std::array<std::int64_t,4>> talents{};
    std::vector<std::array<std::int64_t,7>> labor{};
    std::vector<std::array<std::int64_t,3>> weekly{};
};

// Counts of newly accepted reports, never accounts or a server population.
// Subsets are cumulative. Only directly supported durations contribute.
struct NoticeWindow {
    std::int64_t id{}, until{};
    int total{}, month{}, year{}, decade{}, unclear{}, level{};
    bool concentrated{};
    auto Wire() const {
        return std::array<std::int64_t,9>{id,until,total,month,year,decade,unclear,level,concentrated ? 1 : 0};
    }
};

// A single anonymous contribution is sufficient. Do not send receipt keys to the renderer.
struct NoticeStats {
    NoticeWindow window;
    std::string through;
    std::int64_t reports{}, participation{}, named{};
    std::map<int, std::array<std::int64_t,2>> features;
    std::array<std::int64_t,12> terms{};
    std::array<std::int64_t,5> estimates{};
    std::array<std::int64_t,6> reasons{};
    std::array<std::int64_t,3> contexts{};
    std::array<std::int64_t,8> times{};
    std::array<std::int64_t,9> starts{};
    std::array<std::int64_t,8> enabled{}, used{};
    std::vector<std::pair<std::string,std::int64_t>> days;
    std::int64_t advisoryUntil{};
};

std::string RenderNotices(const Filter& f,const NoticeStats& data);
std::string RenderFront(Filter filter, const FrontPage& data);
std::string RenderNews(const Filter& f);

std::string RenderAtlas(const Filter& f);
std::string RenderPage(const Stats& stats);

} // namespace kibo
