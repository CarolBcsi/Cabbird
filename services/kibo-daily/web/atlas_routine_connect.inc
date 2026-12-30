inline void IndexDaily(Matches& result) {
    auto& book=result.agenda;
    routine::Rules primary,alternative;
    for (const auto& link:result.links) {
        if (!link.note) continue;
        auto part=routine::Index(link.site->key,link.page->path);
        if (part<0) continue;
        auto& fields=link.note->fields;
        if (part==routine::Planner) {
            if (routine::Parameters(part,fields,alternative)) alternative.tools=true;
        } else if (part==routine::Checker) {
            if (routine::Parameters(part,fields,primary)) primary.ale=true;
        } else {
            routine::Guide chart;
            if (routine::Decode(part,fields,chart)) book.sheets.emplace(part,std::move(chart));
        }
    }
    if (primary.ale) book.rules=primary;
    if (alternative.tools) {
        book.rules.tools=true;
        book.rules.resetCn=alternative.resetCn;
        book.altRate=alternative.rate;
        book.altCap=alternative.cap;
        if (!primary.ale) book.rules=alternative;
    }
}
