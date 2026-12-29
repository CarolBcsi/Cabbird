
    string Content() const {
        if (f.book=="codes") return web::codes::Render(data.codes,f.region,language,f.q);
        if (f.book=="guides") return "<div id=sources>"+Sources(true)+"</div>";
        if (f.book=="kibo") return Pets();
        if (f.book=="hero" || f.book=="anima") return Heroes(f.book=="anima");
        if (f.book=="achieve") return Badges();
        auto k=Kind(f.book);
        if (k!=library::Count) return BookRows(k);
        if (f.book!="all" || f.entry || !f.reference.empty()) return Empty();
        auto out=Pets()+Heroes(false)+Heroes(true);
        for (auto topic : {library::Egg,library::Talent,library::Factor,library::Item,library::Gear})
            out+=BookRows(topic);
        out+=Badges();
        return out.empty() ? Empty() : out;
    }
    string Render() const {
        auto view=Masthead(f,false)+"<section id=view class=atlas>"+Menu()+"<div id=entries>";
        if (f.entry || !f.reference.empty()) {
            auto list=f;
            list.reference.clear();
            view+="<nav class=atlas-return>"+Choice(AtlasUrl(list,list.book,0,true),
                "← "+Label(f.book)+say("列表","列表","一覧"),false)+"</nav>";
        }
        view+=Content()+"</div>";
        if (f.book!="guides") view+=Sources();
        return view+"</section>"+ArticleEnd(f);
    }
};
} // namespace

std::string RenderAtlas(const Filter& filter) {
    static const web::Directory empty;
    return AtlasView(filter,filter.directory ? *filter.directory : empty).Render();
}
