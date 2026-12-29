#pragma once

namespace kibo::web::codes {

inline std::string Render(const Book& book,std::string_view region,std::string_view language,
                          std::string_view query,std::int64_t now) {
    using namespace detail;
    const auto say=[&](View cn, View tw, View ja, View en) {
        return std::string(language=="en-US" ? en : language=="ja-JP" ? ja : language=="zh-TW" ? tw : cn);
    };
    const auto realm=region=="jp" ? say("日服","日服","日本","Japan") : region=="cn" ?
        say("国服","國服","中国本土","Mainland China") :
        say("台港澳服","台港澳服","台湾・香港・マカオ","Taiwan, Hong Kong &amp; Macau");
    auto link=[](View url,View title) {
        return "<a target=\"_blank\" rel=\"noopener noreferrer\" href=\""+std::string(url)+"\">"+
            std::string(title)+" ↗</a>";
    };
    const auto folded=[](View text) {
        std::string result(text);
        for (char& c : result) if (c>='a' && c<='z') c=static_cast<char>(c-'a'+'A');
        return result;
    };
    const auto needle=folded(query);
    auto out="<section class=\"resources gift-codes\"><h2>"+say("公开兑换码","公開兌換碼","公開シリアルコード",
        "Public redemption codes")+" · "+realm+"</h2><p>"+
        say("在游戏内打开设置 → 账户 → 兑换码，输入对应服区和渠道的码。本站未实际兑换，以游戏内提示为准。",
            "在遊戲內開啟設定 → 帳戶 → 兌換碼，輸入對應伺服器及通路的代碼。本站未實際兌換，以遊戲內提示為準。",
            "ゲーム内の設定 → アカウント → 引き換えコードで、お使いのサーバーと配信元に合うコードを入力してください。交換の実機確認は行っていません。",
            "Open Settings → Account → Redeem Code in the game. Match your server and store. These codes have not been tested in game.")+"</p>";
    if (region=="global")
        out+="<p>"+say("此处仅列台港澳服，韩服个人券不收录。","此處僅列台港澳服，韓服個人券不收錄。",
            "台湾・香港・マカオ版のみ。韓国版の個別クーポンは掲載していません。",
            "These codes are for Taiwan, Hong Kong and Macau. Korean personal coupons are excluded.")+"</p>";

    // Fallback facts are limited to the two launch notices, and have the same expiry policy as live data.
    static const std::vector<Entry> launch={
        {"jp","AZPR1126","","2026-11-26","2027-11-26 23:59",true,false},
        {"cn","LSXYWEGAME1126","WeGame","2026-11-26","2026-12-31 23:59",true,false}
    };
    const bool stale=book.attempted>book.checked || now-book.checked>Interval*2;
    if (book.rows.empty() || stale)
        out+="<p>"+say("更新待确认，仅供查阅上次记录。","更新待確認，僅供查閱上次紀錄。",
            "更新待ちのため、前回の記録を参考として表示します。",
            "Refresh pending. Showing previously recorded information for reference.")+"</p>";
    if (book.checked) {
        using namespace std::chrono;
        year_month_day date{floor<days>(sys_seconds{seconds{book.checked}})};
        auto digits=[](unsigned n){return std::to_string(100+n).substr(1);};
        out+="<p><small>"+say("来源核对日","來源核對日","掲載元の確認日","List checked by GachaOwl")+" "+
            book.revision+" · "+say("本站读取","本站讀取","当サイトの取得日","Retrieved")+" "+
            std::to_string(int(date.year()))+"-"+digits(unsigned(date.month()))+"-"+digits(unsigned(date.day()))+" UTC</small></p>";
    }
    std::array<std::string,5> groups;
    for (const Entry& e : book.rows.empty() ? launch : book.rows) {
        if (e.region!=region || !Valid(e,now)) continue;
        std::string channel;
        for (const auto& store : Stores) if (store.id==e.channel)
            channel=say(store.cn,store.tw,store.ja,store.id);
        auto source=e.publisher ? say("公告收录","公告收錄","告知掲載","Publisher notice") :
            say("玩家分享，未核实","玩家分享，未核實","プレイヤー報告・未確認","Player report, unverified");
        if (!needle.empty() && folded(e.code+" "+channel+" "+e.channel+" "+e.published+" "+e.until+" "+source).find(needle)==View::npos)
            continue;
        const auto end=End(e);
        auto& group=groups[end && now>=end ? 3 : e.archived ? 4 : !end ? 2 : e.publisher ? 0 : 1];
        group+="<article class=gift-code><h4><code tabindex=\"0\">"+e.code+"</code>";
        if (!channel.empty()) group+=" · "+channel;
        group+="</h4><p>"+source+" · "+e.published+"</p>";
        if (end) group+="<p>"+say("截至","截至","期限","Until")+" "+e.until+" UTC+"+std::to_string(Offset(region))+"</p>";
        if (e.code=="AZPR1126") group+="<div>"+link(Japan,"Yostar · X")+"</div>";
        if (e.code=="LSXYWEGAME1126") group+="<div>"+link(China,"WeGame")+"</div>";
        group+="</article>";
    }
    const std::array titles={
        say("公告所列期限内","公告所列期限內","告知の期限内","Within the published period"),
        say("社区记录期限内，可能已失效","社群紀錄期限內，可能已失效","報告上の期限内・失効の可能性あり","Within the reported period, possibly inactive"),
        say("期限未确认，可能已失效","期限未確認，可能已失效","期限不明・失効の可能性あり","Expiry unknown, possibly inactive"),
        say("已过期","已過期","期限切れ","Expired"),
        say("来源已变更，仅供查阅","來源已變更，僅供查閱","掲載状況の変更・参考記録","No longer corroborated, for reference only")
    };
    bool found=false;
    for (std::size_t i=0;i<groups.size();++i) {
        if (groups[i].empty()) continue;
        found=true;
        if (i>=3) out+=(needle.empty() ? "<details><summary>" : "<details open><summary>")+titles[i]+"</summary>";
        else out+="<h3>"+titles[i]+"</h3>";
        out+=groups[i];
        if (i>=3) out+="</details>";
    }
    if (!found) out+="<p>"+say("暂无匹配的公开码。","暫無符合的公開碼。","該当する公開コードはありません。",
        "No matching public codes.")+"</p>";
    out+="<p><small>"+say("来源日期取自 PromiliaDex 的首次收录或玩家报告，渠道与当地截止时间对照 GachaOwl。",
        "來源日期取自 PromiliaDex 的首次收錄或玩家報告，通路與當地截止時間對照 GachaOwl。",
        "日付は PromiliaDex の初掲載日または報告日です。配信元と現地の期限は GachaOwl と照合しています。",
        "Dates refer to the first listing or player report on PromiliaDex. Store and local expiry details are compared with GachaOwl.")+
        "</small></p><div>"+link(Dex,"PromiliaDex")+link(Owl,"GachaOwl")+"</div></section>";
    return out;
}

} // namespace kibo::web::codes
