#pragma once

#include "atlas_shopping.hpp"
#include "atlas_library.hpp"
#include "atlas_shelf_sync.hpp"
#include <fstream>
#include <set>

namespace kibo::web::shopping::sync {
using library::Json;
using library::View;
using library::detail::Plain;
using sources::Number;
constexpr std::size_t MaxBytes=384*1024;
inline bool ValidFolder(View slug) {
    if (slug.starts_with("items/")) slug.remove_prefix(6);
    else if (slug.starts_with("food/")) slug.remove_prefix(5);
    else if (slug.starts_with("soulessence/")) slug.remove_prefix(12);
    else return false;
    return !slug.empty() && slug.size()<60 && slug.find_first_not_of("abcdefghijklmnopqrstuvwxyz0123456789_-")==slug.npos;
}
inline bool Label(View text) {
    return !text.empty() && Plain(text,160) && text.find_first_of("<>\r\n\t")==text.npos;
}
inline int Range(const Json& n,int maximum=999999999) {
    if (!n.is_number_integer() || n<0 || n>maximum) return -1;
    return n.get<int>();
}
inline Snapshot Decode(const Json& doc,Stamp checked=0,Text bundle={}) try {
    auto out=std::make_shared<Catalogue>();
    out->checked=checked;
    out->bundle=std::move(bundle);
    out->edition=Range(doc.at("edition"));
    out->hour=Range(doc.at("hour"),23);
    out->weekday=Range(doc.at("weekly"),7);
    out->monthday=Range(doc.at("monthly"),28);
    auto& skip=doc.at("firstSkip");
    if (!skip.is_number_integer() || skip<0 || skip>4102444800LL ||
        out->edition<3217420 || out->hour<0 || out->weekday<1 || out->monthday<1) return {};
    out->firstSkip=skip.get<Stamp>();
    auto& batches=doc.at("groups");
    auto& entries=doc.at("offers");
    if (!batches.is_array() || batches.empty() || batches.size()>128 ||
        !entries.is_array() || entries.size()>1024 || entries.empty()) return {};
    std::set<int> keys,daily;
    for (const auto& group:batches) {
        if (!group.is_array() || group.size()!=3) return {};
        Batch day{Range(group.at(0)),Range(group.at(2),3000),group.at(1).get<Text>()};
        if (day.shop<1 || day.count<1 || !Label(day.title) || !daily.insert(day.shop).second) return {};
        out->daily.push_back(std::move(day));
    }
    int count[3]{};
    std::map<Text,int> groups;
    for (auto& g:out->daily) groups[g.title]=g.count;
    for (auto& row:entries) {
        if (!row.is_array() || row.size()!=10) return {};
        Slot s;
        s.cycle=Range(row.at(0),2);
        row.at(1).get_to(s.key);row.at(2).get_to(s.path);row.at(3).get_to(s.name);
        row.at(4).get_to(s.store);row.at(5).get_to(s.currency);
        s.pack=Range(row.at(6),1000000);s.limit=Range(row.at(7),1000000);
        s.level=Range(row.at(8),1000);s.price=Range(row.at(9));
        if (s.cycle<0 || s.pack<1 || s.limit<1 || s.level<0 || s.price<1 || !Label(s.name) ||
            !Label(s.store) || !Label(s.currency) || !ValidFolder(s.path) ||
            !(s.key.starts_with("shop:") || s.key.starts_with("mall:"))) return {};
        View key(s.key);
        auto colon=key.find(':',5);
        if (colon==key.npos || !Number(key.substr(5,colon-5))) return {};
        s.id=Number(key.substr(colon+1));
        if (!s.id || !keys.insert(s.id).second) return {};
        if (s.cycle==0 && --groups[s.store]<0) return {};
        ++count[s.cycle];out->offers.push_back(std::move(s));
    }
    if (!count[1] || !count[2] || !count[0] ||
        std::any_of(groups.begin(),groups.end(),[](auto& group){return group.second!=0;})) return {};
    if (doc.contains("bonus")) {
        auto& bonus=doc.at("bonus");
        if (!bonus.is_array() || bonus.size()!=3) return {};
        bonus.at(0).get_to(out->bonusPath);bonus.at(1).get_to(out->bonusName);
        out->bonusStock=Range(bonus.at(2),1000);
        if (!ValidFolder(out->bonusPath) || !Label(out->bonusName) || out->bonusStock<=0) return {};
    }
    return out;
} catch (const Json::exception&) {return {};}

// The page exposes daily group sizes and separate weekly and monthly slots.
// Derive the period from the published fields, never from a build-specific export name.
inline Json Project(const Json& source) try {
    if (!source.is_object() || source.size()>50) return {};
    int version{};
    bool zone=false;
    Json doc={{"offers",Json::array()},{"groups",Json::array()},{"firstSkip",0}};
    for (auto& value:source) {
        if (value=="Asia/Shanghai") zone=true;
        if (value.is_string()) version=std::max(version,Number(value.get<Text>()));
        if (!value.is_object() || !value.contains("shops")) continue;
        if (!value.at("shops").is_array() || value.at("shops").empty()) return {};
        auto period=value.contains("keyRefill")?1:value.contains("day")?2:0;
        auto section=period==1?"weekly":period==2?"monthly":"daily";
        if (doc.contains(section)) return {};
        doc[section]=value.value("day",0);
        if (period==2 && value.contains("firstSkippedResetAt")) {
            const auto& skip=value.at("firstSkippedResetAt");
            if (!skip.is_number_integer() || skip<0 || skip>4102444800000LL) return {};
            doc["firstSkip"]=skip.get<Stamp>()/1000;
        }
        if (doc.contains("hour") && value.at("hour")!=doc["hour"]) return {};
        doc["hour"]=value.at("hour");
        int count{};
        for (auto& shop:value.at("shops")) {
            auto key=shop.at("id").get<Text>();
            if (!period) {
                auto n=Range(shop.at("count"),3000);
                if (n<1 || count+n>50000) return {};
                doc["groups"].push_back({Number(key),shop.at("name"),n});
                count+=n;
                continue;
            }
            if (!shop.at("offers").is_array() || shop.at("offers").empty()) return {};
            for (auto& item:shop.at("offers")) {
                auto& prices=item.at("prices");
                if (!prices.is_array() || prices.size()!=1 || ++count>1024) return {};
                auto id=shop.at("kind").get<Text>()+":"+key+":"+item.at("id").get<Text>();
                auto path=item.at("href").get<Text>();
                if (!path.starts_with('/')) return {};
                doc["offers"].push_back({period,id,path.substr(1),item.at("name"),shop.at("name"),prices.at(0).at("name"),
                    item.at("quantity"),item.at("limit"),item.contains("level")?item.at("level"):Json(0),prices.at(0).at("amount")});
            }
        }
        if (count!=Range(value.at("offerCount"))) return {};
    }
    if (!zone || !version || !doc.contains("daily") || !doc.contains("weekly") || !doc.contains("monthly")) return {};
    // Upstream export keys may change order between builds.
    std::stable_sort(doc["offers"].begin(),doc["offers"].end(),[](const Json& a,const Json& b) {
        return a.at(0)<b.at(0);
    });
    doc.erase("daily");
    doc["edition"]=version;
    return doc;
} catch (const Json::exception&) {return {};}

inline Json Facts(View content) {
    if (content.size()>MaxBytes) return {};
    constexpr View marker="JSON.parse('";
    while (true) {
        auto at=content.find(marker);
        if (at==content.npos) return {};
        content.remove_prefix(at+marker.size());
        auto end=content.find("')");
        if (end==content.npos) return {};
        Text object(content.substr(0,end));
        content.remove_prefix(end+2);
        if (object.find("\"offerCount\"")==Text::npos || object.find("Asia/Shanghai")==Text::npos) continue;
        for (auto i=object.find("\\xb7");i!=Text::npos;i=object.find("\\xb7",i+2)) object.replace(i,4,"·");
        auto source=Json::parse(object,nullptr,false);
        if (!source.is_discarded()) return Project(source);
    }
}

// The calendar gives shop IDs and row counts. The progression guide gives
// individual daily quantities. Require an exact group match before combining.
inline Text NormalizeStore(View label) {
    Text out(label);
    for (auto pos=out.find(" · ");pos!=Text::npos;pos=out.find(" · ")) out.replace(pos,4,"-");
    return out;
}
inline int Unlock(View text) {
    int value{};
    while (true) {
        auto pos=text.find("2004#");
        if (pos==text.npos) return value;
        text.remove_prefix(pos+5);
        auto token=text.substr(0,text.find_first_not_of("0123456789"));
        value=std::max(value,Number(token));
    }
}
inline bool MergeDay(Json& schedule,const Json& fields) try {
    const auto& ver=fields.at("sourceVersion").get_ref<const Text&>();
    if (fields.at("schemaVersion")!="azpr-progression-planner/2" || !ver.starts_with("CN_PC_") ||
        ver.find("_"+std::to_string(schedule.at("edition").get<int>())+"_NATIVE_CHS")==Text::npos) return false;
    const auto& rules=fields.at("periodic");
    const auto& index=fields.at("resources");
    if (!rules.is_object() || !index.is_object()) return false;
    std::map<Text,Json> daily;
    std::map<Text,Text> keys;
    std::map<Text,int> totals;
    Json bonus;
    for (auto& group:schedule.at("groups")) {
        auto name=group[1].get<Text>();
        keys.emplace(name,std::to_string(group[0].get<int>()));
        totals.emplace(name,Range(group[2],3000));
    }
    for (auto&& [item,timetable]:rules.items()) {
        if (!timetable.is_array()) return false;
        for (auto& line:timetable) {
            if (line.at("kind")!="shop" || line.at("refreshType")!=4) continue;
            if (line.at("periodSeconds")!=86400) return false;
            auto& constraints=line.at("refreshParams");
            if (constraints!=Json::array({"40000"}) && constraints!=Json::array({"040000"}) &&
                constraints!=Json::array({"4","0","0"})) return false;
            auto& record=index.at(item);
            const auto href=record.at("href").get<Text>();
            if (!href.starts_with('/') || !ValidFolder(View(href).substr(1))) return false;
            auto label=line.at("name").get<Text>();
            auto id=line.at("id").get<Text>();
            auto& prices=line.at("prices");
            auto packs=Range(line.at("stock"),1000000),amount=Range(line.at("unitQuantity"),1000000);
            if (!prices.is_array() || packs<=0 || amount<=0 || Stamp(packs)*amount!=Range(line.at("quantity"))) return false;
            // Unpriced time-limited stock is independent of the nine public shops.
            if (id=="mall-goods-20301" && href=="/items/9001" && prices.empty() && label=="限时珍藏") {
                bonus=Json::array({href.substr(1),record.at("name"),packs});
                continue;
            }
            if (!id.starts_with("goods-")) continue;
            if (prices.size()!=1 || !Number(View(id).substr(6))) return false;
            Text group;
            for (auto& [name,key]:keys) {
                auto normalized=NormalizeStore(name);
                if (label==normalized || normalized.ends_with("-"+label)) {
                    if (!group.empty()) return false;
                    group=name;
                }
            }
            if (group.empty() || --totals.at(group)<0) return false;
            auto key="shop:"+keys.at(group)+":"+id.substr(6);
            auto& rate=prices.at(0);
            auto level=Unlock(line.value("condition",Text{}));
            Json entry=Json::array({0,key,href.substr(1),record.at("name"),group,rate.at("name"),
                amount,packs,level,rate.at("quantity")});
            if (!daily.emplace(key,std::move(entry)).second) return false;
        }
    }
    if (daily.empty() || std::any_of(totals.begin(),totals.end(),[](const auto& item){return item.second!=0;})) return false;
    for (auto& [key,row]:daily) schedule["offers"].push_back(std::move(row));
    if (!bonus.is_null()) schedule["bonus"]=std::move(bonus);
    return true;
} catch (const Json::exception&) {return false;}
inline Text PlannerAddress(View text) {
    constexpr View key=R"("/content/v2/progression-planner-v2.json.gz":")";
    auto pos=text.find(key);
    if (pos==View::npos) return {};
    text.remove_prefix(pos+key.size());
    auto hash=text.substr(0,text.find('"'));
    return sources::shelf::Hex(hash,24)?Text(hash):Text{};
}
inline Json Planner(Text& bytes) {
    if (!sources::shelf::Expand(bytes,8u*1024*1024)) return {};
    Json data=Json::parse(bytes,nullptr,false);
    return data.is_discarded()?Json():std::move(data);
}
inline Json Read(const std::filesystem::path& file) {
    std::ifstream input(file,std::ios::binary|std::ios::ate);
    if (!input || input.tellg()<1 || input.tellg()>std::streamoff(MaxBytes)) return {};
    input.seekg(0);
    auto value=Json::parse(input,nullptr,false);
    return value.is_discarded()?Json():value;
}
inline auto File(std::filesystem::path path) {path+=".limits-cn.json";return path;}
inline bool Save(const std::filesystem::path& path,const Json& model,View bundle,Stamp now) {
    auto file=File(path),tmp=file;tmp+=".part";
    std::ofstream output(tmp,std::ios::binary|std::ios::trunc);
    output<<Json::array({1,now,Text(bundle),model}).dump();output.close();
    if (!output) return false;
    std::error_code ec;
    std::filesystem::rename(tmp,file,ec);
    return !ec;
}
inline Snapshot Restore(const std::filesystem::path& path,Stamp now) {
    auto base=Decode(Read("web/shop-cn.json"));
    try {
        auto doc=Read(File(path));
        if (doc.is_array() && doc.size()==4 && doc[0]==1 && doc[1].is_number_integer() &&
            doc[1]>0 && doc[1]<=now && doc[2].is_string() && doc[2].get<Text>().size()<=36) {
            auto latest=Decode(doc.at(3),doc[1].get<Stamp>(),doc[2].get<Text>());
            if (latest && (!base || latest->edition>=base->edition)) return latest;
        }
    } catch(const Json::exception&) {}
    return base;
}
inline auto Assets(View page) {
    auto files=sources::shelf::PublicAssets(page);
    std::vector<Text> picks;
    auto add=[&](const Text& file) {
        if (picks.size()<3 && std::find(picks.begin(),picks.end(),file)==picks.end()) picks.push_back(file);
    };
    for (auto& id:files) if (id.starts_with("1001-")) add(id);
    for (std::size_t i=1;i<files.size();++i)
        if (files[i].starts_with("557-")) add(files[i-1]);
    for (std::size_t i:{6u,5u,7u}) if (files.size()>i) add(files[i]);
    return picks;
}
struct Fetcher {
    Stamp due{},blocked{};
    int tries{};
    Json model;
    Text asset,plannerHash,manifest;
    template<class Get> Snapshot Poll(const Snapshot& prior,Stamp now,Get&& get) {
        auto pause=[&](const auto& response) {
            if (sources::shelf::Blocked(response)) blocked=due=now+86400;
            return blocked>now || !response.code || response.code>=500;
        };
        if (blocked>now || due>now) return {};
        tries=std::min(5,tries+1);
        due=now+(Stamp(450)<<tries);
        auto home=get(Text(sources::shelf::origin),840u*1024);
        if (pause(home) || home.code!=200 || home.body.find("data-weekly-purchases=")==Text::npos) return {};
        auto candidates=sources::shelf::Bundles(home.body);
        Text hash,registry;
        for (auto& name:candidates) {
            if (name==manifest && !plannerHash.empty()) {
                hash=plannerHash;
                registry=name;
                break;
            }
            auto reference=get(Text(sources::shelf::origin)+"_next/static/chunks/"+name,1536u*1024);
            if (pause(reference)) return {};
            if (reference.code!=200) continue;
            hash=PlannerAddress(reference.body);
            if (!hash.empty()) {registry=name;break;}
        }
        if (hash.empty()) return {};
        for (auto& id:Assets(home.body)) {
            if (prior && prior->bundle==id && !model.empty() && asset==id && plannerHash==hash) {
                auto result=std::make_shared<Catalogue>(*prior);
                result->checked=now;
                manifest=registry;
                tries=0;due=now+6*3600;
                return result;
            }
            auto response=get(Text(sources::shelf::origin)+"_next/static/chunks/"+id,MaxBytes);
            if (pause(response)) return {};
            if (response.code!=200) continue;
            auto facts=Facts(response.body);
            if (facts.is_null()) continue;
            auto raw=get(Text(sources::shelf::origin)+"assets/json/"+hash+".json.gz",8u*1024*1024);
            if (pause(raw) || raw.code!=200 || !MergeDay(facts,Planner(raw.body))) return {};
            auto candidate=Decode(facts,now,id);
            if (!candidate || (prior && candidate->edition<prior->edition)) continue;
            if (prior && candidate->edition==prior->edition && candidate->offers.size()*4<prior->offers.size()*3) continue;
            asset=id;manifest=registry;plannerHash=hash;
            model=std::move(facts);
            tries=0;due=now+6*3600;
            return candidate;
        }
        return {};
    }
};
} // namespace kibo::web::shopping::sync
