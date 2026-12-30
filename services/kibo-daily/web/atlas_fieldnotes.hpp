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
inline int SoulExtra(View label) {
    if (label=="ATK %") return 1001;
    if (label=="DEF %") return 1003;
    if (label=="HP %") return 1005;
    if (label=="CRIT Rate") return 7;
    if (label=="CRIT DMG") return 8;
    if (label=="Overlimit") return 2229;
    if (label=="Break") return 230;
    return 0;
}
inline View ExtraName(int id) {
    for (View name:{"ATK %","DEF %","HP %","CRIT Rate","CRIT DMG","Overlimit","Break"})
        if (SoulExtra(name)==id) return name;
    return {};
}
inline int SoulUnits(View v,bool percent) {
    if (v.ends_with('%')!=percent) return -1;
    if (percent) v.remove_suffix(1);
    auto sep=v.find('.');
    if (v.empty() || v.size()>10 || v.find_first_not_of(percent?"0123456789.":"0123456789")!=v.npos) return -1;
    int n=0;
    for (char c:v.substr(0,sep)) {
        if (n>1000000) return -1;
        n=n*10+c-'0';
    }
    if (!percent) return n;
    n*=100;
    if (sep==v.npos) return n;
    v.remove_prefix(sep+1);
    if (!sep || v.empty() || v.size()>2 || v.find('.')!=v.npos) return -1;
    return n+(v[0]-'0')*10+(v.size()>1?v[1]-'0':0);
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
