#pragma once
#include "atlas_sources_sync.hpp"
#include "atlas_sources_match.hpp"
#include "atlas_panel.hpp"

namespace kibo::web::vitals::feed {
using sources::Json;
using Time=std::int64_t;
inline Text Address(int id) { return "https://promilia.wiki/pet/"+std::to_string(id); }
inline bool Valid(const Panel& p) {
    if (p.game.region!="cn" || !evidence::Valid(p.game) || p.game.channel!=evidence::Channel::Public ||
        !p.game.resource || p.game.client.empty() || p.levels.size()<100 || p.levels.size()>240) return false;
    Numbers prev{};
    for (auto& row:p.levels) {
        for (int i=0;i<Stats;++i)
            if (row[i]<(i==Critical?0:1) || row[i]>(i==Critical || i==Stats-1?100000:9999999) || row[i]<prev[i]) return false;
        prev=row;
    }
    return p.levels.front()[0]<p.levels.back()[0] && p.levels.front()[1]<p.levels.back()[1];
}
inline std::shared_ptr<const Panel> Read(int id,View html) try {
    auto mark=sources::ArchiveEdition(html);
    if (!mark || html.size()>640*1024 || html.find("</html>")==View::npos || id<500000 || id>599999 ||
        html.find("<link rel=\"canonical\" href=\""+Address(id)+"\"")==View::npos ||
        html.find("<title>星原档案室 | 奇波 | ")==View::npos ||
        html.find("\\\"verifiedVersion\\\":\\\""+std::to_string(mark->resource)+"\\\"")==View::npos) return {};
    // Read only the level rows of the visible stats panel, never execute
    // script, import article text, read media IDs, or infer numbers from labels.
    constexpr View key=R"data(\"data\":{\"maximum\":)data";
    auto at=html.find(key);
    if (at==View::npos || html.find(key,at+1)!=View::npos) return {};
    auto start=at+View(R"data(\"data\":)data").size();
    auto end=html.find("]}}]",start);
    if (end==View::npos || end-start>36000) return {};
    auto body=Json::parse("\""+Text(html.substr(start,end+2-start))+"\"",nullptr,false);
    if (!body.is_string()) return {};
    auto root=Json::parse(body.get_ref<const Text&>(),nullptr,false);
    if (!root.is_object() || !root.at("maximum").is_number_integer() || root.at("maximum")<100 || root.at("maximum")>240) return {};
    auto p=std::make_shared<Panel>();
    p->game=*mark;
    p->levels.resize(root.at("maximum").get<int>());
    constexpr std::array<View,Stats> labels{"生命","攻击","防御","破韧值","暴击率","超限强度","暴击伤害"};
    std::set<int> found;
    for (auto k:{"main","other"}) {
        const auto& a=root.at(k);
        if (!a.is_array() || a.size()>24) return {};
        for (auto& row:a) {
            auto name=row.at("name").get<Text>();
            auto it=std::find(labels.begin(),labels.end(),name);
            if (it==labels.end()) continue;
            int i=int(it-labels.begin());
            if (!found.insert(i).second || row.at("isRatio")!=(i==Critical || i==Stats-1)) return {};
            const auto& values=row.at("values");
            if (!values.is_array()) return {};
            // Some pages omit just the last entry where two levels coincide.
            // Accept that cell only if the rendered max-level card independently
            // states the same integer. Never fill a gap by extrapolating.
            if (values.size()!=p->levels.size() && values.size()!=1) {
                if (values.size()+1!=p->levels.size() || i>2 ||
                    !values.back().is_number_integer() || values.back()<1 || values.back()>9999999) return {};
                auto maximum=std::to_string(p->levels.size());
                auto card=html.find("aria-label=\"奇波基础等级属性\"");
                if (card==View::npos) return {};
                auto bodyEnd=html.find("</dl>",card);
                if (bodyEnd==View::npos || bodyEnd-card>4096) return {};
                auto heading=html.substr(card,bodyEnd-card);
                auto finalValue=std::to_string(values.back().get<int>());
                for (int n=int(finalValue.size())-3;n>0;n-=3) finalValue.insert(n,",");
                if (heading.find("max=\""+maximum+"\" value=\""+maximum+"\"")==View::npos ||
                    heading.find("<dt>"+name+"</dt><dd>"+finalValue+"</dd>")==View::npos) return {};
            }
            for (std::size_t n=0;n<p->levels.size();++n) {
                auto& v=values[std::min(n,values.size()-1)];
                if (!v.is_number_integer() || v<0 || v>9999999) return {};
                p->levels[n][i]=v.get<int>();
            }
        }
    }
    if (found.size()!=Stats || !Valid(*p)) return {};
    for (int i:{0,1,2}) {
        auto value=std::to_string(p->levels.back()[i]);
        for (int n=int(value.size())-3;n>0;n-=3) value.insert(n,",");
        if (html.find("<dt>"+Text(labels[i])+"</dt><dd>"+value+"</dd>")==View::npos) return {};
    }
    return p;
} catch (const Json::exception&) {return {};}

inline int PetId(View path) {
    if (!sources::Starts(path,"pet/") || path.size()!=6 || path.front()!='5') return 0;
    return sources::Number(path);
}
inline const sources::Edition* Index(const sources::Book& sources) {
    for (std::size_t i=0;i<sources.parts.size();++i)
        if (sources::feeds[i].site=="archive" && sources::feeds[i].path=="pet")
            return sources.parts[i].edition.get();
    return nullptr;
}
struct Target { int id{},priority{}; Time due{}; };
inline Target Next(const sources::Matches& m,const Collection& set,Time now) {
    auto* roster=Index(m.sources);
    Target selected{};
    if (!roster || now<set.pause || !m.assessment) return selected;
    int newest=std::max({set.resource,roster->game.resource,archive::release});
    for (const auto& page:roster->pages) {
        int id=PetId(page.path);
        if (!id) continue;
        auto entry=set.rows.find(id);
        const Inspect blank;
        const auto& prev=entry==set.rows.end()?blank:entry->second;
        if (prev.retry>now || prev.checked>now-7200) continue;
        auto r=Compare(id,"cn",*m.assessment,m.laboratories,prev.panel.get(),newest);
        bool conflict=r.different || r.split || (prev.panel && (r.jp || r.dex) && !r.matchA && !r.matchB);
        bool older=prev.panel && prev.panel->game.resource<newest;
        int priority=conflict?0:older?1:(!r.jp || !r.dex)?2:3;
        Time due=prev.checked?prev.checked+(older?7200:conflict?21600:3*86400):0;
        if (due>now) continue;
        if (!selected.id || std::tie(priority,due,id)<std::tie(selected.priority,selected.due,selected.id))
            selected={id,priority,due};
    }
    return selected;
}
inline bool Accept(Collection& set,int id,const sources::Response& r,Time now) {
    auto& dst=set.rows[id];
    dst.attempted=now;
    if (r.code==200) {
        auto data=Read(id,r.body);
        const auto* known=Reference(set,id);
        if (data && (!known || (evidence::Retain(known->game,data->game) &&
            data->levels.size()>=known->levels.size()))) {
            set.resource=std::max(set.resource,data->game.resource);
            dst={std::move(data),sources::Header(r.etag)?r.etag:Text{},sources::Header(r.modified)?r.modified:Text{},now,now,0};
            return true;
        }
    }
    if (r.code==304 && dst.panel && (!dst.etag.empty() || !dst.modified.empty())) {
        dst.checked=now;
        dst.retry=0;
        return true;
    }
    if (r.code==403 || r.code==429 || r.code==401 || r.body.find("<title>Just a moment")!=View::npos)
        set.pause=now+86400;
    else if (r.code<=0 || r.code>=500) set.pause=now+300;
    dst.retry=std::max(set.pause,now+(r.code==404?3*86400:6*3600));
    return false;
}
inline std::filesystem::path File(std::filesystem::path base,int id) {
    return base+=".cn-levels-"+std::to_string(id)+".json";
}
inline Json Save(const Collection& set,int id) {
    const auto& r=set.rows.at(id);
    Json doc={{"schema",1},{"id",id},{"attempted",r.attempted},{"checked",r.checked},{"retry",r.retry},
              {"etag",r.etag},{"modified",r.modified},{"pause",set.pause}};
    if (r.panel) {
        doc["levels"]=r.panel->levels;
        doc["build"]=r.panel->game.resource;
        doc["client"]=r.panel->game.client;
    }
    return doc;
}
inline bool Restore(Collection& set,int id,const Json& doc,Time now) try {
    if (doc.at("schema")!=1 || doc.at("id")!=id || id<500000 || id>599999) return false;
    Inspect r;
    r.checked=doc.at("checked");r.attempted=doc.at("attempted");r.retry=doc.at("retry");
    Time pause=doc.at("pause");
    r.etag=doc.at("etag");r.modified=doc.at("modified");
    if (r.checked<0 || r.attempted<1 || r.attempted>now || r.checked>r.attempted || r.retry<0 ||
        r.retry>now+3*86400 || pause<0 || pause>now+86400 || (r.retry && r.retry<=r.attempted) ||
        (!r.retry && r.checked!=r.attempted) || !sources::Header(r.etag) || !sources::Header(r.modified)) return false;
    if (r.checked) {
        auto data=std::make_shared<Panel>();
        data->game={"cn",doc.at("client").get<Text>(),doc.at("build").get<int>(),evidence::Channel::Public};
        if (!doc.at("levels").is_array() || doc.at("levels").size()>240) return false;
        doc.at("levels").get_to(data->levels);
        if (!Valid(*data) || Json(data->levels)!=doc.at("levels") || doc.at("build")!=data->game.resource) return false;
        set.resource=std::max(set.resource,data->game.resource);
        r.panel=std::move(data);
    } else if (doc.contains("levels") || !r.etag.empty() || !r.modified.empty()) return false;
    set.pause=std::max(set.pause,pause);
    set.rows[id]=std::move(r);
    return true;
} catch (const Json::exception&) { return false; }
inline void Load(const std::filesystem::path& base,Collection& set,const sources::Book& sources,Time now) {
    auto roster=Index(sources);
    if (!roster || base.empty()) return;
    set.resource=std::max(set.resource,roster->game.resource);
    for (auto& p:roster->pages) {
        auto id=PetId(p.path);
        if (!id) continue;
        auto file=File(base,id);
        std::error_code ec;
        if (std::filesystem::file_size(file,ec)>32768 || ec) continue;
        std::ifstream in(file,std::ios::binary);
        if (in) Restore(set,id,Json::parse(in,nullptr,false),now);
    }
}
inline bool Write(const std::filesystem::path& base,const Collection& set,int id) {
    if (base.empty()) return true;
    auto file=File(base,id),tmp=file;
    tmp+=".new";
    std::ofstream out(tmp,std::ios::binary|std::ios::trunc);
    out<<Save(set,id);
    out.close();
    if (!out) return false;
    std::error_code ec;
    std::filesystem::rename(tmp,file,ec);
    return !ec;
}
} // namespace kibo::web::vitals::feed
