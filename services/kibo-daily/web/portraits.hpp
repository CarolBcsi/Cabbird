#pragma once

#include "http.hpp"
#include "index.hpp"

#include <png.h>
#include <webp/decode.h>
#include <webp/encode.h>

#include <algorithm>
#include <chrono>
#include <memory>
#include <mutex>
#include <vector>

namespace kibo::web::guide {

// Only re-encode small, still portraits from the indexed catalogs. Do not
// forward HTML, redirects, metadata or an arbitrary response to a visitor.
inline std::string Thumbnail(std::string_view bytes,bool terrain=false) {
    if (bytes.empty() || bytes.size() > 512 * 1024) return {};
    auto data = reinterpret_cast<const std::uint8_t*>(bytes.data());
    const int side=terrain?1024:100;
    std::vector<std::uint8_t> pixels;
    int width{}, height{};
    if (!terrain && bytes.starts_with("\x89PNG\r\n\x1a\n")) {
        png_image img{};
        img.version = PNG_IMAGE_VERSION;
        struct Release {
            png_image& image;
            ~Release() { png_image_free(&image); }
        } release{img};
        if (!png_image_begin_read_from_memory(&img, data, bytes.size()) ||
            !img.width || !img.height || img.width > unsigned(side) || img.height > unsigned(side)) return {};
        img.format = PNG_FORMAT_RGBA;
        width = static_cast<int>(img.width);
        height = static_cast<int>(img.height);
        pixels.resize(PNG_IMAGE_SIZE(img));
        if (!png_image_finish_read(&img, nullptr, pixels.data(), 0, nullptr)) return {};
    } else {
        WebPDecoderConfig cfg{};
        if (!WebPInitDecoderConfig(&cfg) ||
            WebPGetFeatures(data, bytes.size(), &cfg.input) != VP8_STATUS_OK ||
            cfg.input.has_animation || cfg.input.width > (terrain?2048:1024) || cfg.input.height > (terrain?2048:1024)) return {};
        const int largest = std::max({side, cfg.input.width, cfg.input.height});
        width = std::max(1, cfg.input.width * side / largest);
        height = std::max(1, cfg.input.height * side / largest);
        cfg.options.use_scaling = 1;
        cfg.options.scaled_width = width;
        cfg.options.scaled_height = height;
        cfg.output.colorspace = MODE_RGBA;
        pixels.resize(width * height * 4);
        cfg.output.is_external_memory = 1;
        cfg.output.u.RGBA = {pixels.data(), width * 4, pixels.size()};
        const auto status = WebPDecode(data, bytes.size(), &cfg);
        WebPFreeDecBuffer(&cfg.output);
        if (status != VP8_STATUS_OK) return {};
    }
    std::uint8_t* output{};
    const auto length = WebPEncodeRGBA(pixels.data(), width, height, width * 4, 76.f, &output);
    std::unique_ptr<std::uint8_t, decltype(&WebPFree)> owner(output, &WebPFree);
    if (!length || length > (terrain?512:16) * 1024u) return {};
    return {reinterpret_cast<const char*>(output), length};
}

class Portraits {
    using Clock = std::chrono::steady_clock;
    struct Image {
        std::mutex mutex;
        Clock::time_point expires{}, used{};
        std::string webp;
    };
    std::map<int, std::shared_ptr<Image>> cached_;
    std::mutex mutex_;

    std::shared_ptr<Image> For(int id) {
        std::lock_guard lock(mutex_);
        if (cached_.size() >= 320 && !cached_.contains(id)) {
            auto oldest = std::min_element(cached_.begin(), cached_.end(),
                [](const auto& a, const auto& b) { return a.second->used < b.second->used; });
            cached_.erase(oldest);
        }
        auto& image = cached_[id];
        if (!image) image = std::make_shared<Image>();
        image->used = Clock::now();
        return image;
    }

public:
    void Serve(const Directory& dir, const httplib::Request& req, httplib::Response& res) {
        using namespace std::chrono_literals;
        int id{};
        const auto value = req.matches[1].str();
        if (!req.params.empty() || std::from_chars(value.data(), value.data() + value.size(), id).ec != std::errc{}) {
            res.status = 400;
            return;
        }
        const auto sources = PortraitSources(dir, id);
        if (sources.empty()) {
            res.status = 404;
            return;
        }
        const auto icon = For(id);
        std::unique_lock lock(icon->mutex);
        if (icon->expires <= Clock::now()) {
            bool updated{};
            for (const auto& url : sources) {
                bool terrain=id==8000100 || id==8000101;
                auto fresh=Thumbnail(Fetch(url.c_str(),terrain?3000:1350),terrain);
                if (fresh.empty()) continue;
                icon->webp = std::move(fresh);
                updated = true;
                break;
            }
            // Last good rendition survives a transient upstream outage.
            icon->expires = Clock::now() + (updated ? 24h : 5min);
        }
        res.set_header("Referrer-Policy", "no-referrer");
        if (icon->webp.empty()) {
            // A reference site may be reachable from the browser but not
            // from this region. Never accept a caller-provided fallback.
            // Match the server's retry window. Reordering a team must not
            // re-request the same set of temporary redirects on every tap.
            res.set_header("Cache-Control", "private, max-age=300");
            res.set_redirect(sources.front(), 302);
            return;
        }
        res.set_header("Cache-Control", "public, max-age=2592000, stale-if-error=604800");
        if (Unmodified(req, res, "W/\"pet-" + Revision(icon->webp) + "\"")) return;
        res.set_content(icon->webp, "image/webp");
    }
};

} // namespace kibo::web::guide
