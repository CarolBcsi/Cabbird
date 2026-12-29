    enum Subject { Start, Party, Training, Ranch, Exploration, Challenge, TopicCount };
    struct Bookmark {
        string title,credit,link;
    };
    using ReadingList=std::array<std::vector<Bookmark>,TopicCount>;
    static Subject Category(string_view slug) {
        auto has=[&](string_view part) {return slug.find(part)!=string_view::npos;};
        if (has("home") || has("hous") || has("farm") || has("ranch")) return Ranch;
        if (has("where-to") || has("place") || has("flying") || has("location") ||
            has("explor") || has("scenic") || has("entrust") || has("catch")) return Exploration;
        if (has("achiev") || has("abyss") || has("festival") || has("hunting") || has("world-difficulty"))
            return Challenge;
        if (has("kibo") && !has("partners")) return Training;
        if (has("battle") || has("team") || has("combat") || has("element") || has("seals") ||
            has("build") || has("party") || has("partners")) return Party;
        if (has("egg") || has("gear") || has("equipment") || has("lingzi") || has("character-") ||
            has("soul-") || has("growth") || has("favorability")) return Training;
        return Start;
    }
    std::array<string,TopicCount> Subjects() const {
        if (lang==3) return {"First steps","Team building","Growth","Homestead","Exploration","Challenges"};
        return {say("开荒与抽卡","開荒與抽卡","序盤・ガチャ"),say("组队与实战","組隊與實戰","編成・戦闘"),
            say("培养与进化","培育與進化","育成・進化"),say("家园与生产","家園與生產","ホーム・生産"),
            say("地图与收集","地圖與收集","探索・収集"),say("成就与挑战","成就與挑戰","実績・挑戦")};
    }

    ReadingList Reading() const {
        ReadingList topics;
        auto titles=Subjects();
        auto add=[&](Subject topic,string title,string credit,string url,string_view aliases={}) {
            if (Match(titles[topic]) || Match(title) || Match(credit) || Match(aliases) ||
                (lang==1 && Match(web::Traditional(title))))
                topics[topic].push_back({std::move(title),std::move(credit),std::move(url)});
        };
        // The language badge is part of the credit when a recommendation
        // has no translation in the current edition. Keep the original title.
        if (lang<2) {
            if (lang==1) {
                add(Party,"六套隊伍的搭配和出場順序","CD喜德 · YouTube","https://www.youtube.com/watch?v=f0h8O1P_yq4");
                add(Training,"面板、因子、潛能和週本","CD喜德 · YouTube","https://www.youtube.com/watch?v=cT0AmGYo9Bo");
                add(Training,"捕捉、進化與因子培育","OSLink","https://www.oslink.io/tw/blog/guide/azur-promilia-kibo-guide.html");
            }
            add(Training,"稀有奇波、每周限次与孵化限定","GachaOwl","https://gachaowl.com/zh/games/azur-promilia/guides/rare-kibo/","蛋池 孵蛋 异色 星彩");
            add(Ranch,"備貨兩批與賣出時機","CD喜德 · 繁中 · YouTube","https://www.youtube.com/watch?v=dvNQwJsR1xw","家园 交易 备料 涨价 取引所");
            add(Ranch,"布鲁达也能看懂的家园指南","坐看云起i · B站","https://www.bilibili.com/opus/1275885877130690566","派驻 生产 耕作 奇波");
            add(Party,"六套开荒和后期配队","TapTap","https://www.taptap.cn/moment/875383756343479576");
            add(Party,"源千代的队友、奇波与输出循环","B站","https://www.bilibili.com/video/BV1rQmZzzEfN/","源·千代 104001");
            add(Party,"末音雷队的打法和配置","TapTap","https://www.taptap.cn/moment/878650764073897841");
            add(Party,"红宝石配装与奇波选择","B站","https://www.bilibili.com/video/BV1LekQzFE2B/");
            add(Party,"零弦源千代的十五种搭配","moligod","https://moligod.cn/t/01a2a323-cf06-7ced-887d-c1eee26c3476","源·千代 104001");
            add(Party,"常用五星的实战和搭档","B站","https://www.bilibili.com/video/BV15ckHz3E4F/");
            add(Exploration,"花会缘结之约的结局与限时成就","B站","https://www.bilibili.com/video/BV1SqkszGEFu/","涂山小玉 一车面包人 试炼");
            add(Training,"奇波培养和放生取舍","B站","https://www.bilibili.com/video/BV1P4k2z8Eis/");
            add(Training,"角色升级与突破所需材料","ALE Lab","https://project-alelab.com/zh-cn/azur-promilia/materials/character-progression-lookup");
            add(Training,"装备养成材料","ALE Lab","https://project-alelab.com/zh-cn/azur-promilia/progression/equipment");
            add(Exploration,"新芽山谷和弗利斯收集路线","B站","https://www.bilibili.com/video/BV1PsymzqEe1/","解谜 宝箱 阅读物 拍照");
            add(Challenge,"隐藏条件与常见误区","洛可可 · TapTap","https://www.taptap.cn/moment/878385765464146400","成就 帽子 菜鸡 黄金作物 宿舍");
            add(Ranch,"家园用工和坐骑选择","GachaOwl","https://gachaowl.com/zh/games/azur-promilia/guides/kibo/");
            add(Ranch,"家园建设答疑","TapTap","https://www.taptap.cn/moment/878414171861942496");
            struct Section {Subject group;const char* name;const char* path;};
            static constexpr Section index[]={
                {Exploration,"地图标记与路线","map"},{Exploration,"剧情与任务","task"},{Exploration,"阅读物","reading"},
                {Exploration,"载具","vehicle"},{Exploration,"奇波捕获","capture"},{Exploration,"敌人","enemy"},
                {Start,"教程","guide"},{Start,"公测活动和奖励","events"},{Start,"官方概率公示","probability"},
                {Start,"影像资料","videos"},{Ranch,"果树计算器","orchard"},{Ranch,"生产和设施","home"},
                {Ranch,"排班","pet/assignment"},{Ranch,"商店","market"},{Ranch,"料理","food"},
                {Party,"队伍装配","team"},{Training,"潜能训练","pet/training"},{Training,"角色养成清单","plan"},
                {Challenge,"日渡尘影","abyss"},{Challenge,"副本","dungeon"},{Challenge,"奇波对决","kiboduel"}};
            for (const auto& entry:index)
                add(entry.group,entry.name,"星原档案室","https://promilia.wiki/"s+entry.path);
        } else if (lang==2) {
            add(Training,"タマゴごとの候補、潜在能力と因子","ほおずきラボ","https://hohzuki-tries.com/azurpromilia-kibo-eggs/","孵化 特性 キボ");
            add(Training,"タマゴの特性と種類ごとの比較","Ennead","https://promilia.ennead.cc/ja/eggs/guide","卵 孵化 キボ");
            add(Party,"編成例とキボ・アニマの選択","GamsGo","https://www.gamsgo.com/ja/blog/azur-promilia-best-team");
            add(Party,"キャラ別の編成候補","Azur Promilia DB","https://azurpromiliadb.com/ja/teams");
            add(Party,"編成の組み方と使用例","キボ速","https://kibosoku.com/archives/osusume-party-hensei-x-matome/");
            add(Training,"キボ23体の入手場所と相性","Hohzuki","https://hohzuki-tries.com/azurpromilia-recommended-kibo/");
            add(Start,"攻略ガイド一覧","ALE Lab","https://project-alelab.com/azur-promilia/guides");
            add(Exploration,"ワールドマップ","星原資料室","https://promilia.wiki/ja/map");
        } else {
            add(Training,"Hatching and egg bonus traits","Ennead","https://promilia.ennead.cc/eggs/guide","hatch Kibo breeding odds");
            add(Party,"Team rotations and builds","Azur Promilia Hub","https://azurpromiliahub.com/en/teams/");
            add(Party,"Team suggestions by role","EOG.GG","https://eog.gg/games/azur-promilia/teams/");
            add(Ranch,"Dishes and effects","Hideout Guides","https://hideoutguides.com/games/azur-promilia/database/food");
        }
        if (auto& chapter=data.tactics.shelves[lang];chapter) {
            for (const auto& [slug,title]:chapter->hub)
                add(Category(slug),title,"AzuPro Hub",strategy::Hub(lang)+slug+"/",slug);
            for (const auto& [slug,title]:chapter->articles) {
                bool cn=lang<2;
                auto url=string(strategy::base[lang])+(cn?"systems/":"guides/")+slug+"/";
                add(Category(slug),title,cn?"Yuanaruru":"PromiliaDex",url,slug);
            }
        }
        if (lang<2) {
            // A second Chinese source. Explicitly mark the original script.
            if (auto& other=data.tactics.shelves[4];other) for (auto& [slug,title]:other->articles)
                add(Category(slug),title,"PromiliaDex · 繁中",strategy::Article(4,slug),slug);
        } else {
            auto chapter=[&](Subject group,const char* sub,const char* ja,const char* en) {
                const auto prefix=lang==2 ? "ja/" : "";
                add(group,lang==2 ? ja:en,"Ennead","https://promilia.ennead.cc/"s+prefix+sub);
            };
            chapter(Exploration,"requests","依頼","Requests");
            chapter(Exploration,"library","書籍・アニマの物語","Books and Anima stories");
            chapter(Training,"star-blessings","星祝","Star Blessings");
            chapter(Training,"field-exp","フィールド討伐経験値","Field experience");
            chapter(Ranch,"stations","作業施設","Stations");
            chapter(Ranch,"sell-goods","商品の売却","Trade goods");
            chapter(Ranch,"ranch","キボ牧場","Ranch");
            chapter(Ranch,"food","料理","Food");
        }
        return topics;
    }
    string Route(Subject type) const {
        constexpr std::array<std::array<string_view,3>,TopicCount> books{{
            {"codes","hero","kibo"},{"team","build","gear"},{"egg","factor","anima"},
            {"home","talent","item"},{"field","kibo","egg"},{"achieve","team","field"}
        }};
        string out;
        for (auto key:books[type]) out+=Choice(PlanURL(key,0,{}),Label(key)+" →",false);
        return "<nav class=atlas-links>"+out+"</nav>";
    }
    static string InkTitle(string_view name) {
        string out;
        for (std::size_t i=0;i<name.size();) {
            auto next=i+1;
            if (static_cast<unsigned char>(name[i])>=128) {
                while (next<name.size() && (static_cast<unsigned char>(name[next])&0xc0)==0x80) ++next;
            } else if (name[i]==' ') {
                out+=" ";
                ++i;
                continue;
            } else {
                while (next<name.size() && name[next]!=' ' && static_cast<unsigned char>(name[next])<128) ++next;
            }
            out+="<span>"+Escape(name.substr(i,next-i))+"</span>";
            i=next;
        }
        return out;
    }
    string ReadRoom(bool results=false) const {
        if (results && query.empty()) return {};
        auto all=Reading();
        auto titles=Subjects();
        string headings,bodyText;
        constexpr std::array marks{Glyph::Sparkles,Glyph::Gem,Glyph::Egg,Glyph::House,Glyph::MapPin,Glyph::BookOpen};
        std::size_t total=0,groups=0;
        for (std::size_t i=0;i<all.size();++i) {
            const auto& links=all[i];
            if (links.empty()) continue;
            total+=links.size();
            ++groups;
            if (results) continue;
            auto id="read-"+to_string(i);
            headings+=Choice("#"+id,Icon(marks[i])+titles[i],false);
            auto lead=std::min<std::size_t>(links.size(),query.empty()?3:10);
            bodyText+="<section id="+id+" class=field-notes><header><h3>"+Icon(marks[i])+
                    "<span class=ink-title>"+InkTitle(titles[i])+"</span> <small>"+to_string(links.size())+"</small></h3>"+
                    (query.empty() ? Route(static_cast<Subject>(i)):""s)+"</header>";
            auto lines=[&](std::size_t first,std::size_t last) {
                string body;
                for (auto j=first;j<last;++j) {
                    auto& x=links[j];
                    auto credit=x.credit;
                    if (lang==1 && credit!="PromiliaDex · 繁中" && credit!="Yuanaruru" &&
                        credit!="AzuPro Hub" && credit!="OSLink" && !credit.ends_with("YouTube")) credit+=" · 简中";
                    body+="<a href=\""+ArticleURL(x.link)+"\" class=reference-link><span>"+Escape(x.title)+
                        "</span><small>"+Escape(credit)+" →</small></a>";
                }
                return body;
            };
            bodyText+=lines(0,lead);
            if (links.size()>lead) bodyText+="<details><summary>"+say("继续看","繼續看","もっと見る")+" · "+
                to_string(links.size()-lead)+"</summary><div>"+lines(lead,links.size())+"</div></details>";
            bodyText+="</section>";
        }
        if (results) {
            if (!total) return {};
            return "<nav class=atlas-links>"+Choice(PlanURL("guides",0,{},true),Label("guides")+" · "+
                Escape(f.q)+" · "+to_string(total)+" →",false)+"</nav>";
        }
        string out;
        if (total) {
            auto nav=groups<=1 ? ""s:"<nav>"+headings+"</nav>";
            auto title=query.empty() ? Label("guides")+" <small>"+to_string(total)+"</small>" :
                "「"+Escape(f.q)+"」";
            out="<div class=reading-shelf><header><h2>"+title+"</h2>"+nav+"</header>"+bodyText+"</div>";
        }
        auto extra=Sources(true);
        string directory;
        if (!extra.empty()) directory+="<h3>"+say("各站专题","各站專題","サイト別の資料")+"</h3>"+extra;
        if (query.empty()) {
            string other;
            for (const auto& [code,name]:{std::pair{"fr","Français"},{"ko","한국어"},{"es","Español"},
                                          {"pt","Português"},{"id","Indonesia"},{"vi","Tiếng Việt"}})
                other+=Choice(SourceAddress("dex","guides",code),name+" →"s,false);
            directory+="<details class=atlas-skill><summary>PromiliaDex · "+say("更多语言","更多語言","その他の言語")+
                "</summary><nav class=atlas-links>"+other+"</nav></details>";
        }
        if (!directory.empty()) return out+"<div id=sources>"+directory+"</div>";
        return "<div id=sources>"+(out.empty()?Empty():out)+"</div>";
    }
