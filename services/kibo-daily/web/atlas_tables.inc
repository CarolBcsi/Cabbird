// Public comparison sheets. Match a known column layout, then keep only
// short fact cells. A page and its translated variants remain separate. A
// changed schema must not replace yesterday's data with column-shifted values.
namespace sheets {
struct Cell {
    View html;
    Text text;
};
using Line=std::vector<Cell>;

inline Text Contents(View fragment) {
    if (fragment.size()>16000) return {};
    Text input(fragment);
    for (auto [before,after]:std::initializer_list<std::pair<View,View>>{
        {"<br />"," · "},{"<br/>"," · "},{"<br>"," · "},{"</div><div"," · <div"},
        {"</li><li"," → <li"},{"-&gt;","→"},{"->","→"},{"&gt;","＞"},{"&lt;","＜"},{"&nbsp;"," "}}) {
        std::size_t at=0;
        while ((at=input.find(before,at))!=Text::npos) {
            input.replace(at,before.size(),after);
            at+=after.size();
        }
    }
    auto value=TextOnly(input);
    auto trimmed=Trim(value);
    while (trimmed.starts_with("· ")) trimmed=Trim(trimmed.substr(View("· ").size()));
    while (trimmed.ends_with(" ·")) trimmed=Trim(trimmed.substr(0,trimmed.size()-View(" ·").size()));
    return Text(trimmed);
}
inline Line Cells(View row) {
    Line result;
    while (!row.empty()) {
        auto data=row.find("<td"),heading=row.find("<th");
        if (data==View::npos && heading==View::npos) break;
        auto cell=data<heading?Block(row,"<td","</td>"):Block(row,"<th","</th>");
        if (cell.empty() || result.size()==24) return {};
        result.push_back({cell,Contents(cell)});
    }
    return result;
}
inline Line Next(View& table) { return Cells(Block(table,"<tr","</tr>")); }
inline Text Segment(View s,View end) { return Text(Trim(s.substr(0,s.find(end)))); }

inline void Fields(Note& note,const Line& row,std::initializer_list<View> keys) {
    std::size_t pos=0;
    for (View key:keys) {
        if (pos>=row.size()) break;
        if (!key.empty()) Field(note,key,row[pos].text);
        ++pos;
    }
}
inline void AddPage(const Feed& f,Edition& out,Note n) {
    if (!n.title.empty() && !n.fields.empty()) Add(f,out,"/"+Text(f.path),std::move(n));
}
// Use a stable key within the original category. These local fragments are
// never downloaded or presented as addresses belonging to a publisher.
inline void Item(const Feed& f,Edition& out,Note n,View category={},Text id={}) {
    if (n.title.empty() || n.fields.empty()) return;
    Text path=category.empty()?Text(f.path):Text(category);
    if (!path.ends_with('/')) path+='/';
    if (id.empty()) id=CaptionId(n.title);
    Add(f,out,"/"+path+id,std::move(n));
}
inline Text CharacterKey(View name) {
    Text slug;
    for (unsigned char c:name)
        if (c>='A' && c<='Z') slug+=char(c+'a'-'A');
        else if (c>='a' && c<='z') slug+=char(c);
        else if (c==' ') slug+='-';
        else return CaptionId(name);
    return slug;
}

inline bool Workshop(const Feed& f,View html,Edition& out) {
    auto table=Block(html,"<table","</table>");
    auto head=Next(table);
    bool gear=f.path=="gear-sets/",evo=f.path=="evolution-calculator/",team=f.path=="team-synergy/";
    if (gear) { if (head.size()!=3 || head[0].text!="Combat Archetype") return false; }
    else if (evo) { if (head.size()!=2 || head[1].text!="Evolution") return false; }
    else if (team) { if (head.size()!=4 || head[0].text!="Characters") return false; }
    else if (head.size()!=4 || !One(head[0].text,{"Kibo","キボ","奇波","키보"}) ||
             !One(head[3].text,{"Riding","騎乗","騎乘","탑승"})) return false;
    while (!table.empty()) {
        auto row=Next(table);
        if (row.size()!=head.size()) continue;
        Note n;
        if (gear) {
            n.title=row[0].text;
            Fields(n,row,{"","statFocus","gearSet"});
            Item(f,out,std::move(n));
            continue;
        }
        auto link=AtTag(row[0].html,"<a ");
        auto path=Attribute(link,"href");
        View slug=path;
        if (f.path.starts_with("zh-tw/") && !Starts(slug,"/zh-tw")) continue;
        if (f.path.starts_with("ja/") && !Starts(slug,"/ja")) continue;
        if (f.path.starts_with("ko/") && !Starts(slug,"/ko")) continue;
        if (!Starts(slug,team?"/characters/":"/kibo/") || !slug.ends_with('/') || slug.find('/')!=slug.size()-1) continue;
        n.title=AfterTag(link,"<a ","</a>");
        if (team) Fields(n,row,{"","elements","role","rankOpinion"});
        else if (evo) Field(n,"evolutionPath",row[1].text);
        else {
            auto split=n.title.find(' ');
            if (!n.title.starts_with('#') || split==Text::npos) continue;
            Field(n,"dex",View(n.title).substr(1,split-1));
            n.title.erase(0,split+1);
            Fields(n,row,{"","elements","workStart","mount"});
        }
        if (!n.fields.empty()) Add(f,out,path,std::move(n));
    }
    return true;
}

inline std::vector<Text> Names(const Cell& cell) {
    std::vector<Text> values;
    auto content=cell.html;
    while (!content.empty()) {
        auto name=Block(content,"<strong","</strong>");
        if (name.empty()) break;
        auto full=Contents(name);
        View rest=full;
        while (!rest.empty() && values.size()<4) {
            auto pos=rest.find(" / ");
            auto item=Trim(rest.substr(0,pos));
            if (!item.empty() && Plain(item,72)) values.emplace_back(item);
            if (pos==View::npos) break;
            rest.remove_prefix(pos+3);
        }
    }
    return values;
}
inline bool SkillLevels(const Feed& f,View html,Edition& out) {
    const bool jp=f.path.starts_with("ja/"),chiyo=f.path.ends_with("minamoto-chiyo");
    if (!chiyo && !f.path.ends_with("tushan-xiaoyu")) return false;
    Note n;
    n.title=chiyo?(jp?"源千代":"Minamoto Chiyo"):(jp?"塗山小玉":"Tushan Xiaoyu");
    int skills=0;
    while (!html.empty()) {
        auto table=Block(html,"<table","</table>");
        auto head=Next(table);
        if (head.size()==2 && One(head[0].text,{"項目","Field"})) {
            auto first=Next(table);
            if (first.size()==2 && One(first[0].text,{"Game Version","対象バージョン"}))
                Field(n,"archiveVersion",first[1].text);
        }
        if (head.size()!=4 || !One(head[0].text,{"スキル枠","Skill Slot"}) ||
            head[2].text!="Lv.1" || !head[3].text.starts_with("Lv.12")) continue;
        while (!table.empty()) {
            auto row=Next(table);
            if (row.size()!=4 || row[1].text.empty() || row[2].text.empty() || row[3].text.empty()) continue;
            auto before=n.fields.size();
            auto values=row[1].text+" · Lv.1 "+row[2].text;
            if (!One(row[3].text,{"Base Passive","固定値"})) values+=" → Lv.12 "+row[3].text;
            Field(n,row[0].text,values);
            if (n.fields.size()>before) ++skills;
        }
    }
    if (skills<5) return false;
    AddPage(f,out,std::move(n));
    return true;
}
inline bool Builds(const Feed& f,View html,Edition& out) {
    if (f.path.find("characters/")!=View::npos) return SkillLevels(f,html,out);
    bool jp=f.path.starts_with("ja/"),teams=f.path.ends_with("teams");
    auto table=Block(html,"<table","</table>");
    auto headings=Next(table);
    if (headings.size()!=5 || (teams?!One(headings[0].text,{"Archetype","編成タイプ"}):
        !One(headings[0].text,{"Character","キャラ名"}))) return false;
    while (!table.empty()) {
        auto row=Next(table);
        if (row.size()!=5) continue;
        Note n;
        if (!teams) {
            n.title=Segment(row[0].text,jp?"（":" (");
            Fields(n,row,{"","tags","weapon","levelMultiplier",
                f.path.ends_with("f2p-builds")?"combatRole":"mainEffect"});
            auto id=jp ? CaptionId(n.title):CharacterKey(n.title);
            Item(f,out,std::move(n),jp?"ja/characters":"characters",id);
            continue;
        }
        n.title=row[0].text;
        Fields(n,row,{"","mainDps","breaker","assistance"});
        // The publisher uses alternatives within a position, including a
        // variable rarity slot. Never fill that slot with a guessed person.
        const auto first=Names(row[1]),second=Names(row[2]),third=Names(row[3]);
        if (first.size()*second.size()*third.size()<=12)
            for (auto& a:first) for (auto& b:second) for (auto& c:third) {
                if (a.find("☆")!=Text::npos || a.find("★")!=Text::npos || a==b || b==c || a==c) continue;
                Field(n,"lineup",a+" · "+b+" · "+c);
            }
        Item(f,out,std::move(n));
    }
    return true;
}

inline bool Schedules(const Feed& f,View html,Edition& out) {
    auto table=Block(html,"<table","</table>");
    if (f.path=="teams") table=Block(html,"<table","</table>");
    auto head=Next(table);
    const bool characters=f.path=="tier-list",banners=f.path=="banners",teams=f.path=="teams";
    if (characters) { if (head.size()!=7 || head.front().text!="Character" || head.back().text!="Tier") return false; }
    else if (banners) { if (head.size()!=5 || head.front().text!="Banner") return false; }
    else if (teams) { if (head.size()!=4 || head[1].text!="Lineup") return false; }
    else if (head.size()!=4 || head[1].text!="Kibo spawn points") return false;
    while (!table.empty()) {
        auto row=Next(table);
        if (row.size()!=head.size()) continue;
        Note n;
        n.title=row[teams?1:0].text;
        if (characters) {
            Fields(n,row,{"","rarity","role","elements","weapon","regionName","rankOpinion"});
            auto id=CharacterKey(n.title);
            Item(f,out,std::move(n),"characters",id);
        } else if (teams) {
            // Some authors include a fourth reserve or an open slot. Keep
            // these as a candidate pool, never a three-slot transaction.
            View pool=row[2].text;
            Text people;
            while (!pool.empty()) {
                auto part=pool.find(", ");
                auto name=Segment(pool.substr(0,part)," (");
                Join(people,name);
                if (part==View::npos) break;
                pool.remove_prefix(part+2);
            }
            Field(n,"reserve",people);
            Item(f,out,std::move(n));
        } else if (banners) {
            Fields(n,row,{"","category","featuredUnit","listedEnd","pityCap"});
            Item(f,out,std::move(n));
        } else {
            Fields(n,row,{"","spawnLocations","varieties","uniqueRegional"});
            Item(f,out,std::move(n),"regions");
        }
    }
    return true;
}

inline bool Reroll(const Feed& f,View html,Edition& out) {
    while (!html.empty()) {
        auto before=html.substr(0,html.find("<table"));
        auto table=Block(html,"<table","</table>");
        auto head=Next(table);
        if (head.size()!=2 || head[0].text!="キャラ" || head[1].text!="評価") continue;
        auto tag=before.rfind("<h3");
        if (tag==View::npos) continue;
        auto level=AfterTag(before.substr(tag),"<h3","</h3>");
        if (!One(level,{"Sランク","Aランク","Bランク","Cランク","SSランク"})) continue;
        while (!table.empty()) {
            auto row=Next(table);
            if (row.size()!=2) continue;
            auto target=Attribute(AtTag(row[0].html,"<a "),"href");
            Note n;
            n.title=AfterTag(AtTag(row[0].html,"<a "),"<a ","</a>");
            auto end=std::min(row[1].html.find("<hr"),row[1].html.find("<br"));
            auto info=Contents(row[1].html.substr(0,end));
            if (!info.starts_with("星") || info.size()>96 || info.find("・")!=Text::npos) continue;
            Field(n,"tags",info);
            Field(n,"rerollTier",level);
            Add(f,out,target,std::move(n));
        }
    }
    return true;
}

// Normalize action tokens, not the author's prose. Unknown instructions leave
// the whole sequence blank so no steps accidentally disappear in the middle.
inline View MoveKey(View step) {
    constexpr std::pair<View,View> mapping[]{
        {"Ultimate","ult"},{"Active skill","skill"},{"Active skill again","skill"},{"Heavy attack","heavy"},
        {"Normal attacks into a heavy attack","combo"},{"Hold attack","hold"},{"Active skill twice","skill2"},
        {"Attack","hit"},{"Skills","skills"},{"Javelin","lance"},{"Fully charged heavy attack","charged"},
        {"Five normal attacks","basic5"},{"Two normal attacks","basic2"},{"12 shots","shot12"},
        {"12 more shots","shot12"},{"Active skill and ultimate","skillPlusUlt"},{"Heavy attack or ultimate","heavyOrUlt"},
        {"Kibo for the sigil you want","kiboMark"},{"Active skill, ultimate, and Kibo","allKibo"},
        {"Hold attack as she comes in","holdEnter"},{"Swap straight to your main DPS","swapCarry"},
        {"Hold attack to fill the fan gauge","fillFan"},{"Active skill and heavy attack in either order","skillOrHeavy"},
        {"Ultimate right away or after the first 12 shots","ult12"},{"Keep shooting until you run out","emptyClip"},
        {"Repeat two normal attacks and a javelin","loopLance"},{"Ultimate as the armor breaks","breakUlt"},
        {"Up to four charged heavy attacks","charge4"}};
    for (auto [name,key]:mapping) if (name==step) return key;
    return {};
}
inline Text Actions(View view) {
    Text tokens;
    if (view.find("<li")==View::npos) return Text(MoveKey(Contents(view)));
    while (!view.empty()) {
        auto li=Block(view,"<li","</li>");
        if (li.empty()) break;
        auto action=MoveKey(Contents(li));
        if (action.empty()) return {};
        if (!tokens.empty()) tokens+='/';
        tokens+=action;
    }
    return tokens;
}
inline void Turn(Note& n,const Cell& order) {
        auto mark=order.html;
        std::vector<Text> turns(1);
        while (!mark.empty()) {
            auto li=Block(mark,"<li","</li>");
            if (li.empty()) break;
            auto member=Contents(li);
            if ((member=="Xiaoyu" || member=="Chiyo") && n.title.ends_with(" "+member)) member=n.title;
            if (!Plain(member,80) || member.empty()) return;
            auto alt=member.find(" or ");
            if (alt!=Text::npos) {
                auto previous=turns;
                if (previous.size()>4) return;
                for (auto& item:previous) {
                    if (!item.empty()) item+=" → ";
                    turns.push_back(item+member.substr(alt+4));
                }
                member.resize(alt);
                for (std::size_t j=0;j<previous.size();++j) {
                    if (!turns[j].empty()) turns[j]+=" → ";
                    turns[j]+=member;
                }
            } else for (auto& t:turns) {
                if (!t.empty()) t+=" → ";
                t+=member;
            }
        }
        for (const auto& t:turns) Field(n,"rotationOrder",t);
}

inline bool Companion(const Feed& f,View html,Edition& out) {
    const bool names=f.path.ends_with("/teams/"),rates=f.path.ends_with("/probability/");
    const bool rotation=f.path.ends_with("/rotation/");
    std::map<Text,Note> rows;
    for (int set=0;set<(rotation?3:names||rates?2:1);++set) {
        auto table=Block(html,"<table","</table>");
        auto head=Next(table);
        if (names) {
            if (head.size()!=(set?2u:3u) || head[1].text!="Japanese name" ||
                head[0].text!=(set?"Character":"Kibo")) return false;
        } else if (rates) {
            if (head.size()!=4 || head[1].text!=(set?"Normal":"Rate")) return false;
        } else if (rotation) {
            if (head.size()!=3 || head[1].text!=std::array{"Order","What to use","Ultimate ready"}[set]) return false;
        } else if (head.size()!=3 || head[1].text!="4-piece set") return false;
        while (!table.empty()) {
            auto row=Next(table);
            if (row.size()!=head.size() || row[0].text.empty()) continue;
            auto& title=row[0].text;
            if (rates) {
                Note n;
                n.title=title;
                if (set) Fields(n,row,{"","normalFactor","eliteFactor","bossFactor"});
                else Fields(n,row,{"","poolRate","pityCap"});
                Item(f,out,std::move(n));
                continue;
            }
            const bool allSets=!names && !rotation && (title.starts_with("One support") || title.find(" and ")!=Text::npos);
            auto key=Text(allSets?"azur-promilia/builds/":names && !set?"azur-promilia/kibo/":
                "azur-promilia/characters/")+CharacterKey(title);
            auto& n=rows[key];
            n.title=title;
            if (names) Fields(n,row,{"","jpName","alias"});
            else if (!rotation) Field(n,"setFour",row[1].text);
            else if (!set) { Turn(n,row[1]); Turn(n,row[2]); }
            else if (set==1) Field(n,"skillOrder",Actions(row[1].html));
            else {
                Field(n,"ultOrder",Actions(row[1].html));
                Field(n,"noUltOrder",Actions(row[2].html));
            }
        }
    }
    for (auto& [key,n]:rows)
        if (!n.fields.empty()) Add(f,out,"/"+key,std::move(n));
    return true;
}
} // namespace sheets
