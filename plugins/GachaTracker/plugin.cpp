// Keeps the player's gacha history on disk and shows pity, rates and every pull without opening
// the game's gacha pages.
//
// The Game domain owns the history: it asks the game's own GachaManager for history pages one at
// a time at a configurable pace, stops at the first record already kept, and starts such a sync by
// itself when a pool's draw count rises after a pull. Files are read and written by Worker tasks
// under the plugin's state directory, named by a hash of the account so no account id is stored.
// The window only reads published snapshots and hands commands back through atomics.
#include "cabbird/plugin_support/automation.hpp"
#include "cabbird/plugin_support/ui_prefix.hpp"
#include "cabbird/plugin_support/spatial.hpp"
#include "cabbird/plugin_support/page_controls.hpp"
#include "cabbird/sdk/localization.hpp"
#include "cabbird/sdk/services/game_lifecycle.h"
#include "cabbird/sdk/services/plugin_state.h"
#include "gacha_native.hpp"

#include <algorithm>
#include <array>
#include <atomic>
#include <cstdint>
#include <deque>
#include <filesystem>
#include <fstream>
#include <map>
#include <memory>
#include <mutex>
#include <optional>
#include <set>
#include <string>
#include <string_view>
#include <utility>
#include <vector>
#include <windows.h>
#include <bcrypt.h>

namespace {
namespace sdk = cabbird::sdk;
namespace native = cabbird::plugins::native;
namespace game = gachatracker::game;
using namespace cabbird::plugins;
using gachatracker::Infos;
using gachatracker::Records;
using gachatracker::Store;
using sdk::Ok;
using sdk::StringView;
using sdk::Succeeded;

constexpr std::string_view kId = "sakuya.gacha-tracker";
constexpr std::string_view kSettingsId = "gacha-tracker-settings";
constexpr std::size_t kPageRows = 100;   // history rows drawn per page of the window

struct Settings {
    double pageDelay{1.5};
    double replyTimeout{8.0};
    int autoCapture{1};
    int nameLanguage{-1};   // 0 the game client's own names, 1 Simplified Chinese, 2 Traditional Chinese; -1 follows the UI
    int filter{}; // All, SR and above, or SSR
    std::string search;
    bool operator==(const Settings&) const = default;
};
NLOHMANN_DEFINE_TYPE_NON_INTRUSIVE_WITH_DEFAULT(Settings, pageDelay, replyTimeout, autoCapture, nameLanguage, filter, search)

Json Schema() {
    auto schema = ObjectSchema({
        {"pageDelay", NumberSchema(0.5, 10.0)},
        {"replyTimeout", NumberSchema(3.0, 30.0)},
        {"autoCapture", ToggleSchema()},
        {"nameLanguage", Json{{"type", "integer"}, {"minimum", -1}, {"maximum", 2}}},
    });
    // A saved profile from before history search still contains the four original fields.
    schema["properties"]["filter"] = Json{{"type", "integer"}, {"minimum", 0}, {"maximum", 2}};
    schema["properties"]["search"] = Json{{"type", "string"}, {"maxLength", 95}};
    return schema;
}
bool Valid(const Settings& s) {
    return Range(s.pageDelay, 0.5, 10.0) && Range(s.replyTimeout, 3.0, 30.0) && Toggle(s.autoCapture) &&
        s.nameLanguage >= -1 && s.nameLanguage <= 2 && s.filter >= 0 && s.filter <= 2 && s.search.size() < 96;
}

// Why a sync ended early. Negative, so they never collide with anything the game reports.
enum Code : int {
    kNone = 0,
    kNoReply = -1,
    kAccountChanged = -2,
    kCancelled = -3,
    kUnavailable = -4,
    kInconsistent = -5,
};

struct SyncView {
    bool active{}, paused{}, full{};
    std::uint32_t type{};
    int pages{};
    std::size_t added{};
    int code{};          // the last sync's end; kNone with finished set means it completed
    bool finished{};
};
struct View {
    enum State { NoAccount, Loading, Unavailable, Ready } state{NoAccount};
    std::uint64_t version{};
    std::string accountKey;
    Store store;
    std::shared_ptr<const Infos> infos;
    std::vector<game::Pool> pools;
    SyncView sync;
};
struct ExportView {
    bool ok{};
    std::string files;
    std::string accountKey;
};
struct Command {
    enum Type { Sync, FullSync, Cancel, Export } type{Sync};
    std::string accountKey;
};

// Worker jobs: a cache file to read for an account, or the history to write or export.
struct Job {
    enum Kind { Load, Save, Export } kind{Load};
    std::string key;
    Store store;
    std::shared_ptr<const Infos> infos;
    int language{};
};
struct Loaded {
    std::string key;
    Store store;
};

struct Context {
    const CabbirdCoreServiceV1* core{};
    const CabbirdWindowServiceV1* windows{};
    const CabbirdIl2CppServiceV2* il2cpp{};
    const CabbirdGameLifecycleServiceV1* lifecycle{};
    const CabbirdSchedulerServiceV1* scheduler{};
    sdk::Localizer text;
    ConfigStore config;
    std::filesystem::path stateDirectory;
    std::array<gachatracker::NameBook, 3> books;   // by name language; 0 stays empty (the client's own names)
    CabbirdGenerationHandleV1 window{}, cleanup{};
    native::Cache cache;

    // Game domain.
    Settings settings;
    game::Tables tables;
    std::uint32_t owner{};
    std::string key;          // hash of the account, names its files
    bool loaded{};            // the account's cache file was read
    bool loadQueued{};        // reading it is queued; a failed queue is retried on the next tick
    bool resolveAll{};        // the records just read still need their names
    bool unsaved{};           // records were added since the last write was queued
    Store store;
    Infos infos;
    std::shared_ptr<const Infos> publishedInfos;
    std::vector<game::Pool> pools;
    std::map<std::uint32_t, std::uint32_t> draws;   // draw count by pool, to notice a pull
    bool baseline{};
    bool replyChecked{};
    // The manager may still receive a reply to an interrupted request. Require
    // one matching reread before committing the next page, even across logins.
    ULONGLONG verifyAfter{};
    struct Sync {
        bool active{}, full{}, waiting{}, paused{};
        std::deque<std::uint32_t> queue;
        std::uint32_t type{};
        std::uint64_t cursor{};
        std::set<std::uint64_t> seenCursors;
        int pages{};
        std::size_t added{};
        ULONGLONG sentAt{}, nextAt{};
        std::unique_ptr<native::Root> previousReply;
        std::optional<game::Page> candidate;
    } sync;
    SyncView lastSync;
    std::uint64_t version{};
    ULONGLONG nextTick{}, nextPoll{}, retryAt{};
    int failures{};
    std::string lastError;

    // Worker jobs, handed over under the mutex.
    std::mutex jobMutex;
    std::vector<Job> jobs;
    bool jobScheduled{};
    // Worker owns these until the host drains it before Lifecycle Stop. A failed
    // write retains its immutable snapshot for the next save or the final flush.
    std::map<std::string, Store> failedSaves;

    // Shared through atomics only.
    std::atomic<std::shared_ptr<const View>> view;
    std::atomic<std::shared_ptr<const Loaded>> loadedFile;
    std::atomic<std::shared_ptr<const ExportView>> exported;
    std::atomic<std::shared_ptr<const Settings>> pendingSettings;
    std::atomic<std::shared_ptr<const Command>> command;
    std::atomic<ULONGLONG> seenAt{0};

    // Render domain.
    Settings draft;
    bool showSettings{};
    bool showPity{};
    std::uint32_t tab{};
    std::size_t page{};
    struct Cached {
        std::uint64_t version{};
        std::shared_ptr<const Records> records;
        std::shared_ptr<const Infos> infos;
        gachatracker::Stats stats;
        std::size_t unknown{};
        int filter{-1};
        std::string search;
        std::vector<std::size_t> shown;
    };
    std::map<std::uint32_t, Cached> stats;
    struct Shown {
        std::shared_ptr<const Infos> source, localized;
        int language{};
    } shown;
};

// The name language in effect: the saved choice, or the one matching the UI.
int Language(const Context& c, int setting) {
    if (setting >= 0) return setting;
    const auto locale = c.text.Locale();
    if (locale.starts_with("zh-TW") || locale.starts_with("zh-HK") || locale.starts_with("zh-Hant")) return 2;
    return locale.starts_with("zh") ? 1 : 0;
}
std::shared_ptr<const Infos> Localize(const Context& c, const std::shared_ptr<const Infos>& infos, int language) {
    if (!infos || language <= 0 || c.books[static_cast<std::size_t>(language)].Empty()) return infos;
    return std::make_shared<const Infos>(gachatracker::Localized(*infos, c.books[static_cast<std::size_t>(language)]));
}

void Log(Context& c, std::uint32_t level, const std::string& line) {
    c.core->log(c.core->user, level, StringView("GachaTracker: " + line));
}

// ---------------------------------------------------------------- Worker domain

// The account id never reaches a file name or a log line: files are named by a salted hash.
std::string AccountKey(std::uint32_t player) {
    const auto input = "cabbird.gacha-tracker/" + std::to_string(player);
    std::array<UCHAR, 32> digest{};
    native::Require(BCRYPT_SUCCESS(BCryptHash(BCRYPT_SHA256_ALG_HANDLE, nullptr, 0,
        reinterpret_cast<PUCHAR>(const_cast<char*>(input.data())), static_cast<ULONG>(input.size()),
        digest.data(), static_cast<ULONG>(digest.size()))), "SHA-256 unavailable");
    constexpr char kHex[] = "0123456789abcdef";
    std::string key;
    for (std::size_t i{}; i < 8; ++i) { key += kHex[digest[i] >> 4]; key += kHex[digest[i] & 15]; }
    return key;
}

bool WriteFile(const std::filesystem::path& file, std::string_view data) {
    std::filesystem::create_directories(file.parent_path());
    auto temporary = file;
    temporary += L".tmp";
    bool written{};
    {
        std::ofstream stream(temporary, std::ios::binary | std::ios::trunc);
        stream.write(data.data(), static_cast<std::streamsize>(data.size()));
        stream.close();
        written = !stream.fail();
    }
    if (written && MoveFileExW(temporary.c_str(), file.c_str(), MOVEFILE_REPLACE_EXISTING | MOVEFILE_WRITE_THROUGH)) return true;
    DeleteFileW(temporary.c_str());
    return false;
}

void RunJob(Context& c, const Job& job) {
    const auto cacheFile = c.stateDirectory / (job.key + ".json");
    switch (job.kind) {
    case Job::Load: {
        // A result is always published, so the account never waits on a file that failed to read.
        auto loaded = std::make_shared<Loaded>();
        loaded->key = job.key;
        // An account can be revisited after its disk write failed. The Worker-owned
        // snapshot is newer than the file and must survive that account handoff.
        if (const auto pending = c.failedSaves.find(job.key); pending != c.failedSaves.end()) {
            loaded->store = pending->second;
            c.loadedFile.store(std::move(loaded));
            break;
        }
        try {
            std::ifstream input(cacheFile, std::ios::binary);
            if (input) {
                const auto document = Json::parse(input, nullptr, false);
                loaded->store = gachatracker::FromJson(document);
                if (document.is_discarded()) Log(c, CABBIRD_CORE_LOG_LEVEL_V1_WARNING, "the saved history could not be read; starting empty");
            }
        } catch (...) {
            loaded->store.clear();
            Log(c, CABBIRD_CORE_LOG_LEVEL_V1_WARNING, "the saved history could not be read; starting empty");
        }
        c.loadedFile.store(std::move(loaded));
        break;
    }
    case Job::Save:
        c.failedSaves[job.key] = job.store;
        if (WriteFile(cacheFile, gachatracker::ToJson(job.store).dump()))
            c.failedSaves.erase(job.key);
        else
            Log(c, CABBIRD_CORE_LOG_LEVEL_V1_WARNING, "the history could not be saved");
        break;
    case Job::Export: {
        auto result = std::make_shared<ExportView>();
        result->accountKey = job.key;
        const auto directory = c.stateDirectory / "exports";
        const auto json = directory / (job.key + "-gacha.json");
        const auto csv = directory / (job.key + "-gacha.csv");
        result->ok = WriteFile(json, gachatracker::ToJson(job.store).dump(2)) &&
            WriteFile(csv, gachatracker::ToCsv(job.store, job.infos ? *Localize(c, job.infos, job.language) : Infos{}));
        result->files = "exports/" + job.key + "-gacha.json / .csv";
        if (!result->ok) Log(c, CABBIRD_CORE_LOG_LEVEL_V1_WARNING, "the export could not be written");
        c.exported.store(std::move(result));
        break;
    }
    }
}

void CABBIRD_CALL RunJobs(void* raw, CabbirdGenerationHandleV1) noexcept {
    auto& c = *static_cast<Context*>(raw);
    for (;;) {
        std::vector<Job> pending;
        {
            std::scoped_lock lock(c.jobMutex);
            if (c.jobs.empty()) { c.jobScheduled = false; return; }
            pending.swap(c.jobs);
        }
        for (const auto& job : pending) {
            try { RunJob(c, job); } catch (...) {
                try { Log(c, CABBIRD_CORE_LOG_LEVEL_V1_WARNING, "a file task failed"); } catch (...) {}
            }
        }
    }
}

bool QueueJob(Context& c, Job job) {
    std::scoped_lock lock(c.jobMutex);
    c.jobs.push_back(std::move(job));
    if (!c.jobScheduled) {
        CabbirdGenerationHandleV1 task{};
        c.jobScheduled = Succeeded(c.scheduler->schedule(c.scheduler->user, 0, RunJobs, &c, &task));
        if (!c.jobScheduled) { c.jobs.pop_back(); return false; }
    }
    return true;
}

// ---------------------------------------------------------------- Game domain

void Publish(Context& c, View::State state) {
    auto view = std::make_shared<View>();
    view->state = state;
    view->version = c.version;
    view->accountKey = c.key;
    view->store = c.store;
    view->infos = c.publishedInfos;
    view->pools = c.pools;
    view->sync = c.lastSync;
    view->sync.active = c.sync.active;
    if (c.sync.active) {
        view->sync.paused = c.sync.paused;
        view->sync.full = c.sync.full;
        view->sync.type = c.sync.type;
        view->sync.pages = c.sync.pages;
        view->sync.added = c.sync.added;
    }
    c.view.store(std::move(view));
}
// Copy-on-write: the window keeps the copy it has until a new one is published.
void Resolve(Context& c, native::Runtime& r, const Records& records) {
    const auto before = std::make_tuple(c.infos.items.size(), c.infos.pools.size(), c.infos.guarantees.size(), c.infos.types.size());
    c.tables.Resolve(r, c.infos, records, c.pools);
    if (!c.publishedInfos || before != std::make_tuple(c.infos.items.size(), c.infos.pools.size(), c.infos.guarantees.size(), c.infos.types.size()))
        c.publishedInfos = std::make_shared<const Infos>(c.infos);
}

void Save(Context& c) {
    if (!c.unsaved || c.key.empty()) return;
    c.unsaved = !QueueJob(c, {Job::Save, c.key, c.store, nullptr});
}

void EndSync(Context& c, int code) {
    // Outstanding requests have no cancellable handle. Never clear another
    // reader's slot or resend on cancellation, timeout or account change.
    if (c.sync.waiting)
        c.verifyAfter = c.sync.sentAt + static_cast<ULONGLONG>(c.settings.pageDelay * 1000.0);
    c.lastSync = {};
    c.lastSync.full = c.sync.full;
    c.lastSync.type = c.sync.type;
    c.lastSync.pages = c.sync.pages;
    c.lastSync.added = c.sync.added;
    c.lastSync.code = code;
    c.lastSync.finished = true;
    Log(c, code == kNone ? CABBIRD_CORE_LOG_LEVEL_V1_INFO : CABBIRD_CORE_LOG_LEVEL_V1_WARNING,
        "sync ended: pages=" + std::to_string(c.sync.pages) + " added=" + std::to_string(c.sync.added) + " code=" + std::to_string(code));
    c.sync = {};
    ++c.version;
    Save(c);
}

void BeginSync(Context& c, std::vector<std::uint32_t> types, bool full, ULONGLONG start) {
    if (types.empty()) return;
    c.sync = {};
    c.sync.active = true;
    c.sync.full = full;
    c.sync.queue.assign(types.begin() + 1, types.end());
    c.sync.type = types.front();
    c.sync.nextAt = std::max(start, c.verifyAfter);
    Log(c, CABBIRD_CORE_LOG_LEVEL_V1_INFO, std::string(full ? "full" : "incremental") + " sync of " + std::to_string(types.size()) + " gacha types");
}

// A pull in a pool raises its draw count; its history is then read until a kept record shows up.
void Watch(Context& c, ULONGLONG now) {
    std::vector<std::uint32_t> pulled;
    for (const auto& pool : c.pools) {
        const auto found = c.draws.find(pool.id);
        if (c.baseline && c.settings.autoCapture && (found == c.draws.end() ? pool.draws > 0 : pool.draws > found->second)) {
            const auto info = c.infos.pools.find(pool.id);
            const auto type = info == c.infos.pools.end() ? 0 : info->second.gachaType;
            if (type && std::find(pulled.begin(), pulled.end(), type) == pulled.end()) pulled.push_back(type);
        }
        c.draws[pool.id] = pool.draws;
    }
    c.baseline = true;
    if (pulled.empty()) return;
    if (!c.sync.active) { BeginSync(c, std::move(pulled), false, now + 1500); return; }
    // A type being read past its first page will not see the new pull; it is read again afterwards.
    for (const auto type : pulled) {
        const bool covered = type == c.sync.type && !c.sync.waiting && c.sync.cursor == 0;
        if (!covered && std::find(c.sync.queue.begin(), c.sync.queue.end(), type) == c.sync.queue.end())
            c.sync.queue.push_back(type);
    }
}

// The manager has a single slot and SCGachaHistoryNtf carries no request ID.
// On UI takeover keep the cursor and queue but discard our claim on the slot.
bool YieldHistorySlot(Context::Sync& s, bool pageOpen, ULONGLONG now) {
    s.paused = pageOpen;
    if (!pageOpen) return false;
    s.waiting = false;
    s.nextAt = now + 1000;
    return true;
}

bool MatchesKnownPools(const Infos& infos, std::uint32_t type, const Records& rows) {
    return std::all_of(rows.begin(), rows.end(), [&](const auto& record) {
        const auto pool = infos.pools.find(record.poolId);
        return pool == infos.pools.end() || !pool->second.gachaType || pool->second.gachaType == type;
    });
}

void Step(Context& c, native::Runtime& r, native::Object* manager, ULONGLONG now) {
    auto& s = c.sync;
    if (!s.waiting && now < s.nextAt) return;
    const auto delay = static_cast<ULONGLONG>(c.settings.pageDelay * 1000.0);
    const bool wasWaiting = s.waiting;
    if (YieldHistorySlot(s, game::HistoryPageOpen(r), now)) {
        if (wasWaiting) c.verifyAfter = s.sentAt + delay;
        s.previousReply.reset();
        s.candidate.reset();
        s.nextAt = std::max(s.nextAt, c.verifyAfter);
        return;
    }
    if (s.waiting && now - s.sentAt >= static_cast<ULONGLONG>(c.settings.replyTimeout * 1000.0)) {
        EndSync(c, kNoReply);
        return;
    }
    if (!c.replyChecked) { game::RequireRetainedReply(r); c.replyChecked = true; }
    auto* reply = game::CurrentReply(r, manager);
    if (s.waiting) {
        if (!reply || (s.previousReply && s.previousReply->Get() == reply)) return;
        auto page = game::ReadPage(r, reply, s.type);
        // A previously inactive pool may not appear in the login snapshot.
        // Resolve it before validating the whole page, never after the merge.
        Resolve(c, r, page.records);
        if (!MatchesKnownPools(c.infos, s.type, page.records) ||
            (page.hasMore && (page.records.empty() || !page.nextCursor || s.seenCursors.contains(page.nextCursor)))) {
            s.previousReply = std::make_unique<native::Root>(r, reply);
            return;
        }
        s.previousReply.reset();
        if (c.verifyAfter) {
            if (!s.candidate) {
                s.candidate = std::move(page);
                s.waiting = false;
                s.nextAt = c.verifyAfter = now + delay;
                return;
            }
            if (*s.candidate != page) {
                EndSync(c, kInconsistent);
                return;
            }
            s.candidate.reset();
            c.verifyAfter = 0;
        }
        s.waiting = false;
        game::Clear(r, manager);
        bool known{};
        const auto added = gachatracker::Merge(c.store, s.type, page.records, &known);
        s.added += added;
        ++s.pages;
        if (added) { c.unsaved = true; ++c.version; }
        const bool last = !page.hasMore || (!s.full && known);
        s.nextAt = now + delay;
        if (!last) {
            s.cursor = page.nextCursor;
            s.seenCursors.insert(s.cursor);
            return;
        }
        Save(c);
        if (s.queue.empty()) { EndSync(c, kNone); return; }
        s.type = s.queue.front();
        s.queue.pop_front();
        s.cursor = 0;
        s.seenCursors.clear();
        return;
    }
    // A pre-existing reply may belong to the native page. Keep only its
    // managed identity until a new notification arrives; do not erase it.
    if (reply) s.previousReply = std::make_unique<native::Root>(r, reply);
    game::Request(r, manager, s.type, s.cursor);
    s.waiting = true;
    s.sentAt = now;
}

void QueueLoad(Context& c) {
    if (!c.owner || c.loaded || c.loadQueued) return;
    c.loadQueued = QueueJob(c, {Job::Load, c.key, {}, nullptr});
    if (!c.loadQueued) Log(c, CABBIRD_CORE_LOG_LEVEL_V1_WARNING, "the saved history could not be queued for reading");
}

void SwitchAccount(Context& c, std::uint32_t owner) {
    if (c.sync.active) EndSync(c, kAccountChanged);
    Save(c);
    // Keep the old owner's records until Worker accepts their save; a rejected task
    // must not turn an account change into permanent loss of unsaved history.
    native::Require(!c.unsaved, "History save could not be queued before switching accounts");
    c.owner = owner;
    c.key = owner ? AccountKey(owner) : std::string{};
    c.loaded = false;
    c.loadQueued = false;
    c.unsaved = false;
    c.store.clear();
    c.pools.clear();
    c.draws.clear();
    c.baseline = false;
    c.lastSync = {};
    c.exported.store(nullptr);
    ++c.version;
    QueueLoad(c);
}

struct TickInput {
    Context* context{};
    std::shared_ptr<const Command> command;
    ULONGLONG now{};
    bool entered{};
};

CabbirdStatusV1 CABBIRD_CALL Tick(void* raw, const CabbirdIl2CppApiV2* api) noexcept {
    auto& input = *static_cast<TickInput*>(raw);
    auto& c = *input.context;
    input.entered = true;
    const auto now = input.now;
    native::Object* manager{};
    try {
        native::Runtime r(*api, &c.cache);
        const auto owner = cabbird::plugins::inventory::Owner(r);
        if (owner != c.owner) SwitchAccount(c, owner);
        if (!owner) { Publish(c, View::NoAccount); return Ok(); }
        if (!c.loaded) {
            QueueLoad(c);
            const auto file = c.loadedFile.load();
            if (!file || file->key != c.key) { Publish(c, View::Loading); return Ok(); }
            c.loadedFile.store(nullptr);
            c.store = file->store;
            c.loaded = true;
            c.loadQueued = false;
            c.resolveAll = true;
            ++c.version;
        }
        manager = game::Manager(r);
        if (!manager || !game::TablesReady(r)) {
            if (c.sync.active) EndSync(c, kUnavailable);
            Publish(c, View::Unavailable);
            return Ok();
        }
        if (c.resolveAll) {
            // Cleared only once it worked: a failed resolve is tried again on the next tick.
            Records all;
            for (const auto& [type, list] : c.store) if (list) all.insert(all.end(), list->begin(), list->end());
            Resolve(c, r, all);
            c.resolveAll = false;
        }
        if (const auto& command = input.command; command && command->accountKey == c.key) {
            if (command->type == Command::Cancel) {
                if (c.sync.active) EndSync(c, kCancelled);
                // A count increase observed on the same tick must not undo Stop.
                c.baseline = false;
                c.nextPoll = now;
            } else if (command->type == Command::Export) {
                if (!QueueJob(c, {Job::Export, c.key, c.store, c.publishedInfos, Language(c, c.settings.nameLanguage)}))
                    c.exported.store(std::make_shared<const ExportView>(ExportView{false, {}, c.key}));
            } else if (!c.sync.active) {
                std::vector<std::uint32_t> types;
                for (const auto& [type, name] : c.infos.types) types.push_back(type);
                BeginSync(c, std::move(types), command->type == Command::FullSync, now);
            }
        }
        if (now >= c.nextPoll) {
            c.pools = game::Pools(r, manager);
            Resolve(c, r, {});
            Watch(c, now);
            c.nextPoll = now + 2000;
        }
        if (c.sync.active) Step(c, r, manager, now);
        c.failures = 0;
        c.lastError.clear();
        Publish(c, View::Ready);
        return Ok();
    } catch (const std::exception& error) {
        // Before the world is ready these classes are missing; retry quietly and log a new reason once.
        try {
            if (c.lastError != error.what()) {
                c.lastError = error.what();
                Log(c, CABBIRD_CORE_LOG_LEVEL_V1_WARNING, c.lastError);
            }
            if (c.sync.active) EndSync(c, kUnavailable);
            c.retryAt = now + std::min<ULONGLONG>(30000, 2000ULL << std::min(c.failures++, 4));
            Publish(c, c.loaded ? View::Unavailable : View::Loading);
        } catch (...) {}
        return Status(CABBIRD_STATUS_V1_UNAVAILABLE);
    } catch (...) {
        return Status(CABBIRD_STATUS_V1_UNAVAILABLE);
    }
}

void CABBIRD_CALL Update(void* raw, double) noexcept {
    auto& c = *static_cast<Context*>(raw);
    try {
        if (auto settings = c.pendingSettings.exchange(nullptr)) {
            c.settings = *settings;
            if (!c.config.Queue(Json(c.settings))) Log(c, CABBIRD_CORE_LOG_LEVEL_V1_WARNING, "settings could not be queued");
        }
        const auto now = GetTickCount64();
        const auto seen = c.seenAt.load();
        // The window stamps seenAt on the Render thread, possibly just after `now` was read.
        const bool visible = seen != 0 && (now <= seen || now - seen < 1500);
        // A sync moves every few frames; an open window refreshes twice a second; otherwise only
        // the pull watch runs, every two seconds.
        const ULONGLONG every = c.sync.active ? 150 : visible ? 500 : c.settings.autoCapture ? 2000 : 0;
        auto command = c.command.exchange(nullptr);
        if (!command && (every == 0 || now < c.nextTick || now < c.retryAt)) return;
        c.nextTick = now + every;
        TickInput input{&c, std::move(command), now};
        static_cast<void>(c.il2cpp->with_runtime_v2(c.il2cpp->user, Tick, &input));
        if (!input.entered && input.command) {
            // Not in the game this frame; the command waits unless a newer one arrived.
            std::shared_ptr<const Command> empty;
            c.command.compare_exchange_strong(empty, input.command);
        }
    } catch (...) {}
}

// ---------------------------------------------------------------- Render domain

std::string RarityName(Context& c, int rarity) {
    switch (rarity) {
    case 4: return "SSR";
    case 3: return "SR";
    case 2: return "R";
    default: return c.text.Text("history.unknown", "Unknown rarity");
    }
}
std::string TypeName(Context& c, const Infos* infos, std::uint32_t type) {
    if (infos) if (const auto found = infos->types.find(type); found != infos->types.end() && !found->second.empty()) return found->second;
    return Format(c.text, "fallback.type", "Pool type {0}", {std::to_string(type)});
}
std::string ItemName(Context& c, const Infos& infos, const gachatracker::Item& item) {
    const auto found = infos.items.find(gachatracker::Key(item.type, item.id));
    return found != infos.items.end() && !found->second.name.empty() ? found->second.name :
        Format(c.text, "fallback.reward", "Reward {0}", {std::to_string(item.id)});
}
std::string PoolName(Context& c, const Infos& infos, std::uint32_t pool) {
    const auto found = infos.pools.find(pool);
    return found != infos.pools.end() && !found->second.name.empty() ? found->second.name :
        Format(c.text, "fallback.pool", "Pool {0}", {std::to_string(pool)});
}
std::string Decimal(double value) {
    char text[32]{};
    std::snprintf(text, sizeof(text), "%.1f", value);
    return text;
}

std::string SyncText(Context& c, const View& view) {
    const auto& s = view.sync;
    const auto type = TypeName(c, view.infos.get(), s.type);
    const auto pages = std::to_string(s.pages), added = std::to_string(s.added);
    if (s.active) {
        if (s.paused) return c.text.Text("sync.paused", "Paused while the game's gacha history page is open");
        const std::string_view args[]{type, pages, added};
        return c.text.Format("sync.progress", "Syncing {0}: {1} pages read, {2} new records", args);
    }
    if (!s.finished) return {};
    const std::string_view args[]{added};
    switch (s.code) {
    case kNone: return c.text.Format("sync.done", "Sync finished: {0} new records", args);
    case kNoReply: return c.text.Text("sync.no-reply", "Sync stopped: the server did not answer");
    case kInconsistent: return c.text.Text("sync.inconsistent", "History replies differed. Close the game's history page and sync again");
    case kAccountChanged: return c.text.Text("sync.account", "Sync stopped: the account changed");
    case kCancelled: return c.text.Format("sync.cancelled", "Sync stopped: {0} new records kept", args);
    default: return c.text.Text("sync.unavailable", "Sync stopped: the gacha data is not available");
    }
}

void DrawSettings(Context& c, const CabbirdUiServiceV1* ui) {
    auto& s = c.draft;
    const auto slider = [&](const char* key, const char* fallback, double& value, float low, float high) {
        auto current = static_cast<float>(value);
        if (ui->slider_float(ui->user, StringView(c.text.Text(key, fallback)), &current, low, high))
            value = std::clamp(static_cast<double>(current), static_cast<double>(low), static_cast<double>(high));
    };
    slider("cfg.page-delay", "Page interval (s)", s.pageDelay, 0.5f, 10.f);
    slider("cfg.timeout", "Reply timeout (s)", s.replyTimeout, 3.f, 30.f);
    int checked = s.autoCapture;
    if (ui->checkbox(ui->user, StringView(c.text.Text("cfg.auto-capture", "Record new pulls automatically")), &checked)) s.autoCapture = checked ? 1 : 0;
}

void DrawPity(Context& c, const CabbirdUiServiceV1* ui, const View& view, std::uint32_t type) {
    const auto& infos = *view.infos;
    const auto line = [&](const std::string& text) { ui->text_wrapped(ui->user, StringView(text)); };
    bool any{};
    const bool visible = ui->begin_child(ui->user, StringView("gacha-pity"), 0, 300, 0) != 0;
    struct End { const CabbirdUiServiceV1* ui; ~End() { ui->end_child(ui->user); } } end{ui};
    if (!visible) return;
    for (const auto& pool : view.pools) {
        const auto info = infos.pools.find(pool.id);
        if (info == infos.pools.end() || info->second.gachaType != type) continue;
        if (any) ui->separator(ui->user);
        any = true;
        line(Format(c.text, "pity.pool", "{0} · {1} pulls", {PoolName(c, infos, pool.id), std::to_string(pool.draws)}));
        for (const auto& pity : pool.pities) {
            const auto guarantee = infos.guarantees.find(pity.id);
            if (guarantee == infos.guarantees.end() || guarantee->second.count <= 0) continue;
            const auto desc = guarantee->second.desc.empty()
                ? Format(c.text, "pity.rule", "Guarantee {0}", {std::to_string(pity.id)})
                : gachatracker::PityText(guarantee->second.desc, guarantee->second.count);
            line(Format(c.text, "pity.line", "{0} · {1}/{2}",
                {desc, std::to_string(pity.count), std::to_string(guarantee->second.count)}));
        }
    }
    if (!any) line(c.text.Text("pity.empty", "No counters available for this pool type"));
}

void DrawType(Context& c, const CabbirdUiServiceV1* ui, const View& view, std::uint32_t type) {
    const auto line = [&](const std::string& text) { ui->text_wrapped(ui->user, StringView(text)); };
    const auto found = view.store.find(type);
    const auto records = found == view.store.end() ? nullptr : found->second;
    const auto& infos = *view.infos;
    const auto& settings = c.draft;
    const auto panel = [&](bool pity, const std::string& label) {
        if (ui->button_selected(ui->user, StringView(label), 0, 0, c.showPity == pity, 1)) c.showPity = pity;
    };
    panel(false, c.text.Text("tab.history", "Pull history"));
    ui->same_line(ui->user, 0, 8);
    panel(true, c.text.Text("tab.pity", "Pity counters"));
    if (c.showPity) {
        DrawPity(c, ui, view, type);
        return;
    }
    if (!records || records->empty()) {
        line(c.text.Text("history.empty", "No saved pulls. Select Sync to fetch your history"));
        return;
    }
    auto& cached = c.stats[type];
    if (cached.records != records || cached.version != view.version || cached.infos != view.infos) {
        cached.records = records;
        cached.version = view.version;
        cached.infos = view.infos;
        cached.stats = gachatracker::Compute(*records, infos);
        cached.unknown = std::count_if(cached.stats.pulls.begin(), cached.stats.pulls.end(),
            [](const auto& pull) { return pull.rarity < 2 || pull.rarity > gachatracker::kSsr; });
        cached.filter = -1;
    }
    const auto& s = cached.stats;
    line(Format(c.text, "stats.summary", "{0} pulls · SSR {1} · SR {2}",
        {std::to_string(s.total), std::to_string(s.ssr), std::to_string(s.sr)}));
    if (cached.unknown) {
        line(Format(c.text, "stats.unknown", "Rarity missing for {0} pulls. Rates and gaps may be incomplete",
            {std::to_string(cached.unknown)}));
    }
    if (s.ssr) {
        line(Format(c.text, "stats.since", "Pulls since SSR {0} · Since SR or better {1}",
            {std::to_string(s.sinceSsr), std::to_string(s.sinceSr)}));
        line(Format(c.text, "stats.rate", "Average {0} pulls per SSR · SSR rate {1}%",
            {Decimal(s.perSsr), Decimal(100.0 * s.ssr / s.total)}));
    } else {
        line(Format(c.text, "stats.no_ssr", "Pulls without SSR {0} · Without SR or better {1}",
            {std::to_string(s.sinceSsr), std::to_string(s.sinceSr)}));
    }
    if (s.upPools) line(Format(c.text, "stats.lost", "Off-banner SSR {0} of {1}",
        {std::to_string(s.lost), std::to_string(s.upPools)}));
    if (ui->input_text) {
        std::array<char, 96> buffer{};
        std::copy(settings.search.begin(), settings.search.end(), buffer.begin());
        if (ui->input_text(ui->user, StringView(c.text.Text("filter.name", "Name or pool")),
                           buffer.data(), buffer.size(), 0)) {
            c.draft.search = buffer.data();
            c.page = 0;
        }
        if (!settings.search.empty()) {
            ui->same_line(ui->user, 0, 6);
            if (ui->button_enabled(ui->user, StringView(c.text.Text("filter.clear", "Clear")), 0, 0, 1)) {
                c.draft.search.clear();
                c.page = 0;
            }
        }
    }
    const auto filterButton = [&](int value, const std::string& label) {
        if (value) ui->same_line(ui->user, 0, 6);
        if (ui->button_selected(ui->user, StringView(label + "###filter-" + std::to_string(value)),
                0, 0, settings.filter == value, 1) && settings.filter != value) {
            c.draft.filter = value;
            c.page = 0;
        }
    };
    filterButton(0, c.text.Text("filter.all", "All"));
    filterButton(1, c.text.Text("filter.sr", "SR and SSR"));
    filterButton(2, c.text.Text("filter.ssr", "SSR only"));

    // Keep the original draw numbers and gaps. Changing a filter never changes the totals.
    auto& shown = cached.shown;
    if (cached.filter != settings.filter || cached.search != settings.search) {
        shown.clear();
        const auto match = [&](const std::string& name) {
            return ui->filter_match ? ui->filter_match(ui->user, StringView(settings.search), StringView(name)) != 0
                                    : name.find(settings.search) != std::string::npos;
        };
        for (std::size_t n = s.pulls.size(); n-- > 0;) {
            const auto& pull = s.pulls[n];
            if ((settings.filter == 1 && pull.rarity < gachatracker::kSr) ||
                (settings.filter == 2 && pull.rarity < gachatracker::kSsr)) continue;
            if (!settings.search.empty() && !match(ItemName(c, infos, pull.item)) &&
                !match(PoolName(c, infos, pull.record->poolId))) continue;
            shown.push_back(n);
        }
        cached.search = settings.search;
        cached.filter = settings.filter;
    }
    if (shown.empty()) {
        line(c.text.Text("filter.none", "No matching pulls. Clear the search or select All"));
        return;
    }
    if (shown.size() <= kPageRows)
        line(Format(c.text, "filter.count", "{0} matching pulls", {std::to_string(shown.size())}));
    DrawPageControls(ui, c.text, shown.size(), kPageRows, c.page, "gacha-pulls");
    const auto start = c.page * kPageRows;
    const auto stop = std::min(shown.size(), start + kPageRows);
    const auto child = "gacha-history-" + std::to_string(type) + "-" +
        std::to_string(settings.filter) + "-" + std::to_string(c.page);
    const bool scroll = stop - start > 3;
    const bool visible = !scroll || ui->begin_child(ui->user, StringView(child), 0, 320, 0);
    struct End { const CabbirdUiServiceV1* ui; ~End() { if (ui) ui->end_child(ui->user); } } end{scroll ? ui : nullptr};
    if (!visible) return;
    for (auto i = start; i < stop; ++i) {
        if (i != start) ui->separator(ui->user);
        const auto& pull = s.pulls[shown[i]];
        auto rarity = RarityName(c, pull.rarity);
        if (pull.rarity >= gachatracker::kSsr) {
            const auto gap = std::to_string(pull.gap);
            rarity = pull.lost ? Format(c.text, "history.off", "Off-banner SSR in {0} pulls", {gap})
                               : Format(c.text, "history.gap", "SSR in {0} pulls", {gap});
        }
        line(Format(c.text, "history.pull", "#{0} · {1} · {2}",
            {std::to_string(shown[i] + 1), rarity, ItemName(c, infos, pull.item)}));
        line(Format(c.text, "history.details", "{0} · {1}",
            {gachatracker::TimeText(pull.record->time), PoolName(c, infos, pull.record->poolId)}));
    }
}

void CABBIRD_CALL Draw(void* raw, const CabbirdUiServiceV1* ui) noexcept {
    auto& c = *static_cast<Context*>(raw);
    try {
        if (!ui || ui->struct_size < cabbird::plugins::kUiPrefixBytes || !c.window.id) return;
        const automation::WindowFrame frame(c.windows, c.window);
        if (!frame) return;
        c.seenAt.store(GetTickCount64());
        const auto view = c.view.load();
        const auto before = c.draft;
        const auto send = [&](Command::Type type) {
            if (view) c.command.store(std::make_shared<const Command>(Command{type, view->accountKey}));
        };
        const bool ready = view && view->state == View::Ready && view->infos;
        const bool syncing = view && view->sync.active;

        if (syncing) {
            if (ui->button(ui->user, StringView(c.text.Text("action.stop", "Stop") + "###stop"), 0, 0)) send(Command::Cancel);
        } else {
            if (ui->button_enabled(ui->user, StringView(c.text.Text("action.sync", "Sync") + "###sync"), 0, 0, ready)) send(Command::Sync);
            ui->same_line(ui->user, 0, 8);
            if (ui->button_enabled(ui->user, StringView(c.text.Text("action.full-sync", "Sync everything again") + "###full"), 0, 0, ready))
                send(Command::FullSync);
        }
        ui->same_line(ui->user, 0, 8);
        if (ui->button_enabled(ui->user, StringView(c.text.Text("action.export", "Export JSON and CSV") + "###export"), 0, 0, ready))
            send(Command::Export);
        ui->same_line(ui->user, 0, 8);
        if (ui->button_selected(ui->user, StringView(c.text.Text("action.settings", "Settings & names") + "###settings"), 0, 0, c.showSettings, 1))
            c.showSettings = !c.showSettings;
        const int language = Language(c, c.draft.nameLanguage);
        if (c.showSettings) {
            ui->text(ui->user, StringView(c.text.Text("lang.label", "Names")));
            const std::array<std::pair<const char*, const char*>, 3> languages{{
                {"lang.game", "Game"}, {"lang.cn", "Simplified Chinese"}, {"lang.tw", "Traditional Chinese"}}};
            for (int value{}; value < static_cast<int>(languages.size()); ++value) {
                ui->same_line(ui->user, 0, 8);
                const auto& [key, fallback] = languages[static_cast<std::size_t>(value)];
                if (ui->button_selected(ui->user, StringView(c.text.Text(key, fallback) + "###lang-" + std::to_string(value)), 0, 0, language == value, 1))
                    c.draft.nameLanguage = value;
            }
            DrawSettings(c, ui);
            ui->separator(ui->user);
        }

        if (!view || view->state != View::Ready || !view->infos) {
            ui->text_wrapped(ui->user, StringView(view && view->state == View::Loading
                ? c.text.Text("status.loading", "Reading the saved history")
                : c.text.Text("status.not-ready", "Gacha data is not available yet")));
        } else {
            // The window draws a shallow copy whose names are in the chosen language.
            auto& shown = c.shown;
            if (shown.source != view->infos || shown.language != language) {
                shown.source = view->infos;
                shown.language = language;
                shown.localized = Localize(c, view->infos, language);
            }
            View named = *view;
            named.infos = shown.localized;
            if (const auto line = SyncText(c, named); !line.empty()) ui->text_wrapped(ui->user, StringView(line));
            if (const auto exported = c.exported.load(); exported && exported->accountKey == view->accountKey) {
                const std::string_view args[]{exported->files};
                ui->text_wrapped(ui->user, StringView(exported->ok
                    ? c.text.Format("export.done", "Exported to the plugin state folder: {0}", args)
                    : c.text.Text("export.failed", "The export could not be written")));
            }
            // Wrap long pool names instead of making players scroll a tab strip.
            // Older histories can include a type the client no longer lists.
            std::set<std::uint32_t> types;
            for (const auto& [type, name] : named.infos->types) types.insert(type);
            for (const auto& [type, records] : named.store) if (records && !records->empty()) types.insert(type);
            if (types.empty()) {
                ui->text_wrapped(ui->user, StringView(c.text.Text("history.no_pools", "No pools available. Try syncing again")));
            } else {
                if (!types.contains(c.tab)) { c.tab = *types.begin(); c.page = 0; }
                float width{}, height{};
                if (ui->get_window_size) ui->get_window_size(ui->user, &width, &height);
                const int columns = std::min(static_cast<int>(types.size()), std::max(2, static_cast<int>(width / 110)));
                if (ui->begin_table(ui->user, StringView("gacha-pools"), columns, 0, 0, 0)) {
                    struct End { const CabbirdUiServiceV1* ui; ~End() { ui->end_table(ui->user); } } end{ui};
                    for (const auto type : types) {
                        ui->table_next_column(ui->user);
                        const auto title = TypeName(c, named.infos.get(), type) + "###type-" + std::to_string(type);
                        if (ui->button_selected(ui->user, StringView(title), -1.f, 0, c.tab == type, 1) && c.tab != type) {
                            c.tab = type;
                            c.page = 0;
                        }
                    }
                }
                DrawType(c, ui, named, c.tab);
            }
        }
        // Settings are handed to the Game domain, which persists them; the window does no I/O.
        if (!(c.draft == before)) c.pendingSettings.store(std::make_shared<const Settings>(c.draft));
    } catch (...) {}
}

// ---------------------------------------------------------------- Lifecycle

CabbirdStatusV1 CABBIRD_CALL CleanupRuntime(void* raw, const CabbirdIl2CppApiV2*) noexcept {
    static_cast<Context*>(raw)->sync.previousReply.reset();
    return Ok();
}

CabbirdStatusV1 CABBIRD_CALL Cleanup(void* raw) noexcept {
    try {
        auto& c = *static_cast<Context*>(raw);
        if (c.sync.previousReply) {
            const auto status = c.il2cpp->with_runtime_v2(c.il2cpp->user, CleanupRuntime, &c);
            if (!Succeeded(status)) return status;
            if (c.sync.previousReply) return Status(CABBIRD_STATUS_V1_FAILED);
        }
        c.sync = {};
        return Ok();
    } catch (...) { return Status(CABBIRD_STATUS_V1_FAILED); }
}
CabbirdStatusV1 RegisterCleanup(Context& c) {
    if (c.cleanup.id) return Ok();
    return c.lifecycle->register_stop_cleanup(c.lifecycle->user, Cleanup, &c, &c.cleanup);
}

std::filesystem::path StateDirectory(const CabbirdPluginStateServiceV1* state) {
    std::size_t size{};
    auto status = state->directory(state->user, nullptr, &size);
    if (!Succeeded(status) && status.code != CABBIRD_STATUS_V1_BUFFER_TOO_SMALL) return {};
    std::string directory(size, '\0');
    if (!Succeeded(state->directory(state->user, directory.data(), &size))) return {};
    while (!directory.empty() && directory.back() == '\0') directory.pop_back();
    return std::filesystem::path(std::u8string_view(reinterpret_cast<const char8_t*>(directory.data()), directory.size()));
}

// Chinese names ship with the plugin; a missing file leaves the client's own names.
void LoadNames(Context& c) {
    std::size_t size{};
    auto status = c.core->plugin_directory(c.core->user, nullptr, &size);
    std::string directory(size, '\0');
    if ((Succeeded(status) || status.code == CABBIRD_STATUS_V1_BUFFER_TOO_SMALL) &&
        Succeeded(c.core->plugin_directory(c.core->user, directory.data(), &size))) {
        while (!directory.empty() && directory.back() == '\0') directory.pop_back();
        std::ifstream input(std::filesystem::path(std::u8string_view(reinterpret_cast<const char8_t*>(directory.data()), directory.size())) /
            "assets" / "gacha-names.json", std::ios::binary);
        const auto document = input ? Json::parse(input, nullptr, false) : Json{};
        c.books[1] = gachatracker::ReadNames(document, "zh-CN");
        c.books[2] = gachatracker::ReadNames(document, "zh-TW");
    }
    if (c.books[1].Empty() || c.books[2].Empty())
        Log(c, CABBIRD_CORE_LOG_LEVEL_V1_WARNING, "assets/gacha-names.json could not be read; the client's own names are shown");
}

CabbirdStatusV1 CABBIRD_CALL Load(const CabbirdHostApiV1* host, void** output) noexcept {
    if (!host || !output) return Status(CABBIRD_STATUS_V1_INVALID_ARGUMENT);
    *output = nullptr;
    try {
        auto c = std::make_unique<Context>();
        c->text = sdk::Localizer(host);
        c->core = Query<CabbirdCoreServiceV1>(host, CABBIRD_CORE_SERVICE_V1_ID);
        const auto* ui = Query<CabbirdUiServiceV1>(host, CABBIRD_UI_SERVICE_V1_ID);
        c->windows = Query<CabbirdWindowServiceV1>(host, CABBIRD_WINDOW_SERVICE_V1_ID);
        const auto extended = sdk::Host(host).Query<CabbirdIl2CppServiceV2>(CABBIRD_IL2CPP_SERVICE_V2_ID, 2);
        c->il2cpp = extended && extended->struct_size >= sizeof(*extended.get()) ? extended.get() : nullptr;
        c->lifecycle = Query<CabbirdGameLifecycleServiceV1>(host, CABBIRD_GAME_LIFECYCLE_SERVICE_V1_ID);
        c->scheduler = Query<CabbirdSchedulerServiceV1>(host, CABBIRD_SCHEDULER_SERVICE_V1_ID);
        const auto* state = Query<CabbirdPluginStateServiceV1>(host, CABBIRD_PLUGIN_STATE_SERVICE_V1_ID);
        if (!c->core || !c->core->log || !c->core->plugin_directory ||
            !ui || !ui->button || !ui->button_enabled || !ui->button_selected || !ui->checkbox || !ui->slider_float ||
            !ui->text || !ui->text_wrapped || !ui->same_line || !ui->separator ||
            !ui->begin_child || !ui->end_child || !ui->begin_table || !ui->table_next_column || !ui->end_table ||
            !c->windows || !c->windows->register_window || !c->windows->release_window || !c->windows->begin || !c->windows->end ||
            !c->il2cpp || !c->il2cpp->with_runtime_v2 ||
            !c->lifecycle || !c->lifecycle->register_stop_cleanup || !c->lifecycle->unregister_stop_cleanup ||
            !c->scheduler || !c->scheduler->schedule || !state || !state->directory)
            return Status(CABBIRD_STATUS_V1_UNAVAILABLE);
        c->stateDirectory = StateDirectory(state);
        LoadNames(*c);
        if (c->stateDirectory.empty()) return Status(CABBIRD_STATUS_V1_UNAVAILABLE);
        const auto bound = c->config.Bind(host, kSettingsId, Schema());
        if (!Succeeded(bound)) return bound;
        if (const auto saved = c->config.Read()) {
            bool restored{};
            try {
                const auto settings = saved->get<Settings>();
                if (Valid(settings)) { c->settings = settings; restored = true; }
            } catch (...) {}
            if (!restored) Log(*c, CABBIRD_CORE_LOG_LEVEL_V1_WARNING, "saved settings are invalid; defaults retained");
        }
        c->draft = c->settings;
        const auto cleanup = RegisterCleanup(*c);
        if (!Succeeded(cleanup)) return cleanup;
        *output = c.release();
        return Ok();
    } catch (...) { return Status(CABBIRD_STATUS_V1_FAILED); }
}

CabbirdStatusV1 CABBIRD_CALL Start(void* raw) noexcept {
    auto& c = *static_cast<Context*>(raw);
    try {
        const auto cleanup = RegisterCleanup(c);
        if (!Succeeded(cleanup)) return cleanup;
        CabbirdWindowSpecV1 spec{sizeof(spec)};
        spec.id = StringView("gacha-tracker-main");
        const auto title = c.text.Text("window.title", "Gacha Tracker");
        spec.title = StringView(title);
        spec.initial_width = 900; spec.initial_height = 620;
        spec.minimum_width = 320; spec.minimum_height = 320;
        return c.windows->register_window(c.windows->user, &spec, &c.window);
    } catch (...) { return Status(CABBIRD_STATUS_V1_FAILED); }
}

// Every step runs even when an earlier one fails; the first failure is returned.
CabbirdStatusV1 CABBIRD_CALL Stop(void* raw, std::uint32_t) noexcept {
    auto& c = *static_cast<Context*>(raw);
    CabbirdStatusV1 result = Ok();
    const auto keep = [&](const CabbirdStatusV1& status) {
        if (!Succeeded(status) && status.code != CABBIRD_STATUS_V1_NOT_FOUND && Succeeded(result)) result = status;
    };
    try {
        if (const auto pending = c.pendingSettings.exchange(nullptr)) {
            c.settings = *pending;
            static_cast<void>(c.config.Queue(Json(c.settings)));
        }
        if (!c.config.Stop()) {
            Log(c, CABBIRD_CORE_LOG_LEVEL_V1_WARNING, "settings could not be saved");
            keep(Status(CABBIRD_STATUS_V1_FAILED));
        }
    } catch (...) { keep(Status(CABBIRD_STATUS_V1_FAILED)); }
    try {
        // The host cancels Worker tasks that have not started before Stop, so saves still queued are
        // written here, the latest per account, together with records added since the last one.
        std::vector<Job> queued;
        {
            std::scoped_lock lock(c.jobMutex);
            queued.swap(c.jobs);
            c.jobScheduled = false;
        }
        auto saves = std::move(c.failedSaves);
        for (auto& job : queued) if (job.kind == Job::Save) saves[job.key] = std::move(job.store);
        if (c.unsaved && !c.key.empty()) saves[c.key] = c.store;
        c.failedSaves = std::move(saves);
        for (auto it = c.failedSaves.begin(); it != c.failedSaves.end();) {
            bool written{};
            try { written = WriteFile(c.stateDirectory / (it->first + ".json"), gachatracker::ToJson(it->second).dump()); }
            catch (...) {}
            if (written) it = c.failedSaves.erase(it);
            else {
                Log(c, CABBIRD_CORE_LOG_LEVEL_V1_WARNING, "the history could not be saved");
                keep(Status(CABBIRD_STATUS_V1_FAILED));
                ++it;
            }
        }
    } catch (...) { keep(Status(CABBIRD_STATUS_V1_FAILED)); }
    try {
        if (c.window.id) keep(c.windows->release_window(c.windows->user, c.window));
    } catch (...) { keep(Status(CABBIRD_STATUS_V1_FAILED)); }
    c.window = {};
    try {
        if (c.cleanup.id) keep(c.lifecycle->unregister_stop_cleanup(c.lifecycle->user, c.cleanup));
    } catch (...) { keep(Status(CABBIRD_STATUS_V1_FAILED)); }
    c.cleanup = {};
    try {
        c.command.store(nullptr);
        c.view.store(nullptr);
        c.loadedFile.store(nullptr);
        c.exported.store(nullptr);
        c.pendingSettings.store(nullptr);
        c.seenAt.store(0);
        c.tables.Clear();
        c.cache = native::Cache{};
        c.owner = 0;
        c.key.clear();
        c.loaded = c.loadQueued = c.resolveAll = c.unsaved = c.baseline = c.replyChecked = false;
        c.store.clear();
        c.infos = {};
        c.publishedInfos.reset();
        c.pools.clear();
        c.draws.clear();
        c.sync = {};
        c.lastSync = {};
        c.nextTick = c.nextPoll = c.retryAt = c.verifyAfter = 0;
        c.failures = 0;
        c.lastError.clear();
        c.stats.clear();
        c.shown = {};
        c.page = 0;
        std::scoped_lock lock(c.jobMutex);
        c.jobs.clear();
        c.jobScheduled = false;
    } catch (...) { keep(Status(CABBIRD_STATUS_V1_FAILED)); }
    return result;
}

void CABBIRD_CALL Unload(void* raw) noexcept {
    try { delete static_cast<Context*>(raw); } catch (...) {}
}
} // namespace

CABBIRD_SDK_EXPORT CabbirdStatusV1 CABBIRD_CALL CabbirdPluginEntryV1(CabbirdPluginDescriptorV1* d) {
    if (!d || d->struct_size < sizeof(*d) || d->api_major != CABBIRD_PLUGIN_API_V1_MAJOR)
        return Status(CABBIRD_STATUS_V1_INVALID_ARGUMENT);
    d->id = StringView(kId);
    d->name = StringView("Gacha Tracker");
    d->author = StringView("Sakuya / CarolBicsi");
    d->version = StringView("0.1.2");
    d->struct_size = sizeof(*d);
    d->api_minor = CABBIRD_PLUGIN_API_V1_MINOR;
    d->on_load = Load;
    d->on_start = Start;
    d->on_stop = Stop;
    d->on_unload = Unload;
    d->on_update = Update;
    d->on_draw = Draw;
    return Ok();
}
