#pragma once

#include "atlas_workshop.hpp"
#include <iostream>

namespace kibo::web::workshop::read {
using library::detail::Plain;
inline Text Image(const Json& row,const char* field) {
    if (!row.contains(field) || row.at(field).is_null()) return {};
    auto link=row.at(field).at("src").get<Text>();
    if (!link.starts_with(media)) return {};
    link.erase(0,View(media).size());
    return journey::KitchenPhoto(link)?link:Text{};
}

inline Json Extract(View doc,bool gear) {
    constexpr View openTag="<script data-rc-data type=\"application/json\">";
    auto pos=doc.find(openTag);
    if (pos==doc.npos || doc.size()>4*1024*1024 || doc.find("</html>")==doc.npos) return {};
    doc.remove_prefix(pos+openTag.size());
    auto end=doc.find("</script>");
    if (end==doc.npos) return {};
    auto body=Json::parse(doc.substr(0,end),nullptr,false);
    if (!body.is_object() || body.at("kind")!=(gear?"equipment":"items") ||
        !body.at("rows").is_array()) return {};
    Json out{{"rows",Json::array()}};
    if (gear) {
        out["tables"]=body.at("statTables");
        for (const auto& [name,s]:body.at("sets").items()) out["sets"][name]=s.at("effects");
    }
    for (const auto& r:body.at("rows")) {
        Json row=Json::array({r.at("id"),r.at("name"),r.at("stars"),r.at("tags"),Image(r,"image"),r.value("aliases",Json::array())});
        if (gear) {
            row.push_back(r.at("set").is_null()?Json(""):r.at("set"));
            row.push_back(r.at("stats").at("labels"));
            row.push_back(r.at("stats").at("table"));
            row.push_back(Image(r,"artwork"));
        } else {
            row.push_back(r.at("fields").value("获取方式",Text{}));
        }
        out["rows"].push_back(std::move(row));
    }
    return out;
}

inline bool Scales(Bench& b,const Json& data) {
    const auto& tables=data.at("tables");
    if (!tables.is_array() || tables.empty() || tables.size()>256) return false;
    for (const auto& table:tables) {
        auto& t=b.tracks.emplace_back();
        std::size_t count{},width{};
        for (std::size_t i=0;i<ranks.size();++i) {
            auto& levels=t.grade[i];
            table.at(Text(ranks[i])).get_to(levels);
            if (levels.empty() || levels.size()>64 || (count && levels.size()!=count)) return false;
            count=levels.size();
            for (const auto& row:levels) {
                if (row.empty() || row.size()>4 || (width && row.size()!=width)) return false;
                width=row.size();
                for (const auto& value:row)
                    if (value.empty() || value.size()>18 ||
                        value.find_first_not_of("0123456789+.-%")!=Text::npos ||
                        value.find_first_of("0123456789")==Text::npos) return false;
            }
        }
    }
    data.at("sets").get_to(b.bonuses);
    if (b.bonuses.size()<8 || b.bonuses.size()>512) return false;
    for (const auto& [name,effects]:b.bonuses) {
        if (!Plain(name,128) || effects.empty() || effects.size()>6) return false;
        for (const auto& effect:effects)
            if (effect.empty() || !Plain(effect,640)) return false;
    }
    return true;
}

// A supply's article key is not a game identifier. Join only a single
// exact match in the public Chinese index. Keep all other articles intact.
inline bool Import(Stock& stock,const library::Book& lib,bool gear,const Json& data) {
    if (!data.is_object()) return false;
    const auto kind=gear?Gear:Item;
    auto current=stock.pages[kind];
    const auto& input=data.at("rows");
    if (!input.is_array() || input.size()<(gear?130u:780u) || input.size()>4096 ||
        (current && input.size()*10<(current->rows.size()+current->notes.size())*9)) return false;
    auto bench=std::make_shared<Bench>();
    if (gear && !Scales(*bench,data)) return false;
    auto page=std::make_shared<library::Source>();
    std::map<Text,int,std::less<>> names;
    if (!gear && lib.game[0][Item])
        for (const auto& [id,r]:lib.game[0][Item]->rows)
            if (!names.emplace(r.name,id).second) names[r.name]=0;
    std::set<Text> seen;
    std::map<Text,std::set<Text>,std::less<>> tags;
    for (const auto& r:input) {
        library::Row item;
        r.at(0).get_to(item.slug);
        r.at(1).get_to(item.name);
        auto stars=r.at(2).get<Text>();
        r.at(4).get_to(item.icon);
        if (item.slug.empty() || item.slug.size()>(gear?9u:36u) ||
            item.slug.find_first_not_of(gear?"0123456789":"0123456789abcdef")!=Text::npos ||
            !seen.insert(item.slug).second || item.name.empty() || !Plain(item.name,220) ||
            stars.size()!=1 || stars[0]<'1' || stars[0]>'9' ||
            (!item.icon.empty() && !journey::KitchenPhoto(item.icon))) return false;
        item.rank=stars[0]-'0';
        for (int n:{3,5}) {
            if (!r.at(n).is_array()) return false;
            for (const auto& tag:r.at(n)) {
                auto name=tag.get<Text>();
                if (name.empty() || !Plain(name,120)) return false;
                if (n==3) tags[item.slug].insert(name);
                if (!item.category.empty()) item.category+=" · ";
                item.category+=name;
            }
        }
        if (item.category.size()>512) return false;
        int id{};
        if (gear) {
            id=std::stoi(item.slug);
            if (!id || std::to_string(id)!=item.slug) return false;
            auto& detail=bench->gear[id];
            r.at(6).get_to(detail.set);
            r.at(7).get_to(detail.labels);
            r.at(8).get_to(detail.track);
            r.at(9).get_to(detail.art);
            if ((!detail.set.empty() && !bench->bonuses.contains(detail.set)) ||
                (!detail.art.empty() && !journey::KitchenPhoto(detail.art)) ||
                detail.track>=bench->tracks.size() ||
                detail.labels.size()!=bench->tracks[detail.track].grade[0][0].size()) return false;
            for (const auto& label:detail.labels)
                if (label.empty() || !Plain(label,120)) return false;
            if (!detail.set.empty()) item.category+=" · "+detail.set;
        } else {
            r.at(6).get_to(item.effect);
            if (!Plain(item.effect,900)) return false;
            if (auto mark=names.find(item.name);mark!=names.end()) id=mark->second;
        }
        if (id && !page->rows.contains(id)) page->rows.emplace(id,std::move(item));
        else page->notes.emplace(item.slug,std::move(item));
    }
    if (current) {
        for (auto& [_,r]:current->rows) stock.tags.erase(r.slug);
        for (auto& [_,r]:current->notes) stock.tags.erase(r.slug);
    }
    stock.tags.merge(tags);
    if (gear) stock.bench=std::move(bench);
    stock.cache[gear]=std::make_shared<const Json>(data);
    stock.pages[kind]=std::move(page);
    return true;
}
inline Json Save(const Stock& s) {
    auto data=Json::array();
    for (const auto& part:s.cache) data.push_back(part ? *part : Json(nullptr));
    return data;
}
inline void Restore(Stock& s,const library::Book& lib,const Json& saved) {
    for (bool gear:{true,false}) try {
        Import(s,lib,gear,saved.at(gear?1:0));
    } catch (const std::exception&) {}
}
template<class Fetcher>
void Refresh(Stock& s,const library::Book& lib,Fetcher& fetch,std::stop_token stop) {
    for (bool gear:{true,false}) {
        if (stop.stop_requested()) return;
        try {
            auto page=fetch(gear?gearUrl:supplyUrl,8000L,4*1024*1024);
            if (Import(s,lib,gear,Extract(page,gear))) continue;
        } catch (const std::exception&) {}
        // Re-check links if another site's index was updated, even when
        // this one is unreachable. Never lose a valid page on a timeout.
        try {
            auto old=s.cache[gear];
            if (old) Import(s,lib,gear,*old);
        } catch (const std::exception&) {}
        if (!stop.stop_requested()) std::cerr<<"Catalog: retaining AzuPro Hub "<<(gear?"equipment":"items")<<".\n";
    }
}
} // namespace kibo::web::workshop::read
