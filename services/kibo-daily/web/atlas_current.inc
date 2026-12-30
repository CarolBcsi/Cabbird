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
// Only the active link vector participates in search, joins, recommendations,
// vote counts and source counts. Run before any index retains a Link pointer.
inline void SelectCurrent(const Directory& d,Matches& m) {
    using Entry=std::pair<View,View>;
    std::map<Entry,const Object*> covered;
    std::map<int,const Object*> courses;
    std::set<Entry> disputed;
    for (auto& link:m.links) {
        if (!Legacy(link)) continue;
        View lang;
        auto slug=Subject(*link.site,link.page->path,lang);
        Entry key{link.site->key,slug};
        auto* target=LegacyTarget(d,m,link,slug);
        if (target) {
            auto [it,first]=covered.emplace(key,target);
            if (!first && target!=it->second) disputed.insert(key);
        }
        link.historical=true;
    }

    m.materials.clear();
    for (auto& link:m.links) {
        if (!link.historical) continue;
        View lang;
        Entry key{link.site->key,Subject(*link.site,link.page->path,lang)};
        auto keep=covered.find(key);
        if (keep==covered.end() || disputed.contains(key)) {
            ++m.archived;
            // Historical-only objects must not feed the current calculator
            // or make a speculative link to a similarly named live object.
            link.object=nullptr;
            link.words+=" "+SearchText("历史资料 歷史資料 旧版 旧データ CBT");
            continue;
        }
        const auto* obj=keep->second;
        auto address=ReferenceNumber(link.site->origin,link.page->path);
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
    for (auto& link:m.links) if (link.material && link.site->key=="ale")
        m.materials.try_emplace(link.material,&link);
}
