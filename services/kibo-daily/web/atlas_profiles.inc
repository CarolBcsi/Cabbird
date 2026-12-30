// Secondary lists provide names and mechanics missing from a sitemap. Their
// references stay on this site. Only a fixed feed can initiate a network read.
inline Text AfterTag(View block,View marker,View close) {
    auto pos=block.find(marker);
    if (pos==View::npos) return {};
    auto start=block.find('>',pos+marker.size());
    if (start==View::npos) return {};
    auto end=block.find(close,start+1);
    if (end==View::npos) return {};
    return TextOnly(block.substr(start+1,end-start-1));
}
inline View AtTag(View html,View marker) {
    auto start=html.find(marker);
    return start==View::npos?View{}:html.substr(start);
}
inline Text PageTitle(View html) {
    return AfterTag(html,"<h1","</h1>");
}
inline Text NamesIn(View html,View marker,View closing) {
    Text names;
    while (!html.empty()) {
        auto at=html.find(marker);
        if (at==View::npos) break;
        html.remove_prefix(at+marker.size());
        auto end=html.find(closing);
        if (end==View::npos) break;
        Join(names,TextOnly(html.substr(0,end)));
        html.remove_prefix(end+closing.size());
    }
    return names;
}

inline bool HandbookRoster(const Feed& feed,View html,Edition& out) {
    const auto prefix="/"+Text(feed.path);
    while (!html.empty()) {
        auto card=Block(html,"class=\"fresh-roster-card","</li>");
        if (card.empty()) break;
        auto link=AtTag(card,"<a href=");
        auto path=Attribute(link,"href");
        if (!path.starts_with(prefix)) continue;
        Note item;
        item.title=TextOnly(Attribute(card,"data-name"));
        constexpr std::pair<View,View> labels[]{
            {"element","elements"},{"role","role"},{"faction","faction"},{"species","race"},
            {"battle","combatRole"},{"job","job"},{"mount","mount"},{"rarity","stars"}};
        for (auto [source,label]:labels) Field(item,label,TextOnly(Attribute(card,"data-"+Text(source))));
        if (feed.path.ends_with("equipment/") || feed.path.ends_with("lingzi/")) {
            // The title attribute contains the local game label. Internal
            // machine keys in data-attribute are not display names.
            auto facts=TextOnly(Attribute(link,"aria-label"));
            View parts=facts;
            if (Starts(parts,item.title)) {
                if (!Starts(parts,"，") && !Starts(parts,"、")) Starts(parts,", ");
                auto end=parts.find("，");
                if (end==View::npos) end=parts.find("、");
                if (end==View::npos) end=parts.find(", ");
                if (end!=View::npos) {
                    parts.remove_prefix(end);
                    if (!Starts(parts,"，") && !Starts(parts,"、")) Starts(parts,", ");
                }
            }
            Field(item,"attribute",parts);
        }
        Add(feed,out,path,std::move(item));
    }
    return true;
}

inline bool HandbookTeams(Note& n,View html) {
    while (!html.empty()) {
        auto card=Block(html,"<article class=\"teams-card\"","</article>");
        if (card.empty()) break;
        auto title=AfterTag(card,"teams-card-eyebrow","</p>");
        auto names=NamesIn(card,"class=\"teams-member-name\">","</span>");
        if (title.empty()) title=AfterTag(card,"<h3","</h3>");
        Field(n,title,names);
    }
    return n.fields.size()>=4;
}
inline bool HandbookTiers(Note& n,View html) {
    while (!html.empty()) {
        auto row=AtTag(html,"<section class=\"tier-row tier-row--");
        if (row.empty()) break;
        auto next=row.find("<section class=\"tier-row tier-row--",1);
        html=next==View::npos?View{}:row.substr(next);
        row=row.substr(0,next);
        auto tier=AfterTag(row,"<strong","</strong>");
        if (tier.empty()) continue;
        std::map<View,Text> groups;
        while (!row.empty()) {
            auto member=Block(row,"<li class=\"tier-character\"","</li>");
            if (member.empty()) break;
            auto role=Attribute(member,"data-column");
            auto name=TextOnly(Attribute(member,"data-search"));
            if (role=="dps") Join(groups["dps"],name);
            else if (role=="support") Join(groups["support"],name);
            else if (role=="break") Join(groups["break"],name);
        }
        for (auto& [key,names]:groups) Field(n,tier+" · "+Text(key),names);
    }
    return n.fields.size()>=3;
}
inline bool HandbookElements(Note& n,View html) {
    std::map<Text,Text> element;
    auto head=html;
    while (!head.empty()) {
        auto title=Block(head,"data-col-label=","</th>");
        if (title.empty()) break;
        auto divider=title.find('>');
        if (divider!=View::npos) element[Attribute(title,"data-col-label")]=TextOnly(title.substr(divider+1));
    }
    // Unknown cells are intentional gaps in the contributor's chart.
    // A missing multiplier does not imply neutral damage.
    unsigned checked{};
    while (!html.empty()) {
        auto cell=Block(html,"data-matchup-cell=","</button>");
        if (cell.empty()) break;
        auto from=element.find(Attribute(cell,"data-from")),to=element.find(Attribute(cell,"data-to"));
        if (from==element.end() || to==element.end()) continue;
        auto reason=Attribute(cell,"data-result");
        if (reason=="strong" || reason=="mutual")
            Field(n,from->second+(reason=="mutual"?" ↔":" →"),to->second);
        ++checked;
    }
    return checked>=90 && n.fields.size()>=10;
}

inline bool HandbookEvents(const Feed& feed,View html,Edition& out,Note& summary) {
    while (!html.empty()) {
        auto card=Block(html,"<article class=\"event-card ","</article>");
        if (card.empty()) break;
        auto id=Attribute(card,"id");
        if (!id.starts_with("event-") || id.find('/')!=View::npos) continue;
        Note item;
        item.title=AfterTag(card,"<h3","</h3>");
        auto kicker=AfterTag(card,"event-card-kicker","</p>");
        Field(item,"eventKind",kicker);
        auto tags=Between(card,"class=\"event-card-tags\">","</div>");
        Field(item,"tags",NamesIn(tags,"<span>","</span>"));
        auto timer=AtTag(card,"data-event-countdown=");
        auto start=Attribute(timer,"data-start"),end=Attribute(timer,"data-end");
        auto dates=AfterTag(card,"event-card-range","</span>");
        if (EventTime(start)>0 && EventTime(start)<EventTime(end)) {
            Field(item,"eventStart",start);
            Field(item,"eventEnd",end);
        } else Field(item,"schedule",dates);
        Field(summary,item.title,dates.empty()?kicker:dates);
        Add(feed,out,"/"+Text(feed.path)+id+"/",std::move(item));
    }
    return !summary.fields.empty();
}
inline bool HandbookBanners(Note& n,View html) {
    while (!html.empty()) {
        auto card=Block(html,"class=\"fresh-banner-copy\"","</article>");
        if (card.empty()) break;
        auto heading=AfterTag(card,"<h3","</h3>");
        auto detail=AfterTag(card,"<strong","</strong>");
        Join(detail,AfterTag(card,"fresh-banner-extra","</p>"));
        Field(n,heading,detail);
    }
    return n.fields.size()>=2;
}
inline bool Handbook(const Feed& feed,View html,Edition& out) {
    auto path=feed.path;
    if (path.find("reference/")!=View::npos) return HandbookRoster(feed,html,out);
    Note n;
    n.title=PageTitle(html);
    bool ok=false;
    if (path.ends_with("teams/")) ok=HandbookTeams(n,html);
    else if (path.ends_with("tier-list/")) ok=HandbookTiers(n,html);
    else if (path.ends_with("tools/type-matchup/")) ok=HandbookElements(n,html);
    else if (path.ends_with("events/")) ok=HandbookEvents(feed,html,out,n);
    else if (path.ends_with("banners/")) ok=HandbookBanners(n,html);
    return ok && Add(feed,out,"/"+Text(path),std::move(n));
}
inline bool KoreanProfiles(const Feed& feed,View html,Edition& out) {
    const auto path=feed.path;
    if (path.ends_with("/skills/")) {
        std::map<Text,Note> actors;
        while (!html.empty()) {
            auto card=Block(html,"class=\"scard\"","</button>");
            if (card.empty()) break;
            auto skill=Json::parse(Attribute(card,"data-skill"),nullptr,false);
            if (!skill.is_object()) continue;
            const auto url=LexValue(skill,"url");
            if (!url.starts_with("https://metahub.wiki/azurpromilia/characters/")) continue;
            auto& n=actors[Text(url)];
            n.title=LexValue(skill,"hero");
            Text name(LexValue(skill,"name"));
            for (auto key:{"cd","sp","lv"}) {
                auto it=skill.find(key);
                if (it==skill.end() || !it->is_number() || *it<=0 || *it>10000) continue;
                Join(name,Text(key)+" "+it->dump());
            }
            Field(n,LexValue(skill,"type"),name);
        }
        for (auto& [url,n]:actors)
            if (!n.fields.empty()) Add(feed,out,url,std::move(n));
        return true;
    }
    bool pets=path.ends_with("/kibos/"),guides=path.ends_with("/guides/");
    auto marker=pets?"class=\"pa-card cx-card cx-kibo":guides?"class=\"guide-card":"class=\"pa-card char ";
    while (!html.empty()) {
        auto card=Block(html,marker,pets?"</button>":"</a>");
        if (card.empty()) break;
        Note n;
        n.title=pets?Attribute(card,"data-name"):TextOnly(Between(card,"<b>","</b>"));
        Text url;
        if (pets) {
            auto id=Attribute(card,"data-detail");
            if (Number(id)<500000 || Number(id)>599999) continue;
            url="/"+Text(path)+id+"/";
            Field(n,"job",Attribute(card,"data-farm"));
            Field(n,"mount",Attribute(card,"data-ride"));
            Field(n,"combatRole",Attribute(card,"data-battle"));
            Field(n,"stars",Attribute(card,"data-stars"));
        } else {
            url=Attribute(card,"href");
            if (!guides) {
                Field(n,"English",AfterTag(card,"<small","</small>"));
                Field(n,"profession",Attribute(card,"data-profession"));
                Field(n,"stars",Attribute(card,"data-rarity"));
            }
        }
        Field(n,"elements",Attribute(card,"data-element"));
        Add(feed,out,url,std::move(n));
    }
    return true;
}
inline bool OtherProfiles(const Feed& feed,View html,Edition& out) {
    const bool korean=feed.site=="badagyeol";
    while (!html.empty()) {
        auto card=Block(html,korean?"class=\"directory-person\"":"class=\"pt-bio\"",korean?"</section>":"</article>");
        if (card.empty()) break;
        Note n;
        auto link=AtTag(card,"<a href=");
        n.title=AfterTag(link,"<a ","</a>");
        if (korean) Field(n,"tags",AfterTag(card,"<small","</small>"));
        else {
            Field(n,"tags",AfterTag(card,"<p","</p>"));
            Field(n,"role",AfterTag(card,"</p><p","</p>"));
        }
        Add(feed,out,Attribute(link,"href"),std::move(n));
    }
    return true;
}
inline bool JapanProfiles(const Feed& feed,View html,Edition& out) {
    bool duel=feed.path=="kibo-duel/",egg=feed.path=="eggs/";
    auto marker=duel?"class=\"kd-pick\"":egg?"class=\"ef-box ef-kibo\"":
        feed.path=="anima/"?"class=\"apc-anima r":"class=\"apc-item r";
    while (!html.empty()) {
        auto card=Block(html,marker,egg?"</section>":duel?"</button>":"</a>");
        if (card.empty()) break;
        Note n;
        Text url;
        if (duel) {
            auto id=Between(card,"/hideout/kibo/",".webp");
            if (Number(id)<500000 || Number(id)>599999) continue;
            url="/kibo-duel/"+id+"/";
            n.title=TextOnly(Between(card,"<b>","</b>"));
            Field(n,"コスト",AfterTag(card,"<i ","</i>"));
            Field(n,"elements",Attribute(AtTag(card,"class=\"kf-el\""),"alt"));
            Field(n,"combatRole",AfterTag(card,"<small","</small>"));
        } else if (egg) {
            url=Attribute(AtTag(card,"<a href=\"/kibo/"),"href");
            if (!url.starts_with("/kibo/")) {
                auto id=Between(card,"/hideout/kibo/",".webp");
                if (Number(id)<500000 || Number(id)>599999) continue;
                url="/kibo/hatch-"+id+"/";
            }
            n.title=AfterTag(card,"<h2","</h2>");
            while (!card.empty()) {
                auto row=Block(card,"class=\"ef-row\"","</button>");
                if (row.empty()) break;
                auto label=TextOnly(Between(row,"<b>","</b>"));
                auto rate=AfterTag(row,"<strong","</strong>");
                if (rate.ends_with("%") && !label.empty()) Field(n,"eggReference",label+" × "+rate);
            }
        } else {
            url=Attribute(card,"href");
            n.title=AfterTag(card,"class=\"apc-item-t\"","</span>");
            Field(n,"tags",Between(card,"（","）"));
            Field(n,"attribute",AfterTag(card,"class=\"apc-anima-s\"","</span>"));
        }
        Add(feed,out,url,std::move(n));
    }
    return true;
}
// In-page tables have no article URL. Use a stable local key based on the
// item title when no public row ID exists. Reordering a table keeps bookmarks.
inline Text CaptionId(View title) {
    std::uint64_t number=14695981039346656037ull;
    for (unsigned char c:title) number=(number^c)*1099511628211ull;
    return "title-"+std::to_string(number);
}
inline bool ListedRow(const Feed& feed,Edition& out,Note n,Text id={}) {
    if (n.title.empty()) return false;
    if (id.empty()) id=CaptionId(n.title);
    if (id.find('/')!=Text::npos) return false;
    return Add(feed,out,"/"+Text(feed.path)+id+"/",std::move(n));
}
inline View NextPanel(View& page,View marker) {
    auto card=AtTag(page,marker);
    if (card.empty()) {page={};return {};}
    auto next=card.find(marker,marker.size());
    page=next==View::npos?View{}:card.substr(next);
    return card.substr(0,next);
}
inline void DetailPairs(Note& n,View html) {
    while (!html.empty()) {
        auto row=Block(html,"<dt>","</dd>");
        if (row.empty()) break;
        auto value=AtTag(row,"<dd");
        Field(n,TextOnly(Between(row,"<dt>","</dt>")),TextOnly(value));
    }
}
inline bool WikiStages(const Feed& feed,View body,Edition& out) {
    for (bool ranked:{true,false}) {
        View rest=body;
        while (!rest.empty()) {
            auto row=ranked?Block(rest,"<article class=\"box sts\"","</article>"):
                            Block(rest,"<details class=\"box std\"","</details>");
            if (row.empty()) break;
            Note n;
            if (ranked) {
                n.title=TextOnly(Between(row,"<h3>","</h3>"));
                auto type=AfterTag(row,"<small","</small>");
                Field(n,"category",type);
                auto active=AtTag(row,"aria-pressed=\"true\"");
                if (!active.empty()) {
                    auto level=AfterTag(active,"aria-pressed=","</button>");
                    if (!level.empty()) n.title+=" "+level;
                }
            } else {
                auto head=Between(row,"<summary>","</summary>");
                n.title=AfterTag(head,"class=\"stn\"","</span>");
                Join(n.title,TextOnly(Between(head,"<b>","</b>")));
            }
            auto meta=AtTag(row,"class=\"stm\"");
            auto closing=meta.find("</div>");
            Field(n,"stageCost",NamesIn(meta.substr(0,closing),"<span>","</span>"));
            View rewards=row;
            std::vector<Text> items;
            while (!rewards.empty()) {
                auto item=Block(rewards,"<button class=\"ichip\"","</button>");
                if (item.empty()) break;
                auto title=Attribute(item,"data-item");
                auto amount=TextOnly(Between(item,"<b>","</b>"));
                if (!title.empty()) items.push_back(title+amount);
            }
            Parts(n,"stageItems",items);
            while (!row.empty() && n.fields.size()<29) {
                auto wave=NextPanel(row,"<div class=\"stw\">");
                if (wave.empty()) break;
                auto label=AfterTag(wave,"<small","</small>");
                Text enemies;
                while (!wave.empty()) {
                    auto enemy=Block(wave,"<a ","</a>");
                    if (enemy.empty()) break;
                    auto name=TextOnly(Between(enemy,"<span>","</span>"));
                    auto level=TextOnly(Between(enemy,"<b>","</b>"));
                    if (!name.empty()) Join(enemies,name+" "+level);
                }
                Field(n,label,enemies);
            }
            ListedRow(feed,out,std::move(n));
        }
    }
    return true;
}
inline bool WikiProfiles(const Feed& feed,View html,Edition& out) {
    auto path=feed.path;
    auto end=html.find("</main>");
    if (end==View::npos || html.find("</footer>",end)==View::npos) return false;
    html=html.substr(0,end);
    if (path.ends_with("stages/")) return WikiStages(feed,html,out);
    if (path.ends_with("elements/")) {
        Note n;
        n.title=PageTitle(html);
        while (!html.empty()) {
            auto row=Block(html,"<div class=\"elc\">","</div>");
            if (row.empty()) break;
            Field(n,Between(row,"<b>","</b>"),AfterTag(row,"<small","</small>"));
        }
        return n.fields.size()>=8 && Add(feed,out,"/"+Text(path),std::move(n));
    }
    if (path.ends_with("world/") || path.ends_with("factors/")) {
        bool factor=path.ends_with("factors/");
        while (!html.empty()) {
            auto row=NextPanel(html,factor?"<div class=\"fcrow":"<div class=\"region\">");
            if (row.empty()) break;
            Note n;
            if (factor) {
                n.title=TextOnly(Between(row,"<b>","</b>"));
                Field(n,"category",AfterTag(row,"class=\"fctag ","</span>"));
                auto pet=Between(row,"class=\"fcpet\"","</a>");
                Field(n,"奇波",TextOnly(Between(pet,"<span>","</span>")));
                while (!row.empty()) {
                    auto level=Block(row,"class=\"fcfx\"","</div>");
                    if (level.empty()) break;
                    auto name=AfterTag(level,"<small","</small>");
                    // Keep units and the domain of each numeric effect. An
                    // isolated percent and duration have different meanings.
                    auto values=TextOnly(AtTag(level,"<div>"));
                    Field(n,name,values);
                }
            } else {
                n.title=AfterTag(row,"<h2","</h2>");
                Field(n,"alias",AfterTag(row,"class=\"alt\"","</span>"));
                Field(n,"regionHeroes",AfterTag(row,"class=\"who\"","</div>"));
            }
            ListedRow(feed,out,std::move(n));
        }
        return true;
    }
    bool hero=path.ends_with("characters/"),pet=path.ends_with("kibo/");
    bool direct=hero || pet;
    auto marker=hero?"<a class=\"ccard":pet?"<a class=\"tcard\"":"<button class=\"tcard\"";
    while (!html.empty()) {
        auto card=Block(html,marker,direct?"</a>":"</button>");
        if (card.empty()) break;
        Note n;
        n.title=TextOnly(Between(card,"<b>","</b>"));
        // Kibo cards use a fixed decoration (data-r=4), not a published star field.
        if (!pet) Field(n,"stars",Attribute(card,"data-r"));
        Field(n,"grade",Attribute(card,"data-rr"));
        if (!hero) Field(n,"tags",AfterTag(card,"<small","</small>"));
        if (pet) Field(n,"job",AfterTag(card,"class=\"kwork\"","</small>"));
        if (direct) {
            Add(feed,out,Attribute(card,"href"),std::move(n));
            continue;
        }
        auto id=Attribute(card,path.ends_with("spirits/")?"data-sp":"data-eq");
        if (path.ends_with("equip/")) {
            Text from;
            while (!card.empty()) {
                auto tag=Block(card,"class=\"sr\"","</span>");
                if (tag.empty()) break;
                Join(from,Attribute(tag,"title"));
            }
            Field(n,"obtain",from);
        }
        ListedRow(feed,out,std::move(n),id);
    }
    return true;
}
inline bool HubProfiles(const Feed& feed,View html,Edition& out) {
    auto path=feed.path;
    if (path.ends_with("lingzi/")) {
        while (!html.empty()) {
            auto card=NextPanel(html,"<li class=\"lz-item ");
            if (card.empty()) break;
            auto id=Attribute(card,"data-id");
            if (!Number(id)) continue;
            Note item;
            item.title=Attribute(card,"data-name");
            DetailPairs(item,Between(card,"class=\"lz-facts\">","</dl>"));
            auto grid=Table(Between(card,"class=\"lz-growth\">","</table>"));
            if (!grid.empty()) for (std::size_t col=1;col<grid.front().size();++col) {
                Text line;
                for (std::size_t row=1;row<grid.size();++row) {
                    if (grid[row].size()<=col) continue;
                    Join(line,grid[row][0]+" "+grid[row][col]);
                }
                Field(item,grid.front()[col],line);
            }
            if (item.fields.empty()) Field(item,"stars",Attribute(card,"data-rarity"));
            ListedRow(feed,out,std::move(item),id);
        }
    } else if (path.ends_with("homestead/")) {
        while (!html.empty()) {
            auto card=NextPanel(html,"class=\"hc-entry\"");
            if (card.empty()) break;
            Note item;
            item.title=AfterTag(card,"class=\"hc-entry-title\"","</span>");
            Field(item,"category",AfterTag(card,"class=\"hc-entry-cat\"","</span>"));
            Field(item,"limits",AfterTag(card,"class=\"hc-entry-key-stat\"","</span>"));
            Field(item,"limits",AfterTag(card,"class=\"hc-entry-summary\"","</span>"));
            ListedRow(feed,out,std::move(item),Attribute(card,"id"));
        }
    } else if (path.ends_with("stages/")) {
        while (!html.empty()) {
            auto card=Block(html,"<article class=\"pt-panel pt-stack\"","</article>");
            if (card.empty()) break;
            if (card.find("data-stage-entry")==View::npos) continue;
            Note item;
            item.title=AfterTag(card,"<h2","</h2>");
            Field(item,"category",Attribute(card,"data-category"));
            DetailPairs(item,card);
            while (!card.empty()) {
                auto rewards=Block(card,"<h3>","</ul>");
                if (rewards.empty()) break;
                auto heading=TextOnly(Between(rewards,"<h3>","</h3>"));
                Text names;
                while (!rewards.empty()) {
                    auto li=Block(rewards,"<li>","</li>");
                    if (li.empty()) break;
                    auto name=AfterTag(li,"<a ","</a>");
                    if (!name.empty()) Join(names,name+AfterTag(li,"<span","</span>"));
                }
                Field(item,heading,names);
            }
            ListedRow(feed,out,std::move(item));
        }
    } else if (path.ends_with("characters/")) {
        while (!html.empty()) {
            auto card=Block(html,"<li class=\"entry entry-character","</li>");
            if (card.empty()) break;
            auto link=AtTag(card,"class=\"card-title\"");
            Note item;
            item.title=AfterTag(link,"class=\"card-title\"","</a>");
            Field(item,"stars",Attribute(card,"data-rarity"));
            Field(item,"profession",Attribute(AtTag(card,"data-f=\"role\""),"data-f-value"));
            auto elements=card;
            Text labels;
            while (!elements.empty()) {
                auto icon=Block(elements,"data-f=\"element\"",">");
                if (icon.empty()) break;
                Join(labels,Attribute(icon,"data-f-value"));
            }
            Field(item,"elements",labels);
            Add(feed,out,Attribute(link,"href"),std::move(item));
        }
    }
    return true;
}
#include "atlas_contributors.inc"
// Verified Korean Kibo indices carry a species image ID. Article thumbnails
// may illustrate a different species and must never serve as a join key.
inline int KoreanSpecies(View row) {
    const auto src=Attribute(AtTag(row,"<img "),"src");
    View path=src;
    if (!Starts(path,"/kibo-pics/") || path.size()<10 ||
        (path.substr(6)!=".png" && path.substr(6)!=".webp")) return 0;
    int id=Number(path.substr(0,6));
    return id>=500000 && id<600000?id:0;
}
inline bool KoreanIndex(const Feed& feed,View html,Edition& out) {
    if (feed.path=="kibo/") {
        while (!html.empty()) {
            auto row=Block(html,"<tr","</tr>");
            if (row.empty()) break;
            int id=KoreanSpecies(row);
            if (!id) continue;
            Note pet;
            pet.title=AfterTag(row,"<th","</th>");
            Field(pet,"job",TextOnly(Block(row,"<td","</td>")));
            Field(pet,"fieldGuide",TextOnly(Block(row,"<td","</td>")));
            if (pet.fields.size()>=1) ListedRow(feed,out,std::move(pet),std::to_string(id));
        }
    } else if (feed.path=="routes/") {
        while (!html.empty()) {
            auto row=Block(html,"<section class=\"course-row\"","</section>");
            if (row.empty()) break;
            auto link=Attribute(AtTag(row,"<a href=\"/map/#explore?course="),"href");
            constexpr View prefix="/map/#explore?course=";
            if (!link.starts_with(prefix)) continue;
            auto key=link.substr(prefix.size());
            if (key.empty() || key.size()>60 || key.find_first_not_of("abcdefghijklmnopqrstuvwxyz0123456789-")!=Text::npos) continue;
            Note n;
            n.title=AfterTag(row,"<h3","</h3>");
            Field(n,"regionName",AfterTag(row,"<small","</small>"));
            Field(n,"stopOrder",AfterTag(row,"class=\"route-order\"","</p>"));
            ListedRow(feed,out,std::move(n),key);
        }
    } else {
        auto topic=PageTitle(html);
        while (!html.empty()) {
            auto card=Block(html,"<div class=\"entry\">","</a>");
            if (card.empty()) break;
            auto href=Attribute(AtTag(card,"<a "),"href");
            if (!href.starts_with("/guide/")) continue;
            Note n;
            n.title=AfterTag(card,"<b","</b>");
            Field(n,"category",topic);
            Add(feed,out,href,std::move(n));
        }
    }
    return true;
}
#include "atlas_tables.inc"
#include "atlas_lab.inc"
#include "atlas_tw.inc"
inline bool Profiles(const Feed& feed,View html,Edition& out) {
    if (feed.site=="meta") return KoreanProfiles(feed,html,out);
    if (feed.site=="badagyeol" && feed.path!="characters/") return KoreanIndex(feed,html,out);
    if (feed.site=="tools" && !feed.path.ends_with("characters/")) return sheets::Workshop(feed,html,out);
    if (feed.site=="tools" || feed.site=="badagyeol") return OtherProfiles(feed,html,out);
    if (feed.site=="azupuro") return JapanProfiles(feed,html,out);
    if (feed.site=="wiki") return WikiProfiles(feed,html,out);
    if (feed.site=="hub") return HubProfiles(feed,html,out);
    if (feed.site=="ale") return AleProfiles(feed,html,out);
    if (feed.site=="piglife" || feed.site=="kibosoku") return ContributorTable(feed,html,out);
    if (feed.site=="eog") return EnglishProfiles(feed,html,out);
    if (feed.site=="apdb") return sheets::Builds(feed,html,out);
    if (feed.site=="apcodes") return sheets::Schedules(feed,html,out);
    if (feed.site=="gamerch") return sheets::Reroll(feed,html,out);
    if (feed.site=="huginn") return sheets::Companion(feed,html,out);
    if (feed.site=="hohzuki") return sheets::LabRows(feed,html,out);
    if (feed.site=="ldplayer") return tw::Read(feed,html,out);
    if (feed.site=="handbook") return Handbook(feed,html,out);
    return false;
}
