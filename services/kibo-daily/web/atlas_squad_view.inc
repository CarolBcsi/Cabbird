    string SlotMatches(const CombatBook& b,const CombatFields& v) const {
        // Only a pairing explicitly attributed to the same position can
        // appear here. An article-wide list is not an assignment.
        auto& plans=data.tactics.shelves[SourceNumber()];
        if (!plans) return {};
        std::set<int> picked;
        for (int i=0;i<9;i+=3) if (v[i] && b.heroes.contains(v[i])) picked.insert(v[i]);
        if (picked.empty()) return {};
        string out;
        for (int id:picked) {
            std::set<int> pairings;
            for (auto& row:plans->pages) {
                if (row.topic!=strategy::Squad && row.topic!=strategy::Affiliate) continue;
                for (int i=0;i<3;++i) {
                    if (!HasCode(row.people[i],id)) continue;
                    for (int pet:row.pets[i]) if (b.pets.contains(pet)) pairings.insert(pet);
                }
            }
            if (pairings.empty()) continue;
            int slot=0;
            while (slot<9 && v[slot]!=id) slot+=3;
            out+="<section><h4>"+Companion(id,false)+" · "+Choice(PlanURL("team",id),Label("team")+" →",false)+
                "</h4><nav class=atlas-links>";
            for (int pet:pairings) {
                auto next=v;next[slot+1]=pet;next[22]=0;
                out+=Choice(DraftURL("squad",next),Portrait(f,pet,36,true)+Escape(PetTitle(pet)),v[slot+1]==pet);
            }
            out+="</nav></section>";
        }
        return out.empty()?""s:"<details class=\"atlas-skill draft-ideas\"><summary>"+
            say("换用攻略中同一位置的奇波","換用攻略中同一位置的奇波","編成例から同じ枠のキボに入れ替える")+
            "</summary>"+out+"</details>";
    }
    string SquadResults(const CombatBook& b,const CombatFields& v) const {
        std::set<int> elements,roles,jobs,weapons,used,active,participants;
        std::vector<string> notes;
        auto cards="<div class=draft-party>"s;
        int pairs=0;
        for (int slot=0;slot<5;++slot) {
            auto hero=v[slot*3],pet=v[slot*3+1],spirit=v[slot*3+2];
            if (!hero && !pet && !spirit && slot>2) continue;
            const bool bench=slot>=3;
            auto label=SlotTitle(slot);
            auto flag=[&](const string& text){notes.push_back(label+" · "+text);};
            bool hasHero=b.heroes.contains(hero),hasPet=b.pets.contains(pet),hasSpirit=b.spirits.contains(spirit);
            if ((hero && !hasHero) || (pet && !hasPet) || (spirit && !hasSpirit))
                flag(say("本服未收录这项编号，请换一项。","本服未收錄這項編號，請更換。","このサーバーで未確認の番号です。"));
            if (hasHero && !bench && active.contains(hero==199002?199001:hero))
                flag(say("已选过该角色或同一主角的另一外观。","已選過該角色或同一主角的另一外觀。",
                    "同じキャラか別の外見の主人公を選択済みです。"));
            if (!hasHero && (hasPet || hasSpirit))
                flag(say("角色尚未选择，暂不计入出战分析。","角色尚未選擇，暫不計入出戰分析。",
                    "キャラ未選択のため集計対象外です。"));
            if (hasHero && hasSpirit && b.spirits.at(spirit) && b.spirits.at(spirit)!=b.heroes.at(hero).career)
                flag(say("灵子标注职业与角色不同，请核对触发条件。","靈子標示職業與角色不同，請核對觸發條件。",
                    "アニマとキャラの職業が異なります。発動条件を確認してください。"));
            bool include=!bench && hasHero && active.insert(hero==199002?199001:hero).second;
            if (include) used.insert(hero);
            if (include) participants.insert(hero);
            if (include && hasPet) {++pairs;participants.insert(pet);}
            auto show=[&](int id,const combat::Unit& u) {
                if (include) {
                    for (int e:u.elements) if (e) elements.insert(e);
                    for (int role:u.roles) roles.insert(role);
                    if (u.career) jobs.insert(u.career);
                    if (u.weapon) weapons.insert(u.weapon);
                }
                return "<div>"+Companion(id)+DraftFacts(u)+"</div>";
            };
            cards+="<section><h4>"+label+"</h4>";
            if (hasHero) cards+=show(hero,b.heroes.at(hero));
            else cards+="<p>"+say("未选角色","未選角色","キャラ未選択")+"</p>";
            if (hasPet) cards+=show(pet,b.pets.at(pet));
            if (hasSpirit) cards+="<div>"+Companion(spirit)+"</div>";
            if (hasHero || hasPet || hasSpirit) {
                cards+="<nav class=atlas-links>";
                if (hasHero) cards+=Choice(PlanURL("build",hero),Label("build"),false);
                if (hasPet) cards+=Choice(AtlasUrl(f,"kibo",pet),say("养成","養成","育成"),false);
                if (slot) {
                    auto lead=v;
                    for (int j=0;j<3;++j) std::swap(lead[j],lead[slot*3+j]);
                    lead[22]=0;
                    cards+=Choice(DraftURL("squad",lead),say("与主位交换","與主位交換","中心枠と交換"),false);
                }
                cards+="</nav>";
            }
            cards+="</section>";
        }
        string out="<section id=estimate><h3>"+say("出战阵容","出戰陣容","出撃編成")+" · "+
            to_string(active.size())+"/3</h3>"+cards+"</div>";
        auto combined=Develop({v[0],v[3],v[6]});
        if (!combined.empty()) out+="<nav class=atlas-links>"+combined+"</nav>";
        if (!notes.empty()) {
            out+="<ul class=draft-notes>";
            for (auto& s:notes) out+="<li>"+s+"</li>";
            out+="</ul>";
        }
        if (!active.empty()) {
            out+="<dl class=\"atlas-facts draft-summary\">"+
                Summary(say("已搭档","已搭檔","キボ選択済み"),to_string(pairs)+" / "+to_string(active.size()))+
                Summary(say("属性","屬性","属性"),BattleList(combat::Element,elements))+
                Summary(say("职业","職業","職業"),BattleList(combat::Profession,jobs))+
                Summary(say("武器","武器","武器"),BattleList(combat::Weapon,weapons))+
                Summary(say("战斗定位","戰鬥定位","役割"),BattleList(combat::Role,roles))+"</dl>";
            out+="<details class=atlas-skill><summary>"+say("队伍分工与待核对项","隊伍分工與待確認項目","役割と確認点")+"</summary>";
            if (roles.contains(1009) && (roles.contains(1010) || roles.contains(1013)))
                out+="<p>"+say("已有印记添加与消耗或超限定位，请到角色技能对照触发属性和顺序。",
                    "已有印記添加與消耗或超限定位，請到角色技能核對觸發屬性和順序。","刻印付与と消費またはEXの役割あり。スキルで属性と順序を確認してください。")+"</p>";
            out+="<p class=atlas-meta>"+say("按已选出战成员的标签检查，未标注的能力请查技能。重复角色只计算首次出现。",
                "依出戰成員的標籤檢查，未標示的能力請查技能。重複角色只計第一次。","出撃枠のタグで集計。未記載の能力はスキルを確認してください。重複キャラは最初の枠のみ集計。")+"</p><dl class=atlas-facts>";
            for (int key:{1009,1010,1013,1014,1005,1002}) {
                if (!b.names[combat::Role].contains(key)) continue;
                string answer;
                for (auto hero:used) {
                    if (!b.heroes.contains(hero) || !HasCode(b.heroes.at(hero).roles,key)) continue;
                    if (!answer.empty()) answer+=" · ";
                    answer+=Companion(hero,false);
                }
                if (answer.empty()) {
                    auto next=v;next[15]=1;next[16]=next[17]=next[19]=next[20]=0;
                    next[18]=key;next[22]=1;
                    answer=Choice(DraftURL("squad",next,"matches"),say("未见标签，找候选","未見標籤，找候選","タグなし・候補を探す")+" →",false);
                }
                out+=Summary(Escape(BattleLabel(combat::Role,key)),answer);
            }
            out+="</dl></details>"+SlotMatches(b,v);
        }
        return out+GroupMarks(participants)+Matrix(b,elements,false,v[21],v[23])+"</section>";
    }
    string SquadPlanner() const {
        const auto& v=f.plan.values;
        const auto* b=Battles();
        string out=DraftHeader(false,f.plan.calculated);
        if (b && f.plan.calculated) out+=StrikeForParty(v);
        if (!b) return out;
        out+="<p>"+say("前三格为出战角色，每人可搭配一只奇波和一个灵子。两个候补位只供比较，可与主位交换。",
            "前三格為出戰角色，每人可搭配一隻奇波和一個靈子。兩個候補位只供比較，可與主位交換。",
            "出撃3枠にそれぞれキボとアニマを配置できます。控え2枠は比較用です。中心枠と交換できます。")+"</p>";
        auto formations=CombinedTeams(&v);
        if (!formations.empty()) out+="<nav class=atlas-links>"+Choice("#formations",
            say("找搭档和替补","找搭檔和替補","キボと交代候補")+" ↓",false)+"</nav>";
        if (f.plan.calculated) out+=SquadResults(*b,v);
        out+=formations+TeamShelf(&v);
        out+=DraftSelectBox(false,v)+DraftMatches(false,v);
        if (!f.plan.calculated) out+=Matrix(*b,{},false,0);
        return out+"<nav class=atlas-links>"+Choice(PlanURL("team",0),Label("team")+" →",false)+
            Choice(AtlasUrl(f,"hero"),Label("hero"),false)+Choice(AtlasUrl(f,"anima"),Label("anima"),false)+
            Choice(AtlasUrl(f,"kibo"),Label("kibo"),false)+"</nav><p class=atlas-meta>"+
            Attribution("https://promiliadex.com/tools/team-builder/","PromiliaDex")+" · "+
            Attribution("https://azurpromiliadb.com/ja/teams","AzurPromiliaDB")+" · "+
            Attribution("https://azupuro.com/elements/","アズプロ.com")+" · "+
            Attribution("https://github.com/X-Zero-L/AzurPromiliaData","X-Zero-L")+"</p></section>";
    }
