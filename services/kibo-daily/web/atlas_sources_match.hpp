#pragma once

#include "directory.hpp"
#include "atlas_rosters.hpp"
#include "atlas_text.hpp"
#include "atlas_sources_read.hpp"
#include "atlas_fieldnotes.hpp"
#include "atlas_ratings.hpp"

namespace kibo::web::sources {

inline Text SearchText(View value) {
    Text out(value);
    for (auto& c:out) {
        if (c>='A' && c<='Z') c=char(c-'A'+'a');
        if (c=='-' || c=='_' || c=='/') c=' ';
    }
    return out;
}
struct Object {
    View book;
    int id{};
    std::array<Text,4> name;
    Text search;
    std::vector<unsigned> articles;
    View Name(std::size_t lang) const {
        if (lang<4 && !name[lang].empty()) return name[lang];
        for (const auto& word:name) if (!word.empty()) return word;
        return {};
    }
};
struct Link {
    const Site* site{};
    const Page* page{};
    const Object* object{};
    const Note* note{};
    Text words;
    std::size_t group{};
    int material{};
    life::Key manual{life::Count,0};
    const evidence::Edition* game{};
    std::size_t feed{};
    bool historical{};
    const ShelfSection* shelf{};
    const facts::Guide* guide{};
    std::size_t chapter{journey::Count};
    Text entryKey{},chapterTitle{};
};
using Entity=std::pair<View,int>;
struct ConsensusValue {
    Text value;
    std::size_t agreed{},families{};
};
// Names stay attached to one catalogue ID and one publication language.
// Repeated sitemap paths on the same site do not add spelling votes.
struct Spelling {
    View name;
    Text term;
    unsigned language{};
    std::vector<View> credits;
    bool catalogue{};
};
using WordList=std::vector<Spelling>;
inline Text Phrase(View value) {
    auto folded=SearchText(value);
    std::erase_if(folded,[](char c){return c==' ' || c=='.' || c=='\'' || c=='#';});
    return folded;
}
inline bool WordLanguage(View v,unsigned lang) {
    if (v.empty() || v.size()>192 || v.starts_with("#") || v.find_first_of("<>\\\n\r")!=v.npos ||
        v.find("://")!=v.npos || v.find("(日本語)")!=v.npos || v.find("（日本語）")!=v.npos ||
        v.ends_with("(CN)") || v.ends_with("(English)")) return false;
    // An English page can show a Japanese fallback name. Keep the actual
    // English spellings, never count the fallback as a translation.
    if (lang>=3) {
        bool letters=false;
        for (unsigned char c:v) {
            if (lang==4?(c>=0xea && c<=0xed):((c>='a' && c<='z') || (c>='A' && c<='Z'))) letters=true;
        }
        if (!letters) return false;
    }
    return true;
}
struct WorldBook {
    const Note* chinese{};
    const Note* roster{};
    const Note* homonym{};
};
struct Matches {
    std::map<Text,WorldBook,std::less<>> books;
    std::map<Entity,WordList> words;
    std::map<std::pair<Entity,View>,ConsensusValue> consensus;
    const ConsensusValue* Decision(View book,int id,View key) const {
        auto it=consensus.find({{book,id},key});
        return it==consensus.end()?nullptr:&it->second;
    }
    // These pointers are entirely self-owned. An in-flight page never
    // refers to a mutable directory, a network buffer or a replaced edition.
    Book sources;
    std::map<int,const Link*> animaLevels;
    std::array<std::size_t,std::size(feeds)> counts{};
    std::map<Entity,Object> objects;
    std::map<std::pair<View,View>,Note> combined;
    std::vector<Link> links;
    std::map<View,const Object*,std::less<>> names;
    std::map<std::pair<View,View>,const Object*> named;
    std::map<std::pair<View,View>,const Link*> glossary;
    marks::Index elements;
    routine::Book agenda;
    const Training* study{};
    std::array<const petlab::Source*,6> laboratories{};
    const vitals::Data* assessment{};
    int cnResource{};
    std::array<const Edition*,std::size(odds::topics)> releases{};
    std::map<Entity,std::map<std::pair<int,int>,View>> rateRefs;
    std::map<int,const Link*> classes,materials;
    std::map<int,std::array<View,4>> translated;
    std::vector<LabParty> publishedTeams;
    rosters::Roster roster;
    std::map<rosters::Feature,const Link*> reviews;
    std::map<Text,std::set<int>,std::less<>> factorNames;
    std::map<std::pair<View,Text>,int> traditional;
    std::map<std::pair<View,int>,std::vector<const Link*>> labReferences;
    std::map<View,std::size_t> shelfCounts;
    std::map<View,const Link*,std::less<>> byShelfPath;
    std::map<life::Key,const Link*> relatedShelf;
    std::map<std::uint64_t,const Object*> replaced;
    std::map<std::uint64_t,std::uint64_t> replacedPage;
    std::map<int,const Object*> currentMaterial;
    std::size_t groups{},archived{},tablePages{},tableRows{};
    std::map<Entity,std::vector<std::pair<const Link*,unsigned>>> tables;
    std::map<std::pair<View,View>,const Link*> tablePaths;

    Matches()=default;
    Matches(const Matches&)=delete;
    Matches& operator=(const Matches&)=delete;
    const Object* Get(View key,int number) const {
        if (auto it=objects.find({key,number});it!=objects.end()) return &it->second;
        return nullptr;
    }
    void Add(View book,int id,std::size_t language,View name) {
        if (!id || name.empty() || language>=4) return;
        auto& obj=objects[{book,id}];
        obj.book=book;
        obj.id=id;
        if (obj.name[language].empty()) obj.name[language]=name;
    }
};

// Recognize only documented ID namespaces. A codex number, a picture
// filename or an unrelated site's auto-increment key is never a species ID.
inline Entity IdAt(View site,View path) {
    if (site=="archive") {
        constexpr std::pair<View,View> ids[]{{"pet/factors/","factor"},{"pet/","kibo"},
            {"hero/","hero"},{"vehicle/","vehicle"},{"home/talents/","talent"},
            {"equipment/","gear"},{"soulessence/","anima"},{"achievement/","achieve"},
            {"reading/","reading"},{"items/egg-","egg"}};
        for (const auto& [prefix,book]:ids) if (Starts(path,prefix)) return {book,Number(path)};
    } else if (site=="badagyeol") {
        if (Starts(path,"kibo/")) return {"kibo",Number(path)};
    } else if (site=="nod") {
        constexpr std::pair<View,View> keys[]{
            {"characters/character-","hero"},{"characters/kibo-","kibo"},{"mechanics/kibo-gene-","factor"},
            {"mechanics/world-achievement-","achieve"},{"items/kibo-egg-","egg"},{"items/accessory-","gear"},
            {"items/inventory-","item"},{"items/soulessence-","anima"},{"guides/world-book-","reading"}};
        for (const auto& [prefix,book]:keys) if (Starts(path,prefix)) return {book,Number(path)};
    } else if (site=="wiki") {
        if (Starts(path,"k/")) return {"kibo",Number(path)};
        if (Starts(path,"equip/")) return {"gear",Number(path)};
        if (Starts(path,"spirits/")) return {"anima",Number(path)};
        if (Starts(path,"c/")) return {"hero",Number(path)};
    } else if (site=="azuwiki") {
        if (Starts(path,"chipo/b")) return {"kibo",Number(path)};
        if (Starts(path,"chars/b")) return {"hero",Number(path)};
        if (Starts(path,"reison/br")) return {"anima",Number(path)};
    } else if (site=="hub") {
        if (Starts(path,"lingzi/")) return {"anima",Number(path)};
    } else if (site=="handbook") {
        if (Starts(path,"equipment/")) return {"gear",Number(path)};
        if (Starts(path,"kibo/") && Number(path)>=500000) return {"kibo",Number(path)};
    } else if (site=="meta") {
        if (Starts(path,"kibos/")) return {"kibo",Number(path)};
    } else if (site=="azupuro") {
        if (Starts(path,"kibo/hatch-")) return {"kibo",Number(path)};
        if (Starts(path,"kibo-duel/")) return {"kibo",Number(path)};
        if (Starts(path,"items/")) return {"item",Number(path)};
        if (Starts(path,"anima/")) return {"anima",Number(path)};
    } else if (site=="ennead") {
        constexpr std::pair<View,View> keys[]{{"kibo/","kibo"},{"eggs/","egg"},{"factors/","factor"},{"library/","reading"}};
        for (const auto& [prefix,book]:keys) if (Starts(path,prefix)) return {book,Number(path.substr(0,path.find('-')))};
    }
    return {};
}

// Use an unambiguous slug only in the same subject family. Drop ambiguous
// aliases rather than tie an unrelated build or drop list to a player's Kibo.
struct Aliases {
    std::map<std::pair<View,Text>,int> ids;
    void Add(View topic,View name,int id) {
        if (!id || name.empty()) return;
        auto [it,fresh]=ids.emplace(std::pair{topic,Text(name)},id);
        if (!fresh && it->second!=id) it->second=0;
    }
    Entity Match(View site,View topic,View path) const {
        const auto direct=IdAt(site,path);
        if (!direct.first.empty()) return direct;
        auto split=path.find('/');
        if (split==View::npos || split+1>=path.size()) return {};
        auto group=path.substr(0,split),slug=path.substr(split+1);
        if (slug.find('/')!=View::npos) return {};
        if (topic=="hero" && !One(group,{"characters","chars","character-information"})) return {};
        if (topic=="kibo" && group!="kibo") return {};
        if (topic=="anima" && group!="anima") return {};
        if (!One(topic,{"hero","kibo","anima"}) && (!One(topic,{"gear","item"}) || site!="ennead")) return {};
        if (auto it=ids.find({topic,Text(slug)});it!=ids.end()) return {topic,it->second};
        return {};
    }
};
inline void Subjects(const Directory& d,Matches& result,Aliases& aliases) {
    for (auto region:{"cn","jp","global"}) {
        for (const auto& pet:atlas::All(d.pets,region)) {
            for (std::size_t i=0;i<4;++i) result.Add("kibo",pet.id,i,atlas::Title(d.pets,pet,region,library::languages[i]));
            const auto article=atlas::detail::ArticleAt(d.pets,atlas::detail::GuideEN,pet.id);
            auto slug=article.path;
            auto after=slug.find('-');
            if (after!=View::npos && Number(slug.substr(0,after))==pet.id)
                aliases.Add("kibo",slug.substr(after+1),pet.id);
        }
    }
    for (std::size_t i=0;i<2;++i) {
        const auto language=i?2u:0u;
        if (auto volume=d.handbooks[i])
            for (const auto& [id,row]:volume->vehicles) result.Add("vehicle",id,language,row.name);
        if (auto sheet=i ? d.heroes.jp : d.heroes.cn)
            for (const auto& [id,row]:sheet->rows) result.Add(heroes::detail::Anima(id)?"anima":"hero",id,language,row.name);
        if (auto growth=d.growth.volumes[i])
            for (const auto& [id,row]:growth->badges) result.Add("achieve",id,language,row.name);
        for (auto key:{library::Egg,library::Talent,library::Factor,library::Item,library::Gear}) {
            if (auto source=d.library.game[i][key])
                for (const auto& [id,row]:source->rows) result.Add(library::paths[key],id,language,row.name);
            if (auto source=d.library.guide[i][key]) {
                for (const auto& [id,row]:source->rows) {
                    result.Add(library::paths[key],id,i?2:3,row.name);
                    aliases.Add(library::paths[key],row.slug,id);
                }
            }
        }
        if (auto books=d.journey.shelf[i ? journey::LibraryJP : journey::LibraryEN])
            for (const auto& row:books->rows) result.Add("reading",Number(row.key),i?2:3,row.title);
    }
    for (std::size_t i=0;i<d.heroes.sources.size();++i) {
        auto sheet=d.heroes.sources[i];
        if (!sheet) continue;
        const auto lang=i<4 ? (i%2==0?3:2) : i%4;
        for (const auto& [id,row]:sheet->rows) {
            const auto kind=heroes::detail::Anima(id)?"anima":"hero";
            result.Add(kind,id,lang,row.name);
            if (i<4) aliases.Add(kind,row.slug,id);
        }
    }
    for (std::size_t i=0;i<3;++i)
        if (auto shelf=d.honors.guides[i])
            for (const auto& [id,row]:shelf->badges) result.Add("achieve",id,i==2?3:i,row.name);
}

// A verified lineup remains readable if the first network refresh fails.
// It lives only in the reading index, never in the sync state or ETag cache.
inline void PreviewLineups(Book& book) {
    for (std::size_t i=0;i<book.parts.size();++i) {
        const auto& feed=feeds[i];
        auto& state=book.parts[i];
        if (feed.site!="moligod" || feed.kind!=Kind::Feature || state.edition) continue;
        auto ed=std::make_shared<Edition>();
        Page page{Text(feed.path),{},{},20261223};
        if (!ClassifyFeed(feed,page)) continue;
        Note n;
        n.title="源千代零弦配队 · 15 种组合";
        constexpr View aids[]{"兰香子","璐璐卡","星临者"};
        constexpr View effects[]{"增伤与暗印","暴击与治疗","防穿与印记复制"};
        auto team=[&](View kind,View second,View third) {
            n.fields.emplace_back(kind,"源千代 · "+Text(second)+" · "+Text(third));
        };
        for (View second:{"姬瑟贝露","阿比","法兰塔","诺诺"})
            for (int j=0;j<3;++j) team(effects[j],second,aids[j]);
        for (int j=0;j<2;++j) for (int k=j+1;k<3;++k) team("双辅助",aids[j],aids[k]);
        ed->notes.emplace(page.path,std::move(n));
        ed->pages.emplace_back(std::move(page));
        state.edition=std::move(ed);
    }
}

// Reuse the same published game records already read by the guide and the
// equipment planner. A sitemap should not trigger another per-page download.
inline const Note* CatalogNote(const Directory& d,Matches& dst,const Site& site,
                               const Page& page,View local,Entity id) {
    if (site.key=="nod") {
        const auto key=life::Lookup(local);
        const auto& book=d.lifeGuide[0];
        const auto* row=book ? book->Find(key) : nullptr;
        if (!row) return nullptr;
        Note n;
        n.title=row->name;
        n.fields.emplace_back("catalogId",std::to_string(key.second));
        if (!row->description.empty() && row->description.size()<=540)
            n.fields.emplace_back("attribute",row->description);
        return &dst.combined.emplace(std::pair<View,View>{site.key,page.path},std::move(n)).first->second;
    }
    if (site.key!="ennead") return nullptr;
    const bool jp=page.language=="ja";
    const std::size_t lang=jp?1u:0u;
    Note n;
    auto field=[&](View label,View value) {
        if (!value.empty() && value.size()<=540) n.fields.emplace_back(label,value);
    };
    if (id.first=="hero" || id.first=="anima") {
        auto sheet=d.heroes.sources[lang+(id.first=="hero"?0:2)];
        if (sheet) {
            auto it=sheet->rows.find(id.second);
            if (it!=sheet->rows.end() && !it->second.slug.empty() && local.ends_with("/"+it->second.slug)) {
                auto& hero=it->second;
                n.title=hero.name;
                field("role",hero.role);
                field("elements",hero.element);
                field("tags",hero.extra);
            }
        }
    } else if (id.first=="kibo") {
        const auto article=atlas::detail::ArticleAt(d.pets,
            jp?atlas::detail::GuideJP:atlas::detail::GuideEN,id.second);
        if (!article.name.empty() && (article.path.empty() || local.ends_with("/"+Text(article.path)))) {
            n.title=article.name;
            field("catalogId",std::to_string(id.second));
        }
    } else {
        for (auto kind:{library::Egg,library::Factor,library::Item,library::Gear}) {
            if (id.first!=library::paths[kind]) continue;
            auto& shelf=d.library.guide[lang];
            auto* row=library::Find(shelf,kind,id.second);
            if (!row || row->slug.empty() || !local.ends_with("/"+row->slug)) continue;
            n.title=row->name;
            if (row->name!=row->category) field("category",row->category);
            field("catalogId",std::to_string(id.second));
            if (kind==library::Factor) field("factorScore",std::to_string(row->score));
            field(kind==library::Item?"obtain":"attribute",row->effect);
        }
    }
    if (n.title.empty()) return nullptr;
    return &dst.combined.emplace(std::pair<View,View>{site.key,page.path},std::move(n)).first->second;
}

// A document covers many subjects. A hero and a pet template can share
// even the same Japanese spelling. Only narrow the name by a known heading.
inline View LabBook(View heading) {
    if (One(heading,{"キャラ","主軸","仲間の効果","仲間と効果","相性のよい仲間","合うキャラ",
                     "持たせる人","持っているキャラ","選ぶキャラ","おすすめの仲間","主なキャラ",
                     "入れたい仲間","出すキャラ","使うキャラ","向いている主軸","アタッカー","後半の編成"})) return "hero";
    if (One(heading,{"キボ","出るキボ","目当てのキボ"})) return "kibo";
    if (One(heading,{"作物","素材","料理の材料"})) return "item";
    if (One(heading,{"アニマ","★5アニマ","★4アニマ"})) return "anima";
    return {};
}
template<class Visitor>
inline void LabTokens(const Matches& index,View cell,View heading,Visitor visit) {
    auto book=LabBook(heading);
    auto lookup=[&](View word)->const Object* {
        if (word.empty() || word=="—") return nullptr;
        if (!book.empty()) {
            auto pos=index.named.find({book,word});
            if (pos!=index.named.end()) return pos->second;
            return nullptr;
        }
        auto pos=index.names.find(word);
        return pos==index.names.end()?nullptr:pos->second;
    };
    if (auto* item=lookup(cell)) {visit(cell,item,View{});return;}
    while (!cell.empty()) {
        auto stop=View::npos;
        View mark;
        for (View sep:{" · ","＋"," → ","、","："," / ","・"}) {
            if (sep=="・" && book!="hero") continue;
            auto at=cell.find(sep);
            if (at<stop) {stop=at;mark=sep;}
        }
        auto word=Trim(cell.substr(0,stop));
        visit(word,lookup(word),mark);
        if (stop==View::npos) break;
        cell.remove_prefix(stop+mark.size());
        // Secondary names in Kibo columns can be companions or evolutions.
        if (book=="kibo" && mark==" · ") book={};
    }
}
template<class Visitor>
inline void LabSubjects(const Matches& index,View line,View columns,Visitor visit) {
    while (!line.empty()) {
        auto bar=line.find('|'),stop=columns.find('|');
        LabTokens(index,line.substr(0,bar),columns.substr(0,stop),[&](View,const Object* o,View){
            if (o) visit(*o);
        });
        if (bar==View::npos) break;
        line.remove_prefix(bar+1);
        if (stop!=View::npos) columns.remove_prefix(stop+1);
    }
}
#include "atlas_marks_connect.inc"
#include "atlas_routine_connect.inc"
inline void LabIndex(Matches& index) {
    for (auto& link:index.links) {
        if (!link.note || link.site->key!="hohzuki") continue;
        std::set<const Object*> subjects;
        View columns;
        for (auto& [key,value]:link.note->fields) {
            if (key=="columns") columns=value;
            if (key=="row") LabSubjects(index,value,columns,[&](const Object& o){subjects.insert(&o);});
        }
        for (auto* obj:subjects) {
            index.labReferences[{obj->book,obj->id}].push_back(&link);
            link.words+=" "+obj->search;
        }
    }
}

// An alias becomes a translated label only when a second, locale-specific
// directory publishes that exact spelling. Do not assume an order for aliases.
// A duplicate ID, ambiguous name or conflicting live object stays independent.
inline void CourseLinks(Matches& result) {
    if (!result.study) return;
    std::map<View,int> ids;
    std::map<int,Link*> publisher;
    auto add=[&](View label,int id) {
        if (label.empty()) return;
        auto [it,added]=ids.try_emplace(label,id);
        if (!added && it->second!=id) it->second=0;
    };
    for (auto& link:result.links) {
        if (link.site->key!="ale" || !link.note || link.page->topic!="item") continue;
        int id{};
        for (auto& [key,value]:link.note->fields) if (key=="catalogId") id=Number(value);
        auto item=result.study->items.find(id);
        if (item==result.study->items.end() || item->second!=link.note->title) continue;
        if (!publisher.try_emplace(id,&link).second) {publisher[id]=nullptr;continue;}
        add(link.note->title,id);
        for (auto& [key,value]:link.note->fields) if (key=="alias") {
            View names=value;
            while (!names.empty()) {
                auto sep=names.find("、");
                add(names.substr(0,sep),id);
                if (sep==View::npos) break;
                names.remove_prefix(sep+View("、").size());
            }
        }
    }
    for (auto [id,page]:publisher) if (page) {
        page->material=id;
        result.materials[id]=page;
        result.translated[id][2]=page->note->title;
    }
    std::map<std::pair<int,View>,Link*> labels;
    for (auto& link:result.links) {
        if (!link.note || link.page->topic!="item" || !One(link.site->key,{"wiki","azuwiki"})) continue;
        auto pos=ids.find(link.note->title);
        if (pos==ids.end() || !pos->second || !result.materials.contains(pos->second)) continue;
        int id=pos->second;
        if (link.object && (link.object->book!="item" || link.object->id!=id)) continue;
        if (link.site->key=="wiki") {
            auto [it,added]=labels.emplace(std::pair{id,link.page->language},&link);
            if (!added) it->second=nullptr;
        } else {
            View lang;
            auto path=Subject(*link.site,link.page->path,lang);
            if (Starts(path,"items/i") && Number(path)==id) link.material=id;
        }
    }
    for (auto [key,link]:labels) if (link) {
        link->material=key.first;
        for (unsigned i:{0u,1u,3u}) if (key.second==languages[i])
            result.translated[key.first][i]=link->note->title;
    }
    std::map<int,const Object*> resolved;
    for (auto& link:result.links) if (link.material && link.object) {
        auto [it,added]=resolved.try_emplace(link.material,link.object);
        if (!added && it->second!=link.object) it->second=nullptr;
    }
    for (auto& link:result.links) if (link.material) {
        if (auto it=resolved.find(link.material);it!=resolved.end()) {
            if (!it->second) {link.material=0;continue;}
            link.object=it->second;
        }
        for (auto name:result.translated.at(link.material)) if (!name.empty()) link.words+=" "+SearchText(name);
    }
}
#include "atlas_current.inc"
#include "atlas_consensus.inc"
#include "atlas_roster_index.inc"
// Use column semantics, not a global fuzzy match. A name on two different
// species (e.g. the prologue variant) never chooses an arbitrary record.
inline View RateSubject(View heading,const odds::Line& row) {
    if (One(heading,{"奇波","孵出的奇波","捕获的奇波","奇波名称","适用奇波","保底目标奇波"})) return "kibo";
    if (One(heading,{"适用奇波蛋","蛋名"})) return "egg";
    if (heading=="角色名称") return "hero";
    if (heading=="灵子") return "anima";
    if (heading=="获得的回响") return "item";
    if (heading=="指定先天因子（金）") return "factor";
    if (heading=="可获得条目" && row.size()==5) {
        if (row[2]=="角色") return "hero";
        if (row[2]=="灵子") return "anima";
    }
    if (heading=="奇波／蛋分类" && !row.empty() && row[0]=="奇波蛋孵化") return "egg";
    return {};
}
inline const Object* RateObject(const Matches& m,View kind,View word) {
    if (word.empty() || kind.empty()) return nullptr;
    if (kind=="factor") {
        auto it=m.factorNames.find(word);
        if (it!=m.factorNames.end() && it->second.size()==1) return m.Get(kind,*it->second.begin());
    }
    if (auto named=m.named.find({kind,word});named!=m.named.end()) return named->second;
    int id=GuideId(m,kind,word);
    return id?m.Get(kind,id):nullptr;
}
template<class F>
inline void RateWords(const Matches& m,View kind,View value,F visit) {
    constexpr View split="、";
    if (kind.empty()) { visit(value,nullptr,View{});return; }
    while (!value.empty()) {
        auto pos=value.find(split);
        auto word=Trim(value.substr(0,pos));
        visit(word,RateObject(m,kind,word),pos==View::npos?View{}:split);
        if (pos==View::npos) break;
        value.remove_prefix(pos+split.size());
    }
}
inline void RateIndex(Matches& m) {
    for (std::size_t i=0;i<std::size(feeds);++i) {
        int section=Disclosure(feeds[i]);
        const auto& ed=m.sources.parts[i].edition;
        if (section<0 || !ed || !ed->release) continue;
        m.releases[section]=ed.get();
        const auto& tables=ed->release->tables;
        for (int k=0;k<int(tables.size());++k) {
            auto visit=[&](View word,const Object* obj,View) {
                if (obj) m.rateRefs[{obj->book,obj->id}].try_emplace(std::pair{section,k},word);
            };
            auto& t=tables[k];
            if (odds::topics[section].key=="eggs") for (auto& item:t.subjects) RateWords(m,"egg",item,visit);
            for (auto& row:t.rows) for (std::size_t j=0;j<row.size();++j) {
                auto kind=RateSubject(t.columns[j],row);
                if (!kind.empty()) RateWords(m,kind,row[j],visit);
            }
        }
    }
}
inline bool LineupHead(View name) {
    return One(name,{"キャラ 1","キャラ 2","キャラ 3","1 · Team Variant","1 · パーティ","1 · 編成案",
        "1 · 파티 구성","1 · 阵容方案","1 · 陣容方案","2 · Team","3 · Team"});
}
inline int LineupHero(View name) {
    // Cross-language slots in the publisher's Xiaoyu team table.
    if (One(name,{"Xiaoyu","도산소옥","塗山小玉","小玉","涂山小玉"})) return 101010;
    if (One(name,{"Starborn","성림자","星臨者","星临者"})) return 199001;
    if (One(name,{"Lily","릴리","リリィ","莉莉"})) return 102001;
    if (One(name,{"Anais","애니스","アニス","艾妮丝","艾妮絲"})) return 112002;
    if (One(name,{"Metsa","멧사","メーツァ","米砂"})) return 107002;
    if (One(name,{"Maple","메이플","メイプル","枫糖","楓糖"})) return 199008;
    if (name=="ノノ") return 199003;
    return 0;
}
// Public guides are auxiliary evidence, never votes in the current-version
// numerical consensus. Only unambiguous, whole terms link back to objects.
inline const Object* GuideName(const Matches& m,View label,View column={}) {
    if (LineupHead(column)) if (int id=LineupHero(label)) return m.Get("hero",id);
    if (column=="キャラ" && label=="星臨者(主人公)") return m.Get("hero",199001);
    if (column.starts_with("キボ ") && label.size()==6 && Number(label)>=500000 && Number(label)<600000)
        return m.Get("kibo",Number(label));
    auto resolve=[&](View term)->const Object* {
        if (term.size()<4 || term.find_first_not_of("0123456789.,%× -")==View::npos) return nullptr;
        auto kind=LabBook(column);
        if (kind.empty() && One(column,{"キボ","キボ名","奇波","关联奇波","Kibo","KIBO"})) kind="kibo";
        if (kind.empty() && (LineupHead(column) || One(column,{"角色","キャラクター","キャラ","Character","Characters","Hero"}))) kind="hero";
        if (kind.empty() && One(column,{"灵子","靈子","アニマ","Anima","Soul Essence"})) kind="anima";
        if (!kind.empty()) {
            auto item=m.named.find({kind,term});
            if (item!=m.named.end()) return item->second;
        }
        auto it=m.names.find(term);
        return it!=m.names.end()?it->second:nullptr;
    };
    if (auto* obj=resolve(label)) return obj;
    if (label.starts_with('#')) {
        auto n=label.find(' ');
        if (n!=View::npos && Number(label.substr(1,n-1))) label.remove_prefix(n+1);
    }
    for (View mark:{" ×","×"," No."," 最高上限"," Best ceiling"," (Lv."," 5★"," 4★"," 3★"," ★","（★"," (★"," (5★"," (4★"})
        if (auto p=label.find(mark);p!=View::npos) label=label.substr(0,p);
    return resolve(label);
}
// Scope cross-language names to the lists where the publisher's English
// and Japanese versions identify the same slot. Do not apply to other sites.
inline const Object* RatedHero(const Matches& m,View site,View name) {
    if ((site=="kibosoku" && name=="星臨者(主人公)") || name=="主人公（星臨者）" || name=="星臨者（主人公）" || name=="星臨者" ||
        name=="星临者" || name=="Starborn") return m.Get("hero",199001);
    if (site=="apdb") {
        constexpr std::pair<View,View> names[]{{"藍香子","Lan Xiangzi"},{"ファリダ","Faridah"},
            {"落清","Luo Qing"},{"シンフォリア","Symphoria"},{"韓悠々","Han Youyou"},{"リリ","Lily"},{"ミティ","Mitty"}};
        for (auto& [label,en]:names) if (name==label) name=en;
    }
    Text normalized;
    if (site=="yuan") {normalized=web::Simplified(name);name=normalized;}
    auto* obj=GuideName(m,name,"角色");
    return obj && obj->book=="hero"?obj:nullptr;
}
inline void TableIndex(Matches& m,const Directory& d) {
    if (!m.sources.guides) return;
    std::map<Text,std::pair<std::size_t,const journey::Entry*>,std::less<>> chapters;
    for (auto i:{journey::StarsJP,journey::StarsEN,journey::StaffJP,journey::StaffEN,journey::TierJP,journey::TierEN,
            journey::LibraryJP,journey::LibraryEN,journey::GoodsJP,journey::GoodsEN,journey::FoodJP,journey::FoodEN}) {
        if (auto& ch=d.journey.shelf[i]) for (auto& entry:ch->rows) {
            if (entry.slug.empty()) continue;
            auto key=journey::ReadLink(i,entry);
            if (auto q=key.find('?');q!=Text::npos) key.erase(q);
            chapters.try_emplace(std::move(key),i,&entry);
        }
    }
    for (auto& item:m.links) {
        if (item.historical) continue;
        auto key=item.site->key;
        if (key=="ennead" && !chapters.empty()) {
            auto hit=chapters.find(Text(item.site->origin)+item.page->path);
            if (hit!=chapters.end()) {
                auto [i,e]=hit->second;
                item.chapter=i;
                item.entryKey=e->key;
                item.chapterTitle=e->title;
                item.words+=" "+SearchText(e->title);
            }
        }
        if (!One(key,{"ennead","dex","tools","gamerch","apdb","apcodes","azuwiki","kibosoku","hub","azupuro","badagyeol","ale","nod","meta","yuan"})) continue;
        auto* g=m.sources.guides->Find(key,item.page->path);
        if (!g) continue;
        item.guide=g;
        if (key=="ennead" && !item.historical && item.page->path.starts_with("anima/") &&
            item.object && item.object->book=="anima" && item.note && item.note->title==g->title)
            m.animaLevels.emplace(item.object->id,&item);
        ++m.tablePages;
        m.tableRows+=g->Rows();
        m.tablePaths.emplace(std::pair<View,View>{key,item.page->path},&item);
        std::set<const Object*> found;
        std::set<View> seen;
        auto record=[&](View label,View heading,unsigned n) {
            if (label.empty() || label=="—") return;
            if (item.words.size()<65536 && seen.insert(label).second && label.find_first_not_of("0123456789 ,.%+-")!=View::npos)
                item.words+=" "+SearchText(label);
            auto* obj=ratings::Find(key,item.page->path)?
                (heading=="角色"?RatedHero(m,key,label):nullptr):GuideName(m,label,heading);
            if (!obj || !found.insert(obj).second) return;
            m.tables[{obj->book,obj->id}].emplace_back(&item,n);
            for (auto& term:obj->name)
                if (!term.empty() && item.words.size()<65536 && seen.insert(term).second) item.words+=" "+SearchText(term);
        };
        record(g->title,{},0);
        for (unsigned n=0;n<g->sheets.size();++n) {
            auto& sheet=g->sheets[n];
            record(sheet.name,{},n);
            for (auto& row:sheet.rows)
                for (std::size_t j=0;j<row.size();++j) record(row[j],sheet.columns[j],n);
        }
    }
}
// Only enrich absent curves. When the simulator's own edition catches up,
// its row is used again without altering the cached source or its ETag.
inline void JoinAnima(Directory& d,const Matches& m) {
    if (!d.encounters || !d.encounters->base) return;
    auto book=std::make_shared<encounter::Book>(*d.encounters);
    book->additional.clear();
    for (auto& [id,link]:m.animaLevels) {
        if (book->base->Find("essences",id)) continue;
        if (!d.heroes.cn || !d.heroes.cn->rows.contains(id)) continue;
        auto& header=d.heroes.cn->rows.at(id);
        auto& sheet=link->guide->sheets.front();
        int extra=facts::SoulExtra(sheet.columns.back());
        if (!extra || sheet.rows.size()!=100) continue;
        Text role;
        for (auto [name,type]:{std::pair<View,View>{"爆发","Burst"},{"猛攻","Assault"},{"破坏","Breaker"},
                {"增幅","Amplifier"},{"赋予","Bestower"},{"","Any Role"}})
            if (header.role==name) {role=type;break;}
        if (role.empty()) continue;
        auto& part=book->additional[id];
        part.item={{"id",id},{"group",id},{"role",role},{"name",link->guide->title}};
        for (auto& row:sheet.rows) {
            int col=0;
            for (int key:{1,3,5,extra})
                part.stats[std::to_string(key)].push_back(facts::SoulUnits(row[++col],key==7 || key==8 || (key>=1000 && key<2000)));
        }
        // Verified by the two public skill listings. Conditions are optional:
        // never assume a particular hit, mark, stack or cooldown was met.
        if ((id!=10086 && id!=10148 && id!=10164) || role!="Burst" || header.skills.size()!=1) continue;
        auto& params=header.skills.front().effects;
        if (params.size()!=5) continue;
        Json chances=Json::array(),power=Json::array();
        for (View value:params) {
            if (id==10164) {
                auto cut=value.find(" / ");
                if (cut==value.npos) break;
                auto crit=facts::SoulUnits(value.substr(0,cut),true);
                auto amp=facts::SoulUnits(value.substr(cut+3),true);
                if (crit<=0 || amp<=0 || crit>10000 || amp>10000) break;
                chances.push_back(crit);power.push_back(amp);
            } else {
                if (!value.starts_with("0.") || value.size()>6) break;
                auto digits=Text(value.substr(2));digits.resize(4,'0');
                int amount=facts::SoulUnits(digits,false);
                if (amount<=0 || amount>10000) break;
                chances.push_back(amount);
            }
        }
        if (chances.size()!=5) continue;
        Json boosts=Json::array({Json{{"attr",7},{"calc",1},{"v",chances}}});
        if (power.size()==5) boosts.push_back(Json{{"attr",8},{"calc",1},{"v",power}});
        part.effects=Json::array({Json{{"buffs",boosts},{"always",false},{"secs",id==10148?3:12},
            {"stacks",id==10148?5:id==10164?4:1}}});
    }
    d.encounters=std::move(book);
}
inline void NameIndex(Matches& m) {
    for (auto& [key,obj]:m.objects) {
        WordList terms;
        auto put=[&](View label,unsigned lang,View credit) {
            if (!WordLanguage(label,lang) || (label.size()<=10 && Number(label)==key.second)) return;
            // Some editions reuse the base locale when a title has no translation.
            // Retain shared names when the two catalogue fields really agree.
            if (lang<3 && !credit.empty() && !obj.name[lang].empty() && label!=obj.name[lang] &&
                (label==obj.name[0] || label==obj.name[1] || label==obj.name[2])) return;
            auto comparable=Phrase(label);
            if (comparable.empty()) return;
            auto it=std::find_if(terms.begin(),terms.end(),[&](auto& word){
                return word.language==lang && word.term==comparable;
            });
            if (it==terms.end()) {
                terms.push_back({label,std::move(comparable),lang,{},credit.empty()});
                it=std::prev(terms.end());
            }
            if (!credit.empty() && std::find(it->credits.begin(),it->credits.end(),credit)==it->credits.end())
                it->credits.push_back(credit);
        };
        for (unsigned i=0;i<4;++i) put(obj.name[i],i,{});
        for (auto i:obj.articles) {
            auto& link=m.links[i];
            if (!link.note || link.historical || link.object!=&obj || (link.site->key=="ale" && link.page->path.find("/progression/spirits/")!=View::npos))
                continue;
            if (link.page->topic!=obj.book && link.site->key!="archive") continue;
            auto language=link.page->language;
            for (unsigned lang=0;lang<std::size(languages);++lang)
                if (language==languages[lang]) put(link.note->title,lang,link.site->name);
        }
        if (terms.empty()) continue;
        std::stable_sort(terms.begin(),terms.end(),[](const Spelling& a,const Spelling& b) {
            if (a.language!=b.language) return a.language<b.language;
            if (a.credits.size()!=b.credits.size()) return a.credits.size()>b.credits.size();
            return a.catalogue && !b.catalogue;
        });
        m.words.emplace(key,std::move(terms));
    }
}
inline void Connect(Directory& d) {
    auto result=std::make_shared<Matches>();
    result->sources=d.sources;
    PreviewLineups(result->sources);
    for (auto& s:result->sources.parts) if (!s.edition && s.reference) s.edition=s.reference;
    for (std::size_t i=0;i<std::size(feeds);++i) {
        auto& entry=result->sources.parts[i];
        if (feeds[i].site=="archive" && entry.edition && entry.edition->game.channel==evidence::Channel::Public)
            result->cnResource=std::max(result->cnResource,entry.edition->game.resource);
        if (int tool=PetTool(feeds[i]);tool>=0 && entry.edition)
            result->laboratories[tool]=entry.edition->laboratory.get();
        if (VitalTool(feeds[i]) && entry.edition) result->assessment=entry.edition->assessment.get();
        if (!Curriculum(feeds[i])) continue;
        if (entry.edition && !entry.edition->training.routes.empty()) result->study=&entry.edition->training;
    }
    Aliases aliases;
    Subjects(d,*result,aliases);
    // Stable world-book numbers own the record. A roster without numbers
    // can only supplement one unambiguous title. Keep otherwise unplaced
    // entries searchable under their publication key.
    std::map<Text,Text,std::less<>> byTitle;
    auto bookTitle=[](View title) {
        if (title.starts_with("阅读物 · ")) title.remove_prefix(View("阅读物 · ").size());
        return Phrase(title);
    };
    for (std::size_t i=0;i<std::size(feeds);++i) {
        const auto& feed=feeds[i];
        const auto& edition=result->sources.parts[i].edition;
        if (feed.site!="archive" || feed.kind!=Kind::Shelf || feed.path!="reading" || !edition) continue;
        for (const auto& [path,note]:edition->notes) {
            if (!path.starts_with("reading/") || note.title.empty()) continue;
            Text key=path.substr(8);
            if (key.empty() || key.size()>120) continue;
            auto& item=result->books[key];item.chinese=&note;
            if (key.find_first_not_of("0123456789")==Text::npos) {
                auto id=Number(key);
                if (id>0 && std::to_string(id)==key) result->Add("reading",id,0,note.title);
            }
            auto name=bookTitle(note.title);
            auto [it,added]=byTitle.try_emplace(name,key);
            if (!added && it->second!=key) it->second.clear();
        }
    }
    for (std::size_t i=0;i<std::size(feeds);++i) {
        const auto& feed=feeds[i];
        const auto& edition=result->sources.parts[i].edition;
        if (feed.site!="bwiki" || feed.kind!=Kind::Roster || !edition) continue;
        for (const auto& [path,note]:edition->notes) {
            if (!path.starts_with("reading/") || note.title.empty()) continue;
            auto it=byTitle.find(bookTitle(note.title));
            if (it!=byTitle.end() && it->second.empty()) {
                for (auto& [_,entry]:result->books)
                    if (entry.chinese && bookTitle(entry.chinese->title)==it->first) entry.homonym=&note;
                continue;
            }
            Text key;
            if (it!=byTitle.end()) key=it->second;
            // Three current editions agree on book 20014. Retain the
            // differently priced roster title as a variant, never a price.
            if (key.empty() && note.title=="艾妲的记账本：3000尤尼购物挑战") {
                auto known=result->books.find("20014");
                if (known!=result->books.end() && known->second.chinese &&
                    known->second.chinese->title=="艾妲的记账本：4000尤尼购物挑战") key="20014";
            }
            if (key.empty()) key="bw-"+note.title;
            if (key.size()<=150) result->books[key].roster=&note;
        }
    }
    struct Details {
        const Note* note{};
        const evidence::Edition* game{};
        bool listed{};
    };
    std::map<std::pair<View,View>,Details> metadata;
    std::map<std::pair<View,View>,int> names;
    for (const auto& [_,o]:result->objects) {
        if (!One(o.book,{"kibo","hero","gear","anima","reading","item","food","factor","vehicle","egg"})) continue;
        for (const auto& name:o.name) {
            if (name.empty()) continue;
            auto [it,ok]=names.emplace(std::pair<View,View>{o.book,name},o.id);
            if (!ok && it->second!=o.id) it->second=0;
            if (name.size()>=4) {
                auto [member,added]=result->named.emplace(std::pair<View,View>{o.book,name},&o);
                if (!added && member->second!=&o) member->second=nullptr;
                auto [pos,isNew]=result->names.emplace(name,&o);
                if (!isNew && pos->second!=&o) pos->second=nullptr;
            }
        }
    }
    std::size_t count{};
    for (std::size_t i=0;i<result->sources.parts.size();++i) {
        const auto& part=result->sources.parts[i];
        if (!part.edition) continue;
        if (Primary(feeds[i])) count+=part.edition->pages.size();
        if (feeds[i].kind!=Kind::Map) for (auto& [path,note]:part.edition->notes) {
            auto key=std::pair<View,View>{feeds[i].site,path};
            auto [it,unique]=metadata.emplace(key,Details{&note,&part.edition->game});
            if (unique) continue;
            auto& first=it->second.note;
            // A pre-version cache of the very same publisher and path cannot
            // strip the current game stamp or supply unlabeled old values.
            if (feeds[i].site=="archive" && it->second.game && *it->second.game!=part.edition->game) {
                auto live=[](const evidence::Edition& e) {
                    return e.channel==evidence::Channel::Public && e.resource>0;
                };
                bool prior=live(*it->second.game), incoming=live(part.edition->game);
                if (prior!=incoming) {
                    if (incoming) {
                        first=&note;
                        it->second.game=&part.edition->game;
                    }
                    continue;
                }
            }
            if (first->fields.empty() && !note.fields.empty() && !first->id && first->image.empty()) {
                first=&note;
                it->second.game=&part.edition->game;
                continue;
            }
            if (first->title!=note.title || (first->id && note.id && first->id!=note.id)) continue;
            if (auto prev=it->second.game;prev && *prev!=part.edition->game) {
                // Do not lend the newer row's stamp to fields from an old edition.
                if (evidence::Earlier(*prev,part.edition->game)) {
                    first=&note;
                    it->second.game=&part.edition->game;
                    continue;
                }
                if (evidence::Earlier(part.edition->game,*prev)) continue;
                it->second.game=nullptr;
            }
            auto& merged=result->combined.try_emplace(key,*first).first->second;
            if (merged.image.empty()) merged.image=note.image;
            if (!merged.id) merged.id=note.id;
            for (const auto& pair:note.fields)
                if (std::find(merged.fields.begin(),merged.fields.end(),pair)==merged.fields.end())
                    merged.fields.emplace_back(pair);
            first=&merged;
        }
    }
    // Collect the locale-independent slug only after a unique original name
    // match, so an original in a fifth language can use the same deep link.
    for (std::size_t i=0;i<result->sources.parts.size();++i) {
        auto& part=result->sources.parts[i];
        if (!part.edition || feeds[i].kind==Kind::Map) continue;
        auto* site=Find(feeds[i].site);
        for (auto& page:part.edition->pages) {
            auto& note=part.edition->notes.at(page.path);
            auto label=names.find({page.topic,note.title});
            if (label==names.end() || !label->second) continue;
            View language;
            auto subject=Subject(*site,page.path,language);
            if (subject.find('/')!=View::npos)
                aliases.Add(site->key,subject,label->second);
        }
    }
    result->links.reserve(count);
    for (std::size_t i=0;i<result->sources.parts.size();++i) {
        auto& part=result->sources.parts[i];
        if (!part.edition || !Primary(feeds[i])) continue;
        auto* site=Find(feeds[i].site);
        for (const auto& page:part.edition->pages) {
            View language;
            auto subject=Subject(*site,page.path,language);
            // A catalogue may also appear in a sitemap. Keep the original
            // update date and attach the detail once, even across languages.
            auto& meta=metadata[{site->key,page.path}];
            if (meta.listed) continue;
            meta.listed=true;
            ++result->counts[i];
            auto* note=meta.note;
            auto match=IdAt(site->key,subject);
            if (site->key=="ale" && subject.starts_with("progression/spirits/") && result->sources.guides) {
                if (auto* guide=result->sources.guides->Find(site->key,page.path)) {
                    auto label=names.find({"anima",guide->title});
                    if (label!=names.end() && label->second) {
                        auto obj=result->objects.find({"anima",label->second});
                        if (obj!=result->objects.end() && obj->second.name[2]==guide->title)
                            match={"anima",label->second};
                    }
                }
            }
            if (match.first.empty() && note && note->id && page.topic=="kibo") match={"kibo",note->id};
            if (match.first.empty() && note && feeds[i].kind!=Kind::Feature) {
                auto label=names.find({page.topic,note->title});
                if (label!=names.end() && label->second) match={page.topic,label->second};
            }
            if (match.first.empty()) {
                auto local=aliases.ids.find({site->key,Text(subject)});
                if (local!=aliases.ids.end()) match={page.topic,local->second};
                else match=aliases.Match(site->key,page.topic,subject);
            }
            if (note && site->key=="apdb" && note->title=="Pei Pei" && page.topic=="hero" && match.first.empty()) {
                auto label=names.find({"hero","Peipei"});
                if (label!=names.end() && label->second) match={"hero",label->second};
            }
            if (note && site->key=="gamerch")
                for (auto& [key,_]:note->fields) if (key=="rerollTier") {
                    auto hero=names.find({"hero",note->title});
                    if (hero!=names.end() && hero->second) match={"hero",hero->second};
                }
            if (note && site->key=="huginn" && One(page.topic,{"hero","kibo"})) {
                // Check the separate Japanese spelling against the actual
                // Japanese sheet. A disagreement leaves the record separate.
                for (auto& [key,spelling]:note->fields) if (key=="jpName") {
                    auto jp=names.find({page.topic,spelling});
                    if (jp==names.end() || !jp->second) continue;
                    auto obj=result->objects.find({page.topic,jp->second});
                    if (obj==result->objects.end() || obj->second.name[2]!=spelling) continue;
                    if (!match.first.empty() && match.second!=jp->second) match={};
                    else match={page.topic,jp->second};
                }
            }
            auto key=site->key=="nod" ? life::Lookup(subject) : life::Key{life::Count,0};
            // Cross the inventory boundary only through an explicit item
            // relation. A number in the production/quest tree isn't an item.
            if (key.first!=life::Count) {
                auto* record=d.lifeGuide[0]?d.lifeGuide[0]->Find(key):nullptr;
                match={};
                if (record && record->item) match={"item",record->item};
                if (!record) key={life::Count,0};
            }
            const Object* obj=nullptr;
            if (auto it=result->objects.find(match);it!=result->objects.end()) obj=&it->second;
            if (site->key=="archive" && note && subject.starts_with("items/") && page.topic=="item") {
                View id=subject.substr(6);
                // A saddle, currency, quest item and a bag item can share a
                // number or a title. Only the bag catalogue has this key.
                if (FactOf(*note,"物品类型")!="道具" || !obj || obj->id!=Number(id) || obj->name[0]!=note->title) obj=nullptr;
            }
            if (!note) note=CatalogNote(d,*result,*site,page,subject,match);
            auto text=SearchText(Unescape(subject));
            if (note) {
                text+=" "+SearchText(note->title);
                for (const auto& [name,value]:note->fields) text+=" "+SearchText(name)+" "+SearchText(value);
            }
            if (key.first!=life::Count) {
                for (const auto& vol:d.lifeGuide)
                    if (auto* rec=vol?vol->Find(key):nullptr) text+=" "+SearchText(rec->name);
            }
            result->links.push_back({site,&page,obj,note,std::move(text),0,0,key,meta.game,i});
        }
    }
    std::stable_sort(result->links.begin(),result->links.end(),[](const auto& a,const auto& b){
        // Avoid letting the largest dictionaries bury fresh editorial material.
        if (a.page->day!=b.page->day) return a.page->day>b.page->day;
        if (bool(a.object)!=bool(b.object)) return b.object!=nullptr;
        return a.site->key<b.site->key;
    });
    // A label identifies a subject only when every occurrence of that
    // label in one language and book is unambiguous within each publisher.
    // Two names that point to different live IDs must never join.
    for (auto& link:result->links) {
        if (!link.note || link.site->key!="hohzuki" || link.page->path!="azurpromilia-team-builder/") continue;
        for (auto& [key,value]:link.note->fields) if (key=="squad") {
            LabParty candidate;
            if (ReadParty(value,candidate)) result->publishedTeams.push_back(candidate);
        }
    }
    CourseLinks(*result);
    SelectCurrent(d,*result);
    std::map<int,std::size_t> materialGroups;
    std::map<life::Key,std::size_t> manualGroups;
    using LabelKey=std::array<View,3>;
    std::map<LabelKey,std::size_t> published;
    std::set<LabelKey> ambiguous;
    std::set<std::array<View,4>> seen;
    auto label=[](const Link& link) {
        return LabelKey{link.page->topic,link.page->language,link.note?View(link.note->title):View{}};
    };
    for (auto& link:result->links) {
        if (link.object || !link.note || link.manual.first!=life::Count) continue;
        auto key=label(link);
        if (!One(key[0],{"item","factor","food","egg","anima","gear","kibo","hero"}) || key[2].empty()) continue;
        if (!seen.insert({key[0],key[1],key[2],link.site->key}).second) ambiguous.insert(key);
    }
    std::map<std::pair<View,View>,std::size_t> articleGroups;
    std::map<std::tuple<View,View,View>,std::size_t> history;
    std::map<std::size_t,Text> archiveNames;
    std::map<const Object*,std::size_t> entityGroups;
    for (unsigned n=0;n<result->links.size();++n) {
        auto& link=result->links[n];
        if (feeds[link.feed].kind==Kind::Shelf && !link.historical && link.note) {
            auto module=feeds[link.feed].path;
            ++result->shelfCounts[module];
            result->byShelfPath.emplace(link.page->path,&link);
            if (link.manual.first!=life::Count) result->relatedShelf.emplace(link.manual,&link);
            link.shelf=ShelfByKey(module);
            auto group=FactOf(*link.note,module=="home"?"家园分类":module=="items"?"物品类型":"关卡");
            if (!group.empty()) for (auto& category:shelfSections) if (category.parent==module &&
                (category.zh==group || (module=="dungeon" && group.starts_with(category.zh)))) {
                link.shelf=&category;
                ++result->shelfCounts[category.key];
                break;
            }
        }
        if (link.historical) {
            View lang;
            auto slug=Subject(*link.site,link.page->path,lang);
            auto [it,added]=history.emplace(std::tuple{link.site->key,link.page->topic,slug},result->groups);
            if (added) ++result->groups;
            link.group=it->second;
            if (link.note) archiveNames[link.group]+=" "+SearchText(link.note->title);
            continue;
        }
        if (auto* obj=link.object) {
            result->objects.at({obj->book,obj->id}).articles.push_back(n);
            auto [it,added]=entityGroups.emplace(obj,result->groups);
            if (added) ++result->groups;
            link.group=it->second;
        } else if (link.manual.first!=life::Count) {
            auto [it,added]=manualGroups.emplace(link.manual,result->groups);
            if (added) ++result->groups;
            link.group=it->second;
        } else if (link.material) {
            auto [it,added]=materialGroups.emplace(link.material,result->groups);
            if (added) ++result->groups;
            link.group=it->second;
        } else {
            auto key=label(link);
            if (seen.contains({key[0],key[1],key[2],link.site->key}) && !ambiguous.contains(key)) {
                auto [it,added]=published.emplace(key,result->groups);
                if (added) ++result->groups;
                link.group=it->second;
            } else {
                View lang;
                auto subject=Subject(*link.site,link.page->path,lang);
                auto [it,added]=articleGroups.emplace(std::pair{link.site->key,subject},result->groups);
                if (added) ++result->groups;
                link.group=it->second;
            }
        }
        if (!link.note) continue;
        if (result->study && link.site->key=="ale") {
            if (result->study->routes.contains(link.page->path)) {
                if (link.object && link.object->book=="hero")
                    result->classes.emplace(link.object->id,&link);
                if (link.page->path.ends_with("/starborn") && link.note->title=="星臨者") {
                    result->classes.emplace(199001,&link);
                    result->classes.emplace(199002,&link);
                }
            }
        }
        if (link.object) {
            auto [it,added]=result->named.emplace(std::pair<View,View>{link.object->book,link.note->title},link.object);
            if (!added && it->second!=link.object) it->second=nullptr;
        }
        auto key=std::pair<View,View>{link.page->topic,link.note->title};
        auto [it,added]=result->glossary.emplace(key,&link);
        if (!added && it->second && it->second->group!=link.group) it->second=nullptr;
    }
    for (auto& link:result->links) if (link.historical)
        link.words+=archiveNames[link.group];
    for (auto& [_,obj]:result->objects) {
        obj.search=std::to_string(obj.id);
        for (const auto& name:obj.name) if (!name.empty()) obj.search+=" "+SearchText(name);
    }
    ReviewValues(d,*result);
    MarkIndex(*result);
    IndexDaily(*result);
    LabIndex(*result);
    CommunityTeams(*result);
    TableIndex(*result,d);
    NameIndex(*result);
    JoinAnima(d,*result);
    RateIndex(*result);
    d.matches=std::move(result);
}

} // namespace kibo::web::sources
