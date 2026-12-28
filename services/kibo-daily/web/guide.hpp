#pragma once

#include "directory.hpp"
#include <nlohmann/json.hpp>

#include <charconv>
#include <limits>
#include <memory>
#include <utility>

namespace kibo::web::guide {

using Value = nlohmann::json;

// Never import markup or links. Only public numeric IDs, labels and an exact
// match against the fixed icon path are allowed to cross into a rendered page.
inline bool Label(const std::string& s) {
    if (s.empty() || s.size() > 128 || s.find_first_of("<>\"&") != std::string::npos) return false;
    for (const unsigned char c : s)
        if (c < 32 || c == 127) return false;
    return true;
}

inline int Id(const Value& v) {
    if (!v.is_number_integer() || v <= 0 || v > std::numeric_limits<int>::max()) return 0;
    return v.get<int>();
}

// The repository publishes gachaName as a text key, not as a user-visible
// name. A timelimit is another table's numeric key, not a Unix timestamp.
inline bool UpdatePools(Directory& d, std::string_view region, std::string_view body) {
    if ((region!="jp" && region!="cn") || body.empty() || body.size()>1024*1024) return false;
    const auto doc=Value::parse(body,nullptr,false);
    if (!doc.is_object()) return false;
    std::map<int,PoolLabel> fresh;
    try {
        if (doc.at("name")!="gacha") return false;
        const auto& names=doc.at("texts").at(region=="jp" ? "ja-JP" : "zh-CN");
        const auto& rows=doc.at("rows");
        if (!names.is_object() || !rows.is_array() || rows.empty() || rows.size()>1024) return false;
        for (const auto& row:rows) {
            const int id=Id(row.at("gachaId")), type=Id(row.at("gachaType"));
            const auto key=row.at("gachaName").get<std::string>();
            if (!id || !type || type>32765 || key.empty() || key.size()>20 ||
                key.find_first_not_of("0123456789")!=std::string::npos) return false;
            auto name=names.at(key).get<std::string>();
            if (!Label(name) || !fresh.emplace(id,PoolLabel{type,std::move(name)}).second) return false;
        }
    } catch (const Value::exception&) { return false; }
    auto& target=region=="jp" ? d.jpPools : d.cnPools;
    for (auto& [id,row]:fresh) target.insert_or_assign(id,std::move(row));
    return true;
}

inline bool AnimaKey(std::string_view key) {
    auto sep=key.find('_');
    return sep>0 && sep<=8 && sep+1<key.size() && key.size()<=18 &&
        key.substr(0,sep).find_first_not_of("0123456789")==key.npos &&
        key.substr(sep+1).find_first_not_of("0123456789")==key.npos;
}

inline std::string AnimaIcon(const Value& entry) {
    auto icon=entry.find("icon");
    if (icon==entry.end() || !icon->is_string()) return {};
    std::string_view names=icon->get_ref<const std::string&>();
    constexpr std::string_view prefix="UI/Icon/SoulEssenceB/tex_icon_soulessenceb_";
    for (;;) {
        auto end=names.find(',');
        auto path=names.substr(0,end);
        if (path.starts_with(prefix) && path.ends_with(".png") && path.size()>prefix.size()+4) {
            auto key=path.substr(prefix.size(),path.size()-prefix.size()-4);
            if (AnimaKey(key)) return std::string(key);
        }
        if (end==names.npos) return {};
        names.remove_prefix(end+1);
    }
}

// Join each table's numeric ID to its own localized text key. A character
// and an Anima can use the same number. Only the Anima table supplies icon keys.
inline bool UpdateSubjects(Directory& d, Subject subject, std::string_view table,
                           bool japanese, std::string_view body) {
    if (body.empty()) return false;
    const auto doc=Value::parse(body,nullptr,false);
    std::map<int,std::string> rows,icons;
    try {
        if (!doc.is_object() || doc.at("name").get<std::string>()!=table) return false;
        const auto& entries=doc.at("rows");
        const auto& names=doc.at("texts").at(japanese ? "ja-JP" : "zh-CN");
        if (!entries.is_array() || !names.is_object() || entries.size()>8192) return false;
        for (const auto& entry : entries) {
            const auto id=Id(entry.at("id"));
            const auto key=entry.at("name").get<std::string>();
            if (!id || key.empty() || key.size()>20 ||
                key.find_first_not_of("0123456789")!=key.npos) continue;
            const auto text=names.find(key);
            if (text==names.end() || !text->is_string()) continue;
            auto title=text->get<std::string>();
            if (!Label(title) || title=="0") continue;
            if (!rows.emplace(id,std::move(title)).second) return false;
            if (subject==Subject::Anima) {
                auto key=AnimaIcon(entry);
                if (!key.empty()) icons.emplace(id,std::move(key));
            }
        }
    } catch (const Value::exception&) { return false; }
    if (rows.empty()) return false;
    for (const auto& [id,key] : icons)
        if (japanese || !d.animaIcons.contains(id)) d.animaIcons[id]=key;
    for (auto& [id,title] : rows) {
        auto& pair = d.names[{subject,id}];
        (japanese ? pair.ja : pair.zh)=std::move(title);
    }
    return true;
}

inline bool UpdateJapanese(Directory& d, std::string_view html) {
    const auto begin = html.find("{&quot;kibo&quot;:[1,");
    if (begin == html.npos) return false;
    const auto end = html.find('"', begin);
    if (end == html.npos) return false;
    const auto encoded = html.substr(begin, end - begin);
    std::string raw;
    raw.reserve(encoded.size());
    for (std::size_t i = 0; i < encoded.size();) {
        if (encoded.substr(i).starts_with("&quot;")) {
            raw += '"';
            i += 6;
        } else raw += encoded[i++];
    }
    const auto root = Value::parse(raw, nullptr, false);
    if (!root.is_object()) return false;
    std::map<int, Entry> fresh;
    try {
        const auto& list = root.at("kibo").at(1);
        if (root.at("locale").at(1) != "ja" || !list.is_array() || list.size() > 4096) return false;
        for (const auto& packed : list) {
            const auto& row = packed.at(1);
            const int id = Id(row.at("id").at(1));
            auto name = row.at("nameJp").at(1).get<std::string>();
            if (!id || !Label(name) || fresh.contains(id)) return false;
            fresh.emplace(id, Entry{{}, std::move(name), row.at("icon").at(1) == PetPath(id)});
        }
    } catch (const Value::exception&) { return false; }
    if (fresh.size() < 200 || !fresh.contains(500023)) return false;
    for (auto& [id, row] : fresh) {
        auto& entry = d.rows[id];
        entry.ja = std::move(row.ja);
        entry.portrait = row.portrait;
    }
    d.japaneseIndex = true;
    return true;
}

inline bool UpdateChinese(Directory& d, std::string_view html) {
    constexpr std::string_view pic = "<img alt=\"Tex icon pet ";
    constexpr std::string_view label = "<span class=\"kibo-name\">";
    std::map<int, Entry> fresh;
    for (;;) {
        const auto pos = html.find(pic);
        if (pos == html.npos) break;
        html.remove_prefix(pos + pic.size());
        const auto row = html.substr(0, html.find("</div>"));
        int id{};
        const auto [end, error] = std::from_chars(row.data(), row.data() + row.size(), id);
        if (error != std::errc{} || id <= 0 || !row.substr(end - row.data()).starts_with(".png\"")) continue;
        const auto posName = row.find(label);
        if (posName == row.npos) continue;
        auto text = row.substr(posName + label.size());
        auto stop = text.find("</span>");
        if (stop == text.npos) continue;
        std::string name{text.substr(0, stop)};
        if (!Label(name) || fresh.size() >= 4096 || fresh.contains(id)) return false;
        constexpr std::string_view prefix = "src=\"https://patchwiki.biligame.com/images/ap/thumb/";
        std::string key;
        if (const auto start = row.find(prefix); start != row.npos) {
            const auto path = row.substr(start + prefix.size());
            auto part = path.substr(0, path.find(".png/"));
            if (ValidThumb(part) && row.find(ThumbPath(id, part) + "\"") != row.npos) key = part;
        }
        fresh.emplace(id, Entry{std::move(name), {}, false, std::move(key)});
    }
    if (fresh.size() < 180 || !fresh.contains(500023)) return false;
    for (auto& [id, record] : fresh) {
        auto& entry = d.rows[id];
        entry.zh = std::move(record.zh);
        entry.thumb = std::move(record.thumb);
    }
    return true;
}

// The public guide also lists new releases before the other two catalogs
// have adopted them. Match the language and the numeric link, never the
// position of a tile in the sprite sheet or its translated name.
inline bool UpdateWiki(Directory& d, std::string_view html, bool ja) {
    const std::string_view link = ja ? "href=\"/ja/k/" : "href=\"/zh-cn/k/";
    std::map<int, std::string> names;
    for (;;) {
        const auto at = html.find(link);
        if (at == html.npos) break;
        html.remove_prefix(at + link.size());
        const auto card = html.substr(0, html.find("</a>"));
        int id{};
        const auto [end, error] = std::from_chars(card.data(), card.data() + card.size(), id);
        if (error != std::errc{} || id <= 0 || !card.substr(end - card.data()).starts_with("/\"")) continue;
        const auto first = card.find("<b>");
        const auto last = card.find("</b>");
        if (first == card.npos || last == card.npos || last < first + 3) continue;
        std::string name{card.substr(first + 3, last - first - 3)};
        if (!Label(name) || names.size() >= 4096 || !names.emplace(id, std::move(name)).second) return false;
    }
    if (names.size() < 180 || !names.contains(500023)) return false;
    for (auto& [id, name] : names) {
        auto& entry = d.rows[id];
        auto& translation = ja ? entry.ja : entry.zh;
        if (translation.empty() || entry.wiki) translation = std::move(name);
        entry.wiki = true;
    }
    return true;
}

} // namespace kibo::web::guide
