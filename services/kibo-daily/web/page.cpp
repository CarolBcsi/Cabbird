#include "../stats.hpp"
#include "catalog.hpp"
#include "atlas_text.hpp"
#include "atlas_effect.hpp"
#include "talents.hpp"
#include "features.hpp"
#include "draw_catalog.hpp"
#include "eggs.hpp"
#include "styles.hpp"
#include "directory.hpp"
#include "atlas_joint.hpp"
#include "atlas_sources_match.hpp"
#include "atlas_fit.hpp"
#include "atlas_explore_path.hpp"
#include "atlas_walk.hpp"
#include "atlas_client.hpp"
#include "atlas_island.hpp"
#include "atlas_measurement.hpp"
#include "symbols.hpp"
#include "figures.hpp"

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

using web::Glyph;
using web::Icon;
using std::string;
using std::string_view;
using std::to_string;
using Number = std::int64_t;
using namespace std::string_literals;

constexpr std::array kinds{"普通", "异色", "闪光", "异色闪光", "星彩", "星彩闪光"};
constexpr std::array colors{"#8191a7", "#248578", "#d39b44", "#886dad", "#426cb0", "#bc6077"};
constexpr std::array grades{"F", "E", "D", "C", "B", "A", "S", "SS", "SSS"};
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
    string u = json ? "/v2/stats?" : string(TopicPath(f.source))+"?";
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
        if (!f.theme.empty()) u += "&amp;theme="+Encode(f.theme);
        if (f.language != "zh-CN") u += "&amp;lang=" + Encode(f.language);
        if (f.source == -5 && !f.eggQuery.empty()) u += "&amp;e=" + Encode(f.eggQuery);
        if (f.aptitude && HasKindPanels(f))
            u += "&amp;apt=" + to_string(f.aptitude);
        if (f.rank != -1) u += "&amp;rank=" + to_string(f.rank);
        if (!f.q.empty()) u += "&amp;q=" + Encode(f.q);
        if (f.page > 1) u += "&amp;page=" + to_string(f.page);
        if (f.workJob && section.starts_with("work-"))
            u += "&amp;workJob="+to_string(f.workJob)+"&amp;workPage="+to_string(f.workPage);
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
           (f.language == "zh-CN" ? ""s : Hidden("lang", f.language)) +
           (f.theme.empty() ? ""s : Hidden("theme", f.theme));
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

bool CatchSource(const Filter& f);

struct Words {
    const Filter& f;
    string operator()(string_view cn,string_view tw,string_view ja) const {
        return string(f.language=="ja-JP" ? ja : f.language=="zh-TW" ? tw : cn);
    }
    string Source(int source) const {
        switch (source) {
            case 3: return (*this)("全部遇见","全部遇見","全遭遇");
            case 8: return (*this)("首轮发现","首批遇見","初回発見");
            case 11: return (*this)("批次不明","批次不明","出現回不明");
            case 9: return (*this)("新增","新增","新発見");
            case 5: case -2: return (*this)("抓到 · 游戏已确认","確認捕捉","捕獲確定");
            default: return (*this)("确认孵化","確認孵化","孵化確定");
        }
    }
    string World(int world) const {
        switch (world) {
            case -1: return (*this)("全部地图","全部地圖","全マップ");
            case 100: return (*this)("新芽山谷","新芽山谷","新芽の谷");
            case 101: return (*this)("弗利斯城邦","弗利斯城邦","フリス都市国家");
            case 200: return (*this)("夏露露村","夏露露村","シャルル村");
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
    string Kind(std::size_t k) const {
        constexpr std::array ja{"通常","色違い","閃光","色違い閃光","星彩","星彩閃光"};
        constexpr std::array tw{"普通","異色","閃光","異色閃光","星彩","星彩閃光"};
        return (*this)(kinds[k],tw[k],ja[k]);
    }
};


string_view LiveTitle(const Filter& f, web::Subject what, int id) {
    if (!f.directory) return {};
    return f.directory->Title(what,id,f.language=="ja-JP");
}

bool LiveMatch(const Filter& f,web::Subject what,int id,string_view q) {
    return f.directory && (f.directory->Title(what,id,false).find(q)!=string_view::npos ||
        f.directory->Title(what,id,true).find(q)!=string_view::npos);
}

string Name(const Filter& f, int id) {
    const auto* row=Find(id);
    if (f.language=="zh-TW" && row && !row->tw.empty()) return Escape(row->tw);
    const auto live=LiveTitle(f,web::Subject::Kibo,id);
    if (!live.empty()) return Escape(live);
    if (row && f.language=="ja-JP" && !row->ja.empty()) return Escape(row->ja);
    const auto* extra=f.directory ? f.directory->Lookup(id) : nullptr;
    if (extra && f.language=="ja-JP" && !extra->ja.empty()) return Escape(extra->ja);
    if (extra && !extra->zh.empty()) return Escape(extra->zh);
    if (row) return Escape(row->zh);
    if (extra && !extra->ja.empty()) return Escape(extra->ja);
    return Words{f}("奇波","奇波","キボ")+" #"+to_string(id);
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
    constexpr std::array ja{"無","火","風","地","木","氷","水","雷","光","闇"};
    constexpr std::array tw{"無","火","風","地","木","冰","水","雷","光","暗"};
    const auto name = Words{f}(catalog::elements[index],tw[index],ja[index]);
    if (!f.hasArt && f.directory) {
        constexpr std::array ids{"wu","fire","wind","earth","wood","ice","water","thunder","light","dark"};
        return "<img class=element width=18 height=18 alt=\""+name+"\" title=\""+name+"\" src=\""+
            string(web::guideHost)+"/images/ui/icon/petelem/tex_icon_petelem_"+ids.at(index)+".webp\" loading=lazy> ";
    }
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

std::chrono::sys_days ParseDate(const string& day) {
    using namespace std::chrono;
    // Filter dates are validated by the request parser or supplied by PostgreSQL.
    return sys_days{year{std::stoi(day.substr(0, 4))} /
                    unsigned(std::stoi(day.substr(5, 2))) / unsigned(std::stoi(day.substr(8, 2)))};
}

std::chrono::sys_days EndDay(const Filter& f) { return ParseDate(f.day); }

string Range(const Filter& f) {
    if (f.day.empty()) return Words{f}("等待首批日报","等待首批日報","公開日報なし");
    if (!f.from.empty()) return f.from+" – "+f.day;
    if (!f.period) return (f.language=="ja-JP" ? f.day+" まで" : "截至 " + f.day);
    if (f.period == 1) return f.day;
    return Day(EndDay(f) - std::chrono::days{f.period - 1}) + (f.language=="ja-JP" ? " ～ " : " 至 ") + f.day;
}

string Option(string_view value, string_view label, bool selected) {
    return "<option value=\"" + Escape(value) + "\"" + (selected ? " selected" : "") +
           ">" + Escape(label) + "</option>";
}

string Choice(const Filter& next, string_view label, bool current, string_view section = "view") {
    return "<a href=\"" + Url(next, section) + "\"" + (current ? " aria-current=true" : "") +
           ">" + Escape(label) + "</a>";
}

string EggTitle(const Filter& f,int id) {
    const Words say{f};
    if (!id) return say("所有蛋种","所有蛋種","すべての卵");
    const auto* egg=catalog::FindEgg(id);
    if (egg && f.language=="zh-TW") return string(egg->tw);
    const auto title=LiveTitle(f, web::Subject::Egg,id);
    if (!title.empty()) return string(title);
    if (egg) return say(egg->name,egg->tw,egg->ja);
    return say("蛋种","蛋種","卵")+" #"+to_string(id);
}

string EggName(const Filter& f, int id) { return Escape(EggTitle(f,id)); }

string AffixName(const Filter& f, int mask) {
    const Words say{f};
    if (mask == -2) return say("所有词缀","所有詞綴","すべての特性");
    if (mask < 0) return say("词缀未读","詞綴未讀","特性未取得");
    if (!mask) return say("无词缀","無詞綴","特性なし");
    constexpr std::array tw{"高資質機率提高","必出高資質","異色機率提高","必出異色",
        "閃光機率提高","必出閃光","星彩機率提高","必出星彩","稀有異色機率提高",
        "必出稀有異色","稀有星彩機率提高","必出稀有星彩"};
    constexpr std::array ja{"高素質の確率上昇","高素質確定","色違いの確率上昇","色違い確定",
        "閃光の確率上昇","閃光確定","星彩の確率上昇","星彩確定","レア色違いの確率上昇",
        "レア色違い確定","レア星彩の確率上昇","レア星彩確定"};
    static_assert(ja.size()==catalog::affixes.size() && tw.size()==ja.size());
    string result;
    for (std::size_t i = 0; i < catalog::affixes.size(); ++i) {
        if (!(mask & (1 << i))) continue;
        if (!result.empty()) result += " ＋ ";
        result += say(catalog::affixes[i],tw[i],ja[i]);
    }
    return result;
}


// Labels use server wall hours. The caller chooses the topic’s day boundary.
string ClockHour(int hour) {
    return (hour<10 ? "0"s : ""s)+to_string(hour)+":00";
}

string SourceName(const Filter& f) {
    const Words say{f};
    switch (f.source) {
        case 13: return say("记忆拆封","記憶拆封","記憶の開封");
        case 12: return say("抽卡统计","抽卡統計","ガチャ統計");
        case -7: return say("推定孵化","推定孵化","孵化推定");
        case -6: return say("已孵出 · 蛋种未确认","已孵出 · 蛋種未確認","孵化済み・卵不明");
        case -5: return say("已配对原蛋","已配對原蛋","卵の種類判明");
        case -4: return say("普通奇波资质","普通資質","通常の資質");
        case -3: return say("孵化合计","孵化合計","孵化合計");
        case -2: return say("捕捉记录","捕捉紀錄","捕獲記録");
        case -1: return say("获得特殊奇波合计","获得特殊奇波合计","特殊の新規入手");
        case 0: return say("入仓方式不明","來源待核實","入手経路未確認");
        case 1: return say("抓到 · 根据入仓判断","抓到 · 根据入仓判断","捕獲推定");
        case 2: return say("推定孵化","推定孵化","孵化推定");
        case 3: return say("野外发现","野外發現","フィールドで発見");
        case 4: return say("其他已知获得","其他已知獲得","その他の入手");
        case 7: return say("击败特殊奇波","击败特殊奇波","特殊の死亡");
        case 10: return say("击败总数","擊敗總數","討伐合計");
        default: return say.Source(f.source);
    }
}

string Scope(const Filter& f) {
    if (IsRewardSource(f.source)) return SourceName(f);
    auto label = f.egg ? EggName(f, f.egg) + " #" + to_string(f.egg) : SourceName(f);
    if (f.affix != -2) label += " · " + AffixName(f, f.affix);
    return label + " · " + (f.species ? Name(f, f.species) : Words{f}("全部物种","全部物種","全種"));
}

string Realm(const Filter& f) {
    const Words say{f};
    return f.region=="jp" ? say("日服","日服","日本") : f.region=="cn" ?
        say("国服","國服","中国") : say("国际服","國際服","グローバル");
}

string SiteName(const Words& say) {
    return say("蓝源日报","藍源日報","藍源日報");
}

string GameName(const Words& say) {
    return say("蓝色星原：旅谣","藍色星原：旅謠","アズールプロミリア");
}

string FrontUrl(const Filter& f) {
    string url = "/?region=" + Encode(f.region) + "&amp;period=" + to_string(f.period ? f.period : 7);
    if (!f.theme.empty()) url += "&amp;theme="+Encode(f.theme);
    if (f.language != "zh-CN") url += "&amp;lang=" + Encode(f.language);
    if (f.demo) url += "&amp;demo=1";
    return url;
}

Filter TopicFilter(const Filter& current, int source) {
    Filter next;
    next.region = current.region;
    next.language = current.language;
    next.theme = current.theme;
    next.period = current.period;
    next.explicitDay=current.explicitDay;
    if (current.explicitDay || current.demo || (!current.notices &&
        IsRewardSource(current.source)==IsRewardSource(source))) next.day = current.day;
    next.demo = current.demo;
    next.source = source;
    return next;
}

string TopicTitle(const Words& say, int source) {
    if (IsHatchSource(source)) return say("奇波孵化","奇波孵化","キボの孵化");
    if (source == 12) return say("抽卡统计","抽卡統計","ガチャ集計");
    if (source == 13) return say("记忆拆封","記憶拆封","記憶の開封");
    return say("野外奇波","野外奇波","野外のキボ");
}

string TopicCaption(const Words& say, int source) {
    if (IsHatchSource(source)) return say("按蛋种查孵化结果、资质和闪光词条",
        "按蛋種查孵化結果、資質和閃光詞條","卵ごとのキボ・資質・閃光の因子を比較");
    if (source == 12) return say("比较卡池、SSR 间隔和出货时段",
        "比較卡池、SSR 間隔和抽卡時段","ガチャ別の排出結果・SSR の間隔・時間帯");
    if (source == 13) return say("查看不同记忆开出的灵子和星级",
        "查看不同記憶開出的靈子和星級","記憶ごとのアニマとレア度の内訳");
    return say("查看特殊奇波的遇见、捕捉和新增记录",
        "查看特殊奇波的遇見、捕捉和新增紀錄","特殊キボの遭遇・捕獲・新発見を確認");
}

string AtlasUrl(const Filter& f, string_view book = "kibo", int id = 0, bool keep = false) {
    auto url = "/atlas?region=" + Encode(f.region) + "&amp;book=" + Encode(book);
    if (id > 0) url += "&amp;entry=" + to_string(id);
    if (f.period!=7) url+="&amp;period="+to_string(f.period);
    if (!f.day.empty()) url+="&amp;day="+Encode(f.day);
    if (f.demo) url+="&amp;demo=1";
    if (keep && book=="map" && f.book==book) {
        auto& s=f.survey;
        if (!s.base.empty()) url+="&amp;base="+Encode(s.base);
        if (!s.course.empty()) url+="&amp;course="+Encode(s.course);
        if (!s.layer.empty()) url+="&amp;layer="+Encode(s.layer);
        if (!s.kind.empty()) url+="&amp;marker="+Encode(s.kind);
        if (!s.when.empty()) url+="&amp;when="+Encode(s.when);
        if (!s.tile.empty()) url+="&amp;tile="+Encode(s.tile);
        if (s.plane) url+="&amp;plane="+to_string(s.plane);
        if (s.area) url+="&amp;area="+to_string(s.area);
        if (s.route) url+="&amp;route=1";
        if (s.route && s.start) url+="&amp;start="+to_string(s.start);
    }
    if (keep && book==f.book && book=="tools" && !f.plan.mode.empty()) {
        url+="&amp;calc="+Encode(f.plan.mode);
        const auto inputs=web::planner::Fields(f.plan.mode);
        if (f.plan.calculated) for (std::size_t i=0;i<inputs.size();++i) {
            if (f.plan.privateStock && i!=17) continue;
            if (i && (f.plan.mode=="particles" || f.plan.mode=="weave" || f.plan.mode=="heal" || f.plan.mode=="runs" || f.plan.mode=="start" || f.plan.mode=="verify" || f.plan.mode=="delivery" || f.plan.mode=="roster" || f.plan.mode=="tiers" || f.plan.mode=="rating" || f.plan.mode=="island" || f.plan.mode=="device" || f.plan.mode=="regions" || f.plan.mode=="eggrun" || f.plan.mode=="fit" || f.plan.mode=="names" || f.plan.mode=="soul" || f.plan.mode=="arena" || f.plan.mode=="observe" || f.plan.mode=="drawlog" || f.plan.mode=="strike" || f.plan.mode=="squad" || f.plan.mode=="duel" || f.plan.mode=="mount" || f.plan.mode=="sell" || f.plan.mode=="make" || f.plan.mode=="tech" ||
                      f.plan.mode=="catch" || f.plan.mode=="rates" || f.plan.mode=="grow" || f.plan.mode=="breed" ||
                      f.plan.mode=="elements" || f.plan.mode=="shops" || f.plan.mode=="routine" || f.plan.mode=="staff" || f.plan.mode=="iv") &&
                inputs[i].initial==f.plan.values[i]) continue;
            url+="&amp;"s+inputs[i].key+"="+web::planner::Display(inputs[i],f.plan.values[i]);
        }
        if (f.plan.mode=="strike" && f.plan.values[web::encounter::Mode]==2 &&
            !f.plan.sequence.empty() && web::encounter::rotation::Valid(f.plan.sequence))
            url+="&amp;seq="+f.plan.sequence;
        if (f.plan.mode=="tiers" && !f.plan.board.empty()) url+="&amp;board="+Encode(f.plan.board);
        if (f.plan.mode=="fit") for (auto [id,count]:f.plan.stock)
            url+="&amp;omit"+to_string(id)+"=1";
        if (f.plan.mode=="strike") for (auto [id,count]:f.plan.stock)
            url+="&amp;fx"+to_string(id)+"="+to_string(count);
        if (!f.plan.privateStock && (f.plan.mode=="hatch" || f.plan.mode=="sell" || f.plan.mode=="train" || f.plan.mode=="make" || f.plan.mode=="tech")) for (auto [id,count]:f.plan.stock)
            url+="&amp;bag"+to_string(id)+"="+to_string(count);
        if (!f.plan.privateStock && f.plan.mode=="sell") for (auto [id,count]:f.plan.prices)
            url+="&amp;ask"+to_string(id)+"="+to_string(count);
    }
    if (keep && book==f.book && book=="sources") {
        if (!f.site.empty()) url+="&amp;site="+Encode(f.site);
        if (!f.topic.empty()) url+="&amp;topic="+Encode(f.topic);
        if (!f.original.empty()) url+="&amp;original="+Encode(f.original);
    }
    if (book=="achieve" && id && id==f.entry && f.badgeProgress>=0)
        url+="&amp;done="+to_string(f.badgeProgress)+"&amp;pace="+to_string(f.badgePace);
    if (book=="achieve" && f.achievementPoints>=0) url+="&amp;points="+to_string(f.achievementPoints);
    if (book=="egg" && id>0 && id==f.egg && f.source==-5) {
        url+="&amp;source=-5&amp;egg="+to_string(id);
        if (f.species) url+="&amp;species="+to_string(f.species);
        if (f.affix!=-2) url+="&amp;affix="+to_string(f.affix);
    }
    if (!f.edition.empty()) url += "&amp;edition=" + Encode(f.edition);
    else if (f.book.empty()) url += "&amp;edition=" + Encode(f.language);
    if (f.language!="zh-CN" || f.edition=="ja-JP" || f.edition=="zh-TW")
        url+="&amp;lang="+Encode(f.language);
    if (!f.theme.empty()) url += "&amp;theme=" + Encode(f.theme);
    auto cn=!f.edition.empty()?f.edition.starts_with("zh-"):f.region=="cn";
    bool useDex=cn && f.dexGuides && (book=="team" || book=="build" || book=="home");
    if (useDex) url+="&amp;via=dex";
    bool localMode=(book=="team" && f.collection=="partner" && cn && !useDex) ||
        (book=="home" && (f.collection=="job" || f.collection=="priority") && (!cn || useDex));
    if (keep && book==f.book && !f.collection.empty() && !localMode) url += "&amp;list=" + Encode(f.collection);
    if (keep && book==f.book && !id && !f.reference.empty()) url += "&amp;ref=" + Encode(f.reference);
    if (keep && book==f.book && book=="study" && !f.reference.empty() && f.studyFrom && f.studyTo)
        url+="&amp;lv="+to_string(f.studyFrom)+"&amp;target="+to_string(f.studyTo)+"&amp;earned="+to_string(f.studyEarned);
    if (keep && book==f.book && f.atlasPick && (id || !f.reference.empty()))
        url+="&amp;pick="+string(f.atlasPick<0?"a":book=="life" && f.allLifeSections?"l":"")+to_string(std::abs(f.atlasPick));
    if (keep && book=="sources" && !f.reference.empty() && !f.within.empty())
        url += "&amp;within="+Encode(f.within);
    if (keep && !f.q.empty()) url += "&amp;q=" + Encode(f.q);
    if (keep && f.page > 1) url += "&amp;page=" + to_string(f.page);
    if (keep && book==f.book && book=="tools" && f.plan.mode=="shops") return url+"#shops";
    if (keep && book==f.book && book=="tools" && f.plan.mode=="sell") return url+(f.plan.values[17]>=2?"#joint":f.plan.values[17]==1?"#board":"#quotes");
    return url + (id || (keep && !f.reference.empty()) ? "#entries" : "#view");
}

string PanelTitle(string_view title,string_view caption);
string GuideToolUrl(const Filter& f,string_view calc);
#include "labor.inc"

string AtlasTitle(const Words& say) {
    return say("攻略图鉴","攻略圖鑑","攻略図鑑");
}

string AchievementUrl(const Filter& f,bool ledger,string queryText={},int id=0) {
    auto dest=f;
    if (dest.book.empty() && dest.edition.empty()) dest.edition=dest.language;
    dest.book="achieve";dest.entry=0;dest.page=1;dest.reference.clear();dest.atlasPick=0;
    dest.collection=ledger?"journal":"";dest.q=std::move(queryText);
    auto href=AtlasUrl(dest,"achieve",0,true);
    href.replace(href.rfind('#'),string::npos,id?"#honor-"+to_string(id):ledger?"#journal":"#entries");
    return href;
}

string GuideToolUrl(const Filter& f,string_view calc) {
    auto dest=f;
    if (dest.book.empty() && dest.edition.empty()) dest.edition=dest.language;
    dest.book="tools";dest.plan={};dest.plan.mode=calc;
    dest.q.clear();dest.page=1;dest.reference.clear();dest.entry=dest.atlasPick=0;dest.collection.clear();
    auto href=AtlasUrl(dest,"tools",0,true);
    if (calc=="observe" || calc=="drawlog") href.replace(href.rfind('#')+1,string::npos,calc=="observe"?"forecast":"record");
    else if (calc=="roster") href.replace(href.rfind('#')+1,string::npos,"yard");
    else if (calc=="particles" || calc=="weave" || calc=="heal" || calc=="runs" || calc=="start" || calc=="verify" || calc=="delivery" || calc=="tiers" || calc=="rating" || calc=="island" || calc=="device" || calc=="regions" || calc=="eggrun" || calc=="fit" || calc=="names" || calc=="soul" || calc=="arena" || calc=="strike" || calc=="routine" || calc=="shops" || calc=="staff" || calc=="iv") href.replace(href.rfind('#')+1,string::npos,calc);
    return href;
}

string IncubatorURL(const Filter& f,int egg,int pet) {
    auto next=f;
    if (next.book.empty() && next.edition.empty()) next.edition=f.language;
    next.book="tools";next.entry=next.atlasPick=0;next.page=1;
    next.reference.clear();next.collection.clear();next.q.clear();
    if (next.plan.mode!="hatch") {
        next.plan={};next.plan.mode="hatch";
        next.plan.values=web::planner::Initial(web::planner::hatch);
    }
    next.plan.values[0]=pet;next.plan.values[1]=egg;
    next.plan.values[6]=next.plan.values[7]=0;next.plan.stock.clear();
    next.plan.calculated=pet || egg;
    auto href=AtlasUrl(next,"tools",0,true);
    href.replace(href.rfind('#'),string::npos,"#incubator");
    return href;
}

string AtlasAction(const Filter& f,string_view book,int id) {
    const Words say{f};
    return "<a class=atlas-action href=\""+AtlasUrl(f,book,id)+"\">"+Icon(Glyph::BookOpen)+
        say("图鉴","圖鑑","図鑑")+"</a>";
}

string NoticesUrl(Filter f) {
    f.demo=false;
    return "/notices"+FrontUrl(f).substr(1);
}

string NoticeTitle(const Words& say) {
    return say("封禁观察","封禁觀察","利用停止の報告");
}

string NewsUrl(const Filter& f) {
    return "/news"+FrontUrl(f).substr(1);
}

string BulletinTitle(const Words& say) {
    return say("官方资讯","官方資訊","公式情報");
}

string NewsCategory(const Words& say, web::NewsKind kind) {
    using enum web::NewsKind;
    switch (kind) {
    case Notice: return say("公告","公告","お知らせ");
    case Event: return say("活动","活動","イベント");
    case Report: return say("专题与报告","專題與報告","特集・レポート");
    case Version: return say("版本维护","版本維護","アップデート");
    default: return say("新闻","新聞","ニュース");
    }
}

string Credit(string_view label) {
    if (label.empty()) return {};
    return "<small class=source-credit>"+string(label)+"</small>";
}

// A citation is text only. The first argument identifies the source in
// code and is deliberately not rendered as an address, link or data field.
string Attribution(string_view, string_view label) { return Credit(label); }

string BulletinLink(string_view target,const string& label,string_view css) {
    // Bulletin cards can open only a local article, even with no scripts.
    return "<a href=\""+string(target)+"\" class=\""+string(css)+"\">"+label+"</a>";
}

string NewsSource(const Words& say, bool jp) {
    return jp ? say("日服公告","日服公告","日本のお知らせ") :
        say("国服动态","國服動態","中国のお知らせ");
}

string PostKey(const web::NewsItem& post,bool jp) {
    return (jp?"notice-jp-"s:"notice-cn-"s)+post.id;
}

// Only concrete video IDs are eligible for off-site playback. No untrusted
// URL or user-supplied destination is interpolated into a link or a frame.
string Movie(const Words& say,string_view code,bool tapVideo=false) {
    const auto alnum=[](char c){return (c>='0' && c<='9') || (c>='a' && c<='z') || (c>='A' && c<='Z');};
    string site,watch,player;
    if (tapVideo) {
        if (code.size()<6 || code.size()>22 ||
            !std::all_of(code.begin(),code.end(),[](char c){return c>='0' && c<='9';})) return {};
        site="TapTap";
        watch="https://www.taptap.cn/moment/"+string(code);
    } else if (code.size()==12 && code.starts_with("BV") && std::all_of(code.begin(),code.end(),alnum)) {
        site="bilibili";
        watch="https://www.bilibili.com/video/"+string(code)+"/";
        player="https://player.bilibili.com/player.html?bvid="+string(code)+"&p=1&autoplay=0&poster=1";
    } else if (code.size()==11 && std::all_of(code.begin(),code.end(),[&](char c){
            return alnum(c) || c=='-' || c=='_';})) {
        site="YouTube";
        watch="https://www.youtube.com/watch?v="+string(code);
        player="https://www.youtube-nocookie.com/embed/"+string(code)+"?autoplay=0&playsinline=1";
    } else return {};
    auto backup="<a class=play-site href=\""+Escape(watch)+"\" rel=\"noopener noreferrer\" target=_blank>"+
        say("在 "+site+" 播放","在 "+site+" 播放",site+" で再生")+" ↗</a>";
    if (player.empty()) return backup;
    // Native details exposes the fallback with JavaScript off. The template
    // remains inert until this particular reader asks to load the player.
    return "<details class=clip-player name=screening><summary>"+Icon(Glyph::Play)+
        say("站内播放","站內播放","ここで再生")+" · "+site+"</summary><template><iframe title=\""+
        site+" "+say("视频播放器","影片播放器","プレーヤー")+"\" src=\""+Escape(player)+
        "\" allow=\"encrypted-media; fullscreen; picture-in-picture\" allowfullscreen "
        "referrerpolicy=strict-origin-when-cross-origin></iframe></template>"
        "<div class=clip-frame></div><div class=clip-backup><span>"+
        say("无法播放时","無法播放時","再生できない場合は")+"</span>"+backup+"</div></details>";
}

string ArticlePlayer(const Words& say,string_view address) {
    constexpr string_view bili="https://www.bilibili.com/video/",yt="https://www.youtube.com/watch?v=";
    if (address.starts_with(bili)) {
        address.remove_prefix(bili.size());
        if (address.ends_with('/')) address.remove_suffix(1);
        if (address.starts_with("BV") && address.size()==12) return Movie(say,address);
    }
    if (address.starts_with(yt) && address.size()==yt.size()+11) return Movie(say,address.substr(yt.size()));
    return {};
}

#include "news_desk.inc"

string PublicationBody(const Filter& f,const string& key,string_view title,string_view caption,
                       string_view date,const string& image,string_view publisher,string_view lang,
                       string_view back,bool film,const web::NewsItem* post=nullptr) {
    const Words say{f};
    auto link=[](const string& url,const string& label) {return "<a href=\""+url+"\">"+label+"</a>";};
    string out="<section class=local-edition tabindex=-1 id=\""+Escape(key)+"\"><header><span>"+
        Escape(caption)+"</span>"+(date.empty()?""s:" · <time>"+Escape(date)+"</time>")+"</header><h3 lang=\""+
        string(lang)+"\">"+Escape(title)+"</h3>";
    if (!image.empty()) out+="<img loading=lazy decoding=async alt=\"\" referrerpolicy=no-referrer src=\""+Escape(image)+"\">";
    out+=Credit(Escape(publisher))+DeskNotes(say,key);
    string topics(title);
    if (post) {
        out+=PostFacts(say,*post,key.starts_with("notice-jp-"));
        for (const auto& term:post->terms) topics+=" "+term;
    }
    if (film) {
        const auto slug=string_view(key);
        if (slug.starts_with("notice-cn-")) out+=Movie(say,slug.substr(10),true);
        else if (slug.starts_with("film-tap-")) out+=Movie(say,slug.substr(9),true);
        else if (slug.starts_with("film-")) out+=Movie(say,slug.substr(5));
    }
    string related;
    if (f.directory && f.directory->matches) {
        // Match a credited name as a complete token. In particular, a short
        // katakana name must not match the tail of a longer programme title.
        auto match=[&](const string& name){
            if (name.size()<6) return false;
            if (post && std::find(post->terms.begin(),post->terms.end(),name)!=post->terms.end()) return true;
            auto separator=[](string_view s,bool before) {
                if (s.empty()) return true;
                for (string_view c:{" ","·","｜","|","/","【","】","「","」","『","』","、","《","》","（","）",
                                   "(",")","：","・","-","✦","！","!","，","~","～","〜","。"})
                    if (before?s.ends_with(c):s.starts_with(c)) return true;
                return !before && (s.starts_with("の") || s.starts_with("は") || s.starts_with("が") ||
                    s.starts_with("登場") || s.starts_with("登场") || s.starts_with("上线"));
            };
            for (auto start=title.find(name);start!=title.npos;start=title.find(name,start+1))
                if (separator(title.substr(0,start),true) && separator(title.substr(start+name.size()),false)) return true;
            return false;
        };
        std::map<string,std::pair<string_view,int>> names;
        for (const auto& [index,obj]:f.directory->matches->objects) {
            if (obj.book!="hero" && obj.book!="kibo" && obj.book!="anima") continue;
            if (obj.id==199002) continue;
            for (const auto& name:obj.name) if (match(name)) {
                auto [it,unique]=names.try_emplace(name,obj.book,obj.id);
                if (!unique) it->second.second=0;
                break;
            }
            if (names.size()>=12) break;
        }
        for (const auto& [name,obj]:names) {
            if (obj.second) related+=link(AtlasUrl(f,obj.first,obj.second),Escape(name)+" →");
            else {
                auto search=f;search.q=name;search.page=1;
                related+=link(AtlasUrl(search,"all",0,true),Escape(name)+" →");
            }
        }
    }
    auto has=[&](std::initializer_list<string_view> terms){
        return std::any_of(terms.begin(),terms.end(),[&](auto term){return topics.find(term)!=topics.npos;});
    };
    if (has({"限定","观测","觀測","ガチャ","募集","ピックアップ","召唤","召喚","观星","観測"}))
        related+=link(AtlasUrl(f,"tools"),say("观测预算","觀測預算","観測の計画"))+
            link(GuideToolUrl(f,"observe"),say("观测模拟","觀測模擬","ガチャシミュレーター"))+
            link(Url(TopicFilter(f,12),"view"),say("抽卡日报","抽卡日報","ガチャ日報"));
    if (has({"奇波","キボ","Kibo"})) related+=link(AtlasUrl(f,"kibo"),say("奇波图鉴","奇波圖鑑","キボ図鑑"))+
        link(AtlasUrl(f,"map"),say("互动地图","互動地圖","マップ"));
    if (has({"装备","裝備","装備","强化","強化","鍛造","锻造"}))
        related+=link(AtlasUrl(f,"gear"),say("装备与强化","裝備與強化","装備と強化"));
    if (has({"每日","每週","每周","周常","活跃","通行证","原初之流","原初の潮","デイリー","ウィークリー"}))
        related+=link(GuideToolUrl(f,"routine"),say("日课与体力","日課與體力","日課と原初の潮"));
    if (has({"活动","活動","イベント","挑战","挑戰","关卡","ステージ"}))
        related+=link(AtlasUrl(f,"stage"),say("关卡与奖励","關卡與獎勵","ステージと報酬"));
    if (key=="notice-cn-887058060600673579" || key=="notice-jp-5306")
        related+=link(AtlasUrl(f,"work"),say("家园工种","家園工種","ホーム適性"))+
            link(Url(TopicFilter(f,3),"view"),say("野外实测","野外實測","フィールド実測"))+
            link(AtlasUrl(f,"tools"),say("配队与试算","配隊與試算","編成と計算"));
    if (has({"镜花洲","绮月丝丝","キボ","騎乗"}) && !has({"奇波","キボ","Kibo"}))
        related+=link(AtlasUrl(f,"map"),say("互动地图","互動地圖","マップ"));
    if (has({"补偿","お詫び","角色","キャラ","镜花洲","丁香","项目组来信","記念キャンペーン"}))
        related+=link(AtlasUrl(f,"hero"),say("角色图鉴","角色圖鑑","キャラ図鑑"))+
            link(AtlasUrl(f,"team"),say("配队","配隊","編成"));
    return out+"<nav>"+related+link(AtlasUrl(f,"codes"),say("兑换码","兌換碼","シリアルコード"))+
        link(AtlasUrl(f,"guides"),say("攻略","攻略","攻略"))+link("#"+string(back),say("回到列表","回到列表","一覧へ戻る"))+
        "</nav></section>";
}

string PublishedOn(const web::NewsItem& post, bool jp) {
    if (!post.published) return {};
    using namespace std::chrono;
    return Day(floor<days>(sys_time<milliseconds>{milliseconds(post.published)}+hours{jp ? 9 : 8}));
}

bool VisiblePost(const web::NewsItem& item) {
    using namespace std::chrono;
    const auto now=duration_cast<milliseconds>(system_clock::now().time_since_epoch()).count();
    return item.published<=now && (!item.expires || item.expires>now);
}

string Cover(const web::NewsItem& story, bool jp) {
    if (jp) {
        if (!story.preview) return {};
        return "/covers/"+story.id+"-"+web::Revision(story.cover)+".webp";
    }
    return story.cover;
}

struct Feature {
    string url, image, lang, title;
};

string Spotlight(const Words& say, const string& key, const std::vector<Feature>& covers) {
    if (covers.empty()) return {};
    string out;
    const bool autoPlay=covers.size()==3;
    out += "<div class=\"spotlight"+(autoPlay ? " rotate"s : ""s)+"\" role=group aria-label=\""+
        say("官方轮播","官方輪播","公式ピックアップ")+"\">";
    for (std::size_t i=0; i<covers.size(); ++i) {
        const auto id=key+"-cover-"+to_string(i+1);
        out += "<input type=radio class=pick name=slot-"+key+" id="+id+
            (!autoPlay && !i ? " checked"s : ""s)+"><label for="+id+" title=\""+
            Escape(covers[i].title)+"\">"+to_string(i+1)+"</label>";
    }
    if (autoPlay) {
        out += "<input class=roll type=radio name=slot-"+key+" id=auto-"+key+" checked><label for=auto-"+key+
            ">"+say("轮播","輪播","自動")+"</label><input type=checkbox class=hold id=hold-"+key+
            "><label for=hold-"+key+"><span>"+say("暂停","暫停","停止")+"</span><span>"+
            say("继续","繼續","再生")+"</span></label>";
    }
    out += "<div class=slides>";
    int pos{};
    for (const auto& story : covers) {
        const auto contents = "<img loading=lazy decoding=async alt=\"\" src=\""+Escape(story.image)+
            "\"><span lang="+story.lang+">"+Escape(story.title)+"</span>";
        out += BulletinLink(story.url,contents,"slide s"+to_string(++pos));
    }
    return out+"</div></div>";
}

string Headlines(const Filter& f, bool jp) {
    const Words say{f};
    string notes;
    const auto& list = jp ? f.directory->jpNews : f.directory->cnNews;
    std::vector<const web::NewsItem*> posts;
    std::vector<Feature> covers;
    const string lang=jp ? "ja" : "zh-CN";
    for (const auto& item : list) {
        if (!VisiblePost(item)) continue;
        posts.push_back(&item);
        if (covers.size()<3 && !Cover(item,jp).empty())
            covers.push_back({"#"+PostKey(item,jp),Cover(item,jp),lang,item.title});
    }
    if (posts.empty()) return {};
    const string key=jp ? "jp" : "cn";
    string out = "<section class=\"bulletin"+(covers.empty() ? " plain"s : ""s)+"\" id=press-"+key+">"
        "<div class=press-heading><h2>"+NewsSource(say,jp)+"</h2>"+
        Credit(jp?"Yostar":"TapTap")+"</div>";
    out += Spotlight(say,key,covers);
    out += "<div class=press-list>";
    {
        out += "<div class=press-tabs>";
        auto radio = [&](int i, const string& label) {
            const auto id=key+"-category-"+to_string(i);
            out += "<input type=radio id="+id+" name=kind-"+key+" value="+to_string(i)+
                (i<0 ? " checked"s : ""s)+"><label for="+id+">"+label+"</label>";
        };
        radio(-1,say("全部","全部","すべて"));
        for (auto kind : {web::NewsKind::Notice,web::NewsKind::Event,web::NewsKind::Version,
                          web::NewsKind::Report,web::NewsKind::News}) {
            if (std::any_of(posts.begin(),posts.end(),[&](auto item){return item->kind==kind;}))
                radio(static_cast<int>(kind),NewsCategory(say,kind));
        }
        out += "</div>";
    }
    for (const auto* item : posts) {
        const auto date=PublishedOn(*item,jp);
        notes+=PublicationBody(f,PostKey(*item,jp),item->title,NewsCategory(say,item->kind),date,Cover(*item,jp),
            jp?"Yostar":"TapTap",lang,"press-"+key,item->video,item);
        out += BulletinLink("#"+PostKey(*item,jp),"<span>"+NewsCategory(say,item->kind)+"</span><b lang="+lang+
            ">"+Escape(item->title)+"</b>"+(date.empty() ? ""s : "<time datetime="+date+">"+
            date+"</time>"),"headline kind"+to_string(static_cast<int>(item->kind)));
    }
    return out+"</div></section>"+notes;
}

string Cinema(const Filter& f, bool full) {
    const Words say{f};
    const string title=say("官方影像","官方影片","公式動画");
    string out="<section class=cinema id=films><div class=press-heading><h2>"+title+"</h2>";
    if (!full) out+="<a href=\""+NewsUrl(f)+"#films\">"+say("全部影像资料","全部影片資料","映像資料一覧")+" →</a>";
    out+="</div><div class=reels>";
    string notes;
    auto card=[&](string code, string platform, string_view lang, string_view caption,
                  string_view day, string_view video, string_view poster={}) {
        string cover;
        if (!video.empty())
            cover="<img loading=lazy decoding=async width=320 height=180 alt=\"\" src=\"https://i.ytimg.com/vi/"+
                string(video)+"/mqdefault.jpg\">";
        else if (!poster.empty())
            cover="<img loading=lazy decoding=async width=320 height=180 alt=\"\" src=\""+Escape(poster)+"\">";
        const auto key="film-"+code;
        if (full) {
            const auto image=video.empty()?string(poster):"https://i.ytimg.com/vi/"+string(video)+"/mqdefault.jpg";
            notes+=PublicationBody(f,key,caption,title,day,image,platform,lang,"films",true);
        }
        out+=BulletinLink((full?""s:NewsUrl(f))+"#"+key,"<span class=still>"+cover+
            "<b aria-hidden=true>"+Icon(Glyph::Play)+"</b></span><span class=credits>"+
            Credit(Escape(platform))+(day.empty() ? ""s : " · "+string(day))+
            "</span><strong lang="+string(lang)+">"+Escape(caption)+"</strong>","reel");
    };
    string more;
    if (f.region=="cn") {
        int count{};
        if (f.directory) {
            for (const auto& story : f.directory->cnNews) {
                if (!story.video || !VisiblePost(story)) continue;
                card("tap-"+story.id,"TapTap","zh-CN",story.title,PublishedOn(story,false),{},Cover(story,false));
                if (++count==(full ? 6 : 3)) break;
            }
        }
        if (full || count<3)
            card("BV1UByzzRE4K","bilibili","zh-CN",
                 "《蓝色星原：旅谣》公测版本 PV | 星跃始动",{},{});
        more=Credit("bilibili · TapTap");
    } else {
        auto channel=[&](int i, string locale, string label, string_view preview, string_view name) {
            const auto* list=f.directory ? &f.directory->films[i] : nullptr;
            more+=Credit(label+" · YouTube");
            auto video=[&](string_view id,string_view caption,string_view day) {
                card(string(id),label+" · YouTube",locale,caption,day,id);
            };
            if (!list || list->empty()) {
                video(preview,name,{});
                return;
            }
            int count{};
            for (const auto& clip : *list) {
                video(clip.id,clip.title,clip.day);
                if (++count==(i ? (full ? 4 : 2) : (full ? 6 : 3))) break;
            }
        };
        if (f.region=="jp") channel(0,"ja",Realm(f),"GkFst-RdMSs","「アズールプロミリア」ティザーPV");
        else {
            channel(1,"zh-TW",say("台服","台服","台湾"),"PDfuEjen7VU","《藍色星原：旅謠》公測預告 PV");
            channel(2,"ko",say("韩服","韓服","韓国"),"ik4M3e02RnY","「아주르 프로밀리아」 겨울 특별 PV");
        }
    }
    return out+"</div><div class=channels>"+more+"</div></section>"+notes;
}

string Resources(const Filter& f) {
    const Words say{f};
    string out="<section class=resources id=resources><h2>"+say("相关资料","相關資料","関連資料")+"</h2><div>";
    auto item=[&](string_view book,const string& text) {out+="<a href=\""+AtlasUrl(f,book)+"\">"+text+" →</a>";};
    item("codes",say("兑换码","兌換碼","シリアルコード"));item("hero",say("角色图鉴","角色圖鑑","キャラ図鑑"));
    item("kibo",say("奇波图鉴","奇波圖鑑","キボ図鑑"));item("map",say("互动地图","互動地圖","マップ"));
    item("guides",say("攻略","攻略","攻略"));item("tools",say("实用工具","實用工具","ツール"));
    return out+"</div></section>";
}

string Press(const Filter& f) {
    const Words say{f};
    if (f.region=="global") return "<section class=resources><h2>"+
        say("台服与韩服","台服與韓服","台湾・韓国")+"</h2><div><a href=\"#films\">"+
        say("影像资料","影片資料","映像資料")+" →</a><a href=\""+AtlasUrl(f,"codes")+"\">"+
        say("兑换码","兌換碼","シリアルコード")+" →</a></div>"+Credit("Jimi · NEXON")+"</section>";
    const bool jp=f.region=="jp";
    auto body=f.directory ? Headlines(f,jp) : ""s;
    if (body.empty())
        body="<section class=resources><h2>"+NewsSource(say,jp)+"</h2><p>"+
            say("暂无可核对的公告。","暫無可確認的公告。","確認済みのお知らせはまだありません。")+"</p></section>";
    return body;
}

string SkyLights() {
    string out="<div class=stardust>";
    for (int i=0;i<16;++i) out+="<i></i>";
    return out+"</div><div class=trails><i></i><i></i><i></i></div>";
}

// The same three wave fronts connect the cover and the reading area on every route.
string Tide() {
    return "<div class=tide aria-hidden=true><i></i><i></i><i></i></div>";
}

string Landscape(const Filter& f) {
    const Words say{f};
    const auto title=SiteName(say);
    auto radio=[&](string_view id, const string& label, bool selected) {
        return "<input type=radio name=scene id="+string(id)+(selected ? " checked"s : ""s)+
               " aria-label=\""+label+"\">";
    };
    const auto sunset=say("弗利斯城邦","弗利斯城邦","フリス都市国家");
    const auto night=say("夜色水岸","夜色水岸","夜の水辺");
    const auto grove=say("古树向阳","古樹向陽","木漏れ日");
    string out="<section class=landscape aria-label=\""+say("风景画册","風景畫冊","風景アルバム")+"\">";
    out+=radio("dusk",sunset,f.theme!="dark")+radio("pool",night,f.theme=="dark")+radio("tree",grove,false);
    out+="<div class=scenery aria-hidden=true><div class=painting></div><div class=mist></div>"+SkyLights()+"</div>";
    const auto greeting=say("在蓝色星原，记录每一次相遇","在藍色星原，記錄每一次相遇","星原での出会いを、ひとつずつ");
    const auto next=say("探索今日内容","探索今日內容","新着を見る");
    out+="<div class=cover-copy><p class=imprint lang=en><span>AZUR PROMILIA</span></p>"
         "<h1>"+title+"</h1><p class=type-line><span>"+greeting+"</span></p></div>"
         "<div class=cover-foot><a class=film-link href=#films><span>"+Icon(Glyph::Play)+"</span>"+
         say("官方影像","官方影片","公式動画")+"</a><a class=descend href=#view aria-label=\""+next+
         "\"><span lang=en>SCROLL</span>"+Icon(Glyph::ChevronDown)+"</a><div class=frames>"
         "<span>"+Icon(Glyph::MapPin)+"<em class=a>"+sunset+"</em><em class=b>"+night+
         "</em><em class=c>"+grove+"</em></span>";
    auto selector=[](string_view id,const string& label) {
        return "<label for="+string(id)+" title=\""+label+"\"><i></i></label>";
    };
    out+=selector("dusk",sunset)+selector("pool",night)+selector("tree",grove);
    return out+"</div></div>"+Tide()+"</section>";
}

// The page, navigation, story and aside markup below adapt Solitude 4.0.0
// (everfu, Apache-2.0). Original templates: layout/index.pug, post.pug and
// includes/widgets. The C++ renderer substitutes verified local statistics.
const char* Illustration(int source) {
    if (source==14) return "https://azurpromilia.jp/world-note/fishing-pier.webp";
    if (IsHatchSource(source)) return "https://azurpromilia.jp/world-note/wolf-god.webp";
    if (source==12) return "https://azurpromilia.jp/world-note/sprout-valley-scenery.webp";
    if (source==13) return "https://webstatic.manjuu.com/web/static/azurpromilia.manjuu.com/assets/chiyo-spirit-bg-BUp_-7XW.jpg";
    if (source==0) return "https://azurpromilia.jp/world-note/fleece-city-scenery.webp";
    if (source==9) return "https://azurpromilia.jp/world-note/fishing-pier.webp";
    return "https://azurpromilia.jp/world-note/nono-wriggle.webp";
}

// Keep the cover and the two adjacent chapter previews consistent. Match
// the subject first; neighboring links must be visually distinguishable.
string ChapterPicture(string_view book,int source=0) {
    if (book.empty()) return Illustration(source);
    static constexpr string_view origin="https://webusstatic.yo-star.com/azurpromilia-jp/azurpromilia-jp-official-2026/prod/azurpromiliajpofficial2026/assets/";
    auto scene=[](string_view file){return string(origin)+string(file);};
    auto field=[](string_view file){return "https://azurpromiliawiki.net/img/deco/"s+string(file)+".webp";};
    if (book=="kibo") return Illustration(3);
    if (book=="hero") return scene("poster-B1rvvU0o.jpg");
    if (book=="team") return scene("poster-DGAu94FG.jpg");
    if (book=="build") return scene("poster-Dfn1TQX7.jpg");
    if (book=="anima") return Illustration(13);
    if (book=="blessing") return scene("poster-ZresKDoN.jpg");
    if (book=="egg") return field("k_downybrinny");
    if (book=="factor") return field("k_jadefox");
    if (book=="gear") return scene("poster-DxoE0aq3.png");
    if (book=="study") return field("k_floatfish");
    if (book=="talent") return field("k_leafox");
    if (book=="home") return Illustration(12);
    if (book=="work") return field("k_beaver");
    if (book=="farm") return scene("poster-jQ1s4r1p.png");
    if (book=="food") return scene("poster-uZ3kR5FH.jpg");
    if (book=="trade") return Illustration(0);
    if (book=="ranch") return field("k_snowpup");
    if (book=="life") return Illustration(9);
    if (book=="field") return field("sc_newbud");
    if (book=="item") return field("k_scareclaw");
    if (book=="vehicle") return field("k_gusthawk");
    if (book=="enemy") return Illustration(-5);
    if (book=="stage") return scene("poster-Bk6Pe0fX.png");
    if (book=="achieve") return field("k_mokoon");
    if (book=="reading") return scene("poster-ByhYzbq6.png");
    if (book=="tutorial") return scene("poster-C5l-wGlf.jpg");
    if (book=="guides") return field("sc_chen");
    if (book=="tools") return field("sc_forest");
    if (book=="codes") return field("k_tangtang");
    if (book=="sources") return field("sc_fliss");
    if (book=="all") return field("kv_light");
    return scene("world_bg-CAIEo6gD.webp");
}

// Upper quarter and full-image RGB means of the published covers above.
// Apply only to decorative light. Keep text and actions on the tested palette.
string CoverTones(int source) {
    if (source==14 || source==9) return ";--high-air:#63668b;--scene:#7c8fae";
    if (IsHatchSource(source)) return ";--high-air:#b59f74;--scene:#b6ae94";
    if (source==12) return ";--high-air:#98bdcb;--scene:#b1cad2";
    if (source==13) return ";--high-air:#c7c7db;--scene:#beb8c2";
    if (source==0) return ";--high-air:#bcaaa8;--scene:#9a8f8e";
    return ";--high-air:#67725c;--scene:#858c79";
}

string Palette(int source) {
    if (source==14) return "#33587a";
    if (IsHatchSource(source)) return "#965323";
    if (source==12) return "#754ca8";
    if (source==13) return "#8b476a";
    if (source==9) return "#3b588e";
    if (source==0) return "#4562a5";
    return "#176d67";
}

string Headline(const Words& say, int source) {
    if (source==14) return NoticeTitle(say);
    if (source==0) return BulletinTitle(say);
    if (source==9) return say("特殊奇波的首批与新增对照","特殊奇波的首批與新增對照","特殊キボの初回発見と新発見");
    if (IsHatchSource(source)) return say("每一种蛋都孵出了什么？","每一種蛋都孵出了什麼？","どの卵から何が生まれた？");
    if (source==12) return say("各卡池的五星角色与出货间隔","各卡池的五星角色與出貨間隔","ガチャ別の★5キャラと獲得間隔");
    if (source==13) return say("不同记忆里的灵子与星级","不同記憶裡的靈子與星級","記憶ごとのアニマとレア度");
    return say("遇见的特殊奇波，哪一类最多？","遇見的特殊奇波，哪一類最多？","一番よく出会う特殊キボは？");
}

string EditionUrl(const Filter& f, int page) {
    return FrontUrl(f)+(page==2 ? "&amp;issue=2" : "");
}

// Verified spelling pairs on the Wiki's zh-cn and zh-tw factor
// cards. A single-character converter cannot infer these readings.
string FamilyName(string_view name) {
    static constexpr std::pair<string_view,string_view> paired[]={
        {"顽强斗志","頑強鬥志"},{"实干家","實幹家"},{"斗士","鬥士"},{"悠闲","悠閒"},
        {"领袖风范","領袖風範"},{"干脆利落","乾脆俐落"},{"沉稳扎实","沉穩紮實"},
        {"冲动","衝動"},{"后遗症","後遺症"}};
    for (const auto& [a,b]:paired) if (name==a || name==b) return string(b);
    return web::Traditional(name);
}

void TranslateAtlas(Filter& next, string_view edition) {
    auto previous=!next.edition.empty()?next.edition:next.region=="jp" ? "ja-JP" :
        next.region=="global" ? "en-US" : next.language=="zh-TW" ? "zh-TW" : "zh-CN";
    next.edition=edition;
    if (edition!="en-US") next.language=edition;
    if (previous==edition) return;
    if (web::journey::Supports(next.book)) {
        // Keep a detail only if the destination actually publishes its key.
        bool found=false;
        if (next.directory) for (std::size_t i=0;i<web::journey::Count;++i) {
            if (!web::journey::Available(i,edition) || web::journey::sources[i].book!=next.book ||
                (next.collection=="wiki")!=(i<=web::journey::StageEN)) continue;
            if (const auto& chapter=next.directory->journey.shelf[i])
                for (const auto& row:chapter->rows) if (row.key==next.reference) found=true;
        }
        if (!found && next.book=="reading" && next.collection=="guide" && next.directory && next.directory->matches)
            found=next.directory->matches->books.contains(next.reference);
        if (!found && !next.reference.empty()) {
            next.reference.clear();next.collection.clear();next.page=1;next.q.clear();
        }
        next.atlasPick=0;
    }
    if (next.collection=="guide" && next.reference.empty()) next.collection.clear();
    if (next.collection=="wiki" && next.book=="factor" && !next.reference.empty()) {
        auto reference=std::exchange(next.reference,{});
        if (!next.directory || !previous.starts_with("zh-") || !edition.starts_with("zh-")) return;
        auto& dest=next.directory->library.wiki[edition=="zh-TW"][web::library::Factor];
        if (!dest) return;
        auto label=FamilyName(reference);
        for (auto& [key,row]:dest->notes) if (FamilyName(key)==label) {
            if (!next.reference.empty()) { next.reference.clear(); break; }
            next.reference=key;
        }
    }
}

string NavBar(const Filter& f, bool home, bool news) {
    const Words say{f};
    auto self=[&](const Filter& next) { return !f.book.empty() ? AtlasUrl(next,next.book,next.entry,true) : f.notices ? NoticesUrl(next) : news ? NewsUrl(next) : home ? EditionUrl(next,f.page) : Url(next); };
    auto link=[](const string& url,const string& label,bool current=false) {
        return "<a href=\""+url+"\""+(current ? " aria-current=page" : "")+">"+label+"</a>";
    };
    string out="<nav id=nav class=show><div id=nav-group><div id=blog_name><a id=site-name href=\""+
        FrontUrl(f)+"\">"+Icon(Glyph::Compass)+"<span class=title>"+SiteName(say)+"</span></a></div>";
    out+="<input type=checkbox class=nav-toggle id=nav-toggle aria-label=\""+
        say("展开或收起导航","展開或收起導覽","メニューの開閉")+"\">"
        "<label class=menu-shade for=nav-toggle aria-hidden=true></label>"
        "<div id=menus><div class=\"editions menus_items\" role=group aria-label=\""+
        say("栏目","欄目","カテゴリー")+"\">";
    auto menu=[&](const string& url, const string& text, Glyph icon, bool current) {
        const auto art=icon==Glyph::House ? "home" : icon==Glyph::PawPrint ? "pet" :
            icon==Glyph::Gem ? "soulessence" : icon==Glyph::Sparkles ? "herolist" : "";
        const string image=f.directory && *art ?
            "<img class=\"game-menu ico\" alt=\"\" width=20 height=20 src=\""+string(web::guideHost)+
            "/images/ui/atlas/mainuiicon/tex_mainui_icon_"+art+".webp\">" : Icon(icon);
        const auto source=icon==Glyph::PawPrint ? 3 : icon==Glyph::Egg ? -5 : icon==Glyph::Sparkles ? 12 :
            icon==Glyph::Gem ? 13 : icon==Glyph::Radio ? 14 : 0;
        string preview;
        if (f.directory) {
            // A column and an article can share a source code. Pick the
            // preview by navigation intent first, then use the article art.
            auto artwork=icon==Glyph::BookOpen ? ChapterPicture("map") :
                icon==Glyph::Sparkles ? ChapterPicture("team") :
                icon==Glyph::Megaphone ? Illustration(12) :
                Illustration(source);
            auto caption=icon==Glyph::House ? say("观测日历与本期日报","觀測日曆與本期日報","観測カレンダーと日報") :
                icon==Glyph::Megaphone ? say("活动、影像与版本动态","活動、影片與版本動態","イベント・動画・更新情報") :
                icon==Glyph::BookOpen ? say("查奇波、角色与兑换码","查奇波、角色與兌換碼","キボ・キャラ・コードを探す") :
                source==14 ? say("社区报告与通知时段","社群報告與通知時段","コミュニティ報告と通知時間帯") : Headline(say,source);
            const auto tones=icon==Glyph::BookOpen ? ";--high-air:#c7ab7b;--scene:#705440" :
                icon==Glyph::Megaphone ? ";--high-air:#92d6dd;--scene:#456493" : CoverTones(source);
            preview="<i class=nav-proof aria-hidden=true style=\"--proof:url('"+string(artwork)+"')"+tones+"\">"+
                Icon(icon)+caption+"</i>";
        }
        return "<div class=menus_item><a class=site-page href=\""+url+"\""+
            (current ? " aria-current=page" : "")+">"+image+"<span>"+text+"</span>"+preview+"</a></div>";
    };
    out+=menu(home ? "#view"s : FrontUrl(f),say("首页","首頁","ホーム"),Glyph::House,home);
    for (int source : {3,-5,12,13}) {
        const bool active=!home && !news && !f.notices && f.book.empty() && string_view(TopicPath(f.source))==TopicPath(source);
        auto next=TopicFilter(f,source);
        if (home) next.day.clear();
        const auto label=source==3 ? say("野外奇波","野外奇波","野外") :
                   source==-5 ? say("孵化","孵化","孵化") :
                   source==12 ? say("抽卡","抽卡","ガチャ") : say("记忆拆封","記憶拆封","記憶の開封");
        out+=menu(Url(active ? f : next),label,source==3 ? Glyph::PawPrint : source==-5 ? Glyph::Egg :
                  source==12 ? Glyph::Sparkles : Glyph::Gem,active);
    }
    out+=menu(AtlasUrl(f),AtlasTitle(say),Glyph::BookOpen,!f.book.empty());
    out+=menu(NewsUrl(f),BulletinTitle(say),Glyph::Megaphone,news);
    if (!f.demo) out+=menu(NoticesUrl(f),NoticeTitle(say),Glyph::Radio,f.notices);
    out+="</div></div><div id=nav-right class=utilities><details class=language><summary aria-label=\""+
        say("界面语言","介面語言","表示言語")+"\">"+Icon(Glyph::Languages)+
        "<span>"+say("简中","繁中","日本語")+"</span></summary><div>";
    for (const char* lang : {"zh-CN","zh-TW","ja-JP"}) {
        auto next=f;
        if (next.book.empty()) next.language=lang;
        else TranslateAtlas(next,lang);
        out+=link(self(next),next.language=="ja-JP" ? "日本語" : next.language=="zh-TW" ?
            "繁體中文" : "简体中文",next.language==f.language);
    }
    out+="</div></details>";
    auto mode=[&](const char* theme, Glyph symbol,const string& title) {
        auto next=f;
        next.theme=theme;
        return "<a class=to-"+string(theme)+" href=\""+self(next)+"\" title=\""+title+
               "\" aria-label=\""+title+"\">"+Icon(symbol)+"</a>";
    };
    out+=mode("dark",Glyph::Moon,say("换成夜间模式","切換至深色模式","ダークモードに切り替える"));
    out+=mode("light",Glyph::Sun,say("换成日间模式","切換至淺色模式","ライトモードに切り替える"));
    if (f.demo || f.hasDemo) {
        auto next=f;
        next.demo=!f.demo;
        next.day.clear();
        next.page=1;
        if (!f.demo && f.period==1) next.period=30;
        out+=link(self(next),f.demo ? say("正式统计","正式統計","実データ") : say("演示","示範","サンプル"));
    }
    out+="<label for=wide id=reader-toggle title=\""+say("收起或展开侧栏","收起或展開側欄","サイドバーを切り替える")+"\">"+
        Icon(Glyph::BookOpen)+"</label>";
    return out+"<label for=nav-toggle>"+Icon(Glyph::Menu)+"</label></div></div></nav>";
}

string Masthead(const Filter& f, bool home, bool news = false, const string& heading = {}) {
    const Words say{f};
    const string section = !heading.empty() ? Escape(heading) : f.notices ? NoticeTitle(say) : news ? BulletinTitle(say) : home ? say("总览","總覽","ホーム") : Scope(f);
    string out = R"html(<!doctype html>
<html lang=")html" + f.language + "\" data-theme=\""+(f.theme.empty() ? "auto"s : f.theme)+R"html("><head>
<meta charset="utf-8"><meta name="viewport" content="width=device-width,initial-scale=1">
<meta name="color-scheme" content="light dark"><meta name="referrer" content="no-referrer">
<meta name="theme-color" content="#f4f8fc">
<title>)html" + Realm(f) + " · " + section + " | " + SiteName(say) + " · " + GameName(say) + "</title>";
    out+="<meta name=description content=\""+section+" · "+say(
        "蓝色星原旅谣玩家观测日记，按服区查看野外奇波、孵化、抽卡与记忆拆封统计，浏览官方公告与影像。",
        "藍色星原旅謠玩家觀測日記，按伺服器查看野外奇波、孵化、抽卡和記憶拆封統計，瀏覽官方公告與影片。",
        "アズールプロミリアの観測日記。キボの遭遇と孵化、ガチャ、記憶の開封をサーバー別に集計。公式ニュースや動画も掲載。")+"\">";
    if (f.demo) out += "<meta name=robots content=\"noindex,nofollow\">";
    if (auto icon = PortraitUrl(f, 500023); !icon.empty()) out += "<link rel=icon href=\"" + icon + "\">";
    out += "<link rel=stylesheet href=\"/assets/kibo.css?v=" + web::StyleRevision() + "\">"
           "<script defer src=\"/assets/motion.js?v="+web::MotionRevision()+"\"></script></head><body id=top";
    if (f.directory || f.hasArt) {
        // CSS loads just the selected illustration, keeping the other scenes off the wire.
        const auto root="https://azurpromilia.jp/world-note/"s;
        out+=" style=\"";
        if (f.hasArt) out+="--winter:url('"+f.artOrigin+"/art/winter.webp');--sky:url('"+
            f.artOrigin+"/art/sky.webp');--paper:url('"+f.artOrigin+"/art/paper.webp');";
        else out+="--winter:url('"+string(web::artworkHost)+"/img/kv/main.webp');";
        if (f.directory) out+="--city:url('"+root+"fleece-city-scenery.webp');--lake:url('"+root+
            "fishing-pier.webp');--oak:url('"+root+"wolf-god.webp');--woods:url('"+root+
            "nono-wriggle.webp');--valley:url('"+root+"sprout-valley-scenery.webp');";
        out+="\"";
    }
    out += " class=\"" + string(f.directory ? "illustrated " : "") + (news ? "articles"s : home ? (f.page==2 ? "front second"s : "front"s) : !f.book.empty() ? "article guidebook"s : f.notices ? "article notices"s : "article "s+string(TopicPath(f.source)+1)) +
           (f.demo ? " example" : "") + "\">";
    out+="<a class=skip href=#view>"+say("跳到内容","跳到內容","本文へ")+"</a>"
        "<input id=wide class=sr type=checkbox aria-label=\""+say("宽屏阅读","寬螢幕閱讀","ワイド表示")+
        "\"><div class=read-track aria-hidden=true></div><a class=rise href=#top aria-label=\""+
        say("回到顶部","回到頂部","先頭へ")+"\">"+Icon(Glyph::ArrowUp)+"</a>";
    auto shortcut=[&](const string& url, Glyph glyph, const string& text, bool selected=false) {
        return "<a href=\""+url+"\" aria-label=\""+text+"\" title=\""+text+"\""+
               (selected ? " aria-current=location" : "")+">"+
               Icon(glyph)+"<span>"+text+"</span></a>";
    };
    out+="<div class=dock><details><summary aria-label=\""+say("阅读工具","閱讀工具","閲覧ツール")+"\">"+
        Icon(Glyph::Menu)+"</summary><div>"+
        shortcut(FrontUrl(f)+"#view",Glyph::House,say("首页","首頁","ホーム"),home && f.page!=2)+
        shortcut(EditionUrl(f,2)+"#archive",Glyph::CalendarDays,say("日历","日曆","カレンダー"),home && f.page==2)+
        shortcut(AtlasUrl(f),Glyph::PawPrint,say("图鉴","圖鑑","図鑑"),!f.book.empty() && f.book!="guides")+
        shortcut(AtlasUrl(f,"guides"),Glyph::BookOpen,say("攻略","攻略","攻略"),f.book=="guides")+
        shortcut(NewsUrl(f)+"#films",Glyph::Film,say("影像","影片","動画"),news)+
        "</div></details>";
    if (!f.book.empty()) out+="<button type=button class=quick-find popovertarget=atlas-finder>"+
        Icon(Glyph::Compass)+say("查找","查找","検索")+"</button>";
    else out+="<a class=quick-find href=\""+AtlasUrl(f,"all")+"\">"+Icon(Glyph::Compass)+
              say("查找","查找","検索")+"</a>";
    out+="</div>";
    if (f.demo) out += "<div class=demo-label>"+
        say("模拟数据 · 不计入玩家统计","模擬資料 · 不計入玩家統計","サンプル・実際の集計には含まれません")+"</div>";
    if (home) {
        out+="<div id=body-wrap class=page><header id=page-header class=not-top-img>"+NavBar(f,true,false)+"</header>";
        if (f.page!=2) out+=Landscape(f);
        else out+="<section class=archive-cover><div class=chapter-art aria-hidden=true><div class=veil></div>"+
            SkyLights()+"</div><div class=chapter-copy><div class=crumbs><a href=\""+FrontUrl(f)+"#view\">"+
            Icon(Glyph::Compass)+SiteName(say)+"</a>"+Icon(Glyph::ArrowRight)+"<span>"+Icon(Glyph::CalendarDays)+
            Realm(f)+"</span></div><h1>"+say("观测日历","觀測日曆","観測カレンダー")+"</h1></div>"+Tide()+"</section>";
        return out;
    }
    const int source=f.notices ? 14 : news ? 0 : f.source;
    const auto name=!f.book.empty() ? AtlasTitle(say) : f.notices ? NoticeTitle(say) : news ? BulletinTitle(say) : TopicTitle(say,source);
    const auto title=!heading.empty() ? section : f.notices ? say("社区封禁报告","社群封禁報告","アカウント利用停止の集計") :
        news ? say("版本动态、活动与开发报告","版本動態、活動與開發報告","アップデート・イベント・開発便り") :
        source==3 || source==-5 || source==9 || IsRewardSource(source) ? Headline(say,source) : Scope(f);
    const auto picture=f.directory ? ChapterPicture(f.book,source) : string{};
    const auto scene=f.directory ? ";--chapter-image:url('"+picture+"')" : ""s;
    out+="<div id=body-wrap class=post style=\"--efu-main:"+Palette(source)+CoverTones(source)+scene+
        "\"><header id=page-header class=post-bg>"+NavBar(f,false,news);
    const auto glyph=!f.book.empty() ? Glyph::BookOpen : f.notices ? Glyph::Radio : news ? Glyph::Megaphone : IsHatchSource(source) ? Glyph::Egg :
        source==12 ? Glyph::Sparkles : source==13 ? Glyph::Gem : Glyph::PawPrint;
    out+="<div class=chapter-art aria-hidden=true>";
    if (f.directory) out+="<img id=post-cover alt=\"\" fetchpriority=high src=\""+picture+"\">";
    out+="<div class=veil></div>"+SkyLights()+"</div><div class=chapter-copy>"
        "<div class=crumbs><a href=\""+FrontUrl(f)+"#view\">"+Icon(Glyph::Compass)+
        SiteName(say)+"</a>"+Icon(Glyph::ArrowRight)+"<span>"+Icon(glyph)+name+"</span></div>"
        "<h1>"+title+"</h1><div class=chapter-meta><span>"+Icon(Glyph::MapPin)+Realm(f)+"</span>";
    if (!news && f.book.empty()) out+="<span class=post-meta-date>"+Icon(Glyph::CalendarDays)+Range(f)+"</span>";
    out+="<a class=to-story href=#view>"+Icon(Glyph::ChevronDown)+
        (!f.book.empty() ? AtlasTitle(say) : news ? BulletinTitle(say) : say("选择统计范围","選擇統計範圍","集計範囲"))+
        "</a></div></div>"+Tide()+"</header>";
    return out+"<main class=layout id=content-inner><div id=post><article class=\"post-content article-container\">"
               "<div class=report-data>";
}

string ProfileCard(const Filter& f) {
    const Words say{f};
    return "<div class=\"card-widget card-info\"><div class=card-content>"
        "<div class=\"card-info-avatar is-center\"><div class=top-group><div id=sayhi class=sayhi>"+
        Realm(f)+"</div></div></div><div class=avatar>"+Portrait(f,500020,116,true)+
        "</div><div class=description>"+
        say("今天在星原遇见了谁？去图鉴里看看它的出现记录吧","今天在星原遇見了誰？去圖鑑裡看看牠的出現紀錄吧",
            "今日の出会いをキボ図鑑で確かめよう")+
        "</div><div class=bottom-group><div class=left><div class=name>"+SiteName(say)+"</div><div class=desc>"+
        say("蓝色星原玩家观测站","藍色星原玩家觀測站","キボの観測日記")+"</div></div>"
        "<div class=\"social-icons is-center\"><a class=social-icon aria-label=\""+
        say("物种图鉴","物種圖鑑","キボ図鑑")+"\" href=\""+AtlasUrl(f)+"\">"+
        Icon(Glyph::PawPrint)+"</a></div></div></div></div>";
}

string Footer(const Filter& f, bool data) {
    const Words say{f};
    string out="<footer id=footer><div id=footer_deal>";
    for (auto [source,glyph] : {std::pair{3,Glyph::PawPrint},std::pair{-5,Glyph::Egg},
                              std::pair{0,Glyph::ArrowUp},std::pair{12,Glyph::Sparkles},std::pair{13,Glyph::Gem}}) {
        if (!source) {
            out+="<a id=footer_mini_logo class=footer_mini_logo href=#top aria-label=\""+
                say("回到顶部","回到頂部","先頭へ")+"\">"+Portrait(f,500023,76,true)+"</a>";
        } else {
            const auto name=source==3 ? say("野外","野外","野外") : source==-5 ? say("孵化","孵化","孵化") :
                source==12 ? say("抽卡","抽卡","ガチャ") : say("记忆","記憶","記憶");
            out+="<a class=deal_link href=\""+Url(TopicFilter(f,source))+"\" aria-label=\""+
                TopicTitle(say,source)+"\" title=\""+TopicTitle(say,source)+"\">"+Icon(glyph)+"<span>"+name+"</span></a>";
        }
    }
    out+="</div><div id=st-footer>";
    auto group=[&](const string& name) { out+="<div class=footer-group><h3 class=footer-title>"+name+"</h3>"; };
    auto item=[&](const string& url,const string& name) { out+="<a class=footer-item href=\""+url+"\">"+name+"</a>"; };
    group(SiteName(say));
    item(FrontUrl(f)+"#view",say("全部专题","全部專題","テーマ一覧"));
    item(EditionUrl(f,2)+"#archive",say("观测日历","觀測日曆","観測カレンダー"));
    item(AtlasUrl(f),AtlasTitle(say));
    if (!f.demo) item(NoticesUrl(f),NoticeTitle(say));
    item(FrontUrl(f)+"#about",say("统计说明","統計說明","集計方法"));
    out+="</div>";
    group(BulletinTitle(say));
    item(NewsUrl(f)+"#view",say("公告与活动","公告與活動","ニュースとイベント"));
    item(NewsUrl(f)+"#films",say("官方影像","官方影片","公式動画"));
    item(NewsUrl(f)+"#resources",say("相关资料","相關資料","関連資料"));
    out+="</div>";
    group(say("图鉴与工具","圖鑑與工具","図鑑とツール"));
    item(AtlasUrl(f,"kibo"),say("奇波图鉴","奇波圖鑑","キボ図鑑"));
    item(AtlasUrl(f,"map"),say("互动地图","互動地圖","マップ"));
    item(AchievementUrl(f,true),say("成就清单","成就清單","実績リスト"));
    item(AtlasUrl(f,"tools"),say("实用工具","實用工具","ツール"));
    item(GuideToolUrl(f,"shops"),say("商店限购","商店限購","購入制限"));
    item(GuideToolUrl(f,"routine"),say("日课与体力","日課與體力","日課と原初の潮"));
    out+="</div></div><div id=footer-bar><div class=footer-bar-links><div class=footer-bar-left>"+SiteName(say)+
         " · "+say("玩家社区统计 · 非官方","玩家社群統計 · 非官方","コミュニティ集計・非公式")+
         "</div><div class=footer-bar-right>";
    if (data) out+="<a class=footer-bar-link href=\""+Url(f,{},true)+"\">"+
        say("查看汇总数据","查看彙總資料","集計データ")+"</a>";
    out+=Credit("Solitude © everfu · Apache-2.0");
    return out+"</div></div></div></footer></div></body></html>";
}

string Related(const Filter& f) {
    const Words say{f};
    string out = "<section class=related><h2>"+say("继续浏览","繼續瀏覽","他の集計")+"</h2><div>";
    for (int source : {3, -5, 12, 13}) {
        if (string_view(TopicPath(f.source)) == TopicPath(source)) continue;
        out += "<a href=\""+Url(TopicFilter(f,source))+"\"><strong>"+TopicTitle(say,source)+
               " ↗</strong><span>"+TopicCaption(say,source)+"</span></a>";
    }
    return out+"</div></section>";
}

string Contents(const Filter& f, bool news, bool hasResults) {
    const Words say{f};
    const bool draws=IsRewardSource(f.source);
    const bool memory=f.source==13;
    string out;
    out += "<nav class=chapters aria-label=\""+say("本页目录","本頁目錄","目次")+
           "\"><a href=#view>"+(news ? BulletinTitle(say) : say("筛选","篩選","絞り込み"))+"</a>";
    if (!f.book.empty()) {
        out += "<a href=#entries>" + AtlasTitle(say) + "</a><a href=#sources>" +
            say("资料来源","資料來源","資料の出典") + "</a></nav>";
        return out;
    }
    if (f.notices) {
        if (hasResults) out+="<a href=#timing>"+say("收到通知","收到通知","通知の時間帯")+
            "</a><a href=#duration>"+say("期限与理由","期限與理由","期間と理由")+
            "</a><a href=#features>"+say("功能记录","功能記錄","機能の記録")+"</a>";
        return out+"<a href=#about>"+say("统计说明","統計說明","集計方法")+"</a></nav>";
    }
    if (news) {
        out+="<a href=#films>"+say("官方影像","官方影片","公式動画")+"</a><a href=#resources>"+
             say("相关资料","相關資料","関連資料")+"</a></nav>";
        return out;
    }
    if (draws) {
        out+="<a href=#banners>"+(memory ? say("记忆种类","記憶種類","記憶の種類") :
             say("卡池对比","卡池對比","ガチャ別"))+"</a><a href=#draws>"+
             (memory ? say("拆封结果","拆封結果","開封結果") : say("抽卡结果","抽卡結果","結果"))+"</a>";
        if (hasResults) out+="<a href=#items>"+(memory ? say("灵子","靈子","アニマ") :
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
        if (f.source==9) out+="<a href=#field>"+say("击败与新增","擊敗與新增","討伐と新発見")+"</a>";
        out+="<a href=#grades>"+say("资质","資質","資質")+"</a><a href=#rainbow>"+
            say("彩色词条","彩色詞條","虹色因子")+"</a>";
        if (f.source==-5) out+="<a href=#eggs>"+say("查蛋","查蛋","卵の検索")+"</a>";
        out+="<a href=#trend>"+say("每日趋势","每日趨勢","日別")+"</a>";
    }
    if (HasAcquisition(f.source)) out+="<a href=#talents>"+say("家园天赋","家園天賦","ホーム才能")+"</a>";
    if (HasAcquisition(f.source) || f.source==3)
        out+="<a href=#labor>"+say("工种评分","工種評分","作業評価")+"</a>";
    if (HasTimeline(f.source)) out += "<a href=\"#clock\">"+say("分时对比","分時對比","時間帯別")+"</a>";
    if (!draws) out+="<a href=#species>"+say("物种图鉴","物種圖鑑","キボ図鑑")+"</a>";
    out+="<a href=#about>"+say("统计说明","統計說明","集計方法")+"</a></nav>";
    return out;
}

struct AdjacentPage {
    string url,headline;
    string illustration;
};
using Bookmarks=std::array<AdjacentPage,2>;
string ArticleEnd(const Filter& f, bool news=false, bool hasResults=false, const Bookmarks& adjacent={}) {
    const Words say{f};
    const int topics[]={3,-5,12,13,0,14};
    const int total=f.demo ? 5 : 6;
    int index=f.notices ? 5 : 4;
    if (!news && !f.notices) for (int i=0;i<4;++i)
        if (string_view(TopicPath(f.source))==TopicPath(topics[i])) index=i;
    auto advance=[&](int step) {
        const auto& sibling=adjacent[step>0];
        const bool manual=!sibling.url.empty();
        const int target=topics[(index+step+total)%total];
        const auto url=manual ? sibling.url : target==14 ? NoticesUrl(f) : target ? Url(TopicFilter(f,target)) : NewsUrl(f);
        const auto label=step>0 ? say("下一篇","下一篇","次の記事") : say("上一篇","上一篇","前の記事");
        auto image=f.directory ? "<img class=cover alt=\"\" loading=lazy fetchpriority=low src=\""+(manual?sibling.illustration:string(Illustration(target)))+"\">" : ""s;
        return "<div class="+string(step>0 ? "next-post" : "prev-post")+"><a href=\""+url+"\">"+
            image+"<div class=pagination-info><div class=label>"+label+"</div><div class=info>"+
            (manual ? sibling.headline:Headline(say,target))+"</div></div></a></div>";
    };
    return "</div></article><nav id=pagination class=pagination-post>"+advance(-1)+advance(1)+
        "</nav></div><aside id=aside-content class=aside-content>"+ProfileCard(f)+
        "<div class=sticky_layout><div class=card-widget id=card-toc><div class=item-headline>"+
        Icon(Glyph::BookOpen)+"<span>"+say("目录","目錄","目次")+"</span></div><div class=toc-content>"+
        Contents(f,news,hasResults)+"</div></div></div></aside></main>"+Footer(f,!news && !f.notices && f.book.empty());
}

string Opening(const Stats& stats) {
    const auto& f = stats.filter;
    const Words say{f};
    const bool draws=IsRewardSource(f.source);
    auto out = Masthead(f,false);
    out+="<div class=control-sheet><details class=contents-mobile><summary>"+Icon(Glyph::BookOpen)+
        say("本页目录","本頁目錄","目次")+"</summary>"+Contents(f,false,stats.draws.total.pulls!=0)+"</details>";
    out += "<section id=view class=filters aria-label=\""+say("选择统计范围","選擇統計範圍","集計範囲")+"\">";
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
    out += "<div class=\"segment realms\" role=group aria-label=\""+say("服区","服區","サーバー")+"\">";
    for (const char* code : {"jp", "cn", "global"}) {
        auto next = f;
        next.region = code;
        next.page = 1;
        if (f.day == stats.lastClosedDay) next.day.clear();
        out += Choice(next, Realm(next), f.region == code);
    }
    out += "</div><form action=\"#view\" method=get class=cal>";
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
    if (!draws) out += "<p class=muted>" + say(
        "今天提前上传的奇波记录，次日 04:00 后才计入公开统计。同一份日报更新后只计最新版。",
        "今天提前上傳的奇波紀錄，次日 04:00 後才計入公開統計。同一份日報更新後只計最新版。",
        "当日の先行送信分は翌日 04:00 以降に公開されます。同じ日報は最新版のみを集計します。") + "</p>";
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
        Realm(f)+"</strong><h2>"+SourceName(f)+"</h2><span class=range>"+Range(f)+"</span></div></div>";
    out += "</div><div class=\"segment source\" role=group aria-label=\""+say("来源","來源","入手経路")+"\">";
    if (hatch) {
        for (int source : {-5, -6, -7})
            out += Choice(target(source), SourceName(target(source)), f.source == source);
        if (f.source == -5)
            out += "<a href=\"#eggs\" class=text-link>"+say("查蛋与物种","查蛋與物種","卵・キボの検索")+" ↓</a>";
    } else {
        for (int source : {3, -2, 10})
            out += Choice(target(source), SourceName(target(source)), f.source == source);
        out += Choice(target(9), say("击败与新增","擊敗與新增","討伐と新発見"), f.source == 9, "field");
        out += Choice(target(-4), SourceName(target(-4)), f.source == -4);
        out += "<details class=precise";
        if (f.source != 3 && f.source != 10 && f.source != 9 && f.source != -2 && f.source != -4) out += " open";
        out += "><summary>"+say("查看记录明细","細分來源","詳細な入手経路")+"</summary><div class=segment>";
        for (int source : {8,7,5,1,4,0,-1,11}) {
            if (source==11 && f.source!=11) continue;
            out += Choice(target(source), SourceName(target(source)), f.source == source);
        }
        out += "</div></details>";
    }
    out += "</div></section><div class=scope><strong class=\"region " + f.region + "\">" +
           Realm(f) + "</strong><h2>" + SourceName(f) + "</h2>";
    if (f.species) {
        auto reset = f;
        reset.species = 0;
        reset.page = 1;
        reset.q.clear();
        out += "<a class=selected href=\"" + Url(reset, "view") + "\" aria-label=\"" +
            say("清除物种筛选，查看全部","清除物種篩選，查看全部","キボの絞り込みを解除") + "\">" +
            Portrait(f, f.species, 34) + Name(f, f.species) + (Find(f.species) ? " · " + to_string(f.species) : "") + "　×</a>";
    } else {
        out += "<a class=text-link href=\"#species\">"+say("选物种","選物種","キボを選ぶ")+" ↓</a>";
    }
    out += "<span class=range>" + Range(f) + "</span></div></div>";
    return out;
}

string Empty(string_view label, string_view text) {
    return "<div class=empty>"+Icon(Glyph::BookOpen)+"<div><strong>" + Escape(label) +
        "</strong><p>" + Escape(text) + "</p></div></div>";
}

string PanelTitle(string_view title, string_view caption) {
    return "<div class=panel-title><h2>"+Escape(title)+"</h2><span>"+Escape(caption)+"</span></div>";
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
    const bool paired=source==-5;
    if (!paired && source!=3 && source!=8 && source!=9 && source!=11 && source!=5) return {};
    const auto n=paired ? Hatched(c) : Specials(c);
    if (!n) return {};
    const auto basis=paired ? say(" / 已配对孵化"," / 已配對孵化"," / 卵判明分") :
        say(" / 本组特殊"," / 本組特殊"," / 特殊全体");
    const auto title=paired ? say("按蛋看孵化结果","按蛋看孵化結果","卵ごとの孵化結果") :
        say("本组特殊奇波的构成","本組特殊奇波的構成","特殊キボの内訳");
    string out="<div class=study-heading><h2>"+title+"</h2></div><p class=note>"+
        (paired ? say("分母为能配对原蛋的全部孵出结果。比较蛋种或词缀时，请分别筛选。含闪光与各类型有重叠。",
            "分母為能配對原蛋的全部孵出結果。比較蛋種或詞綴時，請分別篩選。含閃光與各類型有重疊。",
            "元の卵が判明した全孵化が分母です。卵や特性は個別に絞り込めます。閃光ありは種類別と重複します。") :
            say("只统计这一组特殊记录。没有全部普通刷新数，不能由此计算野外刷新出特殊奇波的概率。含闪光与各类型有重叠。",
            "只統計這一組特殊紀錄。沒有全部普通刷新數，不能由此計算野外刷新出特殊奇波的機率。含閃光與各類型有重疊。",
            "特殊キボの記録だけが分母です。通常出現の総数がなく、特殊キボの出現確率は算出できません。閃光ありは種類別と重複します。"))+"</p>";
    string rows=FrequencyRow(say,say("含闪光","含閃光","閃光あり")+basis,Shiny(c),n);
    if (paired) rows=FrequencyRow(say,say("特殊","特殊","特殊")+basis,Specials(c),n)+rows;
    for (int i:{1,4,2,3,5}) if (c.counts[i]) rows+=FrequencyRow(say,say.Kind(i)+basis,c.counts[i],n);
    return out+FrequencyGuide(say,rows);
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
    const Words say{s.filter};
    const auto& c = s.total;
    const auto n = Hatched(c);
    const auto& f = s.filter;
    string out = "<section class=\""s + (n >= 10'000'000 ? "overview big" : "overview") +
        ("\" aria-label=\"" + say("孵化结果概况","孵化結果概況","孵化の内訳") + "\">");
    auto stat = [&](string_view label, string_view color, int pet, Number count, string_view subtitle) {
        return "<div class=\"metric " + string(color) + "\"><h3>" + string(label) +
            "</h3>" + Portrait(f, pet, 75) + "<p>" + (c.reports ? Format(count) : "—"s) + ("<small> " + say("只","隻","匹") + "</small></p><span>") +
            (c.reports ? string(subtitle) : say("还没有可公开的样本","還沒有可公開的樣本","公開できるサンプルはまだありません")) + "</span></div>";
    };
    const auto share = [&](Number count) { return (say("占本组","占本組","このグループの") + " ") + Ratio(count, n); };
    out += stat(f.source == -7 ? say("推定孵出","推定孵出","孵化と推定") : say("本组孵出","本組孵出","孵化数"), "blue", 500023, n, (say("来自","來自","日報") + " ") + Format(c.active) + (" " + say("份日报","份日報","件の集計")));
    out += stat(say("无变种","無變種","変種なし"), "aqua", 500147, c.counts[0], share(c.counts[0]));
    out += stat(say("特殊奇波","特殊奇波","特殊キボ"), "lilac", 500185, Specials(c), share(Specials(c)));
    out += stat(say("其中带闪光","其中帶閃光","うち閃光あり"), "amber", 500005, Shiny(c), share(Shiny(c)) + (" " + say("· 合计三种闪光","· 合計三種閃光","・閃光 3 種の合計")));
    out += "</section>";
    // Keep Stars426's #382 small-sample cue separate from the report publication floor.
    if (n && n < 10) {
        out += "<p class=small-sample>" + Icon(Glyph::BookOpen) +
            say("本组只有","本組只有","このグループは") + " " + Format(n) + " " +
            say("只，孵化占比容易波动","隻，孵化佔比容易波動","匹のみ。孵化の割合は変動しやすいです") + "</p>";
    }
    out += "<p class=note>";
    if (f.source == -5) {
        if (!n)
            out+=say("当前筛选没有已配对的孵化记录。可更换日期或清除筛选。","目前篩選沒有已配對的孵化紀錄。可更換日期或清除篩選。","この条件で元の卵が判明した孵化記録はありません。期間や絞り込みを変更してください。");
        else if (f.affix == -2)
            out+=say("这里包含所选原蛋的全部词缀。比较闪光占比时，请分开查看不同组合。",
                "這裡包含所選原蛋的全部詞綴。比較閃光佔比時，請分開查看不同組合。",
                "対象の卵を特性で絞らず集計しました。閃光の割合は特性別に比較できます。");
        else if (f.affix < 0)
            out += say("已确认原蛋，未能读到完整词缀，不能视为无词缀","已確認原蛋，未能讀到完整詞綴，不能視爲無詞綴","元の卵は判明していますが、一部の特性が未取得です。特性なしとは区別します");
        else
            out += say("仅统计词缀组合完全相同的蛋，闪光包含单闪光、异色闪光和星彩闪光","僅統計詞綴組合完全相同的蛋，閃光包含單閃光、異色閃光和星彩閃光","同じ特性の組み合わせだけを集計します。閃光には通常の閃光、色違い閃光、星彩閃光を含みます");
        if (f.species) out += say("。已限物种，分母只含该物种","。已限物種，分母只含該物種","。種を絞り込んでいるため、分母もこの種のみです");
        out += ("　<a href=\"#modifiers\" class=text-link>" + say("比较蛋词缀 ↓","比較蛋詞綴 ↓","卵の特性を比べる ↓") + "</a>");
    } else if (f.source == -6) {
        out += say("有孵化回执，尚未确认具体原蛋。旧版记录可能只有特殊奇波，不用于估算蛋种概率","有孵化回條，尚未確認具體原蛋。舊版紀錄可能只有特殊奇波，不用於估算蛋種機率","孵化通知を確認しましたが、元の卵は不明です。旧版の記録は特殊キボに限られる場合があり、卵別の確率計算から除きます");
    } else {
        out += say("只有入仓信息，缺少孵化回执。推定样本不计入已确认的孵化结果","只有入倉資訊，缺少孵化回條。推定樣本不計入已確認的孵化結果","倉庫への追加のみを確認しました。孵化通知のない推定サンプルは確定分と分けます");
    }
    return out + "</p>";
}

string Overview(const Stats& s) {
    const Words say{s.filter};
    const auto& f = s.filter;
    const auto& c = s.total;
    auto num = [](const Counts& x) { return x.reports ? Format(Specials(x) + x.counts[0]) : "—"; };
    auto detail = [&](const Counts& x) {
        if (!x.reports) return say("还没有可公开的样本","還沒有可公開的樣本","公開できるサンプルはまだありません");
        const auto n=Format(x.reports), with=Format(x.active);
        if (!x.active) return n + say(" 份日报均未记录到"," 份日報均未記錄到"," 件の日報で記録なし");
        if (x.active==x.reports) return n + say(" 份日报均有记录"," 份日報均有記錄"," 件すべての日報に記録あり");
        return n + say(" 份日报中有 "," 份日報中有 "," 件の日報のうち ") + with +
            say(" 份记录到"," 份記錄到"," 件に記録あり");
    };
    const auto peak = std::max({Specials(s.observed), Specials(s.caught), Specials(s.allDefeats)+s.allDefeats.counts[0]});
    string out = "<section class=\""s + (peak >= 10'000'000 ? "overview big" : "overview") +
                 ("\" aria-label=\"" + say("特殊奇波概况","特殊奇波概況","特殊キボの内訳") + "\">");
    auto card = [&](string_view label, const Counts& x, int source, int pet, string_view color) {
        auto next = f;
        next.source = source;
        if (source == -4) next.rank = -1;
        next.page = 1;
        return "<a class=\"metric " + string(color) + "\" href=\"" + Url(next, "view") + "\"" +
            (source == f.source ? " aria-current=true" : "") + "><h3>" + Escape(label) + "</h3>" +
            Portrait(f, pet, 75) + "<p>" + num(x) + ("<small> " + say("只","隻","匹") + "</small></p><span>") + detail(x) + "</span></a>";
    };
    out += card(say("发现特殊奇波","發現特殊奇波","特殊キボの発見"), s.observed, 3, 500020, "blue");
    out += card(say("抓到特殊奇波","抓到特殊奇波","特殊キボの捕獲"), s.caught, -2, 500002, "aqua");
    out += card(say("击败总数","擊敗總數","討伐合計"), s.allDefeats, 10, 500185, "lilac");
    out += card(say("新增特殊奇波","新增特殊奇波","特殊キボの新発見"), s.respawns, 9, 500005, "amber");
    out += "</section>";
    const auto caught=Specials(s.caught), scanned=Specials(s.observed);
    if (s.field.recovered>0 && scanned>=s.field.recovered) {
        out+="<section class=catch-gap><h3>"+say("发现记录","發現紀錄","発見の内訳")+"</h3><p>"+
            say("地图与现场","地圖與現場","マップ・現地")+" <b>"+Format(scanned-s.field.recovered)+"</b> ＋ "+
            say("确认捕捉补记","確認捕捉補記","捕獲確認で補完")+" <b>"+Format(s.field.recovered)+"</b> ＝ "+
            say("发现","發現","発見")+" <b>"+Format(scanned)+"</b></p><small>"+
            say("同份日报中，同种同类型只补差额。补记不算新增，也不重复计入抓到的数量。",
                "同份日報中同種同類型只補差額。補記不算新增，也不重複計入捕捉。",
                "同じ日報・種類・タイプの不足分のみ補完。新発見には含めず、捕獲数も増えません。")+"</small></section>";
    }
    if (caught>scanned && s.observed.reports && s.caught.reports) {
        out+="<section class=catch-gap><h3>"+say("为什么抓到的比扫到的多？","為什麼抓到的比掃到的多？","捕獲数が検出数より多い理由")+"</h3><p>"+
            say("地图按点位和轮次计数，捕捉按入仓个体计数。两次扫描之间就被抓走的奇波，可能只留下捕捉记录。","掃描按地點與輪次計數，捕捉按入倉個體計數。掃描間隔內抓到的奇波可能只有捕捉紀錄。","検出は地点と出現回、捕獲は入手個体ごとに集計。スキャンの間に捕獲した個体は捕獲だけに残る場合があります。")+"</p>";
        const auto confirmed=Specials(s.confirmedCatches);
        if (s.confirmedCatches.reports && caught>=confirmed) {
            out+="<p>"+say("游戏确认捕捉","遊戲確認捕捉","捕獲通知あり")+" <b>"+Format(confirmed)+"</b> · "+
                say("按入仓判断","依入倉判斷","入手から推定")+" <b>"+Format(caught-confirmed)+"</b> · "+
                say("捕捉比扫描多","捕捉比掃描多","捕獲と検出の差")+" <b>"+Format(caught-scanned)+"</b></p>";
        }
        auto gaps=s.field.captureGaps;
        std::sort(gaps.begin(),gaps.end(),[](const auto& a,const auto& b){
            if (a.caught-a.seen!=b.caught-b.seen) return a.caught-a.seen>b.caught-b.seen;
            return std::tie(a.species,a.kind)<std::tie(b.species,b.kind);
        });
        if (!gaps.empty()) {
            out+="<div class=gap-rows>";
            for (const auto& g:gaps) {
                auto detailFilter=f;
                detailFilter.source=f.species==g.species && f.source==-2 ? 3 : -2;
                detailFilter.species=g.species;
                detailFilter.page=1;
                detailFilter.q.clear();
                out+="<a href=\""+Url(detailFilter,"view")+"\"><strong>"+Escape(Name(f,g.species))+" · "+say.Kind(g.kind)+
                    "</strong><span>"+say("扫到","掃到","検出")+" "+Format(g.seen)+"　"+say("抓到","抓到","捕獲")+" "+Format(g.caught)+"</span></a>";
            }
            out+="</div><small>"+say("只列捕捉较多的物种和类型，最多 12 项。汇总不能逐只配对，也不能计算捕获率。","只列捕捉較多的物種與類型，最多 12 項。彙總不能逐隻配對或計算捕獲率。","捕獲が多い組み合わせを最大 12 件表示。個体の照合や捕獲率の算出はできません。")+"</small>";
        }
        out+="</section>";
    }
    out+="<p class=note>"+say("新增已计入发现。击败按已确认死亡的野外奇波计数，不区分攻击方式。各项分别统计，不能相加。","新增已計入發現。擊敗按已確認死亡的野外奇波計數，不區分攻擊方式。各項不能相加。","新発見は発見の内数です。討伐は攻撃方法を問わず死亡確認した野外キボを集計します。各項目は合算できません。")+"</p>";
    if (c.reports) {
        const auto volume = f.source == 10 ? Hatched(c) : Specials(c);
        out += "<div class=context><strong>" + Scope(f) + "</strong>";
        if (f.source == 10) out += ("<span>" + say("普通","普通","通常") + " ") + Format(c.counts[0]) + (" " + say("只","隻","匹") + "</span>");
        out += ("<span>" + say("特殊","特殊","特殊") + " ") + Format(Specials(c)) +
            (" " + say("只","隻","匹") + "</span><span>" + say("平均每份","平均每份","日報あたり") + " ") + Decimal(Percent(volume, c.reports) / 100, 2) +
            (" " + say("只","隻","匹") + "</span><span>") + Format(c.reports - c.active) + (" " + say("份没有这项记录","份沒有這項紀錄","件は該当記録なし") + "</span></div>");
    }
    out += "<p class=note>";
    if (f.source == 3) out += say("地图和现场看见同一只，只记一次。没抓也算，能确认的新一轮刷新另计","地圖和現場看見同一只，只記一次。沒抓也算，能確認的新一輪刷新另計","マップと現地で同じ個体を見ても 1 匹です。未捕獲も対象にし、新しい出現を確認できた場合は別に数えます");
    else if (f.source == 7 || f.source == 10) out += say("只计大地图上确实死亡的奇波，不限击败者。副本、标记消失、放生和单纯造成伤害都不计入","只計大地圖上確實死亡的奇波，不限擊敗者。副本、標記消失、放生和單純造成傷害都不計入","フィールドで死亡を確認できたキボを、倒した人に関係なく集計します。ダンジョン、マーカーの消失、放逐、ダメージだけの記録は除きます");
    else if (f.source == 8) out += say("初次调查期间发现的特殊奇波，新版按每张地图前两轮合计。上线的时间不同，看到的首批也可能不同","首輪完整掃描中已經出現的特殊奇波。上線的時間不同，看到的首批也可能不同","初回の全体スキャンで見つかった特殊キボです。ログインの時刻によって最初に見える個体は異なります");
    else if (f.source == 9) out += say("每张地图完成两轮首扫后，首次发现的特殊奇波计为新增，挂机也算。发现时刻不等于生成时刻，旧版保留原判定。","每張地圖完成兩輪首掃後，首次發現的特殊奇波計為新增，掛機也算。發現時間不等於生成時間，舊版保留原判定。","各マップを2周した後の新発見を集計します。放置中も含み、発見時刻は出現時刻とは限りません。旧版は当時の判定です。");
    else if (f.source == 11) out += say("包括未分批记录和捕捉补记。已计入发现，无法确定属于首轮还是新增","包含舊版紀錄及捕捉補記，已計入發現，不判定刷新批次","旧版の記録と捕獲による補完分を含みます。発見に含め、出現回は特定しません");
    else if (f.source == -1) out += say("统计所有新增入仓的特殊奇波，之后放生仍计入","統計所有新增入倉的特殊奇波，之後放生仍計入","新たに倉庫に入った特殊キボを集計します。後で逃がした個体も含みます");
    else if (f.source == 0) out += say("已确认入仓，现有信息还不能确定如何获得","已確認入倉，現有資訊還不能確定如何獲得","倉庫に追加されましたが、入手経路はまだ特定できません");
    else if (f.source < -1) out += say("捕捉总数包含游戏回执和按入仓信息判断的捕捉。同一只只算一次，孵化另算","合計包含確認和推定，打開細分來源可分別查看","確定分と推定分の合計です。入手経路の内訳で個別に確認できます");
    else if (f.source == 4) out += say("已核实通过其他途径获得的奇波，如初始伙伴","已覈實透過其他途徑獲得的奇波，如初始夥伴","初期パートナーなど、他の経路で入手を確認したキボです");
    else if (f.source >= 5) out += say("只统计能核对到对应获得记录的特殊奇波","只統計能覈對到對應獲得紀錄的特殊奇波","対応する入手記録と照合できた特殊キボに限ります");
    else out += say("依据新增时的捕捉信息推定来源，之后放生仍计入","依據新增時的捕捉資訊推定來源，之後放生仍計入","追加時の捕獲情報から入手経路を推定します。後から逃がしても集計に含みます");
    out += ("　<a class=text-link href=\"#about\">" + say("这四个数怎么算？","這四個數怎麼算？","4 項目の数え方") + "</a></p>");
    return out;
}

constexpr std::array deathBands{"0", "1–9", "10–49", "50–99", "100–299", "300+"};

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

string RenewalCohorts(const Words& say, const FieldStats& field) {
    const std::array timeBands{say("不足 15 分","不足 15 分","15 分未満"), say("15–59 分","15–59 分","15～59 分"), say("1–3 小时内","1–3 小時內","1 時間以上 3 時間未満"), say("3 小时及以上","3 小時及以上","3 時間以上")};
    string out = ("<details class=study-more><summary>" + say("按观察时长和死亡数量比较","按觀察時長和死亡數量比較","観測時間と死亡数で比較") +
            "</summary>\n<p class=note>" +
            say("每格显示有新增的日报比例、符合条件的份数和可比较的总份数。横向表示观察到的击败数，纵向表示首扫后的观察时间。","每格顯示有新增的日報比例、符合條件的份數和可比較的總份數。橫向表示目擊死亡隻數，縱向表示首掃後的觀察時間。","各欄は新発見を確認した日報の割合、該当件数、比較対象の総数です。横軸は死亡確認数、縦軸は初回スキャン後の観測時間です。") +
            "</p>\n<table class=cohorts><thead><tr><th>" + say("观察时长","觀察時長","観測時間") + "</th>");
    for (auto label : deathBands) out += "<th>"s + label + (" " + say("只","隻","匹") + "</th>");
    out += ("<th>" + say("该时长合计","該時長合計","時間帯合計") + "</th></tr></thead><tbody>");
    auto cell = [&](string label, const FieldCounts& x) {
        const auto content = x.published ? Fraction(x.reportsWithRenewed, x.reports) : "—"s;
        return "<td data-head=\"" + label + "\">" + content + "</td>";
    };
    for (std::size_t i = 0; i < timeBands.size(); ++i) {
        out += "<tr><th scope=row>"s + timeBands[i] + "</th>";
        for (std::size_t j = 0; j < deathBands.size(); ++j)
            out += cell(deathBands[j] + (" " + say("只","隻","匹")), field.grid[i][j]);
        out += cell(say("该时长合计","該時長合計","時間帯合計"), field.durations[i]) + "</tr>";
    }
    out += ("<tr><th scope=row>" + say("所有时长","所有時長","全時間") + "</th>");
    for (std::size_t j = 0; j < deathBands.size(); ++j)
        out += cell(deathBands[j] + (" " + say("只","隻","匹")), field.deaths[j]);
    out += cell(say("全部","全部","合計"), field.total);
    return out + ("</tr></tbody></table><p class=note>" +
            say("— 表示当日分组未满足公开条件或没有样本。边缘合计单独判定公开条件，隐藏小组不会显示为零。","— 表示當日分組未滿足公開條件或沒有樣本。邊緣合計單獨判定公開條件，隱藏小組不會顯示爲零。","「—」はその日の公開条件に届かないか、記録がないことを示します。合計も個別に公開判定し、非公開の欄はゼロとみなしません。") +
            "</p></details>");
}

string OrderedWindows(const Words& say, const FieldStats& field) {
    string out = ("<section class=\"panel study\" id=windows><div class=study-heading>\n<div><h2>" +
            say("前 15 分钟清理后，接下来 15 分钟呢？","前 15 分鐘清理後，接下來 15 分鐘呢？","最初の 15 分で倒した後、次の 15 分は？") +
            "</h2>\n<p class=note>" +
            say("先按观察到的击败数分组，再看下一段时间里出现新增的比例。每个连续 30 分钟的样本只用一次。","先按目擊死亡隻數分組，再看下一段時間裏出現新增的比例。每個連續 30 分鐘的樣本只用一次。","死亡確認数別に、次の時間帯で新発見を確認した割合を比べます。連続した 30 分の記録は重複して使用しません。") +
            "</p></div>\n<div class=study-clock aria-hidden=true><span>" + say("15 分钟","15 分鐘","15 分") +
            "<br><b>" + say("数死亡","數死亡","死亡数を記録") + "</b></span><i>→</i><span>" + say("15 分钟","15 分鐘","15 分") +
            "<br><b>" + say("看新增","看新增","新発見を確認") + "</b></span></div></div>");
    bool any = false;
    for (std::size_t i = 0; i < field.pairs.size(); ++i) {
        const auto& group = field.pairs[i];
        if (!group.published || !group.pairs) continue;
        any = true;
        const auto share = Ratio(group.withRenewed, group.pairs);
        out += "<div class=pair-entry><div><b>"s + deathBands[i] +
            (" " + say("只","隻","匹") + "</b><small>" + say("来自","來自","日報") + " ") + Format(group.reports) + (" " + say("份日报","份日報","件の集計") + "</small></div><div><div class=locator><div style=\"--share:") +
            Width(group.withRenewed, group.pairs) + "\"></div></div><small>" + Format(group.withRenewed) + " / " +
            Format(group.pairs) + (" " + say("段有新增","段有新增","区間で新発見") + "</small></div><div><strong>") + share +
            ("</strong><small>" + say("共新增","共新增","新発見の合計") + " ") + Format(group.renewed) + (" " + say("只","隻","匹") + "</small></div></div>");
    }
    if (!any) out += Empty(say("还没有足够的完整观察段","還沒有足夠的完整觀察段","観測を完了した区間が不足しています"), say("可试试最近 7 天或 30 天","可試試最近 7 天或 30 天","直近 7 日間または 30 日間でお試しください"));
    return out + ("<p class=note>" +
            say("同一份日报可提供多个观察段。断线、切换地图或观察中断时舍弃未完成的观察段。出现先后只能说明相关性。","同一份日報可提供多個觀察段。斷線、切換地圖或觀察中斷時捨棄未完成的觀察段。出現先後只能說明相關性。","日報 1 件から複数の区間を取得できます。切断やマップ移動などで途切れた区間は除きます。前後関係だけで因果関係は判断できません。") +
            "</p></section>");
}

// Show both sample sizes rather than sorting by the largest difference.
// The control has to come from the same death band on the same public days.
string TargetComparison(const Stats& s) {
    const Words say{s.filter};
    const auto& f = s.filter;
    const auto& list = s.field.focus;
    string out = ("<section class=\"panel study\" id=focus>\n<h2>" +
            say("集中清理一种，会更常刷出同一种吗？","集中清理一種，會更常刷出同一種嗎？","同じ種を集中して倒すと、その種が多く新発見する？") + "</h2>\n<p class=note>" +
            say("前 15 分钟至少目击 10 只死亡，且一种奇波占一半以上，才记为集中清理。对照组选同一天、同一死亡数量档里集中清理其他物种的观察段。","前 15 分鐘至少目擊 10 隻死亡，且一種奇波佔一半以上，才記爲集中清理。對照組選同一天、同一死亡數量檔裏集中清理其他物種的觀察段。","最初の 15 分で 10 匹以上の死亡を確認し、その半数以上が同じ種の区間を対象にします。同じ日、同じ死亡数帯で別の種に集中した区間と比較します。") +
            "</p>");
    if (list.empty())
        return out + Empty(say("暂无可比较的样本","暫無可比較的樣本","比較できるサンプルがありません"), say("同一天两组各需至少 1 份有效日报，或换个日期再看","同一天兩組各需至少 1 份有效日報，或換個日期再看","同じ日に両グループでそれぞれ 1 件以上の日報が必要です。別の日付もお試しください")) + "</section>";
    std::map<int, Number> contributions;
    for (const auto& group : list) contributions[group.species] += group.pairs;
    std::vector<std::pair<int, Number>> byCount(contributions.begin(), contributions.end());
    std::stable_sort(byCount.begin(), byCount.end(), [](auto a, auto b) { return a.second > b.second; });
    const int selected = f.species ? f.species : byCount.front().first;
    auto target = f;
    target.q.clear();
    target.page = 1;
    out += "<form class=lookup action=\"#focus\" method=get>" + ViewFields(f) + Hidden("source", "9") +
        Hidden("region", f.region) + Hidden("period", to_string(f.period)) + Hidden("day", f.day) +
        ("<label>" + say("要比较的物种","要比較的物種","比較する種") + "<select name=species>");
    if (!contributions.contains(selected)) out += Option(to_string(selected), Name(f, selected), true);
    for (auto [id, n] : byCount)
        out += Option(to_string(id), Name(f, id) + " · " + Format(n) + (" " + say("段","段","区間")), selected == id);
    out += ("</select></label><button>" + say("按物种比较","按物種比較","種ごとに比較") + "</button>");
    if (f.species) {
        target.species = 0;
        out += ObservationsLink(target, 9, say("返回全部物种","返回全部物種","全種に戻る"), "focus");
    }
    out += "</form><div class=focus-title>" + Portrait(f, selected, 58, true) +
        "<div><h3>" + Name(f, selected) + " " + AtlasAction(f,"kibo",selected) + ("</h3><p class=note>" +
            say("下半段新增中，这一物种占已认出物种的只数比例","下半段新增中，這一物種占已認出物種的隻數比例","後半の新発見で種を確認できた個体のうち、この種が占める割合") +
            "</p></div></div>");
    if (!contributions.contains(selected))
        return out + Empty(say("该物种暂无两组可比数据","該物種暫無兩組可比資料","この種には比較可能な 2 グループがありません"), say("请选择列表中有完整观察段的物种","請選擇清單中有完整觀察段的物種","全区間を観測できた種を一覧から選んでください")) + "</section>";
    out += "<div class=focus-breakdown>";
    for (const auto& group : list) {
        if (group.species != selected || group.band < 2 || group.band >= static_cast<int>(deathBands.size())) continue;
        out += ("<article><h3>" + say("前段死亡","前段死亡","前半の死亡数") + " ") + deathBands[group.band] + (" " + say("只","隻","匹") + "</h3>");
        const auto block = [&](string_view text, Number n, Number total, Number pairs, Number reports) {
            return "<div><span>" + string(text) + "</span>" + Fraction(n, total) +
                "<span class=locator><span style=\"--share:" + Width(n, total) + "\"></span></span><small>" +
                Format(pairs) + (" " + say("段 ·","段 ·","区間 ・") + " ") + Format(reports) + (" " + say("份日报","份日報","件の集計") + "</small></div>");
        };
        out += block(say("集中清理该物种","集中清理該物種","この種を集中して倒した場合"), group.same, group.following, group.pairs, group.reports) +
            block(say("集中清理其他物种","集中清理其他物種","他の種を集中して倒した場合"), group.otherSame, group.otherFollowing, group.otherPairs, group.otherReports);
        if (group.following && group.otherFollowing) {
            const double delta = Percent(group.same, group.following) - Percent(group.otherSame, group.otherFollowing);
            out += ("<p>" + say("相差","相差","差") + " <b>") + (delta > 0.005 ? "+" : "") + Decimal(delta, 2) + ("</b> " + say("个百分点","個百分點","ポイント") + "</p>");
        } else out += ("<p>" + say("缺少可识别的新增样本","缺少可識別的新增樣本","種を特定できた新発見サンプルが不足しています") + "</p>");
        out += "</article>";
    }
    return out + ("</div><p class=note>" +
            say("清理门槛是本站的分组方法。地图、路线、在线时长、样本重叠都会影响差异，不能据此认定定向刷新。","清理門檻是本站的分組方法。地圖、路線、在線時長、樣本重疊都會影響差異，不能據此認定定向刷新。","集中の基準は当サイトの集計用です。マップやルート、プレイ時間、サンプルの重複も結果に影響します。特定の種が出やすくなる証拠とはいえません。") +
            "</p></section>");
}

string FieldStudy(const Stats& s) {
    const Words say{s.filter};
    auto f = s.filter;
    if (f.source != 3 && f.source != 7 && f.source < 8) return {};
    const auto& x = s.field.total;
    string out;
    string daily, starsByDay;
    if (!f.species && (f.source==3 || f.source==9) && !s.field.days.empty()) {
        for (const auto& row:s.field.days) {
            const auto& v=row.data;
            if (!v.published || !v.reports) continue;
            const auto day=std::find_if(s.days.begin(),s.days.end(),[&](const auto& d){return d.day==row.day;});
            if (day==s.days.end()) continue;
            auto single=f;
            single.day=row.day;
            single.period=1;
            single.page=1;
            const auto rule=v.twoPassReports==v.reports ? say("两轮","兩輪","2周") :
                v.twoPassReports ? say("混合","混合","混在") : say("旧版","舊版","旧版");
            if (day->data.published) starsByDay+="<tr><td><a href=\""+Url(single,"view")+"\">"+Escape(row.day.substr(5))+"</a></td><td>"+Format(day->data.counts[4])+"</td><td>"+Format(day->data.counts[5])+"</td></tr>";
            daily+="<tr><td><a href=\""+Url(single,"view")+"\">"+Escape(row.day.substr(5))+"</a></td><td>"+
                Format(v.reports)+"</td><td>"+Format(v.initial)+"</td><td>"+(v.twoPassReports==v.reports ? Format(v.renewed) : "—"s)+"</td><td>"+
                (v.twoPassReports==v.reports ? Format(v.reportsWithRenewed) : "—"s)+"</td><td>"+
                (v.twoPassReports==v.reports ? "—"s : Format(v.renewed))+"</td><td>"+
                Format(v.deaths)+"</td><td>"+rule+"</td></tr>";
        }
        if (!daily.empty()) {
            daily="<details class=map-days open><summary>"+say("每天发现了多少特殊奇波？","每天發現了多少特殊奇波？","日別の特殊キボ発見数")+
                "</summary><p>"+say("点击日期看当天。首扫和新增按只数统计，有新增的日报按份数统计。","點日期看當天。首掃與新增按隻數統計，有新增的日報按份數統計。","日付を選ぶと当日の内訳を確認できます。")+
                "</p><div><table><thead><tr><th>"+say("日期","日期","日付")+"</th><th>"+
                say("日报（份）","日報（份）","日報（件）")+"</th><th>"+say("首扫（只）","首掃（隻）","初回（匹）")+"</th><th>"+
                say("新增（只）","新增（隻）","新発見（匹）")+"</th><th>"+say("有新增（份）","有新增（份）","新発見あり（件）")+"</th><th>"+
                say("旧版或混合观测（只）","舊版或混合觀測（隻）","旧版・混在の観測（匹）")+"</th><th>"+say("目击击败（只）","目擊擊敗（隻）","討伐目撃（匹）")+
                "</th><th>"+say("判定","判定","集計方式")+"</th></tr></thead><tbody>"+daily+"</tbody></table></div><p>"+
                say("两轮指每张地图完整扫两遍，之后首次发现的计为新增，挂机也算。旧版可能包含漏扫，混合日无法拆分。两者只列观测数，横线表示无法核实，不代表零。未分批和捕捉补记不算新增。",
                    "兩輪指每張地圖完整掃兩遍，之後首次發現的計為新增，掛機也算。舊版沿用原紀錄，混合代表兩種口徑都有。未分批與捕捉補記不計新增。",
                    "各マップを2周した後の新発見には放置中も含みます。旧版は当時の判定を維持し、混在は両方を含みます。不明分と捕獲による補完分は除きます。")+
                "</p><p>"+say("新增按各地图分别统计，全天累计。击败按目标去重，不记录最后一击的归属，无法确定哪次击败触发了刷新。",
                    "擊敗後只看同份日報首次目擊擊敗後的新增，已包含在新增裡。擊敗按目標去重，不記錄最後一擊的歸屬，不能據此推算刷新機率。",
                    "討伐後は同じ日報で初めて討伐を目撃した後の新発見の内数です。討伐者は記録せず、出現確率は推定できません。")+"</p></details>";
        }
    }
    if (!starsByDay.empty()) {
        daily+="<details class=map-days><summary>"+(f.source==9 ?
            say("每天新增的星彩与星彩闪光","每日新增的星彩與星彩閃光","日別の新発見・星彩と星彩閃光") :
            say("全天发现的星彩与星彩闪光（含首扫）","全天發現的星彩與星彩閃光（含首掃）","終日の星彩と星彩閃光（初回含む）"))+
            "</summary><div><table><thead><tr><th>"+say("日期","日期","日付")+"</th><th>"+
            say("星彩","星彩","星彩")+"</th><th>"+say("星彩闪光","星彩閃光","星彩閃光")+
            "</th></tr></thead><tbody>"+starsByDay+"</tbody></table></div></details>";
    }
    if (!s.field.byInitialStars.empty()) {
        string rows;
        for (const auto& [stars,g]:s.field.byInitialStars) {
            const auto average=g.withRenewal ? Decimal(static_cast<double>(g.beforeFirst)/static_cast<double>(g.withRenewal),1) : "—"s;
            rows+="<tr><td>"+Format(stars)+"</td><td>"+Format(g.reports)+"</td><td>"+Format(g.defeats)+
                "</td><td>"+Format(g.renewed)+"</td><td>"+Format(g.starRenewed)+"</td><td>"+average+"</td></tr>";
        }
        daily+="<details class=map-days open><summary>"+say("首轮星彩越多，后来还会新增吗？","首輪星彩越多，之後還會新增嗎？","初回の星彩数と新発見の関係")+
            "</summary><div><table><thead><tr><th>"+say("首轮星彩","首輪星彩","初回星彩")+"</th><th>"+say("日报","日報","日報")+
            "</th><th>"+say("击败","擊敗","討伐")+"</th><th>"+say("新增特殊","新增特殊","新発見")+"</th><th>"+
            say("其中星彩","其中星彩","うち星彩")+"</th><th>"+say("首次新增前平均击败","首次新增前平均擊敗","初回新発見までの平均討伐")+
            "</th></tr></thead><tbody>"+rows+"</tbody></table></div><p>"+
            say("按每份日报首轮发现的星彩只数分组，不含星彩闪光。击败与新增是组内合计，平均只算见到新增的日报。未分批旧记录不参与，样本不能证明每日上限。",
                "依每份日報首輪星彩數分組，不含星彩閃光。平均只計有新增的日報。未分批舊紀錄除外，無法推斷每日上限。",
                "日報ごとの初回星彩数で分類。星彩閃光と分類不明分を除き、平均は新発見ありの日報のみ。日別上限は断定できません。")+"</p></details>";
    }
    if (f.source != 9) {
        auto overall = f;
        overall.species = 0;
        overall.page = 1;
        auto jump = ObservationsLink(overall, 9, say("查看目击击败与新增的时间对照 →","查看目擊擊敗與新增的時間對照 →","討伐数と新発見の分析 →"), "field");
        if (!x.published || !x.reports)
            return "<div class=study-jump>" + jump + "</div>";
        return "<section class=\"panel study field-intro\">" +
            PanelTitle(say("首扫与新增","首掃與新增","初回調査と新発見"),say("全地图 · 全物种","全地圖 · 全物種","全マップ・全種"))+
            "<div class=study-numbers><div>"+say("首扫特殊奇波","首掃特殊奇波","初回の特殊キボ")+"<strong>"+Format(x.initial)+"</strong></div><div>"+
            (x.twoPassReports==x.reports ? say("两轮后新发现","兩輪後新發現","2周後の新発見") : say("首扫后观测（含旧版）","首掃後觀測（含舊版）","初回後の観測（旧版含む）"))+"<strong>"+Format(x.renewed)+"</strong></div><div>"+
            say("参与统计的日报（份）","參與統計的日報（份）","集計日報（件）")+"<strong>"+Format(x.reports)+"</strong></div><div>"+
            say("首扫后有发现的日报","首掃後有發現的日報","初回後の発見あり")+Fraction(x.reportsWithRenewed,x.reports)+"</div></div><p class=note>"+
            say("目击击败合计 ","目擊擊敗合計 ","討伐目撃合計 ")+Format(x.deaths)+
            say(" 只，包括普通和特殊奇波。手动或自动攻击都按确认死亡统计，未确认的不计。新增是各地图首次看到的累计数，无法确认实际刷新次数。"," 隻，包括普通和特殊奇波。手動或自動攻擊都按確認死亡統計，未確認的不計。新增按首次看見的時間統計。"," 匹。周囲の討伐を含み、新発見は初めて確認した時刻で集計します。")+
            "</p>"+daily+(x.later || s.field.recovered ? ObservationsLink(f,11,say("查看批次不明的发现记录","查看批次不明的發現紀錄","出現回が不明な記録を見る"),"view") : ""s)+jump+"</section>";
    }
    out = "<section id=field class=\"panel study field-intro\">" +
        PanelTitle(say("野外击败与新增","野外擊敗與新增","フィールドの討伐と新発見"), (say("同服全部物种 ·","同服全部物種 ·","同じサーバーの全種 ・") + " ") + Range(f));
    if (!x.published || !x.reports) {
        return out + Empty(say("没有足够的完整首扫记录","沒有足夠的完整首掃紀錄","初回スキャンの完了記録が不足しています"), say("单日同组1 份起展示，试试更长的时间范围","單日同組1 份起展示，試試更長的時間範圍","1 日、1 グループにつき 1 件以上の日報が必要です。期間を延ばしてみてください")) + "</section>";
    }
    out += ("<p class=note>" + say("取完成首轮扫描的","取完成首輪掃描的","初回スキャンを完了した日報") + " ") + Format(x.reports) + (" " + say("份日报，共观察","份日報，共觀察","件、総観測時間") + " ") +
        Format(x.minutes) + (" " +
            say("分钟。只看特殊奇波的新增，击败包括普通和特殊奇波。","分鐘。只看特殊奇波的新增，死亡包含大地圖的普通和特殊奇波。","分。新発見は特殊キボの確認分、死亡はフィールドの通常・特殊キボの両方を含みます。") +
            "</p>");
    out += ("<div class=study-numbers><div>" + say("出现过新增","出現過新增","新発見を確認")) + Fraction(x.reportsWithRenewed, x.reports) +
        ("</div><div>" + say("首次目击击败后有新发现的日报","目擊死亡後有新增","死亡確認後に新発見")) + Fraction(x.reportsWithRenewedAfterDeath, x.reports) +
        ("</div><div>" + say("观察期目击击败","觀察期目擊擊敗","初回スキャン後の死亡確認") + "<strong>") + Format(x.deaths) + ("</strong><small>" + say("普通和特殊合计","普通和特殊合計","通常と特殊の合計") + "</small></div><div>" +
            say("首次新增前平均击败","首次新增前平均击败","初めての新発見までの平均死亡数") + "<strong>") +
        (x.reportsWithRenewed ? Decimal(static_cast<double>(x.deathsBeforeRenewed) /
             static_cast<double>(x.reportsWithRenewed), 1) : "—"s) +
        ("</strong><small>" + say("仅含出现新增的日报","僅含出現新增的日報","新発見を確認した日報のみ") + "</small></div></div>");
    out += ("<p class=note>" + say("共新增","共新增","新発見の確認数") + " ") + Format(x.renewed) + (" " + say("只，其中","只，其中","匹。このうち") + " ") + Format(x.renewedAfterDeath) +
        (" " +
            say("只是在同份日报首次目击击败之后陆续发现的。可跨地图、跨时段，不能认定是一次击败刷出的数量。","只發生在首次目擊死亡後。未完成首掃和確認不了時間的紀錄不參與推算。","匹は最初の死亡確認後に出現。初回スキャンが未完了の記録や時刻不明の記録は除外します。") +
            "</p>");
    out += daily + RenewalCohorts(say, s.field) + "</section>";
    return out + OrderedWindows(say, s.field) + TargetComparison(s);
}

// One selected category drives the arc, its readout and its link. Arc angles use
// the raw counts, including tiny slices which round to <0.01% in the legend.
struct OrbitPart {
    string label, ink;
    Number count{};
    string note, action, link, example;
    int series{};
};

string Orbit(const Words& say, const std::vector<OrbitPart>& parts, Number total, const string& title,
             const string& unit, Glyph mark) {
    if (parts.empty() || !total) return {};
    Number sum{};
    for (const auto& part:parts) sum+=part.count;
    if (sum!=total) return {};
    const auto count=to_string(parts.size());
    string out="<figure class=orbit style=\"--slots:"+count+"\"><figcaption>"+Icon(mark)+"<span>"+title+
        "</span><strong>"+Format(total)+"</strong>"+unit+"<span class=pick-note>"+
        say("选一项看占比","選一項看占比","項目ごとの割合")+"</span></figcaption><div class=sky-map>";
    for (std::size_t i=0;i<parts.size();++i) {
        const auto& p=parts[i];
        const auto id="orbit-"+to_string(i);
        const auto amount=Format(p.count)+unit;
        const auto share=Ratio(p.count,total);
        const auto position=web::figures::Coord(Percent(p.count,total));
        out+="<div class=orbit-part data-series="+to_string(p.series)+" style=\"--ink:"+p.ink+";--position:"+position+"%;--offset:"+to_string(28+i*10)+"%\">"
            "<input class=sr type=radio id="+id+" name=sector aria-label=\""+p.label+" "+amount+" · "+
            share+"\""+(i ? ""s : " checked"s)+">"
            "<div class=leaf><div class=folio aria-hidden=true>0"+to_string(i+1)+"  /  0"+count+"</div>"+p.example+
            "<div class=inscription aria-hidden=true><span>"+p.label+"</span><strong>"+share+"</strong>"
            "<small>"+amount+" / "+Format(total)+unit+"</small></div>"
            "<div class=graduation aria-hidden=true><span>0</span><span>50</span><span>100%</span></div></div>"
            "<div class=key-row><label for="+id+"><span>"+p.label+"</span><b>"+share+"</b><small>"+amount+
            (p.note.empty() ? ""s : " · "+p.note)+"</small></label>";
        if (!p.link.empty()) out+="<a href=\""+p.link+"\" aria-label=\""+p.action+"\" title=\""+p.action+
            "\">"+Icon(Glyph::ArrowRight)+"</a>";
        out+="</div></div>";
    }
    return out+"</div></figure>";
}

string MiddleBand(const Words& say, const Stats& s) {
    const auto d=PerReport(s,6);
    if (d.unsplit || std::any_of(d.ranges.begin(),d.ranges.end(),[](auto n) { return n; })) return {};
    const auto at=[&](Number rank) {
        for (const auto& [n,count]:d.exact) if ((rank-=count)<=0) return n;
        return Number{};
    };
    const auto n=s.total.reports;
    const auto a=at((n+1)/2), b=at((n+2)/2);
    const auto label=a==b ? Format(a) : Format(a)+" / "+Format(b);
    return "<a href=\"#per-report\"><small>"+say("每份日报的中间值","每份日報的中間值","日報ごとの中央の値")+
        "</small><b>"+label+say(" 只"," 隻"," 匹")+"</b>"+
        (a==b ? say("按只数排序，查看完整分布","按隻數排序，查看完整分佈","匹数順の分布を見る") :
            say("按只数排序，居中两份的记录","按隻數排序，居中兩份的紀錄","匹数順で中央に並ぶ 2 件"))+"</a>";
}

string PerReportFigure(const Words& say,const Stats& s) {
    const auto& c=s.total;
    const bool ordinary=IsHatchSource(s.filter.source) || s.filter.source==10;
    const auto unit=say(" 只"," 隻"," 匹");
    const auto report=say(" 份"," 份"," 件");
    const auto total=say("合计","合計","合計");
    std::array<Distribution,7> sets;
    Number maximum{},peak{},observations{};
    QuantityBins occupied;
    for (int k=ordinary ? 0 : 1;k<=6;++k) {
        if (k!=6 && !c.players[k]) continue;
        sets[k]=PerReport(s,k);
        for (const auto& [n,count]:sets[k].exact) if (count) {
            if (n) { occupied[n]+=count; observations+=count; }
            maximum=std::max(maximum,n);
            peak=std::max(peak,count);
        }
    }
    // Only plotted values influence the axis. A wide tail gets a separate
    // scale starting at an observed quantity near the centre of the sample.
    Number pivot{},seen{};
    for (auto [n,count]:occupied) {
        pivot=n;
        if ((seen+=count)*2>=observations) break;
    }
    const bool split=pivot>0 && maximum>24 && maximum>=3*pivot;
    const auto position=[&](Number n) {
        if (!split) return maximum ? Percent(n,maximum) : 0.;
        return n<=pivot ? 54.*n/pivot : 54.+46.*std::log(double(n)/pivot)/std::log(double(maximum)/pivot);
    };
    const auto at=[&](Number n) { return Decimal(position(n),5)+"%"; };
    string out="<figure class=quantity id=per-report><figcaption><b>"+Format(c.reports)+report+
        say("日报","日報","の日報")+"</b><span>"+
        say("横向看只数，点越大，日报越多。选一行看明细。","橫向看隻數，點越大，日報越多。選一列看明細。","横軸は匹数。大きい点ほど日報が多く、各行で内訳を確認できます。")+
        "</span></figcaption><div class=q-axes><span>"+say("类别","類別","種類")+"</span><div>";
    const auto tick=[&](Number value,bool minor=false) {
        out+="<small"+(minor ? " class=q-minor"s : ""s)+" style=\"left:"+at(value)+"\">"+
            Format(value)+(value==maximum && maximum<1000 ? unit : ""s)+"</small>";
    };
    tick(0);
    double last{};
    for (auto& entry:occupied) {
        const auto n=entry.first;
        if (n==maximum) break;
        const auto pos=position(n);
        if (split && n==pivot) { tick(n); last=pos; continue; }
        if (pos-last<15. || pos>82. || (split && std::abs(pos-54.)<15.)) continue;
        tick(n,true);
        last=pos;
    }
    if (maximum) tick(maximum);
    out+="</div><span>"+say("有记录","有紀錄","1 匹以上")+"</span></div>";
    if (split) out+="<small class=q-scale>"+Format(pivot)+say(" 只以内等距，以上用对数刻度",
        " 隻以內等距，以上用對數刻度"," 匹までは等間隔、それ以上は対数目盛")+"</small>";
    string tables;
    for (int k:{6,0,1,4,2,3,5}) {
        if (k!=6 && ((!k && !ordinary) || !c.players[k])) continue;
        const auto& d=sets[k];
        const auto id="q-kind-"+to_string(k);
        const auto label=k==6 ? total : say.Kind(k);
        const auto ink=k==6 ? "var(--accent-ink)" : colors[k];
        out+="<input class=sr id="+id+" name=quantities type=radio"+(k==6 ? " checked"s : ""s)+
            "><label for="+id+" style=\"--ink:"+ink+"\"><span>"+label+"</span><span class=q-dots aria-hidden=true>";
        const auto active=k==6 ? c.active : c.players[k];
        tables+="<div class=q-detail data-kind="+to_string(k)+"><div class=q-title><strong>"+label+" · "+
            Format(k==6 ? std::accumulate(c.counts.begin(),c.counts.end(),Number{}) : c.counts[k])+unit+
            "</strong><span>"+say("每份只数 / 日报份数 / 占比","每份隻數 / 日報份數 / 佔比","匹数 / 日報数 / 割合")+"</span></div><dl>";
        const auto cell=[&](const string& text,Number count) {
            tables+="<div><dt>"+text+"</dt><dd><b>"+Format(count)+report+"</b><span>"+Ratio(count,c.reports)+"</span></dd></div>";
        };
        for (const auto& [n,count]:d.exact) {
            if (count) {
                const auto size=5+17*std::sqrt(double(count)/peak);
                out+="<i style=\"left:"+at(n)+";--diameter:"+Decimal(size,2)+"px\" title=\""+
                    Format(n)+unit+" · "+Format(count)+report+" · "+Ratio(count,c.reports)+"\"></i>";
            }
            cell(Format(n)+unit,count);
        }
        out+="</span><b>"+Format(active)+report+"</b></label>";
        constexpr std::array ranges{"5–9","10–14","15–19","20–29","30–49","50–99","100+"};
        for (std::size_t i=0;i<ranges.size();++i) if (d.ranges[i]>0)
            cell(say("旧档 ","舊檔 ","旧集計 ")+ranges[i]+unit,d.ranges[i]);
        if (d.unsplit>0) cell(say("有记录 · 未细分","有紀錄 · 未細分","記録あり・内訳不明"),d.unsplit);
        tables+="</dl></div>";
    }
    return out+tables+"</figure><p class=note>"+
        say("同一份日报可以有多种类型。0 只表示该份日报没有这类记录。旧档只在能确定只数时拆分。",
            "同一份日報可以有多種類型。0 隻表示該份日報沒有此類紀錄。舊檔僅在能確定隻數時拆分。",
            "同じ日報に複数の種類を含みます。0 匹は該当記録なし。過去の集計は確定できる匹数のみ分けて表示します。")+"</p>";
}

string Brief(const Stats& s) {
    const Words say{s.filter};
    const auto& c = s.total;
    if (!c.active) return {};
    auto f = s.filter;
    f.q.clear();
    f.page = 1;
    string out = ("<section class=brief aria-label=\"" + say("本期看点","本期看點","今期の注目点") + "\">");
    if (Specials(c)) {
        auto first = c.counts.begin() + 1;
        auto end = c.counts.end();
        const Number peak = *std::max_element(first, end);
        auto winner = std::find(first, end, peak);
        f.rank = static_cast<int>(winner - c.counts.begin());
        out += "<a href=\"" + Url(f, "species") + ("\"><small>" + say("最常见的特殊类型","最常見的特殊類型","最多の特殊タイプ") + "</small><b>") + say.Kind(f.rank) +
            (std::count(first, end, peak) > 1 ? (" " + say("等并列","等並列","ほか同率")) : "") +
            ("</b>" + say("占特殊","占特殊","特殊のうち") + " ") + Ratio(peak, Specials(c)) + "</a>";
    }
    out += MiddleBand(say, s);
    if (!s.filter.species && !s.species.empty()) {
        auto it = std::max_element(s.species.begin(), s.species.end(),
            [](const Species& a, const Species& b) { return a.data.active < b.data.active; });
        auto tied = std::count_if(s.species.begin(), s.species.end(),
            [&](const Species& x) { return x.data.active == it->data.active; });
        f.rank = -3;
        out += "<a href=\"" + Url(f, "species") + "\">" + Portrait(f, it->id, 58) +
            ("<small>" + say("最多日报提到的物种","最多日報提到的物種","最多の日報に登場した種") + "</small><b>") + Name(f, it->id) +
            (tied > 1 ? (" " + say("等并列","等並列","ほか同率")) : "") + ("</b>" + say("见于","見於","日報") + " ") + Format(it->data.active) + (" " + say("份日报","份日報","件の集計") + "</a>");
    } else if (s.filter.species) {
        f.species = 0;
        out += "<a href=\"" + Url(f, "species") + ("\"><small>" + say("有这一物种的日报","有這一物種的日報","この種を含む日報") + "</small><b>") +
               Ratio(c.active, c.reports) + ("</b>" + say("占同期公开日报","占同期公開日報","同期間の公開日報のうち") + "</a>");
    }
    return out + "</section>";
}

// Only compare published rows within the selected kind. A tie must not
// portray the first catalogue entry as the sole leader.
template<class Rows,class Count,class Render>
string FieldNote(const Words& say,const Rows& rows,Count count,Render render) {
    auto best=rows.end();
    Number high{};
    bool tied=false;
    for (auto it=rows.begin();it!=rows.end();++it) {
        const auto n=count(*it);
        if (n>high) { best=it; high=n; tied=false; }
        else if (n==high) tied=true;
    }
    if (!high) return {};
    const string badge=tied ? say("并列最多","並列最多","同率最多") : say("公开记录最多","公開記錄最多","公開数最多");
    return render(*best,badge,Format(high));
}

#include "acquisitions.inc"

string Types(const Stats& s) {
    const Words say{s.filter};
    const auto& c = s.total;
    const bool hatch = IsHatchSource(s.filter.source);
    const auto n = hatch ? Hatched(c) : Specials(c);
    string out = "<div id=types class=pair><section class=panel>" +
        (hatch ? PanelTitle(say("孵化结果分布","孵化結果分佈","孵化結果の分布"), say("占本组全部孵出，包含普通","占本組全部孵出，包含普通","通常を含む全孵化数に対する割合")) : PanelTitle(say("特殊奇波分布","特殊奇波分佈","特殊キボの分布"), say("只在选中的特殊奇波中计算","只在選中的特殊奇波中計算","選択中の特殊キボだけを対象に計算")));
    if (s.filter.source == 10 && c.reports && !n) {
        out += Empty(say("这组没有特殊奇波被击败","這組沒有特殊奇波被击败","このグループでは特殊キボの死亡なし"), say("普通奇波击败数单列，不参与特殊类型的占比","普通死亡單獨統計，不參與特殊類型的占比","通常の死亡数は別に集計し、特殊タイプの割合から除きます"));
    } else if (!c.active) {
        out += Empty(c.reports ? say("这些日报没有匹配的记录","這些日報沒有匹配的紀錄","条件に合う記録がありません") : say("暂无可公开的统计","暫無可公開的統計","公開できる集計はまだありません"),
            c.reports ? say("试试其他来源或物种","試試其他來源或物種","他の入手経路や種をお試しください") : say("单日同组有 1 份日报即可展示，试试其他日期或扩大范围","單日同組有 1 份日報即可展示，試試其他日期或擴大範圍","同じ日に同じグループで日報 1 件以上が必要です。他の日付やより長い期間もお試しください"));
    } else {
        std::vector<OrbitPart> parts;
        for (std::size_t i=hatch ? 0 : 1; i<kinds.size(); ++i) {
            if (!c.counts[i]) continue;
            auto next=s.filter;
            next.rank=static_cast<int>(i);
            next.page=1;
            next.q.clear();
            parts.push_back({say.Kind(i),colors[i],c.counts[i],
                Format(c.players[i])+say(" 份日报"," 份日報"," 件の日報"),
                say("查看","查看","表示する")+say.Kind(i)+say("的物种排名","的物種排名","の種別ランキング"),Url(next,"species"),{},static_cast<int>(i)});
            if (!s.filter.species) {
                parts.back().example=FieldNote(say,s.species,[i](const Species& r){ return r.data.counts[i]; },
                    [&](const Species& r,const string& badge,const string& amount) {
                        auto pick=next;
                        pick.species=r.id;
                        return "<a class=specimen href=\""+Url(pick,"view")+"\">"+Portrait(pick,r.id,82,true)+
                            "<span><small>"+badge+"</small><b>"+Name(pick,r.id)+" · "+amount+
                            say(" 只"," 隻"," 匹")+"</b></span></a>";
                    });
            }
        }
        std::stable_sort(parts.begin(),parts.end(),[](const auto& a,const auto& b) { return a.count>b.count; });
        out+=Orbit(say,parts,n,hatch ? say("孵出合计","孵出合計","孵化合計") : say("特殊合计","特殊合計","特殊合計"),
            say(" 只"," 隻"," 匹"),hatch ? Glyph::Egg : Glyph::PawPrint);
        out+="<p class=note>"+say("箭头指向该类型的物种排名，同一份日报可以包含多种类型","箭頭指向該類型的物種排名，同一份日報可以包含多種類型","矢印で種別ランキングへ。1 件の日報に複数のタイプが含まれる場合があります");
        out += "</p>";
    }
    const bool deaths = s.filter.source == 10;
    out += "</section><section class=panel>" + PanelTitle(hatch ? say("每份日报孵出几只？","每份日報孵出幾隻？","日報ごとの孵化数は？") :
        deaths ? say("每份日报目击几只死亡？","每份日報目擊幾隻死亡？","日報ごとの死亡確認数は？") : say("每份日报有几只特殊奇波？","每份日報有幾隻特殊奇波？","日報ごとの特殊キボの数は？"),
        deaths ? say("大地图 · 普通和特殊合计","大地圖 · 普通和特殊合計","フィールド・通常と特殊の合計") : say("按全部公开日报","按全部公開日報","公開日報全体が対象"));
    if (!c.reports) {
        out += Empty(say("还算不出分布","還算不出分佈","まだ分布を計算できません"), say("选个有公开日报的日期或物种","選個有公開日報的日期或物種","公開日報のある日付または種を選んでください"));
    } else {
        out+=PerReportFigure(say,s);
    }
    out += "</section></div>";
    return out;
}

template<std::size_t N>
Number Sum(const std::array<Number, N>& bins) {
    return std::accumulate(bins.begin(), bins.end(), Number{});
}

template<std::size_t N>
string Common(const Words& say,const std::array<Number, N>& bins,const auto& labels) {
    const auto peak = *std::max_element(bins.begin(), bins.end());
    if (!peak) return say("暂无评级","暫無評級","ランク未取得");
    string out;
    for (std::size_t i = 0; i < N; ++i) {
        if (bins[i] != peak) continue;
        if (!out.empty()) out += "、";
        out += labels[i];
    }
    return out;
}

// pet_talent IDs 1 and 2 have the same in-game filterContentId (20) and icon.

string Measurements(const Words& say, Number size, Number count) {
    if (!count) return ("<span>" + say("暂无完整样本","暫無完整樣本","完全なサンプルなし") + "</span>");
    auto out = ("<span>" + say("已读","已讀","取得済み") + " ") + Format(count) + (" " + say("只","隻","匹") + "</span>");
    if (count < size) out += ("<span>" + say("未读","未讀","未取得") + " ") + Format(size - count) + (" " + say("只","隻","匹") + "</span>");
    return out;
}

string GradeCard(const Stats& s) {
    const Words say{s.filter};
    const std::array abilities{say("生命","生命","HP"), say("攻击","攻擊","攻撃"), say("防御","防禦","防御"), say("暴击率","暴擊率","会心率"), say("破韧值","破韌值","靭性削り"), say("超限强度","超限強度","超限強度")};
    const std::array crowns{say("天赋平平","天賦平平","平凡"), say("略有才能","略有才能","やや有望"), say("充满潜力","充滿潛力","潜在力あり"), say("天资出众","天資出衆","秀才"), say("天赋异禀","天賦異稟","天才")};
    auto next = s.filter;
    const bool hatch = IsHatchSource(next.source);
    const bool plain = Ordinary(next);
    next.page = 1;
    if (!hatch && !plain && !CatchSource(next)) {
        next.source = -2;
        return "<a class=grade-link id=grades href=\"" + Url(next, "grades") + "\">" +
            Portrait(s.filter, 500001, 48) +
            ("<span>" + say("捕捉后才能读取个体资质","捕捉後才能讀取個體資質","個体の素質は捕獲後に取得できます") + "</span><strong>" +
            say("查看特殊奇波资质、皇冠与六维 →","查看特殊奇波資質、皇冠與六維 →","特殊キボの素質・王冠・能力 6 項目を見る →") + "</strong></a>");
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
            (plain ? say("无变种个体也统计初始资质、六维与天赋","無變種個體也統計初始資質、六維與天賦","変種のないキボも初期素質・能力6項目・才能を集計します") : say("只看捕捉到的特殊奇波，培养后的变化不计入","只看捕捉到的特殊奇波，培養後的變化不計入","捕獲した特殊キボの初期値が対象です。育成後の変化は含みません")) +
            "</span><a class=text-link href=\"" + Url(next, "grades") + "\">" +
            (plain ? say("看特殊奇波的资质 →","看特殊奇波的資質 →","特殊キボの素質を見る →") : say("看无变种个体的资质 →","看無變種個體的資質 →","変種のないキボの素質を見る →")) + "</a></div>";
    }
    const auto scope = Scope(s.filter) + (kind ? " · "s + say.Kind(kind == 6 ? 0 : kind) : ""s);
    out += "<section class=panel id=grades>" +
        PanelTitle(hatch ? say("孵出时的初始资质","孵出時的初始資質","孵化時の初期素質") : plain ? say("无变种个体的初始资质","無變種個體的初始資質","変種のないキボの初期素質") : say("特殊奇波的初始资质","特殊奇波的初始資質","特殊キボの初期素質"), scope);
    if (HasKindPanels(s.filter)) {
        out += ("<div class=\"segment variants\" role=group aria-label=\"" + say("选择资质对应的类型","選擇資質對應的類型","素質を表示するタイプ") +
            "\">");
        auto chosen = s.filter;
        const auto category = [&](int i, string_view label) {
            chosen.aptitude = i;
            return Choice(chosen, label, i == kind, "grades");
        };
        out += category(0, hatch ? say("全部孵出","全部孵出","孵化全体") : say("五类合计","五類合計","5 タイプの合計"));
        if (hatch) out += category(6, say("普通","普通","通常"));
        for (int i = 1; i <= 5; ++i) out += category(i, say.Kind(i));
        out += "</div>";
    } else if (!plain) {
        out += ("<a class=text-link href=\"#species\">" + say("选择一个物种，分类型查看资质 ↓","選擇一個物種，分類型查看資質 ↓","種を選んでタイプ別の素質を見る ↓") +
            "</a>");
    }
    if (kind && !c.published) return out + Empty(say("该类型暂无可公开的资质","該類型暫無可公開的資質","このタイプには公開可能な素質記録がありません"), say("可切换其他类型或调整日期","可切換其他類型或調整日期","他のタイプや日付もお試しください")) + "</section>";
    if (c.maskedGrades) {
        out += Empty(say("已读资质的日报不足","已讀資質的日報不足","素質を取得できた日報が不足しています"), say("所选日期中有单日未达到公开门槛，暂不显示这一组","所選日期中有單日未達到公開門檻，暫不顯示這一組","公開条件を満たさない日があるため、このグループは表示できません"));
    } else if (!count) {
        out += Empty(say("还没有可公开的资质统计","還沒有可公開的資質統計","公開できる素質の集計がありません"), say("试试其他物种，或换一个日期范围","試試其他物種，或換一個日期範圍","他の種や期間もお試しください"));
    } else {
        out += "<div class=readings>" + Measurements(say, size, count) + ("<span>" + say("最常见","最常見","最多") + " <b>") +
               Common(say,c.grades, grades) + "</b></span></div><div class=\"grades"s +
               (count >= 10'000'000 ? " large-grades" : "") + "\">";
        const Number peak = *std::max_element(c.grades.begin(), c.grades.end());
        for (std::size_t i = 0; i < grades.size(); ++i) {
            out += "<div><b>"s + grades[i] + "</b><div class=locator><div style=\"--share:" +
                Width(c.grades[i], peak) + "\"></div></div><strong>" + Format(c.grades[i]) +
                "</strong><span>" + Ratio(c.grades[i], count) + "</span></div>";
        }
        out += "</div>";
    }
    out += "</section><section class=panel id=crowns>" + PanelTitle(say("皇冠分布","皇冠分佈","王冠の分布"), scope);
    if (c.maskedCrowns) {
        out += Empty(say("已读皇冠的日报不足","已讀皇冠的日報不足","王冠を取得できた日報が不足しています"), say("所选日期中有单日未达到公开门槛，暂不显示这一组","所選日期中有單日未達到公開門檻，暫不顯示這一組","公開条件を満たさない日があるため、このグループは表示できません"));
    } else if (!known) {
        out += Empty(say("还没有可公开的皇冠统计","還沒有可公開的皇冠統計","公開できる王冠の集計がありません"), say("未核实的个体不参与比例计算","未覈實的個體不參與比例計算","確認できなかった個体は割合から除きます"));
    } else {
        const auto& b = c.crowns;
        const std::array<Number, 5> shown{b[0] + b[1], b[2], b[3], b[4], b[5]};
        out += "<div class=readings>" + Measurements(say, size, known) + ("<span>" + say("最常见","最常見","最多") + " <b>") +
               Common(say,shown, crowns) + "</b></span></div><div class=tiers>";
        for (std::size_t i = 0; i < shown.size(); ++i) {
            out += "<div><b>"s + crowns[i] + "</b><span>" + Ratio(shown[i], known) +
                   "</span><div class=locator><div style=\"--share:" + Width(shown[i], known) +
                   "\"></div></div><span>" + Format(shown[i]) + (" " + say("只","隻","匹") + "</span></div>");
        }
        out += "</div>";
    }
    out += "</section><section id=axes class=panel>" + PanelTitle(say("初始六维分布","初始六維分佈","初期能力 6 項目の分布"), scope);
    if (c.maskedAxes) return out + Empty(say("已读六维的日报不足","已讀六維的日報不足","能力 6 項目を取得できた日報が不足しています"), say("所选日期中有单日未达到公开门槛，暂不显示这一组","所選日期中有單日未達到公開門檻，暫不顯示這一組","公開条件を満たさない日があるため、このグループは表示できません")) + "</section>";
    if (!sampled) return out + Empty(say("还没有完整的六维样本","還沒有完整的六維樣本","能力 6 項目がそろったサンプルはありません"), say("六项都读到后才会计入这一组","六項都讀到後纔會計入這一組","6 項目すべてを取得できた個体を集計します")) + "</section>";
    out += "<div class=readings>" + Measurements(say, size, sampled) +
        ("<span>" + say("颜色越深，占比越高","顏色越深，占比越高","濃い色ほど割合が高くなります") + "</span><span>" +
            say("粗框标出每项最常见的档位","粗框標出每項最常見的檔位","各項目で最も多いランクを太枠で表示") + "</span></div><div class=heat>");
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
    out += ("</div><details class=daily><summary>" + say("查看各档只数","查看各檔隻數","ランクごとの匹数") +
            "</summary><table><thead><tr><th>" + say("档位","檔位","ランク") + "</th>");
    for (auto name : abilities) out += "<th>"s + name + "</th>";
    out += "</tr></thead><tbody>";
    for (std::size_t j = 0; j < grades.size(); ++j) {
        out += "<tr><th scope=row>"s + grades[j] + "</th>";
        for (std::size_t i = 0; i < abilities.size(); ++i) {
            out += "<td data-head="s + abilities[i] + ">" + Format(c.axes[i][j]) + "</td>";
        }
        out += "</tr>";
    }
    return out + ("</tbody></table></details><p class=note>" +
            say("每项占比都按六维齐全的只数计算，无法据此判断同一只同时有几项 SSS","每項占比都按六維齊全的隻數計算，無法據此判斷同一只同時有幾項 SSS","分母は 6 項目を取得できた個体数です。同じ個体で何項目が SSS だったかは判断できません") +
            "</p></section>");
}

bool Candidate(const catalog::Name* pet, int id) {
    if (!pet || pet->flashPool.empty()) return false;
    const auto pool = "|" + string(pet->flashPool) + "|";
    return pool.find("|" + to_string(id) + "|") != string::npos;
}

string TraitType(const Words& say,int type) {
    constexpr std::array tw{"", "傷害提升類","特殊效能類","生存增強類","自身減益類","目標削弱類"};
    constexpr std::array ja{"", "ダメージ上昇","特殊効果","耐久強化","自身弱体","標的弱体"};
    return say(catalog::traitTypes[type],tw[type],ja[type]);
}

string TraitCatalog(const Words& say, const catalog::Name* pet) {
    if (!pet || pet->flashPool.empty()) return {};
    string out = "<div class=pool><strong>" + Name(say.f,pet->id) + (say("的候选词条","的候選詞條","の因子候補") + "</strong>");
    for (const auto& x : catalog::rainbow) {
        if (Candidate(pet, x.id)) out += "<span>" + Escape(say(x.zh,x.tw,x.ja)) + "</span>";
    }
    out += ("<small>" + say("日服物种表 · 不代表实际占比","日服物種表 · 不代表實際占比","日本版の種別データ・実測の割合とは異なります") + "</small></div>");
    return out;
}

// A hidden daily cell makes the corresponding period aggregate unavailable.
// Never turn a suppressed positive into a zero, including in the combined view.
Number Combine(Number a, Number b) {
    return a < 0 || b < 0 ? -1 : a + b;
}

string TraitGroup(const Words& say, const Rainbow& g, Number n, const catalog::Name* pet) {
    if (n == 0) return Empty(say("还没有这一类闪光的可用样本","還沒有這一類閃光的可用樣本","この閃光タイプのサンプルがありません"), say("试试换一个物种、来源或更长的日期范围","試試換一個物種、來源或更長的日期範圍","他の種や入手経路、より長い期間をお試しください"));
    if (g.read < 0) return Empty(say("已读样本不足","已讀樣本不足","取得済みサンプルが不足しています"), say("有日期的日报不足公开门槛，暂不展示这一组比例","有日期的日報不足公開門檻，暫不展示這一組比例","公開条件に満たない日があるため、このグループの割合は非公開です"));
    if (!g.read) return Empty(say("暂时没有读到词条","暫時沒有讀到詞條","因子の取得記録がありません"), Format(n) + (" " + say("只闪光奇波尚无可核实的因子记录","只閃光奇波尚無可覈實的因子紀錄","匹の閃光キボに確認可能な因子の記録がありません")));
    string out = ("<div class=readings><span>" + say("本组","本組","このグループ") + " <b>") + Format(n) + ("</b> " + say("只","隻","匹") + "</span><span>" + say("已读","已讀","取得済み") + " <b>") + Format(g.read) + ("</b> " + say("只","隻","匹") + "</span><span>" + say("未读","未讀","未取得") + " <b>") +
            Format(n - g.read) + ("</b> " + say("只","隻","匹") + "</span>");
    if (g.colored < 0)
        return out + "</div>" + Empty(say("带彩色词条的样本不足","帶彩色詞條的樣本不足","虹色因子を持つサンプルが不足しています"), say("暂不公开携带只数和比例","暫不公開攜帶隻數和比例","所持数と割合は現在非公開です"));
    out += ("<span>" + say("带彩色词条","帶彩色詞條","虹色因子あり") + " <b>") + Format(g.colored) + ("</b> " + say("只","隻","匹") + "</span></div>");
    if (!g.colored) return out + Empty(say("已读样本中没有彩色词条","已讀樣本中沒有彩色詞條","取得済みサンプルに虹色因子はありません"), say("未读样本不参与占比计算","未讀樣本不參與占比計算","未取得の個体は割合から除きます"));

    struct Counted { Number count; string label, group; };
    std::vector<Counted> order;
    for (std::size_t i = 0; i < catalog::rainbow.size(); ++i) {
        const auto& x = catalog::rainbow[i];
        if (!g.carries[i] && pet && !pet->flashPool.empty() && !Candidate(pet, x.id)) continue;
        order.push_back({g.carries[i], Escape(say(x.zh,x.tw,x.ja)), TraitType(say,x.type)});
    }
    for (const auto& [id, m] : g.extra)
        order.push_back({m, say("因子 #","因子 #","因子 #") + to_string(id), say("彩色词条","彩色詞條","虹色因子")});
    std::stable_sort(order.begin(), order.end(), [](const auto& a, const auto& b) {
        return a.count > b.count;
    });
    out += "<div class=\"traits"s + (g.colored >= 1'000'000 ? " large-traits" : "") +
           ("\"><div class=trait-head><span>" + say("彩色词条","彩色詞條","虹色因子") + "</span><span>" + say("携带只数","攜帶隻數","所持数") +
            "</span><span>" + say("占彩色词条","占彩色詞條","虹色因子のうち") + "</span><span>" +
            say("占已读奇波","占已讀奇波","取得済みのうち") + "</span></div>");
    for (const auto& x : order) {
        auto m = x.count;
        out += "<div class=trait><span><b>" + x.label + "</b><small>" + x.group + "</small></span>";
        if (m < 0) {
            out += ("<strong class=suppressed>" + say("样本不足","樣本不足","サンプル不足") + "</strong>");
        } else {
            out += ("<span data-head=" + say("携带只数","攜帶隻數","所持数") + ">") + Format(m) + ("</span><span data-head=" + say("占彩色词条","占彩色詞條","虹色因子のうち") + "><span class=locator><i style=\"--share:") +
                Width(m, g.colored) + "\"></i></span><b>" + Ratio(m, g.colored) + ("</b></span><span data-head=" + say("占已读奇波","占已讀奇波","取得済みのうち") + ">") +
                Ratio(m, g.read) + "</span>";
        }
        out += "</div>";
    }
    out += ("</div><p class=note>" +
            say("每只最多一个闪光因子 · 两列分别按带彩色词条的只数和已读只数计算","每隻最多一個閃光因子 · 兩列分別按帶彩色詞條的隻數和已讀隻數計算","閃光因子は 1 匹につき最大 1 つ。分母は順に虹色因子を持つ個体数と、因子を確認できた個体数です") +
            "</p>");
    return out;
}

string Traits(const Stats& s) {
    const Words say{s.filter};
    const auto& f = s.filter;
    const auto pet = f.region == "jp" ? Find(f.species) : nullptr;
    const bool hatch = IsHatchSource(f.source);
    string out = "<section class=\"panel prism\" id=rainbow>" + PanelTitle(say("闪光奇波的彩色词条","閃光奇波的彩色詞條","閃光キボの虹色因子"),
        hatch ? say("按孵出后首次核实的闪光因子统计","按孵出後首次覈實的閃光因子統計","孵化後に初めて確認した閃光因子を集計します") : say("按抓到后首次核实的闪光因子统计","按抓到後首次覈實的閃光因子統計","捕獲後に初めて確認した閃光因子を集計します"));
    out += TraitCatalog(say, pet);
    auto next = f;
    next.page = 1;
    if (!hatch && !CatchSource(f)) {
        next.source = -2;
        out += "<div class=unlock>" + Portrait(f, pet ? pet->id : 500185, 92, true) +
            ("<div><h3>" + say("抓到闪光奇波，才能核实词条","抓到閃光奇波，才能覈實詞條","閃光キボの捕獲後に因子を確認できます") + "</h3><p>" +
            say("查看闪光、异色闪光、星彩闪光各自的彩色词条和携带比例","查看閃光、異色閃光、星彩閃光各自的彩色詞條和攜帶比例","閃光・色違い閃光・星彩閃光の虹色因子と所持割合をタイプ別に表示します") +
            "</p><a class=action href=\"") + Url(next, "rainbow") + "\">" +
            (pet ? say("查看","查看","表示する") + Name(f, pet->id) : say("查看全部物种","查看全部物種","全種")) + (say("的词条 →","的詞條 →","の因子を見る →") + "</a></div></div>");
        return out + "</section>";
    }
    out += "<div class=trait-scope><strong>" + Scope(f) + "</strong><span>" + Range(f) + "</span>";
    if (f.species) {
        next.species = 0;
        next.q.clear();
        out += "<a class=text-link href=\"" + Url(next, "rainbow") + ("\">" + say("查看全部物种","查看全部物種","全種") + "</a>");
    }
    out += ("<a class=text-link href=\"#species\">" + say("选择其他物种 ↓","選擇其他物種 ↓","他の種を選ぶ ↓") + "</a></div>");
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
    out += ("<fieldset class=trait-tabs><legend class=sr>" + say("选择闪光类别","選擇閃光類別","閃光タイプを選ぶ") + "</legend>");
    auto tab = [&](const Rainbow& g, Number count, string_view label, bool first) {
        auto id = "trait-" + to_string(g.kind);
        return "<input type=radio name=trait id=\"" + id + "\"" + (first ? " checked" : "") +
            "><label for=\"" + id + "\">" + Escape(label) + "</label><div class=trait-content>" +
            TraitGroup(say, g, count, pet) + "</div>";
    };
    out += tab(total, size, say("三类合计","三類合計","3 タイプの合計"), true);
    for (const auto& g : s.rainbow)
        out += tab(g, s.total.counts[g.kind], say.Kind(g.kind), false);
    out += "</fieldset></section>";
    return out;
}

constexpr std::array rewardInk{"#8895ac","#679094","#466eb4","#8668ad","#cb903a"};

struct Frame {
    string day;
    Number reports{};
    std::array<Number,6> series{};
    bool reportsLowerBound{};
};

// Vertical position is competition rank. Ties share a coordinate. Separate
// segments preserve holes in the calendar, including across month boundaries.
string RankStream(const Words& say,const std::vector<Frame>& days,
                  const std::vector<std::size_t>& types,bool rewards) {
    if (types.size()<2) return {};
    string graph="<div class=braid>";
    string selectors;
    for (std::size_t j=0;j<days.size();++j) {
        const auto slot=to_string(j);
        selectors+="<label for=still-"+slot+" style=\"--slot:"+slot+"\" title=\""+days[j].day+
            "\"><span>"+days[j].day.substr(5)+"</span></label>";
    }
    for (auto k:types) {
        const string ink=rewards ? rewardInk.at(k) : colors[k];
        graph+="<div class=\"thread thread-"+to_string(k)+"\" aria-hidden=true style=\"color:"+ink+"\">";
        double previous=0;
        for (std::size_t j=0;j<days.size();++j) {
            const auto& day=days[j];
            if (!day.series[k]) continue;
            int rank=0;
            for (auto other:types) if (day.series[other]>day.series[k]) ++rank;
            const double level=100.*(rank+.5)/types.size();
            if (j && days[j-1].series[k] && ParseDate(day.day)-ParseDate(days[j-1].day)==std::chrono::days{1})
                graph+=web::figures::Interval(static_cast<int>(j)-1,previous,level);
            graph+="<b style=\"--slot:"+to_string(j)+";top:"+web::figures::Coord(level)+"%\"></b>";
            previous=level;
        }
        graph+="</div>";
    }
    return "<p class=rank-key>"+say("每日排名 · 越靠上数量越多，等量并列。零值和缺日断开。",
        "每日排名 · 越靠上數量越多，等量並列。零值和缺日斷開。",
        "日別順位 · 上ほど多く、同数は同順位。ゼロと欠測日は線を切ります。")+"</p>"+
        graph+selectors+"</div>";
}

// Seven published days, oldest to newest. Only the supplied observations
// participate. Dates without public support are never padded with zeroes.
string Replay(const Words& say,std::vector<Frame> frames,bool rewards) {
    if (frames.size()<2) return {};
    std::sort(frames.begin(),frames.end(),[](const auto& a,const auto& b){return a.day>b.day;});
    if (frames.size()>7) frames.resize(7);
    std::reverse(frames.begin(),frames.end());
    const auto n=frames.size();
    std::vector<std::size_t> types;
    for (std::size_t k=0;k<6;++k)
        if (std::any_of(frames.begin(),frames.end(),[k](const auto& a){return a.series[k]>0;})) types.push_back(k);
    if (types.empty()) return {};
    auto places=[&](const Frame& f) {
        auto order=types;
        std::stable_sort(order.begin(),order.end(),[&](auto a,auto b){return f.series[a]>f.series[b];});
        std::array<int,6> pos{};
        for (std::size_t i=0;i<order.size();++i) pos[order[i]]=static_cast<int>(i);
        return pos;
    };
    auto count=[](const Frame& f){return std::accumulate(f.series.begin(),f.series.end(),Number{});};
    const auto name=rewards ? (say.f.source==13 ? say("拆封星级","拆封星級","開封レア度") :
        say("抽卡稀有度","抽卡稀有度","ガチャのレア度")) :
        IsHatchSource(say.f.source) ? say("孵化类型","孵化類型","孵化タイプ") : say("特殊奇波","特殊奇波","特殊キボ");
    const auto play=say("自动回放","自動播放","自動再生");
    const auto pause=say("暂停","暫停","一時停止");
    const auto resume=say("继续","繼續","再開");
    const auto note=say("按已公开日期播放，每天单独计算占比","依已公開日期播放，每天分別計算占比",
                        "公開された日付のみを再生、割合は日ごとに集計");
    string out="<figure class=replay style=\"--loop:turn-"+to_string(n)+";--days:"+to_string(n)+
        ";--rows:"+to_string(types.size())+"\"><figcaption>"+Icon(Glyph::Radio)+"<strong>"+name+
        "</strong><span>"+note+"</span></figcaption><form class=playback>"
        "<input class=sr type=radio name=dates id=follow checked aria-label=\""+play+"\">"
        "<input class=sr type=checkbox id=hold aria-label=\""+pause+"\">";
    string captions="<div class=filmstrip><button type=reset>"+Icon(Glyph::Play)+play+"</button>"+
        "<label for=hold><span>"+pause+"</span><span>"+resume+"</span></label>";
    const auto expand=say("分类明细","分類明細","内訳");
    out+="<input class=sr type=checkbox id=breakdown checked aria-label=\""+expand+"\">";
    string stage="<div class=play-field>";
    for (std::size_t j=0;j<n;++j) {
        const auto& day=frames[j];
        const auto& prev=frames[(j+n-1)%n];
        const bool adjacent=ParseDate(day.day)-ParseDate(prev.day)==std::chrono::days{1};
        auto rank=places(day);
        const auto total=count(day), old=count(prev);
        const auto slot=to_string(j);
        out+="<input class=sr type=radio name=dates id=still-"+slot+" aria-label=\""+day.day+"\">";
        captions+="<label for=still-"+slot+" title=\""+day.day+"\" style=\"--slot:"+slot+"\"><span>"+
            day.day.substr(5,2)+"<i>-</i></span>"+day.day.substr(8)+"</label>";
        stage+="<div class=\"moment date-"+slot+"\" style=\"--slot:"+slot+"\"><label class=dateline for=breakdown><time>"+day.day+
            "</time><strong>"+Format(total)+(rewards ? (say.f.source==13 ? say(" 次"," 次"," 回") : say(" 抽"," 抽"," 回")) :
            say(" 只"," 隻"," 匹"))+"</strong><small>"+(day.reportsLowerBound ? "≥ "s : ""s)+Format(day.reports)+say(" 份日报"," 份日報"," 件の日報")+
            "</small><span>"+expand+"</span></label><div class=lanes>";
        for (auto k:types) {
            const auto color=rewards ? rewardInk.at(k) : colors[k];
            const auto label=!rewards ? say.Kind(k) : k==4 ? "5★"s : k==3 ? "4★"s : k==2 ? "3★"s :
                k==1 ? say("其他","其他","その他") : say("未分级","未分級","未分類");
            stage+="<div class=\"lane series-"+to_string(k)+"\" style=\"--pos:"+to_string(rank[k])+
                   ";--share:"+Width(day.series[k],total)+";--last:"+(adjacent && old && total ? Width(prev.series[k],old) : Width(day.series[k],total))+";--tone:"+color+
                   "\"><span>"+label+"</span><i></i><b>"+Format(day.series[k])+"</b><small>"+
                   Ratio(day.series[k],total)+"</small></div>";
        }
        stage+="</div></div>";
    }
    return out+RankStream(say,frames,types,rewards)+stage+"</div>"+captions+"</div></form></figure>";
}

// Each interval starts at the previous published point.
struct FlowFigure {
    string intervals,ticks;
    int slots{};
    double previous{};
    bool linked{};
    void Add(string_view label,Number value,Number peak,const string& detail,const string& href={}) {
        ++slots;
        const double level=105.-.92*Percent(value,peak);
        const auto y=web::figures::Coord(level);
        ticks+=href.empty() ? "<span" : "<a href=\""+href+"\"";
        if (detail.empty()) {
            linked=false;
            ticks+=" class=unpublished";
        } else {
            if (linked) intervals+=web::figures::Interval(slots-2,previous,level*100/112);
            previous=level*100/112;
            linked=true;
            ticks+=" data-point=\""+detail+"\" style=\"--level:"+y+";--index:"+to_string(slots-1)+"\"";
            if (peak && value==peak) ticks+=" class=peak";
        }
        ticks+="><i></i><small>"+string(label)+"</small>"+(href.empty() ? "</span>" : "</a>");
    }
    string Print(bool calendar=false) const {
        return "<div class=\"hour-chart current"+string(calendar || slots==30 ? " by-day" : "")+
          "\" style=\"--slots:"+to_string(slots)+"\" aria-hidden=true><div class=water>"+
          intervals+"</div>"+ticks+"</div>";
    }
};

// Date, count and publication status are rendered by the server. The glow
// never represents an extra sample; a missing day is not an observed zero.
template<class Days,class ReadCount>
string DailyFlow(const Words& say,const Days& days,ReadCount read) {
    if (days.size()<2 || say.f.day.empty()) return {};
    const auto end=EndDay(say.f);
    const auto unit=say.f.source==12 ? say(" 抽"," 抽"," 回") :
        say.f.source==13 ? say(" 次"," 次"," 回") : say(" 只"," 隻"," 匹");
    Number maximum{};
    string date;
    int active=0,tied=0,first=0,last=29;
    for (const auto& row:days) {
        if (row.day>say.f.day || row.day<Day(end-std::chrono::days{29})) continue;
        const int age=static_cast<int>((end-ParseDate(row.day)).count());
        first=std::max(first,age);
        last=std::min(last,age);
        if (date.empty() || read(row)>maximum) { maximum=read(row); date=row.day; tied=1; }
        else if (read(row)==maximum) ++tied;
        ++active;
    }
    if (active<2 || !maximum) return {};
    // Remove only empty margins. A missing day inside this span keeps its
    // own slot and breaks the curve, including across month boundaries.
    FlowFigure flow;
    const int gap=first-last;
    const int ticks=std::clamp(gap/2,1,4);
    for (int i=first;i>=last;--i) {
        const auto day=Day(end-std::chrono::days{i});
        auto entry=std::find_if(days.begin(),days.end(),[&](const auto& row) { return row.day==day; });
        const auto value=entry==days.end() ? 0 : read(*entry);
        const auto note=entry==days.end() ? ""s : day+" · "+Format(value)+unit;
        bool label=false;
        for (int tick=0;tick<=ticks;++tick)
            if (i==last+(tick*gap+ticks/2)/std::max(1,ticks)) label=true;
        flow.Add(label ? day.substr(5) : ""s,value,maximum,note);
    }
    return "<article class=\"hour-plot daily-swell\"><div class=hour-key><strong>"+
        say("近 30 天的公开记录","近 30 天的公開記錄","直近 30 日の公開データ")+"</strong><span>"+
        to_string(active)+say(" 个公开日"," 個公開日"," 日分")+"</span><b>"+
        (tied==1 ? say("单日最高","單日最高","1 日の最高値")+" · "+date.substr(5) :
            say("并列最高","並列最高","同率最多")+" · "+to_string(tied)+say(" 天"," 天"," 日"))+
        " · "+Format(maximum)+unit+"</b></div>"+flow.Print(true)+"</article>";
}

// Each coordinate uses the same zero and peak across all published days.
// Filtering the visible rows never changes a date's calendar-day difference.
struct LedgerRow {
    string day;
    Number total{},reports{},denominator{};
    std::array<Number,6> levels{};
    bool reportsLowerBound{};
};

string DayBook(const Words& say,std::vector<LedgerRow> rows,const string& unit,
               const std::vector<std::pair<string,string>>& labels) {
    if (rows.empty()) return {};
    const auto& f=say.f;
    const bool rewards=IsRewardSource(f.source);
    const bool subset=rewards && (f.item || (f.category && f.source!=13));
    std::sort(rows.begin(),rows.end(),[](const auto& a,const auto& b){return a.day>b.day;});
    Number peak{},samplePeak{};
    bool exact=true;
    for (const auto& row:rows) {
        peak=std::max(peak,row.total);
        samplePeak=std::max(samplePeak,row.reports);
        if (row.reportsLowerBound || !row.reports) exact=false;
    }
    const auto mark=say("标记","標記","選択");
    const auto trend=say("数量","數量","数量");
    const auto details=rewards ? say("按星级","按星級","レア度別") : say("按类型","按類型","タイプ別");
    const auto sample=say("样本","樣本","集計");
    const auto compare=say("只看标记日","只看標記日","選択日のみ");
    const auto date=say("日期","日期","日付");
    const auto diff=say("较前日","較前日","前日差");
    const auto heading=say("逐日对照","逐日對照","日別比較");
    string out=string("<div class=\"ledger")+(exact ? " paired" : "")+"\"><div class=book-tabs>";
    auto tab=[&](string id,const string& name,bool active=false) {
        out+="<input class=sr type=radio id="+id+" name=ledger-view"+(active ? " checked"s : ""s)+
            "><label for="+id+">"+name+"</label>";
    };
    tab("volume",trend,true);
    tab("composition",details);
    tab("sampling",sample);
    out+="<input class=sr type=checkbox id=bookmarks><label for=bookmarks>"+compare+"</label></div>"
        "<div class=\"ledger-scroll draw-scroll\" role=region tabindex=0 aria-label=\""+heading+"\">"
        "<table><thead><tr><th scope=col>"+date+"</th><th scope=col class=plot><span>0</span>"+
        "<span class=scale-total>"+Format(peak)+"</span>"+
        (exact ? "<span class=scale-base>"+Format(samplePeak)+say(" 份"," 份"," 件")+"</span>" : ""s)+
        "</th><th scope=col class=amount>"+unit+"</th><th class=change scope=col>"+diff+"</th>";
    for (const auto& [label,ink]:labels)
        out+="<th class=category scope=col style=\"--tone:"+ink+"\">"+label+"</th>";
    out+="<th class=base scope=col>"+say("日报份数","日報份數","日報数")+"</th>";
    if (subset) out+="<th class=base scope=col>"+say("同池总数","同池總數","総回数")+"</th>";
    out+="<th class=rate scope=col>"+(subset ? say("占比","佔比","割合") :
        rewards ? (f.source==13 ? "5★ %"s : "SSR %"s) : say("每百份只数","每百份隻數","100 件あたり"))+
        "</th></tr></thead><tbody>";
    for (std::size_t i=0;i<rows.size();++i) {
        const auto& row=rows[i];
        auto next=f;
        next.day=row.day;
        next.period=next.page=1;
        next.from.clear();
        const auto point=web::figures::Coord(Percent(row.total,peak));
        string delta="—",direction="unknown",join;
        if (i+1<rows.size() && ParseDate(row.day)-ParseDate(rows[i+1].day)==std::chrono::days{1}) {
            const auto prior=rows[i+1].total;
            const auto n=row.total-prior;
            delta=(n>0 ? "+"s : n<0 ? "−"s : ""s)+Format(std::abs(n));
            direction=n>0 ? "gain" : n<0 ? "loss" : "same";
            join="<em style=\"--event-prior:"+web::figures::Coord(Percent(prior,peak))+"%"+
                (exact ? ";--sample-prior:"+web::figures::Coord(Percent(rows[i+1].reports,samplePeak))+"%" : ""s)+"\"></em>";
        }
        out+="<tr><th scope=row><label><input type=checkbox aria-label=\""+mark+" "+row.day+
            "\"><span aria-hidden=true>✦</span></label><a href=\""+Url(next,rewards ? "draw-clock" : "view")+
            "\"><time datetime="+row.day+"><span>"+row.day.substr(0,5)+"</span>"+row.day.substr(5)+
            "</time></a></th><td class=plot aria-hidden=true><div style=\"--event-point:"+point+"%"+
            (exact ? ";--sample-point:"+web::figures::Coord(Percent(row.reports,samplePeak))+"%" : ""s)+"\">"+join+
            "<b></b></div></td><td class=amount>"+Format(row.total)+"</td><td class=\"change "+direction+"\">"+delta+"</td>";
        for (std::size_t j=0;j<labels.size();++j)
            out+="<td class=category>"+Format(row.levels[j])+"</td>";
        out+="<td class=base>"+(row.reportsLowerBound ? "≥ "s : ""s)+Format(row.reports)+"</td>";
        if (subset) out+="<td class=base>"+Format(row.denominator)+"</td>";
        out+="<td class=rate>"+(subset ? Ratio(row.total,row.denominator) :
            rewards ? Ratio(row.levels[0],row.total) :
            row.reports ? Decimal(Percent(row.total,row.reports),1) : "—"s)+"</td></tr>";
    }
    return out+"</tbody></table></div><p class=ledger-hint>"+
        say("点日期看当天，选 ✦ 标记对照。前一天缺记录时不计算差值。",
            "點日期看當天，選 ✦ 標記對照。前一天缺記錄時不計算差值。",
            "日付で詳細を開き、✦ で比較日を選択。前日の記録がない日は差を表示しません。")+
        (exact ? say("切到样本，折线按日报份数显示。","切到樣本，折線按日報份數顯示。","集計タブの折れ線は日報数を示します。") : ""s)+
        "</p></div>";
}

string Trend(const Stats& s) {
    const Words say{s.filter};
    string out = "<section id=trend class=panel>" + PanelTitle(say("每日趋势","每日趨勢","日ごとの推移"), say("截止日向前 30 天","截止日向前 30 天","終了日までの 30 日間"));
    if (s.days.empty() || s.filter.day.empty())
        return out + Empty(say("近 30 天没有可公开的记录","近 30 天沒有可公開的紀錄","直近 30 日間に公開できる記録がありません"), say("可换个来源，或选择其他截止日期","可換個來源，或選擇其他截止日期","入手経路や終了日を変更してみてください")) + "</section>";
    auto end = EndDay(s.filter);
    const bool hatch = IsHatchSource(s.filter.source);
    const bool all = hatch || s.filter.source == 10;
    auto count = [all](const Counts& c) { return all ? Hatched(c) : Specials(c); };
    const string total = hatch ? say("孵出合计","孵出合計","孵化合計") : all ? say("死亡合计","死亡合計","死亡数の合計") : say("特殊合计","特殊合計","特殊合計");
    const std::size_t first = all ? 0 : 1;
    std::vector<Frame> dates;
    for (const auto& day : s.days) {
        auto types=day.data.counts;
        if (!all) types[0]=0;
        dates.push_back({day.day,day.data.reports,types});
    }
    out+=DailyFlow(say,s.days,[&](const auto& row) { return count(row.data); });
    out+=Replay(say,std::move(dates),false);
    struct Week { Number events{}, reports{}; int published{}; };
    Week weeks[2];
    for (int back = 0; back < 30; ++back) {
        const auto day = Day(end - std::chrono::days{back});
        const auto found = std::find_if(s.days.begin(), s.days.end(), [&](const auto& x) { return x.day == day; });
        if (found == s.days.end()) continue;
        const auto& c = found->data;
        if (back < 14 && c.reports) {
            auto& week = weeks[back / 7];
            week.events += count(c);
            week.reports += c.reports;
            ++week.published;
        }
    }
    if (weeks[0].reports || weeks[1].reports) {
        out += "<div class=week-compare>";
        for (int i=0; i<2; ++i) {
            const auto& week = weeks[i];
            auto next = s.filter;
            next.period=7;
            next.day=Day(end-std::chrono::days{7*i});
            next.page=1;
            out += "<a href=\""+Url(next,"view")+"\"><b>"+
                (i ? say("此前 7 天","此前 7 天","その前の 7 日間") :
                     say("截至当日 7 天","截至當日 7 天","終了日までの 7 日間"))+
                "</b><span>"+Day(end-std::chrono::days{7*i+6}).substr(5)+" – "+next.day.substr(5)+"</span>";
            if (week.reports) {
                out += "<strong>"+Decimal(static_cast<double>(week.events)/week.reports,2)+"</strong>"+
                    say("只 / 份日报","隻 / 份日報","匹 / 日報 1 件")+
                    "<small>"+Format(week.events)+say(" 只 · "," 隻 · "," 匹 · ")+
                    Decimal(Percent(week.events,week.reports),1)+say(" 只 / 百份"," 隻 / 百份"," 匹 / 100 件")+"</small>"+
                    "<small>"+say("公开","公開","公開")+" "+to_string(week.published)+
                    say(" 天 · "," 天 · "," 日 · ")+Format(week.reports)+
                    say(" 份日报"," 份日報"," 件の日報")+"</small>";
            } else out += "<small>"+say("无公开数据","無公開資料","公開データなし")+"</small>";
            out += "</a>";
        }
        out += "</div>";
    }
    std::vector<std::pair<string,string>> labels;
    for (auto i=first;i<kinds.size();++i) labels.emplace_back(say.Kind(i),colors[i]);
    std::vector<LedgerRow> rows;
    for (const auto& d:s.days) {
        LedgerRow row{d.day,count(d.data),d.data.reports};
        std::copy(d.data.counts.begin()+first,d.data.counts.end(),row.levels.begin());
        rows.push_back(row);
    }
    return out+"<details class=daily open><summary>"+say("逐日对照","逐日對照","日別比較")+
        "</summary>"+DayBook(say,std::move(rows),total,labels)+"</details></section>";
}

bool Matches(const Filter& f, int id, string_view q) {
    while (!q.empty() && q.front() == ' ') q.remove_prefix(1);
    while (!q.empty() && q.back() == ' ') q.remove_suffix(1);
    if (q.empty() || to_string(id).find(q) != string::npos) return true;
    if (q=="蝴蝶" && (id==500043 || id==500044 || id==500045 || id==500185)) return true;
    if (LiveMatch(f,web::Subject::Kibo,id,q)) return true;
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

string EggRule(const Filter& f, const catalog::Egg& egg) {
    const Words say{f};
    string result = egg.size == 1 ? (say("指定物种 ·","指定物種 ·","種の指定 ・") + " ") + Name(f, egg.ids[0]) : to_string(egg.size) + (" " + say("种候选","種候選","種が候補"));
    if (egg.guarantee) result += (" " + say("· 六次内可得","· 六次內可得","・6 回以内に獲得")) + Name(f, egg.guarantee);
    if (egg.noFlash) result += (" " + say("· 无法孵出闪光","· 無法孵出閃光","・閃光は孵化しません"));
    if (egg.fixedAffix > 0) result += " · " + AffixName(f, 1 << (egg.fixedAffix - 1));
    return result;
}

// The player's reporting region determines the candidates. Translating the
// page must never change the pool or silently select another region.
const web::library::Source* EggSource(const Filter& f) {
    if (!f.directory || (f.region!="cn" && f.region!="jp")) return nullptr;
    return f.directory->library.game[f.region=="jp"][web::library::Egg].get();
}

struct HatchBook {
    const Filter& f;
    const web::library::Source* current;
    std::map<int,std::span<const int>> entries;

    explicit HatchBook(const Filter& filter):f(filter),current(EggSource(filter)) {
        if (current) {
            for (const auto& [id,row]:current->rows) if (!row.pool.empty()) entries.emplace(id,row.pool);
        }
        if (entries.empty() && f.region=="jp")
            for (const auto& entry:catalog::eggs) entries.emplace(entry.id,entry.Pool());
    }
    std::span<const int> Pool(int id) const {
        auto it=entries.find(id);
        return it!=entries.end() ? it->second : std::span<const int>{};
    }
    bool Match(int id,string_view q) const {
        if (q.empty() || to_string(id).find(q)!=string::npos || LiveMatch(f,web::Subject::Egg,id,q) ||
            EggTitle(f,id).find(q)!=string::npos) return true;
        const auto* old=catalog::FindEgg(id);
        if (old && (old->name.find(q)!=string_view::npos || old->tw.find(q)!=string_view::npos ||
                    old->ja.find(q)!=string_view::npos)) return true;
        auto candidates=Pool(id);
        return std::any_of(candidates.begin(),candidates.end(),[&](int pet){return Matches(f,pet,q);});
    }
    string Rule(int id) const {
        const Words say{f};
        auto pool=Pool(id);
        if (pool.empty()) return {};
        if (!current || !current->hatch) {
            if (f.region=="jp") if (auto* fixed=catalog::FindEgg(id)) return EggRule(f,*fixed);
        }
        string text=pool.size()==1 ? say("指定物种 · ","指定物種 · ","種の指定 ・ ")+Name(f,pool.front()) :
            to_string(pool.size())+" "+say("种候选","種候選","種が候補");
        if (!current || !current->hatch) return text;
        auto it=current->hatch->eggs.find(id);
        if (it==current->hatch->eggs.end()) return text;
        const auto& info=it->second;
        if (!info.guarantees.empty()) {
            text+=" · "+say("保底关联","保底關聯","確定枠");
            for (auto [pet,_]:info.guarantees) text+=" "+Name(f,pet);
        }
        if (info.quantities.size()==1 && info.quantities.begin()->first==1 &&
            info.traits.size()==1 && info.traits.begin()->first<=12)
            text+=" · "+AffixName(f,1<<(info.traits.begin()->first-1));
        if (info.quantities.size()==1 && info.quantities.contains(0))
            text+=" · "+say("无词缀","無詞綴","特性なし");
        return text;
    }
};

string EggFilters(const Stats& s) {
    const Words say{s.filter};
    const auto& f = s.filter;
    string out = "<section class=\"panel breeder\"><form method=get action=\"#view\" class=incubator>";
    auto next = f;
    next.egg = 0;
    next.affix = -2;
    next.page = 1;
    next.eggQuery.clear();
    out += FilterFields(next) + Hidden("region", f.region) + Hidden("day", f.day) + Hidden("rank", to_string(f.rank));
    if (!f.q.empty()) out += Hidden("q", f.q);
    out += ("<label>" + say("哪种蛋","哪種蛋","卵の種類") + "<select name=egg>") + Option("0", say("全部已确认的蛋","全部已確認的蛋","判明したすべての卵"), !f.egg);
    const HatchBook book{f};
    std::set<int> choices;
    for (auto& [id,_]:book.entries) choices.insert(id);
    if (book.entries.empty()) for (const auto& egg:catalog::eggs) choices.insert(egg.id);
    for (const auto& row:s.eggs) if (row.id>0) choices.insert(row.id);
    if (f.egg) choices.insert(f.egg);
    for (int id:choices)
        out+=Option(to_string(id),EggTitle(f,id)+" · "+to_string(id),id==f.egg);
    out += ("</select></label><label>" + say("原蛋词缀","原蛋詞綴","卵の特性") + "<select name=affix>");
    for (int fixed : {-2, 0, -1})
        out += Option(to_string(fixed), AffixName(f, fixed), fixed == f.affix);
    for (const auto& r : s.affixes)
        if (r.id > 0) out += Option(to_string(r.id), AffixName(f, r.id), r.id == f.affix);
    if (f.affix > 0 && !PublicRow(s.affixes, f.affix))
        out += Option(to_string(f.affix), AffixName(f, f.affix), true);
    out += ("</select></label><button>" + say("查看结果","查看結果","結果を見る") + "</button>");
    if (f.egg || f.affix != -2 || f.species) {
        next.species = 0;
        next.aptitude = 0;
        next.q.clear();
        next.rank = -1;
        out += "<a class=text-link href=\"" + Url(next, "view") + ("\">" + say("清除筛选","清除篩選","絞り込み解除") + "</a>");
    }
    out += "</form>";
    if (f.egg) {
        auto candidates=book.Pool(f.egg);
        if (!candidates.empty()) {
            const auto edition=f.region=="jp" ? "JP"s : "CN"s;
            out+="<details class=brood><summary>"+edition+" · "+book.Rule(f.egg)+"</summary>";
            if (book.current) if (auto it=book.current->rows.find(f.egg);it!=book.current->rows.end() && !it->second.effect.empty()) {
                auto desc=f.language=="zh-TW" && f.region=="cn" ? web::Traditional(it->second.effect) : it->second.effect;
                out+="<p class=note lang="+string(f.region=="jp" ? "ja" : "zh")+">"+Escape(desc)+"</p>";
            }
            out+="<div class=match>";
            for (int id:candidates) {
                auto chosen=f;
                chosen.species=id;
                chosen.page=1;
                chosen.q.clear();
                out+="<a href=\""+Url(chosen,"view")+"\""+(f.species==id ? " aria-current=true" : "")+
                     ">"+Portrait(f,id,39,true)+Name(f,id);
                if (const auto* c=PublicRow(s.species,id))
                    out+="<small>"+say("本组孵出","本組孵出","このグループで孵化")+" "+Format(Hatched(*c))+
                        say(" 只"," 隻"," 匹")+"</small>";
                out+="</a>";
            }
            out+="</div><p class=note>"+
                say("候选来自公开图鉴。点物种查看玩家实测，缺少可用记录时不标数量。",
                    "候選來自公開圖鑑。點物種查看玩家實測，缺少可用紀錄時不標數量。",
                    "候補は公開図鑑に基づきます。キボを選ぶと観測結果を表示します。記録がない場合、匹数は表示しません。")+
                "</p></details>";
        }
        if (f.directory && (web::library::Find(f.directory->library.game[0],web::library::Egg,f.egg) ||
            web::library::Find(f.directory->library.game[1],web::library::Egg,f.egg)))
            out+="<nav class=labor-links><a href=\""+AtlasUrl(f,"egg",f.egg)+"\">"+EggName(f,f.egg)+" · "+
                 say("孵化条件与词缀","孵化條件與詞綴","孵化条件と特性")+" →</a><a href=\""+
                 IncubatorURL(f,f.egg,f.species)+"\">"+say("孵化试算","孵化試算","孵化の試算")+" →</a></nav>";
    }
    if (book.entries.empty())
        out+="<p class=note>"+say("当前仅列本服实测，尚无本服的候选池资料。",
            "目前僅列本服實測，尚無本服的候選池資料。","対象サーバーの候補データがないため観測結果のみ表示します。")+"</p>";
    return out + "</section>";
}

string AffixRows(const Stats& s) {
    const Words say{s.filter};
    auto f = s.filter;
    f.page = 1;
    f.eggQuery.clear();
    string out = "<section id=modifiers class=\"panel results\">" +
        PanelTitle(say("哪些蛋更常孵出闪光？","哪些蛋更常孵出閃光？","どの卵から閃光が多く生まれる？"), say("保持蛋种和物种不变，比较孵化前的词缀","保持蛋種和物種不變，比較孵化前的詞綴","卵とキボの種類を固定して、孵化前の特性を比べます"));
    if (s.affixes.empty())
        return out + Empty(say("还没有可比较的词缀","還沒有可比較的詞綴","比較できる特性がありません"), say("试试全部蛋种或更长时间","試試全部蛋種或更長時間","全種類の卵やより長い期間もお試しください")) + "</section>";
    std::array<std::vector<const Species*>, 5> groups;
    for (const auto& row : s.affixes) {
        const auto m = row.id;
        const int section = m < 0 ? 4 : m == 0 ? 0 : m & (1 << 5) ? 3 : m & (1 << 4) ? 2 : 1;
        groups[section].push_back(&row);
    }
    const auto choice = f.affix;
    f.affix = -2;
    if (choice != -2)
        out += "<a class=text-link href=\"" + Url(f, "view") + ("\">" + say("查看全部词缀的孵化结果 →","查看全部詞綴的孵化結果 →","すべての特性の孵化結果を見る →") + "</a>");
    out += ("<div class=egg-head><span>" + say("完整组合","完整組合","特性の組み合わせ") + "</span><span>" + say("全部孵出","全部孵出","孵化全体") +
            "</span><span>" + say("特殊","特殊","特殊") + "</span><span>" + say("带闪光","帶閃光","閃光あり") +
            "</span><span>" + say("闪光占比","閃光占比","閃光の割合") + "</span></div>");
    const std::array labels{say("无词缀","無詞綴","特性なし"), say("其他词缀","其他詞綴","その他の特性"), say("闪光概率提高","閃光機率提高","閃光の確率上昇"), say("必出闪光","必出閃光","閃光確定"), say("词缀未读","詞綴未讀","特性未取得")};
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
                " open" : "") + "><summary>" + labels[k] + " · " + to_string(rows.size()) + (" " + say("组","組","組") + "</summary>");
        for (auto row : rows) {
            f.affix = row->id;
            const auto& c = row->data;
            out += "<a class=egg-row href=\"" + Url(f, "view") + "\"" + (f.affix == choice ? " aria-current=true" : "") + ">";
            out += "<strong>" + AffixName(f, f.affix) + " ›</strong>";
            out += ("<span data-head=" + say("孵出","孵出","孵化") + ">") + Format(Hatched(c)) + "</span>";
            out += ("<span data-head=" + say("特殊","特殊","特殊") + ">") + Format(Specials(c)) + "</span>";
            out += ("<span data-head=" + say("带闪光","帶閃光","閃光あり") + ">") + Format(Shiny(c)) + "</span>";
            out += ("<b data-head=" + say("闪光占比","閃光占比","閃光の割合") + ">") + Ratio(Shiny(c), Hatched(c)) + "</b></a>";
        }
        if (many) out += "</details>";
    }
    out += ("<p class=note>" +
            say("按各组合的全部孵出计算。必出、概率提高、未知词缀不可互当对照，组合达到公开门槛的日期可能不同","按各組合的全部孵出計算。必出、機率提高、未知詞綴不可互當對照，組合達到公開門檻的日期可能不同","分母は組み合わせごとの全孵化数です。確定、確率上昇、特性不明は別々にご覧ください。公開条件を満たす日は組ごとに異なる場合があります") +
            "</p></section>");
    return out;
}

string EggList(const Stats& s) {
    const Words say{s.filter};
    const auto& f = s.filter;
    const HatchBook book{f};
    const bool known=!book.entries.empty();
    auto next = f;
    next.eggQuery.clear();
    next.page = 1;
    string out = "<section class=\"panel eggbook\" id=eggs>" + PanelTitle(say("奇波蛋图鉴","奇波蛋圖鑑","キボの卵図鑑"),
        known ? say("输入物种名，反查哪些蛋能孵出它","輸入物種名，反查哪些蛋能孵出它","キボの名前で孵化する卵を検索") : say("按本服观测列出蛋种","按本服觀測列出蛋種","このサーバーで確認された卵を表示"));
    out += "<form method=get action=\"#eggs\" class=lookup>" + FilterFields(next) +
        Hidden("region", f.region) + Hidden("rank", to_string(f.rank)) + Hidden("day", f.day);
    if (!f.q.empty()) out += Hidden("q", f.q);
    out += ("<label>" + say("查蛋","查蛋","卵を検索") + "<input type=search name=e maxlength=20 placeholder=\"") +
           (known ? say("比如小浮蝶、灼华、蛋编号","比如小浮蝶、灼華、蛋編號","キボ名・卵名・卵の番号") : say("蛋名或蛋编号","蛋名或蛋編號","卵名・卵の番号")) + "\" value=\"" +
           Escape(f.eggQuery) + ("\"></label><button>" + say("查找","查找","検索") + "</button>");
    if (!f.eggQuery.empty()) out += "<a class=text-link href=\"" + Url(next, "eggs") + ("\">" + say("清空搜索","清空搜尋","検索をクリア") + "</a>");
    out += "</form>";
    std::vector<Species> rows = s.eggs;
    std::set<int> observed;
    for (const auto& row:rows) observed.insert(row.id);
    for (const auto& [id,_]:book.entries)
        if (!observed.contains(id)) rows.push_back({id,{}});
    std::sort(rows.begin(), rows.end(), [](const auto& a, const auto& b) {
        auto x = Hatched(a.data), y = Hatched(b.data);
        return x != y ? x > y : a.id < b.id;
    });
    string tiles;
    int shown = 0;
    for (const auto& row : rows) {
        if (!book.Match(row.id,f.eggQuery)) continue;
        auto candidates=book.Pool(row.id);
        if (shown == 6) tiles += ("</div><details class=more><summary>" + say("展开其余蛋种","展開其餘蛋種","他の卵を表示") + "</summary><div class=egg-grid>");
        next.egg = row.id;
        next.eggQuery = f.eggQuery;
        next.aptitude = 0;
        next.species = 0;
        next.q.clear();
        next.rank = -1;
        ++shown;
        tiles += "<a href=\"" + Url(next, "view") + "\" class=egg-tile" + (f.egg == row.id ? " aria-current=true" : "") + ">";
        tiles += "<strong>" + EggName(f, row.id) + "<small> #" + to_string(row.id) + "</small></strong>";
        if (!candidates.empty()) {
            tiles += "<span class=fledglings>";
            for (std::size_t j = 0; j < std::min<std::size_t>(4,candidates.size()); ++j) {
                const auto id = candidates[j];
                if (!PortraitUrl(f, id).empty())
                    tiles += "<span title=\"" + Name(f, id) + "\">" + Portrait(f, id, 32, true) + "</span>";
                else if (candidates.size() > 1) tiles += "<small>" + Name(f, id) + "</small>";
            }
            if (candidates.size() > 4) tiles += "<small>+" + to_string(candidates.size() - 4) + "</small>";
            tiles += "</span><span>" + book.Rule(row.id) + "</span>";
        }
        const auto& c = row.data;
        tiles += "<span class=yield>";
        if (Hatched(c)) tiles += (say("孵出","孵出","孵化") + " ") + Format(Hatched(c)) + (" " + say("只 · 特殊","只 · 特殊","匹・特殊") + " ") + Format(Specials(c)) + (" " + say("· 闪光","· 閃光","・閃光") + " ") + Format(Shiny(c));
        else tiles += say("暂无公开样本","暫無公開樣本","公開サンプルなし");
        tiles += "</span></a>";
    }
    if (!shown)
        return out + Empty(say("没有匹配的蛋种","沒有匹配的蛋種","該当する卵がありません"), known ? say("试试蛋名、物种名或编号","試試蛋名、物種名或編號","卵名・キボ名・番号をお試しください") : say("试试蛋名或编号","試試蛋名或編號","卵名か番号をお試しください")) + "</section>";
    out += ("<p class=note>" + say("共","共","全") + " ") + to_string(shown) + (" " + say("种蛋 ·","種蛋 ·","種の卵 ・") + " ") + (f.species ? Name(f, f.species) : say("全部物种","全部物種","全種")) +
        " · " + AffixName(f, f.affix) + (say("。点选后查看该蛋的全部物种","。點選後查看該蛋的全部物種","。選択すると、その卵から孵化したすべての種を表示します") + "</p>");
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
    const Words say{f};
    if (IsHatchSource(f.source) || f.source == 10) {
        if (rank == -1) return f.source == 10 ? say("死亡只数","死亡隻數","死亡数") : say("孵出只数","孵出隻數","孵化数");
        if (rank == -2) return say("特殊合计","特殊合計","特殊合計");
        if (rank == 0) return say("普通","普通","通常");
    }
    if (rank==-3) return say("有记录的日报","有紀錄的日報","記録のある日報");
    if (rank<=0) return say("特殊只数","特殊隻數","特殊の匹数");
    return say.Kind(rank);
}

string SpeciesTile(const Filter& f, const Species& species, std::size_t index) {
    const Words say{f};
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
            out += ("<span>" + say("最常见资质","最常見資質","最も多い素質") + " ") + Common(say,c.grades, grades) + ("</span><span>" + say("评级样本","評級樣本","評価サンプル") + " ") + Format(n) + (" " + say("只","隻","匹") + "</span>");
        } else out += c.maskedGrades ? ("<span>" + say("评级样本不足","評級樣本不足","評価サンプル不足") + "</span>") : ("<span>" + say("暂无总体评级","暫無總體評級","総合評価なし") + "</span>");
        out += "</div><div class=tile-actions>" + AtlasAction(f,"kibo",species.id) + "<a href=\"" + Url(next, "grades") + ("\">" + say("看资质和皇冠","看資質和皇冠","素質と王冠を見る") + "</a><a href=\"") + Url(next, "axes") + ("\">" + say("看六维 →","看六維 →","能力 6 項目を見る →") + "</a></div></article>");
        return out;
    }
    out += "</span></span><strong class=pet-n>" + Format(Score(c, f.rank)) +
        "<small>" + (f.rank == -3 ? (" " + say("份","份","件")) : (" " + say("只","隻","匹"))) + "</small></strong></a>";
    out += "<div class=tile-facts>";
    const bool hatch = IsHatchSource(f.source);
    if (hatch) {
        const auto n = Hatched(c);
        if (f.rank >= 0) out += "<span>"s + say.Kind(f.rank) + (say("占该物种","占該物種","・この種のうち") + " ") + Ratio(c.counts[f.rank], n) + "</span>";
        else out += ("<span>" + say("特殊","特殊","特殊") + " ") + Format(Specials(c)) + (" " + say("只 ·","只 ·","匹 ・") + " ") + Ratio(Specials(c), n) + "</span>";
        out += ("<span>" + say("带闪光","帶閃光","閃光あり") + " ") + Format(Shiny(c)) + (" " + say("只","隻","匹") + "</span>");
    } else if (f.source == 10) {
        out += ("<span>" + say("普通死亡","普通死亡","通常の死亡") + " ") + Format(c.counts[0]) + (" " + say("只","隻","匹") + "</span><span>" + say("击败特殊奇波","击败特殊奇波","特殊の死亡") + " ") + Format(Specials(c)) + (" " + say("只","隻","匹") + "</span>");
    } else {
        if (f.rank > 0) out += "<span>"s + say.Kind(f.rank) + (say("占该物种特殊","占該物種特殊","・この種の特殊のうち") + " ") + Ratio(c.counts[f.rank], Specials(c)) + "</span>";
        else if (f.rank == -3) out += ("<span>" + say("特殊","特殊","特殊") + " ") + Format(Specials(c)) + (" " + say("只","隻","匹") + "</span>");
        else out += ("<span>" + say("见于","見於","日報") + " ") + Format(c.active) + (" " + say("份日报","份日報","件の集計") + "</span>");
        out += ("<span>" + say("覆盖公开日的日报","覆蓋公開日的日報","公開対象日の日報") + " ") + Ratio(c.active, c.reports) + "</span>";
    }
    out += "</div><div class=tile-actions>" + AtlasAction(f,"kibo",species.id) + "<a href=\"" + Url(next, "types") + ("\">" + say("看类型分布","看類型分佈","タイプの分布を見る") + "</a>");
    if (!hatch && !CatchSource(next)) next.source = -2;
    out += "<a href=\"" + Url(next, "grades") + ("\">" + say("看资质","看資質","素質を見る") + "</a>");
    out += "<a href=\"" + Url(next, "rainbow") + ("\">" + say("彩色词条 →","彩色詞條 →","虹色因子 →") + "</a></div></article>");
    return out;
}

string SpeciesList(const Stats& s) {
    const Words say{s.filter};
    const auto& f = s.filter;
    string out = "<section class=\"panel atlas\" id=species>" + PanelTitle(say("物种图鉴","物種圖鑑","キボ図鑑"), say("按当前日期与来源，跨物种比较","按當前日期與來源，跨物種比較","選択中の日付と入手経路で種別に比較"));
    out += "<form class=lookup action=\"#species\" method=get>" +
        FilterFields(f) + Hidden("day", f.day) + Hidden("region", f.region) +
        ("<label>" + say("找物种","找物種","種を検索") + "<input name=q type=search maxlength=20 placeholder=\"" +
            say("名称、图鉴号或编号","名稱、圖鑑號或編號","名前・図鑑番号・ID") + "\" value=\"") +
        Escape(f.q) + "\"></label>";
    if (!Ordinary(f)) {
        out += ("<label>" + say("排序","排序","並べ替え") + "<select name=rank>");
        for (int i : {-1, -3, -2, 0, 1, 2, 3, 4, 5}) {
            if ((i == -2 || i == 0) && !IsHatchSource(f.source) && f.source != 10) continue;
            out += Option(to_string(i), RankTitle(f, i), f.rank == i);
        }
        out += "</select></label>";
    }
    out += ("<button>" + say("查找","查找","検索") + "</button>");
    if (!f.q.empty() || f.rank != -1) {
        auto reset = f;
        reset.q.clear();
        reset.rank = -1;
        reset.page = 1;
        out += "<a class=text-link href=\"" + Url(reset, "species") + ("\">" + say("重置列表","重置清單","一覧をリセット") + "</a>");
    }
    out += "</form>";
    if (f.source == 3)
        out += ("<p class=note>" +
            say("只标了特殊类型的地点计入遇见总数，认出物种后才列入图鉴","只標了特殊類型的地點計入遇見總數，認出物種後才列入圖鑑","特殊タイプだけが判明した地点も遭遇数に含みます。種が判明すると図鑑に表示します") +
            "</p>");
    std::vector<const Species*> list;
    if (!Ordinary(f))
        out += ("<p class=note>" +
            say("各物种按有记录的日期统计，有效天数可能不同","各物種按有紀錄的日期統計，有效天數可能不同","記録のある日のみ集計するため、有効日数は種によって異なります") +
            "</p>");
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
            (Ordinary(f) ? (" " + say("· 按物种编号排列，共","· 按物種編號排列，共","・種の番号順、全") + " ") : (" " + say("· 按“","· 按“","・「")) + RankTitle(f, f.rank) + (say("”从高到低排列，共","”從高到低排列，共","」の降順、全") + " ")) +
            Format(count) + (" " + say("个物种有公开记录","個物種有公開紀錄","種に公開記録があります") + "</p><div class=tiles>");
        for (int i = (page - 1) * perPage; i < std::min(count, page * perPage); ++i)
            out += SpeciesTile(f, *list[i], static_cast<std::size_t>(i + 1));
        out += "</div>";
    } else if (f.q.empty()) {
        out += Empty(say("暂无匹配的物种记录","暫無符合的物種記錄","該当する種の記録がありません"), say("可换个类型或日期，物种每天至少要有 1 份匹配的日报","可換個類型或日期，物種每天至少要有 1 份匹配的日報","タイプまたは日付を変更してください。1 種につき 1 日 1 件以上の日報が必要です"));
    } else {
        out += Empty(say("没找到匹配的公开统计","沒找到匹配的公開統計","条件に合う公開記録はありません"), say("试试简称、编号或其他日期","試試簡稱、編號或其他日期","略称・番号・別の日付をお試しください"));
    }
    if (pages > 1) {
        auto next = f;
        out += ("<nav class=pager aria-label=\"" + say("物种翻页","物種翻頁","図鑑のページ") + "\">");
        auto link = [&](int p, const string& label) {
            next.page = p;
            return Choice(next, label, p == page, "species");
        };
        if (page > 1) out += link(page - 1, say("上一页","上一頁","前へ"));
        for (int p = 1; p <= pages; ++p) {
            if (p == 1 || p == pages || (page - 1 <= p && p <= page + 1)) out += link(p, to_string(p));
            else if (p == 2 || p == pages - 1) out += "<span>…</span>";
        }
        if (page < pages) out += link(page + 1, say("下一页","下一頁","次へ"));
        out += "</nav>";
    }
    if (!page && f.q.empty() && f.directory) {
        string plates;
        int used=0;
        for (const auto& row : catalog::names) {
            if (row.id==f.species || row.number.empty() || PortraitUrl(f,row.id).empty()) continue;
            plates+="<a href=\""+AtlasUrl(f,"kibo",row.id)+"\"><small>#"+Escape(row.number)+"</small>"+
                Portrait(f,row.id,88,true)+"<b>"+Name(f,row.id)+"</b><span>"+
                Element(f,row.first)+Element(f,row.second)+"</span></a>";
            if (++used==6) break;
        }
        if (used) out+="<div class=plates><h3>"+say("翻阅奇波图鉴","翻閱奇波圖鑑","キボ図鑑を見る")+
            "</h3><p>"+say("图鉴资料，与当前统计无关","圖鑑資料，與目前統計無關","図鑑の情報です。集計には含まれません")+
            "</p><div>"+plates+"</div></div>";
    }
    if (!f.q.empty()) {
        out += ("<details class=more open><summary>" + say("也在奇波图鉴中查找","也在奇波圖鑑中查找","キボ図鑑でも検索") +
            "</summary><div class=match>");
        bool any = false;
        auto match = [&](int id) {
            if (!Matches(f, id, f.q)) return;
            out += "<a href=\"" + AtlasUrl(f,"kibo",id) + "\">" + Portrait(f, id, 36, true) +
                Name(f, id) + "<small>" + to_string(id) + "</small></a>";
            any = true;
        };
        for (const auto& row : catalog::names) match(row.id);
        if (f.directory) {
            for (const auto& [id, entry] : f.directory->rows) {
                if (Find(id)) continue;
                if (!entry.ja.empty() || !entry.zh.empty()) match(id);
            }
            for (const auto& [key,titles] : f.directory->names) {
                if (key.first==web::Subject::Kibo && !Find(key.second) && !f.directory->Lookup(key.second))
                    match(key.second);
            }
        }
        if (!any) out += ("<p>" + say("奇波图鉴也没有匹配的物种","奇波圖鑑也沒有匹配的物種","図鑑にも該当するキボはありません") + "</p>");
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
        " "+ClockHour(peak->hour)+" · "+Format(peak->quantity)+"</b></div>";
    FlowFigure figure;
    string details;
    for (int i=0;i<24;++i) {
        const int h=(i+4)%24;
        const auto* row=points[h];
        const string label=ClockHour(h);
        figure.Add(label.substr(0,2),row ? row->quantity : 0,peak->quantity,row ? label+" · "+Format(row->quantity) : ""s);
        if (row) {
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
    }
    out+=figure.Print()+"<details><summary>"+say("按小时查看只数、日报与类型","按小時查看隻數、日報與類型","時刻別の個体数・日報数・タイプ")+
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
    return "<details class=hour-rates><summary>"+say("每 100 个观察小时新增多少只？","每 100 個觀察小時新增多少隻？",
        "観測 100 時間あたりの新発見数")+"</summary><p class=note>"+
        say("按同份日报、同地图、同小时配对。只数 / 观察时间，右侧为每百小时只数。观察不足 1 小时不换算。",
            "按同份日報、同地圖、同小時配對。隻數 / 觀察時間，右側為每百小時隻數。觀察不足 1 小時不換算。",
            "同じ日報・マップ・時間帯の新発見数と観測時間を照合。右端は 100 時間換算。合計 1 時間未満は算出しません。")+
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
          say("单日同组需 1 份带时间的日报。旧版未记录的时间不补算。","單日同組需 1 份帶時間的日報。舊版未記錄的時間不補算。",
              "同日同区分で時刻付き日報 1 件が必要です。旧版の未記録分は含みません。"))+"</section>";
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
      "空格表示缺记录或样本不足。每个游戏日按组有 1 份就公开，地图、类型和观察覆盖各自计算，小计可能不等于总数。",
      "空格表示缺記錄或樣本不足。每個遊戲日按組有 1 份就公開，地圖、類型和觀察覆蓋各自計算，小計可能不等於總數。",
      "空欄は未記録または少数サンプルです。日ごとに各区分 1 件から公開。マップ別・タイプ別の合計と一致しない場合があります。")+"</p></section>";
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
                               (f.egg ? EggName(f, f.egg) : say("全部原蛋","全部原蛋","すべての卵")))+"</small></h3>";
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
            const auto title=eggs ? EggName(f, row.id)+(catalog::FindEgg(row.id) ? " #"+to_string(row.id) : ""s) : Name(f,row.id);
            out+="<div class=outcome-row><a href=\""+Url(next,"outcomes")+"\""+
                ((eggs?f.egg:f.species)==row.id ? " aria-current=true"s : ""s)+">"+title+"</a>"+
                "<span>"+Format(n)+say(" 只"," 隻"," 匹")+" · "+Format(c.active)+say(" 份"," 份"," 件")+"</span>"+
                "<span>"+say("特殊","特殊","特殊")+" <b>"+Ratio(Specials(c),n)+"</b></span>"+
                "<span>"+say("含闪光","含閃光","閃光あり")+" <b>"+Ratio(Shiny(c),n)+"</b></span>"+
                "<div>"+AtlasAction(f,eggs ? "egg" : "kibo",row.id)+"<a href=\""+Url(next,"clock")+"\">"+say("时段","時段","時間帯")+"</a>"+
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
                (say.f.region=="cn" && say.f.language=="zh-CN") ||
                (say.f.region=="jp" && say.f.language=="ja-JP"))) return Escape(live);
    }
    const auto* label=DrawLabel(kind,id);
    if ((kind==1 || kind==9) && !(label && say.f.language=="zh-TW" && !label->tw.empty())) {
        const auto live=LiveTitle(say.f,kind==1 ? web::Subject::Hero : web::Subject::Anima,id);
        if (!live.empty()) return Escape(live);
    }
    if (label) {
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
    if (category==1 && id!=199002 && say.f.directory &&
        (DrawLabel(1,id) || !say.f.directory->Title(web::Subject::Hero,id,false).empty() ||
         !say.f.directory->Title(web::Subject::Hero,id,true).empty())) {
        out+=" style=\"background-image:url('"+string(web::artworkHost)+"/img/avatar/"+to_string(id)+".webp')\"";
    }
    if (category==9 && say.f.directory) {
        const auto& icons=say.f.directory->animaIcons;
        if (const auto it=icons.find(id); it!=icons.end())
            return out+"><img loading=lazy alt=\"\" decoding=async width=48 height=48 src=\""+
                string(web::guideHost)+"/images/ui/icon/soulessenceb/tex_icon_soulessenceb_"+it->second+".webp\"></span>";
    }
    return out+">"+(category==1 ? "✧" : "◇")+"</span>";
}

string DrawPoint(string label,Number n,Number base,string_view color="#397ad3") {
    if (!n) return {};
    return "<li><span>"+label+"</span><span class=locator><span style=\"--share:"+Width(n,base)+
           ";--ink:"+string(color)+"\"></span></span><b>"+Format(n)+"</b><small>"+Ratio(n,base)+"</small></li>";
}

// One consistent rarity palette for the result, the pool list and the daily replay.
string RarityWheel(const Words& say,const DrawStudy& study) {
    const auto& row=study.total;
    const bool memory=say.f.source==13;
    std::vector<OrbitPart> parts;
    for (int i:{4,3,2,1,0}) if (row.rarity[i]) {
        const auto label=memory && i>=2 ? to_string(i+1)+"★" : DrawRarity(say,i);
        parts.push_back({label,rewardInk[i],row.rarity[i],{},{},{},{},i});
        if (say.f.item) continue;
        parts.back().example=FieldNote(say,study.items,[i](const DrawGroup& r){ return r.rarity[i]; },
            [&](const DrawGroup& r,const string& badge,const string& amount) {
                auto pick=say.f;
                pick.category=r.category;
                pick.item=r.item;
                return "<a class=specimen href=\""+Url(pick,"draws")+"\">"+DrawThumb(say,r.category,r.item)+
                    "<span><small>"+badge+"</small><b>"+DrawName(say,r.category,r.item)+" · "+amount+
                    say(" 次"," 次"," 回")+"</b></span></a>";
            });
    }
    std::stable_sort(parts.begin(),parts.end(),[](const auto& a,const auto& b) { return a.count>b.count; });
    auto wheel=Orbit(say,parts,row.pulls,
        memory ? say("星级分布","星級分佈","レア度別") : say("稀有度分布","稀有度分佈","レア度別"),
        memory ? say(" 次"," 次"," 回") : say(" 抽"," 抽"," 回"),Glyph::Sparkles);
    if (!wheel.empty()) return wheel;
    string out="<div class=draw-lists><div><ul>";
    for (const auto& p:parts) out+=DrawPoint(p.label,p.count,row.pulls,p.ink);
    return out+"</ul></div></div>";
}

string DrawDates(const Stats& s) {
    const auto& f=s.filter;
    const Words say{f};
    string out="<form class=draw-dates action=\"#banners\" method=get>"+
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


string ReportCount(const DrawGroup& row) {
    if (row.sourceReports) return (row.sourceReportsLowerBound ? "≥ "s : ""s)+Format(row.sourceReports);
    return (row.reportsLowerBound ? "≥ "s : ""s)+Format(row.reports);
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
    for (const auto& row:d.pools) {
        const int id=row.pool;
        next=f;
        next.pool=id;
        const auto image=f.directory ? "<img width=84 height=84 loading=lazy alt=\"\" src=\""+
            string(web::guideHost)+"/images/ui/icon/item/tex_icon_item_soulessencecard0"+to_string(id-1810000)+".webp\">" :
            Icon(Glyph::Gem);
        out+="<article"+(f.pool==id ? " class=chosen"s : ""s)+"><a href=\""+Url(next,"draws")+
            "\"><span class=memory-title>"+image+"<strong>"+MemoryName(say,id)+"</strong>"+
            Icon(Glyph::ArrowRight)+"</span>";
        {
            out+="<span>"+(f.item ? DrawName(say,9,f.item)+" "+Format(row.pulls)+" / "+Format(row.denominator)+
                " · "+Ratio(row.pulls,row.denominator) : Format(row.pulls)+say(" 次拆封"," 次拆封"," 回の開封"))+"</span>";
            out+="<small>"+ReportCount(row)+say(" 份日报"," 份日報"," 件の日報")+"</small>";
            if (!f.item) {
                out+="<ul>";
                for (int k:{4,3,2,1,0}) out+=DrawPoint(k>=2 ? to_string(k+1)+"★" : DrawRarity(say,k),row.rarity[k],row.pulls,rewardInk[k]);
                out+="</ul>";
            }
        }
        out+="</a></article>";
    }
    out+="</div></section><section id=draws class=\"panel draw-results\">"+
        PanelTitle(MemoryName(say,f.pool)+(f.item ? " · "+DrawName(say,9,f.item) : ""s),Range(f));
    if (!total.pulls) return out+Empty(say("暂无可公开的拆封记录","暫無可公開的拆封記錄","公開できる開封記録はありません"),
        say("同一天每组需至少 1 份日报，可切换日期或记忆种类。","同一天每組需至少 1 份日報，可切換日期或記憶種類。",
            "同日・同一グループの日報が 1 件以上必要です。日付または記憶の種類を変更してください。"))+"</section>";
    out+=RarityWheel(say,s.draws)+"<div class=\"draw-lists sample-base\"><div><h3>"+say("已公开结果","已公開結果","公開された結果")+"</h3><ul>";
    out+="<li><span>"+say("拆封总数","拆封總數","開封総数")+"</span><strong>"+Format(total.denominator)+"</strong></li>";
    out+="<li><span>"+say("参与日报","參與日報","日報数")+"</span><strong>"+ReportCount(total)+"</strong></li>";
    if (f.item) out+=DrawPoint(say("灵子占比","靈子佔比","アニマの割合"),total.pulls,total.denominator);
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
                 say(" 抽 · "," 抽 · "," 回・")+ReportCount(row)+say(" 份日报"," 份日報"," 件の日報"))+"</span><span>SSR "+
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
            say("同组单日至少需要 1 份日报。可尝试其他日期、卡池或物品。","同組單日至少需要 1 份日報。可嘗試其他日期、卡池或物品。",
                "同日・同じ区分の日報が 1 件以上必要です。日付・ガチャ・報酬を変更してください。"))+"</section>";
    }
    const auto ssr=row.rarity[4],known=ssr-row.intervals[0],classified=row.featured[1]+row.featured[2];
    const auto card=[](const string& name,const string& stat,const string& note) {
        return "<div><span>"+name+"</span><strong>"+stat+"</strong><small>"+note+"</small></div>";
    };
    out+="<div class=draw-metrics>"+card(say("公开抽数","公開抽數","公開回数"),Format(row.pulls),
        ReportCount(row)+say(" 份日报"," 份日報"," 件の日報"))+
        card(f.category ? say("占同池总抽数","佔同池總抽數","全体に対する割合") : say("SSR 占比","SSR 佔比","SSR の割合"),
            Ratio(f.category ? row.pulls:ssr,row.denominator),
            Format(f.category ? row.pulls:ssr)+" / "+Format(row.denominator))+
        card(say("已识别五星中的 UP 占比","已識別五星中的 UP 佔比","判定済み★5 のピックアップ比率"),
            classified ? Ratio(row.featured[2],classified) : "—"s,
            classified ? Format(row.featured[2])+" / "+Format(classified) : say("没有可判定的记录","沒有可判定的記錄","判定可能な記録なし"))+
        card(say("平均 SSR 间隔","平均 SSR 間隔","SSR の平均間隔"),
            known ? Decimal(double(row.gapSum)/double(known),2) : "—"s,
            Format(known)+say(" 次已知间隔"," 次已知間隔"," 件の判明分"))+"</div>";
    out+=RarityWheel(say,s.draws);
    if (ssr) out+="<div class=\"draw-lists sample-base\"><div><h3>"+say("SSR 结果","SSR 結果","SSR 内訳")+"</h3><ul>"+
        DrawPoint("UP",row.featured[2],ssr,"#168882")+
        DrawPoint(say("其他五星","其他五星","その他の★5"),row.featured[1],ssr,"#d77848")+
        DrawPoint(say("不适用或未知","不適用或未知","対象外・不明"),row.featured[0],ssr,"#8a99b6")+"</ul></div></div>";
    if (known) {
        out+="<details><summary>"+say("查看相邻 SSR 间隔","查看相鄰 SSR 間隔","SSR 間の回数分布")+
            "</summary><div class=draw-lists><div><ul>";
        int displayed{};
        for (int i=1;i<=10;++i) {
            if (!row.intervals[i]) continue;
            if (++displayed==6) out+="</ul></div><div><ul>";
            out+=DrawPoint(i==10 ? "91+"s : to_string(i*10-9)+"–"+to_string(i*10),row.intervals[i],known);
        }
        out+="</ul></div></div>";
        if (row.intervals[0]) out+="<p class=note>"+say("间隔未知，未计入分布","間隔未知，未計入分布","間隔不明のため分布対象外")+
            " "+Format(row.intervals[0])+"</p>";
        out+="</details>";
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
                out+="<div class=atlas-draw-row><a href=\""+Url(next,"draws")+"\""+(next.item==f.item?" aria-current=true"s:""s)+">"+
                    DrawThumb(say,row.category,row.item)+"<span><strong>"+DrawName(say,row.category,row.item)+
                    "</strong><small>"+Format(n)+" / "+Format(row.denominator)+"</small></span><b>"+
                    Ratio(n,row.denominator)+"</b></a>"+AtlasAction(f,row.category==1 ? "hero" : "anima",row.item)+"</div>";
            }
            out+="</div></details>";
        }
    }
    if (f.source==13) return out+"<p class=note>"+say(
        "按同类记忆的公开拆封总数计算。单份报告也计入。",
        "按同類記憶的公開拆封總數計算。單份報告也計入。",
        "同じ種類の記憶の公開開封総数が分母です。日報 1 件から集計します。")+"</p></section>";
    out+="<p class=note>"+say("按所选期间同池总抽数计算占比。单份报告也计入。",
        "按所選期間同池總抽數計算佔比。單份報告也計入。",
        "同じガチャの期間内総回数を分母とし、日報 1 件から集計します。")+
        "</p></section>";
    return out;
}

string DrawTime(const Stats& s) {
    const auto& f=s.filter;
    const Words say{f};
    const auto& d=s.draws;
    string out="<section id=draw-clock class=\"panel draw-clock\">"+PanelTitle(
        f.source==13 ? say("拆封时段","拆封時段","開封の時間帯") : say("抽卡时段","抽卡時段","ガチャの時間帯"),
        say("服务器时间 · 00:00 至 24:00","伺服器時間 · 00:00 至 24:00","サーバー時刻・00:00 から 24:00"));
    const auto table=[&](const std::vector<DrawGroup>& data) {
        string list="<ol class=draw-history>";
        for (const auto& r:data) {
            const string key=ClockHour(r.hour);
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
            "</b></div>";
        FlowFigure figure;
        for (int hour=0;hour<24;++hour) {
            const auto* row=rows[hour];
            const string label=ClockHour(hour);
            figure.Add(label.substr(0,2),row ? row->pulls : 0,peak->pulls,
                       row ? label+" · "+Format(row->pulls)+" / "+Format(row->denominator) : ""s);
        }
        out+=figure.Print()+"<details><summary>"+(f.source==13 ? say("每小时拆封次数与星级","每小時拆封次數與星級","時間帯別の開封数・レア度") : f.category ?
            say("每小时抽数 / 同池总抽数","每小時抽數 / 同池總抽數","時間別の回数 / 総回数"):
            say("每小时抽数与稀有度","每小時抽數與稀有度","時間別の回数とレア度"))+
            "</summary>"+table(d.hours)+"</details></article>";
    }
    out+="<p class=note>"+(f.source==13 ? say("空白时段缺记录或样本不足。拆封高峰不代表高星概率更高。",
        "空白時段缺記錄或樣本不足。拆封高峰不代表高星機率更高。","空欄は未記録またはサンプル不足です。開封回数の多さは高レアの出やすさを意味しません。") :
        say("空白时段缺记录或未达门槛。高峰反映玩家抽卡时间，不能据此断言哪个时段更容易出货。",
        "空白時段缺記錄或未達門檻。高峰反映玩家抽卡時間，不能據此斷言哪個時段更容易出貨。",
        "空欄は記録なし、または公開基準未満。回数のピークは当たりやすさを意味しません。"))+"</p></section>";
    std::vector<Frame> days;
    for (const auto& r : d.days) {
        if (std::accumulate(r.rarity.begin(),r.rarity.end(),Number{})!=r.pulls) continue;
        Frame entry{r.day,r.reports,{},r.reportsLowerBound};
        std::copy(r.rarity.begin(),r.rarity.end(),entry.series.begin());
        days.push_back(std::move(entry));
    }
    std::vector<LedgerRow> records;
    for (const auto& drow:d.days) {
        LedgerRow row{drow.day,drow.pulls,drow.reports,drow.denominator,{},drow.reportsLowerBound};
        std::reverse_copy(drow.rarity.begin(),drow.rarity.end(),row.levels.begin());
        records.push_back(row);
    }
    std::vector<std::pair<string,string>> labels;
    for (int i=4;i>=0;--i) labels.emplace_back(f.source==13 && i>=2 ?
        to_string(i+1)+"★" : DrawRarity(say,i),rewardInk[i]);
    out+="<section id=draw-days class=\"panel draw-clock\">"+PanelTitle(
        say("每日变化","每日變化","日ごとの変化"),say("点日期查看当天时段","點日期查看當天時段","日付からその日の時間帯へ"))+
        DailyFlow(say,d.days,[](const auto& row){return row.pulls;})+
        Replay(say,std::move(days),true)+DayBook(say,std::move(records),
            f.source==13 ? say("拆封数","拆封數","開封数") : say("抽数","抽數","回数"),labels)+"</section>";
    return out;
}

string SharingNote(const Filter& f) {
    const Words say{f};
    return "<details><summary>"+say("重装后会重复统计吗？","重新安裝後會重複統計嗎？","再インストールすると重複しますか？")+
        "</summary><p>"+say(
        "从蓝源日报 1.4.4 起，插件按服区、角色、游戏日和类别在本机生成去重码。换天换码，不上传角色号。重试不会多算，重装后不完整的奇波或拆封记录无法覆盖先前的记录。旧版随机编号无法追溯匹配。可在「社区分享」关闭上传。",
        "從藍源日報 1.4.4 起，外掛依伺服器、角色、遊戲日及類別在本機產生去重碼。每日換碼，不上傳角色編號。重試不會多算，重新安裝後不完整的奇波或拆封紀錄無法覆蓋先前的紀錄。舊版隨機編號無法追溯比對。可在「社群分享」關閉上傳。",
        "1.4.4 以降はサーバー・キャラ・ゲーム日・分類ごとに端末で重複防止コードを作成します。コードは日替わりで、キャラ番号は送信しません。再送は重複せず、再インストール後の不完全なキボ・開封記録で元の記録を上書きしません。旧版の乱数 ID は照合できません。共有は設定で停止できます。")+
        "</p></details><details><summary>"+say("如何停止上传？","如何停止上傳？","共有を停止するには？")+
        "</summary><p>"+say(
        "在蓝源日报的社区页关闭自动分享，或单独关闭某类记录。关闭后停止发送，已计入的汇总会保留。重新打开时，插件会按原日期补交本机保留的未上传日报。公开统计不显示账号、昵称或个体编号。",
        "在藍源日報的社群頁關閉自動分享，或單獨關閉某類紀錄。關閉後停止傳送，已計入的彙總會保留。重新開啟時，外掛會依原日期補傳本機保留的未上傳日報。公開統計不顯示帳號、暱稱或個體編號。",
        "藍源日報のコミュニティ画面で自動共有をオフにします。項目ごとにも停止できます。集計済みの件数は残ります。再開すると、端末に残っている未送信の日報を元の日付で送ります。アカウントやニックネーム、個体番号は公開しません。")+
        "</p></details><details><summary>"+say("图鉴和图片来自哪里？","圖鑑和圖片來自哪裡？","図鑑と画像の出典は？")+
        "</summary><p><small class=source-credit>BWIKI · Ennead · Azur Promilia Wiki</small></p><p>"+say(
        "图鉴参考公开资料，图片取自游戏官方与公开攻略站。部分图片会直接从图源加载。未匹配到名称时显示编号，不影响日报统计。",
        "圖鑑參考公開資料，圖片取自遊戲官方與公開攻略站。部分圖片會直接從圖源載入。沒有對應名稱時顯示編號，不影響日報統計。",
        "図鑑には公開資料を使用しています。ゲーム公式や攻略サイトの画像は、提供元から直接読み込むことがあります。名前が不明な場合は番号を表示します。日報の集計には影響しません。")+
        "</p></details>";
}

string DrawPage(const Stats& s) {
    const auto& f=s.filter;
    const Words say{f};
    const bool memory=f.source==13;
    string out=memory ? MemoryStudy(s) : DrawSelection(s)+DrawOverview(s);
    if (!memory) out+="<nav class=labor-links><a href=\""+AtlasUrl(f,"tools")+"\">"+
        say("限定观测预算","限定觀測預算","限定観測の計画")+" →</a><a href=\""+GuideToolUrl(f,"observe")+"\">"+
        say("观测模拟","觀測模擬","ガチャシミュレーター")+"</a><a href=\""+GuideToolUrl(f,"drawlog")+"\">"+
        say("抽卡复盘","抽卡回顧","ガチャ履歴の集計")+"</a></nav>";
    if (s.draws.total.pulls) out+=RewardFrequency(s)+DrawItems(s)+DrawTime(s);
    if (s.draws.total.pulls) {
        const auto& t=s.draws.total;
        out+="<p class=note>";
        if (t.sourceReports && t.sourceReports!=t.reports) {
            out+=ReportCount(t)+say(" 份日报，分日合计 "," 份日報，分日合計 "," 件の日報、日別の延べ件数 ")+
                (t.reportsLowerBound ? "≥ "s : ""s)+Format(t.reports)+say(" 份。"," 份。"," 件。");
        }
        out+=say("本服零点换日。同份日报跨零点时，两天各计一次，区间合计只算一次。份数不等于人数，≥ 表示旧档只能确定下限。",
                 "本服零點換日。同份日報跨零點時，兩天各計一次，區間合計只算一次。份數不等於人數，≥ 表示舊檔只能確定下限。",
                 "サーバーの 0 時で日付を区切ります。日をまたぐ日報は両日に含め、期間全体では 1 件とします。件数は人数とは異なり、≥ は過去の記録の下限です。")+"</p>";
    }
    out+=Related(f);
    out+="<section id=about class=\"panel about\"><h2>"+say("统计说明","統計說明","集計方法")+"</h2><p>";
    if (memory) {
        out+=say("按本服 00:00 换日。只计确认拆封后获得的灵子，制作或持有未开封的记忆不计。每服每日各组有 1 份日报就公开。候选灵子数量不能推断获得概率。",
            "按本服 00:00 換日。只計確認拆封後獲得的靈子，製作或持有未開封的記憶不計。每服每日各組有 1 份日報就公開。候選靈子數量不能推斷獲得機率。",
            "サーバーの 00:00 に日付を切り替えます。開封結果のアニマのみを集計し、未開封の記憶の製作・所持は除外します。同日・同一サーバー・同一グループの日報 1 件から公開します。候補数だけでは排出率は分かりません。");
    } else out+=say("按游戏服务器 00:00 换日。活动日期按已核实的本服公告。每个卡池按编号区分，未知名称仍保留编号。实际抽取的记录才计入抽数，附赠物品不计入。",
        "按遊戲伺服器 00:00 換日。活動日期按已核實的本服公告。每個卡池按編號區分，未知名稱仍保留編號。實際抽取的記錄才計入抽數，附贈物品不計入。",
        "サーバーの 00:00 に日付を切り替えます。確認済みの開催日だけ表示。ガチャは ID ごとに集計し、おまけは除外します。")+
        "</p><p>"+say("仅将已确认目标的五星计入 UP 占比。间隔包含本次 SSR，首次记录、前序缺失或无法配对时不推算。只统计参与分享的日报，结果不代表官方概率。",
        "僅將已確認目標的五星計入 UP 佔比。間隔包含本次 SSR，首次記錄、前序缺失或無法配對時不推算。只統計參與分享的日報，結果不代表官方機率。",
        "ピックアップ判定は確認済みの SSR のみ。間隔は今回の SSR を含み、前回が不明の場合は推定しません。参加者の集計であり公式確率とは異なります。");
    out+="</p>"+SharingNote(f)+"</section>";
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
            say("", "各蛋種只計能配對原蛋的孵化，推定和蛋種未明的紀錄另列。蛋的詞綴和閃光的彩色詞條分開。野外占比只比較五類特殊奇波，無變種捕捉另看資質。彩色詞條只以讀到對應資料的樣本計算，未讀不當作沒有。",
            "卵別の集計には元の卵と対応する孵化だけを使い、推定と卵不明は別に表示します。卵の効果と虹色特性は別です。野外の比率は特殊 5 分類で計算し、変種なしの捕獲の資質とは分けます。虹色特性は判明した分のみを対象とし、未取得は特性なしとみなしません。"));
        text += section(say("样本","樣本數與分母","標本数と分母"),
            say("", "每個伺服器每日同組有 1 份日報就公開。每份平均為總數除以日報份數，逐日表換算為每百份。各物種只計達標日期，分母為當日所有日報，不能跨組直接相加。觀察時間、捕捉偏好和保底可能影響分布，結果不代表官方機率。",
            "同じサーバー・日・区分で 1 件以上の場合のみ公開します。平均は総数を日報数で割り、日別表は 100 件当たりで表示します。種類別には公開条件を満たす日の全日報だけを分母にするため、別の区分とは合算できません。観測時間や捕獲の偏り、確定枠の影響があり、公式確率ではありません。"));
        return text+SharingNote(f)+"</section>";
    }
    string out = R"html(<section id=about class="panel about"><h2>怎么看这些数字</h2>
<h3>哪一天算昨天？</h3><p>按游戏服区的 04:00 切日。例如 26 日包含 26 日 04:00 到 27 日 04:00 前。每份日报只含一个档案一个游戏日的汇总。当天上传后仍可继续统计。换日后公开最新稿，之后补传的修订会替换同一份日报。重新开启或恢复联网会补交本机保留的未上传日报，因此历史数字可能增加。相同日报重试不重复计。7 天和 30 天按连续日期累计，同一玩家可以贡献多天。</p>
<h3>发现、抓到、击败、新增怎么算？</h3><p>例如首轮发现 7 只特殊奇波，后来新增 2 只，发现总数就是 9 只。抓到的奇波可能已经算在发现里。击败总数包含大地图中实际看到被击败的普通和特殊奇波，不限击败者。抓到、放生、走远或标记消失都不算击败。四项不能相加。每张地图单独首扫，日报 1.8.4 起完整扫描两轮，此后首次发现的特殊奇波计入新增。挂机也算，不要求先击败。旧版没记录完整扫描过程，不能还原的记录保留在发现总数里。</p>
<p>新增按入仓单独计数，建立基线前已有的奇波不算。放生和消耗不回减。新版捕捉只统计有成功回执的记录，历史版本可能包含推定记录，可以在查看记录明细分别看。遇见、捕捉和击败没有逐只配对，不能换算成捕捉成功率。</p>
<h3>孵蛋分哪几组？</h3><p>只有孵化回执和原蛋能对上，才参与各蛋种的统计。原蛋没有认出的、缺回执只能推定的分别查看。原蛋词缀表示孵化前的条件，和孵出来的闪光彩色因子分开。未读到词缀不算无词缀。游戏写明的物种保底不代表保底闪光。</p>
<h3>比例的分母是什么？</h3><p>野外类型占比只在五类特殊奇波里计算。击败总数按普通和特殊分列。无变种捕捉单独看资质、皇冠和六维。孵蛋的分母包含本组选中的普通和特殊，每只只归入一类。闪光、异色闪光、星彩闪光相加是带闪光总数。彩色词条比例分别按带彩色因子、读到因子的只数计算，未读不当作没有。</p>
<p>总只数除以公开日报份数就是平均每份的只数。逐日表换算成每百份。居中的日报按从少到多排列，偶数份取中间靠前的一份。0 只仅表示该日报没有匹配记录。单日同组1 份起展示。物种只按达到门槛的日期计算，分母是这些日期的全部日报。不同组的日期可能不同，不要直接比较跨期覆盖率或相加小计。</p>
<h3>能推断全服概率吗？</h3><p>这里能比较不同天、物种、蛋种和特殊类型的观测分布。未同步或来不及读取的刷新可能遗漏，多位玩家也可能看见同一只。游玩时长、捕捉选择、蛋的词缀和保底进度都会影响结果。样本再多也不能直接当作全服概率。</p>
)html" + SharingNote(f) + "</section>";
    return out;
}

} // namespace

namespace {

string Center(const Filter& f) {
    const Words say{f};
    string banners,titles,items,indicators;
    int index=0;
    auto add=[&](const string& url, const string& title, const string& tag, const string& image, int source, string lang) {
        ++index;
        auto n=to_string(index);
        const auto attrs=" href=\""+url+"\" lang=\""+lang+"\"";
        const auto style=" style=\"--picture-color:"+Palette(source)+"\"";
        auto img=[&](const string& css) {
            if (image.empty()) return Icon(Glyph::BookOpen);
            return "<img class=\""+css+"\" loading=lazy decoding=async alt=\"\" src=\""+Escape(image)+"\">";
        };
        banners+="<a class=\"home-center-banner-item has-banner-cover story-"+n+"\""+attrs+style+" tabindex=-1 aria-hidden=true>"
            "<div class=home-center-cover>"+img("home-center-cover-img nolazyload")+"</div><div class=home-center-mask></div></a>";
        titles+="<div class=\"home-center-title story-"+n+"\"><a class=home-center-title-link"+attrs+">"+Escape(title)+
            "</a><div class=home-center-title-tag>"+Icon(Glyph::Sparkles)+"<span>"+tag+"</span></div></div>";
        items+="<div class=\"home-center-item story-"+n+"\""+style+"><div class=home-center-item-icon>"+
            img("nolazyload")+"</div><div class=home-center-item-title><a"+attrs+" title=\""+Escape(title)+"\">"+
            Escape(title)+"</a></div></div>";
        indicators+="<input class=sr type=radio name=highlight id=select-"+n+" aria-label=\""+Escape(title)+
            "\"><label for=select-"+n+" class=home-center-indicator></label>";
    };
    if (f.directory) {
        if (f.region=="global") {
            for (int channel : {1,2}) {
                const auto& clips=f.directory->films[channel];
                if (clips.empty()) continue;
                const auto& clip=clips.front();
                add(NewsUrl(f)+"#film-"+clip.id,clip.title,
                    channel==1 ? say("台服影像","台服影片","台湾の動画") : say("韩服影像","韓服影片","韓国の動画"),
                    "https://i.ytimg.com/vi/"+clip.id+"/mqdefault.jpg",0,channel==1 ? "zh-TW" : "ko");
            }
        } else {
            const bool jp=f.region=="jp";
            for (const auto& item : jp ? f.directory->jpNews : f.directory->cnNews) {
                auto photo=Cover(item,jp);
                if (photo.empty() || !VisiblePost(item)) continue;
                add(NewsUrl(f)+"#"+PostKey(item,jp),item.title,NewsCategory(say,item.kind),photo,0,jp ? "ja" : "zh-CN");
                break;
            }
        }
    }
    for (int source : {3,-5,12,13,9}) {
        if (index==5) break;
        add(Url(TopicFilter(f,source)),Headline(say,source),TopicTitle(say,source),
            f.directory ? Illustration(source) : "",source,f.language);
    }
    return "<div id=home_top><section class=home-center id=home_center aria-label=\""+
        say("推荐阅读","推薦閱讀","おすすめ")+"\">"
        "<div class=home-center-content><div class=home-center-left><div class=home-center-banner>"+banners+
        "</div>"+titles+"<div class=home-center-indicators>"+indicators+
        "<input class=sr type=radio name=highlight id=auto-focus checked aria-label=\""+say("自动轮播","自動輪播","自動送り")+
        "\"><label for=auto-focus>"+Icon(Glyph::Play)+"</label></div></div>"
        "<div class=home-center-right><div class=home-center-list>"+items+"</div></div></div></section></div>";
}

string FrontFilters(const Filter& f) {
    const Words say{f};
    auto choice=[](const string& url, const string& label, bool selected) {
        return "<div class=\"category-bar-item"+(selected ? " select"s : ""s)+"\"><a href=\""+url+"\""+
            (selected ? " aria-current=true" : "")+"><span>"+label+"</span></a></div>";
    };
    string out="<nav class=\"home-category-bar category-in-bar\" aria-label=\""+
        say("服区与日期","服區與日期","サーバーと期間")+"\">"
        "<div id=category-bar><div class=\"category-bar-items home\" id=category-bar-items>";
    for (auto code : {"jp","cn","global"}) {
        auto next=f;
        next.region=code;
        out+=choice(EditionUrl(next,f.page)+"#view",Realm(next),f.region==code);
    }
    out+="<span class=split></span>";
    for (int period : {1,7,30}) {
        auto next=f;
        next.period=period;
        out+=choice(EditionUrl(next,f.page)+"#view",period==1 ? say("昨天","昨天","前日") :
            period==7 ? say("近 7 天","近 7 天","7 日間") : say("近 30 天","近 30 天","30 日間"),f.period==period);
    }
    return out+"</div><div class=category-bar-more-group><a class=category-bar-more href=\""+NewsUrl(f)+"#view\">"+
        BulletinTitle(say)+Icon(Glyph::ChevronDown)+"</a></div></div></nav>";
}

struct TopicTotals {
    Number events{}, reports{}, highRarity{};
    std::array<Number,6> kinds{};
    std::array<const PublicDay*,30> daily{};
    int days{};

    void Add(const PublicDay& d) {
        daily[d.age] = &d;
        ++days;
        reports += d.reports;
        events += d.events;
        highRarity += d.highRarity;
        for (std::size_t k=0; k<kinds.size(); ++k) kinds[k] += d.kinds[k];
    }
};

string TopicUnits(const Words& say, int source) {
    if (source==12) return say("抽","抽","回");
    if (source==13) return say("次","次","回");
    return say("只","隻","匹");
}

string FrontCard(const Filter& f, int source, const TopicTotals& data) {
    const Words say{f};
    const auto topic=TopicFilter(f,source);
    const auto name=source==3 ? say("野外发现","野外發現","フィールドで発見") :
        source==-5 ? say("已配对孵化","已配對孵化","卵判明の孵化") :
        source==12 ? say("抽卡总数","抽卡總數","ガチャ回数") :
        source==9 ? say("新增","新增","新発見") : say("记忆拆封","記憶拆封","記憶の開封");
    const auto url=Url(topic);
    auto title=Headline(say,source);
    string text;
    if (data.days) {
        if (source==12 || source==13) text="5★ "+Ratio(data.highRarity,data.events);
        else {
            const auto shiny=data.kinds[2]+data.kinds[3]+data.kinds[5];
            text=say("含闪光","含閃光","閃光あり")+" "+Ratio(shiny,data.events);
        }
    } else {
        text=say("暂无公开样本","暫無公開樣本","公開データなし");
    }
    // Use one marker per published day. A missing day leaves its place
    // vacant, so a short series cannot be mistaken for a continuous week.
    string trace;
    if (data.days && f.period>1) {
        Number peak{};
        for (const auto* d:data.daily) if (d) peak=std::max(peak,d->events);
        const auto unit=TopicUnits(say,source);
        trace="<div class=post-trace style=\"--c:"+Palette(source)+"\"><small>"+
            say("逐日","逐日","日別")+"</small><div>";
        for (int i=f.period-1;i>=0;--i) {
            const auto* d=data.daily[i];
            if (!d) { trace+="<span></span>"; continue; }
            auto next=topic;
            next.day=Day(EndDay(f)-std::chrono::days{i});
            next.period=1;
            auto titleDay=next.day+" · "+Format(d->events)+" "+unit;
            trace+="<a data-date=\""+next.day.substr(8)+"\" aria-label=\""+titleDay+"\" title=\""+titleDay+"\" href=\""+Url(next,"view")+
                "\" style=\"--v:"+web::figures::Coord(peak ? Percent(d->events,peak) : 0.)+
                "%;--turn:"+to_string(f.period-1-i)+"\"></a>";
        }
        trace+="</div><small>"+say("峰值","峰值","最多")+"<br>"+Format(peak)+unit+"</small></div>";
    }
    auto date=Day(EndDay(f));
    string out="<div class=\"recent-post-item report-"+string(TopicPath(source)+1)+"\">"
        "<div class=post_cover><a href=\""+url+"\" aria-label=\""+title+"\">";
    if (f.directory) out+="<img class=post_bg alt=\"\" loading=lazy decoding=async src=\""+string(Illustration(source))+"\">";
    else out+=Icon(Glyph::BookOpen);
    out+="</a></div><div class=recent-post-info><div class=recent-post-info-top><div class=recent-post-info-top-tips>"
        "<span class=original>"+TopicTitle(say,source)+"</span><span class=original>"+Realm(f)+"</span>";
    if (data.days) out+="<span class=original>"+say("公开 ","公開 ","公開 ")+to_string(data.days)+" / "+
        to_string(f.period)+say(" 天"," 天"," 日")+"</span>";
    return out+"</div><a class=article-title href=\""+url+"\">"+title+"</a></div>"+trace+"<div class=article-meta-wrap>"
        "<span class=\"article-meta tags\"><a class=article-meta__tags href=\""+url+
        "\"><span class=tags-punctuation>#</span>"+name+" <span class=\"figure\">"+
        (data.days ? Format(data.events) : "—")+"<small>"+(data.days ? TopicUnits(say,source) : ""s)+
        "</small></span></a><a class=article-meta__tags href=\""+url+
        "\"><span class=tags-punctuation>#</span>"+text+"</a></span><span class=post-meta-date>"
        "<time datetime="+date+">"+date+"</time></span></div></div></div>";
}

string Pages(const Filter& f) {
    const Words say{f};
    const bool second=f.page==2;
    const auto left=EditionUrl(f,1)+"#view",right=EditionUrl(f,2)+"#view";
    auto step=[](const string& link,const string& name) {
        return "<a class=page-number href=\""+link+"\">"+name+"</a>";
    };
    string out="<nav id=pagination aria-label=\""+say("翻页","翻頁","ページ送り")+"\"><div class=pagination>";
    if (second) out+=step(left,"← "+say("专题","專題","テーマ"))+step(left,"1");
    out+="<span class=\"page-number current\" aria-current=page>"+to_string(second ? 2 : 1)+"</span>";
    if (!second) out+=step(right,"2")+step(right,say("观测日历","觀測日曆","カレンダー")+" →");
    return out+"</div></nav>";
}

string LeadStory(const Filter& f, std::map<int, TopicTotals>& groups) {
    const auto& seen=groups.at(3);
    const Words say{f};
    auto wild = TopicFilter(f,3);
    const bool ranked = seen.events>0;
    string out = "<article class=lead-story id=wild-note>";
    if (f.directory) {
        out+="<a class=field-photo href=\""+Url(wild,"view")+"\"><img decoding=async alt=\""+
             Realm(f)+" · "+Range(f)+"\" src=\""+Illustration(3)+"\"><span>"+
             Icon(Glyph::CalendarDays)+Range(f)+"</span></a>";
    }
    out += "<div class=lead-copy><span class=overline>"+
        say("野外观察","野外觀察","野外の観測")+"　/　"+Realm(f)+"</span><h2>";
    if (ranked) {
        const auto last = seen.kinds.end();
        const auto best = std::max_element(seen.kinds.begin()+1,last);
        string leaders;
        for (int k=1; k<6; ++k) if (seen.kinds[k]==*best) {
            if (!leaders.empty()) leaders += " · ";
            leaders += say.Kind(k);
        }
        out += say("遇见最多的特殊类型","遇見最多的特殊類型","最も多く遭遇したタイプ")+
            "</h2><p class=lead-type>"+leaders+" <b>"+Ratio(*best,seen.events)+"</b></p><ul class=key-list>";
        for (int k=1; k<6; ++k) {
            out += "<li style=\"--color:"+string(colors[k])+"\">"+say.Kind(k)+" <b>"+
                Format(seen.kinds[k])+"</b></li>";
        }
        out += "</ul>";
    } else {
        out += say("首扫后又发现了多少特殊奇波？","新出現的特殊奇波，都是新增嗎？",
            "後から見つけたキボは新発見？")+"</h2><p>"+
            say("每张地图单独首扫。看清理了多少只、之后又发现多少特殊奇波，按日期对比。",
                "分批載入、換圖後補掃都可能讓你晚些才看見一隻奇波。先分開看首批、批次不明和新增，再比較清理前後的變化。",
                "読み込みの遅れやマップの移動で、発見が遅れることがあります。初回・出現回不明と新発見を分けて、討伐前後の違いを見てみましょう。")+"</p>";
    }
    out += "<a class=read-more href=\""+(ranked ? Url(wild,"types") : Url(TopicFilter(f,9),"field"))+"\">"+
        (ranked ? say("查看分布","查看分佈","内訳を見る") : say("查看新增对照","查看新增對照","新発見を比較"))+
        "　→</a></div><div class=lead-aside>";
    for (int source : {8,11,9,-2}) {
        const auto& group=groups[source];
        auto next = TopicFilter(f,source);
        out += "<a href=\""+Url(next,source==9 ? "field" : "view")+"\"><span>"+SourceName(next)+
            "</span><b>"+(group.days ? Format(group.events) : "—")+"</b></a>";
    }
    return out+"</div></article>";
}

string Archive(const Filter& f, const std::map<int, TopicTotals>& groups,const string& rewardDate) {
    const Words say{f};
    const int sources[]{3,-5,12,13};
    string out = "<section class=archive id=archive><h2>"+
        say("观测日历","觀測日曆","観測カレンダー")+"</h2><p>"+
        say("野外和孵化 04:00 换日，抽卡和拆封 00:00 换日。点数字查看当天详情。横线表示没有可公开的数据，0 表示已经公开但没有记录到。",
            "野外及孵化 04:00 換日，抽卡及拆封 00:00 換日。點數字查看當天詳情。橫線表示沒有可公開的資料，0 表示已經公開但沒有記錄到。",
            "野外・孵化は 04:00、ガチャ・開封は 00:00 更新。数値からその日の詳細へ。横線は公開データなし、0 は公開された日報で該当なしを表します。")+
        "</p><div class=calendar><table><thead><tr><th scope=col>"+say("日期","日期","日付")+"</th>";
    const std::array<string,4> columns{say("发现特殊","遇見特殊","特殊遭遇"),say("配对孵化","配對孵化","卵判明"),
                                       say("抽卡","抽卡","ガチャ"),say("拆封","拆封","開封")};
    for (const auto& label : columns) out += "<th scope=col>"+label+"</th>";
    out += "</tr></thead><tbody>";
    const auto end=EndDay(f);
    const auto civil=ParseDate(rewardDate);
    const auto first=std::min(end,civil)-std::chrono::days{f.period-1};
    std::array<Number,4> peaks{};
    for (int k=0; k<4; ++k) {
        const auto& group = groups.at(sources[k]);
        for (auto day : group.daily) if (day) peaks[k] = std::max(peaks[k],day->events);
    }
    for (auto date=std::max(end,civil);date>=first;date-=std::chrono::days{1}) {
        const auto day=Day(date);
        out += "<tr><th scope=row><time datetime="+day+">"+day.substr(5)+"</time></th>";
        for (int k=0; k<4; ++k) {
            const auto age=((k>=2 ? civil : end)-date).count();
            out += "<td data-head=\"" + columns[k] + "\">";
            if (age<0 || age>=f.period) {
                out+=(age<0 ? say("未结算","未結算","集計中") : say("期外","期外","期間外"))+"</td>";
                continue;
            }
            auto row=groups.at(sources[k]).daily[age];
            if (!row) {
                out += "—</td>";
                continue;
            }
            auto next = TopicFilter(f,sources[k]);
            next.period=1;
            next.day=day;
            out += "<a href=\""+Url(next,"view")+"\" style=\"--amount:"+
                   Width(row->events,peaks[k])+"\" title=\""+(row->reportsLowerBound ? "≥ "s : ""s)+Format(row->reports)+
                   say(" 份日报"," 份日報"," 件の日報")+"\">"+Format(row->events)+"</a></td>";
        }
        out += "</tr>";
    }
    return out+"</tbody></table></div></section>";
}

string JournalAside(const Filter& f) {
    using namespace std::chrono;
    const Words say{f};
    const auto last=EndDay(f);
    const auto stamp=Day(last);
    const auto first=year_month_day{last}.year()/year_month_day{last}.month()/1;
    const auto start=sys_days{first};
    const auto length=static_cast<unsigned>((first.year()/first.month()/std::chrono::last).day());
    const int weekdayOffset=static_cast<int>(weekday{start}.iso_encoding())-1;
    auto calendar=EditionUrl(f,2)+"#archive";
    string out="<aside id=aside-content class=aside-content>"+ProfileCard(f)+
        "<div id=card-widget-calendar class=card-widget><div class=item-content>"
        "<a id=calendar-area-left href=\""+calendar+"\"><span id=calendar-week>"+stamp.substr(0,7)+
        "</span><b id=calendar-date>"+stamp.substr(8)+"</b><span>"+say("观测日历","觀測日曆","カレンダー")+
        "</span></a><div id=calendar-area-right><div id=calendar-main>";
    for (unsigned i=0;i<length;++i) {
        auto day=start+days{i};
        const auto style=i==0 ? " style=\"grid-column:"+to_string(weekdayOffset+1)+"\"" : ""s;
        if (day>last) out+="<span"+style+">"+to_string(i+1)+"</span>";
        else {
            auto next=TopicFilter(f,3);
            next.day=Day(day); next.period=1;
            out+="<a"+style+(day==last ? " class=today"s : ""s)+" href=\""+Url(next,"view")+
                 "\" title=\""+next.day+" · "+TopicTitle(say,3)+"\">"+to_string(i+1)+"</a>";
        }
    }
    out+="</div></div></div></div><div class=sticky_layout><div class=\"card-widget card-tags card-archives card-webinfo card-allinfo\">"
        "<div class=card-tag-cloud>";
    auto tag=[&](int source, string_view fragment, string text) {
        return "<a href=\""+Url(TopicFilter(f,source),fragment)+"\">"+text+"</a>";
    };
    out+=tag(9,"field",say("清理与新增","清理與新增","討伐と新発見"))+
        tag(3,"clock",say("出现时段","出現時段","出現時間帯"))+
        tag(-2,"rainbow",say("彩色词条","彩色詞條","虹色因子"))+
        tag(-4,"grades",say("普通奇波资质","普通資質","通常の資質"))+
        tag(-5,"eggs",say("奇波蛋图鉴","奇波蛋圖鑑","卵の図鑑"))+
        tag(-5,"types",say("孵化分布","孵化分佈","孵化の内訳"))+
        tag(12,"banners",say("卡池对比","卡池對比","ガチャ別"))+
        tag(13,"banners",say("记忆种类","記憶種類","記憶の種類"));
    return out+"</div><hr><div class=webinfo><div class=webinfo-item><span>"+Realm(f)+"</span><span>"+
        Range(f)+"</span></div><a class=webinfo-item href=\""+calendar+"\">"+
        say("查看各栏目换日时间","查看各欄目換日時間","項目別の集計時刻")+Icon(Glyph::CalendarDays)+
        "</a></div></div></div></aside>";
}

} // namespace

#include "atlas_page.inc"

std::string RenderNotices(const Filter& filter,const NoticeStats& data) {
    Filter f=filter;
    f.day=data.through;
    f.notices=true;
    const Words say{f};
    const auto unit=say(" 份"," 份"," 件");
    string out=Masthead(f,false)+"<div class=control-sheet><details class=contents-mobile><summary>"+
        Icon(Glyph::BookOpen)+say("本页目录","本頁目錄","目次")+"</summary>"+
        Contents(f,false,data.reports>0)+"</details><section id=view class=front-filters><div class=\"segment realms\">";
    const auto option=[&](const Filter& next,const string& label,bool active) {
        return "<a href=\""+NoticesUrl(next)+"#view\""+(active ? " aria-current=true"s : ""s)+">"+label+"</a>";
    };
    for (const char* region:{"jp","cn","global"}) {
        auto next=f;
        next.region=region;
        out+=option(next,Realm(next),next.region==f.region);
    }
    out+="</div><div class=segment>";
    for (int days:{1,7,30}) {
        auto next=f;
        next.period=days;
        out+=option(next,days==1 ? say("今天","今天","今日") :
            days==7 ? say("近 7 天","近 7 天","7 日間") : say("近 30 天","近 30 天","30 日間"),days==f.period);
    }
    out+="</div></section></div>";
    const auto& w=data.window;
    if (w.total) {
        const auto label=w.level==4 ? say("高度关注","高度關注","重要") :
            w.level==3 ? say("长期限制提醒","長期限制提醒","長期の利用停止") :
            w.level==2 ? say("请留意","請留意","ご注意ください") :
                         say("收到新报告","收到新報告","新着報告");
        const auto detail=[&](const string& title, int count) {
            return title+" "+Format(count)+" / "+Format(w.total)+" · "+Ratio(count,w.total);
        };
        out+="<section class=\"notice-lead"+string(w.level>=3 ? " concentrated" : "")+"\"><div><small>"+
            Realm(f)+say(" · 最近 30 分钟"," · 最近 30 分鐘"," · 直近 30 分")+"</small><h2>"+
            label+" · "+Format(w.total)+unit+"</h2><p>"+
            detail(say("明确至少一个月","明確至少一個月","1か月以上が明確"),w.month)+"<br>"+
            detail(say("其中至少一年","其中至少一年","うち1年以上"),w.year)+"<br>"+
            detail(say("其中十年以上或永久","其中十年以上或永久","うち10年以上または無期限"),w.decade)+
            (w.unclear ? "<br>"+detail(say("时长难以判断","時長難以判斷","期間不明"),w.unclear) : "")+"</p><p>"+
            say("按收到时间统计，长时限包含更长的档位。占比以同服新报告为分母，不能据此推算全服封禁率。请以官方通知为准。",
                "按收到時間統計，長時限包含更長的級別。分母是同服新報告，無法推算全服停權率。請以官方通知為準。",
                "受信時刻で集計。長い期間を含む累計です。割合の分母は同サーバーの新着報告です。公式のお知らせをご確認ください。")+
            "</p></div></section>";
    }
    const auto stamp=Realm(f)+" · "+Range(f);
    out+="<section class=\"notice-lead"+string(data.advisoryUntil ? " concentrated" : "")+"\"><div><small>"+
        Icon(Glyph::Radio)+stamp+"</small><h2>"+(data.reports ?
            say("已公开 ","已公開 ","公開済み ")+Format(data.reports)+unit :
            say("暂无可公开的报告","暫無可公開的報告","公開できる報告がありません"))+"</h2><p>"+
        (data.advisoryUntil ? say("社区短时收到多份报告。账号状态请以游戏内官方通知为准。",
            "社群短時間收到多份報告。帳號狀態請以遊戲內官方通知為準。",
            "短時間に複数の報告が届きました。アカウントの状態はゲーム内の公式通知をご確認ください。") :
        data.reports ? say("按收到通知的自然日统计。一次处罚重登多次仍算一份。","按收到通知的自然日統計。一次處罰重新登入多次仍算一份。",
            "通知を受けた日付で集計。同じ処分の再表示は一度だけ数えます。") :
        say("同服同日有 1 份就展示。没有报告不代表没有封禁。","同服同日有 1 份就展示。沒有報告不代表沒有封禁。",
            "同じサーバーで 1 日 1 件から公開。非公開は 0 件を意味しません。"))+"</p></div></section>";
    if (data.reports) {
        const auto cell=[&](Number n) { return n<0 ? "—"s : Format(n); };
        const auto portion=[&](Number n) { return n<0 ? "—"s : Ratio(n,data.reports); };
        // Two independent marginals. Avoid connecting dots as though a
        // notification could be paired with one specific starting time.
        const auto plot=[](Number n,Number base,Number second=-1) {
            if (n<0 || !base) return "<td class=positions></td>"s;
            string dots="<td class=positions aria-hidden=true><div><i style=\"--x:"+Width(n,base)+"\"></i>";
            if (second>=0) dots+="<i style=\"--x:"+Width(second,base)+"\"></i>";
            return dots+"</div></td>";
        };
        const auto scale="<th class=positions aria-hidden=true><div>0<span>100%</span></div></th>"s;
        const auto title=say("通知时段","通知時段","通知の時間帯");
        const auto start=say("官方起始时段","官方起始時段","公式の開始時間帯");
        const auto arrival=say("收到通知","收到通知","受信");
        const auto unknown=say("未说明","未說明","記載なし");
        out+="<section class=panel id=timing>"+PanelTitle(title,say("服务器时间","伺服器時間","サーバー時刻"));
        if (data.days.size()>1) {
            FlowFigure flow;
            Number peak=0;
            for (const auto& d:data.days) peak=std::max(peak,d.second);
            for (int i=f.period-1;i>=0;--i) {
                auto day=Day(EndDay(f)-std::chrono::days{i});
                const auto it=std::find_if(data.days.begin(),data.days.end(),[&](const auto& d){return d.first==day;});
                const auto n=it==data.days.end() ? 0 : it->second;
                flow.Add(i==f.period-1 || (f.period==7 ? i%2==0 : i<28 && i%7==0) ? day.substr(5) : ""s,
                    n,peak,n ? day+" · "+Format(n)+unit : ""s);
            }
            out+="<div class=\"hour-plot notice-days\"><div class=hour-key><strong>"+
                say("各日公开报告","各日公開報告","日別の公開件数")+"</strong><span>"+Format(peak)+
                say(" 份为单日最高"," 份為單日最高"," 件が最多")+"</span></div>"+flow.Print()+
                "<details><summary>"+say("逐日明细","逐日明細","日別の明細")+"</summary>";
            for (const auto& [day,n]:data.days) out+="<p>"+day+" · "+Format(n)+unit+"</p>";
            out+="</details></div>";
        }
        out+="<table class=notice-grid><thead><tr><th scope=col>"+title+"</th>"+scale+"<th scope=col>"+arrival+
            "</th><th scope=col>"+start+"</th></tr></thead><tbody>";
        for (int i=0;i<8;++i) {
            const int h=3*i;
            out+="<tr><th scope=row>"+ClockHour(h%24)+" – "+ClockHour((h+3)%24)+"</th>"+plot(data.times[i],data.reports,data.starts[i+1])+"<td>"+
                cell(data.times[i])+"</td><td>"+cell(data.starts[i+1])+"</td></tr>";
        }
        out+="<tr><th scope=row>"+unknown+"</th>"+plot(-1,0)+"<td>—</td><td>"+cell(data.starts[0])+"</td></tr></tbody></table></section>";
        const auto groups=[&](const string& name,const auto& counts,const std::vector<string>& labels) {
            string table="<table class=notice-grid><thead><tr><th scope=col>"+name+"</th>"+scale+"<th scope=col>"+
                say("报告数","報告數","件数")+"</th><th scope=col>"+say("占比","佔比","割合")+"</th></tr></thead><tbody>";
            for (std::size_t i=0;i<counts.size();++i) {
                if (!counts[i]) continue;
                table+="<tr><th scope=row>"+labels[i]+"</th>"+plot(counts[i],data.reports)+"<td>"+cell(counts[i])+"</td><td>"+portion(counts[i])+"</td></tr>";
            }
            return table+"</tbody></table>";
        };
        out+="<section class=panel id=duration>"+PanelTitle(say("期限与理由","期限與理由","期間と理由"),
            say("仅按通知明示内容归类","僅按通知明示內容歸類","通知に明記された情報のみ"));
        const auto minute=say(" 分钟"," 分鐘"," 分"),hour=say(" 小时"," 小時"," 時間"),day=say(" 天"," 天"," 日"),year=say(" 年"," 年"," 年");
        out+=groups(say("完整期限","完整期限","処分期間"),data.terms,{unknown,"≤ 5"+minute,"5"+minute+" – 1"+hour,
            "1 – 24"+hour,"1 – 3"+day,"3 – 7"+day,"7 – 31"+day,"31 – 366"+day,"366"+day+" – < 10"+year,
            "10 – < 20"+year,"≥ 20"+year,say("永久","永久","無期限")});
        out+=groups(say("理由类别","理由類別","理由"),data.reasons,{unknown,say("游戏规则","遊戲規則","ゲーム規約"),
            say("交易与支付","交易與支付","取引・決済"),say("交流与言论","交流與言論","コミュニケーション"),
            say("账号安全","帳號安全","アカウント保護"),say("其他","其他","その他")});
        if (std::any_of(data.estimates.begin(),data.estimates.end(),[](auto n){return n>0;})) {
            out+="<p>"+say("下列推算属于期限未知的报告，不重复计数。按剩余时间能覆盖的最短候选期限估算，占比以全部报告为分母。实际期限可能更长，不参与提醒分级。",
                "以下推算屬於期限未知的報告，不重複計數。依剩餘時間可涵蓋的最短候選期限估算，佔比以全部報告為分母。實際期限可能更長，不參與提醒分級。",
                "期間不明の内訳です。残り時間を満たす最短の候補を示し、割合は全報告が分母です。実際はより長い場合があり、通知レベルには使いません。")+"</p>";
            out+=groups(say("推算 · 非官方","推算 · 非官方","推定・非公式"),data.estimates,
                {"1"+day,"3"+day,"7"+day,"30"+day,"365"+day});
        }
        out+=groups(say("首次确认","首次確認","初回確認"),data.contexts,{unknown,
            say("游戏中","遊戲中","プレイ中"),say("登录时","登入時","ログイン時")})+"</section>";
        out+="<section class=panel id=features>"+PanelTitle(say("功能记录","功能記錄","機能の記録"),
            say("本服自然日 · 首次确认时","本服自然日 · 首次確認時","同日の初回確認時点"));
        if (data.participation>=minReports) {
            out+="<p>"+Format(data.participation)+unit+say("附带功能分类汇总。同一份可包含多类。",
                "附帶功能分類彙總。同一份可包含多類。","に機能別の集計が含まれます。複数選択あり。")+"</p>";
            const std::array labels{say("日报","日報","日報"),say("地图","地圖","マップ"),say("奇波","奇波","キボ"),
                say("孵化","孵化","孵化"),say("抽卡与拆封","抽卡與拆封","ガチャ・開封"),
                say("家园","家園","ホーム"),say("战斗","戰鬥","戦闘"),say("外观","外觀","外見")};
            out+="<table class=notice-grid><thead><tr><th scope=col>"+say("功能分类","功能分類","機能")+
                "</th>"+scale+"<th scope=col>"+say("曾启用","曾啟用","有効")+"</th><th scope=col>"+
                say("有使用记录","有使用記錄","操作あり")+"</th></tr></thead><tbody>";
            for (std::size_t i=0;i<labels.size();++i)
                out+="<tr><th scope=row>"+labels[i]+"</th>"+plot(data.enabled[i],data.participation,data.used[i])+"<td>"+cell(data.enabled[i])+"</td><td>"+cell(data.used[i])+"</td></tr>";
            out+="</tbody></table>";
        } else out+="<p>"+say("可公开的功能记录不足。","可公開的功能記錄不足。","公開できる機能記録が不足しています。")+"</p>";
        if (data.named>=minReports && !data.features.empty()) {
            const int language=f.language=="ja-JP" ? 2 : f.language=="zh-TW" ? 1 : 0;
            out+="<h3>"+say("按插件和功能","依外掛與功能","プラグインと機能")+"</h3><p>"+Format(data.named)+unit+
                say("另行分享了功能汇总。加载、启用、使用分别计数。同一份在每项最多计一次。",
                    "另行分享了功能彙總。載入、啟用、使用分別計數。同一份在每項最多計一次。",
                    "が機能集計を共有。読み込み、有効化、使用は各報告につき項目ごとに1回まで。")+"</p>";
            for (const auto& module:catalog::activities) {
                if (module.code%32) continue;
                auto pos=data.features.lower_bound(module.code);
                if (pos==data.features.end() || pos->first>=module.code+32) continue;
                const bool loaded=pos->first==module.code;
                const auto n=loaded ? pos->second[0] : 0;
                const auto used=loaded ? pos->second[1] : 0;
                out+="<details class=notice-usage><summary>"+Escape(module.text[language])+
                    " · "+say("加载 ","載入 ","読込 ")+Format(n)+" · "+say("使用 ","使用 ","使用 ")+Format(used)+"</summary>";
                if (loaded) ++pos;
                if (pos!=data.features.end() && pos->first<module.code+32) {
                    out+="<table class=notice-grid><thead><tr><th scope=col>"+say("功能","功能","機能")+
                        "</th>"+scale+"<th scope=col>"+say("启用","啟用","有効")+"</th><th scope=col>"+
                        say("使用","使用","使用")+"</th></tr></thead><tbody>";
                    for (;pos!=data.features.end() && pos->first<module.code+32;++pos) {
                        const auto* label=catalog::FindActivity(pos->first);
                        if (!label) continue;
                        const auto& [on,hits]=pos->second;
                        out+="<tr><th scope=row>"+Escape(label->text[language])+"</th>"+
                            plot(on,data.named,hits)+"<td>"+cell(on)+"</td><td>"+cell(hits)+"</td></tr>";
                    }
                    out+="</tbody></table>";
                } else out+="<p>"+say("没有功能使用记录。","沒有功能使用記錄。","機能の使用記録はありません。")+"</p>";
                out+="</details>";
            }
        }
        out+="<p>"+say("只统计已提供的记录。没有未受处罚的对照组，不能据此判断封禁原因或风险。",
            "只統計已提供的記錄。沒有未受處罰的對照組，不能據此判斷封禁原因或風險。",
            "提供された記録のみの集計です。比較対象がないため、処分の原因やリスクは判断できません。")+"</p></section>";
    }
    out+="<section class=\"panel about\" id=about><h2>"+say("统计说明","統計說明","集計方法")+"</h2><p>"+
        say("这里统计玩家授权分享的账号封禁通知，非官方名单。份数不等于人数。日界为本服 00:00，含今天。1 份起展示，少量记录不代表趋势。推算时长与明示期限分列。",
            "這裡統計玩家授權分享的帳號封禁通知，非官方名單。份數不等於人數。日界為本服 00:00，含今天。1 份起展示，少量記錄不代表趨勢。推算時長與明示期限分列。",
            "同意のあるコミュニティ報告で、公式の一覧ではありません。件数は人数と異なります。毎日 00:00 更新、当日を含みます。1 件から公開します。少数の例は傾向を示しません。推定期間は別に表示します。")+
        "</p><p>"+say("同服首份新报告及等级上升时提示，按最近 30 分钟统计。补传、相同回执和重复登录不触发。可在蓝源日报中分别关闭分享与提醒。",
            "同服首份新報告及等級上升時提示，統計最近 30 分鐘。補傳、相同回執及重複登入不觸發。可在藍源日報中分別關閉分享與提醒。",
            "同じサーバーの直近 30 分の初回報告とレベル上昇時に通知します。遅延分や重複、再ログインは対象外です。共有と通知は個別に停止できます。")+"</p></section>";
    return out+ArticleEnd(f,false,data.reports>0);
}

std::string RenderNews(const Filter& f) {
    const Words say{f};
    string out=Masthead(f,false,true)+"<div class=control-sheet><details class=contents-mobile><summary>"+
        Icon(Glyph::BookOpen)+say("本页目录","本頁目錄","目次")+"</summary>"+Contents(f,true,false)+
        "</details><section id=view class=front-filters><div class=\"segment realms\">";
    for (const char* code : {"jp","cn","global"}) {
        auto next=f;
        next.region=code;
        out+="<a href=\""+NewsUrl(next)+"#view\""+(next.region==f.region ? " aria-current=true"s : ""s)+
            ">"+Realm(next)+"</a>";
    }
    out+="</div><p>"+say("日期为发布日，活动时间以游戏内说明为准。",
        "日期為發布日，活動時間依遊戲內說明為準。",
        "日付は掲載日です。開催期間はゲーム内の表示をご確認ください。")+"</p></section>";
    out+="</div>"+Press(f)+Cinema(f,true)+Resources(f);
    return out+ArticleEnd(f,true);
}

std::string RenderFront(Filter f, const FrontPage& data) {
    f.day = data.through;
    const auto& rewardDate=data.rewardsThrough.empty() ? data.through : data.rewardsThrough;
    const Words say{f};
    std::map<int, TopicTotals> groups;
    for (const auto& day : data.days) {
        if (day.age>=0 && day.age<f.period) groups[day.source].Add(day);
    }
    auto out=Masthead(f,true)+"<div id=view>";
    if (f.page!=2) out+=Center(f);
    out+="</div><main class=\"layout layout--home\" id=content-inner>"+FrontFilters(f)+
        "<div class=home-layout-row><div id=home><div class=recent-posts id=recent-posts>";
    if (f.page==2) {
        for (int source : {3,-5,12,13}) groups.try_emplace(source);
        out+="<div class=\"report-data journal-log\">"+LeadStory(f,groups)+Archive(f,groups,rewardDate)+"</div>";
    } else {
        for (int source : {3,-5,12,13,9}) {
            auto card=f;
            if (IsRewardSource(source)) card.day=rewardDate;
            out+=FrontCard(card,source,groups[source]);
        }
    }
    out+=Pages(f)+"</div></div>"+JournalAside(f)+"</div><div class=\"report-data extras\">";
    out+="<p class=threshold>"+say("同服、同日、同组 1 份起展示，注意样本量。各组不能相加或换算成捕捉率。",
        "同服、同日、同組 1 份起展示，注意樣本量。各組不能相加或換算成捕捉率。",
        "同一サーバー・日・区分で日報が 1 件以上の場合に公開します。区分間の合算や捕獲率の計算はできません。")+"</p>";
    out += Cinema(f,false)+"<section id=about class=editor-note><h2>"+say("关于这些数据","關於這些資料","データについて")+"</h2><p>"+
        say("奇波和孵化按本服 04:00 换日，抽卡、记忆拆封和封禁按 00:00 换日。补传按原日期计入。野外只展示特殊奇波的遇见次数，孵化只计算能配对原蛋的结果。观测样本来自参与分享的玩家，分布不代表官方概率。",
            "奇波和孵化按本服 04:00 換日，抽卡、記憶拆封和封禁按 00:00 換日。補傳按原日期計入。野外只顯示特殊奇波的遇見次數，孵化只計算能配對原蛋的結果。觀測樣本來自參與分享的玩家，分佈不代表官方機率。",
            "野外・孵化はサーバー時刻 04:00、ガチャ・開封・利用停止は 00:00 に更新。再送分は元の日付に計上されます。ここでは特殊キボとの遭遇、元の卵が判明した孵化のみを表示します。共有された観測値で、公式の確率ではありません。")+
        "</p>"+SharingNote(f)+"</section></div></main>"+Footer(f,false);
    return out;
}

std::string RenderPage(const Stats& stats) {
    auto page = Opening(stats);
    const auto& active=stats.filter;
    if (active.species || active.egg || active.item) {
        page+="<nav class=atlas-quick>";
        auto add=[&](string_view book,int id,const string& title) {
            if (id>0) page+="<a href=\""+AtlasUrl(active,book,id)+"\">"+Icon(Glyph::BookOpen)+
                title+" · "+AtlasTitle(Words{active})+" →</a>";
        };
        if (active.species) add("kibo",active.species,Name(active,active.species));
        if (active.egg) add("egg",active.egg,EggName(active,active.egg));
        if (active.item) add(active.category==1 ? "hero" : "anima",active.item,
                             DrawName(Words{active},active.category,active.item));
        page+="</nav>";
    }
    if (IsRewardSource(stats.filter.source)) return page+DrawPage(stats)+ArticleEnd(stats.filter,false,stats.draws.total.pulls!=0);
    const auto& f = stats.filter;
    const bool hatch = IsHatchSource(f.source);
    if (f.source == -5) page += EggFilters(stats);
    if (!Ordinary(f)) {
        page+="<div class=field-digest>";
        if (hatch) {
            page += HatchOverview(stats);
        } else {
            page += Overview(stats);
            page += FieldStudy(stats);
            page += Brief(stats);
        }
        page += "</div>"+ClockStudy(stats);
        page += OutcomeStudy(stats);
        page += Types(stats);
        page += KiboFrequency(stats);
        if (f.source == -5) page += AffixRows(stats);
        if (!hatch) page += Traits(stats);
    }
    page += WeeklyPanel(stats);
    page += GradeCard(stats);
    page += TalentPanel(stats);
    page += LaborPanel(stats);
    if (hatch) page += Traits(stats);
    if (!Ordinary(f)) page += Trend(stats);
    if (f.source == -5) page += EggList(stats);
    page += SpeciesList(stats);
    page += Related(f);
    page += Notes(f);
    return page+ArticleEnd(f);
}

} // namespace kibo
