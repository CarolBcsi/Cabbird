#pragma once
#include "atlas_sources_read.hpp"

namespace kibo::web::sources {
inline std::optional<evidence::Edition> ArchiveEdition(View page,int* package=nullptr) {
    // Scope the marker to the current data footer. Retired asset paths can
    // still contain "cbt3" and a baseline resource is not the verified build.
    constexpr View start=R"mark(<span data-freshness-current="true">)mark";
    auto pos=page.find(start);
    if (pos==page.npos) return {};
    auto caption=page.substr(pos+start.size());
    auto end=caption.find("</span>");
    if (end>350) return {};
    caption=caption.substr(0,end);
    using C=evidence::Channel;
    C ch=C::Unknown;
    if (Starts(caption," · 当前数据版本：国服 PC 公测（") || Starts(caption," · 当前数据版本：国服 PC 正式服（"))
        ch=C::Public;
    else if (Starts(caption," · 当前数据版本：国服 PC 测试服（") || Starts(caption," · 当前数据版本：国服 PC 内测（"))
        ch=C::Test;
    if (ch==C::Unknown || !Starts(caption,"基线客户端 ")) return {};
    auto comma=caption.find("，资源 ");
    if (comma==View::npos) return {};
    auto base=caption.substr(0,comma);
    caption.remove_prefix(comma+View("，资源 ").size());
    constexpr View checked="） · 已核资源号 ";
    auto sep=caption.find(checked);
    if (sep==View::npos || !Number(caption.substr(0,sep))) return {};
    auto resource=Number(caption.substr(sep+checked.size()));
    if (!resource || !evidence::Parse(base)) return {};
    if (package) *package=Number(caption.substr(0,sep));
    return evidence::Edition{"cn",Text(base),resource,ch};
}
// Only dedicated dataset fields can identify a client. Never interpret
// localization, digest, build-script versions or article lastmod as a release.
inline std::optional<evidence::Edition> DataEdition(const Json& raw) {
    evidence::Edition e;
    if (!raw.is_object()) return {};
    for (auto key:{"clientVersion","client_version"}) if (raw.contains(key)) {
        auto& field=raw.at(key);
        if (!field.is_string() || (!e.client.empty() && e.client!=field.get_ref<const Text&>())) return {};
        field.get_to(e.client);
    }
    if (raw.contains("serverRegion")) {
        if (!raw.at("serverRegion").is_string()) return {};
        raw.at("serverRegion").get_to(e.region);
    }
    if (raw.contains("releaseChannel")) {
        const auto& label=raw.at("releaseChannel");
        if (label=="release" || label=="live" || label=="production") e.channel=evidence::Channel::Public;
        else if (label=="test" || label=="beta" || label=="cbt" || label=="preview") e.channel=evidence::Channel::Test;
        else return {};
    }
    if (!evidence::Valid(e)) return {};
    return e;
}
inline bool SetEdition(const Feed& feed,View body,Edition& out) {
    if (feed.site=="archive") {
        auto e=ArchiveEdition(body,&out.package);
        if (e) out.game=*e;
        else if (body.find("data-freshness-current=")!=View::npos) return false;
    }
    if (out.assessment) out.game={"jp",out.assessment->revision,0,evidence::Channel::Unknown};
    if (out.laboratory) out.game=out.laboratory->game;
    return evidence::Valid(out.game);
}
inline bool RestoreEdition(const Feed& f,Edition& d,const Json& item) {
    if (d.assessment) d.game={"jp",d.assessment->revision,0,evidence::Channel::Unknown};
    if (d.laboratory) d.game=d.laboratory->game;
    if (!item.contains("game")) return f.kind!=Kind::Shelf; // caches written before version tracking
    auto& v=item.at("game");
    if (!v.is_array() || v.size()!=4 || !v[0].is_string() || !v[1].is_string() ||
        !v[2].is_number_integer() || !v[3].is_number_integer() ||
        v[2]<0 || v[2]>999999999 || v[3]<0 || v[3]>2) return false;
    evidence::Edition e{v[0].get<Text>(),v[1].get<Text>(),v[2].get<int>(),evidence::Channel(v[3].get<int>())};
    if (!evidence::Valid(e)) return false;
    if (f.site!="archive") return e==d.game;
    if (e.region!="cn" || !e.resource || e.client.empty() || e.channel==evidence::Channel::Unknown) return false;
    if (f.kind==Kind::Shelf && e.channel!=evidence::Channel::Public) return false;
    d.package=item.value("package",0);
    if (d.package<0 || d.package>e.resource || (f.kind==Kind::Shelf && !d.package)) return false;
    d.game=std::move(e);
    return true;
}
} // namespace kibo::web::sources
