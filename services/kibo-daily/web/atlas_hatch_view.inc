    string EggDuration(int seconds) const {
        string time;
        auto put=[&](int n,const string& unit) {
            if (n) time+=(time.empty() ? "" : " "s)+to_string(n)+unit;
        };
        put(seconds/3600,say(" 小时"," 小時","時間"));
        put(seconds/60%60,say(" 分"," 分","分"));
        put(seconds%60,say(" 秒"," 秒","秒"));
        return time;
    }
    string EggReel(const library::Row& listing) const {
        if (listing.pool.size()<7) return {};
        string first;
        for (int id:listing.pool) {
            auto portrait=Portrait(f,id,46,true);
            if (portrait.empty()) continue;
            first+="<span>"+portrait+Escape(PetTitle(id))+"</span>";
        }
        if (first.empty()) return {};
        const auto pace=listing.pool.size()>24 ? "far" : listing.pool.size()>12 ? "mid" : "near";
        return "<div class=\"egg-reel "+string(pace)+"\" hidden><label><input type=checkbox>"
            "<i aria-hidden=true></i><span>"+say("轮看外观","輪看外觀","姿を順に見る")+
            "</span><strong>"+say("暂停","暫停","一時停止")+"</strong></label>"
            "<div aria-hidden=true><div class=egg-roll><div>"+first+"</div><div>"+first+"</div></div></div></div>";
    }
    // A reported ID can predate (or outlive) the publisher's catalogue.
    // Never substitute another object's name, picture, probability or pool.
    string PendingRecord(string_view book,int id) const {
        if (!id) return Empty();
        string title=Label(book)+" #"+to_string(id);
        auto out="<section class=\"atlas-focus pending-record\"><div><h2>"+title+"</h2><p>"+
            say("图鉴还没有这个编号的确切资料。可按原编号查本服日报，或浏览已收录的条目。",
                "圖鑑還沒有這個編號的確切資料。可按原編號查本服日報，或瀏覽已收錄的條目。",
                "この番号の図鑑データは未確認です。同じ番号の日報を確認するか、収録済みの一覧をご覧ください。")+
            "</p><nav class=atlas-links>";
        auto report=[&](int source,string label) {
            auto target=TopicFilter(f,source);
            if (book=="kibo") target.species=id;
            if (book=="egg") {
                target.egg=id;
                if (f.source==-5 && f.egg==id) {target.species=f.species;target.affix=f.affix;}
            }
            if (book=="hero" || book=="anima") {
                target.item=id;target.category=book=="hero"?1:9;
            }
            out+=Choice(Url(target,"view"),label+" →",false);
        };
        if (book=="kibo") report(3,say("查野外统计","查野外統計","フィールド集計"));
        if (book=="egg" || book=="kibo") report(-5,say("查孵化统计","查孵化統計","孵化集計"));
        if (book=="hero" || book=="anima") report(12,say("查抽卡统计","查抽卡統計","ガチャ集計"));
        if (book=="anima") report(13,say("查记忆拆封","查記憶拆封","記憶開封の集計"));
        return out+Choice(AtlasUrl(f,book),Label(book)+say("列表","列表","一覧"),false)+"</nav></div></section>";
    }
    string EggStudy(int id,const library::Row& row,bool fromGuide) const {
        auto target=TopicFilter(f,-5);
        target.egg=id;
        if (f.source==-5 && f.egg==id) {
            target.affix=f.affix;
            target.species=f.species;
        }
        string out="<nav class=\"atlas-links egg-reports\">"+Choice(Url(target,"view"),
            say("看这颗蛋的孵化统计","看這顆蛋的孵化統計","このタマゴの孵化集計"),false);
        auto all=target;
        all.species=0;
        all.affix=-2;
        if (target.species || target.affix!=-2)
            out+=Choice(Url(all,"view"),say("全部孵出结果","全部孵出結果","全ての孵化結果"),false);
        out+=Choice(Url(all,"modifiers"),say("实测词缀组合","實測詞綴組合","観測した特性の組み合わせ"),false)+"</nav>";
        const auto& record=Sheet("table")[library::Egg];
        const auto* published=library::Find(Sheet("table"),library::Egg,id);
        if (fromGuide && !row.pool.empty()) {
            out+="<details class=atlas-skill><summary>"+SheetName("guide")+" · "+
                say("候选摘录","候選摘錄","候補の抜粋")+" "+to_string(row.pool.size())+" / "+
                to_string(row.extra)+"</summary><div class=atlas-path>";
            for (int pet:row.pool) out+=PetAnchor(pet);
            out+="</div></details>";
        }
        if (!published) return out;
        if (!record->hatch || !record->hatch->eggs.contains(id)) {
            out+="<p>"+say("蛋池候选，顺序不代表概率。","蛋池候選，順序不代表機率。",
                            "孵化候補です。表示順は確率を示しません。")+"</p><div class=atlas-path>";
            for (int pet:published->pool) out+=PetAnchor(pet);
            return out+"</div>";
        }
        const auto& egg=record->hatch->eggs.at(id);
        if (fromGuide && !published->effect.empty()) out+="<p class=atlas-meta>"+SheetName("table")+" · "+
            Escape(Ink(published->effect))+"</p>";
        out+="<section class=egg-reading><dl class=egg-facts>"+
            Summary(say("基础孵化时间","基礎孵化時間","基本孵化時間"),EggDuration(egg.seconds))+
            Summary(say("候选奇波","候選奇波","候補のキボ"),to_string(published->pool.size()))+
            Summary(say("候选池","候選池","抽選プール"),to_string(egg.groups.size()));
        if (!egg.guarantees.empty()) {
            string pets;
            for (auto [pet,_]:egg.guarantees) pets+=PetAnchor(pet,false);
            out+=Summary(say("保底关联","保底關聯","確定枠"),pets);
        }
        out+="</dl>"+EggReel(*published)+"<p class=atlas-meta>"+ScopeNote()+"</p>";
        if (record->hatch->rules.contains(id))
            out+=EggParameters(id,egg,record->hatch->rules.at(id));
        out+="<nav class=atlas-links>"+Choice(EggPlannerURL(id),say("按本服蛋池试算","依本服蛋池試算","サーバー別の孵化計算")+" →",false)+"</nav>";
        out+="<p class=egg-footnote>"+say("权重只在同一池内比较。跨池抽取和保底会改变实际结果。点奇波查养成，点实测看玩家孵出了多少。",
            "權重只在同一池內比較。跨池抽取和保底會改變實際結果。點奇波查培育，點實測看玩家孵出了多少。",
            "重みは同じプールの中だけで比べます。プール選択や確定枠によって結果は変わります。名前から育成、集計から孵化記録を開けます。")+"</p>";
        for (const auto& [key,group]:egg.groups) {
            std::int64_t total{};
            for (auto [_,weight]:group) total+=weight;
            out+="<h3><span>"+say("候选池","候選池","抽選プール")+" "+to_string(key)+"</span>"+
                (record->hatch->rules.contains(id)?" · "+Odds(record->hatch->rules.at(id).chances.at(key)/10000.):""s)+
                " <small>"+say("总权重","總權重","重み合計")+" "+Format(total)+"</small></h3><ul class=egg-members>";
            for (auto [pet,weight]:group) {
                auto match=all;match.species=pet;
                out+="<li>"+PetAnchor(pet)+"<b>"+Format(weight)+"</b><a href=\""+Url(match,"view")+
                    "\" aria-label=\""+Escape(PetTitle(pet))+" · "+say("孵化实测","孵化實測","孵化集計")+"\">"+
                    say("实测","實測","集計")+" →</a></li>";
            }
            out+="</ul>";
        }
        out+="<details class=\"atlas-skill egg-traits\"><summary>"+say("孵化前的词缀","孵化前的詞綴","孵化前の特性")+
            "</summary><dl class=atlas-facts>";
        for (auto [count,weight]:egg.quantities)
            out+=Summary(to_string(count)+say(" 条"," 條"," 個"),say("权重 ","權重 ","重み ")+Format(weight));
        out+="</dl>";
        if (egg.quantities.rbegin()->first) {
            out+="<p class=atlas-meta>"+say("以下是词缀抽取权重，不是效果触发率。只有单独出现时，才计入对应的单词缀实测。",
                "以下是詞綴抽取權重，不是效果觸發率。只有單獨出現時，才計入對應的單詞綴實測。",
                "以下は特性の抽選の重みです。効果の発動率とは異なります。単独の集計はその特性しかない卵を対象にします。")+
                "</p><ul class=egg-qualities>";
            for (auto [trait,weight]:egg.traits) {
                const auto& [name,description]=record->hatch->labels.at(trait);
                auto title=Escape(Ink(name));
                out+="<li><span><b>"+title+"</b> · "+Format(weight)+"<small>"+Escape(Ink(description))+"</small></span>";
                if (egg.quantities.contains(1) && trait<=12) {
                    auto only=all;only.affix=1<<(trait-1);
                    out+=Choice(Url(only,"view"),AffixName(f,only.affix)+" →",false);
                }
                out+="</li>";
            }
            out+="</ul>";
        }
        out+="</details>";
        auto fast=f;fast.q=lang==2 ? "タマゴ" : Ink("孵化时间");
        fast.page=1;fast.book="talent";fast.collection="table";fast.atlasPick=0;
        out+="<nav class=atlas-links>"+Choice(AtlasUrl(fast,"talent",0,true),
            say("缩短孵化时间的天赋","縮短孵化時間的天賦","孵化時間を短縮する才能"),false)+
            Choice(AtlasUrl(f,"factor"),Label("factor")+" →",false)+
            Attribution(lang==2 ? "https://hohzuki-tries.com/azurpromilia-kibo-eggs/" :
                lang==3 ? "https://promilia.ennead.cc/eggs/guide" : "https://gachaowl.com/zh/games/azur-promilia/guides/rare-kibo/",
                lang==2 ? "タマゴの中身と潜在能力" : lang==3 ? "Hatching guide" : Ink("稀有奇波获取攻略"))+
            "</nav></section>";
        return out;
    }
