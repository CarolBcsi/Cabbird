
    static string Publisher(std::size_t i) {
        return i<=journey::StageEN ? "Azur Promilia Wiki" :
            i==journey::FoodBW ? "BWIKI" :
            i==journey::Routes || i==journey::FoodCN || journey::EstateSource(i) ? "AzuPro Hub" : "Ennead";
    }
    string LocalText(std::size_t i,const string& s) const {
        if (lang<2 && (i==journey::StarsJP || i==journey::StarsEN)) {
            if (s=="通常攻撃") return Ink("普通攻击");
            if (s=="星極スキル") return Ink("星极技能");
            if (s=="星閃スキル") return Ink("星闪技能");
            if (s=="星響スキル") return Ink("星响技能");
            auto pos=s.find(" +");
            if (pos!=string::npos) {
                auto stat=s.substr(0,pos);
                if (stat=="HP") return Ink("生命值")+s.substr(pos);
                if (stat=="攻撃" || stat=="Attack") return Ink("攻击")+s.substr(pos);
                if (stat=="防御" || stat=="DEF") return Ink("防御")+s.substr(pos);
                if (stat=="EX強度" || stat=="EX Power") return Ink("EX强度")+s.substr(pos);
            }
        }
        if (i==journey::Routes || i==journey::FoodCN || i==journey::FoodBW || i==journey::EstateCN) return Ink(s);
        return s;
    }
    string JourneyLabel(string_view key) const {
        if (key=="@level") return say("推荐等级","推薦等級","推奨レベル");
        if (key=="@sense") return say("解锁星识","解鎖星識","星識レベル");
        if (key=="@story") return say("前置故事","前置故事","ストーリー");
        if (key=="@chest") return say("开箱消耗","開箱消耗","宝箱の受取コスト");
        if (key=="@free") return say("首次免费","首次免費","初回無料");
        if (key=="@clear") return say("通关奖励","通關獎勵","クリア報酬");
        if (key=="@loot") return say("宝箱掉落 · 数量与概率","寶箱掉落 · 數量與機率","宝箱の中身 · 個数と確率");
        if (key=="@foes") return say("登场敌人","登場敵人","出現する敵");
        if (key=="@tier") return say("解锁 → 推荐","解鎖 → 推薦","解放 → 推奨");
        if (key=="@cost") return say("进入条件","進入條件","挑戦条件");
        if (key=="@goal") return say("目标与限制","目標與限制","目標と制限");
        if (key=="@multi") return say("组队挑战","組隊挑戰","マルチプレイ");
        if (key=="@work") return say("制作设施","製作設施","生産施設");
        if (key=="@recipe") return say("所需材料","所需材料","必要素材");
        if (key=="@unlock") return say("解锁途径","解鎖途徑","解放方法");
        if (key=="@full") return say("奇波饱腹值","奇波飽腹值","キボの満腹度");
        if (key=="@theme") return say("题材","題材","分類");
        if (key=="@volume") return say("收集进度","收集進度","収集単位");
        if (key=="@parts") return say("分卷数","分冊數","巻数");
        if (key=="@place") return say("获取地点","取得地點","入手場所");
        if (key=="@cast") return say("适用角色","適用角色","対象キャラ");
        if (key=="@stats") return say("属性","屬性","能力値");
        if (key=="@skill") return say("技能","技能","スキル");
        if (key=="@price") return say("基础售价","基礎售價","基本売値");
        if (key=="@pasture") return say("放牧奇波 · 间隔与数量","放牧奇波 · 間隔與數量","放牧キボ · 生産間隔と個数");
        return string(key);
    }
    static string JourneySite(std::size_t i) {return i<=journey::StageEN ? "wiki" : "guide";}
    string TravelLink(std::size_t i,const journey::Entry& row) const {
        return Link(journey::sources[i].book,0,JourneySite(i),row.key);
    }
#include "atlas_levels.inc"
#include "atlas_book_notes.inc"
    const journey::Entry* OtherMeal(std::size_t i,const journey::Entry& row) const {
        if (i!=journey::FoodCN && i!=journey::FoodBW) return nullptr;
        auto& shelf=data.journey.shelf[i==journey::FoodCN?journey::FoodBW:journey::FoodCN];
        if (!shelf) return nullptr;
        auto it=std::find_if(shelf->rows.begin(),shelf->rows.end(),[&](const auto& e){return e.title==row.title;});
        return it==shelf->rows.end()?nullptr:&*it;
    }
    string JourneyImage(std::size_t i,const journey::Entry& row) const {
        if (journey::StudySource(i) && row.key=="character" && row.icon.empty())
            if (auto* item=Linked(library::Item,400002)) return IconPath(library::Item,400002,*item);
        if (i<=journey::StageEN) {
            if (auto* t=Level(row.key)) return JourneyImage(LevelSite(),*t);
        }
        if (i==journey::Routes) if (auto& p=data.journey.shelf[LevelSite()])
            for (const auto& t:p->rows) if (t.group+" "+t.tag==row.title) return JourneyImage(LevelSite(),t);
        if (!row.icon.empty()) {
            if (journey::TierSource(i) && journey::StageArt(row.icon)) return string(web::guideHost)+row.icon;
            if (i==journey::FoodBW && journey::WikiPhoto(row.icon)) return "https://patchwiki.biligame.com"+row.icon;
            if (i==journey::FoodCN && journey::KitchenPhoto(row.icon)) return "https://img.azuprohub.com"+row.icon;
            if (library::detail::Icon(row.icon)) return string(web::guideHost)+row.icon;
        }
        return {};
    }
    string JourneyPhoto(std::size_t i,const journey::Entry& row,int width) const {
        auto src=JourneyImage(i,row);
        if (i==journey::FoodCN) {
            if (auto* other=OtherMeal(i,row)) {
                auto wiki=JourneyImage(journey::FoodBW,*other);
                if (!wiki.empty()) return Photo(wiki,width,src);
            }
        }
        if (!src.empty()) return Photo(src,width);
        // A pictured encounter or a listed reward, never a generic mascot.
        for (const auto& v:row.details) if (v.role==journey::Enemy && v.id && atlas::Find(data.pets,v.id,f.region))
            return Portrait(f,v.id,width,true);
        for (const auto& v:row.details) if (v.role==journey::Equipment && v.id)
            if (auto* r=Linked(library::Gear,v.id)) {
                auto gear=IconPath(library::Gear,v.id,*r);
                if (!gear.empty()) return Photo(gear,width);
            }
        return {};
    }
    string SearchFor(string_view key,string_view word) const {
        auto next=f;
        next.entry=0;
        next.atlasPick=0;
        next.reference.clear();
        next.collection.clear();
        next.page=1;
        next.book=key;
        next.q=word;
        auto link=AtlasUrl(next,key,0,true);
        link.replace(link.rfind('#'),string::npos,"#entries");
        return link;
    }
    // Use the publisher's unambiguous IDs first. For Wiki pages without
    // IDs keep the exact reference. Never infer an ID from a sprite index.
    struct Reference {string href,image;};
    Reference MaterialRef(library::Kind k,int id,const string& name) const {
        auto target=library::paths[k];
        if (id) {
            for (auto which:{"guide","wiki","table"}) {
                const auto* r=library::Find(Sheet(which),k,id);
                if (!r) continue;
                if (string_view(which)=="guide" && lang<2 && library::Find(Sheet("table"),k,id)) continue;
                return {Link(target,id,which),IconPath(k,id,*r)};
            }
        }
        if (name.empty()) return {};
        for (auto which:{"wiki","guide","table","hub"}) {
            auto& source=Sheet(which)[k];
            if (!source) continue;
            auto hit=source->notes.find(name);
            if (hit!=source->notes.end()) return {Link(target,0,which,hit->first),IconPath(k,0,hit->second)};
            Reference match;
            for (const auto& [key,r]:source->notes) if (r.name==name) {
                if (!match.href.empty()) return {SearchFor("all",name),{}};
                match={Link(target,0,which,key),IconPath(k,0,r)};
            }
            for (const auto& [key,r]:source->rows) if (r.name==name) {
                if (!match.href.empty()) return {SearchFor("all",name),{}};
                match={Link(target,key,which),IconPath(k,key,r)};
            }
            if (!match.href.empty()) return match;
        }
        return {};
    }
#include "atlas_farm_view.inc"
    string JourneyEntity(std::size_t i,const journey::Detail& v) const {
        using namespace journey;
        const bool tier=TierSource(i);
        auto title=Escape(JourneyLabel(tier?OriginalTerm(v):LocalText(i,v.label)));
        if (GoodsSource(i)) {
            if (v.section=="@work") return SaleStation(v.label,true);
            if (v.id) title=Escape(SaleName(v.id,v.label));
        }
        if (v.role==Boss && v.id && Handbook() && Handbook()->enemies.contains(v.id))
            return Choice(ManualPath("enemy",v.id),title,false);
        if (v.role==Note || v.role==Ticket || v.role==Boss) return title;
        if (v.role==Prerequisite) {
            if (auto& p=data.journey.shelf[i]) for (const auto& t:p->rows)
                if (t.key=="rank-"+to_string(v.id)) return Choice(TravelLink(i,t),
                    say("前置","前置","前提")+" · "+Escape(FamilyTitle(t)+" "+t.tag),false);
            return title;
        }
        if (v.role==Enemy || v.role==Partner) {
            if (tier && v.id && atlas::Find(data.pets,v.id,f.region)) return PetAnchor(v.id);
            if (v.id && atlas::Find(data.pets,v.id,f.region)) {
                if (title.empty() || v.role==Partner) return PetAnchor(v.id);
                return "<a href=\""+AtlasUrl(f,"kibo",v.id)+"\">"+Portrait(f,v.id,44,true)+"<span>"+title+"</span></a>";
            }
            return title;
        }
        if (v.role==Character) {
            if (v.id) for (const auto& h:web::heroes::List(data.heroes,false,language,{},f.region))
                if (h.id==v.id) return Member(h.id);
            return title;
        }
        const auto kind=v.role==Equipment ? library::Gear : library::Item;
        auto ref=MaterialRef(kind,v.id,LocalText(i,v.label));
        string body=ref.href.empty() ? title : Choice(ref.href,Photo(ref.image,36)+title,false);
        if (kind==library::Item && v.id) {
            const auto channel=SaleEdition();
            if (auto& market=data.journey.shelf[channel];market && i!=static_cast<std::size_t>(channel))
                for (const auto& product:market->rows) if (product.key==to_string(v.id)) {
                    body+=Choice(TravelLink(channel,product),Label("trade")+" →",false);
                    break;
                }
        }
        return body;
    }
    static bool BackMatch(string_view book,int id,string_view name,const journey::Detail& v) {
        if (book=="enemy") return id && v.role==journey::Boss && v.id==id;
        if (book=="kibo") return id && (v.role==journey::Enemy || v.role==journey::Partner) && v.id==id;
        if (book=="hero") return id && v.role==journey::Character && v.id==id;
        if (book=="gear" && v.role!=journey::Equipment) return false;
        if (book=="item" && v.role!=journey::Material && v.role!=journey::Meal && v.role!=journey::Stock) return false;
        if (v.id && id) return v.id==id;
        return !name.empty() && name==v.label;
    }
    string JourneyRelations(string_view key,int id,const string& name={}) const {
        std::map<string,string> rows;
        std::map<string,std::size_t> totals;
        for (std::size_t i=0;i<journey::Count;++i) {
            auto& p=data.journey.shelf[i];
            if (!p || !EditionVisible(i)) continue;
            auto chapter=string(journey::sources[i].book);
            for (const auto& entry:p->rows) {
                if (i==journey::FoodBW && OtherMeal(i,entry)) continue;
                auto hit=std::find_if(entry.details.begin(),entry.details.end(),
                    [&](const auto& v){return BackMatch(key,id,name,v);});
                const bool named=key=="item" && !name.empty() && (chapter=="food" || chapter=="ranch" || chapter=="farm") && name==entry.title;
                const bool estate=key=="item" && chapter=="farm" && !name.empty() &&
                    std::any_of(entry.details.begin(),entry.details.end(),[&](auto& item){
                        return item.section=="@facts" && HasSupply(item.value,name);
                    });
                const bool fruit=key=="item" && id && chapter=="study" && FruitId(entry)==id;
                if (hit==entry.details.end() && !named && !estate && !fruit) continue;
                const bool tier=journey::TierSource(i);
                auto suffix=tier?string{}:entry.tag;
                if (chapter!="stage") suffix.clear();
                if (hit!=entry.details.end() && !hit->value.empty() && hit->value.size()<62) {
                    if (!suffix.empty()) suffix+=" · ";
                    suffix+=hit->value;
                }
                rows[chapter]+=Choice(TravelLink(i,entry),"<b>"+Escape(tier?FamilyTitle(entry)+" "+entry.tag:ArticleName(i,entry))+
                    "</b><small>"+Escape(suffix)+"</small>",false);
                ++totals[chapter];
            }
        }
        string out;
        for (auto& [key1,block]:rows) {
            auto heading=Label(key1);
            if (key1=="stage") heading=key=="kibo" ? say("登场关卡","登場關卡","出現ステージ") :
                say("关联关卡与掉落","關聯關卡與掉落","関連ステージと報酬");
            out+="<details class=\"atlas-skill related-journeys\""+(totals[key1]<=3?" open"s:""s)+
                "><summary>"+heading+" · "+to_string(totals[key1])+
                "</summary><nav class=journey-neighbors>"+block+"</nav></details>";
        }
        return out;
    }

    string JourneyMore(std::size_t i,const journey::Entry& row) const {
        if (i!=journey::Routes) return {};
        string full;
        if (auto& s=data.journey.shelf[LevelSite()])
            for (const auto& t:s->rows) if (row.title==t.group+" "+t.tag)
                full=Choice(TravelLink(LevelSite(),t),"Ennead · "+say("开箱与星级奖励","開箱與星級獎勵","宝箱と星の報酬"),false);
        auto channel=lang==1?journey::StageTW:journey::StageCN;
        const auto& ref=data.journey.shelf[channel];
        if (!ref) return {};
        for (const auto& other:ref->rows) {
            if (!row.title.starts_with(other.key+" ")) continue;
            return "<nav class=\"journey-more atlas-links\">"+Choice(TravelLink(channel,other),
                "← "+Escape(LocalText(channel,other.title))+" · "+say("全部难度","全部難度","難易度一覧"),false)+full+"</nav>";
        }
        return {};
    }
    string JourneyOpen(std::size_t i,const journey::Entry& r) const {
        const auto& source=journey::sources[i];
        const auto isStage=source.book=="stage";
        auto checked=std::chrono::sys_seconds{std::chrono::seconds{data.journey.shelf[i]->checked}};
        auto local=[&](const string& s){return Escape(LocalText(i,s));};
        const bool tier=journey::TierSource(i);
        auto meta=tier?Label("stage"):Escape(ArticleGroup(i,r));
        if (isStage && !tier && !r.tag.empty()) meta+=(meta.empty()?"":" · "s)+local(r.tag);
        auto photo=JourneyPhoto(i,r,116);
        const auto* meal=OtherMeal(i,r);
        auto other=i==journey::FoodCN?journey::FoodBW:journey::FoodCN;
        string out="<section class=\"atlas-focus journey-title\">"+
            (photo.empty()?"":"<figure class=atlas-media>"+photo+"</figure>")+
            "<div><p class=atlas-meta>"+meta+"</p><h2>"+(tier?Escape(FamilyTitle(r)+" "+r.tag):Escape(ArticleName(i,r)))+"</h2>"+
            "<nav class=atlas-links>"+Attribution(journey::ReadLink(i,r),Publisher(i)+"")+
            (meal?Choice(TravelLink(other,*meal),Publisher(other)+" · "+say("对照","對照","比較"),false):""s)+
            "<small>"+string(source.locale)+" · "+Day(std::chrono::floor<std::chrono::days>(checked))+" UTC</small></nav>";
        if (isStage && (r.slug=="hammer-and-temper" || r.key=="千锤百炼" || r.key=="千錘百鍊" || r.key=="千錘百錬")) {
            int maxTier=r.key.starts_with("rank-1030") && r.key.back()>='1' && r.key.back()<='6'?r.key.back()-'0':6;
            int item=1600031;
            for (auto& reward:r.details) if (reward.section=="@loot" && reward.id>=1600031 && reward.id<=1600035) {
                item=reward.id;break;
            }
            out+="<nav class=atlas-links>"+TideLink(item,maxTier)+"</nav>";
        }
        if ((i==journey::FoodCN || i==journey::FoodBW || i==journey::Routes || i==journey::EstateCN) && lang==1)
            out+="<small>來源為簡中，繁體轉寫</small>";
        if ((journey::GoodsSource(i) || source.book=="reading" || source.book=="ranch") && r.title!=ArticleName(i,r))
            out+="<small>"+Escape(r.title)+"</small>";
        if (tier && r.title!=FamilyTitle(r)) out+="<small>"+Escape(r.title)+" · "+say("资料原名","資料原名","原文")+"</small>";
        out+="</div></section>";
        if (source.book=="reading") return out+BookSources(r.key,BookNotes(r.key),&r);
        if (journey::StudySource(i)) return out+GrowthSheet(r);
        if (journey::StaffSource(i)) return out+StaffSheet(i,r);
        if (journey::EstateSource(i)) return out+EstateSheet(i,r);
        if (tier) out+=LevelLinks(r)+CompareLevels(r);
        std::set<int> shown;
        const bool star=i==journey::StarsJP || i==journey::StarsEN;
        if (star) {
            string head;
            for (auto& stat:r.details) if (stat.section=="@stats" || stat.section=="@skill")
                head+="<span>"+local(stat.label)+"</span>";
            if (!head.empty()) out+="<div class=star-stats>"+head+"</div>";
            out+=StarTable(r,i,shown);
        }
        if (i<=journey::StageEN && !r.details.empty() && r.details.front().section=="@tier") {
            out+="<p class=atlas-meta>"+say("以下掉落与敌人为当前公开页面所选难度","以下掉落與敵人為目前公開頁面所選難度",
                "報酬と出現敵は公開ページで選択中の難易度")+" <strong>"+local(r.tag)+"</strong></p>";
        }
        out+=JourneyMore(i,r);
        if (source.book=="food" || source.book=="trade" || source.book=="ranch") {
            const int id=i==journey::FoodCN || i==journey::FoodBW ? 0 : library::detail::Positive(r.key);
            if (id) if (auto jump=SaleFrom(id);!jump.empty()) out+="<nav class=atlas-links>"+jump+"</nav>";
            auto ref=MaterialRef(library::Item,id,r.title);
            if (!ref.href.empty()) out+="<nav class=atlas-links>"+Choice(ref.href,Label("item")+" →",false)+
                (id ? Locate("item",id):""s)+"</nav>";
        }
        if (source.book=="trade")
            out+="<p class=atlas-meta>"+say("基础售价未计活动加成。用量为一次制作所需。","基礎售價未計活動加成。用量為一次製作所需。",
                "イベントの上乗せを含まない基本売値です。材料は生産 1 回分です。")+"</p>";
        bool chances=false;
        string section;
        for (const auto& v:r.details) {
            if (star && (v.section=="@stats" || v.section=="@skill" ||
                (v.role==journey::Character && shown.contains(v.id)))) continue;
            if (section!=v.section) {
                if (!section.empty()) out+="</dl></section>";
                section=v.section;
                out+="<section class=\"journey-page"+(section=="@tier"?" journey-tiers"s:""s)+
                    "\"><h3>"+Escape(JourneyLabel(LocalText(i,section)))+"</h3><dl>";
                if (i==journey::FoodCN && meal) {
                    auto quality=section.substr(0,section.find(" · "));
                    auto name=quality==r.title?quality:quality+r.title;
                    for (const auto& line:meal->details) if (line.label=="@full" && line.section.starts_with(name+" · ")) {
                        out+="<div><dt>"+JourneyLabel("@full")+" <small>BWIKI</small></dt><dd>"+local(line.value)+"</dd></div>";
                        break;
                    }
                }
            }
            auto text=JourneyEntity(i,v);
            if (section=="@tier" && Level(r.key,v.label)) {
                text=Choice(TravelLink(LevelSite(),*Level(r.key,v.label)),text+"",false);
            } else if (section=="@tier" && (i==journey::StageCN || i==journey::StageTW)) {
                const auto& routes=data.journey.shelf[journey::Routes];
                if (routes) for (const auto& target:routes->rows) if (target.title==r.key+" "+v.label) {
                    text=Choice(TravelLink(journey::Routes,target),text+"",false);
                    break;
                }
            }
            if (!tier && v.role==journey::Equipment && v.value.find('%')!=string::npos) chances=true;
            auto dest=tier && v.id && (section=="@chest" || section=="@loot") ? " id="+DropId(v) : ""s;
            out+="<div"+dest+(v.role==journey::Enemy || v.role==journey::Partner?" class=journey-pet"s:""s)+
                "><dt>"+text+"</dt><dd>"+local(v.value)+"</dd></div>";
        }
        if (!section.empty()) out+="</dl></section>";
        if (chances) out+="<p class=atlas-meta>"+say(
            "斜线分开各掉落位的概率。来源页取整显示，0% 也可能是很小的概率。各位置不能直接相加。",
            "斜線分隔各掉落欄位的機率。來源頁取整顯示，0% 也可能是很小的機率。各欄位不能直接相加。",
            "スラッシュはドロップ枠の区切りです。出典の丸めで 0% に見える場合があり、枠ごとの値は合算できません。")+"</p>";
        return out;
    }
    string Journeys(string_view book) const {
        if (book=="reading") return LibraryShelf();
        const bool all=f.book=="all";
        std::vector<Card> cards;
        std::vector<string> groups;
        if (!all && f.reference.empty()) for (std::size_t i=0;i<journey::Count;++i) {
            if (journey::sources[i].book!=book || !EditionVisible(i) || journey::TierSource(i)) continue;
            const auto& p=data.journey.shelf[i];
            if (!p) continue;
            for (const auto& r:p->rows) {
                auto tag=ArticleGroup(i,r);
                if (tag.empty() || tag.size()>75 || std::find(groups.begin(),groups.end(),tag)!=groups.end()) continue;
                groups.push_back(std::move(tag));
            }
        }
        auto chosen=std::find(groups.begin(),groups.end(),f.q);
        bool exact=chosen!=groups.end();
        string credit;
        bool found=false;
        for (std::size_t i=0;i<journey::Count;++i) {
            auto& src=journey::sources[i];
            if (src.book!=book || !EditionVisible(i)) continue;
            auto& p=data.journey.shelf[i];
            if (!p) continue;
            found=true;
            credit+=Attribution(string(src.url),Publisher(i)+" · "+string(src.locale)+"");
            for (const auto& row:p->rows) {
                if (!all && !f.reference.empty()) {
                    if (f.collection==JourneySite(i) && f.reference==row.key) return JourneyOpen(i,row);
                    continue;
                }
                if (journey::TierSource(i) && Family(row.group)) continue;
                const auto* meal=OtherMeal(i,row);
                if (i==journey::FoodBW && meal) continue;
                auto group=ArticleGroup(i,row);
                if (exact && group!=*chosen) continue;
                auto title=ArticleName(i,row);
                if (!Match(title) && !Match(row.title) && !Match(group) && !Match(row.key) &&
                    !Match(row.tag) && !Match(Publisher(i))) {
                    auto match=[&](const journey::Detail& d) {
                        if (journey::GoodsSource(i) && ((d.id && Match(SaleName(d.id,d.label))) ||
                            (d.section=="@work" && Match(SaleStation(d.label,false))))) return true;
                        if (d.id && d.role==journey::Character && data.matches) {
                            auto* hero=data.matches->Get("hero",d.id);
                            if (hero && Match(hero->Name(lang))) return true;
                        }
                        if (d.id && d.role==journey::Partner && Match(PetTitle(d.id))) return true;
                        if (d.work && (Match(JobTitle(d)) || (lang<2 && Match(PetTitle(d.id))))) return true;
                        return Match(LocalText(i,d.label)) || Match(LocalText(i,d.value)) ||
                               (!d.section.starts_with('@') && Match(LocalText(i,d.section))) ||
                               (d.id && Match(to_string(d.id)));
                    };
                    if (std::none_of(row.details.begin(),row.details.end(),match) &&
                        !(i<=journey::StageEN && RelatedLevel(row)) &&
                        (!meal || (!Match("BWIKI") && !Match(meal->key) &&
                         std::none_of(meal->details.begin(),meal->details.end(),match)))) continue;
                }
                auto meta=group;
                auto append=[&](const string& t) { if (!t.empty()) meta+=(meta.empty()?"":" · "s)+t; };
                if (book=="blessing" && !row.details.empty() && row.details.front().section=="@stats")
                    append(LocalText(i,row.details.front().label));
                if (book=="food") append(row.tag+say(" 档"," 檔"," 種類"));
                else if (book=="trade") append(ShopTag(library::detail::Positive(row.key),row.tag));
                else if (book=="ranch") append(row.tag+say(" 种奇波"," 種奇波"," 種のキボ"));
                else if (book=="stage") {
                    const auto tiers=std::count_if(row.details.begin(),row.details.end(),[](auto& d){return d.section=="@tier";});
                    append(tiers>1 ? to_string(tiers)+say(" 档"," 檔"," 段階"):LocalText(i,row.tag));
                    if (i==journey::Routes) append(Publisher(i));
                } else if (book=="work") {
                    if (row.key.starts_with("site-")) {
                        std::set<int> seen;
                        for (auto& v:row.details) if (v.work && seen.insert(v.work->job).second) append(JobTitle(v));
                    }
                    append(row.tag+say(" 条"," 條"," 件"));
                } else append(LocalText(i,row.tag));
                cards.push_back({TravelLink(i,row),title,meta,JourneyPhoto(i,row,58)});
            }
        }
        if (all) return Cards(book,cards);
        if (!f.reference.empty() && cards.empty()) {
            const bool tier=f.reference.starts_with("rank-");
            if (tier && book=="stage") {
                const auto feed=lang==3?journey::TierEN:journey::TierJP;
                if (!data.journey.shelf[feed])
                    return "<p class=atlas-meta>"+say(
                        "分档掉落还没有同步到本站。可先查关卡列表或来源站，稍后再试。",
                        "分檔掉落還沒有同步到本站。可先查關卡列表或來源站，稍後再試。",
                        "難易度別の報酬はまだ同期されていません。先に一覧か出典をご覧ください。")+
                        "</p><nav class=atlas-links>"+Choice(AtlasUrl(f,book),Label(book),false)+
                        Attribution(string(journey::sources[feed].url),"Ennead")+
                        Choice(AtlasUrl(f,book,0,true),say("重新查看","重新檢視","再表示"),false)+"</nav>";
            }
        }
        if (!found) {
            string links;
            for (std::size_t i=0;i<journey::Count;++i) {
                auto& source=journey::sources[i];
                if (source.book!=book || !data.journey.shelf[i]) continue;
                auto next=f;
                TranslateAtlas(next,source.locale);
                next.q.clear();next.reference.clear();next.collection.clear();next.page=1;next.atlasPick=0;
                links+=Choice(AtlasUrl(next,book),Publisher(i)+" · "+string(source.locale),false);
            }
            if (links.empty()) return Empty();
            return "<p class=atlas-meta>"+say("这一栏缺少本语言资料，请切换语言查看。","此欄缺少此語言資料，請切換語言查看。",
                "この言語では未掲載です。別の言語に切り替えてください。")+"</p><nav class=atlas-links>"+links+"</nav>";
        }
        string lead;
        bool many=groups.size()>4;
        if (many) lead="<details class=\"atlas-skill journey-filter\"><summary>"+
            (exact?Escape(*chosen):say("按分类筛选","依分類篩選","分類で絞り込む"))+" · "+to_string(groups.size())+"</summary>";
        lead+="<nav class=\"atlas-links journey-jump\">";
        if (!groups.empty()) lead+=Choice(AtlasUrl(f,book),say("全部","全部","すべて"),f.q.empty());
        for (auto& tag:groups) lead+=Choice(SearchFor(book,tag),Escape(tag),tag==f.q);
        lead+=many?"</nav></details>":"</nav>";
        if (lang<2 && book=="blessing") lead="<p class=atlas-meta>"+
            say("星祝名称保留来源原文。按颜色筛选，点开查看属性和适用角色。",
                "星祝名稱保留來源原文。按顏色篩選，點開查看屬性和適用角色。","")+"</p>"+lead;
        if (book=="trade" && SaleBook()) lead="<nav class=atlas-links>"+Choice(ToolAddress("sell"),SaleTitle()+" →",false)+"</nav>"+lead;
        return lead+Cards(book,cards)+"<nav class=\"atlas-links journey-sources\">"+credit+"</nav>";
    }
