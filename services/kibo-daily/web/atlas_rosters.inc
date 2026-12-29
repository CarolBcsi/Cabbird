// Readers for publisher lists. Only explicit data fields leave the parser.
// Neither page scripts nor markup, arbitrary URLs or personal comments are kept.
inline void Field(Note& n,View label,View value) {
    label=Trim(label); value=Trim(value);
    if (label.empty() || value.empty() || One(value,{"―","—","-","　","$undefined","pending","未記入"}) ||
        !Plain(label,72) || !Plain(value,540) || n.fields.size()>=112) return;
    for (auto& f:n.fields) if (f.first==label && f.second==value) return;
    n.fields.emplace_back(label,value);
}
inline void Join(Text& list,View value) {
    value=Trim(value);
    if (value.empty() || !Plain(value,256)) return;
    if (!list.empty()) list+=" · ";
    list+=value;
}
inline void Parts(Note& n,View label,const std::vector<Text>& values) {
    Text list;
    for (auto& name:values) {
        if (list.size()+name.size()+4>530) { Field(n,label,list);list.clear(); }
        Join(list,name);
    }
    Field(n,label,list);
}
inline void Attach(Note& n,const Feed& feed,Text url) {
    if (Image(feed.site,url)) n.image=std::move(url);
}
inline Text Token(View text) {
    constexpr char hex[]="0123456789ABCDEF";
    Text code;
    for (unsigned char c:text) {
        if (c>=128) {
            code+='%';
            code+=hex[c>>4];
            code+=hex[c&15];
        } else if ((c>='0' && c<='9') || (c>='a' && c<='z') || (c>='A' && c<='Z')) code+=char(c);
        else {
            code+='_';
            code+=hex[c>>4];
            code+=hex[c&15];
        }
    }
    return code;
}
inline bool Row(const Feed& feed,Edition& out,Note item,Text id={}) {
    if (id.empty()) id=Token(item.title);
    auto prefix=!feed.section.empty()?feed.section:(feed.site=="bwiki"?feed.topic:feed.path);
    if (id.empty() || prefix.empty()) return false;
    return Add(feed,out,"/"+Text(prefix)+"/"+id,std::move(item));
}

inline View Block(View& after,View marker,View closing) {
    auto pos=after.find(marker);
    if (pos==View::npos) { after={};return {}; }
    after.remove_prefix(pos);
    auto end=after.find(closing,marker.size());
    if (end==View::npos) { after={};return {}; }
    auto block=after.substr(0,end);
    after.remove_prefix(end+closing.size());
    return block;
}
inline Text Attribute(View tag,View key) {
    return Between(tag.substr(0,tag.find('>')),Text(key)+"=\"","\"");
}
inline bool Bwiki(const Feed& feed,View html,Edition& out) {
    const auto kind=feed.topic;
    const auto type=kind=="hero"?"hero":kind=="reading"?"readings":kind=="anima"?"soulessence":"common_item";
    const auto marker="divsort ap-"+Text(type)+"-child";
    const auto name="class=\""+Text(type)+"-name\">";
    while (!html.empty()) {
        auto card=Block(html,marker,"</a>");
        if (card.empty()) break;
        Note item;
        item.title=TextOnly(Between(card,name,"</span>"));
        auto param=[&](int i) {return Attribute(card,"data-param"+std::to_string(i));};
        if (kind=="reading") {
            Field(item,"地区",param(1));
            Field(item,"分类",param(2));
            Field(item,"卷数",Between(card,"class=\"readings-count\">","</span>"));
        } else {
            Field(item,"品级",param(1));
            if (kind=="hero") {
                Field(item,"元素",param(2)); Field(item,"定位",param(3));
                Field(item,"所属",param(4)); Field(item,"种族",param(5));
            } else if (kind=="anima") {
                Field(item,"定位",param(2)); Field(item,"附加属性",param(3));
            } else Field(item,"部位",param(3));
        }
        Attach(item,feed,Between(card," src=\"","\""));
        if (!item.fields.empty() && card.find("href=\"/ap/")!=View::npos) Row(feed,out,std::move(item));
    }
    return true;
}

inline Text Scalar(const Json& obj,View key) {
    auto it=obj.find(key);
    if (it==obj.end()) return {};
    if (it->is_string()) return it->get<Text>();
    if (it->is_number_integer()) return it->dump();
    return {};
}
// The public catalogue embeds its initial rows in JSON string frames. Decode
// string values only. Never evaluate the surrounding Next.js program.
inline Text Frames(View html) {
    Text payload;
    constexpr View frame="self.__next_f.push(";
    while (!html.empty()) {
        auto s=Block(html,frame,")</script>");
        if (s.empty()) break;
        s.remove_prefix(frame.size());
        if (!s.starts_with("[1,")) continue;
        auto f=Json::parse(s,nullptr,false);
        if (f.is_array() && f.size()==2 && f[0]==1 && f[1].is_string()) payload+=f[1].get_ref<const Text&>();
    }
    return payload;
}
inline Json TakeContainer(View& raw,char open) {
    if (!raw.starts_with(open)) return {};
    int depth=0;
    bool quoted=false;
    for (std::size_t i=0;i<raw.size();++i) {
        auto c=raw[i];
        if (c=='"') quoted=!quoted;
        else if (quoted) { if (c=='\\') ++i; }
        else if (c=='[' || c=='{') { if (++depth>48) return {}; }
        else if ((c==']' || c=='}') && --depth==0) {
            if (c!=(open=='['?']':'}')) break;
            auto list=raw.substr(0,i+1);
            raw.remove_prefix(i+1);
            return Json::parse(list,nullptr,false);
        }
    }
    return {};
}
inline Json TakeArray(View& raw) { return TakeContainer(raw,'['); }
inline Json Rows(View raw,View property) {
    const auto key="\""+Text(property)+"\":[";
    const auto pos=raw.find(key);
    if (pos==View::npos) return {};
    raw.remove_prefix(pos+key.size()-1);
    return TakeArray(raw);
}
inline bool Archive(const Feed& feed,View html,Edition& out) {
    auto kind=feed.path;
    auto rows=Rows(Frames(html),kind=="task"?"unreleasedStories":kind=="vehicle"?"items":
        (kind=="pet" || kind=="hero")?"initialItems":"groups");
    if (!rows.is_array() || rows.size()>3000) return false;
    for (auto& row:rows) {
        if (!row.is_object()) return false;
        Note item;
        item.title=Scalar(row,"title");
        if (kind=="task") {
            // Keep only public side quests with recorded steps or lines.
            // No placeholder chapters, script text or dialogue.
            if (Scalar(row,"category")!="其他支线" ||
                (!Number(Scalar(row,"flowCount")) && !Number(Scalar(row,"lineCount")))) continue;
            Field(item,"类型","支线");
            if (Number(Scalar(row,"flowCount"))) Field(item,"流程节点",Scalar(row,"flowCount"));
            if (Number(Scalar(row,"lineCount"))) Field(item,"对白条目",Scalar(row,"lineCount"));
            const auto slug=Scalar(row,"slug");
            if (!slug.empty()) Row(feed,out,std::move(item),slug);
        } else if (kind=="pet/factors" || kind=="home/talents") {
            const bool home=kind=="home/talents";
            auto& levels=row.at(home?"tiers":"factors");
            if (!levels.is_array() || levels.size()>100) return false;
            for (auto& t:levels) {
                Note level;
                auto id=Scalar(t,"id");
                if (!Number(id)) continue;
                level.title=Scalar(home?row:t,"name");
                if (home) {
                    Field(level,"工种",Scalar(row,"laborName"));
                    Field(level,"等级",Scalar(t,"level"));
                    Field(level,"效果",Scalar(t,"text"));
                    std::vector<Text> pets;
                    if (t.contains("pets")) for (auto& pet:t.at("pets")) pets.push_back(Scalar(pet,"name"));
                    Parts(level,"奇波",pets);
                } else {
                    Field(level,"评级分",Scalar(t,"gradeScore"));
                    Field(level,"品级",Scalar(t,"rarity"));
                    Field(level,"效果",Scalar(t,"description"));
                }
                Row(feed,out,std::move(level),id);
            }
        } else {
            const auto id=Scalar(row,"id");
            if (!Number(id) || Scalar(row,"href")!="/"+Text(kind)+"/"+id) continue;
            Field(item,"dex",Scalar(row,"iconographyNumber"));
            Field(item,"类别",Scalar(row,"category"));
            if (row.contains("tags") && row.at("tags").is_array())
                Parts(item,"tags",row.at("tags").get<std::vector<Text>>());
            if (row.contains("facets") && row.at("facets").is_object()) {
                for (const auto& [label,values]:row.at("facets").items()) {
                    if (values.is_array()) Parts(item,label,values.get<std::vector<Text>>());
                }
            }
            if (row.contains("image")) Attach(item,feed,"https://promilia.wiki"+Scalar(row.at("image"),"url"));
            if (!item.fields.empty()) Row(feed,out,std::move(item),id);
        }
    }
    return true;
}

inline Text Cell(View html) {
    Text s;
    if (html.find("</p>")!=View::npos) {
        auto paragraphs=html;
        while (!paragraphs.empty()) {
            auto paragraph=Block(paragraphs,"<p","</p>");
            if (paragraph.empty()) break;
            auto text=TextOnly(paragraph);
            if (!text.empty()) {
                if (!s.empty()) s+=" · ";
                s+=text;
            }
        }
        if (!s.empty()) return s;
    }
    auto add=[&](View chunk) {
        auto text=TextOnly(chunk);
        if (text.empty()) return;
        if (!s.empty()) s+=' ';
        s+=text;
    };
    while (!html.empty()) {
        auto br=html.find("<br");
        add(html.substr(0,br));
        if (br==View::npos) break;
        auto end=html.find('>',br);
        if (end==View::npos) break;
        html.remove_prefix(end+1);
    }
    for (auto marker:{"\xe2\x80\x8b","&nbsp;","&#8203;"}) {
        std::size_t pos=0;
        while ((pos=s.find(marker,pos))!=Text::npos) s.erase(pos,View(marker).size());
    }
    return s;
}
using Grid=std::vector<std::vector<Text>>;
// Resolve real column positions first. In particular, a Level field shared
// by several unlocks must not shift the next row's prerequisite into Level.
inline Grid Table(View table) {
    Grid rows;
    struct Span { int left{}; Text value; };
    std::array<Span,40> carried{};
    while (!table.empty() && rows.size()<800) {
        auto row=Block(table,"<tr","</tr>");
        if (row.empty()) break;
        std::vector<Text> cells;
        auto inherit=[&] {
            while (cells.size()<carried.size() && carried[cells.size()].left>0) {
                auto& carry=carried[cells.size()];
                cells.push_back(carry.value);
                --carry.left;
            }
        };
        while (!row.empty()) {
            inherit();
            auto pos=std::min(row.find("<td"),row.find("<th"));
            if (pos==View::npos) break;
            row.remove_prefix(pos);
            auto cell=Block(row,row.substr(0,3),row[2]=='d'?"</td>":"</th>");
            auto at=cell.find('>');
            if (at==View::npos) return {};
            const auto x=std::max(1,Number(Attribute(cell,"colspan")));
            const auto y=std::max(1,Number(Attribute(cell,"rowspan")));
            if (cells.size()+x>carried.size() || y>800) return {};
            auto content=Cell(cell.substr(at+1));
            if (content.size()>1200) content.clear();
            for (int k=0;k<x;++k) {
                if (y>1) carried[cells.size()]={y-1,content};
                cells.push_back(content);
            }
        }
        inherit();
        if (!cells.empty()) rows.push_back(std::move(cells));
    }
    return rows;
}

inline Text Heading(View before) {
    std::size_t begin=View::npos;
    for (auto tag:{"<h2 ","<h3 ","<h4 "}) {
        const auto pos=before.rfind(tag);
        if (pos!=View::npos && (begin==View::npos || pos>begin)) begin=pos;
    }
    if (begin==View::npos) return {};
    auto title=before.substr(begin);
    return TextOnly(title.substr(0,std::min(title.find("<a class=\"anchor"),title.find("</h"))));
}
inline bool Japan(const Feed& feed,View html,Edition& out) {
    const auto start=html.find("<div id=\"body\">"),end=html.find("<div id=\"toolbar\"");
    if (start>=end || end==View::npos || feed.section.empty()) return false;
    auto body=html.substr(start,end-start);
    const auto updated=Published(Between(html,"class=\"page_passage\" data-mtime=\"","\""));
    auto page=Unescape(feed.path.substr(feed.path.rfind("%2F")==View::npos?10:feed.path.rfind("%2F")+3));
    auto keep=[&](Note item,Text id) {
        if (!item.fields.empty() && Row(feed,out,std::move(item),std::move(id)) && updated)
            out.pages.back().day=updated;
    };
    if (feed.topic=="anima" || feed.topic=="hero") {
        while (!body.empty()) {
            auto card=Block(body,"class=\"flex-box character\"","</div>");
            if (card.empty()) break;
            Note item;
            item.title=TextOnly(Between(card,"<br>","</a>"));
            if (item.title.empty()) item.title=Attribute(card.substr(card.find("<a ")<card.size()?card.find("<a "):0),"href");
            if (item.title.starts_with("./?")) item.title.erase(0,3);
            for (auto label:{"レアリティ","属性","職業","戦闘タイプ","所属","種族","実装年","入手方法","対象職種","追加ステータス"})
                Field(item,label,Attribute(card,"data-"+Text(label)));
            keep(std::move(item),{});
        }
        return true;
    }
    const auto all=body;
    unsigned number=0;
    while (!body.empty()) {
        auto table=Block(body,"<table class=\"style_table","</table>");
        if (table.empty()) break;
        auto grid=Table(table);
        if (grid.size()<2 || grid.front().size()<2) continue;
        ++number;
        const auto caption=Heading(all.substr(0,std::size_t(table.data()-all.data())));
        const auto headEnd=table.find("</thead>");
        unsigned first=1;
        if (headEnd!=View::npos) {
            View head=table.substr(0,headEnd);
            first=0;
            while (!head.empty() && !Block(head,"<tr","</tr>").empty()) ++first;
            if (!first || first>4 || first>=grid.size()) continue;
        }
        auto labels=grid.front();
        for (unsigned i=1;i<first;++i) if (grid[i].size()==labels.size()) {
            for (std::size_t j=0;j<labels.size();++j)
                if (grid[i][j]!=labels[j] && !grid[i][j].empty()) labels[j]+=" "+grid[i][j];
        }
        std::size_t title=0;
        for (std::size_t j=0;j<labels.size();++j) {
            if (One(labels[j],{"名称","因子名称","アイテム名","料理","工芸品","心得","設備名","生産物",
                   "果樹","農作物","オーダー名","料理名（無印は☆1）","素材名","任務内容","対象日"})) { title=j;break; }
        }
        for (std::size_t n=first;n<grid.size();++n) {
            const auto& cells=grid[n];
            if (labels.size()!=cells.size() || cells[title].empty() || cells[title].size()>180) continue;
            Note item{cells[title],0,{}};
            if (labels[title]=="Lv") item.title="農園 Lv."+item.title;
            else if (item.title.size()<=5 && !labels[title].empty()) item.title=labels[title]+" "+item.title;
            for (std::size_t c=0;c<cells.size();++c) {
                if (c==title || labels[c].empty() || One(labels[c],{"画像","アイコン","説明文"})) continue;
                Field(item,labels[c],cells[c]);
            }
            if (item.fields.empty()) continue;
            Field(item,"資料",page);
            if (caption!=page && caption!=item.title) Field(item,"項目",caption);
            auto key=std::to_string(number)+"-"+Token(cells[title]);
            auto full=Text(feed.section)+"/"+key;
            if (out.notes.contains(full)) key+="-"+std::to_string(n);
            keep(std::move(item),std::move(key));
        }
    }
    return true;
}
inline bool Roster(const Feed& feed,View body,Edition& out) {
    if (feed.site=="bwiki") return Bwiki(feed,body,out);
    if (feed.site=="archive") return Archive(feed,body,out);
    if (feed.site=="wikiru") return Japan(feed,body,out);
    return false;
}

inline bool Cards(const Feed& feed,View html,Edition& out) {
    const bool guide=feed.path.ends_with("/guides/"),animal=feed.path.ends_with("/kibo/");
    const bool gear=feed.path.ends_with("/anima/");
    View marker=guide?"class=\"guide-card\"":animal?"<article class=\"kibo-card ":gear?"<article class=\"anima-card ":"<article class=\"pick ";
    while (!html.empty()) {
        auto card=Block(html,marker,guide?"</a>":"</article>");
        if (card.empty()) break;
        auto title=gear?card.find("class=\"anima-name\""):0;
        if (title==View::npos) continue;
        auto url=Between(card.substr(title),"href=\"","\"");
        if (!url.starts_with("/"+Text(feed.path))) continue;
        Note n;
        auto targets=card;
        Text crew;
        if (guide) {
            n.title=TextOnly(Between(card,"<strong>","</strong>"));
            Field(n,"publication",TextOnly(Between(card,"<time>","</time>")));
        } else if (animal) {
            n.title=TextOnly(Between(card,"class=\"kibo-card-name\">","</span>"));
            Field(n,"dex",TextOnly(Between(card,"class=\"kibo-card-no\">","</span>")));
            auto tags=Between(card,"class=\"anima-tags\">","</a>");
            auto text=TextOnly(tags);
            if (!text.empty()) Field(n,"tags",text);
            while (!targets.empty()) {
                auto chip=Block(targets,"<a title=\"","</a>");
                Join(crew,Attribute(chip,"title"));
            }
            Field(n,"partners",crew);
        } else if (gear) {
            n.title=TextOnly(Between(card.substr(title),">","</h3>"));
            Field(n,"tags",TextOnly(Between(card,"class=\"anima-tags\">","</div>")));
            Field(n,"signature",Between(card,"class=\"anima-sig\" title=\"","\""));
            while (!targets.empty()) {
                auto chip=Block(targets,"class=\"anima-best-chip","</a>");
                Join(crew,TextOnly(Between(chip,"<span>","</span>")));
            }
            Field(n,"partners",crew);
            targets=card;
            while (!targets.empty()) {
                auto stat=Block(targets,"<dt>","</dd>");
                if (stat.empty()) break;
                auto start=stat.find("<dd>");
                if (start!=View::npos)
                    Field(n,TextOnly(Between(stat,"<dt>","</dt>")),TextOnly(stat.substr(start+4)));
            }
        } else {
            n.title=TextOnly(Between(card,"<strong>","</strong>"));
            Field(n,"role",TextOnly(Between(card,"class=\"pick-role\">","</span>")));
            Field(n,"stars",Between(card,"aria-label=\"","\""));
            while (!targets.empty()) {
                auto chip=Block(targets,"class=\"pick-el ","</span>");
                Join(crew,Attribute(chip,"title"));
            }
            Field(n,"elements",crew);
        }
        Add(feed,out,url,std::move(n));
    }
    return true;
}
