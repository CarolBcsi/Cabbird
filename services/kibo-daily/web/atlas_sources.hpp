#pragma once
#include <chrono>

#include "atlas_odds.hpp"
#include "atlas_petlab.hpp"
#include "atlas_marks.hpp"
#include "atlas_routine.hpp"
#include "atlas_station.hpp"
#include "atlas_vitals.hpp"

#include <algorithm>
#include <array>
#include <cstdint>
#include <map>
#include <memory>
#include <string>
#include <string_view>
#include <vector>

namespace kibo::web::sources {
inline bool ValidDay(int value) {
    if (value<20200101 || value>20991231) return false;
    return std::chrono::year_month_day{std::chrono::year{value/10000},
        std::chrono::month{unsigned(value/100%100)},std::chrono::day{unsigned(value%100)}}.ok();
}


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
    {"gameswiki","The Games Wiki","https://thegameswiki.com/","azur-promilia/map","en"},
    {"azuwiki","AzuPro Wiki","https://azupro.wiki/","en/","zh"},
    {"vgtip","VGTip","https://vgtip.3loumao.org/","article/lan-se-xing-yuan-kai-fu-ban.html","zh"},
    {"ghzs","光环助手","https://www.ghzs666.com/","bbs/thread-382191","zh"},
    {"gamerch","Gamerch","https://gamerch.com/","azur-promilia/","ja"},
    {"azupuro","アズプロ.com","https://azupuro.com/","","ja"},
    {"wikiru","アズプロ有志Wiki","https://azurpromilia.wikiru.jp/","index.php","ja"},
    {"gamers","4Gamers","https://www.4gamers.com.tw/","news/detail/83540/azur-promilia-beginner-s-guide","tw"},
    {"ali","游侠手游","https://m.ali213.net/","news/gl2610/1815357.html","zh"},
    {"gamer","巴哈姆特","https://forum.gamer.com.tw/","C.php?bsn=79865&snA=383","tw"},
    {"ldplayer","雷電攻略","https://www.ldplayer.tw/","blog/azur-promilia-team-building-guide.html","tw"},
    {"ggameker","GGameKer","https://ggameker.tw/","app-game/azurpromilia-team/","tw"},
    {"game735","夢遊電玩論壇","https://www.game735.com/","forum.php?mod=viewthread&tid=538795","tw"},
    {"meta","프로밀리아 허브","https://metahub.wiki/","azurpromilia/","ko"},
    {"tools","Promilia Tools","https://promiliatools.com/","characters/","en"},
    {"huginn","Huginn","https://huginn.gg/","azur-promilia/builds/","en"},
    {"apcodes","Azur Promilia Codes","https://azurpromilia.codes/","tier-list","en"},
    {"badagyeol","아주르 수첩","https://badagyeol.kr/","","ko"},
};

enum class Kind { Map, Hub, Dex, Wiki, Names, Headings, Stream, Roster, Shelf, Cards, Feature, Lexicon, Profiles };
struct Feed {
    View site, path;
    std::size_t minimum;
    int minutes;
    Kind kind{Kind::Map};
    View topic{},section{};
};
inline constexpr bool Primary(const Feed& feed) {
    return feed.kind==Kind::Map || feed.kind==Kind::Roster || feed.kind==Kind::Feature ||
        feed.kind==Kind::Lexicon || feed.kind==Kind::Profiles || feed.kind==Kind::Shelf;
}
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
    {"owl","sitemap.xml",1650,120},
    {"bwiki","ap/%E8%A7%92%E8%89%B2%E4%B8%80%E8%A7%88",20,240,Kind::Roster,"hero"},
    {"bwiki","ap/%E7%81%B5%E5%AD%90%E4%B8%80%E8%A7%88",65,240,Kind::Roster,"anima"},
    {"bwiki","ap/%E8%A3%85%E5%A4%87%E4%B8%80%E8%A7%88",130,240,Kind::Roster,"gear"},
    {"bwiki","ap/%E4%B9%A6%E7%B1%8D%E4%B8%80%E8%A7%88",50,240,Kind::Roster,"reading"},
    {"archive","items",1100,360,Kind::Shelf,"item","shelf-items"},
    {"archive","pet",200,360,Kind::Shelf,"kibo","shelf-pet"},
    {"archive","equipment",135,360,Kind::Shelf,"gear","shelf-equipment"},
    {"archive","soulessence",70,360,Kind::Shelf,"anima","shelf-soulessence"},
    {"archive","hero",20,360,Kind::Shelf,"hero","shelf-hero"},
    {"archive","vehicle",15,360,Kind::Shelf,"vehicle","shelf-vehicle"},
    {"archive","home",1600,360,Kind::Shelf,"home","shelf-home"},
    {"archive","enemy",350,360,Kind::Shelf,"field","shelf-enemy"},
    {"archive","dungeon",140,360,Kind::Shelf,"stage","shelf-dungeon"},
    {"archive","food",220,360,Kind::Shelf,"food","shelf-food"},
    {"archive","kiboduel",80,360,Kind::Shelf,"stage","shelf-kiboduel"},
    {"archive","achievement",425,360,Kind::Shelf,"achieve","shelf-achievement"},
    {"archive","abyss",24,360,Kind::Shelf,"stage","shelf-abyss"},
    {"archive","reading",100,360,Kind::Shelf,"reading","shelf-reading"},
    {"archive","task",145,360,Kind::Shelf,"guides","shelf-task"},
    {"archive","guide",310,360,Kind::Shelf,"guides","shelf-guide"},
    {"archive","hero",20,240,Kind::Roster,"hero"},
    {"archive","pet",200,240,Kind::Roster,"kibo"},
    {"archive","vehicle",16,240,Kind::Roster,"vehicle"},
    {"archive","pet/factors",220,240,Kind::Roster,"factor"},
    {"archive","home/talents",98,240,Kind::Roster,"home"},
    {"archive","task",150,240,Kind::Roster,"guides"},
    {"owl","ja/games/azur-promilia/kibo/",195,240,Kind::Cards},
    {"owl","ja/games/azur-promilia/anima/",70,240,Kind::Cards},
    {"owl","ja/games/azur-promilia/characters/",21,240,Kind::Cards},
    {"owl","ja/games/azur-promilia/guides/",12,240,Kind::Cards},
    {"owl","zh/games/azur-promilia/kibo/",195,240,Kind::Cards},
    {"owl","zh/games/azur-promilia/anima/",70,240,Kind::Cards},
    {"owl","zh/games/azur-promilia/characters/",21,240,Kind::Cards},
    {"owl","zh/games/azur-promilia/guides/",12,240,Kind::Cards},
    {"owl","games/azur-promilia/kibo/",195,240,Kind::Cards},
    {"owl","games/azur-promilia/anima/",70,240,Kind::Cards},
    {"owl","games/azur-promilia/characters/",21,240,Kind::Cards},
    {"owl","games/azur-promilia/guides/",12,240,Kind::Cards},
    {"owl","vi/games/azur-promilia/kibo/",195,240,Kind::Cards},
    {"owl","vi/games/azur-promilia/anima/",70,240,Kind::Cards},
    {"owl","vi/games/azur-promilia/characters/",21,240,Kind::Cards},
    {"owl","vi/games/azur-promilia/guides/",12,240,Kind::Cards},
    {"owl","zh-tw/games/azur-promilia/kibo/",195,240,Kind::Cards},
    {"owl","ko/games/azur-promilia/kibo/",195,240,Kind::Cards},
    {"owl","ko/games/azur-promilia/characters/",20,240,Kind::Cards},
    {"owl","ko/games/azur-promilia/guides/",10,240,Kind::Cards},
    {"oslink","tw/blog/guide/azur-promilia-kibo-guide.html",1,360,Kind::Feature,"factor"},
    {"moligod","t/01a2a323-cf06-7ced-887d-c1eee26c3476",1,360,Kind::Feature,"team"},
    {"gamsgo","ja/blog/azur-promilia-best-team",1,360,Kind::Feature,"team"},
    {"vgtip","article/lan-se-xing-yuan-kai-fu-ban.html",1,360,Kind::Feature,"kibo"},
    {"ghzs","bbs/thread-382191",1,360,Kind::Feature,"factor"},
    {"gamers","news/detail/83540/azur-promilia-beginner-s-guide",1,360,Kind::Feature,"guides"},
    {"ali","news/gl2610/1815357.html",1,360,Kind::Feature,"hero"},
    {"gamer","C.php?bsn=79865&snA=383",1,360,Kind::Feature,"news"},
    {"game735","forum.php?mod=viewthread&tid=538795",1,360,Kind::Feature,"team"},
    {"wikiru","index.php?%E3%82%AD%E3%83%9C%E4%B8%80%E8%A6%A7%2F%E3%82%AD%E3%83%9C%E5%9B%A0%E5%AD%90%E4%B8%80%E8%A6%A7%E7%89%88",42,480,Kind::Roster,"factor","kiru0"},
    {"wikiru","index.php?%E3%82%AD%E3%83%A3%E3%83%A9%E3%82%AF%E3%82%BF%E3%83%BC%E4%B8%80%E8%A6%A7%2F%E3%82%AD%E3%83%A3%E3%83%A9%E3%82%AF%E3%82%BF%E3%83%BC%E3%83%95%E3%82%A3%E3%83%AB%E3%82%BF%E3%83%86%E3%83%BC%E3%83%96%E3%83%AB%E7%89%88",20,480,Kind::Roster,"hero","kiru1"},
    {"wikiru","index.php?%E3%82%A2%E3%83%8B%E3%83%9E%E4%B8%80%E8%A6%A7%2F%E3%82%A2%E3%83%8B%E3%83%9E%E3%83%95%E3%82%A3%E3%83%AB%E3%82%BF%E3%83%86%E3%83%BC%E3%83%96%E3%83%AB%E7%89%88",65,480,Kind::Roster,"anima","kiru2"},
    {"wikiru","index.php?%E3%83%87%E3%83%BC%E3%82%BF%2F%E6%96%99%E7%90%86%E4%B8%80%E8%A6%A7",42,480,Kind::Roster,"food","kiru3"},
    {"wikiru","index.php?%E3%83%87%E3%83%BC%E3%82%BF%2F%E8%BE%B2%E4%BD%9C%E7%89%A9%E4%B8%80%E8%A6%A7",17,480,Kind::Roster,"home","kiru4"},
    {"wikiru","index.php?%E3%83%87%E3%83%BC%E3%82%BF%2F%E7%B5%86%E3%83%97%E3%83%AC%E3%82%BC%E3%83%B3%E3%83%88%E4%B8%80%E8%A6%A7",9,480,Kind::Roster,"item","kiru5"},
    {"wikiru","index.php?%E8%BE%B2%E5%9C%92%2F%E5%B8%82%E5%A0%B4%E7%9B%B8%E5%A0%B4",6,480,Kind::Roster,"home","kiru6"},
    {"wikiru","index.php?%E3%83%87%E3%83%BC%E3%82%BF%2F%E9%A3%9F%E6%9D%90%E4%B8%80%E8%A6%A7",6,480,Kind::Roster,"item","kiru8"},
    {"wikiru","index.php?%E8%BE%B2%E5%9C%92%2F%E5%A3%B2%E5%8D%B4%E3%81%8A%E3%81%99%E3%81%99%E3%82%81%E4%B8%80%E8%A6%A7",69,480,Kind::Roster,"home","kiru9"},
    {"wikiru","index.php?%E8%BE%B2%E5%9C%92%2F%E5%BF%83%E5%BE%97",75,480,Kind::Roster,"home","kiru10"},
    {"wikiru","index.php?%E8%BE%B2%E5%9C%92%2F%E6%9E%9C%E6%A8%B9%E3%81%AE%E7%A0%94%E7%A9%B6",7,480,Kind::Roster,"home","kiru11"},
    {"wikiru","index.php?%E3%83%87%E3%83%BC%E3%82%BF%2F%E8%96%AC%E4%B8%80%E8%A6%A7",2,480,Kind::Roster,"item","kiru12"},
    {"wikiru","index.php?%E3%82%AC%E3%83%81%E3%83%A3%E3%82%B7%E3%82%B9%E3%83%86%E3%83%A0",14,480,Kind::Roster,"guides","kiru13"},
    {"wikiru","index.php?%E3%83%87%E3%82%A4%E3%83%AA%E3%83%BC%E6%B6%88%E5%8C%96",17,480,Kind::Roster,"guides","kiru14"},
    {"wikiru","index.php?%E3%83%80%E3%83%A1%E3%83%BC%E3%82%B8%E8%A8%88%E7%AE%97%E5%BC%8F",12,480,Kind::Roster,"guides","kiru15"},
    {"wikiru","index.php?%E8%BE%B2%E5%9C%92%2F%E8%A8%AD%E5%82%99%E4%B8%80%E8%A6%A7",19,480,Kind::Roster,"home","kiru16"},
    {"wikiru","index.php?%E3%83%87%E3%83%BC%E3%82%BF%2F%E7%B4%A0%E6%9D%90%E4%B8%80%E8%A6%A7",41,480,Kind::Roster,"item","kiru17"},
    {"wikiru","index.php?%E3%83%87%E3%83%BC%E3%82%BF%2F%E6%9E%9C%E7%89%A9%E4%B8%80%E8%A6%A7",3,480,Kind::Roster,"item","kiru18"},
    {"wikiru","index.php?%E3%83%87%E3%83%BC%E3%82%BF%2F%E7%A8%AE%E4%B8%80%E8%A6%A7",13,480,Kind::Roster,"item","kiru19"},
    {"wikiru","index.php?%E3%83%87%E3%83%BC%E3%82%BF%2F%E8%96%AC%E6%9D%90%E4%B8%80%E8%A6%A7",8,480,Kind::Roster,"item","kiru20"},
    {"wikiru","index.php?%E3%83%87%E3%83%BC%E3%82%BF%2F%E8%8A%B1%E4%B8%80%E8%A6%A7",3,480,Kind::Roster,"item","kiru21"},
    {"wikiru","index.php?%E3%83%87%E3%83%BC%E3%82%BF%2F%E5%95%86%E5%93%81%E4%B8%80%E8%A6%A7",9,480,Kind::Roster,"item","kiru22"},
    {"wikiru","index.php?%E8%BE%B2%E5%9C%92%2F%E8%BE%B2%E5%9C%92%E3%83%AC%E3%83%99%E3%83%AB",90,480,Kind::Roster,"home","kiru23"},
    {"wikiru","index.php?%E8%BE%B2%E5%9C%92%2F%E4%BD%9C%E6%A5%AD%E5%8F%B0",9,480,Kind::Roster,"home","kiru24"},
    {"wikiru","index.php?%E8%BE%B2%E5%9C%92%2F%E8%A8%AD%E5%82%99%E4%B8%80%E8%A6%A7%2F%E7%95%91%E5%B0%8F%E5%B1%8B",5,480,Kind::Roster,"home","kiru25"},
    {"wikiru","index.php?%E8%BE%B2%E5%9C%92%2F%E6%BA%80%E8%85%B9%E5%BA%A6%E3%81%AE%E7%A0%94%E7%A9%B6",16,480,Kind::Roster,"home","kiru26"},
    {"wikiru","index.php?%E8%BE%B2%E5%9C%92%2F%E6%88%90%E7%86%9F%E6%99%82%E9%96%93%E3%81%AE%E7%A0%94%E7%A9%B6",27,480,Kind::Roster,"home","kiru27"},
    {"wikiru","index.php?%E8%BE%B2%E5%9C%92%2F%E7%94%9F%E7%94%A3%E5%93%81%E8%B3%AA%E3%81%AE%E7%A0%94%E7%A9%B6",18,480,Kind::Roster,"home","kiru28"},
    {"wikiru","index.php?%E8%BE%B2%E5%9C%92%2F%E3%82%AA%E3%83%BC%E3%83%80%E3%83%BC%E3%83%9C%E3%83%BC%E3%83%89",10,480,Kind::Roster,"home","kiru29"},
    {"wikiru","index.php?%E8%BE%B2%E5%9C%92%2F%E8%BE%B2%E6%A5%AD%E3%81%AE%E8%87%AA%E5%8B%95%E5%8C%96",7,480,Kind::Roster,"home","kiru30"},
    {"wikiru","index.php?%E5%B1%9E%E6%80%A7%E7%9B%B8%E6%80%A7%E8%A1%A8",12,480,Kind::Roster,"guides","kiru31"},
    {"wikiru","index.php?%E3%83%87%E3%83%BC%E3%82%BF%2F%E5%85%83%E7%B4%A0%E3%81%AE%E5%BE%AE%E7%B2%92%E5%AD%90%E4%B8%80%E8%A6%A7",4,480,Kind::Roster,"item","kiru33"},
    {"wikiru","index.php?%E3%83%87%E3%83%BC%E3%82%BF%2F%E9%80%9A%E8%B2%A8%E4%B8%80%E8%A6%A7",3,480,Kind::Roster,"item","kiru34"},
    {"wikiru","index.php?%E3%83%87%E3%83%BC%E3%82%BF%2F%E3%82%B9%E3%83%86%E3%83%A9%E3%82%AB%E3%83%BC%E3%83%89%E4%B8%80%E8%A6%A7",4,480,Kind::Roster,"item","kiru35"},
    {"wikiru","index.php?%E3%83%87%E3%83%BC%E3%82%BF%2F%E6%8A%BD%E9%81%B8%E5%88%B8%E4%B8%80%E8%A6%A7",2,480,Kind::Roster,"item","kiru36"},
    {"azuwiki","assets/js/data.js",7000,720,Kind::Lexicon},
    {"handbook","reference/character/",20,480,Kind::Profiles},
    {"handbook","reference/equipment/",133,480,Kind::Profiles},
    {"handbook","reference/kibo/",205,480,Kind::Profiles},
    {"handbook","reference/lingzi/",72,480,Kind::Profiles},
    {"handbook","teams/",1,480,Kind::Profiles},
    {"handbook","tier-list/",1,480,Kind::Profiles},
    {"handbook","tools/type-matchup/",1,480,Kind::Profiles},
    {"handbook","banners/",1,120,Kind::Profiles},
    {"handbook","events/",9,120,Kind::Profiles},
    {"handbook","en/reference/character/",20,480,Kind::Profiles},
    {"handbook","en/reference/equipment/",133,480,Kind::Profiles},
    {"handbook","en/reference/kibo/",205,480,Kind::Profiles},
    {"handbook","en/reference/lingzi/",72,480,Kind::Profiles},
    {"handbook","en/events/",9,120,Kind::Profiles},
    {"handbook","en/teams/",1,480,Kind::Profiles},
    {"handbook","en/tier-list/",1,480,Kind::Profiles},
    {"handbook","en/tools/type-matchup/",1,480,Kind::Profiles},
    {"handbook","en/banners/",1,120,Kind::Profiles},
    {"handbook","ja/reference/character/",20,480,Kind::Profiles},
    {"handbook","ja/reference/equipment/",133,480,Kind::Profiles},
    {"handbook","ja/reference/kibo/",205,480,Kind::Profiles},
    {"handbook","ja/reference/lingzi/",72,480,Kind::Profiles},
    {"handbook","ja/events/",9,120,Kind::Profiles},
    {"handbook","ja/teams/",1,480,Kind::Profiles},
    {"handbook","ja/tier-list/",1,480,Kind::Profiles},
    {"handbook","ja/tools/type-matchup/",1,480,Kind::Profiles},
    {"handbook","ja/banners/",1,120,Kind::Profiles},
    {"handbook","zh-tw/reference/character/",20,480,Kind::Profiles},
    {"handbook","zh-tw/reference/equipment/",133,480,Kind::Profiles},
    {"handbook","zh-tw/reference/kibo/",205,480,Kind::Profiles},
    {"handbook","zh-tw/reference/lingzi/",72,480,Kind::Profiles},
    {"handbook","zh-tw/events/",9,120,Kind::Profiles},
    {"handbook","zh-tw/teams/",1,480,Kind::Profiles},
    {"handbook","zh-tw/tier-list/",1,480,Kind::Profiles},
    {"handbook","zh-tw/tools/type-matchup/",1,480,Kind::Profiles},
    {"handbook","zh-tw/banners/",1,120,Kind::Profiles},
    {"meta","azurpromilia/characters/",20,480,Kind::Profiles},
    {"meta","azurpromilia/guides/",55,240,Kind::Profiles},
    {"meta","azurpromilia/kibos/",192,480,Kind::Profiles},
    {"meta","azurpromilia/skills/",20,480,Kind::Profiles},
    {"tools","characters/",18,480,Kind::Profiles},
    {"badagyeol","characters/",18,480,Kind::Profiles},
    {"azupuro","anima/",70,480,Kind::Profiles},
    {"azupuro","items/",90,480,Kind::Profiles},
    {"azupuro","kibo-duel/",186,480,Kind::Profiles},
    {"azupuro","eggs/",70,480,Kind::Profiles},
    {"wiki","zh-cn/characters/",19,480,Kind::Profiles},
    {"wiki","zh-cn/elements/",1,480,Kind::Profiles},
    {"wiki","zh-cn/equip/",135,480,Kind::Profiles},
    {"wiki","zh-cn/factors/",110,480,Kind::Profiles},
    {"wiki","zh-cn/items/",1080,480,Kind::Profiles},
    {"wiki","zh-cn/kibo/",202,480,Kind::Profiles},
    {"wiki","zh-cn/spirits/",70,480,Kind::Profiles},
    {"wiki","zh-cn/stages/",82,480,Kind::Profiles},
    {"wiki","zh-cn/world/",4,480,Kind::Profiles},
    {"wiki","ja/characters/",19,480,Kind::Profiles},
    {"wiki","ja/elements/",1,480,Kind::Profiles},
    {"wiki","ja/equip/",135,480,Kind::Profiles},
    {"wiki","ja/factors/",110,480,Kind::Profiles},
    {"wiki","ja/items/",1080,480,Kind::Profiles},
    {"wiki","ja/kibo/",202,480,Kind::Profiles},
    {"wiki","ja/spirits/",70,480,Kind::Profiles},
    {"wiki","ja/stages/",82,480,Kind::Profiles},
    {"wiki","ja/world/",4,480,Kind::Profiles},
    {"wiki","zh-tw/characters/",19,480,Kind::Profiles},
    {"wiki","zh-tw/elements/",1,480,Kind::Profiles},
    {"wiki","zh-tw/equip/",135,480,Kind::Profiles},
    {"wiki","zh-tw/factors/",110,480,Kind::Profiles},
    {"wiki","zh-tw/items/",1080,480,Kind::Profiles},
    {"wiki","zh-tw/kibo/",202,480,Kind::Profiles},
    {"wiki","zh-tw/spirits/",70,480,Kind::Profiles},
    {"wiki","zh-tw/stages/",82,480,Kind::Profiles},
    {"wiki","zh-tw/world/",4,480,Kind::Profiles},
    {"wiki","en/characters/",19,480,Kind::Profiles},
    {"wiki","en/elements/",1,480,Kind::Profiles},
    {"wiki","en/equip/",135,480,Kind::Profiles},
    {"wiki","en/factors/",110,480,Kind::Profiles},
    {"wiki","en/items/",1080,480,Kind::Profiles},
    {"wiki","en/kibo/",202,480,Kind::Profiles},
    {"wiki","en/spirits/",70,480,Kind::Profiles},
    {"wiki","en/stages/",82,480,Kind::Profiles},
    {"wiki","en/world/",4,480,Kind::Profiles},
    {"hub","zh-cn/characters/",19,480,Kind::Profiles},
    {"hub","zh-cn/homestead/",66,480,Kind::Profiles},
    {"hub","zh-cn/lingzi/",66,480,Kind::Profiles},
    {"hub","zh-cn/stages/",8,480,Kind::Profiles},
    {"hub","ja/characters/",19,480,Kind::Profiles},
    {"hub","ja/homestead/",66,480,Kind::Profiles},
    {"hub","ja/lingzi/",66,480,Kind::Profiles},
    {"hub","zh-tw/characters/",19,480,Kind::Profiles},
    {"hub","zh-tw/lingzi/",66,480,Kind::Profiles},
    {"hub","en/characters/",19,480,Kind::Profiles},
    {"hub","en/lingzi/",66,480,Kind::Profiles},
    {"hub","ko/characters/",19,480,Kind::Profiles},
    {"hub","ko/lingzi/",66,480,Kind::Profiles},
    {"ale","azur-promilia/characters",19,480,Kind::Profiles},
    {"ale","azur-promilia/kibos",170,480,Kind::Profiles},
    {"ale","azur-promilia/dungeons",142,480,Kind::Profiles},
    {"ale","azur-promilia/materials",490,480,Kind::Profiles},
    {"ale","azur-promilia/progression/equipment",120,480,Kind::Profiles},
    {"ale","azur-promilia/materials/character-progression-lookup",86,480,Kind::Profiles},
    {"ale","azur-promilia/food",200,480,Kind::Profiles},
    {"ale","azur-promilia/gacha-costs",14,480,Kind::Profiles},
    {"ale","azur-promilia/damage-formula",9,480,Kind::Profiles},
    {"piglife","azur-promilia/characters/",18,480,Kind::Profiles},
    {"piglife","azur-promilia/spirits/",50,480,Kind::Profiles},
    {"piglife","azur-promilia/skills/",21,480,Kind::Profiles},
    {"piglife","azur-promilia/kibo/",34,480,Kind::Profiles},
    {"piglife","azur-promilia/places/",8,480,Kind::Profiles},
    {"piglife","azur-promilia/rewards/",30,480,Kind::Profiles},
    {"piglife","azur-promilia/pools/",4,480,Kind::Profiles},
    {"piglife","azur-promilia/requirements/",17,480,Kind::Profiles},
    {"piglife","azur-promilia/banners/",3,480,Kind::Profiles},
    {"piglife","azur-promilia/encounters/",16,480,Kind::Profiles},
    {"piglife","azur-promilia/extras/",4,480,Kind::Profiles},
    {"piglife","azur-promilia/styles/",17,480,Kind::Profiles},
    {"piglife","azur-promilia/bundles/",11,480,Kind::Profiles},
    {"piglife","azur-promilia/events/",9,480,Kind::Profiles},
    {"piglife","azur-promilia/updates/",12,480,Kind::Profiles},
    {"eog","games/azur-promilia/characters/",19,480,Kind::Profiles},
    {"eog","games/azur-promilia/kibo/",1,480,Kind::Profiles},
    {"eog","games/azur-promilia/teams/",7,480,Kind::Profiles},
    {"eog","games/azur-promilia/tier-lists/",1,480,Kind::Profiles},
    {"eog","games/azur-promilia/homestead/",1,480,Kind::Profiles},
    {"eog","games/azur-promilia/gacha/",1,480,Kind::Profiles},
    {"eog","games/azur-promilia/mechanics/",1,480,Kind::Profiles},
    {"eog","games/azur-promilia/endgame/",1,480,Kind::Profiles},
    {"kibosoku","db/characters/",19,480,Kind::Profiles},
    {"kibosoku","db/kibo/",175,480,Kind::Profiles},
    {"badagyeol","kibo/",152,480,Kind::Profiles},
    {"badagyeol","routes/",20,480,Kind::Profiles},
    {"badagyeol","topics/combat/",28,480,Kind::Profiles},
    {"badagyeol","topics/events/",6,480,Kind::Profiles},
    {"badagyeol","topics/field/",36,480,Kind::Profiles},
    {"badagyeol","topics/growth/",16,480,Kind::Profiles},
    {"badagyeol","topics/kibo/",36,480,Kind::Profiles},
    {"badagyeol","topics/life/",22,480,Kind::Profiles},
    {"badagyeol","topics/settings/",17,480,Kind::Profiles},
    {"badagyeol","topics/start/",20,480,Kind::Profiles},
    {"tools","gear-sets/",2,480,Kind::Profiles},
    {"tools","homestead-planner/",21,480,Kind::Profiles},
    {"tools","evolution-calculator/",20,480,Kind::Profiles},
    {"tools","team-synergy/",20,480,Kind::Profiles},
    {"tools","ja/best-kibo-for/",21,480,Kind::Profiles},
    {"tools","zh-tw/best-kibo-for/",21,480,Kind::Profiles},
    {"apdb","teams",4,480,Kind::Profiles},
    {"apdb","standard-5-star-builds",5,480,Kind::Profiles},
    {"apdb","f2p-builds",4,480,Kind::Profiles},
    {"apdb","ja/standard-5-star-builds",5,480,Kind::Profiles},
    {"apdb","ja/f2p-builds",4,480,Kind::Profiles},
    {"apcodes","banners",1,120,Kind::Profiles},
    {"apcodes","teams",5,480,Kind::Profiles},
    {"apcodes","tier-list",20,480,Kind::Profiles},
    {"apcodes","kibo",3,480,Kind::Profiles},
    {"gamerch","azur-promilia/1034685",8,480,Kind::Profiles},
    {"huginn","azur-promilia/builds/",4,480,Kind::Profiles},
    {"huginn","azur-promilia/probability/",9,480,Kind::Profiles},
    {"huginn","azur-promilia/rotation/",15,480,Kind::Profiles},
    {"huginn","azur-promilia/teams/",38,480,Kind::Profiles},
    {"apdb","ja/teams",4,480,Kind::Profiles},
    {"tools","ja/characters/",19,480,Kind::Profiles},
    {"tools","zh-tw/characters/",19,480,Kind::Profiles},
    {"tools","ko/characters/",19,480,Kind::Profiles},
    {"tools","ko/best-kibo-for/",19,480,Kind::Profiles},
    {"apdb","ja/characters/tushan-xiaoyu",1,480,Kind::Profiles},
    {"apdb","ja/characters/minamoto-chiyo",1,480,Kind::Profiles},
    {"apdb","characters/minamoto-chiyo",1,480,Kind::Profiles},
    {"apdb","characters/tushan-xiaoyu",1,480,Kind::Profiles},
    {"hohzuki","azurpromilia-beginner-guide/",1,720,Kind::Profiles},
    {"hohzuki","azurpromilia-daily-weekly/",1,720,Kind::Profiles},
    {"hohzuki","azurpromilia-damage-formula/",1,720,Kind::Profiles},
    {"hohzuki","azurpromilia-equipment/",1,720,Kind::Profiles},
    {"hohzuki","azurpromilia-kibo-eggs/",1,720,Kind::Profiles},
    {"hohzuki","azurpromilia-anima/",1,720,Kind::Profiles},
    {"hohzuki","azurpromilia-crisis/",1,720,Kind::Profiles},
    {"hohzuki","azurpromilia-event-2026-12/",1,180,Kind::Profiles},
    {"hohzuki","azurpromilia-farm-automation/",1,720,Kind::Profiles},
    {"hohzuki","azurpromilia-kibo-fight-training/",1,720,Kind::Profiles},
    {"hohzuki","azurpromilia-kibo-fight/",1,720,Kind::Profiles},
    {"hohzuki","azurpromilia-kibo-training/",1,720,Kind::Profiles},
    {"hohzuki","azurpromilia-minamoto-chiyo/",1,720,Kind::Profiles},
    {"hohzuki","azurpromilia-rare-kibo/",1,720,Kind::Profiles},
    {"hohzuki","azurpromilia-recommended-kibo/",1,720,Kind::Profiles},
    {"hohzuki","azurpromilia-shining-coin/",1,720,Kind::Profiles},
    {"hohzuki","azurpromilia-star-level/",1,720,Kind::Profiles},
    {"hohzuki","azurpromilia-star5-select/",1,720,Kind::Profiles},
    {"hohzuki","azurpromilia-stella-card/",1,720,Kind::Profiles},
    {"hohzuki","azurpromilia-team-builder/",1,720,Kind::Profiles},
    {"hohzuki","azurpromilia-team-by-engraving/",1,720,Kind::Profiles},
    {"hohzuki","azurpromilia-tendo-yojin/",1,720,Kind::Profiles},
    {"hohzuki","azurpromilia-tidal-circle-1/",1,720,Kind::Profiles},
    {"hohzuki","azurpromilia-tidal-circle-2/",1,720,Kind::Profiles},
    {"ldplayer","blog/azur-promilia-minamoto-chiyo-build-guide.html",1,720,Kind::Profiles},
    {"ldplayer","blog/azur-promilia-tushan-xiaoyu-build-guide.html",1,720,Kind::Profiles},
    {"ldplayer","blog/azur-promilia-team-building-guide.html",1,720,Kind::Profiles},
    {"ldplayer","blog/azur-promilia-kibo-guide.html",1,720,Kind::Profiles},
    {"ldplayer","blog/azur-promilia-kibo-tier-list.html",1,720,Kind::Profiles},
    {"ldplayer","blog/azur-promilia-beginner-guide.html",1,720,Kind::Profiles},
    {"ldplayer","blog/azur-promilia-tier-list.html",1,720,Kind::Profiles},
    {"ldplayer","blog/azur-promilia-reroll-guide.html",1,720,Kind::Profiles},
    {"ldplayer","blog/azur-promilia-code.html",1,720,Kind::Profiles},
    {"archive","probability?topic=capture",1,360,Kind::Feature,"tools"},
    {"archive","probability?topic=eggs",1,360,Kind::Feature,"tools"},
    {"archive","probability?topic=factors",1,360,Kind::Feature,"tools"},
    {"archive","probability?topic=labor",1,360,Kind::Feature,"tools"},
    {"archive","probability?topic=mount",1,360,Kind::Feature,"tools"},
    {"archive","probability?topic=echo",1,360,Kind::Feature,"tools"},
    {"archive","probability?topic=forge",1,360,Kind::Feature,"tools"},
    {"archive","probability?topic=gacha",1,360,Kind::Feature,"tools"},
    {"dex","tools/kibo-stats/",1,480,Kind::Feature,"tools"},
    {"dex","ja/tools/kibo-stats/",1,480,Kind::Feature,"tools"},
    {"dex","zh-tw/tools/kibo-stats/",1,480,Kind::Feature,"tools"},
    {"dex","tools/breeding/",1,480,Kind::Feature,"tools"},
    {"dex","ja/tools/breeding/",1,480,Kind::Feature,"tools"},
    {"dex","zh-tw/tools/breeding/",1,480,Kind::Feature,"tools"},
    {"hub","zh-cn/tools/elemental-marks/",1,480,Kind::Feature,"tools"},
    {"hub","zh-tw/tools/elemental-marks/",1,480,Kind::Feature,"tools"},
    {"hub","ja/tools/elemental-marks/",1,480,Kind::Feature,"tools"},
    {"hub","en/tools/elemental-marks/",1,480,Kind::Feature,"tools"},
    {"hub","zh-cn/tools/element-matchups/",1,480,Kind::Feature,"tools"},
    {"dex","zh-tw/guides/daily-weekly-checklist/",1,480,Kind::Feature,"guides"},
    {"dex","ja/guides/daily-weekly-checklist/",1,480,Kind::Feature,"guides"},
    {"dex","guides/daily-weekly-checklist/",1,480,Kind::Feature,"guides"},
    {"dex","ko/guides/daily-weekly-checklist/",1,480,Kind::Feature,"guides"},
    {"dex","fr/guides/daily-weekly-checklist/",1,480,Kind::Feature,"guides"},
    {"dex","es/guides/daily-weekly-checklist/",1,480,Kind::Feature,"guides"},
    {"dex","pt/guides/daily-weekly-checklist/",1,480,Kind::Feature,"guides"},
    {"dex","id/guides/daily-weekly-checklist/",1,480,Kind::Feature,"guides"},
    {"dex","vi/guides/daily-weekly-checklist/",1,480,Kind::Feature,"guides"},
    {"tools","daily-planner/",1,480,Kind::Feature,"tools"},
    {"ale","azur-promilia/tools/daily-weekly-checker",1,480,Kind::Feature,"tools"},
    {"ale",station::Page,1,480,Kind::Feature,"tools"},
    {"azupuro","iv/",1,480,Kind::Feature,"tools"},
};

inline constexpr const Site* Find(View key) {
    for (const auto& site:sites) if (site.key==key) return &site;
    return nullptr;
}
inline Text Address(const Feed& feed) { return Text(Find(feed.site)->origin)+Text(feed.path); }
inline constexpr bool HasFeed(View key) {
    for (const auto& feed:feeds) if (feed.site==key && Primary(feed)) return true;
    return false;
}
static_assert([]{
    for (const auto& feed:feeds) if (!Find(feed.site) || !feed.minimum || feed.minutes<30) return false;
    return true;
}());

inline constexpr View languages[]{"zh","tw","ja","en","ko","fr","es","pt","id","vi"};
inline constexpr View topics[]{"guides","kibo","hero","team","gear","anima","egg","factor",
    "home","item","food","stage","field","achieve","reading","codes","news","tools","vehicle"};
struct ShelfSection {
    View key,zh,tw,ja,parent;
    View Module() const { return parent.empty()?key:parent; }
};
inline constexpr ShelfSection shelfSections[]{
    {"pet","奇波","奇波","キボ",""},
    {"items","物品","物品","アイテム",""},
    {"home","家园","家園","ホーム",""},
    {"food","料理","料理","料理",""},
    {"hero","角色","角色","キャラ",""},
    {"equipment","装备","裝備","装備",""},
    {"soulessence","灵子","靈子","アニマ",""},
    {"vehicle","载具","載具","乗り物",""},
    {"dungeon","副本","副本","ダンジョン",""},
    {"abyss","日渡尘影","日渡塵影","日渡塵影",""},
    {"kiboduel","奇波对决","奇波對決","キボ対決",""},
    {"enemy","敌人","敵人","敵",""},
    {"guide","操作教学","操作教學","操作ガイド",""},
    {"task","剧情与任务","劇情與任務","物語・任務",""},
    {"reading","阅读物","閱讀物","書籍",""},
    {"achievement","成就","成就","実績",""},
    {"orders","家园订单","家園訂單","注文","home"},
    {"products","家园产品","家園產品","製品","home"},
    {"seeds","种子","種子","種","home"},
    {"levels","家园等级","家園等級","ホームレベル","home"},
    {"facilities","家园设施","家園設施","ホーム施設","home"},
    {"technology","家园科技","家園科技","技術","home"},
    {"gather","采集建筑","採集建築","採集施設","home"},
    {"resources","家园资源","家園資源","資源","home"},
    {"room","宿舍家具","宿舍家具","寮の家具","home"},
    {"objects","家园物件","家園物件","オブジェクト","home"},
    {"shops","家园商店","家園商店","ホームショップ","home"},
    {"saddles","奇波鞍具","奇波鞍具","キボの鞍","items"},
    {"eggs","奇波蛋","奇波蛋","キボの卵","items"},
    {"wallet","货币","貨幣","通貨","items"},
    {"bag","道具","道具","道具","items"},
    {"quest","任务道具","任務道具","任務アイテム","items"},
    {"tools","采集工具","採集工具","採集道具","items"},
    {"photo","头像","頭像","アイコン","items"},
    {"frame","头像框","頭像框","フレーム","items"},
    {"dress","角色装扮","角色裝扮","キャラ衣装","items"},
    {"skin","奇波装扮","奇波裝扮","キボ衣装","items"},
    {"stand","立牌","立牌","スタンド","items"},
    {"dorm","宿舍","宿舍","寮","items"},
    {"crisis","危机战役","危機戰役","危機戦役","dungeon"},
    {"entrust","委托","委託","依頼","dungeon"},
    {"material","武备获取","武備獲取","装備獲得","dungeon"},
    {"boss","首领挑战","首領挑戰","ボス挑戦","dungeon"},
    {"basic","基础材料","基礎材料","基礎素材","dungeon"},
};
inline constexpr const ShelfSection* ShelfByKey(View key) {
    for (auto& s:shelfSections) if (s.key==key) return &s;
    return nullptr;
}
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
    Text image{};
    bool retained{};
    bool operator==(const Note&) const = default;
};
// Stage costs belong to one publisher edition. Numeric keys are those of
// its public materials directory, never player IDs. Display names are not keys.
struct Training {
    using Cost=std::array<int,4>; // stage, material, gifts (incl. nodes), promotion
    std::map<int,Text> items;
    std::map<Text,std::vector<Cost>,std::less<>> routes;
    bool operator==(const Training&) const = default;
};
inline bool Curriculum(const Feed& feed) {
    return feed.site=="ale" && feed.path.ends_with("/character-progression-lookup");
}
inline int Disclosure(const Feed& f) {
    return f.site=="archive" && f.kind==Kind::Feature && f.path.starts_with("probability?topic=")?
        odds::Index(f.path):-1;
}
inline bool VitalTool(const Feed& f) {
    return f.kind==Kind::Feature && f.site=="azupuro" && f.path=="iv/";
}
inline bool StationTool(const Feed& f) {
    return f.kind==Kind::Feature && f.site=="ale" && f.path==station::Page;
}
inline int RoutineTool(const Feed& f) {
    return f.kind==Kind::Feature?routine::Index(f.site,f.path):-1;
}
inline int MarkTool(const Feed& f) {
    return f.site=="hub" && f.kind==Kind::Feature?marks::Section(f.path):-1;
}
inline int PetTool(const Feed& f) {
    return f.site=="dex" && f.kind==Kind::Feature?petlab::Tool(f.path):-1;
}
struct Edition {
    evidence::Edition game;
    int package{};   // data baseline; game.resource is the publisher's verification watermark
    std::shared_ptr<const petlab::Source> laboratory;
    std::shared_ptr<const vitals::Data> assessment;
    Training training;
    std::shared_ptr<const odds::Page> release;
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
    std::int64_t retryAfter{};
    std::shared_ptr<const Edition> reference{};
};
struct Matches;
namespace facts {struct Bundle;}
struct Book {
    std::array<Status,std::size(feeds)> parts;
    std::shared_ptr<const facts::Bundle> guides{};
};

inline std::int64_t Due(const Feed& feed,const Status& status) {
    if (!status.attempted) return 0;
    const int minutes=status.failures ? std::min(720,15 << std::min(6,status.failures-1)) : feed.minutes;
    return std::max(status.retryAfter,status.attempted+minutes*60);
}
inline std::int64_t Next(const Book& book) {
    std::int64_t due=Due(feeds[0],book.parts[0]);
    for (std::size_t i=1;i<book.parts.size();++i) due=std::min(due,Due(feeds[i],book.parts[i]));
    return due;
}
} // namespace kibo::web::sources
