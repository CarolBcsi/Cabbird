// A translated team can disambiguate an alternate spelling, only when
// all three slots agree and two of them already identify the same heroes.
inline const Object* OtherSpelling(const Matches& m,View lineup,View name) {
    struct Pair {View lineup,spelling,other,known;};
    static constexpr Pair examples[]{
        {"Shalle · Abyy · Luruka","Abyy","シャル · アビィ · ルルカ","アビィ"},
        {"ルビーナ · ファリダ · メーツァ","ファリダ","Ruby · Faridah · Metsa","Faridah"},
        {"塗山小玉 · キャスベル · 藍香子","藍香子","Tushan Xiaoyu · Cathbelle · Lan Xiangzi","Lan Xiangzi"}
    };
    for (auto& alias:examples) {
        if (name!=alias.spelling || lineup!=alias.lineup) continue;
        auto hero=m.named.find({"hero",alias.known});
        if (hero==m.named.end() || !hero->second) continue;
        // These two full rows identify a specific pair of published
        // builds. Do not teach a general name resolver the spelling.
        bool original=false,translated=false;
        for (auto& link:m.links) {
            if (link.site->key!="apdb" || !link.note || link.page->topic!="team") continue;
            for (auto& [key,value]:link.note->fields) if (key=="lineup") {
                original|=value==alias.lineup;
                translated|=value==alias.other;
            }
            if (original && translated) return hero->second;
        }
    }
    return nullptr;
}
inline int GuideId(const Matches& index,View book,View word) {
    if (book=="hero" && One(word,{"星臨者","星临者","主角","Starborn"})) return 199001;
    if (auto it=index.named.find({book,word});it!=index.named.end() && it->second) return it->second->id;
    auto it=index.traditional.find({book,Text(word)});
    return it==index.traditional.end()?0:it->second;
}
template<class F>
inline bool GuideWords(View line,F visit) {
    constexpr View sep=" · ";
    while (!line.empty()) {
        auto n=line.find(sep);
        if (!visit(Trim(line.substr(0,n)))) return false;
        if (n==line.npos) break;
        line.remove_prefix(n+sep.size());
    }
    return true;
}
inline void CommunityTeams(Matches& index) {
    using namespace rosters;
    for (auto& [key,item]:index.objects) {
        if (item.name[0].empty() || !One(key.first,{"hero","anima","kibo","factor"})) continue;
        auto alt=Traditional(item.name[0]);
        if (key.first=="factor") {
            for (const auto* text:{&item.name[0],&alt})
                index.factorNames[text->substr(0,text->find("·"))].insert(item.id);
        }
        auto [it,fresh]=index.traditional.emplace(std::pair{key.first,std::move(alt)},item.id);
        if (!fresh && it->second!=item.id) it->second=0;
    }
    auto& roster=index.roster;
    std::set<Feature> live;
    std::map<Feature,Link*> reviews;
    for (auto& row:index.links) {
        auto site=row.site->key;
        const Article* article=site=="ldplayer"?rosters::Find(row.page->path):nullptr;
        if (article) {
            auto& a=*article;
            row.words+=" "+SearchText(a.zh)+" "+SearchText(a.ja)+" "+SearchText(a.tw);
            if (row.note) {
                live.insert(a.key);
                reviews.emplace(a.key,&row);
            }
        }
        if (!row.note) continue;
        bool allGroups=site=="gamsgo" && row.page->topic=="team";
        allGroups|=site=="moligod" || (site=="handbook" && row.page->path.ends_with("/teams/"));
        if (!allGroups && !article && !One(site,{"apdb","eog"})) continue;
        for (auto& [key,line]:row.note->fields) {
            if (!allGroups && key!="lineup" && key!="picks") continue;
            View text=line;
            auto cut=text.find('|');
            auto team=text.substr(0,cut);
            Three ids{};
            int i=0;
            bool valid=GuideWords(team,[&](View word){
                if (i>=3) return false;
                int id=GuideId(index,"hero",word);
                if (!id && site=="apdb") if (auto* hero=OtherSpelling(index,team,word)) id=hero->id;
                ids[i++]=id;
                return id!=0;
            });
            if (!valid || i!=3) continue;
            auto* group=rosters::Merge(roster,ids,site);
            if (!group || !article) continue;
            group->features.insert(article->key);
            if (article->key==Teams || article->key==Chiyo) group->leads.insert(ids[0]);
            if (key=="picks" && cut!=text.npos) {
                GuideWords(text.substr(cut+1),[&](View name){
                    if (int id=GuideId(index,"kibo",name)) group->pets.insert(id);
                    else group->unmatched.emplace(name);
                    return true;
                });
            }
        }
    }
    for (const auto& party:index.publishedTeams) {
        Three ids{party.ids[0],party.ids[1],party.ids[2]};
        auto* group=rosters::Merge(roster,ids,"hohzuki");
        if (group) group->leads.insert(ids[0]);
    }
    for (const auto& s:samples) {
        if (s.article==Other || s.article==Xiaoyu || !live.contains(s.article)) {
            rosters::Include(roster,s); continue;
        }
        // Published trios and Kibo pools take precedence. Only attach manual
        // alternatives to the *same* trio, never a later replacement.
        auto it=roster.find(Sorted(s.party));
        if (it==roster.end() || !it->second.features.contains(s.article)) continue;
        auto copy=s;
        if (s.article==Teams) copy.pets={};
        rosters::Include(roster,copy);
    }
    index.reviews.insert(reviews.begin(),reviews.end());
    for (const auto& [_,group]:roster) {
        for (auto key:group.features) {
            auto found=reviews.find(key);
            if (found==reviews.end()) continue;
            auto attach=[&](View book,int id){
                auto* obj=index.Get(book,id);
                if (obj) found->second->words+=" "+obj->search;
            };
            for (int id:group.order) attach("hero",id);
            for (int id:group.reserve) attach("hero",id);
            for (int id:group.pets) attach("kibo",id);
            for (int id:group.otherPets) attach("kibo",id);
        }
    }
}
