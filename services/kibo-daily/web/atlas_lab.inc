// Numerical and roster facts from the Japanese field lab. The page stays a
// single reference, including when a publisher expands one section per hero.
namespace sheets {
inline View LabName(View path) {
    constexpr std::pair<View,View> books[]{
        {"azurpromilia-beginner-guide/","序盤の解放条件と家園"},
        {"azurpromilia-daily-weekly/","日課と週間の更新"},
        {"azurpromilia-damage-formula/","ダメージと会心の比較"},
        {"azurpromilia-equipment/","装備セットと強化順"},
        {"azurpromilia-kibo-eggs/","タマゴと孵化候補"},
        {"azurpromilia-anima/","キャラごとのアニマ"},
        {"azurpromilia-crisis/","危機討伐の難度と報酬"},
        {"azurpromilia-event-2026-12/","2026年12月の交換品"},
        {"azurpromilia-farm-automation/","農園の作業と生産"},
        {"azurpromilia-kibo-fight-training/","キボファイトの育成"},
        {"azurpromilia-kibo-fight/","キボファイトの役割と編成"},
        {"azurpromilia-kibo-training/","キボの育成と因子"},
        {"azurpromilia-minamoto-chiyo/","源千代の装備と編成"},
        {"azurpromilia-rare-kibo/","希少キボと出現場所"},
        {"azurpromilia-recommended-kibo/","キボの入手と相性"},
        {"azurpromilia-shining-coin/","売値とコイン"},
        {"azurpromilia-star-level/","星識の経験値と解放"},
        {"azurpromilia-star5-select/","星5の選択と役割"},
        {"azurpromilia-stella-card/","ステラカードの材料"},
        {"azurpromilia-team-builder/","編成の組み合わせ"},
        {"azurpromilia-team-by-engraving/","刻印とパーティ"},
        {"azurpromilia-tendo-yojin/","天道の余塵の階層と報酬"},
        {"azurpromilia-tidal-circle-1/","潮汐の円環・第1期"},
        {"azurpromilia-tidal-circle-2/","潮汐の円環・第2期"},
    };
    for (auto [suffix,title]:books) if (path==suffix) return title;
    return {};
}

inline bool AvoidProse(View value) {
    // Keep names, numbers, concise conditions and recipe labels only. Next
    // steps, ratings explanations and article text stay out of the record.
    for (auto word:{"。","！","？","です","ます","ください","しましょう","http","→詳細","タップ","コメント","詳しくは","こちら","、そして"})
        if (value.find(word)!=View::npos) return true;
    return value.size()>126 || !Plain(value,126) || value.find('|')!=View::npos;
}

inline Text PackFacts(const std::vector<Text>& columns) {
    Text record;
    for (const auto& value:columns) {
        if (!record.empty()) record+='|';
        auto token=View(value);
        if (token.empty()) {record+="—";continue;}
        // Adjacent breaks around portrait-only links do not add a fact.
        while (!token.empty()) {
            constexpr View delimiter=" · ";
            auto cut=token.find(delimiter);
            record+=token.substr(0,cut);
            if (cut==View::npos) break;
            token.remove_prefix(cut+delimiter.size());
            while (Starts(token,delimiter)) {}
            if (!token.empty()) record+=" · ";
        }
    }
    return Plain(record,540)?record:Text{};
}

inline Text LabSection(View lead) {
    // The same column layout may recur for several distinct characters.
    // Only use a short name, never carry over a paragraph or HTML attribute.
    auto pos=lead.rfind("<summary");
    if (pos!=View::npos && lead.find("</details>",pos)==View::npos) {
        auto caption=AfterTag(lead.substr(pos),"<summary","</summary>");
        View title=caption;
        for (auto tag:{"&#x25bc;","▼","詳しく：","計算：","内訳："}) {
            title=Trim(title);
            Starts(title,tag);
        }
        auto last=title.find("（");
        if (last!=View::npos) title=Trim(title.substr(0,last));
        if (!title.empty() && title.size()<=60 && !AvoidProse(title)) return Text(title);
    }
    return {};
}
inline Text SectionName(View before,const Line& columns) {
    if (auto section=LabSection(before);!section.empty()) return section;
    if (columns.size()<2) return {};
    Text title;
    for (auto& h:columns) {
        if (h.text.empty() || h.text.size()>54 || AvoidProse(h.text)) continue;
        if (!title.empty()) {title+="・"+h.text;break;}
        title=h.text;
    }
    return title;
}
inline bool LabSquads(const Feed& f,View html,Edition& out) {
    Note n;
    n.title=LabName(f.path);
    std::set<int> leads;
    while (!html.empty()) {
        auto table=Block(html,"<table","</table>");
        auto head=Next(table);
        if (head.size()!=2 || head[0].text!="主軸" || head[1].text!="計算上の1位") continue;
        while (!table.empty()) {
            auto block=Block(table,"<tr","</tr>");
            if (block.empty()) break;
            if (block.find("残り2体は順不同")==View::npos || block.find("主軸・仲間の順")==View::npos) return false;
            std::vector<Text> picks;
            for (unsigned slot=0;slot<9;++slot) {
                auto image=Block(block,"<img ",">");
                auto path=Attribute(image,"src");
                auto label=Attribute(image,"alt");
                if (!path.starts_with("https://hohzuki-tries.com/wp-content/uploads/") ||
                    !path.ends_with(".webp") || AvoidProse(label)) return false;
                auto leaf=View(path).substr(path.rfind('/')+1);
                auto marker=slot<3?"azp-face-":slot<6?"azp-kibo-":"azp-anima-";
                if (!Starts(leaf,marker) || leaf.size()<6) return false;
                int id=Number(leaf.substr(0,leaf.size()-5));
                if (slot>=6) id+=10000;
                picks.push_back(std::to_string(id)+"="+label);
            }
            auto value=PackFacts(picks);
            LabParty plan;
            if (!ReadParty(value,plan) || !leads.insert(plan.ids[0]).second) return false;
            Field(n,"squad",value);
        }
    }
    if (n.fields.size()<6 || n.fields.size()>32) return false;
    AddPage(f,out,std::move(n));
    return true;
}
inline bool LabDuel(const Feed& f,View html,Edition& out) {
    Note n;
    n.title=LabName(f.path);
    n.fields={{"sheet","キボファイト・コスト"},{"columns","キボ|コスト"}};
    while (!html.empty()) {
        auto table=Block(html,"<table","</table>");
        auto head=Next(table);
        if (head.size()!=2 || head[0].text!="キボ") continue;
        while (!table.empty()) {
            auto line=Next(table);
            if (line.size()!=2) continue;
            View col=line[0].html;
            while (!col.empty()) {
                auto who=NextPanel(col,"<img ");
                if (who.empty()) break;
                auto name=Attribute(who,"alt");
                auto fee=Between(who,"コスト","<");
                if (name.empty() || AvoidProse(name) || Number(fee)<1 || Number(fee)>12) continue;
                Field(n,"row",name+"|"+fee);
            }
        }
    }
    if (n.fields.size()<12) return false;
    AddPage(f,out,std::move(n));
    return true;
}

inline bool LabRows(const Feed& f,View html,Edition& out) {
    Note n;
    n.title=LabName(f.path);
    if (n.title.empty()) return false;
    if (f.path=="azurpromilia-team-builder/") return LabSquads(f,html,out);
    if (f.path=="azurpromilia-kibo-fight/") return LabDuel(f,html,out);
    Text focus;
    std::set<std::vector<Text>> seen;
    unsigned total=0,kept=0;
    while (!html.empty()) {
        auto prefix=html.substr(0,html.find("<table"));
        auto table=Block(html,"<table","</table>");
        if (table.empty()) break;
        if (++total>100) return false;
        if (prefix.find("</details>")!=View::npos) focus.clear();
        if (auto title=LabSection(prefix);!title.empty()) focus=std::move(title);
        auto head=Next(table);
        if (head.size()<2 || head.size()>8) continue;
        // Drop narrative columns as a unit. Retain the source's units and
        // short qualifiers, instead of flattening unrelated figures together.
        std::vector<std::size_t> picked;
        std::vector<Text> labels;
        for (std::size_t i=0;i<head.size();++i) {
            auto label=head[i].text;
            if (!i && label.empty()) label="区分";
            if (label.empty() || label.size()>81 || AvoidProse(label) ||
                One(label,{"こんな人に","理由","使いどころ","考え方","答え","操作","注意点","強い理由","対処","ポイント","やることの説明"}))
                continue;
            picked.push_back(i);
            labels.push_back(std::move(label));
        }
        if (picked.size()<2 || picked.front()!=0) continue;
        Text caption=focus.empty()?SectionName(prefix,head):focus;
        auto first=PackFacts(labels);
        if (caption.empty() || first.empty()) continue;
        std::vector<Text> block{caption,first};
        while (!table.empty()) {
            auto line=Next(table);
            if (line.size()!=head.size() || line[0].text.empty() || AvoidProse(line[0].text)) continue;
            std::vector<Text> facts;
            std::size_t values=0;
            for (auto i:picked) {
                auto& value=line[i].text;
                if (value.empty() || AvoidProse(value)) facts.emplace_back();
                else {facts.push_back(value);++values;}
            }
            if (values<2) continue;
            auto next=PackFacts(facts);
            if (!next.empty()) block.emplace_back(std::move(next));
        }
        if (block.size()<3 || !seen.insert(block).second) continue;
        if (n.fields.size()+block.size()>420) return false;
        for (std::size_t i=0;i<block.size();++i) n.fields.emplace_back(i==0?"sheet":i==1?"columns":"row",block[i]);
        ++kept;
    }
    if (!kept || kept*3<total) return false;
    AddPage(f,out,std::move(n));
    return true;
}
} // namespace sheets
