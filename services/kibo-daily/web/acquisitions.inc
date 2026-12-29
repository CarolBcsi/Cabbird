// Part of page.cpp. Group by the acquisition-time talent, independently of
// the current grade, genes and the crown in the six-axis aptitude display.
string TalentPanel(const Stats& s) {
    const auto& f = s.filter;
    const Words say{f};
    TalentCounts all;
    const auto selected = HasKindPanels(f) ? f.aptitude : 0;
    for (int k = 0; k < 6; ++k) {
        if (selected && k != selected % 6) continue;
        all.read += s.talents[k].read;
        for (const auto& [id, n] : s.talents[k].bins) all.bins[id] += n;
    }
    if (!all.read) {
        if (!HasAcquisition(f.source)) return {};
        return "<section class=panel id=talents><h2>" + say("家园天赋","家園天賦","ホームの才能") +
            "</h2><p class=note>" + say("这组还没有读全编号的天赋样本。旧版保留在本机的名称不计入汇总。",
            "這組還沒有讀全編號的天賦樣本。舊版存於本機的名稱不計入彙總。",
            "この条件で才能の読み取り記録はありません。旧版は名前を端末にのみ保存します") + "</p></section>";
    }
    std::vector<std::pair<int, Number>> bins(all.bins.begin(), all.bins.end());
    std::sort(bins.begin(), bins.end(), [](auto a, auto b) {
        return a.second == b.second ? a.first < b.first : a.second > b.second;
    });
    const std::size_t lang = f.language == "ja-JP" ? 2 : f.language == "zh-TW" ? 1 : 0;
    string out = "<section class=panel id=talents>" + PanelTitle(say("家园天赋","家園天賦","ホームの才能"),
        (selected ? say.Kind(selected % 6) + " · " : "") +
        say("完整读取 ","完整讀取 ","読み取り済み ") + Format(all.read) + say(" 只"," 隻"," 匹")) +
        "<p class=note>" + say("每只奇波的同一天赋只计一次。一只可以有多项，比例之和可能超过 100%。点位从左到右为 0 至 100%",
        "每隻奇波的同一天賦只計一次。一隻可以有多項，比例之和可能超過 100%。點位從左到右為 0 至 100%",
        "同じ才能は1匹につき1回。複数の才能を持つ場合、合計が100%を超えます。左端は0%、右端は100%です") +
        "</p><ol class=talent-lines>";
    for (std::size_t i = 0; i < bins.size(); ++i) {
        if (i == 6) out += "</ol><details class=more><summary>" + say("其余天赋","其餘天賦","ほかの才能") +
            " · " + Format(bins.size() - i) + "</summary><ol class=talent-lines start=7>";
        const auto [id, n] = bins[i];
        const auto info = catalog::ResolveTalent(f.directory.get(), id, lang);
        const int level = std::clamp(info.level, 0, 3);
        auto name = "<b>" + Escape(info.Title(id, false)) + "</b>";
        if (info.linked) name = "<a href=\"" + AtlasUrl(f,"talent",id) + "\">" + name + "</a>";
        auto note = info.name.empty() ? say("名称待补","名稱待補","名称未登録") :
            (info.trade.empty() ? "" : Escape(info.trade) + " · ") + "#" + to_string(id);
        out += "<li style=\"--trait-tint:" + string(colors[level]) + ";--trait-p:" + Width(n, all.read) + "\">"
            "<span>" + name + "<small>" + note + "</small></span>"
            "<i class=talent-axis aria-hidden=true></i><span class=talent-score><b>" + Ratio(n, all.read) +
            "</b><small>" + Format(n) + " / " + Format(all.read) + "</small></span></li>";
    }
    return out + "</ol>" + (bins.size() > 6 ? "</details>" : "") + "</section>";
}

string WeeklyPanel(const Stats& s) {
    const auto& f = s.filter;
    const Words say{f};
    if (f.source != -2 && f.source != -4 && f.source != 3 && f.source != 5) return {};
    if (f.species && f.species != 500313 && f.species != 500220) return {};
    string out = "<section class=panel id=weekly>" + PanelTitle(say("珍迹奇波","珍跡奇波","週替わりのキボ"),
        say("周一、周四刷新","週一、週四刷新","月曜・木曜に更新")) +
        "<p class=note>" + say("这里按物种单列野外捕捉回执。珍迹奇波也可以没有变种。孵化、地图标记和未确认的来源不计入",
        "這裡按物種單列野外捕捉回執。珍跡奇波也可以沒有變種。孵化、地圖標記和未確認的來源不計入",
        "野生で捕獲が確認された個体を種類別に集計。変種でない個体も含みます。孵化・マップ表示・入手元不明は除外します") +
        "</p><div class=weekly-list>";
    for (const int id : {500220, 500313}) {
        if (f.species && f.species != id) continue;
        out += "<a href=\"" + AtlasUrl(f,"kibo",id) + "\">" + Portrait(f, id, 72, true) +
            "<span><b>" + Name(f, id) + "</b><small>" + say.World(id == 500220 ? 100 : 101) + "</small>";
        auto found = s.weekly.find(id);
        if (found != s.weekly.end()) {
            const auto& counts = found->second;
            const auto total = std::accumulate(counts.begin(), counts.end(), Number{});
            out += "<strong>" + Format(total) + say(" 只"," 隻"," 匹") + "</strong><small>";
            bool first = true;
            for (std::size_t k = 0; k < counts.size(); ++k) if (counts[k]) {
                if (!first) out += " · ";
                first = false;
                out += say.Kind(k) + " " + Format(counts[k]);
            }
            out += "</small>";
        } else out += "<small>" + say("本期无公开回执","本期無公開回執","期間中の公開記録なし") + "</small>";
        out += "</span></a>";
    }
    return out + "</div><p class=note>" + say("来源见游戏内珍迹奇波指引。旧版日报没有单列的记录，以上数字与变种统计可能重叠，请勿相加",
        "來源見遊戲內珍跡奇波指引。舊版日報沒有單列的紀錄，以上數字與變種統計可能重疊，請勿相加",
        "ゲーム内ガイドに基づく分類です。旧版は未集計で、変種集計と重複するため合算できません") + "</p></section>";
}
