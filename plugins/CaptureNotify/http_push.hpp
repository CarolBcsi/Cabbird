// Multi-platform HTTP/HTTPS push client built on Windows WinHTTP.
// Windows system DLLs only (winhttp.dll); no external TLS/HTTP library.
#pragma once
#ifndef WIN32_LEAN_AND_MEAN
#define WIN32_LEAN_AND_MEAN
#endif
#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <windows.h>
#include <winhttp.h>

#include <nlohmann/json.hpp>

#include <algorithm>
#include <cctype>
#include <cstdint>
#include <atomic>
#include <array>
#include <stop_token>
#include <string>
#include <string_view>

namespace capture_notify::http {

using Json = nlohmann::json;

inline std::wstring Utf8ToWide(std::string_view text) {
    if (text.empty()) return {};
    const int needed = MultiByteToWideChar(CP_UTF8, 0, text.data(), static_cast<int>(text.size()), nullptr, 0);
    if (needed <= 0) return {};
    std::wstring out(static_cast<std::size_t>(needed), L'\0');
    MultiByteToWideChar(CP_UTF8, 0, text.data(), static_cast<int>(text.size()), out.data(), needed);
    return out;
}

inline bool IsLoopbackHost(const std::wstring& host) {
    return host == L"localhost" || host == L"127.0.0.1" || host == L"::1" || host == L"[::1]";
}

struct Response {
    int status{};
    std::string body;
};

struct Handle {
    HINTERNET h{};
    Handle() = default;
    explicit Handle(HINTERNET v) : h(v) {}
    ~Handle() {
        if (h) WinHttpCloseHandle(h);
    }
    Handle(const Handle&) = delete;
    Handle& operator=(const Handle&) = delete;
    explicit operator bool() const { return h != nullptr; }
};

// The request owns its callback state until HANDLE_CLOSING has been observed.
// This also keeps cancellation from racing a reused WinHTTP handle.
struct RequestState {
    HANDLE completed{CreateEventW(nullptr, FALSE, FALSE, nullptr)};
    HANDLE closed{CreateEventW(nullptr, TRUE, FALSE, nullptr)};
    std::atomic<DWORD> status{}, error{}, transferred{};
    ~RequestState() { if (completed) CloseHandle(completed); if (closed) CloseHandle(closed); }
    static void CALLBACK Callback(HINTERNET, DWORD_PTR context, DWORD status, void* info, DWORD length) noexcept {
        auto* state = reinterpret_cast<RequestState*>(context);
        if (!state) return;
        if (status == WINHTTP_CALLBACK_STATUS_HANDLE_CLOSING) { SetEvent(state->closed); return; }
        if (status == WINHTTP_CALLBACK_STATUS_REQUEST_ERROR && info && length >= sizeof(WINHTTP_ASYNC_RESULT))
            state->error.store(static_cast<WINHTTP_ASYNC_RESULT*>(info)->dwError);
        if (status == WINHTTP_CALLBACK_STATUS_READ_COMPLETE) state->transferred.store(length);
        state->status.store(status, std::memory_order_release);
        SetEvent(state->completed);
    }
    bool Wait(DWORD expected, std::stop_token stop, std::string& failure) {
        const auto began = GetTickCount64();
        while (!stop.stop_requested() && GetTickCount64() - began < 60000) {
            if (WaitForSingleObject(completed, 50) != WAIT_OBJECT_0) continue;
            const auto actual = status.load(std::memory_order_acquire);
            if (actual == expected) return true;
            if (actual == WINHTTP_CALLBACK_STATUS_REQUEST_ERROR) {
                failure = "HTTP request failed (" + std::to_string(error.load()) + ")"; return false;
            }
        }
        failure = stop.stop_requested() ? "Notification cancelled" : "HTTP request timed out";
        return false;
    }
};
struct Request {
    HINTERNET handle{};
    RequestState& state;
    ~Request() {
        if (handle) {
            WinHttpCloseHandle(handle);
            WaitForSingleObject(state.closed, INFINITE);
        }
    }
};
inline bool PostJson(const std::string& url, const std::string& jsonBody, Response& out, std::string& error,
                     std::stop_token stop = {}) {
    out = {};
    if (stop.stop_requested()) { error = "Notification cancelled"; return false; }
    const std::wstring wurl = Utf8ToWide(url);
    if (wurl.empty()) { error = "URL is empty or invalid UTF-8"; return false; }
    URL_COMPONENTS parts{};
    parts.dwStructSize = sizeof(parts);
    parts.dwSchemeLength = parts.dwHostNameLength = parts.dwUrlPathLength = parts.dwExtraInfoLength = DWORD(-1);
    if (!WinHttpCrackUrl(wurl.c_str(), static_cast<DWORD>(wurl.size()), 0, &parts)) {
        error = "Malformed URL"; return false;
    }
    if (parts.nScheme != INTERNET_SCHEME_HTTP && parts.nScheme != INTERNET_SCHEME_HTTPS) {
        error = "Only http:// and https:// URLs are supported"; return false;
    }
    const std::wstring host(parts.lpszHostName, parts.dwHostNameLength);
    std::wstring path(parts.lpszUrlPath, parts.dwUrlPathLength);
    if (parts.dwExtraInfoLength && parts.lpszExtraInfo) path.append(parts.lpszExtraInfo, parts.dwExtraInfoLength);
    if (path.empty()) path = L"/";
    const DWORD access = IsLoopbackHost(host) ? WINHTTP_ACCESS_TYPE_NO_PROXY : WINHTTP_ACCESS_TYPE_AUTOMATIC_PROXY;
    Handle session(WinHttpOpen(L"CabbirdCaptureNotify/1.0", access, WINHTTP_NO_PROXY_NAME,
        WINHTTP_NO_PROXY_BYPASS, WINHTTP_FLAG_ASYNC));
    if (!session && access == WINHTTP_ACCESS_TYPE_AUTOMATIC_PROXY)
        session.h = WinHttpOpen(L"CabbirdCaptureNotify/1.0", WINHTTP_ACCESS_TYPE_DEFAULT_PROXY,
            WINHTTP_NO_PROXY_NAME, WINHTTP_NO_PROXY_BYPASS, WINHTTP_FLAG_ASYNC);
    if (!session) { error = "WinHttpOpen failed"; return false; }
    WinHttpSetTimeouts(session.h, 10000, 10000, 15000, 15000);
    Handle connection(WinHttpConnect(session.h, host.c_str(), parts.nPort, 0));
    if (!connection) { error = "WinHttpConnect failed"; return false; }
    RequestState state;
    if (!state.completed || !state.closed) { error = "HTTP completion event unavailable"; return false; }
    HINTERNET raw = WinHttpOpenRequest(connection.h, L"POST", path.c_str(), nullptr, WINHTTP_NO_REFERER,
        WINHTTP_DEFAULT_ACCEPT_TYPES, parts.nScheme == INTERNET_SCHEME_HTTPS ? WINHTTP_FLAG_SECURE : 0);
    if (!raw) { error = "WinHttpOpenRequest failed"; return false; }
    DWORD_PTR context = reinterpret_cast<DWORD_PTR>(&state);
    if (!WinHttpSetOption(raw, WINHTTP_OPTION_CONTEXT_VALUE, &context, sizeof(context)) ||
        WinHttpSetStatusCallback(raw, RequestState::Callback,
            WINHTTP_CALLBACK_FLAG_SENDREQUEST_COMPLETE | WINHTTP_CALLBACK_FLAG_HEADERS_AVAILABLE |
            WINHTTP_CALLBACK_FLAG_READ_COMPLETE | WINHTTP_CALLBACK_FLAG_REQUEST_ERROR |
            WINHTTP_CALLBACK_FLAG_HANDLES, 0) == WINHTTP_INVALID_STATUS_CALLBACK) {
        WinHttpCloseHandle(raw); error = "HTTP callback registration failed"; return false;
    }
    std::array<char, 8192> chunk{};
    Request request{raw, state};
    const wchar_t* headers = L"Content-Type: application/json; charset=utf-8\r\nAccept: application/json\r\n";
    if (!WinHttpSendRequest(raw, headers, DWORD(-1), const_cast<char*>(jsonBody.data()),
        static_cast<DWORD>(jsonBody.size()), static_cast<DWORD>(jsonBody.size()), context)) {
        error = "WinHttpSendRequest failed (" + std::to_string(GetLastError()) + ")"; return false;
    }
    if (!state.Wait(WINHTTP_CALLBACK_STATUS_SENDREQUEST_COMPLETE, stop, error)) return false;
    if (!WinHttpReceiveResponse(raw, nullptr)) {
        error = "WinHttpReceiveResponse failed (" + std::to_string(GetLastError()) + ")"; return false;
    }
    if (!state.Wait(WINHTTP_CALLBACK_STATUS_HEADERS_AVAILABLE, stop, error)) return false;
    DWORD code{}, codeSize = sizeof(code);
    WinHttpQueryHeaders(raw, WINHTTP_QUERY_STATUS_CODE | WINHTTP_QUERY_FLAG_NUMBER,
        WINHTTP_HEADER_NAME_BY_INDEX, &code, &codeSize, WINHTTP_NO_HEADER_INDEX);
    out.status = static_cast<int>(code);
    while (out.body.size() < 65536) {
        if (!WinHttpReadData(raw, chunk.data(), static_cast<DWORD>(chunk.size()), nullptr)) {
            error = "WinHttpReadData failed (" + std::to_string(GetLastError()) + ")"; return false;
        }
        if (!state.Wait(WINHTTP_CALLBACK_STATUS_READ_COMPLETE, stop, error)) return false;
        const auto count = state.transferred.load();
        if (!count) return true;
        out.body.append(chunk.data(), std::min<std::size_t>(count, 65536 - out.body.size()));
    }
    return true;
}

inline std::string ShortBody(const std::string& body) {
    if (body.empty()) return {};
    std::string s = body.substr(0, 120);
    for (char& c : s) {
        if (c == '\r' || c == '\n') c = ' ';
    }
    return s;
}

inline std::string ResolveServerChanUrl(const std::string& key) {
    if (key.rfind("http://", 0) == 0 || key.rfind("https://", 0) == 0) return key;
    if (key.rfind("sctp", 0) == 0) {
        const auto tpos = key.find('t', 4);
        if (tpos != std::string::npos && tpos > 4) {
            const std::string uid = key.substr(4, tpos - 4);
            const bool allDigits = std::all_of(uid.begin(), uid.end(),
                [](unsigned char ch) { return std::isdigit(ch) != 0; });
            if (allDigits) return "https://" + uid + ".push.ft07.com/send/" + key + ".send";
        }
    }
    return "https://sctapi.ftqq.com/" + key + ".send";
}

inline std::string ResolveBarkUrl(const std::string& keyOrUrl) {
    std::string url = keyOrUrl;
    while (!url.empty() && url.back() == '/') url.pop_back();
    if (url.rfind("http://", 0) != 0 && url.rfind("https://", 0) != 0) {
        return "https://api.day.app/" + url;
    }
    // Strip the sample text path segment copied from the Bark iOS app on api.day.app/<key>/<sample>.
    constexpr std::string_view kOfficialPrefix = "https://api.day.app/";
    if (url.rfind(kOfficialPrefix, 0) == 0) {
        const auto nextSlash = url.find('/', kOfficialPrefix.size());
        if (nextSlash != std::string::npos) url.resize(nextSlash);
    }
    return url;
}

// 1. ServerChan (Turbo & ServerChan^3)
inline bool SendServerChan(const std::string& key, const std::string& title, const std::string& body,
                           std::string& error, std::stop_token stop = {}) {
    const std::string url = ResolveServerChanUrl(key);
    const Json payload{{"title", title}, {"desp", body}};
    Response resp;
    if (!PostJson(url, payload.dump(), resp, error, stop)) return false;
    if (resp.status < 200 || resp.status >= 300) {
        error = "HTTP " + std::to_string(resp.status) + " " + ShortBody(resp.body);
        return false;
    }
    try {
        const auto j = Json::parse(resp.body);
        if (j.contains("code") && j["code"].is_number_integer() && j["code"].get<int>() != 0) {
            error = "ServerChan error(" + std::to_string(j["code"].get<int>()) + "): " +
                    j.value("message", ShortBody(resp.body));
            return false;
        }
    } catch (...) {}
    return true;
}

// 2. PushPlus
inline bool SendPushPlus(const std::string& token, const std::string& topic, const std::string& title,
                         const std::string& body, std::string& error,
                         const std::string& endpoint = "https://www.pushplus.plus/send", std::stop_token stop = {}) {
    Json payload{{"token", token}, {"title", title}, {"content", body}, {"template", "txt"}};
    if (!topic.empty()) payload["topic"] = topic;
    Response resp;
    if (!PostJson(endpoint, payload.dump(), resp, error, stop)) return false;
    if (resp.status < 200 || resp.status >= 300) {
        error = "HTTP " + std::to_string(resp.status) + " " + ShortBody(resp.body);
        return false;
    }
    try {
        const auto j = Json::parse(resp.body);
        if (j.contains("code") && j["code"].is_number_integer() && j["code"].get<int>() != 200) {
            error = "PushPlus error(" + std::to_string(j["code"].get<int>()) + "): " +
                    j.value("msg", ShortBody(resp.body));
            return false;
        }
    } catch (...) {}
    return true;
}

// 3. Bark (iOS)
inline bool SendBark(const std::string& keyOrUrl, const std::string& group, const std::string& sound,
                     const std::string& title, const std::string& body, std::string& error, std::stop_token stop = {}) {
    const std::string url = ResolveBarkUrl(keyOrUrl);
    Json payload{{"title", title}, {"body", body}};
    if (!group.empty()) payload["group"] = group;
    if (!sound.empty()) payload["sound"] = sound;
    Response resp;
    if (!PostJson(url, payload.dump(), resp, error, stop)) return false;
    if (resp.status < 200 || resp.status >= 300) {
        error = "HTTP " + std::to_string(resp.status) + " " + ShortBody(resp.body);
        return false;
    }
    try {
        const auto j = Json::parse(resp.body);
        if (j.contains("code") && j["code"].is_number_integer() && j["code"].get<int>() != 200) {
            error = "Bark error(" + std::to_string(j["code"].get<int>()) + "): " +
                    j.value("message", ShortBody(resp.body));
            return false;
        }
    } catch (...) {}
    return true;
}

// 4. WeCom group webhook
inline bool SendWeCom(const std::string& webhook, const std::string& title, const std::string& body,
                      std::string& error, std::stop_token stop = {}) {
    const Json payload{{"msgtype", "text"}, {"text", {{"content", title + "\n" + body}}}};
    Response resp;
    if (!PostJson(webhook, payload.dump(), resp, error, stop)) return false;
    if (resp.status < 200 || resp.status >= 300) {
        error = "HTTP " + std::to_string(resp.status) + " " + ShortBody(resp.body);
        return false;
    }
    try {
        const auto j = Json::parse(resp.body);
        if (j.contains("errcode") && j["errcode"].is_number_integer() && j["errcode"].get<int>() != 0) {
            error = "WeCom error(" + std::to_string(j["errcode"].get<int>()) + "): " +
                    j.value("errmsg", ShortBody(resp.body));
            return false;
        }
    } catch (...) {}
    return true;
}

// 5. DingTalk group webhook
inline bool SendDingTalk(const std::string& webhook, const std::string& title, const std::string& body,
                         std::string& error, std::stop_token stop = {}) {
    const Json payload{{"msgtype", "text"}, {"text", {{"content", title + "\n" + body}}}};
    Response resp;
    if (!PostJson(webhook, payload.dump(), resp, error, stop)) return false;
    if (resp.status < 200 || resp.status >= 300) {
        error = "HTTP " + std::to_string(resp.status) + " " + ShortBody(resp.body);
        return false;
    }
    try {
        const auto j = Json::parse(resp.body);
        if (j.contains("errcode") && j["errcode"].is_number_integer() && j["errcode"].get<int>() != 0) {
            error = "DingTalk error(" + std::to_string(j["errcode"].get<int>()) + "): " +
                    j.value("errmsg", ShortBody(resp.body));
            return false;
        }
    } catch (...) {}
    return true;
}

// 6. Feishu group webhook
inline bool SendFeishu(const std::string& webhook, const std::string& title, const std::string& body,
                       std::string& error, std::stop_token stop = {}) {
    const Json payload{{"msg_type", "text"}, {"content", {{"text", title + "\n" + body}}}};
    Response resp;
    if (!PostJson(webhook, payload.dump(), resp, error, stop)) return false;
    if (resp.status < 200 || resp.status >= 300) {
        error = "HTTP " + std::to_string(resp.status) + " " + ShortBody(resp.body);
        return false;
    }
    try {
        const auto j = Json::parse(resp.body);
        const int code = j.value("code", j.value("StatusCode", 0));
        if (code != 0) {
            error = "Feishu error(" + std::to_string(code) + "): " +
                    j.value("msg", j.value("StatusMessage", ShortBody(resp.body)));
            return false;
        }
    } catch (...) {}
    return true;
}

// 7. Discord webhook
inline bool SendDiscord(const std::string& webhook, const std::string& title, const std::string& body,
                        std::string& error, std::stop_token stop = {}) {
    const Json payload{{"content", "**" + title + "**\n" + body}};
    Response resp;
    if (!PostJson(webhook, payload.dump(), resp, error, stop)) return false;
    if (resp.status < 200 || resp.status >= 300) {
        error = "Discord HTTP " + std::to_string(resp.status) + " " + ShortBody(resp.body);
        return false;
    }
    return true;
}

// 8. Telegram bot
inline bool SendTelegram(const std::string& apiBase, const std::string& botToken, const std::string& chatId,
                         const std::string& title, const std::string& body, std::string& error, std::stop_token stop = {}) {
    std::string base = apiBase.empty() ? "https://api.telegram.org" : apiBase;
    while (!base.empty() && base.back() == '/') base.pop_back();
    const std::string url = base + "/bot" + botToken + "/sendMessage";
    const Json payload{{"chat_id", chatId}, {"text", title + "\n" + body}};
    Response resp;
    if (!PostJson(url, payload.dump(), resp, error, stop)) return false;
    if (resp.status < 200 || resp.status >= 300) {
        error = "Telegram HTTP " + std::to_string(resp.status) + " " + ShortBody(resp.body);
        return false;
    }
    try {
        const auto j = Json::parse(resp.body);
        if (j.contains("ok") && j["ok"].is_boolean() && !j["ok"].get<bool>()) {
            error = "Telegram error: " + j.value("description", ShortBody(resp.body));
            return false;
        }
    } catch (...) {}
    return true;
}

// 9. Custom JSON webhook (NapCat / OneBot / ntfy / generic)
inline bool SendCustomWebhook(const std::string& webhook, const std::string& title, const std::string& body,
                              std::string& error, std::stop_token stop = {}) {
    const std::string combined = title + "\n" + body;
    const Json payload{{"title", title}, {"content", body}, {"text", combined}, {"message", combined}};
    Response resp;
    if (!PostJson(webhook, payload.dump(), resp, error, stop)) return false;
    if (resp.status < 200 || resp.status >= 300) {
        error = "Webhook HTTP " + std::to_string(resp.status) + " " + ShortBody(resp.body);
        return false;
    }
    return true;
}

}  // namespace capture_notify::http
