#pragma once

#include "styles.hpp"

#include <httplib.h>
#include <zlib.h>

#include <charconv>
#include <limits>
#include <string>
#include <string_view>

namespace kibo::web {

inline std::string_view Trim(std::string_view value) {
    const auto a = value.find_first_not_of(" \t");
    return a == value.npos ? std::string_view{} : value.substr(a, value.find_last_not_of(" \t") + 1 - a);
}

// The POST route consumes the client's deflate stream itself. Keep response
// negotiation local to GET/HEAD so the HTTP library never inflates uploads.
inline bool AcceptsGzip(const httplib::Request& req) {
    bool wildcard{};
    const auto size = req.get_header_value_count("Accept-Encoding");
    for (std::size_t i = 0; i < size; ++i) {
        auto list = req.get_header_value("Accept-Encoding", "", i);
        for (char& ch : list) if (ch >= 'A' && ch <= 'Z') ch = static_cast<char>(ch + ('a' - 'A'));
        std::string_view rest{list};
        while (!rest.empty()) {
            const auto comma = rest.find(',');
            const auto item = Trim(rest.substr(0, comma));
            rest = comma == rest.npos ? std::string_view{} : rest.substr(comma + 1);
            const auto parameter = item.find(';');
            const auto token = Trim(item.substr(0, parameter));
            if (token != "gzip" && token != "*") continue;
            bool accepted = true;
            if (parameter != item.npos) {
                auto q = Trim(item.substr(parameter + 1));
                if (!q.starts_with("q=")) return false;
                q = Trim(q.substr(2));
                if (q.empty()) return false;
                double weight{};
                auto result = std::from_chars(q.data(), q.data() + q.size(), weight);
                accepted = result.ec == std::errc{} && result.ptr == q.data() + q.size() && weight > 0 && weight <= 1;
            }
            if (token == "gzip") return accepted;
            wildcard = accepted;
        }
    }
    return wildcard;
}

inline std::string Gzip(std::string_view body, int level) {
    if (body.size() > (std::numeric_limits<uInt>::max)()) return {};
    z_stream stream{};
    if (deflateInit2(&stream, level, Z_DEFLATED, 15 + 16, 8, Z_DEFAULT_STRATEGY) != Z_OK) return {};
    struct EndStream {
        z_stream* stream;
        ~EndStream() { deflateEnd(stream); }
    } cleanup{&stream};
    // A larger response is never used, so don't reserve its worst-case size.
    std::string encoded(body.size(), '\0');
    stream.next_in = reinterpret_cast<Bytef*>(const_cast<char*>(body.data()));
    stream.avail_in = static_cast<uInt>(body.size());
    stream.next_out = reinterpret_cast<Bytef*>(encoded.data());
    stream.avail_out = stream.avail_in;
    if (deflate(&stream, Z_FINISH) != Z_STREAM_END || !stream.avail_out) return {};
    encoded.resize(stream.total_out);
    return encoded;
}

inline bool Unmodified(const httplib::Request& req, httplib::Response& res, const std::string& tag) {
    res.set_header("ETag", tag);
    const auto list = req.get_header_value("If-None-Match");
    std::string_view items{list};
    while (!items.empty()) {
        const auto end = items.find(',');
        auto item = Trim(items.substr(0, end));
        if (item.starts_with("W/")) item.remove_prefix(2);
        if (item == "*" || item == std::string_view(tag).substr(2)) {
            res.status = 304;
            return true;
        }
        if (end == items.npos) break;
        items.remove_prefix(end + 1);
    }
    return false;
}

inline void Asset(const httplib::Request& req, httplib::Response& res, const std::string& revision,
                  std::string_view content, const std::string& compressed, const char* mime) {
    res.set_header("Vary", "Accept-Encoding");
    // Old tabs can request an older revision during a deployment.
    res.set_header("Cache-Control", req.get_param_value("v")==revision ?
                   "public, max-age=31536000, immutable" : "public, max-age=0, must-revalidate");
    if (Unmodified(req,res,"W/\"asset-"+revision+"\"")) return;
    if (!compressed.empty() && AcceptsGzip(req)) {
        res.set_header("Content-Encoding", "gzip");
        content=compressed;
    }
    res.set_content(content.data(),content.size(),mime);
}

inline void Stylesheet(const httplib::Request& req, httplib::Response& res) {
    static const auto compressed=Gzip(styles,Z_BEST_COMPRESSION);
    Asset(req,res,StyleRevision(),styles,compressed,"text/css; charset=utf-8");
}

inline void MapMotion(const httplib::Request& req, httplib::Response& res) {
    if (MapAsset().empty()) { res.status=404; return; }
    static const auto compressed=Gzip(MapAsset(),Z_BEST_COMPRESSION);
    Asset(req,res,MapRevision(),MapAsset(),compressed,"text/javascript; charset=utf-8");
}

inline void Motion(const httplib::Request& req, httplib::Response& res) {
    if (MotionAsset().empty()) { res.status=404; return; }
    static const auto compressed=Gzip(MotionAsset(),Z_BEST_COMPRESSION);
    Asset(req,res,MotionRevision(),MotionAsset(),compressed,"text/javascript; charset=utf-8");
}

inline void Report(const httplib::Request& req, httplib::Response& res, bool cacheable,
                   std::string body, const char* format) {
    res.set_header("Vary", "Accept-Encoding");
    if (cacheable && Unmodified(req, res, "W/\"" + Revision(body) + "\"")) return;
    if (body.size() >= 512 && AcceptsGzip(req)) {
        auto compressed = Gzip(body, 5);
        if (!compressed.empty()) {
            res.set_header("Content-Encoding", "gzip");
            body = std::move(compressed);
        }
    }
    res.set_content(std::move(body), format);
}

} // namespace kibo::web
