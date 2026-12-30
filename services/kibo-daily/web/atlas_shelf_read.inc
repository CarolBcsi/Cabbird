// Use structured catalogue facts, never story scripts, descriptions or HTML.
// Numerical identifiers are scoped to their module; e.g. items/1 and items/1-2
// name different things, while a saddle refers to its mount, not an item ID.
namespace shelf {
inline Text Numeric(const Json& row,View key) {
    auto it=row.find(key);
    if (it==row.end() || !it->is_number()) return {};
    auto n=it->get<double>();
    if (!(n>=0 && n<=1000000000)) return {};
    auto t=it->dump();
    if (t.ends_with(".0")) t.resize(t.size()-2);
    return t;
}
inline Text Limits(const Json& item) {
    auto low=Numeric(item,"min"),high=Numeric(item,"max");
    if (low.empty() || high.empty()) return {};
    return low==high?low:low+"–"+high;
}
inline void PetFields(Note& item,const Json& row) {
    Field(item,"图鉴序号",Scalar(row,"iconographyNumber"));
    auto cmp=row.find("petComparison");
    if (cmp!=row.end() && cmp->is_object()) {
        for (auto key:{"labor","ranch","marks"}) {
            auto found=cmp->find(key);
            if (found==cmp->end() || !found->is_array() || found->size()>64) continue;
            std::vector<Text> lines;
            for (auto& fact:*found) {
                View name=key;
                if (name=="marks") {
                    auto action=Scalar(fact,"action"),skill=Scalar(fact,"skillName");
                    auto count=Numeric(fact,"count"),element=Scalar(fact,"element");
                    if (action.empty() || skill.empty() || count.empty() || element.empty()) continue;
                    auto line=skill+" · "+action+element+" ×"+count;
                    if (std::find(lines.begin(),lines.end(),line)==lines.end()) lines.push_back(line);
                } else {
                    auto label=Scalar(fact,"name");
                    auto value=name=="ranch"?Numeric(fact,"expectedPerDay"):Limits(fact);
                    if (!label.empty() && !value.empty()) lines.push_back(label+" "+value);
                }
            }
            Parts(item,View(key)=="ranch"?"牧场日均参考":View(key)=="marks"?"技能印记":"工种范围",lines);
        }
        auto mount=cmp->find("mount");
        if (mount!=cmp->end() && mount->is_object() && mount->contains("byMode")) {
            auto& modes=mount->at("byMode");
            if (modes.is_object()) for (auto& [key,mode]:modes.items()) {
                auto speed=Limits(mode);
                auto lvl=Scalar(*mount,"level"),state=Scalar(*mount,"satiety");
                if (!speed.empty() && !lvl.empty())
                    Field(item,key+"速度","Lv."+lvl+" · "+state+" · "+speed);
            }
        }
    }
    auto roles=row.find("petDuelRoles");
    if (roles!=row.end() && roles->is_object()) {
        std::vector<Text> lines;
        for (auto& [key,v]:roles->items()) if (v.is_string()) lines.push_back(key+" · "+v.get<Text>());
        Parts(item,"对决效果",lines);
    }
    auto skills=row.find("petSkillSearch");
    if (skills!=row.end() && skills->is_array()) {
        std::vector<Text> skillsByName;
        for (auto& skill:*skills) if (skill.is_string()) {
            auto& line=skill.get_ref<const Text&>();
            auto end=line.find("：");
            if (!end || end>84 || line.find(" · ")>=end) continue;
            auto key=line.substr(0,end);
            if (std::find(skillsByName.begin(),skillsByName.end(),key)==skillsByName.end())
                skillsByName.push_back(key);
        }
        Parts(item,"技能索引",skillsByName);
    }
}
inline void Rewards(Note& item,const Json& row) {
    auto total=Scalar(row,"rewardCount");
    if (!total.empty()) Field(item,"奖励项数",total);
    auto p=row.find("rewardPreview");
    if (p==row.end() || !p->is_array() || p->size()>20) return;
    std::vector<Text> shown;
    for (auto& v:*p) {
        auto name=Scalar(v,"name"),amount=Scalar(v,"quantityLabel");
        if (!name.empty()) shown.push_back(name+(amount.empty()?Text{}:" "+amount));
    }
    Parts(item,"奖励预览",shown);
}
inline void Directions(Note& item,View text) {
    // Summarise the public game's controls as input and context tags.
    // Narration and the publisher's prose are deliberately not stored.
    std::vector<Text> controls;
    for (View key:{"按键 E","按键 R","按键 Q","长按","短按","闪避","冲刺","瞄准","蓄力","普攻","重击","精准防御",
            "完美招架","跳跃","空中","格挡","交互","移动","切换角色","切换奇波","切换队伍","锁定","释放技能","部署"})
        if (text.find(key)!=View::npos) controls.emplace_back(key);
    Parts(item,"操作",controls);
    std::vector<Text> topics;
    for (View key:{"星鸣技","星临技","合击技","印记","超限","破韧","暴击","护盾","防御穿透","弱点","伤害减免",
            "元素反应","冷却","体力","耐力","生命值","能量","治疗","充能","增益","连携","地图等级","奇波对决",
            "捕获","孵化","奇波鞍具","派驻","家园","配方","住宿","宿舍","经验","亲密度","星契","钓鱼","养成","骑乘"})
        if (text.find(key)!=View::npos && key!=item.title) topics.emplace_back(key);
    Parts(item,"相关机制",topics);
}
inline void Facets(Note& item,const Json& row) {
    auto facets=row.find("facets");
    if (facets==row.end() || !facets->is_object()) return;
    for (const auto& [key,values]:facets->items()) {
        if (!values.is_array() || values.size()>100 || key.size()>48 || key.empty() ||
            key.find_first_of("<>/\\#:\r\n")!=View::npos || static_cast<unsigned char>(key[0])<128) continue;
        std::vector<Text> parts;
        for (auto& value:values) if (value.is_string()) {
            auto word=value.get<Text>();
            if (key=="种植时长" && Number(word)) word+=" 分钟";
            if (!word.empty()) parts.push_back(std::move(word));
        }
        Parts(item,key,parts);
    }
}
inline void Headings(Note& item,View kind,const Json& row) {
    auto category=Scalar(row,"category"),subtitle=Scalar(row,"subtitle");
    auto description=Scalar(row,"summary");
    if (kind=="guide") {
        Field(item,"分类","操作教学");
        Directions(item,description);
    } else if (kind=="achievement") {
        Field(item,"册别",category);
        Field(item,"系列",subtitle);
        if (auto tags=row.find("tags");tags!=row.end() && tags->is_array())
            for (auto& value:*tags) if (value.is_string() && One(value.get_ref<const Text&>(),{"金","银","铜"}))
                Field(item,"奖章",value.get_ref<const Text&>());
        // The achievement record supplies the objective and its point value.
    } else if (kind=="kiboduel") {
        Field(item,"对决区域",category);
        Field(item,"对手等级",subtitle);
    } else if (kind=="task") {
        Field(item,"任务类型",category);
        Field(item,category=="活动"?"活动":"关联角色",subtitle);
    } else if (kind=="food") {
        Field(item,"用途",subtitle);
        View effect=description;
        if (Starts(effect,"食用后")) {
            auto split=effect.find("，持续");
            Field(item,"烹饪效果",effect.substr(0,split));
            if (split!=View::npos) Field(item,"持续时间",effect.substr(split+View("，持续").size()));
        }
    } else if (kind=="items") {
        Field(item,"物品类型",category);
        Field(item,"品质与用途",subtitle);
        View hint=description;
        if (category=="奇波鞍具" && Starts(hint,"为") && Starts(hint,"骑行") && hint.ends_with("准备的鞍具。"))
            Field(item,"对应奇波",hint.substr(0,hint.size()-View("准备的鞍具。").size()));
        if (Starts(hint,"可用于「") && hint.find("」")<60) Field(item,"使用地点",hint.substr(0,hint.find("」")));
        if (Starts(hint,"获取「") && hint.find("」")<90 && hint.ends_with("解锁")) Field(item,"解锁所需",hint.substr(0,hint.find("」")));
    } else if (kind=="home") {
        Field(item,"家园分类",category);
        if (category=="家园等级") {
            Field(item,"累计经验",subtitle.starts_with("累计经验 ")?subtitle.substr(View("累计经验 ").size()):subtitle);
            auto pos=description.find("；奖励 ");
            if (pos!=View::npos) Field(item,"升级奖励",description.substr(pos+View("；奖励 ").size()));
        } else {
            if (subtitle!=category) Field(item,"项目",subtitle);
            View list=description;
            if (category=="家园订单" && Starts(list,"提交 ")) Field(item,"提交材料",list);
            if (category=="家园产品" && Starts(list,"生产 ")) Field(item,"产出",list);
        }
    } else if (kind=="dungeon") {
        Field(item,"关卡",subtitle);
        auto split=description.find(" · 推荐 Lv"),cost=description.find(" · 体力 ");
        if (split<46 && cost!=View::npos && cost>split && subtitle.starts_with(description.substr(0,split))) {
            auto amount=description.substr(cost+View(" · 体力 ").size());
            if (Number(amount)) Field(item,"体力",amount);
        }
        Rewards(item,row);
    } else if (kind=="pet") PetFields(item,row);
    else if (kind=="vehicle") Field(item,"移动方式",category);
    if (One(kind,{"home","items","hero","abyss","vehicle","food","dungeon"})) {
        auto t=row.find("tags");
        std::vector<Text> other;
        if (t!=row.end() && t->is_array()) for (auto& value:*t) if (value.is_string()) {
            auto word=value.get<Text>();
            if (word.empty() || word==category || One(word,{"共用图标","元素未解析"}) ||
                subtitle.find(word)!=View::npos || word.find('_')!=View::npos ||
                std::all_of(word.begin(),word.end(),[](unsigned char x){return x<128;})) continue;
            other.push_back(std::move(word));
        }
        Parts(item,"标签",other);
    }
    Facets(item,row);
}
inline bool Read(const Feed& feed,View body,Edition& out) {
    auto doc=Json::parse(body,nullptr,false);
    if (!doc.is_object() || doc.value("schemaVersion","")!="azpr-content/2" ||
        doc.value("module","")!=feed.path || !doc.contains("items")) return false;
    auto& rows=doc.at("items");
    if (!rows.is_array() || rows.size()>3000 || !doc.contains("count") ||
        !doc.at("count").is_number_integer() || doc.at("count")!=rows.size()) return false;
    for (auto& row:rows) {
        auto id=Scalar(row,"id"),url=Scalar(row,"href");
        if (url!="/"+Text(feed.path)+"/"+id || id.empty()) return false;
        Note note;
        note.title=Scalar(row,"title");
        Headings(note,feed.path,row);
        if (auto pic=row.find("image");pic!=row.end() && pic->is_object()) {
            auto path=Scalar(*pic,"url");
            if (!path.starts_with("/media/cbt") && path.starts_with("/") &&
                (path.ends_with(".webp") || Scalar(*pic,"contentType")=="image/webp"))
                Attach(note,feed,"https://promilia.wiki"+path);
        }
        if (note.fields.empty() || !Add(feed,out,url,std::move(note))) return false;
    }
    return true;
}
} // namespace shelf
