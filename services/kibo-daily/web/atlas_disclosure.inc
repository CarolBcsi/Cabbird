// Only extract published fact cells. Retain column titles and category
// boundaries. Never retain HTML, remote links or executable spreadsheets.
inline Text DisclosureName(int i) {
    return "韩服公示 · "+Text(odds::topics[i].zh);
}
inline bool RebuildDisclosure(int i,Edition& ed,odds::Sheets sheets) {
    if (i<0 || i>=int(std::size(odds::topics)) || ed.pages.size()!=1 || ed.notes.size()!=1 ||
        !ValidDay(ed.pages.front().day) || ed.pages.front().day<20261201 ||
        int(sheets.size())<odds::topics[i].minimum || sheets.size()>32) return false;
    const auto& note=ed.notes.begin()->second;
    if (note.title!=DisclosureName(i) || note.fields.size()!=sheets.size()) return false;
    auto page=std::make_shared<odds::Page>();
    page->sheets=std::move(sheets);
    std::size_t total=0,n=0;
    std::set<Text> labels;
    static constexpr std::size_t minimum[]{580,660,370,720,55,230,420,415};
    static_assert(std::size(minimum)==std::size(odds::topics));
    for (auto& [name,rows]:page->sheets) {
        if (!Plain(name,192) || !labels.insert(name).second || rows.empty() || rows.size()>1600 ||
            note.fields[n].first!="sheet" || note.fields[n].second!=name) return false;
        auto& matrix=page->tables.emplace_back();
        if (!odds::Normalize(odds::topics[i].key,name,rows,matrix)) return false;
        ++n;
        for (auto& row:rows) {
            if (row.empty() || row.size()>16 || ++total>5000) return false;
            bool any=false;
            for (auto& value:row) if (!value.empty()) {
                if (!Plain(value,240) || value.find("://")!=Text::npos) return false;
                any=true;
            }
            if (!any) return false;
        }
    }
    if (total<minimum[i]) return false;
    if (odds::topics[i].key=="capture") {
        auto& book=page->catchRates.emplace();
        if (!odds::ParseCards(page->sheets,book) || !odds::ParseTargets(page->sheets,book) ||
            !odds::ParseColors(page->sheets,book)) return false;
    }
    if (odds::topics[i].key=="labor" && !odds::ExtendLabor(*page)) return false;
    ed.release=std::move(page);
    return true;
}
inline bool ReadDisclosure(const Feed& f,View html,Edition& ed) {
    const int topic=Disclosure(f);
    auto mark=html.find("公示更新");
    if (topic<0 || mark==html.npos || html.find("azurpromilia.nexon.com/support/probability/")==html.npos) return false;
    auto date=html.substr(mark,96);
    auto day=date.find("20");
    if (day==date.npos) return false;
    int stamp=Published(date.substr(day));
    if (!stamp) return false;
    odds::Sheets tables;
    Note description;
    description.title=DisclosureName(topic);
    Text pool;
    while (true) {
        auto start=html.find("<table ");
        if (start==html.npos) break;
        if (odds::topics[topic].key=="gacha") {
            View before=html.substr(0,start);
            auto pos=before.rfind("<h2");
            if (pos!=View::npos) {
                before.remove_prefix(pos);
                pool=sheets::Contents(Block(before,"<h2","</h2>"));
            }
            if (pool.empty() || !Plain(pool,90)) return false;
        }
        auto table=Block(html,"<table ","</table>");
        auto name=Attribute(table,"aria-label");
        if (table.empty() || name.empty() || tables.size()>=32) return false;
        if (name.starts_with("星彩列表（")) continue; // image-only swatches, no numeric cells
        if (!pool.empty()) name=pool+" · "+name;
        odds::Rows rows;
        for (int r=0;table.find("<tr")!=View::npos;++r) {
            if (r>1600) return false;
            auto cells=sheets::Next(table);
            if (cells.empty() || cells.size()>16) return false;
            odds::Line row;
            bool any=false;
            for (auto& cell:cells) {
                if (!cell.text.empty()) any=true;
                row.push_back(std::move(cell.text));
            }
            if (any) rows.push_back(std::move(row));
        }
        // The four world distributions and the regional lookup currently
        // share a single HTML table. Keep both headers addressable.
        if (odds::topics[topic].key=="labor" && name.starts_with("捕获角斗蜥时")) {
            auto pivot=std::find_if(rows.begin(),rows.end(),[](const auto& row) {
                return row.size()==5 && row[0]=="最早可捕获区域";
            });
            if (pivot!=rows.end()) {
                description.fields.emplace_back("sheet",name);
                tables.emplace_back(name,odds::Rows(rows.begin(),pivot));
                rows.erase(rows.begin(),pivot);
                name="各区域的工种评分组";
            }
        }
        description.fields.emplace_back("sheet",name);
        tables.emplace_back(std::move(name),std::move(rows));
    }
    if (!Add(f,ed,Address(f),std::move(description))) return false;
    ed.pages.front().day=stamp;
    if (!RebuildDisclosure(topic,ed,std::move(tables))) return false;
    (void)Json(ed.release->sheets).dump();
    return true;
}
