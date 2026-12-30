#pragma once
#include "atlas_sources_sync.hpp"
#include <zlib.h>

namespace kibo::web::sources::shelf {
constexpr View origin="https://promilia.wiki/";
constexpr std::size_t expandedLimit=3u*1024*1024;
// Some CDNs send a .gz file as octet-stream; others set Content-Encoding
// and curl already decoded it. Limit both paths and require the gzip footer.
inline bool Expand(Text& body,std::size_t sizeLimit=expandedLimit) {
    if (body.empty() || body.size()>sizeLimit || sizeLimit>8u*1024*1024) return false;
    if (!body.starts_with("\x1f\x8b")) return body.front()=='{';
    z_stream input{};
    input.next_in=reinterpret_cast<Bytef*>(body.data());
    input.avail_in=static_cast<uInt>(body.size());
    Text output(sizeLimit+1,'\0');
    input.next_out=reinterpret_cast<Bytef*>(output.data());
    input.avail_out=static_cast<uInt>(output.size());
    if (inflateInit2(&input,16+MAX_WBITS)!=Z_OK) return false;
    const auto code=inflate(&input,Z_FINISH);
    const bool ok=code==Z_STREAM_END && !input.avail_in && input.total_out>0 && input.total_out<=sizeLimit;
    inflateEnd(&input);
    if (!ok) return false;
    output.resize(input.total_out);
    body=std::move(output);
    return true;
}
inline bool Hex(View v,std::size_t count) {
    return v.size()==count && v.find_first_not_of("0123456789abcdef")==v.npos;
}
inline std::vector<Text> PublicAssets(View page) {
    // Accept only the publisher's public, same-origin numeric bundle names.
    // No URL from the page is resolved, and no JavaScript is evaluated.
    constexpr View prefix=R"(<script src="/_next/static/chunks/)";
    std::vector<Text> list;
    while (list.size()<32) {
        auto pos=page.find(prefix);
        if (pos==page.npos) break;
        page.remove_prefix(pos+prefix.size());
        auto end=page.find('"');
        if (end>36) continue;
        auto id=page.substr(0,end);
        auto dash=id.find('-');
        if (dash>7 || !Number(id.substr(0,dash)) || !id.ends_with(".js") || id.size()!=dash+20 ||
            !Hex(id.substr(dash+1,16),16)) continue;
        if (std::find(list.begin(),list.end(),id)==list.end()) list.emplace_back(id);
    }
    return list;
}
inline std::vector<Text> Bundles(View page) {
    auto list=PublicAssets(page);
    // Try the shared manifest, then its neighbouring shared chunks if a
    // build renumbered it. Never walk the whole script tree on a miss.
    std::vector<Text> ordered;
    auto add=[&](const Text& name) {
        if (ordered.size()<3 && std::find(ordered.begin(),ordered.end(),name)==ordered.end())
            ordered.push_back(name);
    };
    for (auto& name:list) if (name.starts_with("6677-")) add(name);
    for (std::size_t i=1;i<list.size();++i) if (list[i].starts_with("6973-")) add(list[i-1]);
    for (std::size_t i:{4u,3u,5u}) if (list.size()>i) add(list[i]);
    return ordered;
}
using Index=std::map<View,Text,std::less<>>;
inline Index Assets(View data) {
    Index keys;
    for (auto& feed:feeds) if (feed.kind==Kind::Shelf) {
        const Text mark="\"/content/v2/catalogs/"+Text(feed.path)+".json.gz\":\"";
        auto pos=data.find(mark);
        if (pos==data.npos) continue;
        auto rest=data.substr(pos+mark.size());
        auto hash=rest.substr(0,rest.find('"'));
        if (hash.size()>=rest.size() || !Hex(hash,24) || rest.find(mark)!=View::npos) return {};
        keys.emplace(feed.path,hash);
    }
    return keys;
}
inline bool Blocked(const Response& r) {
    return r.code==403 || r.code==401 || r.code==429 ||
        r.body.find("<title>Just a moment")!=View::npos || r.body.find("<title>One moment, please")!=View::npos;
}
// Versioned guide facts shipped with the service for a cold volume or
// publisher outage. They never supply HTTP validators or a successful check.
inline bool Reference(Book& book,const std::filesystem::path& path) {
    std::error_code ec;
    auto bytes=std::filesystem::file_size(path,ec);
    if (ec || !bytes || bytes>3u*1024*1024) return false;
    std::ifstream input(path,std::ios::binary);
    Text line;
    if (!std::getline(input,line)) return false;
    try {
        const auto head=Json::parse(line);
        if (head.at("publisher")!="promilia.wiki" || head.at("verified")!=20261230 ||
            head.at("region")!="cn" || head.at("channel")!="public") return false;
        evidence::Edition game{"cn",head.at("client").get<Text>(),head.at("resource").get<int>(),evidence::Channel::Public};
        if (!evidence::Valid(game) || !game.resource || game.client.empty()) return false;
        auto version=head.at("package").get<int>();
        if (version<=0 || version>game.resource) return false;
        std::map<View,std::size_t> sections;
        std::map<std::size_t,std::shared_ptr<Edition>> editions;
        for (std::size_t i=0;i<std::size(feeds);++i) if (feeds[i].kind==Kind::Shelf) {
            sections.emplace(feeds[i].path,i);
            auto& target=editions[i];
            target=std::make_shared<Edition>();
            target->game=game;
            target->package=version;
        }
        while (std::getline(input,line)) {
            if (line.size()>32768) return false;
            auto item=Json::parse(line);
            if (!item.is_array() || item.size()!=4) return false;
            auto slug=item[0].get<Text>();
            auto found=sections.find(View(slug).substr(0,slug.find('/')));
            if (found==sections.end()) return false;
            auto i=found->second;
            Note note;
            item[1].get_to(note.title);
            item[2].get_to(note.fields);
            auto media=item[3].get<Text>();
            if (!media.empty()) note.image=Text(origin)+media;
            if (note.fields.empty() || !notes::Add(feeds[i],*editions.at(i),"/"+slug,std::move(note))) return false;
        }
        if (!input.eof()) return false;
        for (auto& [i,ed]:editions)
            if (ed->pages.size()<feeds[i].minimum || ed->pages.size()!=head.at("counts").at(feeds[i].path)) return false;
        for (auto& [i,ed]:editions) {
            auto& state=book.parts[i];
            if (state.edition && !evidence::Earlier(state.edition->game,game)) continue;
            // An older on-volume publication may supply its original timeout
            // but cannot hide a newer verified reference or answer 304.
            state.edition.reset();
            state.etag.clear();
            state.modified.clear();
            state.checked=0;
            state.reference=std::move(ed);
        }
        return true;
    } catch (const Json::exception&) {return false;}
}
struct Registry {
    Index index;
    evidence::Edition game;
    int package{};
    std::int64_t next{};
    template<class Get> Response Discover(std::int64_t now,Get& get) {
        index.clear();
        next=now+900;
        auto page=get(Text(origin)+"items",512u*1024);
        if (page.code!=200 || Blocked(page)) return page;
        int base{};
        auto edition=ArchiveEdition(page.body,&base);
        if (!edition || !base || base>edition->resource || base<package || edition->channel!=evidence::Channel::Public ||
            !evidence::Retain(game,*edition)) return {422,{},{},{}};
        for (const auto& bundle:Bundles(page.body)) {
            auto data=get(Text(origin)+"_next/static/chunks/"+bundle,1536u*1024);
            if (Blocked(data) || !data.code || data.code>=500) return data;
            if (data.code!=200) continue;
            auto keys=Assets(data.body);
            if (!keys.contains("items") || keys.size()<2) continue;
            game=std::move(*edition);
            package=base;
            index=std::move(keys);
            next=now+10800;
            return {200,{},{},{}};
        }
        return {422,{},{},{}};
    }
    template<class Get> Response Fetch(const Feed& feed,const Status& prev,std::int64_t now,Get&& get) {
        if (feed.site!="archive" || feed.kind!=Kind::Shelf) return {};
        if (now>=next) {
            auto check=Discover(now,get);
            if (check.code!=200 || Blocked(check)) return check;
        }
        auto found=index.find(feed.path);
        if (found==index.end() || (prev.reference && !evidence::Retain(prev.reference->game,game)) ||
            (prev.edition && !evidence::Retain(prev.edition->game,game)))
            return {422,{},{},{}};
        auto& hash=found->second;
        if (prev.edition && prev.edition->game==game && prev.edition->package==package && prev.etag==hash)
            return {304,{},{},{}};
        auto data=get(Text(origin)+"assets/json/"+hash+".json.gz",expandedLimit);
        if (Blocked(data) || data.code!=200) return data.code==304?Response{}:data;
        if (!Expand(data.body)) return {422,{},{},{}};
        data.game=game;
        data.package=package;
        data.etag=hash;
        data.modified.clear();
        return data;
    }
};
} // namespace kibo::web::sources::shelf
