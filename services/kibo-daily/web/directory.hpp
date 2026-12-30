#pragma once

#include "catalog.hpp"
#include "atlas_heroes.hpp"
#include "atlas_honors.hpp"
#include "atlas_world.hpp"
#include "atlas_explore.hpp"
#include "atlas_tactics.hpp"
#include "atlas_battle.hpp"
#include "atlas_encounter.hpp"
#include "atlas_fieldbook.hpp"
#include "atlas_journey.hpp"
#include "atlas_shopping.hpp"
#include "atlas_workshop.hpp"
#include "codes.hpp"
#include "atlas_sources.hpp"
#include "atlas_panel.hpp"
#include "atlas_handbook.hpp"
#include "atlas_life.hpp"

#include <algorithm>
#include <array>
#include <cstdint>
#include <map>
#include <memory>
#include <vector>
#include <string>
#include <string_view>

namespace kibo::web {

struct Entry {
    std::string zh;
    std::string ja;
    bool portrait{};
    std::string thumb{};
    bool wiki{};
};

struct PoolLabel {
    int type{};
    std::string name;
};

enum class NewsKind { News, Notice, Event, Version, Report };

struct NewsItem {
    NewsKind kind{NewsKind::News};
    std::string id, title, cover;
    std::int64_t published{}, expires{};
    std::shared_ptr<const std::string> preview{};
    bool video{};
    std::string stream{};
    std::vector<std::string> schedule{},quantities{},terms{};
};

struct Film {
    std::string id, title, day;
};

inline constexpr std::array<std::string_view,3> channels{
    "UC8Y1ecushe-u55Ggte9NS-w", "UClvx9tI9765ChDFcpB4eIYA", "UC-oeDuoqDPpQ_OmgVP2Rh2Q"
};

inline bool ValidFilm(const Film& film) {
    auto& date=film.day;
    return film.id.size()==11 && film.id.find_first_not_of(
        "abcdefghijklmnopqrstuvwxyzABCDEFGHIJKLMNOPQRSTUVWXYZ_-0123456789")==film.id.npos &&
        !film.title.empty() && film.title.size()<=400 &&
        film.title.find_first_of("\r\n")==film.title.npos && date.size()==10 &&
        date[4]=='-' && date[7]=='-' && date.find_first_not_of("0123456789-")==date.npos;
}

enum class Subject { Kibo, Egg, Hero, Anima };

struct LabelPair { std::string zh, ja; };

// An independent, optional label index. It has no authority over the protocol,
// species classification, loot tables, statistics or the client's Profile.
struct Directory {
    std::map<int, Entry> rows;
    bool japaneseIndex{};
    std::map<int,PoolLabel> jpPools, cnPools;
    std::map<std::pair<Subject,int>,LabelPair> names;
    std::map<int,std::string> animaIcons; // numeric art keys only, never remote URLs
    std::vector<NewsItem> jpNews, cnNews;
    std::array<std::vector<Film>, channels.size()> films;
    atlas::Pets pets;
    heroes::Book heroes;
    codes::Book codes;
    sources::Book sources;
    vitals::Collection panels;
    handbook::Editions handbooks;
    life::Editions lifeGuide;
    std::shared_ptr<const handbook::Gallery> gallery;
    std::shared_ptr<const sources::Matches> matches;
    encounter::Edition encounters;
    library::Book library;
    growth::Book growth;
    world::Book world;
    explore::Book maps;
    honors::Book honors;
    tactics::Book tactics;
    battle::Book battles;
    fieldbook::Book fieldbooks;
    journey::Book journey;
    std::shared_ptr<const exchange::Market> market;
    shopping::Snapshot shops;
    workshop::Stock workshop;
    // Only a fully installed regional set advances its version.
    struct Revision {
        std::int64_t version{}, downloaded{};
        bool operator==(const Revision&) const = default;
    };
    std::array<Revision,2> revisions{};

    std::string_view Title(Subject kind, int id, bool japanese) const {
        const auto it=names.find({kind,id});
        if (it==names.end()) return {};
        return japanese ? it->second.ja : it->second.zh;
    }

    std::string_view PoolName(std::string_view region, int type, int id) const {
        if (region!="jp" && region!="cn") return {};
        const auto& labels=region=="jp" ? jpPools : cnPools;
        const auto it=labels.find(id);
        return it!=labels.end() && it->second.type==type ? std::string_view(it->second.name) : std::string_view{};
    }

    const Entry* Lookup(int id) const {
        const auto found = rows.find(id);
        return found == rows.end() ? nullptr : &found->second;
    }
};

inline constexpr std::string_view thumbHost = "https://patchwiki.biligame.com";
inline constexpr std::string_view guideHost = "https://promilia.ennead.cc";
inline constexpr std::string_view artworkHost = "https://azurpromiliawiki.net";

inline bool ValidThumb(std::string_view s) {
    const auto hex = "0123456789abcdef";
    return s.size() >= 35 && s.size() <= 37 && s[1] == '/' && s[4] == '/' &&
           s[0] == s[2] && s.substr(2, 2).find_first_not_of(hex) == s.npos &&
           s.substr(5).find_first_not_of("abcdefghijklmnopqrstuvwxyz0123456789") == s.npos;
}

inline std::string ThumbPath(int id, std::string_view key) {
    return std::string(thumbHost) + "/images/ap/thumb/" + std::string(key) +
           ".png/100px-Tex_icon_pet_" + std::to_string(id) + ".png";
}

inline std::string PetPath(int id) {
    return "/images/ui/icon/pet/tex_icon_pet_" + std::to_string(id) + ".webp";
}

inline const catalog::Name* FindName(int id) {
    const auto pos = std::lower_bound(catalog::names.begin(), catalog::names.end(), id,
        [](const catalog::Name& row, int value) { return row.id < value; });
    return pos == catalog::names.end() || pos->id != id ? nullptr : &*pos;
}

inline std::vector<std::string> PortraitSources(const Directory& dir, int id) {
    std::vector<std::string> sources;
    if (id==8000100 || id==8000101)
        return {"https://project-alelab.com/assets/azur-promilia/guides/farm-kibo-locations/"+
            std::to_string(id-8000000)+".webp"};
    // Use the same fixed-host web catalog and bounded thumbnail cache for
    // the printable sheet. A numeric ID must resolve to real public artwork.
    if (id>=100000 && id<200000) {
        auto path=heroes::detail::Image(dir.heroes,id,false);
        if (path.starts_with("https://promilia.ennead.cc/images/ui/icon/heros/")) sources.push_back(path);
        if (id==101006) sources.emplace_back("https://azurpromiliawiki.net/img/avatar/101006.webp");
        return sources;
    }
    const auto* row = FindName(id);
    const auto* live = dir.Lookup(id);
    if (live && !live->thumb.empty()) sources.push_back(ThumbPath(id, live->thumb));
    else if (row && !row->thumb.empty()) sources.push_back(ThumbPath(id, row->thumb));
    if (live && live->wiki)
        sources.push_back(std::string(artworkHost) + "/img/kibo/" + std::to_string(id) + ".webp");
    if (dir.japaneseIndex ? live && live->portrait : row && row->guideIcon)
        sources.push_back(std::string(guideHost) + PetPath(id));
    return sources;
}

} // namespace kibo::web
