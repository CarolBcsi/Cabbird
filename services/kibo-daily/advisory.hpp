#pragma once

#include "stats.hpp"
#include <httplib.h>
#include <cstring>
#include <optional>
#include <string_view>
#include <algorithm>
#include <array>
#include <atomic>
#include <charconv>
#include <cstdlib>
#include <chrono>
#include <functional>
#include <mutex>
#include <thread>
#include <unordered_map>
#ifndef _WIN32
#include <sys/resource.h>
#endif

namespace kibo {

// Railway terminates TLS. cpp-httplib v0.73 handles HTTP parsing, middleware
// and the upgrade, then one poller owns the plain, read-only sockets. A
// subscription never ties up a web worker or checks out a database connection.
class AdvisoryServer final : public httplib::Server {
    using Clock = std::chrono::steady_clock;
    using Poller = httplib::detail::Poller;
    using Token = Poller::Token;
    static constexpr auto heartbeat = std::chrono::seconds(120);
    static constexpr std::array<const char*,3> regions{"jp","cn","global"};
    struct Selection { unsigned region; std::size_t peer; bool drill; };
    // Only the service operator can activate a campaign. The client
    // advertises compatibility, never a message or a broadcast command.
    static std::int64_t DrillExpiry(const char* name) {
        const char* raw=std::getenv(name);
        if (!raw || std::strlen(raw)!=10) return 0;
        std::int64_t end{};
        const auto result=std::from_chars(raw,raw+10,end);
        const auto now=std::chrono::system_clock::to_time_t(std::chrono::system_clock::now());
        return result.ec==std::errc{} && result.ptr==raw+10 && end>now && end-now<=93600 ? end : 0;
    }
    const std::array<std::int64_t,4> drill_until_{0,DrillExpiry("KIBO_JP_DRILL_UNTIL"),
        DrillExpiry("KIBO_CN_DRILL_UNTIL"),DrillExpiry("KIBO_GLOBAL_DRILL_UNTIL")};
    inline static thread_local Selection selected_{};
    struct Subscriber {
        socket_t socket;
        Selection selected;
        std::array<unsigned char,131> control{};
        std::size_t used{};
        std::int64_t window{-1};
        int level{};
        Clock::time_point next{};
        Clock::time_point drill_at{Clock::time_point::max()};
    };
    using Snapshot = std::function<NoticeWindow(const std::string&)>;
    Snapshot snapshot_;
    std::unique_ptr<Poller> poller_;
    std::mutex mutex_;
    std::vector<Subscriber> pending_;
    std::unordered_map<std::size_t,unsigned> counts_;
    std::size_t subscriptions_{};
    std::size_t capacity_{4096};
    std::atomic<unsigned> dirty_{};
    std::unordered_map<Token,Subscriber> clients_;
    std::jthread pump_;

    // The transport hooks are pinned to the same version as the Dockerfile.
    // Keep the ordinary HTTP keep-alive loop and guarded error handling.
    struct Connection final : KeepAliveConnection {
        httplib::detail::SocketStream stream;
        Connection(socket_t fd,AdvisoryServer& server)
            : KeepAliveConnection(fd,server),stream(fd,server.read_timeout_sec_,server.read_timeout_usec_,
                server.write_timeout_sec_,server.write_timeout_usec_) { wait_in_place=true; }
        bool serve() override { return serve_on(stream); }
    };
    bool process_and_close_socket(socket_t fd) override {
        Connection conn(fd,*this);
        selected_={};
        const bool ok=conn.resume(false);
        if (ok && conn.turn.websocket_upgraded && selected_.region) {
            httplib::detail::set_nonblocking(fd,true);
            std::lock_guard lock(mutex_);
            if (Room(selected_.peer)) {
                auto& count=counts_[selected_.peer];
                pending_.push_back({fd,selected_});
                ++count;
                ++subscriptions_;
                conn.forget_socket();
                poller_->wake();
                return true;
            }
        }
        conn.close_served(ok);
        return ok;
    }
    bool Room(std::size_t peer) const {
        auto it=counts_.find(peer);
        return poller_ && subscriptions_<capacity_ && (it==counts_.end() || it->second<64);
    }
    void Drop(const Subscriber& s) {
        httplib::detail::close_socket(s.socket);
        std::lock_guard guard(mutex_);
        if (!--counts_.at(s.selected.peer)) counts_.erase(s.selected.peer);
        --subscriptions_;
    }

    // Only single short server messages. A slow reader reconnects to a fresh
    // snapshot instead of accumulating an outbound queue on the service.
    static bool Send(socket_t fd, std::string_view body, unsigned char opcode=1) {
        if (body.size()>125) return false;
        char frame[127];
        frame[0]=static_cast<char>(0x80 | opcode);
        frame[1]=static_cast<char>(body.size());
        if (!body.empty()) std::memcpy(frame+2,body.data(),body.size());
        const int bytes=static_cast<int>(body.size()+2);
#ifdef MSG_NOSIGNAL
        return ::send(fd,frame,bytes,MSG_NOSIGNAL)==bytes;
#else
        return ::send(fd,frame,bytes,0)==bytes;
#endif
    }
    // No client messages, filters, identifiers or uploads are accepted.
    // Read at most a single bounded buffer of masked control frames each turn.
    static bool Receive(Subscriber& s) {
        auto* data=s.control.data();
        auto n=::recv(s.socket,reinterpret_cast<char*>(data+s.used),
                      static_cast<int>(s.control.size()-s.used),0);
        if (n<=0) return false;
        s.used+=static_cast<std::size_t>(n);
        while (s.used>=2) {
            const auto code=data[0];
            if ((code!=0x88 && code!=0x89 && code!=0x8a) || !(data[1]&128)) return false;
            const auto length=static_cast<std::size_t>(data[1]&127);
            if (length>125) return false;
            if (s.used<length+6) break;
            if (code==0x88) { Send(s.socket,{},8); return false; }
            if (code==0x89) {
                for (std::size_t i=0;i<length;++i) data[i+6]^=data[2+i%4];
                if (!Send(s.socket,{reinterpret_cast<char*>(data+6),length},10)) return false;
            }
            s.used-=length+6;
            std::memmove(data,data+length+6,s.used);
        }
        return true;
    }
    void Pump(std::stop_token stop) {
        std::vector<Token> ready;
        std::vector<Subscriber> batch;
        Token serial{};
        auto next=Clock::time_point::max();
        while (!stop.stop_requested()) {
            const auto remaining=std::chrono::ceil<std::chrono::milliseconds>(next-Clock::now()).count();
            poller_->wait(clients_.empty() ? -1 : static_cast<int>(std::clamp<std::int64_t>(remaining,0,120000)),ready);
            if (stop.stop_requested()) break;
            for (auto token:ready) {
                auto& s=clients_.at(token);
                if (Receive(s) && poller_->arm(s.socket,token)) continue;
                Drop(s);
                clients_.erase(token);
            }
            {
                std::lock_guard lock(mutex_);
                batch.swap(pending_);
            }
            auto changed=dirty_.exchange(0);
            for (auto& s:batch) {
                if (!poller_->arm(s.socket,++serial)) { Drop(s); continue; }
                if (s.selected.drill && drill_until_[s.selected.region]) {
                    // Send to the cohort on the server clock, separately from
                    // the opening snapshot, without a second client request.
                    const auto wall=std::chrono::system_clock::now();
                    const auto slot=std::chrono::ceil<std::chrono::duration<long long,std::ratio<15>>>(
                        wall+std::chrono::seconds(5));
                    s.drill_at=Clock::now()+std::chrono::duration_cast<Clock::duration>(slot-wall);
                }
                clients_.emplace(serial,s);
                changed|=1u<<s.selected.region;
            }
            batch.clear();
            const auto now=Clock::now();
            if (!changed && now<next) continue;
            next=Clock::time_point::max();
            std::array<std::optional<NoticeWindow>,4> windows;
            std::array<std::string,4> frames;
            std::array<std::string,4> drills;
            for (auto it=clients_.begin();it!=clients_.end();) {
                auto& s=it->second;
                const auto i=s.selected.region;
                std::string_view frame;
                if (changed & (1u<<i)) {
                    if (!windows[i]) {
                        const auto region=regions[i-1];
                        auto& w=windows[i].emplace(snapshot_(region));
                        frames[i]=w.total ? Json::array({2,region,w.Wire()}).dump() : "0";
                    }
                    const auto& w=*windows[i];
                    // First incident and every severity escalation immediately.
                    // Same-level totals remain available in the on-demand brief.
                    if (s.window!=w.id || w.level>s.level) {
                        frame=frames[i];
                        s.window=w.id;
                        s.level=w.level;
                    }
                }
                if (s.drill_at<=now) {
                    s.drill_at=Clock::time_point::max();
                    if (frame.empty() && !s.level && s.selected.drill &&
                        std::chrono::system_clock::to_time_t(std::chrono::system_clock::now())<drill_until_[i]) {
                        auto& drill=drills[i];
                        if (drill.empty()) drill=Json::array({2,regions[i-1],"drill",drill_until_[i]}).dump();
                        frame=drill;
                    }
                }
                if (frame.empty() && s.next<=now) frame="0";
                if (!frame.empty()) {
                    if (!Send(s.socket,frame)) {
                        poller_->disarm(s.socket);
                        Drop(s);
                        it=clients_.erase(it);
                        continue;
                    }
                    s.next=now+heartbeat;
                }
                next=(std::min)(next,(std::min)(s.next,s.drill_at));
                ++it;
            }
        }
    }

public:
    explicit AdvisoryServer(Snapshot snapshot)
        : snapshot_(std::move(snapshot)),poller_(httplib::detail::make_poller()) {
#ifndef _WIN32
        rlimit files{};
        if (!getrlimit(RLIMIT_NOFILE,&files) && files.rlim_cur<capacity_+384)
            capacity_=files.rlim_cur>384 ? files.rlim_cur-384 : 0;
#endif
        set_websocket_ping_interval(0);
        WebSocket("/v2/advisory/live",[](const auto&,auto&) {});
        if (poller_ && capacity_) pump_=std::jthread([this](std::stop_token s){ Pump(s); });
    }
    ~AdvisoryServer() {
        if (pump_.joinable()) {
            pump_.request_stop();
            poller_->wake();
            pump_.join();
        }
        for (const auto& [token,s]:clients_) {
            poller_->disarm(s.socket);
            httplib::detail::close_socket(s.socket);
        }
        for (const auto& s:pending_) httplib::detail::close_socket(s.socket);
    }
    HandlerResponse Subscribe(const httplib::Request& req, httplib::Response& res,std::size_t peer) {
        const auto pos=std::find(regions.begin(),regions.end(),req.get_param_value("region"));
        const bool drill=req.get_param_value("drill")=="1";
        if (req.method!="GET" || req.params.size()!=(drill ? 2u : 1u) || pos==regions.end() ||
            req.target!=std::string("/v2/advisory/live?region=")+*pos+(drill ? "&drill=1" : "") ||
            req.has_header("Origin") || req.has_header("Transfer-Encoding") ||
            (req.has_header("Content-Length") && req.get_header_value("Content-Length")!="0") ||
            !httplib::detail::is_websocket_upgrade(req)) {
            res.status=400;
        } else {
            std::lock_guard lock(mutex_);
            if (Room(peer)) {
                selected_={static_cast<unsigned>(1+(pos-regions.begin())),peer,drill};
                return HandlerResponse::Unhandled;
            }
            res.status=503;
            res.set_header("Retry-After","300");
        }
        res.set_header("Cache-Control","no-store");
        return HandlerResponse::Handled;
    }
    void Publish(const std::string& region) noexcept {
        const auto pos=std::find(regions.begin(),regions.end(),region);
        if (!poller_ || pos==regions.end()) return;
        dirty_.fetch_or(1u<<(1+(pos-regions.begin())));
        poller_->wake();
    }
};

} // namespace kibo
