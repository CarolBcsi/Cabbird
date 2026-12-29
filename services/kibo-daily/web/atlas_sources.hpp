#pragma once

#include <algorithm>
#include <array>
#include <cstdint>
#include <map>
#include <memory>
#include <string>
#include <string_view>
#include <vector>

namespace kibo::web::sources {

using Text=std::string;
using View=std::string_view;
struct Site { View key,name,origin,landing,language; };
// External links are publisher pages. Only the exact feed paths below can be
// requested by the service. Neither sitemap links nor visitor input are fetched.
inline constexpr Site sites[]{
    {"ennead","Ennead","https://promilia.ennead.cc/","","en"},
    {"wiki","Azur Promilia Wiki","https://azurpromiliawiki.net/","zh-cn/","zh"},
    {"bwiki","BWIKI","https://wiki.biligame.com/","ap/","zh"},
    {"archive","星原档案室","https://promilia.wiki/","","zh"},
    {"hub","AzuPro Hub","https://azuprohub.com/","","zh"},
    {"dex","PromiliaDex","https://promiliadex.com/","","en"},
    {"owl","GachaOwl","https://gachaowl.com/","zh/games/azur-promilia/","zh"},
    {"yuan","藍色星原 Wiki","https://yuanaruru.com/","azur-promilia-wiki/","tw"},
    {"hideout","Hideout Guides","https://www.hideoutgacha.com/","games/azur-promilia","en"},
    {"hohzuki","ほおずきラボ","https://hohzuki-tries.com/","azurpromilia-kibo-eggs/","ja"},
    {"ale","ALE Lab","https://project-alelab.com/","azur-promilia/","ja"},
    {"nod","Nod Wiki","https://nod.wiki/","zh-cn/azur-promilia/wiki?az=world-achievement","zh"},
    {"oslink","OSLink","https://www.oslink.io/","tw/blog/guide/azur-promilia-kibo-guide.html","tw"},
    {"moligod","moligod","https://moligod.cn/","t/01a2a323-cf06-7ced-887d-c1eee26c3476","zh"},
    {"gamsgo","GamsGo","https://www.gamsgo.com/","ja/blog/azur-promilia-best-team","ja"},
    {"apdb","Azur Promilia DB","https://azurpromiliadb.com/","ja/teams","ja"},
    {"kibosoku","キボ速","https://kibosoku.com/","archives/osusume-party-hensei-x-matome/","ja"},
    {"handbook","旅人手册","https://azurpromiliahub.com/","en/teams/","zh"},
    {"eog","EOG.GG","https://eog.gg/","games/azur-promilia/teams/","en"},
    {"piglife","豬窩","https://piglife.tw/","azur-promilia/rewards/permanent/","tw"},
    {"gameswiki","The Games Wiki","https://thegameswiki.com/","azur-promilia/wiki/launch-events","en"},
    {"azuwiki","AzuPro Wiki","https://azupro.wiki/","en/","zh"},
    {"vgtip","VGTip","https://vgtip.3loumao.org/","article/lan-se-xing-yuan-kai-fu-ban.html","zh"},
    {"d3","3DM","https://shouyou.3dmgame.com/","gl/638586.html","zh"},
    {"ghzs","光环助手","https://www.ghzs666.com/","bbs/thread-382191","zh"},
    {"gamerch","Gamerch","https://gamerch.com/","azur-promilia/","ja"},
    {"azupuro","アズプロ.com","https://azupuro.com/","","ja"},
    {"wikiru","アズプロ有志Wiki","https://azurpromilia.wikiru.jp/","index.php","ja"},
    {"gamers","4Gamers","https://www.4gamers.com.tw/","news/detail/83540/azur-promilia-beginner-s-guide","tw"},
    {"ali","游侠手游","https://m.ali213.net/","news/gl2610/1815357.html","zh"},
    {"gamer","巴哈姆特","https://forum.gamer.com.tw/","C.php?bsn=79865&snA=383","tw"},
    {"ldplayer","雷電攻略","https://www.ldplayer.tw/","blog/azur-promilia-team-building-guide.html","tw"},
    {"gamege","游戏阁","https://www.gamege.com/","gonglue/202612/301662.html","zh"},
    {"ggameker","GGameKer","https://ggameker.tw/","app-game/azurepromilia-kibo/","tw"},
    {"game735","夢遊電玩論壇","https://www.game735.com/","forum.php?mod=viewthread&tid=538795","tw"},
    {"meta","프로밀리아 허브","https://metahub.wiki/","azurpromilia/","ko"},
    {"tools","Promilia Tools","https://promiliatools.com/","characters/","en"},
    {"huginn","Huginn","https://huginn.gg/","azur-promilia/builds/","en"},
    {"apcodes","Azur Promilia Codes","https://azurpromilia.codes/","tier-list","en"},
    {"badagyeol","아주르 수첩","https://badagyeol.kr/","","ko"},
};

enum class Kind { Map, Hub, Dex, Wiki, Names, Headings, Stream };
struct Feed {
    View site, path;
    std::size_t minimum;
    int minutes;
    Kind kind{Kind::Map};
};
inline constexpr Feed feeds[]{
    {"nod","sitemap-azur-promilia-zh-cn.xml",2150,60},
    {"meta","azurpromilia/wp-sitemap-posts-page-1.xml",12,30},
    {"hohzuki","post-sitemap.xml",11,30},
    {"wiki","sitemap.xml",700,120},
    {"kibosoku","sitemap.xml",110,30},
    {"hub","sitemap.xml",750,60},
    {"piglife","azur-promilia/sitemap.xml",175,60},
    {"azupuro","sitemap.xml",161,60},
    {"ennead","sitemap.xml",1770,120},
    {"gamerch","azur-promilia/sitemap_article.xml",42,30},
    {"ale","sitemap.xml",470,120},
    {"dex","sitemap-en.xml",230,120},
    {"yuan","azur-promilia-wiki/sitemap-0.xml",330,120},
    {"handbook","sitemap.xml",1120,60},
    {"dex","sitemap-ja.xml",230,120},
    {"hideout","sitemap.xml",40,120},
    {"apdb","sitemap.xml",10,60},
    {"dex","sitemap-zh-hant.xml",230,120},
    {"tools","sitemap.xml",201,60},
    {"eog","sitemap.xml",5,60},
    {"meta","azurpromilia/wp-sitemap-promiliaheroes-1.xml",12,30},
    {"azuwiki","sitemap.xml",1430,120},
    {"badagyeol","sitemap.xml",100,30},
    {"dex","sitemap-ko.xml",230,240},
    {"huginn","sitemap.xml",6,60},
    {"ldplayer","tw_blog_sitemap_1.xml",4,120},
    {"dex","sitemap-fr.xml",230,240},
    {"apcodes","sitemap.xml",8,60},
    {"dex","sitemap-es.xml",230,240},
    {"dex","sitemap-pt-br.xml",230,240},
    {"dex","sitemap-id.xml",230,240},
    {"dex","sitemap-vi.xml",230,240},
    {"hub","zh-cn/kibo/",235,120,Kind::Hub},
    {"wiki","zh-cn/c/101006/",1,240,Kind::Wiki},
    {"gamerch","azur-promilia/",48,60,Kind::Headings},
    {"dex","kibo/",185,240,Kind::Dex},
    {"dex","ja/guides/",11,120,Kind::Headings},
    {"hub","ja/kibo/",235,120,Kind::Hub},
    {"wiki","ja/c/101006/",1,240,Kind::Wiki},
    {"yuan","azur-promilia-wiki/",145,240,Kind::Names},
    {"dex","ja/kibo/",185,240,Kind::Dex},
    {"kibosoku","rss.xml",10,60,Kind::Stream},
    {"hub","zh-tw/kibo/",235,120,Kind::Hub},
    {"wiki","zh-tw/c/101006/",1,240,Kind::Wiki},
    {"azupuro","kibo/",145,240,Kind::Names},
    {"dex","guides/",11,120,Kind::Headings},
    {"yuan","azur-promilia-wiki/zh-cn/",145,240,Kind::Names},
    {"hub","en/kibo/",235,120,Kind::Hub},
    {"wiki","en/c/101006/",1,240,Kind::Wiki},
    {"azupuro","characters/",18,240,Kind::Names},
    {"tools","guides/",11,120,Kind::Headings},
    {"dex","zh-tw/kibo/",185,240,Kind::Dex},
    {"hub","ko/kibo/",235,120,Kind::Hub},
    {"hohzuki","feed/",1,60,Kind::Stream},
    {"dex","zh-tw/guides/",11,120,Kind::Headings},
    {"tools","zh-tw/guides/",11,120,Kind::Headings},
    {"tools","ja/guides/",11,120,Kind::Headings},
    {"tools","ko/guides/",11,120,Kind::Headings},
    {"dex","fr/kibo/",185,240,Kind::Dex},
    {"dex","fr/guides/",11,120,Kind::Headings},
    {"dex","ko/kibo/",185,240,Kind::Dex},
    {"dex","ko/guides/",11,120,Kind::Headings},
    {"dex","es/kibo/",185,240,Kind::Dex},
    {"dex","es/guides/",11,120,Kind::Headings},
    {"dex","pt/kibo/",185,240,Kind::Dex},
    {"dex","pt/guides/",11,120,Kind::Headings},
    {"dex","vi/kibo/",185,240,Kind::Dex},
    {"dex","vi/guides/",11,120,Kind::Headings},
    {"dex","id/kibo/",185,240,Kind::Dex},
    {"dex","id/guides/",11,120,Kind::Headings},
};

inline constexpr const Site* Find(View key) {
    for (const auto& site:sites) if (site.key==key) return &site;
    return nullptr;
}
inline Text Address(const Feed& feed) { return Text(Find(feed.site)->origin)+Text(feed.path); }
inline constexpr bool HasFeed(View key) {
    for (const auto& feed:feeds) if (feed.site==key && feed.kind==Kind::Map) return true;
    return false;
}
static_assert([]{
    for (const auto& feed:feeds) if (!Find(feed.site) || !feed.minimum || feed.minutes<30) return false;
    return true;
}());

inline constexpr View languages[]{"zh","tw","ja","en","ko","fr","es","pt","id","vi"};
inline constexpr View topics[]{"guides","kibo","hero","team","gear","anima","egg","factor",
    "home","item","food","stage","field","achieve","reading","codes","news","tools"};
struct Page {
    Text path;                 // publisher-relative and revalidated on cache load
    View language,topic;       // constants, never views into a response body
    int day{};                 // optional publisher-supplied lastmod, YYYYMMDD
    bool operator==(const Page&) const = default;
};
struct Note {
    Text title;
    int id{};
    std::vector<std::pair<Text,Text>> fields;
    bool operator==(const Note&) const = default;
};
struct Edition {
    std::vector<Page> pages;
    std::map<Text,Note,std::less<>> notes;
    std::int64_t changed{};
    int additions{},revisions{},removed{};
};
struct Status {
    std::shared_ptr<const Edition> edition;
    Text etag,modified;
    std::int64_t attempted{},checked{};
    int failures{};
};
struct Matches;
struct Book { std::array<Status,std::size(feeds)> parts; };

inline std::int64_t Due(const Feed& feed,const Status& status) {
    if (!status.attempted) return 0;
    const int minutes=status.failures ? std::min(720,15 << std::min(6,status.failures-1)) : feed.minutes;
    return status.attempted+minutes*60;
}
inline std::int64_t Next(const Book& book) {
    std::int64_t due=Due(feeds[0],book.parts[0]);
    for (std::size_t i=1;i<book.parts.size();++i) due=std::min(due,Due(feeds[i],book.parts[i]));
    return due;
}
} // namespace kibo::web::sources
