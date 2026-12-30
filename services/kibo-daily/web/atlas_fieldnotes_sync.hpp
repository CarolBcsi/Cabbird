#pragma once
#include "atlas_fieldnotes_read.hpp"
#include "atlas_sources_sync.hpp"
#include <stop_token>
#include <iostream>

namespace kibo::web::sources::facts {
using Stamp=std::int64_t;
inline constexpr std::uintmax_t MaxBytes=16*1024*1024;
inline constexpr std::size_t MaxPages=2400;
inline constexpr Stamp Hold=6*3600;

// Spread a checked-in edition over many batches. Request volume is bounded
// independently of visitor count and server restarts.
inline Stamp Jitter(View path) {
    unsigned n=0;
    for (unsigned char c:path) n=(n*31u)+c;
    return n%86400;
}
// Caches can be newer than the packaged data yet use a retired layout.
inline bool Importable(View host, View path, const Guide& g) {
    if (host=="ale") return read::PracticeShape(path,g);
    if (host=="meta") return read::BlueprintShape(path,g);
    if (host=="hub" && path.ends_with("/guides/tushan-xiaoyu-build/"))
        return g.sheets.size()==1 && g.sheets[0].columns.size()==3 &&
            g.sheets[0].columns[1]=="2 · Team" && g.sheets[0].columns[2]=="3 · Team";
    return true;
}
inline bool Decode(Bundle& book,const Json& line,Stamp now) {
    if (!line.is_array() || line.size()!=9 || book.cards.size()>=MaxPages) return false;
    try {
        Entry key{line.at(0).get<Text>(),line.at(1).get<Text>()};
        if (!read::Candidate(key.first,key.second)) return false;
        auto& tables=line.at(3);
        if (!tables.is_array() || tables.size()>180) return false;
        auto card=std::make_shared<Revision>();
        auto& g=card->guide;
        g.title=line.at(2).get<Text>();
        for (auto& t:tables) {
            if (!t.is_array() || t.size()!=3 || !t.at(1).is_array() || !t.at(2).is_array() ||
                t.at(1).size()>12 || t.at(2).size()>600) return false;
            g.sheets.push_back({t.at(0).get<Text>(),t.at(1).get<std::vector<Text>>(),
                t.at(2).get<std::vector<std::vector<Text>>>()});
        }
        if (!line.at(4).is_number_integer() || !line.at(5).is_number_integer() || !line.at(8).is_number_integer()) return false;
        card->checked=line.at(4).get<Stamp>();
        card->day=line.at(5).get<int>();
        card->tag=line.at(6).get<Text>();
        card->modified=line.at(7).get<Text>();
        card->due=line.at(8).get<Stamp>();
        if (!Header(card->tag) || !Header(card->modified) || card->checked<0 ||
            card->checked>now+600 || card->due<0 || card->due>now+9*86400 || card->day<0 ||
            card->day>99991231 || (g.title.empty()?(!g.sheets.empty() || !card->due || card->checked):(!card->checked || !Validate(g)))) return false;
        if (!g.title.empty() && !Importable(key.first,key.second,g)) return false;
        if (!g.title.empty() && read::LevelPage(key.first,key.second) && !read::LevelShape(g)) return false;
        if (!g.title.empty() && key.first=="azupuro" && key.second=="eggs/route/" && !read::EggShape(g)) return false;
        if (!g.title.empty() && client::Known(key.first,key.second) && !client::Shape(client::Server(key.first),g)) return false;
        if (!g.title.empty() && key.first=="nod" && !read::FieldShape(key.second,g)) return false;
        if (!g.title.empty()) {
            if (auto* src=ratings::Find(key.first,key.second)) {
                if (!ratings::Valid(*src,g)) return false;
            } else if (key.first=="ale" && key.second==farmplan::path) {
                farmplan::Profile check;
                if (!farmplan::Decode(g,check)) return false;
            } else if (key.first=="ale" && key.second!=read::healPath && key.second!=read::tidePath && !read::SpiritShape(g)) return false;
        }
        if (!card->due) card->due=card->checked+86400+Jitter(key.second);
        auto it=book.cards.find(key);
        if (it!=book.cards.end() && it->second->checked>card->checked) return false;
        book.cards.insert_or_assign(std::move(key),std::move(card));
        return true;
    } catch (const Json::exception&) {return false;}
}
inline std::filesystem::path Location(std::filesystem::path base) {base+=".guide-tables";return base;}
inline void LoadFile(Bundle& book,const std::filesystem::path& file,Stamp now,bool cache) {
    std::error_code ec;
    if (std::filesystem::file_size(file,ec)>MaxBytes || ec) return;
    std::ifstream in(file,std::ios::binary);
    Text text;
    while (std::getline(in,text)) {
        if (text.size()>384*1024 || text.empty()) continue;
        auto row=Json::parse(text,nullptr,false);
        if (cache && row.is_array() && row.size()==2 && row[0].is_string() && row[1].is_number_integer()) {
            auto host=row[0].get<Text>();
            auto until=row[1].get<Stamp>();
            if (Find(host) && until>now && until<=now+86400) book.pause[host]=until;
        } else Decode(book,row,now);
    }
}
inline void Restore(Book& sources,const std::filesystem::path& base,Stamp now) {
    auto book=std::make_shared<Bundle>();
    LoadFile(*book,"web/guide-values.jsonl",now,false);
    if (!base.empty()) LoadFile(*book,Location(base),now,true);
    sources.guides=std::move(book);
}
inline bool Store(const Bundle& book,const std::filesystem::path& base) {
    if (base.empty()) return true;
    auto file=Location(base),tmp=file;
    tmp+=".new";
    std::ofstream out(tmp,std::ios::binary|std::ios::trunc);
    for (auto& [key,t]:book.pause) out<<Json::array({key,t})<<'\n';
    for (auto& [key,ptr]:book.cards) out<<read::Encode(key.first,key.second,*ptr)<<'\n';
    out.close();
    std::error_code ec;
    if (!out || std::filesystem::file_size(tmp,ec)>MaxBytes || ec) return false;
    std::filesystem::rename(tmp,file,ec);
    return !ec;
}
inline Stamp Blocked(const Book& book,View key) {
    if (!book.guides) return 0;
    auto it=book.guides->pause.find(key);
    return it==book.guides->pause.end()?0:it->second;
}
struct Job {
    const Site* site;
    const Page* page;
    Stamp priority;
};
inline std::vector<Job> Pending(const Book& book,Stamp now) {
    std::vector<Job> jobs;
    if (!book.guides) return jobs;
    std::map<View,Stamp> hold;
    for (std::size_t i=0;i<book.parts.size();++i)
        hold[feeds[i].site]=std::max(hold[feeds[i].site],book.parts[i].retryAfter);
    std::set<Entry> seen;
    for (std::size_t i=0;i<book.parts.size();++i) {
        auto& feed=feeds[i];
        if (feed.kind!=Kind::Map || !book.parts[i].edition || hold[feed.site]>now || Blocked(book,feed.site)>now ||
            !One(feed.site,{"ennead","dex","hub","tools","apdb","gamerch","kibosoku","badagyeol","apcodes","azupuro","azuwiki","ale","nod","meta","yuan"})) continue;
        for (auto& page:book.parts[i].edition->pages) {
            if (!read::Candidate(feed.site,page.path)) continue;
            Entry key{Text(feed.site),page.path};
            if (!seen.insert(key).second) continue;
            Stamp priority=0;
            auto it=book.guides->cards.find(key);
            if (it!=book.guides->cards.end()) {
                auto& v=*it->second;
                // Follow newer sitemap dates. Never retry a failed download
                // on every pass just because the publisher date advanced.
                if (v.day && page.day>v.day && v.checked && v.checked+7200<=now &&
                    (v.due==v.checked+2*86400+Jitter(page.path) || v.due==v.checked+86400+Jitter(page.path))) priority=v.checked-7*86400;
                else if (v.due>now) continue;
                else priority=v.due;
            } else if (book.guides->cards.size()>=MaxPages) continue;
            jobs.push_back({Find(feed.site),&page,priority});
        }
    }
    std::stable_sort(jobs.begin(),jobs.end(),[](auto& a,auto& b){return a.priority<b.priority;});
    return jobs;
}
inline bool Apply(Bundle& book,const Job& job,const Response& r,Stamp now) {
    auto site=job.site->key;
    auto& path=job.page->path;
    if (!read::Candidate(site,path)) return false;
    Entry key{Text(site),path};
    auto pos=book.cards.find(key);
    const Revision* old=pos==book.cards.end()?nullptr:pos->second.get();
    if (!old && book.cards.size()>=MaxPages) return false;
    auto v=std::make_shared<Revision>();
    bool changed=false;
    auto fail=[&] {
        if (old) *v=*old;
        if (r.code==403 || r.code==429 || r.code==401 || r.code==503 ||
            (r.code==200 && r.body.find("<title>Just a moment")!=Text::npos))
            book.pause[key.first]=now+Hold;
        else if (r.code==0 || r.code>=500) book.pause[key.first]=now+1800;
        v->due=now+(old && old->checked?Hold:6*86400)+Jitter(path)/6;
        if (!old) v->day=job.page->day;
        book.cards.insert_or_assign(key,std::move(v));
        return false;
    };
    if (r.code==304 && old && old->checked && (!old->tag.empty() || !old->modified.empty())) {
        *v=*old;
    } else if (r.code==200) {
        auto g=read::Parse(site,path,r.body);
        if (g.sheets.empty() || !Importable(site,path,g) || (old && old->checked && (g.Rows()*2<old->guide.Rows() ||
            g.sheets.size()*2<old->guide.sheets.size()))) return fail();
        if ((site=="nod" || ratings::Find(site,path)) && old && old->checked && g.Rows()<old->guide.Rows()) return fail();
        if ((site=="ale" || site=="nod" || read::LevelPage(site,path)) && old && old->checked) {
            if (g.title!=old->guide.title) return fail();
            for (auto& previous:old->guide.sheets)
                if (std::none_of(g.sheets.begin(),g.sheets.end(),[&](auto& s){return s.name==previous.name;})) return fail();
        }
        changed=!old || old->guide!=g;
        v->guide=std::move(g);
        if (Header(r.etag)) v->tag=r.etag;
        if (Header(r.modified)) v->modified=r.modified;
    } else return fail();
    v->day=job.page->day;
    v->checked=now;
    v->due=now+2*86400+Jitter(path);
    book.cards.insert_or_assign(key,std::move(v));
    return changed;
}
struct Poll {
    Stamp due{};
    template<class Fetch>
    bool Refresh(Book& book,const std::filesystem::path& base,Stamp now,std::stop_token stop,Fetch&& fetch) {
        if (!book.guides || due>now || stop.stop_requested()) return false;
        due=now+900;
        auto tasks=Pending(book,now);
        if (tasks.empty()) return false;
        auto next=std::make_shared<Bundle>(*book.guides);
        bool changed=false;
        int attempts=0;
        for (auto& job:tasks) {
            auto k=job.site->key;
            if (stop.stop_requested()) break;
            if (auto it=next->pause.find(k);it!=next->pause.end() && it->second>now) continue;
            const auto& path=job.page->path;
            auto it=next->cards.find({Text(k),path});
            auto* prior=it!=next->cards.end()?it->second.get():nullptr;
            auto r=fetch(k,Text(job.site->origin)+path,prior?prior->tag:Text{},prior?prior->modified:Text{});
            if (stop.stop_requested() || r.code==-1) break;
            changed|=Apply(*next,job,r,now);
            if (++attempts>=8) break;
        }
        if (attempts) {
            if (!Store(*next,base)) std::cerr<<"Article tables: cache write failed.\n";
            book.guides=std::move(next);
        }
        if (tasks.size()>static_cast<std::size_t>(attempts)) due=now+300;
        return changed;
    }
};
} // namespace kibo::web::sources::facts
