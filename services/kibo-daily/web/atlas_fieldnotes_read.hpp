#pragma once
#include "atlas_fieldnotes.hpp"
#include "atlas_client.hpp"
#include "atlas_ratings.hpp"
#include "atlas_farmplan.hpp"
#include <algorithm>
#include <set>

namespace kibo::web::sources::facts::read {
// Public guide markup never reaches the client. Use only visible, bounded
// table cells. Ignore rich descriptions, names in comments and embedded code.
inline View Slice(View text,View open,View close) {
    auto p=text.find(open);
    if (p==View::npos) return {};
    text.remove_prefix(p+open.size());
    auto q=text.find(close);
    return q==View::npos?View{}:text.substr(0,q);
}
inline Text Plain(View in) {
    if (in.size()>120000) return {};
    Text out;
    bool space=false;
    while (!in.empty() && out.size()<540) {
        if (in.front()=='<') {
            auto j=in.find('>');
            if (j==View::npos) break;
            auto tag=in.substr(1,j-1);
            in.remove_prefix(j+1);
            if (tag.starts_with("br") || tag.starts_with("/span") || tag.starts_with("/a") ||
                tag.starts_with("/div") || tag.starts_with("/li") || tag.starts_with("/b")) space=true;
            if (tag.starts_with("img ") && out.empty()) {
                auto alt=Slice(tag,"alt=\"","\"");
                if (!alt.empty() && alt.size()<100 && Cell(alt) && in.find(alt)==View::npos) {
                    out=alt;space=true;
                }
            }
            continue;
        }
        if (static_cast<unsigned char>(in.front())<=32 || in.starts_with("&nbsp;")) {
            space=true;in.remove_prefix(in.front()=='&'?6:1);continue;
        }
        if (space && !out.empty()) out+=' ';
        space=false;
        if (in.front()=='&') {
            constexpr std::pair<View,View> codes[]={{"&amp;","&"},{"&apos;","'"},{"&#039;","'"},{"&#39;","'"},
                {"&quot;","\""},{"&#x27;","'"},{"&times;","×"},{"&ndash;","–"},{"&mdash;","—"},{"&#x2F;","/"}};
            bool used=false;
            for (auto [code,to]:codes) if (in.starts_with(code)) {
                out+=to;in.remove_prefix(code.size());used=true;break;
            }
            if (used) continue;
        }
        out+=in.front();in.remove_prefix(1);
    }
    return out;
}
inline bool Tag(View html,std::size_t pos,View tag) {
    if (pos>=html.size() || html[pos]!='<' || !html.substr(pos+1).starts_with(tag)) return false;
    return pos+1+tag.size()<html.size() && (html[pos+1+tag.size()]=='>' || html[pos+1+tag.size()]<=32);
}
inline std::size_t Next(View html,View tag,std::size_t at) {
    while ((at=html.find('<',at))!=View::npos) {
        if (Tag(html,at,tag)) return at;
        ++at;
    }
    return View::npos;
}
inline View Inside(View html,View tag,std::size_t& at) {
    if (!Tag(html,at,tag)) return {};
    auto p=html.find('>',at+tag.size()+1);
    if (p==View::npos) {at=html.size();return {};}
    const auto close="</"+Text(tag)+">";
    auto to=html.find(close,p+1);
    if (to==View::npos) {at=html.size();return {};}
    at=to+close.size()-1;
    return html.substr(p+1,to-p-1);
}
inline Text First(View html,View tag) {
    auto at=Next(html,tag,0);
    return Plain(Inside(html,tag,at));
}
inline bool Blocked(View s) {
    for (auto key:{"コメント","雑談","広告","ファンアート","掲示板","注目記事","関連記事","ほかの記事","質問","招待コード",
        "プライバシー","リプライ","反応まとめ","連絡先","人気記事","外部リンク","Author","Related articles","今日のおすすめ",
        "商品紹介","Related Guides","编辑团队","编辑推荐","Account","Payment","Copied","Comments","More guides"})
        if (s.find(key)!=View::npos) return true;
    return false;
}
inline bool Add(Guide& g,Sheet s);
#include "atlas_contest_read.inc"
#include "atlas_walk_read.inc"
#include "atlas_regions_read.inc"
#include "atlas_soul_read.inc"
#include "atlas_client_read.inc"
#include "atlas_ratings_read.inc"
#include "atlas_orchard_read.inc"
inline bool Candidate(View host,View path) {
    if (!SafePath(host,path)) return false;
    auto* site=Find(host);if (!site) return false;
    Page p{Text(path),{},{},0};if (!Classify(*site,p)) return false;
    View language;
    auto key=Subject(*site,path,language);
    if (ratings::Find(host,path) || client::Known(host,path)) return true;
    if (host=="kibosoku") return One(key,{"archives/cv-list","archives/reroll-guide",
        "archives/gentei-gacha-muka-kin-shisan","archives/limited-gacha-tenjou-hikitsugi",
        "archives/nenmatsu-kisei-smartphone","archives/kibo-list","archives/character-list","archives/maint-update-1217",
        "archives/asatsuyu-okurimono-1214","archives/osusume-party-hensei-x-matome","archives/skill-shuusei-owabi-1217",
        "archives/device-spec","archives/predownload-guide","archives/four-region-launch"});
    if (host=="gamerch") return Number(key)>0 && key!="1036686";
    if (host=="nod") return FieldKind(path)!=FieldPage::None;
    if (LevelPage(host,path)) return true;
    if (host=="ennead") return key.starts_with("star-blessings/") || One(key,{"requests/abyss","requests/crisis-hunts"}) ||
        key.starts_with("gear/sets/") || key.starts_with("work/");
    if (host=="dex") return key.starts_with("guides/") && key!="guides/daily-weekly-checklist";
    if (host=="hub") return key.starts_with("guides/") && !key.ends_with("/codes");
    if (host=="tools") return key.starts_with("guides/") || key.starts_with("best-kibo-for/") || key.starts_with("elements/");
    if (host=="ale") return path==farmplan::path || SpiritPage(key);
    if (host=="azupuro") return key=="eggs/route" || ArenaPath(key) || One(key,{"kibo-duel/roles","elements","gacha"});
    if (host=="apcodes") return One(key,{"regions","requirements","tools/can-i-play","tools/pc-spec-check"});
    if (host=="apdb") return One(key,{"teams","f2p-builds","standard-5-star-builds","reroll-guide"});
    if (host=="badagyeol") return key=="kibo";
    return false;
}
inline bool Add(Guide& g,Sheet s) {
    if (g.sheets.size()>=180 || s.rows.empty() || g.Rows()+s.rows.size()>1800 ||
        s.columns.empty() || !Token(s.name,90) || Blocked(s.name)) return false;
    if (std::any_of(g.sheets.begin(),g.sheets.end(),[&](auto& other){return other==s;})) return false;
    g.sheets.emplace_back(std::move(s));
    return true;
}
inline bool Numeric(View v) {return v.find_first_of("0123456789")!=View::npos;}
inline bool Rating(View heading) {
    return heading.find("ランク")!=View::npos || heading.find("Tier")!=View::npos ||
        heading.find("ティア")!=View::npos || heading.find("おすすめ度")!=View::npos;
}
// Drop editorial/review columns rather than publishing truncated sentences.
inline bool Commentary(View v) {
    for (auto s:{"Advice","Comment","Description","Tips","Notes","How to","How it","how to","Why ","What to",
        "What it","Action","Explanation","Reason","Details","Opinion","Strategy","Effect text","Recommended if",
        "Pros","Cons","Use case","Recommendation","Gameplay","Best for","When to","Verdict","Mistake",
        "Note","Summary","Reason","Problem","What that means","Tips and tricks","评价","評價","評価理由","おすすめ理由",
        "注意点","運用","解説","説明","ポイント","おすすめポイント","コメント","摘要","建議","建议","备注","備註",
        "说明","說明","描述","理由","策略","攻略","メモ","解決","對策","心得","为什么","為什麼","用途","說法"})
        if (v.find(s)!=View::npos) return true;
    return false;
}
inline bool Compact(View v) {
    if (!Cell(v) || Blocked(v) || v=="—") return false;
    for (auto term:{"▼","▲","▶","http","@","抜粋","· by ","Click"," should "," you "," your "," is the "," you",
        " like "," for the "," to the ","を確認","すると","すること","まとめ","しましょう","おすすめです","です","ます","ください",
        "请","請","建议","建議","如果","点击","點選","可以","以免","适合","適合","记得","記得"})
        if (v.find(term)!=View::npos) return false;
    if (v.find("→")!=View::npos) return Numeric(v) && Token(v,82);
    return Numeric(v)?Token(v,48) : Token(v,34) && std::count(v.begin(),v.end(),' ')<6;
}
#include "atlas_reference_read.inc"
inline void Prune(Guide& g,View host,Sheet sheet) {
    if (sheet.name.find("CBT")!=Text::npos || sheet.name.find("βテスト")!=Text::npos ||
        sheet.name.find("テスト版")!=Text::npos) return;
    if (host=="hub") {
        bool data=false;
        for (auto& c:sheet.columns) {
            if (One(c,{"灵子","靈子","Anima","アニマ","幼年期","成长期","成長期","Baby","Juvenile","種子","种子","Seed",
                "保底上限","Hard pity cap","天井","角色","职业","角色名","Character","キャラクター","キャラ","属性与定位",
                "主力","常见队友","常見隊友","攻击属性","攻擊屬性","Attack element","攻撃属性","元素","元素属性","Element",
                "商店入口","使用货币","使用貨幣","Currency","Shop","Shop entry","種","通貨","属性","主力角色","首选阵容",
                "阵容方案","陣容方案","Team","パーティ","Code","4★","Kibo","キボ","奇波","아니마","속성","캐릭터"})) data=true;
        }
        if (!data) return;
    }
    bool numeric=false;
    for (std::size_t i=sheet.columns.size();i--;) {
        auto& head=sheet.columns[i];
        bool keep=false;
        for (auto& row:sheet.rows) {
            if (!Compact(row[i]) || (host=="hub" && !Numeric(row[i]) && !Token(row[i],18) && row[i].find("＋")==Text::npos)) row[i]="—";
            else keep=true;
        }
        if (!keep || Commentary(head) || Blocked(head) ||
            (host=="kibosoku" && One(head,{"内容","詳細","出典","備考"}))) {
            for (auto& row:sheet.rows) row.erase(row.begin()+i);
            sheet.columns.erase(sheet.columns.begin()+i);
        }
    }
    if (sheet.columns.size()<2) return;
    if (sheet.columns.size()>2 && std::all_of(sheet.rows.begin(),sheet.rows.end(),[](auto& r){return r[0]==r[1];})) {
        for (auto& r:sheet.rows) r.erase(r.begin());
        sheet.columns.erase(sheet.columns.begin());
    }
    std::erase_if(sheet.rows,[&](const auto& row) {
        if (row.front()=="—" || std::all_of(row.begin()+1,row.end(),[](auto& a){return a=="—";})) return true;
        for (auto& v:row) numeric|=Numeric(v);
        return false;
    });
    if (host=="kibosoku" && !numeric && sheet.rows.size()<3) return;
    if (!sheet.rows.empty()) Add(g,std::move(sheet));
}
inline void Table(Guide& g,View host,View raw,const Text& heading) {
    if (heading.empty() || Blocked(heading) || raw.size()>1800000) return;
    Sheet sheet{heading,{},{}};
    bool hasNumber=false;
    std::size_t seen=0;
    for (std::size_t pos=0; pos<raw.size() && sheet.rows.size()<600; ++pos) {
        if (!Tag(raw,pos,"tr")) continue;
        auto tr=Inside(raw,"tr",pos);
        if (tr.empty() || ++seen>700) continue;
        bool header=false,body=false,more=false;
        std::vector<Text> row;
        for (std::size_t c=0;c<tr.size() && row.size()<13;++c) {
            auto type=Tag(tr,c,"th")?"th":Tag(tr,c,"td")?"td":nullptr;
            if (!type) continue;
            if (type[1]=='h') header=true;else body=true;
            auto td=Inside(tr,type,c);
            if (td.find("<script")!=View::npos || td.find("<style")!=View::npos) return;
            Text v=Plain(td);
            if (v.find("CBT")!=Text::npos || v.find("βテスト")!=Text::npos) return;
            if (!Cell(v) && !v.empty()) {
                auto token=Plain(td.substr(0,td.find("<br")));
                if (Cell(token) && (Numeric(token) || host=="gamerch")) v=std::move(token);
                else {more=true;v.clear();}
            }
            if (v.empty()) v="—";
            row.emplace_back(std::move(v));
        }
        if (row.empty() || row.size()>12) continue;
        if (sheet.columns.empty()) {
            if (header && !body && row.size()>=2) {
                if (more || row.front()=="—") return;
                sheet.columns=std::move(row);
                continue;
            }
            if (row.size()<2 || row.size()>4) return;
            sheet.columns.assign(row.size(),"—");
            if (row.size()==2 && host=="gamerch" && header) sheet.columns={"項目","値"};
        }
        if (row.size()!=sheet.columns.size() || row.front()=="—" || row==sheet.columns || Blocked(row.front())) continue;
        if (host=="gamerch" && Rating(heading) && row.size()==2 && sheet.columns.front()=="キャラ") {
            sheet.columns[1]="ランク";row[1]=heading;
            if (!Cell(heading)) continue;
        }
        bool value=false;
        for (std::size_t i=1;i<row.size();++i) value|=row[i]!="—";
        if (!value) continue;
        if (host=="gamerch" && row.size()==2 && sheet.columns.front()=="項目" && !Numeric(row[1]) && !Rating(heading)) continue;
        if (std::any_of(row.begin(),row.end(),[](auto& v){return Numeric(v);})) hasNumber=true;
        if (sheet.rows.empty() || sheet.rows.back()!=row) sheet.rows.push_back(std::move(row));
    }
    if (sheet.rows.empty() || (!hasNumber && !Rating(heading) && sheet.rows.size()<2)) return;
    if (sheet.columns.front()=="—" && !hasNumber) return;
    Prune(g,host,std::move(sheet));
}
inline void Stars(Guide& g,View segment,const Text& heading,bool jp) {
    if (!One(heading,{"授与コスト","Bestow cost"})) return;
    auto box=Plain(segment.substr(0,segment.find("</section>")));
    auto p=box.rfind(" ×");
    if (p==Text::npos) return;
    auto first=box.find(" ×");
    if (p==first || box.substr(0,first)!=g.title) return;
    auto split=box.find(' ',first+2);
    if (split>=p) return;
    Sheet s{heading,{jp?"素材":"Material",jp?"数量":"Quantity"},{{g.title,box.substr(first+1,split-first-1)},
        {box.substr(split+1,p-split-1),box.substr(p+1)}}};
    if (Numeric(s.rows[0].back()) && Numeric(s.rows[1].back())) Add(g,std::move(s));
}
inline void List(Guide& g,View segment,const Text& heading,View subject,bool jp) {
    if (!Token(heading,90) || Blocked(heading) || segment.empty()) return;
    bool quest=subject.starts_with("requests/");
    bool gear=subject.starts_with("gear/sets/");
    if (!quest && !gear && !subject.starts_with("star-blessings/")) return;
    if (!quest && !gear) Stars(g,segment,heading,jp);
    if (segment.find("<script")!=View::npos || segment.find("<style")!=View::npos) return;
    bool gated=quest && (heading.find("★")!=Text::npos || heading.find("Cumulative")!=Text::npos);
    bool cast=One(heading,{"キャラクター","Characters"});
    Sheet sheet{heading,{jp?"項目":"Entry"},{}};
    if (gated) sheet.columns={jp?"条件":"Condition",jp?"報酬":"Reward"};
    if (cast) sheet.columns={jp?"キャラクター":"Character",jp?"昇臨度":"Ascension"};
    std::set<std::vector<Text>> seen;
    Text goal;
    for (std::size_t pos=0;pos<segment.size() && sheet.rows.size()<160;++pos) {
        if (!Tag(segment,pos,"li")) continue;
        auto end=segment.find("</li>",pos+3);
        if (end==View::npos) break;
        auto token=segment.substr(pos,end-pos);
        auto leaf=token.rfind("<li");
        if (leaf!=View::npos && leaf>0) {
            if (gated) goal=Plain(token.substr(0,token.find("<ul")));
            token.remove_prefix(leaf);
        }
        pos=end+4;
        auto label=Plain(token);
        if (quest) {
            auto item=Slice(token,"title=\"","\"");
            if (Cell(item) && Numeric(item) && item.find("×")!=View::npos) label=item;
            if (label.find_first_not_of("0123456789 ,×")==View::npos) {
                item=Slice(token,"alt=\"","\"");
                if (!Cell(item) || item==label) continue;
                label=Text(item)+" "+label;
            }
        }
        if (label.starts_with("★") && label.find("★ ")==0 && !gated && label.size()<=4) continue;
        if (!Cell(label) || label==heading || label=="/" || label=="—" || label=="★" ||
            Blocked(label) || (quest && !Numeric(label) && label.find("★")==View::npos)) continue;
        std::vector<Text> row{label};
        if (gated) {
            if (!Cell(goal)) continue;
            row={goal,label};
        } else if (cast) {
            auto part=label.rfind(jp?" 昇臨度":" Ascension ");
            if (part==Text::npos) continue;
            row={label.substr(0,part),label.substr(part+1)};
        }
        if (seen.insert(row).second) sheet.rows.push_back(std::move(row));
    }
    if (!sheet.rows.empty()) Add(g,std::move(sheet));
}
inline void Contract(Guide& g,View section,const Text& level,bool jp) {
    auto title=Slice(section,"<summary","</summary>");
    auto base=Next(title,"span",0);
    while (base!=View::npos) {
        auto at=base;
        auto s=Inside(title,"span",at);
        if (Next(s,"span",0)==View::npos && !s.empty() && s.front()!='<' && Cell(Plain(s))) break;
        base=Next(title,"span",base+1);
    }
    auto task=Plain(Inside(title,"span",base));
    if (!Cell(task) || Blocked(task)) return;
    auto detail=level+" · "+task;
    std::size_t at=0;
    while ((at=Next(section,"h3",at))!=View::npos) {
        auto label=Plain(Inside(section,"h3",at));
        if (at>=section.size()) break;
        auto end=section.find("</section>",at);
        if (end==View::npos) break;
        if (Cell(label)) List(g,section.substr(at+1,end-at-1),detail+" · "+label,"requests/crisis-hunts",jp);
        at=end+1;
    }
}
inline void Slots(Guide& guide,View remaining,const Text& character,View language) {
    // The public equipment tables put slot 1/2 soul essences in a separate
    // list. Keep the item and fourth-attribute value, not the surrounding text.
    auto head=Next(remaining,"ul",0);
    if (head==View::npos || head>120) return;
    auto html=Inside(remaining,"ul",head);
    if (html.empty() || html.size()>16000) return;
    const bool ja=language=="ja",tw=language=="tw";
    Sheet sheet{character,{ja?"スロット":tw?"欄位":"Slot",ja?"アニマ":tw?"靈子":"Soul Essence",
        ja?"Lv.100 · 第4枠":tw?"Lv.100 · 第 4 詞條":"Lv.100 · 4th stat"},{}};
    std::size_t at=0;
    while ((at=Next(html,"li",at))!=View::npos) {
        auto li=Inside(html,"li",at);
        if (at>=html.size()) break;
        ++at;
        auto title=First(li,"strong");
        if (title.find("100")==Text::npos || title.find("4")==Text::npos) continue;
        auto pos=title.find_first_of("12");
        if (pos==Text::npos || title.find("100")<=pos) continue;
        auto slot=title.substr(pos,1);
        std::size_t n=0;
        while ((n=Next(li,"em",n))!=View::npos) {
            auto item=Plain(Inside(li,"em",n));
            if (n>=li.size()) break;
            ++n;
            auto next=li.substr(n,li.find("<",n)-n);
            auto v=Slice(next,"(",")");
            if (v.empty()) v=Slice(next,"（","）");
            if (!Cell(item) || !Token(v,44) || !Numeric(v) || v.find("★")==View::npos) continue;
            Text value(v);
            for (auto cut=value.find("，");cut!=Text::npos;cut=value.find("，")) value.replace(cut,3,", ");
            if (Cell(value)) sheet.rows.push_back({slot,item,value});
        }
    }
    if (!sheet.rows.empty() && sheet.rows.size()<25) Add(guide,std::move(sheet));
}
inline Guide Parse(View host,View path,View raw) {
    if (!Candidate(host,path) || raw.size()<900 || raw.size()>4*1024*1024 ||
        raw.find("<title>Just a moment")!=View::npos || raw.find("<title>Access denied")!=View::npos) return {};
    auto* site=Find(host);
    View lang;auto subject=Subject(*site,path,lang);
    auto name=First(raw,"h1");
    if (name.empty()) name=First(raw,"title");
    if (!Token(name,128) || Blocked(name) || name.find("404")!=View::npos || name.find("CBT")!=View::npos) return {};
    if (host=="nod") return FieldData(path,raw,name);
    if (host=="azupuro" && subject=="eggs/route") return WalkData(raw,name);
    if (host=="azuwiki") if (auto* publisher=ratings::Find(host,path))
        return RankTables(*publisher,raw.substr(0,raw.find("</main>")));
    Guide g{name,{}};
    auto at=Next(raw,"main",0);
    if (at==View::npos) at=Next(raw,"article",0);
    if (at==View::npos) at=Next(raw,"h1",0);
    if (at==View::npos) return {};
    raw.remove_prefix(at);
    // The slider follows the article, still inside the same main element.
    if (LevelPage(host,path)) return LevelTable(raw.substr(0,raw.find("</main>")),name);
    for (auto end:{"</main>","</article>","<footer","id=\"comments\"","id=\"comment\"","id=\"comment-list\"","class=\"comments-area"})
        raw=raw.substr(0,raw.find(end));
    if (host=="ale" && path==farmplan::path) return FarmTable(raw);
    if (auto* publisher=ratings::Find(host,path)) return RankTables(*publisher,raw);
    if (client::Known(host,path)) return Specs(host,raw);
    if (host=="ale" && SpiritPage(subject)) return SpiritTable(raw);
    if (host=="azupuro" && ArenaPath(subject)) return ArenaData(subject,raw);
    const bool jp=lang=="ja";
    const bool crisis=host=="ennead" && subject=="requests/crisis-hunts";
    const bool abyss=host=="ennead" && subject=="requests/abyss";
    if (abyss) raw=raw.substr(0,raw.find("<details"));
    Text category;
    auto mark=name;
    Text lead,caption;
    std::size_t group=0;
    for (std::size_t i=0;i<raw.size() && g.sheets.size()<180;++i) {
        if (raw[i]!='<') continue;
        if (raw.substr(i).starts_with("<!--")) {
            auto n=raw.find("-->",i+4);if (n==View::npos) break;
            i=n+2;continue;
        }
        if (Tag(raw,i,"script") || Tag(raw,i,"style") || Tag(raw,i,"nav")) {
            auto tag=Tag(raw,i,"script")?"script":Tag(raw,i,"style")?"style":"nav";
            auto a=i;
            Inside(raw,tag,i);if(a==i)break;
            continue;
        }
        if (crisis && Tag(raw,i,"details")) {
            auto body=Inside(raw,"details",i);
            if (!body.empty() && !category.empty()) Contract(g,body,category,jp);
            continue;
        }
        if (Tag(raw,i,"h2") || Tag(raw,i,"h3") || Tag(raw,i,"h4")) {
            if (host=="ennead" && !crisis && group<i && group) List(g,raw.substr(group,i-group),mark,subject,jp);
            auto tag=raw.substr(i+1,2);
            auto title=Plain(Inside(raw,tag,i));
            mark=Token(title,90)?title:name;lead.clear();
            caption.clear();
            if (tag=="h2") category=mark;
            if (abyss && tag=="h3" && mark.find("★")!=Text::npos && !category.empty())
                mark=category+" · "+mark;
            if (Blocked(mark)) {group=0;continue;}
            group=i+1;
        } else if (host=="dex" && Tag(raw,i,"summary")) {
            auto tmp=i;
            auto title=Plain(Inside(raw,"summary",tmp));
            caption=Token(title,82) && !Blocked(title) && title.find('?')==Text::npos?title:Text{};
        } else if (host=="dex" && Tag(raw,i,"strong")) {
            auto tmp=i;auto part=Plain(Inside(raw,"strong",tmp));
            if (Cell(part) && part.find(" — ")!=Text::npos) lead=part;
        } else if (Tag(raw,i,"table")) {
            auto begin=i;
            auto tab=Inside(raw,"table",i);if (begin==i) break;
            auto title=lead.empty()?(caption.empty()?mark:caption):lead;
            if (host=="dex" && !lead.empty() && lead.find(" — ")!=View::npos) title=lead.substr(0,lead.find(" — "));
            if (Token(title,90)) {
                if ((host=="kibosoku" && !One(subject,{"archives/cv-list","archives/reroll-guide",
                        "archives/gentei-gacha-muka-kin-shisan","archives/limited-gacha-tenjou-hikitsugi"})) ||
                    (host=="gamerch" && One(subject,{"1036512","1036679","1036355","1037402"})) ||
                    (host=="hub" && (One(lang,{"ko","en"}) && subject=="guides/kibo-capture-and-raising")) ||
                    (host=="hub" && subject=="guides/minamoto-chiyo-build") ||
                    (host=="hub" && subject=="guides/tushan-xiaoyu-build"))
                    Reference(g,host,subject,tab);
                else Table(g,host,tab,title);
                if (host=="dex" && subject=="guides/character-builds-guide" && i<raw.size() && !lead.empty())
                    Slots(g,raw.substr(i+1),title,lang);
            }
            lead.clear();caption.clear();
        }
    }
    if (host=="ennead" && !crisis && group && group<raw.size()) List(g,raw.substr(group),mark,subject,jp);
    if (!Validate(g)) return {};
    return g;
}
inline Json Encode(View host,View path,const Revision& v) {
    auto tables=Json::array();
    for (auto& s:v.guide.sheets) tables.push_back(Json::array({s.name,s.columns,s.rows}));
    return Json::array({host,path,v.guide.title,std::move(tables),v.checked,v.day,v.tag,v.modified,v.due});
}
} // namespace kibo::web::sources::facts::read
