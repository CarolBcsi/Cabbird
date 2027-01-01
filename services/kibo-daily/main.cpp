#define CPPHTTPLIB_REQUEST_URI_MAX_LENGTH 8192
#define CPPHTTPLIB_HEADER_MAX_COUNT 64
// A complete, form-encoded work roster can exceed the library's 8 KiB default.
#define CPPHTTPLIB_FORM_URL_ENCODED_PAYLOAD_MAX_LENGTH (128 * 1024)
#include <httplib.h>
#include <zlib.h>

#include "store.hpp"
#include "advisory.hpp"
#include "peers.hpp"
#include "web/http.hpp"
#include "web/atlas_exchange.hpp"
#include "web/atlas_strike_model.hpp"
#ifdef KIBO_WITH_GUIDES
#include "web/portraits.hpp"
#include "web/atlas_sources_match.hpp"
#endif
#ifdef KIBO_SAMPLE_IMPORT
#include "digest.hpp"
#endif

#include <algorithm>
#include <filesystem>
#include <mutex>
#include <functional>
#include <thread>
#include <unordered_map>

namespace kibo {
namespace {

using httplib::Request;
using httplib::Response;
using httplib::Server;
namespace fs = std::filesystem;
constexpr std::size_t bodyLimit = 256 * 1024;
struct BodyTooLarge {};

// Allow an operator to preload an exact, finite set of compressed example
// packets into a different database. No credentials are shipped to browsers.
// Live packets cannot become examples, or examples become live submissions.
bool ApprovedExample(std::string_view allow, const std::string& packet) {
#ifdef KIBO_SAMPLE_IMPORT
    if (allow.empty()) return false;
    const auto hex=Sha256Hex(packet);
    if (hex.empty()) return false;
    while (!allow.empty()) {
        auto end = allow.find(',');
        if (allow.substr(0, end) == hex) return true;
        if (end == allow.npos) break;
        allow.remove_prefix(end + 1);
    }
#else
    (void)allow;
    (void)packet;
#endif
    return false;
}

std::string ArtOrigin() {
    auto url = Environment("KIBO_ART_ORIGIN");
    if (url.empty()) return {};
    if (!url.starts_with("https://") || url.size() > 261) throw InvalidRequest{};
    std::string_view host{url};
    host.remove_prefix(8);
    while (true) {
        auto dot = host.find('.');
        auto label = host.substr(0, dot);
        if (label.empty() || label.size() > 63 || label.front() == '-' || label.back() == '-' ||
            label.find_first_not_of("0123456789abcdefghijklmnopqrstuvwxyzABCDEFGHIJKLMNOPQRSTUVWXYZ-") !=
                std::string_view::npos)
            throw InvalidRequest{};
        if (dot == std::string_view::npos) break;
        host.remove_prefix(dot + 1);
    }
    return url;
}

class Artwork {
    std::map<std::string, std::pair<std::string, std::string>> files_;
public:
    Artwork() {
        const fs::path root{"web/art"};
        if (!fs::is_directory(root) || fs::is_symlink(root)) return;
        const std::map<std::string, std::string> types{{".webp", "image/webp"}, {".png", "image/png"},
                                                      {".jpg", "image/jpeg"}};
        for (const auto& item : fs::recursive_directory_iterator(root)) {
            if (item.is_symlink() || !item.is_regular_file() || !item.file_size()) continue;
            auto type = types.find(item.path().extension().string());
            if (type == types.end()) continue;
            auto path = item.path().lexically_relative(root).generic_string();
            files_.emplace("/art/" + path, std::make_pair(item.path().string(), type->second));
        }
    }

    bool Complete() const {
        for (auto name : {"paper", "sky", "winter"})
            if (!files_.contains("/art/" + std::string(name) + ".webp")) return false;
        for (std::size_t i = 0; i < catalog::elements.size(); ++i)
            if (!files_.contains("/art/e" + std::to_string(i) + ".webp")) return false;
        for (const auto& species : catalog::names)
            if (species.portrait && !files_.contains("/art/" + std::to_string(species.id) + ".webp"))
                return false;
        return true;
    }

    void Serve(const Request& req, Response& res) const {
        auto it = files_.find(req.path);
        if (it == files_.end()) {
            res.status = 404;
            return;
        }
        res.set_header("Cache-Control", "public, max-age=2592000");
        res.set_file_content(it->second.first, it->second.second);
    }
};

// Keep one public index for actual books, entries and localized material.
// Dates, selected rows, personal progress and calculator inputs are open-ended.
constexpr std::array facets{
    "q","within","theme","day","period","demo","pick","source","species","affix",
    "calc","points","done","pace","lv","earned","target","site","topic","original",
    "base","layer","plane","area","course","marker","tile","when","route","start"
};

const std::string& Robots() {
    static const auto policy = [] {
        std::string text = "User-agent: GoogleOther\nDisallow: /\n\n"
                           "User-agent: *\nDisallow: /v1/\nDisallow: /v2/\nDisallow: /v3/\nDisallow: /healthz\n";
        for (const auto* key : facets) {
            text += "Disallow: /*?" + std::string(key) + "=\n";
            text += "Disallow: /*?*&" + std::string(key) + "=\n";
        }
        return text;
    }();
    return policy;
}

bool AtlasFacet(const Request& req) {
    return std::any_of(facets.begin(), facets.end(),
                       [&](const char* key) { return req.has_param(key); });
}

// Trust forwarded addresses only behind an explicitly configured number of
// proxies. Ignore client-supplied prefixes. Keep only an in-memory hash for
// the current minute, never a request log or persistent identifier.
class RateLimit {
    struct Bucket { int writes{}, urgent{}, reads{}, icons{}, previews{}; };
    const int proxies_ = ParseNumber(Environment("TRUST_PROXY_HOPS", "0"), 0, 8);
    const std::size_t maxPeers_ = ParseNumber(Environment("RATE_MAX_PEERS", "65536"), 1, 1048576);
    std::mutex mutex_;
    std::unordered_map<std::size_t, Bucket> counts_;
    int researchReads_{}, searchReads_{};
    std::chrono::steady_clock::time_point reset_{};

    std::size_t Peer(const Request& req) const {
        auto hash = std::hash<std::string>{};
        if (proxies_ == 0 || req.get_header_value_count("X-Forwarded-For") != 1)
            return hash(req.remote_addr);
        std::string addresses = req.get_header_value("X-Forwarded-For");
        std::string_view chain{addresses};
        for (int i = 1; i < proxies_; ++i) {
            const auto comma = chain.rfind(',');
            if (comma == std::string_view::npos) return hash(req.remote_addr);
            chain = chain.substr(0, comma);
        }
        auto ip = chain.substr(chain.rfind(',') + 1);
        while (!ip.empty() && ip.front() == ' ') ip.remove_prefix(1);
        while (!ip.empty() && ip.back() == ' ') ip.remove_suffix(1);
        if (ip.empty() || ip.size() > 45) return hash(req.remote_addr);
        std::array<unsigned char, 16> binary{};
        const auto field = std::string(ip);
        if (inet_pton(AF_INET, field.c_str(), binary.data()) == 1)
            return hash(std::string(reinterpret_cast<const char*>(binary.data()), 4));
        if (inet_pton(AF_INET6, field.c_str(), binary.data()) == 1)
            return hash(std::string(reinterpret_cast<const char*>(binary.data()), 16));
        return hash(req.remote_addr);
    }

public:
    std::size_t NoticePeer(const Request& req) const { return Peer(req); }
    bool Admit(const Request& req) {
        using namespace std::chrono_literals;
        auto id = Peer(req);
        std::lock_guard lock(mutex_);
        const auto now = std::chrono::steady_clock::now();
        if (now >= reset_) {
            counts_.clear();
            researchReads_ = searchReads_ = 0;
            reset_ = now + 60s;
        }
        // Bound process-wide reads while crawlers refresh their cached robots.txt.
        // A declared crawler gets the same response, on a separate smaller budget.
        if (req.path == "/atlas" && (req.method == "GET" || req.method == "HEAD")) {
            auto agent = req.get_header_value("User-Agent");
            for (auto& ch : agent) if (ch >= 'A' && ch <= 'Z') ch = static_cast<char>(ch + 'a' - 'A');
            if (agent.find("googleother") != std::string::npos) return ++researchReads_ <= 2;
            if (agent.find("googlebot") != std::string::npos) return ++searchReads_ <= 8;
        }
        if (counts_.size() >= maxPeers_ && !counts_.contains(id)) return false;
        auto& b = counts_[id];
        if (req.path.starts_with("/icons/") && req.method != "POST") return ++b.icons <= 720;
        if ((req.path=="/atlas/placement" || req.path=="/atlas/trade" || req.path=="/atlas/drawlog") && req.method=="POST") return ++b.previews<=60;
        // A large daily catch-up behind the same NAT must not consume the
        // admission budget of a newly observed notice.
        if (req.method=="POST" && req.path=="/v2/notices") return ++b.urgent<=60;
        return req.method == "POST" ? ++b.writes <= 60 : ++b.reads <= 180;
    }
};

bool JsonContent(const Request& req) {
    if (req.get_header_value_count("Content-Type") != 1 || req.get_header_value_count("Content-Encoding") > 1)
        return false;
    auto lower = [](std::string& value) {
        for (char& c : value) if (c >= 'A' && c <= 'Z') c = static_cast<char>(c + ('a' - 'A'));
    };
    if (req.has_header("Content-Encoding")) {
        auto encoding = req.get_header_value("Content-Encoding");
        lower(encoding);
        if (encoding != "deflate") return false;
    }
    auto type = req.get_header_value("Content-Type");
    const auto end = type.find(';');
    if (end != std::string::npos) type.resize(end);
    while (!type.empty() && type.back() == ' ') type.pop_back();
    lower(type);
    return type == "application/json";
}

std::string InflateReport(const std::string& body) {
    // HTTP deflate uses one zlib stream, including its checksum. A single
    // extra output byte distinguishes oversize data from a full valid buffer.
    std::string decoded(bodyLimit + 1, '\0');
    auto size = static_cast<uLongf>(decoded.size());
    auto consumed = static_cast<uLong>(body.size());
    const int status = uncompress2(reinterpret_cast<Bytef*>(decoded.data()), &size,
        reinterpret_cast<const Bytef*>(body.data()), &consumed);
    if (size > bodyLimit) throw BodyTooLarge{};
    if (status == Z_MEM_ERROR) throw std::bad_alloc{};
    if (status != Z_OK || consumed != body.size()) throw InvalidRequest{};
    decoded.resize(size);
    return decoded;
}

int Run() {
    const auto host = Environment("BIND_ADDRESS", "127.0.0.1");
    if (host != "127.0.0.1" && host != "0.0.0.0") throw InvalidRequest{};
    const int port = ParseNumber(Environment("PORT", "10000"), 1, 65535);
    const int workers = ParseNumber(Environment("HTTP_WORKERS", "6"), 2, 64);
    const auto origin = ArtOrigin();
    std::string guides;
#ifdef KIBO_WITH_GUIDES
    web::guide::Portraits portraits;
    std::unique_ptr<web::guide::Index> directory;
    if (Environment("KIBO_GUIDES", "0") == "1") {
        if (curl_global_init(CURL_GLOBAL_DEFAULT) == CURLE_OK) {
            directory = std::make_unique<web::guide::Index>(Environment("KIBO_GUIDE_CACHE"));
            guides = " " + std::string(web::guideHost) + " " + std::string(web::artworkHost) +
                     " " + std::string(web::thumbHost) +
                     " https://promilia.wiki/media/ https://promilia.wiki/cn-35102511/ https://promilia.wiki/api/media/v1/ https://patchwiki.biligame.com/images/ap/ https://img.azuprohub.com https://raw.githubusercontent.com/X-Zero-L/AzurPromiliaData/main/apc/map_textures/ https://badagyeol.kr/worldmap_100.webp https://badagyeol.kr/worldmap_101.webp https://badagyeol.kr/worldmap_200.webp https://img2-tc.tapimg.com https://img-tc.tapimg.com https://webstatic.manjuu.com https://webusstatic.yo-star.com https://i.ytimg.com https://azurpromilia.jp https://project-alelab.com/assets/azur-promilia/guides/farm-kibo-locations/";
        } else std::cerr << "Public Kibo directory disabled: HTTPS client unavailable.\n";
    }
#endif
    Artwork artwork;
    const bool hasArt = !origin.empty() || artwork.Complete();
    RateLimit limit;
    const bool readOnly = ReadOnlyMode();
    Store store(readOnly);
    std::jthread publisher;
    if (!readOnly) publisher = std::jthread([&](std::stop_token stop) { store.Run(stop); });
    const auto mode = Environment("KIBO_DEMO", "off");
    const bool loading = mode == "load" && !readOnly;
    const auto allowed = loading ? Environment("KIBO_DEMO_DIGESTS") : std::string{};
    const auto through = Environment("KIBO_DEMO_THROUGH");
    std::unique_ptr<Store> preview;
    std::jthread examplePublisher;
    if (loading || mode == "show") {
        ParseDay(through);
        preview = std::make_unique<Store>(!loading, true);
        if (loading)
            examplePublisher = std::jthread([&](std::stop_token stop) { preview->Run(stop); });
    }
    AdvisoryServer server([&](const std::string& region){ return store.ReportWindow(region); });
    server.new_task_queue = [workers] { return new httplib::ThreadPool(workers, workers, 256); };
    server.set_payload_max_length(bodyLimit);
    server.set_read_timeout(10);
    server.set_write_timeout(15);
    // The public edge retains the browser connection. This custom WS
    // handoff waits in-place for the next HTTP request, so an idle proxy
    // socket must not occupy a worker that can accept a report instead.
    if (ParseNumber(Environment("TRUST_PROXY_HOPS","0"),0,8)>0)
        server.set_keep_alive_max_count(1);
    server.set_keep_alive_timeout(5);
    server.set_default_headers({{"X-Content-Type-Options", "nosniff"}});
    const auto pagePolicy = "default-src 'none'; script-src 'self'; style-src 'self' 'unsafe-inline'; img-src 'self'" +
        (origin.empty() ? std::string{} : " " + origin) + guides +
        "; font-src 'self'; base-uri 'none'; form-action 'self'; frame-ancestors 'none'; "
        "frame-src https://www.youtube-nocookie.com https://player.bilibili.com";
    server.set_exception_handler([](const Request&, Response& res, std::exception_ptr error) {
        try {
            std::rethrow_exception(error);
        } catch (const InvalidRequest&) {
            res.status = 400;
        } catch (const BodyTooLarge&) {
            res.status = 413;
        } catch (const QuotaReached&) {
            res.status = 429;
            res.set_header("Retry-After", "3600");
        } catch (...) {
            res.status = 503;
            res.set_header("Retry-After", "60");
        }
        if (!res.has_header("Cache-Control")) res.set_header("Cache-Control", "no-store");
    });
    server.set_pre_routing_handler([&](const Request& req, Response& res) {
        if (!req.path.starts_with("/art/") && req.path != "/healthz" && req.path != "/robots.txt" && !limit.Admit(req)) {
            res.status = 429;
            res.set_header("Retry-After", "60");
            res.set_header("Cache-Control", "no-store");
        } else if (req.target.size()>2048 && !(req.path=="/atlas" && req.method=="GET" &&
                   req.get_param_value("book")=="tools" && req.get_param_value("calc")=="tiers")) {
            // Hundreds of checked portraits may be submitted in one edit.
            res.status=414;
            res.set_header("Cache-Control","no-store");
        } else if (req.path=="/v2/advisory/live") {
            return server.Subscribe(req,res,limit.NoticePeer(req));
        } else if (req.path == "/v1/daily" || req.path == "/v1/stats") {
            res.status = 410;
            res.set_header("Cache-Control", "no-store");
        } else if (req.method=="POST" && (req.target=="/atlas/placement" || req.target=="/atlas/trade" || req.target=="/atlas/drawlog")) {
            // Stateless preview only. It has no database or upload path.
            if (req.has_header("Sec-Fetch-Site") && req.get_header_value("Sec-Fetch-Site")!="same-origin")
                res.status=403;
            else if (req.get_header_value_count("Content-Type")!=1 || req.has_header("Content-Encoding") ||
                req.get_header_value("Content-Type")!="application/x-www-form-urlencoded")
                res.status=415;
            else if (req.get_header_value_count("Content-Length")!=1 || req.has_header("Transfer-Encoding") ||
                web::station::Count(req.get_header_value("Content-Length"),128*1024)<1)
                res.status=413;
            else return Server::HandlerResponse::Unhandled;
            res.set_header("Cache-Control","no-store");
        } else if (req.method == "POST" && req.target != "/v2/daily" && req.target != "/v2/daily/early" &&
                   req.target != "/v2/notices" &&
                   !(loading && req.target == "/v2/daily?demo=1")) {
            res.status = 400;
        } else if (req.method == "POST" && readOnly) {
            res.status = 503;
            res.set_header("Retry-After", "60");
            res.set_header("Cache-Control", "no-store");
        } else if (req.method == "POST" && (!JsonContent(req) ||
                   ((req.target == "/v2/daily/early" || req.target == "/v2/notices") && !req.has_header("Content-Encoding")))) {
            res.status = 415;
        } else {
            return Server::HandlerResponse::Unhandled;
        }
        return Server::HandlerResponse::Handled;
    });
    server.Get(R"(/robots\.txt)", [](const Request& req, Response& res) {
        res.set_header("Cache-Control", "public, max-age=3600");
        web::Report(req, res, true, Robots(), "text/plain; charset=utf-8");
    });
    server.Get("/healthz", [](const Request&, Response& res) {
        res.set_content("ok\n", "text/plain");
    });
    server.Get(R"(/assets/journal-v1\.woff2)", [](const Request&, Response& res) {
        res.set_header("Cache-Control","public, max-age=31536000, immutable");
        res.set_file_content("web/journal-v1.woff2","font/woff2");
    });

    server.Get(R"(/assets/lucide-v1\.woff2)", [](const Request&, Response& res) {
        res.set_header("Cache-Control","public, max-age=31536000, immutable");
        res.set_file_content("web/lucide-v1.woff2","font/woff2");
    });

    server.Get("/assets/kibo.css", web::Stylesheet);
    server.Get("/assets/motion.js", web::Motion);
    server.Get("/assets/map.js", web::MapMotion);
#ifdef KIBO_WITH_GUIDES
    if (directory) {
        server.Get(R"(/covers/([0-9]+)-([0-9]+-[0-9]+)\.webp)", [&](const Request& req, Response& res) {
            const auto index = directory->ForPage();
            for (const auto& story : index->jpNews) {
                if (!story.preview || story.id != req.matches[1].str() ||
                    web::Revision(story.cover) != req.matches[2].str() ||
                    (story.expires && story.expires<=web::guide::NewsTime())) continue;
                res.set_header("Cache-Control","public, max-age=2592000, immutable");
                if (web::Unmodified(req,res,"W/\"cover-"+web::Revision(*story.preview)+"\"")) return;
                res.set_content(*story.preview,"image/webp");
                return;
            }
            res.status=404;
        });
    }

    if (directory)
        server.Get(R"(/icons/([1-9][0-9]{0,9})\.webp)", [&](const Request& req, Response& res) {
            portraits.Serve(*directory->ForPage(), req, res);
        });
#endif
    server.Get("/art/.*", [&](const Request& req, Response& res) { artwork.Serve(req, res); });
    const auto upload = [&](const Request& req, Response& res, const httplib::ContentReader& read) {
        res.set_header("Cache-Control", "no-store");
        // cpp-httplib v0.73 passes its mutable Request to this callback as
        // const. Its server reader forces automatic decoding (or 415 if
        // compiled without zlib). Hide only the validated coding during
        // this synchronous read so we can check the entire stream ourselves.
        auto& headers = const_cast<Request&>(req).headers;
        const bool deflated = headers.erase("Content-Encoding") != 0;
        std::string body;
        const bool ok = read([&](const char* chunk, std::size_t n) {
            if (n > bodyLimit - body.size()) throw BodyTooLarge{};
            body.append(chunk, n);
            return true;
        });
        if (deflated) headers.emplace("Content-Encoding", "deflate");
        if (!ok) {
            if (res.status < 400) res.status = 400;
            return;
        }
        const bool example = req.target == "/v2/daily?demo=1";
        if (example && (!loading || !deflated || !ApprovedExample(allowed, body))) {
            res.status = 403;
            return;
        }
        if (deflated) body = InflateReport(body);
        if (req.target == "/v2/notices") {
            const auto submission=notices::Parse(body);
            res.status=store.ReportNotice(submission,limit.NoticePeer(req),[&]{server.Publish(submission.region);});
            if (res.status==204) res.set_header("X-Kibo-Receipt","stored");
            return;
        }
        const bool early = req.target == "/v2/daily/early";
        auto reports = ParseSubmission(body, early);
        res.status = (example ? *preview : store).Save(reports, early);
        // Acknowledge the commit to this caller only. No public receipt lookup.
        if (early && res.status == 204) res.set_header("X-Kibo-Receipt", "stored");
    };
    server.Post("/v2/notices",upload);
    server.Post("/v2/daily", upload);
    server.Post("/v2/daily/early", upload);
    const auto noticePage = [&](const Request& req,Response& res) {
        const bool page=req.path=="/notices";
        for (const auto& [name,_]:req.params)
            if (name!="period" && name!="region" && (!page || (name!="theme" && name!="lang"))) throw InvalidRequest{};
        auto f=ParseFilter(req.params,page);
        if (!req.params.count("period")) f.period=7;
        if (!f.period || (!page && req.params.size()!=2)) throw InvalidRequest{};
        const auto data=store.Notices(f);
        res.set_header("Cache-Control","no-store");
        if (page) {
            res.set_header("Content-Security-Policy",pagePolicy);
            res.set_header("Referrer-Policy","no-referrer");
#ifdef KIBO_WITH_GUIDES
            if (directory) f.directory=directory->ForPage();
#endif
            f.hasArt=hasArt;
            f.artOrigin=origin;
            web::Report(req,res,false,RenderNotices(f,data),"text/html; charset=utf-8");
        } else {
            res.set_content(notices::Describe(f,data),"application/json; charset=utf-8");
        }
    };
    server.Get("/notices",noticePage);
    const auto atlasPage=[&](const Request& req, Response& res) {
        bool trading=req.method=="POST" && req.target=="/atlas/trade";
        const bool delivery=trading && req.get_param_value("calc")=="delivery";
        if (req.method=="POST" && req.params.size()>(delivery?8224u:trading?1450u:64u)) throw InvalidRequest{};
        auto params = req.params;
        web::explore::Choice survey;
        if (req.get_param_value("book")=="map") {
            using namespace web::explore;
            auto take=[&](const char* key) {
                if (params.count(key)>1) throw InvalidRequest{};
                params.erase(key);
                return req.get_param_value(key);
            };
            auto number=[&](const char* key) {
                auto field=take(key);
                return field.empty()?0:ParseNumber(field,0,999999999);
            };
            survey.plane=number("plane");survey.area=number("area");survey.start=number("start");
            survey.base=take("base");survey.layer=take("layer");survey.kind=take("marker");
            survey.when=take("when");survey.tile=take("tile");survey.course=take("course");
            const auto route=take("route");
            if ((!route.empty() && route!="0" && route!="1") ||
                (!survey.base.empty() && survey.base!="cn" && survey.base!="jp" && survey.base!="kr") ||
                (!survey.course.empty() && (survey.base!="kr" || !web::explore::TripId(survey.course) ||
                    !survey.tile.empty() || !survey.kind.empty() || !survey.when.empty() ||
                    (!survey.layer.empty() && survey.layer!="all") || survey.area || req.has_param("entry"))) ||
                (!survey.layer.empty() && std::find(layers.begin(),layers.end(),survey.layer)==layers.end()) ||
                (!survey.when.empty() && std::find(windows.begin(),windows.end(),survey.when)==windows.end()) ||
                survey.tile.size()>4 || survey.tile.find_first_not_of("0123456789abcdef")!=std::string::npos ||
                survey.kind.size()>48 ||
                survey.kind.find_first_not_of("0123456789abcdefghijklmnopqrstuvwxyzABCDEFGHIJKLMNOPQRSTUVWXYZ-")!=std::string::npos)
                throw InvalidRequest{};
            survey.route=route=="1";
            if ((survey.start && !survey.route) || req.has_param("list") || req.has_param("ref") ||
                (req.has_param("entry") && survey.layer!="kibo" && survey.layer!="item" &&
                 survey.layer!="egg" && survey.layer!="place" && !(survey.base=="jp" && survey.layer=="find" &&
                 (survey.kind.empty() || survey.kind=="readable")))) throw InvalidRequest{};
        }
        web::planner::Model plan;
        const bool review=req.method=="POST" && req.target=="/atlas/drawlog";
        if (review) {
            if (req.get_param_value("book")!="tools" || req.get_param_value("calc")!="drawlog" ||
                req.body.size()>75000 || params.count("ranks")!=1) throw InvalidRequest{};
            plan.drawlog=req.get_param_value("ranks");
            if (!web::observation::Valid(plan.drawlog)) throw InvalidRequest{};
            plan.calculated=true;
            params.erase("ranks");
            for (const auto& [key,_]:params)
                if (key!="book" && key!="calc" && key!="region" && key!="lang" && key!="edition" && key!="theme" &&
                    key!="period" && key!="day" && key!="demo" && key!="gorder" && key!="gpool") throw InvalidRequest{};
        } else if (delivery) {
            // The HTTP parser may coalesce byte-identical repeated key/value pairs.
            if (req.get_param_value("book")!="tools" || req.body.size()>128*1024 ||
                std::size_t(std::count(req.body.begin(),req.body.end(),'&'))+1!=params.size()) throw InvalidRequest{};
            plan.privateStock=true;
            int total=0;
            for (auto it=params.begin();it!=params.end();) {
                const auto& [key,text]=*it;
                const bool wanted=key.starts_with("want");
                if (!wanted && !key.starts_with("bag")) {++it;continue;}
                const int id=ParseNumber(key.substr(wanted?4:3),1,999999999);
                if (key!=(wanted?"want":"bag")+std::to_string(id) || params.count(key)!=1) throw InvalidRequest{};
                if (!text.empty()) {
                    const int amount=ParseNumber(text,0,wanted?10000:1000000);
                    if (wanted && (total+=amount)>100000) throw InvalidRequest{};
                    if (amount) (wanted?plan.orders:plan.stock).emplace(id,amount);
                }
                it=params.erase(it);
            }
            plan.calculated=true;
        } else if (trading) {
            if (req.get_param_value("book")!="tools" || req.get_param_value("calc")!="sell" ||
                !req.has_param("desk") || !req.has_param("realm") || !req.has_param("asof") ||
                req.body.size()>128*1024) throw InvalidRequest{};
            plan.privateStock=true;
        } else if (req.method=="POST") {
            if (req.target!="/atlas/placement" || req.get_param_value("book")!="tools" ||
                req.get_param_value("calc")!="staff" || req.body.size()>128*1024) throw InvalidRequest{};
            auto form=std::make_shared<web::station::Entry>();
            if (!web::station::Take(params,*form)) throw InvalidRequest{};
            for (const auto& [key,_]:params)
                if (key!="book" && key!="calc" && key!="region" && key!="lang" && key!="edition" && key!="theme" &&
                    key!="period" && key!="day" && key!="world") throw InvalidRequest{};
            plan.staff=std::move(form);plan.calculated=true;
        }
        if (req.get_param_value("book")=="tools") {
            plan.mode=req.get_param_value("calc");
            if (plan.mode.empty()) plan.mode="pull";
            const auto fields=web::planner::Fields(plan.mode);
            if (fields.empty() || fields.size()>plan.values.size() || params.count("calc")>1) throw InvalidRequest{};
            params.erase("calc");
            if (plan.mode=="fit") {
                for (auto it=params.begin();it!=params.end();) {
                    const auto& [key,text]=*it;
                    if (!key.starts_with("omit")) {++it;continue;}
                    int id=ParseNumber(key.substr(4),1,99999999);
                    if (key!="omit"+std::to_string(id) || params.count(key)!=1 || text!="1" || plan.stock.size()>=160)
                        throw InvalidRequest{};
                    plan.stock.emplace(id,1);
                    it=params.erase(it);
                }
            }
            if (plan.mode=="strike") {
                if (params.count("seq")) {
                    plan.sequence=req.get_param_value("seq");
                    if (params.count("seq")!=1 || !web::encounter::rotation::Valid(plan.sequence))
                        throw InvalidRequest{};
                    params.erase("seq");
                }
                for (auto it=params.begin();it!=params.end();) {
                    const auto& [key,text]=*it;
                    if (key=="fxkey" || !key.starts_with("fx")) {++it;continue;}
                    int id=ParseNumber(key.substr(2),101,9999);
                    if (key!="fx"+std::to_string(id) || params.count(key)!=1 || plan.stock.size()>=64) throw InvalidRequest{};
                    plan.stock.emplace(id,ParseNumber(text,0,99));
                    it=params.erase(it);
                }
            }
            if (plan.mode=="sell") {
                for (auto it=params.begin();it!=params.end();) {
                    const auto& [key,text]=*it;
                    if (!key.starts_with("ask")) {++it;continue;}
                    int id=ParseNumber(key.substr(3),1,999999999);
                    if (key!="ask"+std::to_string(id) || params.count(key)!=1) throw InvalidRequest{};
                    if (!text.empty()) {
                        if (plan.prices.size()>=(trading?700u:32u)) throw InvalidRequest{};
                        plan.prices.emplace(id,ParseNumber(text,1,10000000));
                    }
                    it=params.erase(it);
                }
            }
            if (plan.mode=="hatch" || plan.mode=="sell" || plan.mode=="train" || plan.mode=="make" || plan.mode=="tech") {
                for (auto it=params.begin();it!=params.end();) {
                    const auto& [key,text]=*it;
                    if (!key.starts_with("bag")) {++it;continue;}
                    const int id=ParseNumber(key.substr(3),1,999999999);
                    if (key!="bag"+std::to_string(id) || params.count(key)!=1) throw InvalidRequest{};
                    if (!text.empty()) {
                        const int amount=ParseNumber(text,0,trading?1000000:plan.mode=="hatch"?10000:100000000);
                        if (amount) plan.stock.emplace(id,amount);
                        if (plan.stock.size()>(trading?700u:plan.mode=="sell"?64u:plan.mode=="train"?160u:plan.mode=="make"?80u:plan.mode=="tech"?256u:512u)) throw InvalidRequest{};
                    }
                    it=params.erase(it);
                }
                plan.calculated=!plan.stock.empty();
            }
            plan.values=web::planner::Initial(fields);
            for (std::size_t i=0;i<fields.size();++i) {
                const auto& input=fields[i];
                if (!params.count(input.key)) continue;
                if (params.count(input.key)!=1) throw InvalidRequest{};
                auto raw=req.get_param_value(input.key);
                if (raw.empty() && input.initial==-1) {params.erase(input.key);continue;}
                if (input.decimal) {
                    int scaled=web::fixed::Score(raw);
                    if (scaled<input.minimum || scaled>input.maximum) throw InvalidRequest{};
                    plan.values[i]=scaled;
                } else plan.values[i]=ParseNumber(raw,input.minimum,input.maximum);
                plan.calculated=true;
                params.erase(input.key);
            }
            if (plan.mode=="tiers") {
                if (!web::tiers::Change(params,plan.values[0],plan.board)) throw InvalidRequest{};
                plan.calculated=true;
            }
            if (plan.mode=="observe") {
                using namespace web::observation;
                auto& v=plan.values;
                if (v[Step] && v[Step]!=1 && v[Step]!=10 && v[Step]!=100) throw InvalidRequest{};
                if (v[Count] && !v[Seed]) throw InvalidRequest{};
                if (v[Step] && !v[Seed]) v[Seed]=1;
            }
            if (plan.mode=="strike" && !plan.sequence.empty() && plan.values[web::encounter::Mode]!=2)
                throw InvalidRequest{};
            if (trading && !delivery && params.count("pickmethod")) {
                if (params.count("pickmethod")!=1) throw InvalidRequest{};
                plan.values[23]=ParseNumber(req.get_param_value("pickmethod"),1,5);
                params.erase("pickmethod");
            }
            if (trading && !delivery && (plan.values[17]<2 || !plan.values[15] || !plan.values[16] || plan.values[14]==3)) throw InvalidRequest{};
            if (plan.mode=="sell" && ((!plan.prices.empty() && (!plan.values[15] || !plan.values[16])) ||
                (plan.values[16] && !web::sources::ValidDay(plan.values[16])))) throw InvalidRequest{};
            if (plan.mode=="staff" && (!web::station::Species(plan.values[2]) ||
                (plan.values[3]==1 && plan.values[1]) || (plan.values[3] && plan.values[2]))) throw InvalidRequest{};
            if (plan.mode=="elements" && plan.values[24]) {
                plan.values[1]=plan.values[24]-1;
                plan.values[24]=0;
            }
            if (plan.mode=="elements" && plan.values[23]) {
                for (int i=3;i<=11;++i) std::swap(plan.values[i],plan.values[i+9]);
                plan.values[23]=0;
            }
        }
        for (const auto& [name, value] : params) {
            if (params.count(name) != 1 || (name != "book" && name != "entry" && name != "edition" &&
                name != "list" && name != "ref" && name != "pick" && name != "via" &&
                name != "site" && name != "topic" && name != "original" && name != "within" &&
                name != "lv" && name != "target" && name != "earned" && name != "points" &&
                name != "done" && name != "pace" &&
                name != "day" && name != "period" && name != "demo" &&
                name != "source" && name != "species" && name != "egg" && name != "affix" &&
                name != "region" && name != "theme" && name != "lang" && name != "page" && name != "q"))
                throw InvalidRequest{};
        }
        const auto book = params.count("book") ? req.get_param_value("book") : std::string("kibo");
        const auto edition = req.get_param_value("edition");
        const auto collection = req.get_param_value("list");
        const auto reference = req.get_param_value("ref");
        std::string within;
        if (params.count("within")) {
            if (book!="sources" || reference.empty()) throw InvalidRequest{};
            within=req.get_param_value("within");
            ValidateSearchTerm(within);
            params.erase("within");
        }
        const auto entry = params.count("entry") ? ParseNumber(req.get_param_value("entry"), 1,
            book=="life" && collection=="gather" ? 2000000000:999999999) : 0;
        static constexpr std::array books{"kibo","hero","anima","egg","talent","factor","item","gear",
                                          "codes","guides","sources","tools","all","achieve","field","map","team","build","home",
                                          "stage","food","reading","blessing","trade","ranch","farm","work","study",
                                          "tutorial","enemy","vehicle","life"};
        if (std::find(books.begin(), books.end(), book) == books.end() ||
            (!edition.empty() && edition != "zh-CN" && edition != "zh-TW" &&
             edition != "ja-JP" && edition != "en-US")) throw InvalidRequest{};
        const auto site=req.get_param_value("site");
        const auto topic=req.get_param_value("topic");
        const auto original=req.get_param_value("original");
        if (book=="sources") {
            using namespace web::sources;
            if (entry || (!collection.empty() && collection!="tables" && (site!="archive" || !ShelfByKey(collection))) || (!reference.empty() && (reference.size()>20 ||
                reference.find_first_not_of("0123456789")!=std::string::npos)) || (!site.empty() && !Find(site)) ||
                (!topic.empty() && std::find(std::begin(topics),std::end(topics),topic)==std::end(topics)) ||
                (!original.empty() && std::find(std::begin(languages),std::end(languages),original)==std::end(languages)))
                throw InvalidRequest{};
            params.erase("site");params.erase("topic");params.erase("original");
        } else if (params.count("site") || params.count("topic") || params.count("original")) throw InvalidRequest{};
        if (book=="tools" && (entry || !reference.empty() || !collection.empty())) throw InvalidRequest{};
        const bool field=book=="field";
        if (book=="life" && ((entry && collection.empty()) || !reference.empty())) throw InvalidRequest{};
        const bool validList=book=="sources" ? collection=="tables" || web::sources::ShelfByKey(collection)!=nullptr :
            book=="life" ? web::life::Section(collection)!=web::life::Count :
            web::journey::Supports(book) ? collection=="wiki" || collection=="guide" :
            field ? collection=="kibo" || collection=="item" || collection=="egg" || collection=="place" :
            book=="team" ? collection=="lead" || collection=="full" || collection=="partner" :
            book=="home" ? collection=="staff" || collection=="job" || collection=="priority" :
            book=="achieve" && collection=="journal" ? !entry && reference.empty() :
            (book=="tutorial" || book=="vehicle" || book=="enemy" || book=="build") ? false : collection=="wiki" || collection=="guide" || collection=="table" ||
            (collection=="hub" && (book=="gear" || book=="item"));
        if ((!collection.empty() && !validList) ||
            (!reference.empty() && (entry || (book!="sources" && collection!="wiki" && collection!="guide" && collection!="hub"))) ||
            reference.size()>160 || std::any_of(reference.begin(),reference.end(),
                [](unsigned char c){return c<32 || c==127 || c=='<' || c=='>'; })) throw InvalidRequest{};
        if (!reference.empty()) {
            try { (void)Json(reference).dump(); }
            catch (const Json::exception&) { throw InvalidRequest{}; }
        }
        const bool dex=params.count("via");
        if (dex && (req.get_param_value("via")!="dex" ||
            (book!="team" && book!="build" && book!="home"))) throw InvalidRequest{};
        params.erase("via");
        int pick{};
        bool allLifeSections=false;
        if (params.count("pick")) {
            auto value=req.get_param_value("pick");
            const bool across=value.starts_with('a');
            allLifeSections=book=="life" && value.starts_with('l') && req.has_param("q");
            if (across || allLifeSections) value.erase(0,1);
            if (!entry && reference.empty()) throw InvalidRequest{};
            pick=ParseNumber(value,1,across ? 4 : 240000)*(across ? -1 : 1);
            params.erase("pick");
        }
        int level=0,goal=0,progress=0;
        if (params.count("lv") || params.count("target") || params.count("earned")) {
            if (book!="study" || collection!="guide" || (reference!="character" && reference!="kibo") ||
                !params.count("lv") || !params.count("target")) throw InvalidRequest{};
            level=ParseNumber(req.get_param_value("lv"),1,240);
            goal=ParseNumber(req.get_param_value("target"),1,240);
            if (params.count("earned") && !req.get_param_value("earned").empty())
                progress=ParseNumber(req.get_param_value("earned"),0,10000000);
            params.erase("lv");params.erase("target");params.erase("earned");
        }
        int done=-1,pace=0;
        if (params.count("done") || params.count("pace")) {
            if (book!="achieve" || !entry || !params.count("done")) throw InvalidRequest{};
            done=ParseNumber(req.get_param_value("done"),0,999999999);
            if (params.count("pace") && !req.get_param_value("pace").empty())
                pace=ParseNumber(req.get_param_value("pace"),0,999999999);
            params.erase("done");params.erase("pace");
        }
        int achievementPoints=-1;
        if (params.count("points")) {
            if (book!="achieve") throw InvalidRequest{};
            achievementPoints=ParseNumber(req.get_param_value("points"),0,1000000);
            params.erase("points");
        }
        params.erase("list");
        params.erase("ref");
        params.erase("book");
        params.erase("entry");
        params.erase("edition");
        auto f = ParseFilter(params, true);
        if (params.count("source") || params.count("egg") || params.count("species") || params.count("affix")) {
            if (book!="egg" || !entry || f.source!=-5 || f.egg!=entry) throw InvalidRequest{};
        }
        if (f.demo && !preview) throw InvalidRequest{};
        // A direct link can specify only the source language. Honour it for
        // the controls too. English sources use the visitor's UI language.
        if (!req.has_param("lang") && !edition.empty() && edition!="en-US") f.language=edition;
        f.book = book;
        f.entry = entry;
        f.atlasPick=pick;
        f.allLifeSections=allLifeSections;
        f.achievementPoints=achievementPoints;
        f.badgeProgress=done;f.badgePace=pace;
        f.studyFrom=level;f.studyTo=goal;f.studyEarned=progress;
        f.dexGuides=dex;
        f.edition = edition.empty() && req.has_param("lang") ? f.language : edition;
        f.collection = collection;
        f.site=site;f.topic=topic;f.original=original;
        if (plan.staff && plan.staff->backup) {
            auto roster=web::station::Prepare(*plan.staff,plan.values[0]);
            if (roster.problem.empty()) {
                res.set_header("Cache-Control","private, no-store");
                res.set_header("Content-Disposition","attachment; filename=\"kibo-stations.txt\"");
                res.set_content(web::station::Backup(roster),"text/plain; charset=utf-8");
                return;
            }
        }
        if (plan.mode=="sell") {
            auto& v=plan.values;
            auto now=std::chrono::system_clock::to_time_t(std::chrono::system_clock::now());
            if ((v[15] && v[15]!=web::exchange::RealmCode(f.region)) ||
                (v[16] && v[16]!=web::exchange::SaleDay(f.region,now))) {
                // Do not carry the old prices into pagination, language switches or the form.
                auto clean=web::planner::Initial(web::planner::market);
                for (int i:{0,1,6,7,9,12,15,16,17}) clean[i]=v[i];
                v=clean;
                plan.prices.clear();
                plan.stock.clear();
            }
        }
        f.plan=std::move(plan);
        f.survey=std::move(survey);
        f.reference = reference;
        f.within = std::move(within);
        if (!params.count("period")) f.period = 7;
        f.artOrigin = origin;
        f.hasArt = hasArt;
#ifdef KIBO_WITH_GUIDES
        if (directory) f.directory = directory->ForPage(false, f.book == "codes");
#endif
        res.set_header("Content-Security-Policy", pagePolicy);
        res.set_header("Referrer-Policy", "no-referrer");
        const bool facet = AtlasFacet(req);
        if (facet) res.set_header("X-Robots-Tag", "noindex, nofollow");
        const bool reusable = !f.plan.privateStock && !facet && f.reference.empty() && !f.demo && !f.plan.calculated && f.plan.mode!="routine" &&
            f.plan.mode!="sell" && f.plan.mode!="observe" && f.plan.mode!="shops" && f.book!="trade";
        res.set_header("Cache-Control", reusable ? "public, max-age=60" : "private, no-store");
        web::Report(req, res, reusable, RenderAtlas(f), "text/html; charset=utf-8");
    };
#ifdef KIBO_WITH_GUIDES
    // Ship a cacheable dictionary, never the player's keystrokes. The
    // read-only snapshot owns every string_view. Rebuild only after an
    // atomic catalogue update, and keep no extra directory alive.
    server.Get("/v2/atlas-index", [&](const Request& req,Response& res) {
        if (req.target!="/v2/atlas-index") throw InvalidRequest{};
        const auto page=directory ? directory->ForPage() : nullptr;
        if (!page || !page->matches || page->matches->words.empty()) {
            res.set_header("Cache-Control","no-store");
            res.set_content("[]","application/json");
            return;
        }
        static std::mutex indexLock;
        static std::weak_ptr<const web::sources::Matches> version;
        static std::shared_ptr<const std::string> packed;
        std::shared_ptr<const std::string> output;
        {
            std::scoped_lock guard(indexLock);
            if (!packed || version.lock()!=page->matches) {
                Json result=Json::array();
                for (const auto& [entity,words]:page->matches->words) {
                    if (entity.second<=0 || words.empty()) continue;
                    Json row=Json::array({std::string(entity.first),entity.second});
                    for (const auto& word:words) {
                        if (word.language>4 || word.name.empty() || word.name.size()>192) continue;
                        row.push_back(word.language);
                        row.push_back(std::string(word.name));
                    }
                    if (row.size()>2) result.push_back(std::move(row));
                }
                packed=std::make_shared<const std::string>(result.dump());
                version=page->matches;
            }
            output=packed;
        }
        res.set_header("Cache-Control","public, max-age=600, must-revalidate");
        web::Report(req,res,true,*output,"application/json; charset=utf-8");
    });
#endif
    server.Get("/atlas",atlasPage);
    server.Post("/atlas/placement",atlasPage);
    server.Post("/atlas/trade",atlasPage);
    server.Post("/atlas/drawlog",atlasPage);
    server.Get("/v2/notices",noticePage);
    auto dashboard = [&](const Request& req, Response& res) {
        const bool page = req.path != "/v2/stats";
        const bool news = req.path == "/news";
        const bool topic = page && !news && req.path != "/";
        auto params = req.params;
        if (topic && !params.count("source")) {
            params.emplace("source", req.path == "/draws" ? "12" :
                req.path == "/memory" ? "13" : req.path == "/hatch" ? "-5" : "3");
        }
        // The journal has two editions. Keep the existing page parameter for
        // searches in species and egg catalogs, including their old root URLs.
        const auto issue=params.find("issue");
        const bool second=issue!=params.end();
        if (second) {
            if (req.path!="/" || issue->second!="2" || params.count("issue")!=1) throw InvalidRequest{};
            params.erase(issue);
        }
        auto f = ParseFilter(params, page);
        if (topic && req.path != TopicPath(f.source)) throw InvalidRequest{};
        // Links saved before the section split still select the full detail view.
        const bool simple = f.period && std::all_of(params.begin(), params.end(),
            [](const auto& pair) {
                const auto& key = pair.first;
                return key == "region" || key == "period" || key == "lang" || key == "theme" || key == "demo";
            });
        const bool home = req.path == "/" && simple;
        if ((news || second) && !simple) throw InvalidRequest{};
        if (second) f.page=2;
        if (page && !params.count("period") && !params.count("day") &&
            !params.count("from")) f.period = 7;
        if (f.demo && !preview) {
            if (page) res.set_redirect("/", 303);
            else res.status = 404;
            res.set_header("Cache-Control", "no-store");
            return;
        }
        f.hasDemo = mode == "show";
        if (f.demo && (f.day.empty() || f.day > through)) f.day = through;
        f.artOrigin = origin;
        f.hasArt = hasArt;
        auto& dataset = f.demo ? *preview : store;
        const bool cacheable = f.q.empty() && f.eggQuery.empty() && !(f.demo && loading);
        res.set_header("Cache-Control", cacheable ?
                       "public, max-age=" + std::to_string(dataset.CacheDuration(f.region).count()) :
                       "private, no-store");
        if (page) {
            res.set_header("Content-Security-Policy", pagePolicy);
            res.set_header("Referrer-Policy", "no-referrer");
        }
        if (home || news) {
#ifdef KIBO_WITH_GUIDES
            if (directory) f.directory = directory->ForPage(true);
#endif
            auto body = news ? RenderNews(f) : RenderFront(f, *dataset.Front(f));
            web::Report(req, res, cacheable, std::move(body), "text/html; charset=utf-8");
            return;
        }
        auto stats = dataset.Read(f);
        if (f.demo) stats.lastClosedDay = through;
        if (page) {
#ifdef KIBO_WITH_GUIDES
            if (directory) stats.filter.directory = directory->ForPage();
#endif
            web::Report(req, res, cacheable, RenderPage(stats), "text/html; charset=utf-8");
        } else {
            web::Report(req, res, cacheable, Describe(stats), "application/json; charset=utf-8");
        }
    };
    // No broadcast queue or free-form text. A preview is a stateless reply
    // to its caller only. It cannot write a report or set either live timer.
    server.Get("/v2/advisory/preview", [&](const Request& req, Response& res) {
        if (req.params.size()!=1 || !req.params.count("region")) throw InvalidRequest{};
        const auto f=ParseFilter(req.params,false);
        res.set_header("Cache-Control","no-store");
        res.set_content(Json::array({2,f.region,"preview"}).dump(),"application/json");
    });
    server.Get("/v2/advisory", [&](const Request& req, Response& res) {
        if (req.params.size()!=1 || !req.params.count("region")) throw InvalidRequest{};
        const auto f=ParseFilter(req.params,false);
        const auto alert=store.ReportWindow(f.region);
        res.set_header("Cache-Control","public, max-age=60");
        if (!alert.total) { res.status=204; return; }
        res.set_content(Json::array({2,f.region,alert.Wire()}).dump(),"application/json");
    });
    server.Get("/v2/pulse", [&](const Request& req, Response& res) {
        if (req.params.size()!=1 || !req.params.count("region")) throw InvalidRequest{};
        const auto f=ParseFilter(req.params,false);
        const auto until=store.AlertUntil(f.region);
        res.set_header("Cache-Control","public, max-age=60");
        if (!until) { res.status=204; return; }
        res.set_content(Json::array({1,f.region,until}).dump(),"application/json");
    });
    server.Get("/v2/brief", [&](const Request& req, Response& res) {
        if (req.params.size()!=1 || !req.params.count("region")) throw InvalidRequest{};
        auto f=ParseFilter(req.params,false);
        res.set_header("Cache-Control","public, max-age="+std::to_string(store.CacheDuration(f.region).count()));
#ifdef KIBO_WITH_GUIDES
        if (directory) f.directory=directory->ForPage();
#endif
        web::Report(req,res,true,store.Brief(f),"application/json; charset=utf-8");
    });
    server.Get("/v2/summary", [&](const Request& req, Response& res) {
        if (req.params.size() != 3 || !req.params.count("region") ||
            !req.params.count("period") || !req.params.count("source")) throw InvalidRequest{};
        const auto f = ParseFilter(req.params, false);
        if (!f.period || !(IsRewardSource(f.source) || IsHatchSource(f.source) || f.source == -2 || f.source == 3 ||
                           (f.source >= 8 && f.source <= 11))) throw InvalidRequest{};
        auto data = store.Summary(f);
        res.set_header("Cache-Control", "public, max-age=" + std::to_string(store.CacheDuration(f.region).count()));
        // Payload is a fixed set of integers below the compression threshold.
        res.set_content(std::move(data), "application/json; charset=utf-8");
    });
    for (auto path : {"/", "/wild", "/hatch", "/draws", "/memory", "/news"}) server.Get(path, dashboard);
    server.Get("/v2/stats", dashboard);
    server.Get("/v2/peers", [&](const Request& req,Response& res) {
        const auto f=peers::Selection(req.params);
        auto stats=store.Read(f);
#ifdef KIBO_WITH_GUIDES
        if (!f.species && directory) stats.filter.directory=directory->ForPage();
#endif
        res.set_header("Cache-Control","public, max-age="+std::to_string(store.CacheDuration(f.region).count()));
        web::Report(req,res,true,peers::Describe(stats),"application/json; charset=utf-8");
    });
    return server.listen(host, port) ? 0 : 1;
}

} // namespace
} // namespace kibo

int main(int argc, char** argv) {
    try {
        // Private, local pipe for the optional ranking service. Use the
        // exact existing parser and normalization, including historical
        // array representations. No HTTP route, DB access or payload logs.
        if (argc == 2 && std::string_view(argv[1]) == "--normalize-receipts") {
            try {
                std::string line;
                std::size_t bytes=0, count=0;
                while (std::getline(std::cin,line)) {
                    bytes+=line.size()+1;
                    if (bytes>2*1024*1024) return 2;
                    for (const auto& s:kibo::ParseSubmission(line)) {
                        if (++count>60) return 2;
                        std::cout<<kibo::Json::array({s.region,s.day,s.report,s.revision,s.rows}).dump()<<'\n';
                    }
                }
                return count && std::cin.eof() && std::cout ? 0 : 2;
            } catch (...) { return 2; }
        }
        if (argc == 2 && std::string_view(argv[1]) == "--compact" && !kibo::ReadOnlyMode()) {
            kibo::Store store(false);
            const auto count = store.Compact();
            std::cout << "Compacted " << count << " closed receipts.\n";
            return 0;
        }
        if (argc != 1) {
            std::cerr << "Usage: kibo-daily [--compact]. Compaction requires write access.\n";
            return 2;
        }
        return kibo::Run();
    } catch (const kibo::DatabaseError&) {
        std::cerr << "Database unavailable. Check DATABASE_URL, CA certificate and schema permissions.\n";
    } catch (...) {
        std::cerr << "Cannot start the daily service. Check environment variables and web/art access.\n";
    }
    return 1;
}
