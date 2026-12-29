#pragma once

#include "guide.hpp"
#include "news_brief.hpp"

#include <algorithm>
#include <chrono>
#include <string>
#include <string_view>
#include <vector>

namespace kibo::web::guide {

// Only the publisher's own post and structured facts from the public list.
// No raw article body, comments or remote HTML are served.
inline constexpr char jpNewsList[] = "https://azurpromilia.jp/official/api/webcms/official?key=news&index=1&size=10";
inline constexpr char cnNewsList[] = "https://www.taptap.cn/app/593829/topic?type=official";
inline constexpr std::string_view jpArt = "https://webusstatic.yo-star.com/web-cms-test/upload/content/";
inline constexpr std::string_view cnArt = "https://img2-tc.tapimg.com/moment/etag/";

inline bool Digits(std::string_view s) {
    return !s.empty() && s.size()<=20 && s.find_first_not_of("0123456789")==s.npos;
}

inline bool PublicCover(bool jp, std::string_view url) {
    auto prefix = jp ? jpArt : cnArt;
    if (!url.starts_with(prefix) || url.size()>200) return false;
    url.remove_prefix(prefix.size());
    if (url.empty() || url.starts_with('/') || url.find("..")!=url.npos ||
        url.find_first_not_of("abcdefghijklmnopqrstuvwxyzABCDEFGHIJKLMNOPQRSTUVWXYZ0123456789_-./")!=url.npos)
        return false;
    return jp ? (url.ends_with(".png") || url.ends_with(".jpg") || url.ends_with(".webp")) :
        url.starts_with("tc_") && url.ends_with("/_tap_ugc.jpg");
}

inline NewsKind Classify(std::string_view title, NewsKind other) {
    const auto has = [&](std::string_view s) { return title.find(s)!=title.npos; };
    if (has("メンテナンス") || has("维护") || has("版本更新")) return NewsKind::Version;
    if (has("お便り") || has("来信") || has("开发") || has("レポート") || has("巡记") ||
        has("旅札") || has("报告") || has("生放送")) return NewsKind::Report;
    if (has("活动") || has("开启") || has("有奖") || has("观测") ||
        has("キャンペーン") || has("イベント")) return NewsKind::Event;
    if (has("公告") || has("通知")) return NewsKind::Notice;
    return other;
}

inline std::int64_t Millis(const Value& v) {
    if (v.is_number_integer()) return v.get<std::int64_t>();
    if (!v.is_string()) return -1;
    const auto& s = v.get_ref<const std::string&>();
    if (!Digits(s) || s.size()>14) return -1;
    std::int64_t millis{};
    const auto parsed = std::from_chars(s.data(),s.data()+s.size(),millis);
    return parsed.ec==std::errc{} ? millis : -1;
}

inline std::int64_t NewsTime() {
    using namespace std::chrono;
    return duration_cast<milliseconds>(system_clock::now().time_since_epoch()).count();
}

inline bool UpdateNewsJP(Directory& d, std::string_view body) {
    const auto doc=Value::parse(body,nullptr,false);
    if (!doc.is_object() || !doc.contains("code") || doc["code"]!=0) return false;
    const auto now=NewsTime();
    std::vector<NewsItem> list;
    try {
        const auto& rows=doc.at("data").at("rows");
        if (!rows.is_array() || rows.size()>30) return false;
        for (const auto& row : rows) {
            NewsItem item;
            const auto id=Id(row.at("id"));
            if (!id) continue;
            item.id=std::to_string(id);
            item.published=Millis(row.at("publishTime"));
            item.expires=Millis(row.at("offlineTime"));
            if (item.published<=0 || item.published>now || (item.expires!=0 && item.expires<=now)) continue;
            item.title=row.at("title").get<std::string>();
            if (item.title.size()>300 || item.title.empty() ||
                item.title.find_first_of("<>\r\n")!=item.title.npos) continue;
            const auto kind=row.at("type").get<std::string>();
            item.kind=Classify(item.title, kind=="activity" ? NewsKind::Event :
                kind=="notice" ? NewsKind::Notice : NewsKind::News);
            if (row.contains("content") && row["content"].is_string())
                bulletin::Pick(item,row["content"].get_ref<const std::string&>(),true);
            if (row.contains("smallImage")) {
                const auto& media=row.at("smallImage");
                if (media.is_string()) item.cover=media.get<std::string>();
                else if (media.is_array() && !media.empty() && media[0].is_string())
                    item.cover=media[0].get<std::string>();
                if (!PublicCover(true,item.cover)) item.cover.clear();
            }
            list.push_back(std::move(item));
        }
    } catch (const Value::exception&) { return false; }
    if (list.empty()) return false;
    d.jpNews=std::move(list);
    return true;
}

inline std::string_view Between(std::string_view s, std::string_view first, char end) {
    auto at=s.find(first);
    if (at==s.npos) return {};
    s.remove_prefix(at+first.size());
    return s.substr(0,s.find(end));
}

// The public Atom feeds contain metadata only. Never load a player or
// receive media from the publisher in the statistics service.
inline bool UpdateFilms(Directory& d, std::size_t channel, std::string_view xml) {
    std::vector<Film> films;
    while (films.size()<6) {
        auto i=xml.find("<entry>");
        if (i==xml.npos) break;
        xml.remove_prefix(i+7);
        auto end=xml.find("</entry>");
        if (end==xml.npos) break;
        const auto row=xml.substr(0,end);
        xml.remove_prefix(end+8);
        if (Between(row,"<yt:channelId>",'<')!=channels[channel]) continue;
        Film film{std::string(Between(row,"<yt:videoId>",'<')), std::string(Between(row,"<title>",'<')),
                  std::string(Between(row,"<published>",'<').substr(0,10))};
        if (!ValidFilm(film)) continue;
        // Decode the five predefined entities once. Renderers still escape every title.
        for (const auto& [name,c] : {std::pair{"&apos;","'"}, {"&quot;","\""}, {"&gt;",">"},
                                      {"&lt;","<"}, {"&amp;","&"}}) {
            std::size_t pos{};
            while ((pos=film.title.find(name,pos))!=film.title.npos)
                film.title.replace(pos++,std::char_traits<char>::length(name),c);
        }
        if (std::none_of(films.begin(),films.end(),[&](const Film& seen) {
                return seen.id==film.id || (seen.day==film.day && seen.title==film.title);
            })) films.push_back(std::move(film));
    }
    if (films.empty()) return false;
    d.films[channel]=std::move(films);
    return true;
}

inline std::int64_t ChannelTime(std::string_view line) {
    using namespace std::chrono;
    auto at=line.find("moment-card__time");
    if (at==line.npos) return 0;
    auto t=Between(line.substr(at),"title=\"",'"');
    if (t.size()!=19 || t[4]!='/' || t[7]!='/' || t[10]!=' ' || t[13]!=':' || t[16]!=':') return 0;
    auto part=[&](int start,int length=2) {
        auto s=t.substr(start,length);
        unsigned v{};
        return Digits(s) && std::from_chars(s.data(),s.data()+s.size(),v).ec==std::errc{} ? v : 10000u;
    };
    const auto date=year{static_cast<int>(part(0,4))}/part(5)/part(8);
    if (!date.ok() || part(11)>23 || part(14)>59 || part(17)>59) return 0;
    const auto utc=sys_days{date}+hours(part(11))-hours(8)+minutes(part(14))+seconds(part(17));
    return duration_cast<milliseconds>(utc.time_since_epoch()).count();
}

inline bool UpdateNewsCN(Directory& d, std::string_view html) {
    // The publisher's official channel, not the player forum or replies.
    // Relative timestamps such as "1 小时前" are not publication dates.
    constexpr std::string_view marker = "itemprop=\"article\"";
    std::vector<NewsItem> list;
    auto at=html.find(marker);
    while (at!=html.npos && list.size()<10) {
        html.remove_prefix(at+marker.size());
        at=html.find(marker);
        const auto card=html.substr(0,at);
        const auto link=card.find("moment-article__link");
        if (link==card.npos) continue;
        auto byline=card.substr(0,link);
        if (byline.find("href=\"/app/593829\"")==byline.npos ||
            byline.find("蓝色星原：旅谣")==byline.npos) continue;
        const auto text=card.substr(link);
        auto id=Between(text,"href=\"/moment/",'"');
        id=id.substr(0,id.find('?'));
        if (!Digits(id)) continue;
        const auto tag=text.find("itemprop=\"name\"");
        if (tag==text.npos) continue;
        const auto title=Between(text.substr(tag),">",'<');
        if (title.empty() || title.size()>300 || title.find_first_of("&\r\n")!=title.npos) continue;
        NewsItem item;
        item.id=id;
        item.title=title;
        item.published=ChannelTime(byline);
        if (item.published<0 || item.published>NewsTime()) continue;
        item.kind=Classify(title,NewsKind::News);
        item.video=text.find("moment-article__video-card")!=text.npos;
        if (const auto start=text.find("moment-summary-text");start!=text.npos && start<text.find("</a>")) {
            auto intro=text.substr(start);
            const auto first=intro.find('>');
            if (first!=intro.npos) {
                intro.remove_prefix(first+1);
                bulletin::Pick(item,intro.substr(0,intro.find("</a>")),false);
            }
        }
        const auto images=text.find("moment-article__image-list");
        if (images!=text.npos) {
            const auto src=text.find(cnArt,images);
            if (src!=text.npos) {
                auto url=text.substr(src);
                url=url.substr(0,url.find('"'));
                if (PublicCover(false,url)) item.cover=url;
            }
        }
        list.push_back(std::move(item));
    }
    if (list.empty()) return false;
    d.cnNews=std::move(list);
    return true;
}

} // namespace kibo::web::guide
