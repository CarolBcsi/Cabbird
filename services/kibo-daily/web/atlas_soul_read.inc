// Project ALE retains historical slugs after renames. Associate a page
// with the current book only by its visible, unambiguous Japanese heading.
inline bool SpiritPage(View key) {
    constexpr View prefix="progression/spirits/";
    return key.starts_with(prefix) && key.size()>prefix.size() && key.find('/',prefix.size())==View::npos;
}
inline bool SpiritShape(const Guide& g) {
    if (g.sheets.size()<2 || g.sheets.size()>5 || !Validate(g)) return false;
    auto& levels=g.sheets[0];
    auto& skill=g.sheets[1];
    if (levels.rows.size()!=100 || levels.columns.size()!=7 || skill.rows.size()!=5 ||
        skill.columns.size()!=2 || levels.name!="成長" || skill.name!="スキル") return false;
    int previous[3]{},needed=0;
    bool pct=levels.rows[0][4].ends_with('%');
    for (int i=0;i<100;++i) {
        auto& line=levels.rows[i];
        if (Number(line[0])!=i+1) return false;
        for (int k=0;k<3;++k) {
            int n=Number(line[k+1]);
            if (!n || n>1000000 || n<previous[k]) return false;
            previous[k]=n;
        }
        View special=line[4];
        if (special.ends_with('%')!=pct) return false;
        if (pct) special.remove_suffix(1);
        if (special.empty() || special.find_first_not_of("0123456789.")!=View::npos ||
            special.front()=='.' || special.back()=='.' || std::count(special.begin(),special.end(),'.')>1) return false;
        if (line[6]!=std::to_string(needed)) return false;
        int next=Number(line[5]);
        if ((i==99?line[5]!="0":!next) || next>10000000) return false;
        needed+=next;
    }
    for (int k=0;k<5;++k) if (Number(skill.rows[k][0])!=k+1) return false;
    std::set<Text> labels;
    for (std::size_t k=2;k<g.sheets.size();++k) {
        auto& s=g.sheets[k];
        if (!labels.insert(s.name).second) return false;
        if (s.name=="装備例") {if (s.columns.size()!=2 || s.rows.size()>8) return false;}
        else if (!One(s.name,{"キャラ","入手先"}) || s.columns.size()!=1 || s.rows.size()>40) return false;
    }
    return true;
}
inline Text SpiritNumbers(View text) {
    // Publish numeric effects and units only. Do not store sentences.
    Text result;
    while (!text.empty()) {
        auto p=text.find_first_of("0123456789");
        if (p==text.npos) break;
        text.remove_prefix(p);
        auto end=text.find_first_not_of("0123456789.");
        if (!result.empty()) result+="/";
        result+=text.substr(0,end);
        if (end==text.npos) break;
        text.remove_prefix(end);
        if (text.starts_with("回復")) continue;
        for (View suffix:{"%","秒","回","層","個","点","段","枚","体","つ","分","種類"})
            if (text.starts_with(suffix)) {result+=suffix;text.remove_prefix(suffix.size());break;}
    }
    return result;
}
inline Guide SpiritTable(View source) {
    Guide g{First(source,"h1"),{}};
    if (!Token(g.title,56) || source.find("累計経験値")==View::npos) return {};
    Sheet levels{"成長",{"Lv.","攻撃力","防御力","HP","追加属性","次のLv.","累計経験値"},{}};
    Sheet skill{"スキル",{"Lv.","効果値"},{}};
    for (std::size_t start=0;(start=Next(source,"table",start))!=View::npos;++start) {
        auto t=Inside(source,"table",start);
        bool xp=t.find("累計経験値")!=View::npos;
        if (!xp && t.find("発動条件")==View::npos && t.find("効果")==View::npos) continue;
        for (std::size_t i=0;(i=Next(t,"tr",i))!=View::npos;++i) {
            auto row=Inside(t,"tr",i);
            std::vector<Text> cells;
            for (std::size_t j=0;j<row.size();++j) {
                if (!Tag(row,j,"td") && !Tag(row,j,"th")) continue;
                auto td=Tag(row,j,"td");
                auto value=Plain(Inside(row,td?"td":"th",j));
                value.erase(std::remove_if(value.begin(),value.end(),[](char c){return c==',' || c==' ';}),value.end());
                cells.emplace_back(std::move(value));
            }
            if (cells.empty() || !cells.front().starts_with("Lv.")) continue;
            cells.front().erase(0,3);
            if (xp && cells.size()==7) levels.rows.push_back(std::move(cells));
            else if (!xp && cells.size()==2) skill.rows.push_back({cells[0],SpiritNumbers(cells[1])});
        }
    }
    g.sheets.push_back(std::move(levels));g.sheets.push_back(std::move(skill));
    Sheet gear{"装備例",{"部位","装備"},{}},heroes{"キャラ",{"キャラ"},{}},origin{"入手先",{"入手先"},{}};
    auto stop=Next(source,"table",0);
    auto look=source.substr(0,stop);
    for (std::size_t i=0;(i=Next(look,"a",i))!=View::npos;++i) {
        auto url=Slice(look.substr(i,look.find('>',i)-i),"href=\"","\"");
        auto value=Plain(Inside(look,"a",i));
        auto split=value.find("　");
        if (split!=Text::npos && One(View(value).substr(0,split),{"上衣","下衣","頭飾り","手飾り","武器"})) {
            auto item=value.substr(split+View("　").size());
            if (Token(item,36) && Cell(item)) gear.rows.push_back({value.substr(0,split),item});
        }
        if (url.find("/azur-promilia/characters/")!=View::npos) {
            auto pos=value.find("→");
            if (pos==Text::npos) continue;
            View name=Trim(View(value).substr(0,pos));
            for (View prefix:{"代替候補","条件が合う候補","おすすめ","最適","相性良好","専用候補"})
                if (Starts(name,prefix)) {name=Trim(name);break;}
            if (Token(name,18) && Cell(name)) heroes.rows.push_back({Text(name)});
        }
    }
    auto src=Slice(source,"入手先は「","」");
    if (Token(src,30) && Cell(src)) origin.rows.push_back({Text(src)});
    if (!gear.rows.empty()) g.sheets.push_back(std::move(gear));
    if (!heroes.rows.empty()) g.sheets.push_back(std::move(heroes));
    if (!origin.rows.empty()) g.sheets.push_back(std::move(origin));
    return SpiritShape(g)?g:Guide{};
}

// Read the values that back the public level slider. Only the four
// displayed stat series are retained. A different component is not data.
inline bool LevelPage(View host,View path) {
    return host=="ennead" && path.starts_with("anima/") && path.size()>6 &&
        path.find('/',6)==path.npos;
}
inline bool LevelShape(const Guide& g) {
    if (!Validate(g) || g.sheets.size()!=1) return false;
    auto& s=g.sheets.front();
    if (s.name!="Anima" || s.columns.size()!=5 || s.rows.size()!=100) return false;
    int extra=SoulExtra(s.columns.back());
    if (!extra) return false;
    int previous[4]{};
    for (int i=0;i<100;++i) {
        auto& row=s.rows[i];
        if (Number(row[0])!=i+1) return false;
        for (int col=1;col<=4;++col) {
            int n=SoulUnits(row[col],col==4 && extra!=230 && extra!=2229);
            if (n<=0 || n>10000000 || n<previous[col-1]) return false;
            previous[col-1]=n;
        }
    }
    return true;
}
inline Guide LevelTable(View raw,const Text& title) {
    auto start=raw.find("/AnimaStats.");
    if (start==raw.npos) return {};
    auto tag=raw.substr(start,raw.find('>',start)-start);
    auto encoded=Slice(tag," props=\"","\"");
    if (encoded.empty() || encoded.size()>65536) return {};
    Text text;
    while (!encoded.empty()) {
        if (encoded.starts_with("&quot;")) {text+='"';encoded.remove_prefix(6);}
        else {text+=encoded.front();encoded.remove_prefix(1);}
    }
    try {
        auto j=Json::parse(text,[](int depth,Json::parse_event_t,Json&) {
            if (depth>18) throw std::invalid_argument("level shape");
            return true;
        },false);
        if (!j.is_object() || j.at("locale").at(1)!="en") return {};
        auto& series=j.at("rows").at(1);
        if (!series.is_array() || series.size()!=4) return {};
        Sheet s{"Anima",{"Lv.","Attack","DEF","HP"},{}};
        for (int i=1;i<=100;++i) s.rows.push_back({std::to_string(i)});
        constexpr int keys[]={1,3,5};
        for (int col=0;col<4;++col) {
            auto& stat=series.at(col).at(1);
            auto& property=stat.at("id").at(1);
            if (!property.is_number_integer() || property<1 || property>5000) return {};
            int key=property.get<int>();
            if (col==3) {
                auto label=ExtraName(key);
                if (label.empty()) return {};
                s.columns.emplace_back(label);
            } else if (key!=keys[col]) return {};
            auto& list=stat.at("values").at(1);
            if (!list.is_array() || list.size()!=100) return {};
            for (int i=0;i<100;++i) {
                auto value=list.at(i).at(1).get<Text>();
                if (value.size()>18) return {};
                std::erase(value,',');
                s.rows[i].push_back(std::move(value));
            }
        }
        Guide g{title,{std::move(s)}};
        return LevelShape(g)?g:Guide{};
    } catch (const Json::exception&) {return {};}
      catch (const std::invalid_argument&) {return {};}
}
