#pragma once
#include "atlas_sources_read.hpp"

namespace kibo::web::sources::facts {
using Entry=std::pair<Text,Text>;
struct Sheet {
    Text name;
    std::vector<Text> columns;
    std::vector<std::vector<Text>> rows;
    bool operator==(const Sheet&) const = default;
};
struct Guide {
    Text title;
    std::vector<Sheet> sheets;
    int Rows() const {int count=0;for(auto& t:sheets) count+=int(t.rows.size());return count;}
    bool operator==(const Guide&) const = default;
};
struct Revision {
    Guide guide;
    Text tag,modified;
    std::int64_t checked{},due{};
    int day{};
};
struct Bundle {
    std::map<Entry,std::shared_ptr<const Revision>> cards;
    std::map<Text,std::int64_t,std::less<>> pause;
    const Guide* Find(View site,View path) const {
        if (cards.empty()) return nullptr;
        auto it=cards.find({Text(site),Text(path)});
        return it!=cards.end() && !it->second->guide.title.empty()?&it->second->guide:nullptr;
    }
};

inline bool Token(View value,std::size_t count) {
    if (value.empty() || value.size()>count*4 || value.find_first_of("<>\\\r\n\t")!=View::npos ||
        value.find("://")!=View::npos || value.find("www.")!=View::npos || value.find("javascript:")!=View::npos ||
        value.find("http")!=View::npos || value.find('@')!=View::npos || value.find("discord.gg")!=View::npos ||
        value.find("&#")!=View::npos || value.find("&lt;")!=View::npos) return false;
    std::size_t chars=0;
    for (unsigned char c:value) {
        if (c<32 || c==127) return false;
        if ((c&192)!=128 && ++chars>count) return false;
    }
    return true;
}
// Only short labels, names, dates, units and values. Skip sentences,
// comments, account names, calls to action and free-form guide prose.
inline bool Cell(View value) {
    bool range=value.find("→")!=View::npos && value.find_first_of("0123456789")!=View::npos;
    if (!Token(value,range?82:56)) return false;
    for (auto word:{"。","！","？","、","?","!","…","\xe2\x80\xa2","Click ","click ","ログイン","リンクはこちら",
        "コメント","最新情報","編集","掲示板","公式サイト","こちら","スポンサ","このページ","ページ上部",
        "About ","View all","Back to","More ","Read ","Advertisement","Follow ","Copyright","Discord","Invite",
        "commercial","Cookie","Posted ","βテスト","二测","三测","二測","三測","CBT","テスト版","内测","封測","内測","先行テスト","プロフィール","ニュース一覧","本文","广告","廣告","广告位","立即下载","点击","點擊","©"})
        if (value.find(word)!=View::npos) return false;
    return std::count(value.begin(),value.end(),' ')<=(range?16:8);
}
inline bool Validate(const Guide& g) {
    if (!Token(g.title,128) || g.sheets.empty() || g.sheets.size()>180 || g.Rows()>1800) return false;
    std::size_t bytes=0;
    for (auto& sheet:g.sheets) {
        if (!Token(sheet.name,90) || sheet.columns.empty() || sheet.columns.size()>12 ||
            sheet.rows.empty() || sheet.rows.size()>600) return false;
        for (auto& name:sheet.columns) if (!Token(name,56)) return false;
        for (auto& row:sheet.rows) {
            if (row.size()!=sheet.columns.size()) return false;
            for (auto& value:row) {
                if (!Cell(value)) return false;
                bytes+=value.size();
            }
        }
    }
    return bytes<=160000;
}
} // namespace kibo::web::sources::facts
