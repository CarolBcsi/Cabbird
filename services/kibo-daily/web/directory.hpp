#pragma once

#include "catalog.hpp"

#include <algorithm>
#include <map>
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

// An independent, optional label index. It has no authority over the protocol,
// species classification, loot tables, statistics or the client's Profile.
struct Directory {
    std::map<int, Entry> rows;
    bool japaneseIndex{};
    std::map<int,PoolLabel> jpPools, cnPools;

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
