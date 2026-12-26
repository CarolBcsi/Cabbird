#include <cabbird/plugin_support/native_runtime.hpp>
#include <cabbird/sdk/config_save_queue.hpp>
#include "calendar_data.hpp"

#include <cabbird/sdk/cpp.hpp>
#include <cabbird/sdk/localization.hpp>
#include <cabbird/sdk/services/platform.h>
#include <cabbird/sdk/services/plugin_state.h>
#include <cabbird/sdk/services/unity_method_hook.h>
#include <nlohmann/json.hpp>

#include <windows.h>

#include <algorithm>
#include <array>
#include <atomic>
#include <charconv>
#include <chrono>
#include <cstddef>
#include <cstdint>
#include <cstdio>
#include <cstring>
#include <ctime>
#include <filesystem>
#include <fstream>
#include <map>
#include <memory>
#include <mutex>
#include <optional>
#include <set>
#include <sstream>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

namespace {

using cabbird::sdk::Ok;
using cabbird::sdk::StringView;
using cabbird::sdk::Succeeded;
namespace rt {
using Object = cabbird::plugins::native::Object;
using ClassInfo = cabbird::plugins::native::ClassInfo;

class Runtime final : public cabbird::plugins::native::Runtime {
public:
    using Base = cabbird::plugins::native::Runtime;
    using Base::Base;

    [[nodiscard]] ClassInfo* ClassOf(Object* object) const {
        return object ? Api().v1.il2cpp_object_get_class(object) : nullptr;
    }

    [[nodiscard]] std::optional<std::string> ReadString(Object* object) const {
        if (!object || TypeName(object) != "System.String") return std::nullopt;
        return View().ReadString(object);
    }

    Object* GetProperty(Object* object, std::string_view name, std::string_view type) {
        if (!object) throw std::runtime_error("Managed property receiver is null");
        return Invoke(Method(ClassOf(object), "get_" + std::string(name), type), object);
    }

    template <class T>
    T PropertyValue(Object* object, std::string_view name, std::string_view type = cabbird::plugins::native::ScalarName<T>()) {
        return Value<T>(GetProperty(object, name, type), type);
    }
};
}

CabbirdStatusV1 MakeStatus(std::uint32_t code) noexcept {
    return {code, 0u, {nullptr, 0u}};
}

#define HAS_UI_FIELD(table, field) \
    ((table) != nullptr && \
     (table)->struct_size >= offsetof(CabbirdUiServiceV1, field) + sizeof((table)->field) && \
     (table)->field != nullptr)

std::string ReportDate(const SYSTEMTIME& local) {
    using namespace std::chrono;
    const year_month_day day{year{local.wYear}, month{local.wMonth}, std::chrono::day{local.wDay}};
    if (!day.ok()) return {};
    // Subtract a calendar day before 04:00, even across a DST change.
    const year_month_day date{sys_days{day} - days{local.wHour < 4 ? 1 : 0}};
    char text[32]{};
    std::snprintf(text, sizeof(text), "%04d-%02u-%02u", int(date.year()), unsigned(date.month()), unsigned(date.day()));
    return text;
}

std::string LocalDate() {
    SYSTEMTIME now{};
    GetLocalTime(&now);
    return ReportDate(now);
}

std::string CalendarDayText(const cabbird::sdk::Localizer& text, const SYSTEMTIME& now) {
    std::string out;
    const auto add = [&](const char* key, const char* fallback) {
        if (!out.empty()) out += " · ";
        out += text.Text(key, fallback);
    };
    struct FixedHoliday { unsigned month, day; const char* key; const char* fallback; };
    static constexpr FixedHoliday holidays[] = {
        {1, 1, "calendar.fixed.new_year", "New Year's Day"},
        {2, 14, "calendar.fixed.valentine", "Valentine's Day"},
        {3, 8, "calendar.fixed.womens_day", "Women's Day"},
        {3, 12, "calendar.fixed.arbor_day", "Arbor Day"},
        {4, 1, "calendar.fixed.april_fools", "April Fools' Day"},
        {5, 1, "calendar.fixed.labour_day", "Labour Day"},
        {5, 4, "calendar.fixed.youth_day", "Youth Day"},
        {6, 1, "calendar.fixed.childrens_day", "Children's Day"},
        {7, 1, "calendar.fixed.party_day", "CPC Founding Day"},
        {8, 1, "calendar.fixed.army_day", "Army Day"},
        {9, 10, "calendar.fixed.teachers_day", "Teachers' Day"},
        {10, 1, "calendar.fixed.national_day", "National Day"},
        {10, 31, "calendar.fixed.halloween", "Halloween"},
        {12, 24, "calendar.fixed.christmas_eve", "Christmas Eve"},
        {12, 25, "calendar.fixed.christmas", "Christmas Day"},
    };
    for (const auto& holiday : holidays)
        if (holiday.month == now.wMonth && holiday.day == now.wDay) add(holiday.key, holiday.fallback);
    if (now.wYear >= 1900 && now.wYear <= 2099) {
        const auto& festivals = skd_calendar::kLunarFestivalMD[now.wYear - 1900];
        for (std::size_t i = 0; i < 9; ++i) {
            const unsigned value = festivals[i];
            if ((value >> 8) == now.wMonth && (value & 0xffu) == now.wDay)
                add(skd_calendar::kLunarFestivalKeys[i], skd_calendar::kLunarFestivalFallback[i]);
        }
    }
    if (now.wYear >= 1900 && now.wYear <= 2100) {
        const auto& days = skd_calendar::kSolarTermDays[now.wYear - 1900];
        for (std::size_t i = 0; i < 24; ++i) {
            if ((i / 2 + 1) == now.wMonth && days[i] == now.wDay) {
                add(skd_calendar::kSolarTermKeys[i], skd_calendar::kSolarTermFallback[i]);
                break;
            }
        }
    }
    return out;
}

// Capture details are snapshots so records can still be opened after a pet leaves the store.
struct CaptureEntry {
    std::uint64_t guid{};
    std::int32_t configId{};
    std::uint32_t special{};
    std::int32_t lv{};
    std::uint32_t exp{}, rank{}, favorLv{}, favorVal{}, grade{};
    std::string gradeLetter;
    std::string caughtAt, name, desc;
    struct SixStat {
        float base{}, extra{};
        bool operator==(const SixStat&) const = default;
    };
    std::array<SixStat, 6> six{};
    bool hasSix{};
    std::uint32_t speed{};
    std::uint32_t catchItem{};
    std::optional<std::uint32_t> catchLevel;
    float baseSpeed{};
    std::int32_t height{};
    std::int32_t bodyType{};
    std::int32_t petStage{};
    std::vector<std::int32_t> races;
    std::vector<std::int32_t> elements;
    std::vector<std::string> raceNames;
    std::vector<std::string> elementNames;
    std::vector<std::string> factorNames;
    std::vector<char> factorInnate;
    std::vector<std::string> talentNames;
    std::vector<std::string> talentDescriptions;
    std::array<std::int32_t, 6> gradeLevels{};
    std::vector<std::pair<std::int32_t, std::int32_t>> laborGrades;
    bool operator==(const CaptureEntry&) const = default;
};

std::string CaptureSourceText(const cabbird::sdk::Localizer& text, const CaptureEntry& entry) {
    if (!entry.catchLevel) return text.Text("source.unknown", "Unknown");
    return *entry.catchLevel == 0u ? text.Text("source.egg", "Hatched")
                                   : text.Text("source.wild", "Captured");
}

struct Ledger {
    bool baseline{};
    std::string date;
    std::uint64_t total{};
    // Index = PetSpecialType - 1: 1 异色, 2 闪光, 3 异色闪光, 4 星彩, 5 星彩闪光.
    std::array<std::uint64_t, 5> exact{};
    std::uint64_t normalKills{}, eliteKills{}, bossKills{};
    std::set<std::uint64_t> seen;
    std::vector<CaptureEntry> captures;
};

struct DailyRecords {
    Ledger ledger;
    std::uint64_t baselineCount{};
    std::set<std::uint64_t> killedUnits;
    std::vector<CaptureEntry> normalCaptures, eggCaptures;
    std::string normalDate, eggDate;
    std::set<std::uint64_t> normalSeen;
    bool normalBaseline{};
};

using PlayerRecords = std::map<std::string, DailyRecords>;

struct Context : DailyRecords {
    explicit Context(const CabbirdHostApiV1* host) : text(host) {}

    cabbird::sdk::Localizer text;
    const CabbirdCoreServiceV1* core{};
    const CabbirdUiServiceV1* ui{};
    const CabbirdWindowServiceV1* windows{};
    const CabbirdIl2CppServiceV2* il2cpp{};
    const CabbirdUnityMethodHookServiceV1* hooks{};
    const CabbirdStorageServiceV1* storage{};
    const CabbirdSchedulerServiceV1* scheduler{};
    CabbirdUnityMethodHookInfoV1 deathHookInfo{sizeof(CabbirdUnityMethodHookInfoV1)};
    CabbirdUnityMethodHookInfoV1 dyingHookInfo{sizeof(CabbirdUnityMethodHookInfoV1)};
    std::uint64_t nextDeathHookTry{};
    inline static std::atomic<Context*> active{};
    CabbirdGenerationHandleV1 window{};
    std::atomic<bool> running{};
    std::mutex mutex;
    bool waiting{true};
    std::string account;
    PlayerRecords inactive;
    std::optional<DailyRecords> legacy, upstreamLegacy;
    int archive{};
    int skdPage{};
    std::uint64_t selectedCapture{}, selectedNormal{}, selectedEgg{};
    std::int32_t selectedLabor{};
    cabbird::sdk::ConfigSaveQueue settings;
    std::mutex persistMutex;
    std::string pendingLedger, pendingNormal, pendingEgg;
    std::set<std::string> loadPlayers, savePlayers;
    CabbirdGenerationHandleV1 persistTask{};
    bool persistStopping{};
    std::chrono::steady_clock::time_point nextPoll{};
};

void CABBIRD_CALL PersistTask(void* raw, CabbirdGenerationHandleV1 task) noexcept;
std::string SerializeLedger(const Ledger& ledger);
std::string SerializeCaptures(const std::vector<CaptureEntry>& captures, bool eggs, std::string_view date,
                              const std::set<std::uint64_t>* normalSeen = nullptr,
                              bool normalBaseline = false);

constexpr std::string_view kLedgerPath = "daily-ledger.txt";
constexpr std::string_view kNormalPath = "normal-captures.tsv";
constexpr std::string_view kEggPath = "egg-captures.tsv";
std::string PlayerPath(const std::string& id) { return "daily-" + id + ".json"; }

enum class StateRead { Missing, Present, Failed };

StateRead ReadState(const CabbirdStorageServiceV1* storage, std::string_view path, std::string& output) {
    std::size_t size{};
    auto status = storage->read(storage->user, StringView(path), {nullptr, 0}, &size);
    if (status.code == CABBIRD_STATUS_V1_NOT_FOUND) return StateRead::Missing;
    if ((!Succeeded(status) && status.code != CABBIRD_STATUS_V1_BUFFER_TOO_SMALL) || size == 0)
        return StateRead::Failed;
    output.resize(size);
    status = storage->read(storage->user, StringView(path),
        {reinterpret_cast<std::uint8_t*>(output.data()), output.size()}, &size);
    if (!Succeeded(status) || size == 0 || size > output.size()) {
        output.clear();
        return StateRead::Failed;
    }
    output.resize(size);
    return StateRead::Present;
}

void LogPersistFailure(Context& c, std::string_view path, std::uint32_t code,
                       std::string_view operation = "write") noexcept {
    try {
        if (!c.core || !c.core->log) return;
        const std::string message = "SpecialKiboDaily storage " + std::string(operation) + " failed for " + std::string(path) +
            " (status " + std::to_string(code) + ")";
        c.core->log(c.core->user, CABBIRD_CORE_LOG_LEVEL_V1_WARNING, StringView(message));
    } catch (...) {}
}

bool HasPendingWrites(const Context& c) noexcept {
    return !c.loadPlayers.empty() || !c.savePlayers.empty() ||
        !c.pendingLedger.empty() || !c.pendingNormal.empty() || !c.pendingEgg.empty();
}

// Called with persistMutex held, including when replacing a completed task.
void SchedulePersistLocked(Context& c, std::uint32_t delay) noexcept {
    if (c.persistStopping || c.persistTask.id || !HasPendingWrites(c)) return;
    CabbirdGenerationHandleV1 task{};
    const auto status = c.scheduler->schedule(c.scheduler->user, delay, PersistTask, &c, &task);
    if (Succeeded(status) && task.id) c.persistTask = task;
    else LogPersistFailure(c, "pending state", status.code, "schedule");
}

// All three categories for a player share a single atomic document. This
// keeps the hatch list and the seen GUIDs in sync across a failed write.
std::string SerializePlayer(const DailyRecords& day) {
    return nlohmann::json{
        {"version", 1}, {"baseline", day.ledger.baseline}, {"baselineCount", day.baselineCount},
        {"ledger", SerializeLedger(day.ledger)},
        {"normal", SerializeCaptures(day.normalCaptures, false, day.normalDate, &day.normalSeen, day.normalBaseline)},
        {"eggs", SerializeCaptures(day.eggCaptures, true, day.eggDate)}
    }.dump();
}

bool ReadPlayer(Context& c, const std::string& key);

bool FlushPersist(Context& c) {
    std::set<std::string> loadPlayers, savePlayers;
    std::string ledger, normal, eggs;
    {
        std::scoped_lock lock(c.persistMutex);
        loadPlayers.swap(c.loadPlayers);
        savePlayers.swap(c.savePlayers);
        ledger.swap(c.pendingLedger);
        normal.swap(c.pendingNormal);
        eggs.swap(c.pendingEgg);
    }
    // Copy the old config files to plugin-state once. Their content is
    // immutable from this point, including after an account switch.
    const auto migrate = [&](std::string_view path, std::string& bytes) {
        if (bytes.empty()) return;
        const auto status = c.storage->write_atomic(c.storage->user, StringView(path),
            {reinterpret_cast<const std::uint8_t*>(bytes.data()), bytes.size()});
        if (Succeeded(status)) bytes.clear();
        else LogPersistFailure(c, path, status.code);
    };
    migrate(kLedgerPath, ledger);
    migrate(kNormalPath, normal);
    migrate(kEggPath, eggs);
    for (const auto& id : loadPlayers) {
        bool loaded{};
        try { loaded = ReadPlayer(c, id); } catch (...) {}
        // Never overwrite an unreadable file with an empty day. A later
        // scan may request another read once the storage error is fixed.
        if (!loaded) LogPersistFailure(c, "player history", CABBIRD_STATUS_V1_FAILED, "read");
    }
    for (auto it = savePlayers.begin(); it != savePlayers.end();) {
        auto status = MakeStatus(CABBIRD_STATUS_V1_FAILED);
        try {
            DailyRecords day;
            {
                std::scoped_lock lock(c.mutex);
                const auto& active = static_cast<const DailyRecords&>(c);
                day = *it == c.account ? active : c.inactive.at(*it);
            }
            const auto bytes = SerializePlayer(day);
            status = c.storage->write_atomic(c.storage->user, StringView(PlayerPath(*it)),
                {reinterpret_cast<const std::uint8_t*>(bytes.data()), bytes.size()});
        } catch (...) {}
        if (Succeeded(status)) it = savePlayers.erase(it);
        else {
            LogPersistFailure(c, "player history", status.code);
            ++it;
        }
    }
    if (ledger.empty() && normal.empty() && eggs.empty() && savePlayers.empty()) return true;
    std::scoped_lock lock(c.persistMutex);
    c.savePlayers.merge(savePlayers);
    if (c.pendingLedger.empty()) c.pendingLedger.swap(ledger);
    if (c.pendingNormal.empty()) c.pendingNormal.swap(normal);
    if (c.pendingEgg.empty()) c.pendingEgg.swap(eggs);
    return false;
}

void CABBIRD_CALL PersistTask(void* raw, CabbirdGenerationHandleV1 task) noexcept {
    auto& c = *static_cast<Context*>(raw);
    bool saved{};
    try {
        saved = FlushPersist(c);
    } catch (...) { LogPersistFailure(c, "pending state", CABBIRD_STATUS_V1_FAILED); }
    try {
        std::scoped_lock lock(c.persistMutex);
        if (c.persistTask.id != task.id || c.persistTask.generation != task.generation) return;
        c.persistTask = {};
        SchedulePersistLocked(c, saved ? 0u : 1000u);
    } catch (...) { LogPersistFailure(c, "pending state", CABBIRD_STATUS_V1_FAILED, "schedule"); }
}

void SavePlayer(Context& c) {
    std::scoped_lock lock(c.persistMutex);
    c.savePlayers.insert(c.account);
    SchedulePersistLocked(c, 0u);
}

std::string EncodeCaptureDetails(const CaptureEntry& entry) {
    nlohmann::json details{
        {"gradeLetter", entry.gradeLetter}, {"gradeLevels", entry.gradeLevels},
        {"speed", entry.speed}, {"baseSpeed", entry.baseSpeed}, {"catchItem", entry.catchItem},
        {"height", entry.height}, {"bodyType", entry.bodyType}, {"petStage", entry.petStage},
        {"races", entry.races}, {"elements", entry.elements},
        {"raceNames", entry.raceNames}, {"elementNames", entry.elementNames},
        {"factorNames", entry.factorNames}, {"factorInnate", entry.factorInnate},
        {"talentNames", entry.talentNames}, {"talentDescriptions", entry.talentDescriptions},
        {"laborGrades", entry.laborGrades},
    };
    if (entry.catchLevel) details["catchLevel"] = *entry.catchLevel;
    if (entry.hasSix) {
        auto& six = details["six"] = nlohmann::json::array();
        for (const auto& stat : entry.six) six.push_back({stat.base, stat.extra});
    }
    return details.dump(-1, ' ', false, nlohmann::json::error_handler_t::replace);
}

void DecodeCaptureDetails(CaptureEntry& entry, std::string_view encoded) {
    const auto details = nlohmann::json::parse(encoded);
    details.at("gradeLetter").get_to(entry.gradeLetter);
    details.at("gradeLevels").get_to(entry.gradeLevels);
    details.at("speed").get_to(entry.speed);
    details.at("baseSpeed").get_to(entry.baseSpeed);
    details.at("catchItem").get_to(entry.catchItem);
    details.at("height").get_to(entry.height);
    details.at("bodyType").get_to(entry.bodyType);
    details.at("petStage").get_to(entry.petStage);
    details.at("races").get_to(entry.races);
    details.at("elements").get_to(entry.elements);
    details.at("raceNames").get_to(entry.raceNames);
    details.at("elementNames").get_to(entry.elementNames);
    details.at("factorNames").get_to(entry.factorNames);
    details.at("factorInnate").get_to(entry.factorInnate);
    details.at("talentNames").get_to(entry.talentNames);
    details.at("talentDescriptions").get_to(entry.talentDescriptions);
    details.at("laborGrades").get_to(entry.laborGrades);
    if (const auto level = details.find("catchLevel"); level != details.end())
        entry.catchLevel = level->get<std::uint32_t>();
    if (const auto six = details.find("six"); six != details.end()) {
        if (!six->is_array() || six->size() != entry.six.size())
            throw std::runtime_error("Invalid six-stat capture snapshot");
        for (std::size_t i{}; i < entry.six.size(); ++i) {
            const auto pair = six->at(i).get<std::array<float, 2>>();
            entry.six[i] = {pair[0], pair[1]};
        }
        entry.hasSix = true;
    }
}

std::string SerializeLedger(const Ledger& ledger) {
    std::ostringstream out;
    out << "SKD5 " << ledger.date << " " << ledger.total;
    for (const auto count : ledger.exact) out << " " << count;
    out << " " << ledger.normalKills << " " << ledger.eliteKills << " " << ledger.bossKills
        << " " << ledger.seen.size() << "\n";
    for (const auto guid : ledger.seen) out << guid << "\n";
    for (const auto& entry : ledger.captures) {
        out << "CAPTURE\t" << entry.guid << "\t" << entry.configId << "\t" << entry.special << "\t"
            << entry.caughtAt << "\t" << entry.lv << "\t" << entry.exp << "\t" << entry.rank << "\t"
            << entry.favorLv << "\t" << entry.favorVal << "\t" << entry.grade << "\t"
            << entry.name << "\t" << entry.desc << "\t" << EncodeCaptureDetails(entry) << "\n";
    }
    return out.str();
}

bool LoadLedger(DailyRecords& c, std::string_view bytes) noexcept {
    try {
        std::istringstream in{std::string(bytes)};
        std::string magic, date;
        std::uint64_t total{};
        std::array<std::uint64_t, 5> exact{};
        std::uint64_t normalKills{}, eliteKills{}, bossKills{};
        std::size_t count{};
        if (!(in >> magic >> date >> total)) return false;
        if (magic == "SKD5" || magic == "SKD4") {
            for (auto& value : exact) if (!(in >> value)) return false;
            if (!(in >> normalKills >> eliteKills >> bossKills)) return false;
            if (!(in >> count)) return false;
        } else if (magic == "SKD3") {
            for (auto& value : exact) if (!(in >> value)) return false;
            if (!(in >> normalKills >> bossKills)) return false;
            if (!(in >> count)) return false;
        } else if (magic == "SKD2") {
            for (auto& value : exact) if (!(in >> value)) return false;
            if (!(in >> count)) return false;
        } else if (magic == "SKD1") {
            // The old format only had overlapping aggregates; keep its total and seen guids,
            // but the exact five-way breakdown starts from zero.
            std::uint64_t oldColor{}, oldStar{}, oldFlash{};
            if (!(in >> oldColor >> oldStar >> oldFlash >> count)) return false;
        } else return false;
        std::set<std::uint64_t> seen;
        for (std::size_t i{}; i < count; ++i) {
            std::uint64_t guid{};
            if (!(in >> guid)) return false;
            seen.insert(guid);
        }
        std::vector<CaptureEntry> captures;
        {
            std::string line;
            std::getline(in, line);
            while (std::getline(in, line)) {
                if (line.rfind("CAPTURE\t", 0) != 0) continue;
                std::vector<std::string> fields;
                std::size_t begin = 8;
                while (begin <= line.size()) {
                    auto end = line.find('\t', begin);
                    if (end == std::string::npos) end = line.size();
                    fields.push_back(line.substr(begin, end - begin));
                    if (end == line.size()) break;
                    begin = end + 1;
                }
                const bool hasSource = magic == "SKD4" && fields.size() == 13u;
                if (!hasSource && fields.size() != (magic == "SKD5" ? 13u : 12u)) return false;
                try {
                    CaptureEntry entry{};
                    entry.guid = std::stoull(fields[0]);
                    entry.configId = std::stoi(fields[1]);
                    entry.special = static_cast<std::uint32_t>(std::stoul(fields[2]));
                    entry.caughtAt = fields[3];
                    entry.lv = std::stoi(fields[4]);
                    entry.exp = static_cast<std::uint32_t>(std::stoul(fields[5]));
                    entry.rank = static_cast<std::uint32_t>(std::stoul(fields[6]));
                    entry.favorLv = static_cast<std::uint32_t>(std::stoul(fields[7]));
                    entry.favorVal = static_cast<std::uint32_t>(std::stoul(fields[8]));
                    entry.grade = static_cast<std::uint32_t>(std::stoul(fields[9]));
                    entry.name = fields[10];
                    entry.desc = fields[11];
                    if (magic == "SKD5") DecodeCaptureDetails(entry, fields[12]);
                    else if (hasSource) {
                        if (fields[12] == "egg") entry.catchLevel = 0u;
                        else if (fields[12] == "wild") entry.catchLevel = 1u;
                        else if (fields[12] != "unknown") return false;
                    }
                    captures.push_back(std::move(entry));
                } catch (...) { return false; }
            }
        }
        c.ledger.baseline = true;
        c.ledger.date = std::move(date);
        c.ledger.total = total;
        c.ledger.exact = exact;
        c.ledger.normalKills = normalKills;
        c.ledger.eliteKills = eliteKills;
        c.ledger.bossKills = bossKills;
        c.ledger.seen = std::move(seen);
        c.ledger.captures = std::move(captures);
        c.baselineCount = c.ledger.seen.size();
        return true;
} catch (...) { return false; }
}

std::string SerializeCaptures(const std::vector<CaptureEntry>& captures, bool eggs, std::string_view date,
                              const std::set<std::uint64_t>* normalSeen, bool normalBaseline) {
    std::ostringstream out;
    if (eggs) out << "SKE2 " << date << '\n';
    else {
        const auto& seen = normalSeen ? *normalSeen : std::set<std::uint64_t>{};
        out << "SKN3 " << date << ' ' << (normalBaseline ? 1 : 0) << ' ' << seen.size() << '\n';
        for (const auto guid : seen) out << "SEEN\t" << guid << '\n';
    }
    for (const auto& entry : captures)
        out << (eggs ? "ECAP\t" : "NCAP\t") << entry.guid << '\t' << entry.configId << '\t' << entry.lv << '\t'
            << entry.exp << '\t' << entry.rank << '\t' << entry.favorLv << '\t'
            << entry.favorVal << '\t' << entry.grade << '\t' << entry.caughtAt << '\t'
            << entry.name << '\t' << entry.desc << '\t' << EncodeCaptureDetails(entry) << '\n';
    return out.str();
}

bool LoadNormalCaptures(DailyRecords& c, std::string_view bytes) noexcept {
    try {
        std::istringstream in{std::string(bytes)};
        std::string magic;
        if (!std::getline(in, magic)) return false;
        const bool persistedSeen = magic.starts_with("SKN3 ");
        const bool dated = magic.starts_with("SKN2 ") && magic.size() == 15u;
        const bool detailed = dated || persistedSeen;
        if (!detailed && magic != "SKN1") return false;
        std::string date = dated ? magic.substr(5) : std::string{};
        bool hasBaseline{};
        std::set<std::uint64_t> seen;
        std::vector<CaptureEntry> captures;
        if (persistedSeen) {
            std::istringstream header(magic);
            std::string version;
            unsigned baseline{};
            std::size_t count{};
            if (!(header >> version >> date >> baseline >> count) || version != "SKN3" ||
                (baseline != 0u && baseline != 1u) || date.size() != 10u || count > 1000000u)
                return false;
            std::string extra;
            if (header >> extra) return false;
            hasBaseline = baseline != 0u;
            for (std::size_t i{}; i < count; ++i) {
                std::string seenLine;
                std::uint64_t guid{};
                if (!std::getline(in, seenLine) || seenLine.rfind("SEEN\t", 0) != 0) return false;
                const auto digits = std::string_view(seenLine).substr(5);
                const auto [end, error] = std::from_chars(digits.data(), digits.data() + digits.size(), guid);
                if (error != std::errc{} || end != digits.data() + digits.size() || guid == 0u) return false;
                seen.insert(guid);
            }
        }
        std::string line;
        while (std::getline(in, line)) {
            if (line.rfind("NCAP\t", 0) != 0) continue;
            std::vector<std::string> fields;
            std::size_t begin = 5;
            while (begin <= line.size()) {
                auto end = line.find('\t', begin);
                if (end == std::string::npos) end = line.size();
                fields.push_back(line.substr(begin, end - begin));
                if (end == line.size()) break;
                begin = end + 1;
            }
            if (fields.size() != (detailed ? 12u : 11u)) return false;
            try {
                CaptureEntry entry{};
                entry.guid = std::stoull(fields[0]);
                entry.configId = std::stoi(fields[1]);
                entry.lv = std::stoi(fields[2]);
                entry.exp = static_cast<std::uint32_t>(std::stoul(fields[3]));
                entry.rank = static_cast<std::uint32_t>(std::stoul(fields[4]));
                entry.favorLv = static_cast<std::uint32_t>(std::stoul(fields[5]));
                entry.favorVal = static_cast<std::uint32_t>(std::stoul(fields[6]));
                entry.grade = static_cast<std::uint32_t>(std::stoul(fields[7]));
                entry.caughtAt = fields[8];
                entry.name = fields[9];
                entry.desc = fields[10];
                if (detailed) DecodeCaptureDetails(entry, fields[11]);
                captures.push_back(std::move(entry));
            } catch (...) { return false; }
        }
        c.normalDate = std::move(date);
        c.normalBaseline = hasBaseline;
        c.normalSeen = std::move(seen);
        c.normalCaptures = std::move(captures);
        return true;
    } catch (...) { return false; }
}

bool LoadEggCaptures(DailyRecords& c, std::string_view bytes) noexcept {
    try {
        std::istringstream in{std::string(bytes)};
        std::string magic;
        if (!std::getline(in, magic)) return false;
        const bool detailed = magic.starts_with("SKE2 ") && magic.size() == 15u;
        if (!detailed && magic != "SKE1") return false;
        std::string date = detailed ? magic.substr(5) : std::string{};
        std::vector<CaptureEntry> captures;
        std::string line;
        while (std::getline(in, line)) {
            if (line.rfind("ECAP\t", 0) != 0) continue;
            std::vector<std::string> fields;
            std::size_t begin = 5;
            while (begin <= line.size()) {
                auto end = line.find('\t', begin);
                if (end == std::string::npos) end = line.size();
                fields.push_back(line.substr(begin, end - begin));
                if (end == line.size()) break;
                begin = end + 1;
            }
            if (fields.size() != (detailed ? 12u : 11u)) return false;
            try {
                CaptureEntry entry{};
                entry.guid = std::stoull(fields[0]);
                entry.configId = std::stoi(fields[1]);
                entry.lv = std::stoi(fields[2]);
                entry.exp = static_cast<std::uint32_t>(std::stoul(fields[3]));
                entry.rank = static_cast<std::uint32_t>(std::stoul(fields[4]));
                entry.favorLv = static_cast<std::uint32_t>(std::stoul(fields[5]));
                entry.favorVal = static_cast<std::uint32_t>(std::stoul(fields[6]));
                entry.grade = static_cast<std::uint32_t>(std::stoul(fields[7]));
                entry.caughtAt = fields[8];
                entry.name = fields[9];
                entry.desc = fields[10];
                if (detailed) DecodeCaptureDetails(entry, fields[11]);
                captures.push_back(std::move(entry));
            } catch (...) { return false; }
        }
        c.eggDate = std::move(date);
        c.eggCaptures = std::move(captures);
        return true;
    } catch (...) { return false; }
}

bool ReadPlayer(Context& c, const std::string& key) {
    std::string bytes;
    const auto state = ReadState(c.storage, PlayerPath(key), bytes);
    if (state == StateRead::Failed) return false;
    DailyRecords data;
    if (state == StateRead::Present) {
        const auto player = nlohmann::json::parse(bytes);
        if (player.at("version") != 1 ||
            !LoadLedger(data, player.at("ledger").get_ref<const std::string&>()) ||
            !LoadNormalCaptures(data, player.at("normal").get_ref<const std::string&>()) ||
            !LoadEggCaptures(data, player.at("eggs").get_ref<const std::string&>()) ||
            data.normalDate != data.ledger.date || data.eggDate != data.ledger.date) return false;
        data.ledger.baseline = player.at("baseline").get<bool>();
        data.baselineCount = player.at("baselineCount").get<std::uint64_t>();
    }
    std::scoped_lock lock(c.mutex);
    if (c.account != key) c.inactive.try_emplace(key, std::move(data));
    return true;
}

bool CalculateSixStats(rt::Runtime& r, rt::Object* pet, CaptureEntry& entry) noexcept {
    try {
        auto* context = r.Invoke(r.Method("Lens.Gameplay.UI.PetAttrCalcContext", "Create",
            "Lens.Gameplay.UI.PetAttrCalcContext", {"Lens.Gameplay.UI.PetData"}, true), nullptr, {pet});
        if (!context) return false;
        int level = r.Read<std::int32_t>(pet, "lv", "System.Int32");
        int configId = r.Read<std::int32_t>(pet, "configId", "System.Int32");
        auto setInt = [&](rt::Object* object, const char* name, int value) {
            if (auto* field = r.TryField(r.ClassOf(object), name, "System.Int32"))
                r.Api().il2cpp_field_set_value(object, field, &value);
        };
        setInt(context, "lv", level);
        setInt(context, "configId", configId);
        if (auto* field = r.TryField(r.ClassOf(context), "isKiboArena", "System.Boolean")) {
            bool arena = false;
            r.Api().il2cpp_field_set_value(context, field, &arena);
        }
        bool arena = false;
        auto* getBase = r.TryMethod("Azur.Gameplay.Table.TDTemplateValueTable", "GetPetConfigAtt",
            "@ref", {"System.Int32", "System.Int32", "System.Boolean"}, true);
        auto* base = getBase ? r.Invoke(getBase, nullptr, {&configId, &level, &arena}) : nullptr;
        if (!base) return false;
        constexpr auto contextType = "Lens.Gameplay.UI.PetAttrCalcContext";
        constexpr auto contributionType = "Lens.Gameplay.UI.PetAttrContributions";
        constexpr auto dictionaryType =
            "System.Collections.Generic.Dictionary<System.Int32,Lens.Gameplay.Modules.BigWorld.AttrInfo>";
        auto* nonGene = r.New("Lens.Gameplay.UI.PetAttrContributions");
        auto* geneOnly = r.New("Lens.Gameplay.UI.PetAttrContributions");
        auto* total = r.New("Lens.Gameplay.UI.PetAttrContributions");
        auto* addBase = r.TryMethod(r.ClassOf(nonGene), "AddBase", "System.Void",
            {"System.Int32", "System.Single"});
        if (!addBase) return false;
        static constexpr std::array<int, 6> sixIds{5, 1, 3, 7, 230, 229};
        auto* getItem = r.TryMethod(r.ClassOf(base), "get_Item", "System.Single", {"System.Int32"});
        if (!getItem) return false;
        for (auto* key : r.Keys(base)) {
            if (!key) continue;
            int id = r.Value<std::int32_t>(key);
            if (std::find(sixIds.begin(), sixIds.end(), id) != sixIds.end()) continue;
            auto* boxed = r.Invoke(getItem, base, {&id});
            float value = r.Value<float>(boxed);
            r.Invoke(addBase, nonGene, {&id, &value});
            r.Invoke(addBase, total, {&id, &value});
        }
        auto attrs = [&](rt::Object* contribution) -> rt::Object* {
            try { if (auto* value = r.GetProperty(contribution, "Attrs", "@ref")) return value; } catch (...) {}
            try { return r.Ref(contribution, "Attrs"); } catch (...) { return nullptr; }
        };
        for (const char* name : {"PetBaseAttrProvider", "PetCatalogAttrProvider", "PetStarSoulAttrProvider", "PetGeneAttrProvider"}) {
            auto* provider = r.New(std::string("Lens.Gameplay.UI.") + name);
            auto* individual = std::string_view(name) == "PetGeneAttrProvider" ? geneOnly : nonGene;
            auto* calculate = r.TryMethod(r.ClassOf(provider), "Calculate", "System.Void",
                {contextType, dictionaryType, contributionType});
            if (!calculate) return false;
            for (auto* contribution : {individual, total}) {
                auto* contributions = attrs(contribution);
                if (!contributions) return false;
                r.Invoke(calculate, provider, {context, contributions, contribution});
            }
        }
        auto* result = attrs(total);
        if (!result) return false;
        auto* getAttr = r.TryMethod(r.ClassOf(result), "get_Item",
            "Lens.Gameplay.Modules.BigWorld.AttrInfo", {"System.Int32"});
        if (!getAttr) return false;
        for (std::size_t i = 0; i < sixIds.size(); ++i) {
            int key = sixIds[i];
            auto* info = r.Invoke(getAttr, result, {&key});
            if (!info) return false;
            entry.six[i].base = r.Read<float>(info, "baseValue", "System.Single");
            entry.six[i].extra = r.Read<float>(info, "extraValue", "System.Single");
        }
        try {
            int speedKey = 35;
            auto* info = r.Invoke(getAttr, result, {&speedKey});
            if (info) entry.baseSpeed = r.Read<float>(info, "baseValue", "System.Single")
                + r.Read<float>(info, "extraValue", "System.Single");
        } catch (...) {}
        entry.hasSix = true;
        return true;
    } catch (...) { return false; }
}

bool ReadSixStats(rt::Runtime& r, rt::Object* pet, CaptureEntry& entry) noexcept {
    try {
        constexpr auto dictionaryType =
            "System.Collections.Generic.Dictionary<System.Int32,Lens.Gameplay.Modules.BigWorld.AttrInfo>";
        auto* dictionary = r.Read<rt::Object*>(pet, "attrDict", dictionaryType);
        if (!dictionary) return false;
        auto* getItem = r.TryMethod(r.ClassOf(dictionary), "get_Item",
            "Lens.Gameplay.Modules.BigWorld.AttrInfo", {"System.Int32"});
        if (!getItem) return false;
        static constexpr std::array<int, 6> keys{5, 1, 3, 7, 230, 229};
        for (std::size_t i = 0; i < keys.size(); ++i) {
            int key = keys[i];
            auto* info = r.Invoke(getItem, dictionary, {&key});
            if (!info) return false;
            entry.six[i].base = r.Read<float>(info, "baseValue", "System.Single");
            entry.six[i].extra = r.Read<float>(info, "extraValue", "System.Single");
        }
        entry.hasSix = true;
        return true;
    } catch (...) {}
    return CalculateSixStats(r, pet, entry);
}

std::string ReadPetGradeLetter(rt::Runtime& r, std::uint64_t guid) noexcept {
    try {
        auto* getPm = r.TryMethod("Lens.Gameplay.Modules.Azur.AzurWorld", "get_playerMgr",
            "Azur.Gameplay.PlayerModule.PlayerManager", {}, true);
        auto* pm = getPm ? r.Invoke(getPm) : nullptr;
        auto* getMp = pm ? r.TryMethod(r.ClassOf(pm), "get_myPlayerData", "Azur.Gameplay.PlayerModule.MyPlayerData") : nullptr;
        auto* mp = getMp ? r.Invoke(getMp, pm) : nullptr;
        auto* getPd = mp ? r.TryMethod(r.ClassOf(mp), "get_petData", "Lens.Gameplay.UI.PetStore") : nullptr;
        auto* store = getPd ? r.Invoke(getPd, mp) : nullptr;
        if (!store) return {};
        auto* method = r.Api().v1.il2cpp_class_get_method_from_name(r.ClassOf(store), "GetPetGradeNew", 1);
        if (!method) return {};
        std::uint64_t id = guid;
        auto* result = r.Invoke(method, store, {&id});
        if (!result) return {};
        const int rank = r.Read<std::int32_t>(result, "Item2", "System.Int32");
        static constexpr std::array<const char*, 9> letters{"F", "E", "D", "C", "B", "A", "S", "SS", "SSS"};
        if (rank < 1 || rank > 9) return {};
        return letters[rank - 1];
    } catch (...) { return {}; }
}

std::string GradePrefix(const CaptureEntry& entry) {
    return entry.gradeLetter.empty() ? std::string{} : entry.gradeLetter + " ";
}

void ReadPetExtras(rt::Runtime& r, rt::Object* pet, CaptureEntry& entry) noexcept {
    try {
        entry.races.clear();
        entry.elements.clear();
        entry.raceNames.clear();
        entry.elementNames.clear();
        entry.factorNames.clear();
        entry.factorInnate.clear();
        entry.talentNames.clear();
        entry.talentDescriptions.clear();
        entry.gradeLetter.clear();
        entry.gradeLevels.fill(0);
        std::vector<int> innateFactorIds;
        try {
            auto* getData = r.TryMethod("Azur.Gameplay.Table.TDPetTable", "GetData",
                "Azur.Gameplay.Table.TDPet", {"System.Int32", "System.Boolean"}, true);
            int config = entry.configId;
            bool show = false;
            auto* row = getData ? r.Invoke(getData, nullptr, {&config, &show}) : nullptr;
            auto* getter = row ? r.Api().v1.il2cpp_class_get_method_from_name(
                r.ClassOf(row), "get_petTalentDna", 0) : nullptr;
            auto* values = getter ? r.Invoke(getter, row) : nullptr;
            for (auto* item : r.Items(values, 16u))
                if (item) innateFactorIds.push_back(r.Value<std::int32_t>(item));
        } catch (...) {}
        try { entry.catchItem = r.Read<std::uint32_t>(pet, "catchItem", "System.UInt32"); } catch (...) {}
        try { entry.catchLevel = r.Read<std::uint32_t>(pet, "catchLevel", "System.UInt32"); } catch (...) {}
        entry.laborGrades.clear();
        try { entry.speed = r.Read<std::uint32_t>(pet, "speed", "System.UInt32"); } catch (...) {}
        try {
            auto* dictionary = r.Read<rt::Object*>(pet, "attrDict",
                "System.Collections.Generic.Dictionary<System.Int32,Lens.Gameplay.Modules.BigWorld.AttrInfo>");
            auto* getItem = dictionary ? r.TryMethod(r.ClassOf(dictionary), "get_Item",
                "Lens.Gameplay.Modules.BigWorld.AttrInfo", {"System.Int32"}) : nullptr;
            int key = 35;
            auto* info = getItem ? r.Invoke(getItem, dictionary, {&key}) : nullptr;
            if (info) {
                float b = r.Read<float>(info, "baseValue", "System.Single");
                float e = r.Read<float>(info, "extraValue", "System.Single");
                entry.baseSpeed = b + e;
            }
        } catch (...) {}
        try {
            auto* list = r.Ref(pet, "geneInfos");
            auto* tableClass = r.Class("Azur.Gameplay.Table.TDPetDnaTable");
            auto* getData = tableClass ? r.Api().v1.il2cpp_class_get_method_from_name(
                tableClass, "GetData", 2) : nullptr;
            for (auto* item : r.Items(list, 16u)) {
                if (!item) continue;
                std::uint32_t geneId{};
                if (auto* field = r.Api().v1.il2cpp_class_get_field_from_name(
                        r.ClassOf(item), "geneId"))
                    r.Api().v1.il2cpp_field_get_value(item, field, &geneId);
                if (!geneId || !getData) continue;
                int key = static_cast<int>(geneId);
                bool show = false;
                auto* row = r.Invoke(getData, nullptr, {&key, &show});
                if (!row) continue;
                auto* getter = r.Api().v1.il2cpp_class_get_method_from_name(
                    r.ClassOf(row), "get_name", 0);
                auto* text = getter ? r.Invoke(getter, row) : nullptr;
                std::string name;
                if (text && r.TypeName(text) == "System.String") {
                    name = r.ReadString(text).value_or("");
 } else if (text) {
 auto* getValue = r.TryMethod(r.ClassOf(text), "get_value", "System.String");
 auto* display = getValue ? r.Invoke(getValue, text) : nullptr;
 if (display) name = r.ReadString(display).value_or("");
 }
                if (!name.empty()) {
                    entry.factorInnate.push_back(
                        std::find(innateFactorIds.begin(), innateFactorIds.end(),
                            static_cast<int>(geneId)) != innateFactorIds.end());
                    entry.factorNames.push_back(std::move(name));
                }
            }
        } catch (...) {}
        try {
            auto* getData = r.TryMethod("Azur.Gameplay.Table.TDPetTable", "GetData",
                "Azur.Gameplay.Table.TDPet", {"System.Int32", "System.Boolean"}, true);
            bool show = false;
            int config = entry.configId;
            auto* row = getData ? r.Invoke(getData, nullptr, {&config, &show}) : nullptr;
            if (row) {
                auto readInt = [&](const char* method, int& value) {
                    auto* call = r.TryMethod(r.ClassOf(row), method, "System.Int32");
                    if (!call) return;
                    auto* boxed = r.Invoke(call, row);
                    if (boxed) value = r.Value<std::int32_t>(boxed);
                };
                readInt("get_size", entry.height);
                readInt("get_bodyType", entry.bodyType);
                readInt("get_petStage", entry.petStage);
                auto readIntList = [&](const char* method, std::vector<std::int32_t>& list) {
                    auto* call = r.TryMethod(r.ClassOf(row), method, "@ref");
                    auto* values = call ? r.Invoke(call, row) : nullptr;
                    if (!values) return;
                    for (auto* item : r.Items(values, 16u))
                        if (item) list.push_back(r.Value<std::int32_t>(item));
                };
                readIntList("get_race", entry.races);
                readIntList("get_element", entry.elements);
                auto lookupName = [&](const char* table, std::int32_t id, const char* property) -> std::string {
                    try {
                        auto* tableClass = r.Class(std::string("Azur.Gameplay.Table.") + table);
                        auto* getData = tableClass ? r.Api().v1.il2cpp_class_get_method_from_name(
                            tableClass, "GetData", 2) : nullptr;
                        if (!getData) return {};
                        int key = id;
                        bool show = false;
                        auto* row = r.Invoke(getData, nullptr, {&key, &show});
                        if (!row) return {};
                        for (const char* method : {property, "get_name"}) {
                            if (!method || !*method) continue;
                            try {
                                auto* getter = r.Api().v1.il2cpp_class_get_method_from_name(
                                    r.ClassOf(row), method, 0);
                                if (getter) {
                                    auto* text = r.Invoke(getter, row);
                                    if (text && r.TypeName(text) == "System.String")
                                        return r.ReadString(text).value_or("");
                                }
                                auto* value = getter ? r.Invoke(getter, row) : nullptr;
                                if (value && r.TypeName(value).find("LangString") != std::string::npos) {
                                    auto* getValue = r.TryMethod(r.ClassOf(value), "get_value", "System.String");
                                    if (getValue) {
                                        auto* display = r.Invoke(getValue, value);
                                        if (display) return r.ReadString(display).value_or("");
                                    }
                                }
                            } catch (...) {}
                        }
                    } catch (...) {}
                    return {};
                };
                for (const auto id : entry.elements) {
                    auto name = lookupName("TDElementTypeTable", id, "");
                    if (!name.empty()) entry.elementNames.push_back(std::move(name));
                }
                for (const auto id : entry.races) {
                    auto name = lookupName("TDPetRaceTable", id, "get_raceType");
                    if (!name.empty()) entry.raceNames.push_back(std::move(name));
                }
            }
        } catch (...) {}
        try {
            auto* getter = r.Method(r.ClassOf(pet), "GetLaborInfoList",
                "System.Collections.Generic.List<Protocal.Cs.laborInfo>");
            for (auto* item : r.Items(r.Invoke(getter, pet), 16u)) {
                if (!item) continue;
                const auto id = r.PropertyValue<std::uint32_t>(item, "laborId");
                const auto grade = r.PropertyValue<std::uint32_t>(item, "laborGrade");
                if (id) entry.laborGrades.emplace_back(static_cast<int>(id), static_cast<int>(grade));
            }
        } catch (...) {}
        try {
            auto* list = r.Ref(pet, "comprehension", "System.Collections.Generic.List<Protocal.Cs.Comprehension>");
            for (auto* item : r.Items(list, 16u)) {
                if (!item) continue;
                const auto attrId = r.PropertyValue<std::uint32_t>(item, "attrId");
                const auto level = r.PropertyValue<std::uint32_t>(item, "level");
                static constexpr std::array<std::uint32_t, 6> sixIds{5, 1, 3, 7, 230, 229};
                for (std::size_t i = 0; i < sixIds.size(); ++i)
                    if (attrId == sixIds[i]) entry.gradeLevels[i] = static_cast<int>(level);
            }
        } catch (...) {}
        try {
            auto* talentList = r.Ref(pet, "talentIds");
            auto* tableClass = r.Class("Azur.Gameplay.Table.TDHomeTalentTable");
            auto* getData = tableClass ? r.Api().v1.il2cpp_class_get_method_from_name(tableClass, "GetData", 2) : nullptr;
            auto textValue = [&](rt::Object* value) -> std::string {
                if (!value) return {};
                if (r.TypeName(value) == "System.String") return r.ReadString(value).value_or("");
                auto* getValue = r.TryMethod(r.ClassOf(value), "get_value", "System.String");
                auto* text = getValue ? r.Invoke(getValue, value) : nullptr;
                return text ? r.ReadString(text).value_or("") : std::string{};
            };
            for (auto* item : r.Items(talentList, 16u)) {
                if (!item) continue;
                const int id = static_cast<int>(r.Value<std::uint32_t>(item));
                if (!id || !getData) continue;
                int key = id; bool show = false;
                auto* row = r.Invoke(getData, nullptr, {&key, &show});
                if (!row) continue;
                auto read = [&](const char* method) -> rt::Object* {
                    auto* getter = r.Api().v1.il2cpp_class_get_method_from_name(r.ClassOf(row), method, 0);
                    return getter ? r.Invoke(getter, row) : nullptr;
                };
                const std::string name = textValue(read("get_talentName"));
                int level = 0;
                if (auto* boxed = read("get_talentLevel"))
                    try { level = r.Value<std::int32_t>(boxed); } catch (...) {}
                if (name.empty()) continue;
                std::string label = name;
                if (level > 0) {
                    static constexpr const char* roman[]{"", "I", "II", "III", "IV", "V", "VI", "VII", "VIII", "IX", "X"};
                    label += "·";
                    label += level >= 1 && level <= 10 ? roman[level] : std::to_string(level);
                }
                entry.talentNames.push_back(std::move(label));
                entry.talentDescriptions.push_back(textValue(read("get_talentDescription")));
            }
        } catch (...) {}
        entry.gradeLetter = ReadPetGradeLetter(r, entry.guid);
    } catch (...) {}
}

// The manager and the current player data can change at different times.
std::string CurrentPlayer(rt::Runtime& r, rt::Object*& mine) {
    auto* manager = r.Invoke(r.Method("Lens.Gameplay.Modules.Azur.AzurWorld", "get_playerMgr",
        "Azur.Gameplay.PlayerModule.PlayerManager", {}, true));
    if (!manager) return {};
    mine = r.GetProperty(manager, "myPlayerData", "Azur.Gameplay.PlayerModule.MyPlayerData");
    if (!mine) return {};
    const auto player = r.PropertyValue<std::uint32_t>(manager, "myPlayerId");
    const auto display = r.PropertyValue<std::uint64_t>(manager, "myDisplayPlayerId");
    if (!player || !display || r.PropertyValue<std::uint32_t>(mine, "playerId") != player ||
        r.PropertyValue<std::uint64_t>(mine, "displayPlayerId") != display) return {};
    return std::to_string(player) + "-" + std::to_string(display);
}

// Called with c.mutex held. A new player's file is read on Worker before
// any inventory is accepted. Unidentified history is never adopted.
bool SelectPlayer(Context& c, const std::string& key) {
    if (!key.empty() && c.account == key) return true;
    c.waiting = true;
    if (key.empty()) return false;
    auto pending = c.inactive.find(key);
    if (pending == c.inactive.end()) {
        std::scoped_lock lock(c.persistMutex);
        c.loadPlayers.insert(key);
        SchedulePersistLocked(c, 0u);
        return false;
    }
    auto& active = static_cast<DailyRecords&>(c);
    if (!c.account.empty()) c.inactive.emplace(c.account, std::move(active));
    active = std::move(pending->second);
    c.inactive.erase(pending);
    c.account = key;
    c.selectedCapture = c.selectedNormal = c.selectedEgg = 0;
    return true;
}

struct InventoryItem {
    std::uint64_t guid{};
    std::uint32_t special{};
    rt::Object* pet{};
};

std::vector<InventoryItem> ReadInventory(rt::Runtime& r, rt::Object* mine) {
    auto* store = r.GetProperty(mine, "petData", "Lens.Gameplay.UI.PetStore");
    if (!store) return {};
    auto* getOwn = r.Method(r.ClassOf(store), "GetOwnPetDic",
        "System.Collections.Generic.Dictionary<System.UInt64,Lens.Gameplay.UI.PetData>");
    const auto pets = r.Items(r.Invoke(getOwn, store), 4096u);
    auto* petType = r.Class("Lens.Gameplay.UI.PetData");
    auto* specialField = r.Field(petType, "special", "Protocal.Cs.PetSpecialType");
    std::vector<InventoryItem> out;
    out.reserve(pets.size());
    for (auto* pet : pets) {
        if (!pet || !r.Is(pet, petType)) continue;
        const auto guid = r.Read<std::uint64_t>(pet, "guid", "System.UInt64");
        const auto special = r.Read<std::int32_t>(pet, specialField);
        // JP PetSpecialType 6 is undefined, not another variant.
        if (guid && special >= 0 && special <= 5)
            out.push_back({guid, static_cast<std::uint32_t>(special), pet});
    }
    return out;
}

std::string PetDescription(rt::Runtime& r, std::int32_t configId) noexcept {
    try {
        auto* getData = r.TryMethod("Azur.Gameplay.Table.TDPetTable", "GetData",
            "Azur.Gameplay.Table.TDPet", {"System.Int32", "System.Boolean"}, true);
        bool show = false;
        auto* row = getData ? r.Invoke(getData, nullptr, {&configId, &show}) : nullptr;
        if (!row) return {};
        auto* getDesc = r.TryMethod(r.ClassOf(row), "get_desc",
            "Lens.Gameplay.Modules.BigWorld.Config.LangString");
        auto* lang = getDesc ? r.Invoke(getDesc, row) : nullptr;
        if (!lang) return {};
        auto* getValue = r.TryMethod(r.ClassOf(lang), "get_value", "System.String");
        auto* value = getValue ? r.Invoke(getValue, lang) : nullptr;
        return value ? r.ReadString(value).value_or(std::string{}) : std::string{};
    } catch (...) { return {}; }
}

std::string OneLine(std::string text) {
    for (char& ch : text) if (ch == '\t' || ch == '\r' || ch == '\n') ch = ' ';
    return text;
}

// Inventory reads can be partial. Keep the recorded values needed when the
// pet is released or transferred out of the store.
bool RefreshCapture(CaptureEntry& saved, CaptureEntry fresh) {
    fresh.caughtAt = saved.caughtAt;
    fresh.name = fresh.name.empty() ? saved.name : OneLine(std::move(fresh.name));
    if (fresh.desc.empty()) fresh.desc = saved.desc;
    if (!fresh.hasSix) {
        fresh.six = saved.six;
        fresh.hasSix = saved.hasSix;
    }
    if (!fresh.catchLevel) fresh.catchLevel = saved.catchLevel;
    if (fresh.gradeLetter.empty()) fresh.gradeLetter = saved.gradeLetter;
    if (fresh.races.empty()) fresh.races = saved.races;
    if (fresh.elements.empty()) fresh.elements = saved.elements;
    if (fresh.raceNames.empty()) fresh.raceNames = saved.raceNames;
    if (fresh.elementNames.empty()) fresh.elementNames = saved.elementNames;
    if (fresh.factorNames.empty()) {
        fresh.factorNames = saved.factorNames;
        fresh.factorInnate = saved.factorInnate;
    }
    if (fresh.talentNames.empty()) {
        fresh.talentNames = saved.talentNames;
        fresh.talentDescriptions = saved.talentDescriptions;
    }
    if (fresh.laborGrades.empty()) fresh.laborGrades = saved.laborGrades;
    for (std::size_t i = 0; i < fresh.gradeLevels.size(); ++i)
        if (!fresh.gradeLevels[i]) fresh.gradeLevels[i] = saved.gradeLevels[i];
    if (fresh == saved) return false;
    saved = std::move(fresh);
    return true;
}

std::string LocalTimeNow() {
    SYSTEMTIME now{};
    GetLocalTime(&now);
    char buf[32]{};
    std::snprintf(buf, sizeof(buf), "%02u:%02u:%02u", now.wHour, now.wMinute, now.wSecond);
    return buf;
}

std::string SpecialTypeText(const cabbird::sdk::Localizer& text, std::uint32_t special) {
    switch (special) {
        case 1u: return text.Text("type.color", "Color");
        case 2u: return text.Text("type.flash", "Flash");
        case 3u: return text.Text("type.flash_color", "Flash Color");
        case 4u: return text.Text("type.star", "Star");
        case 5u: return text.Text("type.flash_star", "Flash Star");
        default: return text.Text("type.other", "Special");
    }
}


std::string LaborName(const cabbird::sdk::Localizer& text, std::int32_t id) {
    switch (id) {
        case 1: return text.Text("labor.fire", "Fire");
        case 2: return text.Text("labor.craft", "Crafting");
        case 3: return text.Text("labor.wood", "Logging");
        case 4: return text.Text("labor.element", "Element");
        case 5: return text.Text("labor.farm", "Farming");
        case 6: return text.Text("labor.water", "Watering");
        case 7: return text.Text("labor.mine", "Mining");
        case 9: return text.Text("labor.care", "Care");
        case 11: return text.Text("labor.forge", "Forging");
        default: return text.Text("labor.other", "Trade");
    }
}
std::string StageName(const cabbird::sdk::Localizer& text, std::int32_t stage) {
    switch (stage) {
        case 1: return text.Text("stage.baby", "Baby");
        case 2: return text.Text("stage.growing", "Growing");
        case 3: return text.Text("stage.mature", "Mature");
        case 4: return text.Text("stage.adult", "Adult");
        default: return text.Text("stage.unknown", "Unknown");
    }
}
std::string BodyName(const cabbird::sdk::Localizer& text, std::int32_t height) {
    if (height < 1000000) return text.Text("body.small", "Small");
    if (height < 2000000) return text.Text("body.medium", "Medium");
    if (height < 3000000) return text.Text("body.large", "Large");
    return text.Text("body.extra_large", "Extra large");
}
std::array<std::string, 6> StatNames(const cabbird::sdk::Localizer& text) {
    return {text.Text("stat.hp", "HP"), text.Text("stat.attack", "Attack"),
        text.Text("stat.defense", "Defense"), text.Text("stat.crit", "Crit rate"),
        text.Text("stat.break", "Break power"), text.Text("stat.overlimit", "Overlimit power")};
}

std::string TalentSuffix(const cabbird::sdk::Localizer& text, const CaptureEntry& entry) {
    if (entry.talentNames.empty()) return {};
    std::string out = text.Text("detail.talent_suffix", " · Talent: ");
    for (std::size_t i = 0; i < entry.talentNames.size(); ++i) {
        if (i) out += " / ";
        out += entry.talentNames[i];
    }
    return out;
}
void DrawTalentLines(const CabbirdUiServiceV1* ui, Context& c, const CaptureEntry& entry) {
    for (std::size_t i = 0; i < entry.talentNames.size(); ++i) {
        const std::string description = i < entry.talentDescriptions.size() ? entry.talentDescriptions[i] : std::string{};
        const std::string_view args[]{entry.talentNames[i], description};
        const std::string line = c.text.Format("detail.talent_line", "Talent: {0} · {1}", args);
        if (HAS_UI_FIELD(ui, text_wrapped)) ui->text_wrapped(ui->user, StringView(line));
        else ui->text(ui->user, StringView(line));
    }
}

// Called under c.mutex by both the regular scan and the death callbacks.
bool RollDailyRecords(Context& c, const std::string& today) {
    if (today.empty() || c.ledger.date == today) return false;
    c.ledger.date = today;
    // The next inventory scan establishes the new day's baseline. Until that
    // happens, callbacks must not be attributed to the new day.
    c.ledger.baseline = false;
    c.ledger.total = 0;
    c.ledger.exact.fill(0);
    c.ledger.normalKills = c.ledger.eliteKills = c.ledger.bossKills = 0;
    c.ledger.seen.clear();
    c.ledger.captures.clear();
    c.baselineCount = 0;
    c.killedUnits.clear();
    c.selectedCapture = c.selectedNormal = c.selectedEgg = 0;
    c.normalDate = today;
    c.normalBaseline = false;
    c.normalSeen.clear();
    c.normalCaptures.clear();
    c.eggDate = today;
    c.eggCaptures.clear();
    return true;
}

enum class KillKind { Normal, Elite, Boss };

bool RecordDailyKill(Context& c, std::uint64_t uuid, KillKind kind, const std::string& today,
                     std::string_view account) {
    if (!uuid || today.empty()) return false;
    std::scoped_lock lock(c.mutex);
    if (account.empty() || account != c.account || c.waiting || !c.ledger.baseline) return false;
    if (RollDailyRecords(c, today)) {
        // A death between the 04:00 boundary and the next scan belongs to the
        // next scan's baseline and must not be counted.
        SavePlayer(c);
        return false;
    }
    if (!c.killedUnits.insert(uuid).second) return false;
    switch (kind) {
        case KillKind::Boss: ++c.ledger.bossKills; break;
        case KillKind::Elite: ++c.ledger.eliteKills; break;
        case KillKind::Normal: ++c.ledger.normalKills; break;
    }
    SavePlayer(c);
    return true;
}

CaptureEntry ReadCapture(rt::Runtime& r, const InventoryItem& item, bool needsDescription) {
    CaptureEntry entry{};
    auto* pet = item.pet;
    entry.guid = item.guid;
    entry.special = item.special;
    entry.configId = r.Read<std::int32_t>(pet, "configId", "System.Int32");
    if (auto name = r.ReadString(r.Ref(pet, "petName", "System.String"))) entry.name = OneLine(*name);
    entry.lv = r.Read<std::int32_t>(pet, "lv", "System.Int32");
    entry.exp = r.Read<std::uint32_t>(pet, "exp", "System.UInt32");
    entry.rank = r.Read<std::uint32_t>(pet, "rank", "System.UInt32");
    entry.favorLv = r.Read<std::uint32_t>(pet, "favorLv", "System.UInt32");
    entry.favorVal = r.Read<std::uint32_t>(pet, "favorVal", "System.UInt32");
    entry.grade = r.Read<std::uint32_t>(pet, "grade", "System.UInt32");
    ReadPetExtras(r, pet, entry);
    ReadSixStats(r, pet, entry);
    if (needsDescription) entry.desc = OneLine(PetDescription(r, entry.configId));
    return entry;
}

struct CaptureRead {
    InventoryItem item;
    bool needsDescription{};
};

// Only new or recorded pets need detail reads. The initial inventory and
// pets remaining from an earlier day must never contribute to today's totals.
std::vector<CaptureRead> PlanScan(Context& c, const std::string& today,
                                  const std::vector<InventoryItem>& inventory) {
    std::scoped_lock lock(c.mutex);
    if (c.account.empty()) return {};
    RollDailyRecords(c, today);
    if (!c.ledger.baseline || !c.normalBaseline) {
        for (const auto& pet : inventory) {
            if (pet.special && !c.ledger.baseline) c.ledger.seen.insert(pet.guid);
            if (!pet.special && !c.normalBaseline) c.normalSeen.insert(pet.guid);
        }
        if (!c.ledger.baseline) c.baselineCount = c.ledger.seen.size();
        c.ledger.baseline = c.normalBaseline = true;
        c.normalDate = c.eggDate = today;
        SavePlayer(c);
    }
    c.waiting = false;
    std::map<std::uint64_t, bool> recorded;
    for (const auto* list : {&c.ledger.captures, &c.normalCaptures, &c.eggCaptures})
        for (const auto& entry : *list) recorded.emplace(entry.guid, entry.desc.empty());
    std::vector<CaptureRead> todo;
    for (const auto& pet : inventory) {
        if (const auto it = recorded.find(pet.guid); it != recorded.end()) todo.push_back({pet, it->second});
        else if (!c.ledger.seen.contains(pet.guid) && !c.normalSeen.contains(pet.guid))
            todo.push_back({pet, true});
    }
    return todo;
}

void ApplyScan(Context& c, const std::string& key, const std::string& today,
               std::map<std::uint64_t, CaptureEntry>& captures) {
    std::scoped_lock lock(c.mutex);
    if (c.waiting || c.account != key || !c.ledger.baseline || c.ledger.date != today) return;
    bool changed{};
    for (auto* list : {&c.ledger.captures, &c.normalCaptures, &c.eggCaptures}) {
        for (auto& saved : *list) {
            auto fresh = captures.extract(saved.guid);
            if (fresh.empty() || fresh.mapped().special != saved.special) continue;
            changed |= RefreshCapture(saved, std::move(fresh.mapped()));
        }
    }
    for (auto& [guid, entry] : captures) {
        if (c.ledger.seen.contains(guid) || c.normalSeen.contains(guid)) continue;
        entry.caughtAt = LocalTimeNow();
        if (entry.special) {
            c.ledger.seen.insert(guid);
            ++c.ledger.total;
            ++c.ledger.exact.at(entry.special - 1u);
            c.ledger.captures.push_back(std::move(entry));
        } else {
            // Unknown is not a hatch. Wait for the actual catch level.
            if (!entry.catchLevel) continue;
            c.normalSeen.insert(guid);
            auto& list = *entry.catchLevel ? c.normalCaptures : c.eggCaptures;
            list.push_back(std::move(entry));
        }
        changed = true;
    }
    if (changed) SavePlayer(c);
}

void RunScan(Context& c, const CabbirdIl2CppApiV2* api) noexcept {
    try {
        if (!api || api->api_version != 2u) return;
        rt::Runtime r(*api);
        rt::Object* mine{};
        const auto key = CurrentPlayer(r, mine);
        {
            std::scoped_lock lock(c.mutex);
            if (!SelectPlayer(c, key)) return;
        }
        const auto inventory = ReadInventory(r, mine);
        const auto today = LocalDate();
        if (inventory.empty() || today.empty()) {
            std::scoped_lock lock(c.mutex);
            c.waiting = true;
            return;
        }
        auto items = PlanScan(c, today, inventory);
        std::map<std::uint64_t, CaptureEntry> captures;
        for (const auto& read : items) {
            try {
                captures.try_emplace(read.item.guid, ReadCapture(r, read.item, read.needsDescription));
            } catch (...) {}
        }
        if (!captures.empty()) ApplyScan(c, key, today, captures);
    } catch (...) {
        std::scoped_lock lock(c.mutex);
        c.waiting = true;
    }
}

// Callback routing must outlive Context. The service publishes the original
// before enabling callbacks and drains them before release returns.
struct DailyCallback {
    std::uintptr_t original{};
    std::atomic<const CabbirdUnityMethodHookServiceV1*> service{};
    std::atomic<CabbirdGenerationHandleV1> handle{};
};

DailyCallback deadCallback, dyingCallback;

struct MethodHookLease {
    const CabbirdUnityMethodHookServiceV1* service{};
    CabbirdGenerationHandleV1 lease{};

    MethodHookLease(const CabbirdUnityMethodHookServiceV1* hooks, CabbirdGenerationHandleV1 handle) noexcept
        : service(hooks) {
        if (service && service->begin_callback && handle.id != 0u &&
            !Succeeded(service->begin_callback(service->user, handle, &lease))) lease = {};
    }
    MethodHookLease(const MethodHookLease&) = delete;
    MethodHookLease& operator=(const MethodHookLease&) = delete;
    ~MethodHookLease() {
        if (service && service->end_callback && lease.id != 0u)
            static_cast<void>(service->end_callback(service->user, lease));
    }
    explicit operator bool() const noexcept { return lease.id != 0u; }
};

struct KillPayload {
    Context* context{};
    rt::Object* unit{};
};

CabbirdStatusV1 CABBIRD_CALL RecordKillRuntime(void* raw, const CabbirdIl2CppApiV2* api) {
    auto& payload = *static_cast<KillPayload*>(raw);
    auto& c = *payload.context;
    try {
        if (!api || api->api_version != 2u || !payload.unit) return Ok();
        rt::Runtime r(*api);
        auto* handle = payload.unit;
        auto* handleClass = r.ClassOf(handle);
        if (auto* valid = r.TryMethod(handleClass, "IsValid", "System.Boolean")) {
            try { if (!r.Value<bool>(r.Invoke(valid, handle))) return Ok(); } catch (...) {}
        }
        auto* getEntity = r.TryMethod(handleClass, "get_entity", "Lens.Gameplay.Modules.BigWorld.Entity");
        auto* entity = getEntity ? r.Invoke(getEntity, handle) : nullptr;
        if (!entity) return Ok();
        auto* data = r.Ref(entity, "data");
        if (!data) return Ok();
        auto* dataClass = r.ClassOf(data);
        auto* cfgMethod = r.TryMethod(dataClass, "get_config", "Azur.Gameplay.Table.TDEnemy");
        auto* cfg = cfgMethod ? r.Invoke(cfgMethod, data) : nullptr;
        if (!cfg) return Ok();
        int petId = r.PropertyValue<std::int32_t>(cfg, "petId");
        if (petId <= 0) return Ok();
        int monsterType = -1;
        try {
            if (auto* mt = r.TryMethod(dataClass, "get_monsterType", "Lens.Gameplay.Modules.BigWorld.EMonsterType"))
                monsterType = r.Value<std::int32_t>(r.Invoke(mt, data), "Lens.Gameplay.Modules.BigWorld.EMonsterType");
        } catch (...) {}
        if (monsterType < 0) {
            try { monsterType = r.PropertyValue<std::int32_t>(data, "monsterType"); } catch (...) {}
        }
        const bool bossData = r.TypeName(data).find("KiBoBoss") != std::string::npos;
        const bool boss = monsterType == 1 || bossData;
        const bool elite = !boss && monsterType == 2;
        const bool normal = !boss && !elite && monsterType == 3;
        std::uint64_t uuid{};
        try {
            if (auto* um = r.TryMethod(r.ClassOf(entity), "get_UUID", "System.UInt64"))
                uuid = r.Value<std::uint64_t>(r.Invoke(um, entity));
        } catch (...) {}
        if (uuid == 0u) {
            try { uuid = r.Read<std::uint64_t>(data, "UUID", "System.UInt64"); } catch (...) {}
        }
        if (!boss && !elite && !normal) return Ok();
        rt::Object* mine{};
        const auto account = CurrentPlayer(r, mine);
        if (!account.empty()) static_cast<void>(RecordDailyKill(c, uuid,
            boss ? KillKind::Boss : elite ? KillKind::Elite : KillKind::Normal, LocalDate(), account));
    } catch (...) {}
    return Ok();
}

using DeathOriginal = void(CABBIRD_CALL*)(void*, void*, const CabbirdMethodInfoV1*);

void DailyEvent(const DailyCallback& callback, void* self, void* entityHandle,
                const CabbirdMethodInfoV1* method) noexcept {
    auto original = reinterpret_cast<DeathOriginal>(callback.original);
    if (!original) return;
    const MethodHookLease lease(callback.service.load(std::memory_order_acquire),
                                callback.handle.load(std::memory_order_acquire));
    if (lease) {
        auto* c = Context::active.load(std::memory_order_acquire);
        if (c && c->running.load(std::memory_order_acquire)) {
            KillPayload payload{c, reinterpret_cast<rt::Object*>(entityHandle)};
            static_cast<void>(lease.service->with_runtime(lease.service->user, lease.lease, RecordKillRuntime, &payload));
        }
    }
    original(self, entityHandle, method);
}

void CABBIRD_CALL DeathDetour(void* self, void* entityHandle,
                              const CabbirdMethodInfoV1* method) noexcept {
    DailyEvent(deadCallback, self, entityHandle, method);
}

void CABBIRD_CALL DyingDetour(void* self, void* entityHandle,
                             const CabbirdMethodInfoV1* method) noexcept {
    DailyEvent(dyingCallback, self, entityHandle, method);
}

void EnsureDeathHook(Context& c) noexcept {
    const auto now = GetTickCount64();
    if (now < c.nextDeathHookTry) return;
    c.nextDeathHookTry = now + 2000;
    if (!c.hooks || !c.hooks->create || !c.hooks->begin_callback || !c.hooks->end_callback ||
        !c.hooks->with_runtime) return;
    const auto install = [&](const char* methodName, const char* label,
                             CabbirdUnityMethodHookInfoV1& info, DailyCallback& callback, void* detour) {
        if (info.handle.id != 0u) return;
        try {
            CabbirdStringViewV1 params[1]{
                StringView("Lens.Gameplay.Modules.BigWorld.EntityHandle")};
            CabbirdUnityMethodHookRequestV1 request{sizeof(request)};
            request.method.struct_size = sizeof(request.method);
            request.method.method_kind = CABBIRD_UNITY_METHOD_V1_INSTANCE;
            request.method.module_name = StringView("GameAssembly.dll");
            request.method.type_name = StringView("Lens.Gameplay.Modules.Azur.EnemyUnit");
            request.method.method_name = StringView(methodName);
            request.method.return_type = StringView("System.Void");
            request.method.parameter_types = params;
            request.method.parameter_count = 1u;
            request.detour = detour;
            request.passthrough = &callback.original;
            request.label = StringView(label);
            CabbirdUnityMethodHookInfoV1 created{sizeof(created)};
            const auto status = c.hooks->create(c.hooks->user, &request, &created);
            if (Succeeded(status) && created.handle.id != 0u && callback.original != 0u) {
                info = created;
                callback.handle.store(info.handle, std::memory_order_release);
                callback.service.store(c.hooks, std::memory_order_release);
                Context::active.store(&c, std::memory_order_release);
            }
        } catch (...) {}
    };
    install("OnEntityDead", "local.special-kibo-daily.kill", c.deathHookInfo, deadCallback,
            reinterpret_cast<void*>(&DeathDetour));
    install("OnEntityDying", "local.special-kibo-daily.kill-dying", c.dyingHookInfo, dyingCallback,
            reinterpret_cast<void*>(&DyingDetour));
}

bool ReleaseDeathHook(Context& c) noexcept {
    Context::active.store(nullptr, std::memory_order_release);
    bool released = true;
    const auto release = [&](CabbirdUnityMethodHookInfoV1& info, DailyCallback& callback) noexcept {
        if (info.handle.id == 0u) return;
        if (!c.hooks || !c.hooks->release) {
            released = false;
            return;
        }
        CabbirdStatusV1 status{CABBIRD_STATUS_V1_FAILED, 0u, {nullptr, 0u}};
        try { status = c.hooks->release(c.hooks->user, info.handle); } catch (...) {}
        if (!Succeeded(status) && status.code != CABBIRD_STATUS_V1_NOT_FOUND) {
            released = false;
            return;
        }
        info = {sizeof(info)};
        callback.service.store(nullptr, std::memory_order_release);
        callback.handle.store({}, std::memory_order_release);
        callback.original = 0;
    };

    release(c.deathHookInfo, deadCallback);
    release(c.dyingHookInfo, dyingCallback);
    return released;
}

CabbirdStatusV1 CABBIRD_CALL ScanGame(void* raw, const CabbirdIl2CppApiV2* api) noexcept {
    auto& c = *static_cast<Context*>(raw);
    EnsureDeathHook(c);
    RunScan(c, api);
    return Ok();
}

constexpr std::array<std::int32_t, 9> kLaborOptions{1, 2, 3, 4, 5, 6, 7, 9, 11};

CabbirdStatusV1 LoadFilter(Context& c, const CabbirdHostApiV1* host) {
    const auto config = cabbird::sdk::Host(host).Query<CabbirdConfigServiceV1>(CABBIRD_CONFIG_SERVICE_V1_ID);
    if (!config || config->struct_size < sizeof(CabbirdConfigServiceV1) ||
        !config->register_schema || !config->read || !config->write_atomic)
        return MakeStatus(CABBIRD_STATUS_V1_UNAVAILABLE);
    constexpr std::string_view id = "filter";
    constexpr std::uint32_t version = 1;
    constexpr std::string_view schema =
        R"({"type":"object","properties":{"labor":{"type":"integer","minimum":0,"maximum":11}},"required":["labor"],"additionalProperties":false})";
    CabbirdGenerationHandleV1 handle{};
    auto status = config->register_schema(config->user, StringView(id), version,
        {reinterpret_cast<const std::uint8_t*>(schema.data()), schema.size()}, &handle);
    if (!Succeeded(status)) return status;
    c.settings.Bind(host, config.get(), id, version);
    std::uint32_t loaded{};
    std::size_t size{};
    status = config->read(config->user, StringView(id), &loaded, {}, &size);
    if (status.code == CABBIRD_STATUS_V1_NOT_FOUND) return Ok();
    if (!Succeeded(status) && status.code != CABBIRD_STATUS_V1_BUFFER_TOO_SMALL) return status;
    if (loaded != version || !size) return MakeStatus(CABBIRD_STATUS_V1_FAILED);
    std::string doc(size, '\0');
    status = config->read(config->user, StringView(id), &loaded,
        {reinterpret_cast<std::uint8_t*>(doc.data()), doc.size()}, &size);
    if (!Succeeded(status) || loaded != version || size > doc.size()) return MakeStatus(CABBIRD_STATUS_V1_FAILED);
    doc.resize(size);
    const auto labor = nlohmann::json::parse(doc).at("labor").get<std::int32_t>();
    if (labor && std::ranges::find(kLaborOptions, labor) == kLaborOptions.end())
        return MakeStatus(CABBIRD_STATUS_V1_FAILED);
    c.selectedLabor = labor;
    return Ok();
}

bool HasHistory(const DailyRecords& records) {
    const auto& ledger = records.ledger;
    return ledger.total || ledger.normalKills || ledger.eliteKills || ledger.bossKills ||
        !ledger.captures.empty() || !records.normalCaptures.empty() || !records.eggCaptures.empty();
}

CabbirdStatusV1 CABBIRD_CALL Load(const CabbirdHostApiV1* host, void** output) noexcept {
    if (!host || !output) return MakeStatus(CABBIRD_STATUS_V1_INVALID_ARGUMENT);
    *output = nullptr;
    try {
        auto c = std::make_unique<Context>(host);
        const cabbird::sdk::Host services(host);
        c->core = services.Query<CabbirdCoreServiceV1>(CABBIRD_CORE_SERVICE_V1_ID).get();
        c->ui = services.Query<CabbirdUiServiceV1>(CABBIRD_UI_SERVICE_V1_ID).get();
        c->windows = services.Query<CabbirdWindowServiceV1>(CABBIRD_WINDOW_SERVICE_V1_ID).get();
        c->il2cpp = services.Query<CabbirdIl2CppServiceV2>(CABBIRD_IL2CPP_SERVICE_V2_ID, 2u).get();
        c->hooks = services.Query<CabbirdUnityMethodHookServiceV1>(CABBIRD_UNITY_METHOD_HOOK_SERVICE_V1_ID).get();
        c->storage = services.Query<CabbirdStorageServiceV1>(CABBIRD_STORAGE_SERVICE_V1_ID, CABBIRD_STORAGE_SERVICE_V1_VERSION).get();
        c->scheduler = services.Query<CabbirdSchedulerServiceV1>(CABBIRD_SCHEDULER_SERVICE_V1_ID, CABBIRD_SCHEDULER_SERVICE_V1_VERSION).get();
        const auto state = services.Query<CabbirdPluginStateServiceV1>(CABBIRD_PLUGIN_STATE_SERVICE_V1_ID);
        if (!c->core || !c->core->log || !c->ui || !c->windows ||
            !c->windows->register_window || !c->windows->release_window || !c->windows->state ||
            !c->windows->begin || !c->windows->end || !c->il2cpp ||
            c->il2cpp->struct_size < sizeof(CabbirdIl2CppServiceV2) || !c->il2cpp->with_runtime_v2 ||
            !c->hooks || !c->hooks->create || !c->hooks->release || !c->hooks->begin_callback ||
            !c->hooks->end_callback || !c->hooks->with_runtime)
            return MakeStatus(CABBIRD_STATUS_V1_UNAVAILABLE);
        if (!c->storage || c->storage->struct_size < sizeof(CabbirdStorageServiceV1) ||
            !c->storage->read || !c->storage->write_atomic || !c->scheduler ||
            c->scheduler->struct_size < sizeof(CabbirdSchedulerServiceV1) ||
            !c->scheduler->schedule || !c->scheduler->cancel ||
            !state || state->struct_size < sizeof(CabbirdPluginStateServiceV1) || !state->directory)
            return MakeStatus(CABBIRD_STATUS_V1_UNAVAILABLE);

        std::size_t size{};
        auto status = state->directory(state->user, nullptr, &size);
        if (!Succeeded(status) && status.code != CABBIRD_STATUS_V1_BUFFER_TOO_SMALL)
            return status;
        if (size == 0u) return MakeStatus(CABBIRD_STATUS_V1_UNAVAILABLE);
        std::string directory(size, '\0');
        status = state->directory(state->user, directory.data(), &size);
        if (!Succeeded(status)) return status;
        while (!directory.empty() && directory.back() == '\0') directory.pop_back();
        if (auto result = LoadFilter(*c, host); !Succeeded(result)) return result;
        const auto stateDir = std::filesystem::path(std::u8string_view(
            reinterpret_cast<const char8_t*>(directory.data()), directory.size()));
        // The legacy records live in config/plugins/<id> beside state/plugins/<id>.
        const auto legacyDir = stateDir.parent_path().parent_path().parent_path() /
            "config" / "plugins" / stateDir.filename();
        const auto readOldFile = [](const std::filesystem::path& path, DailyRecords& records,
                                    auto parse, std::string& bytes) {
            std::error_code error;
            if (!std::filesystem::exists(path, error))
                return error ? StateRead::Failed : StateRead::Missing;
            std::ifstream input(path, std::ios::binary);
            if (input) bytes.assign(std::istreambuf_iterator<char>(input), {});
            return input && !bytes.empty() && parse(records, bytes) ? StateRead::Present : StateRead::Failed;
        };
        const auto loadState = [&](std::string_view path, std::string_view legacyName, auto parse,
                                   std::string Context::* pending) {
            std::string bytes;
            auto result = ReadState(c->storage, path, bytes);
            if (result == StateRead::Missing) {
                result = readOldFile(legacyDir / std::filesystem::path(legacyName), *c, parse, bytes);
                if (result == StateRead::Present) (*c).*pending = std::move(bytes);
            } else if (result == StateRead::Present && !parse(*c, bytes)) {
                result = StateRead::Failed;
            }
            if (result == StateRead::Failed) LogPersistFailure(*c, path, CABBIRD_STATUS_V1_FAILED, "read");
            return result != StateRead::Failed;
        };
        if (!loadState(kLedgerPath, "special-kibo-daily-state.txt", LoadLedger, &Context::pendingLedger) ||
            !loadState(kNormalPath, kNormalPath, LoadNormalCaptures, &Context::pendingNormal) ||
            !loadState(kEggPath, kEggPath, LoadEggCaptures, &Context::pendingEgg))
            return MakeStatus(CABBIRD_STATUS_V1_FAILED);
        const auto today = LocalDate();
        if (today.empty()) return MakeStatus(CABBIRD_STATUS_V1_FAILED);
        if (!c->ledger.baseline) c->ledger.date = today;
        // Old normal and hatch formats had no date. Use the accompanying
        // legacy ledger date, while new files keep their own atomic date.
        if (c->normalDate.empty()) c->normalDate = c->ledger.date;
        if (c->eggDate.empty()) c->eggDate = c->ledger.date;
        // The previous local and upstream files do not contain a player ID.
        // They remain separate read-only archives, even on another day.
        if (HasHistory(*c)) c->legacy = static_cast<const DailyRecords&>(*c);
        const auto upstreamDir = legacyDir.parent_path() / "cabbird.special-kibo-daily";
        DailyRecords previous;
        std::string bytes;
        if (readOldFile(upstreamDir / "special-kibo-daily-state.txt", previous, LoadLedger, bytes) == StateRead::Failed ||
            readOldFile(upstreamDir / "normal-captures.tsv", previous, LoadNormalCaptures, bytes) == StateRead::Failed ||
            readOldFile(upstreamDir / "egg-captures.tsv", previous, LoadEggCaptures, bytes) == StateRead::Failed)
            LogPersistFailure(*c, "legacy history", CABBIRD_STATUS_V1_FAILED, "read");
        else if (HasHistory(previous)) c->upstreamLegacy = std::move(previous);
        static_cast<DailyRecords&>(*c) = {};
        *output = c.release();
        return Ok();
    } catch (...) { return MakeStatus(CABBIRD_STATUS_V1_FAILED); }
}

CabbirdStatusV1 CABBIRD_CALL Start(void* raw) noexcept {
    try {
        auto& c = *static_cast<Context*>(raw);
        const auto title = c.text.Text("window.title", "Kibo Daily");
        CabbirdWindowSpecV1 spec{sizeof(spec)};
        spec.id = StringView("local.special-kibo-daily");
        spec.title = StringView(title);
        spec.initial_width = 390.0f;
        spec.initial_height = 240.0f;
        spec.minimum_width = 300.0f;
        spec.minimum_height = 170.0f;
        spec.default_open = 1;
        const auto status = c.windows->register_window(c.windows->user, &spec, &c.window);
        if (!Succeeded(status)) return status;
        c.running.store(true, std::memory_order_release);
        {
            std::scoped_lock lock(c.persistMutex);
            c.persistStopping = false;
            SchedulePersistLocked(c, 0u);
        }
        return Ok();
    } catch (...) { return MakeStatus(CABBIRD_STATUS_V1_FAILED); }
}

CabbirdStatusV1 CABBIRD_CALL Stop(void* raw, std::uint32_t) noexcept {
    try {
        auto& c = *static_cast<Context*>(raw);
        c.running.store(false, std::memory_order_release);
        const bool hooksReleased = ReleaseDeathHook(c);
        // The host has drained Worker callbacks. Queued tasks cannot reacquire a
        // callback lease, so cancel the scheduled item and finish the state writes here.
        CabbirdGenerationHandleV1 task{};
        {
            std::scoped_lock lock(c.persistMutex);
            c.persistStopping = true;
            task = std::exchange(c.persistTask, {});
        }
        if (task.id) {
            const auto status = c.scheduler->cancel(c.scheduler->user, task);
            if (!Succeeded(status) && status.code != CABBIRD_STATUS_V1_CANCELLED &&
                status.code != CABBIRD_STATUS_V1_NOT_FOUND)
                LogPersistFailure(c, "pending state", status.code, "cancel");
        }
        const bool filterSaved = c.settings.Flush();
        const bool persisted = FlushPersist(c) && filterSaved;
        CabbirdStatusV1 result = hooksReleased && persisted ? Ok() : MakeStatus(CABBIRD_STATUS_V1_FAILED);
        if (c.window.id != 0u) {
            const auto released = c.windows->release_window(c.windows->user, c.window);
            if (Succeeded(released) || released.code == CABBIRD_STATUS_V1_NOT_FOUND) c.window = {};
            else result = released;
        }
        return result;
    } catch (...) { return MakeStatus(CABBIRD_STATUS_V1_FAILED); }
}

void CABBIRD_CALL Unload(void* raw) noexcept {
    try { delete static_cast<Context*>(raw); } catch (...) {}
}

void CABBIRD_CALL Update(void* raw, double) noexcept {
    try {
        auto& c = *static_cast<Context*>(raw);
        if (!c.running.load(std::memory_order_acquire)) return;
        const auto now = std::chrono::steady_clock::now();
        if (now < c.nextPoll) return;
        c.nextPoll = now + std::chrono::seconds(2);
        static_cast<void>(c.il2cpp->with_runtime_v2(c.il2cpp->user, ScanGame, &c));
    } catch (...) {}
}

void DrawDetails(const CabbirdUiServiceV1* ui, Context& c, const CaptureEntry& entry) {
    ui->separator(ui->user);
    const std::string nameArg = entry.name;
    const std::string_view nameArgs[]{nameArg};
    ui->text(ui->user, StringView(c.text.Format("capture.name", "Name: {0}", nameArgs)));
    if (entry.special) {
        const std::string typeArg = SpecialTypeText(c.text, entry.special);
        const std::string_view typeArgs[]{typeArg};
        ui->text(ui->user, StringView(c.text.Format("capture.type", "Type: {0}", typeArgs)));
        const std::string sourceArg = CaptureSourceText(c.text, entry);
        const std::string_view sourceArgs[]{sourceArg};
        ui->text(ui->user, StringView(c.text.Format("capture.source", "Source: {0}", sourceArgs)));
    }
    const std::string timeArg = entry.caughtAt;
    const std::string_view timeArgs[]{timeArg};
    ui->text(ui->user, StringView(c.text.Format("capture.time", "Recorded at: {0}", timeArgs)));
    const std::string level = std::to_string(entry.lv),
        exp = std::to_string(entry.exp), rank = std::to_string(entry.rank);
    const std::string_view baseArgs[]{level, exp, rank};
    ui->text(ui->user, StringView(c.text.Format("capture.base",
        "Level {0} / EXP {1} / Rank {2}", baseArgs)));
    const std::string favorLv = std::to_string(entry.favorLv),
        favorVal = std::to_string(entry.favorVal), grade = std::to_string(entry.grade);
    const std::string gradePrefix = GradePrefix(entry);
    const std::string_view favorArgs[]{favorLv, favorVal, grade, gradePrefix};
    ui->text(ui->user, StringView(c.text.Format("capture.favor",
    "Favor Lv.{0} ({1}) / Grade {3}{2}", favorArgs)));
    if (entry.hasSix) {
        const auto names = StatNames(c.text);
        ui->text(ui->user, StringView(c.text.Text("detail.six", "Six stats")));
        for (std::size_t i = 0; i < entry.six.size(); ++i) {
            static constexpr std::array<const char*, 9> letters{
                "F", "E", "D", "C", "B", "A", "S", "SS", "SSS"};
            const auto gradeLevel = entry.gradeLevels[i];
            const char* letter = gradeLevel >= 1 && gradeLevel <= 9 ? letters[gradeLevel - 1] : "";
            char line[128]{};
            if (i == 3)
                std::snprintf(line, sizeof(line), "%s %s: %.1f%% + %.1f%%", letter, names[i].c_str(),
                    entry.six[i].base / 100.0f, entry.six[i].extra / 100.0f);
            else
                std::snprintf(line, sizeof(line), "%s %s: %.0f + %.0f", letter, names[i].c_str(),
                    entry.six[i].base, entry.six[i].extra);
            ui->text(ui->user, StringView(line));
        }
    }
    else {
        ui->text(ui->user, StringView(c.text.Text("normal.no_six", "This Kibo has no six-stat data yet.")));
    }
    if (entry.baseSpeed > 0.0f && entry.speed) {
        char value[64]{};
        std::snprintf(value, sizeof(value), "%.0f",
            std::floor(entry.baseSpeed * entry.speed / 10000.0 / 100.0 * 1.10));
        const std::string_view args[]{value};
        ui->text(ui->user, StringView(c.text.Format("detail.mount_speed", "Mount speed: {0}", args)));
    } else if (entry.speed) {
        char value[64]{};
        std::snprintf(value, sizeof(value), "%.2f", entry.speed / 100.0);
        const std::string_view args[]{value};
        ui->text(ui->user, StringView(c.text.Format("detail.speed_multiplier", "Speed multiplier: {0}%", args)));
    }
    if (entry.height) {
        const std::string body = BodyName(c.text, entry.height);
        const std::string_view bodyArgs[]{body};
        ui->text(ui->user, StringView(c.text.Format("detail.body", "Body: {0}", bodyArgs)));
        char value[64]{};
        std::snprintf(value, sizeof(value), "%.0f", entry.height / 10000.0);
        const std::string_view heightArgs[]{value};
        ui->text(ui->user, StringView(c.text.Format("detail.height", "Height: {0}cm", heightArgs)));
    }
    if (entry.petStage) {
        const std::string stage = StageName(c.text, entry.petStage);
        const std::string_view stageArgs[]{stage};
        ui->text(ui->user, StringView(c.text.Format("detail.stage", "Stage: {0}", stageArgs)));
    }
    if (!entry.elementNames.empty()) {
        std::string e = c.text.Text("detail.elements", "Elements: ");
        for (const auto& name : entry.elementNames) e += name + " ";
        ui->text(ui->user, StringView(e));
    } else if (!entry.elements.empty()) {
        std::string e = c.text.Text("detail.element_ids", "Element IDs: ");
        for (const auto id : entry.elements) e += std::to_string(id) + " ";
        ui->text(ui->user, StringView(e));
    }
    if (!entry.raceNames.empty()) {
        std::string rr = c.text.Text("detail.races", "Races: ");
        for (const auto& name : entry.raceNames) rr += name + " ";
        ui->text(ui->user, StringView(rr));
    } else if (!entry.races.empty()) {
        std::string rr = c.text.Text("detail.race_ids", "Race IDs: ");
        for (const auto id : entry.races) rr += std::to_string(id) + " ";
        ui->text(ui->user, StringView(rr));
    }
    if (!entry.factorNames.empty()) {
        std::string factors = c.text.Text("detail.factors", "Factors: ");
        bool factorFirst = true;
        for (int pass = 0; pass < 2; ++pass)
            for (std::size_t i = 0; i < entry.factorNames.size(); ++i) {
                const bool innate = i < entry.factorInnate.size() && entry.factorInnate[i];
                if (innate != (pass == 0)) continue;
                if (!factorFirst) factors += " / ";
                factorFirst = false;
                if (innate) factors += c.text.Text("detail.innate_prefix", "Innate·");
                factors += entry.factorNames[i];
            }
        if (HAS_UI_FIELD(ui, text_wrapped)) ui->text_wrapped(ui->user, StringView(factors));
        else ui->text(ui->user, StringView(factors));
    }
    DrawTalentLines(ui, c, entry);
    if (!entry.laborGrades.empty()) {
        std::string lab = c.text.Text("detail.labor", "Homestead work grades: ");
        for (const auto& [id, score] : entry.laborGrades)
            lab += LaborName(c.text, id) + " " + std::to_string(score) + "  ";
        ui->text(ui->user, StringView(lab));
    }
    ui->separator(ui->user);
    ui->text(ui->user, StringView(c.text.Text("capture.book", "Dex entry")));
    if (entry.desc.empty()) ui->text(ui->user, StringView(c.text.Text("capture.no_desc", "No dex description available.")));
    else if (HAS_UI_FIELD(ui, text_wrapped)) ui->text_wrapped(ui->user, StringView(entry.desc));
    else ui->text(ui->user, StringView(entry.desc));
}

void DrawHatchTotal(const CabbirdUiServiceV1* ui, Context& c, std::size_t special, std::size_t ordinary) {
    const auto total = std::to_string(special + ordinary);
    const auto rare = std::to_string(special), normal = std::to_string(ordinary);
    const std::string_view args[]{total, rare, normal};
    ui->text(ui->user, StringView(c.text.Format("status.hatch_summary",
        "Eggs hatched: {0} total, {1} special, {2} ordinary", args)));
}

std::int32_t LaborScore(const CaptureEntry& entry, std::int32_t job) {
    for (const auto& [id, score] : entry.laborGrades) if (id == job) return score;
    return -1;
}

void DrawCaptures(const CabbirdUiServiceV1* ui, Context& c, int page, const std::vector<CaptureEntry>& entries,
                  std::uint64_t selected, std::int32_t labor) {
    const auto button = [&](const std::string& label) {
        return ui->button(ui->user, StringView(label), 0, 0) != 0;
    };
    if (page == 2) {
        int column{};
        for (const auto id : kLaborOptions) {
            const auto count = std::ranges::count_if(entries, [id](const auto& e) { return LaborScore(e, id) >= 0; });
            if (column++ % 3 != 0 && HAS_UI_FIELD(ui, same_line)) ui->same_line(ui->user, 0, -1);
            const auto name = LaborName(c.text, id), amount = std::to_string(count);
            const std::string_view args[]{name, amount};
            const auto label = c.text.Format("normal.labor_filter", "{0} ({1})", args);
            if (button((labor == id ? "▶ " : "") + label + "##skd-labor-" + std::to_string(id))) {
                labor = labor == id ? 0 : id;
                selected = 0;
                {
                    std::scoped_lock lock(c.mutex);
                    c.selectedLabor = labor;
                    c.selectedNormal = 0;
                }
                c.settings.Queue(nlohmann::json{{"labor", labor}}.dump());
            }
        }
    }
    std::vector<const CaptureEntry*> rows;
    for (const auto& entry : entries)
        if (page != 2 || !labor || LaborScore(entry, labor) >= 0) rows.push_back(&entry);
    if (page == 2 && labor)
        std::stable_sort(rows.begin(), rows.end(), [labor](const auto* a, const auto* b) {
            return LaborScore(*a, labor) > LaborScore(*b, labor);
        });
    const auto count = std::to_string(rows.size());
    const std::string_view countArgs[]{count};
    if (page == 1)
        ui->text(ui->user, StringView(c.text.Format("captures.title", "Special Kibos: {0}", countArgs)));
    else if (page == 3)
        ui->text(ui->user, StringView(c.text.Format("egg.heading", "Hatched Kibos · {0}", countArgs)));
    else {
        const auto heading = labor ? LaborName(c.text, labor) : c.text.Text("normal.heading", "Wild Kibos");
        const std::string_view args[]{heading, count};
        ui->text(ui->user, StringView(c.text.Format("normal.heading.labor", "{0} · {1} Kibos", args)));
    }
    if (rows.empty()) {
        if (page == 1) ui->text(ui->user, StringView(c.text.Text("captures.empty", "No special Kibo details recorded.")));
        else if (page == 3) ui->text(ui->user, StringView(c.text.Text("egg.empty", "No hatched Kibos recorded.")));
        else if (entries.empty()) ui->text(ui->user, StringView(c.text.Text("normal.empty", "No wild Kibos recorded.")));
        else ui->text(ui->user, StringView(c.text.Text("normal.empty_labor", "No captured Kibos use this trade.")));
        return;
    }
    for (const auto* row : rows) {
        const auto& entry = *row;
        std::string label = entry.guid == selected ? "▶ " : "";
        if (entry.special)
            label += CaptureSourceText(c.text, entry) + " · " + SpecialTypeText(c.text, entry.special) + " · ";
        const std::string level = std::to_string(entry.lv);
        const std::string_view rowArgs[]{entry.name, level, entry.caughtAt};
        label += c.text.Format("capture.row", "{0} · Lv.{1} · {2}", rowArgs);
        if (page == 2 && labor) {
            const auto job = LaborName(c.text, labor), score = std::to_string(LaborScore(entry, labor));
            const std::string_view args[]{job, score};
            label += " · " + c.text.Format("capture.labor_score", "{0} {1}", args);
        }
        label += TalentSuffix(c.text, entry);
        label += page == 1 ? "##skd-capture-" : page == 2 ? "##skd-normal-" : "##skd-egg-";
        if (button(label + std::to_string(entry.guid))) {
            selected = selected == entry.guid ? 0 : entry.guid;
            std::scoped_lock lock(c.mutex);
            (page == 1 ? c.selectedCapture : page == 2 ? c.selectedNormal : c.selectedEgg) = selected;
        }
        if (entry.guid == selected) DrawDetails(ui, c, entry);
    }
}

void CABBIRD_CALL Draw(void* raw, const CabbirdUiServiceV1* ui) noexcept {
    try {
        auto& c = *static_cast<Context*>(raw);
        if (!ui || !HAS_UI_FIELD(ui, text) || !HAS_UI_FIELD(ui, separator) ||
            !HAS_UI_FIELD(ui, button) || c.window.id == 0u) return;
        CabbirdWindowStateV1 state{sizeof(state)};
        if (!Succeeded(c.windows->state(c.windows->user, c.window, &state)) || state.open == 0) return;
        std::int32_t visible{};
        if (!Succeeded(c.windows->begin(c.windows->user, c.window, 0u, &visible))) return;
        struct EndWin {
            const CabbirdWindowServiceV1* windows;
            CabbirdGenerationHandleV1 handle;
            ~EndWin() { static_cast<void>(windows->end(windows->user, handle)); }
        } endWin{c.windows, c.window};
        // begin_window may return success with a collapsed/hidden window. Its
        // matching end_window must still run or Cabbird marks the UI stack unbalanced.
        if (visible == 0) return;

        const auto button = [&](std::string label, bool active) {
            if (active) label.insert(0, "▶ ");
            return ui->button(ui->user, StringView(label), 0, 0) != 0;
        };
        const auto sameLine = [&] { if (HAS_UI_FIELD(ui, same_line)) ui->same_line(ui->user, 0, -1); };
        if (c.legacy || c.upstreamLegacy) {
            int archive = c.archive;
            if (button(c.text.Text("history.current", "Current player") + "##skd-live", archive == 0)) archive = 0;
            if (c.legacy) {
                sameLine();
                if (button(c.text.Text("history.local", "Local archive") + "##skd-local", archive == 1)) archive = 1;
            }
            if (c.upstreamLegacy) {
                sameLine();
                if (button(c.text.Text("history.imported", "Upstream archive") + "##skd-upstream", archive == 2)) archive = 2;
            }
            if (archive != c.archive) {
                std::scoped_lock lock(c.mutex);
                c.archive = archive;
                c.selectedCapture = c.selectedNormal = c.selectedEgg = 0;
            }
        }
        if (!c.archive) {
            SYSTEMTIME now{};
            GetLocalTime(&now);
            char clock[32]{}, resetIn[32]{};
            std::snprintf(clock, sizeof(clock), "%04u-%02u-%02u %02u:%02u:%02u",
                now.wYear, now.wMonth, now.wDay, now.wHour, now.wMinute, now.wSecond);
            const auto celebration = CalendarDayText(c.text, now);
            std::string local = clock;
            if (!celebration.empty()) local += " · " + celebration;
            const std::string_view clockArgs[]{local};
            ui->text(ui->user, StringView(c.text.Format("status.now", "Current local time: {0}", clockArgs)));
            std::tm reset{};
            reset.tm_year = now.wYear - 1900;
            reset.tm_mon = now.wMonth - 1;
            reset.tm_mday = now.wDay + (now.wHour >= 4);
            reset.tm_hour = 4;
            reset.tm_isdst = -1;
            const auto untilReset = static_cast<int>(std::difftime(std::mktime(&reset), std::time(nullptr)));
            if (untilReset > 0) {
                std::snprintf(resetIn, sizeof(resetIn), "%02d:%02d:%02d",
                    untilReset / 3600, (untilReset / 60) % 60, untilReset % 60);
                const std::string_view resetArgs[]{resetIn};
                ui->text(ui->user, StringView(c.text.Format("status.reset_in",
                    "Until next 04:00 reset: {0}", resetArgs)));
            }
        }
        auto& page = c.skdPage;
        if (button(c.text.Text("page.summary", "Summary") + "##skd-page-summary", page == 0)) page = 0;
        sameLine();
        if (button(c.text.Text("page.captures", "Special Kibos") + "##skd-page-captures", page == 1)) page = 1;
        sameLine();
        if (button(c.text.Text("page.normal", "Wild Kibos") + "##skd-page-normal", page == 2)) page = 2;
        sameLine();
        if (button(c.text.Text("page.eggs", "Hatched Kibos") + "##skd-page-eggs", page == 3)) page = 3;
        ui->separator(ui->user);

        Ledger snapshot;
        std::vector<CaptureEntry> entries;
        std::uint64_t baselineCount{}, selected{};
        std::int32_t labor{};
        std::size_t ordinaryHatches{};
        {
            std::scoped_lock lock(c.mutex);
            if (!c.archive && c.waiting) return;
            const auto& day = c.archive == 1 ? *c.legacy :
                              c.archive == 2 ? *c.upstreamLegacy : static_cast<const DailyRecords&>(c);
            const auto& ledger = day.ledger;
            snapshot.date = ledger.date;
            snapshot.total = ledger.total;
            ordinaryHatches = day.eggCaptures.size();
            if (!page) {
                snapshot.baseline = ledger.baseline;
                snapshot.exact = ledger.exact;
                snapshot.normalKills = ledger.normalKills;
                snapshot.eliteKills = ledger.eliteKills;
                snapshot.bossKills = ledger.bossKills;
                baselineCount = day.baselineCount;
                for (const auto& capture : ledger.captures) {
                    auto& summary = snapshot.captures.emplace_back();
                    summary.special = capture.special;
                    summary.catchLevel = capture.catchLevel;
                }
            } else if (page == 1) {
                entries = ledger.captures;
                selected = c.selectedCapture;
            } else if (page == 2) {
                entries = day.normalCaptures;
                if (!day.normalDate.empty()) snapshot.date = day.normalDate;
                labor = c.selectedLabor;
                selected = c.selectedNormal;
            } else {
                entries = day.eggCaptures;
                if (!day.eggDate.empty()) snapshot.date = day.eggDate;
                for (const auto& capture : ledger.captures)
                    if (capture.catchLevel == 0u) entries.push_back(capture);
                selected = c.selectedEgg;
            }
        }
        if (c.archive) {
            const auto date = snapshot.date.empty() ? c.text.Text("history.no_date", "Undated") : snapshot.date;
            const std::string_view args[]{date};
            ui->text(ui->user, StringView(c.text.Format("history.date", "Archive · {0} · Player unknown", args)));
        }
        if (page) {
            if (page == 1 && snapshot.total > entries.size()) {
                const auto count = std::to_string(snapshot.total - entries.size());
                const std::string_view args[]{count};
                ui->text(ui->user, StringView(c.text.Format("captures.partial_note",
                    "{0} earlier special Kibos only have counts.", args)));
            }
            if (page == 3) {
                DrawHatchTotal(ui, c, entries.size() - ordinaryHatches, ordinaryHatches);
                std::stable_sort(entries.begin(), entries.end(), [](const auto& a, const auto& b) {
                    return a.caughtAt < b.caughtAt;
                });
            }
            DrawCaptures(ui, c, page, entries, selected, labor);
        } else {
            const std::string date = snapshot.date;
            const std::string_view dateArgs[]{date};
            if (!c.archive) ui->text(ui->user, StringView(c.text.Format("status.date",
                "Date: {0} (local date, resets at 04:00)", dateArgs)));
            const std::string total = std::to_string(snapshot.total);
            const std::string_view totalArgs[]{total};
            ui->text(ui->user, StringView(c.text.Format("status.total",
                "Special Kibos acquired: {0}", totalArgs)));
            const std::string flash = std::to_string(snapshot.exact[1]),
                star = std::to_string(snapshot.exact[3]),
                color = std::to_string(snapshot.exact[0]),
                flashStar = std::to_string(snapshot.exact[4]),
                flashColor = std::to_string(snapshot.exact[2]);
            const std::string_view breakdownArgs[]{flash, star, color, flashStar, flashColor};
            ui->text(ui->user, StringView(c.text.Format("status.breakdown",
                "Flash {0} / Star {1} / Color {2} / Flash+Star {3} / Flash+Color {4}", breakdownArgs)));
            std::array<std::uint64_t, 5> wildExact{}, eggExact{};
            std::uint64_t wildSource{}, eggSource{}, unknownSource =
                snapshot.total > snapshot.captures.size() ? snapshot.total - snapshot.captures.size() : 0u;
            for (const auto& entry : snapshot.captures) {
                if (!entry.catchLevel) {
                    ++unknownSource;
                } else if (*entry.catchLevel == 0u) {
                    ++eggSource;
                    if (entry.special >= 1u && entry.special <= 5u) ++eggExact[entry.special - 1u];
                } else {
                    ++wildSource;
                    if (entry.special >= 1u && entry.special <= 5u) ++wildExact[entry.special - 1u];
                }
            }
            const auto sourceBreakdown = [&](const std::array<std::uint64_t, 5>& counts) {
                const std::string sourceFlash = std::to_string(counts[1]),
                    sourceStar = std::to_string(counts[3]), sourceColor = std::to_string(counts[0]),
                    sourceFlashStar = std::to_string(counts[4]), sourceFlashColor = std::to_string(counts[2]);
                const std::string_view args[]{sourceFlash, sourceStar, sourceColor, sourceFlashStar, sourceFlashColor};
                return c.text.Format("status.breakdown",
                    "Flash {0} / Star {1} / Color {2} / Flash+Star {3} / Flash+Color {4}", args);
            };
            const std::string wildText = std::to_string(wildSource), eggText = std::to_string(eggSource);
            const std::string_view wildArgs[]{wildText}, eggArgs[]{eggText};
            ui->text(ui->user, StringView(c.text.Format("status.captured_specials",
                "Special Kibos captured: {0}", wildArgs)));
            ui->text(ui->user, StringView(sourceBreakdown(wildExact)));
            ui->text(ui->user, StringView(c.text.Format("status.hatched_specials",
                "Special Kibos hatched: {0}", eggArgs)));
            ui->text(ui->user, StringView(sourceBreakdown(eggExact)));
            if (unknownSource != 0u) {
                const std::string unknownText = std::to_string(unknownSource);
                const std::string_view unknownArgs[]{unknownText};
                ui->text(ui->user, StringView(c.text.Format("status.unknown_specials",
                    "Source unknown: {0}", unknownArgs)));
            }
            if (snapshot.total == 0u)
                ui->text(ui->user, StringView(c.text.Text("status.none", "No special Kibos recorded.")));
            const std::string normalKills = std::to_string(snapshot.normalKills),
                eliteKills = std::to_string(snapshot.eliteKills),
                bossKills = std::to_string(snapshot.bossKills);
            const std::string_view normalArgs[]{normalKills};
            ui->text(ui->user, StringView(c.text.Format("status.normal_kills",
                "Normal Kibos defeated: {0}", normalArgs)));
            const std::string_view eliteArgs[]{eliteKills};
            ui->text(ui->user, StringView(c.text.Format("status.elite_kills",
                "Elite Kibos defeated: {0}", eliteArgs)));
            const std::string_view bossArgs[]{bossKills};
            ui->text(ui->user, StringView(c.text.Format("status.boss_kills",
                "Boss Kibos defeated: {0}", bossArgs)));
            DrawHatchTotal(ui, c, static_cast<std::size_t>(eggSource), ordinaryHatches);
            if (!c.archive && snapshot.baseline) {
                const std::string baseline = std::to_string(baselineCount);
                const std::string_view baselineArgs[]{baseline};
                ui->text(ui->user, StringView(c.text.Format("status.baseline",
                    "Baseline: {0} existing special Kibos are not counted today.", baselineArgs)));
            }
        }
    } catch (...) {}
}

} // namespace

CABBIRD_SDK_EXPORT CabbirdStatusV1 CABBIRD_CALL CabbirdPluginEntryV1(CabbirdPluginDescriptorV1* descriptor) {
    if (!descriptor || descriptor->struct_size < sizeof(*descriptor) ||
        descriptor->api_major != CABBIRD_PLUGIN_API_V1_MAJOR)
        return MakeStatus(CABBIRD_STATUS_V1_INVALID_ARGUMENT);
    *descriptor = {sizeof(*descriptor), CABBIRD_PLUGIN_API_V1_MAJOR, CABBIRD_PLUGIN_API_V1_MINOR,
        StringView("local.special-kibo-daily"), StringView("Kibo Daily"),
        StringView("z1364525045 / Stars426 / CarolBicsi"), StringView("1.1.0"), Load, Start, Stop, Unload, Update, Draw};
    return Ok();
}
