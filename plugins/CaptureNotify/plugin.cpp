// Capture Notify: standalone read-only multi-platform push companion for RouteCapture.
//  - watches logs/cabbird-runtime.jsonl for RouteCapture notes (special sightings, capture failures)
//  - uses settled capture events for identity and keeps dex-only increases explicitly unconfirmed
//  - optionally filters pushes by RouteCapture's live kill/catch target list
//  - sends notifications from a background worker via SMTP Mail or WinHTTP webhooks
// Never hooks game functions, writes game memory, or sends game packets.
#ifndef WIN32_LEAN_AND_MEAN
#define WIN32_LEAN_AND_MEAN
#endif
#ifndef NOMINMAX
#define NOMINMAX
#endif
#include "../shared/activity_provider.hpp"
#include <winsock2.h>
#include "cabbird/plugin_support/responsive_list.hpp"
#include <windows.h>

#include <stop_token>
#include "cabbird/notify/smtp.hpp"
#include "cabbird/notify/http_push.hpp"
#include "route_metadata.hpp"

#include "cabbird/plugin_support/native_capture.hpp"
#include "cabbird/plugin_support/spatial.hpp"
#include "cabbird/plugin_support/world_hud_data.hpp"
#include "cabbird/plugin_support/xlua_values.hpp"
#include "cabbird/sdk/localization.hpp"
#include "cabbird/sdk/services/core.h"
#include "cabbird/sdk/services/game_lifecycle.h"
#include "cabbird/sdk/services/plugin_state.h"

#include <algorithm>
#include <array>
#include <atomic>
#include <cctype>
#include <chrono>
#include <charconv>
#include <condition_variable>
#include <cstddef>
#include <cstdint>
#include <cstdio>
#include <cstring>
#include <ctime>
#include <deque>
#include <filesystem>
#include <exception>
#include <fstream>
#include <future>
#include <map>
#include <memory>
#include <mutex>
#include <optional>
#include <set>
#include <string>
#include <string_view>
#include <thread>
#include <unordered_map>
#include <utility>
#include <vector>

// Manual-mapper safe Win32 TLS replacement for MinGW libstdc++ Itanium EH globals.
#if defined(__MINGW32__) || defined(__MINGW64__)
extern "C" {
static LONG g_captureNotifyEhIndex = -1;
static void* CaptureNotifyEhGlobalsForCurrentThread() noexcept {
    LONG index = g_captureNotifyEhIndex;
    if (index < 0) {
        const DWORD created = TlsAlloc();
        if (created == TLS_OUT_OF_INDEXES) return nullptr;
        const LONG previous = InterlockedCompareExchange(&g_captureNotifyEhIndex, static_cast<LONG>(created), -1);
        if (previous < 0) {
            index = static_cast<LONG>(created);
        } else {
            TlsFree(created);
            index = previous;
        }
    }
    void* slot = TlsGetValue(static_cast<DWORD>(index));
    if (!slot) {
        slot = HeapAlloc(GetProcessHeap(), HEAP_ZERO_MEMORY, 64);
        if (slot) TlsSetValue(static_cast<DWORD>(index), slot);
    }
    return slot;
}
void* __cxa_get_globals() noexcept { return CaptureNotifyEhGlobalsForCurrentThread(); }
void* __cxa_get_globals_fast() noexcept { return CaptureNotifyEhGlobalsForCurrentThread(); }
}
#endif

namespace {
using namespace cabbird::sdk;
using namespace cabbird::plugins;
using capture_notify::SpeciesMeta;
using Clock = std::chrono::steady_clock;

// ---------------------------------------------------------------------------
// Settings
// ---------------------------------------------------------------------------
struct Settings {
    int enabled{};
    int notifySpecial{1};
    int notifyCapture{1};
    int notifyStall{1};
    int notifyFail{};
    int filterByRouteList{};

    // 1. SMTP Mail
    int smtpEnabled{};
    std::string smtpHost{"smtp.qq.com"};
    std::uint32_t smtpPort{465};
    std::string sender;
    std::string authCode;
    std::string recipient;

    // 2. ServerChan
    int serverChanEnabled{};
    std::string serverChanKey;

    // 3. PushPlus
    int pushPlusEnabled{};
    std::string pushPlusToken;
    std::string pushPlusTopic;

    // 4. Bark (iOS)
    int barkEnabled{};
    std::string barkUrl;
    std::string barkGroup{"CaptureNotify"};
    std::string barkSound;

    // 5. WeCom
    int weComEnabled{};
    std::string weComWebhook;

    // 6. DingTalk
    int dingTalkEnabled{};
    std::string dingTalkWebhook;

    // 7. Feishu
    int feishuEnabled{};
    std::string feishuWebhook;

    // 8. Discord
    int discordEnabled{};
    std::string discordWebhook;

    // 9. Telegram
    int telegramEnabled{};
    std::string telegramApi{"https://api.telegram.org"};
    std::string telegramToken;
    std::string telegramChatId;

    // 10. Custom Webhook
    int customEnabled{};
    std::string customWebhook;

    bool operator==(const Settings&) const = default;
};

NLOHMANN_DEFINE_TYPE_NON_INTRUSIVE_WITH_DEFAULT(
    Settings,
    enabled, notifySpecial, notifyCapture, notifyStall, notifyFail, filterByRouteList,
    smtpEnabled, smtpHost, smtpPort, sender, authCode, recipient,
    serverChanEnabled, serverChanKey,
    pushPlusEnabled, pushPlusToken, pushPlusTopic,
    barkEnabled, barkUrl, barkGroup, barkSound,
    weComEnabled, weComWebhook,
    dingTalkEnabled, dingTalkWebhook,
    feishuEnabled, feishuWebhook,
    discordEnabled, discordWebhook,
    telegramEnabled, telegramApi, telegramToken, telegramChatId,
    customEnabled, customWebhook)

Json Schema() {
    const Json shortText{{"type", "string"}, {"maxLength", 255}};
    const Json longText{{"type", "string"}, {"maxLength", 511}};
    const Json portSchema{{"type", "integer"}, {"minimum", 1}, {"maximum", 65535}};
    auto schema = ObjectSchema({
        {"enabled", ToggleSchema()},
        {"notifySpecial", ToggleSchema()},
        {"notifyCapture", ToggleSchema()},
        {"notifyFail", ToggleSchema()},
        {"filterByRouteList", ToggleSchema()},
        {"smtpEnabled", ToggleSchema()},
        {"smtpHost", shortText},
        {"smtpPort", portSchema},
        {"sender", shortText},
        {"authCode", shortText},
        {"recipient", shortText},
        {"serverChanEnabled", ToggleSchema()},
        {"serverChanKey", longText},
        {"pushPlusEnabled", ToggleSchema()},
        {"pushPlusToken", shortText},
        {"pushPlusTopic", shortText},
        {"barkEnabled", ToggleSchema()},
        {"barkUrl", longText},
        {"barkGroup", shortText},
        {"barkSound", shortText},
        {"weComEnabled", ToggleSchema()},
        {"weComWebhook", longText},
        {"dingTalkEnabled", ToggleSchema()},
        {"dingTalkWebhook", longText},
        {"feishuEnabled", ToggleSchema()},
        {"feishuWebhook", longText},
        {"discordEnabled", ToggleSchema()},
        {"discordWebhook", longText},
        {"telegramEnabled", ToggleSchema()},
        {"telegramApi", longText},
        {"telegramToken", shortText},
        {"telegramChatId", shortText},
        {"customEnabled", ToggleSchema()},
        {"customWebhook", longText},
    });
    // Saved v2 documents predate this switch. Do not make them unreadable.
    schema["properties"]["notifyStall"] = ToggleSchema();
    return schema;
}

bool Valid(const Settings& s) {
    return Toggle(s.enabled) && Toggle(s.notifySpecial) && Toggle(s.notifyCapture) && Toggle(s.notifyStall) && Toggle(s.notifyFail) &&
           Toggle(s.filterByRouteList) &&
           Toggle(s.smtpEnabled) && Toggle(s.serverChanEnabled) && Toggle(s.pushPlusEnabled) &&
           Toggle(s.barkEnabled) && Toggle(s.weComEnabled) && Toggle(s.dingTalkEnabled) &&
           Toggle(s.feishuEnabled) && Toggle(s.discordEnabled) && Toggle(s.telegramEnabled) &&
           Toggle(s.customEnabled) &&
           s.smtpPort >= 1 && s.smtpPort <= 65535 &&
           s.smtpHost.size() <= 255 && s.sender.size() <= 255 && s.authCode.size() <= 255 &&
           s.recipient.size() <= 255 && s.serverChanKey.size() <= 511 &&
           s.pushPlusToken.size() <= 255 && s.pushPlusTopic.size() <= 255 &&
           s.barkUrl.size() <= 511 && s.barkGroup.size() <= 255 && s.barkSound.size() <= 255 &&
           s.weComWebhook.size() <= 511 && s.dingTalkWebhook.size() <= 511 &&
           s.feishuWebhook.size() <= 511 && s.discordWebhook.size() <= 511 &&
           s.telegramApi.size() <= 511 && s.telegramToken.size() <= 255 && s.telegramChatId.size() <= 255 &&
           s.customWebhook.size() <= 511;
}

void ReportNotifyOptions(const Settings& s) noexcept {
    cabbird::plugins::usage::EnabledMask(31, s.enabled ? 1 | (s.notifySpecial ? 2 : 0) |
        (s.notifyCapture ? 4 : 0) | (s.notifyStall ? 8 : 0) | (s.notifyFail ? 16 : 0) : 0);
}

struct Outgoing {
    std::string text;
    bool test{};
    std::string targetChannel;
    int Settings::*toggle{};
    std::uint64_t stallRevision{};
    // Only tests own a settings snapshot. Never combine a draft target
    // with live capture events, even in the same worker wakeup.
    std::shared_ptr<const Settings> testSettings{};
};

struct HistoryEntry {
    std::string stamp;
    bool ok{};
    std::string summary;
};

struct PetInfo {
    std::string name;
    Clock::time_point nameSeen{};
    Clock::time_point nextLookup{};
    bool catalogRead{};
};

struct SpecialSighting {
    std::uint32_t petId{};
    Clock::time_point seen{};
    bool waitingForCatalog{};
};

struct RouteFilterState {
    bool configFound{};
    bool explicitList{};
    capture_notify::ObservedFilter observed;
    std::set<std::uint32_t> allowedPetIds;
    std::set<std::string> allowedNames;
    std::vector<std::string> displayNames;
};

// The log reader and catalog poll run on different threads. Match one count to one
// settlement in either order. A catalog update alone never identifies a UUID.
struct CaptureReceipts {
    struct Event {
        std::uint32_t pet;
        Clock::time_point time;
        std::string name;
        int remaining{1};
    };
    static constexpr auto window = std::chrono::seconds(12);
    std::deque<Event> counts, settled;
    std::map<std::pair<std::uint32_t, std::uint64_t>, Clock::time_point> seen;

    static bool Match(std::deque<Event>& events, std::uint32_t pet, Clock::time_point now) {
        const auto it = std::find_if(events.begin(), events.end(), [&](const Event& e) { return e.pet == pet && now - e.time < window; });
        if (it == events.end()) return false;
        if (--it->remaining == 0) events.erase(it);
        return true;
    }
    bool Settle(std::uint32_t pet, std::uint64_t uuid, Clock::time_point now) {
        if (!seen.emplace(std::make_pair(pet, uuid), now).second) return false;
        if (!Match(counts, pet, now)) settled.push_back({pet, now, {}});
        return true;
    }
    void Increase(std::uint32_t pet, int delta, const std::string& name, Clock::time_point now) {
        while (delta > 0 && Match(settled, pet, now)) --delta;
        // A silent count must still consume its own late receipt. Keep one fallback per poll.
        if (delta > 0) counts.push_back({pet, now, name, delta});
    }
    std::vector<Event> Expire(Clock::time_point now) {
        std::vector<Event> uncertain;
        // RouteCapture verification waits up to 8s, then the log poll and catalog tick must both run.
        const auto cutoff = now - window;
        while (!counts.empty() && counts.front().time <= cutoff) {
            if (!counts.front().name.empty()) uncertain.push_back(std::move(counts.front()));
            counts.pop_front();
        }
        while (!settled.empty() && settled.front().time <= cutoff) settled.pop_front();
        std::erase_if(seen, [&](const auto& item) { return now - item.second > std::chrono::seconds(120); });
        return uncertain;
    }
};

// Only the running RouteCapture instance can attest to a live interval.
// Its monotonic clock is in this process. Never interpret wall time, translated
// text or a silent log as evidence that a capture run is still active.
struct StallWatch {
    using Time = Clock::time_point;
    std::string session;
    std::uint64_t generation{}, revision{};
    Time pulse{}, progress{}, since{};
    bool notified{};

    void Reset() noexcept {
        if (generation) ++revision;
        generation = 0;
        session.clear();
        notified = false;
    }

    void Activity(Time at) noexcept {
        if (!generation) return;
        since = at;
        notified = false;
        ++revision;
    }

    void Active(const std::string& source, std::uint64_t version, Time sent, Time latest) {
        if (generation == version && session == source && sent <= pulse) return;
        if (generation != version || session != source || sent - pulse > std::chrono::seconds(45) ||
            progress != latest) {
            session = source;
            generation = version;
            Activity(sent);
        }
        pulse = sent;
        progress = latest;
    }

    // A new, complete bestiary read after the pulse is required. A late
    // incremental read can cancel the alert before any channel is contacted.
    bool Due(Time now) const noexcept {
        return generation && now >= pulse && now - pulse <= std::chrono::seconds(8) &&
               pulse - since >= std::chrono::minutes(30);
    }
};

struct Context {
    explicit Context(const CabbirdHostApiV1* host) : text(host) {}
    Localizer text;
    ConfigStore config;
    const CabbirdCoreServiceV1* core{};
    const CabbirdUiServiceV1* ui{};
    const CabbirdWindowServiceV1* windows{};
    const CabbirdIl2CppServiceV2* il2cpp{};
    const CabbirdGameLifecycleServiceV1* lifecycle{};
    const CabbirdPluginStateServiceV1* state{};
    CabbirdGenerationHandleV1 window{}, cleanup{};
    std::atomic_bool running{};
    std::atomic_bool logFound{};
    std::mutex lock;
    Settings settings;
    std::string lastSuccess, lastError, monitorError;
    std::deque<HistoryEntry> history;
    RouteFilterState routeFilter;
    // Game copies values here under lock. Neither Worker nor Render sees a
    // managed object, and the packaged route tables remain immutable.
    std::map<std::uint32_t, capture_notify::ObservedSpecies> observedSpecies;

    // Paths
    std::filesystem::path logPath, statePath;
    std::filesystem::path routeConfigPath, routeConfigFallbackPath, routeSpeciesTsvPath;

    // Species lookup table loaded once from RouteCapture/assets/data/kibo_points.tsv
    std::unordered_map<std::uint32_t, SpeciesMeta> speciesById;
    std::unordered_map<std::string, std::vector<std::uint32_t>> speciesByName;
    std::unordered_map<int, std::vector<std::uint32_t>> speciesByFamily;
    Clock::time_point nextRouteSync{};
    std::filesystem::file_time_type lastRouteMtime{};
    bool hasRouteMtime{};

    // Log monitor (dedicated worker thread only)
    std::uint64_t logOffset{};
    long long logSeq{-1};
    std::string logSession;
    std::string logPartial;
    std::uint32_t logVolumeSerial{};
    std::uint64_t logFileIndex{};
    bool logIdentityKnown{};
    bool logBaseline{};
    Clock::time_point nextLogPoll{};

    // Runtime scan
    native::Cache cache;
    std::map<std::uint32_t, PetInfo> pets;
    std::map<std::pair<std::uint32_t, std::uint64_t>, SpecialSighting> specials;
    std::unordered_map<std::uint32_t, int> dex;
    CaptureReceipts receipts;  // protected by lock
    StallWatch stall;  // protected by lock, shared by Game, monitor and sender
    bool dexBaseline{};
    std::uint64_t catalogOwner{};
    std::size_t entityCursor{};
    int pollTick{};
    Clock::time_point nextMonitor{};

    // Sender thread
    static constexpr std::size_t kQueueCapacity = 64;
    std::mutex queueLock;
    std::condition_variable queueCv;
    std::deque<Outgoing> queue;
    std::size_t droppedMessages{};  // protected by queueLock
    std::atomic_bool stopWorker{};
    std::thread worker;
    std::stop_source sendStop;
    std::string workerFailure, monitorFailure;
    std::mutex monitorLock;
    std::condition_variable monitorCv;
    bool stopMonitor{};
    std::thread monitorWorker;

    // UI thread state (Draw only)
    bool drawInit{};
    Settings drawSettings;
    bool showRouteNames{}, confirmAll{};
    std::array<bool, 10> expanded{true, false, false, false, false, false, false, false, false, false};
    std::array<char, 256> bufSmtpHost{}, bufSender{}, bufAuth{}, bufRecipient{};
    std::array<char, 512> bufServerChanKey{};
    std::array<char, 256> bufPushPlusToken{}, bufPushPlusTopic{};
    std::array<char, 512> bufBarkUrl{};
    std::array<char, 256> bufBarkGroup{}, bufBarkSound{};
    std::array<char, 512> bufWeCom{}, bufDingTalk{}, bufFeishu{}, bufDiscord{};
    std::array<char, 512> bufTgApi{};
    std::array<char, 256> bufTgToken{}, bufTgChatId{};
    std::array<char, 512> bufCustom{};
};

// ---------------------------------------------------------------------------
// Helpers
// ---------------------------------------------------------------------------
std::string Trim(std::string value) {
    auto notSpace = [](unsigned char ch) { return !std::isspace(ch); };
    value.erase(value.begin(), std::find_if(value.begin(), value.end(), notSpace));
    value.erase(std::find_if(value.rbegin(), value.rend(), notSpace).base(), value.end());
    return value;
}

std::string SpecialLabel(const Context& c, int type) {
    switch (type) {
        case 1: return c.text.Text("rarity.color", "Color ");
        case 2: return c.text.Text("rarity.flash", "Flash ");
        case 3: return c.text.Text("rarity.flash_color", "Flash Color ");
        case 4: return c.text.Text("rarity.star", "Star ");
        case 5: return c.text.Text("rarity.flash_star", "Flash Star ");
        default: return {};
    }
}

std::string ClockText() {
    const std::time_t now = std::time(nullptr);
    std::tm tmVal{};
    char buf[16]{};
    if (localtime_s(&tmVal, &now) == 0) {
        std::snprintf(buf, sizeof buf, "%02d:%02d:%02d", tmVal.tm_hour, tmVal.tm_min, tmVal.tm_sec);
    }
    return buf;
}

void Log(Context& c, std::uint32_t level, const std::string& message) {
    try {
        if (c.core && c.core->log) c.core->log(c.core->user, level, StringView(message));
    } catch (...) {}
}

bool ExtractMarked(const std::string& message, const std::string& marker, std::string& name, std::string& detail) {
    const auto pos = message.find(marker);
    if (pos == std::string::npos) return false;
    std::string rest = message.substr(pos + marker.size());
    while (!rest.empty() && (rest.back() == '\r' || rest.back() == '\n' || rest.back() == ' ')) rest.pop_back();
    const std::string openFull = "\xEF\xBC\x88";
    const std::string closeFull = "\xEF\xBC\x89";
    auto open = rest.rfind(openFull);
    auto close = rest.rfind(closeFull);
    if (open != std::string::npos && close != std::string::npos && close > open) {
        name = Trim(rest.substr(0, open));
        detail = Trim(rest.substr(open + openFull.size(), close - open - openFull.size()));
    } else {
        open = rest.rfind('(');
        close = rest.rfind(')');
        if (open != std::string::npos && close != std::string::npos && close > open) {
            name = Trim(rest.substr(0, open));
            detail = Trim(rest.substr(open + 1, close - open - 1));
        } else {
            name = Trim(rest);
            detail.clear();
        }
    }
    return !name.empty();
}

void Enqueue(Context& c, Outgoing item) {
    {
        std::scoped_lock guard(c.queueLock);
        c.queue.push_back(std::move(item));
        if (c.queue.size() > Context::kQueueCapacity) {
            c.queue.pop_front();
            ++c.droppedMessages;
        }
    }
    c.queueCv.notify_one();
}

void EnqueueFresh(Context& c, int Settings::*toggle, std::string text) {
    Enqueue(c, Outgoing{std::move(text), false, {}, toggle});
}

std::string ChannelName(const Context& c, std::string_view ch) {
    if (ch == "smtp") return c.text.Text("channel.smtp.short", "SMTP Mail");
    if (ch == "serverchan") return c.text.Text("channel.serverchan.short", "ServerChan");
    if (ch == "pushplus") return c.text.Text("channel.pushplus.short", "PushPlus");
    if (ch == "bark") return c.text.Text("channel.bark.short", "Bark");
    if (ch == "wecom") return c.text.Text("channel.wecom.short", "WeCom");
    if (ch == "dingtalk") return c.text.Text("channel.dingtalk.short", "DingTalk");
    if (ch == "feishu") return c.text.Text("channel.feishu.short", "Feishu");
    if (ch == "discord") return c.text.Text("channel.discord.short", "Discord");
    if (ch == "telegram") return c.text.Text("channel.telegram.short", "Telegram");
    if (ch == "custom") return c.text.Text("channel.custom.short", "Custom Webhook");
    return std::string(ch);
}

std::vector<std::string> EnabledChannelNames(const Context& c, const Settings& s) {
    std::vector<std::string> names;
    if (s.smtpEnabled) names.push_back(ChannelName(c, "smtp"));
    if (s.serverChanEnabled) names.push_back(ChannelName(c, "serverchan"));
    if (s.pushPlusEnabled) names.push_back(ChannelName(c, "pushplus"));
    if (s.barkEnabled) names.push_back(ChannelName(c, "bark"));
    if (s.weComEnabled) names.push_back(ChannelName(c, "wecom"));
    if (s.dingTalkEnabled) names.push_back(ChannelName(c, "dingtalk"));
    if (s.feishuEnabled) names.push_back(ChannelName(c, "feishu"));
    if (s.discordEnabled) names.push_back(ChannelName(c, "discord"));
    if (s.telegramEnabled) names.push_back(ChannelName(c, "telegram"));
    if (s.customEnabled) names.push_back(ChannelName(c, "custom"));
    return names;
}

std::string JoinNames(const std::vector<std::string>& items, std::string_view sep) {
    std::string out;
    for (std::size_t i = 0; i < items.size(); ++i) {
        if (i > 0) out += sep;
        out += items[i];
    }
    return out;
}

void LoadSpeciesTable(Context& c) {
    c.speciesById.clear();
    c.speciesByName.clear();
    c.speciesByFamily.clear();
    std::error_code ec;
    if (c.routeSpeciesTsvPath.empty() || !std::filesystem::exists(c.routeSpeciesTsvPath, ec)) return;
    std::ifstream in(c.routeSpeciesTsvPath, std::ios::binary);
    if (!in) return;
    std::string line;
    while (std::getline(in, line)) {
        if (!line.empty() && line.back() == '\r') line.pop_back();
        if (line.empty()) continue;
        std::vector<std::string> cols;
        std::size_t start = 0;
        while (start <= line.size()) {
            const auto tab = line.find('\t', start);
            if (tab == std::string::npos) {
                cols.push_back(line.substr(start));
                break;
            }
            cols.push_back(line.substr(start, tab - start));
            start = tab + 1;
        }
        // Columns: scene, kind, x, y, z, petId, familyId, elements, zhName, jaName, lineId
        if (cols.size() < 10) continue;
        try {
            const auto petId = static_cast<std::uint32_t>(std::stoul(cols[5]));
            const int familyId = std::stoi(cols[6]);
            if (petId == 0) continue;
            std::uint32_t kindMask = 0;
            if (cols[1] == "w") kindMask = 1u;
            else if (cols[1] == "f") kindMask = 2u;
            else if (cols[1] == "r") kindMask = 4u;
            else if (cols[1] == "b") kindMask = 8u;
            std::set<int> elements;
            std::size_t elementStart = 0;
            while (elementStart <= cols[7].size()) {
                const auto comma = cols[7].find(',', elementStart);
                const auto token = cols[7].substr(elementStart, comma == std::string::npos ? std::string::npos : comma - elementStart);
                try { if (!token.empty()) elements.insert(std::stoi(token)); } catch (...) {}
                if (comma == std::string::npos) break;
                elementStart = comma + 1;
            }
            const int lineId = cols.size() >= 11 ? std::stoi(cols[10]) : 0;
            if (kindMask == 0) continue;
            const capture_notify::SpeciesRouteRow routeRow{familyId, lineId, kindMask, std::move(elements)};
            if (auto existing = c.speciesById.find(petId); existing != c.speciesById.end()) {
                capture_notify::AddRouteRow(existing->second, routeRow);
                continue;
            }
            SpeciesMeta meta{petId, familyId, lineId, 0, {}, Trim(cols[8]), Trim(cols[9]), {}};
            capture_notify::AddRouteRow(meta, routeRow);
            if (!meta.zhName.empty()) c.speciesByName[meta.zhName].push_back(petId);
            if (!meta.jaName.empty()) c.speciesByName[meta.jaName].push_back(petId);
            if (familyId > 0) c.speciesByFamily[familyId].push_back(petId);
            c.speciesById.emplace(petId, std::move(meta));
        } catch (...) {}
    }
}

void SyncRouteFilter(Context& c, bool force = false) {
    std::error_code ec;
    std::filesystem::path cfgPath;
    if (!c.routeConfigPath.empty() && std::filesystem::exists(c.routeConfigPath, ec)) {
        cfgPath = c.routeConfigPath;
    } else if (!c.routeConfigFallbackPath.empty() && std::filesystem::exists(c.routeConfigFallbackPath, ec)) {
        cfgPath = c.routeConfigFallbackPath;
    } else {
        std::scoped_lock guard(c.lock);
        c.routeFilter = {};
        c.hasRouteMtime = false;
        return;
    }

    const auto mtime = std::filesystem::last_write_time(cfgPath, ec);
    if (!force && !ec && c.hasRouteMtime && mtime == c.lastRouteMtime) return;

    try {
        std::ifstream in(cfgPath, std::ios::binary);
        if (!in) return;
        const Json root = Json::parse(in);
        const Json& data = (root.is_object() && root.contains("data") && root["data"].is_object()) ? root["data"] : root;

        RouteFilterState next;
        next.configFound = true;
        std::set<std::string> seenDisplay;

        auto addPetId = [&](std::uint32_t pid) {
            if (pid == 0) return;
            next.allowedPetIds.insert(pid);
            if (auto it = c.speciesById.find(pid); it != c.speciesById.end()) {
                if (!it->second.zhName.empty()) {
                    next.allowedNames.insert(it->second.zhName);
                    if (seenDisplay.insert(it->second.zhName).second) next.displayNames.push_back(it->second.zhName);
                }
                if (!it->second.jaName.empty()) {
                    next.allowedNames.insert(it->second.jaName);
                    if (it->second.zhName.empty() && seenDisplay.insert(it->second.jaName).second) {
                        next.displayNames.push_back(it->second.jaName);
                    }
                }
            }
        };

        auto addName = [&](const std::string& raw) {
            const std::string name = Trim(raw);
            if (name.empty()) return;
            next.allowedNames.insert(name);
            std::string_view digits = name;
            if (digits.starts_with('#')) digits.remove_prefix(1);
            std::int32_t id{};
            const auto [end, ecId] = std::from_chars(digits.data(), digits.data() + digits.size(), id);
            if (ecId == std::errc{} && end == digits.data() + digits.size() && id > 0)
                next.allowedPetIds.insert(static_cast<std::uint32_t>(id));
            if (auto it = c.speciesByName.find(name); it != c.speciesByName.end()) {
                for (std::uint32_t pid : it->second) addPetId(pid);
            } else if (seenDisplay.insert(name).second) {
                next.displayNames.push_back(name);
            }
        };

        bool hasExplicitList = false;
        for (const char* key : {"targets", "killTargets"}) {
            if (data.contains(key) && data[key].is_array()) {
                for (const auto& item : data[key]) {
                    if (item.is_string()) {
                        const std::string val = Trim(item.get<std::string>());
                        if (!val.empty()) {
                            hasExplicitList = true;
                            addName(val);
                        }
                    }
                }
            }
        }

        next.explicitList = hasExplicitList;
        if (!hasExplicitList) {
            const int routeMode = data.value("routeMode", 0);
            const int routeElement = data.value("routeElement", 1);
            const std::uint32_t routeKinds = static_cast<std::uint32_t>(std::max(0, data.value("routeKinds", 7)));
            const bool byLine = data.value("routeLine", 1) != 0;
            std::set<int> selectedFamilies;
            if (data.contains("routeFamilies") && data["routeFamilies"].is_array()) {
                for (const auto& fid : data["routeFamilies"])
                    if (fid.is_number_integer()) selectedFamilies.insert(fid.get<int>());
            }
            if (selectedFamilies.empty() && data.contains("routeFamily") && data["routeFamily"].is_number_integer()) {
                const int fid = data["routeFamily"].get<int>();
                if (fid > 0) selectedFamilies.insert(fid);
            }
            for (const auto& [pid, meta] : c.speciesById) {
                if (routeMode != 0 && routeMode != 1 && routeMode != 2) continue;
                const bool selected = capture_notify::MatchesRoute(meta, routeMode, routeElement,
                    routeKinds, byLine, selectedFamilies);
                if (!selected) continue;
                addPetId(pid);
            }
            next.observed = {routeMode, routeElement, routeKinds, byLine, std::move(selectedFamilies)};
        }

        if (!ec) {
            c.lastRouteMtime = mtime;
            c.hasRouteMtime = true;
        }
        {
            std::scoped_lock guard(c.lock);
            c.routeFilter = std::move(next);
        }
    } catch (...) {}
}

bool MatchesRouteList(Context& c, std::uint32_t petId, const std::string& name) {
    std::scoped_lock guard(c.lock);
    const auto& rf = c.routeFilter;
    if (petId > 0 && rf.allowedPetIds.contains(petId)) return true;
    if (petId > 0) {
        if (const auto it = c.observedSpecies.find(petId); it != c.observedSpecies.end()) {
            if (rf.explicitList && rf.allowedNames.contains(it->second.name)) return true;
            if (!c.speciesById.contains(petId) && rf.observed.Matches(it->second)) return true;
        }
        // A translated homonym must not bypass a different species' route.
        if (!rf.explicitList) return false;
    }
    const std::string trimmed = Trim(name);
    if (!trimmed.empty() && rf.allowedNames.contains(trimmed)) return true;
    return false;
}

// ---------------------------------------------------------------------------
// Runtime log monitor: logs/cabbird-runtime.jsonl
// ---------------------------------------------------------------------------
void RunSignal(Context& c, const Json& entry, std::string_view signal, Clock::time_point now) {
    const auto actor = entry.find("plugin_id");
    if (actor == entry.end() || *actor != "sakuya.route-capture" ||
        entry.value("pid", std::uint64_t{}) != GetCurrentProcessId() ||
        !entry.value("sequence", std::uint64_t{})) return;
    const auto owner = entry.value("plugin_generation", std::uint64_t{});
    const auto origin = entry.find("session_id");
    if (!owner || origin == entry.end() || !origin->is_string()) return;
    const auto& session = origin->get_ref<const std::string&>();
    if (session.empty() || session.size() > 256) return;
    std::scoped_lock guard(c.lock);
    if (!c.running || !c.settings.enabled || !c.settings.notifyStall) return;
    if (signal == "stopped" || signal == "paused") {
        c.stall.Reset();
        return;
    }
    if (!signal.starts_with("active ")) return;
    signal.remove_prefix(7);
    const char* end = signal.data() + signal.size();
    std::int64_t sent{}, progress{};
    auto t = std::from_chars(signal.data(), end, sent);
    if (t.ec != std::errc{} || t.ptr == end || *t.ptr != ' ') return;
    auto p = std::from_chars(t.ptr + 1, end, progress);
    const auto current = std::chrono::duration_cast<std::chrono::milliseconds>(now.time_since_epoch()).count();
    if (p.ec != std::errc{} || p.ptr != end || progress <= 0 || progress > sent ||
        sent > current || current - sent > 5000) return;
    c.stall.Active(session, owner, Clock::time_point{std::chrono::milliseconds(sent)},
                   Clock::time_point{std::chrono::milliseconds(progress)});
}

void HandleLogLine(Context& c, const Json& entry, const Settings& s, Clock::time_point now = Clock::now()) {
    if (!s.enabled || !entry.is_object()) return;
    // Legacy hosts omitted this field. Never settle a receipt from a different plugin.
    if (const auto owner = entry.find("plugin_id"); owner != entry.end()) {
        if (!owner->is_string()) return;
        const auto& id = owner->get_ref<const std::string&>();
        if (!id.empty() && id != "sakuya.route-capture" && id != "azur.route-capture") return;
    }
    const auto messageIt = entry.find("message");
    if (messageIt == entry.end() || !messageIt->is_string()) return;
    const std::string& message = messageIt->get_ref<const std::string&>();
    constexpr std::string_view run = "RouteCapture: capture.run.v1 ";
    if (message.starts_with(run)) {
        if (s.notifyStall) RunSignal(c, entry, std::string_view(message).substr(run.size()), now);
        return;
    }
    constexpr std::string_view marker = "capture.result.v1 ";
    const auto pos = message.find(marker);
    if (pos != std::string::npos) {
        if (!s.notifyCapture) return;
        const auto event = Json::parse(message.substr(pos + marker.size()), nullptr, false);
        if (!event.is_object()) return;
        const auto pet = event.value("pet", std::uint32_t{});
        const auto uuid = event.value("uuid", std::uint64_t{});
        const auto type = event.value("special", 0);
        if (!pet || !uuid) return;
        {
            std::scoped_lock guard(c.lock);
            if (!c.receipts.Settle(pet, uuid, Clock::now())) return;
        }
        if (type <= 0) return;
        auto label = event.value("name", std::string{});
        if (label.empty()) {
            std::scoped_lock guard(c.lock);
            if (auto it = c.observedSpecies.find(pet); it != c.observedSpecies.end()) label = it->second.name;
            if (label.empty()) label = "#" + std::to_string(pet);
        }
        if (s.filterByRouteList && !MatchesRouteList(c, pet, label)) return;
        auto kind = SpecialLabel(c, type);
        if (kind.empty()) {
            const auto id = std::to_string(type);
            std::string_view ids[]{id};
            kind = c.text.Format("rarity.unknown", "Special({0}) ", ids);
        }
        std::string_view args[]{kind, label};
        EnqueueFresh(c, &Settings::notifyCapture, c.text.Format("push.caught", "Caught {0}{1}", args));
        return;
    }
    // Runtime log markers emitted by RouteCapture (UTF-8 escapes for zh-CN + English fallback).
    static constexpr const char* kSpecialZh = "\xE8\xAE\xB0\xE5\xBD\x95\xE7\x89\xB9\xE6\xAE\x8A\xE4\xB8\xAA\xE4\xBD\x93\xEF\xBC\x9A";
    static constexpr const char* kSpecialTw = "\xE8\xA8\x98\xE9\x8C\x84\xE7\x89\xB9\xE6\xAE\x8A\xE5\x80\x8B\xE9\xAB\x94\xEF\xBC\x9A";
    static constexpr const char* kFailZh = "\xE6\x8D\x95\xE6\x8D\x89\xE5\xA4\xB1\xE8\xB4\xA5\xEF\xBC\x9A";
    static constexpr const char* kFailTw = "\xE6\x8D\x95\xE6\x8D\x89\xE5\xA4\xB1\xE6\x95\x97\xEF\xBC\x9A";
    std::string name, detail;
    if (ExtractMarked(message, kSpecialZh, name, detail) || ExtractMarked(message, kSpecialTw, name, detail) ||
        ExtractMarked(message, "Recorded special:", name, detail)) {
        if (s.notifySpecial) {
            if (s.filterByRouteList && !MatchesRouteList(c, 0, name)) return;
            std::string_view args[]{detail, name};
            EnqueueFresh(c, &Settings::notifySpecial, c.text.Format("push.found", "Found {0}{1}", args));
        }
        return;
    }
    if (ExtractMarked(message, kFailZh, name, detail) || ExtractMarked(message, kFailTw, name, detail) ||
        ExtractMarked(message, "Capture failed:", name, detail)) {
        if (s.notifyFail) {
            if (s.filterByRouteList && !MatchesRouteList(c, 0, name)) return;
            if (detail.empty()) {
                std::string_view args[]{name};
                EnqueueFresh(c, &Settings::notifyFail, c.text.Format("push.failed", "Capture failed {0}", args));
            } else {
                std::string_view args[]{name, detail};
                EnqueueFresh(c, &Settings::notifyFail, c.text.Format("push.failed_detail", "Capture failed {0} ({1})", args));
            }
        }
    }
}

void SaveLogState(const Context& c) {
    if (c.statePath.empty()) return;
    try {
        // Resume at the last complete line. The in-memory tail is lost on unload.
        const Json state{{"offset", c.logOffset - c.logPartial.size()}, {"seq", c.logSeq}, {"session", c.logSession},
                         {"volumeSerial", c.logVolumeSerial}, {"fileIndex", c.logFileIndex}};
        std::ofstream out(c.statePath, std::ios::binary | std::ios::trunc);
        if (out) out << state.dump();
    } catch (...) {}
}

void LoadLogState(Context& c) {
    if (c.statePath.empty()) return;
    try {
        std::ifstream in(c.statePath, std::ios::binary);
        if (!in) return;
        const Json state = Json::parse(in);
        if (!state.is_object()) return;
        c.logOffset = state.value("offset", std::uint64_t{0});
        c.logSeq = state.value("seq", -1LL);
        c.logSession = state.value("session", std::string{});
        if (state.contains("volumeSerial") && state.contains("fileIndex")) {
            c.logVolumeSerial = state.value("volumeSerial", std::uint32_t{});
            c.logFileIndex = state.value("fileIndex", std::uint64_t{});
            c.logIdentityKnown = true;
        }
        c.logBaseline = true;
    } catch (...) {
        c.logBaseline = false;
    }
}

void PollLog(Context& c, const Settings& s, Clock::time_point now = Clock::now()) {
    try {
        HANDLE file = CreateFileW(c.logPath.c_str(), GENERIC_READ,
                                  FILE_SHARE_READ | FILE_SHARE_WRITE | FILE_SHARE_DELETE, nullptr, OPEN_EXISTING,
                                  FILE_ATTRIBUTE_NORMAL, nullptr);
        if (file == INVALID_HANDLE_VALUE) {
            c.logFound.store(false, std::memory_order_relaxed);
            return;
        }
        BY_HANDLE_FILE_INFORMATION info{};
        if (!GetFileInformationByHandle(file, &info)) {
            CloseHandle(file);
            c.logFound.store(false, std::memory_order_relaxed);
            return;
        }
        const std::uint64_t size = (static_cast<std::uint64_t>(info.nFileSizeHigh) << 32u) | info.nFileSizeLow;
        const std::uint64_t fileIndex = (static_cast<std::uint64_t>(info.nFileIndexHigh) << 32u) | info.nFileIndexLow;
        c.logFound.store(true, std::memory_order_relaxed);
        const bool replaced = c.logIdentityKnown &&
            (c.logVolumeSerial != info.dwVolumeSerialNumber || c.logFileIndex != fileIndex);
        if (replaced) {
            c.logOffset = 0;
            c.logSeq = -1;
            c.logSession.clear();
            c.logPartial.clear();
        } else if (size < c.logOffset) {
            // Read an in-place truncated log from its new beginning.
            c.logOffset = 0;
            c.logSeq = -1;
            c.logSession.clear();
            c.logPartial.clear();
        }
        c.logVolumeSerial = info.dwVolumeSerialNumber;
        c.logFileIndex = fileIndex;
        c.logIdentityKnown = true;
        if (!c.logBaseline) {
            c.logBaseline = true;
            c.logOffset = size;
            c.logSession.clear();
            c.logPartial.clear();
            CloseHandle(file);
            SaveLogState(c);
            return;
        }
        if (size <= c.logOffset) {
            CloseHandle(file);
            return;
        }
        const auto remaining = size - c.logOffset;
        const std::size_t toRead = static_cast<std::size_t>(std::min<std::uint64_t>(remaining, 4u << 20));
        std::string chunk(toRead, '\0');
        LARGE_INTEGER position{};
        position.QuadPart = static_cast<LONGLONG>(c.logOffset);
        DWORD bytesRead{};
        if (!SetFilePointerEx(file, position, nullptr, FILE_BEGIN) ||
            !ReadFile(file, chunk.data(), static_cast<DWORD>(toRead), &bytesRead, nullptr)) {
            CloseHandle(file);
            return;
        }
        CloseHandle(file);
        chunk.resize(bytesRead);
        if (chunk.empty()) return;
        c.logOffset += chunk.size();
        std::string data = std::move(c.logPartial);
        c.logPartial.clear();
        data.append(chunk);
        std::size_t start = 0;
        while (start < data.size()) {
            const auto end = data.find('\n', start);
            if (end == std::string::npos) break;
            std::string line = data.substr(start, end - start);
            start = end + 1;
            if (!line.empty() && line.back() == '\r') line.pop_back();
            if (line.empty()) continue;
            try {
                const auto entry = Json::parse(line);
                std::string session;
                if (entry.contains("session_id") && entry["session_id"].is_string())
                    session = entry["session_id"].get<std::string>();
                long long seq = -1;
                if (entry.contains("sequence") && entry["sequence"].is_number())
                    seq = entry["sequence"].get<long long>();
                if (!session.empty()) {
                    if (session != c.logSession) {
                        c.logSession = session;
                        c.logSeq = -1;
                    }
                } else if (seq >= 0 && seq < c.logSeq) {
                    c.logSeq = -1;
                }
                if (seq >= 0) {
                    if (seq <= c.logSeq) continue;
                    c.logSeq = seq;
                }
                HandleLogLine(c, entry, s, now);
            } catch (...) {}
        }
        if (start < data.size()) {
            std::string tail = data.substr(start);
            if (tail.size() > 65536) tail.clear();
            c.logPartial = std::move(tail);
        }
    } catch (...) {}
}

// ---------------------------------------------------------------------------
// Read-only game monitor (bestiary counts + nearby monster names / special types)
// ---------------------------------------------------------------------------
void ReadObservedSpecies(native::Runtime& r, Context& c, std::int32_t petId, PetInfo& info) {
    using namespace cabbird::plugins::world_hud;
    try {
        auto* row = TableRow(r, "Azur.Gameplay.Table.TDPetTable", "Azur.Gameplay.Table.TDPet", petId);
        if (!row || Get<std::int32_t>(r, row, "get_id") != petId) return;
        capture_notify::ObservedSpecies observed;
        try { observed.name = Trim(Name(r, row)); } catch (...) {}
        if (info.name.empty()) info.name = observed.name;
        if (observed.name.empty()) observed.name = info.name;
        try {
            observed.familyId = Get<std::int32_t>(r, row, "get_iconographyNum");
            const auto elements = CopyIds(r, Ref(r, row, "get_element", kIds));
            observed.elements.insert(elements.begin(), elements.end());
            info.catalogRead = !observed.name.empty() && observed.familyId > 0 && !elements.empty();
        } catch (...) {}
        std::scoped_lock guard(c.lock);
        c.observedSpecies.insert_or_assign(static_cast<std::uint32_t>(petId), std::move(observed));
    } catch (...) {}
}

void ScanEntities(native::Runtime& r, Context& c, const Settings& s, Clock::time_point now) {
    try {
        auto* list = r.Invoke(r.Method(native::kCaptureEntities, "GetAllMonsters",
            "System.Collections.Generic.List<Lens.Gameplay.Modules.BigWorld.EntityHandle>", {}, true));
        if (!list) return;
        auto* cls = r.Api().v1.il2cpp_object_get_class(list);
        const int count = r.Value<int>(r.Invoke(r.Method(cls, "get_Count", "System.Int32"), list));
        if (count <= 0) return;
        const std::size_t total = static_cast<std::size_t>(count);
        if (c.entityCursor >= total) c.entityCursor = 0;
        const std::size_t batch = std::min<std::size_t>(total, 180);
        int remainingLookups = 16;
        for (std::size_t step = 0; step < batch; ++step) {
            int index = static_cast<int>((c.entityCursor + step) % total);
            try {
                auto* handle = r.Invoke(r.Method(cls, "get_Item", native::kCaptureHandle, {"System.Int32"}), list,
                    {&index});
                if (!handle) continue;
                const auto creature = native::ReadCaptureCreature(r, handle);
                if (!creature || creature->petId <= 0) continue;
                const auto pet = static_cast<std::uint32_t>(creature->petId);
                auto& info = c.pets[pet];
                if (!creature->name.empty()) info.name = creature->name;
                info.nameSeen = now;
                if (!info.catalogRead && remainingLookups > 0 && now >= info.nextLookup &&
                    (info.name.empty() || !c.speciesById.contains(pet))) {
                    --remainingLookups;
                    info.nextLookup = now + std::chrono::seconds(5);
                    ReadObservedSpecies(r, c, creature->petId, info);
                }
                if (creature->specialType > 0 && creature->uuid != 0) {
                    const auto key = std::make_pair(static_cast<std::uint32_t>(creature->petId), creature->uuid);
                    const bool firstSeen = !c.specials.contains(key);
                    auto& sighting = c.specials[key];
                    sighting.petId = static_cast<std::uint32_t>(creature->petId);
                    sighting.seen = now;
                    if (!firstSeen && !sighting.waitingForCatalog) continue;
                    sighting.waitingForCatalog = false;
                    if (!s.notifySpecial) continue;
                    const auto label = info.name.empty() ? "#" + std::to_string(pet) : info.name;
                    if (s.filterByRouteList && !MatchesRouteList(c, pet, label)) {
                        sighting.waitingForCatalog = !info.catalogRead && !c.speciesById.contains(pet);
                        continue;
                    }
                    {
                        auto kind = SpecialLabel(c, creature->specialType);
                        if (kind.empty()) {
                            const auto idText = std::to_string(creature->specialType);
                            std::string_view idArgs[]{idText};
                            kind = c.text.Format("rarity.unknown", "Special({0}) ", idArgs);
                        }
                        std::string_view args[]{kind, label};
                        EnqueueFresh(c, &Settings::notifySpecial, c.text.Format("push.found", "Found {0}{1}", args));
                    }
                }
            } catch (...) {}
        }
        c.entityCursor = (c.entityCursor + batch) % total;
        if (c.pets.size() > 3000) {
            const auto cutoff = std::chrono::seconds(900);
            for (auto it = c.pets.begin(); it != c.pets.end();) {
                if (now - it->second.nameSeen > cutoff) it = c.pets.erase(it);
                else ++it;
            }
        }
        if (c.specials.size() > 3000) {
            const auto cutoff = std::chrono::seconds(900);
            for (auto it = c.specials.begin(); it != c.specials.end();) {
                if (now - it->second.seen > cutoff) it = c.specials.erase(it);
                else ++it;
            }
        }
    } catch (...) {}
}

void SetCatalogOwner(Context& c, std::uint64_t owner) {
    if (c.catalogOwner == owner) return;
    c.catalogOwner = owner;
    c.dex.clear();
    c.dexBaseline = false;
    c.entityCursor = 0;
    c.specials.clear();
    c.pets.clear();
    std::scoped_lock guard(c.lock);
    c.observedSpecies.clear();
    c.receipts = {};
    c.stall.Reset();
}

void ObserveCatalog(Context& c, const Settings& s, Clock::time_point now,
                    std::unordered_map<std::uint32_t, int> next) {
    if (!c.dexBaseline) {
        c.dex = std::move(next);
        c.dexBaseline = true;
        return;
    }
    // A transient missing row must not turn an old lifetime total into
    // fresh captures when that species is readable again.
    bool grew{};
    for (const auto& [pet, count] : next) {
        auto& observed = c.dex[pet];
        if (count <= observed) continue;
        grew = true;
        const int previous = std::exchange(observed, count);
        if (!s.enabled || !s.notifyCapture) continue;
        std::string name = "#" + std::to_string(pet);
        auto pit = c.pets.find(pet);
        if (pit != c.pets.end() && !pit->second.name.empty() && now - pit->second.nameSeen < std::chrono::seconds(900))
            name = pit->second.name;
        const bool nearby = std::any_of(c.specials.begin(), c.specials.end(), [&](const auto& entry) {
            return entry.second.petId == pet && now - entry.second.seen <= std::chrono::seconds(120);
        });
        std::scoped_lock guard(c.lock);
        c.receipts.Increase(pet, count - previous, nearby ? name : std::string{}, now);
    }
    std::uint64_t alert{};
    {
        std::scoped_lock guard(c.lock);
        if (!c.running || !c.catalogOwner || !c.settings.enabled || !c.settings.notifyStall) c.stall.Reset();
        else if (grew) c.stall.Activity(now);
        else if (!c.stall.notified && c.stall.Due(now)) {
            c.stall.notified = true;
            alert = c.stall.revision;
        }
    }
    if (alert) {
        Enqueue(c, {c.text.Text("push.stall", "Route Capture has made no progress for 30 minutes. Please check your game."),
                    false, {}, &Settings::notifyStall, alert});
        Log(c, CABBIRD_CORE_LOG_LEVEL_V1_WARNING, c.text.Text("log.stall_triggered",
            "CaptureNotify: queued one alert after 30 minutes without Route Capture progress"));
    }
}

void ReadDex(native::Runtime& r, Context& c, const Settings& s, Clock::time_point now) {
    xlua::Values v(r);
    auto* store = v.GetGlobal("L_CatalogStore");
    if (!store) throw std::runtime_error("L_CatalogStore is unavailable");
    auto* data = v.Get(store, "data");
    if (!data) data = v.Get(store, "m_data");
    if (!data && v.IsFunction(v.Get(store, "getData"))) {
        auto values = v.CallMethod(store, "getData");
        if (!values.empty()) data = values.front();
    }
    auto* map = data ? v.Get(data, "petCatalog") : nullptr;
    if (!v.IsTable(map) && v.IsFunction(v.Get(store, "getAllCatalog"))) {
        const auto catalog = v.CallMethod(store, "getAllCatalog");
        if (!catalog.empty() && v.IsTable(catalog.front()))
            map = v.Get(catalog.front(), "petCatalog");
    }
    if (!v.IsTable(map)) throw std::runtime_error("petCatalog is unavailable");

    std::unordered_map<std::uint32_t, int> next;
    for (auto* key : v.Keys(map)) {
        try {
            std::uint64_t pet = 0;
            if (v.Type(key) == "System.String") {
                const auto text = v.Text(key, "");
                const auto parsed = std::from_chars(text.data(), text.data() + text.size(), pet);
                if (parsed.ec != std::errc{} || parsed.ptr != text.data() + text.size()) continue;
            } else pet = v.Integer(key);
            if (pet == 0 || pet > 0x7fffffffULL) continue;
            auto* entry = v.Get(map, key);
            if (!entry) continue;
            if (v.IsTable(entry)) {
                auto* count = v.Get(entry, "obtainCount");
                if (!count) count = v.Get(entry, "obtain_count");
                if (!count) continue;
                entry = count;
            }
            const auto count = v.Integer(entry);
            if (count <= 0x7fffffffULL) next[static_cast<std::uint32_t>(pet)] = static_cast<int>(count);
        } catch (...) {}
    }
    if (next.empty()) throw std::runtime_error("petCatalog is empty");

    ObserveCatalog(c, s, now, std::move(next));
}

CabbirdStatusV1 CABBIRD_CALL Tick(void* raw, const CabbirdIl2CppApiV2* api) noexcept {
    auto& c = *static_cast<Context*>(raw);
    try {
        if (!api || api->struct_size < sizeof(*api) || api->api_version != 2)
            return Status(CABBIRD_STATUS_V1_UNAVAILABLE);
        Settings s;
        bool watching{};
        {
            std::scoped_lock guard(c.lock);
            s = c.settings;
            watching = s.notifyStall && c.stall.generation;
        }
        const auto now = Clock::now();
        native::Runtime r(*api, &c.cache);
        ++c.pollTick;
        if (s.notifyCapture || s.notifySpecial || s.notifyStall) {
            constexpr auto managerType = "Azur.Gameplay.PlayerModule.PlayerManager";
            auto* manager = r.Invoke(r.Method(native::kCaptureWorld, "get_playerMgr", managerType, {}, true));
            const auto owner = manager ? r.Value<std::uint64_t>(
                r.Invoke(r.Method(managerType, "get_myDisplayPlayerId", "System.UInt64"), manager)) : 0;
            SetCatalogOwner(c, owner);
            if (owner) {
                if (s.notifySpecial || s.notifyCapture) ScanEntities(r, c, s, now);
                if ((s.notifyCapture || watching) && (!c.dexBaseline || (c.pollTick % 2) == 0))
                    ReadDex(r, c, s, now);
            }
        }
        {
            std::scoped_lock guard(c.lock);
            c.monitorError.clear();
        }
        return Ok();
    } catch (const std::exception& error) {
        {
            std::scoped_lock guard(c.lock);
            c.monitorError = error.what();
        }
        return Status(CABBIRD_STATUS_V1_UNAVAILABLE);
    } catch (...) {
        {
            std::scoped_lock guard(c.lock);
            c.monitorError = c.text.Text("error.dex_read", "Failed to read bestiary");
        }
        return Status(CABBIRD_STATUS_V1_FAILED);
    }
}

// ---------------------------------------------------------------------------
// Multi-platform background sender thread
// ---------------------------------------------------------------------------
void RecordHistory(Context& c, const std::string& stamp, bool ok, const std::string& summary,
                   const std::string& errorText) {
    std::scoped_lock guard(c.lock);
    if (ok) {
        c.lastSuccess = stamp + " " + summary;
        if (errorText.empty()) c.lastError.clear();
        else c.lastError = errorText;
    } else {
        c.lastError = errorText;
    }
    c.history.push_front(HistoryEntry{stamp, ok, ok ? summary : errorText});
    while (c.history.size() > 8) c.history.pop_back();
}

bool SendOneChannel(const Context& c, const Settings& s, const std::string& ch, const std::string& title,
                    const std::string& body, std::string& labelOut, std::string& error, std::stop_token stop = {}) {
    labelOut = ChannelName(c, ch);
    capture_notify::smtp::CancelToken mailCancel;
    capture_notify::http::CancelToken webCancel;
    std::stop_callback cancel(stop, [&]() noexcept {
        mailCancel.Cancel();
        webCancel.Cancel();
    });
    if (ch == "smtp") {
        const std::string sender = Trim(s.sender);
        const std::string auth = Trim(s.authCode);
        const std::string recipient = Trim(s.recipient);
        if (sender.empty() || auth.empty()) {
            error = c.text.Text("error.smtp_missing", "Sender or authorization code is empty");
            return false;
        }
        capture_notify::smtp::Mail mail;
        mail.host = Trim(s.smtpHost).empty() ? "smtp.qq.com" : Trim(s.smtpHost);
        mail.port = static_cast<std::uint16_t>(s.smtpPort >= 1 && s.smtpPort <= 65535 ? s.smtpPort : 465);
        mail.user = sender;
        mail.password = auth;
        mail.from = sender;
        mail.to = recipient.empty() ? sender : recipient;
        mail.subject = title;
        mail.body = body;
        return capture_notify::smtp::SendMail(mail, error, &mailCancel);
    }
    if (ch == "serverchan") {
        const std::string key = Trim(s.serverChanKey);
        if (key.empty()) {
            error = c.text.Text("error.key_missing", "SendKey is empty");
            return false;
        }
        return capture_notify::http::SendServerChan(key, title, body, error, &webCancel);
    }
    if (ch == "pushplus") {
        const std::string token = Trim(s.pushPlusToken);
        if (token.empty()) {
            error = c.text.Text("error.token_missing", "Token is empty");
            return false;
        }
        return capture_notify::http::SendPushPlus(token, Trim(s.pushPlusTopic), title, body, error, "https://www.pushplus.plus/send", &webCancel);
    }
    if (ch == "bark") {
        const std::string url = Trim(s.barkUrl);
        if (url.empty()) {
            error = c.text.Text("error.bark_missing", "Bark URL or device key is empty");
            return false;
        }
        return capture_notify::http::SendBark(url, Trim(s.barkGroup), Trim(s.barkSound), title, body, error, &webCancel);
    }
    if (ch == "wecom") {
        const std::string url = Trim(s.weComWebhook);
        if (url.empty()) {
            error = c.text.Text("error.webhook_missing", "Webhook URL is empty");
            return false;
        }
        return capture_notify::http::SendWeCom(url, title, body, error, &webCancel);
    }
    if (ch == "dingtalk") {
        const std::string url = Trim(s.dingTalkWebhook);
        if (url.empty()) {
            error = c.text.Text("error.webhook_missing", "Webhook URL is empty");
            return false;
        }
        return capture_notify::http::SendDingTalk(url, title, body, error, &webCancel);
    }
    if (ch == "feishu") {
        const std::string url = Trim(s.feishuWebhook);
        if (url.empty()) {
            error = c.text.Text("error.webhook_missing", "Webhook URL is empty");
            return false;
        }
        return capture_notify::http::SendFeishu(url, title, body, error, &webCancel);
    }
    if (ch == "discord") {
        const std::string url = Trim(s.discordWebhook);
        if (url.empty()) {
            error = c.text.Text("error.webhook_missing", "Webhook URL is empty");
            return false;
        }
        return capture_notify::http::SendDiscord(url, title, body, error, &webCancel);
    }
    if (ch == "telegram") {
        const std::string token = Trim(s.telegramToken);
        const std::string chat = Trim(s.telegramChatId);
        if (token.empty() || chat.empty()) {
            error = c.text.Text("error.tg_missing", "Bot token or Chat ID is empty");
            return false;
        }
        return capture_notify::http::SendTelegram(Trim(s.telegramApi), token, chat, title, body, error, &webCancel);
    }
    if (ch == "custom") {
        const std::string url = Trim(s.customWebhook);
        if (url.empty()) {
            error = c.text.Text("error.webhook_missing", "Webhook URL is empty");
            return false;
        }
        return capture_notify::http::SendCustomWebhook(url, title, body, error, &webCancel);
    }
    error = "Unknown channel";
    return false;
}

// Caller holds queueLock. Keep consecutive ordinary notifications together
// but isolate each test, including two clicks using different drafts.
std::deque<Outgoing> TakeBatch(std::deque<Outgoing>& queue) {
    std::deque<Outgoing> batch;
    while (!queue.empty() && (batch.empty() || (!queue.front().test && !batch.front().test))) {
        batch.push_back(std::move(queue.front()));
        queue.pop_front();
    }
    return batch;
}

void WorkerBody(Context* ctx) {
    auto& c = *ctx;
    while (true) {
        std::deque<Outgoing> batch;
        std::size_t dropped{};
        {
            std::unique_lock lock(c.queueLock);
            c.queueCv.wait(lock, [&c] { return c.stopWorker.load() || !c.queue.empty(); });
            if (c.stopWorker.load() && c.queue.empty()) return;
            const bool immediate = !c.queue.empty() && c.queue.front().test;
            if (!immediate) {
                c.queueCv.wait_for(lock, std::chrono::milliseconds(800), [&c] {
                    return c.stopWorker.load() ||
                        std::any_of(c.queue.begin(), c.queue.end(), [](const auto& v) { return v.test; });
                });
            }
            batch = TakeBatch(c.queue);
            dropped = std::exchange(c.droppedMessages, 0);
        }
        if (batch.empty() || c.stopWorker.load()) continue;
        if (dropped) {
            Log(c, CABBIRD_CORE_LOG_LEVEL_V1_WARNING,
                "CaptureNotify: send queue full, dropped " + std::to_string(dropped) + " oldest message(s)");
        }

        Settings s;
        if (batch.front().test) {
            if (!batch.front().testSettings) continue;
            s = *batch.front().testSettings;
        } else {
            std::scoped_lock guard(c.lock);
            s = c.settings;
        }

        std::vector<Outgoing> singleTests;
        std::vector<std::string> broadcastLines;
        bool broadcastHasTest = false;
        std::uint16_t events{};
        for (auto& item : batch) {
            if (item.toggle && (!s.enabled || !(s.*item.toggle))) continue;
            if (item.stallRevision) {
                std::scoped_lock guard(c.lock);
                if (!c.running || !c.settings.enabled || !c.settings.notifyStall ||
                    item.stallRevision != c.stall.revision || !c.stall.Due(Clock::now())) continue;
            }
            if (!item.targetChannel.empty()) {
                singleTests.push_back(std::move(item));
            } else {
                if (item.test) broadcastHasTest = true;
                else if (item.toggle == &Settings::notifySpecial) events |= 2;
                else if (item.toggle == &Settings::notifyCapture) events |= 4;
                else if (item.toggle == &Settings::notifyStall) events |= 8;
                else if (item.toggle == &Settings::notifyFail) events |= 16;
                broadcastLines.push_back(std::move(item.text));
            }
        }

        const std::string stamp = ClockText();
        const std::string sep = c.text.Text("common.sep", ", ");

        for (const auto& testItem : singleTests) {
            if (c.stopWorker.load()) return;
            std::string label, err;
            const std::string title = c.text.Text("push.test_title", "Capture Notify Test");
            const std::string body = "[" + stamp + "] " + testItem.text;
            if (SendOneChannel(c, s, testItem.targetChannel, title, body, label, err, c.sendStop.get_token())) {
                std::string_view args[]{label};
                const auto msg = c.text.Format("status.test_ok", "Test sent: {0}", args);
                RecordHistory(c, stamp, true, msg, {});
                Log(c, CABBIRD_CORE_LOG_LEVEL_V1_INFO, "CaptureNotify: " + msg);
            } else {
                std::string_view args[]{label, err};
                const auto msg = c.text.Format("status.test_fail", "Test failed ({0}): {1}", args);
                RecordHistory(c, stamp, false, {}, msg);
                Log(c, CABBIRD_CORE_LOG_LEVEL_V1_WARNING, "CaptureNotify: " + msg);
            }
        }

        if (broadcastLines.empty()) continue;

        std::vector<std::string> channels;
        if (s.smtpEnabled) channels.push_back("smtp");
        if (s.serverChanEnabled) channels.push_back("serverchan");
        if (s.pushPlusEnabled) channels.push_back("pushplus");
        if (s.barkEnabled) channels.push_back("bark");
        if (s.weComEnabled) channels.push_back("wecom");
        if (s.dingTalkEnabled) channels.push_back("dingtalk");
        if (s.feishuEnabled) channels.push_back("feishu");
        if (s.discordEnabled) channels.push_back("discord");
        if (s.telegramEnabled) channels.push_back("telegram");
        if (s.customEnabled) channels.push_back("custom");

        if (channels.empty()) {
            const auto msg = c.text.Text("error.no_channel", "No push channel is enabled");
            RecordHistory(c, stamp, false, {}, msg);
            Log(c, CABBIRD_CORE_LOG_LEVEL_V1_WARNING, "CaptureNotify: " + msg);
            continue;
        }

        std::string body;
        for (const auto& line : broadcastLines) body += "[" + stamp + "] " + line + "\n";
        std::string title;
        if (broadcastHasTest && broadcastLines.size() == 1) {
            title = c.text.Text("push.test_title", "Capture Notify Test");
        } else if (broadcastLines.size() == 1) {
            title = broadcastLines.front();
        } else {
            const auto countText = std::to_string(broadcastLines.size());
            std::string_view args[]{broadcastLines.back(), countText};
            title = c.text.Format("push.multi_title", "{0} ({1} items)", args);
        }

        struct ChannelResult {
            bool ok{};
            std::string label;
            std::string error;
        };
        std::vector<std::future<ChannelResult>> pending;
        pending.reserve(channels.size());
        struct CancelOnFailure {
            Context& context;
            int exceptions{std::uncaught_exceptions()};
            ~CancelOnFailure() {
                if (std::uncaught_exceptions() > exceptions) context.sendStop.request_stop();
            }
        } cancelOnFailure{c};
        for (const auto& ch : channels) {
            if (c.stopWorker.load()) return;
            pending.push_back(std::async(std::launch::async, [&c, &s, &title, &body, ch] {
                ChannelResult result;
                result.ok = SendOneChannel(c, s, ch, title, body, result.label, result.error, c.sendStop.get_token());
                return result;
            }));
        }
        std::vector<std::string> okChannels;
        std::vector<std::string> failDetails;
        for (auto& task : pending) {
            const auto result = task.get();
            if (result.ok) okChannels.push_back(result.label);
            else failDetails.push_back(result.label + "(" + result.error + ")");
        }

        if (!okChannels.empty()) {
            // Do not count channel tests, queued messages or failed sends.
            if (events) cabbird::plugins::usage::Used(1 | events);
            const auto lineCount = std::to_string(broadcastLines.size());
            const auto okList = JoinNames(okChannels, sep);
            const auto okCount = std::to_string(okChannels.size());
            const auto totalCount = std::to_string(channels.size());
            std::string_view args[]{lineCount, okList, okCount, totalCount};
            const auto summary = c.text.Format("status.sent_summary", "Sent {0} -> {1} ({2}/{3})", args);
            std::string partialErr;
            if (!failDetails.empty()) {
                const auto fails = JoinNames(failDetails, "; ");
                std::string_view fargs[]{fails};
                partialErr = c.text.Format("status.partial_fail", "Partial failure: {0}", fargs);
            }
            RecordHistory(c, stamp, true, summary, partialErr);
            Log(c, CABBIRD_CORE_LOG_LEVEL_V1_INFO, "CaptureNotify: " + summary);
            if (!partialErr.empty()) Log(c, CABBIRD_CORE_LOG_LEVEL_V1_WARNING, "CaptureNotify: " + partialErr);
        } else {
            const auto fails = JoinNames(failDetails, "; ");
            std::string_view fargs[]{fails};
            const auto allErr = c.text.Format("status.all_fail", "All channels failed: {0}", fargs);
            RecordHistory(c, stamp, false, {}, allErr);
            Log(c, CABBIRD_CORE_LOG_LEVEL_V1_WARNING, "CaptureNotify: " + allErr);
        }
    }
}

void MonitorBody(Context* ctx) {
    auto& c = *ctx;
    auto nextRouteSync = Clock::now();
    auto nextLogPoll = Clock::now();
    while (true) {
        {
            std::unique_lock lock(c.monitorLock);
            if (c.monitorCv.wait_for(lock, std::chrono::milliseconds(100), [&c] { return c.stopMonitor; })) return;
        }
        const auto now = Clock::now();
        Settings s;
        {
            std::scoped_lock guard(c.lock);
            s = c.settings;
        }
        if (now >= nextRouteSync) {
            nextRouteSync = now + std::chrono::seconds(2);
            SyncRouteFilter(c);
        }
        if (now >= nextLogPoll) {
            nextLogPoll = now + std::chrono::milliseconds(500);
            const auto oldOffset = c.logOffset;
            const auto oldSeq = c.logSeq;
            const auto oldSession = c.logSession;
            const auto oldVolume = c.logVolumeSerial;
            const auto oldIndex = c.logFileIndex;
            PollLog(c, s);
            if (c.logOffset != oldOffset || c.logSeq != oldSeq || c.logSession != oldSession ||
                c.logVolumeSerial != oldVolume || c.logFileIndex != oldIndex)
                SaveLogState(c);
        }
    }
}

void WorkerLoop(Context* ctx) noexcept {
    try { WorkerBody(ctx); }
    catch (...) {
        ctx->stopWorker.store(true);
        ctx->sendStop.request_stop();
        try { std::scoped_lock guard(ctx->lock); ctx->lastError = ctx->workerFailure; } catch (...) {}
    }
}
void MonitorLoop(Context* ctx) noexcept {
    try { MonitorBody(ctx); }
    catch (...) {
        try { std::scoped_lock guard(ctx->lock); ctx->monitorError = ctx->monitorFailure; } catch (...) {}
    }
}

void StopWorker(Context& c) {
    c.sendStop.request_stop();
    {
        std::scoped_lock guard(c.queueLock);
        c.stopWorker = true;
    }
    c.queueCv.notify_all();
    if (c.worker.joinable()) c.worker.join();
    {
        std::scoped_lock guard(c.queueLock);
        c.stopWorker = false;
        c.queue.clear();
        c.droppedMessages = 0;
    }
}

void StopMonitor(Context& c) {
    {
        std::scoped_lock guard(c.monitorLock);
        c.stopMonitor = true;
    }
    c.monitorCv.notify_all();
    if (c.monitorWorker.joinable()) c.monitorWorker.join();
    {
        std::scoped_lock guard(c.monitorLock);
        c.stopMonitor = false;
    }
}

// ---------------------------------------------------------------------------
// UI Helpers
// ---------------------------------------------------------------------------
bool SupportsNotifyControls(const CabbirdUiServiceV1* ui) noexcept {
    // Required entries end at button_enabled. Tabs, inline layout and
    // hyperlinks are optional on earlier UI contracts.
    return ui && ui->struct_size >= offsetof(CabbirdUiServiceV1, button_enabled) + sizeof(ui->button_enabled) &&
           ui->text && ui->button && ui->checkbox && ui->separator && ui->input_uint32 &&
           ui->input_text && ui->button_enabled;
}

void TextWrapped(const CabbirdUiServiceV1* ui, std::string_view text) {
    if (ui->struct_size >= offsetof(CabbirdUiServiceV1, text_wrapped) + sizeof(ui->text_wrapped) && ui->text_wrapped) {
        ui->text_wrapped(ui->user, StringView(text));
    } else {
        ui->text(ui->user, StringView(text));
    }
}

void NextFullWidth(const CabbirdUiServiceV1* ui) {
    if (ui->struct_size >= offsetof(CabbirdUiServiceV1, set_next_item_width) + sizeof(ui->set_next_item_width) &&
        ui->set_next_item_width) {
        ui->set_next_item_width(ui->user, -1.0f);
    }
}

void Indent(const CabbirdUiServiceV1* ui, float x) {
    if (ui->struct_size >= offsetof(CabbirdUiServiceV1, set_cursor_pos_x) + sizeof(ui->set_cursor_pos_x) &&
        ui->set_cursor_pos_x) {
        ui->set_cursor_pos_x(ui->user, x);
    }
}

void SameLine(const CabbirdUiServiceV1* ui, float spacing = 8.0f) {
    if (ui->struct_size >= offsetof(CabbirdUiServiceV1, same_line) + sizeof(ui->same_line) && ui->same_line) {
        ui->same_line(ui->user, 0.0f, spacing);
    }
}

void LinkIfSupported(const CabbirdUiServiceV1* ui, std::string_view label, std::string_view url) {
    if (ui->struct_size >= offsetof(CabbirdUiServiceV1, text_link) + sizeof(ui->text_link) && ui->text_link) {
        ui->text_link(ui->user, StringView(label), StringView(url));
    }
}

bool ChannelHeader(const Context& c, const char* id, const std::string& title, bool enabled, bool open) {
    const auto badge = enabled ? c.text.Text("channel.state.on", "[ON]") : c.text.Text("channel.state.off", "[OFF]");
    std::string label = badge + " " + title + (open ? "   -###ch-" : "   +###ch-") + id;
    if (c.ui->struct_size >= offsetof(CabbirdUiServiceV1, button_selected) + sizeof(c.ui->button_selected) &&
        c.ui->button_selected) {
        if (c.ui->button_selected(c.ui->user, StringView(label), -1.0f, 0.0f, enabled ? 1 : 0, 1)) open = !open;
    } else {
        if (c.ui->button(c.ui->user, StringView(label), -1.0f, 0.0f)) open = !open;
    }
    return open;
}

template <std::size_t N>
void FillBuffer(std::array<char, N>& buf, const std::string& val) {
    buf.fill('\0');
    std::memcpy(buf.data(), val.c_str(), std::min(val.size(), N - 1));
}

template <std::size_t N>
void LabeledInput(const CabbirdUiServiceV1* ui, const std::string& caption, const char* id,
                  std::array<char, N>& buf, std::string& out, uint32_t flags = CABBIRD_UI_TEXT_INPUT_V1_NONE) {
    Indent(ui, 18.0f);
    TextWrapped(ui, caption);
    Indent(ui, 18.0f);
    NextFullWidth(ui);
    if (ui->input_text(ui->user, StringView(id), buf.data(), buf.size(), flags)) {
        out = buf.data();
    }
}

void QueueTest(Context& c, const Settings& draft, std::string channel, std::string text) {
    if (!Valid(draft)) {
        RecordHistory(c, ClockText(), false, {}, c.text.Text("error.invalid_settings",
            "Check the port and field lengths before testing."));
        return;
    }
    Outgoing test{std::move(text), true, std::move(channel)};
    test.testSettings = std::make_shared<const Settings>(draft);
    Enqueue(c, std::move(test));
}

void QueueSingleTest(Context& c, const Settings& draft, const char* channelId) {
    const auto name = ChannelName(c, channelId);
    std::string_view args[]{name};
    const auto body = c.text.Format("push.test_single_body", "Test notification from Capture Notify ({0})", args);
    QueueTest(c, draft, channelId, body);
}

// ---------------------------------------------------------------------------
// Host callbacks
// ---------------------------------------------------------------------------
void CABBIRD_CALL Update(void* raw, double) noexcept {
    auto& c = *static_cast<Context*>(raw);
    try {
        if (!c.running.load()) return;
        const auto now = Clock::now();
        Settings s;
        { std::scoped_lock guard(c.lock); s = c.settings; }
        if (s.enabled && c.il2cpp && now >= c.nextMonitor) {
            c.nextMonitor = now + std::chrono::milliseconds(1500);
            try {
                static_cast<void>(c.il2cpp->with_runtime_v2(c.il2cpp->user, Tick, &c));
            } catch (...) {}
        }
        std::vector<CaptureReceipts::Event> uncertain;
        {
            std::scoped_lock guard(c.lock);
            if (!s.enabled || !s.notifyCapture) c.receipts = {};
            else uncertain = c.receipts.Expire(now);
            if (!s.enabled || !s.notifyStall ||
                (c.stall.generation && now - c.stall.pulse > std::chrono::seconds(45))) c.stall.Reset();
            if (!s.enabled || !c.catalogOwner || (!s.notifyCapture && !c.stall.generation)) c.dexBaseline = false;
        }
        for (const auto& event : uncertain) {
            if (s.filterByRouteList && !MatchesRouteList(c, event.pet, event.name)) continue;
            std::string_view args[]{event.name};
            EnqueueFresh(c, &Settings::notifyCapture, c.text.Format("push.dex_only", "Catalog count increased for {0}, individual unconfirmed", args));
        }
        if (!s.enabled) c.specials.clear();
    } catch (...) {}
}

void DrawOverviewTab(Context& c, Settings& s, const std::vector<std::string>& enabledNames,
                     const std::string& lastSuccess, const std::string& lastError,
                     const std::string& monitorError, const std::deque<HistoryEntry>& history,
                     const RouteFilterState& routeFilter) {
    const auto* ui = c.ui;
    const auto sep = c.text.Text("common.sep", ", ");

    // 1. Master switch first, then recommended route-list rarity filter
    int enabled = s.enabled;
    const auto enabledLabel = c.text.Text("settings.enabled", "Enable Capture Notify") + "###cn-enabled";
    if (ui->checkbox(ui->user, StringView(enabledLabel), &enabled)) s.enabled = enabled;

    int vf = s.filterByRouteList;
    const auto filterLabel = c.text.Text("settings.filter_route", "Notify only for Route Capture targets") + "###cn-filter-route";
    if (ui->checkbox(ui->user, StringView(filterLabel), &vf)) s.filterByRouteList = vf;
    if (s.filterByRouteList) {
        Indent(ui, 18.0f);
        if (!routeFilter.configFound) {
            TextWrapped(ui, c.text.Text("filter.no_config", "Route Capture config not found"));
        } else if (routeFilter.displayNames.empty()) {
            TextWrapped(ui, c.text.Text("filter.empty", "Synced list is empty (0 species); select targets in Route Capture"));
        } else {
            const auto count = std::to_string(routeFilter.displayNames.size());
            const std::string_view args[]{count};
            const auto toggle = (c.showRouteNames ?
                c.text.Format("filter.hide", "Hide list ({0} species)", args) :
                c.text.Format("filter.show", "Show list ({0} species)", args)) + "###cn-route-names";
            if (ui->button(ui->user, StringView(toggle), 0, 0)) c.showRouteNames = !c.showRouteNames;
            if (c.showRouteNames) {
                const bool scroll = routeFilter.displayNames.size() > 8 && ui->begin_child && ui->end_child;
                if (!scroll || cabbird::plugins::BeginResponsiveList(ui, "cn-route-list", 1, 160.f))
                    TextWrapped(ui, JoinNames(routeFilter.displayNames, sep));
                if (scroll) ui->end_child(ui->user);
            }
        }
    }

    ui->separator(ui->user);

    std::string channels;
    if (enabledNames.empty()) {
        channels = c.text.Text("status.channels_none", "None, choose channels in the Channels tab");
    } else {
        const auto count = std::to_string(enabledNames.size());
        const auto names = JoinNames(enabledNames, sep);
        const std::string_view args[]{count, names};
        channels = c.text.Format("status.channels_some", "{0}: {1}", args);
    }
    const auto summary = [&](const std::string& label, const std::string& value) {
        const std::string_view args[]{label, value};
        TextWrapped(ui, c.text.Format("status.row", "{0}: {1}", args));
    };
    summary(c.text.Text("status.channels", "Active channels"), channels);
    if (!c.logFound.load(std::memory_order_relaxed))
        summary(c.text.Text("status.log", "Runtime log"), c.text.Text("status.log_missing", "Log file not found"));
    if (s.enabled && !monitorError.empty())
        summary(c.text.Text("status.monitor", "Bestiary monitor"), monitorError);

    ui->separator(ui->user);
    const auto evHeader = c.text.Text("settings.events", "Push events");
    ui->text(ui->user, StringView(evHeader));
    int v1 = s.notifySpecial;
    const auto evSpecial = c.text.Text("settings.notify_special", "Special sighted (Color / Flash / Star)") + "###cn-ev-special";
    if (ui->checkbox(ui->user, StringView(evSpecial), &v1)) s.notifySpecial = v1;
    int v2 = s.notifyCapture;
    const auto evCapture = c.text.Text("settings.notify_capture", "Special captured (ordinary captures ignored)") + "###cn-ev-capture";
    if (ui->checkbox(ui->user, StringView(evCapture), &v2)) s.notifyCapture = v2;
    int stall = s.notifyStall;
    const auto stallLabel = c.text.Text("settings.notify_stall", "Alert after 30 min without progress") + "###cn-ev-stall";
    if (ui->checkbox(ui->user, StringView(stallLabel), &stall)) s.notifyStall = stall;
    if (s.notifyStall)
        TextWrapped(ui, c.text.Text("settings.stall_hint", "One alert after 30 min without kills, successful captures or catalog growth. Progress or a pause resets the timer."));
    int v3 = s.notifyFail;
    const auto evFail = c.text.Text("settings.notify_fail", "Capture failed") + "###cn-ev-fail";
    if (ui->checkbox(ui->user, StringView(evFail), &v3)) s.notifyFail = v3;

    ui->separator(ui->user);
    if (enabledNames.empty()) c.confirmAll = false;
    if (!c.confirmAll) {
        const auto testAllLabel = c.text.Text("button.test_all", "Test all enabled channels") + "###cn-test-all";
        if (ui->button_enabled(ui->user, StringView(testAllLabel), -1.0f, 0, enabledNames.empty() ? 0 : 1))
            c.confirmAll = true;
    } else {
        const std::string_view args[]{channels};
        TextWrapped(ui, c.text.Format("test.confirm", "Send a test notification to these channels? {0}", args));
        if (ui->button(ui->user, StringView(c.text.Text("test.cancel", "Cancel") + "###cn-test-cancel"), 0, 0)) {
            c.confirmAll = false;
        } else if (ui->button(ui->user, StringView(c.text.Text("test.send", "Send test") + "###cn-test-send"), 0, 0)) {
            QueueTest(c, s, {}, c.text.Text("push.test_all_body", "Test notification from Capture Notify"));
            c.confirmAll = false;
        }
    }

    if (!lastSuccess.empty() || !lastError.empty()) {
        ui->separator(ui->user);
        if (!lastSuccess.empty()) {
            std::string_view args[]{lastSuccess};
            TextWrapped(ui, c.text.Format("status.last_ok", "Last sent: {0}", args));
        }
        if (!lastError.empty()) {
            std::string_view args[]{lastError};
            TextWrapped(ui, c.text.Format("status.last_err", "Last error: {0}", args));
        }
    }

    if (!history.empty()) {
        ui->separator(ui->user);
        const auto histHeader = c.text.Text("status.history_recent", "Recent pushes");
        ui->text(ui->user, StringView(histHeader));
        const auto okTag = c.text.Text("history.ok", "[OK]");
        const auto failTag = c.text.Text("history.fail", "[FAIL]");
        std::size_t shown = 0;
        for (const auto& item : history) {
            if (shown++ >= 5) break;
            TextWrapped(ui, "[" + item.stamp + "] " + (item.ok ? okTag : failTag) + " " + item.summary);
        }
    }
}

void DrawChannelsTab(Context& c, Settings& s, const std::vector<std::string>& enabledNames) {
    const auto* ui = c.ui;
    const auto sep = c.text.Text("common.sep", ", ");
    if (enabledNames.empty()) {
        TextWrapped(ui, c.text.Text("channels.none_hint", "Enable one or more channels below"));
    } else {
        const auto names = JoinNames(enabledNames, sep);
        std::string_view args[]{names};
        TextWrapped(ui, c.text.Format("channels.active_list", "Enabled: {0}", args));
    }
    ui->separator(ui->user);

    // 1. SMTP Mail
    c.expanded[0] = ChannelHeader(c, "smtp", c.text.Text("channel.smtp.title", "SMTP Mail (QQ / 163 / Gmail)"), s.smtpEnabled != 0, c.expanded[0]);
    if (c.expanded[0]) {
        Indent(ui, 18.0f);
        int en = s.smtpEnabled;
        const auto enLbl = c.text.Text("channel.enable", "Enable") + "###ch-smtp-en";
        if (ui->checkbox(ui->user, StringView(enLbl), &en)) s.smtpEnabled = en;
        Indent(ui, 18.0f);
        const auto preQq = c.text.Text("preset.qq", "QQ Mail") + "###pre-qq";
        if (ui->button(ui->user, StringView(preQq), 0.0f, 0.0f)) {
            s.smtpHost = "smtp.qq.com"; s.smtpPort = 465; FillBuffer(c.bufSmtpHost, s.smtpHost);
        }
        SameLine(ui);
        const auto pre163 = c.text.Text("preset.163", "163 Mail") + "###pre-163";
        if (ui->button(ui->user, StringView(pre163), 0.0f, 0.0f)) {
            s.smtpHost = "smtp.163.com"; s.smtpPort = 465; FillBuffer(c.bufSmtpHost, s.smtpHost);
        }
        SameLine(ui);
        const auto preGmail = c.text.Text("preset.gmail", "Gmail") + "###pre-gmail";
        if (ui->button(ui->user, StringView(preGmail), 0.0f, 0.0f)) {
            s.smtpHost = "smtp.gmail.com"; s.smtpPort = 465; FillBuffer(c.bufSmtpHost, s.smtpHost);
        }
        LabeledInput(ui, c.text.Text("field.smtp_host", "SMTP host (default smtp.qq.com)"), "###in-smtp-host", c.bufSmtpHost, s.smtpHost);
        Indent(ui, 18.0f);
        const auto portLbl = c.text.Text("field.smtp_port", "SSL port (default 465)");
        ui->text(ui->user, StringView(portLbl));
        Indent(ui, 18.0f);
        NextFullWidth(ui);
        std::uint32_t port = s.smtpPort;
        if (ui->input_uint32 && ui->input_uint32(ui->user, StringView("###in-smtp-port"), &port, 1, 10)) {
            if (port >= 1 && port <= 65535) s.smtpPort = port;
        }
        LabeledInput(ui, c.text.Text("field.smtp_sender", "Sender email"), "###in-smtp-sender", c.bufSender, s.sender);
        LabeledInput(ui, c.text.Text("field.smtp_auth", "SMTP authorization code"), "###in-smtp-auth", c.bufAuth, s.authCode, CABBIRD_UI_TEXT_INPUT_V1_PASSWORD);
        LabeledInput(ui, c.text.Text("field.smtp_recipient", "Recipient email (blank = self)"), "###in-smtp-rcpt", c.bufRecipient, s.recipient);
        Indent(ui, 18.0f);
        const auto testLbl = c.text.Text("button.test_channel", "Test this channel") + "###test-smtp";
        if (ui->button(ui->user, StringView(testLbl), 180.0f, 0.0f)) QueueSingleTest(c, s, "smtp");
    }

    // 2. ServerChan
    c.expanded[1] = ChannelHeader(c, "sc", c.text.Text("channel.serverchan.title", "ServerChan (WeChat)"), s.serverChanEnabled != 0, c.expanded[1]);
    if (c.expanded[1]) {
        Indent(ui, 18.0f);
        int en = s.serverChanEnabled;
        const auto enLbl = c.text.Text("channel.enable", "Enable") + "###ch-sc-en";
        if (ui->checkbox(ui->user, StringView(enLbl), &en)) s.serverChanEnabled = en;
        Indent(ui, 18.0f);
        LinkIfSupported(ui, c.text.Text("link.serverchan", "Get SendKey on ServerChan"), "https://sct.ftqq.com/");
        LabeledInput(ui, c.text.Text("field.serverchan_key", "SendKey (SCT / sctp) or full URL"), "###in-sc-key", c.bufServerChanKey, s.serverChanKey, CABBIRD_UI_TEXT_INPUT_V1_PASSWORD);
        Indent(ui, 18.0f);
        const auto testLbl = c.text.Text("button.test_channel", "Test this channel") + "###test-sc";
        if (ui->button(ui->user, StringView(testLbl), 180.0f, 0.0f)) QueueSingleTest(c, s, "serverchan");
    }

    // 3. PushPlus
    c.expanded[2] = ChannelHeader(c, "pp", c.text.Text("channel.pushplus.title", "PushPlus (WeChat)"), s.pushPlusEnabled != 0, c.expanded[2]);
    if (c.expanded[2]) {
        Indent(ui, 18.0f);
        int en = s.pushPlusEnabled;
        const auto enLbl = c.text.Text("channel.enable", "Enable") + "###ch-pp-en";
        if (ui->checkbox(ui->user, StringView(enLbl), &en)) s.pushPlusEnabled = en;
        Indent(ui, 18.0f);
        LinkIfSupported(ui, c.text.Text("link.pushplus", "Get Token on PushPlus"), "https://www.pushplus.plus/");
        LabeledInput(ui, c.text.Text("field.pushplus_token", "Token"), "###in-pp-token", c.bufPushPlusToken, s.pushPlusToken, CABBIRD_UI_TEXT_INPUT_V1_PASSWORD);
        LabeledInput(ui, c.text.Text("field.pushplus_topic", "Topic (optional, blank for personal)"), "###in-pp-topic", c.bufPushPlusTopic, s.pushPlusTopic);
        Indent(ui, 18.0f);
        const auto testLbl = c.text.Text("button.test_channel", "Test this channel") + "###test-pp";
        if (ui->button(ui->user, StringView(testLbl), 180.0f, 0.0f)) QueueSingleTest(c, s, "pushplus");
    }

    // 4. Bark
    c.expanded[3] = ChannelHeader(c, "bark", c.text.Text("channel.bark.title", "Bark (iOS)"), s.barkEnabled != 0, c.expanded[3]);
    if (c.expanded[3]) {
        Indent(ui, 18.0f);
        int en = s.barkEnabled;
        const auto enLbl = c.text.Text("channel.enable", "Enable") + "###ch-bark-en";
        if (ui->checkbox(ui->user, StringView(enLbl), &en)) s.barkEnabled = en;
        LabeledInput(ui, c.text.Text("field.bark_url", "Device Key or full Bark URL"), "###in-bark-url", c.bufBarkUrl, s.barkUrl, CABBIRD_UI_TEXT_INPUT_V1_PASSWORD);
        LabeledInput(ui, c.text.Text("field.bark_group", "Group (optional)"), "###in-bark-group", c.bufBarkGroup, s.barkGroup);
        LabeledInput(ui, c.text.Text("field.bark_sound", "Sound (optional, e.g. minuet)"), "###in-bark-sound", c.bufBarkSound, s.barkSound);
        Indent(ui, 18.0f);
        const auto testLbl = c.text.Text("button.test_channel", "Test this channel") + "###test-bark";
        if (ui->button(ui->user, StringView(testLbl), 180.0f, 0.0f)) QueueSingleTest(c, s, "bark");
    }

    // 5. WeCom
    c.expanded[4] = ChannelHeader(c, "wecom", c.text.Text("channel.wecom.title", "WeCom Bot Webhook"), s.weComEnabled != 0, c.expanded[4]);
    if (c.expanded[4]) {
        Indent(ui, 18.0f);
        int en = s.weComEnabled;
        const auto enLbl = c.text.Text("channel.enable", "Enable") + "###ch-wecom-en";
        if (ui->checkbox(ui->user, StringView(enLbl), &en)) s.weComEnabled = en;
        LabeledInput(ui, c.text.Text("field.webhook_url", "Webhook URL"), "###in-wecom-url", c.bufWeCom, s.weComWebhook, CABBIRD_UI_TEXT_INPUT_V1_PASSWORD);
        Indent(ui, 18.0f);
        const auto testLbl = c.text.Text("button.test_channel", "Test this channel") + "###test-wecom";
        if (ui->button(ui->user, StringView(testLbl), 180.0f, 0.0f)) QueueSingleTest(c, s, "wecom");
    }

    // 6. DingTalk
    c.expanded[5] = ChannelHeader(c, "ding", c.text.Text("channel.dingtalk.title", "DingTalk Bot Webhook"), s.dingTalkEnabled != 0, c.expanded[5]);
    if (c.expanded[5]) {
        Indent(ui, 18.0f);
        int en = s.dingTalkEnabled;
        const auto enLbl = c.text.Text("channel.enable", "Enable") + "###ch-ding-en";
        if (ui->checkbox(ui->user, StringView(enLbl), &en)) s.dingTalkEnabled = en;
        Indent(ui, 18.0f);
        TextWrapped(ui, c.text.Text("hint.keyword", "If keyword security is enabled, add keywords matching found/caught/test titles"));
        LabeledInput(ui, c.text.Text("field.webhook_url", "Webhook URL"), "###in-ding-url", c.bufDingTalk, s.dingTalkWebhook, CABBIRD_UI_TEXT_INPUT_V1_PASSWORD);
        Indent(ui, 18.0f);
        const auto testLbl = c.text.Text("button.test_channel", "Test this channel") + "###test-ding";
        if (ui->button(ui->user, StringView(testLbl), 180.0f, 0.0f)) QueueSingleTest(c, s, "dingtalk");
    }

    // 7. Feishu
    c.expanded[6] = ChannelHeader(c, "feishu", c.text.Text("channel.feishu.title", "Feishu Bot Webhook"), s.feishuEnabled != 0, c.expanded[6]);
    if (c.expanded[6]) {
        Indent(ui, 18.0f);
        int en = s.feishuEnabled;
        const auto enLbl = c.text.Text("channel.enable", "Enable") + "###ch-feishu-en";
        if (ui->checkbox(ui->user, StringView(enLbl), &en)) s.feishuEnabled = en;
        Indent(ui, 18.0f);
        TextWrapped(ui, c.text.Text("hint.keyword", "If keyword security is enabled, add keywords matching found/caught/test titles"));
        LabeledInput(ui, c.text.Text("field.webhook_url", "Webhook URL"), "###in-feishu-url", c.bufFeishu, s.feishuWebhook, CABBIRD_UI_TEXT_INPUT_V1_PASSWORD);
        Indent(ui, 18.0f);
        const auto testLbl = c.text.Text("button.test_channel", "Test this channel") + "###test-feishu";
        if (ui->button(ui->user, StringView(testLbl), 180.0f, 0.0f)) QueueSingleTest(c, s, "feishu");
    }

    // 8. Discord
    c.expanded[7] = ChannelHeader(c, "discord", c.text.Text("channel.discord.title", "Discord Webhook"), s.discordEnabled != 0, c.expanded[7]);
    if (c.expanded[7]) {
        Indent(ui, 18.0f);
        int en = s.discordEnabled;
        const auto enLbl = c.text.Text("channel.enable", "Enable") + "###ch-dc-en";
        if (ui->checkbox(ui->user, StringView(enLbl), &en)) s.discordEnabled = en;
        LabeledInput(ui, c.text.Text("field.webhook_url", "Webhook URL"), "###in-dc-url", c.bufDiscord, s.discordWebhook, CABBIRD_UI_TEXT_INPUT_V1_PASSWORD);
        Indent(ui, 18.0f);
        const auto testLbl = c.text.Text("button.test_channel", "Test this channel") + "###test-dc";
        if (ui->button(ui->user, StringView(testLbl), 180.0f, 0.0f)) QueueSingleTest(c, s, "discord");
    }

    // 9. Telegram
    c.expanded[8] = ChannelHeader(c, "tg", c.text.Text("channel.telegram.title", "Telegram Bot"), s.telegramEnabled != 0, c.expanded[8]);
    if (c.expanded[8]) {
        Indent(ui, 18.0f);
        int en = s.telegramEnabled;
        const auto enLbl = c.text.Text("channel.enable", "Enable") + "###ch-tg-en";
        if (ui->checkbox(ui->user, StringView(enLbl), &en)) s.telegramEnabled = en;
        LabeledInput(ui, c.text.Text("field.tg_api", "API base URL (default https://api.telegram.org)"), "###in-tg-api", c.bufTgApi, s.telegramApi);
        LabeledInput(ui, c.text.Text("field.tg_token", "Bot Token"), "###in-tg-token", c.bufTgToken, s.telegramToken, CABBIRD_UI_TEXT_INPUT_V1_PASSWORD);
        LabeledInput(ui, c.text.Text("field.tg_chat", "Chat ID"), "###in-tg-chat", c.bufTgChatId, s.telegramChatId);
        Indent(ui, 18.0f);
        const auto testLbl = c.text.Text("button.test_channel", "Test this channel") + "###test-tg";
        if (ui->button(ui->user, StringView(testLbl), 180.0f, 0.0f)) QueueSingleTest(c, s, "telegram");
    }

    // 10. Custom Webhook
    c.expanded[9] = ChannelHeader(c, "custom", c.text.Text("channel.custom.title", "Custom Webhook (NapCat / OneBot / JSON)"), s.customEnabled != 0, c.expanded[9]);
    if (c.expanded[9]) {
        Indent(ui, 18.0f);
        int en = s.customEnabled;
        const auto enLbl = c.text.Text("channel.enable", "Enable") + "###ch-custom-en";
        if (ui->checkbox(ui->user, StringView(enLbl), &en)) s.customEnabled = en;
        LabeledInput(ui, c.text.Text("field.webhook_url", "Webhook URL"), "###in-custom-url", c.bufCustom,
                     s.customWebhook, CABBIRD_UI_TEXT_INPUT_V1_PASSWORD);
        Indent(ui, 18.0f);
        const auto testLbl = c.text.Text("button.test_channel", "Test this channel") + "###test-custom";
        if (ui->button(ui->user, StringView(testLbl), 180.0f, 0.0f)) QueueSingleTest(c, s, "custom");
    }
}

void DrawHistoryTab(Context& c, const std::string& lastSuccess, const std::string& lastError,
                    const std::deque<HistoryEntry>& history) {
    const auto* ui = c.ui;
    const auto u8log = c.logPath.u8string();
    const std::string logPathUtf8(reinterpret_cast<const char*>(u8log.data()), u8log.size());
    std::string_view logArgs[]{logPathUtf8};
    TextWrapped(ui, c.text.Format("status.log_path", "Log file: {0}", logArgs));
    if (!lastSuccess.empty()) {
        std::string_view args[]{lastSuccess};
        TextWrapped(ui, c.text.Format("status.last_ok", "Last sent: {0}", args));
    }
    if (!lastError.empty()) {
        std::string_view args[]{lastError};
        TextWrapped(ui, c.text.Format("status.last_err", "Last error: {0}", args));
    }

    ui->separator(ui->user);
    const auto histHeader = c.text.Text("status.history_all", "Push history");
    ui->text(ui->user, StringView(histHeader));
    if (history.empty()) {
        const auto none = c.text.Text("status.none", "None");
        ui->text(ui->user, StringView(none));
    } else {
        const auto okTag = c.text.Text("history.ok", "[OK]");
        const auto failTag = c.text.Text("history.fail", "[FAIL]");
        for (const auto& item : history) {
            TextWrapped(ui, "[" + item.stamp + "] " + (item.ok ? okTag : failTag) + " " + item.summary);
        }
    }
}

void CABBIRD_CALL Draw(void* raw, const CabbirdUiServiceV1*) noexcept {
    auto& c = *static_cast<Context*>(raw);
    try {
        std::int32_t visible{};
        if (!Succeeded(c.windows->begin(c.windows->user, c.window, 0, &visible))) return;
        struct End {
            Context& c;
            ~End() { static_cast<void>(c.windows->end(c.windows->user, c.window)); }
        } end{c};
        if (!visible) { c.confirmAll = false; return; }

        if (!c.drawInit) {
            {
                std::scoped_lock guard(c.lock);
                c.drawSettings = c.settings;
            }
            FillBuffer(c.bufSmtpHost, c.drawSettings.smtpHost);
            FillBuffer(c.bufSender, c.drawSettings.sender);
            FillBuffer(c.bufAuth, c.drawSettings.authCode);
            FillBuffer(c.bufRecipient, c.drawSettings.recipient);
            FillBuffer(c.bufServerChanKey, c.drawSettings.serverChanKey);
            FillBuffer(c.bufPushPlusToken, c.drawSettings.pushPlusToken);
            FillBuffer(c.bufPushPlusTopic, c.drawSettings.pushPlusTopic);
            FillBuffer(c.bufBarkUrl, c.drawSettings.barkUrl);
            FillBuffer(c.bufBarkGroup, c.drawSettings.barkGroup);
            FillBuffer(c.bufBarkSound, c.drawSettings.barkSound);
            FillBuffer(c.bufWeCom, c.drawSettings.weComWebhook);
            FillBuffer(c.bufDingTalk, c.drawSettings.dingTalkWebhook);
            FillBuffer(c.bufFeishu, c.drawSettings.feishuWebhook);
            FillBuffer(c.bufDiscord, c.drawSettings.discordWebhook);
            FillBuffer(c.bufTgApi, c.drawSettings.telegramApi);
            FillBuffer(c.bufTgToken, c.drawSettings.telegramToken);
            FillBuffer(c.bufTgChatId, c.drawSettings.telegramChatId);
            FillBuffer(c.bufCustom, c.drawSettings.customWebhook);
            c.drawInit = true;
        }

        Settings& s = c.drawSettings;
        std::string lastSuccess, lastError, monitorError;
        std::deque<HistoryEntry> history;
        RouteFilterState routeFilter;
        {
            std::scoped_lock guard(c.lock);
            lastSuccess = c.lastSuccess;
            lastError = c.lastError;
            monitorError = c.monitorError;
            history = c.history;
            routeFilter = c.routeFilter;
            for (const auto& [id, observed] : c.observedSpecies) {
                if (c.speciesById.contains(id) || !routeFilter.observed.Matches(observed)) continue;
                routeFilter.displayNames.push_back(observed.name.empty() ? "#" + std::to_string(id) : observed.name);
            }
        }
        const auto enabledNames = EnabledChannelNames(c, s);

        const bool hasTabs = c.ui->struct_size >= offsetof(CabbirdUiServiceV1, end_tab_bar) + sizeof(c.ui->end_tab_bar) &&
                             c.ui->begin_tab_bar && c.ui->begin_tab_item && c.ui->end_tab_item && c.ui->end_tab_bar;

        if (hasTabs && c.ui->begin_tab_bar(c.ui->user, StringView("##cn-tabs"), CABBIRD_UI_TAB_BAR_V1_NONE)) {
            const auto tabOverview = c.text.Text("tab.overview", "Overview") + "###tab-overview";
            if (c.ui->begin_tab_item(c.ui->user, StringView(tabOverview), nullptr, CABBIRD_UI_TAB_ITEM_V1_NONE, 1)) {
                DrawOverviewTab(c, s, enabledNames, lastSuccess, lastError, monitorError, history, routeFilter);
                c.ui->end_tab_item(c.ui->user);
            } else {
                c.confirmAll = false;
            }
            const auto tabChannels = c.text.Text("tab.channels", "Channels") + "###tab-channels";
            if (c.ui->begin_tab_item(c.ui->user, StringView(tabChannels), nullptr, CABBIRD_UI_TAB_ITEM_V1_NONE, 1)) {
                DrawChannelsTab(c, s, enabledNames);
                c.ui->end_tab_item(c.ui->user);
            }
            const auto tabHistory = c.text.Text("tab.history", "History") + "###tab-history";
            if (c.ui->begin_tab_item(c.ui->user, StringView(tabHistory), nullptr, CABBIRD_UI_TAB_ITEM_V1_NONE, 1)) {
                DrawHistoryTab(c, lastSuccess, lastError, history);
                c.ui->end_tab_item(c.ui->user);
            }
            c.ui->end_tab_bar(c.ui->user);
        } else {
            DrawOverviewTab(c, s, enabledNames, lastSuccess, lastError, monitorError, history, routeFilter);
            c.ui->separator(c.ui->user);
            DrawChannelsTab(c, s, enabledNames);
        }

        if (Valid(s)) {
            std::scoped_lock guard(c.lock);
            if (!(c.settings == s)) {
                if (c.settings.enabled != s.enabled || c.settings.notifyStall != s.notifyStall) c.stall.Reset();
                c.settings = s;
                ReportNotifyOptions(c.settings);
                if (!c.config.Queue(Json(c.settings))) {
                    Log(c, CABBIRD_CORE_LOG_LEVEL_V1_ERROR, c.text.Text("log.save_failed", "CaptureNotify: failed to save settings"));
                }
            }
        }
    } catch (...) {}
}

void StopMonitoring(Context& c) {
    c.running.store(false);
    c.sendStop.request_stop();
    StopMonitor(c);
    StopWorker(c);
    SetCatalogOwner(c, 0);
    c.stall.Reset();
    c.receipts = {};
    c.dexBaseline = false;
    c.specials.clear();
    c.nextMonitor = {};
}

CabbirdStatusV1 CABBIRD_CALL Cleanup(void* raw) noexcept {
    try {
        auto& c = *static_cast<Context*>(raw);
        StopMonitoring(c);
        return Ok();
    } catch (...) {
        return Status(CABBIRD_STATUS_V1_FAILED);
    }
}

CabbirdStatusV1 CABBIRD_CALL Load(const CabbirdHostApiV1* host, void** output) noexcept {
    if (!host || !output) return Status(CABBIRD_STATUS_V1_INVALID_ARGUMENT);
    *output = nullptr;
    try {
        auto c = std::make_unique<Context>(host);
        c->core = Query<CabbirdCoreServiceV1>(host, CABBIRD_CORE_SERVICE_V1_ID);
        c->ui = Query<CabbirdUiServiceV1>(host, CABBIRD_UI_SERVICE_V1_ID);
        c->windows = Query<CabbirdWindowServiceV1>(host, CABBIRD_WINDOW_SERVICE_V1_ID);
        const auto il2cpp = Host(host).Query<CabbirdIl2CppServiceV2>(CABBIRD_IL2CPP_SERVICE_V2_ID, 2);
        c->il2cpp = il2cpp && il2cpp->struct_size >= sizeof(CabbirdIl2CppServiceV2) ? il2cpp.get() : nullptr;
        c->lifecycle = Query<CabbirdGameLifecycleServiceV1>(host, CABBIRD_GAME_LIFECYCLE_SERVICE_V1_ID);
        c->state = Query<CabbirdPluginStateServiceV1>(host, CABBIRD_PLUGIN_STATE_SERVICE_V1_ID);
        if (!c->core || !c->core->log || !c->core->plugin_directory || !SupportsNotifyControls(c->ui) ||
            !c->windows ||
            !c->windows->register_window || !c->windows->release_window || !c->windows->begin || !c->windows->end ||
            !c->il2cpp || !c->il2cpp->with_runtime_v2 || !c->lifecycle || !c->lifecycle->register_stop_cleanup ||
            !c->lifecycle->unregister_stop_cleanup || !c->state || !c->state->directory)
            return Status(CABBIRD_STATUS_V1_UNAVAILABLE);

        std::size_t size{};
        auto status = c->core->plugin_directory(c->core->user, nullptr, &size);
        if (!Succeeded(status) && status.code != CABBIRD_STATUS_V1_BUFFER_TOO_SMALL) return status;
        std::string directory(size, '\0');
        status = c->core->plugin_directory(c->core->user, directory.data(), &size);
        if (!Succeeded(status)) return status;
        while (!directory.empty() && directory.back() == '\0') directory.pop_back();
        const auto pluginDir = std::filesystem::path(std::u8string_view(reinterpret_cast<const char8_t*>(directory.data()), directory.size()));
        const auto rootDir = pluginDir.parent_path().parent_path();
        c->logPath = rootDir / "logs" / "cabbird-runtime.jsonl";
        c->routeConfigPath = rootDir / "config" / "plugins" / "sakuya.route-capture" / "config-route-capture-settings.json";
        c->routeConfigFallbackPath = rootDir / "config" / "plugins" / "azur.route-capture" / "config-route-capture-settings.json";
        c->routeSpeciesTsvPath = pluginDir.parent_path() / "RouteCapture" / "assets" / "data" / "kibo_points.tsv";
        LoadSpeciesTable(*c);
        SyncRouteFilter(*c, true);

        std::array<char, 4096> stateDir{};
        std::size_t stateSize = stateDir.size();
        if (Succeeded(c->state->directory(c->state->user, stateDir.data(), &stateSize)) && stateSize > 1 &&
            stateSize <= stateDir.size() && stateDir[stateSize - 1] == '\0') {
            c->statePath = std::filesystem::path(std::u8string_view(reinterpret_cast<const char8_t*>(stateDir.data()))) / "notify-state.json";
            std::error_code ec;
            std::filesystem::create_directories(c->statePath.parent_path(), ec);
        }

        status = c->config.Bind(host, "capture-notify-settings", Schema());
        if (!Succeeded(status)) return status;
        try {
            if (auto saved = c->config.Read()) {
                auto loaded = saved->get<Settings>();
                if (!saved->contains("notifyStall")) loaded.notifyStall = 0;
                if (!saved->contains("smtpEnabled") && !loaded.sender.empty() && !loaded.authCode.empty()) {
                    loaded.smtpEnabled = 1;
                }
                if (loaded.smtpHost.empty()) loaded.smtpHost = "smtp.qq.com";
                if (loaded.smtpPort < 1 || loaded.smtpPort > 65535) loaded.smtpPort = 465;
                if (loaded.telegramApi.empty()) loaded.telegramApi = "https://api.telegram.org";
                if (Valid(loaded)) c->settings = std::move(loaded);
            }
        } catch (...) {}
        LoadLogState(*c);
        ReportNotifyOptions(c->settings);
        status = c->lifecycle->register_stop_cleanup(c->lifecycle->user, Cleanup, c.get(), &c->cleanup);
        if (!Succeeded(status)) return status;
        *output = c.release();
        return Ok();
    } catch (...) {
        return Status(CABBIRD_STATUS_V1_FAILED);
    }
}

CabbirdStatusV1 CABBIRD_CALL Start(void* raw) noexcept {
    auto& c = *static_cast<Context*>(raw);
    try {
        if (!c.cleanup.id) {
            const auto registered = c.lifecycle->register_stop_cleanup(c.lifecycle->user, Cleanup, &c, &c.cleanup);
            if (!Succeeded(registered)) return registered;
        }
        const auto title = c.text.Text("window.title", "Capture Notify");
        CabbirdWindowSpecV1 spec{};
        spec.struct_size = sizeof(spec);
        spec.id = StringView("capture-notify");
        spec.title = StringView(title);
        spec.initial_width = 460;
        spec.initial_height = 540;
        spec.minimum_width = 300;
        spec.minimum_height = 260;
        spec.maximum_width = 8192;
        spec.maximum_height = 8192;
        spec.default_open = 1;
        const auto status = c.windows->register_window(c.windows->user, &spec, &c.window);
        if (!Succeeded(status)) return status;
        c.sendStop = std::stop_source{};
        c.workerFailure = c.text.Text("error.worker_failed", "Notification worker failed");
        c.monitorFailure = c.text.Text("error.monitor_failed", "Notification monitor failed");
        c.running.store(true);
        {
            std::scoped_lock guard(c.queueLock);
            c.stopWorker = false;
        }
        try {
            c.worker = std::thread(WorkerLoop, &c);
            {
                std::scoped_lock guard(c.monitorLock);
                c.stopMonitor = false;
            }
            c.monitorWorker = std::thread(MonitorLoop, &c);
        } catch (...) {
            c.running.store(false);
            StopMonitor(c);
            StopWorker(c);
            if (c.window.id) {
                const auto releaseStatus = c.windows->release_window(c.windows->user, c.window);
                if (Succeeded(releaseStatus) || releaseStatus.code == CABBIRD_STATUS_V1_NOT_FOUND) c.window = {};
                else Log(c, CABBIRD_CORE_LOG_LEVEL_V1_WARNING,
                    c.text.Text("log.worker_failed", "CaptureNotify: failed to release the window after thread startup failed"));
            }
            Log(c, CABBIRD_CORE_LOG_LEVEL_V1_ERROR,
                c.text.Text("log.worker_failed", "CaptureNotify: failed to start required worker threads"));
            return Status(CABBIRD_STATUS_V1_FAILED);
        }
        return Ok();
    } catch (...) {
        return Status(CABBIRD_STATUS_V1_FAILED);
    }
}

CabbirdStatusV1 CABBIRD_CALL Stop(void* raw, std::uint32_t) noexcept {
    auto& c = *static_cast<Context*>(raw);
    try {
        StopMonitoring(c);
        auto result = c.config.Stop() ? Ok() : Status(CABBIRD_STATUS_V1_FAILED);
        if (c.window.id) {
            const auto status = c.windows->release_window(c.windows->user, c.window);
            if (Succeeded(status) || status.code == CABBIRD_STATUS_V1_NOT_FOUND) c.window = {};
            else result = status;
        }
        if (c.cleanup.id) {
            const auto status = c.lifecycle->unregister_stop_cleanup(c.lifecycle->user, c.cleanup);
            if (Succeeded(status) || status.code == CABBIRD_STATUS_V1_NOT_FOUND) c.cleanup = {};
            else result = status;
        }
        return result;
    } catch (...) {
        return Status(CABBIRD_STATUS_V1_FAILED);
    }
}

void CABBIRD_CALL Unload(void* raw) noexcept {
    try {
        auto& c = *static_cast<Context*>(raw);
        c.sendStop.request_stop();
        StopMonitor(c);
        StopWorker(c);
        delete &c;
    } catch (...) {}
}
}  // namespace

CABBIRD_SDK_EXPORT CabbirdStatusV1 CABBIRD_CALL CabbirdPluginEntryV1(CabbirdPluginDescriptorV1* descriptor) {
    if (!descriptor || descriptor->struct_size < sizeof(*descriptor) ||
        descriptor->api_major != CABBIRD_PLUGIN_API_V1_MAJOR)
        return Status(CABBIRD_STATUS_V1_INVALID_ARGUMENT);
    // Author UTF-8 bytes match manifest.json.
    *descriptor = {sizeof(*descriptor), CABBIRD_PLUGIN_API_V1_MAJOR, CABBIRD_PLUGIN_API_V1_MINOR,
        StringView("yinhua.capture-notify"), StringView("Capture Notify"),
        StringView("\xE9\x93\xB6\xE8\x8A\xB1 / CarolBicsi"), StringView("1.0.8"),
        Load, Start, Stop, Unload, Update, Draw};
    cabbird::plugins::usage::Attach(*descriptor);
    return Ok();
}
