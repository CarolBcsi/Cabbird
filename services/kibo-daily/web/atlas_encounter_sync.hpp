#pragma once
#include "atlas_encounter_read.hpp"

namespace kibo::web::encounter::feed {
struct Resource {
    Part asset;
    Text tag,date;
};
using Batch=std::map<Text,Resource,std::less<>>;
inline bool Header(View h) {
    return h.size()<=192 && std::all_of(h.begin(),h.end(),[](unsigned char c) {return c>=32 && c<=126;});
}
inline bool Retains(const Source& old,const Source& next) {
    if (evidence::Parse(Label(next.doc.at("meta"),"game"))<evidence::Parse(Label(old.doc.at("meta"),"game"))) return false;
    for (auto& [key,index]:old.ordered)
        for (auto& [id,_]:index)
            if (!next.Find(key,id)) return false;
    return true;
}
inline bool Enough(const Source& old,const Source& next) {
    for (auto& skill:old.doc.at("skills")) {
        auto& entries=next.doc.at("skills");
        auto it=std::find_if(entries.begin(),entries.end(),[&](auto& n){return Int(n,"id")==Int(skill,"id");});
        if (it==entries.end() || it->at("parts").size()<skill.at("parts").size()) return false;
    }
    for (auto& [key,group]:old.doc.at("hits").items())
        if (group.size()>Group(next.doc.at("hits"),key).size()) return false;
    return true;
}
inline Edition Assemble(const Batch& parts,Stamp at) {
    auto book=std::make_shared<Book>();
    book->base=parts.at("@base").asset;
    book->clock=parts.at("@time").asset;
    Check(Linked(*book->base,*book->clock));
    for (auto& row:book->base->doc.at("roster")) {
        auto it=parts.find(Label(row,"slug"));
        if (it==parts.end()) continue;
        Check(Belongs(row,*it->second.asset));
        Check(book->heroes.emplace(Int(row,"id"),it->second.asset).second);
    }
    Check(parts.size()==book->heroes.size()+2 && !book->heroes.empty());
    book->checked=at;
    return book;
}
constexpr std::size_t cacheLimit=10*1024*1024;
inline std::filesystem::path Location(std::filesystem::path file) {file+=".encounters.json";return file;}
inline Json Save(const Batch& files,Stamp checked,Stamp blocked) {
    Json doc={{"schema",1},{"checked",checked},{"blocked",blocked}};
    for (auto& [key,part]:files) {
        Json& value=doc["parts"][key];
        value["tag"]=part.tag;value["date"]=part.date;value["asset"]=part.asset->doc;
    }
    return doc;
}
inline bool Write(const std::filesystem::path& base,const Batch& files,Stamp checked,Stamp blocked) {
    if (base.empty()) return false;
    auto dest=Location(base),temp=dest;temp+=".new";
    auto data=Save(files,checked,blocked).dump();
    if (data.size()>cacheLimit) return false;
    std::ofstream file(temp,std::ios::binary|std::ios::trunc);file<<data;file.close();
    if (file.fail()) return false;
    std::error_code ec;
    std::filesystem::rename(temp,dest,ec);
    return !ec;
}
inline std::size_t Limit(View slug) {return slug=="@base"?4*1024*1024:slug=="@time"?1536*1024:256*1024;}
struct Refresh {
    Batch live,draft;
    std::vector<Text> order;
    Edition ready;
    Stamp blocked{},checked{},due{};
    unsigned failures{};
    bool unsaved{};
    bool Restore(const Json& doc,Stamp now) try {
        Check(doc.at("schema")==1);
        Stamp when=doc.at("checked").get<Stamp>(),pause=doc.at("blocked").get<Stamp>();
        Check(when>=0 && when<=now+300 && pause>=0 && pause<=now+86400);
        Batch candidate;
        if (doc.contains("parts")) {
            Sheet(doc.at("parts"),3,202);
            for (auto& [key,row]:doc.at("parts").items()) {
                auto& input=row.at("asset");
                Check(!Path(key).empty() && input.dump().size()<=Limit(key));
                Resource r{Decode(key,input),row.at("tag").get<Text>(),row.at("date").get<Text>()};
                Check(input==r.asset->doc && Header(r.tag) && Header(r.date));
                candidate.emplace(key,std::move(r));
            }
        }
        auto view=candidate.empty()?Edition{}:Assemble(candidate,when);
        if (!view && (when || !pause)) return false;
        ready=std::move(view);live=std::move(candidate);blocked=pause;checked=when;
        due=std::max(pause,ready && ready->complete()?when+28800:Stamp{});
        order.clear();draft.clear();failures=0;unsaved=false;
        return true;
    } catch (...) {return false;}
    bool Load(const std::filesystem::path& base,Stamp now) try {
        if (base.empty()) return false;
        auto file=Location(base);
        std::error_code ec;
        if (std::filesystem::file_size(file,ec)>cacheLimit || ec) return false;
        std::ifstream input(file,std::ios::binary);
        if (!input) return false;
        Text raw((std::istreambuf_iterator<char>(input)),{});
        return Restore(Parse(raw),now);
    } catch (...) {return false;}
    void Delay(Stamp now,bool restricted=false) {
        order.clear();draft.clear();
        failures=std::min(5u,failures+1);
        if (restricted) {blocked=now+86400;unsaved=true;}
        due=std::max(blocked,now+Stamp(300<<failures));
    }
    // One verified same-publisher request per step. A new edition becomes
    // visible only after every previously readable member is present and
    // the roster agrees with the timing file and each character's sheet.
    template<class Fetch>
    void Step(Stamp now,Fetch fetch) try {
        if (now<due || now<blocked) return;
        if (order.empty()) {
            order={"@base","@time"};draft.clear();
        }
        auto key=order.at(draft.size());
        auto it=live.find(key);
        Resource old=it==live.end()?Resource{}:it->second;
        auto address=Path(key);
        Check(!address.empty());
        auto res=fetch(address,Limit(key),old.tag,old.date);
        bool restricted=res.code==429 || res.code==403 || res.body.find("<title>Just a moment")!=Text::npos ||
            res.body.find("<title>One moment, please")!=Text::npos;
        if (restricted) {Delay(now,true);return;}
        Resource part;
        if (res.code==304 && old.asset && (!old.tag.empty() || !old.date.empty())) part=old;
        else {
            Check(res.code==200 && !res.body.empty() && res.body.size()<=Limit(key));
            part.asset=Decode(key,Parse(res.body));
            if (Header(res.etag)) part.tag=res.etag;
            if (Header(res.modified)) part.date=res.modified;
            if (old.asset && key=="@base") Check(Retains(*old.asset,*part.asset));
            if (old.asset && key!="@base" && key!="@time") Check(Enough(*old.asset,*part.asset));
        }
        if (key=="@base") {
            auto& list=part.asset->doc.at("roster");
            for (auto& row:list) order.emplace_back(Label(row,"slug"));
            auto start=std::find(order.begin()+2,order.end(),"han-youyou");
            if (start!=order.end()) std::iter_swap(start,order.begin()+2);
        } else if (key=="@time") {
            Check(Linked(*draft.at("@base").asset,*part.asset));
        } else {
            auto id=Int(part.asset->doc,"id");
            auto* head=draft.at("@base").asset->Find("roster",id);
            Check(head && Belongs(*head,*part.asset));
        }
        Check(draft.emplace(key,std::move(part)).second);
        Continue(now);
    } catch (...) {
        // First publication of a new hero may lag behind the roster. Keep
        // the rest usable, and retry that missing page on a shorter cycle.
        if (draft.size()>=2 && draft.size()<order.size() && !live.contains(order[draft.size()])) {
            order.erase(order.begin()+std::ptrdiff_t(draft.size()));
            Continue(now);
        } else Delay(now);
    }
    void Continue(Stamp now) try {
        due=now+2;
        if (draft.size()==order.size()) {
            auto result=Assemble(draft,now);
            bool complete=result->complete();
            if (ready) for (auto& [id,_]:ready->heroes) Check(result->heroes.contains(id));
            live=std::move(draft);draft.clear();order.clear();
            ready=std::move(result);checked=now;
            due=now+(complete?28800:900);blocked=0;failures=0;unsaved=true;
        } else if (live.empty() && (!ready || ready->heroes.size()<draft.size()-2) && (draft.size()==3 || (draft.size()>3 && draft.size()%5==0))) {
            ready=Assemble(draft,now);
        }
    } catch (...) {Delay(now);}
};
} // namespace kibo::web::encounter::feed
