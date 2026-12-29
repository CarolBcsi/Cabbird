#pragma once

#include "atlas_handbook.hpp"
#include "atlas_library.hpp"

#include <filesystem>
#include <fstream>

namespace kibo::web::handbook {
using library::View;
using library::Text;
using library::Json;
inline bool PicturePath(View path,View book,int id) {
    if (path.size()>160 || path.find("..")!=View::npos || path.find("//")!=View::npos ||
        path.find_first_not_of("abcdefghijklmnopqrstuvwxyzABCDEFGHIJKLMNOPQRSTUVWXYZ0123456789./-_")!=View::npos)
        return false;
    if (path.starts_with("api/media/v1/")) {
        path.remove_prefix(13);
        return path.size()==64 && path.find_first_not_of("0123456789abcdef")==View::npos;
    }
    if (book=="vehicle") {
        const auto name="/vehicle/tex_icon_vehicle_item_"+std::to_string(id);
        return (path.starts_with("media/obt-cn-") && path.ends_with(name+".webp")) ||
               path=="cn-35102511"+name+".png";
    }
    if (book=="tutorial") return path.starts_with("media/cbt3-guide/tex_guide_") && path.ends_with(".png") &&
        !path.ends_with("tex_guide_test.png");
    if (book=="enemy" && path.ends_with(".png")) {
        for (View prefix:{"media/cbt3-other/tex_icon_pet_","media/cbt3-replacements/tex_icon_pet_"}) {
            if (!path.starts_with(prefix)) continue;
            auto part=path.substr(prefix.size(),path.size()-prefix.size()-4);
            auto version=part.find("_y");
            auto number=[](View s){return !s.empty() && s.size()<=9 && s.find_first_not_of("0123456789")==View::npos;};
            return number(part.substr(0,version)) && (version==View::npos || number(part.substr(version+2)));
        }
    }
    return book=="enemy" && (path.starts_with("media/cbt3/Tex_icon_") || path.starts_with("media/obt-cn-")) &&
        (path.ends_with(".png") || path.ends_with(".webp"));
}
inline void Prime(Gallery& gallery) {
    struct Reference { View book; int id; View name,asset; };
    static constexpr Reference art[]{
#include "atlas_gallery_index.inc"
    };
    // A cache hit always wins. A failed lookup may be repaired by a newer
    // verified reference from the public catalogue, without delaying retries.
    for (auto& row:art) {
        if (!PicturePath(row.asset,row.book,row.id)) continue;
        auto& pic=gallery.images[{Text(row.book),row.id}];
        if (pic.path.empty() && (pic.name.empty() || pic.name==row.name)) {
            pic.name=row.name;
            pic.path=row.asset;
            if (!pic.next) pic.next=1;
        }
    }
}
inline Text SourcePath(View book,int id) {
    return "https://promilia.wiki/"+(book=="tutorial" ? Text("guide") : Text(book))+"/"+std::to_string(id);
}
inline Text Picture(View html,View book,int id,View name) {
    using library::detail::Between;
    auto end=html.find("</head>");
    if (name.empty() || end>65536 || html.find("</html>")==View::npos) return {};
    auto head=html.substr(0,end);
    if (Between(head,"<link rel=\"canonical\" href=\"","\"")!=SourcePath(book,id)) return {};
    auto title=Between(head,"<meta property=\"og:title\" content=\"","\"");
    if (!title.ends_with(" | "+Text(name))) return {};
    const auto path=Between(head,"<meta property=\"og:image\" content=\"https://promilia.wiki/","\"");
    return PicturePath(path,book,id) ? path : Text{};
}
inline constexpr std::int64_t week=7*86400;
struct Pick {
    Text book;
    int id{};
    Text name;
    std::int64_t due{};
};
inline Pick Oldest(const Gallery& gallery,const Volume& v) {
    Pick pick;
    auto visit=[&](View book,int id,const Text& name) {
        auto it=gallery.images.find({Text(book),id});
        const auto due=it==gallery.images.end() || it->second.name!=name ? 0 : it->second.next;
        if (!pick.id || due<pick.due) pick={Text(book),id,name,due};
        return due==0;
    };
    for (auto& [id,r]:v.vehicles) if (visit("vehicle",id,r.name)) return pick;
    for (auto& [id,r]:v.lessons) if (!r.placeholder && visit("tutorial",id,r.name)) return pick;
    for (auto& [id,r]:v.enemies) if (!r.species && visit("enemy",id,r.name)) return pick;
    return pick;
}
inline void Record(Gallery& gallery,const Pick& pick,long code,View body,std::int64_t now) {
    auto& image=gallery.images[{pick.book,pick.id}];
    if (image.name!=pick.name) image={pick.name,{},0};
    auto path=code==200 ? Picture(body,pick.book,pick.id,pick.name) : Text{};
    if (path.empty()) {
        image.next=now+(code==404 || code==200 ? week : 6*3600);
        if (code==403 || code==429 || code==401) gallery.resume=now+86400;
        else if (code<=0 || code>=500) gallery.resume=now+300;
        return;
    }
    image.path=std::move(path);
    image.next=now+week;
}
inline bool SaveGallery(const std::filesystem::path& base,const Gallery& gallery) {
    if (base.empty()) return true;
    auto path=base;
    path+=".pictures.json";
    auto tmp=path;
    tmp+=".new";
    Json rows=Json::array();
    for (const auto& [key,i]:gallery.images)
        rows.push_back({key.first,key.second,i.name,i.path,i.next});
    std::ofstream out(tmp,std::ios::binary|std::ios::trunc);
    out<<Json::array({1,gallery.resume,std::move(rows)});
    out.close();
    if (!out) return false;
    std::error_code ec;
    std::filesystem::rename(tmp,path,ec);
    return !ec;
}
inline void RestoreGallery(Gallery& dest,const Json& doc,std::int64_t now) {
    if (!doc.is_array() || doc.size()!=3 || doc[0]!=1 || !doc[1].is_number_integer() || !doc[2].is_array() ||
        doc[2].size()>8000 || doc[1]<0 || doc[1]>now+86400) return;
    Gallery next;
    doc[1].get_to(next.resume);
    for (const auto& row:doc[2]) {
        if (!row.is_array() || row.size()!=5 || !row[0].is_string() || !row[2].is_string() ||
            !row[3].is_string() || !row[4].is_number_integer() || row[4]<1 || row[4]>now+week) return;
        auto book=atlas::detail::String(row[0]);
        int id=atlas::detail::Number(row[1]);
        if ((book!="tutorial" && book!="vehicle" && book!="enemy") || id<1) return;
        Illustration pic{row[2].get<Text>(),row[3].get<Text>(),row[4].get<std::int64_t>()};
        if (pic.name.empty() || !library::detail::Plain(pic.name,192) ||
            (!pic.path.empty() && !PicturePath(pic.path,book,id)) ||
            !next.images.emplace(std::pair{Text(book),id},std::move(pic)).second) return;
    }
    dest=std::move(next);
}
inline void LoadGallery(const std::filesystem::path& base,Gallery& dest,std::int64_t now) {
    Prime(dest);
    if (base.empty()) return;
    auto path=base;
    path+=".pictures.json";
    std::error_code ec;
    if (std::filesystem::file_size(path,ec)>2*1024*1024 || ec) return;
    std::ifstream in(path,std::ios::binary);
    if (in) RestoreGallery(dest,Json::parse(in,nullptr,false),now);
    Prime(dest);
}
} // namespace kibo::web::handbook
