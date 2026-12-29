#pragma once

#include <nlohmann/json.hpp>

#include <algorithm>
#include <array>
#include <chrono>
#include <cstdint>
#include <stop_token>
#include <string>
#include <string_view>
#include <vector>

namespace kibo::web::codes {

// No links, markup, rewards or user-submitted text are stored in a record.
// The two lists must independently identify the code and the same regional server.
struct Entry {
    std::string region, code, channel, published, until; // Local YYYY-MM-DD [HH:MM].
    bool publisher{}, archived{};
};

struct Book {
    std::vector<Entry> rows;
    std::int64_t attempted{}, checked{}; // UTC seconds.
    std::string revision; // Date on the upstream list, distinct from our fetch time.
};

namespace detail {
using View = std::string_view;
inline constexpr char Owl[] = "https://gachaowl.com/games/azur-promilia/codes/";
inline constexpr char Dex[] = "https://promiliadex.com/codes/";
inline constexpr char Japan[] = "https://x.com/AzurPromilia_JP/status/2125892182511083828";
inline constexpr char China[] = "https://www.wegame.com.cn/act/wegame/lsxyly20261022vx41absdix5r/";
inline constexpr std::size_t Limit = 128;
inline constexpr std::int64_t Interval = 6*3600;

inline std::int64_t Now() {
    return std::chrono::duration_cast<std::chrono::seconds>(
        std::chrono::system_clock::now().time_since_epoch()).count();
}

inline int Digits(View s) {
    if (s.empty() || s.size()>4) return -1;
    int n=0;
    for (char c : s) {
        if (c<'0' || c>'9') return -1;
        n=n*10+(c-'0');
    }
    return n;
}

inline std::int64_t Midnight(View s) {
    using namespace std::chrono;
    if (s.size()!=10 || s[4]!='-' || s[7]!='-') return 0;
    int y=Digits(s.substr(0,4)), m=Digits(s.substr(5,2)), d=Digits(s.substr(8,2));
    if (y<2026 || y>2099 || m<1 || d<1) return 0;
    year_month_day date{year{y},month{static_cast<unsigned>(m)},day{static_cast<unsigned>(d)}};
    return date.ok() ? duration_cast<seconds>(sys_days{date}.time_since_epoch()).count() : 0;
}

inline int Offset(View region) { return region=="jp" ? 9 : 8; }

// The displayed last minute is inclusive. Use the server's clock even in another UI language.
inline std::int64_t End(const Entry& e) {
    View s=e.until;
    if (s.size()!=16 || s[10]!=' ' || s[13]!=':') return 0;
    auto day=Midnight(s.substr(0,10));
    auto hour=Digits(s.substr(11,2)), minute=Digits(s.substr(14,2));
    if (!day || hour<0 || hour>23 || minute<0 || minute>59) return 0;
    return day + (hour-Offset(e.region))*3600 + (minute+1)*60;
}

struct Store {
    View id, cn, tw, ja;
};
inline constexpr Store Stores[] = {
    {"WeGame","WeGame","WeGame","WeGame"}, {"TapTap","TapTap","TapTap","TapTap"},
    {"bilibili","哔哩哔哩","嗶哩嗶哩","bilibili"},
    {"Haoyou Kuaibao","好游快爆","好遊快爆","好游快爆"},
    {"Xiaomi","小米","小米","Xiaomi"}, {"4399","4399","4399","4399"},
    {"Douyin","抖音","抖音","Douyin"}, {"Huawei","华为","華為","Huawei"},
    {"Lenovo","联想","聯想","Lenovo"}
};

inline bool Valid(const Entry& e, std::int64_t checked) {
    if (e.region!="jp" && e.region!="cn" && e.region!="global") return false;
    if (e.code.size()<4 || e.code.size()>24 ||
        e.code.find_first_not_of("ABCDEFGHIJKLMNOPQRSTUVWXYZ0123456789")!=View::npos ||
        e.code.find_first_of("ABCDEFGHIJKLMNOPQRSTUVWXYZ")==View::npos) return false;
    if (!e.channel.empty() && (e.region!="cn" || std::none_of(std::begin(Stores),std::end(Stores),
        [&](auto& store){return store.id==e.channel;}))) return false;
    if (e.code=="AZPR1126" && (e.region!="jp" || !e.publisher)) return false;
    if (e.code=="LSXYWEGAME1126" && (e.channel!="WeGame" || !e.publisher)) return false;
    if (e.code.starts_with("LSXY") && e.region!="cn") return false;
    auto published=Midnight(e.published);
    return published && published<=checked+Offset(e.region)*3600 &&
        (e.until.empty() || End(e)>published-Offset(e.region)*3600);
}

inline bool Same(const Entry& a,const Entry& b) {
    return a.region==b.region && a.code==b.code;
}

inline View Between(View html, View left, View right) {
    auto start=html.find(left);
    if (start==View::npos) return {};
    html.remove_prefix(start+left.size());
    auto end=html.find(right);
    return end==View::npos ? View{} : html.substr(0,end);
}

inline std::string EnglishDate(View date) {
    constexpr View months[]={"Jan","Feb","Mar","Apr","May","Jun","Jul","Aug","Sep","Oct","Nov","Dec"};
    auto comma=date.find(", ");
    if ((comma!=5 && comma!=6) || date.size()!=comma+6 || date[3]!=' ') return {};
    auto m=std::find(std::begin(months),std::end(months),date.substr(0,3));
    if (m==std::end(months)) return {};
    auto month=std::to_string(101+(m-std::begin(months))).substr(1);
    auto day=std::string(date.substr(4,comma-4));
    auto value=std::string(date.substr(comma+2))+"-"+month+"-"+(day.size()==1 ? "0" : "")+day;
    return Midnight(value) ? value : "";
}

inline bool Restricted(View source) {
    std::string words(source);
    for (char& c : words) if (c>='A' && c<='Z') c=static_cast<char>(c-'A'+'a');
    for (auto flag:{"single-use","single use","one-time","one time","one-off","personal","unique code",
                    "limited quantity","first come","first-come","only once globally","giveaway",
                    "invitation","invite code","private","per player code","sold out","revoked",
                    "invalid code","does not exist","untested","no longer works","has expired"})
        if (words.find(flag)!=View::npos) return true;
    return false;
}

// PromiliaDex supplies a publication (or report) date and a second region/expiry check.
// Only use the labelled code cards. Never follow a scraped URL or interpret scripts.
inline bool Confirm(View dex, Entry& e) {
    std::string marker="<span class=\"code-value mono\">"+e.code+"</span>";
    auto pos=dex.find(marker);
    if (pos==View::npos || dex.find(marker,pos+marker.size())!=View::npos) return false;
    auto begin=dex.rfind("<article class=\"code-card\">",pos);
    if (begin==View::npos) return false;
    auto card=Between(dex.substr(begin),"<article class=\"code-card\">","</article>");
    if (card.size()>8192 || !card.starts_with("<div class=\"code-card-top\">"+marker) ||
        Between(card,"data-copy-code=\"","\"")!=e.code || Restricted(card)) return false;
    auto server=Between(card,"Server: <b>","</b>");
    if (server!=(e.region=="cn" ? "Mainland China (CN)" : e.region=="jp" ?
                 "Japan (JP)" : "Taiwan / HK / Macau (TW)")) return false;
    if (e.publisher) {
        if (card.find("Official source: <a href=\"https://")==View::npos) return false;
        e.published=Between(card,"Found: <b><time datetime=\"","\"");
        auto iso=Between(card,"Expires: <b><time datetime=\"","\"");
        if (iso.empty()) return e.until.empty() && card.find("Expires: <b>Unknown</b>")!=View::npos;
        return e.until.size()==16 && iso==e.until.substr(0,10)+"T"+e.until.substr(11)+
            (e.region=="jp" ? ":00+09:00" : ":00+08:00");
    }
    auto report=Between(card,"Reported in: <a href=\"https://","</a>");
    if (report.size()<12 || report.substr(report.size()-12,2)!=", " ||
        Between(card,"Status: <b>","</b>")!="May have expired") return false;
    e.published=report.substr(report.size()-10);
    if (!e.channel.empty() && card.find("Reported to need the "+e.channel+" version")==View::npos)
        return false;
    auto end=Between(card,"reported valid until ","</p>");
    return e.until.empty() ? end.empty() : end==e.until+(e.region=="jp" ? " (UTC+9)" : " (UTC+8)");
}

inline bool Parse(Book& next, View owl, View dex, std::int64_t now) {
    if (owl.find("Azur Promilia codes")==View::npos || owl.find("id=\"code-fail\"")==View::npos ||
        dex.find("id=\"codes-mail-h\"")==View::npos) return false;
    auto list=Between(dex,"id=\"codes-active-h\"","aria-labelledby=\"codes-mail-h\"");
    next.revision=EnglishDate(Between(owl,"Last checked: ","</p>"));
    auto stamp=Midnight(next.revision);
    if (list.empty() || !stamp || stamp>now+9*3600) return false;
    struct Server { View tag, region; };
    for (Server server : {Server{"japan","jp"},Server{"china","cn"},Server{"taiwan-hong-kong-macau","global"}}) {
        auto section=Between(owl,"<section class=\"news-section code-server\" id=\""+
                             std::string(server.tag)+"\"","</section>");
        if (section.empty()) return false;
        if (Restricted(Between(section,"<p class=\"server-note\">","</p>"))) continue;
        View cards=Between(section,"<div class=\"code-grid\">","<div class=\"code-steps\">");
        if (cards.empty() && section.find("<p class=\"empty\">")==View::npos) return false;
        constexpr View live="<article class=\"news-card news-code is-live\">";
        for (std::size_t count=0; !cards.empty();) {
            auto pos=cards.find(live);
            if (pos==View::npos) break;
            auto card=Between(cards.substr(pos),live,"</article>");
            if (++count>Limit || card.empty() || card.size()>8192) return false;
            cards.remove_prefix(pos+live.size()+card.size()+sizeof("</article>")-1);
            if (Restricted(card) || Between(card,"<span class=\"news-status is-live\">","</span>")!="Active")
                continue;
            Entry e;
            e.region=server.region;
            e.code=Between(card,"<div class=\"news-code-line\"><code>","</code>");
            if (e.code.size()>24 || e.code.empty() || Between(card,"aria-label=\"Copy ","\"")!=e.code)
                continue;
            e.publisher=card.find("class=\"code-by is-official\">Posted by the publisher</p>")!=View::npos;
            if (!e.publisher && card.find("class=\"code-by is-players\">Shared by players</p>")==View::npos)
                continue;
            auto channel=Between(card,"<p class=\"news-text\">","</p>");
            if (!channel.empty()) {
                if (!channel.ends_with(" version")) continue;
                e.channel=channel.substr(0,channel.size()-8);
            }
            auto period=Between(card,"<p class=\"news-period\">","</p>");
            if (period!="End date unknown") {
                if (!period.starts_with("Until ") || !period.ends_with(e.region=="jp" ? " (UTC+9)" : " (UTC+8)")
                    || period.size()<27) continue;
                period.remove_prefix(6);
                period.remove_suffix(8);
                e.until=EnglishDate(period.substr(0,period.size()-6))+std::string(period.substr(period.size()-6));
            }
            if (!Confirm(list,e) || !Valid(e,now)) continue;
            if (next.rows.size()>=Limit || std::any_of(next.rows.begin(),next.rows.end(),
                [&](auto& old){return Same(e,old);})) return false;
            next.rows.push_back(std::move(e));
        }
    }
    return !next.rows.empty();
}
} // namespace detail

template<class Fetch>
inline bool Refresh(Book& book, Fetch&& fetch, std::stop_token stop, std::int64_t now=detail::Now()) {
    using namespace detail;
    if (stop.stop_requested() || (book.attempted && now>=book.attempted && now-book.attempted<Interval))
        return false;
    auto owl=fetch(Owl,5000L,256*1024);
    if (stop.stop_requested()) return false;
    auto dex=owl.empty() ? std::string{} : fetch(Dex,5000L,384*1024);
    if (stop.stop_requested()) return false;
    Book next;
    next.attempted=next.checked=now;
    if (!Parse(next,owl,dex,now) || next.revision<book.revision) {
        book.attempted=now; // Preserve the last good snapshot and throttle failures, including after restart.
        return true;
    }
    for (auto old : book.rows) {
        if (next.rows.size()>=Limit) break;
        if (std::none_of(next.rows.begin(),next.rows.end(),[&](auto& e){return Same(e,old);})) {
            old.archived=true; // No longer corroborated. Keep for reference, never list as current.
            next.rows.push_back(std::move(old));
        }
    }
    book=std::move(next);
    return true;
}

inline nlohmann::json Save(const Book& book) {
    auto rows=nlohmann::json::array();
    for (const auto& e : book.rows)
        rows.push_back(nlohmann::json::array({e.region,e.code,e.channel,e.published,e.until,e.publisher,e.archived}));
    return {{"version",1},{"attempted",book.attempted},{"checked",book.checked},
            {"revision",book.revision},{"rows",std::move(rows)}};
}

inline bool Restore(Book& book,const nlohmann::json& value,std::int64_t now=detail::Now()) {
    using namespace detail;
    Book next;
    try {
        if (value.at("version")!=1 || !value.at("attempted").is_number_integer() ||
            !value.at("checked").is_number_integer()) return false;
        next.attempted=value.at("attempted").get<std::int64_t>();
        next.checked=value.at("checked").get<std::int64_t>();
        next.revision=value.at("revision").get<std::string>();
        const auto& rows=value.at("rows");
        if (next.checked<0 || next.attempted<next.checked || next.attempted>now ||
            !rows.is_array() || rows.size()>Limit || rows.empty()!=(next.checked==0)) return false;
        if (rows.empty() ? !next.revision.empty() :
            (!Midnight(next.revision) || Midnight(next.revision)>next.checked+9*3600)) return false;
        for (const auto& row : rows) {
            if (!row.is_array() || row.size()!=7) return false;
            Entry e{row[0].get<std::string>(),row[1].get<std::string>(),row[2].get<std::string>(),
                    row[3].get<std::string>(),row[4].get<std::string>(),row[5].get<bool>(),row[6].get<bool>()};
            if (!Valid(e,next.checked) || std::any_of(next.rows.begin(),next.rows.end(),
                [&](auto& old){return Same(e,old);})) return false;
            next.rows.push_back(std::move(e));
        }
    } catch (const nlohmann::json::exception&) { return false; }
    book=std::move(next);
    return true;
}

inline std::string Render(const Book& book,std::string_view region,std::string_view language,
                          std::string_view query={},std::int64_t now=detail::Now());

} // namespace kibo::web::codes

#include "codes_view.hpp"
