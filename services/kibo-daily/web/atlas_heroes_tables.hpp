#pragma once

namespace kibo::web::heroes::detail {

inline View Field(const Json& row,const char* name) {
    const auto& item=row.at(name);
    return item.is_string() ? View(item.get_ref<const Text&>()) : View{};
}
inline Text Local(const Json& texts,View id) {
    auto it=texts.find(Text(id));
    if (it==texts.end() || !it->is_string()) return {};
    const auto& text=it->get_ref<const Text&>();
    return Label(text) && text!="0" && text!="-" ? text : Text{};
}
inline Json Table(View raw,View table) {
    if (raw.empty() || raw.size()>3*1024*1024) return {};
    auto doc=Json::parse(raw,nullptr,false);
    if (!doc.is_object() || Field(doc,"name")!=table || !doc.at("rows").is_array() ||
        doc.at("rows").empty() || doc.at("rows").size()>16000) return {};
    return doc;
}
inline std::map<int,Text> Names(View raw,View table,const char* lang) {
    std::map<int,Text> names;
    const auto doc=Table(raw,table);
    const auto& texts=doc.at("texts").at(lang);
    for (const auto& row : doc.at("rows")) {
        auto name=Local(texts,Field(row,"name"));
        if (!name.empty()) names.emplace(row.at("id").get<int>(),std::move(name));
    }
    return names;
}
inline Text Material(const std::map<int,Text>& items,int id,int count) {
    auto name=Find(items,id);
    if (name.empty()) name="#"+std::to_string(id);
    return name+" × "+std::to_string(count);
}
inline Text SkillKey(const Json& row,bool anima) {
    auto raw=Field(row,"icon");
    const View prefix=anima ? "UI/Icon/BuffS/tex_icon_status_skill_entry_" : "UI/Icon/SkillIcon/tex_icon_skill_";
    if (!raw.starts_with(prefix) || !raw.ends_with(".png")) return {};
    raw.remove_prefix(prefix.size());raw.remove_suffix(4);
    return SkillAsset(anima,raw).empty() ? Text{} : Text(raw);
}

// During parsing discard unreferenced rows and all text except short parameter labels.
// The 8–9 MiB skill_level export contains descriptions for thousands of unrelated skills.
inline bool Metrics(Sheet& sheet,View raw,const char* lang,std::stop_token stop) {
    if (raw.empty() || raw.size()>10*1024*1024) return false;
    std::map<int,std::vector<Skill*>> wanted;
    for (auto& [id,page] : sheet.rows)
        for (auto& skill : page.skills) wanted[skill.id].push_back(&skill);
    std::set<Text,std::less<>> keys;
    using Event=Json::parse_event_t;
    const auto keep=[&](int depth,Event event,Json& value) {
        if (event==Event::key && depth==3) {
            const auto& key=value.get_ref<const Text&>();
            if (!key.empty() && (key.front()=='-' || (key.front()>='0' && key.front()<='9')))
                return keys.contains(key);
        } else if (event==Event::object_end && depth==2 && value.contains("skillId")) {
            if (stop.stop_requested() || !wanted.contains(value.at("skillId").get<int>())) return false;
            if (value.at("level")==1)
                for (auto key : Split(Field(value,"name"),'|')) keys.emplace(key);
        }
        return true;
    };
    auto doc=Json::parse(raw,keep,false);
    if (stop.stop_requested() || !doc.is_object() || doc.at("name")!="skill_level" ||
        !doc.at("rows").is_array() || doc.at("rows").size()>24000) return false;
    const auto& labels=doc.at("texts").at(lang);
    for (const auto& row : doc.at("rows")) {
        if (!row.is_object()) continue;
        auto match=wanted.find(row.at("skillId").get<int>());
        if (match==wanted.end()) continue;
        int level=row.at("level").get<int>();
        if (level<1 || level>50) return false;
        for (auto* skill : match->second) {
            if (level!=static_cast<int>(skill->values.size())+1) return false;
            if (level==1) {
                for (auto key : Split(Field(row,"name"),'|')) {
                    auto label=Local(labels,key);
                    Append(skill->labels,label.empty() ? "—" : label," / ");
                }
            }
            skill->values.emplace_back(Field(row,"value"));
            skill->gold.push_back(row.at("gold").get<int>());
            skill->cooldown.push_back(row.at("coolDown").get<int>());
            skill->energy.push_back(row.at("spCost").get<int>());
        }
    }
    return !keys.empty() && !labels.empty();
}

inline bool Sane(const Sheet& sheet) {
    std::size_t heroes=0, spirits=0;
    if (sheet.rows.size()>512 || sheet.exp.size()>12) return false;
    for (const auto& [id,page] : sheet.rows) {
        if (!Id(id) || page.name.empty() || !Label(page.name) || !Label(page.role) ||
            !Label(page.primary) || !Label(page.secondary) || page.rarity<1 || page.rarity>10 ||
            page.skills.empty() || page.skills.size()>24 || page.grades.size()>40 || page.ranks.size()>40 ||
            page.recommend.size()>64 || page.alternative.size()>64) return false;
        if (Anima(id)) ++spirits;
        else ++heroes;
        for (const auto& skill : page.skills) {
            const auto n=skill.values.size();
            if (skill.id<1 || !Label(skill.name) || !Label(skill.labels,1024) || !n || n>50 ||
                (!skill.icon.empty() && SkillAsset(Anima(id),skill.icon).empty()) ||
                skill.effects.size()!=(Anima(id) ? n : 0) ||
                skill.cooldown.size()!=n || skill.energy.size()!=n || skill.gold.size()!=n) return false;
            for (const auto& effect : skill.effects) if (!Label(effect)) return false;
            for (std::size_t k=0;k<n;++k)
                if (!Label(skill.values[k],256) || skill.cooldown[k]<0 ||
                    skill.gold[k]<0 || skill.energy[k]<0) return false;
        }
        for (const auto* steps : {&page.grades,&page.ranks}) {
            if (steps->empty()) return false;
            for (const auto& s : *steps)
                if (s.step<0 || s.step>100 || s.level<0 || s.level>1000 || s.coins<0 ||
                    s.condition<0 || !Label(s.name) || !Label(s.items,2048)) return false;
        }
        for (const auto* links : {&page.recommend,&page.alternative})
            for (int target : *links) if (!Anima(target)) return false;
        if (!sheet.exp.contains(Anima(id) ? page.rarity : 0)) return false;
    }
    for (const auto& [type,values] : sheet.exp)
        if (type<0 || type>10 || values.size()<100 || values.size()>500 ||
            std::any_of(values.begin(),values.end(),[](int x){return x<0;})) return false;
    return heroes>=24 && spirits>=80 && sheet.rows.contains(199001) && sheet.rows.contains(199002);
}
} // namespace kibo::web::heroes::detail

namespace kibo::web::heroes {
template<class Tables>
inline bool Update(Book& book,std::string_view region,std::string_view heroBody,std::string_view soulBody,
                   std::string_view skillBody,Tables&& fetch,std::stop_token stop) {
    using namespace detail;
    if ((region!="cn" && region!="jp") || stop.stop_requested()) return false;
    const char* lang=region=="jp" ? "ja-JP" : "zh-CN";
    auto sheet=std::make_shared<Sheet>();
    auto load=[&](const char* table) {
        if (stop.stop_requested()) return Json{};
        return Table(fetch(region,table),table);
    };
    auto names=[&](const char* table) {
        if (stop.stop_requested()) return std::map<int,Text>{};
        return Names(fetch(region,table),table,lang);
    };
    try {
        std::map<int,Text> skills,icons;
        {
            auto index=Table(skillBody,"skill");
            const auto& labels=index.at("texts").at(lang);
            for (const auto& row : index.at("rows")) {
                int key=row.at("id").get<int>();
                skills.emplace(key,Local(labels,Field(row,"name")));
                auto icon=SkillKey(row,false);
                if (!icon.empty()) icons.emplace(key,std::move(icon));
            }
        }
        if (skills.empty()) return false;
        auto roles=names("profession"), elements=names("element_type"), items=names("common_item");
        if (roles.empty() || elements.empty() || items.empty()) return false;
        std::map<int,std::vector<Text>> gradeItems;
        for (bool anima : {false,true}) {
            auto root=Table(anima ? soulBody : heroBody,anima ? "soulessence" : "hero");
            const auto& labels=root.at("texts").at(lang);
            for (const auto& row : root.at("rows")) {
                if (!anima && row.at("isUsable")!=1) continue;
                int id=row.at("id").get<int>();
                if (!Id(id) || Anima(id)!=anima || sheet->rows.contains(id)) return false;
                auto& page=sheet->rows[id];
                page.name=Local(labels,Field(row,"name"));
                page.rarity=row.at("rarity").get<int>();
                page.role=Find(roles,row.at(anima ? "validProfession" : "position").get<int>());
                if (anima) continue;
                page.primary=Find(elements,row.at("element").get<int>());
                page.secondary=Find(elements,row.at("subElement").get<int>());
                for (auto key : Split(Field(row,"skillSystem"),'|')) {
                    Skill skill;
                    skill.id=Number(key);
                    skill.name=Find(skills,skill.id);
                    skill.icon=Find(icons,skill.id);
                    page.skills.push_back(std::move(skill));
                }
                for (auto rec : {1,2}) {
                    auto& linked=rec==1 ? page.recommend : page.alternative;
                    for (auto key : Split(Field(row,rec==1 ? "recommend_soulessence1" : "recommend_soulessence2"),'|'))
                        if (int target=Number(key);Anima(target)) linked.push_back(target);
                }
                for (auto item : Split(Field(row,"gradeUpItem"),'|')) {
                    auto pair=Split(item,'#');
                    if (pair.size()!=2 || Number(pair[0])<=0 || Number(pair[1])<=0) return false;
                    gradeItems[id].push_back(Material(items,Number(pair[0]),Number(pair[1])));
                }
            }
        }
        for (bool anima : {false,true}) {
            const Json doc=load(anima ? "soulessence_grade" : "hero_grade");
            for (const auto& row : doc.at("rows")) {
                auto id=row.at(anima ? "soulessenceId" : "heroId").get<int>();
                if (!sheet->rows.contains(id)) continue;
                auto& page=sheet->rows.at(id);
                Stage stage;
                stage.step=row.at("grade").get<int>();
                if (anima) {
                    int key=row.at("skillId").get<int>();
                    if (page.skills.empty() || page.skills.back().id!=key) {
                        Skill skill;
                        skill.id=key; skill.name=Find(skills,key);
                        page.skills.push_back(std::move(skill));
                    }
                    stage.level=row.at("skillLv").get<int>();
                } else {
                    if (stage.step==0) continue;
                    auto& costs=gradeItems[id];
                    if (stage.step<1 || static_cast<std::size_t>(stage.step)>costs.size()) return false;
                    stage.items=costs[stage.step-1];
                    stage.name=Local(doc.at("texts").at(lang),Field(row,"title"));
                }
                page.grades.push_back(std::move(stage));
            }
        }
        {
            // skill_entry is the Anima's own star effect. skill_level has separate stat values.
            const Json entries=load("skill_entry");
            const auto& labels=entries.at("texts").at(lang);
            std::map<int,Skill*> bySkill;
            for (auto& [id,page] : sheet->rows) if (Anima(id))
                for (auto& skill : page.skills) bySkill.emplace(skill.id,&skill);
            for (const auto& row : entries.at("rows")) {
                auto pos=bySkill.find(row.at("skillId").get<int>());
                if (pos==bySkill.end()) continue;
                auto& skill=*pos->second;
                if (row.at("skillLv")!=skill.effects.size()+1) return false;
                if (skill.effects.empty()) {
                    skill.name=Local(labels,Field(row,"skillName"));
                    skill.icon=SkillKey(row,true);
                }
                Text effect;
                for (auto key : Split(Field(row,"skillParam"),'|'))
                    Append(effect,Local(labels,key)," / ");
                skill.effects.push_back(std::move(effect));
            }
        }
        const Json runes=load("talent_rune");
        std::map<int,int> runeIds;
        for (auto& row : runes.at("rows")) runeIds[row.at("id").get<int>()]=row.at("runeItem").get<int>();
        for (bool anima : {false,true}) {
            const Json doc=load(anima ? "soulessence_rank" : "talent_rank");
            for (const auto& row : doc.at("rows")) {
                int id=row.at(anima ? "relatedId" : "heroId").get<int>();
                if (!sheet->rows.contains(id) || (!anima && !row.at("isVisible").get<bool>())) continue;
                Stage stage;
                stage.step=row.at("rank").get<int>();
                stage.level=row.at("rankLevelLimit").get<int>();
                auto condition=Split(Field(row,"condition"),'|');
                if (condition.size()==2 && condition[0]==(anima ? "2004" : "2009")) stage.condition=Number(condition[1]);
                std::map<int,int> needed;
                if (anima) stage.coins=row.at("rankUpCoin").get<int>();
                else for (auto key : Split(Field(row,"rankBreakthroughItem"),'|')) {
                    auto pos=runeIds.find(Number(key));
                    if (pos==runeIds.end()) return false;
                    ++needed[pos->second];
                }
                for (auto token : Split(Field(row,anima ? "rankUpItem" : "rankBreakthroughCoin"),'|')) {
                    auto part=Split(token,'#');
                    if (part.size()!=3 || Number(part[1])<=0 || Number(part[2])<=0) return false;
                    if (part[0]=="10" && part[1]=="2") stage.coins=Number(part[2]);
                    else if (part[0]=="3") needed[Number(part[1])]=Number(part[2]);
                    else return false;
                }
                for (auto [item,count] : needed) Append(stage.items,Material(items,item,count));
                sheet->rows.at(id).ranks.push_back(std::move(stage));
            }
            const Json levels=load(anima ? "soulessence_level" : "hero_level");
            for (const auto& row : levels.at("rows")) {
                int lv=row.at("lv").get<int>();
                auto& exp=sheet->exp[anima ? row.at("rarity").get<int>() : 0];
                if (lv!=static_cast<int>(exp.size())+1) return false;
                exp.push_back(row.at(anima ? "exp_all" : "exp").get<int>());
            }
        }
        if (stop.stop_requested() || !Metrics(*sheet,fetch(region,"skill_level"),lang,stop) ||
            !Sane(*sheet) || stop.stop_requested()) return false;
        sheet->read=Now();
        auto& previous=region=="jp" ? book.jp : book.cn;
        if (previous && sheet->rows.size()<previous->rows.size()) return false;
        previous=std::move(sheet);
        return true;
    } catch (const Json::exception&) { return false; }
}
} // namespace kibo::web::heroes
