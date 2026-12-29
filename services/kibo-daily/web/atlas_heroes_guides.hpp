#pragma once

namespace kibo::web::heroes::detail {

inline constexpr std::array<const char*,12> Urls={
    "https://promilia.ennead.cc/characters","https://promilia.ennead.cc/ja/characters",
    "https://promilia.ennead.cc/anima","https://promilia.ennead.cc/ja/anima",
    "https://azurpromiliawiki.net/zh-cn/characters/","https://azurpromiliawiki.net/zh-tw/characters/",
    "https://azurpromiliawiki.net/ja/characters/","https://azurpromiliawiki.net/en/characters/",
    "https://azurpromiliawiki.net/zh-cn/spirits/","https://azurpromiliawiki.net/zh-tw/spirits/",
    "https://azurpromiliawiki.net/ja/spirits/","https://azurpromiliawiki.net/en/spirits/"
};

inline View Between(View text,View begin,View end) {
    auto start=text.find(begin);
    if (start==View::npos) return {};
    text.remove_prefix(start+begin.size());
    auto stop=text.find(end);
    return stop==View::npos ? View{} : text.substr(0,stop);
}
inline Text Unpack(View raw) {
    Text out;
    out.reserve(raw.size());
    while (!raw.empty()) {
        if (raw.starts_with("&quot;")) {out+='"'; raw.remove_prefix(6);}
        else if (raw.starts_with("&amp;")) {out+='&'; raw.remove_prefix(5);}
        else if (raw.starts_with("&#39;")) {out+='\''; raw.remove_prefix(5);}
        else {out+=raw.front();raw.remove_prefix(1);}
    }
    return out;
}

inline bool Sane(const Source& source,std::size_t i) {
    const bool anima=(i>=2 && i<4) || i>=8;
    if (source.build<0 || source.build>999999999) return false;
    if (source.rows.size()<(anima ? 75u : 22u) || source.rows.size()>384) return false;
    if (source.unlinked.size()>32) return false;
    for (const auto& title : source.unlinked) if (title.empty() || !Label(title)) return false;
    for (const auto& [id,guide] : source.rows) {
        if (!Id(id) || Anima(id)!=anima || guide.name.empty() || !Label(guide.name) ||
            !Label(guide.extra,384) || !Label(guide.role) || !Label(guide.element)) return false;
        if (i<4 ? !Slug(guide.slug) || !Art(id,guide.art) : !guide.slug.empty() || !guide.art.empty()) return false;
    }
    return true;
}

inline bool Ennead(Source& source,std::size_t i,View html) {
    const bool anima=i>=2;
    const Text key=anima ? "anima" : "characters";
    source.build=Build(html);
    auto data=Between(html,"props=\"{&quot;"+key+"&quot;:","\"");
    if (data.empty()) return false;
    auto doc=Json::parse("{\""+key+"\":"+Unpack(data),nullptr,false);
    if (!doc.is_object() || doc.at("locale").at(1)!=(i%2 ? "ja" : "en")) return false;
    auto lookup=[&](const char* keyName) {
        std::map<int,Text> result;
        for (const auto& item : doc.at("lookups").at(1).at(keyName).at(1)) {
            const auto& row=item.at(1);
            result.emplace(row.at("id").at(1).get<int>(),row.at("name").at(1).get<Text>());
        }
        return result;
    };
    auto roles=lookup("roles");
    auto elements=anima ? std::map<int,Text>{} : lookup("elements");
    for (const auto& pair : doc.at(key).at(1)) {
        const auto& row=pair.at(1);
        auto field=[&](const char* name)->const Json& {return row.at(name).at(1);};
        int id=field("id").get<int>();
        if (!Id(id) || source.rows.contains(id)) return false;
        auto& g=source.rows[id];
        g.name=field("name").get<Text>();
        g.slug=field("slug").get<Text>();
        if (field("role").is_number_integer()) g.role=Find(roles,field("role").get<int>());
        if (anima) {
            g.art=Between(field("icon").get_ref<const Text&>(),"tex_icon_soulessences_",".webp");
            for (const auto& src : field("sources")) Append(g.extra,src.at(1).get<Text>());
        } else {
            g.art=std::to_string(id);
            for (auto name : {"element","subElement"})
                if (field(name).is_number_integer()) Append(g.element,Find(elements,field(name).get<int>()));
        }
        constexpr View root="https://promilia.ennead.cc";
        g.useIcon=anima && field("card").get_ref<const Text&>().starts_with("/images/ui/icon/soulessenceb/");
        if (Asset(id,g.art,false)!=Text(root)+field("icon").get<Text>() ||
            Asset(id,g.art,true,g.useIcon)!=Text(root)+field(anima ? "card" : "portrait").get<Text>()) return false;
    }
    return Sane(source,i);
}

inline bool Wiki(Source& source,std::size_t i,View html) {
    const bool anima=i>=8;
    if (Between(html,"<link rel=\"canonical\" href=\"","\"")!=Urls[i]) return false;
    const View marker=anima ? "data-sp=\"" : "<a class=\"ccard ";
    const View end=anima ? "</button>" : "</a>";
    while (true) {
        auto pos=html.find(marker);
        if (pos==View::npos) break;
        html.remove_prefix(pos);
        auto close=html.find(end);
        if (close==View::npos || close>4096) return false;
        auto card=html.substr(0,close);
        html.remove_prefix(close+end.size());
        auto key=anima ? Between(card,"data-sp=\"","\"") : Between(card,"/c/","/\"");
        if (anima && key.starts_with("live") && Number(key.substr(4))>0) {
            source.unlinked.push_back(Unpack(Between(card,"<b>","</b>")));
            continue;
        }
        auto id=Number(key);
        if (!Id(id) || source.rows.contains(id)) return false;
        auto& g=source.rows[id];
        g.name=Unpack(Between(card,"<b>","</b>"));
        if (anima) g.extra=Unpack(Between(card,"<small>","</small>"));
    }
    return Sane(source,i);
}

// Fixed-order cache arrays avoid re-serializing thousands of field names. No HTML or URL is cached.
inline void to_json(Json& j,const Skill& s) {
    j=Json::array({s.id,s.name,s.labels,s.values,s.gold,s.cooldown,s.energy,s.icon,s.effects});
}
inline void from_json(const Json& j,Skill& s) {
    j.at(0).get_to(s.id);j.at(1).get_to(s.name);j.at(2).get_to(s.labels);j.at(3).get_to(s.values);
    j.at(4).get_to(s.gold);j.at(5).get_to(s.cooldown);j.at(6).get_to(s.energy);
    j.at(7).get_to(s.icon);j.at(8).get_to(s.effects);
}
inline void to_json(Json& j,const Stage& s) {j=Json::array({s.step,s.level,s.coins,s.condition,s.name,s.items});}
inline void from_json(const Json& j,Stage& s) {
    j.at(0).get_to(s.step);j.at(1).get_to(s.level);j.at(2).get_to(s.coins);
    j.at(3).get_to(s.condition);j.at(4).get_to(s.name);j.at(5).get_to(s.items);
}
inline void to_json(Json& j,const Page& p) {
    j=Json::array({p.name,p.role,p.primary,p.secondary,p.rarity,p.recommend,p.alternative,p.skills,p.grades,p.ranks});
}
inline void from_json(const Json& j,Page& p) {
    j.at(0).get_to(p.name);j.at(1).get_to(p.role);j.at(2).get_to(p.primary);j.at(3).get_to(p.secondary);
    j.at(4).get_to(p.rarity);j.at(5).get_to(p.recommend);j.at(6).get_to(p.alternative);
    j.at(7).get_to(p.skills);j.at(8).get_to(p.grades);j.at(9).get_to(p.ranks);
}
inline void to_json(Json& j,const Guide& s) {j=Json::array({s.name,s.slug,s.art,s.role,s.element,s.extra,s.useIcon});}
inline void from_json(const Json& j,Guide& s) {
    j.at(0).get_to(s.name);j.at(1).get_to(s.slug);j.at(2).get_to(s.art);
    j.at(3).get_to(s.role);j.at(4).get_to(s.element);j.at(5).get_to(s.extra);j.at(6).get_to(s.useIcon);
}
inline bool CacheShape(const Json& node,unsigned depth=0) {
    if (depth>14 || node.is_number_float() || node.is_discarded() || node.is_binary()) return false;
    if (node.is_number_integer()) return node>=0 && node<=4294967295LL;
    if (node.is_string()) return node.get_ref<const Text&>().size()<=2048;
    if (node.is_structured()) {
        if (node.size()>1024) return false;
        for (const auto& value : node) if (!CacheShape(value,depth+1)) return false;
    }
    return true;
}
} // namespace kibo::web::heroes::detail

namespace kibo::web::heroes {

// Only the directory worker can fetch. The static index supplies cold-start entries,
// so visitors never trigger one HTTP request per character. Refresh new/changed
// builds first, then revisit old snapshots for corrections even without a build bump.
template<class Fetch>
inline bool RefreshEnglish(Book& book,Fetch&& fetch,std::stop_token stop) {
    using namespace detail;
    auto now=Now();
    if (stop.stop_requested() || (book.checkedEnglish && now-book.checkedEnglish<23*3600)) return false;
    struct Candidate {int id; Text slug; int build; bool urgent;};
    std::vector<Candidate> queue;
    for (auto index : {0,2}) {
        auto& source=book.sources[index];
        if (!source || source->read+2*86400<now) continue;
        for (const auto& [id,g] : source->rows) {
            if (!Slug(g.slug) || id==199002) continue;
            auto saved=Facts(book,id);
            auto changed=!saved || g.slug!=saved->slug || (source->build && saved->build<source->build);
            if (changed || now-saved->read>=28*86400)
                queue.push_back({id,g.slug,source->build,changed});
        }
    }
    if (queue.empty()) return false;
    std::sort(queue.begin(),queue.end(),[cursor=book.cursor](auto& a,auto& b) {
        if (a.urgent!=b.urgent) return a.urgent;
        if ((a.id>cursor)!=(b.id>cursor)) return a.id>cursor;
        return a.id<b.id;
    });
    unsigned attempts=0;
    for (auto& candidate : queue) {
        if (stop.stop_requested() || attempts>=4) break;
        auto url=EnglishUrl(candidate.id,candidate.slug);
        ++attempts;
        auto body=fetch(url.c_str(),4500L,768*1024);
        if (stop.stop_requested()) break;
        book.checkedEnglish=now;
        book.cursor=candidate.id;
        auto page=std::make_shared<English>();
        if (!ReadEnglish(*page,candidate.id,candidate.slug,body) || page->build<candidate.build) continue;
        auto previous=Facts(book,candidate.id);
        if (previous && (page->build<previous->build || page->skills.size()<previous->skills.size())) continue;
        if (book.english.size()>=512 && !book.english.contains(candidate.id)) continue;
        book.english[candidate.id]=std::move(page);
    }
    return book.checkedEnglish==now;
}

template<class Fetch>
inline bool Refresh(Book& book,Fetch&& fetch,std::stop_token stop) {
    using namespace detail;
    bool changed=false;
    const auto now=Now();
    for (std::size_t i=0;i<Urls.size();++i) {
        if (stop.stop_requested()) break;
        auto& previous=book.sources[i];
        if (previous && previous->read+23*3600>now) continue;
        auto raw=fetch(Urls[i],4000L,512*1024);
        if (stop.stop_requested()) break;
        if (raw.empty() || raw.size()>512*1024) continue;
        auto fresh=std::make_shared<Source>();
        try {
            if (!(i<4 ? Ennead(*fresh,i,raw) : Wiki(*fresh,i,raw))) continue;
        } catch (const Json::exception&) { continue; }
        if (previous && fresh->rows.size()<previous->rows.size()) continue;
        if (previous && previous->build>fresh->build) continue;
        fresh->read=now;
        previous=std::move(fresh);
        changed=true;
    }
    return RefreshEnglish(book,fetch,stop) || changed;
}

inline nlohmann::json Save(const Book& book) {
    using detail::Json;
    auto pack=[](const auto& p,const char* region) {
        if (!p) return Json{};
        return Json::array({p->read,p->rows,p->exp,region});
    };
    auto sources=Json::array();
    for (std::size_t i=0;i<book.sources.size();++i) {
        auto& s=book.sources[i];
        sources.push_back(s ? Json::array({s->read,s->rows,s->unlinked,s->build,i}) : Json{});
    }
    auto english=Json::array();
    for (const auto& [id,entry] : book.english)
        if (entry) english.push_back(Json::array({id,detail::Packed(*entry)}));
    return {{"version",3},{"cn",pack(book.cn,"cn")},{"jp",pack(book.jp,"jp")},{"sources",std::move(sources)},
        {"english",std::move(english)},{"checkedEnglish",book.checkedEnglish},{"cursor",book.cursor}};
}

inline bool Restore(Book& book,const nlohmann::json& data) {
    using namespace detail;
    Book next;
    auto now=Now();
    try {
        if (data.at("version")!=3 || !CacheShape(data)) return false;
        for (auto lang : {"cn","jp"}) {
            const auto& row=data.at(lang);
            if (row.is_null()) continue;
            if (!row.is_array() || row.size()!=4 || row.at(1).size()>512 || row.at(3)!=lang) return false;
            auto sheet=std::make_shared<Sheet>();
            row.at(0).get_to(sheet->read); row.at(1).get_to(sheet->rows); row.at(2).get_to(sheet->exp);
            if (sheet->read>now || sheet->read<=0 || row.at(1).size()!=sheet->rows.size() || !Sane(*sheet))
                return false;
            (View(lang)=="jp" ? next.jp : next.cn)=std::move(sheet);
        }
        const auto& sources=data.at("sources");
        if (!sources.is_array() || sources.size()!=next.sources.size()) return false;
        for (std::size_t i=0;i<next.sources.size();++i) {
            const auto& row=sources.at(i);
            if (row.is_null()) continue;
            if (!row.is_array() || row.size()!=5 || row.at(1).size()>384 || row.at(4)!=i) return false;
            auto source=std::make_shared<Source>();
            row.at(0).get_to(source->read); row.at(1).get_to(source->rows); row.at(2).get_to(source->unlinked);
            row.at(3).get_to(source->build);
            if (source->read>now || source->read<=0 || row.at(1).size()!=source->rows.size() || !Sane(*source,i))
                return false;
            next.sources[i]=std::move(source);
        }
        {
            data.at("checkedEnglish").get_to(next.checkedEnglish);
            data.at("cursor").get_to(next.cursor);
            if (next.checkedEnglish<0 || next.checkedEnglish>now || (next.cursor && !Id(next.cursor))) return false;
            const auto& updates=data.at("english");
            if (!updates.is_array() || updates.size()>512) return false;
            for (const auto& row : updates) {
                if (!row.is_array() || row.size()!=2 || !row.at(0).is_number_integer()) return false;
                auto id=row.at(0).get<int>();
                auto page=std::make_shared<English>();
                if (next.english.contains(id) || !UnpackEnglish(*page,id,row.at(1))) return false;
                next.english.emplace(id,std::move(page));
            }
        }
    } catch (const Json::exception&) {return false;}
    book=std::move(next);
    return true;
}
} // namespace kibo::web::heroes
