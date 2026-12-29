    using HandbookDrop=web::handbook::Drop;
    string SupplyName(const HandbookDrop& d) const {
        if (!d.family) return say("本组无掉落","本組無掉落","この枠では入手なし");
        if (d.family==3) {
            if (auto* r=Linked(library::Item,d.item)) return TitleFor(library::Item,d.item,*r);
        }
        if (!d.name.empty()) return Ink(d.name);
        return "#"+to_string(d.item);
    }
    string EncounterItems(int pool,bool nested=false) const {
        auto& all=Handbook()->pools;
        auto it=all.find(pool);
        if (it==all.end()) return {};
        string rows;
        int group=-1;
        for (auto& d:it->second) {
            if (d.group!=group) {
                if (group>=0) rows+="</li>";
                group=d.group;
                rows+="<li><b>"+say("组 ","組 ","枠 ")+to_string(group)+"</b>";
            }
            string amount;
            if (d.family) amount=" × "+to_string(d.low)+(d.low==d.high ? ""s : "–"+to_string(d.high));
            auto name=Escape(SupplyName(d));
            if (d.family==3) {
                const auto* r=Linked(library::Item,d.item);
                if (r) name=Choice(AtlasUrl(f,"item",d.item),Photo(IconPath(library::Item,d.item,*r),34)+name,false);
            }
            if (d.family==27) {
                name=say("另抽取一组","另抽取一組","別枠")+" #"+to_string(d.item);
                if (!nested) name="<details><summary>"+name+amount+"</summary>"+EncounterItems(d.item,true)+"</details>";
                amount.clear();
            }
            rows+="<div>"+name+amount+"<small>"+say("权重 ","權重 ","重み ")+to_string(d.weight)+"</small></div>";
        }
        return rows.empty()?""s:"<ul class=encounter-pool>"+rows+"</li></ul>";
    }
    string PossibleItems(const web::handbook::Opponent& foe) const {
        if (foe.variants.empty()) return {};
        string out="<section id=spoils><h3>"+say("可能获得的物品","可能獲得的物品","ドロップ候補")+
            "</h3><p>"+say("每组列出候选物品和抽中时的数量。权重只在同组内比较。遇敌场景、等级和奖励规则会影响实际掉落。",
            "每組列出候選物品及抽中時的數量。權重只在同組內比較。遇敵場景、等級和獎勵規則會影響實際掉落。",
            "枠ごとの候補と当選時の個数です。重みは同じ枠の中で比較してください。場所・レベル・報酬条件で変わります。")+"</p>";
        int n=0;
        for (auto& p:foe.variants) {
            if (foe.variants.size()>1) out+="<h4>"+say("遭遇配置 ","遭遇配置 ","出現パターン ")+to_string(++n)+"</h4>";
            for (auto id:p.pools) out+="<details class=atlas-skill open><summary>"+
                say("掉落池","掉落池","候補一覧")+" #"+to_string(id)+"</summary>"+EncounterItems(id)+"</details>";
            if (p.steps.empty()) continue;
            out+="<details class=atlas-skill><summary>"+say("按等级档位追加的奖励","依等級級距追加的獎勵","レベル帯別の追加報酬")+
                "</summary><p>"+say("按资料中的档位顺序列出，具体等级分界待核对。","依資料中的級距次序列出，實際等級分界待核對。",
                "掲載順です。レベルの境界は未確認です。")+"</p><dl class=atlas-facts>";
            std::set<int> mentioned;
            for (std::size_t i=0;i<p.steps.size();) {
                auto end=i+1;
                while (end<p.steps.size() && p.steps[end]==p.steps[i]) ++end;
                auto [pool,rolls]=p.steps[i];
                mentioned.insert(pool);
                auto number=to_string(i+1)+(end>i+1?"–"+to_string(end):""s);
                out+=Summary(say("档位 ","級距 ","段階 ")+number,"#"+to_string(pool)+" × "+to_string(rolls));
                i=end;
            }
            out+="</dl>";
            for (int pool:mentioned) out+="<h4>#"+to_string(pool)+"</h4>"+EncounterItems(pool);
            out+="</details>";
        }
        return out+"</section>";
    }
    template<class Pred>
    bool Drops(const web::handbook::Opponent& foe,Pred include) const {
        auto& pools=Handbook()->pools;
        for (auto& variant:foe.variants) for (int id:variant.pools) {
            auto found=pools.find(id);
            if (found==pools.end()) continue;
            for (auto& d:found->second) {
                if (d.family==3 && include(d)) return true;
                if (d.family==27 && pools.contains(d.item))
                    for (auto& next:pools.at(d.item)) if (next.family==3 && include(next)) return true;
            }
        }
        return false;
    }
    string DropSources(int id) const {
        auto* book=Handbook();
        if (!id || !book) return {};
        std::map<string,std::vector<int>> foes;
        std::size_t total=0;
        for (auto& [n,foe]:book->enemies) if (Drops(foe,[&](auto& d){return d.item==id;})) {
            foes[Ink(foe.name)].push_back(n);
            ++total;
        }
        if (foes.empty()) return {};
        string out="<details class=atlas-skill id=drop-sources><summary>"+say("可能掉落此物的敌人","可能掉落此物的敵人","ドロップする敵")+
            " · "+to_string(total)+"</summary><nav class=atlas-links>";
        for (auto& [name,ids]:foes) for (int n:ids) {
            auto target=ManualPath("enemy",n);
            target.replace(target.rfind('#'),string::npos,"#spoils");
            out+=Choice(target,Escape(name)+(ids.size()>1?" · #"+to_string(n):""s),false);
        }
        return out+"</nav></details>";
    }
    string FoeActions(const web::handbook::Opponent& foe) const {
        string out;
        if (foe.threshold>0) out+="<h3>"+say("架势参数","架勢參數","体勢パラメータ")+"</h3><dl class=atlas-facts>"+
            Summary(say("破韧值","破韌值","ブレイク値"),to_string(foe.threshold))+
            Summary(say("架势攻击阈值","架勢攻擊門檻","体勢攻撃しきい値"),
                foe.counter?to_string(foe.counter):say("未列出","未列出","記載なし"))+
            "</dl><p class=atlas-meta>"+say("静态配置，未计入战斗中的动态韧性。","靜態設定，未計入戰鬥中的動態韌性。",
                "基本設定です。戦闘中の動的な変化は含みません。")+"</p>";
        const std::array labels{say("战斗技能","戰鬥技能","戦闘スキル"),say("被动技能","被動技能","パッシブ"),
            say("替换技能","替換技能","入れ替えスキル")};
        for (int kind=0;kind<3;++kind) {
            std::set<int> seen;
            string names;
            std::size_t unnamed=0;
            for (auto& ability:foe.actions) {
                if (ability.type!=kind || !seen.insert(ability.id).second) continue;
                if (ability.name.empty()) {++unnamed;continue;}
                if (!names.empty()) names+=" · ";
                names+=Escape(Ink(ability.name));
            }
            if (seen.empty()) continue;
            if (unnamed) names+=(names.empty()?""s:" · "s)+say("未命名 ","未命名 ","名称未掲載 ")+to_string(unnamed);
            out+="<details class=atlas-skill><summary>"+labels[kind]+" · "+to_string(seen.size())+"</summary><p>"+names+"</p></details>";
        }
        return out;
    }
