// Resolve the public catalogue first. Rebuild the visible set from the raw
// per-source editions each time, so a new release can retire a test card
// without permanently removing a unique entry after an interrupted refresh.
inline std::uint64_t ReferenceNumber(View origin,View path={}) {
    std::uint64_t n=14695981039346656037ull;
    for (View part:{origin,path}) for (unsigned char c:part) n=(n^c)*1099511628211ull;
    return n;
}
inline bool Legacy(const Link& link) {
    auto g=link.game?*link.game:evidence::Edition{};
    if (link.note) g=evidence::Marked(link.note->fields,g);
    return g.channel==evidence::Channel::Test || g.historical;
}
inline bool Published(const Directory& d,const Object* item) {
    if (!item) return false;
    const auto id=item->id;
    const auto kind=item->book;
    if (kind=="kibo") {
        for (View region:{"cn","jp"})
            if (atlas::detail::Get(d.pets,region) && atlas::Find(d.pets,id,region)) return true;
    }
    for (int i=0;i<2;++i) {
        if (kind=="hero" || kind=="anima") {
            auto& source=i?d.heroes.jp:d.heroes.cn;
            if (source && source->rows.contains(id)) return true;
        }
        for (auto key:{library::Egg,library::Talent,library::Factor,library::Item,library::Gear}) {
            if (kind!=library::paths[key]) continue;
            if (auto& source=d.library.game[i][key];source && source->rows.contains(id)) return true;
        }
        if (kind=="vehicle" && d.handbooks[i] && d.handbooks[i]->vehicles.contains(id)) return true;
        if (kind=="achieve" && d.growth.volumes[i] && d.growth.volumes[i]->badges.contains(id)) return true;
    }
    return false;
}
inline const Object* LegacyTarget(const Directory& d,const Matches& m,const Link& link,View slug) {
    const auto topic=link.page->topic;
    if (!link.note || !One(topic,{"hero","kibo","item","gear","anima","egg","vehicle","talent","factor","achieve"}))
        return nullptr;
    // Prefer the actual live subject over a reused test ID. Some items were
    // renumbered at launch. A local index such as items/i001 is not an ID.
    if (link.object && link.object->book==topic && Published(d,link.object)) return link.object;
    if (link.site->key=="azuwiki" && One(topic,{"kibo","anima","item","gear","hero"})) {
        for (auto& [key,value]:link.note->fields) if (key=="catalogId") {
            auto id=Number(value);
            if (!id || value!=std::to_string(id)) continue;
            auto* obj=m.Get(topic,id);
            if (!Published(d,obj)) continue;
            if (std::find(obj->name.begin(),obj->name.end(),link.note->title)!=obj->name.end()) return obj;
            // Use the public game ID only for known ID families. In other
            // namespaces, equal digits without corroboration prove nothing.
            if (topic=="kibo" && id>=500000 && id<600000) return obj;
        }
    }
    if (link.site->key=="ale" && topic=="kibo") {
        // Distinct prologue forms can have the same printed name. The "A"
        // suffix on the regional number is part of the identity.
        View number;
        for (auto& [key,value]:link.note->fields) if (key=="catalogId") number=value;
        if (!Starts(number,"NO.") || number.empty() || number.size()>4) return nullptr;
        const Object* found=nullptr;
        for (View region:{"jp","cn"}) {
            if (!atlas::detail::Get(d.pets,region)) continue;
            for (auto& pet:atlas::All(d.pets,region)) {
                auto* obj=m.Get("kibo",pet.id);
                if (!obj || obj->name[2]!=link.note->title || !pet.listed) continue;
                View code=pet.number,needle=number;
                while (code.size()>1 && code.front()=='0') code.remove_prefix(1);
                while (needle.size()>1 && needle.front()=='0') needle.remove_prefix(1);
                auto dash=slug.rfind('-');
                auto suffix=dash==View::npos?0:Number(slug.substr(dash+1));
                if (suffix>=500000 && suffix!=pet.id) continue;
                if (code!=needle) continue;
                if (found && found!=obj) return nullptr;
                found=obj;
            }
        }
        return found;
    }
    return nullptr;
}
inline View FactOf(const Note& note,View label) {
    for (auto& [key,v]:note.fields) if (key==label) return v;
    return {};
}
inline bool Names(const Note& note,View name) {
    if (name.empty()) return false;
    if (note.title==name) return true;
    View list=FactOf(note,"alias");
    while (!list.empty()) {
        auto end=list.find("、");
        if (list.substr(0,end)==name) return true;
        if (end==View::npos) break;
        list.remove_prefix(end+View("、").size());
    }
    return false;
}
// Edition-specific entries which have a local page but no game object
// (currencies, saddles, furniture). Never equate a bare number with a game ID.
inline life::Key ShelfRelation(const Directory& d,const Link& row) {
    const life::Key none{life::Count,0};
    if (!row.note || row.site->key!="archive" || !d.lifeGuide[0]) return none;
    auto type=FactOf(*row.note,"物品类型");
    View path=row.page->path;
    auto book=life::Count;
    if (Starts(path,"home/technology-")) book=life::Tech;
    else if (Starts(path,"home/facility-")) book=life::Building;
    else if (Starts(path,"food/")) book=life::Food;
    else if (Starts(path,"items/")) {
        if (type=="货币") {
            book=life::Coin;
            if (path.ends_with("-2")) path.remove_suffix(2);
        } else if (type=="采集工具") book=life::Tool;
        else if (type=="任务道具") book=life::Quest;
        else if (type=="奇波鞍具") book=life::Saddle;
    }
    const int id=Number(path);
    if (book==life::Count || !id) return none;
    const life::Key key{book,id};
    auto* original=d.lifeGuide[0]->Find(key);
    return original && Trim(original->name)==Trim(row.note->title)?key:none;
}
struct PublicItems {
    std::map<Text,View,std::less<>> saddles;
    std::map<View,const Note*> catalogue;
    std::map<View,View> money;
    void Add(const Link& link,const Matches& m,const Directory& d) {
        if (!link.note || link.site->key!="archive" || !link.game ||
            link.game->channel!=evidence::Channel::Public || link.game->region!="cn" ||
            !link.game->resource || Legacy(link)) return;
        View path=link.page->path;
        if (!path.starts_with("items/") && !path.starts_with("home/furniture-")) return;
        catalogue.emplace(path,link.note);
        auto type=FactOf(*link.note,"物品类型");
        if (type=="货币") {
            auto [it,ok]=money.emplace(link.note->title,path);
            if (!ok && it->second!=path) it->second={};
            if (d.lifeGuide[1] && link.manual.first==life::Coin) {
                auto* jp=d.lifeGuide[1]->Find(link.manual);
                if (jp && !jp->name.empty()) {
                    auto [alias,unique]=money.emplace(Trim(jp->name),path);
                    if (!unique && alias->second!=path) alias->second={};
                }
            }
        }
        if (type!="奇波鞍具" || !Starts(path,"items/")) return;
        auto* pet=m.Get("kibo",Number(path));
        if (!pet || pet->name[0].empty() || pet->name[2].empty() || link.note->title!=pet->name[0]+"鞍具") return;
        auto [it,ok]=saddles.emplace(pet->name[2]+"の鞍",link.page->path);
        if (!ok && it->second!=link.page->path) it->second={};
    }
    View Find(const Link& link) const {
        if (!link.note || link.page->topic!="item") return {};
        auto& n=*link.note;
        const auto code=FactOf(n,"catalogId");
        auto tag=FactOf(n,"tags");
        if (link.site->key=="ale" && tag=="キボの鞍") {
            if (auto it=saddles.find(n.title);it!=saddles.end()) return it->second;
        }
        bool furniture=link.site->key=="azuwiki" && FactOf(n,"category")=="心愿家具";
        bool coin=link.site->key=="ale" && tag=="通貨";
        if (!coin && !furniture) return {};
        if (code.empty() && coin) {
            auto it=money.find(n.title);
            return it==money.end()?View{}:it->second;
        }
        if (!Number(code) || code!=std::to_string(Number(code))) return {};
        auto key=(coin?"items/":"home/furniture-")+Text(code);
        for (int slot=0;slot<(coin?2:1);++slot) {
            auto it=catalogue.find(slot?key+"-2":key);
            if (it==catalogue.end() || !Names(n,it->second->title)) continue;
            if (coin && FactOf(*it->second,"物品类型")!="货币") continue;
            if (furniture && FactOf(*it->second,"家园分类")!="宿舍家具") continue;
            return it->first;
        }
        return {};
    }
};
// Only the active link vector participates in search, joins, recommendations,
// vote counts and source counts. Run before any index retains a Link pointer.
inline void SelectCurrent(const Directory& d,Matches& m) {
    using Entry=std::pair<View,View>;
    std::map<Entry,const Object*> covered;
    std::map<int,const Object*> courses;
    std::set<Entry> disputed;
    PublicItems current;
    std::map<Entry,View> destination;
    std::map<View,int> supplies;
    for (auto& link:m.links) if (feeds[link.feed].kind==Kind::Shelf) {
        auto key=ShelfRelation(d,link);
        if (key.first!=life::Count) {
            link.manual=key;
            for (auto& book:d.lifeGuide)
                if (auto* member=book?book->Find(key):nullptr) link.words+=" "+SearchText(member->name);
        }
        current.Add(link,m,d);
    }
    for (auto& link:m.links) {
        if (!Legacy(link)) continue;
        View lang;
        auto slug=Subject(*link.site,link.page->path,lang);
        Entry key{link.site->key,slug};
        auto* target=LegacyTarget(d,m,link,slug);
        if (target) {
            auto [it,first]=covered.emplace(key,target);
            if (!first && target!=it->second) disputed.insert(key);
        } else if (auto path=current.Find(link);!path.empty()) {
            auto [it,first]=destination.emplace(key,path);
            if (!first && path!=it->second) disputed.insert(key);
        }
        link.historical=true;
    }

    m.materials.clear();
    for (auto& link:m.links) {
        if (!link.historical) continue;
        View lang;
        Entry key{link.site->key,Subject(*link.site,link.page->path,lang)};
        auto keep=covered.find(key);
        auto page=destination.find(key);
        if ((keep==covered.end())==(page==destination.end()) || disputed.contains(key)) {
            ++m.archived;
            // Historical-only objects must not feed the current calculator
            // or make a speculative link to a similarly named live object.
            link.object=nullptr;
            link.words+=" "+SearchText("历史资料 歷史資料 旧版 旧データ CBT");
            continue;
        }
        auto address=ReferenceNumber(link.site->origin,link.page->path);
        if (page!=destination.end()) {
            auto hash=ReferenceNumber(Find("archive")->origin,page->second);
            auto [pos,added]=m.replacedPage.emplace(address,hash);
            if (!added && pos->second!=hash) pos->second=0;
            if (link.material) {
                auto [it,newId]=supplies.emplace(page->second,link.material);
                if (!newId && it->second!=link.material) it->second=0;
            }
            --m.counts[link.feed];
            link.site=nullptr;
            continue;
        }
        const auto* obj=keep->second;
        auto [it,unique]=m.replaced.emplace(address,obj);
        if (!unique && it->second!=obj) it->second=nullptr;
        if (link.material) {
            auto [position,newId]=courses.emplace(link.material,obj);
            if (!newId && position->second!=obj) position->second=nullptr;
        }
        --m.counts[link.feed];
        link.historical=false;
        link.site=nullptr;
    }
    std::erase_if(m.links,[](const Link& l){return !l.site;});
    for (auto& [id,object]:courses) if (object) m.currentMaterial[id]=object;
    for (auto& link:m.links) {
        if (link.material && link.site->key=="ale") m.materials.try_emplace(link.material,&link);
        if (link.site->key!="archive") continue;
        auto pos=supplies.find(link.page->path);
        if (pos==supplies.end() || !pos->second) continue;
        link.material=pos->second;
        m.materials[link.material]=&link;
        m.translated[link.material][0]=link.note->title;
        for (auto name:m.translated.at(link.material)) if (!name.empty()) link.words+=" "+SearchText(name);
    }
}
