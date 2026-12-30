
    string Content() const {
        if (Strategy()) return Strategies();
        if (journey::Supports(f.book)) return Journeys(f.book);
        if (f.book=="tutorial") return Tutorials();
        if (f.book=="enemy") return Foes();
        if (f.book=="vehicle") return Vehicles();
        if (f.book=="life") return LifeGuide();
        if (f.book=="field") return Fields();
        if (f.book=="map") return Explore();
        if (f.book=="codes") return web::codes::Render(data.codes,f.region,language,f.q);
        if (f.book=="sources") return SourceRoom();
        if (f.book=="tools") return ToolContent();
        if (f.book=="guides") return "<nav class=atlas-links>"+Choice(AtlasUrl(f,"tutorial"),Label("tutorial")+" →",false)+"</nav>"+SourceEntry()+ReadRoom();
        if (f.book=="kibo") return Pets();
        if (f.book=="hero" || f.book=="anima") return Heroes(f.book=="anima");
        if (f.book=="achieve") return Badges();
        auto k=Kind(f.book);
        if (k!=library::Count) return BookRows(k);
        if (f.book!="all" || f.entry || !f.reference.empty()) return Empty();
        auto out=Pets()+Heroes(false)+Heroes(true);
        for (auto topic : {library::Egg,library::Talent,library::Factor,library::Item,library::Gear})
            out+=BookRows(topic);
        for (auto book:{"stage","food","reading","trade","ranch","blessing","farm","work","study"}) out+=Journeys(book);
        out+=Badges()+Tutorials()+Foes()+Vehicles()+LifeGuide()+SearchPlans()+ReadRoom(true);
        if (!query.empty()) out+=HistoricalHits()+SourceEntry();
        return out.empty() ? Empty() : out;
    }
    string ReturnPath() const {
        auto list=f;
        list.reference.clear();
        if (journey::Supports(f.book) || (f.book=="life" && f.allLifeSections)) list.collection.clear();
        list.entry=0;
        list.atlasPick=0;
        if (f.atlasPick<0) {
            list.book="all";list.collection.clear();list.page=1;
        } else if (f.atlasPick>0) list.page=(f.atlasPick-1)/24+1;
        else if (f.book=="field") list.page=1;
        auto url=AtlasUrl(list,list.book,0,true);
        if (f.atlasPick) url.replace(url.rfind('#'),string::npos,
                                   "#hit-"+f.book+"-"+to_string(std::abs(f.atlasPick)));
        auto name=Label(list.book)+(list.book=="all" ? ""s : say("列表","列表","一覧"));
        if (!list.q.empty()) name+=" · "+Escape(list.q);
        auto out="<nav class=atlas-return>"+Choice(url,"← "+name,false);
        if (!list.q.empty() || list.book=="all") out+=Choice(AtlasUrl(f,f.book),Label(f.book),false);
        if (f.entry && data.matches && data.matches->words.contains({f.book,f.entry}))
            out+=Choice(NamesURL(f.book,f.entry),LookupTitle(),false);
        return out+LookupButton()+"</nav>";
    }

    string Render() const {
        auto heading=f.book=="achieve" && f.collection=="journal" ?
            say("我的成就清单","我的成就清單","実績チェックリスト") : Label(f.book);
        auto tools=f.book=="tools" ? ToolNav(heading) : string{};
        // The reading dock always offers search, including on tools and the full-screen map.
        auto view=Masthead(f,false,false,heading)+"<section id=view class=atlas>"+Menu()+IdeaList()+Finder()+
            "<div id=entries>";
        if (f.book!="map" && !Strategy() && (f.entry || !f.reference.empty())) {
            view+=ReturnPath();
        }
        view+=tools;
        view+=Content()+RelatedSources()+"</div>";
        if (f.book!="guides" && f.book!="sources") view+=Sources();
        return view+"</section>"+ArticleEnd(f,false,false,Neighbors());
    }
};
} // namespace

std::string RenderAtlas(const Filter& filter) {
    static const web::Directory empty;
    return AtlasView(filter,filter.directory ? *filter.directory : empty).Render();
}
