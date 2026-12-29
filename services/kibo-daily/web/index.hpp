#pragma once

#include "publications.hpp"
#include "atlas_refresh.hpp"

#include <curl/curl.h>
#include <png.h>
#include <webp/encode.h>

#include <chrono>
#include <condition_variable>
#include <filesystem>
#include <fstream>
#include <iostream>
#include <mutex>
#include <thread>

namespace kibo::web::guide {

// Only fixed public lists and validated CDN paths are fetched. No user
// queries, player data, caller headers or arbitrary URLs reach this worker.
inline std::string Fetch(const char* url, long timeout = 6000,
                         std::size_t limit = 3 * 1024 * 1024) {
    using Client = std::unique_ptr<CURL, decltype(&curl_easy_cleanup)>;
    // This worker owns its connection pool. Reuse the same TLS connection
    // across same-origin thumbnails, without retaining a visitor's headers.
    thread_local Client client(curl_easy_init(), curl_easy_cleanup);
    if (!client) return {};
    curl_easy_reset(client.get());
    std::string body;
    curl_easy_setopt(client.get(), CURLOPT_URL, url);
    curl_easy_setopt(client.get(), CURLOPT_USERAGENT, "KiboDaily/1 (+https://github.com/CarolBcsi/Cabbird)");
    curl_easy_setopt(client.get(), CURLOPT_NOSIGNAL, 1L);
    curl_easy_setopt(client.get(), CURLOPT_CONNECTTIMEOUT_MS, std::min(timeout, 2500L));
    curl_easy_setopt(client.get(), CURLOPT_TIMEOUT_MS, timeout);
    curl_easy_setopt(client.get(), CURLOPT_ACCEPT_ENCODING, "");
    struct Sink { std::string& body; std::size_t limit; } sink{body,limit};
    curl_easy_setopt(client.get(), CURLOPT_WRITEDATA, &sink);
    curl_easy_setopt(client.get(), CURLOPT_WRITEFUNCTION,
        +[](char* data, size_t size, size_t count, void* dest) noexcept -> size_t {
            auto& target = *static_cast<Sink*>(dest);
            const auto bytes = size * count;
            if (bytes > target.limit - target.body.size()) return 0;
            try { target.body.append(data, bytes); } catch (...) { return 0; }
            return bytes;
        });
    long status{};
    if (curl_easy_perform(client.get()) != CURLE_OK ||
        curl_easy_getinfo(client.get(), CURLINFO_RESPONSE_CODE, &status) != CURLE_OK || status != 200)
        return {};
    return body;
}

// The JP feed calls its 2–4 MiB originals "smallImage". Decode at most
// one bounded still at a time in the catalog worker, then keep only WebP.
inline std::string NewsPreview(std::string_view bytes) {
    if (!bytes.starts_with("\x89PNG\r\n\x1a\n") || bytes.size()>6*1024*1024) return {};
    png_image image{};
    image.version=PNG_IMAGE_VERSION;
    struct Release {
        png_image& image;
        ~Release() { png_image_free(&image); }
    } release{image};
    if (!png_image_begin_read_from_memory(&image,bytes.data(),bytes.size()) ||
        !image.width || !image.height || image.width>3000 || image.height>2200 ||
        image.width*image.height>4500000) return {};
    image.format=PNG_FORMAT_RGBA;
    std::vector<std::uint8_t> pixels(PNG_IMAGE_SIZE(image));
    if (!png_image_finish_read(&image,nullptr,pixels.data(),0,nullptr)) return {};
    const auto scale=(std::max(image.width,image.height)+671u)/672u;
    const int width=static_cast<int>(image.width/scale);
    const int height=static_cast<int>(image.height/scale);
    if (!width || !height) return {};
    // Shrink each box into the start of the same buffer.
    for (int y=0; y<height; ++y) for (int x=0; x<width; ++x) {
        unsigned sums[4]{};
        for (unsigned dy=0; dy<scale; ++dy) {
            auto at=((y*scale+dy)*image.width+x*scale)*4;
            for (unsigned dx=0; dx<scale; ++dx)
                for (auto& channel:sums) channel+=pixels[at++];
        }
        auto dst=(y*width+x)*4;
        for (auto sum:sums) pixels[dst++]=static_cast<std::uint8_t>(sum/(scale*scale));
    }
    std::uint8_t* webp{};
    const auto length=WebPEncodeRGBA(pixels.data(),width,height,width*4,70.f,&webp);
    std::unique_ptr<std::uint8_t,decltype(&WebPFree)> owner(webp,&WebPFree);
    if (!length || length>96*1024) return {};
    return {reinterpret_cast<const char*>(webp),length};
}

inline void RefreshCovers(Directory& next, const Directory& old, std::stop_token stop) {
    int slots=3;
    for (auto& story : next.jpNews) {
        if (stop.stop_requested() || !slots) return;
        if (!story.cover.ends_with(".png") || !PublicCover(true,story.cover)) continue;
        --slots;
        for (const auto& prior : old.jpNews) {
            if (prior.cover==story.cover) story.preview=prior.preview;
        }
        if (story.preview) continue;
        auto webp=NewsPreview(Fetch(story.cover.c_str(),9000,6*1024*1024));
        if (!webp.empty()) story.preview=std::make_shared<const std::string>(std::move(webp));
    }
}

// One on-demand worker. Catalogs refresh daily, headlines at most hourly.
// Uploads and the in-game summary do not request either resource.
// A failed or partial response cannot erase the last successful entries.
class Index {
    using Clock = std::chrono::system_clock;
    using Hours = std::chrono::hours;
    const std::filesystem::path path_;
    std::mutex mutex_;
    std::condition_variable_any event_;
    std::shared_ptr<const Directory> current_ = std::make_shared<Directory>();
    Clock::time_point next_{}, newsNext_{}, checked_{}, newsChecked_{};
    Clock::time_point codesNext_{};
    Clock::time_point fieldNext_{};
    bool requested_{}, newsRequested_{}, codesRequested_{}, fieldRequested_{}, detailsRequested_{};
    std::jthread worker_;

    void Read() {
        if (path_.empty()) return;
        std::error_code ec;
        if (std::filesystem::file_size(path_, ec) > 12 * 1024 * 1024 || ec) return;
        std::ifstream input(path_);
        const auto cache = Value::parse(input, nullptr, false);
        try {
            const auto& list = cache.at("names");
            if (!list.is_array() || list.size() > 8192) return;
            auto d = std::make_shared<Directory>();
            for (const auto& row : list) {
                int id = Id(row.at(0));
                auto zh = row.at(1).get<std::string>();
                auto ja = row.at(2).get<std::string>();
                if (!id || (!zh.empty() && !Label(zh)) || (!ja.empty() && !Label(ja))) return;
                auto thumb = row.at(4).get<std::string>();
                if (!thumb.empty() && !ValidThumb(thumb)) return;
                d->rows.emplace(id, Entry{std::move(zh), std::move(ja), row.at(3).get<bool>(),
                                           std::move(thumb), row.at(5).get<bool>()});
            }
            d->japaneseIndex = cache.at("hasJP").get<bool>();
            if (cache.contains("pools")) {
                const auto& pools=cache.at("pools");
                if (!pools.is_array() || pools.size()>2048) return;
                for (const auto& p:pools) {
                    const auto region=p.at(0).get<std::string>();
                    const int id=Id(p.at(1)), type=Id(p.at(2));
                    auto name=p.at(3).get<std::string>();
                    if ((region!="jp" && region!="cn") || !type || type>32765 || !id || !Label(name)) return;
                    auto& labels=region=="jp" ? d->jpPools : d->cnPools;
                    labels.emplace(id,PoolLabel{type,std::move(name)});
                }
            }
            if (cache.contains("subjects")) {
                const auto& rows=cache.at("subjects");
                if (!rows.is_array() || rows.size()>16384) return;
                for (const auto& row : rows) {
                    const int type=row.at(0).get<int>(), id=Id(row.at(1));
                    const auto zh=row.at(2).get<std::string>(), ja=row.at(3).get<std::string>();
                    if (type<0 || type>static_cast<int>(Subject::Anima) || !id ||
                        (!zh.empty() && !Label(zh)) || (!ja.empty() && !Label(ja))) continue;
                    d->names[{static_cast<Subject>(type),id}]={zh,ja};
                }
            }
            if (cache.contains("animaIcons")) {
                for (const auto& row : cache.at("animaIcons")) {
                    int id=Id(row.at(0));
                    auto key=row.at(1).get<std::string>();
                    if (d->names.contains({Subject::Anima,id}) && AnimaKey(key))
                        d->animaIcons.emplace(id,std::move(key));
                }
            }
            if (cache.contains("news")) {
                const auto& listNews=cache.at("news");
                if (!listNews.is_array() || listNews.size()>60) return;
                for (const auto& row : listNews) {
                    const bool jp=row.at(0).get<bool>();
                    const int kind=row.at(1).get<int>();
                    NewsItem item{NewsKind::News,row.at(2).get<std::string>(),row.at(3).get<std::string>(),
                        row.at(4).get<std::string>(),row.at(5).get<std::int64_t>(),row.at(6).get<std::int64_t>()};
                    if (!Digits(item.id) || item.title.empty() || item.title.size()>300 ||
                        kind<0 || kind>static_cast<int>(NewsKind::Report) ||
                        item.published<0 || item.published>NewsTime()) continue;
                    item.kind=static_cast<NewsKind>(kind);
                    item.video=row.size()>7 && row.at(7)==true;
                    if (!PublicCover(jp,item.cover)) item.cover.clear();
                    (jp ? d->jpNews : d->cnNews).push_back(std::move(item));
                }
                newsChecked_=Clock::from_time_t(cache.value("newsChecked",std::time_t{}));
                // Previews are memory-only. Refill them after a process restart.
                if (newsChecked_<=Clock::now() && d->jpNews.empty()) newsNext_=newsChecked_+Hours{1};
            }
            if (cache.contains("films") && cache.at("films").is_array()) {
                for (const auto& row : cache.at("films")) {
                    const auto i=row.at(0).get<std::size_t>();
                    if (i>=channels.size() || d->films[i].size()>=6) continue;
                    Film film{row.at(1).get<std::string>(),row.at(2).get<std::string>(),row.at(3).get<std::string>()};
                    if (ValidFilm(film)) d->films[i].push_back(std::move(film));
                }
            }

            checked_ = Clock::from_time_t(cache.at("checked").get<std::time_t>());
            if (cache.contains("codes") && codes::Restore(d->codes,cache.at("codes")))
                codesNext_=Clock::from_time_t(d->codes.attempted)+Hours{6};
            const bool complete=RestoreCatalog(*d,cache);
            current_ = std::move(d);
            if (complete && checked_<=Clock::now() && cache.contains("subjects") && cache.contains("animaIcons"))
                next_=checked_+Hours{24};
            if (next_>Clock::now())
                detailsRequested_=MissingDetails(*current_,false) || MissingDetails(*current_,true);
        } catch (const Value::exception&) {}
    }

    void Save(const Directory& d) const {
        if (path_.empty()) return;
        Value data{{"checked", Clock::to_time_t(checked_)}, {"hasJP", d.japaneseIndex},
                   {"newsChecked",Clock::to_time_t(newsChecked_)}};
        auto& subjects=data["subjects"]=Value::array();
        for (const auto& [key,n] : d.names)
            subjects.push_back(Value::array({static_cast<int>(key.first),key.second,n.zh,n.ja}));
        auto& icons=data["animaIcons"]=Value::array();
        for (const auto& [id,key] : d.animaIcons) icons.push_back(Value::array({id,key}));
        auto& news=data["news"]=Value::array();
        for (bool jp : {true,false}) {
            for (const auto& item : jp ? d.jpNews : d.cnNews) {
                news.push_back(Value::array({jp,static_cast<int>(item.kind),item.id,item.title,
                    item.cover,item.published,item.expires,item.video}));
            }
        }
        auto& films=data["films"]=Value::array();
        for (std::size_t i=0;i<channels.size();++i)
            for (const auto& film : d.films[i])
                films.push_back(Value::array({i,film.id,film.title,film.day}));

        auto& rows = data["names"] = Value::array();
        for (auto& [id, row] : d.rows)
            rows.push_back(Value::array({id, row.zh, row.ja, row.portrait, row.thumb, row.wiki}));
        auto& pools=data["pools"]=Value::array();
        for (const auto& [id,p]:d.jpPools) pools.push_back(Value::array({"jp",id,p.type,p.name}));
        for (const auto& [id,p]:d.cnPools) pools.push_back(Value::array({"cn",id,p.type,p.name}));
        SaveCatalog(data,d);
        data["codes"]=codes::Save(d.codes);
        auto tmp = path_;
        tmp += ".new";
        std::ofstream output(tmp, std::ios::trunc);
        output << data;
        output.close();
        std::error_code ec;
        if (output) std::filesystem::rename(tmp, path_, ec);
    }

    void Update(std::stop_token stop) {
        std::unique_lock lock(mutex_);
        while (event_.wait(lock, stop, [&] { return requested_ || newsRequested_ || codesRequested_ || fieldRequested_ || detailsRequested_; })) {
            const bool news=newsRequested_;
            const bool gifts=codesRequested_;
            codesRequested_=false;
            if (news) newsRequested_=false;
            const bool full=!news && !gifts && requested_;
            if (full) requested_=false;
            const bool details=detailsRequested_ && !full;
            detailsRequested_=false;
            if (!news && !gifts) fieldRequested_=false;
            auto previous = current_;
            lock.unlock();
            try {
                auto next = std::make_shared<Directory>(*previous);
                if (details) for (const bool jp:{true,false})
                    if (MissingDetails(*next,jp)) RefreshTables(*next,jp,Fetch,stop);
                if (gifts) codes::Refresh(next->codes,Fetch,stop);
                if (news) {
                    const bool jp=UpdateNewsJP(*next,Fetch(jpNewsList));
                    if (stop.stop_requested()) return;
                    const bool cn=UpdateNewsCN(*next,Fetch(cnNewsList));
                    if (!jp || !cn)
                        std::cerr<<"News: retaining the previous list for unavailable channels.\\n";
                    newsChecked_=Clock::now();
                    for (std::size_t i=0;i<channels.size();++i) {
                        if (stop.stop_requested()) return;
                        const auto url="https://www.youtube.com/feeds/videos.xml?channel_id="+std::string(channels[i]);
                        if (!UpdateFilms(*next,i,Fetch(url.c_str(),4000,256*1024)))
                            std::cerr << "Film feed unavailable for channel " << i << ".\n";
                    }
                    RefreshCovers(*next,*previous,stop);
                } else if (full) {
                    // Leave space between requests to the same editorial
                    // site. The stop-aware wait holds no request or index lock.
                    std::condition_variable_any wake;
                    std::mutex pacing;
                    constexpr std::array hosts{"https://promiliadex.com/","https://promilia.ennead.cc/",
                                               "https://azuprohub.com/","https://azurpromiliawiki.net/"};
                    std::array<Clock::time_point,hosts.size()> after{};
                    auto catalogFetch=[&](const char* url,long timeout,std::size_t limit) {
                        for (std::size_t i=0;i<hosts.size();++i) {
                            if (!std::string_view(url).starts_with(hosts[i])) continue;
                            if (Clock::now()<after[i]) {
                                std::unique_lock delay(pacing);
                                wake.wait_until(delay,stop,after[i],[]{return false;});
                            }
                            after[i]=Clock::now()+std::chrono::milliseconds{1000};
                            break;
                        }
                        return stop.stop_requested() ? std::string{} : Fetch(url,timeout,limit);
                    };
                    // Publish immutable snapshots after complete editorial groups.
                    // A slow downstream station list must not block an already
                    // verified field guide. Persist the cache once at the end.
                    auto checkpoint=[&] {
                        auto view=std::make_shared<const Directory>(*next);
                        std::lock_guard guard(mutex_);
                        current_=std::move(view);
                    };
                    RefreshCatalog(*next,catalogFetch,stop,checkpoint);
                    checked_=Clock::now();
                } else if (!gifts && !details) {
                    RefreshField(*next,Fetch,stop);
                }
                if (stop.stop_requested()) return;
                Save(*next);
                std::lock_guard guard(mutex_);
                if (!gifts && !news) fieldNext_=Clock::now()+std::chrono::minutes{10};
                current_ = std::move(next);
            } catch (const std::exception&) {
                std::cerr << "Public directory refresh unavailable.\\n";
            }
            lock.lock();
        }
    }

public:
    explicit Index(std::string path) : path_(std::move(path)) {
        Read();
        // Warm the journal in the existing, non-blocking worker on launch.
        // After that, only page visits can schedule a refresh.
        if (Clock::now()>=newsNext_) {
            newsNext_=Clock::now()+Hours{1};
            newsRequested_=true;
        }
        if (Clock::now()>=next_) {
            next_=Clock::now()+Hours{24};
            requested_=true;
        }
        if (Clock::now()>=codesNext_) {
            codesNext_=Clock::now()+Hours{6};
            codesRequested_=true;
        }
        fieldNext_=Clock::now()+std::chrono::minutes{10};
        worker_ = std::jthread([this](std::stop_token stop) { Update(stop); });
    }

    std::shared_ptr<const Directory> ForPage(bool news = false, bool gifts = false) {
        std::lock_guard lock(mutex_);
        const auto now = Clock::now();
        if (news && now>=newsNext_) {
            newsNext_=now+Hours{1};
            newsRequested_=true;
            event_.notify_one();
        }
        if (gifts && now>=codesNext_) {
            codesNext_=now+Hours{6};
            codesRequested_=true;
            event_.notify_one();
        }
        if (now >= next_) {
            next_ = now + Hours{24};
            requested_ = true;
            event_.notify_one();
        }
        // A cold start with no usable location snapshot can recover on a
        // subsequent visit without re-fetching all the other directories.
        if (!current_->world && !requested_ && now>=fieldNext_) {
            fieldNext_=now+std::chrono::minutes{10};
            fieldRequested_=true;
            event_.notify_one();
        }
        return current_;
    }
};

} // namespace kibo::web::guide
