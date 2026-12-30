#pragma once

#include "atlas_sources_notes.hpp"

#include <filesystem>
#include <fstream>

namespace kibo::web::sources {

struct Response {
    long code{};
    Text body,etag,modified;
    evidence::Edition game{};
    int package{};
};
inline bool Header(View value) {
    return value.size()<=192 && std::all_of(value.begin(),value.end(),
        [](unsigned char c){return c>=32 && c<=126;});
}
inline void Difference(const Edition& old,Edition& next) {
    auto before=old.pages.begin();
    for (const auto& page:next.pages) {
        while (before!=old.pages.end() && before->path<page.path) {
            ++next.removed;
            ++before;
        }
        if (before==old.pages.end() || before->path!=page.path) ++next.additions;
        else {
            if (before->day!=page.day || (!next.notes.empty() &&
                (!old.notes.contains(page.path) || next.notes.at(page.path)!=old.notes.at(page.path)))) ++next.revisions;
            ++before;
        }
    }
    next.removed+=static_cast<int>(old.pages.end()-before);
}
// Ordinary directories can carry different game editions on different
// rows. Preserve a proven newer card, but let unrelated cards advance.
// Structured multi-row calculators remain atomic at the dataset level.
inline void RetainCards(const Edition& old,Edition& next) {
    if (old.notes.empty() || next.notes.empty() || old.assessment || old.laboratory ||
        old.release || !old.training.routes.empty()) return;
    for (auto& page:next.pages) {
        auto a=old.notes.find(page.path);
        auto b=next.notes.find(page.path);
        if (a==old.notes.end() || b==next.notes.end() || a->second.id!=b->second.id) continue;
        auto before=evidence::Marked(a->second.fields);
        if (before==evidence::Edition{}) continue;
        auto after=evidence::Marked(b->second.fields);
        if (evidence::Retain(before,after)) continue;
        auto previous=std::lower_bound(old.pages.begin(),old.pages.end(),page.path,
            [](auto& p,View path){return p.path<path;});
        if (previous==old.pages.end() || previous->path!=page.path || previous->topic!=page.topic ||
            previous->language!=page.language) continue;
        page.day=previous->day;
        b->second=a->second;
        b->second.retained=true;
    }
}
inline bool Apply(const Feed& feed,Status& status,const Response& reply,std::int64_t now) {
    status.attempted=now;
    auto fail=[&] {
        status.failures=std::min(status.failures+1,9);
        return false;
    };
    status.retryAfter=0;
    if (reply.code==401 || reply.code==403 || reply.code==429 || reply.body.find("<title>One moment, please")!=View::npos ||
        reply.body.find("<title>Just a moment")!=View::npos) {
        status.retryAfter=now+86400;
        return fail();
    }
    if (reply.code==200) {
        auto next=std::make_shared<Edition>();
        if (feed.kind==Kind::Shelf) {
            next->game=reply.game;
            next->package=reply.package;
            if (reply.package<1 || reply.package>reply.game.resource ||
                (status.reference && reply.package<status.reference->package)) return fail();
        }
        if (status.reference && !evidence::Retain(status.reference->game,next->game)) return fail();
        if (!Contents(feed,reply.body,*next)) return fail();
        if (status.edition) {
            if (notes::LabFeed(feed) && !status.edition->notes.empty()) {
                const auto& before=status.edition->notes.begin()->second.fields;
                if (next->notes.empty() || next->notes.begin()->second.fields.size()*5<before.size()*4) return fail();
            }
            if (!evidence::Retain(status.edition->game,next->game) || next->package<status.edition->package) return fail();
            RetainCards(*status.edition,*next);
            Difference(*status.edition,*next);
            if (!next->revisions && (status.edition->game!=next->game || status.edition->package!=next->package)) ++next->revisions;
            if (status.edition->assessment) {
                auto& old=*status.edition->assessment;
                if (!next->assessment || !vitals::Covers(*next->assessment,old)) return fail();
                if (!next->revisions && old.snapshot!=next->assessment->snapshot) ++next->revisions;
            }
            if (status.edition->laboratory) {
                const auto& old=*status.edition->laboratory;
                if (!next->laboratory || !petlab::Complete(old,*next->laboratory)) return fail();
                if (!next->revisions && old.snapshot!=next->laboratory->snapshot) ++next->revisions;
            }
            if (status.edition->release) {
                if (!next->release || next->pages.front().day<status.edition->pages.front().day) return fail();
                const auto& old=status.edition->release->sheets;
                if (next->release->sheets.size()*5<old.size()*4) return fail();
                if (!next->revisions && old!=next->release->sheets) ++next->revisions;
            }
            if (feed.kind!=Kind::Stream && std::size_t(next->removed)*5>status.edition->pages.size()) return fail();
        }
        if (!status.edition || next->additions || next->revisions || next->removed ||
            next->training!=status.edition->training) {
            next->changed=now;
            status.edition=std::move(next);
        }
        status.reference.reset();
        status.etag=Header(reply.etag) ? reply.etag : Text{};
        status.modified=Header(reply.modified) ? reply.modified : Text{};
    } else if (reply.code!=304 || !status.edition ||
               (status.etag.empty() && status.modified.empty())) return fail();
    status.checked=now;
    status.failures=0;
    return true;
}

// Every publisher and locale has its own replace-by-rename cache. A corrupt
// file, a new feed or an interrupted refresh cannot drop the other editions.
inline Json Save(const Feed& feed,const Status& status) {
    Json doc={{"schema",1},{"feed",Address(feed)},{"checked",status.checked},
        {"attempted",status.attempted},{"failures",status.failures},{"retry",status.retryAfter}};
    if (status.edition) {
        auto& ed=*status.edition;
        doc["etag"]=status.etag;
        doc["modified"]=status.modified;
        doc["changed"]=ed.changed;
        doc["delta"]=Json::array({ed.additions,ed.revisions,ed.removed});
        if (ed.game!=evidence::Edition{}) doc["game"]=Json::array({ed.game.region,ed.game.client,ed.game.resource,int(ed.game.channel)});
        if (ed.package) doc["package"]=ed.package;
        if (ed.assessment) doc["assessment"]=Json::parse(ed.assessment->snapshot);
        if (ed.laboratory) doc["petlab"]=Json::parse(ed.laboratory->snapshot);
        if (ed.release) doc["disclosure"]=ed.release->sheets;
        if (Curriculum(feed)) {
            doc["materials"]=ed.training.items;
            doc["courses"]=ed.training.routes;
        }
        auto& pages=doc["pages"]=Json::array();
        for (const auto& page:ed.pages) {
            if (feed.kind==Kind::Map) pages.push_back(Json::array({page.path,page.day}));
            else {
                const auto& note=ed.notes.at(page.path);
                if (note.retained) doc["retained"].push_back(page.path);
                auto values=Json::array({page.path,page.day,note.title,note.id,note.fields});
                if (!note.image.empty()) values.push_back(note.image);
                pages.push_back(std::move(values));
            }
        }
    }
    return doc;
}
inline bool Restore(const Feed& feed,Status& status,const Json& doc,std::int64_t now) {
    try {
        if (doc.at("schema")!=1 || doc.at("feed")!=Address(feed)) return false;
        Status s;
        doc.at("attempted").get_to(s.attempted);
        doc.at("checked").get_to(s.checked);
        doc.at("failures").get_to(s.failures);
        s.retryAfter=doc.value("retry",std::int64_t{});
        if (s.retryAfter<0 || s.retryAfter>now+86400) return false;
        if (s.attempted<1 || s.attempted>now || s.checked<0 || s.checked>s.attempted ||
            s.failures<0 || s.failures>9 || (!s.failures && s.checked!=s.attempted)) return false;
        if (s.checked) {
            auto ed=std::make_shared<Edition>();
            doc.at("etag").get_to(s.etag);
            doc.at("modified").get_to(s.modified);
            doc.at("changed").get_to(ed->changed);
            const auto& delta=doc.at("delta");
            const auto& rows=doc.at("pages");
            if (!Header(s.etag) || !Header(s.modified) || ed->changed<1 || ed->changed>s.checked ||
                !rows.is_array() || rows.size()<feed.minimum || rows.size()>12000 ||
                !delta.is_array() || delta.size()!=3) return false;
            for (const auto& value:delta)
                if (!value.is_number_integer() || value<0 || value>12000) return false;
            delta.at(0).get_to(ed->additions);
            delta.at(1).get_to(ed->revisions);
            delta.at(2).get_to(ed->removed);
            ed->pages.reserve(rows.size());
            for (const auto& row:rows) {
                if (!row.is_array() || (feed.kind==Kind::Map?row.size()!=2:(row.size()!=5 && row.size()!=6)) || !row.at(1).is_number_integer()) return false;
                Page page{row.at(0).get<Text>(),{},{},row.at(1).get<int>()};
                if ((page.day && !ValidDay(page.day)) || !ClassifyFeed(feed,page) ||
                    (!ed->pages.empty() && ed->pages.back().path>=page.path)) return false;
                if (feed.kind!=Kind::Map) {
                    Note note;
                    row.at(2).get_to(note.title);
                    row.at(3).get_to(note.id);
                    row.at(4).get_to(note.fields);
                    if (row.size()==6) row.at(5).get_to(note.image);
                    if (!notes::Good(feed,page,note)) return false;
                    if (feed.site=="wiki" && feed.path.ends_with("kibo/") && page.topic=="kibo")
                        std::erase_if(note.fields,[](auto& field){return field.first=="stars";});
                    ed->notes.emplace(page.path,std::move(note));
                }
                ed->pages.push_back(std::move(page));
            }
            if (doc.contains("retained")) {
                const auto& kept=doc.at("retained");
                if (!kept.is_array() || kept.size()>ed->notes.size()) return false;
                for (auto& path:kept) {
                    if (!path.is_string()) return false;
                    auto it=ed->notes.find(path.get_ref<const Text&>());
                    if (it==ed->notes.end() || it->second.retained ||
                        evidence::Marked(it->second.fields)==evidence::Edition{}) return false;
                    it->second.retained=true;
                }
            }
            if (Curriculum(feed)) {
                const auto& items=doc.at("materials");
                const auto& routes=doc.at("courses");
                if (!items.is_array() || !routes.is_object() || items.size()>1200 || routes.size()>120) return false;
                items.get_to(ed->training.items);
                routes.get_to(ed->training.routes);
                if (!notes::ValidCourse(*ed) || items!=Json(ed->training.items) || routes!=Json(ed->training.routes))
                    return false;
            } else if (doc.contains("materials") || doc.contains("courses")) return false;
            if (VitalTool(feed)) {
                const auto& source=doc.at("assessment");
                auto parsed=notes::assessment::Decode(source);
                if (!parsed || ed->pages.size()!=1 || source.dump()!=parsed->snapshot ||
                    ed->notes.at(Text(feed.path))!=notes::assessment::Summary(*parsed)) return false;
                ed->assessment=std::move(parsed);
            } else if (doc.contains("assessment")) return false;
            if (PetTool(feed)>=0) {
                const auto& lab=doc.at("petlab");
                if (!notes::RebuildPetTool(feed,*ed,lab) || lab.dump()!=ed->laboratory->snapshot ||
                    ed->notes.at(Text(feed.path))!=notes::PetNote(feed,*ed->laboratory)) return false;
            } else if (doc.contains("petlab")) return false;
            if (int topic=Disclosure(feed);topic>=0) {
                const auto& input=doc.at("disclosure");
                if (!input.is_array() || input.size()>32 ||
                    !notes::RebuildDisclosure(topic,*ed,input.get<odds::Sheets>()) ||
                    input!=Json(ed->release->sheets)) return false;
            } else if (doc.contains("disclosure")) return false;
            if (!RestoreEdition(feed,*ed,doc)) return false;
            s.edition=std::move(ed);
        } else if (doc.contains("pages") || !s.failures) return false;
        status=std::move(s);
        return true;
    } catch (const Json::exception&) { return false; }
}

inline std::filesystem::path Location(std::filesystem::path base,const Feed& feed) {
    auto name=Text(feed.section.empty()?feed.path:feed.section);
    std::replace(name.begin(),name.end(),'?','-');
    std::replace(name.begin(),name.end(),'/','-');
    return base+=".sources-"+Text(feed.site)+"-"+name+".json";
}
inline constexpr std::uintmax_t CacheLimit(const Feed& feed) {
    return (feed.kind==Kind::Lexicon?10u:3u)*1024*1024;
}
inline void LoadFiles(const std::filesystem::path& base,Book& book,std::int64_t now) {
    if (base.empty()) return;
    for (std::size_t i=0;i<book.parts.size();++i) {
        const auto file=Location(base,feeds[i]);
        std::error_code ec;
        if (std::filesystem::file_size(file,ec)>CacheLimit(feeds[i]) || ec) continue;
        std::ifstream in(file,std::ios::binary);
        if (in) Restore(feeds[i],book.parts[i],Json::parse(in,nullptr,false),now);
    }
}
inline bool Write(const std::filesystem::path& base,const Feed& feed,const Status& status) {
    if (base.empty()) return true;
    const auto path=Location(base,feed);
    auto tmp=path;
    tmp+=".new";
    std::ofstream out(tmp,std::ios::binary|std::ios::trunc);
    out<<Save(feed,status);
    out.close();
    if (!out || out.fail()) return false;
    std::error_code ec;
    if (std::filesystem::file_size(tmp,ec)>CacheLimit(feed) || ec) return false;
    std::filesystem::rename(tmp,path,ec);
    return !ec;
}

} // namespace kibo::web::sources
