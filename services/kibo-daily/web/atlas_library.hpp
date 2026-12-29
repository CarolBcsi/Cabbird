#pragma once

#include "atlas_pets.hpp"

#include <chrono>
#include <stop_token>

namespace kibo::web::library {

using Json=nlohmann::json;
using Text=std::string;
using View=std::string_view;
enum Kind : unsigned { Egg, Talent, Factor, Item, Gear, Count };
inline constexpr std::array<View,Count> paths{"egg","talent","factor","item","gear"};
inline constexpr std::array<View,Count> tables{"pet_egg","home_talent","pet_dna","common_item","accessory"};
inline constexpr std::array<View,Count> guides{"eggs","","factors","items","gear"};
inline constexpr std::array<View,4> languages{"zh-CN","zh-TW","ja-JP","en-US"};
inline constexpr std::array<View,4> editions{"zh-cn","zh-tw","ja","en"};

struct Row {
    Text name,category,icon,slug,effect;
    int rank{-1},group{},extra{},score{};
    std::vector<int> pool;
};

// Published pool weights, time and possible egg modifiers. These belong to
// the source edition; player outcomes are never added to the catalogue.
using Weights=std::map<int,int>;
// Extra fields are optional on old snapshots. Each ratio is bound to
// the original pool number, never to the display order of its members.
struct EggRule {
    int probabilities{},guarantee{},limit{},repeat{},builder{};
    int sumMin{},sumMax{},gradeMin{},gradeMax{};
    Weights chances,amount,quality,innate,appearances;
};
struct Incubation {
    int seconds{};
    Weights quantities,traits,guarantees;
    std::vector<std::pair<int,Weights>> groups;
};
struct Incubator {
    std::map<int,std::pair<Text,Text>> labels;
    std::map<int,Incubation> eggs;
    std::map<int,EggRule> rules;
};
struct Source {
    std::shared_ptr<const Incubator> hatch;
    std::map<int,Row> rows;
    // The Wiki keys its items by the Chinese name and its factors by
    // family, without any game ID. Don't invent IDs for unmatched cards.
    std::map<Text,Row,std::less<>> notes;
};

using Shelf=std::array<std::shared_ptr<const Source>,Count>;
struct Book {
    std::array<Shelf,2> game;   // CN, JP
    std::array<Shelf,2> guide;  // English, Japanese
    std::array<Shelf,4> wiki;   // zh-CN, zh-TW, ja, en
};

inline const Row* Find(const Shelf& shelf,Kind kind,int id) {
    if (kind>=Count || !shelf[kind]) return nullptr;
    const auto& rows=shelf[kind]->rows;
    auto it=rows.find(id);
    return it==rows.end() ? nullptr : &it->second;
}

namespace detail {
using atlas::detail::Decode;
using atlas::detail::String;
using atlas::detail::Label;
using atlas::detail::Number;
using atlas::detail::Numeric;

inline int Positive(View s) {
    if (!Numeric(s,9)) return 0;
    int n=0;
    for (char c:s) n=n*10+c-'0';
    return n;
}
inline bool Plain(View s,std::size_t size) {
    if (s.size()>size) return false;
    for (unsigned char c:s) if (c<32 || c==127 || c=='<' || c=='>') return false;
    return true;
}
inline Text Fact(View s) {
    if (s.empty() || s=="0" || s=="-" || s.size()>2048) return {};
    Text out;
    bool tag=false;
    for (char c:s) {
        if (c=='<') tag=true;
        else if (c=='>') tag=false;
        else if (!tag) out+=c=='\r' || c=='\n' || c=='\t' ? ' ' : c;
    }
    return Plain(out,720) ? out : Text{};
}
inline Text LabelAt(const Json& labels,const Json& key) {
    if (!key.is_string()) return {};
    auto it=labels.find(String(key));
    return it==labels.end() || !it->is_string() ? Text{} : Fact(String(*it));
}

inline bool Slug(View key) {
    return !key.empty() && key.size()<160 && key.front()!='-' && key.back()!='-' &&
        key.find_first_not_of("abcdefghijklmnopqrstuvwxyz0123456789-")==key.npos;
}
inline bool Icon(View key) {
    if (key.empty()) return true;
    if (key.size()>156 || !key.starts_with("/images/ui/icon/") || !key.ends_with(".webp")) return false;
    key.remove_prefix(16); key.remove_suffix(5);
    const auto slash=key.find('/');
    return slash>0 && slash<32 && slash+1<key.size() && key.find('/',slash+1)==key.npos &&
        key.find_first_not_of("abcdefghijklmnopqrstuvwxyz0123456789/_-")==key.npos;
}
inline Text Texture(View texture) {
    const auto path=texture.substr(0,texture.find(','));
    if (!path.starts_with("UI/Icon/") || !path.ends_with(".png")) return {};
    auto key="/images/"+Text(path.substr(0,path.size()-4))+".webp";
    for (char& c:key) if (c>='A' && c<='Z') c=static_cast<char>(c-'A'+'a');
    return Icon(key) ? key : Text{};
}
inline bool Valid(const Row& r) {
    return Label(r.name) && Plain(r.category,360) && Icon(r.icon) && (r.slug.empty() || Slug(r.slug)) &&
        Plain(r.effect,720) && r.rank>=-1 && r.rank<=100 && r.group>=0 && r.group<=999999999 &&
        r.extra>=0 && r.extra<=999999999 && r.score>=-1000000 && r.score<=1000000 &&
        r.pool.size()<=512 && std::all_of(r.pool.begin(),r.pool.end(),[](int n){ return n>0 && n<=999999999; });
}
inline bool Add(Source& s,int id,Row r) {
    return id>0 && id<=999999999 && s.rows.size()<8192 && Valid(r) && s.rows.emplace(id,std::move(r)).second;
}
inline bool Note(Source& s,View key,Row r) {
    return Label(key) && Valid(r) && s.notes.size()<8192 && s.notes.emplace(key,std::move(r)).second;
}
inline bool Complete(const Source& s,const Source* prior,Kind kind) {
    constexpr std::size_t minimum[]{80,90,110,800,130};
    const auto size=s.rows.size()+s.notes.size();
    if (size<minimum[kind] || size>8192) return false;
    return !prior || (s.rows.size()>=prior->rows.size() && s.notes.size()>=prior->notes.size());
}

inline void Append(Text& text,View part) {
    if (part.empty()) return;
    if (!text.empty()) text+=" · ";
    text+=part;
}

#include "atlas_incubation.inc"

inline bool Effects(Source& factors,View raw,const char* locale,std::stop_token stop) {
    if (raw.empty() || raw.size()>10*1024*1024) return false;
    using Event=Json::parse_event_t;
    std::map<Text,int,std::less<>> keys;
    auto keep=[&](int depth,Event ev,Json& row) {
        if (ev==Event::key && depth==3) {
            auto key=String(row);
            if (!key.empty() && (key.front()=='-' || (key.front()>='0' && key.front()<='9')))
                return keys.contains(key);
        }
        if (depth==2 && ev==Event::object_end && row.contains("skillId")) {
            int id=Number(row.at("skillId"));
            if (!stop.stop_requested() && factors.rows.contains(id) && row.at("level")==1)
                keys.emplace(String(row.at("skillDescribe")),id);
            return false;
        }
        return true;
    };
    const auto doc=Json::parse(raw,keep,false);
    if (stop.stop_requested() || !doc.is_object() || doc.at("name")!="skill_level") return false;
    const auto& labels=doc.at("texts").at(locale);
    for (auto& [key,id]:keys) {
        const auto text=labels.find(key);
        if (text!=labels.end() && text->is_string()) factors.rows.at(id).effect=Fact(String(*text));
    }
    return !keys.empty() && !labels.empty();
}
} // namespace detail

template<class Fetch>
inline bool Update(Book& book,bool jp,Fetch&& fetch,std::stop_token stop) {
    using namespace detail;
    auto next=book.game[jp];
    auto lang=jp ? "ja-JP" : "zh-CN";
    auto load=[&](View key){ return atlas::detail::Table(fetch(key),key); };
    auto labels=[&](View key,const char* field) {
        std::map<int,Text> out;
        const auto data=load(key);
        const auto& strings=data.at("texts").at(lang);
        for (const auto& row:data.at("rows"))
            out.emplace(Number(row.at("id")),LabelAt(strings,row.at(field)));
        return out;
    };
    try {
        const auto groups=labels("common_item_type","typeName");
        const auto sets=labels("accessory_set","name");
        const auto jobs=labels("home_labor_type","name");
        for (Kind kind : {Egg,Talent,Factor,Item,Gear}) {
            if (stop.stop_requested()) return false;
            auto source=std::make_shared<Source>();
            const Json data=load(tables[kind]);
            const auto& names=data.at("texts").at(lang);
            for (const auto& row:data.at("rows")) {
                const int id=Number(row.at(kind==Talent ? "talentId" : "id"));
                Row r;
                r.name=LabelAt(names,row.at(kind==Talent ? "talentName" : "name"));
                r.rank=Number(row.at(kind==Talent ? "talentLevel" : "rarity"),100);
                if (r.rank<0) return false;
                if (kind==Egg) {
                    r.effect=LabelAt(names,row.at("desc"));
                } else if (kind==Talent) {
                    r.group=Number(row.at("talentGroupId"));
                    r.extra=Number(row.at("laborTypeId"));
                    if (auto it=jobs.find(r.extra);it!=jobs.end()) r.category=it->second;
                    r.effect=LabelAt(names,row.at("talentDescription"));
                } else if (kind==Gear) {
                    r.group=Number(row.at("setId"));
                    r.extra=Number(row.at("type"));
                    if (auto it=sets.find(r.group);it!=sets.end()) r.category=it->second;
                    r.icon=Texture(String(row.at("texture")));
                } else if (kind==Item) {
                    r.group=Number(row.at("type"));
                    if (auto it=groups.find(r.group);it!=groups.end()) r.category=it->second;
                } else if (kind==Factor) {
                    r.group=Number(row.at("type"));
                    r.score=row.at("gradeScore").get<int>();
                    r.extra=Number(row.at("evoDnaId"));
                }
                if (!Add(*source,id,std::move(r))) return false;
            }
            if (!Complete(*source,next[kind].get(),kind)) return false;
            if (kind==Egg) {
                auto pool=load("egg_poolitem");
                if (!EggPools(*source,data,pool,load("egg_pooltype"),load("egg_affix"),lang)) return false;
                const bool extended=next[kind] && next[kind]->hatch && !next[kind]->hatch->rules.empty();
                if (!EggRules(*source,data,pool,load) && extended) return false;
            }
            if (kind==Factor && !Effects(*source,fetch("skill_level"),lang,stop)) return false;
            next[kind]=std::move(source);
        }
    } catch (const Json::exception&) { return false; }
    book.game[jp]=std::move(next);
    return true;
}

namespace detail {
// Read only the public listing's typed values, never script or free-form
// markup. Asset and article paths are reconstructed on allow-listed hosts.
inline bool Guide(Source& out,Kind kind,bool jp,View html,const Book& book) {
    if (html.empty() || html.size()>2*1024*1024 || html.find("</html>")==html.npos) return false;
    constexpr std::array<View,Count> keys{"eggs","","families","view","pieces"};
    const auto key=keys[kind];
    const auto pos=html.find("{&quot;"+Text(key)+"&quot;:");
    if (pos==html.npos) return false;
    const auto end=html.find('"',pos);
    if (end==html.npos) return false;
    const auto doc=Json::parse(Decode(html.substr(pos,end-pos)),nullptr,false);
    if (!doc.is_object() || doc.at("locale").at(1)!=(jp?"ja":"en")) return false;
    const auto& body=doc.at(key).at(1);
    const auto& rows=kind==Item ? body.at("items").at(1) : body;
    if (!rows.is_array() || rows.size()>8192) return false;
    std::map<Text,int,std::less<>> slots;
    std::map<int,Text> groups;
    std::map<Text,Text,std::less<>> origins;
    if (kind==Gear) {
        if (auto source=book.game[jp][Gear]) {
            for (const auto& [id,r]:source->rows)
                if (!r.icon.empty() && !slots.emplace(r.icon,id).second) slots[r.icon]=0;
        }
    } else if (kind==Item) {
        for (const auto& type:body.at("types").at(1)) {
            const auto& x=type.at(1);
            groups.emplace(Number(x.at("id").at(1)),String(x.at("name").at(1)));
        }
        for (const auto& origin:body.at("sourceKinds").at(1)) {
            const auto& x=origin.at(1);
            origins.emplace(String(x.at("kind").at(1)),String(x.at("label").at(1)));
        }
    }

    for (const auto& object:rows) {
        const auto& x=object.at(1);
        const auto slug=String(x.at("slug").at(1));
        if (!Slug(slug)) return false;
        if (kind==Factor) {
            for (const auto& t:x.at("tiers").at(1)) {
                const auto& tier=t.at(1);
                Row r;
                r.name=String(tier.at("name").at(1));
                r.category=String(x.at("name").at(1));
                r.slug=slug;
                r.group=Number(x.at("id").at(1));
                r.rank=Number(tier.at("tier").at(1),100);
                r.score=tier.at("gradeScore").at(1).get<int>();
                if (!Add(out,Number(tier.at("id").at(1)),std::move(r))) return false;
            }
            continue;
        }
        Row r;
        r.name=String(x.at("name").at(1));
        r.slug=slug;
        r.icon=String(x.at("icon").at(1));
        int id=0;
        if (kind==Gear) {
            r.category=String(x.at("slotName").at(1));
            const auto& set=x.at("setName").at(1);
            if (set.is_string()) Append(r.category,String(set));
            for (const auto& piece:x.at("main").at(1)) {
                const auto& stat=piece.at(1);
                Append(r.effect,Text(String(stat.at("name").at(1)))+" "+Text(String(stat.at("max").at(1))));
            }
            r.rank=Number(x.at("rarity").at(1),100);
            if (auto it=slots.find(r.icon);it!=slots.end()) id=it->second;
            if (!id) {
                if (!Note(out,r.slug,r)) return false;
                continue;
            }
        } else if (kind==Egg) {
            id=Positive(slug.substr(0,slug.find('-')));
            r.rank=Number(x.at("stars").at(1),100);
            r.extra=Number(x.at("hatchCount").at(1),10000);
            const auto& e=x.at("element").at(1);
            if (e.is_object()) r.category=String(e.at("name").at(1));
            // The listing contains at most four highlights, not the full pool.
            for (const auto& top:x.at("top").at(1)) {
                const auto icon=String(top.at(1).at("icon").at(1));
                constexpr View pet="/images/ui/icon/pet/tex_icon_pet_";
                if (icon.starts_with(pet) && icon.ends_with(".webp") && icon.size()>pet.size()+5)
                    if (int n=Positive(icon.substr(pet.size(),icon.size()-pet.size()-5))) r.pool.push_back(n);
            }
        } else {
            id=Number(x.at("id").at(1));
            r.rank=Number(x.at("stars").at(1),100);
            if (auto it=groups.find(Number(x.at("type").at(1)));it!=groups.end()) r.category=it->second;
            for (const auto& s:x.at("sources").at(1)) {
                auto it=origins.find(String(s.at(1)));
                if (it!=origins.end()) Append(r.effect,it->second);
            }
        }
        if (!Add(out,id,std::move(r))) return false;
    }
    return true;
}

inline Text Between(View input,View open,View close) {
    const auto from=input.find(open);
    if (from==input.npos) return {};
    input.remove_prefix(from+open.size());
    const auto to=input.find(close);
    return to==input.npos ? Text{} : Decode(input.substr(0,to));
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

inline Text FactorValues(View area) {
    // The visible Wiki family card contains one to three tier/value pairs.
    // Preserve the source labels and the original units separately.
    // Single-grade rows carry an extra "one" class. Stop at either
    // row layout before looking for a second effect.
    auto next=area.find("<div class=\"fcrow");
    area=area.substr(0,std::min(next,std::size_t{16000}));
    Text facts;
    for (int i=0;i<3;++i) {
        auto pos=area.find("<div class=\"fcfx\">");
        if (pos==area.npos) break;
        area.remove_prefix(pos+18);
        auto label=Between(area,"<small>","</small>");
        auto start=area.find("</small>");
        if (label.empty() || start==area.npos) break;
        area.remove_prefix(start+8);
        auto end=area.find("</div>");
        if (end==area.npos) break;
        auto value=TextOnly(area.substr(0,end));
        if (value.empty() || !Plain(value,520) || !Plain(label,64)) break;
        if (!facts.empty()) facts+="　";
        facts+=label+" · "+value;
    }
    return Plain(facts,720)?facts:Text{};
}

inline bool Wiki(Source& s,Kind kind,std::size_t lang,View html) {
    constexpr std::array<View,4> names{"zh-Hans","zh-Hant","ja","en"};
    if (html.empty() || html.size()>2*1024*1024 || html.find("</main>")==html.npos ||
        html.find("<html lang=\""+Text(names[lang])+"\"")==html.npos) return false;
    const bool group=kind==Factor;
    const View tag=group ? "<div class=\"fcn\"><b>" : kind==Item ? "data-item=\"" : "data-eq=\"";
    while (true) {
        const auto pos=html.find(tag);
        if (pos==html.npos) break;
        html.remove_prefix(pos+tag.size());
        const auto end=html.find(group ? "<div class=\"fcfxs\">" : "</button>");
        if (end==html.npos) return false;
        auto card=html.substr(0,end);
        if (group && card.find(tag)!=card.npos) return false;
        const auto stop=card.find(group ? "</b>" : "\"");
        if (stop==card.npos || stop>400) return false;
        auto key=Decode(card.substr(0,stop));
        Row r;
        if (group) {
            r.name=key;
            r.effect=FactorValues(html.substr(end));
            if (r.effect.empty()) return false;
            auto chip=card.find("class=\"fctag ");
            if (chip!=card.npos) r.category=Between(card.substr(chip),">","</span>");
            if (auto id=Positive(Between(card,"/k/","/"))) r.pool.push_back(id);
        } else {
            r.name=Fact(Between(card,"<b>","</b>"));
            r.category=Fact(Between(card,"<small>","</small>"));
        }
        // Some event pieces use a publisher key such as "live3".
        // Preserve those independently, without coercing them into IDs.
        if (kind==Gear && Positive(key)) {
            if (!Add(s,Positive(key),std::move(r))) return false;
        } else if (!Note(s,key,std::move(r))) return false;
        html.remove_prefix(end);
    }
    return true;
}

inline bool RestoreShelf(Shelf& shelf,const Json& input,const Json* hatch) {
    if (!input.is_array() || input.size()!=Count) return false;
    for (Kind k:{Egg,Talent,Factor,Item,Gear}) {
        const auto& entries=input.at(static_cast<unsigned>(k));
        if (entries.is_null()) continue;
        if (!entries.is_array() || entries.size()>8192) return false;
        auto data=std::make_shared<Source>();
        for (const auto& e:entries) {
            if (!e.is_array() || e.size()!=11 || !e[10].is_array() || e[10].size()>512) return false;
            Row r;
            e[1].get_to(r.name); e[2].get_to(r.category); e[3].get_to(r.icon);
            e[4].get_to(r.slug); e[5].get_to(r.effect);
            r.rank=Number(e[6],100); r.group=Number(e[7]); r.extra=Number(e[8]);
            if (!e[9].is_number_integer() || e[9]<-1000000 || e[9]>1000000) return false;
            e[9].get_to(r.score);
            for (const auto& item:e[10]) r.pool.push_back(Number(item));
            if (e[0].is_string()) {
                if (!Note(*data,String(e[0]),std::move(r))) return false;
            } else if (!Add(*data,Number(e[0]),std::move(r))) return false;
        }
        if (!Complete(*data,nullptr,k)) return false;
        if (k==Egg && hatch && !hatch->is_null() && !RestoreHatch(*data,*hatch)) return false;
        shelf[k]=std::move(data);
    }
    return true;
}
} // namespace detail

inline Text GuideUrl(Kind k,bool jp) {
    return Text("https://promilia.ennead.cc/")+(jp ? "ja/" : "")+Text(guides[k]);
}
inline Text WikiUrl(Kind k,std::size_t lang) {
    return "https://azurpromiliawiki.net/"+Text(editions[lang])+"/"+(k==Gear ? "equip" : Text(guides[k]))+"/";
}

template<class Fetch>
inline void Refresh(Book& book,Fetch& fetch,std::stop_token stop) {
    auto update=[&](Shelf& shelf,Kind kind,std::size_t lang,bool wiki) {
        const bool jp=lang==2;
        auto url=wiki ? WikiUrl(kind,lang) : GuideUrl(kind,jp);
        const auto html=fetch(url.c_str(),6000L,2*1024*1024);
        auto data=std::make_shared<Source>();
        try {
            if (!(wiki ? detail::Wiki(*data,kind,lang,html) : detail::Guide(*data,kind,jp,html,book))) return;
            auto& target=shelf[kind];
            if (detail::Complete(*data,target.get(),kind)) target=std::move(data);
        } catch (const Json::exception&) {}
    };
    for (Kind k:{Egg,Factor,Item,Gear}) {
        for (bool jp:{false,true}) {
            if (stop.stop_requested()) return;
            update(book.guide[jp],k,jp ? 2 : 3,false);
        }
        if (k==Egg) continue;
        for (std::size_t i=0;i<book.wiki.size();++i) {
            if (stop.stop_requested()) return;
            update(book.wiki[i],k,i,true);
        }
    }
}

inline Json Save(const Book& book) {
    auto encode=[](const auto& shelves) {
        auto pages=Json::array();
        for (const auto& shelf:shelves) {
            auto sets=Json::array();
            for (const auto& source:shelf) {
                if (!source) { sets.push_back(nullptr); continue; }
                auto entries=Json::array();
                auto add=[&](const auto& records) {
                    for (const auto& [id,r]:records)
                        entries.push_back(Json::array({id,r.name,r.category,r.icon,r.slug,r.effect,r.rank,
                                                       r.group,r.extra,r.score,r.pool}));
                };
                add(source->rows);
                add(source->notes);
                sets.push_back(std::move(entries));
            }
            pages.push_back(std::move(sets));
        }
        return pages;
    };
    Json hatch=Json::array();
    for (auto& edition:book.game) {
        const auto& src=edition[Egg];
        hatch.push_back(src && src->hatch ? detail::SaveHatch(*src->hatch) : Json(nullptr));
    }
    return Json{{"version",1},{"game",encode(book.game)},{"guide",encode(book.guide)},
                {"wiki",encode(book.wiki)},{"incubation",std::move(hatch)}};
}
inline bool Restore(Book& book,const Json& data) {
    Book fresh;
    auto decode=[](auto& target,const Json& rows,const Json* hatch=nullptr) {
        if (hatch && (!hatch->is_array() || hatch->size()!=target.size())) return false;
        if (!rows.is_array() || rows.size()!=target.size()) return false;
        for (std::size_t i=0;i<rows.size();++i)
            if (!detail::RestoreShelf(target[i],rows.at(i),hatch ? &hatch->at(i) : nullptr)) return false;
        return true;
    };
    try {
        const auto* hatch=data.contains("incubation") ? &data.at("incubation") : nullptr;
        if (data.at("version")!=1 || !decode(fresh.game,data.at("game"),hatch) ||
            !decode(fresh.guide,data.at("guide")) || !decode(fresh.wiki,data.at("wiki"))) return false;
    } catch (const Json::exception&) { return false; }
    book=std::move(fresh);
    return true;
}
} // namespace kibo::web::library
