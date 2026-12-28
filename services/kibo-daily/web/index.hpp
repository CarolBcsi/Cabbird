#pragma once

#include "guide.hpp"

#include <curl/curl.h>

#include <chrono>
#include <condition_variable>
#include <filesystem>
#include <fstream>
#include <iostream>
#include <mutex>
#include <thread>

namespace kibo::web::guide {

// Only fixed public catalogs are fetched. A visitor's query, region,
// report and request headers never participate in a fetch.
inline std::string Fetch(const char* url, long timeout = 6000) {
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
    curl_easy_setopt(client.get(), CURLOPT_WRITEDATA, &body);
    curl_easy_setopt(client.get(), CURLOPT_WRITEFUNCTION,
        +[](char* data, size_t size, size_t count, void* dest) noexcept -> size_t {
            auto& output = *static_cast<std::string*>(dest);
            const auto bytes = size * count;
            if (bytes > 3 * 1024 * 1024 - output.size()) return 0;
            try { output.append(data, bytes); } catch (...) { return 0; }
            return bytes;
        });
    long status{};
    if (curl_easy_perform(client.get()) != CURLE_OK ||
        curl_easy_getinfo(client.get(), CURLINFO_RESPONSE_CODE, &status) != CURLE_OK || status != 200)
        return {};
    return body;
}

// A single reader wakes on an actual web visit, at most once per 24 hours.
// The single-volume image saves only the ID/label index between cold starts.
// A failed or partial response cannot erase the last successful entries.
class Index {
    using Clock = std::chrono::system_clock;
    using Hours = std::chrono::hours;
    const std::filesystem::path path_;
    std::mutex mutex_;
    std::condition_variable_any event_;
    std::shared_ptr<const Directory> current_ = std::make_shared<Directory>();
    Clock::time_point next_{};
    bool requested_{};
    std::jthread worker_;

    void Read() {
        if (path_.empty()) return;
        std::error_code ec;
        if (std::filesystem::file_size(path_, ec) > 1024 * 1024 || ec) return;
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
            const auto time = Clock::from_time_t(cache.at("checked").get<std::time_t>());
            current_ = std::move(d);
            if (time <= Clock::now()) next_ = time + Hours{24};
        } catch (const Value::exception&) {}
    }

    void Save(const Directory& d) const {
        if (path_.empty()) return;
        Value data{{"checked", Clock::to_time_t(Clock::now())}, {"hasJP", d.japaneseIndex}};
        auto& rows = data["names"] = Value::array();
        for (auto& [id, row] : d.rows)
            rows.push_back(Value::array({id, row.zh, row.ja, row.portrait, row.thumb, row.wiki}));
        auto& pools=data["pools"]=Value::array();
        for (const auto& [id,p]:d.jpPools) pools.push_back(Value::array({"jp",id,p.type,p.name}));
        for (const auto& [id,p]:d.cnPools) pools.push_back(Value::array({"cn",id,p.type,p.name}));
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
        while (event_.wait(lock, stop, [&] { return requested_; })) {
            requested_ = false;
            auto previous = current_;
            lock.unlock();
            try {
                auto next = std::make_shared<Directory>(*previous);
                const bool zhWiki = UpdateWiki(*next, Fetch("https://azurpromiliawiki.net/zh-cn/kibo/"), false);
                if (stop.stop_requested()) return;
                const bool jaWiki = UpdateWiki(*next, Fetch("https://azurpromiliawiki.net/ja/kibo/"), true);
                if (stop.stop_requested()) return;
                const bool jp = UpdateJapanese(*next, Fetch("https://promilia.ennead.cc/ja/kibo"));
                if (stop.stop_requested()) return;
                const bool cn = UpdateChinese(*next, Fetch(
                    "https://wiki.biligame.com/ap/%E5%A5%87%E6%B3%A2%E4%B8%80%E8%A7%88"));
                if (stop.stop_requested()) return;
                const bool jpPools=UpdatePools(*next,"jp",Fetch(
                    "https://raw.githubusercontent.com/X-Zero-L/AzurPromiliaData/main/JP/tables/gacha.json"));
                if (stop.stop_requested()) return;
                const bool cnPools=UpdatePools(*next,"cn",Fetch(
                    "https://raw.githubusercontent.com/X-Zero-L/AzurPromiliaData/main/CN/tables/gacha.json"));
                if (!jp || !cn || !zhWiki || !jaWiki || !jpPools || !cnPools)
                    std::cerr << "Kibo directory: retaining previous labels for unavailable sources.\n";
                Save(*next);
                std::lock_guard guard(mutex_);
                current_ = std::move(next);
            } catch (const std::exception&) {
                std::cerr << "Kibo directory refresh unavailable.\n";
            }
            lock.lock();
        }
    }

public:
    explicit Index(std::string path) : path_(std::move(path)) {
        Read();
        worker_ = std::jthread([this](std::stop_token stop) { Update(stop); });
    }

    std::shared_ptr<const Directory> ForPage() {
        std::lock_guard lock(mutex_);
        const auto now = Clock::now();
        if (now >= next_) {
            next_ = now + Hours{24};
            requested_ = true;
            event_.notify_one();
        }
        return current_;
    }
};

} // namespace kibo::web::guide
