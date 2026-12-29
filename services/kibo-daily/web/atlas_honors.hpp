#pragma once

#include "atlas_growth.hpp"
#include <set>

namespace kibo::web::honors {
using library::Text;
using library::View;
using library::Json;
using library::detail::Positive;
using library::detail::Plain;

inline constexpr std::array<View,3> links{
    "https://yuanaruru.com/azur-promilia-wiki/zh-cn/systems/achievements/",
    "https://yuanaruru.com/azur-promilia-wiki/systems/achievements/",
    "https://hideoutguides.com/games/azur-promilia/achievements"
};
inline constexpr View archive="https://promilia.wiki/achievement";
inline constexpr View archiveJP="https://promilia.wiki/ja/achievement";
struct Edition {
    std::map<int,growth::Badge> badges;
    std::map<int,Text> rewards;
};
struct Book {
    std::array<std::shared_ptr<const Edition>,3> guides;
    int archived{};
};
struct Record {
    Text title,goal,group,category;
    int points{};
};

inline bool Sane(const Edition& guide) {
    if (guide.badges.size()<350 || guide.badges.size()>4096 ||
        guide.rewards.size()<12 || guide.rewards.size()>128) return false;
    for (auto& [id,r]:guide.badges)
        if (id<1 || id>999999999 || r.points<1 || r.points>1000 ||
            r.name.empty() || !Plain(r.name,280) || r.objective.empty() || !Plain(r.objective,490) ||
            !Plain(r.group,210) || !Plain(r.category,180)) return false;
    for (auto& [pt,r]:guide.rewards)
        if (pt<1 || pt>100000 || r.empty() || !Plain(r,420)) return false;
    return true;
}
inline Json Save(const Book& book) {
    auto j=Json::array({book.archived});
    for (auto& g:book.guides)
        j.push_back(g ? Json::array({g->badges,g->rewards}) : Json(nullptr));
    return j;
}
inline void Restore(Book& book,const Json& j) {
    if (!j.is_array() || j.size()!=4) return;
    auto n=atlas::detail::Number(j.at(0),4096);
    if (n>0) book.archived=n;
    for (unsigned i=0;i<book.guides.size();++i) try {
        auto& raw=j.at(i+1);
        if (!raw.is_array() || raw.size()!=2) continue;
        auto e=std::make_shared<Edition>();
        raw.at(0).get_to(e->badges);raw.at(1).get_to(e->rewards);
        if (Sane(*e)) book.guides[i]=std::move(e);
    } catch (const Json::exception&) {}
}

inline Text TextOnly(View html) {
    if (html.size()>16384) return {};
    Text out;
    bool tag=false;
    for (const auto c:html) {
        if (c=='<') tag=true;
        else if (c=='>') tag=false;
        else if (!tag && c!='\n' && c!='\r' && c!='\t') out+=c;
    }
    while (!out.empty() && out.back()==' ') out.pop_back();
    auto start=out.find_first_not_of(' ');
    return start==out.npos ? "" : atlas::detail::Decode(View(out).substr(start));
}

inline std::vector<Record> Read(View html,Edition& result,bool en) {
    std::vector<Record> rows;
    Text category,group;
    if (html.size()>1536*1024 || html.find("</html>")==html.npos) return {};
    for (;;) {
        auto begin=html.find("<table");
        if (begin==html.npos) break;
        auto heading=[&](View tag,View end,Text& field) {
            auto i=html.rfind(tag,begin);
            if (i==html.npos) return;
            auto j=html.find(end,i);
            if (j<begin) field=TextOnly(html.substr(i,j-i));
        };
        heading("<h2","</h2>",category);
        heading("<h3","</h3>",group);
        if (en) {
            const auto at=group.find_last_not_of("0123456789 ");
            if (at!=group.npos) group.resize(at+1);
        }
        auto end=html.find("</table>",begin);
        if (end==html.npos) return {};
        auto table=html.substr(begin,end-begin);
        html.remove_prefix(end+8);
        for (;;) {
            auto row=table.find("<tr");
            if (row==table.npos) break;
            auto finish=table.find("</tr>",row);
            if (finish==table.npos) return {};
            auto tr=table.substr(row,finish-row);
            table.remove_prefix(finish+5);
            std::vector<Text> cells;
            while (cells.size()<5) {
                auto start=tr.find("<td");
                if (start==tr.npos) break;
                auto stop=tr.find("</td>",start);
                if (stop==tr.npos) return {};
                cells.push_back(TextOnly(tr.substr(start,stop-start)));
                tr.remove_prefix(stop+5);
            }
            if (cells.size()==3) {
                if (rows.size()>4096 || !Positive(cells[2])) return {};
                rows.push_back({cells[0],cells[1],group,category,Positive(cells[2])});
            } else if (cells.size()==2) {
                std::erase(cells[0],',');
                const int n=Positive(View(cells[0]).substr(0,cells[0].find_first_not_of("0123456789")));
                if (n>0) result.rewards.emplace(n,cells[1]);
            }
        }
    }
    return rows;
}

// Match the Chinese guide by an unambiguous achievement name and points.
// The two language editions of this guide share one article and group order.
// The independent English page supplies actual record IDs in its table keys.
inline std::vector<int> Keys(View html) {
    constexpr View marker=R"id(\"tr\",\")id";
    std::vector<int> keys;
    for (;;) {
        const auto first=html.find(marker);
        if (first==html.npos) break;
        html.remove_prefix(first+marker.size());
        auto n=html.find('\\');
        if (n!=7) continue;
        if (int id=Positive(html.substr(0,n))) keys.push_back(id);
    }
    return keys;
}

template<class Fetcher>
void Refresh(Book& book,const growth::Book& growth,Fetcher& fetch,std::stop_token stop) {
    if (stop.stop_requested()) return;
    const auto summary=fetch(archive.data(),8500L,512*1024);
    const int total=Positive(library::detail::Between(summary,"<b class=\"tnum\">","</b><span>条收录"));
    if (total>300 && total<=4096) book.archived=total;
    std::vector<Record> zh;
    std::vector<int> zhKeys;
    std::map<Text,int,std::less<>> ids;
    if (growth.volumes[0]) {
        for (auto& [id,b]:growth.volumes[0]->badges) {
            auto [it,ok]=ids.emplace(b.name,id);
            if (!ok) it->second=0;
        }
    }
    for (std::size_t locale=0;locale<links.size();++locale) {
        if (stop.stop_requested()) return;
        const auto html=fetch(links[locale].data(),9000L,1536*1024);
        if (html.empty()) continue;
        auto next=std::make_shared<Edition>();
        auto rows=Read(html,*next,locale==2);
        if (rows.size()<350) continue;
        std::vector<int> keys;
        if (locale==0) {
            for (auto& row:rows) {
                auto found=ids.find(row.title);
                keys.push_back(found==ids.end() ? 0 : found->second);
            }
            zh=rows;zhKeys=keys;
        } else {
            if (rows.size()!=zh.size()) continue;
            bool aligned=true;
            for (std::size_t i=0;i<rows.size();++i) {
                if (rows[i].points!=zh[i].points || (i && (rows[i].group==rows[i-1].group)!=(zh[i].group==zh[i-1].group))) {
                    aligned=false;
                    break;
                }
            }
            if (!aligned) continue;
            keys=zhKeys;
            if (locale==2) {
                // Server-streamed element keys are not in display order.
                // Match visible table groups and scores first, then verify
                // membership in the English edition without zipping its keys.
                auto evidence=Keys(html);
                std::sort(evidence.begin(),evidence.end());
                if (evidence.size()!=keys.size()) continue;
                for (auto& id:keys) if (!std::binary_search(evidence.begin(),evidence.end(),id)) id=0;
            }
        }
        if (rows.size()!=keys.size()) continue;
        for (std::size_t i=0;i<rows.size();++i) {
            const auto& r=rows[i];
            auto id=keys[i];
            if (id<=0) continue;
            if (auto& v=growth.volumes[0];v && v->badges.contains(id) && v->badges.at(id).points!=r.points) continue;
            next->badges.emplace(id,growth::Badge{r.title,r.goal,r.group,r.category,r.points});
        }
        if (Sane(*next) && next->badges.size()+12>=rows.size() &&
            (!book.guides[locale] || book.guides[locale]->badges.size()<=next->badges.size()+3))
            book.guides[locale]=std::move(next);
    }
}
} // namespace kibo::web::honors
