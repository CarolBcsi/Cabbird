// Only public game IDs, opponents, point thresholds and team compositions.
// Player handles, posts and individual profile URLs never enter these sheets.
inline bool ArenaPath(View p) {
    return One(p,{"kibo-duel/opponents","kibo-duel/teams","kibo-duel/ranked","kibo-duel/damage","kibo-duel/tier",
        "kibo-duel/comps/standard","kibo-duel/comps/water-sustain","kibo-duel/comps/charge-burst",
        "kibo-duel/comps/okami-opener","kibo-duel/comps/ice-freeze","kibo-duel/comps/elecutter-opener"});
}
inline Text ArenaId(View card,View marker) {
    auto id=Slice(card,marker,".webp");
    int n=Number(id);
    return n>=500000 && n<600000 && id.size()==6?Text(id):Text{};
}
inline Guide ArenaData(View subject,View raw) {
    Guide g{First(raw,"h1"),{}};
    auto add=[&](Sheet&& sheet)->Guide {
        if (!Add(g,std::move(sheet)) || !Validate(g)) return {};
        return g;
    };
    auto number=[](Text t) {
        t.erase(std::remove(t.begin(),t.end(),','),t.end());
        return t;
    };
    auto block=[](View& body,View begin,View end) {
        auto at=body.find(begin);
        if (at==View::npos) return View{};
        body.remove_prefix(at+begin.size());
        auto stop=body.find(end);
        if (stop==View::npos) return View{};
        auto result=body.substr(0,stop);
        body.remove_prefix(stop+end.size());
        return result;
    };
    if (subject=="kibo-duel/opponents") {
        Sheet s{"対戦相手",{"No.","対戦相手","Lv.","キボ 1","キボ 2","キボ 3","キボ 4","キボ 5","キボ 6","キボ 7","キボ 8"},{}};
        int total=Number(Slice(raw,"class=\"kf-count\" aria-live=\"polite\">","<"));
        while (true) {
            auto r=block(raw,"class=\"kf-box kf-opp\"","</section>");
            if (r.empty()) break;
            auto n=First(r,"b"),line=First(r,"p");
            auto split=line.find("・おすすめLv.");
            if (split==Text::npos || Number(n)!=int(s.rows.size()+1)) return {};
            auto level=line.substr(split+View("・おすすめLv.").size());
            if (Number(level)<1 || Number(level)>200) return {};
            std::vector<Text> row{n,line.substr(0,split),level};
            while (true) {
                auto slot=block(r,"class=\"kf-face\"","</span>");
                if (slot.empty()) break;
                row.push_back(ArenaId(slot,"/hideout/kibo/"));
            }
            s.rows.emplace_back(std::move(row));
        }
        if (s.rows.size()<90 || total!=int(s.rows.size())) return {};
        return add(std::move(s));
    }
    if (subject=="kibo-duel/teams") {
        Sheet s{"マスター・レジェンド",{"No.","ランク","型","先発","キボ 1","キボ 2","キボ 3","キボ 4","キボ 5","キボ 6","キボ 7","キボ 8"},{}};
        while (true) {
            auto r=block(raw,"class=\"tl-rw\"","</button>");
            if (r.empty()) break;
            Text rank=Text(Slice(r,"/kibo-ranked/badge",".webp"));
            auto style=Plain(Slice(r,"class=\"tl-kd\">","</span></span></span>"));
            if (!One(rank,{"4","5"}) || style.empty()) return {};
            std::vector<Text> row{std::to_string(s.rows.size()+1),rank,style,"0"};
            std::set<Text> ids;
            while (true) {
                auto slot=block(r,"class=\"tl-t\"","class=\"tl-nm\"");
                if (slot.empty()) break;
                if (slot.find(">先発</em>")!=View::npos) row[3]=std::to_string(row.size()-3);
                auto id=ArenaId(slot,"/hideout/kibo-duel/f");
                if (!ids.insert(id).second) return {};
                row.emplace_back(std::move(id));
            }
            s.rows.emplace_back(std::move(row));
        }
        if (s.rows.size()<32) return {};
        return add(std::move(s));
    }
    if (subject.starts_with("kibo-duel/comps/")) {
        Sheet s{g.title,{"No.","キボ #","コスト","役割"},{}};
        std::set<Text> ids;
        while (true) {
            auto r=block(raw,"class=\"cg-kc\"","</li>");
            if (r.empty()) break;
            auto id=ArenaId(r,"/hideout/kibo-duel/b");
            if (!ids.insert(id).second) return {};
            s.rows.push_back({std::to_string(s.rows.size()+1),id,First(r,"span"),Plain(Slice(r,"class=\"cg-jb\">","</span>"))});
        }
        if (s.rows.size()!=8) return {};
        return add(std::move(s));
    }
    if (subject=="kibo-duel/damage") {
        Sheet s{"技",{"属性","順位","キボ #","スキル","威力 %","コスト"},{}};
        std::set<Text> types;
        while (true) {
            auto segment=block(raw,"<h3 id=\"rk-","</ol>");
            if (segment.empty()) break;
            auto element=Plain(Slice(segment,"\">","</h3>"));
            if (!element.ends_with("属性") || !types.insert(element).second) return {};
            element.resize(element.size()-View("属性").size());
            while (true) {
                auto r=block(segment,"class=\"rw\"","</li>");
                if (r.empty()) break;
                auto id=ArenaId(r,"/hideout/kibo/");
                auto value=Plain(Slice(r,"class=\"v\">","%"));
                auto cost=First(r,"small");
                if (!cost.starts_with("コスト") || !Number(value)) return {};
                cost.erase(0,View("コスト").size());
                s.rows.push_back({element,First(r,"span"),id,Plain(Slice(r,"class=\"sk\">","</span>")),value,cost});
            }
        }
        if (types.size()!=9 || s.rows.size()<213) return {};
        return add(std::move(s));
    }
    if (subject=="kibo-duel/tier") {
        Sheet s{"採用数",{"ランク","キボ #","人数","標本"},{}};
        std::set<Text> ids;
        Text base;
        while (true) {
            auto group=block(raw,"class=\"kt-h\"","</section>");
            if (group.empty()) break;
            auto tier=First(group,"b");
            bool single=group.find("1人だけ")!=View::npos;
            if (!One(tier,{"S","A","B","C"})) return {};
            while (true) {
                auto r=block(group,"class=\"kt-i\"","</button>");
                if (r.empty()) break;
                auto id=ArenaId(r,"/hideout/kibo-duel/f");
                if (!ids.insert(id).second) return {};
                auto count=Plain(Slice(r,"class=\"kt-n\">","</span>"));
                if (tier=="C" && count.empty() && single) count="1人";
                if (!count.ends_with("人")) return {};
                count.resize(count.size()-View("人").size());
                auto index=count.find(" / ");
                if (index!=Text::npos) {
                    auto total=count.substr(index+3);
                    if (!base.empty() && base!=total) return {};
                    base=total;count.resize(index);
                }
                if (Number(count)<=0 || Number(count)>Number(base)) return {};
                s.rows.push_back({tier,id,count,base});
            }
        }
        if (s.rows.size()<43 || base.empty()) return {};
        return add(std::move(s));
    }
    if (subject=="kibo-duel/ranked") {
        Sheet s{"星冠杯",{"ランク","区分","ポイント","勝","敗","次期"},{}};
        while (true) {
            auto r=block(raw,"<section class=\"kf-box\"","</section>");
            if (r.empty()) break;
            auto title=First(r,"h2");
            auto win=Plain(Slice(r,"勝ち<b>","倍"));
            auto loss=Plain(Slice(r,"負け<b>","倍"));
            auto reset=Plain(Slice(r,"シーズン後は<b>","</b>"));
            if (title=="レジェンド" && win.empty() && loss.empty()) {win="—";loss="—";}
            while (true) {
                auto t=block(r,"<dt>","</dd>");
                if (t.empty()) break;
                auto ends=t.find("</dt><dd>");
                if (ends==View::npos) return {};
                s.rows.push_back({title,Plain(t.substr(0,ends)),number(Plain(t.substr(ends+9))),win,loss,reset});
            }
        }
        if (s.rows.size()!=26) return {};
        return add(std::move(s));
    }
    return {};
}
