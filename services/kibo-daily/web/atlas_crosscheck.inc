    using GameEdition=web::evidence::Edition;
    static GameEdition FactEdition(const readings::Link& row) {
        auto g=row.game?*row.game:GameEdition{};
        if (!row.note) return g;
        for (auto& [key,stamp]:row.note->fields) {
            if (key!="archiveVersion") continue;
            // A wiki in beta is not evidence of a game test. Match the
            // project's explicit test-server labels, never a picture URL.
            if (readings::One(stamp,{"CBT","CBT1","CBT2","CBT3","CBT4","一测","二测","三测","四测",
                    "一測","二測","三測","四測","测试服","測試服","1차 테스트","2차 테스트","3차 테스트",
                    "4차 테스트","テスト版","第2回CBT","第3回CBT","Test Server","Closed Beta"}))
                return {{},{},0,web::evidence::Channel::Test};
            if (readings::One(stamp,{"国服公测","国服正式服","國服公測","國服正式服"}))
                return {"cn",{},0,web::evidence::Channel::Public};
            auto v=string_view(stamp);
            for (string_view prefix:{"日本版 ","日本版 / APAC ","日服 ","国服 ","國服 "}) {
                if (!v.starts_with(prefix)) continue;
                auto token=v.substr(prefix.size());token=token.substr(0,token.find(' '));
                if (web::evidence::Parse(token))
                    return {prefix.starts_with("日")?"jp":"cn",string(token),0,web::evidence::Channel::Unknown};
            }
        }
        return g;
    }
    static bool NumericFact(string_view key,string_view value) {
        if (key=="dex") return !value.empty() && value.size()<=4 && value.front()>='0' && value.front()<='9' &&
            value.find_first_not_of("0123456789ABCDEFGHIJKLMNOPQRSTUVWXYZ")==value.npos;
        if (!readings::One(key,{"stars","st","rar","height","factorScore","skillCount","levelLimit"})) return false;
        if (key=="height") {
            if (!value.ends_with("cm")) return false;
            value.remove_suffix(2);
        }
        if (key=="factorScore" && value.starts_with("-")) value.remove_prefix(1);
        return !value.empty() && value.size()<10 && value.find_first_not_of("0123456789")==value.npos;
    }
    static string StarValue(string_view value) {
        for (string_view prefix:{"☆","★","星"}) if (value.starts_with(prefix)) {value.remove_prefix(prefix.size());break;}
        for (string_view suffix:{"☆","★","星","-Star","星级","星級","성"}) if (value.ends_with(suffix)) {
            value.remove_suffix(suffix.size());break;
        }
        return value.size()==1 && value.front()>='1' && value.front()<='9'?string(value):string{};
    }
    // Numeric comparison can use the regional catalogue only where this
    // specific ID and unit occur. Never vote with translated names, default
    // estimates, a different region or the player's observations.
    string RegionalFact(const readings::Object& obj,string_view field) const {
        if (f.region!="cn" && f.region!="jp") return {};
        bool jp=f.region=="jp";
        if (!data.revisions[jp].version) return {};
        if (obj.book=="kibo" && atlas::detail::Get(data.pets,f.region)) {
            auto* pet=atlas::Find(data.pets,obj.id,f.region);
            if (!pet) return {};
            if (field=="dex" && pet->listed) {
                auto n=pet->number;
                auto end=n.find_first_not_of("0123456789");
                auto digits=end==n.npos?n.size():end;
                if (digits && digits<=3 && (digits==n.size() || (digits+1==n.size() && n.back()>='A' && n.back()<='Z')))
                    return string(3-digits,'0')+string(n);
            }
            if (field=="st" && pet->stage>0) return to_string(pet->stage);
            if (field=="rar" && pet->rarity>0) return to_string(pet->rarity);
        }
        if (field=="stars" && (obj.book=="hero" || obj.book=="anima")) {
            auto& sheet=jp?data.heroes.jp:data.heroes.cn;
            if (sheet && sheet->rows.contains(obj.id)) {
                if (int stars=web::heroes::Stars(obj.book=="anima",sheet->rows.at(obj.id).rarity)) return to_string(stars);
            }
        }
        if (obj.book=="factor" && field=="factorScore")
            if (auto* r=library::Find(data.library.game[jp],library::Factor,obj.id)) return to_string(r->score);
        return {};
    }
    // A comparison is per entity. Prefer the selected language separately
    // for each field, so a translated biography cannot displace an English
    // cost table or a Japanese work score. Preserve disagreements verbatim.
    string Comparison(const readings::Object& subject) const {
        if (!readings::One(subject.book,{"kibo","hero","gear","anima","item","factor","egg"})) return {};
        using Label=std::pair<string_view,string_view>;
        std::map<Label,int> ranks;
        for (auto index:subject.articles) {
            auto& row=data.matches->links[index];
            if (!row.note || row.manual.first!=life::Count) continue;
            int rank=ReadingPriority(row.page->language);
            for (auto& [key,_]:row.note->fields) {
                auto [it,added]=ranks.emplace(Label{row.site->key,key},rank);
                if (!added) it->second=std::min(it->second,rank);
            }
        }
        struct Detail {
            string_view key;
            string value;
            std::vector<string> sources;
            int id{};
            bool reference{};
            string status;
        };
        std::vector<Detail> lines;
        std::map<std::pair<string_view,string>,size_t> seen;
        std::map<string_view,std::vector<web::evidence::Observation>> evidence;
        auto record=[&](string_view key,const string& value,string_view family,string_view publisher,GameEdition g) {
            auto [it,added]=seen.emplace(std::pair{key,value},lines.size());
            if (added) lines.push_back({key,value,{},int(lines.size()),false,{}});
            auto& line=lines[it->second];
            auto text=Escape(publisher);
            auto version=GameLabel(g);
            if (!version.empty()) text+=" · "+version;
            if (std::find(line.sources.begin(),line.sources.end(),text)==line.sources.end()) line.sources.push_back(std::move(text));
            if (NumericFact(key,value)) evidence[key].push_back({line.id,family,std::move(g)});
        };
        for (auto index:subject.articles) {
            auto& row=data.matches->links[index];
            if (!row.note || row.manual.first!=life::Count) continue;
            for (auto& [key,value]:row.note->fields) {
                if (key=="eventStart" || key=="eventEnd") continue;
                // Keep signs and decimals. In particular, never use full-text
                // search folding on numbers, ranges or material quantities.
                string_view field=key;
                string display=value;
                if (subject.book=="kibo") {
                    if (readings::One(key,{"骑乘","騎乘","騎乗","骑乘类型"})) field="mount";
                    if (readings::One(key,{"家园","家園","家园工种","生産"})) field="job";
                    if (readings::One(key,{"战斗","戰鬥","戦闘","战斗定位"})) field="combatRole";
                    if (readings::One(key,{"元素","属性"})) field="elements";
                    if (readings::One(key,{"阶段","成長段階","growth"})) field="st";
                    if (readings::One(key,{"种族","種族"})) field="race";
                    if (key=="体型") field="size";
                    if (key=="No.") field="dex";
                }
                if (subject.book=="kibo" && (field=="dex" || key=="catalogId")) {
                    auto number=string_view(value);
                    bool prefix=readings::Starts(number,"No.") || readings::Starts(number,"NO.") || readings::Starts(number,"#");
                    number=readings::Trim(number);
                    if ((field=="dex" || prefix) && !number.empty() && number.size()<=4) {
                        auto digits=number.find_first_not_of("0123456789");
                        if (digits==number.npos) digits=number.size();
                        if (digits && digits<=3 && (digits==number.size() || (digits+1==number.size() &&
                            number.back()>='A' && number.back()<='Z'))) {
                            field="dex";
                            display=string(3-digits,'0')+string(number);
                        }
                    }
                }
                if (subject.book=="kibo" && field=="stars" && row.site->key=="meta") field="guideStars";
                if (field=="评级分" && subject.book=="factor") field="factorScore";
                if (readings::One(subject.book,{"hero","anima","gear"}) && readings::One(field,{"stars","rarity","稀有度","レアリティ","品级"})) {
                    if (auto stars=StarValue(display);!stars.empty()) {
                        field="stars";
                        display=stars;
                    }
                }
                // Keep a language variant if its scalar differs, even when
                // the requested interface language has a row for this site.
                if (ranks.at({row.site->key,key})!=ReadingPriority(row.page->language) && !NumericFact(field,display)) continue;
                auto game=FactEdition(row);
                // Keep the original test-round label with the scoped figures.
                record(field,display,row.site->key,row.site->name,game);
            }
        }
        if (lines.empty()) return {};
        for (auto& [key,obs]:evidence) {
            auto regional=RegionalFact(subject,key);
            if (NumericFact(key,regional)) {
                const auto version=data.revisions[f.region=="jp"].version;
                record(key,regional,"catalog",say("分服图鉴","分服圖鑑","地域別図鑑"),
                    {f.region,{},int(version),web::evidence::Channel::Public});
            }
            auto decision=web::evidence::Select(f.region,obs);
            std::set<int> values;
            bool testOnly=true;
            for (auto& row:obs) {
                values.insert(row.value);
                testOnly&=row.edition.channel==web::evidence::Channel::Test;
            }
            if (values.size()<2) {
                if (testOnly) lines[*values.begin()].status=say("仅测试服资料","僅測試服資料","テスト版のみ");
                continue;
            }
            for (int id:values) {
                auto& row=lines[id];
                row.reference=decision.value>=0 && id!=decision.value;
                if (decision.value<0) row.status=SelectionReason(decision.reason);
                else if (row.reference) row.status=say("对照","對照","比較");
                else row.status=(decision.reference?say("参考","參考","参考"):say("主值","主值","採用値"))+
                    " · "+SelectionReason(decision.reason);
            }
        }
        // Keep conflicting readings together. Sorting is stable so the
        // order of an action sequence or recipe stays intact.
        std::map<string_view,size_t> first;
        for (auto& line:lines) first.try_emplace(line.key,first.size());
        std::stable_sort(lines.begin(),lines.end(),[&](const Detail& a,const Detail& b){
            return std::tie(first.at(a.key),a.reference)<std::tie(first.at(b.key),b.reference);
        });
        std::array<string,5> parts;
        std::array<size_t,5> count{};
        for (auto& [key,value,sources,_,reference,status]:lines) {
            string publishers;
            for (auto& publisher:sources) {
                if (!publishers.empty()) publishers+=" · ";
                publishers+=publisher;
            }
            const auto group=readings::One(key,{"workStart","job","work","mount","home","riding","craft","husbandry","farm","jobName","牧场产物"})?1:
                readings::One(key,{"rotationOrder","skillOrder","ultOrder","noUltOrder","setFour","mainEffect","role","lineup",
                    "statFocus","gearSet","combatRole","partners","signature","rankOpinion","rerollTier","weapon","skills","levelMultiplier",
                    "skillCount","attribute","元素","適配角色","对决标签","获得印记","コスト","traits"})?2:
                readings::One(key,{"dex","elements","rarity","category","stars","guideStars","rar","type","st","tags","class","jpName","alias","catalogId","grade","size","race","height","类别"})?0:
                readings::One(key,{"line","evolutionPath","eggReference","evolves","loot","击杀掉落","fieldGuide","obtain"})?3:4;
            ++count[group];
            auto note=status.empty()?""s:"<small class=\"fact-result"+(reference?" other"s:""s)+"\">"+status+"</small>";
            parts[group]+=Summary(FactLabel(key),FieldLinks(value,key)+note+Credit(publishers));
        }
        string content;
        const string headers[]{say("图鉴信息","圖鑑資訊","図鑑情報"),say("家园与骑乘","家園與騎乘","ホームと騎乗"),
            say("战斗与搭配","戰鬥與搭配","戦闘と編成"),say("来源与进化","來源與進化","入手と進化"),say("相关资料","相關資料","関連情報")};
        for (std::size_t i=0;i<parts.size();++i) if (!parts[i].empty())
            content+="<details class=\"atlas-skill reference-section\""+(i==0?" open"s:""s)+"><summary>"+
                headers[i]+" · "+to_string(count[i])+"</summary><dl class=\"atlas-facts source-facts\">"+parts[i]+"</dl></details>";
        auto title=say("资料对照","資料對照","資料の比較")+" · "+to_string(lines.size());
        return "<details class=\"reading-compare combined-facts\""+(subject.book=="kibo"?" open"s:""s)+"><summary>"+title+
            "</summary><div>"+content+"</div></details>";
    }

    string KiboChoices(const readings::Link& source) const {
        if (!data.matches || source.object || !source.note || source.page->topic!="kibo") return {};
        auto& name=source.note->title;
        if (name.empty()) return {};
        std::set<string_view> titles{name};
        string_view original;
        auto slug=readings::Subject(*source.site,source.page->path,original);
        if (slug.starts_with("kibo/")) {
            for (auto& link:data.matches->links) {
                if (link.site!=source.site || !link.note || link.page->topic!="kibo" || link.note->title.empty()) continue;
                string_view languageKey;
                if (readings::Subject(*link.site,link.page->path,languageKey)==slug) titles.insert(link.note->title);
            }
        }
        string links;
        int matches=0;
        for (const auto& pet:atlas::All(data.pets,f.region)) {
            bool match=false;
            if (auto* obj=data.matches->Get("kibo",pet.id))
                match=std::any_of(obj->name.begin(),obj->name.end(),[&](auto& other){return titles.contains(other);});
            if (!match) for (const auto& form:atlas::Aliases(data.pets,pet.id)) if (titles.contains(form.name)) {match=true;break;}
            if (!match) continue;
            auto label=Escape(PetTitle(pet.id))+(pet.number.empty()?" · #"s+to_string(pet.id):" · No. "+Escape(pet.number));
            links+=Choice(AtlasUrl(f,"kibo",pet.id),label+" →",false);
            ++matches;
        }
        if (matches<2) return {};
        return "<p class=atlas-meta>"+say("同名奇波有多个编号，选择形态核对工种。","同名奇波有多個編號，選擇形態查核工種。",
            "同名のキボが複数います。図鑑番号を選んで作業を確認できます。")+"</p><nav class=\"atlas-links form-choices\">"+links+"</nav>";
    }

    string WorkAtStart(int id) const {
        auto* obj=data.matches?data.matches->Get("kibo",id):nullptr;
        if (!obj) return {};
        auto* row=Preferred(*obj,"tools");
        if (!row) return {};
        for (auto& [key,value]:row->note->fields) if (key=="workStart") {
            auto path=string(row->site->origin)+row->page->path;
            return "<p class=initial-job><b>"+FactLabel(key)+"</b> <span>"+Escape(Ink(value))+"</span> "+
                Choice(ArticleURL(path),say("查看工种资料","查看工種資料","作業の資料")+" →",false)+" "+
                Credit(Escape(row->site->name))+"</p>";
        }
        return {};
    }

    string SheetContext(const readings::Link& row) const {
        if (!row.note) return {};
        const auto& fields=row.note->fields;
        auto hasColumn=[&](string_view key) {
            return std::any_of(fields.begin(),fields.end(),[&](const auto& v){return v.first==key;});
        };
        string message;
        if (hasColumn("normalFactor")) message=say(
            "这里的等级差是奇波等级高于连结力的数值。倍率乘在基础捕获率上，不能直接当成成功率。",
            "此處等級差為奇波等級高於連結力的數值。倍率須乘上基礎捕獲率，無法單獨視為成功率。",
            "キボのレベルが連結力を上回る差です。倍率を基礎捕獲率に掛けます。倍率だけでは成功率は分かりません。");
        else if (hasColumn("reserve")) message=say(
            "这里列出可轮换的候选角色，点姓名查资料，进入试配时选三人。",
            "這裡列出可輪換的候選角色，點姓名查資料，進入試配時選三人。",
            "交代候補を含む一覧です。名前から詳細を開き、編成では3人を選びます。");
        else if (hasColumn("workStart")) message=say(
            "攻略给出世界等级 1 的初始范围。玩家实际获得时的工种资质另见野外或孵化日报。",
            "攻略列出世界等級 1 的初始範圍。玩家實際取得時的工種資質另見野外或孵化日報。",
            "世界レベル1での参考範囲です。入手時の作業適性はフィールド・孵化日報で確認できます。");
        else if (hasColumn("listedEnd")) message=say(
            "原表可能包含已结束的卡池。请对照所选服务器的活动日历。",
            "原表可能包含已結束的卡池。請對照所選伺服器的活動日曆。",
            "終了済みの募集を含みます。サーバーごとの日程を確認してください。");
        else if (hasColumn("rankOpinion") || hasColumn("rerollTier") || hasColumn("rotationOrder") || hasColumn("skillOrder"))
            message=say("作者推荐，适用场景和版本可能不同。","作者建議，適用情境和版本可能不同。","攻略上の一例です。バージョンや戦闘条件で変わります。");
        if (message.empty()) return {};
        auto line="<p class=atlas-meta>"+message+"</p>";
        if (hasColumn("reserve")) line+="<nav class=atlas-links>"+Choice(ToolAddress("squad"),SquadName()+" →",false)+"</nav>";
        return line;
    }
