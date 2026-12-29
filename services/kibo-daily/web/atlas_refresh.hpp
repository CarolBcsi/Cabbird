#pragma once

#include "guide.hpp"
#include "atlas_projection.hpp"
#include "atlas_battle_read.hpp"
#include "atlas_explore_read.hpp"
#include "atlas_tactics_read.hpp"
#include "atlas_journey_read.hpp"
#include "atlas_fieldbook_read.hpp"
#include "atlas_workshop_read.hpp"
#include "atlas_handbook_read.hpp"
#include "atlas_life_read.hpp"

#include <chrono>
#include <iostream>
#include <stop_token>

namespace kibo::web::guide {

inline void SaveCatalog(Value& cache,const Directory& d) {
    cache["pets"]=atlas::SavePets(d.pets);
    cache["cast"]=heroes::Save(d.heroes);
    cache["library"]=library::Save(d.library);
    cache["growth"]=growth::Save(d.growth);
    cache["handbooks"]=handbook::Save(d.handbooks);
    cache["lifeGuide"]=life::Save(d.lifeGuide);
    cache["field"]=world::Save(d.world);
    cache["maps"]=explore::Save(d.maps);
    cache["honors"]=honors::Save(d.honors);
    cache["tactics"]=tactics::Save(d.tactics);
    cache["battles"]=battle::Save(d.battles);
    cache["fieldbooks"]=fieldbook::Save(d.fieldbooks);
    cache["journey"]=journey::Save(d.journey);
    cache["hub"]=workshop::read::Save(d.workshop);
    auto& versions=cache["catalogVersions"]=Value::array();
    for (const auto& r : d.revisions) versions.push_back(Value::array({r.version,r.downloaded}));
}

inline bool RestoreCatalog(Directory& d,const Value& cache) {
    const bool pets=cache.contains("pets") && atlas::ReadPets(d.pets,cache.at("pets"));
    const bool cast=cache.contains("cast") && heroes::Restore(d.heroes,cache.at("cast"));
    const bool books=cache.contains("library") && library::Restore(d.library,cache.at("library"));
    const bool growths=cache.contains("growth") && growth::Restore(d.growth,cache.at("growth"));
    if (cache.contains("handbooks")) handbook::Restore(d.handbooks,cache.at("handbooks"));
    if (cache.contains("lifeGuide")) life::Restore(d.lifeGuide,cache.at("lifeGuide"));
    if (cache.contains("honors")) honors::Restore(d.honors,cache.at("honors"));
    if (cache.contains("battles")) battle::Restore(d.battles,cache.at("battles"));
    if (cache.contains("fieldbooks")) fieldbook::Restore(d.fieldbooks,cache.at("fieldbooks"));
    const bool plans=cache.contains("tactics") && tactics::Restore(d.tactics,cache.at("tactics"));
    if (cache.contains("hub")) workshop::read::Restore(d.workshop,d.library,cache.at("hub"));
    const bool paths=cache.contains("journey") && journey::Restore(d.journey,cache.at("journey"),codes::detail::Now());
    if (cache.contains("maps")) explore::Restore(d.maps,cache.at("maps"),codes::detail::Now());
    const bool spots=cache.contains("field") && world::Restore(d.world,cache.at("field"));
    if (!growths || !d.growth.volumes[0] || !d.growth.volumes[1] || !books || !pets || !cast || !d.pets.cn || !d.pets.jp || !d.heroes.cn || !d.heroes.jp) return false;
    try {
        const auto& versions=cache.at("catalogVersions");
        if (!versions.is_array() || versions.size()!=2) return false;
        for (const auto& shelf:d.library.game)
            for (const auto& source:shelf) if (!source) return false;
        auto revisions=d.revisions;
        for (std::size_t i=0;i<revisions.size();++i) {
            const auto& v=versions.at(i);
            if (!v.is_array() || v.size()!=2 || !v[0].is_number_integer() || !v[1].is_number_integer()) return false;
            v[0].get_to(revisions[i].version);
            v[1].get_to(revisions[i].downloaded);
            if (revisions[i].version<1 || revisions[i].version>999999999 ||
                revisions[i].downloaded<=0 || revisions[i].downloaded>codes::detail::Now()) return false;
        }
        d.revisions=revisions;
    } catch (const Value::exception&) { return false; }
    return spots && plans && d.workshop.Ready() && paths;
}

// The JP default and raw tables can be on different revisions. The latter
// is the edition used by the table publisher for its downloadable labels.
inline int TableVersion(std::string_view input,std::string_view region) {
    if (input.empty() || input.size()>4096) return 0;
    const auto doc=Value::parse(input,nullptr,false);
    try {
        if (doc.at("region").get_ref<const std::string&>()!=region) return 0;
        const auto& version=doc.at("resource_versions").at("raw_base_package");
        if (!version.is_string()) return 0;
        const auto& value=version.get_ref<const std::string&>();
        if (value.empty() || value.size()>9 || value.find_first_not_of("0123456789")!=value.npos) return 0;
        int n=0;
        for (char c:value) n=n*10+c-'0';
        return n;
    } catch (const Value::exception&) { return 0; }
}

inline bool MissingDetails(const Directory& d,bool jp) {
    const auto& eggs=d.library.game[jp][library::Egg];
    const auto& growths=d.growth.volumes[jp];
    return !eggs || !eggs->hatch || eggs->hatch->rules.empty() || !growths || growths->prizes.empty() ||
        !growth::HasMedals(*growths) || !d.battles[jp] || !d.handbooks[jp] || !d.lifeGuide[jp] ||
        d.lifeGuide[jp]->version!=d.revisions[jp].version;
}

// Add newly supported details to a still-current volume without repeating
// the full crawl. The original snapshot remains readable until validated.
template<class Load>
inline bool ExtendDetails(Directory& d,bool jp,Load& load) {
    auto& eggs=d.library.game[jp][library::Egg];
    auto& growths=d.growth.volumes[jp];
    if (!eggs || !growths) return false;
    auto get=[&](std::string_view key) {return atlas::detail::Table(load(key),key);};
    const auto* lang=jp ? "ja-JP" : "zh-CN";
    try {
        if (!eggs->hatch || eggs->hatch->rules.empty()) {
            auto copy=std::make_shared<library::Source>(*eggs);
            const auto data=get("pet_egg");
            if (data.at("rows").size()!=copy->rows.size()) return false;
            for (auto& r:data.at("rows")) {
                const int id=atlas::detail::Number(r.at("id"));
                auto it=copy->rows.find(id);
                if (it==copy->rows.end()) return false;
                const auto& labels=data.at("texts").at(lang);
                if (library::detail::LabelAt(labels,r.at("name"))!=it->second.name) return false;
                it->second.effect=library::detail::LabelAt(labels,r.at("desc"));
                if (!library::detail::Valid(it->second)) return false;
            }
            auto members=get("egg_poolitem");
            if (!library::detail::EggPools(*copy,data,members,get("egg_pooltype"),get("egg_affix"),lang) ||
                !library::detail::EggRules(*copy,data,members,get)) return false;
            for (const auto& [id,row]:copy->rows)
                if (row.pool!=eggs->rows.at(id).pool) return false;
            eggs=std::move(copy);
        }
        if (!growth::HasMedals(*growths)) {
            auto copy=std::make_shared<growth::Volume>(*growths);
            if (!growth::Medals(*copy,get("achievement"),lang)) return false;
            growths=std::move(copy);
        }
        if (growths->prizes.empty()) {
            auto copy=std::make_shared<growth::Volume>(*growths);
            if (!growth::ReadPrizes(*copy,get("achievement_award"),get("currency"),lang)) return false;
            growths=std::move(copy);
        }
    } catch (const Value::exception&) { return false; }
    const bool battleReady=d.battles[jp] || battle::Update(d.battles,jp,load);
    const bool guideReady=d.handbooks[jp] || handbook::Update(d.handbooks,jp,load);
    return battleReady && guideReady;
}

// Tables form one coherent revision per region. Keep cold-start labels even
// when one independent module is missing. On subsequent updates, don't
// replace a complete revision with a mixture of older and newer tables.
template<class Fetcher>
inline void RefreshTables(Directory& d,bool japanese,Fetcher& fetch,std::stop_token stop) {
    const std::string region=japanese ? "jp" : "cn";
    const auto* dir=japanese ? "JP" : "CN";
    const auto base=std::string("https://raw.githubusercontent.com/X-Zero-L/AzurPromiliaData/main/")+dir+"/";
    const auto& revision=d.revisions[japanese];
    const auto now=codes::detail::Now();
    const auto version=TableVersion(fetch((base+"version.json").c_str(),4000L,4096),dir);
    if (stop.stop_requested() || !version || version<revision.version) return;
    const bool same=version>0 && revision.version==version && now>=revision.downloaded &&
                    now-revision.downloaded<7*86400;
    const auto& manual=d.lifeGuide[japanese];
    const bool needManual=!manual || manual->version!=version ||
                          manual->downloaded>now || now-manual->downloaded>=7*86400;
    if (same && !needManual && !MissingDetails(d,japanese)) return;

    auto load=[&](std::string_view table) {
        if (stop.stop_requested()) return std::string{};
        const bool large=table=="skill_level" || table=="template_value";
        auto url=base+"tables/"+std::string(table)+".json";
        return fetch(url.c_str(),large ? 18000L : 9000L,(large ? 10 : 3)*1024*1024);
    };
    Directory next=d;
    auto refreshManual=[&](auto& read){
        if (!needManual || stop.stop_requested()) return;
        if (!life::Update(next.lifeGuide,japanese,version,now,read)) {
            std::cerr<<"Catalog "<<dir<<": retaining previous life guide.\n";
            return;
        }
        const auto& book=*next.lifeGuide[japanese];
        std::cerr<<"Catalog "<<dir<<": life guide "<<book.records.size()<<" entries, "
                 <<book.formulas.size()<<" recipes.\n";
    };
    if (same) {
        const bool ok=ExtendDetails(next,japanese,load);
        refreshManual(load);
        if (!stop.stop_requested() && TableVersion(fetch((base+"version.json").c_str(),4000L,4096),dir)==version) {
            d=std::move(next);
            std::cerr<<"Catalog "<<dir<<(ok ? ": added regional details.\n" : ": retaining unavailable details.\n");
        }
        return;
    }
    const auto pet=load("pet"),hero=load("hero"),soul=load("soulessence"),egg=load("pet_egg");
    const auto skill=load("skill"),items=load("common_item");
    // Shared dictionary bodies are held only for this region. Both
    // consumers discard all irrelevant skill rows while parsing.
    const auto levels=load("skill_level"),labor=load("home_labor_type");
    const auto ranks=load("pet_rank"),jobs=load("pet_home_talent");
    auto table=[&](std::string_view key) -> std::string {
        if (key=="hero") return hero;
        if (key=="soulessence") return soul;
        if (key=="pet") return pet;
        if (key=="pet_rank") return ranks;
        if (key=="pet_home_talent") return jobs;
        if (key=="skill_level") return levels;
        if (key=="home_labor_type") return labor;
        if (key=="skill") return skill;
        if (key=="common_item") return items;
        if (key=="pet_egg") return egg;
        return load(key);
    };
    bool labels=UpdatePools(next,region,load("gacha"));
    labels&=UpdateSubjects(next,Subject::Kibo,"pet",japanese,pet);
    labels&=UpdateSubjects(next,Subject::Egg,"pet_egg",japanese,egg);
    labels&=UpdateSubjects(next,Subject::Hero,"hero",japanese,hero);
    labels&=UpdateSubjects(next,Subject::Anima,"soulessence",japanese,soul);
    const bool pets=atlas::UpdatePets(next.pets,japanese,pet,table);
    const bool cast=heroes::Update(next.heroes,region,hero,soul,skill,
        [&](std::string_view,const char* key) { return table(key); },stop);
    const bool books=library::Update(next.library,japanese,table,stop);
    if (stop.stop_requested()) return;
    const bool growths=growth::Update(next.growth,japanese,table,stop);
    if (stop.stop_requested()) return;
    const bool fighters=battle::Update(next.battles,japanese,table);
    if (stop.stop_requested()) return;
    const bool manuals=handbook::Update(next.handbooks,japanese,table);
    refreshManual(table);
    if (stop.stop_requested() || TableVersion(fetch((base+"version.json").c_str(),4000L,4096),dir)!=version)
        return;
    if (labels && pets && cast && books && growths && (fighters || !d.battles[japanese]) &&
        (manuals || !d.handbooks[japanese])) {
        next.revisions[japanese]={version,now};
    } else {
        std::cerr<<"Catalog "<<dir<<": incomplete update (labels="<<labels<<", kibo="<<pets
                 <<", heroes="<<cast<<", books="<<books<<", growth="<<growths<<", battle="<<fighters<<", guides="<<manuals<<", version="<<version<<").\n";
        if (revision.version) return;
    }
    d=std::move(next);
}

template<class Fetcher>
inline void RefreshField(Directory& d,Fetcher& fetch,std::stop_token stop) {
    projection::Tables projection(fetch,stop);
    if (!world::Update(d.world,projection) && !stop.stop_requested())
        std::cerr<<"Catalog: keeping the previous locations.\n";
}

template<class Fetcher,class Publish=journey::read::NoCheckpoint>
inline void RefreshCatalog(Directory& d,Fetcher&& fetch,std::stop_token stop,Publish checkpoint={}) {
    constexpr std::pair<std::string_view,const char*> sources[]{
        {"zh-cn","https://azurpromiliawiki.net/zh-cn/kibo/"},
        {"ja","https://azurpromiliawiki.net/ja/kibo/"},
        {"ennead",fieldbook::pages[1]},
        {"bwiki","https://wiki.biligame.com/ap/%E5%A5%87%E6%B3%A2%E4%B8%80%E8%A7%88"},
        {"zh-tw","https://azurpromiliawiki.net/zh-tw/kibo/"},
        {"en","https://azurpromiliawiki.net/en/kibo/"},
        {"ennead-en",fieldbook::pages[0]}
    };
    for (const auto& [key,url]:sources) {
        if (stop.stop_requested()) return;
        const auto html=fetch(url,7000L,4*1024*1024);
        if ((key=="ennead" || key=="ennead-en") && !fieldbook::Update(d.fieldbooks,key=="ennead",html))
            std::cerr<<"Catalog: retaining previous Kibo measurements for "<<key<<".\n";
        if (!atlas::UpdatePetLinks(d.pets,key,html)) {
            std::cerr<<"Catalog: retaining previous Kibo articles for "<<key<<".\n";
            continue;
        }
        if (key=="zh-cn" || key=="ja") UpdateWiki(d,html,key=="ja");
        else if (key=="ennead") UpdateJapanese(d,html);
        else if (key=="bwiki") UpdateChinese(d,html);
    }
    for (bool jp : {true,false}) {
        if (stop.stop_requested()) return;
        RefreshTables(d,jp,fetch,stop);
    }
    heroes::Refresh(d.heroes,fetch,stop);
    library::Refresh(d.library,fetch,stop);
    workshop::read::Refresh(d.workshop,d.library,fetch,stop);
    honors::Refresh(d.honors,d.growth,fetch,stop);
    RefreshField(d,fetch,stop);
    tactics::read::Refresh(d.tactics,d.heroes,d.pets,fetch,stop);
    if (stop.stop_requested()) return;
    checkpoint();
    journey::read::Refresh(d.journey,fetch,stop,codes::detail::Now(),checkpoint);
}

} // namespace kibo::web::guide
