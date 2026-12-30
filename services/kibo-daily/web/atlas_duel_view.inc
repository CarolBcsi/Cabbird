    string DuelResults(const CombatBook& b,const CombatFields& v) const {
        int total=0,filled=0;bool invalid=false;
        std::set<int> live,seen;
        std::map<int,int> tags;
        string seats;
        for (int i=0;i<8;++i) {
            if (!v[i]) continue;
            ++filled;
            auto it=b.pets.find(v[i]);
            auto title=to_string(i+1)+say(" 号位"," 號位","枠目");
            bool first=v[9]==i+1;
            seats+="<section><h4>"+title+(first?" · "+say("首发","首發","先発"):""s)+"</h4>";
            if (it==b.pets.end()) {
                invalid=true;
                seats+="<p>#"+to_string(v[i])+" · "+say("待核对","待確認","要確認")+"</p></section>";
                continue;
            }
            const auto& unit=it->second;
            total+=Fee(v[i],unit);
            for (int n:unit.elements) if (n) live.insert(n);
            for (int n:unit.arena) ++tags[n];
            seats+="<div>"+Companion(v[i])+"<b>"+to_string(Fee(v[i],unit))+say(" 费"," 費"," コスト")+
                "</b>"+FeeSources(v[i],unit)+DraftFacts(unit,true)+"</div>";
            if (!seen.insert(v[i]).second) seats+="<p>"+say("同一编号已选，请核对重复位。","同一編號已選，請核對重複位。",
                "同じ番号が選択済みです。重複を確認してください。")+"</p>";
            auto next=v;next[16]=0;next[9]=i+1;
            seats+="<nav class=atlas-links>";
            if (!first) seats+=Choice(DraftURL("duel",next),say("设为首发","設為首發","先発に指定"),false);
            next=v;next[i]=0;next[16]=0;
            seats+=Choice(DraftURL("duel",next),say("移出","移除","外す"),false)+"</nav></section>";
        }
        string out="<section id=estimate><h3>"+to_string(filled)+"/8 · "+say("费用","費用","コスト")+" "+
            (invalid?"—"s:to_string(total))+" / "+to_string(v[8])+"</h3>";
        if (invalid) out+="<p>"+say("有编号在本服缺少费用，暂不合计。","有編號在本服缺少費用，暫不合計。",
            "コストを確認できない番号があるため合計を表示できません。")+"</p>";
        else {
            const bool over=total>v[8];
            out+="<p class=draft-total>"+(over?say("超出","超出","超過"):say("剩余","剩餘","残り"))+
                " <b>"+to_string(std::abs(total-v[8]))+"</b> "+say("费","費","コスト")+
                " · "+say("空位","空位","空き枠")+" "+to_string(8-filled)+"</p>";
            if (!over && filled<8 && v[8]-total<8-filled)
                out+="<p>"+say("余量不足以填满其余位置。","餘額不足以填滿其他位置。","残りの枠を全て埋めるにはコストが足りません。")+"</p>";
        }
        if (!invalid) out+=FeeCompare(b,v);
        if (filled && !v[v[9]-1]) out+="<p>"+say("首发位置还空着。","首發位置仍空著。","先発の枠が空いています。")+"</p>";
        if (!seats.empty()) out+="<div class=\"draft-party arena-party\">"+seats+"</div>";
        if (!tags.empty()) {
            out+="<details class=atlas-skill><summary>"+say("定位与打法","定位與打法","タイプと戦法")+" · "+to_string(tags.size())+
                "</summary><dl class=atlas-facts>";
            for (auto [key,n]:tags)
                out+=Summary(Escape(BattleLabel(combat::Arena,key))+" × "+to_string(n),Escape(BattleLabel(combat::Arena,key,true)));
            out+="</dl></details>";
        }
        if (!invalid) {
            int limit=0;
            for (auto& [id,p]:b.pets) limit=std::max(limit,Fee(id,p));
            out+="<details class=atlas-skill><summary>"+say("按余量换位","依餘額換位","予算内で入れ替え")+"</summary><dl class=atlas-facts>";
            for (int i=0;i<8;++i) {
                int room=v[8]-total+(v[i]?Fee(v[i],b.pets.at(v[i])):0);
                string choices;
                for (int fee=1;fee<=std::min(room,limit);++fee) {
                    if (std::none_of(b.pets.begin(),b.pets.end(),[&](auto& p){
                        return !seen.contains(p.first) && Fee(p.first,p.second)==fee;
                    })) continue;
                    auto next=v;next[10]=i+1;next[11]=next[12]=next[13]=0;next[14]=fee;next[16]=1;
                    choices+=Choice(DraftURL("duel",next,"matches"),to_string(fee)+say(" 费"," 費"," コスト"),false);
                }
                out+=Summary(to_string(i+1)+say(" 号位"," 號位","枠目"),choices.empty()?
                    say("没有余量","無餘額","余裕なし"):"<nav class=atlas-links>"+choices+"</nav>");
            }
            out+="</dl></details>";
        }
        return out+Matrix(b,live,true,v[15])+"</section>";
    }
    string DuelPlanner() const {
        const auto& v=f.plan.values;
        const auto* b=Battles();
        string out=DraftHeader(true,f.plan.calculated);
        if (!b) return out;
        out+="<p>"+say("可选八只并指定首发。费用随形态变化。默认上限按公开攻略填 30，可依当期规则调整。",
            "可選八隻並指定首發。費用依形態而異。預設上限依公開攻略填 30，可按當期規則調整。",
            "8匹まで選び、先発を指定できます。コストは進化段階ごとに異なります。上限の初期値は攻略情報に基づく30です。")+"</p>";
        out+="<p class=atlas-meta>"+say("按形态核对多站费用。跨服使用一致值，选人和换位同步重算。",
            "按形態核對多站費用。跨服採用一致值，選人和換位同步重算。",
            "形態別に複数の出典を照合。共通のコストで選択・入れ替え時に再計算します。")+" "+
            Credit("Ennead · アズプロ.com · X-Zero-L")+"</p>";
        out+=LeagueLinks(0);
        if (f.plan.calculated) out+=DuelResults(*b,v);
        auto preset=[&](std::initializer_list<int> ids,int first,const string& label) {
            auto picks=toolbox::Initial(toolbox::duel);
            int slot=0;
            for (int id:ids) {
                if (!b->pets.contains(id)) return ""s;
                picks[slot++]=id;
            }
            picks[9]=first;picks[17]=v[17];picks[8]=v[8];
            return Choice(DraftURL("duel",picks),label,false);
        };
        out+="<nav class=atlas-links>"+
            preset({500070,500220,500755,500356,500024,500766,500098,500064},6,
                say("套用八只示例","套用八隻範例","8匹の例を使用")+" · GachaOwl")+
            preset({500070,500220,500056},1,say("试排前三只","試排前三隻","対人戦の最初の3匹")+" · ほおずきラボ")+"</nav>";
        out+=DraftSelectBox(true,v)+DraftMatches(true,v);
        if (!f.plan.calculated) out+=Matrix(*b,{},true,0);
        return out+"<nav class=atlas-links>"+Choice(AtlasUrl(f,"kibo"),Label("kibo"),false)+
            Choice(AtlasUrl(f,"study"),Label("study"),false)+Choice(AtlasUrl(f,"factor"),Label("factor"),false)+
            "</nav><p class=atlas-meta>"+Attribution("https://gachaowl.com/zh/games/azur-promilia/guides/kibo-fight/","GachaOwl")+" · "+
            Attribution("https://hohzuki-tries.com/azurpromilia-kibo-fight/","ほおずきラボ")+" · "+
            Attribution("https://github.com/X-Zero-L/AzurPromiliaData","X-Zero-L")+"</p></section>";
    }
