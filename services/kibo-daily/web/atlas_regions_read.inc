// Only the structured labels and quantities on public Chinese wiki pages.
// Free text, account panels, comments and game story text are never stored.
enum class FieldPage { None,Area,Goal,Site,Reward,Tuning,Upgrade,Craft,Harvest,Forge,Affinity,Gap };
inline FieldPage FieldKind(View path) {
    using enum FieldPage;
    constexpr View prefix="zh-cn/azur-promilia/";
    if (!path.starts_with(prefix)) return None;
    path.remove_prefix(prefix.size());
    auto tail=[&](View s){return path.substr(std::min(path.size(),s.size()));};
    for (auto [s,t]:std::initializer_list<std::pair<View,FieldPage>>{
         {"world/world-area-",Area},{"world/world-explore-",Goal},{"world/home-station-",Site},
         {"guides/world-reward-",Reward}}) if (path.starts_with(s)) {
        auto key=tail(s);
        return key.size()==14 && key.find_first_not_of("0123456789abcdef")==View::npos?t:None;
    }
    if (path=="items/tuning-upgrades") return Upgrade;
    if (path=="mechanics/kibo-guide-affinity") return Affinity;
    if (path=="mechanics/kibo-guide-level-gap") return Gap;
    for (auto [s,t]:std::initializer_list<std::pair<View,FieldPage>>{
        {"items/tuning-",Tuning},{"items/forge-",Forge},{"items/craft-",Craft},{"items/production-",Harvest}})
        if (path.starts_with(s) && !tail(s).empty() && tail(s).size()<=10 &&
            tail(s).find_first_not_of("0123456789")==View::npos) return t;
    return None;
}
inline bool FieldShape(View path,const Guide& g) {
    using enum FieldPage;
    const auto kind=FieldKind(path);
    if (kind==None || !Validate(g)) return false;
    const auto& first=g.sheets.front();
    auto width=first.columns.size();
    auto n=g.sheets.size();
    auto count=first.rows.size();
    auto pair=g.title.find(" · ");
    auto smallPositive=[](View s){return Number(s)>0 && Number(s)<10000;};
    if (kind==Area) {
        if (n!=1 || width!=2 || first.name!="地区") return false;
        for (auto& row:first.rows) if (!One(row[0],{"所属地区","下辖地区","类型","区域传送"}) ||
            !Token(row[1],30) || row[1]==g.title) return false;
        return true;
    }
    if (kind==Goal || kind==Site || kind==Reward) {
        if (!pair || pair==g.title.npos || pair+5>=g.title.size()) return false;
        if (n!=1) return false;
        if (kind==Goal) {
            if (width!=5 || first.name!="探索目标") return false;
            for (auto& row:first.rows) if (!smallPositive(row[1]) || !smallPositive(row[2]) || Number(row[2])>200 ||
                (row[1].size()>4 || row[2].size()>3) || row[0]=="—") return false;
            return true;
        }
        if (kind==Site) {
            if (width!=2 || first.name!="据点建设") return false;
            for (auto& row:first.rows) if (!smallPositive(row[0]) || row[1].find("×")==Text::npos) return false;
            return true;
        }
        if (!((first.name=="探索等级" && width==4) || (first.name=="星瞳收集" && width==3))) return false;
        int order=0;
        for (auto& row:first.rows)
            if (Number(row[0])!=++order || !smallPositive(row[1]) || row[2].find("×")==Text::npos) return false;
        return count>=7;
    }
    if (kind==Tuning) return n==2 && width==3 && g.sheets[1].columns.size()==2 &&
        first.name=="同调属性" && g.sheets[1].name=="适用装备";
    if (kind==Gap) {
        if (n!=3) return false;
        for (auto& s:g.sheets) {
            if (s.columns.size()!=4 || s.rows.size()<100 || !One(s.name,{"普通","精英","首领"})) return false;
            int i=0;
            for (auto& row:s.rows) if (Number(row[0])!=++i || !row[1].ends_with("%") ||
                !row[2].ends_with("%") || !row[3].ends_with("%")) return false;
        }
        return true;
    }
    if (kind==Craft) return width==7 && first.name=="制作配方" && (n==1 ||
        (n==2 && g.sheets[1].columns.size()==3 && g.sheets[1].name=="可选材料"));
    if (n!=1) return false;
    if (kind==Upgrade) return first.name=="装备升星" && width==4 && count>=13;
    if (kind==Harvest) return first.name=="采集产出" && width==6;
    if (kind==Forge) return first.name=="锻造委托" && width==5;
    return kind==Affinity && first.name=="骑乘好感" && width==3 && count>=10;
}
inline void FieldReplace(Text& val,View from,View to) {
    std::size_t pos=0;
    while ((pos=val.find(from,pos))!=Text::npos) {
        val.replace(pos,from.size(),to);pos+=to.size();
    }
}
inline Text FieldBoost(Text s) {
    FieldReplace(s,"每日产出增加"," ↑"); FieldReplace(s,"解锁"," · ");
    FieldReplace(s,"的"," · ");FieldReplace(s,"产出","");
    FieldReplace(s,"提高元素微粒存储上限","元素微粒 · 容量 ↑");
    return s;
}
inline Text TuneCondition(View title,View value) {
    auto p=value.find("0.");
    auto factor=[&](){
        if (p==View::npos) return Text{};
        auto n=value.substr(p);
        n=n.substr(0,n.find_first_not_of("0123456789."));
        return n.size()<=9?Text(n):Text{};
    }();
    if (title=="贯击·增伤" && !factor.empty()) return "普攻+重击 "+factor;
    if (title=="强袭·增伤" && !factor.empty()) return "星鸣技+星决技 "+factor;
    if (title=="绝地" && !factor.empty() && value.find("15秒")!=View::npos && value.find("3层")!=View::npos)
        return "完美闪避 · 攻击+"+factor+" · 15s · 3层";
    if (title=="星移·劲贯" && value.find("暴击")!=View::npos) return "切入 · 暴击率+暴击伤害";
    if (title=="星移·超限" && value.find("超限")!=View::npos) return "切入 · 超限强度+超限会心率";
    if (title=="超限·重锋" && value.find("重击")!=View::npos) return "重击 · 超限强度+超限会心率";
    if (title=="劲贯·累势" && value.find("普攻暴击")!=View::npos) return "普攻暴击 · 攻击+暴击伤害";
    return {};
}
inline bool FieldTable(Guide& g,FieldPage kind,View raw) {
    using enum FieldPage;
    Sheet s,parts{"可选材料",{"产物","材料组","选项"},{}};
    std::vector<Text> columns;
    if (raw.size()>1800000) return false;
    for (std::size_t pos=0;(pos=Next(raw,"tr",pos))!=View::npos;++pos) {
        auto tr=Inside(raw,"tr",pos);
        std::vector<Text> row;
        for (std::size_t j=0;j<tr.size() && row.size()<12;++j) {
            auto tag=Tag(tr,j,"td")?"td":Tag(tr,j,"th")?"th":nullptr;
            if (!tag) continue;
            auto cell=Inside(tr,tag,j);
            if (cell.find("<script")!=View::npos || cell.find("<style")!=View::npos) return false;
            auto text=Plain(cell);
            FieldReplace(text," ×","×");FieldReplace(text,"× ","×");FieldReplace(text,"、","/");
            row.push_back(text.empty()?"—":std::move(text));
        }
        if (row.empty()) continue;
        if (columns.empty()) {
            columns=std::move(row);
            auto& h=columns[0];
            s.columns=columns;
            if (kind==Goal && h=="目标") {
                s.name="探索目标";s.columns={"目标","探索经验","数量","关联奇波","附注"};
            } else if (kind==Site && h=="等级") s.name="据点建设";
            else if (kind==Reward && h=="等级" && columns.size()>=3)
                s.name=columns[1].find("星瞳")!=Text::npos?"星瞳收集":"探索等级";
            else if (kind==Upgrade && h=="装备品质") s.name="装备升星";
            else if (kind==Tuning && h=="词条等级") {s.name="同调属性";s.columns={"词条等级","装备星级","属性"};}
            else if (kind==Tuning && h=="装备") s.name="适用装备";
            else if (kind==Craft && h=="产物") s.name="制作配方";
            else if (kind==Harvest && h=="类型") s.name="采集产出";
            else if (kind==Forge && h=="难度") s.name="锻造委托";
            else if (kind==Affinity && h=="好感等级") s.name="骑乘好感";
            else if (kind==Gap && h=="等级差") {
                if (g.sheets.size()>=3) return false;
                s.name=g.sheets.empty()?"普通":g.sheets.size()==1?"精英":"首领";
            } else return false;
            continue;
        }
        if (row.size()!=columns.size() || s.rows.size()>=600) return false;
        auto col=[&](View key,Text missing="—") {
            auto i=std::find(columns.begin(),columns.end(),key);
            return i==columns.end()?missing:row[std::size_t(i-columns.begin())];
        };
        if (kind==Goal) {
            auto note=col("开放条件")!="—"?"主线":"—";
            auto fact=g.title.ends_with("建造增效设施")?FieldBoost(col("说明")):Text(note);
            row={row[0],col("探索经验"),col("数量","1"),col("关联奇波"),fact};
        } else if (kind==Tuning && s.name=="同调属性") {
            auto stat=col("属性");
            if (stat=="—") stat=TuneCondition(g.title,col("效果"));
            row={row[0],col("装备星级"),stat};
        } else if (kind==Craft && row.size()==7 && row[2]!="—") {
            View options=row[2];
            int index=1;
            while (!options.empty()) {
                auto split=options.find(" / ");
                auto group=options.substr(0,split);
                while (!group.empty()) {
                    auto mark=group.find('/');
                    parts.rows.push_back({row[0],std::to_string(index),Text(group.substr(0,mark))});
                    if (mark==View::npos) break;
                    group.remove_prefix(mark+1);
                }
                if (split==View::npos) break;
                options.remove_prefix(split+3);++index;
            }
            row[2]=std::to_string(index)+" 组";
        }
        s.rows.push_back(std::move(row));
    }
    return Add(g,std::move(s)) && (parts.rows.empty() || Add(g,std::move(parts)));
}
inline Guide FieldData(View path,View raw,const Text& title) {
    const auto kind=FieldKind(path);
    Guide g{title,{}};
    if (kind==FieldPage::None || raw.find("蓝色星原")==View::npos ||
        raw.find("正在加载完整数值")!=View::npos) return {};
    if (kind==FieldPage::Area) {
        Sheet s{"地区",{"项目","名称"},{}};
        for (std::size_t i=0;(i=Next(raw,"dt",i))!=View::npos;++i) {
            auto label=Plain(Inside(raw,"dt",i));
            if (!One(label,{"所属地区","下辖地区","类型","区域传送"})) continue;
            i=Next(raw,"dd",i);
            if (i==View::npos) return {};
            auto content=Inside(raw,"dd",i);
            bool links=false;
            for (std::size_t j=0;(j=Next(content,"a",j))!=View::npos;++j) {
                s.rows.push_back({label,Plain(Inside(content,"a",j))});links=true;
            }
            if (!links) s.rows.push_back({label,Plain(content)});
        }
        g.sheets.push_back(std::move(s));
    } else {
        for (std::size_t i=0;(i=Next(raw,"table",i))!=View::npos;++i) {
            auto prior=i;
            auto table=Inside(raw,"table",i);
            if (table.empty()) return {};
            if (kind==FieldPage::Gap) {
                auto label=g.sheets.empty()?"普通":g.sheets.size()==1?"精英":"首领";
                auto from=prior>900?prior-900:0;
                if (raw.substr(from,prior-from).find(label)==View::npos) return {};
            }
            if (!FieldTable(g,kind,table)) return {};
        }
    }
    if (!FieldShape(path,g)) return {};
    return g;
}
