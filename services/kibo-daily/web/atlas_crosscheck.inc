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
            std::vector<string_view> sources;
        };
        std::vector<Detail> lines;
        std::map<std::pair<string,string>,size_t> seen;
        for (auto index:subject.articles) {
            auto& row=data.matches->links[index];
            if (!row.note || row.manual.first!=life::Count) continue;
            for (auto& [key,value]:row.note->fields) {
                if (key=="eventStart" || key=="eventEnd" || ranks.at({row.site->key,key})!=ReadingPriority(row.page->language)) continue;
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
                auto [it,added]=seen.emplace(std::pair{FactLabel(field),display},lines.size());
                if (added) lines.push_back({field,std::move(display),{}});
                auto& sources=lines[it->second].sources;
                if (std::find(sources.begin(),sources.end(),row.site->name)==sources.end()) sources.push_back(row.site->name);
            }
        }
        if (lines.empty()) return {};
        // Keep conflicting readings together. Sorting is stable so the
        // order of an action sequence or recipe stays intact.
        std::map<string_view,size_t> first;
        for (auto& line:lines) first.try_emplace(line.key,first.size());
        std::stable_sort(lines.begin(),lines.end(),[&](const Detail& a,const Detail& b){
            return first.at(a.key)<first.at(b.key);
        });
        std::array<string,5> parts;
        std::array<size_t,5> count{};
        for (auto& [key,value,sources]:lines) {
            string publishers;
            for (auto publisher:sources) {
                if (!publishers.empty()) publishers+=" · ";
                publishers+=Escape(publisher);
            }
            const auto group=readings::One(key,{"workStart","job","work","mount","home","riding","craft","husbandry","farm","jobName","牧场产物"})?1:
                readings::One(key,{"rotationOrder","skillOrder","ultOrder","noUltOrder","setFour","mainEffect","role","lineup",
                    "statFocus","gearSet","combatRole","partners","signature","rankOpinion","rerollTier","weapon","skills","levelMultiplier",
                    "skillCount","attribute","元素","適配角色","对决标签","获得印记","コスト","traits"})?2:
                readings::One(key,{"dex","elements","rarity","category","stars","rar","type","st","tags","class","jpName","alias","catalogId","grade","size","race","height","类别"})?0:
                readings::One(key,{"line","evolutionPath","eggReference","evolves","loot","击杀掉落","fieldGuide","obtain"})?3:4;
            ++count[group];
            parts[group]+=Summary(FactLabel(key),FieldLinks(value,key)+Credit(publishers));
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
