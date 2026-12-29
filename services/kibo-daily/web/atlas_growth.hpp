#pragma once

#include "atlas_library.hpp"

#include <cmath>

namespace kibo::web::growth {
using library::Json;
using library::Text;
using library::View;
using library::detail::Fact;
using library::detail::Positive;
using library::detail::LabelAt;
using atlas::detail::Number;
using atlas::detail::String;
using atlas::detail::Label;

struct Pet {
    std::vector<int> recommended,innate,special,jobs;
    std::vector<Text> stats;
    std::map<int,int> items;
    int gold{};
};
struct Badge {
    Text name,objective,group,category;
    int points{};
    int medal{},target{};
};
struct Outfit {
    Text name;
    int level{};
    std::array<int,5> gear{};
};
struct Volume {
    std::map<int,Pet> pets;
    std::map<int,Badge> badges;
    // Points -> currency namespace ID -> (published name, count).
    std::map<int,std::map<int,std::pair<Text,int>>> prizes;
    std::map<int,std::vector<Outfit>> outfits;
};
struct Book {
    std::array<std::shared_ptr<const Volume>,2> volumes{};
};

inline void to_json(Json& j,const Pet& p) {
    j=Json::array({p.recommended,p.innate,p.special,p.jobs,p.stats,p.items,p.gold});
}
inline void from_json(const Json& j,Pet& p) {
    j.at(0).get_to(p.recommended);j.at(1).get_to(p.innate);j.at(2).get_to(p.special);
    j.at(3).get_to(p.jobs);j.at(4).get_to(p.stats);j.at(5).get_to(p.items);j.at(6).get_to(p.gold);
}
inline void to_json(Json& j,const Badge& b) {
    j=Json::array({b.name,b.objective,b.group,b.category,b.points});
    if (b.medal) j.push_back({b.medal,b.target});
}
inline void from_json(const Json& j,Badge& b) {
    j.at(0).get_to(b.name);j.at(1).get_to(b.objective);j.at(2).get_to(b.group);
    j.at(3).get_to(b.category);j.at(4).get_to(b.points);
    b.medal=0;b.target=0;
    if (j.size()>5) {
        const auto& data=j.at(5);
        if (j.size()!=6 || !data.is_array() || data.size()!=2 || !data.at(0).is_number_integer() ||
            !data.at(1).is_number_integer() || data.at(0)<1 || data.at(0)>3 || data.at(1)<1 || data.at(1)>999999999) {
            b.medal=-1;
            return;
        }
        data.at(0).get_to(b.medal);
        data.at(1).get_to(b.target);
    }
}
inline void to_json(Json& j,const Outfit& o) { j=Json::array({o.name,o.level,o.gear}); }
inline void from_json(const Json& j,Outfit& o) {
    j.at(0).get_to(o.name);j.at(1).get_to(o.level);j.at(2).get_to(o.gear);
}
inline bool ValidPrizes(const Volume&);
inline bool Sane(const Volume& v) {
    if (!ValidPrizes(v)) return false;
    if (v.pets.size()<200 || v.pets.size()>4096 || v.badges.size()<400 || v.badges.size()>8192 ||
        v.outfits.size()<20 || v.outfits.size()>512) return false;
    auto valid=[](int n){return n>0 && n<=999999999;};
    for (const auto& [id,p]:v.pets) {
        if (!valid(id) || p.stats.size()>16 || p.items.size()>32 || p.gold<0) return false;
        for (const auto& s:p.stats) if (!Label(s)) return false;
        for (const auto& [k,n]:p.items) if (!valid(k) || !valid(n)) return false;
        for (auto numbers:{&p.innate,&p.recommended,&p.special,&p.jobs})
            if (numbers->size()>160 || !std::all_of(numbers->begin(),numbers->end(),valid)) return false;
    }
    const bool detailed=!v.badges.empty() && v.badges.begin()->second.medal>0;
    for (const auto& [id,b]:v.badges)
        if (detailed!=(b.medal>0) || !valid(id) || !Label(b.name) || !Label(b.group) || !Label(b.category) || b.objective.empty() ||
            !library::detail::Plain(b.objective,512) || b.points<0 || b.points>10000 ||
            b.medal<0 || b.medal>3 || b.target<0 || b.target>999999999 || (b.medal==0)!=(b.target==0)) return false;
    for (const auto& [id,rows]:v.outfits) {
        if (!valid(id) || rows.empty() || rows.size()>100) return false;
        for (const auto& row:rows)
            if (row.level<0 || row.level>1000 || !Label(row.name) ||
                !std::all_of(row.gear.begin(),row.gear.end(),valid)) return false;
    }
    return true;
}

inline bool HasMedals(const Volume& v) {
    return !v.badges.empty() && std::all_of(v.badges.begin(),v.badges.end(),
        [](const auto& e){return e.second.medal>0 && e.second.target>0;});
}
// Rank is an independent published field. For example, #4030010 is a
// bronze worth five points. The threshold is a parameter, not progress.
inline bool Medals(Volume& v,const Json& badges,const char* lang) {
    const auto& rows=badges.at("rows");
    if (rows.size()!=v.badges.size()) return false;
    const auto& terms=badges.at("texts").at(lang);
    std::set<int> ids;
    for (const auto& row:rows) {
        int id=Number(row.at("id"));
        auto found=v.badges.find(id);
        if (found==v.badges.end() || !ids.insert(id).second) return false;
        auto& badge=found->second;
        if (badge.name!=LabelAt(terms,row.at("achiName")) || badge.points!=Number(row.at("achPoint")) ||
            badge.objective!=LabelAt(terms,row.at("achiDesc"))) return false;
        badge.medal=Number(row.at("achiLevel"));
        badge.target=Number(row.at("param"));
        if (badge.medal<1 || badge.medal>3 || badge.target<1 || badge.target>999999999) return false;
    }
    return true;
}

template<class Function>
inline bool Each(View raw,Function fn) {
    if (raw.empty() || raw=="0") return true;
    if (raw.size()>4096) return false;
    for (;;) {
        auto at=raw.find('|');
        if (!fn(raw.substr(0,at))) return false;
        if (at==raw.npos) break;
        raw.remove_prefix(at+1);
    }
    return true;
}

inline bool ValidPrizes(const Volume& v) {
    if (v.prizes.empty()) return true; // older caches, supplemented in the background
    if (v.prizes.size()<12 || v.prizes.size()>128) return false;
    for (const auto& [points,items]:v.prizes) {
        if (points<=0 || points>1000000 || items.empty() || items.size()>16) return false;
        for (const auto& [id,item]:items)
            if (id<=0 || id>999999999 || !Label(item.first) || item.second<=0 || item.second>999999999)
                return false;
    }
    return true;
}
inline bool ReadPrizes(Volume& volume,const Json& awards,const Json& currencies,const char* lang) {
    std::map<int,Text> labels;
    for (auto& r:currencies.at("rows"))
        labels.emplace(Number(r.at("id")),LabelAt(currencies.at("texts").at(lang),r.at("name")));
    for (auto& r:awards.at("rows")) {
        const auto threshold=Number(r.at("achiPoint"));
        if (threshold<=0 || volume.prizes.contains(threshold)) return false;
        auto& set=volume.prizes[threshold];
        if (!Each(String(r.at("reward")),[&](View term) {
            if (!term.starts_with("10#")) return false;
            term.remove_prefix(3);
            auto hash=term.find('#');
            if (hash==term.npos) return false;
            auto id=Positive(term.substr(0,hash)),n=Positive(term.substr(hash+1));
            return n && labels.contains(id) && set.emplace(id,std::pair{labels.at(id),n}).second;
        })) return false;
    }
    return !volume.prizes.empty() && ValidPrizes(volume);
}

template<class Fetch>
inline bool Update(Book& book,bool jp,Fetch&& fetch,std::stop_token stop) {
    auto lang=jp ? "ja-JP" : "zh-CN";
    auto table=[&](View name){return atlas::detail::Table(fetch(name),name);};
    auto fresh=std::make_shared<Volume>();
    try {
        if (stop.stop_requested()) return false;
        {
            const auto stats=table("pet_learningenum");
            std::map<int,Text> names;
            for (const auto& item:stats.at("rows"))
                names.emplace(Number(item.at("attributeEnum")),LabelAt(stats.at("texts").at(lang),item.at("name")));
            const auto doc=table("pet");
            for (const auto& row:doc.at("rows")) {
                const auto id=Number(row.at("id"));
                if (fresh->pets.contains(id)) return false;
                auto& pet=fresh->pets[id];
                auto collect=[&](const char* key,std::vector<int>& ids){
                    return Each(String(row.at(key)),[&](View s){ids.push_back(Positive(s));return ids.back()>0;});
                };
                if (!collect("dnaRecommend",pet.recommended) || !collect("petTalentDna",pet.innate) ||
                    !collect("specialDna",pet.special)) return false;
                if (!Each(String(row.at("attrRecommend")),[&](View s){
                    auto it=names.find(Positive(s));
                    if (it!=names.end()) pet.stats.push_back(it->second);
                    else if (Positive(s)) pet.stats.push_back("#"+Text(s));
                    else return false;
                    return true;
                })) return false;
            }
        }
        {
            const auto ranks=table("pet_rank");
            for (const auto& row:ranks.at("rows")) {
                auto it=fresh->pets.find(Number(row.at("petId")));
                if (it==fresh->pets.end()) continue;
                auto& pet=it->second;
                pet.gold=Number(row.at("rankBreakthroughCoin"));
                if (!Each(String(row.at("rankBreakthroughItem")),[&](View part){
                    if (!part.starts_with("3#")) return false;
                    part.remove_prefix(2);
                    auto marker=part.find('#');
                    return marker!=part.npos &&
                        pet.items.emplace(Positive(part.substr(0,marker)),Positive(part.substr(marker+1))).second;
                })) return false;
            }
            const auto work=table("pet_home_talent");
            for (const auto& row:work.at("rows")) {
                auto it=fresh->pets.find(Number(row.at("id")));
                if (it==fresh->pets.end()) continue;
                if (!Each(String(row.at("talentGroupId")),[&](View s){
                    const auto group=Positive(s.substr(0,s.find('#')));
                    if (!group) return false;
                    it->second.jobs.push_back(group);
                    return true;
                })) return false;
            }
        }
        if (stop.stop_requested()) return false;
        {
            if (!ReadPrizes(*fresh,table("achievement_award"),table("currency"),lang)) return false;
            const auto groups=table("achievement_group"),badges=table("achievement");
            std::map<int,std::pair<int,Text>> labels;
            for (const auto& row:groups.at("rows")) {
                auto parent=Number(row.at("achiGroupId"));
                auto name=LabelAt(groups.at("texts").at(lang),row.at("achiName"));
                labels.emplace(Number(row.at("id")),std::pair{parent,std::move(name)});
            }
            for (const auto& row:badges.at("rows")) {
                const auto& terms=badges.at("texts").at(lang);
                const auto group=labels.find(Number(row.at("groupId")));
                if (group==labels.end()) return false;
                const auto parent=labels.find(group->second.first);
                Badge b{LabelAt(terms,row.at("achiName")),LabelAt(terms,row.at("achiDesc")),group->second.second,
                        parent==labels.end() ? group->second.second : parent->second.second,Number(row.at("achPoint"))};
                if (!fresh->badges.emplace(Number(row.at("id")),std::move(b)).second) return false;
            }
            if (!Medals(*fresh,badges,lang)) return false;
        }
        {
            const auto gear=table("accessory_recommend");
            for (const auto& row:gear.at("rows")) {
                Outfit o;
                o.name=LabelAt(gear.at("texts").at(lang),row.at("caseName"));
                o.level=Number(row.at("lv"));
                for (unsigned i=0;i<o.gear.size();++i) o.gear[i]=Number(row.at("recommend"+std::to_string(i+1)));
                fresh->outfits[Number(row.at("heroId"))].push_back(std::move(o));
            }
        }
    } catch (const Json::exception&) { return false; }
    const auto& old=book.volumes[jp];
    if (stop.stop_requested() || !Sane(*fresh) || (old && (fresh->badges.size()<old->badges.size() ||
        fresh->pets.size()<old->pets.size() || fresh->outfits.size()<old->outfits.size()))) return false;
    book.volumes[jp]=std::move(fresh);
    return true;
}

inline Json Save(const Book& book) {
    auto x=Json::array();
    for (const auto& entry:book.volumes)
        x.push_back(entry ? Json::array({entry->pets,entry->badges,entry->outfits,entry->prizes}) : Json{});
    return x;
}
inline bool Restore(Book& book,const Json& source) {
    if (!source.is_array() || source.size()!=2) return false;
    Book restored;
    try {
        for (bool jp:{false,true}) {
            const auto& j=source.at(static_cast<unsigned>(jp));
            if (j.is_null()) continue;
            auto row=std::make_shared<Volume>();
            j.at(0).get_to(row->pets);
            j.at(1).get_to(row->badges);
            j.at(2).get_to(row->outfits);
            if (j.size()>3) j.at(3).get_to(row->prizes);
            if (!Sane(*row)) return false;
            restored.volumes[jp]=std::move(row);
        }
    } catch (const Json::exception&) { return false; }
    book=std::move(restored);
    return true;
}
} // namespace kibo::web::growth
