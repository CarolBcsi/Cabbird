#pragma once

#include <map>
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

// An independent, optional label index. It has no authority over the protocol,
// species classification, loot tables, statistics or the client's Profile.
struct Directory {
    std::map<int, Entry> rows;
    bool japaneseIndex{};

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

} // namespace kibo::web
