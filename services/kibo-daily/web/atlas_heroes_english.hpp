#pragma once

#include "atlas_heroes_en_data.hpp"

namespace kibo::web::heroes::detail {
inline View Between(View text,View begin,View end);
inline Text Unpack(View raw);
inline int Build(View html) {
    auto version=Number(Between(html,"props=\"{&quot;build&quot;:[0,&quot;","&quot;"));
    return std::max(0,version);
}

inline Text EnglishUrl(int id,View slug) {
    if (!Id(id) || !Slug(slug)) return {};
    return Text("https://promilia.ennead.cc/")+(Anima(id) ? "anima/" : "characters/")+Text(slug);
}
inline bool Numeric(View text) {
    return !text.empty() && text.size()<=96 && text.find_first_of("0123456789")!=View::npos &&
        text.find_first_not_of("0123456789.,% /+-")==View::npos;
}
inline bool Sane(const English& data,int id) {
    if (!Id(id) || !Slug(data.slug) || data.build<=0 || data.build>999999999 ||
        data.read<=0 || data.read>Now() || !data.skills.is_array() ||
        data.skills.size()<(Anima(id) ? 1u : 4u) || data.skills.size()>16 ||
        !data.stats.is_array() || data.stats.empty() || data.stats.size()>16 ||
        !data.breaks.is_array() || data.breaks.size()>24) return false;
    std::set<int> seen;
    for (const auto& row : data.skills) {
        if (!row.is_array() || row.size()!=12) return false;
        for (int f : {0,4,5,6,7,8,9}) {
            auto& num=row.at(f);
            if (!num.is_number_integer() || num<0 || num>999999999) return false;
        }
        int skill=row.at(0).get<int>();
        if ((Anima(id) ? skill!=0 : skill/100!=id) || !seen.insert(skill).second) return false;
        auto& name=row.at(1).get_ref<const Text&>();
        if (name.empty() || !Label(name) || !Label(row.at(2).get_ref<const Text&>()) ||
            SkillAsset(Anima(id),row.at(3).get_ref<const Text&>()).empty() || row.at(4)<1 || row.at(4)>100) return false;
        for (int f : {10,11}) {
            auto& value=row.at(f).get_ref<const Text&>();
            if (!value.empty() && !Numeric(value)) return false;
        }
    }
    for (const auto& row : data.stats) {
        if (!row.is_array() || row.size()!=5 || !row.at(3).is_number_integer() || row.at(3)<1 ||
            row.at(3)>500 || !row.at(4).is_boolean() || !Label(row.at(0).get_ref<const Text&>()) ||
            !Numeric(row.at(1).get_ref<const Text&>()) || !Numeric(row.at(2).get_ref<const Text&>())) return false;
    }
    for (const auto& row : data.breaks) {
        if (!row.is_array() || row.size()!=4) return false;
        for (const auto& field : row)
            if (field!="—" && !Numeric(field.get_ref<const Text&>())) return false;
    }
    return !Anima(id) || !data.breaks.empty();
}

inline Text Parameters(const Json& grade) {
    Text out;
    for (const auto& paragraph : grade.at(1)) {
        for (const auto& span : paragraph.at(1)) {
            auto& chunk=span.at(1);
            auto& value=chunk.at("text").at(1).get_ref<const Text&>();
            if (chunk.at("color").at(1).is_null() && !chunk.at("bold").at(1).get<bool>()) continue;
            if (Numeric(value)) Append(out,value," / ");
        }
    }
    return out;
}

// Read only the data islands carrying labels and numeric facts. Descriptive prose,
// scripts, arbitrary URLs and translation guesses have no place in this index.
inline bool ReadEnglish(English& page,int id,View slug,View html) {
    if (html.empty() || html.size()>768*1024 || !Id(id) || !Slug(slug) ||
        Between(html,"rel=\"canonical\" href=\"","\"")!=EnglishUrl(id,slug)) return false;
    page.build=Build(html);
    page.read=Now();
    page.slug=slug;
    const bool anima=Anima(id);
    try {
        auto props=html;
        for (int i=0;i<96;++i) {
            auto start=props.find("props=\"{");
            if (start==View::npos) break;
            props.remove_prefix(start+7);
            auto end=props.find('"');
            if (end==View::npos) return false;
            auto data=props.substr(0,end);
            props.remove_prefix(end+1);
            bool skill=data.starts_with(anima ? "{&quot;name&quot;:" : "{&quot;id&quot;:");
            bool stats=data.starts_with(anima ? "{&quot;rows&quot;:" : "{&quot;columns&quot;:");
            if (!stats && !skill) continue;
            auto doc=Json::parse(Unpack(data),nullptr,false);
            if (!doc.is_object()) return false;
            if (!doc.contains("locale") || doc.at("locale").at(1)!="en") continue;
            auto get=[&](const char* name)->const Json& { return doc.at(name).at(1); };
            if (stats && anima) {
                for (auto& item : get("rows")) {
                    const auto& row=item.at(1);
                    auto& values=row.at("values").at(1);
                    if (!values.is_array() || values.empty()) return false;
                    page.stats.push_back(Json::array({row.at("label").at(1),values.front().at(1),
                        values.back().at(1),values.size(),false}));
                }
            } else if (stats) {
                const auto& levels=get("levels");
                if (!levels.is_array() || levels.empty()) return false;
                std::size_t k=0;
                for (auto& item : get("columns")) {
                    const auto& col=item.at(1);
                    if (!col.at("ratio").at(1).get<bool>()) {
                        page.stats.push_back(Json::array({col.at("label").at(1),levels.front().at(1).at(k).at(1).dump(),
                            levels.back().at(1).at(k).at(1).dump(),levels.size(),col.at("inferred").at(1)}));
                    }
                    ++k;
                }
                for (auto& item : get("fixed")) {
                    auto& row=item.at(1);
                    page.stats.push_back(Json::array({row.at("label").at(1),row.at("text").at(1),
                        row.at("text").at(1),1,false}));
                }
            } else if (doc.contains(anima ? "stars" : "levels") && doc.contains("icon")) {
                auto& values=get(anima ? "stars" : "levels");
                if (!values.is_array() || values.empty()) return false;
                int skillId=0, unlock=0, seconds=0, charges=0, grade=0, after=0;
                Text category,low,high;
                if (anima) {
                    if (get("appliesTo").is_object()) category=get("appliesTo").at("name").at(1).get<Text>();
                    low=Parameters(values.front());
                    high=Parameters(values.back());
                } else {
                    skillId=get("id").get<int>();
                    category=get("category").get<Text>();
                    if (get("unlockAscension").is_number_integer()) unlock=get("unlockAscension").get<int>();
                    if (doc.at("cooldown").size()>1) {
                        auto& cd=get("cooldown");
                        auto& times=cd.at("secondsByLevel").at(1);
                        if (!times.is_array() || times.empty()) return false;
                        auto base=times.front().at(1).get<int>();
                        if (std::all_of(times.begin(),times.end(),[base](const auto& x){return x.at(1)==base;}))
                            seconds=base;
                        if (cd.contains("charges")) charges=cd.at("charges").at(1).get<int>();
                        if (cd.contains("chargesAtGrade")) grade=cd.at("chargesAtGrade").at(1).get<int>();
                        if (cd.contains("afterAdditionalAttackSeconds"))
                            after=cd.at("afterAdditionalAttackSeconds").at(1).get<int>();
                    }
                }
                const auto& icon=get("icon").get_ref<const Text&>();
                auto key=Between(icon,anima ? "tex_icon_status_skill_entry_" : "tex_icon_skill_",".webp");
                if (SkillAsset(anima,key)!="https://promilia.ennead.cc"+icon) return false;
                page.skills.push_back(Json::array({skillId,get("name"),category,Text(key),values.size(),
                    unlock,seconds,charges,grade,after,low,high}));
            }
        }
        if (anima) {
            auto rows=Between(html,"id=\"h-breaks\"","</tbody>");
            if (rows.find("Uni to break through")==View::npos || rows.find("Player level")==View::npos) return false;
            while (rows.find("<td ")!=View::npos) {
                auto line=Json::array();
                for (int i=0;i<4;++i) {
                    auto pos=rows.find("<td ");
                    if (pos==View::npos) return false;
                    rows.remove_prefix(pos+4);
                    line.push_back(Text(Between(rows,">","</td>")));
                }
                page.breaks.push_back(std::move(line));
            }
        }
        return Sane(page,id);
    } catch (const Json::exception&) {return false;}
}
inline Json Packed(const English& page) {
    return Json::array({page.slug,page.build,page.read,page.skills,page.stats,page.breaks});
}
inline bool UnpackEnglish(English& page,int id,const Json& row) {
    if (!row.is_array() || row.size()!=6 || !row.at(1).is_number_integer() || !row.at(2).is_number_integer()) return false;
    row.at(0).get_to(page.slug);row.at(1).get_to(page.build);row.at(2).get_to(page.read);
    page.skills=row.at(3);page.stats=row.at(4);page.breaks=row.at(5);
    return Sane(page,id);
}
inline std::shared_ptr<const English> Facts(const Book& book,int id) {
    if (id==199002) id=199001;
    auto current=book.english.find(id);
    if (current!=book.english.end()) return current->second;
    auto it=std::lower_bound(std::begin(EnglishSeeds),std::end(EnglishSeeds),id,
        [](auto& item,int key){return item.id<key;});
    if (it==std::end(EnglishSeeds) || it->id!=id) return {};
    auto row=std::make_shared<English>();
    if (!UnpackEnglish(*row,id,Json::parse(it->data,nullptr,false))) return {};
    return row;
}
} // namespace kibo::web::heroes::detail
