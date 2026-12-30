// Public field guide. A change to the original-language edition never
// reassigns community results, account data, or codes to a different server.
namespace {
namespace library=web::library;
namespace strategy=web::tactics;
namespace readings=web::sources;
namespace maps=web::explore;
namespace combat=web::battle;
namespace encounter=web::encounter;
namespace toolbox=web::planner;
namespace journey=web::journey;
namespace exchange=web::exchange;
namespace life=web::life;
namespace rosters=web::rosters;
namespace odds=web::odds;
namespace wish=web::observation;
namespace lab=web::petlab;
namespace station=web::station;
namespace vitals=web::vitals;
using web::Directory;

struct AtlasView {
    const Filter& f;
    const Directory& data;
    const Words say;
    const string language;
    const std::size_t lang;
    const string query;

    explicit AtlasView(const Filter& filter,const Directory& directory)
        :f(filter),data(directory),say{f},
         language(!f.edition.empty() ? f.edition : f.region=="jp" ? "ja-JP" : f.region=="global" ? "en-US" :
                  f.language=="zh-TW" ? "zh-TW" : "zh-CN"),
         lang(language=="en-US" ? 3 : language=="ja-JP" ? 2 : language=="zh-TW" ? 1 : 0),
         query(web::heroes::detail::Fold(f.q)) {}

    string Ink(string_view raw) const { return lang==1 ? web::Traditional(raw) : string(raw); }
    bool Match(string_view s) const {
        return query.empty() || web::heroes::detail::Fold(s).find(query)!=string::npos;
    }
    string Label(string_view key) const {
        if (key=="kibo") return say("奇波","奇波","キボ");
        if (key=="hero") return say("角色","角色","キャラクター");
        if (key=="anima") return say("灵子","靈子","アニマ");
        if (key=="egg") return say("奇波蛋","奇波蛋","タマゴ");
        if (key=="factor") return say("因子","因子","因子");
        if (key=="talent") return say("家园天赋","家園天賦","ホーム才能");
        if (key=="item") return say("道具","道具","アイテム");
        if (key=="gear") return say("装备","裝備","装備");
        if (key=="farm") return say("生产","生產","生産");
        if (key=="work") return say("派驻","派駐","配置");
        if (key=="tutorial") return say("玩法教程","玩法教學","チュートリアル");
        if (key=="enemy") return say("敌人","敵人","敵");
        if (key=="vehicle") return say("载具","載具","乗り物");
        if (key=="study") return say("升级","升級","経験値");
        if (key=="field") return say("地图","地圖","マップ");
        if (key=="codes") return say("兑换码","兌換碼","シリアルコード");
        if (key=="stage") return say("关卡","關卡","ステージ");
        if (key=="food") return say("料理","料理","料理");
        if (key=="trade") return say("交易","交易","売却品");
        if (key=="reading") return say("书籍","書籍","書籍");
        if (key=="blessing") return say("星祝","星祝","星祝");
        if (key=="ranch") return say("牧场","牧場","牧場");
        if (key=="achieve") return say("成就","成就","実績");
        if (key=="team") return say("配队","組隊","編成");
        if (key=="build") return say("配装","配裝","装備例");
        if (key=="home") return say("家园","家園","ホーム");
        if (key=="life") return say("生活手册","生活手冊","生活ガイド");
        if (key=="guides") return say("攻略","攻略","攻略");
        if (key=="sources") return say("资料站","資料站","資料室");
        if (key=="news") return say("动态","動態","お知らせ");
        if (key=="map") return say("互动地图","互動地圖","マップ");
        if (key=="tools") return say("工具","工具","ツール");
        return say("综合搜索","綜合搜尋","横断検索");
    }
    string Link(string_view key,int id=0,string_view collection={},string_view ref={}) const {
        auto next=f;
        next.entry=id;
        next.atlasPick=0;
        next.reference=ref;
        next.collection=collection;
        next.book=key;
        if (key!=f.book) {
            next.page=1;
            if (f.book!="all") next.q.clear();
        }
        return AtlasUrl(next,key,id,true);
    }
    static string Choice(const string& url,const string& name,bool current) {
        if ((!url.starts_with("/") && !url.starts_with("#") && !url.starts_with("?")) ||
            url.starts_with("//") || url.find_first_of("\\\r\n\t\"")!=string::npos) return Credit(name);
        return "<a href=\""+url+"\""+(current ? " aria-current=page" : "")+">"+name+"</a>";
    }
#include "atlas_finder.inc"
    static constexpr std::array sections{"kibo","hero","team","build","anima","blessing",
                                          "egg","factor","gear","study","talent",
                                          "home","work","farm","food","trade","ranch","life",
                                          "field","item","vehicle","enemy","stage","achieve","reading","tutorial","codes","map","tools","guides","sources","all"};
    Bookmarks Neighbors() const {
        const auto index=std::find(sections.begin(),sections.end(),f.book)-sections.begin();
        auto page=[&](std::size_t position) {
            auto chapter=std::string_view(sections[position%sections.size()]);
            int scene=chapter=="hero" || chapter=="team" || chapter=="build" ? 12 :
                chapter=="field" || chapter=="kibo" || chapter=="all" ? 3 :
                chapter=="egg" || chapter=="factor" || chapter=="talent" ? -5 :
                chapter=="gear" || chapter=="anima" ? 13 :
                chapter=="home" || chapter=="farm" || chapter=="work" || chapter=="guides" ? 9 : 0;
            return AdjacentPage{AtlasUrl(f,chapter),Label(chapter),scene};
        };
        return {page(index+sections.size()-1),page(index+1)};
    }
    string Menu() const {
        string out="<nav class=atlas-nav aria-label=\""+AtlasTitle(say)+"\">";
        // Keep native links and the same reading order in the page footer.
        // Radio groups let the player switch shelves with the arrow keys,
        // including when scripts are off or the browser restores a tab.
        const std::array names{say("伙伴","夥伴","仲間"),say("养成","養成","育成"),
            say("家园","家園","農園"),say("探索","探索","探索"),say("攻略","攻略","攻略"),say("全部","全部","一覧")};
        constexpr std::array<std::size_t,6> begin{0,6,11,18,25,sections.size()};
        string shelves;
        for (std::size_t i=0;i<names.size();++i) {
            auto id="shelf-"+to_string(i);
            const bool all=i+1==names.size();
            bool active=false;
            if (!all) {
                shelves+="<div class=\"shelf "+id+"\" id=\"items-"+id+"\">";
                for (auto n=begin[i];n<begin[i+1];++n) {
                    auto name=sections[n];
                    auto next=f;
                    next.q.clear();next.page=1;next.book=name;next.entry=next.atlasPick=0;
                    next.reference.clear();next.collection.clear();
                    shelves+=Choice(AtlasUrl(next,name),Label(name),f.book==name);
                    active|=f.book==name;
                }
                shelves+="</div>";
            }
            out+="<input type=radio name=atlas-shelf id="+id+(active?" checked"s:""s)+
                (all?""s:" aria-controls=\"items-"+id+"\"")+"><label for="+id+
                "><span>"+names[i]+"</span></label>";
        }
        out+=shelves;
        out+="</nav><div class=atlas-locale><div role=group aria-label=\""+say("服区","伺服器","サーバー")+"\">";
        for (auto region:{"jp","cn","global"}) {
            auto next=f;
            next.region=region;
            next.page=1;
            if (f.region!=region && f.book=="tools" && f.plan.mode=="shops") {
                for (int i=2;i<=7;++i) next.plan.values[i]=0;
            }
            if (f.region!=region && f.book=="tools" && f.plan.mode=="sell") {
                auto values=toolbox::Initial(toolbox::market);
                if (f.plan.calculated) for (int key:{0,1,6,7,9,12,17}) values[key]=f.plan.values[key];
                next.plan.values=values;
                next.plan.stock.clear();next.plan.prices.clear();
            }
            if (next.edition.empty()) {
                if (f.book!="field" && f.book!="achieve" && f.book!="life" && f.book!="sources" && !Strategy()) next.collection.clear();
                if (f.book!="sources") next.reference.clear();
            }
            out+=Choice(AtlasUrl(next,f.book,f.entry,true),Realm(next),f.region==region);
        }
        out+="</div><div role=group aria-label=\""+say("资料语言","資料語言","資料の言語")+"\"><span>"+
            say("资料语言","資料語言","資料の言語")+"</span>";
        constexpr std::array titles{"简中","繁中","日本語","EN"};
        for (std::size_t i=0;i<library::languages.size();++i) {
            auto next=f;
            TranslateAtlas(next,library::languages[i]);
            out+=Choice(AtlasUrl(next,f.book,next.entry,true),titles[i],i==lang);
        }
        if (f.book=="tools" || f.book=="map") return out+"</div></div>";
        auto hint=Strategy() ? say("角色、奇波或作者","角色、奇波或作者","キャラ・キボ・出典") :
            f.book=="sources" ? say("资料站、名称、编号或原文关键词","資料站、名稱、編號或原文關鍵字","サイト・名前・番号・キーワード") :
            f.book=="guides" ? say("主题、作者或资料站","主題、作者或資料站","テーマ・作者・サイト") :
            f.book=="tutorial" ? say("搜索教程、操作或角色","搜尋教學、操作或角色","内容・操作・キャラで検索") :
            f.book=="enemy" ? say("搜敌人、技能、属性或掉落物","搜尋敵人、技能、屬性或掉落物","敵・スキル・属性・ドロップで検索") :
            f.book=="vehicle" ? say("搜索移动方式或特性","搜尋移動方式或特性","移動タイプ・特徴で検索") :
            f.book=="stage" ? say("按关卡、掉落物或敌人查找","依關卡、掉落物或敵人查詢","ステージ・報酬・出現敵") :
            journey::Supports(f.book) ? say("按名称、材料或用途查找","依名稱、素材或用途查詢","名前・素材・用途で検索") :
            f.book=="codes" ? say("搜索兑换码或渠道","搜尋兌換碼或通路","コード・ストアを検索") :
            say("搜索名称、编号或技能","搜尋名稱、編號或技能","名前・番号・スキルを検索");
        out+="</div></div><form class=atlas-search method=get action=\"/atlas#entries\">"+
            Hidden("region",f.region)+Hidden("book",f.book)+ViewFields(f);
        if (!f.edition.empty()) out+=Hidden("edition",f.edition);
        if (f.period!=7) out+=Hidden("period",to_string(f.period));
        if (!f.day.empty()) out+=Hidden("day",f.day);
        if (f.language=="zh-CN" && (f.edition=="zh-TW" || f.edition=="ja-JP")) out+=Hidden("lang",f.language);
        if (f.achievementPoints>=0) out+=Hidden("points",to_string(f.achievementPoints));
        if (Strategy() && f.entry) out+=Hidden("entry",to_string(f.entry));
        if (Strategy() && SourceNumber()==4) out+=Hidden("via","dex");
        if (!f.collection.empty()) out+=Hidden("list",f.collection);
        if (f.book=="sources") out+=SourceFields();
        bool options=!Strategy() && !f.entry && f.reference.empty() && f.book!="all" && f.book!="guides" && f.book!="codes" && f.book!="sources";
        auto scope=Label(f.book);
        out+="<input id=atlas-phrase name=q type=search autocomplete=off enterkeyhint=search value=\""+Escape(f.q)+"\" placeholder=\""+hint+
            "\" aria-label=\""+scope+" · "+hint+"\" maxlength=80"+(options?" list=within-"+f.book:
            f.book=="all"?" list=atlas-ideas"s:""s)+"><label for=atlas-phrase>"+scope+
            "</label><button type=submit>"+Icon(Glyph::Compass)+
            say("查找","查找","検索")+"</button>";
        if (!f.q.empty()) {
            auto clear=f;
            clear.q.clear();
            clear.page=1;
            clear.reference.clear();
            out+=Choice(AtlasUrl(clear,clear.book,Strategy()?f.entry:0,true),say("清除","清除","クリア"),false);
        }
        out+="</form><div class=search-tray>";
        if (f.book!="all" && !f.entry && f.reference.empty()) out+=LookupButton();
        if (!f.q.empty() && !f.entry && f.reference.empty()) out+=Choice(NamesURL({},0,f.q),LookupTitle()+" →",false);
        return out+EditionNote()+"</div>"+IdeaList()+Finder();
    }
    string Sources(bool main=false) const {
        string out;
        for (auto publisher:{"Azur Promilia Wiki","Ennead","BWIKI"}) {
            string entries;
            for (const auto& s:atlas::sections) {
                if (s.site!=publisher || (main && !query.empty() && !Match(s.zh) && !Match(s.tw) &&
                    !Match(s.ja) && !Match(s.en) && !Match(s.site))) continue;
                auto name=lang==3 ? s.en : lang==2 ? s.ja : lang==1 ? s.tw : s.zh;
                entries+=Choice(ArticleURL(atlas::SectionUrl(s,language)),Escape(name)+" →",false);
            }
            if (entries.empty()) continue;
            const bool zh=lang<2;
            const auto original=string_view(publisher)=="BWIKI" ? "中文" :
                string_view(publisher)=="Ennead" ? (lang==3 ? "English" : "日本語") :
                lang==0 ? "简体中文" : lang==1 ? "繁體中文" : lang==2 ? "日本語" : "English";
            bool expand=main && ((zh && string_view(publisher)!="Ennead") ||
                (!zh && string_view(publisher)!="BWIKI") || !query.empty());
            out+="<details class=atlas-skill"+string(expand?" open":"")+"><summary>"+publisher+
                 " · "+original+"</summary><nav class=atlas-links>"+entries+"</nav></details>";
        }
        if (!main && f.book!="guides") {
            auto title=say("资料来源与攻略","資料來源與攻略","出典と攻略");
            out="<details class=atlas-index id=sources><summary>"+title+"</summary>"+out+
                "<p>"+Attribution("https://github.com/X-Zero-L/AzurPromiliaData","AzurPromiliaData")+
                " · CN "+Revision(0)+" · JP "+Revision(1)+"</p></details>";
        }
        return out;
    }
    string Revision(std::size_t i) const {
        auto v=data.revisions[i].version;
        return v ? to_string(v) : say("版本待核对","版本待確認","確認中");
    }
    string Empty() const {
        return "<p class=atlas-empty>"+(query.empty() ? say("该来源暂无可核实的条目。","該來源暫無可核對的條目。",
            "この出典には確認済みの項目がありません。") : say("没有找到匹配的条目，可以试试编号或更短的名称。",
            "找不到符合的項目，可改用編號或較短的名稱。","該当する項目がありません。番号や短い名前でも検索できます。"))+
            "</p><nav class=atlas-links>"+TryOthers()+"</nav>";
    }
    string Summary(const string& label,const string& value) const {
        return value.empty() ? ""s : "<div><dt>"+label+"</dt><dd>"+value+"</dd></div>";
    }
    string Photo(const string& src,int size=68,const string& alternate={}) const {
        if (src.empty()) return {};
        return "<img alt=\"\" decoding=async loading=lazy referrerpolicy=no-referrer width="+to_string(size)+
            " height="+to_string(size)+(alternate.empty()?""s:" data-alt-src=\""+Escape(alternate)+"\"")+
            " src=\""+Escape(src)+"\">";
    }
    string Heading(string_view book,std::size_t count) const {
        return "<h2 class=atlas-heading>"+Label(book)+" <small>"+to_string(count)+"</small></h2>";
    }
    struct Card {
        string url,title,meta,photo;
        const library::Row* talent{};
    };
    // Keep rank links individually addressable. Fold only identical clauses within
    // one published family and job. Some JP ranks have different wording.
    struct RankText {
        string before,amount,after;
        bool Alike(const RankText& rhs) const {
            return !amount.empty() && !rhs.amount.empty() && before==rhs.before && after==rhs.after;
        }
    };
    RankText SplitRank(const library::Row& r) const {
        const auto effect=Ink(r.effect);
        auto start=effect.find_first_of("0123456789");
        if (start!=effect.npos) {
            auto end=effect.find_first_not_of("0123456789.",start);
            if (end!=effect.npos) {
                if (effect[end]=='%') ++end;
                else if (effect.compare(end,sizeof("秒")-1,"秒")==0) end+=sizeof("秒")-1;
                else return {effect,{},{}};
                if (start && (effect[start-1]=='-' || effect[start-1]=='+')) --start;
                return {effect.substr(0,start),effect.substr(start,end-start),effect.substr(end)};
            }
        }
        return {effect,{},{}};
    }
    string RankHeader(const Card& card) const {
        const auto& r=*card.talent;
        const auto* job=JobRecord(r.extra);
        auto profession=Escape(Ink(r.category));
        if (job) profession=Choice(Link("work",0,"guide",job->key),profession+" →",false);
        return "<section class=rank-family><div class=rank-name>"+card.photo+"<div><b>"+
            Escape(card.title)+"</b><small>"+profession+"</small></div></div>";
    }
    string EntryLink(const Card& row,std::size_t i,string_view key) const {
        auto detail=row.url;
        auto hash=detail.find('#');
        if (hash!=string::npos && (detail.find("&amp;entry=")!=string::npos ||
            detail.find("&amp;ref=")!=string::npos))
            detail.insert(hash,string("&amp;pick=")+(f.book=="all" ? "a" : f.book=="life" && f.collection.empty() && !f.q.empty()?"l":"")+to_string(i+1));
        return "<a class=atlas-card id=hit-"+string(key)+"-"+to_string(i+1)+" href=\""+detail+"\"";
    }
    string RankFamily(const std::vector<Card>& rows,std::size_t begin,std::size_t end) const {
        const auto base=SplitRank(*rows[begin].talent);
        bool same=!base.amount.empty() && end-begin<=3;
        for (auto i=begin+1;i<end && same;++i) same=base.Alike(SplitRank(*rows[i].talent));
        auto out=RankHeader(rows[begin]);
        out+=same ? "<div class=rank-reading><span class=rank-scale>" :
                    "<div class=rank-lines>"s;
        for (auto i=begin;i<end;++i) {
            const auto& row=rows[i];
            auto lv="Lv."+to_string(row.talent->rank);
            auto effect=Ink(row.talent->effect);
            auto number=same ? SplitRank(*row.talent).amount : effect;
            out+=EntryLink(row,i,"talent")+" aria-label=\""+Escape(row.title+" · "+lv+" · "+effect)+
                "\"><small>"+lv+"</small><b>"+Escape(number)+"</b></a>";
            if (same) out+="<span class=rank-caption aria-hidden=true>"+Escape(base.before)+
                "<b>"+Escape(number)+"</b>"+Escape(base.after)+"</span>";
        }
        if (same) out+="</span>";
        return out+"</div></section>";
    }

    string Cards(string_view book,const std::vector<Card>& rows) const {
        if (rows.empty()) return f.book=="all" ? ""s : Empty();
        const bool all=f.book=="all";
        const std::size_t batch=all ? 4 : 24;
        const auto pages=(rows.size()-1)/batch+1;
        const auto page=all ? std::size_t{1} : std::min(pages,static_cast<std::size_t>(f.page));
        auto begin=(page-1)*batch, end=std::min(begin+batch,rows.size());
        string out=Heading(book,rows.size())+
            (book=="talent" ? "<div class=rank-list>" : "<div class=atlas-list>");
        auto key=string(book);
        string options;
        for (std::size_t i=begin;i<end;++i) {
            const auto& row=rows[i];
            if (!all && !row.title.empty() && row.title.size()<=80)
                options+="<option value=\""+Escape(row.title)+"\"></option>";
            if (row.talent) {
                auto last=i+1;
                while (last<end && row.talent->group>0 && rows[last].talent &&
                       rows[last].talent->group==row.talent->group && rows[last].talent->extra==row.talent->extra &&
                       rows[last].title==row.title && rows[last].talent->category==row.talent->category) ++last;
                out+=RankFamily(rows,i,last);
                i=last-1;
                continue;
            }
            out+=EntryLink(row,i,key)+">"+row.photo+"<span><b>"+
                Escape(row.title)+"</b><small>"+Escape(row.meta)+"</small></span></a>";
        }
        out+="</div>";
        if (!options.empty()) out+="<datalist id=within-"+key+">"+options+"</datalist>";
        if (pages<2) return out;
        if (all) return out+"<p class=atlas-more>"+Choice(Link(book),say("全部","全部","すべての")+Label(book)+" →",false)+"</p>";
        return out+Pager(book,page,pages);
    }
    string Pager(string_view book,std::size_t page,std::size_t pages,int id=0) const {
        string out="<nav class=atlas-pages aria-label=\""+say("翻页","翻頁","ページ送り")+"\">";
        auto advance=[&](std::size_t target,const string& title) {
            auto next=f;
            next.page=static_cast<int>(target);
            auto url=AtlasUrl(next,book,id,true);
            url.replace(url.rfind('#'),string::npos,"#entries");
            return Choice(url,title,target==page);
        };
        if (page>1) out+=advance(page-1,"←");
        for (std::size_t i=1;i<=pages;++i) {
            if (i==1 || i==pages || (i+1>=page && i<=page+1)) out+=advance(i,to_string(i));
            else if (i==page+2 || i+2==page) out+="<span>…</span>";
        }
        if (page<pages) out+=advance(page+1,"→");
        return out+"</nav>";
    }

#include "atlas_strategy.inc"
#include "atlas_field_view.inc"
#include "atlas_pet_view.inc"
#include "atlas_workshop_view.inc"
#include "atlas_library_view.inc"
#include "atlas_journey_view.inc"
#include "atlas_reading.inc"
#include "atlas_tools.inc"
#include "atlas_explore_view.inc"
#include "atlas_life_view.inc"
#include "atlas_recipe_view.inc"
#include "atlas_roster_view.inc"
#include "atlas_sources_view.inc"
#include "atlas_handbook_view.inc"
#include "atlas_content.inc"
