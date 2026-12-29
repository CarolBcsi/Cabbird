#pragma once
#include "atlas_tactics.hpp"

namespace kibo::web::tactics::read {
using Cells=std::vector<View>;
using Series=std::vector<Page>;

// Only the visible list and card markup from the approved public pages is
// examined. The worker never follows a discovered link or executes script.
inline Cells Pieces(View s,View begin,View end,std::size_t max=128) {
    Cells result;
    while (true) {
        auto a=s.find(begin);
        if (a==s.npos) break;
        auto b=s.find(end,a+begin.size());
        if (b==s.npos || result.size()>=max) return {};
        result.push_back(s.substr(a,b-a));
        s.remove_prefix(b+end.size());
    }
    return result;
}
inline Cells Split(View s,View token) {
    Cells result;
    while (result.size()<40) {
        auto n=s.find(token);
        result.push_back(s.substr(0,n));
        if (n==s.npos) break;
        s.remove_prefix(n+token.size());
    }
    return result;
}
inline Text Trim(Text s) {
    const auto b=s.find_first_not_of(" \n\t\r");
    if (b==s.npos) return {};
    return s.substr(b,s.find_last_not_of(" \n\t\r")-b+1);
}
template<class Handler>
void Tables(View doc,Handler handle) {
    if (!doc.ends_with("</html>") && doc.find("</html>")==View::npos) return;
    auto body=doc.find("<h1");
    if (body!=doc.npos) doc.remove_prefix(body);
    std::size_t index{};
    for (auto table:Pieces(doc,"<table","</table>",180)) {
        auto pos=static_cast<std::size_t>(table.data()-doc.data());
        auto prev=doc.substr(0,pos);
        auto headingBefore=[&](View begin,View end) {
            auto n=prev.rfind(begin);
            if (n==prev.npos) return Text{};
            auto v=prev.substr(n);
            auto last=v.find(end);
            return last>1600 ? Text{}:TextOnly(v.substr(0,last));
        };
        Text heading=headingBefore("<h2","</h2>"),caption=headingBefore("<strong","</strong>");
        Cells heads;
        for (auto row:Pieces(table,"<tr","</tr>",4096)) {
            auto cells=Pieces(row,"<td","</td>",36);
            if (cells.empty()) {heads=Pieces(row,"<th","</th>",36);continue;}
            if (row.size()<=32768) handle(index,heading,caption,heads,cells);
        }
        ++index;
    }
}
inline void Append(Ids& out,int id) {
    if (id && std::find(out.begin(),out.end(),id)==out.end()) out.push_back(id);
}
inline Ids Images(View body,bool pet) {
    Ids out;
    const View path=pet?"/media/kibo/":"/media/char/";
    while (true) {
        auto i=body.find(path);
        if (i==body.npos) break;
        body.remove_prefix(i+path.size());
        auto dot=body.find(".webp");
        if (dot!=6) continue;
        auto id=Positive(body.substr(0,dot));
        if (pet?Kibo(id):Hero(id)) Append(out,id);
    }
    return out;
}
struct Index {
    using Names=std::map<Text,int,std::less<>>;
    Names heroes,pets,heroSlug,petSlug;
    static void Bind(Names& n,View name,int id) {
        if (name.empty() || !id) return;
        auto [at,newly]=n.try_emplace(Text(name),id);
        if (!newly && at->second!=id) at->second=0;
    }
    static int Lookup(const Names& n,View key) {
        auto it=n.find(key);
        return it!=n.end()?it->second:0;
    }
    explicit Index(const heroes::Book& cast,const atlas::Pets& animals) {
        // Same display names, different working skills. The four Yuanaruru
        // articles explicitly cite their respective public archive pet IDs.
        petSlug={{"miaoji",500023},{"miaoji-special",500297},{"caiji",500024},{"caiji-special",500298}};
        for (const auto& role:heroes::List(cast,false,"zh-CN",{},"cn")) {
            auto id=role.id==199002?199001:role.id;
            for (auto language:library::languages) Bind(heroes,heroes::detail::Name(cast,role.id,language,"cn"),id);
            for (auto& g:cast.sources) if (g && g->rows.contains(role.id)) Bind(heroes,g->rows.at(role.id).name,id);
        }
        for (const auto& a:atlas::All(animals,"cn")) if (a.listed) {
            for (const auto& v:atlas::Aliases(animals,a.id)) Bind(pets,v.name,a.id);
            for (auto language:library::languages) Bind(pets,atlas::Title(animals,a,"cn",language),a.id);
        }
    }
    void Register(const Chapter& c) {
        for (auto& [id,key]:c.characters) Bind(heroSlug,key,id);
        for (auto& [id,key]:c.kibo) Bind(petSlug,key,id);
    }
    int Who(View title) const {return Lookup(heroes,title);}
    Ids Find(View s,bool pet) const {
        Ids out;
        const auto path=pet ? "/kibo/" : "/characters/";
        for (auto link:Pieces(s,"<a ","</a>")) {
            auto slug=Between(link,path,"/");
            if (!Slug(slug)) continue;
            auto id=Lookup(pet?petSlug:heroSlug,slug);
            if (!id) id=Lookup(pet?pets:heroes,TextOnly(link));
            Append(out,id);
        }
        return out;
    }
    void Catalog(Chapter& c,View html,bool pet,bool dex) {
        std::map<int,Text> items;
        Names names;
        // The public directory initially paints only 48 entries. Its inert
        // JSON list describes the other pages of the same interactive UI.
        if (dex && pet) {
            auto payload=Between(html,R"doc(<script id="kibo-hub-data" type="application/json">)doc","</script>");
            auto rows=Json::parse(payload,nullptr,false);
            if (rows.is_array() && rows.size()<=4096) {
                for (const auto& r:rows) try {
                    int id=atlas::detail::Number(r.at("id"));
                    auto path=atlas::detail::String(r.at("href"));
                    auto slug=Between(path,"/kibo/","/");
                    if (!Kibo(id) || !Slug(slug) || (path!="/kibo/"+slug+"/" && path!="/ja/kibo/"+slug+"/" && path!="/zh-tw/kibo/"+slug+"/")) continue;
                    items.emplace(id,slug);
                    Bind(names,atlas::detail::String(r.at("name")),id);
                } catch (const Json::exception&) {}
            }
        }
        Tables(html,[&](auto,const auto&,const auto&,const auto&,const Cells& row) {
            auto col=pet && dex ? 1u:0u;
            if (row.size()<4) return;
            auto slug=Between(row[col],pet?"/kibo/":"/characters/","/");
            if (!Slug(slug)) return;
            int id=0;
            if (dex) {
                auto numbers=Images(row[col],pet);
                if (numbers.size()==1) id=numbers[0];
            } else {
                id=Lookup(pet?petSlug:heroSlug,slug);
                if (!id) id=Lookup(pet?pets:heroes,TextOnly(row[col]));
                if (!id && !pet) id=Who(TextOnly(row[1]));
            }
            if (!id) return;
            items.emplace(id,slug);
            auto links=Pieces(row[col],"<a ","</a>");
            if (!links.empty()) Bind(names,TextOnly(links.front()),id);
        });
        auto& dest=pet?c.kibo:c.characters;
        if (items.size()>=(pet?175u:18u) && items.size()+4>=dest.size()) {
            dest=std::move(items);
            for (auto& [name,id]:names) Bind(pet?pets:heroes,name,id);
        }
    }
};
inline void Credit(Page& p,View by) {
    auto name=TextOnly(by);
    auto start=name.find("（");
    p.credit=Trim(name.substr(0,start));
    if (start!=name.npos) p.condition=Trim(name.substr(start));
    auto id=Between(by,"https://www.bilibili.com/video/","/");
    if (Video(id)) p.video=id;
}
inline void Store(Series& items,Page p) {
    if (Sane(p)) items.push_back(std::move(p));
}
inline void Install(Chapter& c,View key,Series lines,std::size_t minimum) {
    auto same=[&](auto& p){return p.article==key;};
    auto old=static_cast<std::size_t>(std::count_if(c.pages.begin(),c.pages.end(),same));
    if (lines.size()<minimum || lines.size()*5<old*4 || lines.size()>4096) return;
    std::erase_if(c.pages,same);
    c.pages.insert(c.pages.end(),std::make_move_iterator(lines.begin()),std::make_move_iterator(lines.end()));
}

inline Series Community(const Index& index,View key,View body) {
    Series out;
    Tables(body,[&](auto,auto& heading,const auto&,auto& heads,const Cells& row) {
        if (heads.size()!=row.size()) return;
        Page p;
        p.article=key;
        if (key=="teams" && row.size()==4) {
            if (heads[3].find("奇波")==View::npos || row[0].size()>2000) return;
            p.topic=Squad;
            Credit(p,row[0]);
            Append(p.people[0],index.Who(heading));
            p.people[1]=index.Find(row[1],false);p.people[2]=index.Find(row[2],false);
            if (p.people[1].empty() || p.people[2].empty()) return;
            auto groups=Split(row[3],"；");
            if (groups.size()==3) {
                for (int i=0;i<3;++i) {
                    p.pets[i]=index.Find(groups[i],true);
                    p.fields[i+3]=TextOnly(groups[i]);
                }
            } else {
                p.shared=index.Find(row[3],true);
                if (TextOnly(row[3])!="—") p.fields[0]=TextOnly(row[3]);
            }
            // Keep the source's alternatives and qualifiers visible, even
            // when a new name has no unambiguous ID in the other indexes.
            p.fields[1]=TextOnly(row[1]);p.fields[2]=TextOnly(row[2]);
        } else if (key=="builds" && row.size()==7) {
            if (heads[6].find("武器")==View::npos) return;
            p.topic=Outfit;
            Credit(p,row[0]);
            Append(p.people[0],index.Who(heading));
            for (int i=0;i<6;++i) p.fields[i]=TextOnly(row[i+1]);
        } else if (key=="work" && row.size()==5 && row[0].find("/kibo/")!=View::npos) {
            p.topic=Job;
            p.shared=index.Find(row[0],true);
            if (p.shared.empty()) return;
            p.fields[0]=heading;p.fields[1]=TextOnly(row[3]);p.fields[2]=TextOnly(row[4]);
        } else if (key=="housing" && row.size()>=2 && row.size()<=4) {
            if (row.size()==4 && TextOnly(row[2]).starts_with("T")) {
                p.topic=Facility;
                p.fields[0]=TextOnly(row[1]);p.fields[1]=TextOnly(row[2]);p.fields[2]=TextOnly(row[0]);
                p.credit=Between(heads[2],"（","）");
            } else {
                auto column=row.size()==4?2u:1u;
                if (row[column].find("/kibo/")==View::npos) return;
                p.topic=Staff;
                p.credit=Between(heads[column],"（","）");
                p.condition=column==2?"facility":"job";
                p.fields[0]=TextOnly(row[column-1]);
                for (std::size_t j=column;j<row.size();++j) {
                    p.pets[j-column]=index.Find(row[j],true);
                    p.fields[1+j-column]=TextOnly(row[j]);
                }
            }
        } else return;
        Store(out,std::move(p));
    });
    return out;
}

inline Text FactorNames(Text line) {
    // Keep the suggested factor names and ordering; the matching atlas
    // entry supplies the stats at each tier, not a rewritten recommendation.
    Text out;
    for (std::size_t i=0;i<line.size();) {
        auto v=View(line).substr(i);
        const bool wide=v.starts_with("（");
        if (wide || v.starts_with('(')) {
            const View end=wide ? "）":")";
            auto n=v.find(end);
            if (n!=View::npos) {
                i+=n+end.size();
                if (!out.empty() && out.back()==' ') out.pop_back();
                continue;
            }
        }
        out+=line[i++];
    }
    return Trim(out);
}
inline Series Dex(const Index& index,View key,View body) {
    Series out;
    Tables(body,[&](std::size_t no,auto&,auto& caption,auto& heads,const Cells& row) {
        if (heads.size()!=row.size()) return;
        Page p;
        p.article=key;
        p.credit="PromiliaDex";
        if (key=="character-kibo-partners" && row.size()==6) {
            p.topic=Affiliate;
            p.people[0]=Images(row[0],false);p.pets[0]=Images(row[1],true);
            if (p.pets[0].empty()) p.pets[0]=index.Find(row[1],true);
            if (p.people[0].size()!=1 || p.pets[0].size()>1) return;
            if (p.pets[0].empty()) p.fields[1]=TextOnly(row[1]);
            p.fields[0]=TextOnly(row[4]);
        } else if (key=="character-builds-guide" && row.size()==7) {
            p.topic=Outfit;
            Append(p.people[0],index.Who(Trim(caption.substr(0,caption.find("—")))));
            p.condition=TextOnly(row[0]);
            for (int i=0;i<6;++i) {
                static constexpr int order[]={6,2,3,4,5,1};
                p.fields[i]=TextOnly(row[order[i]]);
            }
        } else if (key=="homestead-kibo-jobs" && row.size()>=5 && no==0) {
            p.topic=Staff;
            p.condition="job";
            p.pets[0]=Images(row[1],true);p.pets[1]=Images(row[4],true);
            p.fields[0]=TextOnly(row[0]);p.fields[1]=TextOnly(row[1]);p.fields[2]=TextOnly(row[4]);
            p.fields[3]=TextOnly(row[2]);
        } else if (key=="kibo-breeding-dna-guide" && no<2 && (row.size()==3 || row.size()==2)) {
            p.topic=Breeding;
            p.fields[0]=TextOnly(row[0]);p.fields[1]=FactorNames(TextOnly(row[1]));
            if (row.size()==3) {
                p.fields[2]=FactorNames(TextOnly(row[2]));
                // These prose clauses express a separate suggestion for
                // healing. Keep only the two factor names from each edition.
                if (p.fields[2].starts_with("屬性因子；") && p.fields[2].ends_with("友好")) p.fields[2]="屬性因子、友好";
                else if (p.fields[2].starts_with("属性因子。友好")) p.fields[2]="属性因子、友好";
                else if (p.fields[2].starts_with("element factor; Friendly ")) p.fields[2]="element factor, Friendly";
            }
            else p.condition="shining";
        } else if (key=="kibo-evolution-list" && row.size()==5 && no==1) {
            p.topic=Evolve;
            p.pets[0]=Images(row[0],true);p.pets[1]=Images(row[1],true);
            if (p.pets[0].size()!=1 || p.pets[1].size()!=1) return;
            p.fields[0]=TextOnly(row[3]);p.fields[1]=TextOnly(row[4]);
        } else if (row.size()>=3 && std::find(squadGuides.begin(),squadGuides.end(),key)!=squadGuides.end()) {
            p.topic=Squad;
            const bool general=key=="team-comps-guide";
            auto col=general || key=="morwyn-teams" || key=="minamoto-chiyo-teams" ? 1u:0u;
            if (no!=(key=="ruby-teams"?1u:0u)) return;
            auto seats=Split(row[col],row[col].find("＋")==View::npos ? "+" : "＋");
            if (seats.size()!=3) return;
            for (int i=0;i<3;++i) {
                p.people[i]=Images(seats[i],false);
                p.pets[i]=Images(seats[i],true);
                if (p.people[i].empty()) p.fields[i]=TextOnly(seats[i]);
            }
            if (col) p.condition=TextOnly(row[0]);
            if (general && row.size()>=4) {
                p.shared=Images(row[2],true);
                p.fields[0]=TextOnly(row[2]);p.fields[3]=TextOnly(row[3]);
            }
        } else return;
        Store(out,std::move(p));
    });
    return out;
}

inline void Guides(Chapter& c,View doc,std::size_t edition) {
    if (doc.find("</html>")==doc.npos) return;
    const Text start="/"+Text(library::editions.at(edition))+"/guides/";
    std::map<Text,Text> topics;
    for (auto item:Pieces(doc,"<a class=\"card-title\" ","</a>",640)) {
        auto link=Between(item,"href=\"","\"");
        if (!link.starts_with(start) || !link.ends_with('/') || link.size()<=start.size()+1) continue;
        auto key=link.substr(start.size(),link.size()-start.size()-1);
        if (!Slug(key)) continue;
        auto title=TextOnly(Between(item,"<span>","</span>"));
        if (!title.empty() && Plain(title,310)) topics.emplace(std::move(key),std::move(title));
    }
    if (topics.size()>=15 && topics.size()>=c.hub.size()) c.hub=std::move(topics);
}

inline void Articles(Chapter& c,View doc,bool dex) {
    std::map<Text,Text> articles;
    if (doc.find("</html>")==View::npos) return;
    for (auto item:Pieces(doc,"<a ","</a>",5000)) {
        auto link=Between(item,"href=\"","\"");
        if (link.empty() || !link.starts_with('/') || !link.ends_with('/')) continue;
        auto key=Between(link,dex ? "/guides/" : "/systems/","/");
        if (!Slug(key)) continue;
        auto label=item;
        if (dex) {
            auto head=item.find("<strong ");
            const bool feature=head==item.npos;
            if (feature) head=item.find("<h3 class=\"mega-card-title\">");
            if (head==item.npos) continue;
            auto end=item.find(feature?"</h3>":"</strong>",head);
            if (end==item.npos) continue;
            label=item.substr(head,end-head);
        }
        auto title=TextOnly(label);
        if (!title.empty() && Plain(title,310)) articles.emplace(std::move(key),std::move(title));
    }
    if (articles.size()>=(dex?32u:15u) && articles.size()>=c.articles.size()) c.articles=std::move(articles);
}
template<class Fetcher>
void Refresh(Book& b,const heroes::Book& cast,const atlas::Pets& pets,Fetcher& fetch,std::stop_token stop) {
    for (int i:{0,2,1,3,4}) {
        if (stop.stop_requested()) return;
        Index index(cast,pets);
        auto& old=b.shelves[i];
        auto next=old?std::make_shared<Chapter>(*old):std::make_shared<Chapter>();
        if (i==1 && b.shelves[0]) index.Register(*b.shelves[0]);
        if (i>1) index.petSlug.clear();
        const bool dex=i>1;
        auto read=[&](const Text& url) {
            if (stop.stop_requested()) return Text{};
            return fetch(url.c_str(),10000L,2*1024*1024);
        };
        for (bool pet:{false,true}) {
            auto html=read(Text(base[i])+(pet?"kibo/":"characters/"));
            index.Catalog(*next,html,pet,dex);
        }
        index.Register(*next);
        if (dex) {
            Articles(*next,read(Text(base[i])+"guides/"),true);
            auto load=[&](View key,std::size_t floor) {
                if (stop.stop_requested() || (!next->articles.empty() && !next->articles.contains(Text(key)))) return;
                auto html=read(Article(i,key));
                Install(*next,key,Dex(index,key,html),floor);
            };
            for (auto key:squadGuides) load(key,2);
            load("character-kibo-partners",10);
            load("character-builds-guide",40);
            load("kibo-breeding-dna-guide",5);
            load("homestead-kibo-jobs",6);
            load("kibo-evolution-list",6);
        } else {
            for (auto [key,floor]:{std::pair{"teams",90u},{"builds",80u},{"housing",20u},{"work",150u}}) {
                if (stop.stop_requested()) return;
                auto html=read(Article(i,key));
                if (key==View("teams")) Articles(*next,html,false);
                Install(*next,key,Community(index,key,html),floor);
            }
        }
        if (stop.stop_requested()) return;
        if (i<4) Guides(*next,read(Hub(i)),i);
        if (stop.stop_requested()) return;
        if (Sane(*next) && (!next->pages.empty() || !next->articles.empty() || !next->hub.empty()))
            old=std::move(next);
    }
}
} // namespace kibo::web::tactics::read
