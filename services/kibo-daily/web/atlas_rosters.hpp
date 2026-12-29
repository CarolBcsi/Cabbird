#pragma once

#include <algorithm>
#include <array>
#include <map>
#include <set>
#include <string_view>
#include <string>
#include <vector>

namespace kibo::web::rosters {
using View=std::string_view;
using Three=std::array<int,3>;
using Four=std::array<int,4>;
enum Feature { Teams,Chiyo,Xiaoyu,Start,Pets,PetReview,HeroReview,Summons,Gifts,Other };
struct Article {Feature key;View slug,zh,tw,ja,day;};
inline constexpr Article articles[]{
    {Teams,"team-building-guide","六队的奇波与替补","六隊的奇波與替補","6編成のキボと交代候補","2026-12-01"},
    {Chiyo,"minamoto-chiyo-build-guide","源千代 · 技能、灵子与队友","源千代 · 技能、靈子與隊友","源千代・スキルと編成","2026-12-23"},
    {Xiaoyu,"tushan-xiaoyu-build-guide","涂山小玉 · 风光印记与队友","塗山小玉 · 風光印記與隊友","塗山小玉・風と光の印と編成","2026-12-01"},
    {Start,"beginner-guide","从探索到家园的起步路线","從探索到家園的起步路線","探索からホームまで","2026-11-27"},
    {Pets,"kibo-guide","奇波 · 按定位选因子","奇波 · 按定位選因子","キボの役割別因子","2026-11-27"},
    {PetReview,"kibo-tier-list","开服奇波评价对照","開服奇波評價對照","初期キボ評価の比較","2026-11-27"},
    {HeroReview,"tier-list","开服角色评价对照","開服角色評價對照","初期キャラ評価の比較","2026-12-02"},
    {Summons,"reroll-guide","开局角色与第一队","開局角色與第一隊","序盤の仲間と編成","2026-11-27"},
    {Gifts,"code","开服兑换码 · 按服区核对","開服兌換碼 · 按伺服器核對","初期の交換コードと対象サーバー","2026-11-27"}
};
inline const Article* Find(View path) {
    if (!path.starts_with("blog/azur-promilia-") || !path.ends_with(".html")) return nullptr;
    path.remove_prefix(View("blog/azur-promilia-").size());path.remove_suffix(5);
    for (auto& a:articles) if (a.slug==path) return &a;
    return nullptr;
}
// These are candidate pools from dated guides, not positional recommendations.
// Values are original game IDs. A zero means the source did not specify an option.
struct Sample {
    Three party;
    Four pets{},otherPets{},reserve{};
    Feature article{Other};
};
inline constexpr Sample samples[]{
    {{101010,199008,107002},{},{},{199001,102001}},
    {{109001,108003,107002},{},{},{199001,112002}},
    {{103002,108002,112001},{},{},{101003,108003}},
    {{109002,107003,108002},{},{},{108005,112002}},
    {{101008,112002,199003},{},{},{101007,108005}},
    {{108001,101003,112002},{},{},{101007}},
    {{101010,199008,199001},{500371,500206,500370},{500185},{107002},Teams},
    {{109001,108003,107002},{500166,500168,500537},{500820,500370},{112002},Teams},
    {{103002,101003,199001},{500611,500140,500370},{500246},{108003,112002},Teams},
    {{108001,101003,199001},{500140,500370,500246},{500611},{112002},Teams},
    {{109002,107003,108002},{500026,500098,500370},{500042},{199008},Teams},
    {{101008,101007,108005},{500042,500370},{},{112002},Teams},
    {{104001,112001,101014},{500220,500558},{500355,500639},{108002},Chiyo},
    {{104001,112001,108002},{500220,500558},{500355,500639},{101014},Chiyo},
    {{104001,101014,108002},{500220,500558},{500355,500639},{112001},Chiyo},
    {{101010,199008,107002},{},{},{199001},Xiaoyu},
    {{101010,199008,199001},{},{},{107002},Xiaoyu},
    {{101010,199008,199001},{},{},{},Summons},
    {{109002,107003,108002},{},{},{},Summons}
};
inline constexpr Three factorExamples[][4]={
    {{532047,532048,532049},{533100,533101,533102},{532038,532039,532040},{533085,533086,533087}},
    {{533040,533041,533042},{532068,532069,532070},{533028,533029,533030},{}},
    {{532071,532072,532073},{532080,532081,532082},{},{}},
    {{532095,532096,532097},{532092,532093,532094},{532101,532102,532103},{}}
};
inline constexpr Four firstChoice{101010,109002,107002,101014};
inline constexpr Three chiyoAnima{10164,10086,0};
inline constexpr Three xiaoyuAnima{10083,10084,0};
struct Rank {
    View label;
    std::array<int,8> members;
};
inline constexpr Rank heroRanks[]{
    {"T0",{101010,199001,112002}},{"T0.5",{101014,103002,107002,112001,108002}},
    {"T1",{109001,107003,109002,101008,111001,107001,108005}},
    {"T2",{101003,108001,199008,108003,101007,102001,199003}}
};
inline constexpr Rank petRanks[]{
    {"T0",{500185,500070,500766,500611}},{"T0.5",{500371,500370,500231,500025}},
    {"T1",{500168,500260,500140,500246,500558}},{"T2",{500042,500137,500933,500364}}
};
inline constexpr int Canonical(int id) {return id==199002?199001:id;}
inline Three Sorted(Three ids) {
    for (auto& id:ids) id=Canonical(id);
    std::sort(ids.begin(),ids.end());
    return ids;
}
struct Group {
    Three order{};
    std::set<View> sites;
    std::set<Feature> features;
    std::set<int> pets,otherPets,reserve;
    std::set<int> leads;
    std::set<std::string> unmatched;
    bool archive{};
    bool Includes(int id) const {
        return std::find(order.begin(),order.end(),Canonical(id))!=order.end() ||
            pets.contains(id) || otherPets.contains(id) || reserve.contains(Canonical(id));
    }
};
using Roster=std::map<Three,Group>;
inline Group* Merge(Roster& dst,Three lineup,View site) {
    auto key=Sorted(lineup);
    if (key[0]<=0 || key[0]==key[1] || key[1]==key[2] || site.empty()) return nullptr;
    auto [it,added]=dst.try_emplace(key);
    auto& group=it->second;
    if (added) group.order=lineup;
    group.sites.insert(site);
    if (site=="eog") group.archive=true;
    return &group;
}
inline void Include(Roster& dst,const Sample& s) {
    auto* g=Merge(dst,s.party,s.article==Other?"ggameker":"ldplayer");
    if (!g) return;
    g->features.insert(s.article);
    if (s.article==Teams || s.article==Chiyo || s.article==Xiaoyu) g->leads.insert(s.party[0]);
    for (int id:s.pets) if (id) {g->pets.insert(id);g->otherPets.erase(id);}
    for (int id:s.otherPets) if (id && !g->pets.contains(id)) g->otherPets.insert(id);
    for (int id:s.reserve) if (id && std::find(s.party.begin(),s.party.end(),id)==s.party.end()) g->reserve.insert(id);
}
// Filling a role never assigns an unspecified pet or spirit. Preserve both
// substitutes and any choice made by the player, including the protagonist.
template<class Values>
inline bool Complete(const Values& before,Three team,Values& result) {
    auto key=Sorted(team);
    if (!key.front() || key[0]==key[1] || key[1]==key[2]) return false;
    Three order{0,1,2};
    do {
        auto trial=before;
        bool valid=true;
        for (int i=0;i<3;++i) {
            int id=team[order[i]];
            int& at=trial[3*i];
            if (at && Canonical(at)!=Canonical(id)) {valid=false;break;}
            if (!at) at=id;
        }
        if (valid) {
            if (trial!=before) trial[22]=0;
            result=trial;
            return true;
        }
    } while (std::next_permutation(order.begin(),order.end()));
    return false;
}
} // namespace kibo::web::rosters
