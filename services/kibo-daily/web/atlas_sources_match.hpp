#pragma once

#include "directory.hpp"
#include "atlas_sources_read.hpp"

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
};
using Entity=std::pair<View,int>;
struct Matches {
    // These pointers are entirely self-owned. An in-flight page never
    // refers to a mutable directory, a network buffer or a replaced edition.
    Book sources;
    std::map<Entity,Object> objects;
    std::vector<Link> links;
    std::map<View,const Object*,std::less<>> names;
    std::map<std::pair<View,View>,const Object*> named;
    std::size_t groups{};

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
            {"hero/","hero"},{"vehicle/","vehicle"},{"home/talents/","talent"}};
        for (const auto& [prefix,book]:ids) if (Starts(path,prefix)) return {book,Number(path)};
    } else if (site=="nod") {
        constexpr std::pair<View,View> keys[]{
            {"characters/character-","hero"},{"characters/kibo-","kibo"},{"mechanics/kibo-gene-","factor"},
            {"mechanics/world-achievement-","achieve"},{"items/kibo-egg-","egg"},{"items/accessory-","gear"},
            {"items/inventory-","item"},{"items/soulessence-","anima"},{"guides/world-book-","reading"}};
        for (const auto& [prefix,book]:keys) if (Starts(path,prefix)) return {book,Number(path)};
    } else if (site=="wiki") {
        if (Starts(path,"k/")) return {"kibo",Number(path)};
        if (Starts(path,"c/")) return {"hero",Number(path)};
    } else if (site=="azuwiki") {
        if (Starts(path,"chipo/b")) return {"kibo",Number(path)};
        if (Starts(path,"chars/b")) return {"hero",Number(path)};
        if (Starts(path,"reison/br")) return {"anima",Number(path)};
    } else if (site=="handbook") {
        if (Starts(path,"equipment/")) return {"gear",Number(path)};
        if (Starts(path,"kibo/") && Number(path)>=500000) return {"kibo",Number(path)};
    } else if (site=="azupuro") {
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

inline void Connect(Directory& d) {
    auto result=std::make_shared<Matches>();
    result->sources=d.sources;
    Aliases aliases;
    Subjects(d,*result,aliases);
    std::map<std::pair<View,View>,const Note*> metadata;
    std::map<std::pair<View,View>,int> names;
    for (const auto& [_,o]:result->objects) {
        if (!One(o.book,{"kibo","hero","gear","anima","reading","item","food","factor","vehicle"})) continue;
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
    for (std::size_t i=0;i<d.sources.parts.size();++i) {
        const auto& part=d.sources.parts[i];
        if (!part.edition) continue;
        if (Primary(feeds[i])) count+=part.edition->pages.size();
        if (feeds[i].kind!=Kind::Map) for (auto& [path,note]:part.edition->notes)
            metadata.emplace(std::pair<View,View>{feeds[i].site,path},&note);
    }
    // Collect the locale-independent slug only after a unique original name
    // match, so an original in a fifth language can use the same deep link.
    for (std::size_t i=0;i<d.sources.parts.size();++i) {
        auto& part=d.sources.parts[i];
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
    for (std::size_t i=0;i<d.sources.parts.size();++i) {
        auto& part=d.sources.parts[i];
        if (!part.edition || !Primary(feeds[i])) continue;
        auto* site=Find(feeds[i].site);
        for (const auto& page:part.edition->pages) {
            View language;
            auto subject=Subject(*site,page.path,language);
            const auto meta=metadata.find({site->key,page.path});
            auto* note=meta==metadata.end() ? nullptr : meta->second;
            auto match=IdAt(site->key,subject);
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
            const Object* obj=nullptr;
            if (auto it=result->objects.find(match);it!=result->objects.end()) obj=&it->second;
            auto text=SearchText(Unescape(subject));
            if (note) {
                text+=" "+SearchText(note->title);
                for (const auto& [name,value]:note->fields) text+=" "+SearchText(name)+" "+SearchText(value);
            }
            result->links.push_back({site,&page,obj,note,std::move(text)});
        }
    }
    std::stable_sort(result->links.begin(),result->links.end(),[](const auto& a,const auto& b){
        // Avoid letting the largest dictionaries bury fresh editorial material.
        if (a.page->day!=b.page->day) return a.page->day>b.page->day;
        if (bool(a.object)!=bool(b.object)) return b.object!=nullptr;
        return a.site->key<b.site->key;
    });
    std::map<std::pair<View,View>,std::size_t> articleGroups;
    std::map<const Object*,std::size_t> entityGroups;
    for (unsigned n=0;n<result->links.size();++n) {
        auto& link=result->links[n];
        if (auto* obj=link.object) {
            result->objects.at({obj->book,obj->id}).articles.push_back(n);
            auto [it,added]=entityGroups.emplace(obj,result->groups);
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
    for (auto& [_,obj]:result->objects) {
        obj.search=std::to_string(obj.id);
        for (const auto& name:obj.name) if (!name.empty()) obj.search+=" "+SearchText(name);
    }
    d.matches=std::move(result);
}

} // namespace kibo::web::sources
