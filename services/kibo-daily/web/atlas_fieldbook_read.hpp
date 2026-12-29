#pragma once

#include "atlas_fieldbook.hpp"
#include "atlas_journey_read.hpp"

namespace kibo::web::fieldbook {
inline constexpr std::array pages{"https://promilia.ennead.cc/kibo","https://promilia.ennead.cc/ja/kibo"};

// Reuse the very same public catalogue response as the article links.
// Cost, display speeds and work ranges are editorial data and must never
// overwrite a regional table, a captured pet or the player's observations.
inline bool Update(Book& all,bool jp,View html) {
    try {
        auto start=html.find("{&quot;kibo&quot;:[1,");
        if (start==View::npos) return false;
        auto stop=html.find('"',start);
        if (stop==View::npos || stop-start>4*1024*1024) return false;
        const auto doc=Json::parse(atlas::detail::Decode(html.substr(start,stop-start)),nullptr,false);
        using journey::read::Unwrap;
        if (!doc.is_object() || Unwrap(doc.at("locale"))!=(jp?"ja":"en")) return false;
        auto a=std::make_shared<Album>();
        auto load=[&](Table t,const Json& fields) {
            if (!fields.is_array() || fields.size()>4096) return false;
            for (auto& row:fields)
                if (!a->terms[t].emplace(row.at("id").get<int>(),row.at("name").get<Text>()).second) return false;
            return true;
        };
        const auto terms=Unwrap(doc.at("lookups"));
        if (!load(Movement,Unwrap(doc.at("movements"))) || !load(Place,Unwrap(doc.at("maps"))) ||
            !load(Family,terms.at("races")) || !load(Factor,terms.at("factorFamilies")) ||
            !load(Size,terms.at("sizes")) || !load(Job,terms.at("workTypes")) ||
            !load(Element,terms.at("elements"))) return false;
        const auto& pets=doc.at("kibo").at(1);
        if (!pets.is_array() || pets.size()>4096) return false;
        for (auto& encoded:pets) {
            const auto r=Unwrap(encoded);
            if (!r.at("inCodex").get<bool>()) continue;
            Entry p;
            r.at("codexLabel").get_to(p.number);r.at("name").get_to(p.name);
            r.at("duelCost").get_to(p.fee);r.at("classId").get_to(p.race);
            if (!r.at("familyId").is_null()) r.at("familyId").get_to(p.branch);
            r.at("rarity").get_to(p.rarity);r.at("farmSize").get_to(p.size);
            r.at("farmRecommended").get_to(p.recommended);r.at("workFixed").get_to(p.fixedWork);
            r.at("hasSkin").get_to(p.skin);r.at("special").get_to(p.special);r.at("hasVariant").get_to(p.variant);
            r.at("elements").get_to(p.elements);r.at("movement").get_to(p.movement);r.at("maps").get_to(p.maps);
            r.at("innateFamilies").get_to(p.inborn);r.at("shiningFamilies").get_to(p.shining);
            const auto& ride=r.at("mountSpeed");
            if (!ride.is_null()) {
                ride.at("fixed").get_to(p.fixedSpeed);
                auto range=[](const Json& v)->Range {
                    return {v.at("base").get<int>(),v.at("min").get<int>(),v.at("max").get<int>()};
                };
                p.base=range(ride.at("raw"));p.shown=range(ride.at("shown"));
            }
            for (auto& work:r.at("work")) {
                std::array<int,2> span{work.at("min").get<int>(),work.at("max").get<int>()};
                if (!p.work.emplace(work.at("workType").get<int>(),span).second) return false;
            }
            if (!a->pets.emplace(r.at("id").get<int>(),std::move(p)).second) return false;
        }
        if (!Valid(*a) || (all[jp] && a->pets.size()*10<all[jp]->pets.size()*9)) return false;
        all[jp]=std::move(a);
        return true;
    } catch (const Json::exception&) {return false;}
}
} // namespace kibo::web::fieldbook
