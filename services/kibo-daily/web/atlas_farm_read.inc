// Loaded inside journey::read. Read only the published catalogue pages.
// Per-entry links are resolved against the finished catalogue, never fetched.
template<class Fetcher>
bool Estate(Chapter& c,std::size_t i,View first,Fetcher& fetch,std::stop_token stop) {
    constexpr std::array paths{"","building/","product/","product/page/2/","shop/","order/"};
    constexpr std::array keys{"index","building","product","more","shop","order"};
    for (std::size_t page=0;page<paths.size();++page) {
        if (stop.stop_requested()) return false;
        auto url=Text(sources[i].url)+paths[page];
        auto text=page?fetch(url.c_str(),7500L,4*1024*1024):Text(first);
        if (text.find("</html>")==text.npos) return false;
        auto cards=Pieces(text,"<details class=\"hc-entry\" id=\"","</details>",512);
        if (cards.empty()) return false;
        for (auto h:cards) {
            Entry x;
            x.key=Between(h," id=\"","\"");
            x.slug=keys[page];
            x.title=Inner(h,"class=\"hc-entry-title\">","</span>");
            x.group=Inner(h,"class=\"hc-entry-cat\">","</span>");
            if (auto cut=x.group.find(" · ");cut!=Text::npos) x.group.resize(cut);
            x.tag=Inner(h,"class=\"hc-entry-key-stat\">","</span>");
            if (x.tag.empty()) x.tag=Inner(h,"class=\"hc-entry-summary\">","</span>");
            if (!library::detail::Slug(x.key) || x.title.empty()) return false;
            if (x.tag.size()>310) x.tag.clear();
            for (auto fact:Pieces(h,"<div class=\"hc-row\">","</div>")) {
                auto k=Inner(fact,"hc-fact-label\">","</dt>");
                auto v=Inner(fact,"hc-fact-value\">","</dd>");
                if (k.empty() || v.empty()) continue;
                Add(x,"@facts",k,v);
            }
            for (auto ref:Pieces(h,"<a class=\"hc-link\"","</a>")) {
                auto path=Between(ref,"href=\"","\"");
                if (path.empty()) continue;
                auto hash=path.rfind('#');
                if (hash==Text::npos) continue;
                auto key=path.substr(hash+1);
                if (key!=x.key && library::detail::Slug(key)) Add(x,"@related",key);
            }
            if (x.details.empty() && !x.tag.empty()) Add(x,"@facts","@note",x.tag);
            c.rows.push_back(std::move(x));
        }
    }
    return true;
}

// Read the server-rendered data used by the public work and XP tables.
// An article may contain more than one independent table (e.g. Field Hut).
inline Json Payload(View h) {
    auto fragment=Between(h,"props=\"","\"");
    auto obj=Json::parse(fragment,nullptr,false);
    if (!obj.is_object()) return nullptr;
    Json result=Json::object();
    for (const auto& [key,value]:obj.items()) result[key]=Unwrap(value);
    return result;
}
inline bool Study(Chapter& c,std::size_t i,View html) {
    auto pos=html.rfind("props=\"{&quot;kibo&quot;:");
    if (pos==html.npos) return false;
    auto doc=Payload(html.substr(pos));
    const bool jp=i==StudyJP;
    if (doc.at("locale")!=(jp?"ja":"en")) return false;
    for (auto name:{"kibo","character"}) {
        Entry x;
        x.key=name;
        const bool pet=x.key=="kibo";
        x.title=jp?(pet?"キボ":"キャラクター"):(pet?"Kibo":"Characters");
        const auto& steps=doc.at(name);
        if (!steps.is_array() || steps.size()<80 || steps.size()>240) return false;
        x.tag="Lv.1 – "+std::to_string(steps.size());
        int level{},total{};
        for (const auto& row:steps) {
            auto n=Id(row,"level");
            if (n!=++level || row.at("total")!=total) return false;
            auto cost=Id(row,"exp");
            if (cost>10000000 || (cost==0 && static_cast<std::size_t>(n)<steps.size())) return false;
            // One row per level. Section is checked against the previous
            // cumulative total, and the cap is the source's player level.
            Add(x,std::to_string(total),std::to_string(n),cost?std::to_string(cost):"",Note,Id(row,"playerLevel"));
            if (total>900000000-cost) return false;
            total+=cost;
        }
        if (pet) {
            const auto& fruit=doc.at("fruit");
            x.icon=Picture(fruit);
            if (Id(fruit,"kiboExp")>0) Add(x,"@fruit",Name(fruit),Name(fruit,"kiboExp"),Material);
        }
        c.rows.push_back(std::move(x));
    }
    return true;
}
inline Text Projected(double n,int precision=100) {
    if (!std::isfinite(n) || n<=0 || n>100000.0) return {};
    return Number(std::round(n*precision)/precision);
}
inline bool Crew(Entry& e,const Json& page,bool job,bool jp) {
    auto role=Id(page,"workTypeId");
    if (!role || page.at("locale")!=(jp?"ja":"en")) return false;
    Text group;
    for (const auto& entry:page.at("lookups").at("workTypes")) if (Id(entry)==role) {
        group=Name(entry);
        if (e.icon.empty()) e.icon=Picture(entry);
    }
    if (group.empty()) return false;
    if (e.group.empty()) e.group=job?(jp?"作業タイプ":"Work"):group;
    const auto& reference=page.at("typicalBest");
    for (const auto& row:page.at("rows")) {
        const auto pet=Id(row);
        if (!pet) return false;
        const auto animal=std::to_string(pet);
        auto work=std::make_shared<Assignment>();
        work->job=role;
        work->size=Id(row,"farmSize");
        work->recommended=row.value("farmRecommended",false);
        const Json* range=nullptr;
        for (const auto& spec:row.at("work"))
            if (Id(spec,"workType")==role) {range=&spec;break;}
        if (!range) return false;
        work->baseMin=range->at("min").get<int>();work->baseMax=range->at("max").get<int>();
        const Json* speeds=nullptr;
        if (page.contains("extras") && page.at("extras").contains(animal)) {
            const auto& extra=page.at("extras").at(animal);
            if (extra.contains("speed")) speeds=&extra.at("speed");
        }
        // Missing projections are left empty. These are estimates for a
        // world bracket, never an observation from the daily report.
        for (std::size_t d=0;d<work->speed.size();++d) {
            const auto world=std::to_string(d+1);
            if (reference.contains(animal)) {
                const auto& score=reference.at(animal);
                if (score.contains(world) && score.at(world).is_number())
                    work->best[d]=Projected(score.at(world).get<double>(),10);
            }
            if (!speeds || !speeds->contains(world)) continue;
            const auto& rate=speeds->at(world);
            if (!rate.is_array() || rate.size()!=2 || !rate.front().is_number() || !rate.back().is_number()) continue;
            auto low=Projected(rate.front().get<double>()),high=Projected(rate.back().get<double>());
            if (!low.empty() && !high.empty()) work->speed[d]="×"+low+(low==high?"":"–"+high);
        }
        e.details.push_back({group,Name(row),{},Partner,pet,std::move(work)});
    }
    return true;
}

template<class Fetcher>
bool Staff(Chapter& c,std::size_t i,View first,Fetcher& fetch,std::stop_token stop) {
    bool jp=i==StaffJP;
    Text home=jp?"https://promilia.ennead.cc/ja":"https://promilia.ennead.cc";
    // Follow only single, validated article slugs on the two fixed routes.
    // The ranch is listed separately from the workstation index.
    for (bool job:{true,false}) {
        auto path=job?"/work/":"/stations/";
        auto marker=Text("href=\"")+(jp?"/ja":"")+path;
        std::set<Text> seen;
        for (auto link:Pieces(first,marker,"\"",128)) {
            auto slug=Text(link.substr(marker.size()));
            if (library::detail::Slug(slug)) seen.insert(slug);
        }
        if (!job) seen.insert("kibo-ranch");
        if (seen.size()<(job?8u:24u) || seen.size()>(job?15u:39u)) return false;
        for (const auto& slug:seen) {
            if (stop.stop_requested()) return false;
            auto url=home+path+slug;
            auto source=fetch(url.c_str(),7800L,2400*1024);
            Entry entry;
            entry.slug=slug;
            entry.key=(job?"job-":"site-")+slug;
            auto head=Pieces(source,"<h1","</h1>",5);
            if (head.empty()) continue;
            auto cut=head.front().find('>');
            if (cut==View::npos) continue;
            entry.title=Clean(head.front().substr(cut+1));
            for (auto region:Pieces(source,"props=\"{&quot;rows&quot;:","</astro-island>",12))
                if (!Crew(entry,Payload(region),job,jp)) return false;
            if (entry.details.empty()) continue;
            entry.tag=std::to_string(entry.details.size());
            c.rows.push_back(std::move(entry));
        }
    }
    return true;
}
