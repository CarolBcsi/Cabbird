#pragma once

#include "atlas_evidence_read.hpp"
#include "atlas_rosters.hpp"
#include "atlas_library.hpp"

namespace kibo::web::sources {

namespace notes {
using library::detail::Between;
using library::detail::Plain;
using library::detail::TextOnly;
using library::detail::Fact;

inline bool Image(View key,View address) {
    if (address.empty()) return true;
    if (key=="bwiki") {
        if (!Starts(address,"https://patchwiki.biligame.com/images/ap/thumb/") || !address.ends_with(".png")) return false;
    } else if (key=="archive") {
        if (Starts(address,"https://promilia.wiki/api/media/v1/"))
            return address.size()==64 && address.find_first_not_of("0123456789abcdef")==View::npos;
        if (Starts(address,"https://promilia.wiki/cn-35102511/"))
            return SafePath("image",address) && address.ends_with(".png") &&
                (address.find("extra/tex_icon_hero_m_")!=View::npos || address.find("vehicle/tex_icon_vehicle_item_")!=View::npos);
        if (!Starts(address,"https://promilia.wiki/media/") || !address.ends_with(".webp") ||
            !(address.starts_with("catalog-thumbs/") || address.starts_with("hero-avatars-fixed/") ||
              address.starts_with("obt-cn-"))) return false;
    } else return false;
    return address.size()<=225 && SafePath("image",address);
}
inline bool LabFeed(const Feed& feed) { return feed.site=="hohzuki" && feed.kind==Kind::Profiles; }
// Each group has a title, a header and at least one complete row. Check both
// the incoming response and the stored copy before it becomes readable.
inline bool LabFormat(const Feed& feed,const Note& note) {
    if (feed.path=="azurpromilia-team-builder/") {
        if (note.fields.size()<6 || note.fields.size()>32) return false;
        std::set<int> leads;
        for (auto& [key,line]:note.fields) {
            LabParty party;
            if (key!="squad" || !ReadParty(line,party) || !leads.insert(party.ids[0]).second) return false;
        }
        return true;
    }
    int columns=0;
    unsigned blocks=0,rows=0;
    for (auto& [key,value]:note.fields) {
        int width=1+static_cast<int>(std::count(value.begin(),value.end(),'|'));
        if (key=="sheet") {
            if ((blocks && !rows) || width!=1 || ++blocks>100) return false;
            rows=0;columns=0;
        } else if (key=="columns") {
            if (!blocks || columns || width<2 || width>8) return false;
            columns=width;
        } else if (key=="row") {
            if (!columns || width!=columns || ++rows>160) return false;
        } else return false;
    }
    return rows>0;
}
#include "atlas_marks_read.inc"
inline bool StationFields(const Note& n);
namespace logbook { inline bool Valid(int i,const Note& note); }
inline bool Good(const Feed& feed,const Page& page,const Note& note) {
    if (StationTool(feed) && !StationFields(note)) return false;
    if (int section=RoutineTool(feed);section>=0 && !logbook::Valid(section,note)) return false;
    if (int section=MarkTool(feed);section>=0 && !MarksValid(section,note)) return false;
    if (LabFeed(feed) && (page.path!=feed.path || !LabFormat(feed,note))) return false;
    if (note.title.empty() || !Plain(note.title,320) || note.fields.size()>(LabFeed(feed)?420u:RoutineTool(feed)>=0?180u:feed.site=="vgtip"?112u:36u) || !Image(feed.site,note.image) || note.id<0 || note.id>999999999)
        return false;
    if (feed.kind==Kind::Dex && (page.topic!="kibo" || note.id<100000 || note.id>999999 || note.fields.size()<2)) return false;
    if (feed.kind==Kind::Wiki && (page.path!=feed.path || page.topic!="hero" || note.fields.size()<3)) return false;
    if (feed.kind!=Kind::Dex && note.id!=0) return false;
    for (const auto& [label,value]:note.fields)
        if (label.empty() || value.empty() || !Plain(label,72) || !Plain(value,540)) return false;
    return true;
}

inline bool Add(const Feed& feed,Edition& out,View url,Note note) {
    const auto& site=*Find(feed.site);
    if (!Starts(url,site.origin) && !Starts(url,"/")) return false;
    Page page{Text(url),{},{}};
    if (out.pages.size()>=(feed.kind==Kind::Lexicon?12000u:3000u) || !ClassifyFeed(feed,page) || !Good(feed,page,note)) return false;
    auto [_,added]=out.notes.emplace(page.path,std::move(note));
    if (added) out.pages.push_back(std::move(page));
    return added;
}

#include "atlas_rosters.inc"
#include "atlas_shelf_read.inc"
#include "atlas_lexicon.inc"
#include "atlas_profiles.inc"
#include "atlas_features.inc"
#include "atlas_disclosure.inc"
#include "atlas_petlab_read.inc"
#include "atlas_routine_read.inc"
#include "atlas_station_read.inc"
#include "atlas_vitals_read.inc"

inline bool Hub(const Feed& feed,View body,Edition& out) {
    auto list=Json::parse(Between(body,"<script type=\"application/json\" id=\"site-index\">","</script>"),nullptr,false);
    if (!list.is_array() || list.size()>3000) return false;
    std::map<Text,std::vector<std::pair<Text,Text>>,std::less<>> work;
    View suffix=body;
    while (auto pos=suffix.find("class=\"card-title\" href=\"")+1) {
        suffix.remove_prefix(pos-1);
        auto close=suffix.find("</li>");
        if (close==View::npos) return false;
        auto card=suffix.substr(0,close);
        suffix.remove_prefix(close+5);
        auto link=Between(card,"href=\"","\"");
        if (link.empty()) continue;
        View facts=card;
        auto& labels=work[link];
        while (auto dt=facts.find("<dt>")+1) {
            facts.remove_prefix(dt-1);
            auto end=facts.find("</dd>");
            if (end==View::npos) break;
            auto line=facts.substr(0,end);
            auto name=TextOnly(Between(line,"<dt>","</dt>"));
            auto start=line.find("<dd");
            auto value=start==View::npos ? Text{} : TextOnly(line.substr(start));
            if (!name.empty() && !value.empty() && labels.size()<3) labels.emplace_back(name,value);
            facts.remove_prefix(end+5);
        }
    }
    if (work.size()<160) return false;
    int detailed=0;
    for (const auto& row:list) {
        if (!row.is_array() || row.size()<2 || !row[0].is_string() || !row[1].is_string()) continue;
        auto path=row[0].get<Text>();
        if (!path.starts_with("/"+Text(feed.path.substr(0,feed.path.find('/')))+"/")) continue;
        Note item{row[1].get<Text>(),0,{}};
        if (auto it=work.find(path);it!=work.end()) item.fields=it->second;
        if (!item.fields.empty()) ++detailed;
        Add(feed,out,path,std::move(item));
    }
    return detailed>=160;
}
inline bool Dex(const Feed& feed,View body,Edition& out) {
    const auto list=Json::parse(Between(body,"<script id=\"kibo-hub-data\" type=\"application/json\">","</script>"),nullptr,false);
    if (!list.is_array() || list.size()>3000) return false;
    std::set<int> ids;
    for (const auto& row:list) {
        const auto path=row.at("href").get<Text>();
        if (!path.starts_with("/"+Text(feed.path))) return false;
        const auto id=row.at("id").get<int>();
        if (!ids.insert(id).second) return false;
        Note item{row.at("name").get<Text>(),id,{}};
        for (auto key:{"dex","st","rar"}) {
            const auto n=row.at(key).get<int>();
            if (n<0 || n>(View(key)=="dex"?9999:20)) return false;
            item.fields.emplace_back(key,std::to_string(n));
        }
        auto family=row.value("def","");
        if (!family.empty() && Plain(family,144)) item.fields.emplace_back("type",family);
        if (!Add(feed,out,path,std::move(item))) return false;
    }
    return true;
}
inline bool Wiki(const Feed& feed,View body,Edition& out) {
    if (body.find("data-route=\"c-101006\"")==View::npos || body.find("/img/art/101006.webp")==View::npos) return false;
    const auto complete=body.find("</main>");
    const auto end=body.find("</footer>");
    const auto skills=body.find("<div class=\"skills\">");
    const auto voice=body.find("data-pt=\"voice");
    if (end==View::npos || !(skills<voice && voice<complete && complete<end)) return false;
    Note n{TextOnly(Between(body,"<h1>","</h1>")),0,{}};
    auto pills=Between(body,"<div class=\"pills\">","</div>");
    Text tags;
    View strip=pills;
    while (strip.starts_with("<span")) {
        auto end=strip.find("</span>");
        if (end==View::npos) break;
        if (!tags.empty()) tags+=" · ";
        tags+=TextOnly(strip.substr(0,end));
        strip.remove_prefix(end+7);
    }
    if (!tags.empty()) n.fields.emplace_back("tags",tags);
    auto stars=Between(body,"<span class=\"stars ","</span>");
    View starsText=stars;
    starsText=starsText.substr(starsText.find('>')+1);
    int count=0;
    while (Starts(starsText,"★")) ++count;
    if (count>0 && count<=5) n.fields.emplace_back("stars",std::to_string(count));
    while (auto pos=body.find("<article class=\"skill\">")+1) {
        body.remove_prefix(pos-1);
        auto end=body.find("</article>");
        if (end==View::npos) return false;
        auto card=body.substr(0,end);
        body.remove_prefix(end+10);
        auto type=TextOnly(Between(card,"class=\"kind\">","</span>"));
        auto name=TextOnly(Between(card,"<h3>","</h3>"));
        auto cost=TextOnly(Between(card,"class=\"cd\">","</span>"));
        if (!cost.empty()) name+=" · "+cost;
        if (!type.empty() && !name.empty()) n.fields.emplace_back(type,name);
    }
    return n.fields.size()>=7 && Add(feed,out,"/"+Text(feed.path),std::move(n));
}

inline bool ReadList(const Feed& feed,View html,Edition& out) {
    const auto& site=*Find(feed.site);
    const auto prefix=Text(feed.path);
    while (auto pos=html.find("<a ")+1) {
        html.remove_prefix(pos+2);
        auto end=html.find("</a>");
        if (end==View::npos) break;
        auto card=html.substr(0,end);
        html.remove_prefix(end+4);
        auto begin=card.find('>');
        if (begin==View::npos || card.size()>8192) continue;
        auto href=Between(card.substr(0,begin),"href=\"","\"");
        View path=href;
        if (!Starts(path,site.origin) && !Starts(path,"/")) continue;
        if (!path.starts_with(prefix) || path.size()<=prefix.size()) continue;
        auto body=card.substr(begin+1);
        Note note;
        if (feed.site=="yuan") {
            auto relative=path.substr(prefix.size());
            if (!relative.starts_with("kibo/") && !relative.starts_with("characters/") &&
                !relative.starts_with("systems/") && !relative.starts_with("community/")) continue;
            note.title=TextOnly(body);
        } else if (feed.site=="azupuro") {
            const bool pet=feed.path=="kibo/";
            note.title=TextOnly(Between(body,pet?"class=\"card-name\">":"class=\"char-name\">",pet?"</span>":"</div>"));
        } else if (feed.site=="gamerch") {
            if (!Number(path.substr(prefix.size()))) continue;
            note.title=TextOnly(body);
        } else if (feed.site=="tools") note.title=TextOnly(Between(body,"<h2>","</h2>"));
        else if (feed.site=="dex") {
            note.title=TextOnly(Between(body,"class=\"short-card-title\">","</strong>"));
            if (note.title.empty()) note.title=TextOnly(Between(body,"<h3>","</h3>"));
        }
        if (!note.title.empty()) Add(feed,out,href,std::move(note));
    }
    return true;
}
inline bool Stream(const Feed& feed,View body,Edition& out) {
    if (!Trim(body).ends_with("</rss>")) return false;
    while (auto pos=body.find("<item>")+1) {
        body.remove_prefix(pos+5);
        auto end=body.find("</item>");
        if (end==View::npos) return false;
        auto article=body.substr(0,end);
        body.remove_prefix(end+7);
        auto title=Between(article,"<title>","</title>");
        auto link=Between(article,"<link>","</link>");
        Add(feed,out,Trim(link),{TextOnly(Trim(title)),0,{}});
    }
    return true;
}
} // namespace notes

inline bool Contents(const Feed& feed,View body,Edition& out) {
    if (feed.kind==Kind::Map) return Parse(feed,body,out);
    if (feed.kind==Kind::Shelf) {
        if (feed.site!="archive" || body.size()>3*1024*1024 || out.game.region!="cn" ||
            !out.game.resource || out.game.client.empty() || out.game.channel!=evidence::Channel::Public) return false;
    } else if (feed.kind==Kind::Lexicon) {
        if (feed.site!="azuwiki" || body.size()>14*1024*1024) return false;
    } else if (body.size()>2*1024*1024 || body.find("<!ENTITY")!=View::npos ||
        (feed.kind!=Kind::Stream && !VitalTool(feed) && feed.site!="wiki" && body.find("</html>")==View::npos)) return false;
    bool parsed=false;
    try {
        switch (feed.kind) {
        case Kind::Shelf: parsed=notes::shelf::Read(feed,body,out); break;
        case Kind::Profiles: parsed=notes::Profiles(feed,body,out); break;
        case Kind::Lexicon: parsed=notes::Lexicon(feed,body,out); break;
        case Kind::Roster: parsed=notes::Roster(feed,body,out); break;
        case Kind::Cards: parsed=notes::Cards(feed,body,out); break;
        case Kind::Feature:
            parsed=VitalTool(feed)?notes::assessment::Read(feed,body,out):
                StationTool(feed)?notes::ReadStation(feed,body,out):
                RoutineTool(feed)>=0?notes::logbook::Read(feed,body,out):
                MarkTool(feed)>=0?notes::MarkPage(feed,body,out):
                PetTool(feed)>=0?notes::ReadPetTool(feed,body,out):
                Disclosure(feed)>=0?notes::ReadDisclosure(feed,body,out):notes::Feature(feed,body,out);
            break;
        case Kind::Hub: parsed=notes::Hub(feed,body,out); break;
        case Kind::Dex: parsed=notes::Dex(feed,body,out); break;
        case Kind::Wiki: parsed=notes::Wiki(feed,body,out); break;
        case Kind::Names: case Kind::Headings: parsed=notes::ReadList(feed,body,out); break;
        case Kind::Stream: parsed=notes::Stream(feed,body,out); break;
        default: return false;
        }
        if (!parsed || out.pages.size()<feed.minimum || out.notes.size()!=out.pages.size() ||
            !SetEdition(feed,body,out)) return false;
        // Validate UTF-8 before publishing, not when a visitor opens an entry.
        for (auto& [_,item]:out.notes) {
            (void)Json(item.title).dump();
            (void)Json(item.fields).dump();
        }
        std::sort(out.pages.begin(),out.pages.end(),[](auto& a,auto& b){return a.path<b.path;});
        return true;
    } catch (const Json::exception&) {return false;}
}

} // namespace kibo::web::sources
