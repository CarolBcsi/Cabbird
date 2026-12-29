#pragma once

#include "../digest.hpp"
#include "atlas_library.hpp"
#include <stop_token>
#include <string>
#include <utility>

namespace kibo::web::projection {
using namespace library::detail;
using Json=nlohmann::json;
using Text=std::string;
using View=std::string_view;
inline constexpr View root="https://raw.githubusercontent.com/X-Zero-L/AzurPromiliaData/main/apc/";

inline bool Hash(View hex) {
    return hex.size()==64 && hex.find_first_not_of("0123456789abcdef")==hex.npos;
}

inline bool Version(View text) {
    return !text.empty() && text.size()<=80 &&
        text.find_first_not_of("0123456789abcdefghijklmnopqrstuvwxyzABCDEFGHIJKLMNOPQRSTUVWXYZ_.+-")==text.npos;
}

// The manifest identifies one extraction. No URL or path in it is followed.
// Verify all selected input digests before installing an immutable volume.
template<class Fetch>
class Tables {
    Fetch& fetch;
    std::stop_token stop;
    Json manifest;
    std::size_t limit=24*1024*1024;
    const Json& File(View key) const {
        return manifest.at("files").at(key);
    }
public:
    Text version;
    Tables(Fetch& f,std::stop_token token):fetch(f),stop(token) {
        if (stop.stop_requested()) return;
        manifest=Json::parse(fetch((Text(root)+"manifest.json").c_str(),6000L,128*1024),nullptr,false);
        if (!manifest.is_object() || !manifest.contains("kind") || manifest.at("kind")!="apc_projection" ||
            !manifest.contains("data_version") || !manifest.at("data_version").is_string()) return;
        auto current=String(manifest.at("data_version"));
        if (Version(current)) version=current;
    }
    template<std::size_t N>
    Text Revision(const std::array<View,N>& keys,View schema) const {
        if (version.empty() || stop.stop_requested()) return {};
        Text message=version+Text(schema);
        for (auto key:keys) {
            const auto& file=File(key);
            auto n=Number(file.at("size_bytes"),5*1024*1024);
            auto hash=String(file.at("sha256"));
            if (n<1 || file.at("path")!=Text(key)+".json" || !Hash(hash)) return {};
            message+=hash;
        }
        return Sha256Hex(message);
    }
    Json operator()(View key) {
        if (version.empty() || stop.stop_requested()) return {};
        auto n=Number(File(key).at("size_bytes"),5*1024*1024);
        if (n<=0 || static_cast<std::size_t>(n)>limit) return {};
        limit-=n;
        const auto file=Text(root)+Text(key)+".json";
        auto body=fetch(file.c_str(),11000L,n);
        if (body.size()!=static_cast<std::size_t>(n) || Sha256Hex(body)!=String(File(key).at("sha256"))) return {};
        auto table=Json::parse(body,nullptr,false);
        return table.is_array() ? std::move(table) : Json{};
    }
};

} // namespace kibo::web::projection
