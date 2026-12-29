// Pull small factual sections only. A heading change must not turn the rest of
// an article (including promotional content or comments) into a guide field.
namespace tw {
inline bool Names(Text& result,View line,View separator,int minimum,int maximum) {
    int count=0;
    while (!line.empty()) {
        auto cut=line.find(separator);
        auto word=Trim(line.substr(0,cut));
        word=Trim(word.substr(0,word.find("（")));
        word=Trim(word.substr(0,word.find("【")));
        if (word=="主角") word="星臨者";
        if (word.empty() || !Plain(word,45) || word.find_first_of(" |,./\\:")!=View::npos ||
            word.find("。")!=View::npos || word.find("，")!=View::npos || ++count>maximum) return false;
        Join(result,word);
        if (cut==View::npos) break;
        line.remove_prefix(cut+separator.size());
    }
    return count>=minimum && count<=maximum;
}
inline bool Rankings(View body,Note& n,bool pets) {
    constexpr View levels[]{"T0","T0.5","T1","T2"};
    int last=-1;
    std::set<Text> seen;
    if (pets) {
        // The short list contains two additional Kibo without a profile.
        while (!body.empty()) {
            auto tag=Block(body,"<p","</p>");
            auto text=TextOnly(tag);
            View line=Trim(text);
            auto end=line.find("：");
            if (end==line.npos || last==3 || line.substr(0,end)!=levels[last+1]) continue;
            Text names;
            if (!Names(names,line.substr(end+View("：").size()),"、",2,18)) return false;
            Field(n,levels[++last],names);
        }
    } else {
        // Ignore the table of contents and the duplicated image grid above
        // the entries. Only a tier heading can start a new list.
        Text names;
        while (!body.empty()) {
            auto a=body.find("<h2"),b=body.find("<h3");
            if (a==b) break;
            if (a<b) {
                auto title=TextOnly(Block(body,"<h2","</h2>"));
                if (last==3 || !title.ends_with(Text(levels[last+1])+"角色")) continue;
                if (last>=0) Field(n,levels[last],names);
                names.clear();++last;
            } else {
                auto title=TextOnly(Block(body,"<h3","</h3>"));
                if (last<0) continue;
                if (title.empty() || !Plain(title,45) || !seen.insert(title).second) return false;
                Join(names,title);
            }
        }
        if (last>=0) Field(n,levels[last],names);
        if (seen.size()<18) return false;
    }
    return last==3 && n.fields.size()==4;
}
inline bool Parties(View body,Note& note,rosters::Feature mode) {
    Text current;
    int count=0;
    while (!body.empty()) {
        auto h=body.find("<h3"),p=body.find("<p");
        if (h==p) break;
        if (h<p) {
            auto title=TextOnly(Block(body,"<h3","</h3>"));
            if (mode==rosters::Summons) {
                Text value;
                if (Names(value,title,"、",1,1)) Field(note,"starter",value);
            }
            continue;
        }
        auto text=TextOnly(Block(body,"<p","</p>"));
        auto line=Trim(text);
        if (mode==rosters::Teams) {
            if (Starts(line,"角色：")) {
                if (!current.empty() || !Names(current,line,"、",3,3)) return false;
            } else if (Starts(line,"奇波：") && !current.empty()) {
                Text picks;
                if (!Names(picks,line,"、",1,4)) return false;
                Field(note,"picks",current+"|"+picks);
                current.clear();++count;
            }
        } else if (mode==rosters::Chiyo) {
            if (line.starts_with("源千代＋")) {
                Text names;
                if (!Names(names,line.substr(0,line.find("：")),"＋",3,3)) return false;
                Field(note,"lineup",names);++count;
            } else if (Starts(line,"升級順序建議為")) {
                Text steps;
                if (Names(steps,line,"＞",4,4)) Field(note,"priority",steps);
            } else if (line.starts_with("「") && line.ends_with("」") && line.size()<48)
                Field(note,"anima",line.substr(3,line.size()-6));
        } else if (std::count(line.begin(),line.end(),'+')==2) {
            Text names;
            if (Names(names,line,"+",3,3)) {Field(note,"lineup",names);++count;}
        }
    }
    return mode==rosters::Teams ? count>=6 && current.empty() && std::size_t(count)==note.fields.size() :
        mode==rosters::Chiyo ? count>=3 && note.fields.size()>=6 : count>=2 && note.fields.size()>=6;
}
inline bool Gifts(View body,Note& n) {
    constexpr std::pair<View,View> labels[]{
        {"台港澳服兌換碼序號","tw"},{"陸服兌換碼序號","cn"},{"日服兌換碼序號","jp"}
    };
    for (auto [label,key]:labels) {
        auto pos=body.find(Text(label)+"</h3>");
        if (pos==body.npos) return false;
        View list=body.substr(pos);
        list=list.substr(0,list.find("<h",1));
        Text codes;
        std::set<Text> seen;
        while (!list.empty()) {
            auto tag=Block(list,"<code>","</code>");
            if (tag.empty()) break;
            auto item=TextOnly(tag);
            if (item.size()<4 || item.size()>48 ||
                item.find_first_not_of("abcdefghijklmnopqrstuvwxyzABCDEFGHIJKLMNOPQRSTUVWXYZ0123456789-_")!=Text::npos)
                return false;
            if (seen.insert(item).second) Join(codes,item);
        }
        if (seen.empty()) return false;
        Field(n,key,codes);
    }
    return n.fields.size()==3;
}
inline bool Factors(View body,Note& n) {
    auto table=Block(body,"<table","</table>");
    while (!table.empty()) {
        auto cells=sheets::Next(table);
        if (cells.size()!=3 || !One(cells[0].text,{"輸出","擊破","輔助","恢復"})) continue;
        View line=cells[2].text;
        if (line.ends_with("等")) line.remove_suffix(3);
        Text names;
        if (!Names(names,line,"/",2,10)) return false;
        Field(n,cells[0].text,names);
    }
    return n.fields.size()==4;
}
inline bool Read(const Feed& f,View html,Edition& out) {
    auto* a=rosters::Find(f.path);
    if (!a || html.find("</html>")==View::npos) return false;
    View page=html;
    auto body=Block(page,"<article","</article>");
    if (body.size()<2000 || body.size()>280000) return false;
    Note n;
    n.title=Text(a->tw);
    using namespace rosters;
    bool ok=false;
    switch (a->key) {
    case Teams: case Chiyo: case Summons: ok=Parties(body,n,a->key);break;
    case HeroReview: case PetReview: ok=Rankings(body,n,a->key==PetReview);break;
    case Pets: ok=Factors(body,n);break;
    case rosters::Gifts: ok=tw::Gifts(body,n);break;
    case Xiaoyu:
        for (View word:{"楓糖","米莎","主角","長空協奏","風語之願","逐風惊嵐"})
            if (body.find(word)!=body.npos) Field(n,"build",word);
        ok=n.fields.size()>=4;
        break;
    case Start:
        for (View tag:{"戰鬥玩法","角色招募","角色養成","奇波介紹","奇波養成","家園系統","開荒指南"})
            if (body.find(tag)!=body.npos) Field(n,"section",tag);
        ok=n.fields.size()>=6;
        break;
    default:break;
    }
    if (!ok) return false;
    auto date=Between(html,"\"dateModified\":\"","\"");
    if (!EventTime(date)) return false;
    Field(n,"checked",View(date).substr(0,10));
    sheets::AddPage(f,out,std::move(n));
    return !out.pages.empty();
}
} // namespace tw
