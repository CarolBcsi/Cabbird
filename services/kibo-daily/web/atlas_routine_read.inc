namespace logbook {
inline bool Valid(int i,const Note& note) {
    if (note.id!=0 || !note.image.empty() || note.title.empty()) return false;
    routine::Guide temp;
    routine::Rules check;
    return i<routine::Planner?routine::Decode(i,note.fields,temp):routine::Parameters(i,note.fields,check);
}
inline bool TaskTables(int part,View body,Note& n) {
    if (body.find("<html lang=\""+Text(routine::editions[part].html)+"\"")==View::npos) return false;
    n.title=TextOnly(Between(body,"<h1>","</h1>"));
    for (int group=0;group<=10;++group) {
        auto t=Block(body,"<table","</table>");
        if (t.empty() || t.find("</tbody>")==View::npos) return false;
        if (group<2) continue;
        int rows=0;
        while (t.find("<tr")!=View::npos) {
            auto row=sheets::Next(t);
            if (int(row.size())!=routine::columns[group] || rows>60) return false;
            Text value;
            for (auto& cell:row) {
                if (cell.text.empty() || cell.text.find('|')!=Text::npos) return false;
                if (!value.empty()) value+='|';
                // Multilingual guides use U+00A0 and U+202F as thousands separators.
                for (View space:{View("\xc2\xa0"),View("\xe2\x80\xaf")}) {
                    for (auto pos=cell.text.find(space);pos!=Text::npos;pos=cell.text.find(space,pos+1))
                        cell.text.replace(pos,space.size()," ");
                }
                value+=cell.text;
            }
            n.fields.emplace_back(std::to_string(group)+"."+std::to_string(rows++),std::move(value));
        }
    }
    return body.find("<table")==View::npos;
}
inline Text After(View body,View marker,View last) {
    if (body.find(marker)==View::npos) return {};
    auto s=body.substr(body.find(marker)+marker.size());
    auto n=s.find(last);
    if (n==View::npos || n>15) return {};
    return Text(s.substr(0,n));
}
inline bool Stamina(View body,Note& n) {
    if (body.find("<html lang=\"en\"")==View::npos) return false;
    auto field=[&](View id) {
        auto marker=Text("<input id=\"dp-")+Text(id)+"\"";
        if (body.find(marker)==View::npos || body.find(marker)!=body.rfind(marker)) return Text{};
        return Attribute(Between(body,marker,">"),"value");
    };
    n.title="Stamina & daily checklist";
    n.fields={{"cap",field("max")},{"step",field("rate")},{"reset",After(body,"rates apply to the ",":00 refresh on CN")}};
    return true;
}
inline bool Week(View body,Note& n) {
    if (body.find("<html lang=\"ja\"")==View::npos) return false;
    auto times=Between(body,"日本時間の更新と活躍度100までの秘虹晶","</table>");
    auto reward=[&](View task) {
        auto row=Between(times,task,"</tr>");
        return After(row,"<strong>","個");
    };
    auto reset=After(times,"毎朝",":00");
    if (reset.empty() || reset!=After(times,"月曜の朝",":00")) return false;
    n.title="日課・週課と原初の潮";
    n.fields={{"cap",After(body,"原初の潮は<strong>上限","、")},
        {"step",After(Between(body,"原初の潮は<strong>上限","</strong>"),"、","分で1ずつ自然回復")},
        {"daily",reward("デイリー</th>")},{"weekly",reward("ウィークリー</th>")},
        {"limit",After(body,"晶鍵石は上限","個")},{"gain",After(body,"月曜に","個自動回復")},
        {"visits",After(body,"難度Ⅰは、週に","回まで")},{"fee",After(body,"原初の潮は1回","、")},
        {"weekXpLimit",After(body,"1週間に獲得できるのは最大"," XP")},
        {"dayXp",After(body,"ログイン＋日次活躍度100</th><td>"," XP")},
        {"weekXp",After(body,"週の活躍度100</th><td>"," XP")},{"reset",reset}};
    return true;
}
inline bool Read(const Feed& f,View body,Edition& out) {
    const int i=RoutineTool(f);
    Note n;
    auto ok=i==routine::Checker?Week(body,n):i==routine::Planner?Stamina(body,n):TaskTables(i,body,n);
    return ok && Add(f,out,"/"+Text(f.path),std::move(n));
}
} // namespace logbook
