#include "../stats.hpp"
#include "catalog.hpp"
#include "draw_catalog.hpp"
#include "eggs.hpp"
#include "styles.hpp"
#include "directory.hpp"

#include <map>

#include <algorithm>
#include <array>
#include <charconv>
#include <chrono>
#include <cmath>
#include <cstdint>
#include <numeric>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

namespace kibo {
namespace {

using std::string;
using std::string_view;
using std::to_string;
using Number = std::int64_t;
using namespace std::string_literals;

constexpr std::array kinds{"普通", "异色", "闪光", "异色闪光", "星彩", "星彩闪光"};
constexpr std::array colors{"#8799af", "#168a82", "#f1a029", "#a06bda", "#387ad4", "#e1638e"};
constexpr std::array grades{"F", "E", "D", "C", "B", "A", "S", "SS", "SSS"};
constexpr std::array rankings{"有记录的日报", "特殊只数", "特殊只数", "特殊只数", "异色", "闪光",
                              "异色闪光", "星彩", "星彩闪光"};

string Escape(string_view text) {
    string out;
    for (char c : text) {
        switch (c) {
        case '&': out += "&amp;"; break;
        case '<': out += "&lt;"; break;
        case '>': out += "&gt;"; break;
        case '"': out += "&quot;"; break;
        case '\'': out += "&#39;"; break;
        default: out += c;
        }
    }
    return out;
}

string Encode(string_view text) {
    constexpr char hex[] = "0123456789ABCDEF";
    string out;
    for (const unsigned char c : text) {
        if ((c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z') || (c >= '0' && c <= '9') ||
            c == '-' || c == '.' || c == '_' || c == '~') {
            out += static_cast<char>(c);
        } else {
            out += '%';
            out += hex[c >> 4];
            out += hex[c & 15];
        }
    }
    return out;
}

// All links are same-origin. Searches and presentation order never enter the JSON API.
string Url(const Filter& f, string_view section = {}, bool json = false) {
    string u = json ? "/v2/stats?" : "/?";
    u += "region=" + Encode(f.region) + "&amp;period=" + to_string(f.period) +
         "&amp;source=" + to_string(f.source);
    if (f.gachaType) u += "&amp;type="+to_string(f.gachaType);
    if (f.pool) u += "&amp;pool="+to_string(f.pool);
    if (f.category) u += "&amp;itemType="+to_string(f.category);
    if (f.item) u += "&amp;item="+to_string(f.item);
    if (!f.from.empty()) u += "&amp;from="+Encode(f.from);
    if (f.demo) u += "&amp;demo=1";
    if (!f.day.empty()) u += "&amp;day=" + Encode(f.day);
    if (f.species) u += "&amp;species=" + to_string(f.species);
    if (f.egg) u += "&amp;egg=" + to_string(f.egg);
    if (f.affix != -2) u += "&amp;affix=" + to_string(f.affix);
    if (!json) {
        if (f.language != "zh-CN") u += "&amp;lang=" + Encode(f.language);
        if (f.source == -5 && !f.eggQuery.empty()) u += "&amp;e=" + Encode(f.eggQuery);
        if (f.aptitude && HasKindPanels(f))
            u += "&amp;apt=" + to_string(f.aptitude);
        if (f.rank != -1) u += "&amp;rank=" + to_string(f.rank);
        if (!f.q.empty()) u += "&amp;q=" + Encode(f.q);
        if (f.page > 1) u += "&amp;page=" + to_string(f.page);
    }
    if (!section.empty()) {
        u += '#';
        u += section;
    }
    return u;
}

string Hidden(string_view name, string_view value) {
    return "<input type=hidden name=\"" + string(name) + "\" value=\"" + Escape(value) + "\">";
}

string ViewFields(const Filter& f) {
    return (f.demo ? Hidden("demo", "1") : ""s) +
           (f.language == "zh-CN" ? ""s : Hidden("lang", f.language));
}

string FilterFields(const Filter& f) {
    if (IsRewardSource(f.source)) return ViewFields(f)+Hidden("source",to_string(f.source))+Hidden("type",to_string(f.gachaType))+
        Hidden("pool",to_string(f.pool))+Hidden("itemType",to_string(f.category))+Hidden("item",to_string(f.item))+
        Hidden("period",to_string(f.period))+(f.from.empty() ? ""s : Hidden("from",f.from));
    return ViewFields(f) + Hidden("species", to_string(f.species)) + Hidden("source", to_string(f.source)) +
           (f.egg ? Hidden("egg", to_string(f.egg)) : ""s) +
           (f.affix == -2 ? ""s : Hidden("affix", to_string(f.affix))) +
           (f.eggQuery.empty() ? ""s : Hidden("e", f.eggQuery)) +
           Hidden("period", to_string(f.period)) + (f.aptitude ? Hidden("apt", to_string(f.aptitude)) : ""s);
}

string Format(Number n) {
    string s = to_string(n);
    for (auto p = s.size(); p > 3; p -= 3) s.insert(p - 3, 1, ',');
    return s;
}

Number Specials(const Counts& c) {
    return std::accumulate(c.counts.begin() + 1, c.counts.end(), Number{});
}

string Decimal(double value, int places) {
    char buf[64];
    auto r = std::to_chars(buf, buf + sizeof(buf), value, std::chars_format::fixed, places);
    return string(buf, r.ptr);
}

double Percent(Number n, Number d) {
    return d > 0 ? 100.0 * static_cast<double>(n) / static_cast<double>(d) : 0.0;
}

string Ratio(Number n, Number d) {
    if (!d) return "—";
    if (!n) return "0%";
    if (n == d) return "100%";
    const double p = Percent(n, d);
    if (p < 0.01) return "&lt;0.01%";
    if (p > 99.99) return "&gt;99.99%";
    return Decimal(p, p < 1 || p >= 99.9 ? 2 : 1) + "%";
}

string Width(Number n, Number d) {
    return Decimal(Percent(n, d), 5) + "%";
}

const catalog::Name* Find(int id) { return web::FindName(id); }

string Name(const Filter& f, int id) {
    const auto* extra = f.directory ? f.directory->Lookup(id) : nullptr;
    if (const auto row=Find(id)) {
        if (f.language=="ja-JP" && !row->ja.empty()) return Escape(row->ja);
        if (f.language=="zh-TW" && !row->tw.empty()) return Escape(row->tw);
    }
    if (extra && f.language=="ja-JP" && !extra->ja.empty()) return Escape(extra->ja);
    if (extra && f.region == "cn" && !extra->zh.empty()) return Escape(extra->zh);
    if (auto row = Find(id)) return Escape(row->zh);
    if (extra && f.region == "jp" && !extra->ja.empty())
        return Escape(extra->zh.empty() ? extra->ja : extra->zh);
    return "编号 " + to_string(id);
}

string PortraitUrl(const Filter& f, int id) {
    const auto row = Find(id);
    if (f.hasArt && row && row->portrait) return f.artOrigin + "/art/" + to_string(id) + ".webp";
    if (!f.directory) return {};
    if (web::PortraitSources(*f.directory, id).empty()) return {};
    return "/icons/" + to_string(id) + ".webp";
}

string Portrait(const Filter& f, int id, int size, bool lazy = false) {
    const auto url = PortraitUrl(f, id);
    if (url.empty()) return "<span class=\"no-art\" aria-hidden=\"true\">◇</span>";
    return "<img alt=\"\" width=" + to_string(size) + " height=" + to_string(size) +
           " decoding=async src=\"" + url + "\"" + (lazy ? " loading=lazy" : "") + ">";
}

string Element(const Filter& f, int index) {
    if (index < 0) return {};
    const auto name = string(catalog::elements[index]);
    if (!f.hasArt) return "<span class=elem-tag>" + name + "</span> ";
    const auto src = f.artOrigin + "/art/e" + to_string(index) + ".webp";
    return "<img class=element width=18 height=18 alt=\"" + name + "\" title=\"" + name +
           "\" src=\"" + src + "\" loading=lazy decoding=async>";
}

string Day(const std::chrono::sys_days date) {
    const std::chrono::year_month_day d{date};
    auto pad = [](unsigned value, std::size_t width) {
        auto s = to_string(value);
        if (s.size() < width) s.insert(0, width - s.size(), '0');
        return s;
    };
    if (int(d.year()) < 1) return {};
    return pad(unsigned(int(d.year())), 4) + "-" + pad(unsigned(d.month()), 2) + "-" + pad(unsigned(d.day()), 2);
}

std::chrono::sys_days EndDay(const Filter& f) {
    using namespace std::chrono;
    // Filter dates are validated by the request parser or supplied by PostgreSQL.
    return sys_days{year{std::stoi(f.day.substr(0, 4))} /
                    unsigned(std::stoi(f.day.substr(5, 2))) / unsigned(std::stoi(f.day.substr(8, 2)))};
}

string Range(const Filter& f) {
    if (f.day.empty()) return "等待首批日报";
    if (!f.from.empty()) return f.from+" – "+f.day;
    if (!f.period) return (f.language=="ja-JP" ? f.day+" まで" : "截至 " + f.day);
    if (f.period == 1) return f.day;
    return Day(EndDay(f) - std::chrono::days{f.period - 1}) + " 至 " + f.day;
}

string Option(string_view value, string_view label, bool selected) {
    return "<option value=\"" + Escape(value) + "\"" + (selected ? " selected" : "") +
           ">" + Escape(label) + "</option>";
}

string Choice(const Filter& next, string_view label, bool current, string_view section = "view") {
    return "<a href=\"" + Url(next, section) + "\"" + (current ? " aria-current=true" : "") +
           ">" + Escape(label) + "</a>";
}

string EggName(int id) {
    if (!id) return "所有蛋种";
    if (const auto* egg = catalog::FindEgg(id)) return string(egg->name);
    return "蛋种 " + to_string(id);
}

string AffixName(int mask) {
    if (mask == -2) return "所有词缀";
    if (mask < 0) return "词缀未读";
    if (!mask) return "无词缀";
    string result;
    for (std::size_t i = 0; i < catalog::affixes.size(); ++i) {
        if (!(mask & (1 << i))) continue;
        if (!result.empty()) result += " ＋ ";
        result += catalog::affixes[i];
    }
    return result;
}

bool CatchSource(const Filter& f);

// These labels follow server-local wall hours. Data for 00:00–03:59
// appears after 23:00 in the same game day.
string ClockHour(int hour) {
    return (hour<10 ? "0"s : ""s)+to_string(hour)+":00";
}

struct Words {
    const Filter& f;
    string operator()(string_view cn,string_view tw,string_view ja) const {
        return string(f.language=="ja-JP" ? ja : f.language=="zh-TW" ? tw : cn);
    }
    string Source(int source) const {
        switch (source) {
            case 3: return (*this)("全部遇见","全部遇見","全遭遇");
            case 8: return (*this)("首批遇见","首批遇見","初回発見");
            case 11: return (*this)("后续初见","後續初見","追加発見");
            case 9: return (*this)("确认再刷","確認再刷","再出現");
            case 5: case -2: return (*this)("确认捕捉","確認捕捉","捕獲確定");
            default: return (*this)("确认孵化","確認孵化","孵化確定");
        }
    }
    string World(int world) const {
        switch (world) {
            case -1: return (*this)("全部地图","全部地圖","全マップ");
            case 100: return (*this)("新芽山谷","新芽山谷","新芽山谷");
            case 101: return (*this)("弗利斯城邦","弗利斯城邦","弗利斯城邦");
            case 200: return (*this)("夏露露村","夏露露村","夏露露村");
            default: return (*this)("地图未核实","地圖未核實","マップ不明");
        }
    }
    string Basis(int basis) const {
        if (basis==0) return (*this)("游戏时间记录","遊戲時間記錄","ゲームの記録時刻");
        if (basis==2) return (*this)("推算完成时间","推算完成時間","完了推定時刻");
        if (IsHatchSource(f.source)) return (*this)("领取或首次读到","領取或首次讀到","受取・初回確認");
        if (CatchSource(f)) return (*this)("收到捕捉回执","收到捕捉回執","捕獲通知の受信");
        return (*this)("首次观察到","首次觀察到","初回観測");
    }
    string Kind(int k) const {
        constexpr std::array ja{"通常","色違い","閃光","色違い閃光","星彩","星彩閃光"};
        constexpr std::array tw{"普通","異色","閃光","異色閃光","星彩","星彩閃光"};
        return (*this)(kinds[k],tw[k],ja[k]);
    }
};


string SourceName(const Filter& f) {
    const Words say{f};
    switch (f.source) {
        case 13: return say("记忆拆封","記憶拆封","記憶の開封");
        case 12: return say("抽卡统计","抽卡統計","ガチャ統計");
        case -7: return say("推定孵化","推定孵化","孵化推定");
        case -6: return say("已孵出 · 蛋种未确认","已孵出 · 蛋種未確認","孵化済み・卵不明");
        case -5: return say("已配对原蛋","已配對原蛋","卵の種類判明");
        case -4: return say("普通资质","普通資質","通常の資質");
        case -3: return say("孵化合计","孵化合計","孵化合計");
        case -2: return say("捕捉特殊","捕捉特殊","特殊の捕獲");
        case -1: return say("特殊新增","特殊新增","特殊の新規入手");
        case 0: return say("来源待核实","來源待核實","入手経路未確認");
        case 1: return say("推定捕捉","推定捕捉","捕獲推定");
        case 2: return say("推定孵化","推定孵化","孵化推定");
        case 3: return say("遇见特殊","遇見特殊","特殊との遭遇");
        case 4: return say("其他已知获得","其他已知獲得","その他の入手");
        case 7: return say("特殊死亡","特殊死亡","特殊の死亡");
        case 10: return say("全部死亡","全部死亡","すべての死亡");
        default: return say.Source(f.source);
    }
}

string Scope(const Filter& f) {
    if (IsRewardSource(f.source)) return SourceName(f);
    auto label = f.egg ? EggName(f.egg) + " #" + to_string(f.egg) : SourceName(f);
    if (f.affix != -2) label += " · " + AffixName(f.affix);
    return label + " · " + (f.species ? Name(f, f.species) : "全部物种");
}

string Realm(const Filter& f) {
    const Words say{f};
    return f.region=="jp" ? say("日服","日服","日本") : f.region=="cn" ?
        say("国服","國服","中国") : say("国际服","國際服","グローバル");
}

string Opening(const Stats& stats) {
    const auto& f = stats.filter;
    const Words say{f};
    const auto brand=say("蓝源日报","藍源日報","藍源日報");
    const bool draws=IsRewardSource(f.source);
    const bool memory=f.source==13;
    string out = R"html(<!doctype html>
<html lang=")html" + f.language + R"html("><head>
<meta charset="utf-8"><meta name="viewport" content="width=device-width,initial-scale=1">
<meta name="color-scheme" content="light"><meta name="referrer" content="no-referrer">
<title>)html" + Realm(f) + " · " + Scope(f) + " | " + brand + " · 蓝色星原：旅谣</title>";
    if (f.demo) out += "<meta name=robots content=\"noindex,nofollow\">";
    if (auto icon = PortraitUrl(f, 500023); !icon.empty()) out += "<link rel=icon href=\"" + icon + "\">";
    out += "<link rel=stylesheet href=\"/assets/kibo.css?v=" + web::StyleRevision() + "\"></head><body id=top";
    if (f.hasArt) {
        out += " style=\"--winter:url('" + f.artOrigin +
               "/art/winter.webp');--sky:url('" + f.artOrigin + "/art/sky.webp');--paper:url('" +
               f.artOrigin + "/art/paper.webp')\"";
    } else if (f.directory) {
        out += " style=\"--winter:url('" + string(web::artworkHost) + "/img/kv/main.webp')\"";
    }
    out += f.demo ? " class=example>" : ">";
    out += R"html(<a class=skip href="#view">)html"+say("跳到统计","跳到統計","集計へ")+R"html(</a>
<header><div class="wrap topbar"><a class=brand href="#top">)html" +
        Portrait(f, 500023, 42) + R"html(<span>)html"+brand+R"html(</span></a>
<nav aria-label="本页目录"><a href="#view">)html"+say("总览","總覽","概要")+"</a>";
    if (draws) {
        out+="<a href=#banners>"+(memory ? say("记忆种类","記憶種類","記憶の種類") :
             say("卡池对比","卡池對比","ガチャ別"))+"</a><a href=#draws>"+
             (memory ? say("拆封结果","拆封結果","開封結果") : say("抽卡结果","抽卡結果","結果"))+"</a>";
        if (stats.draws.total.pulls) out+="<a href=#items>"+(memory ? say("灵子","靈子","アニマ") :
             say("角色与灵子","角色與靈子","キャラ・アニマ"))+
             "</a><a href=#draw-clock>"+say("分时对比","分時對比","時間帯別")+"</a><a href=#draw-days>"+
             say("每日变化","每日變化","日別")+"</a>";
    } else if (f.source == -4) {
        out += "<a href=#grades>"+say("资质","資質","資質")+"</a><a href=#crowns>"+say("皇冠","皇冠","王冠")+
               "</a><a href=#axes>"+say("六维","六維","6 能力")+"</a>";
    } else {
        const bool hatch=IsHatchSource(f.source);
        out += "<a href=#types>"+(hatch ? say("孵化分布","孵化分佈","孵化の内訳") :
            say("特殊分布","特殊分佈","特殊の内訳"))+"</a>";
        if (f.source==9) out+="<a href=#field>"+say("刷新对照","刷新對照","再出現比較")+"</a>";
        out+="<a href=#grades>"+say("资质","資質","資質")+"</a><a href=#rainbow>"+
            say("彩色词条","彩色詞條","虹色因子")+"</a>";
        if (f.source==-5) out+="<a href=#eggs>"+say("查蛋","查蛋","卵の検索")+"</a>";
        out+="<a href=#trend>"+say("每日趋势","每日趨勢","日別")+"</a>";
    }
    if (HasTimeline(f.source)) out += "<a href=\"#clock\">"+say("分时对比","分時對比","時間帯別")+"</a>";
    if (!draws) out+="<a href=#species>"+say("物种图鉴","物種圖鑑","キボ図鑑")+"</a>";
    out+="<a href=#about>"+say("统计说明","統計說明","集計方法")+"</a></nav>";
    out += "<div class=\"segment language\">";
    for (const char* lang:{"zh-CN","zh-TW","ja-JP"}) {
        auto next=f;
        next.language=lang;
        out+=Choice(next,next.language=="ja-JP" ? "日本語" : next.language=="zh-TW" ? "繁體" : "简体",
                    next.language==f.language,"top");
    }
    out+="</div>";
    if (f.demo || f.hasDemo) {
        auto switchTo = f;
        switchTo.demo = !f.demo;
        switchTo.day.clear();
        switchTo.page = 1;
        if (!f.demo && f.period == 1) switchTo.period = 30;
        out += "<a class=demo-link href=\"" + Url(switchTo) + "\">" +
            (f.demo ? "返回正式统计" : "体验 40 天演示") + "</a>";
    }
    out += "</div></header><main class=wrap>";
    if (f.demo) out += "<div class=demo-label>模拟数据 · 不计入玩家统计</div>";
    out += R"html(<div class=hero><div class=orbit aria-hidden=true><i></i><i></i></div>
<div class=night aria-hidden=true><i></i><i></i><i></i><i></i><i></i><i></i><i></i><i></i><i></i><i></i><i></i><i></i></div>
<div class=hero-copy><p class=eyebrow>蓝色星原：旅谣　/　玩家观测</p>
<h1>)html"+brand+R"html(</h1><p class=origin>)html" + (f.demo ? say("模拟日报","模擬日報","サンプル") : say("玩家日报汇总","玩家日報彙總","プレイヤーの日報集計")) +
           R"html(<span>)html"+say("每天 04:00 换日 · 汇总已结束的游戏日","每天 04:00 換日 · 彙總已結束的遊戲日","毎日 04:00 更新・前日までの集計")+R"html(</span></p>
<a class=jump href="#view">)html" + Realm(f) + "　" + Range(f) + R"html( <b aria-hidden=true>↓</b></a></div></div>
<section id=view class=filters aria-label="选择统计范围">)html";
    const bool hatch = IsHatchSource(f.source);
    auto target = [&](int source) {
        auto next = f;
        next.source = source;
        next.page = 1;
        next.aptitude = 0;
        next.gachaType=next.pool=next.category=next.item=0;
        next.from.clear();
        if (IsRewardSource(source)) { next.species=0; next.q.clear(); next.rank=-1; }
        if (source == -4 || (!IsHatchSource(source) && source != 10 && (f.rank == -2 || f.rank == 0))) next.rank = -1;
        if (source != -5) {
            next.egg = 0;
            next.affix = -2;
            next.eggQuery.clear();
        }
        return next;
    };
    out += "<div class=modes role=group aria-label=\""+say("选择研究方向","選擇統計類別","統計の種類")+"\">";
    out += Choice(draws ? target(3) : f,say("奇波","奇波","キボ"),!draws);
    out += Choice(f.source==12 ? f : target(12),say("抽卡","抽卡","ガチャ"),f.source==12);
    out += "<a href=\""+Url(memory ? f : target(13),"view")+"\""+(memory ? " aria-current=true"s : ""s)+
        "><span>"+say("记忆拆封","記憶拆封","記憶の開封")+"<small>"+
        say("随机获得灵子","隨機獲得靈子","ランダムなアニマ")+"</small></span></a></div>";
    if (!draws) {
        out+="<div class=\"segment kibo-modes\" role=group aria-label=\""+
            say("奇波来源","奇波來源","キボの入手方法")+"\">";
        out+=Choice(hatch ? target(3) : f,say("野外与捕捉","野外與捕捉","野外と捕獲"),!hatch);
        out+=Choice(hatch ? f : target(-5),say("孵化","孵化","孵化"),hatch)+"</div>";
    }
    out += "<div class=\"segment realms\" role=group aria-label=\""+say("服区","服區","サーバー")+"\">";
    for (const char* code : {"jp", "cn", "global"}) {
        auto next = f;
        next.region = code;
        next.page = 1;
        if (f.day == stats.lastClosedDay) next.day.clear();
        out += Choice(next, Realm(next), f.region == code);
    }
    out += "</div><form action=\"/#view\" method=get class=cal>";
    out += FilterFields(f) + Hidden("rank", to_string(f.rank)) + Hidden("region", f.region);
    if (!f.q.empty()) out += Hidden("q", f.q);
    out += "<label>"s +
           (f.period == 1 ? say("日期","日期","日付") : say("截至","截至","終了日")) +
           "<input type=date name=day min=0001-01-01" + (stats.lastClosedDay.empty() ? ""s :
            " max=" + Escape(stats.lastClosedDay)) + " value=\"" + Escape(f.day) +
           "\"></label><button>"+say("查看","查看","表示")+"</button>";
    auto latest = f;
    latest.day.clear();
    latest.page = 1;
    out += "<a class=text-link href=\"" + Url(latest, "view") + "\">"+say("看最新","看最新","最新")+"</a></form>";
    out += "<div class=\"segment period\" role=group aria-label=\""+say("统计时长","統計時長","集計期間")+"\">";
    for (int p : {1, 7, 30, 0}) {
        auto next = f;
        next.period = p;
        next.from.clear();
        next.page = 1;
        out += Choice(next,p==1 ? say("单日","單日","1 日") : p==7 ? say("近 7 天","近 7 天","7 日") :
            p==30 ? say("近 30 天","近 30 天","30 日") : say("全部","全部","全期間"), f.period==p && f.from.empty());
    }
    if (draws) return out+"</div></section><div class=scope><strong class=\"region "+f.region+"\">"+
        Realm(f)+"</strong><h2>"+SourceName(f)+"</h2><span class=range>"+Range(f)+"</span></div>";
    out += "</div><div class=\"segment source\" role=group aria-label=\""+say("来源","來源","入手経路")+"\">";
    if (hatch) {
        for (int source : {-5, -6, -7})
            out += Choice(target(source), SourceName(target(source)), f.source == source);
        if (f.source == -5)
            out += "<a href=\"#eggs\" class=text-link>"+say("查蛋与物种","查蛋與物種","卵・キボの検索")+" ↓</a>";
    } else {
        for (int source : {3, -2, 10, -4})
            out += Choice(target(source), SourceName(target(source)), f.source == source);
        out += Choice(target(9), say("刷新对照","刷新對照","再出現比較"), f.source == 9, "field");
        out += "<details class=precise";
        if (f.source != 3 && f.source != 10 && f.source != 9 && f.source != -2 && f.source != -4) out += " open";
        out += "><summary>"+say("细分来源","細分來源","詳細な入手経路")+"</summary><div class=segment>";
        for (int source : {8, 9, 11, 7, 5, 1, 4, 0, -1})
            out += Choice(target(source), SourceName(target(source)), f.source == source);
        out += "</div></details>";
    }
    out += "</div></section><div class=scope><strong class=\"region " + f.region + "\">" +
           Realm(f) + "</strong><h2>" + SourceName(f) + "</h2>";
    if (f.species) {
        auto reset = f;
        reset.species = 0;
        reset.page = 1;
        reset.q.clear();
        out += "<a class=selected href=\"" + Url(reset, "view") + "\" aria-label=\"清除物种筛选，查看全部\">" +
            Portrait(f, f.species, 34) + Name(f, f.species) + (Find(f.species) ? " · " + to_string(f.species) : "") + "　×</a>";
    } else {
        out += "<a class=text-link href=\"#species\">"+say("选物种","選物種","キボを選ぶ")+" ↓</a>";
    }
    out += "<span class=range>" + Range(f) + "</span></div>";
    return out;
}

string Empty(string_view label, string_view text) {
    return "<div class=empty><strong>" + Escape(label) + "</strong><p>" + Escape(text) + "</p></div>";
}

string PanelTitle(string_view title, string_view caption) {
    return "<div class=panel-title><h2>" + Escape(title) + "</h2><span>" + Escape(caption) + "</span></div>";
}

bool Ordinary(const Filter& f) {
    return f.source == -4;
}

bool CatchSource(const Filter& f) {
    return f.source == -2 || f.source == 1 || f.source == 5;
}

Number Hatched(const Counts& c) {
    return c.counts[0] + Specials(c);
}

Number Shiny(const Counts& c) {
    return c.counts[2] + c.counts[3] + c.counts[5];
}


// Wilson score limits for a binomial proportion. They are an uncertainty
// reference, not a model of soft pity, guarantees or repeated player actions.
string FrequencyRow(const Words& say,string label,Number hits,Number n) {
    if (n<=0 || hits<0 || hits>n) return {};
    constexpr double z=1.959963984540054;
    const double size=static_cast<double>(n), p=static_cast<double>(hits)/size;
    const double scale=1+z*z/size;
    const double center=(p+z*z/(2*size))/scale;
    const double half=z*std::sqrt((p*(1-p)+z*z/(4*size))/size)/scale;
    const auto endpoint=[](double x) {
        if (x>0 && x<0.0001) return "&lt;0.01%"s;
        if (x<1 && x>0.9999) return "&gt;99.99%"s;
        return Decimal(std::clamp(x,0.0,1.0)*100,2)+"%";
    };
    return "<div><strong>"+label+"</strong><span>"+Format(hits)+" / "+Format(n)+
        "</span><b>"+Ratio(hits,n)+"</b><small>"+say("95% 参考范围","95% 參考範圍","95% 参考範囲")+
        " <b>"+endpoint(hits==0 ? 0 : center-half)+" – "+endpoint(hits==n ? 1 : center+half)+"</b></small></div>";
}

string FrequencyGuide(const Words& say,string rows) {
    if (rows.empty()) return {};
    return "<div class=frequency-guide><div>"+rows+"</div><details><summary>"+
        say("怎样看样本量和参考范围？","怎樣看樣本量和參考範圍？","サンプル数と参考範囲の見方")+
        "</summary><p class=note>"+say(
        "命中数 / 有效样本数是参与计算的次数，非独立玩家数。Wilson 95% 参考区间按独立试验估算。同一玩家的多次操作、保底、必出与选择偏差都可能让实际不确定性更大。观测频率不代表官方概率，某时段记录集中也可能因为参与人数更多。",
        "命中數 / 有效樣本數為參與計算的次數，非獨立玩家數。Wilson 95% 參考區間按獨立試驗估算。同一玩家的多次操作、保底、必出與選擇偏差都可能讓實際不確定性更大。觀測頻率不代表官方機率，某時段記錄集中也可能因參與人數更多。",
        "分子は該当数、分母は集計対象の回数です。プレイヤー数ではありません。Wilson 法の 95% 区間は独立な試行を仮定します。同じ人の複数回の行動や天井、確定枠、選択の偏りによって不確かさは増します。公式の確率ではありません。特定の時間帯に記録が多いのは、参加者数の違いでも起こります。")+
        "</p></details></div>";
}

string KiboFrequency(const Stats& s) {
    const Words say{s.filter};
    const int source=s.filter.source;
    const auto& c=s.total;
    if (source==-5) {
        const auto n=Hatched(c);
        return FrequencyGuide(say,
            FrequencyRow(say,say("特殊 / 已配对孵化","特殊 / 已配對孵化","特殊 / 卵判明分"),Specials(c),n)+
            FrequencyRow(say,say("含闪光 / 已配对孵化","含閃光 / 已配對孵化","閃光あり / 卵判明分"),Shiny(c),n));
    }
    if (source!=3 && source!=8 && source!=9 && source!=11 && source!=5) return {};
    const auto n=Specials(c);
    return FrequencyGuide(say,
        FrequencyRow(say,say("含闪光 / 本组特殊","含閃光 / 本組特殊","閃光あり / 特殊全体"),Shiny(c),n)+
        FrequencyRow(say,say("星彩闪光 / 本组特殊","星彩閃光 / 本組特殊","星彩閃光 / 特殊全体"),c.counts[5],n));
}

string RewardFrequency(const Stats& s) {
    const auto& f=s.filter;
    // Selected item counts can omit a suppressed item-day while the banner
    // denominator still includes it. Never fit an interval to that ratio.
    if (f.item) return {};
    const auto& row=s.draws.total;
    const Words say{f};
    auto rows=FrequencyRow(say,say("五星 / 已知星级","五星 / 已知星級","★5 / レア度判明分"),
        row.rarity[4],row.rarity[2]+row.rarity[3]+row.rarity[4]);
    if (f.source==12) rows+=FrequencyRow(say,
        say("UP / 可判定的五星","UP / 可判定的五星","PU / 判定可能な★5"),row.featured[2],row.featured[1]+row.featured[2]);
    return FrequencyGuide(say,std::move(rows));
}

string HatchOverview(const Stats& s) {
    const auto& c = s.total;
    const auto n = Hatched(c);
    const auto& f = s.filter;
    string out = "<section class=\""s + (n >= 10'000'000 ? "overview big" : "overview") +
        "\" aria-label=\"孵化结果概况\">";
    auto stat = [&](string_view label, string_view color, int pet, Number count, string_view subtitle) {
        return "<div class=\"metric " + string(color) + "\"><h3>" + string(label) +
            "</h3>" + Portrait(f, pet, 75) + "<p>" + (c.reports ? Format(count) : "—"s) + "<small> 只</small></p><span>" +
            (c.reports ? string(subtitle) : "还没有可公开的样本"s) + "</span></div>";
    };
    const auto share = [&](Number count) { return "占本组 " + Ratio(count, n); };
    out += stat(f.source == -7 ? "推定孵出" : "本组孵出", "blue", 500023, n, "来自 " + Format(c.active) + " 份日报");
    out += stat("普通奇波", "aqua", 500147, c.counts[0], share(c.counts[0]));
    out += stat("特殊奇波", "lilac", 500185, Specials(c), share(Specials(c)));
    out += stat("其中带闪光", "amber", 500005, Shiny(c), share(Shiny(c)) + " · 合计三种闪光");
    out += "</section><p class=note>";
    if (f.source == -5) {
        if (f.affix == -2)
            out += "这里合计了不同词缀的孵化结果，可能包含必出闪光，研究出闪差异请分组对照";
        else if (f.affix < 0)
            out += "已确认原蛋，未能读到完整词缀，不能视为无词缀";
        else
            out += "仅统计词缀组合完全相同的蛋，闪光包含单闪光、异色闪光和星彩闪光";
        if (f.species) out += "。已限物种，分母只含该物种";
        out += "　<a href=\"#modifiers\" class=text-link>比较蛋词缀 ↓</a>";
    } else if (f.source == -6) {
        out += "有孵化回执，尚未确认具体原蛋。旧版记录可能只有特殊奇波，不用于估算蛋种概率";
    } else {
        out += "只有入仓信息，缺少孵化回执。推定样本不计入已确认的孵化结果";
    }
    return out + "</p>";
}

string Overview(const Stats& s) {
    const auto& f = s.filter;
    const auto& c = s.total;
    auto num = [](const Counts& x) { return x.reports ? Format(Specials(x)) : "—"; };
    auto detail = [](const Counts& x) {
        return x.reports ? "见于 " + Format(x.active) + " 份日报" : "还没有可公开的样本"s;
    };
    const auto peak = std::max({Specials(s.observed), Specials(s.caught), Specials(s.defeated)});
    string out = "<section class=\""s + (peak >= 10'000'000 ? "overview big" : "overview") +
                 "\" aria-label=\"特殊奇波概况\">";
    auto card = [&](string_view label, const Counts& x, int source, int pet, string_view color) {
        auto next = f;
        next.source = source;
        if (source == -4) next.rank = -1;
        next.page = 1;
        return "<a class=\"metric " + string(color) + "\" href=\"" + Url(next, "view") + "\"" +
            (source == f.source ? " aria-current=true" : "") + "><h3>" + Escape(label) + "</h3>" +
            Portrait(f, pet, 75) + "<p>" + num(x) + "<small> 只</small></p><span>" + detail(x) + "</span></a>";
    };
    out += card("遇见特殊奇波", s.observed, 3, 500020, "blue");
    out += card("捕捉特殊奇波", s.caught, -2, 500002, "aqua");
    out += card("目击特殊死亡", s.defeated, 7, 500185, "lilac");
    out += "<div class=\"metric amber\"><h3>" + SourceName(f) + " · 日报占比</h3>" +
        Portrait(f, 500005, 75) + "<p>" + Ratio(c.active, c.reports) + "</p><span>" +
        (c.reports ? Format(c.active) + " / " + Format(c.reports) + " 份日报有记录" :
         "还没有可公开的样本"s) + "</span></div></section>";
    if (c.reports) {
        const auto volume = f.source == 10 ? Hatched(c) : Specials(c);
        out += "<div class=context><strong>" + Scope(f) + "</strong>";
        if (f.source == 10) out += "<span>普通 " + Format(c.counts[0]) + " 只</span>";
        out += "<span>特殊 " + Format(Specials(c)) +
            " 只</span><span>平均每份 " + Decimal(Percent(volume, c.reports) / 100, 2) +
            " 只</span><span>" + Format(c.reports - c.active) + " 份没有这项记录</span></div>";
    }
    out += "<p class=note>";
    if (f.source == 3) out += "地图和现场看见同一只，只记一次。没抓也算，能确认的新一轮刷新另计";
    else if (f.source == 7 || f.source == 10) out += "只计大地图上确实死亡的奇波，不限击败者。副本、标记消失、放生和单纯造成伤害都不计入";
    else if (f.source == 8) out += "首轮完整扫描中已经出现的特殊奇波。上线的时间不同，看到的首批也可能不同";
    else if (f.source == 9) out += "首扫后能确认同一点进入新一轮的特殊奇波。重登、切图、标记暂时消失都不算再刷";
    else if (f.source == 11) out += "首扫后才认出的新地点或个体，无法确认出现时刻。单独列出，不当成再刷";
    else if (f.source == -1) out += "统计所有新增入仓的特殊奇波，之后放生仍计入";
    else if (f.source == 0) out += "已确认入仓，现有信息还不能确定如何获得";
    else if (f.source < -1) out += "合计包含确认和推定，打开细分来源可分别查看";
    else if (f.source == 4) out += "已核实通过其他途径获得的奇波，如初始伙伴";
    else if (f.source >= 5) out += "只统计能核对到对应获得记录的特殊奇波";
    else out += "依据新增时的捕捉信息推定来源，之后放生仍计入";
    out += "　<a class=text-link href=\"#about\">为什么三项不能相加？</a></p>";
    return out;
}

constexpr std::array deathBands{"0", "1–9", "10–49", "50–99", "100–299", "300+"};
constexpr std::array timeBands{"不足 15 分", "15–59 分", "1–3 小时内", "3 小时及以上"};

string ObservationsLink(const Filter& current, int source, string_view label, string_view section) {
    auto f = current;
    f.source = source;
    f.rank = -1;
    f.page = 1;
    f.aptitude = 0;
    f.q.clear();
    return "<a class=text-link href=\"" + Url(f, section) + "\">" + Escape(label) + "</a>";
}

string Fraction(Number n, Number total) {
    if (!total) return "—";
    return "<strong>" + Ratio(n, total) + "</strong><small>" + Format(n) + " / " + Format(total) + "</small>";
}

string RenewalCohorts(const FieldStats& field) {
    string out = R"html(<details class=study-more><summary>按观察时长和死亡数量比较</summary>
<p class=note>每格显示有确认再刷的日报比例、符合条件的份数和可比较的总份数。横向表示目击死亡只数，纵向表示首扫后的观察时间。</p>
<table class=cohorts><thead><tr><th>观察时长</th>)html";
    for (auto label : deathBands) out += "<th>"s + label + " 只</th>";
    out += "<th>该时长合计</th></tr></thead><tbody>";
    auto cell = [&](string label, const FieldCounts& x) {
        const auto content = x.published ? Fraction(x.reportsWithRenewed, x.reports) : "—"s;
        return "<td data-head=\"" + label + "\">" + content + "</td>";
    };
    for (std::size_t i = 0; i < timeBands.size(); ++i) {
        out += "<tr><th scope=row>"s + timeBands[i] + "</th>";
        for (std::size_t j = 0; j < deathBands.size(); ++j)
            out += cell(deathBands[j] + " 只"s, field.grid[i][j]);
        out += cell("该时长合计", field.durations[i]) + "</tr>";
    }
    out += "<tr><th scope=row>所有时长</th>";
    for (std::size_t j = 0; j < deathBands.size(); ++j)
        out += cell(deathBands[j] + " 只"s, field.deaths[j]);
    out += cell("全部", field.total);
    return out + "</tr></tbody></table><p class=note>— 表示当日分组未满足公开条件或没有样本。边缘合计单独判定公开条件，隐藏小组不会显示为零。</p></details>";
}

string OrderedWindows(const FieldStats& field) {
    string out = R"html(<section class="panel study" id=windows><div class=study-heading>
<div><h2>前 15 分钟清理后，接下来 15 分钟呢？</h2>
<p class=note>先按目击死亡只数分组，再看下一段时间里出现确认再刷的比例。每个连续 30 分钟的样本只用一次。</p></div>
<div class=study-clock aria-hidden=true><span>15 分钟<br><b>数死亡</b></span><i>→</i><span>15 分钟<br><b>看再刷</b></span></div></div>)html";
    bool any = false;
    for (std::size_t i = 0; i < field.pairs.size(); ++i) {
        const auto& group = field.pairs[i];
        if (!group.published || !group.pairs) continue;
        any = true;
        const auto share = Ratio(group.withRenewed, group.pairs);
        out += "<div class=pair-entry><div><b>"s + deathBands[i] +
            " 只</b><small>来自 " + Format(group.reports) + " 份日报</small></div><div><div class=track><div style=\"width:" +
            Width(group.withRenewed, group.pairs) + "\"></div></div><small>" + Format(group.withRenewed) + " / " +
            Format(group.pairs) + " 段有再刷</small></div><div><strong>" + share +
            "</strong><small>共再刷 " + Format(group.renewed) + " 只</small></div></div>";
    }
    if (!any) out += Empty("还没有足够的完整观察段", "可试试最近 7 天或 30 天");
    return out + "<p class=note>同一份日报可提供多个观察段。断线、切换地图或观察中断时舍弃未完成的观察段。出现先后只能说明相关性。</p></section>";
}

// Show both sample sizes rather than sorting by the largest difference.
// The control has to come from the same death band on the same public days.
string TargetComparison(const Stats& s) {
    const auto& f = s.filter;
    const auto& list = s.field.focus;
    string out = R"html(<section class="panel study" id=focus>
<h2>集中清理一种，会更常刷出同一种吗？</h2>
<p class=note>前 15 分钟至少目击 10 只死亡，且一种奇波占一半以上，才记为集中清理。对照组选同一天、同一死亡数量档里集中清理其他物种的观察段。</p>)html";
    if (list.empty())
        return out + Empty("暂无可比较的样本", "同一天两组各需至少 5 份有效日报，或换个日期再看") + "</section>";
    std::map<int, Number> contributions;
    for (const auto& group : list) contributions[group.species] += group.pairs;
    std::vector<std::pair<int, Number>> byCount(contributions.begin(), contributions.end());
    std::stable_sort(byCount.begin(), byCount.end(), [](auto a, auto b) { return a.second > b.second; });
    const int selected = f.species ? f.species : byCount.front().first;
    auto target = f;
    target.q.clear();
    target.page = 1;
    out += "<form class=lookup action=\"/#focus\" method=get>" + ViewFields(f) + Hidden("source", "9") +
        Hidden("region", f.region) + Hidden("period", to_string(f.period)) + Hidden("day", f.day) +
        "<label>要比较的物种<select name=species>";
    if (!contributions.contains(selected)) out += Option(to_string(selected), Name(f, selected), true);
    for (auto [id, n] : byCount)
        out += Option(to_string(id), Name(f, id) + " · " + Format(n) + " 段", selected == id);
    out += "</select></label><button>按物种比较</button>";
    if (f.species) {
        target.species = 0;
        out += ObservationsLink(target, 9, "返回全部物种", "focus");
    }
    out += "</form><div class=focus-title>" + Portrait(f, selected, 58, true) +
        "<div><h3>" + Name(f, selected) + "</h3><p class=note>下半段再刷中，这一物种占已认出物种的只数比例</p></div></div>";
    if (!contributions.contains(selected))
        return out + Empty("该物种暂无两组可比数据", "请选择列表中有完整观察段的物种") + "</section>";
    out += "<div class=focus-breakdown>";
    for (const auto& group : list) {
        if (group.species != selected || group.band < 2 || group.band >= static_cast<int>(deathBands.size())) continue;
        out += "<article><h3>前段死亡 "s + deathBands[group.band] + " 只</h3>";
        const auto block = [](string_view text, Number n, Number total, Number pairs, Number reports) {
            return "<div><span>" + string(text) + "</span>" + Fraction(n, total) +
                "<span class=track><span style=\"width:" + Width(n, total) + "\"></span></span><small>" +
                Format(pairs) + " 段 · " + Format(reports) + " 份日报</small></div>";
        };
        out += block("集中清理该物种", group.same, group.following, group.pairs, group.reports) +
            block("集中清理其他物种", group.otherSame, group.otherFollowing, group.otherPairs, group.otherReports);
        if (group.following && group.otherFollowing) {
            const double delta = Percent(group.same, group.following) - Percent(group.otherSame, group.otherFollowing);
            out += "<p>相差 <b>"s + (delta > 0.005 ? "+" : "") + Decimal(delta, 2) + "</b> 个百分点</p>";
        } else out += "<p>缺少可识别的再刷样本</p>";
        out += "</article>";
    }
    return out + "</div><p class=note>清理门槛是本站的分组方法。地图、路线、在线时长、样本重叠都会影响差异，不能据此认定定向刷新。</p></section>";
}

string FieldStudy(const Stats& s) {
    auto f = s.filter;
    if (f.source != 3 && f.source != 7 && f.source < 8) return {};
    const auto& x = s.field.total;
    string out;
    if (f.source != 9) {
        if (f.species || !x.published)
            return "<div class=study-jump>" + ObservationsLink(f, 9, "查看同服刷新对照 →", "field") + "</div>";
        return "<section class=wave-strip aria-label=\"已完成首扫的日报\"><span>首扫后的观测<br><b>" +
            Format(x.reports) + " 份日报</b></span><div>" + ObservationsLink(f, 8, "首批 " + Format(x.initial), "view") +
            ObservationsLink(f, 9, "确认再刷 " + Format(x.renewed), "view") +
            ObservationsLink(f, 11, "后续初见 " + Format(x.later), "view") + "</div>" +
            ObservationsLink(f, 9, "看刷新对照 →", "field") + "</section>";
    }
    out = "<section id=field class=\"panel study field-intro\">" +
        PanelTitle("野外刷新对照", "同服全部物种 · " + Range(f));
    if (!x.published || !x.reports) {
        return out + Empty("没有足够的完整首扫记录", "单日同组至少 5 份日报才公开，试试更长的时间范围") + "</section>";
    }
    out += "<p class=note>取完成首轮扫描的 " + Format(x.reports) + " 份日报，共观察 " +
        Format(x.minutes) + " 分钟。只看特殊奇波的确认再刷，死亡包含大地图的普通和特殊奇波。</p>";
    out += "<div class=study-numbers><div>出现过再刷" + Fraction(x.reportsWithRenewed, x.reports) +
        "</div><div>目击死亡后有再刷" + Fraction(x.reportsWithRenewedAfterDeath, x.reports) +
        "</div><div>首扫后目击死亡<strong>" + Format(x.deaths) + "</strong><small>普通和特殊合计</small></div>"
        "<div>首次再刷前平均死亡<strong>" +
        (x.reportsWithRenewed ? Decimal(static_cast<double>(x.deathsBeforeRenewed) /
             static_cast<double>(x.reportsWithRenewed), 1) : "—"s) +
        "</strong><small>仅含出现再刷的日报</small></div></div>";
    out += "<p class=note>共确认再刷 " + Format(x.renewed) + " 只，其中 " + Format(x.renewedAfterDeath) +
        " 只发生在首次目击死亡后。未完成首扫和确认不了时间的记录不参与推算。</p>";
    out += RenewalCohorts(s.field) + "</section>";
    return out + OrderedWindows(s.field) + TargetComparison(s);
}

string Ring(const Counts& c, bool hatch) {
    const auto n = hatch ? Hatched(c) : Specials(c);
    string out = "<div class=ring aria-hidden=true style=\"background:";
    if (!n) {
        out += "#dde7ee";
    } else {
        out += "conic-gradient(";
        Number start = 0;
        for (std::size_t i = hatch ? 0 : 1; i < kinds.size(); ++i) {
            if (!c.counts[i]) continue;
            if (start) out += ',';
            out += colors[i] + " "s + Width(start, n) + " ";
            start += c.counts[i];
            out += Width(start, n);
        }
        out += ')';
    }
    return out + "\"><div>" + (hatch ? "孵出合计" : "特殊合计") + "<b>" + Format(n) + "</b>只</div></div>";
}

struct Band { string label; Number value; };

std::vector<Band> Bands(const Counts& c) {
    std::vector<Band> result;
    result.reserve(12);
    for (int i = 0; i <= 4; ++i) result.push_back({to_string(i) + " 只", c.frequency[i]});
    if (!c.frequency[5] || !std::any_of(c.tail.begin() + 1, c.tail.end(), [](auto n) { return n > 0; })) {
        result.push_back({"至少 5 只", c.frequency[5]});
    } else {
        constexpr std::array names{"5–9 只", "10–14 只", "15–19 只", "20–29 只", "30–49 只", "50–99 只", "至少 100 只"};
        for (std::size_t i = 0; i < names.size(); ++i) result.push_back({names[i], c.tail[i]});
    }
    return result;
}

// Report an observed band. Unequal bin widths make "the most common count"
// misleading, and the grouped data do not identify a mean within the band.
string MiddleBand(const Counts& c) {
    Number through = 0;
    for (const auto& band : Bands(c)) {
        through += band.value;
        if (through >= (c.reports + 1) / 2) {
            return "<a href=\"#types\"><small>每份日报通常有几只？</small><b>" + band.label +
                "</b>按只数排序，居中的日报落在这一档</a>";
        }
    }
    return {};
}

string Brief(const Stats& s) {
    const auto& c = s.total;
    if (!c.active) return {};
    auto f = s.filter;
    f.q.clear();
    f.page = 1;
    string out = "<section class=brief aria-label=\"本期看点\">";
    if (Specials(c)) {
        auto first = c.counts.begin() + 1;
        auto end = c.counts.end();
        const Number peak = *std::max_element(first, end);
        auto winner = std::find(first, end, peak);
        f.rank = static_cast<int>(winner - c.counts.begin());
        out += "<a href=\"" + Url(f, "species") + "\"><small>最常见的特殊类型</small><b>" + kinds[f.rank] +
            (std::count(first, end, peak) > 1 ? " 等并列" : "") +
            "</b>占特殊 " + Ratio(peak, Specials(c)) + "</a>";
    }
    out += MiddleBand(c);
    if (!s.filter.species && !s.species.empty()) {
        auto it = std::max_element(s.species.begin(), s.species.end(),
            [](const Species& a, const Species& b) { return a.data.active < b.data.active; });
        auto tied = std::count_if(s.species.begin(), s.species.end(),
            [&](const Species& x) { return x.data.active == it->data.active; });
        f.rank = -3;
        out += "<a href=\"" + Url(f, "species") + "\">" + Portrait(f, it->id, 58) +
            "<small>最多日报提到的物种</small><b>" + Name(f, it->id) +
            (tied > 1 ? " 等并列" : "") + "</b>见于 " + Format(it->data.active) + " 份日报</a>";
    } else if (s.filter.species) {
        f.species = 0;
        out += "<a href=\"" + Url(f, "species") + "\"><small>有这一物种的日报</small><b>" +
               Ratio(c.active, c.reports) + "</b>占同期公开日报</a>";
    }
    return out + "</section>";
}

string Types(const Stats& s) {
    const auto& c = s.total;
    const bool hatch = IsHatchSource(s.filter.source);
    const auto n = hatch ? Hatched(c) : Specials(c);
    string out = "<div id=types class=pair><section class=panel>" +
        (hatch ? PanelTitle("孵化结果分布", "占本组全部孵出，包含普通") : PanelTitle("特殊奇波分布", "只在选中的特殊奇波中计算"));
    if (s.filter.source == 10 && c.reports && !n) {
        out += Empty("这组没有特殊奇波死亡", "普通死亡单独统计，不参与特殊类型的占比");
    } else if (!c.active) {
        out += Empty(c.reports ? "这些日报没有匹配的记录" : "暂无可公开的统计",
            c.reports ? "试试其他来源或物种" : "单日同组需至少 5 份日报，试试其他日期或扩大范围");
    } else {
        out += "<div class=breakdown>" + Ring(c, hatch) +
               "<table><thead><tr><th>类型</th><th>只数</th><th>占比</th><th>日报份数</th></tr></thead><tbody>";
        for (std::size_t i = hatch ? 0 : 1; i < kinds.size(); ++i) {
            auto next = s.filter;
            next.rank = static_cast<int>(i);
            next.page = 1;
            next.q.clear();
            out += "<tr><th scope=row><a href=\"" + Url(next, "species") + "\" aria-label=\"查看" + kinds[i] +
                   "的物种排名\"><i class=dot style=\"--color:" + colors[i] + "\"></i>" + kinds[i] +
                   "</a></th><td data-head=只数" + (n >= 10'000'000 ? " class=large-n" : "") +
                   ">" + Format(c.counts[i]) + "</td><td data-head=" + (hatch ? "占孵出" : "占特殊") + ">" +
                   Ratio(c.counts[i], n) +
                   "</td><td data-head=日报份数>" + Format(c.players[i]) + "</td></tr>";
        }
        out += "</tbody></table></div><p class=note>";
        out += "点类型查看对应物种排名，同一份日报可以包含多种类型";
        out += "</p>";
    }
    const bool deaths = s.filter.source == 10;
    out += "</section><section class=panel>" + PanelTitle(hatch ? "每份日报孵出几只？" :
        deaths ? "每份日报目击几只死亡？" : "每份日报有几只特殊奇波？",
        deaths ? "大地图 · 普通和特殊合计" : "按全部公开日报");
    if (!c.reports) {
        out += Empty("还算不出分布", "选个有公开日报的日期或物种");
    } else {
        const auto bands = Bands(c);
        out += bands.size() > 6 ? "<div class=\"bars wide-bands\">" : "<div class=bars>";
        for (const auto& [label, value] : bands) {
            out += "<div><span>" + label + "</span>"
                "<div class=track><div style=\"width:" + Width(value, c.reports) + "\"></div></div><b>" +
                Format(value) + " 份</b><span>" + Ratio(value, c.reports) + "</span></div>";
        }
        out += "</div><p class=note>0 只指日报里没有这项记录</p>";
    }
    out += "</section></div>";
    return out;
}

template<std::size_t N>
Number Sum(const std::array<Number, N>& bins) {
    return std::accumulate(bins.begin(), bins.end(), Number{});
}

template<std::size_t N>
string Common(const std::array<Number, N>& bins, const std::array<const char*, N>& labels) {
    const auto peak = *std::max_element(bins.begin(), bins.end());
    if (!peak) return "暂无评级";
    string out;
    for (std::size_t i = 0; i < N; ++i) {
        if (bins[i] != peak) continue;
        if (!out.empty()) out += "、";
        out += labels[i];
    }
    return out;
}

// pet_talent IDs 1 and 2 have the same in-game filterContentId (20) and icon.
constexpr std::array crowns{"天赋平平", "略有才能", "充满潜力", "天资出众", "天赋异禀"};
constexpr std::array abilities{"生命", "攻击", "防御", "暴击率", "破韧值", "超限强度"};

string Measurements(Number size, Number count) {
    if (!count) return "<span>暂无完整样本</span>";
    auto out = "<span>已读 " + Format(count) + " 只</span>";
    if (count < size) out += "<span>未读 " + Format(size - count) + " 只</span>";
    return out;
}

string GradeCard(const Stats& s) {
    auto next = s.filter;
    const bool hatch = IsHatchSource(next.source);
    const bool plain = Ordinary(next);
    next.page = 1;
    if (!hatch && !plain && !CatchSource(next)) {
        next.source = -2;
        return "<a class=grade-link id=grades href=\"" + Url(next, "grades") + "\">" +
            Portrait(s.filter, 500001, 48) +
            "<span>捕捉后才能读取个体资质</span><strong>查看特殊奇波资质、皇冠与六维 →</strong></a>";
    }
    const auto kind = HasKindPanels(next) ? next.aptitude : 0;
    const auto& c = kind == 6 ? s.ordinary : kind ? s.byKind[kind - 1] : s.total;
    const auto size = plain ? Number{} : hatch ?
        (kind ? s.total.counts[kind == 6 ? 0 : kind] : Hatched(c)) :
        (kind ? s.total.counts[kind] : Specials(c));
    const auto count = Sum(c.grades);
    const auto known = Sum(c.crowns);
    const auto sampled = Sum(c.axes.front());
    string out;
    if (!hatch) {
        next.source = plain ? -2 : -4;
        next.rank = -1;
        next.aptitude = 0;
        out += "<div class=compare><span>"s +
            (plain ? "普通奇波只统计捕捉后的资质、皇冠和六维" : "只看捕捉到的特殊奇波，培养后的变化不计入") +
            "</span><a class=text-link href=\"" + Url(next, "grades") + "\">" +
            (plain ? "看特殊奇波的资质 →" : "看普通奇波的资质 →") + "</a></div>";
    }
    const auto scope = Scope(s.filter) + (kind ? " · "s + kinds[kind == 6 ? 0 : kind] : ""s);
    out += "<section class=panel id=grades>" +
        PanelTitle(hatch ? "孵出时的初始资质" : plain ? "普通奇波的初始资质" : "特殊奇波的初始资质", scope);
    if (HasKindPanels(s.filter)) {
        out += "<div class=\"segment variants\" role=group aria-label=\"选择资质对应的类型\">";
        auto chosen = s.filter;
        const auto category = [&](int i, string_view label) {
            chosen.aptitude = i;
            return Choice(chosen, label, i == kind, "grades");
        };
        out += category(0, hatch ? "全部孵出" : "五类合计");
        if (hatch) out += category(6, "普通");
        for (int i = 1; i <= 5; ++i) out += category(i, kinds[i]);
        out += "</div>";
    } else if (!plain) {
        out += "<a class=text-link href=\"#species\">选择一个物种，分类型查看资质 ↓</a>";
    }
    if (kind && !c.published) return out + Empty("该类型暂无可公开的资质", "可切换其他类型或调整日期") + "</section>";
    if (c.maskedGrades) {
        out += Empty("已读资质的日报不足", "所选日期中有单日未达到公开门槛，暂不显示这一组");
    } else if (!count) {
        out += Empty("还没有可公开的资质统计", "试试其他物种，或换一个日期范围");
    } else {
        out += "<div class=readings>" + Measurements(size, count) + "<span>最常见 <b>" +
               Common(c.grades, grades) + "</b></span></div><div class=\"grades"s +
               (count >= 10'000'000 ? " large-grades" : "") + "\">";
        const Number peak = *std::max_element(c.grades.begin(), c.grades.end());
        for (std::size_t i = 0; i < grades.size(); ++i) {
            out += "<div><b>"s + grades[i] + "</b><div class=track><div style=\"--share:" +
                Width(c.grades[i], peak) + "\"></div></div><strong>" + Format(c.grades[i]) +
                "</strong><span>" + Ratio(c.grades[i], count) + "</span></div>";
        }
        out += "</div>";
    }
    out += "</section><section class=panel id=crowns>" + PanelTitle("皇冠分布", scope);
    if (c.maskedCrowns) {
        out += Empty("已读皇冠的日报不足", "所选日期中有单日未达到公开门槛，暂不显示这一组");
    } else if (!known) {
        out += Empty("还没有可公开的皇冠统计", "未核实的个体不参与比例计算");
    } else {
        const auto& b = c.crowns;
        const std::array<Number, 5> shown{b[0] + b[1], b[2], b[3], b[4], b[5]};
        out += "<div class=readings>" + Measurements(size, known) + "<span>最常见 <b>" +
               Common(shown, crowns) + "</b></span></div><div class=tiers>";
        for (std::size_t i = 0; i < shown.size(); ++i) {
            out += "<div><b>"s + crowns[i] + "</b><span>" + Ratio(shown[i], known) +
                   "</span><div class=track><div style=\"width:" + Width(shown[i], known) +
                   "\"></div></div><span>" + Format(shown[i]) + " 只</span></div>";
        }
        out += "</div>";
    }
    out += "</section><section id=axes class=panel>" + PanelTitle("初始六维分布", scope);
    if (c.maskedAxes) return out + Empty("已读六维的日报不足", "所选日期中有单日未达到公开门槛，暂不显示这一组") + "</section>";
    if (!sampled) return out + Empty("还没有完整的六维样本", "六项都读到后才会计入这一组") + "</section>";
    out += "<div class=readings>" + Measurements(size, sampled) +
        "<span>颜色越深，占比越高</span><span>粗框标出每项最常见的档位</span></div>"
        "<div class=heat>";
    for (std::size_t i = 0; i < c.axes.size(); ++i) {
        const auto& axis = c.axes[i];
        const auto peak = *std::max_element(axis.begin(), axis.end());
        out += "<div class=row><b>"s + abilities[i] + "</b>";
        for (std::size_t j = 0; j < axis.size(); ++j) {
            const auto n = axis[j];
            out += "<div class=\""s + (n == peak ? "level peak" : "level") + "\" style=\"--strength:" +
                   Decimal(0.04 + 0.29 * Percent(n, peak) / 100, 4) +
                   "\"><b>" + grades[j] + "</b><span>" + Ratio(n, sampled) + "</span></div>";
        }
        out += "</div>";
    }
    out += "</div><details class=daily><summary>查看各档只数</summary><table><thead><tr><th>档位</th>";
    for (auto name : abilities) out += "<th>"s + name + "</th>";
    out += "</tr></thead><tbody>";
    for (std::size_t j = 0; j < grades.size(); ++j) {
        out += "<tr><th scope=row>"s + grades[j] + "</th>";
        for (std::size_t i = 0; i < abilities.size(); ++i) {
            out += "<td data-head="s + abilities[i] + ">" + Format(c.axes[i][j]) + "</td>";
        }
        out += "</tr>";
    }
    return out + "</tbody></table></details><p class=note>每项占比都按六维齐全的只数计算，无法据此判断同一只同时有几项 SSS</p></section>";
}

bool Candidate(const catalog::Name* pet, int id) {
    if (!pet || pet->flashPool.empty()) return false;
    const auto pool = "|" + string(pet->flashPool) + "|";
    return pool.find("|" + to_string(id) + "|") != string::npos;
}

string TraitCatalog(const catalog::Name* pet) {
    if (!pet || pet->flashPool.empty()) return {};
    string out = "<div class=pool><strong>" + Escape(pet->zh) + "的候选词条</strong>";
    for (const auto& x : catalog::rainbow) {
        if (Candidate(pet, x.id)) out += "<span>" + Escape(x.zh) + "</span>";
    }
    out += "<small>日服物种表 · 不代表实际占比</small></div>";
    return out;
}

// A hidden daily cell makes the corresponding period aggregate unavailable.
// Never turn a suppressed positive into a zero, including in the combined view.
Number Combine(Number a, Number b) {
    return a < 0 || b < 0 ? -1 : a + b;
}

string TraitGroup(const Rainbow& g, Number n, const catalog::Name* pet) {
    if (n == 0) return Empty("还没有这一类闪光的可用样本", "试试换一个物种、来源或更长的日期范围");
    if (g.read < 0) return Empty("已读样本不足", "有日期的日报不足公开门槛，暂不展示这一组比例");
    if (!g.read) return Empty("暂时没有读到词条", Format(n) + " 只闪光奇波尚无可核实的因子记录");
    string out = "<div class=readings><span>本组 <b>" + Format(n) + "</b> 只</span>"
            "<span>已读 <b>" + Format(g.read) + "</b> 只</span><span>未读 <b>" +
            Format(n - g.read) + "</b> 只</span>";
    if (g.colored < 0)
        return out + "</div>" + Empty("带彩色词条的样本不足", "暂不公开携带只数和比例");
    out += "<span>带彩色词条 <b>" + Format(g.colored) + "</b> 只</span></div>";
    if (!g.colored) return out + Empty("已读样本中没有彩色词条", "未读样本不参与占比计算");

    struct Counted { Number count; string label, group; };
    std::vector<Counted> order;
    for (std::size_t i = 0; i < catalog::rainbow.size(); ++i) {
        const auto& x = catalog::rainbow[i];
        if (!g.carries[i] && pet && !pet->flashPool.empty() && !Candidate(pet, x.id)) continue;
        order.push_back({g.carries[i], Escape(x.zh), Escape(catalog::traitTypes[x.type])});
    }
    for (const auto& [id, m] : g.extra)
        order.push_back({m, "因子 #" + to_string(id), "彩色词条"});
    std::stable_sort(order.begin(), order.end(), [](const auto& a, const auto& b) {
        return a.count > b.count;
    });
    out += "<div class=\"traits"s + (g.colored >= 1'000'000 ? " large-traits" : "") +
           "\"><div class=trait-head><span>彩色词条</span><span>携带只数</span>"
           "<span>占彩色词条</span><span>占已读奇波</span></div>";
    for (const auto& x : order) {
        auto m = x.count;
        out += "<div class=trait><span><b>" + x.label + "</b><small>" + x.group + "</small></span>";
        if (m < 0) {
            out += "<strong class=suppressed>样本不足</strong>";
        } else {
            out += "<span data-head=携带只数>" + Format(m) + "</span><span data-head=占彩色词条><span class=track><i style=\"width:" +
                Width(m, g.colored) + "\"></i></span><b>" + Ratio(m, g.colored) + "</b></span><span data-head=占已读奇波>" +
                Ratio(m, g.read) + "</span>";
        }
        out += "</div>";
    }
    out += "</div><p class=note>每只最多一个闪光因子 · 两列分别按带彩色词条的只数和已读只数计算</p>";
    return out;
}

string Traits(const Stats& s) {
    const auto& f = s.filter;
    const auto pet = f.region == "jp" ? Find(f.species) : nullptr;
    const bool hatch = IsHatchSource(f.source);
    string out = "<section class=\"panel prism\" id=rainbow>" + PanelTitle("闪光奇波的彩色词条",
        hatch ? "按孵出后首次核实的闪光因子统计" : "按抓到后首次核实的闪光因子统计");
    out += TraitCatalog(pet);
    auto next = f;
    next.page = 1;
    if (!hatch && !CatchSource(f)) {
        next.source = -2;
        out += "<div class=unlock>" + Portrait(f, pet ? pet->id : 500185, 92, true) +
            "<div><h3>抓到闪光奇波，才能核实词条</h3>"
            "<p>查看闪光、异色闪光、星彩闪光各自的彩色词条和携带比例</p>"
            "<a class=action href=\"" + Url(next, "rainbow") + "\">" +
            (pet ? "查看" + Name(f, pet->id) : "查看全部物种"s) + "的词条 →</a></div></div>";
        return out + "</section>";
    }
    out += "<div class=trait-scope><strong>" + Scope(f) + "</strong><span>" + Range(f) + "</span>";
    if (f.species) {
        next.species = 0;
        next.q.clear();
        out += "<a class=text-link href=\"" + Url(next, "rainbow") + "\">查看全部物种</a>";
    }
    out += "<a class=text-link href=\"#species\">选择其他物种 ↓</a></div>";
    Rainbow total{};
    std::map<int, Number> extra;
    Number size = 0;
    for (const auto& g : s.rainbow) {
        size += s.total.counts[g.kind];
        total.read = Combine(total.read, g.read);
        total.colored = Combine(total.colored, g.colored);
        for (std::size_t i = 0; i < total.carries.size(); ++i)
            total.carries[i] = Combine(total.carries[i], g.carries[i]);
        for (const auto& [id, count] : g.extra) extra[id] = Combine(extra[id], count);
    }
    total.extra.assign(extra.begin(), extra.end());
    out += "<fieldset class=trait-tabs><legend class=sr>选择闪光类别</legend>";
    auto tab = [&](const Rainbow& g, Number count, string_view label, bool first) {
        auto id = "trait-" + to_string(g.kind);
        return "<input type=radio name=trait id=\"" + id + "\"" + (first ? " checked" : "") +
            "><label for=\"" + id + "\">" + Escape(label) + "</label><div class=trait-content>" +
            TraitGroup(g, count, pet) + "</div>";
    };
    out += tab(total, size, "三类合计", true);
    for (const auto& g : s.rainbow)
        out += tab(g, s.total.counts[g.kind], kinds[g.kind], false);
    out += "</fieldset></section>";
    return out;
}

string Trend(const Stats& s) {
    string out = "<section id=trend class=panel>" + PanelTitle("每日趋势", "截止日向前 30 天");
    if (s.days.empty() || s.filter.day.empty())
        return out + Empty("近 30 天没有可公开的记录", "可换个来源，或选择其他截止日期") + "</section>";
    auto end = EndDay(s.filter);
    const bool hatch = IsHatchSource(s.filter.source);
    const bool all = hatch || s.filter.source == 10;
    auto count = [all](const Counts& c) { return all ? Hatched(c) : Specials(c); };
    const string total = hatch ? "孵出合计" : all ? "死亡合计" : "特殊合计";
    const std::size_t first = all ? 0 : 1;
    Number most = 0;
    for (const auto& d : s.days) most = std::max(most, count(d.data));
    out += "<div class=legend><span>" + Scope(s.filter) + "</span>";
    for (std::size_t i = first; i < kinds.size(); ++i)
        out += "<span><i style=\"background:"s + colors[i] + "\"></i>" + kinds[i] + "</span>";
    out += "<span><i class=key-gap></i>无公开数据</span><b>单日最高 " + Format(most) + " 只</b></div>";
    out += "<div class=chart aria-label=\"每日只数，选择日期查看单日详情\">";
    string axis;
    for (int back = 29; back >= 0; --back) {
        const auto day = Day(end - std::chrono::days{back});
        const auto found = std::find_if(s.days.begin(), s.days.end(), [&](const auto& x) { return x.day == day; });
        if (!day.empty() && back % 7 == 0) axis += "<span>" + day.substr(5) + "</span>";
        if (found == s.days.end()) {
            out += "<div class=gap title=\"" + day + " 暂无公开数据\"></div>";
            continue;
        }
        auto next = s.filter;
        next.period = 1;
        next.day = day;
        next.page = 1;
        const auto& c = found->data;
        auto note = day + " · " + total + " " + Format(count(c)) + " 只";
        string bars;
        for (std::size_t i = first; i < kinds.size(); ++i) {
            if (!c.counts[i]) continue;
            note += "，"s + kinds[i] + " " + Format(c.counts[i]);
            bars += "<i style=\"background:"s + colors[i] + ";height:" + Width(c.counts[i], most) + "\"></i>";
        }
        out += "<a href=\"" + Url(next, "view") + "\" aria-label=\"" + note + "\" title=\"" +
               note + "\">" + bars + "</a>";
    }
    out += "</div><div class=axis aria-hidden=true>" + axis + "</div><details class=daily><summary>逐日查看各类只数和每百份日报的均值</summary>"
           "<table><thead><tr><th>日期</th><th>" + total + "</th>";
    for (std::size_t i = first; i < kinds.size(); ++i) out += "<th>"s + kinds[i] + "</th>";
    out += "<th>日报份数</th><th>每百份只数</th></tr></thead><tbody>";
    for (const auto& d : s.days) {
        auto next = s.filter;
        next.period = 1;
        next.day = d.day;
        next.page = 1;
        const auto& c = d.data;
        out += "<tr><th scope=row><a class=text-link href=\"" + Url(next, "view") + "\">" +
            d.day + "</a></th><td data-head=" + total + ">" + Format(count(c)) + "</td>";
        for (std::size_t i = first; i < kinds.size(); ++i)
            out += "<td data-head="s + kinds[i] + ">" + Format(c.counts[i]) + "</td>";
        out += "<td data-head=日报份数>" + Format(c.reports) + "</td><td data-head=每百份只数>" +
               Decimal(Percent(count(c), c.reports), 1) + "</td></tr>";
    }
    return out + "</tbody></table></details></section>";
}

bool Matches(const Filter& f, int id, string_view q) {
    while (!q.empty() && q.front() == ' ') q.remove_prefix(1);
    while (!q.empty() && q.back() == ' ') q.remove_suffix(1);
    if (q.empty() || to_string(id).find(q) != string::npos) return true;
    if (q == "蝴蝶") return id == 500043 || id == 500044 || id == 500045 || id == 500185;
    if (f.directory) {
        if (auto added = f.directory->Lookup(id); added &&
            (added->ja.find(q) != string::npos || added->zh.find(q) != string::npos)) return true;
    }
    auto r = Find(id);
    if (!r) return false;
    if (r->zh.find(q) != string_view::npos || r->tw.find(q) != string_view::npos ||
        r->ja.find(q) != string_view::npos) return true;
    if (q.front() == '#') q.remove_prefix(1);
    return !q.empty() && q == r->number;
}

const Counts* PublicRow(const std::vector<Species>& rows, int id) {
    const auto it = std::find_if(rows.begin(), rows.end(), [id](const auto& row) { return row.id == id; });
    return it == rows.end() ? nullptr : &it->data;
}

string EggLabel(const catalog::Egg& egg) {
    return string(egg.name) + " · " + to_string(egg.id);
}

string EggRule(const Filter& f, const catalog::Egg& egg) {
    string result = egg.size == 1 ? "指定物种 · " + Name(f, egg.ids[0]) : to_string(egg.size) + " 种候选";
    if (egg.guarantee) result += " · 六次内可得" + Name(f, egg.guarantee);
    if (egg.noFlash) result += " · 无法孵出闪光";
    if (egg.fixedAffix > 0) result += " · " + AffixName(1 << (egg.fixedAffix - 1));
    return result;
}

string EggFilters(const Stats& s) {
    const auto& f = s.filter;
    string out = "<section class=\"panel breeder\"><form method=get action=\"/#view\" class=incubator>";
    auto next = f;
    next.egg = 0;
    next.affix = -2;
    next.page = 1;
    next.eggQuery.clear();
    out += FilterFields(next) + Hidden("region", f.region) + Hidden("day", f.day) + Hidden("rank", to_string(f.rank));
    if (!f.q.empty()) out += Hidden("q", f.q);
    out += "<label>哪种蛋<select name=egg>" + Option("0", "全部已确认的蛋", !f.egg);
    for (const auto& item : catalog::eggs)
        out += Option(to_string(item.id), EggLabel(item), item.id == f.egg);
    if (f.egg && !catalog::FindEgg(f.egg))
        out += Option(to_string(f.egg), EggName(f.egg), true);
    out += "</select></label><label>原蛋词缀<select name=affix>";
    for (int fixed : {-2, 0, -1})
        out += Option(to_string(fixed), AffixName(fixed), fixed == f.affix);
    for (const auto& r : s.affixes)
        if (r.id > 0) out += Option(to_string(r.id), AffixName(r.id), r.id == f.affix);
    if (f.affix > 0 && !PublicRow(s.affixes, f.affix))
        out += Option(to_string(f.affix), AffixName(f.affix), true);
    out += "</select></label><button>查看结果</button>";
    if (f.egg || f.affix != -2 || f.species) {
        next.species = 0;
        next.aptitude = 0;
        next.q.clear();
        next.rank = -1;
        out += "<a class=text-link href=\"" + Url(next, "view") + "\">清除筛选</a>";
    }
    out += "</form>";
    if (f.region == "jp") {
        if (const auto* egg = catalog::FindEgg(f.egg)) {
            out += "<details class=brood><summary>日服配置 · " + EggRule(f, *egg) + "</summary><div class=match>";
            for (int id : egg->Pool()) {
                auto chosen = f;
                chosen.species = id;
                chosen.page = 1;
                chosen.q.clear();
                out += "<a href=\"" + Url(chosen, "view") + "\"" +
                    (f.species == id ? " aria-current=true" : "") + ">" + Portrait(f, id, 39, true) + Name(f, id);
                if (const auto* c = PublicRow(s.species, id)) out += "<small>本组选中 " + Format(Hatched(*c)) + " 只</small>";
                out += "</a>";
            }
            out += "</div><p class=note>候选来自游戏配置，点物种看实测。未达公开门槛的物种不标只数</p></details>";
        }
    } else {
        out += "<p class=note>当前只统计本服上传的结果，名称和插图按日服图鉴对照</p>";
    }
    return out + "</section>";
}

string AffixRows(const Stats& s) {
    auto f = s.filter;
    f.page = 1;
    f.eggQuery.clear();
    string out = "<section id=modifiers class=\"panel results\">" +
        PanelTitle("哪些蛋更常孵出闪光？", "保持蛋种和物种不变，比较孵化前的词缀");
    if (s.affixes.empty())
        return out + Empty("还没有可比较的词缀", "试试全部蛋种或更长时间") + "</section>";
    std::array<std::vector<const Species*>, 5> groups;
    for (const auto& row : s.affixes) {
        const auto m = row.id;
        const int section = m < 0 ? 4 : m == 0 ? 0 : m & (1 << 5) ? 3 : m & (1 << 4) ? 2 : 1;
        groups[section].push_back(&row);
    }
    const auto choice = f.affix;
    f.affix = -2;
    if (choice != -2)
        out += "<a class=text-link href=\"" + Url(f, "view") + "\">查看全部词缀的孵化结果 →</a>";
    out += "<div class=egg-head><span>完整组合</span><span>全部孵出</span><span>特殊</span><span>带闪光</span>"
           "<span>闪光占比</span></div>";
    constexpr std::array labels{"无词缀", "其他词缀", "闪光概率提高", "必出闪光", "词缀未读"};
    for (std::size_t k = 0; k < groups.size(); ++k) {
        auto& rows = groups[k];
        if (rows.empty()) continue;
        std::sort(rows.begin(), rows.end(), [](auto a, auto b) {
            auto x = Hatched(a->data), y = Hatched(b->data);
            return x != y ? x > y : a->id < b->id;
        });
        const bool many = rows.size() > 5;
        if (many)
            out += "<details"s + (std::any_of(rows.begin(), rows.end(), [&](auto row) { return row->id == choice; }) ?
                " open" : "") + "><summary>" + labels[k] + " · " + to_string(rows.size()) + " 组</summary>";
        for (auto row : rows) {
            f.affix = row->id;
            const auto& c = row->data;
            out += "<a class=egg-row href=\"" + Url(f, "view") + "\"" + (f.affix == choice ? " aria-current=true" : "") + ">";
            out += "<strong>" + AffixName(f.affix) + " ›</strong>";
            out += "<span data-head=孵出>" + Format(Hatched(c)) + "</span>";
            out += "<span data-head=特殊>" + Format(Specials(c)) + "</span>";
            out += "<span data-head=带闪光>" + Format(Shiny(c)) + "</span>";
            out += "<b data-head=闪光占比>" + Ratio(Shiny(c), Hatched(c)) + "</b></a>";
        }
        if (many) out += "</details>";
    }
    out += "<p class=note>按各组合的全部孵出计算。必出、概率提高、未知词缀不可互当对照，"
           "组合达到公开门槛的日期可能不同</p></section>";
    return out;
}

bool EggMatches(const Filter& f, const catalog::Egg& egg, string_view q, bool jp) {
    if (q.empty() || egg.name.find(q) != string_view::npos || to_string(egg.id).find(q) != string::npos)
        return true;
    return jp && std::any_of(egg.Pool().begin(), egg.Pool().end(), [&](int id) { return Matches(f, id, q); });
}

string EggList(const Stats& s) {
    const auto& f = s.filter;
    const bool jp = f.region == "jp";
    auto next = f;
    next.eggQuery.clear();
    next.page = 1;
    string out = "<section class=\"panel eggbook\" id=eggs>" + PanelTitle("奇波蛋图鉴",
        jp ? "输入物种名，反查哪些蛋能孵出它" : "按本服观测列出蛋种，名称参考日服");
    out += "<form method=get action=\"/#eggs\" class=lookup>" + FilterFields(next) +
        Hidden("region", f.region) + Hidden("rank", to_string(f.rank)) + Hidden("day", f.day);
    if (!f.q.empty()) out += Hidden("q", f.q);
    out += "<label>查蛋<input type=search name=e maxlength=20 placeholder=\""s +
           (jp ? "比如小浮蝶、灼华、蛋编号" : "蛋名或蛋编号") + "\" value=\"" +
           Escape(f.eggQuery) + "\"></label><button>查找</button>";
    if (!f.eggQuery.empty()) out += "<a class=text-link href=\"" + Url(next, "eggs") + "\">清空搜索</a>";
    out += "</form>";
    std::vector<Species> rows = s.eggs;
    if (jp) {
        for (const auto& item : catalog::eggs)
            if (!PublicRow(rows, item.id)) rows.push_back({item.id, {}});
    }
    std::sort(rows.begin(), rows.end(), [](const auto& a, const auto& b) {
        auto x = Hatched(a.data), y = Hatched(b.data);
        return x != y ? x > y : a.id < b.id;
    });
    string tiles;
    int shown = 0;
    for (const auto& row : rows) {
        const auto* egg = catalog::FindEgg(row.id);
        if (egg ? !EggMatches(f, *egg, f.eggQuery, jp) : to_string(row.id).find(f.eggQuery) == string::npos) continue;
        if (shown == 6) tiles += "</div><details class=more><summary>展开其余蛋种</summary><div class=egg-grid>";
        next.egg = row.id;
        next.eggQuery = f.eggQuery;
        next.aptitude = 0;
        next.species = 0;
        next.q.clear();
        next.rank = -1;
        ++shown;
        tiles += "<a href=\"" + Url(next, "view") + "\" class=egg-tile" + (f.egg == row.id ? " aria-current=true" : "") + ">";
        tiles += "<strong>" + EggName(row.id) + "<small> #" + to_string(row.id) + "</small></strong>";
        if (jp && egg) {
            tiles += "<span class=fledglings>";
            for (int j = 0; j < std::min(4, egg->size); ++j) {
                const auto id = egg->ids[j];
                if (!PortraitUrl(f, id).empty())
                    tiles += "<span title=\"" + Name(f, id) + "\">" + Portrait(f, id, 32, true) + "</span>";
                else if (egg->size > 1) tiles += "<small>" + Name(f, id) + "</small>";
            }
            if (egg->size > 4) tiles += "<small>+" + to_string(egg->size - 4) + "</small>";
            tiles += "</span><span>" + EggRule(f, *egg) + "</span>";
        }
        const auto& c = row.data;
        tiles += "<span class=yield>";
        if (Hatched(c)) tiles += "孵出 " + Format(Hatched(c)) + " 只 · 特殊 " + Format(Specials(c)) + " · 闪光 " + Format(Shiny(c));
        else tiles += "暂无公开样本";
        tiles += "</span></a>";
    }
    if (!shown)
        return out + Empty("没有匹配的蛋种", jp ? "试试蛋名、物种名或编号" : "试试蛋名或编号") + "</section>";
    out += "<p class=note>共 " + to_string(shown) + " 种蛋 · " + (f.species ? Name(f, f.species) : "全部物种"s) +
        " · " + AffixName(f.affix) + "。点选后查看该蛋的全部物种</p>";
    out += "<div class=egg-grid>" + tiles + "</div>";
    if (shown > 6) out += "</details>";
    return out + "</section>";
}

Number Score(const Counts& c, int rank) {
    if (rank == -3) return c.active;
    if (rank == -2) return Specials(c);
    if (rank == -1) return Hatched(c);
    return c.counts[rank];
}

string RankTitle(const Filter& f, int rank) {
    if (IsHatchSource(f.source) || f.source == 10) {
        if (rank == -1) return f.source == 10 ? "死亡只数" : "孵出只数";
        if (rank == -2) return "特殊合计";
        if (rank == 0) return "普通";
    }
    return rankings[rank + 3];
}

string SpeciesTile(const Filter& f, const Species& species, std::size_t index) {
    auto next = f;
    next.species = species.id;
    auto r = Find(species.id);
    const auto& c = species.data;
    string out = "<article class=tile><a class=pet href=\"" + Url(next, "view") + "\"" +
        (species.id == f.species ? " aria-current=true" : "") + ">";
    out += "<span class=avatar>" + Portrait(f, species.id, 76, true) +
        (Ordinary(f) ? ""s : "<span class=rank>" + to_string(index) + "</span>") + "</span>";
    out += "<span class=pet-name><strong>" + Name(f, species.id) + "</strong><span>";
    if (r) {
        out += Element(f, r->first) + Element(f, r->second);
        if (!r->number.empty()) out += " #" + Escape(r->number);
        out += " · " + to_string(species.id);
    } else out += to_string(species.id);
    if (Ordinary(f)) {
        const auto n = Sum(c.grades);
        out += "</span></span></a><div class=tile-facts>";
        if (n) {
            out += "<span>最常见资质 " + Common(c.grades, grades) + "</span><span>评级样本 " + Format(n) + " 只</span>";
        } else out += c.maskedGrades ? "<span>评级样本不足</span>" : "<span>暂无总体评级</span>";
        out += "</div><div class=tile-actions><a href=\"" + Url(next, "grades") + "\">看资质和皇冠</a>"
               "<a href=\"" + Url(next, "axes") + "\">看六维 →</a></div></article>";
        return out;
    }
    out += "</span></span><strong class=pet-n>" + Format(Score(c, f.rank)) +
        "<small>" + (f.rank == -3 ? " 份" : " 只") + "</small></strong></a>";
    out += "<div class=tile-facts>";
    const bool hatch = IsHatchSource(f.source);
    if (hatch) {
        const auto n = Hatched(c);
        if (f.rank >= 0) out += "<span>"s + kinds[f.rank] + "占该物种 " + Ratio(c.counts[f.rank], n) + "</span>";
        else out += "<span>特殊 " + Format(Specials(c)) + " 只 · " + Ratio(Specials(c), n) + "</span>";
        out += "<span>带闪光 " + Format(Shiny(c)) + " 只</span>";
    } else if (f.source == 10) {
        out += "<span>普通死亡 " + Format(c.counts[0]) + " 只</span><span>特殊死亡 " + Format(Specials(c)) + " 只</span>";
    } else {
        if (f.rank > 0) out += "<span>"s + kinds[f.rank] + "占该物种特殊 " + Ratio(c.counts[f.rank], Specials(c)) + "</span>";
        else if (f.rank == -3) out += "<span>特殊 " + Format(Specials(c)) + " 只</span>";
        else out += "<span>见于 " + Format(c.active) + " 份日报</span>";
        out += "<span>覆盖公开日的日报 " + Ratio(c.active, c.reports) + "</span>";
    }
    out += "</div><div class=tile-actions><a href=\"" + Url(next, "types") + "\">看类型分布</a>";
    if (!hatch && !CatchSource(next)) next.source = -2;
    out += "<a href=\"" + Url(next, "grades") + "\">看资质</a>";
    out += "<a href=\"" + Url(next, "rainbow") + "\">彩色词条 →</a></div></article>";
    return out;
}

string SpeciesList(const Stats& s) {
    const auto& f = s.filter;
    string out = "<section class=\"panel atlas\" id=species>" + PanelTitle("物种图鉴", "按当前日期与来源，跨物种比较");
    out += "<form class=lookup action=\"/#species\" method=get>" +
        FilterFields(f) + Hidden("day", f.day) + Hidden("region", f.region) +
        "<label>找物种<input name=q type=search maxlength=20 placeholder=\"名称、图鉴号或编号\" value=\"" +
        Escape(f.q) + "\"></label>";
    if (!Ordinary(f)) {
        out += "<label>排序<select name=rank>";
        for (int i : {-1, -3, -2, 0, 1, 2, 3, 4, 5}) {
            if ((i == -2 || i == 0) && !IsHatchSource(f.source) && f.source != 10) continue;
            out += Option(to_string(i), RankTitle(f, i), f.rank == i);
        }
        out += "</select></label>";
    }
    out += "<button>查找</button>";
    if (!f.q.empty() || f.rank != -1) {
        auto reset = f;
        reset.q.clear();
        reset.rank = -1;
        reset.page = 1;
        out += "<a class=text-link href=\"" + Url(reset, "species") + "\">重置列表</a>";
    }
    out += "</form>";
    if (f.source == 3)
        out += "<p class=note>只标了特殊类型的地点计入遇见总数，认出物种后才列入图鉴</p>";
    std::vector<const Species*> list;
    if (!Ordinary(f))
        out += "<p class=note>每个物种只统计满足公开门槛的日期，各物种的有效天数可能不同</p>";
    for (const auto& row : s.species) {
        if (!Ordinary(f) && (f.rank >= 0 || f.rank == -2) && !Score(row.data, f.rank)) continue;
        if (Matches(f, row.id, f.q)) list.push_back(&row);
    }
    std::sort(list.begin(), list.end(), [&](auto* a, auto* b) {
        if (Ordinary(f)) return a->id < b->id;
        auto x = Score(a->data, f.rank);
        auto y = Score(b->data, f.rank);
        return x != y ? x > y : a->id < b->id;
    });
    constexpr int perPage = 12;
    int count = static_cast<int>(list.size());
    int pages = (count + perPage - 1) / perPage;
    int page = std::min(pages, f.page);
    if (page) {
        out += "<p class=note>" + SourceName(f) +
            (Ordinary(f) ? " · 按物种编号排列，共 "s : " · 按“"s + RankTitle(f, f.rank) + "”从高到低排列，共 ") +
            Format(count) + " 个物种有公开记录</p><div class=tiles>";
        for (int i = (page - 1) * perPage; i < std::min(count, page * perPage); ++i)
            out += SpeciesTile(f, *list[i], static_cast<std::size_t>(i + 1));
        out += "</div>";
    } else if (f.q.empty()) {
        out += Empty("还没有物种达到公开门槛", "可换个类型或日期，物种每天至少要有 5 份匹配的日报");
    } else {
        out += Empty("没找到匹配的公开统计", "试试简称、编号或其他日期");
    }
    if (pages > 1) {
        auto next = f;
        out += "<nav class=pager aria-label=\"物种翻页\">";
        auto link = [&](int p, const string& label) {
            next.page = p;
            return Choice(next, label, p == page, "species");
        };
        if (page > 1) out += link(page - 1, "上一页");
        for (int p = 1; p <= pages; ++p) {
            if (p == 1 || p == pages || (page - 1 <= p && p <= page + 1)) out += link(p, to_string(p));
            else if (p == 2 || p == pages - 1) out += "<span>…</span>";
        }
        if (page < pages) out += link(page + 1, "下一页");
        out += "</nav>";
    }
    if (!f.q.empty()) {
        out += "<details class=more open><summary>也在奇波图鉴中查找</summary><div class=match>";
        bool any = false;
        auto match = [&](int id) {
            if (!Matches(f, id, f.q)) return;
            auto next = f;
            next.species = id;
            out += "<a href=\"" + Url(next, "view") + "\">" + Portrait(f, id, 36, true) +
                Name(f, id) + "<small>" + to_string(id) + "</small></a>";
            any = true;
        };
        for (const auto& row : catalog::names) match(row.id);
        if (f.directory) {
            for (const auto& [id, entry] : f.directory->rows) {
                if (Find(id)) continue;
                if ((f.region == "jp" && !entry.ja.empty()) || (f.region == "cn" && !entry.zh.empty())) match(id);
            }
        }
        if (!any) out += "<p>奇波图鉴也没有匹配的物种</p>";
        out += "</div></details>";
    }
    return out + "</section>";
}

using ClockBlock = std::array<const Hourly*,24>;
using WatchBlock = std::array<const Coverage*,24>;

string ClockPlot(const Words& say,const ClockBlock& points,int basis) {
    const Hourly* peak{};
    int ties{};
    Number sum{};
    for (int i=0;i<24;++i) {
        const auto* row=points[(i+4)%24];
        if (!row) continue;
        sum+=row->quantity;
        if (!peak || row->quantity>peak->quantity) { peak=row; ties=0; }
        else if (row->quantity==peak->quantity) ++ties;
    }
    if (!peak) return {};
    string out="<article class=hour-plot><div class=hour-key><strong>"+say.Basis(basis)+"</strong><span>"+
        say("已公开","已公開","公開分")+" "+Format(sum)+say(" 只"," 隻"," 匹")+"</span><b>"+
        (ties ? say("并列最多","並列最多","最多・同数") : say("记录最多","記錄最多","最多"))+
        " "+ClockHour(peak->hour)+" · "+Format(peak->quantity)+"</b></div><div class=hour-chart>";
    string details;
    for (int i=0;i<24;++i) {
        const int h=(i+4)%24;
        const auto* row=points[h];
        const string label=ClockHour(h);
        out+="<span";
        if (row) out+=" title=\""+label+" · "+Format(row->quantity)+"\"";
        out+="><i>";
        if (row) {
            out+="<b style=\"height:"+Width(row->quantity,peak->quantity)+"\""+
                (row->quantity==peak->quantity?" class=top-hour"s:""s)+"></b>";
            details+="<li><strong>"+label+"</strong><span>"+Format(row->quantity)+say(" 只"," 隻"," 匹")+
                     " · "+Format(row->reports)+say(" 份"," 份"," 件")+"</span><span class=hour-mix>";
            for (int k=0;k<6;++k) {
                const auto n=row->kinds[k];
                if (n<=0) continue;
                details+="<span style=\"--dot:"+string(colors[k])+"\">"+say.Kind(k)+" "+Format(n)+"</span>";
            }
            if (std::none_of(row->kinds.begin(),row->kinds.end(),[](Number n){return n>0;})) details+="—";
            details+="</span></li>";
        }
        out+="</i><small>"+label.substr(0,2)+"</small></span>";
    }
    out+="</div><details><summary>"+say("按小时查看只数、日报与类型","按小時查看隻數、日報與類型","時刻別の個体数・日報数・タイプ")+
         "</summary><ol class=hour-table>"+details+"</ol></details></article>";
    return out;
}

string ClockRates(const Words& say,const WatchBlock& watch) {
    string rows;
    for (int i=0;i<24;++i) {
        const auto* c=watch[(i+4)%24];
        if (!c || !c->matchedSeconds) continue;
        const auto seconds=c->matchedSeconds;
        const auto rate=360000.0*static_cast<double>(c->renewed)/static_cast<double>(seconds);
        rows+="<li><strong>"+ClockHour(c->hour)+"</strong><span>"+Format(c->renewed)+say(" 只"," 隻"," 匹")+" / "+
            (seconds>=3600 ? Decimal(static_cast<double>(seconds)/3600.0,2)+" h" :
             seconds>=60 ? Decimal(static_cast<double>(seconds)/60.0,1)+" min" : Format(seconds)+" s")+
            "</span><b>"+(seconds<3600?"—"s:Decimal(rate,2))+"</b></li>";
    }
    if (rows.empty()) return {};
    return "<details class=hour-rates><summary>"+say("每 100 个观察小时确认再刷多少只？","每 100 個觀察小時確認再刷多少隻？",
        "観測 100 時間あたりの再出現数")+"</summary><p class=note>"+
        say("按同份日报、同地图、同小时配对。只数 / 观察时间，右侧为每百小时只数。观察不足 1 小时不换算。",
            "按同份日報、同地圖、同小時配對。隻數 / 觀察時間，右側為每百小時隻數。觀察不足 1 小時不換算。",
            "同じ日報・マップ・時間帯の再出現数と観測時間を照合。右端は 100 時間換算。合計 1 時間未満は算出しません。")+
        "</p><ol class=hour-table>"+rows+"</ol></details>";
}

string ClockStudy(const Stats& s) {
    const auto& f=s.filter;
    if (!HasTimeline(f.source)) return {};
    const Words say{f};
    const bool hatch=IsHatchSource(f.source);
    string out="<section id=clock class=\"panel clock-study\">"+
        PanelTitle(say.Source(f.source)+say(" · 分时对比"," · 分時對比","・時間帯別"),
                   say("服务器时间 · 04:00 至次日 04:00","伺服器時間 · 04:00 至次日 04:00","サーバー時刻・04:00 から翌日 04:00"));
    if (!hatch) {
        out+="<div class=\"segment hour-picks\">";
        for (int source : {3,8,11,9,5}) {
            auto next=f;
            next.source=source;
            next.page=1;
            next.aptitude=0;
            out+=Choice(next,say.Source(source),source==f.source || (source==5 && f.source==-2),"clock");
        }
        out+="</div>";
    }
    if (s.hours.empty() && s.watch.empty()) {
        return out+Empty(say("暂无可公开时段","暫無可公開時段","公開できる時間帯がありません"),
          say("单日同组需 5 份带时间的日报。旧版未记录的时间不补算。","單日同組需 5 份帶時間的日報。舊版未記錄的時間不補算。",
              "同日同区分で時刻付き日報 5 件が必要です。旧版の未記録分は含みません。"))+"</section>";
    }
    out+="<p class=note>"+(hatch ?
        say("游戏记录、领取时间和推算完成时间分开看。离线后登录看到的结果可能早已孵出。",
            "遊戲記錄、領取時間和推算完成時間分開看。離線後登入看到的結果可能早已孵出。",
            "記録時刻・受取時刻・推定時刻は別集計です。ログイン前に孵化済みの場合があります。") :
        CatchSource(f) ? say("仅统计已确认的特殊捕捉，捕捉时间受玩家选择影响。","僅統計已確認的特殊捕捉，捕捉時間受玩家選擇影響。","捕獲が確定した特殊個体のみ。捕獲時刻はプレイヤーの行動にも左右されます。") :
        say("首次看见的时刻会受登录、分批扫描影响，无法据此推断实际生成时间。","首次看見的時刻會受登入、分批掃描影響，無法據此推斷實際生成時間。","初回観測時刻はログインとスキャンの影響を受けます。実際の出現時刻は特定できません。"))+"</p>";
    for (int world : {-1,100,101,200,0}) {
        std::array<ClockBlock,3> blocks{};
        WatchBlock watch{};
        Number count{};
        for (const auto& row:s.hours) if (row.world==world) {
            blocks[row.basis][row.hour]=&row;
            count+=row.quantity;
        }
        for (const auto& row:s.watch) if (row.world==world) watch[row.hour]=&row;
        const string rates=ClockRates(say,watch);
        if (!count && rates.empty()) continue;
        if (world!=-1)
            out+="<details class=world-time><summary>"+say.World(world)+"<span>"+
                  (count ? Format(count)+say(" 只"," 隻"," 匹") : "—"s)+"</span></summary>";
        for (int b=0;b<3;++b) out+=ClockPlot(say,blocks[b],b);
        out+=rates;
        if (world!=-1) out+="</details>";
    }
    return out+"<p class=note>"+say(
      "空格表示缺记录或样本不足。每个游戏日按组满 5 份才公开，地图、类型和观察覆盖各自计算，小计可能不等于总数。",
      "空格表示缺記錄或樣本不足。每個遊戲日按組滿 5 份才公開，地圖、類型和觀察覆蓋各自計算，小計可能不等於總數。",
      "空欄は未記録または少数サンプルです。日ごとに各区分 5 件から公開。マップ別・タイプ別の合計と一致しない場合があります。")+"</p></section>";
}

// Each list releases only its own dimension. Selecting a row must keep
// the opposite dimension, the affix and the server day unchanged.
string OutcomeStudy(const Stats& s) {
    const auto& f=s.filter;
    if (f.source!=-5 || (s.eggs.empty() && s.species.empty())) return {};
    const Words say{f};
    string out="<section id=outcomes class=\"panel outcome-study\">"+
        PanelTitle(say("原蛋与产出对比","原蛋與產出對比","卵と孵化結果の比較"),
                   say("只看已配对的孵化 · 每组按孵出数列前五","只看已配對的孵化 · 每組按孵出數列前五",
                       "判明した卵のみ・孵化数の多い上位 5 件"));
    const auto list=[&](bool eggs,const std::vector<Species>& options) {
        if (options.empty()) return;
        out+="<h3>"+(eggs ? say("按原蛋比较","按原蛋比較","卵別") : say("按孵出物种比较","按孵出物種比較","孵化種別"))+
            "<small>"+(eggs ? (f.species ? Name(f,f.species) : say("全部物种","全部物種","全種")) :
                               (f.egg ? EggName(f.egg) : say("全部原蛋","全部原蛋","すべての卵")))+"</small></h3>";
        int shown{};
        for (const auto& row:options) {
            const auto& c=row.data;
            const auto n=Hatched(c);
            if (!n) continue;
            auto next=f;
            if (eggs) { next.egg=row.id; next.eggQuery.clear(); }
            else { next.species=row.id; next.q.clear(); }
            next.aptitude=0;
            next.page=1;
            const auto title=eggs ? EggName(row.id)+(catalog::FindEgg(row.id) ? " #"+to_string(row.id) : ""s) : Name(f,row.id);
            out+="<div class=outcome-row><a href=\""+Url(next,"outcomes")+"\""+
                ((eggs?f.egg:f.species)==row.id ? " aria-current=true"s : ""s)+">"+title+"</a>"+
                "<span>"+Format(n)+say(" 只"," 隻"," 匹")+" · "+Format(c.active)+say(" 份"," 份"," 件")+"</span>"+
                "<span>"+say("特殊","特殊","特殊")+" <b>"+Ratio(Specials(c),n)+"</b></span>"+
                "<span>"+say("含闪光","含閃光","閃光あり")+" <b>"+Ratio(Shiny(c),n)+"</b></span>"+
                "<div><a href=\""+Url(next,"clock")+"\">"+say("时段","時段","時間帯")+"</a>"+
                "<a href=\""+Url(next,"grades")+"\">"+say("资质","資質","資質")+"</a>"+
                "<a href=\""+Url(next,"rainbow")+"\">"+say("彩色词条","彩色詞條","虹色特性")+"</a></div></div>";
            if (++shown==5) break;
        }
    };
    list(true,s.eggs);
    list(false,s.species);
    out+="<p class=note>"+say("每行以该组全部孵出为分母，含闪光是特殊的一部分。点名称可交叉筛选，样本不足的分组不展示。",
      "每行以該組全部孵出為分母，含閃光是特殊的一部分。點名稱可交叉篩選，樣本不足的分組不展示。",
      "割合は行ごとの孵化総数に対する値。閃光は特殊に含まれます。名前で絞り込みができます。少数の区分は非公開。")+"</p>";
    if (f.egg || f.species) {
        auto reset=f;
        reset.page=1;
        reset.species=reset.egg=reset.aptitude=0;
        reset.q.clear();
        reset.eggQuery.clear();
        out+="<a class=text-link href=\""+Url(reset,"outcomes")+"\">"+
            say("清除蛋种和物种筛选","清除蛋種和物種篩選","卵と種類の絞り込みを解除")+"</a>";
    }
    return out+"</section>";
}


const catalog::DrawName* DrawLabel(int kind,int id) {
    for (const auto& label:catalog::drawNames)
        if (label.kind==kind && label.id==id) return &label;
    return nullptr;
}

string DrawName(const Words& say,int kind,int id,int poolType=0) {
    if (!id) {
        if (kind==-2) return say("全部类型","全部類型","すべての種類");
        if (kind==-1) return say("全部卡池","全部卡池","すべてのガチャ");
        if (kind==1) return say("角色","角色","キャラ");
        if (kind==9) return say("灵子","靈子","アニマ");
        return say("全部物品","全部物品","すべての報酬");
    }
    if (kind==-1 && say.f.directory) {
        const int type=poolType ? poolType : say.f.gachaType;
        const auto live=say.f.directory->PoolName(say.f.region,type,id);
        if (!live.empty() && (!DrawLabel(kind,id) ||
                (say.f.region=="cn" && say.f.language=="zh-CN"))) return Escape(live);
    }
    if (const auto* label=DrawLabel(kind,id)) {
        const auto name=say.f.language=="ja-JP" ? label->ja : say.f.language=="zh-TW" ? label->tw : label->zh;
        if (!name.empty()) return Escape(name);
        if (!label->zh.empty()) return Escape(label->zh);
    }
    const auto lead=kind==-1 ? say("卡池","卡池","ガチャ") : kind==-2 ?
        say("类型","類型","種類") : DrawName(say,kind,0);
    return lead+" #"+to_string(id);
}

string DrawRarity(const Words& say,int rarity) {
    switch (rarity) {
        case 4:return "5★ SSR";
        case 3:return "4★ SR";
        case 2:return "3★ R";
        case 1:return say("其他","其他","その他");
        default:return say("未识别","未識別","不明");
    }
}

string DrawThumb(const Words& say,int category,int id) {
    // A verified numeric avatar only. The category glyph remains readable
    // if the external artwork is not available, with no script fallback.
    string out="<span class=draw-thumb aria-hidden=true";
    if (category==1 && id!=199002 && say.f.directory && DrawLabel(1,id)) {
        out+=" style=\"background-image:url('"+string(web::artworkHost)+"/img/avatar/"+to_string(id)+".webp')\"";
    }
    return out+">"+(category==1 ? "✧" : "◇")+"</span>";
}

string DrawBar(string label,Number n,Number base,string_view color="#397ad3") {
    return "<li><span>"+label+"</span><span class=track><span style=\"width:"+Width(n,base)+
           ";background:"+string(color)+"\"></span></span><b>"+Format(n)+"</b><small>"+Ratio(n,base)+"</small></li>";
}

string DrawDates(const Stats& s) {
    const auto& f=s.filter;
    const Words say{f};
    string out="<form class=draw-dates action=\"/#banners\" method=get>"+
        ViewFields(f)+Hidden("source",to_string(f.source))+Hidden("type",to_string(f.gachaType))+Hidden("pool",to_string(f.pool))+
        Hidden("itemType",to_string(f.category))+Hidden("item",to_string(f.item));
    const string max=s.lastClosedDay.empty() ? ""s : " max="+Escape(s.lastClosedDay);
    const auto start=f.from.empty() && f.period && !f.day.empty() ?
        Day(EndDay(f)-std::chrono::days{f.period-1}) : f.from;
    out+="<label>"+say("从","從","開始日")+"<input type=date name=from required"+max+" value=\""+
        Escape(start)+"\"></label><label>"+say("到","到","終了日")+
        "<input type=date name=day required"+max+" value=\""+Escape(f.day)+"\"></label><button>"+
        say("比较这段时间","比較這段時間","期間を指定")+"</button></form>";
    return out;
}


string MemoryName(const Words& say,int id) {
    switch (id) {
        case 1810001: return say("未开封的平凡记忆","未開封的平凡記憶","未開封のありふれた記憶");
        case 1810002: return say("未开封的特别记忆","未開封的特別記憶","未開封の特別な記憶");
        case 1810003: return say("未开封的珍贵记忆","未開封的珍貴記憶","未開封の貴重な記憶");
        default: return say("全部记忆","全部記憶","すべての記憶");
    }
}

string MemoryStudy(const Stats& s) {
    const auto& f=s.filter;
    const Words say{f};
    const auto& d=s.draws;
    const auto& total=d.total;
    auto next=f;
    string out="<section id=banners class=\"panel banners memory-study\">"+PanelTitle(
        say("记忆种类对比","記憶種類比較","記憶の種類別"),
        say("选择记忆查看灵子、星级和时段","選擇記憶查看靈子、星級和時段","記憶を選択してアニマ・レア度・時間帯を確認"));
    next.pool=0;
    out+="<div class=\"segment hour-picks\">"+Choice(next,MemoryName(say,0),!f.pool,"draws");
    if (f.pool) out+=Choice(f,MemoryName(say,f.pool),true,"draws");
    if (f.item) {
        next=f;
        next.item=next.category=0;
        out+=Choice(next,DrawName(say,9,f.item)+" ×",false,"banners");
    }
    out+="</div>"+DrawDates(s)+"<div class=banner-grid>";
    for (int id:{1810001,1810002,1810003}) {
        const auto it=std::find_if(d.pools.begin(),d.pools.end(),[=](const DrawGroup& r){return r.pool==id;});
        next=f;
        next.pool=id;
        out+="<article"+(f.pool==id ? " class=chosen"s : ""s)+"><a href=\""+Url(next,"draws")+
            "\"><strong>"+MemoryName(say,id)+" ›</strong>";
        if (it==d.pools.end()) {
            out+="<small>"+say("暂无可公开结果","暫無可公開結果","公開できる結果はありません")+"</small>";
        } else {
            const auto& row=*it;
            out+="<span>"+(f.item ? DrawName(say,9,f.item)+" "+Format(row.pulls)+" / "+Format(row.denominator)+
                " · "+Ratio(row.pulls,row.denominator) : Format(row.pulls)+say(" 次拆封"," 次拆封"," 回の開封"))+"</span>";
            out+="<small>"+Format(row.reports)+say(" 份日报"," 份日報"," 件の日報")+"</small>";
            if (!f.item) {
                out+="<ul>";
                for (int k:{4,3,2}) out+=DrawBar(to_string(k+1)+"★",row.rarity[k],row.pulls,colors[6-k]);
                out+="</ul>";
            }
        }
        out+="</a></article>";
    }
    out+="</div></section><section id=draws class=\"panel draw-results\">"+
        PanelTitle(MemoryName(say,f.pool)+(f.item ? " · "+DrawName(say,9,f.item) : ""s),Range(f));
    if (!total.pulls) return out+Empty(say("暂无可公开的拆封记录","暫無可公開的拆封記錄","公開できる開封記録はありません"),
        say("同一天每组需至少 5 份日报，可切换日期或记忆种类。","同一天每組需至少 5 份日報，可切換日期或記憶種類。",
            "同日・同一グループの日報が 5 件以上必要です。日付または記憶の種類を変更してください。"))+"</section>";
    out+="<div class=draw-lists><div><h3>"+say("已公开结果","已公開結果","公開された結果")+"</h3><ul>";
    out+="<li><span>"+say("拆封总数","拆封總數","開封総数")+"</span><strong>"+Format(total.denominator)+"</strong></li>";
    out+="<li><span>"+say("参与日报","參與日報","日報数")+"</span><strong>"+Format(total.reports)+"</strong></li>";
    if (f.item) out+=DrawBar(say("灵子占比","靈子佔比","アニマの割合"),total.pulls,total.denominator);
    out+="</ul></div><div><h3>"+say("星级分布","星級分佈","レア度別")+"</h3><ul>";
    for (int k:{4,3,2,1,0}) if (k>=2 || total.rarity[k])
        out+=DrawBar(k>=2 ? to_string(k+1)+"★" : DrawRarity(say,k),total.rarity[k],total.pulls,colors[5-k]);
    out+="</ul></div></div></section>";
    return out;
}

string DrawSelection(const Stats& s) {
    const auto& f=s.filter;
    const auto& d=s.draws;
    const Words say{f};
    string out="<section id=banners class=\"panel banners\">"+PanelTitle(
        say("卡池对比","卡池對比","ガチャ比較"),say("选择卡池或物品查看明细","選擇卡池或物品查看明細","ガチャ・報酬を選んで絞り込み"));
    auto next=f;
    next.page=1;
    next.gachaType=next.pool=0;
    out+="<div class=\"segment hour-picks\">"+Choice(next,DrawName(say,-2,0),!f.gachaType,"banners");
    for (const auto& row:d.types) {
        next.gachaType=row.type;
        out+=Choice(next,DrawName(say,-2,row.type),f.gachaType==row.type,"banners");
    }
    out+="</div><div class=\"segment hour-picks\">";
    for (int category:{0,1,9}) {
        next=f;
        next.page=1;
        next.item=0;
        next.category=category;
        out+=Choice(next,DrawName(say,category,0),f.category==category && !f.item,"banners");
    }
    if (f.item) out+=Choice(f,DrawName(say,f.category,f.item),true,"banners");
    out+="</div>"+DrawDates(s);
    if (f.pool) {
        next=f;
        next.pool=0;
        out+="<a class=selected href=\""+Url(next,"banners")+"\">"+DrawName(say,-1,f.pool)+" ×</a>";
    }
    if (!d.pools.empty()) {
        out+="<div class=banner-grid>";
        for (const auto& row:d.pools) {
            next=f;
            next.page=1;
            next.gachaType=row.type;
            next.pool=row.pool;
            out+="<article"+(f.pool==row.pool && f.gachaType==row.type?" class=chosen"s:""s)+">"+
                "<a href=\""+Url(next,"draws")+"\"><small>"+DrawName(say,-2,row.type)+"</small><strong>"+
                DrawName(say,-1,row.pool,row.type)+" ›</strong><span>"+Format(row.pulls)+
                (f.category ? " / "+Format(row.denominator)+say(" 抽"," 抽"," 回")+" · "+Ratio(row.pulls,row.denominator) :
                 say(" 抽 · "," 抽 · "," 回・")+Format(row.reports)+say(" 份日报"," 份日報"," 件の日報"))+"</span><span>SSR "+
                Format(row.rarity[4])+" · "+Ratio(row.rarity[4],row.pulls)+"</span></a>";
            const auto* label=DrawLabel(-1,row.pool);
            if (f.region=="jp" && label && !label->start.empty() && !label->end.empty()) {
                next.from=string(label->start.substr(0,10));
                next.day=std::min(string(label->end.substr(0,10)),s.lastClosedDay);
                next.period=0;
                out+="<small>"+say("活动期","活動期","開催期間")+" "+Escape(label->start)+" – "+Escape(label->end)+"</small>";
                if (next.from<=next.day)
                    out+="<a class=text-link href=\""+Url(next,"draws")+"\">"+
                        say("看活动期间","看活動期間","開催期間で見る")+"</a>";
            } else if (!row.firstObserved.empty()) {
                out+="<small>"+say("本次公开记录","本次公開記錄","集計対象日")+" "+Escape(row.firstObserved);
                if (row.lastObserved!=row.firstObserved) out+=" – "+Escape(row.lastObserved);
                out+="</small>";
            }
            out+="</article>";
        }
        out+="</div>";
    }
    if (f.category) out+="<p class=note>"+say("所选物品的公开抽数 / 所选期间同池公开总抽数",
        "所選物品的公開抽數 / 所選期間同池公開總抽數","選択中の報酬数 / 同じガチャの期間内総回数")+"</p>";
    return out+"</section>";
}

string DrawOverview(const Stats& s) {
    const auto& f=s.filter;
    const Words say{f};
    const auto& row=s.draws.total;
    const auto label=DrawName(say,f.pool ? -1 : -2,f.pool ? f.pool : f.gachaType)+" · "+DrawName(say,f.category,f.item);
    string out="<section id=draws class=\"panel draw-results\">"+PanelTitle(label,Range(f));
    if (!row.pulls) {
        return out+Empty(say("暂无可公开的抽卡记录","暫無可公開的抽卡記錄","公開できる記録はありません"),
            say("同组单日至少需要 5 份日报。可尝试其他日期、卡池或物品。","同組單日至少需要 5 份日報。可嘗試其他日期、卡池或物品。",
                "同日・同じ区分の日報が 5 件以上必要です。日付・ガチャ・報酬を変更してください。"))+"</section>";
    }
    const auto ssr=row.rarity[4],known=ssr-row.intervals[0],classified=row.featured[1]+row.featured[2];
    const auto card=[](const string& name,const string& stat,const string& note) {
        return "<div><span>"+name+"</span><strong>"+stat+"</strong><small>"+note+"</small></div>";
    };
    out+="<div class=draw-metrics>"+card(say("公开抽数","公開抽數","公開回数"),Format(row.pulls),
        Format(row.reports)+say(" 份日报"," 份日報"," 件の日報"))+
        card(f.category ? say("占同池总抽数","佔同池總抽數","全体に対する割合") : say("SSR 占比","SSR 佔比","SSR の割合"),
            Ratio(f.category ? row.pulls:ssr,row.denominator),
            Format(f.category ? row.pulls:ssr)+" / "+Format(row.denominator))+
        card(say("可判定的 SSR 中歪率","可判定的 SSR 中歪率","判定可能な SSR のすり抜け率"),
            Ratio(row.featured[1],classified),Format(row.featured[1])+" / "+Format(classified))+
        card(say("平均 SSR 间隔","平均 SSR 間隔","SSR の平均間隔"),
            known ? Decimal(double(row.gapSum)/double(known),2) : "—"s,
            Format(known)+say(" 次已知间隔"," 次已知間隔"," 件の判明分"))+"</div>";
    out+="<div class=draw-lists><div><h3>"+say("稀有度","稀有度","レア度")+"</h3><ul>";
    constexpr std::array palette{"#8093a8","#92a9bd","#438dde","#965dcd","#d48917"};
    for (int i:{4,3,2,1,0}) if (i!=1 || row.rarity[1])
        out+=DrawBar(DrawRarity(say,i),row.rarity[i],row.pulls,palette[i]);
    out+="</ul></div><div><h3>"+say("SSR 结果","SSR 結果","SSR 内訳")+"</h3><ul>"+
        DrawBar("UP",row.featured[2],ssr,"#168882")+
        DrawBar(say("歪","歪","すり抜け"),row.featured[1],ssr,"#d77848")+
        DrawBar(say("不适用或未知","不適用或未知","対象外・不明"),row.featured[0],ssr,"#8a99b6")+"</ul></div></div>";
    if (ssr) {
        out+="<details><summary>"+say("查看相邻 SSR 间隔","查看相鄰 SSR 間隔","SSR 間の回数分布")+
            "</summary><div class=draw-lists><div><ul>";
        for (int i=1;i<=10;++i) {
            if (i==6) out+="</ul></div><div><ul>";
            out+=DrawBar(i==10 ? "91+"s : to_string(i*10-9)+"–"+to_string(i*10),row.intervals[i],known);
        }
        out+="</ul></div></div><p class=note>"+say("间隔未知，未计入分布","間隔未知，未計入分布","間隔不明のため分布対象外")+
            " "+Format(row.intervals[0])+"</p></details>";
    }
    return out+"</section>";
}

string DrawItems(const Stats& s) {
    const auto& f=s.filter;
    const Words say{f};
    const auto& d=s.draws;
    string out="<section id=items class=\"panel draw-items\">"+PanelTitle(
        f.source==13 ? say("灵子分布","靈子分佈","アニマ分布") : say("角色与灵子","角色與靈子","キャラ・アニマ"),
        say("点名称查看每小时和每日分布","點名稱查看每小時和每日分佈","名前から時間帯別・日別の内訳へ"));
    for (const auto& group:d.categories) {
        if (f.category && f.category!=group.category) continue;
        auto next=f;
        next.category=group.category;
        next.page=1;
        next.item=0;
        out+="<h3><a href=\""+Url(next,"draws")+"\">"+DrawName(say,group.category,0)+" ›</a><small>"+
            Format(group.pulls)+" / "+Format(group.denominator)+" · "+Ratio(group.pulls,group.denominator)+"</small></h3>";
        for (int rarity:{4,3,2,1,0}) {
            if (!group.rarity[rarity]) continue;
            out+="<details"+(rarity>=3 ? " open"s : ""s)+"><summary>"+DrawRarity(say,rarity)+" · "+
                Format(group.rarity[rarity])+" / "+Format(group.denominator)+" · "+
                Ratio(group.rarity[rarity],group.denominator)+"</summary><div class=draw-atlas>";
            for (const auto& row:d.items) {
                const auto n=row.rarity[rarity];
                if (row.category!=group.category || !n) continue;
                next.item=row.item;
                out+="<a href=\""+Url(next,"draws")+"\""+(next.item==f.item?" aria-current=true"s:""s)+">"+
                    DrawThumb(say,row.category,row.item)+"<span><strong>"+DrawName(say,row.category,row.item)+
                    "</strong><small>"+Format(n)+" / "+Format(row.denominator)+"</small></span><b>"+
                    Ratio(n,row.denominator)+"</b></a>";
            }
            out+="</div></details>";
        }
    }
    if (f.source==13) return out+"<p class=note>"+say(
        "按同类记忆的公开拆封总数计算。灵子记录不足 5 份的日期不纳入分子，占比可能偏低。",
        "按同類記憶的公開拆封總數計算。靈子記錄不足 5 份的日期不納入分子，佔比可能偏低。",
        "同じ種類の記憶の公開開封総数が分母です。アニマ別で日報 5 件未満の日は分子から除外されるため、割合が低くなることがあります。")+"</p></section>";
    out+="<p class=note>"+say("只展示同服、同日、同组至少 5 份的记录。分母是所选期间同池总抽数。未公开的小样本不计入物品数，占比可能偏低。",
        "只展示同服、同日、同組至少 5 份的記錄。分母是所選期間同池總抽數。未公開的小樣本不計入物品數，佔比可能偏低。",
        "同じサーバー・日・区分の日報 5 件から表示。分母は同じガチャの期間内総回数です。少数の非公開分を除くため、割合が低くなることがあります。")+
        "</p></section>";
    return out;
}

string DrawTime(const Stats& s) {
    const auto& f=s.filter;
    const Words say{f};
    const auto& d=s.draws;
    string out="<section id=draw-clock class=\"panel draw-clock\">"+PanelTitle(
        f.source==13 ? say("拆封时段","拆封時段","開封の時間帯") : say("抽卡时段","抽卡時段","ガチャの時間帯"),
        say("服务器时间 · 04:00 至次日 04:00","伺服器時間 · 04:00 至次日 04:00","サーバー時刻・04:00 から翌日 04:00"));
    const auto table=[&](const std::vector<DrawGroup>& data) {
        string list="<ol class=draw-history>";
        for (const auto& r:data) {
            string key=ClockHour(r.hour);
            if (r.hour<0) {
                auto next=f;
                next.day=r.day;
                next.period=1;
                next.from.clear();
                key="<a href=\""+Url(next,"draw-clock")+"\">"+Escape(r.day)+" ›</a>";
            }
            list+="<li><strong>"+key+"</strong><span>"+Format(r.pulls)+
                (f.item || (f.category && f.source!=13) ? " / "+Format(r.denominator)+" · "+Ratio(r.pulls,r.denominator) :
                 (f.source==13 ? say(" 次 · 5★ "," 次 · 5★ "," 回・5★ ") : say(" 抽 · SSR "," 抽 · SSR "," 回・SSR "))+Ratio(r.rarity[4],r.pulls))+
                "</span><span>5★ "+Format(r.rarity[4])+" · 4★ "+Format(r.rarity[3])+
                " · 3★ "+Format(r.rarity[2])+"</span><span>"+Format(r.reports)+say(" 份"," 份"," 件")+"</span></li>";
        }
        return list+"</ol>";
    };
    if (!d.hours.empty()) {
        std::array<const DrawGroup*,24> rows{};
        const DrawGroup* peak{};
        for (const auto& r:d.hours) {
            rows.at(r.hour)=&r;
            if (!peak || peak->pulls<r.pulls) peak=&r;
        }
        out+="<article class=hour-plot><div class=hour-key><strong>"+
            (f.source==13 ? say("拆封记录","拆封記錄","開封記録") : say("按所选抽数","按所選抽數","選択した報酬の回数"))+"</strong><b>"+
            say("最高","最高","最多")+" "+ClockHour(peak->hour)+" · "+Format(peak->pulls)+
            "</b></div><div class=hour-chart>";
        for (int i=0;i<24;++i) {
            const int hour=(4+i)%24;
            const auto* row=rows[hour];
            const string label=ClockHour(hour);
            out+="<span";
            if (row) out+=" title=\""+label+" · "+Format(row->pulls)+" / "+Format(row->denominator)+"\"";
            out+="><i>";
            if (row) out+="<b style=\"height:"+Width(row->pulls,peak->pulls)+"\""+
                (row->pulls==peak->pulls ? " class=top-hour"s : ""s)+"></b>";
            out+="</i><small>"+label.substr(0,2)+"</small></span>";
        }
        out+="</div><details><summary>"+(f.source==13 ? say("每小时拆封次数与星级","每小時拆封次數與星級","時間帯別の開封数・レア度") : f.category ?
            say("每小时抽数 / 同池总抽数","每小時抽數 / 同池總抽數","時間別の回数 / 総回数"):
            say("每小时抽数与稀有度","每小時抽數與稀有度","時間別の回数とレア度"))+
            "</summary>"+table(d.hours)+"</details></article>";
    }
    out+="<p class=note>"+(f.source==13 ? say("空白时段缺记录或样本不足。拆封高峰不代表高星概率更高。",
        "空白時段缺記錄或樣本不足。拆封高峰不代表高星機率更高。","空欄は未記録またはサンプル不足です。開封回数の多さは高レアの出やすさを意味しません。") :
        say("空白时段缺记录或未达门槛。高峰反映玩家抽卡时间，不能据此断言哪个时段更容易出货。",
        "空白時段缺記錄或未達門檻。高峰反映玩家抽卡時間，不能據此斷言哪個時段更容易出貨。",
        "空欄は記録なし、または公開基準未満。回数のピークは当たりやすさを意味しません。"))+"</p></section>";
    out+="<section id=draw-days class=\"panel draw-clock\">"+PanelTitle(
        say("每日变化","每日變化","日ごとの変化"),say("点日期查看当天时段","點日期查看當天時段","日付からその日の時間帯へ"))+
        "<div class=draw-scroll tabindex=0>"+table(d.days)+"</div></section>";
    return out;
}

string SharingNote(const Filter& f) {
    const Words say{f};
    return "<details><summary>"+say("重装后会重复统计吗？","重新安裝後會重複統計嗎？","再インストールすると重複しますか？")+
        "</summary><p>"+say(
        "从蓝源日报 1.4.4 起，插件按服区、角色、游戏日和类别在本机生成去重码。换天换码，不上传角色号。重试不会多算，重装后不完整的奇波或拆封记录无法覆盖先前的记录。旧版随机编号无法追溯匹配。可在「社区分享」关闭上传。",
        "從藍源日報 1.4.4 起，外掛依伺服器、角色、遊戲日及類別在本機產生去重碼。每日換碼，不上傳角色編號。重試不會多算，重新安裝後不完整的奇波或拆封紀錄無法覆蓋先前的紀錄。舊版隨機編號無法追溯比對。可在「社群分享」關閉上傳。",
        "1.4.4 以降はサーバー・キャラ・ゲーム日・分類ごとに端末で重複防止コードを作成します。コードは日替わりで、キャラ番号は送信しません。再送は重複せず、再インストール後の不完全なキボ・開封記録で元の記録を上書きしません。旧版の乱数 ID は照合できません。共有は設定で停止できます。")+
        "</p></details>";
}

string DrawPage(const Stats& s) {
    const auto& f=s.filter;
    const Words say{f};
    const bool memory=f.source==13;
    string out=memory ? MemoryStudy(s) : DrawSelection(s)+DrawOverview(s);
    if (s.draws.total.pulls) out+=RewardFrequency(s)+DrawItems(s)+DrawTime(s);
    out+="<section id=about class=\"panel about\"><h2>"+say("统计说明","統計說明","集計方法")+"</h2><p>";
    if (memory) {
        out+=say("按本服 04:00 换日。只计确认拆封后获得的灵子，制作或持有未开封的记忆不计。每服每日各组满 5 份日报才公开。候选灵子数量不能推断获得概率。",
            "按本服 04:00 換日。只計確認拆封後獲得的靈子，製作或持有未開封的記憶不計。每服每日各組滿 5 份日報才公開。候選靈子數量不能推斷獲得機率。",
            "サーバーの 04:00 に日付を切り替えます。開封結果のアニマのみを集計し、未開封の記憶の製作・所持は除外します。同日・同一サーバー・同一グループの日報 5 件から公開します。候補数だけでは排出率は分かりません。");
    } else out+=say("按游戏服务器 04:00 换日。活动日期按已核实的本服公告。每个卡池按编号区分，未知名称仍保留编号。实际抽取的记录才计入抽数，附赠物品不计入。",
        "按遊戲伺服器 04:00 換日。活動日期按已核實的本服公告。每個卡池按編號區分，未知名稱仍保留編號。實際抽取的記錄才計入抽數，附贈物品不計入。",
        "サーバーの 04:00 に日付を切り替えます。確認済みの開催日だけ表示。ガチャは ID ごとに集計し、おまけは除外します。")+
        "</p><p>"+say("UP 与歪只看能核实的 SSR。间隔包含本次 SSR，首次记录、前序缺失或无法配对时不推算。只统计参与分享的日报，结果不代表官方概率。",
        "UP 與歪只看能核實的 SSR。間隔包含本次 SSR，首次記錄、前序缺失或無法配對時不推算。只統計參與分享的日報，結果不代表官方機率。",
        "ピックアップ判定は確認済みの SSR のみ。間隔は今回の SSR を含み、前回が不明の場合は推定しません。参加者の集計であり公式確率とは異なります。");
    out+="</p>"+SharingNote(f)+"<p>"+say("可在蓝源日报中关闭自动分享。头像来自公开攻略站，加载时浏览器会连接图源。",
                       "可在藍源日報中關閉自動分享。頭像來自公開攻略站，載入時瀏覽器會連線至圖源。",
                       "藍源日報で自動共有を停止できます。アイコンを読み込む際、攻略サイトに接続します。")+
        "</p></section></main><footer><div class=wrap><span>"+say("蓝源日报 · 非官方","藍源日報 · 非官方","藍源日報・非公式")+
        "</span><a href=\""+Url(f,{},true)+"\">"+say("查看汇总数据","查看匯總數據","集計データ")+
        "</a><a href=#top>"+say("回到顶部","回到頂部","先頭へ")+" ↑</a></div></footer></body></html>";
    return out;
}

string Notes(const Filter& f) {
    if (f.language == "zh-TW" || f.language == "ja-JP") {
        const Words say{f};
        const auto section = [](string heading, string body) { return "<h3>"+heading+"</h3><p>"+body+"</p>"; };
        string text = "<section id=about class=\"panel about\"><h2>"+say("统计说明","統計說明","集計方法")+"</h2>";
        text += section(say("结算","結算與補傳","集計日と再送"),
            say("", "依伺服器時間 04:00 換日。當天提早分享後仍會繼續統計，結算後公開最新版。補傳按原遊戲日入帳。7 天或 30 天按連續日期累計，同一人可貢獻多天。",
            "サーバー時刻 04:00 に切り替わります。当日分を送信後も記録は続き、日付変更後に最新版を集計します。遅れた報告は元のゲーム日に計上します。7 日・30 日は連続する日付で、同じ人が複数日分を提供できます。"));
        text += section(say("野外","遇見、捕捉和目擊死亡","遭遇・捕獲・死亡の目撃"),
            say("", "同一輪地圖標記只計一次，後續確認物種不重複計數。沒抓到也算遇見，消失、走遠和放生不算死亡。新版只納入已確認的捕捉，舊版可能包含推定紀錄。三者並未逐隻配對，不能相加或換算成捕捉率。",
            "同じ出現のマーカーは一度だけ数え、後で種類が判明しても加算しません。捕まえなくても遭遇です。消失・距離・放流では死亡と判定しません。新版の捕獲は確認済みのみで、旧版には推定を含みます。個体別の対応がないため、合計や捕獲率には使えません。"));
        text += section(say("孵化","孵蛋、資質和彩色詞條","孵化・資質・虹色特性"),
            say("", "各蛋種只計能配對原蛋的孵化，推定和蛋種未明的紀錄另列。蛋的詞綴和閃光的彩色詞條分開。野外占比只比較五類特殊奇波，普通捕捉另看資質。彩色詞條只以讀到對應資料的樣本計算，未讀不當作沒有。",
            "卵別の集計には元の卵と対応する孵化だけを使い、推定と卵不明は別に表示します。卵の効果と虹色特性は別です。野外の比率は特殊 5 分類で計算し、通常捕獲の資質とは分けます。虹色特性は判明した分のみを対象とし、未取得は特性なしとみなしません。"));
        text += section(say("样本","樣本數與分母","標本数と分母"),
            say("", "每個伺服器每日同組滿 5 份日報才公開。每份平均為總數除以日報份數，逐日表換算為每百份。各物種只計達標日期，分母為當日所有日報，不能跨組直接相加。觀察時間、捕捉偏好和保底可能影響分布，結果不代表官方機率。",
            "同じサーバー・日・区分で 5 件以上の場合のみ公開します。平均は総数を日報数で割り、日別表は 100 件当たりで表示します。種類別には公開条件を満たす日の全日報だけを分母にするため、別の区分とは合算できません。観測時間や捕獲の偏り、確定枠の影響があり、公式確率ではありません。"));
        return text+SharingNote(f)+"<p>"+say("", "圖片來自公開攻略站，瀏覽器會連線至圖源。","画像は公開攻略サイトからブラウザーが読み込みます。")+
            "</p></section></main><footer><div class=wrap><span>"+say("","玩家社群統計 · 非官方","コミュニティ集計 · 非公式")+
            "</span><a href=\""+Url(f,{},true)+"\">"+say("","查看彙總資料","集計データ")+"</a><a href=#top>"+say("","回到頂部","先頭へ")+" ↑</a></div></footer></body></html>";
    }
    string out = R"html(<section id=about class="panel about"><h2>怎么看这些数字</h2>
<h3>哪一天算昨天？</h3><p>按游戏服区的 04:00 切日。例如 26 日包含 26 日 04:00 到 27 日 04:00 前。每份日报只含一个档案一个游戏日的汇总。当天上传后仍可继续统计。换日后公开最新稿，之后补传的修订会替换同一份日报。重新开启或恢复联网会补交本机保留的未上传日报，因此历史数字可能增加。相同日报重试不重复计。7 天和 30 天按连续日期累计，同一玩家可以贡献多天。</p>
<h3>为什么遇见、捕捉和目击死亡不能相加？</h3><p>同一只可以先被看见，再被抓到。遇见来自客户端已同步的地图和野外现场，同一轮重复遇见只记一次，当天能核实的新刷新另计。没抓也算。只认出类型的标记先计入遇见总数和对应类型，认出物种后再归入图鉴，不多算一只。击败需要目击死亡，消失、走远、放生都不算。</p>
<p>新增按入仓单独计数，建立基线前已有的奇波不算。放生和消耗不回减。新版捕捉只统计有成功回执的记录，历史版本可能包含推定记录，可以在细分来源分别看。遇见、捕捉和击败没有逐只配对，不能换算成捕捉成功率。</p>
<h3>孵蛋分哪几组？</h3><p>只有孵化回执和原蛋能对上，才参与各蛋种的统计。原蛋没有认出的、缺回执只能推定的分别查看。原蛋词缀表示孵化前的条件，和孵出来的闪光彩色因子分开。未读到词缀不算无词缀。游戏写明的物种保底不代表保底闪光。</p>
<h3>比例的分母是什么？</h3><p>野外类型占比只在五类特殊奇波里计算。全部死亡按普通和特殊分列。普通捕捉单独看资质、皇冠和六维。孵蛋的分母包含本组选中的普通和特殊，每只只归入一类。闪光、异色闪光、星彩闪光相加是带闪光总数。彩色词条比例分别按带彩色因子、读到因子的只数计算，未读不当作没有。</p>
<p>总只数除以公开日报份数就是平均每份的只数。逐日表换算成每百份。居中的日报按从少到多排列，偶数份取中间靠前的一份。0 只仅表示该日报没有匹配记录。单日同组至少需 5 份日报才公开。物种只按达到门槛的日期计算，分母是这些日期的全部日报。不同组的日期可能不同，不要直接比较跨期覆盖率或相加小计。</p>
<h3>能推断全服概率吗？</h3><p>这里能比较不同天、物种、蛋种和特殊类型的观测分布。未同步或来不及读取的刷新可能遗漏，多位玩家也可能看见同一只。游玩时长、捕捉选择、蛋的词缀和保底进度都会影响结果。样本再多也不能直接当作全服概率。</p>
)html" + SharingNote(f) + R"html(<details><summary>如何停止上传？</summary><p>在蓝源日报的社区统计中关闭自动分享。已接入站点的版本默认开启。新版按服区、角色、游戏日和类别在本机生成当日去重码，随每日分组统计上传，换天换码。不上传账号、昵称、坐标或个体编号。停止后，已计入的汇总会保留。</p></details>
<details><summary>图鉴和图片来自哪里？</summary><p>游戏数据以本地已核对的版本为准。图鉴与图片参考
<a href="https://wiki.biligame.com/ap/%E5%A5%87%E6%B3%A2%E4%B8%80%E8%A7%88" rel=noreferrer>中文 BWIKI</a>、
<a href="https://promilia.ennead.cc/ja/kibo" rel=noreferrer>日服奇波图鉴</a>和
<a href="https://azurpromiliawiki.net/ja/kibo/" rel=noreferrer>日服攻略 Wiki</a>。
浏览器会向图源请求可见图片，社区统计接口只提供数据。新物种未匹配名称时保留编号，图鉴不会改变游戏内的统计。</p></details>
</section></main><footer><div class=wrap><span>蓝色星原：旅谣 · 玩家社区统计 · 非官方</span>
<span>游戏素材归原权利方所有</span><a href=")html" +
           Url(f, {}, true) + "\">查看本页汇总数据</a><a href=\"#top\">回到顶部 ↑</a></div></footer></body></html>";
    return out;
}

} // namespace

std::string RenderPage(const Stats& stats) {
    auto page = Opening(stats);
    if (IsRewardSource(stats.filter.source)) return page+DrawPage(stats);
    const auto& f = stats.filter;
    const bool hatch = IsHatchSource(f.source);
    if (f.source == -5) page += EggFilters(stats);
    if (!Ordinary(f)) {
        if (hatch) {
            page += HatchOverview(stats);
        } else {
            page += Overview(stats);
            page += Brief(stats);
            page += FieldStudy(stats);
        }
        page += ClockStudy(stats);
        page += OutcomeStudy(stats);
        page += Types(stats);
        page += KiboFrequency(stats);
        if (f.source == -5) page += AffixRows(stats);
        if (!hatch) page += Traits(stats);
    }
    page += GradeCard(stats);
    if (hatch) page += Traits(stats);
    if (!Ordinary(f)) page += Trend(stats);
    if (f.source == -5) page += EggList(stats);
    page += SpeciesList(stats);
    page += Notes(f);
    return page;
}

} // namespace kibo
