#pragma once

#include "publications.hpp"
#include "atlas_refresh.hpp"
#include "atlas_gallery.hpp"
#include "atlas_sources_sync.hpp"
#include "atlas_fieldnotes_sync.hpp"
#include "atlas_shelf_sync.hpp"
#include "atlas_market.hpp"
#include "atlas_shopping_sync.hpp"
#include "atlas_sources_match.hpp"
#include "atlas_panel_read.hpp"
#include "atlas_korea.hpp"
#include "atlas_encounter_sync.hpp"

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
inline sources::Response Request(const char* url,long timeout,std::size_t limit,
                                 bool conditional=false,const std::string& etag={},const std::string& modified={}) {
    using Client = std::unique_ptr<CURL, decltype(&curl_easy_cleanup)>;
    // This worker owns its connection pool. Reuse the same TLS connection
    // across same-origin thumbnails, without retaining a visitor's headers.
    thread_local Client client(curl_easy_init(), curl_easy_cleanup);
    if (!client) return {};
    curl_easy_reset(client.get());
    sources::Response result;
    struct Headers {
        curl_slist* items{};
        void Add(const std::string& value) {
            if (auto* updated=curl_slist_append(items,value.c_str())) items=updated;
        }
        ~Headers() { curl_slist_free_all(items); }
    } headers;
    if (conditional) {
        if (!etag.empty() && sources::Header(etag)) headers.Add("If-None-Match: "+etag);
        if (!modified.empty() && sources::Header(modified)) headers.Add("If-Modified-Since: "+modified);
        curl_easy_setopt(client.get(),CURLOPT_HTTPHEADER,headers.items);
        curl_easy_setopt(client.get(),CURLOPT_HEADERDATA,&result);
        curl_easy_setopt(client.get(),CURLOPT_HEADERFUNCTION,
            +[](char* data,size_t size,size_t count,void* output) noexcept -> size_t {
                const auto n=size*count;
                std::string_view line(data,n);
                auto colon=line.find(':');
                if (colon==4 || colon==13) {
                    try {
                        std::string key(line.substr(0,colon));
                        for (char& c:key) if (c>='A' && c<='Z') c=char(c-'A'+'a');
                        const auto value=sources::Trim(line.substr(colon+1));
                        auto& response=*static_cast<sources::Response*>(output);
                        if (sources::Header(value)) {
                            if (key=="etag") response.etag=value;
                            if (key=="last-modified") response.modified=value;
                        }
                    } catch (...) { return 0; }
                }
                return n;
            });
    }
    auto& body=result.body;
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
    if (curl_easy_perform(client.get())!=CURLE_OK ||
        curl_easy_getinfo(client.get(),CURLINFO_RESPONSE_CODE,&result.code)!=CURLE_OK) return {};
    return result;
}
inline std::string Fetch(const char* url,long timeout=6000,std::size_t limit=3*1024*1024) {
    auto response=Request(url,timeout,limit);
    if (response.code!=200) return {};
    return std::move(response.body);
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

// A single timed worker checks public sources, independently of visitor
// activity. Uploads and the in-game summary do not trigger a refresh.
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
    sources::shelf::Registry shelves_;
    sources::facts::Poll notes_;
    exchange::quotes::Feed prices_;
    shopping::sync::Fetcher stock_;
    std::map<std::string_view,std::chrono::steady_clock::time_point> sourceAfter_;
    explore::kr::Bundle korea_;
    Clock::time_point koreaAfter_{},panelAfter_{};
    encounter::feed::Refresh encounters_;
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
                    item.video=!jp && row.size()>7 && row.at(7)==true;
                    if (row.size()>=12) {
                        if (jp && row[8].is_string() && bulletin::MediaId(row[8].get_ref<const std::string&>()))
                            item.stream=row[8].get<std::string>();
                        auto restore=[&](int index,auto& fields){
                            if (row[index].is_array() && row[index].size()<=12)
                                for (auto& text:row[index]) if (text.is_string())
                                    bulletin::Add(fields,text.template get_ref<const std::string&>());
                        };
                        restore(9,item.schedule);restore(10,item.quantities);restore(11,item.terms);
                    }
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
                codesNext_=Clock::from_time_t(d->codes.attempted)+std::chrono::seconds{codes::detail::Interval};
            const bool complete=RestoreCatalog(*d,cache);
            current_ = std::move(d);
            if (complete && checked_<=Clock::now() && cache.contains("subjects") && cache.contains("animaIcons"))
                next_=checked_+Hours{24};
            if (next_>Clock::now())
                detailsRequested_=MissingDetails(*current_,false) || MissingDetails(*current_,true) ||
                    !current_->fieldbooks[0] || !current_->fieldbooks[1] || journey::NeedsMarket(current_->journey);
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
                    item.cover,item.published,item.expires,item.video,item.stream,item.schedule,item.quantities,item.terms}));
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

    void Schedule(Clock::time_point now,bool news,bool gifts) {
        if (news && now>=newsNext_) {
            newsNext_=now+Hours{1};
            newsRequested_=true;
        }
        if (gifts && now>=codesNext_) {
            codesNext_=now+std::chrono::seconds{codes::detail::Interval};
            codesRequested_=true;
        }
        if (now>=next_) {
            next_=now+Hours{24};
            requested_=true;
        }
    }

    // Refresh the three interdependent documents as one publication. A course
    // refers to a particular map's rows. Never publish a partially updated set.
    void RefreshKorea(Directory& next,std::stop_token stop) {
        namespace kr=explore::kr;
        using Slow=std::chrono::steady_clock;
        auto now=Clock::now();
        if (now<koreaAfter_) return;
        for (std::size_t i=0;i<next.sources.parts.size();++i)
            if (sources::feeds[i].site=="badagyeol" && next.sources.parts[i].retryAfter>Clock::to_time_t(now)) {
                koreaAfter_=Clock::from_time_t(next.sources.parts[i].retryAfter);
                return;
            }
        koreaAfter_=now+std::chrono::minutes{30};
        auto& allowed=sourceAfter_["badagyeol"];
        auto trial=korea_;
        bool changed=false;
        for (std::size_t i=0;i<kr::addresses.size();++i) {
            if (Slow::now()<allowed) {
                std::mutex lock;
                std::condition_variable_any timer;
                std::unique_lock guard(lock);
                timer.wait_until(guard,stop,allowed,[]{return false;});
            }
            if (stop.stop_requested()) return;
            allowed=Slow::now()+std::chrono::milliseconds{1800};
            auto reply=Request(kr::addresses[i],9000,2*1024*1024,true,trial.tags[i],trial.dates[i]);
            if (reply.code==304 && !trial.values[i].is_null() &&
                (!trial.tags[i].empty() || !trial.dates[i].empty())) continue;
            if (reply.code!=200 || !kr::Decode(trial,i,reply.body)) {
                if (reply.code==403 || reply.code==429) {
                    koreaAfter_=Clock::now()+Hours{24};
                    for (std::size_t j=0;j<next.sources.parts.size();++j)
                        if (sources::feeds[j].site=="badagyeol") {
                            auto& status=next.sources.parts[j];
                            status.attempted=Clock::to_time_t(Clock::now());
                            status.failures=std::max(1,status.failures);
                            status.retryAfter=Clock::to_time_t(koreaAfter_);
                            sources::Write(path_,sources::feeds[j],status);
                        }
                }
                std::cerr<<"Field map ko document "<<i<<" unavailable ("<<reply.code<<").\n";
                return;
            }
            trial.tags[i]=std::move(reply.etag);
            trial.dates[i]=std::move(reply.modified);
            changed=true;
        }
        trial.checked=Clock::to_time_t(Clock::now());
        if (changed || !next.maps.korea) {
            auto snapshot=kr::Build(trial);
            if (!snapshot || (next.maps.korea && (snapshot->sheet.pins.size()*5<next.maps.korea->sheet.pins.size()*4 ||
                snapshot->paths.size()*5<next.maps.korea->paths.size()*4))) {
                std::cerr<<"Field map ko incomplete, keeping previous publication.\n";
                return;
            }
            next.maps.korea=std::move(snapshot);
            std::cerr<<"Field map ko: "<<next.maps.korea->sheet.pins.size()<<" markers, "
                     <<next.maps.korea->paths.size()<<" routes.\n";
        }
        korea_=std::move(trial);
        if (!kr::Store(path_,korea_)) std::cerr<<"Field map ko cache unavailable.\n";
        koreaAfter_=Clock::now()+Hours{4};
    }

    // Keep one connection pool, one stop token and at most one transfer in
    // flight. UI and API threads only see completed immutable snapshots.
    Clock::time_point ReadSources(Directory& next,std::stop_token stop) {
        using Slow=std::chrono::steady_clock;
        std::condition_variable_any wake;
        std::mutex pace;
        unsigned attempts=0,updated=0,failed=0,published=0;
        RefreshKorea(next,stop);
        const auto slice=Slow::now()+std::chrono::seconds{25};
        for (std::size_t i=0;i<std::size(sources::feeds);++i) {
            if (stop.stop_requested()) return {};
            if (attempts && Slow::now()>=slice) break;
            const auto& feed=sources::feeds[i];
            auto& state=next.sources.parts[i];
            if (sources::Due(feed,state)>Clock::to_time_t(Clock::now())) continue;
            auto& allowed=sourceAfter_[feed.site];
            // An access limit applies to the entire publisher, including
            // other languages. Do not block unrelated sources in this loop.
            std::int64_t pause=feed.site=="hideout"?encounters_.blocked:sources::facts::Blocked(next.sources,feed.site);
            if (feed.site=="archive") {
                pause=std::max({pause,next.panels.pause,prices_.blocked,stock_.blocked});
                if (next.gallery && next.gallery->resume>Clock::to_time_t(Clock::now())+600)
                    pause=std::max<std::int64_t>(pause,next.gallery->resume);
            }
            for (std::size_t j=0;j<next.sources.parts.size();++j)
                if (sources::feeds[j].site==feed.site) pause=std::max(pause,next.sources.parts[j].retryAfter);
            if (pause>Clock::to_time_t(Clock::now())) {
                if (state.retryAfter!=pause) {
                    state.attempted=Clock::to_time_t(Clock::now());
                    state.retryAfter=pause;
                    state.failures=std::max(1,state.failures);
                    sources::Write(path_,feed,state);
                }
                continue;
            }
            auto waitForTurn=[&] {
                if (Slow::now()<allowed) {
                    std::unique_lock delay(pace);
                    wake.wait_until(delay,stop,allowed,[]{return false;});
                }
                return !stop.stop_requested();
            };
            sources::Response reply;
            if (feed.kind==sources::Kind::Shelf) {
                reply=shelves_.Fetch(feed,state,Clock::to_time_t(Clock::now()),[&](const auto& url,std::size_t limit){
                    if (!waitForTurn()) return sources::Response{};
                    auto data=Request(url.c_str(),8000,limit);
                    allowed=Slow::now()+std::chrono::milliseconds{2200};
                    return data;
                });
            } else {
                if (!waitForTurn()) return {};
                allowed=Slow::now()+std::chrono::milliseconds{feed.site=="wikiru"?5200:1800};
                const bool catalog=feed.kind==sources::Kind::Lexicon;
                reply=Request(sources::Address(feed).c_str(),catalog?20000:8000,
                    (catalog?14u:4u)*1024*1024,true,state.edition?state.etag:std::string{},
                    state.edition?state.modified:std::string{});
            }
            if (stop.stop_requested()) return {};
            if (sources::VitalTool(feed) && reply.code==200 && reply.body.find("<title>Just a moment")==std::string::npos) {
                auto target=sources::notes::assessment::Asset(reply.body);
                if (target.empty()) reply.code=422;
                else {
                    std::unique_lock delay(pace);
                    wake.wait_until(delay,stop,allowed,[]{return false;});
                    if (stop.stop_requested()) return {};
                    auto asset=Request(target.c_str(),8000,1024*1024);
                    if (stop.stop_requested()) return {};
                    allowed=Slow::now()+std::chrono::milliseconds{1800};
                    if (asset.code==200) reply.body=sources::notes::assessment::Extract(reply.body,asset.body);
                    else reply.code=asset.code==304?422:asset.code;
                }
            }
            auto* prior=state.edition.get();
            if (!sources::Apply(feed,state,reply,Clock::to_time_t(Clock::now()))) {
                ++failed;
                std::cerr<<"Reading index: retaining "<<feed.site<<"/"<<feed.path<<" ("<<reply.code<<").\n";
            } else if (prior!=state.edition.get()) ++updated;
            if (!sources::Write(path_,feed,state)) std::cerr<<"Reading index: cache unavailable for "<<feed.site<<".\n";
            if ((++attempts%8)==0 && updated!=published) {
                sources::Connect(next);
                published=updated;
                auto view=std::make_shared<const Directory>(next);
                std::lock_guard guard(mutex_);
                current_=std::move(view);
            }
        }
        if (attempts) std::cerr<<"Reading index: "<<attempts<<" checked, "<<updated<<" changed, "<<failed<<" unavailable.\n";
        if (!stop.stop_requested() && Slow::now()<slice) {
            auto more=notes_.Refresh(next.sources,path_,Clock::to_time_t(Clock::now()),stop,
                [&](auto key,const auto& url,const auto& tag,const auto& modified) {
                    auto& allowed=sourceAfter_[key];
                    if (Slow::now()<allowed && allowed<slice) {
                        std::unique_lock guard(pace);
                        wake.wait_until(guard,stop,allowed,[]{return false;});
                    }
                    if (stop.stop_requested() || Slow::now()>=slice || Slow::now()<allowed) {
                        sources::Response skipped;
                        skipped.code=-1;
                        return skipped;
                    }
                    auto response=Request(url.c_str(),7500,4*1024*1024,true,tag,modified);
                    allowed=Slow::now()+std::chrono::milliseconds{2500};
                    return response;
                });
            if (more) ++updated;
        }
        if (updated!=published) sources::Connect(next);
        // A cold batch finishes its requests seconds apart. Coalesce those
        // expirations instead of copying the whole directory for each feed.
        const auto follow=attempts && Slow::now()>=slice ? 3 : 90;
        return std::max(Clock::now()+std::chrono::seconds{follow},std::min({koreaAfter_,
            Clock::from_time_t(sources::Next(next.sources)),Clock::from_time_t(notes_.due)}));
    }

    // Trading-day data expires even during a lengthy catalogue refresh.
    // Share archive backoff with every other job. Never pause page rendering.
    std::int64_t ArchiveResume(const Directory& cur) const {
        auto resume=std::max({prices_.blocked,stock_.blocked,cur.panels.pause,cur.gallery?cur.gallery->resume:std::int64_t(0)});
        for (std::size_t j=0;j<cur.sources.parts.size();++j)
            if (sources::feeds[j].site=="archive") resume=std::max(resume,cur.sources.parts[j].retryAfter);
        return resume;
    }
    void RefreshQuotes(const Directory& prior,std::stop_token stop) {
        const auto now=Clock::to_time_t(Clock::now());
        const auto resume=ArchiveResume(prior);
        if (resume>now) {
            prices_.due=resume;
            std::cerr<<"Daily quotes deferred until publisher retry window.\n";
            return;
        }
        auto& allowed=sourceAfter_["archive"];
        if (allowed>std::chrono::steady_clock::now()) {prices_.due=now+5;return;}
        auto response=Request(exchange::quotes::endpoint,9000,exchange::quotes::limit);
        if (stop.stop_requested()) return;
        allowed=std::chrono::steady_clock::now()+std::chrono::seconds{4};
        auto current=prior.market;
        if (!prices_.Accept(current,response.code,response.body,Clock::to_time_t(Clock::now()))) {
            if (prices_.failures) std::cerr<<"Daily quotes unavailable: HTTP "<<response.code<<" ("<<response.body.size()<<" bytes).\n";
            return;
        }
        if (!exchange::quotes::Write(path_,*current)) std::cerr<<"Price cache unavailable.\n";
        std::cerr<<"Daily quotes "<<current->date<<" published: "<<current->today.size()<<" items.\n";
        auto copy=std::make_shared<Directory>(prior);
        copy->market=std::move(current);
        std::lock_guard guard(mutex_);
        current_=std::move(copy);
    }
    // Give news, account-independent game data and new source indexes
    // priority. Resolve at most one public illustration per tick, without
    // holding the directory lock or using any visitor-provided parameter.
    Clock::time_point Illustration(Directory& next,std::stop_token stop) {
        const auto now=Clock::to_time_t(Clock::now());
        const auto& cn=next.handbooks[0];
        if (auto resume=ArchiveResume(next);resume>now) return Clock::from_time_t(resume);
        if (stock_.due<=now) {
            auto& allowed=sourceAfter_["archive"];
            if (allowed>std::chrono::steady_clock::now()) return Clock::now()+std::chrono::seconds{5};
            auto candidate=stock_.Poll(next.shops,now,[&](const std::string& address,std::size_t limit) {
                if (std::chrono::steady_clock::now()<allowed) {
                    std::condition_variable_any pause;
                    std::mutex pace;
                    std::unique_lock delay(pace);
                    pause.wait_until(delay,stop,allowed,[]{return false;});
                }
                if (stop.stop_requested()) return sources::Response{};
                auto response=Request(address.c_str(),8000,limit);
                allowed=std::chrono::steady_clock::now()+std::chrono::milliseconds{2400};
                return response;
            });
            if (candidate) {
                next.shops=std::move(candidate);
                if (!shopping::sync::Save(path_,stock_.model,stock_.asset,now))
                    std::cerr<<"Shop schedule cache unavailable.\n";
            }
            return Clock::now()+std::chrono::seconds{5};
        }
        // The same publisher serves the gallery and the stat panels. Share
        // pacing and rate-limit backoff. No visitor URL can add a fetch job.
        if (next.matches && Clock::now()>=panelAfter_) {
            auto& allowed=sourceAfter_["archive"];
            if (allowed>std::chrono::steady_clock::now()) return Clock::now()+std::chrono::seconds{8};
            auto target=vitals::feed::Next(*next.matches,next.panels,now);
            if (target.id) {
                auto& prev=next.panels.rows[target.id];
                auto address=vitals::feed::Address(target.id);
                auto response=Request(address.c_str(),7000,640*1024,true,prev.etag,prev.modified);
                if (stop.stop_requested()) return {};
                allowed=std::chrono::steady_clock::now()+std::chrono::seconds{4};
                vitals::feed::Accept(next.panels,target.id,response,Clock::to_time_t(Clock::now()));
                if (!vitals::feed::Write(path_,next.panels,target.id)) std::cerr<<"Base stats cache unavailable.\n";
                panelAfter_=Clock::now()+std::chrono::seconds{20};
                return Clock::now()+std::chrono::seconds{9};
            }
            panelAfter_=Clock::now()+std::chrono::minutes{5};
        }
        if (!cn) return Clock::now()+std::chrono::minutes{3};
        const handbook::Gallery empty;
        auto pick=handbook::Oldest(next.gallery?*next.gallery:empty,*cn);
        if (!pick.id || pick.due>now) return std::max(Clock::now()+std::chrono::seconds{15},panelAfter_);
        auto& allowed=sourceAfter_["archive"];
        if (allowed>std::chrono::steady_clock::now()) return Clock::now()+std::chrono::seconds{8};
        auto address=handbook::SourcePath(pick.book,pick.id);
        auto response=Request(address.c_str(),5000,384*1024);
        if (stop.stop_requested()) return {};
        allowed=std::chrono::steady_clock::now()+std::chrono::seconds{4};
        auto updated=std::make_shared<handbook::Gallery>(next.gallery?*next.gallery:empty);
        handbook::Record(*updated,pick,response.code,response.body,now);
        if (!handbook::SaveGallery(path_,*updated)) std::cerr<<"Illustration cache unavailable.\n";
        next.gallery=std::move(updated);
        return Clock::now()+std::chrono::seconds{9};
    }

    Clock::time_point ReadEncounters(const Directory& before,std::stop_token stop) {
        using Slow=std::chrono::steady_clock;
        for (std::size_t i=0;i<before.sources.parts.size();++i)
            if (sources::feeds[i].site=="hideout" && before.sources.parts[i].retryAfter>Clock::to_time_t(Clock::now()))
                return Clock::from_time_t(before.sources.parts[i].retryAfter);
        auto& allowed=sourceAfter_["hideout"];
        if (Slow::now()<allowed) return Clock::now()+std::chrono::seconds{2};
        encounters_.Step(Clock::to_time_t(Clock::now()),[&](const auto& url,std::size_t cap,const auto& tag,const auto& date) {
            if (stop.stop_requested()) return sources::Response{};
            return Request(url.c_str(),10000,cap,true,tag,date);
        });
        allowed=Slow::now()+std::chrono::milliseconds{1800};
        if (encounters_.unsaved) {
            if (!encounter::feed::Write(path_,encounters_.live,encounters_.checked,encounters_.blocked))
                std::cerr<<"Combat reference cache unavailable.\n";
            else encounters_.unsaved=false;
        }
        if (encounters_.failures) std::cerr<<"Combat reference: keeping previous edition.\n";
        return std::max(Clock::now()+std::chrono::seconds{2},Clock::from_time_t(encounters_.due));
    }
    void Update(std::stop_token stop) {
        auto combat=Clock::from_time_t(encounters_.due);
        auto art=Clock::now()+std::chrono::seconds{12};
        auto reading=std::min(Clock::now()+std::chrono::minutes{2},Clock::from_time_t(sources::Next(current_->sources)));
        auto revisions=Clock::now()+std::chrono::minutes{30};
        std::array<Clock::time_point,2> atlasDue{};
        for (std::size_t i=0;i<2;++i)
            if (auto& s=current_->maps.editions[i]) atlasDue[i]=Clock::from_time_t(s->fetched)+Hours{4};
        std::unique_lock lock(mutex_);
        while (!stop.stop_requested()) {
            auto ready=[&]{return requested_ || newsRequested_ || codesRequested_ || fieldRequested_ || detailsRequested_;};
            if (!ready()) {
                event_.wait_until(lock,stop,std::min({Clock::from_time_t(prices_.due),art,combat,reading,revisions,next_,newsNext_,codesNext_,atlasDue[0],atlasDue[1]}),ready);
                if (stop.stop_requested()) break;
            }
            const auto now=Clock::now();
            if (Clock::to_time_t(now)>=prices_.due) {
                auto before=current_;
                lock.unlock();
                try {RefreshQuotes(*before,stop);}
                catch (const std::exception&) {
                    prices_.due=Clock::to_time_t(Clock::now())+300;
                    std::cerr<<"Daily quote refresh failed.\n";
                }
                lock.lock();
                continue;
            }
            Schedule(now,true,true);
            const auto lang=std::size_t(atlasDue[1]<=atlasDue[0]);
            const bool maps=!ready() && now>=atlasDue[lang];
            if (!ready() && !maps && now>=combat) {
                auto prior=current_;
                lock.unlock();
                try {
                    combat=ReadEncounters(*prior,stop);
                    if (encounters_.ready && (!prior->encounters || prior->encounters->base!=encounters_.ready->base ||
                        prior->encounters->clock!=encounters_.ready->clock || prior->encounters->heroes!=encounters_.ready->heroes ||
                        prior->encounters->checked!=encounters_.ready->checked)) {
                        auto copy=std::make_shared<Directory>(*prior);
                        copy->encounters=encounters_.ready;
                        if (copy->matches) sources::JoinAnima(*copy,*copy->matches);
                        std::lock_guard guard(mutex_);
                        current_=std::move(copy);
                    }
                } catch (...) {
                    combat=Clock::now()+std::chrono::minutes{15};
                    std::cerr<<"Combat reference refresh unavailable.\n";
                }
                lock.lock();
                continue;
            }
            const bool links=!ready() && !maps && now>=reading;
            const bool tables=!ready() && !links && !maps && now>=revisions;
            if (!ready() && !links && !tables && !maps) {
                if (now<art) continue;
                auto base=current_;
                lock.unlock();
                art=now+std::chrono::minutes{10};
                try {
                    auto copy=std::make_shared<Directory>(*base);
                    art=Illustration(*copy,stop);
                    std::lock_guard guard(mutex_);
                    current_=std::move(copy);
                } catch (const std::exception&) {
                    std::cerr<<"Public illustration unavailable.\n";
                }
                lock.lock();
                continue;
            }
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
            if (links) reading=now+std::chrono::minutes{15};
            if (tables || full) revisions=now+std::chrono::minutes{30};
            try {
                auto next = std::make_shared<Directory>(*previous);
                if (maps) {
                    atlasDue[lang]=now+std::chrono::minutes{30};
                    constexpr std::array addresses{"https://promilia.ennead.cc/map","https://promilia.ennead.cc/ja/map"};
                    auto raw=Fetch(addresses[lang],14000,5*1024*1024);
                    if (stop.stop_requested()) return;
                    if (explore::read::Update(next->maps,lang,raw,Clock::to_time_t(Clock::now()))) {
                        atlasDue[lang]=now+Hours{4};
                        const auto& sheet=*next->maps.editions[lang];
                        std::cerr<<"Field map "<<(lang?"ja":"en")<<": "<<sheet.pins.size()<<" entries, JP "<<sheet.version<<".\n";
                    } else std::cerr<<"Field map unavailable, keeping previous publication.\n";
                    atlasDue[1-lang]=std::max(atlasDue[1-lang],Clock::now()+std::chrono::seconds{2});
                }
                if (links) reading=ReadSources(*next,stop);
                if (tables) {
                    for (const bool jp:{true,false}) {
                        if (stop.stop_requested()) return;
                        RefreshTables(*next,jp,Fetch,stop);
                    }
                }
                if (details) for (const bool jp:{true,false})
                    if (MissingDetails(*next,jp)) RefreshTables(*next,jp,Fetch,stop);
                if ((details || tables) && !full) for (bool jp:{true,false}) {
                    if (stop.stop_requested()) return;
                    if (!next->fieldbooks[jp]) fieldbook::Update(next->fieldbooks,jp,
                        Fetch(fieldbook::pages[jp],7000L,4*1024*1024));
                }
                if ((details || tables) && !full && journey::NeedsMarket(next->journey))
                    journey::read::Refresh(next->journey,Fetch,stop,codes::detail::Now(),journey::read::NoCheckpoint{},true);
                const bool journeyChanged=next->journey.shelf!=previous->journey.shelf;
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
                } else if (!gifts && !details && !tables && !links && !maps) {
                    RefreshField(*next,Fetch,stop);
                }
                if (stop.stop_requested()) return;
                if (full || details || journeyChanged || next->lifeGuide!=previous->lifeGuide || (tables && next->revisions!=previous->revisions))
                    sources::Connect(*next);
                if (!links && (!maps || next->maps.editions!=previous->maps.editions) && (!tables || next->revisions!=previous->revisions ||
                    journeyChanged || next->handbooks!=previous->handbooks || next->fieldbooks!=previous->fieldbooks ||
                    next->lifeGuide!=previous->lifeGuide ||
                    MissingDetails(*next,false)!=MissingDetails(*previous,false) ||
                    MissingDetails(*next,true)!=MissingDetails(*previous,true))) Save(*next);
                std::lock_guard guard(mutex_);
                if (!gifts && !news && !links && !tables && !maps) fieldNext_=Clock::now()+std::chrono::minutes{10};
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
        auto shared=std::make_shared<Directory>(*current_);
        auto art=std::make_shared<handbook::Gallery>();
        handbook::LoadGallery(path_,*art,Clock::to_time_t(Clock::now()));
        shared->gallery=std::move(art);
        shared->market=exchange::quotes::Load(path_,Clock::to_time_t(Clock::now()));
        shared->shops=shopping::sync::Restore(path_,Clock::to_time_t(Clock::now()));
        if (shared->shops && shared->shops->checked) stock_.due=shared->shops->checked+6*3600;
        if (shared->market) prices_.due=exchange::quotes::Feed::Next(Clock::to_time_t(Clock::now()));
        else shared->market=exchange::quotes::LoadFile("web/market-cn-opening.json",Clock::to_time_t(Clock::now()));
        if (encounters_.Load(path_,Clock::to_time_t(Clock::now()))) shared->encounters=encounters_.ready;
        sources::LoadFiles(path_,shared->sources,Clock::to_time_t(Clock::now()));
        sources::facts::Restore(shared->sources,path_,Clock::to_time_t(Clock::now()));
        if (!sources::shelf::Reference(shared->sources,"web/catalogue-cn.jsonl"))
            std::cerr<<"Public guide reference unavailable.\n";
        vitals::feed::Load(path_,shared->panels,shared->sources,Clock::to_time_t(Clock::now()));
        if (explore::kr::Load(path_,korea_,shared->maps,Clock::to_time_t(Clock::now())))
            koreaAfter_=Clock::from_time_t(korea_.checked)+Hours{4};
        sources::Connect(*shared);
        current_=std::move(shared);
        Schedule(Clock::now(),true,true);
        fieldNext_=Clock::now()+std::chrono::minutes{10};
        worker_ = std::jthread([this](std::stop_token stop) { Update(stop); });
    }

    std::shared_ptr<const Directory> ForPage(bool news = false, bool gifts = false) {
        std::lock_guard lock(mutex_);
        const auto now = Clock::now();
        Schedule(now,news,gifts);
        if (requested_ || codesRequested_ || newsRequested_) event_.notify_one();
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
