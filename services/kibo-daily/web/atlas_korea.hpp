#pragma once
#include "atlas_explore.hpp"
#include "atlas_sources_sync.hpp"

#include <cmath>
#include <filesystem>
#include <fstream>
#include <set>

// Korean community map. Only consume literal data from the three fixed
// publications. No site scripts, remote URLs or personal marks are executed.
namespace kibo::web::explore::kr {
inline constexpr std::array addresses{
    "https://badagyeol.kr/atlas.js","https://badagyeol.kr/courses.js","https://badagyeol.kr/pet-art.js"
};
inline constexpr std::array<View,3> properties{
    "window.azurAtlas=","window.azurCourses=","window.petArt="
};
struct Bundle {
    std::int64_t checked{};
    std::array<Text,3> tags{},dates{};
    std::array<Json,3> values{};
};
inline Json Literal(View& body,View property,char open) {
    body=sources::Trim(body);
    if (!sources::Starts(body,property)) return {};
    auto value=sources::notes::TakeContainer(body,open);
    body=sources::Trim(body);
    if (value.is_discarded() || !sources::Starts(body,";")) return {};
    body=sources::Trim(body);
    return value;
}
inline bool Decode(Bundle& bundle,std::size_t index,View body) {
    if (index>=properties.size() || body.size()>2*1024*1024) return false;
    if (index==0 && body.starts_with("//")) {
        auto end=body.find('\n');
        if (end==View::npos || end>512) return false;
        body.remove_prefix(end+1);
    }
    auto node=Literal(body,properties[index],index==2?'{':'[');
    if (node.is_null()) return false;
    if (index==1) {
        if (!node.is_array() || node.size()>160) return false;
        Json routes=Json::array();
        for (auto& route:node) {
            if (!route.contains("id") || !route.contains("name") || !route.contains("stops")) return false;
            routes.push_back(Json::array({route.at("id"),route.at("name"),route.at("stops")}));
        }
        auto names=Literal(body,"window.azurSpotNames=",'{');
        if (!names.is_object() || names.size()>1024) return false;
        node=Json::array({std::move(routes),std::move(names)});
    }
    if (!body.empty()) return false;
    bundle.values[index]=std::move(node);
    return true;
}
inline int Type(View kind) {
    if (sources::One(kind,{"habitat","boss"})) return Kibo;
    if (kind=="nest") return Eggs;
    if (sources::One(kind,{"wood","herb","ore","crop","collect"})) return Gather;
    if (kind=="chest") return Chest;
    if (sources::One(kind,{"quest","puzzle","sight","story","foe"})) return Discovery;
    if (sources::One(kind,{"move","shop"})) return Service;
    return 0;
}
inline Text Tenths(int n) {
    return (n<0?"-":"")+std::to_string(std::abs(n)/10)+"."+std::to_string(std::abs(n)%10);
}
inline bool Counted(const Json& j,int max=999999) {
    return j.is_number_integer() && j>=-max && j<=max;
}
inline int Pet(const Json& art,const Text& name) {
    auto pos=art.find(name);
    if (pos==art.end() || !pos->is_string()) return 0;
    View key=pos->get_ref<const Text&>();
    if (!sources::Starts(key,"kibo-pics/") || key.size()<10 || (key.substr(6)!=".png" && key.substr(6)!=".webp")) return 0;
    int id=sources::Number(key.substr(0,6));
    return id>=500000 && id<600000?id:0;
}
inline std::shared_ptr<const Overseas> Build(const Bundle& input) {
    try {
        const auto& zones=input.values[0];
        const auto& paths=input.values[1].at(0);
        const auto& sights=input.values[1].at(1);
        const auto& icons=input.values[2];
        if (!zones.is_array() || zones.size()!=3 || !paths.is_array() || paths.size()<16 || paths.size()>160 ||
            !sights.is_object() || sights.size()>1024 || !icons.is_object() || icons.size()<150 || icons.size()>900) return {};
        auto ready=std::make_shared<Overseas>();
        auto& sheet=ready->sheet;
        sheet.version=1;sheet.fetched=input.checked;
        std::map<Text,std::size_t> indexed;
        // Normalize to the actual width and height of each projection.
        // Physical distance is corrected for the town aspect ratio on display.
        for (std::size_t i=0;i<zones.size();++i) {
            const auto& zone=zones[i];
            const auto& size=zone.at("size");
            const auto& transform=zone.at("matrix");
            const int plane=std::array{100,101,200}[i];
            auto image="worldmap_"+std::to_string(plane)+".webp";
            const int w=i==0?1024:2048,h=i==2?1344:w;
            if (zone.at("file")!=image || size!=Json::array({w,h}) || !transform.is_array() || transform.size()!=3 ||
                !zone.at("layers").is_array() || zone.at("layers").size()>1500) return {};
            ready->images.emplace(plane,image);
            sheet.names[plane]=zone.at("name").get<Text>();
            double dx=transform[0].get<double>(),dy=transform[1].get<double>(),scale=transform[2].get<double>();
            if (!std::isfinite(dx) || !std::isfinite(dy) || !std::isfinite(scale) || std::abs(scale)<0.01 ||
                std::abs(scale)>100 || std::abs(dx)>10000 || std::abs(dy)>10000) return {};
            struct Point {int id,x,y;};
            std::vector<Point> labels;
            auto& local=zone.at("labels");
            if (!local.is_array() || local.size()>200) return {};
            for (auto& row:local) {
                if (!row.is_array() || row.size()!=3 || !Counted(row[1]) || !Counted(row[2])) return {};
                auto label=row[0].get<Text>();
                if (label=="샤루루 마을") continue;
                int id=plane*1000+int(labels.size())+1;
                sheet.places[id]=std::move(label);
                labels.push_back({id,row[1].get<int>(),row[2].get<int>()});
            }
            std::size_t offset=0;
            for (auto& group:zone.at("layers")) {
                if (!group.is_array() || group.size()!=3 || !group[2].is_array() || group[2].size()%2) return {};
                auto kind=group[0].get<Text>(),name=group[1].get<Text>();
                int layer=Type(kind);
                if (!layer || !Plain(name) || name.empty()) return {};
                int pet=layer==Kibo?Pet(icons,name):0;
                for (std::size_t pos=0;pos<group[2].size();pos+=2,++offset) {
                    if (!Counted(group[2][pos]) || !Counted(group[2][pos+1]) || sheet.pins.size()>=60000) return {};
                    int x=group[2][pos].get<int>(),z=group[2][pos+1].get<int>();
                    double sx=dx+scale*x*.1,sy=dy-scale*z*.1;
                    if (sx<0 || sy<0 || sx>w || sy>h) return {};
                    Text key=std::to_string(i)+"_"+kind+"_"+std::to_string(x)+"_"+std::to_string(z)+"_"+std::to_string(offset);
                    indexed.emplace(key,sheet.pins.size());
                    Pin p;
                    p.kind=kind;p.name=name;p.layer=layer;p.plane=plane;p.object=pet;
                    p.x=int(std::lround(sx*10000/w));p.y=int(std::lround(sy*10000/h));
                    p.key=kind+"_"+std::to_string(x)+"_"+std::to_string(z)+"_"+name;
                    p.facts.push_back({"position","X "+Tenths(x)+" · Z "+Tenths(z),0});
                    if (auto entry=sights.find(key);entry!=sights.end()) {
                        const auto& title=entry->get_ref<const Text&>();
                        if (!Plain(title)) return {};
                        p.name=title;
                    }
                    double least=1e30;
                    for (auto& ref:labels) {
                        const double a=ref.x-x*.1,b=ref.y-z*.1;
                        if (a*a+b*b<least) {least=a*a+b*b;p.nearby=ref.id;}
                    }
                    sheet.pins.push_back(std::move(p));
                }
            }
        }
        if (!Valid(sheet) || sheet.pins.size()<9500 ||
            std::count_if(sheet.pins.begin(),sheet.pins.end(),[](auto& p){return p.layer==Kibo&&p.object;})<1100) return {};
        for (auto& row:paths) {
            if (!row.is_array() || row.size()!=3 || !row[2].is_array() || row[2].size()<2 || row[2].size()>60) return {};
            auto slug=row[0].get<Text>();
            Trail trail;
            trail.name=row[1].get<Text>();
            if (!TripId(slug) || !Plain(trail.name) || trail.name.empty()) return {};
            std::set<std::pair<int,int>> seen;
            for (auto& stop:row[2]) {
                auto at=indexed.find(stop.get_ref<const Text&>());
                if (at==indexed.end()) return {};
                const auto& pin=sheet.pins[at->second];
                if ((trail.plane && pin.plane!=trail.plane) || !seen.emplace(pin.x,pin.y).second) return {};
                trail.plane=pin.plane;
                trail.stops.push_back(at->second);
            }
            if (!ready->paths.emplace(slug,std::move(trail)).second) return {};
        }
        return ready;
    } catch (const Json::exception&) {return {};}
}
inline std::filesystem::path Location(std::filesystem::path base) {
    return base+=".kr-map.json";
}
inline bool Store(const std::filesystem::path& base,const Bundle& data) {
    if (base.empty()) return true;
    auto path=Location(base),temp=path;
    temp+=".next";
    std::ofstream out(temp,std::ios::binary|std::ios::trunc);
    out<<Json::array({1,data.checked,data.tags,data.dates,data.values});
    out.close();
    if (!out) return false;
    std::error_code ec;
    std::filesystem::rename(temp,path,ec);
    return !ec;
}
inline bool Load(const std::filesystem::path& base,Bundle& inputs,Book& target,std::int64_t now) {
    if (base.empty()) return false;
    auto name=Location(base);
    std::error_code ec;
    if (std::filesystem::file_size(name,ec)>3*1024*1024 || ec) return false;
    std::ifstream in(name,std::ios::binary);
    if (!in) return false;
    auto doc=Json::parse(in,nullptr,false);
    try {
        if (!doc.is_array() || doc.size()!=5 || doc[0]!=1 || !doc[1].is_number_integer() ||
            doc[1]<=0 || doc[1]>now || doc[2].size()!=3 || doc[3].size()!=3 || doc[4].size()!=3) return false;
        Bundle trial;
        doc[1].get_to(trial.checked);doc[2].get_to(trial.tags);doc[3].get_to(trial.dates);doc[4].get_to(trial.values);
        for (int i=0;i<3;++i) if (!sources::Header(trial.tags[i]) || !sources::Header(trial.dates[i])) return false;
        auto book=Build(trial);
        if (!book) return false;
        target.korea=std::move(book);
        inputs=std::move(trial);
        return true;
    } catch (const Json::exception&) {return false;}
}
} // namespace kibo::web::explore::kr
