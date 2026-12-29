#include "../shared/activity_provider.hpp"
#include "../shared/suite_packages.hpp"
// Native warehouse scanning, release rules and inventory export.
// Game publishes immutable snapshots; Render sends typed requests. All file
// writes run on Worker, and no plugin source is evaluated in the game VM.

#include "cabbird/plugin_support/automation.hpp"
#include "cabbird/plugin_support/inventory_native.hpp"
#include "cabbird/plugin_support/inventory_release.hpp"
#include "cabbird/plugin_support/native_runtime.hpp"
#include "cabbird/plugin_support/xlua_values.hpp"
#include "cabbird/sdk/cabbird_sdk.h"
#include "cabbird/sdk/cpp.hpp"
#include "cabbird/plugin_support/responsive_list.hpp"
#include "cabbird/sdk/localization.hpp"
#include "cabbird/sdk/config_save_queue.hpp"
#include "cabbird/sdk/services/game_lifecycle.h"
#include "cabbird/sdk/services/ui_resources.h"

#include "../KiboRelease/lock_batch.hpp"
#include "../HomeInventory/owned_details.hpp"
#include "pet_names.hpp"
#include "release_assist.hpp"
#include "release_scan.hpp"

#include <nlohmann/json.hpp>

#include <Windows.h>

#include <algorithm>
#include <array>
#include <atomic>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <cstdint>
#include <deque>
#include <cstring>
#include <filesystem>
#include <fstream>
#include <map>
#include <optional>
#include <set>
#include <memory>
#include <mutex>
#include <string>
#include <unordered_map>
#include <unordered_set>
#include <vector>

namespace {
namespace sdk = cabbird::sdk;
using namespace cabbird::plugins;
namespace inventory = cabbird::plugins::inventory;
using NativeRuntime = cabbird::plugins::native::Runtime;
using cabbird::plugins::automation::WindowFrame;
using sdk::Host;
using sdk::StringView;
using sdk::Succeeded;

constexpr std::size_t kSearchLength = 63;
std::string SearchText(std::string text) {
    std::size_t length{};
    for (std::size_t i = 0; i < text.size(); ++i) {
        if (!text[i] || ((text[i] & 0xc0) != 0x80 && ++length > kSearchLength)) {
            text.resize(i);
            break;
        }
    }
    return text;
}

constexpr auto kId = "carolbicsi.kibo-release-suite";
constexpr auto kName = "Kibo Release & Home (2-in-1)";

// The document of the settings of the plugin.
constexpr auto kConfig = "settings";

// The schema of that document.
constexpr auto kConfigSchema = R"json({
  "type": "object",
  "properties": {
    "autoRefresh": { "type": "boolean" },
    "refreshSeconds": { "type": "integer", "minimum": 5, "maximum": 300 },
    "lockDelayMs": { "type": "integer", "minimum": 300, "maximum": 10000 },
    "nameLanguage": { "type": "string", "enum": ["auto", "game", "zh-CN", "zh-TW"] },
    "tierFilter": { "type": "integer", "minimum": -1, "maximum": 4 },
    "lockFilter": { "type": "integer", "minimum": 0, "maximum": 2 },
    "search": { "type": "string", "maxLength": 63 },
    "release": { "type": "object" }
  }
})json";

// Reads a document of the plugin, and gives an empty one when the document
// is not of the shape that is wanted.
nlohmann::json ReadDocument(const std::string& text) {
    if (text.empty()) return nlohmann::json::object();
    try {
        return nlohmann::json::parse(text);
    } catch (...) {
        return nlohmann::json::object();
    }
}

// The settings of the language of the names of the pets, as they are saved.
// auto follows the language of the window.
constexpr std::array<const char*, 4> kNameLanguages{"auto", "game", "zh-CN", "zh-TW"};

// The colours of the starlit pets, 1001 to 1015, by the two colours of the
// table pet_color of the game (colorRgb1 and colorRgb2).  The window shows
// a strip of the two beside the name of the colour.
constexpr int kStarColorFirst = 1001;
// The size of the strip, in pixels of the window.
constexpr std::uint32_t kSwatchWidth = 60, kSwatchHeight = 22;
constexpr std::array<std::array<std::uint8_t, 6>, 15> kStarColors{{
    {191, 68, 0, 255, 210, 69},   {184, 0, 4, 191, 31, 0},     {227, 151, 0, 213, 217, 0},
    {0, 132, 106, 107, 191, 112}, {42, 126, 0, 191, 187, 72},  {0, 118, 121, 132, 191, 174},
    {0, 50, 177, 0, 198, 255},    {62, 0, 191, 0, 37, 191},    {20, 20, 191, 38, 25, 25},
    {249, 0, 255, 111, 29, 191},  {0, 228, 140, 4, 49, 191},   {191, 18, 0, 191, 11, 17},
    {171, 49, 44, 191, 92, 100},  {13, 85, 163, 141, 163, 191}, {199, 46, 11, 191, 118, 32},
}};

// The kind of a pet of the game that is starlit, and the one that is
// starlit and flashes (Protocal.Cs.PetSpecialType).
constexpr int kSpecialStarlit = 4;
constexpr int kSpecialStarlitFlash = 5;

struct ListFilters final {
    int tier{-1};
    int lock{};
    std::string search;
    bool operator==(const ListFilters&) const = default;
};

struct Settings final {
    // Whether the data is written down again and again while the game runs.
    bool autoRefresh{false};
    // How often it is written down, in seconds.
    std::uint32_t refreshSeconds{10};
    // The pause between two lock requests, in milliseconds.
    std::uint32_t lockDelayMs{1500};
    // The language the names of the pets are shown in: one of
    // kNameLanguages.
    int nameLanguage{0};
    ListFilters filters;

    // The rules of the release assistant.
    std::string release;
    std::string to_json() const {
        nlohmann::json document;
        document["autoRefresh"] = autoRefresh;
        document["refreshSeconds"] = refreshSeconds;
        document["lockDelayMs"] = lockDelayMs;
        document["nameLanguage"] = kNameLanguages[static_cast<std::size_t>(nameLanguage)];
        document["tierFilter"] = filters.tier;
        document["lockFilter"] = filters.lock;
        document["search"] = filters.search;
        document["release"] = ReadDocument(release);
        return document.dump();
    }
    void from_json(const std::string& text) {
        const auto document = ReadDocument(text);
        if (!document.is_object()) return;
        const auto refresh = document.find("autoRefresh");
        if (refresh != document.end() && refresh->is_boolean())
            autoRefresh = refresh->get<bool>();
        const auto seconds = document.find("refreshSeconds");
        if (seconds != document.end() && seconds->is_number_integer()) {
            const auto value = seconds->get<int>();
            if (value >= 5 && value <= 300) refreshSeconds = static_cast<std::uint32_t>(value);
        }
        const auto delay = document.find("lockDelayMs");
        if (delay != document.end() && delay->is_number_integer()) {
            const auto value = delay->get<std::int64_t>();
            if (value >= 300 && value <= 10000) lockDelayMs = static_cast<std::uint32_t>(value);
        }
        const auto language = document.find("nameLanguage");
        if (language != document.end() && language->is_string()) {
            const auto value = language->get<std::string>();
            for (std::size_t index = 0; index < kNameLanguages.size(); ++index)
                if (value == kNameLanguages[index]) nameLanguage = static_cast<int>(index);
        }
        const auto tier = document.find("tierFilter");
        if (tier != document.end() && tier->is_number_integer() && *tier >= -1 && *tier <= 4)
            filters.tier = tier->get<int>();
        const auto lock = document.find("lockFilter");
        if (lock != document.end() && lock->is_number_integer() && *lock >= 0 && *lock <= 2)
            filters.lock = lock->get<int>();
        const auto search = document.find("search");
        if (search != document.end() && search->is_string()) {
            const auto& value = search->get_ref<const std::string&>();
            if (value.find('\0') == std::string::npos) filters.search = SearchText(value);
        }
        const auto rules = document.find("release");
        if (rules != document.end() && rules->is_object()) release = rules->dump();
    }
};

// What the export is doing and what it has done.
using Warehouse = std::shared_ptr<const ::homeinventory::owned::Summary>;

struct Report final {
    // idle, exporting, done or failed.
    std::string stage{"idle"};
    // The name of the step that runs now.
    std::string step{};
    // The number of the kinds of goods and of the pets of the last export.
    std::string goods{};
    std::string pets{};
    std::string species{};
    // The identity of the player, for the files of two accounts do not mix.
    std::string uid{};
    // Why the export failed, if it did.
    std::string error{};
    // How many times the data was written down.
    std::uint32_t exports{};
    Warehouse warehouse;

    std::string summary(const sdk::Localizer& text) const {
        if (stage == "failed") {
            const std::array<std::string_view, 1> values{error};
            return text.Format("export.summary.failed", "the export failed: {0}", values);
        }
        if (stage == "done") {
            const std::array<std::string_view, 4> values{uid, goods, pets, species};
            return text.Format("export.summary.done",
                "UID {0} · goods {1} kinds · pets {2} ({3} kinds)", values);
        }
        if (stage == "waiting")
            return text.Text("export.waiting", "Export will resume when game data is ready");
        if (stage == "exporting") {
            const std::array<std::string_view, 1> values{step};
            return text.Format("export.summary.exporting", "the export runs: {0}", values);
        }
        // Nothing is said before there is something to say, for a text that
        // says nothing is a text that is of no use to the player.
        return {};
    }

    // The report is the same when it says the same thing.  The window reads
    // the report, and the report is published when it changes and not on
    // every frame.
    bool operator==(const Report& other) const {
        return stage == other.stage && step == other.step && goods == other.goods &&
               pets == other.pets && species == other.species && uid == other.uid &&
               error == other.error && exports == other.exports && warehouse == other.warehouse;
    }
};

// One row of the list of the pets.
struct ReleaseRow final {
    // The identity of the pet.  It names the row, for the choice of the
    // player must not move when the list of the pets does.
    std::uint64_t guid{};
    // The form of the pet and the fields the preview needs to tell which
    // pet of a species the game will keep.
    int petId{};
    int petTalentId{};
    int gradeRank{};
    int grade{};
    int lv{};
    // The name as it is shown, and the one the game wrote, for the search
    // finds a pet by either.
    std::string name;
    std::string gameName;
    // The tier the pet is worth, locked or not, and the text of it.
    int tier{};
    // Whether the pet is never given away: it is of the hard tier or it is
    // locked. A locked safe-release pet is listed in the safe tier but is
    // still blocked here until it has been unlocked.
    bool hardProtected{false};
    std::string tierText;
    std::string reasons;
    // The letter of the grade of the pet, the mark of the lock, and the
    // marks of the works of the pet.
    std::string gradeText;
    std::string lockText;
    std::string laborText;
    // Whether the pet is starlit, and its colour: 1 to 15, or zero when the
    // colour is not known.  The kind and the colour lead the reasons.
    bool starlit{false};
    int starColor{0};
    // Whether the pet is locked, and whether the rules would still keep it
    // if it were not, for the second press of an unlock says how many of
    // the pets are worth keeping.
    bool locked{false};
    bool keepIfUnlocked{false};
    // The house the pet lives in, for the search finds it by that too.
    std::string boxName;
    // The name of the box of the pet.  The window gives every box a name of
    // its own, and the name tells which pet it belongs to.
    std::string checkName;
    // The label of the button that shows the pet in its box in the game.
    std::string locateLabel;
};

struct ProtectSpeciesOption final {
    int id{};
    std::string name;
    std::size_t count{};
};

struct ProtectTalentOption final {
    int id{};
    int level{};
    std::string name;
    std::size_t count{};
};

// The picture of the warehouse.
//
// The game domain makes it and the window reads it.  It is never changed
// once it is published, for the window may hold it while the game domain
// makes the next one.
struct ReleaseView final {
    std::set<std::string> houses;
    std::map<int, ProtectSpeciesOption> species;
    std::map<int, ProtectTalentOption> talents;
    std::map<int, int> talentGroups;
    // Grows every time the picture is made again.
    std::uint64_t generation{};
    std::uint64_t rulesVersion{};
    // Every pet of the warehouse, and not only the ones that are shown.
    std::vector<ReleaseRow> rows;
    // The choices of the custom rule pickers, made with the rows so the
    // window reads nothing the game domain can change.
    std::vector<std::pair<int, std::string>> pickerTalents;
    std::vector<std::pair<int, std::string>> pickerGenes;
    // How many pets of the warehouse there are in every tier.
    std::uint32_t tierCounts[4]{};
    // The words of the buttons of the filter, made once when the picture is
    // made.  The window does not make them again every frame, for the making
    // of a word is an allocation and the window must not allocate.
    std::string filterLabels[6];
    // How many pets are locked and how many are not within every upper
    // filter: all, the four tiers, and starlit.  The lower
    // filter's counts and its words are scoped by the selected upper filter.
    std::uint32_t lockCounts[6][2]{};
    std::string lockFilterLabels[6][3];
    // idle, scanning, ready, sending, locking or failed.
    std::string stage{"idle"};
    std::string status{};
};

// What the window tells the game domain.
//
// The window does not touch the things of the game, for they belong to the
// game thread.  It says what it wants and the game thread does it.
struct WindowAsk final {
    // The rules of the release assistant as the player left them.
    ::cabbird::plugins::kibo_release::Config rules;
    // Grows every time the rules change.
    std::uint64_t rulesVersion{};
    // The settings of the export.
    bool autoRefresh{false};
    std::uint32_t refreshSeconds{300};
    // The pause between two lock requests, in milliseconds.
    std::uint32_t lockDelayMs{1500};
    // The language of the names: an index of kNameLanguages.
    int nameLanguage{0};
    ListFilters filters;
};

// The pets that are to be given away.
//
// The window asks twice, for the giving away of a pet cannot be undone.
//
// The window says which pets they are and what is to be written down about
// them.  The window does not write the log itself, for the log of the host
// takes a lock and the window must not take one.
struct ReleaseRequest final {
    std::size_t kept{};
    std::uint64_t viewGeneration{};
    std::uint64_t rulesVersion{};
    std::vector<std::uint64_t> guids;
    // The names of the pets, in the same order.
    std::vector<std::string> names;
    // A dry run only shows what would be given away; nothing is sent.
    bool dryRun{false};
};

// The pets that are to be locked or unlocked.  An unlock asks twice in the
// window, for it takes a protection away; a lock asks once.
struct LockRequest final {
    std::uint64_t viewGeneration{};
    std::uint64_t rulesVersion{};
    std::vector<std::uint64_t> guids;
    bool lock{true};
};

enum class LocatePhase : std::uint8_t {
    none,
    opening,
    waitingOpen,
    waitingFilter,
    waitingCell,
    waitingSelection,
};

// One file of the export, held until the worker of the host writes it.
struct ExportFile final {
    nlohmann::json document;
    Warehouse warehouse;
    std::wstring directory;
    std::wstring path;
    std::string data;
    // The name of the file, for the log says which one it is about.
    std::string name;
    bool completed{};
    bool succeeded{};
};

enum class HelpSlot : std::size_t {
    autoRefresh,
    minGrade,
    laborTop,
    laborScore,
    goldGenes,
    mountSpeed,
    starters,
    eggExclusive,
    keepOne,
    keepFastest,
    sOrAbove,
    matchedTalent,
    ssDim,
    doubleS,
    talentRank,
    mountCoefficient,
    strictHome,
    safetyOnly,
    customRules,
    filterAll,
    filterHardProtect,
    filterValueProtect,
    filterFodderOptional,
    filterSafeRelease,
    filterStarlit,
    count,
};

struct HelpEntry final {
    std::string text;
};

// One rule of the player, as the window edits it.  The text fields are kept
// here for the input boxes, for the window must not allocate every frame.
struct CustomRuleDraft final {
    char label[64]{};
    std::vector<int> speciesIds;
    std::vector<int> talentIds;
    std::vector<int> geneIds;
    std::uint32_t minAptitude{};
    std::uint32_t minLabor{};
    int genesAll{1};
    int enabled{1};
};

// What a release would do, made when the player asks for the preview.
struct ReleasePreview final {
    bool open{false};
    std::uint64_t viewGeneration{};
    std::uint64_t rulesVersion{};
    // How many pets would actually be given away, how many were chosen and
    // how many of those that would be given away are recommended to keep.
    int count{};
    int chosen{};
    int valuable{};
    std::vector<std::uint64_t> guids;
    std::vector<std::string> names;
    std::string summary;
    std::string valuableText;
    std::string valuableNames;
    std::string keptText;
    std::string speciesText;
    std::string petsText;
    std::string staleText;
};

struct Context final {
    ::homeinventory::owned::Names factorNames;
    bool viewing{};
    std::size_t inspected{};
    std::uint32_t viewedExport{};
    bool homeExpanded{};
    char houseKeyword[256]{};
    explicit Context(const CabbirdHostApiV1* host) : text(host) {}
    cabbird::sdk::Localizer text;
    const CabbirdCoreServiceV1* core{};
    const CabbirdIl2CppServiceV2* il2cpp{};
    const CabbirdWindowServiceV1* windows{};
    const CabbirdConfigServiceV1* config{};
    const CabbirdPluginStateServiceV1* state{};
    // The worker of the host, for the files of the export are written there
    // and not in the game callback.
    const CabbirdSchedulerServiceV1* scheduler{};
    const CabbirdGameLifecycleServiceV1* lifecycle{};
    // The pictures of the colours of the starlit pets, when the host draws
    // pictures.
    const CabbirdTextureServiceV1* textures{};
    std::array<CabbirdGenerationHandleV1, kStarColors.size()> starSwatches{};
    CabbirdGenerationHandleV1 cleanup{};
    CabbirdGenerationHandleV1 window{};
    cabbird::plugins::native::Cache runtimeMetadata;
    inventory::Export exportData, scanData;
    inventory::Release nativeRelease;
    std::uint32_t releaseOwner{};
    bool scanActive{};
    cabbird::sdk::ConfigSaveQueue saves;
    std::wstring stateDirectory{};
    // The step of the export that runs now.
    int step{4};
    bool timedExport{};
    // The time the last export ended, for the timer of the refresh.
    // When the last attempt at the export was made, and not when it
    // succeeded, for the game is not ready at the beginning and the write
    // fails then.
    ULONGLONG lastAttempt{};
    // The last data that was written down, for it is not written twice.
    std::string lastGoods;
    std::string lastPets;
    Settings settings;
    // What the export has to say.  It is made in the game domain and the
    // window reads it.
    Report report;
    // The report that was published last.  The report is published when it
    // changes and not on every frame, for the window reads it and the making
    // of a report every frame is an allocation for nothing.
    Report publishedReport;
    std::atomic<std::shared_ptr<const Report>> exportReport;
    std::atomic_bool running{false};
    std::atomic_bool requested{false};

    // The window owns the things below, for the game domain never reads
    // them and it is the only one that writes them.
    //
    // The values of the settings that the window shows and the player
    // changes.  They are told to the game domain in the ask, and the game
    // domain is the one that writes them down.
    bool uiAutoRefresh{false};
    std::uint32_t uiRefreshSeconds{10};
    // The words of the window that do not change.  They are made once, for
    // the making of a word is an allocation and the window must not
    // allocate.
    std::string labelScanPets;
    std::array<std::string, 3> pageLabels;
    std::string labelExport;
    std::string labelSearch;
    std::string labelCancel;
    std::string labelWarning;
    std::string labelAutoRefresh;
    std::string labelRefreshSeconds;
    // The words of the rules that the player may change.
    std::string labelMinGrade;
    std::string labelProtectMinGrade;
    std::string labelLaborTop;
    std::string labelProtectLaborScore;
    std::string labelProtectGoldGenes;
    std::string labelMountSpeed;
    std::string labelProtectStarters;
    std::string labelProtectEggExclusive;
    std::string labelKeepOne;
    std::string labelKeepFastest;
    std::string labelProtectSOrAbove;
    std::string labelProtectMatchedTalent;
    std::string labelProtectSSDim;
    std::string labelProtectDoubleS;
    std::string labelTalentRank;
    std::string labelMountCoefficient;
    bool mountPercentInvalid{};
    std::array<HelpEntry, static_cast<std::size_t>(HelpSlot::count)> helps;
    // The word of the export, and the report it was made from.  The report
    // is kept, for a report that is let go may be made again at the same
    // place and the word would be the old one.
    std::shared_ptr<const Report> summaryReport;
    std::string summaryText;

    // The release assistant.
    //
    // The pets of the warehouse are read in the game domain, and the rules
    // are worked out there too, for the list is shown in the window and the
    // window is another thread.  The two do not touch the same things: the
    // game domain publishes a picture of the warehouse and the window tells
    // it what it wants.
    ::cabbird::plugins::kibo_release::Config releaseConfig;
    // The tables of the last scan, for the rules may be told again without
    // reading the warehouse once more.
    ::cabbird::plugins::kibo_release::Tables releaseTables;
    // The names of the works and the talents as the game wrote them.  The
    // tables have them in the language that is chosen.
    std::vector<std::pair<int, std::string>> gameLaborNames;
    std::vector<std::pair<int, std::string>> gameTalentNames;
    // The names of the tables of the game in Chinese.
    ::cabbird::plugins::kibo_release::PetNames names;
    // How many pets keep the name the game wrote, for it is not a name of
    // the table: a name the player gave, or a pet the table does not know.
    std::size_t releaseNamesKept{};
    // The language the names of the rows are in.  A change of the language
    // in the window puts the rows into the new one.
    int releaseNameLanguage{-1};
    std::vector<::cabbird::plugins::kibo_release::Pet> releasePets;
    std::vector<::cabbird::plugins::kibo_release::Verdict> releaseVerdicts;
    // The rows of the list, as the game domain has them.  They are built
    // when the scan is done and when the rules change, and not on every
    // frame.
    std::vector<ReleaseRow> releaseRows;
    // How many pets of the warehouse there are in every tier.
    std::uint32_t releaseTierCounts[4]{};
    // The version of the rules the rows were made with.  It is the version
    // the game domain has worked out, and it is not the version of the
    // window.
    std::uint64_t releaseRulesVersion{};
    // How many times the picture of the warehouse was made.
    std::uint64_t releaseGeneration{};
    // The picture of the warehouse, for the window to read.
    std::atomic<std::shared_ptr<const ReleaseView>> releaseView;
    // What the window wants, for the game domain to do.
    std::atomic<std::shared_ptr<const WindowAsk>> windowAsk;
    // The file that is to be written by the worker of the host, and the
    // lock that guards it.  The game domain puts the file there and the
    // worker takes it away.
    std::mutex exportLock_;
    std::deque<std::shared_ptr<ExportFile>> exportPending_;
    std::shared_ptr<ExportFile> exportActive_;
    // The local record of the pets the server confirmed as given away.
    // Every record that is queued and not yet written is counted, for the
    // stop warning must not miss one of them.  The serial keeps the names
    // apart when two records are queued in the same millisecond.
    std::mutex releaseRecordLock_;
    std::deque<std::shared_ptr<ExportFile>> releaseRecordPending_;
    std::size_t releaseRecordUnfinished_{};
    std::uint64_t releaseRecordSerial_{};
    // The rules that were in force when the release was asked for.  The
    // guard of every batch and the record of what was released use them, so
    // a change of the rules in the window while the pets are on their way
    // only counts for the next release.
    ::cabbird::plugins::kibo_release::Config releaseSentConfig;
    std::uint64_t releaseSentRulesVersion{};
    // The pets that are to be given away.
    std::atomic<std::shared_ptr<const ReleaseRequest>> releaseRequest;
    // The pet whose box the player wants to see.  Zero when there is none.
    std::atomic<std::uint64_t> releaseLocateRequest{0};
    // idle, scanning, ready, sending, locking or failed.
    std::string releaseStage{"idle"};
    std::string releaseStatus{};
    // The pets that are given away now, and the answer of the server.
    std::vector<std::uint64_t> releasePending;
    bool releaseKeepOne{};
    std::size_t releaseKept{};
    bool releaseDryRun{};
    ULONGLONG releaseDeadline{};
    // Poll the managed reply inbox at a bounded rate.
    ULONGLONG releaseCheckAt{};
    std::atomic_bool releaseScanRequested{false};
    // When the scan of the warehouse is to be tried again, and until when
    // it is to be tried, for the metadata of the game is not all there
    // while the game is loading.
    ULONGLONG releaseScanRetry{};
    ULONGLONG releaseScanDeadline{};
    // The pets that are locked or unlocked now, one request at a time.
    ::cabbird::plugins::kibo_release::LockBatch lockBatch;
    std::vector<std::uint64_t> lockPending;
    bool lockTarget{true};
    std::atomic<std::shared_ptr<const LockRequest>> lockRequest;
    ULONGLONG lockCheckAt{};
    std::atomic_bool lockStopRequested{false};
    // The number of pets the progress was last told for.
    std::size_t lockReported{~0ull};
    // The pet the game domain is showing in its box, and how far that has
    // got.  Only the game domain reads or writes these.
    std::uint64_t locateGuid{};
    int locateBox{};
    LocatePhase locatePhase{LocatePhase::none};
    ULONGLONG locateDeadline{};
    std::string locateError;

    // The window owns the things below, for the game domain never reads
    // them and it is the only one that writes them.
    //
    // The rules as the player left them.
    ::cabbird::plugins::kibo_release::Config releaseRules;
    // The version of the rules of the window.  It grows every time the
    // player changes one, and the game domain works the rows out again when
    // it is not the version it has.
    std::uint64_t releaseRulesWindowVersion{};
    // The pets the player chose, by their identity.
    std::unordered_set<std::uint64_t> releaseChosen;
    // The tier the list is filtered by: -1 for all of them, 0..3 for the four
    // release tiers, or 4 for the starlit pets.
    int releaseTierFilter{-1};
    // The text the list is searched by.
    char releaseSearch[4 * kSearchLength + 1]{};
    // The rows that are shown, and the picture they were taken from.
    std::vector<std::size_t> releaseVisible;
    std::size_t releasePage{};
    std::string pageBack, pageNext, pageJump, noMatches;
    std::uint64_t releaseVisibleGeneration{};
    bool releaseVisibleDirty{true};
    // The word of the button of the release, and the number of pets it says.
    // They are made when the number changes and not every frame.
    std::string releaseLabel;
    std::size_t releaseLabelCount{~0ull};
    // The pets that are chosen and are of the hard tier, and the word that
    // says how many of them there are.  The word is made when the number
    // changes and not every frame.
    std::size_t releaseBlockedCount{~0ull};
    std::string releaseBlockedLabel;
    // The word of the button that chooses every pet of the list.
    std::string selectAllLabel;
    std::size_t selectAllCount{~0ull};
    bool selectAllEvery{false};
    // Which of the words the button had: safe pets, every one, or every one
    // of a list filtered by the lock.
    int selectAllKind{-1};
    // The lock the list is filtered by: 0 any, 1 locked, 2 not locked.
    int releaseLockFilter{0};
    // The pause between two lock requests as the window shows it, in
    // milliseconds.
    std::uint32_t uiLockDelayMs{1500};
    // The language of the names as the window shows it.
    int uiNameLanguage{0};
    std::string labelNameLanguage;
    std::array<std::string, 4> nameLanguageLabels;
    // The words of the buttons of the letters of the grade, and the heads of
    // the columns of the list.
    std::array<std::string, 9> gradeLabels;
    std::array<std::string, 7> columnLabels;
    std::string labelLockDelay;
    std::string labelUnlockWarning;
    std::string labelUnlockCancel;
    std::string labelLockStop;
    // The words of the buttons of the lock, made when the numbers change.
    std::string lockLabel;
    std::size_t lockLabelCount{~0ull};
    std::string unlockLabel;
    std::size_t unlockLabelCount{~0ull};
    bool unlockLabelArmed{false};
    // An unlock asks twice.  The pets it was armed for are kept, and the
    // window looks them up every frame to find out that the choice is not
    // the one that was armed.
    bool unlockArmed{false};
    std::unordered_set<std::uint64_t> unlockArmedGuids;
    std::string unlockNamesText;
    std::size_t unlockKeepCount{~0ull};
    std::string unlockKeepLabel;
    // The pure safety switch and the custom rules of the player.
    std::string labelSafetyOnly;
    std::string labelSafetyOnlyActive;
    std::string labelCustomRules;
    std::string labelCustomRulesTitle;
    std::string labelAddRule;
    std::string labelCopyRule;
    std::string labelMoveUpRule;
    std::string labelMoveDownRule;
    std::string labelRuleEmptyHint;
    std::string labelDeleteRule;
    std::string labelRuleEnabled;
    std::string labelRuleLabel;
    std::string labelRuleSpecies;
    std::string labelRuleAptitude;
    std::string labelRuleTalents;
    std::string labelRuleGenes;
    std::string labelRuleGenesAll;
    std::string labelRuleGenesAny;
    std::string labelRuleMinLabor;
    std::string labelRuleEmpty;
    std::string labelRuleClose;
    std::string labelRuleLimit;
    std::string labelRuleApply;
    std::string labelRuleAny;
    std::string labelRuleSelected;
    std::string labelRuleClear;
    std::string labelRuleDone;
    std::string labelRuleNoOptions;
    std::string labelRulePickerSpecies;
    std::string labelRulePickerTalents;
    std::string labelRulePickerGenes;
    // The list the player is choosing a condition from: 0 none, 1 species,
    // 2 talents, 3 genes.  It belongs to the rule at rulePickerRule.
    int rulePickerKind{0};
    int rulePickerRule{-1};
    std::vector<std::pair<int, std::string>> rulePickerItems;
    std::array<std::string, 10> ruleAptitudeLabels;
    bool customRulesOpen{false};
    std::vector<CustomRuleDraft> customRuleDrafts;
    // A notice kept after applying rules that had no condition set.
    std::string customRuleNotice;
    // The preview of a release.
    std::string labelPreviewOpen;
    std::string labelPreviewTitle;
    std::string labelPreviewClose;
    std::string labelPreviewDryRun;
    std::string labelPreviewConfirm;
    std::string labelPreviewStale;
    std::string labelPreviewSpeciesHeader;
    std::string labelPreviewPetsHeader;
    std::string labelPreviewEmpty;
    std::string labelPreviewDryResult;
    ReleasePreview releasePreview;
};

// The language the names are shown in now.
::cabbird::plugins::kibo_release::NameLanguage CurrentNameLanguage(const Context& c) {
    return ::cabbird::plugins::kibo_release::ResolveNameLanguage(
        kNameLanguages[static_cast<std::size_t>(c.settings.nameLanguage)], c.text.Locale());
}

// Puts the names of the works and the talents of the tables into the
// language that is chosen.  A name is put into it when the game wrote the
// Japanese name of the table, and any other stays the one of the game.
void ApplyNames(Context& c) {
    using ::cabbird::plugins::kibo_release::PetNames;
    const auto language = CurrentNameLanguage(c);
    const auto apply = [&](const std::vector<std::pair<int, std::string>>& game, PetNames::Kind kind) {
        auto names = game;
        for (auto& [id, name] : names)
            if (const auto* translated = c.names.Translate(language, kind, id, name)) name = *translated;
        return names;
    };
    c.releaseTables.laborNames = apply(c.gameLaborNames, PetNames::Labor);
    c.releaseTables.talentNames = apply(c.gameTalentNames, PetNames::Talent);
    c.releaseNameLanguage = c.settings.nameLanguage;
}

// Tells the log how many names stay the ones the game wrote, for a name the
// table does not know is shown as it is.
void LogNamesKept(Context& c) {
    if (CurrentNameLanguage(c) == ::cabbird::plugins::kibo_release::NameLanguage::Game) return;
    c.core->log(c.core->user, CABBIRD_CORE_LOG_LEVEL_V1_INFO, StringView("KiboReleaseSuite: " +
        std::to_string(c.releaseNamesKept) + " of " + std::to_string(c.releasePets.size()) +
        " pet names are shown as the game wrote them"));
}

// The rows of the list of the pets are built from the pets of the scan.
void BuildReleaseRows(Context& c);
void PublishReleaseView(Context& c);
void SayRelease(Context& c, const char* stage, std::string status);

// Tells the game domain what the window wants.
//
// The window and the game domain are threads of their own, and the window
// says what it wants instead of touching the things of the game.
void PublishAsk(Context& c) {
    auto ask = std::make_shared<WindowAsk>();
    ask->rules = c.releaseRules;
    ask->rulesVersion = c.releaseRulesWindowVersion;
    ask->autoRefresh = c.uiAutoRefresh;
    ask->refreshSeconds = c.uiRefreshSeconds;
    ask->lockDelayMs = c.uiLockDelayMs;
    ask->nameLanguage = c.uiNameLanguage;
    ask->filters = {c.releaseTierFilter, c.releaseLockFilter, c.releaseSearch};
    c.windowAsk.store(std::move(ask), std::memory_order_release);
}

inline CabbirdStatusV1 Success() { return {CABBIRD_STATUS_V1_OK, 0, {nullptr, 0}}; }

// The reason the server gives for a refusal, in the words of the player.
std::string ReleaseErrorText(const sdk::Localizer& text, int code) {
    switch (code) {
        case -1:
            // The server did not answer at all, for the answer of the
            // server that says nothing is not a refusal.
            return text.Text("release.status.no_answer", "the server did not answer");
        case -3:
            return text.Text("release.error.account_changed", "Account changed; read the warehouse again");
        case 10811:
            return text.Text("release.error.not_exist", "the pet is not there");
        case 10846:
            return text.Text("release.error.not_sent", "the request did not go out");
        case 10979:
            return text.Text("release.error.cannot_release", "the pet cannot be given away");
        case 10557:
            return text.Text("release.error.too_many", "too many pets at once");
        case 10830:
            return text.Text("release.error.locked", "the pet is locked");
        case 10879:
            return text.Text("release.error.at_work", "the pet is at work");
        case 10560:
            return text.Text("release.error.on_hero", "the pet is bound to a hero");
        case 10820:
            return text.Text("release.error.in_battle", "the pet is in a battle");
        case 10561:
            return text.Text("release.error.on_the_wheel", "the pet is on the wheel of a mount");
        case 10559:
            return text.Text("release.error.of_another_kind", "the pet is of another kind");
        default: {
            // The code of the server is not known, and it is told as it is.
            const std::string number = std::to_string(code);
            const std::array<std::string_view, 1> values{number};
            return text.Format("release.error.other", "the server refused: the code is {0}", values);
        }
    }
}

// Makes the directory of a path, and the directories above it.
bool MakeDirectory(const std::wstring& path) {
    auto index = path.find_first_of(L"\\/");
    while (index != std::wstring::npos) {
        const auto part = path.substr(0, index);
        if (!part.empty()) ::CreateDirectoryW(part.c_str(), nullptr);
        index = path.find_first_of(L"\\/", index + 1);
    }
    return ::CreateDirectoryW(path.c_str(), nullptr) != 0 ||
           ::GetLastError() == ERROR_ALREADY_EXISTS;
}

// Used by Worker tasks and by Lifecycle Stop after the host drains callbacks.
bool WriteExportFile(Context& c, ExportFile& job) {
    const auto write = [&]() {
        if (!job.document.is_null()) {
            // The one outstanding job owns the game snapshot until publication.
            // Format it here, without dumping and reparsing large files on Game.
            auto document = std::move(job.document);
            if (job.name == "pets.json") {
                try {
                    const auto prior = c.exportReport.load(std::memory_order_acquire);
                    job.warehouse = std::make_shared<::homeinventory::owned::Summary>(
                        ::homeinventory::owned::Summarize(document, c.factorNames,
                            prior ? prior->warehouse.get() : nullptr));
                } catch (...) {
                    if (c.core && c.core->log)
                        c.core->log(c.core->user, CABBIRD_CORE_LOG_LEVEL_V1_WARNING,
                            StringView("KiboReleaseSuite: owned pet preview unavailable, preserving export"));
                }
            }
            auto output = document.dump(2) + "\n";
            if (output == job.data && std::filesystem::is_regular_file(job.path)) return true;
            job.data = std::move(output);
        }
        const auto& data = job.data;
        if (!MakeDirectory(job.directory)) return false;
        const std::wstring temporary = job.path + L".tmp";
        {
            std::ofstream stream(temporary, std::ios::binary | std::ios::trunc);
            if (!stream) return false;
            stream.write(data.data(), static_cast<std::streamsize>(data.size()));
            stream.flush();
            if (!stream) return false;
            stream.close();
            if (!stream) return false;
        }
        if (MoveFileExW(temporary.c_str(), job.path.c_str(), MOVEFILE_REPLACE_EXISTING))
            return true;
        DeleteFileW(temporary.c_str());
        return false;
    };
    try { if (write()) return true; } catch (...) {}
    if (c.core && c.core->log) {
        const std::string detail = "KiboReleaseSuite: the file could not be written: " + job.name;
        c.core->log(c.core->user, CABBIRD_CORE_LOG_LEVEL_V1_WARNING, StringView(detail));
    }
    return false;
}

void CABBIRD_CALL ExportWriteTask(void* raw, CabbirdGenerationHandleV1) noexcept {
    auto& c = *static_cast<Context*>(raw);
    try {
        std::shared_ptr<ExportFile> job;
        {
            std::scoped_lock lock(c.exportLock_);
            if (c.exportPending_.empty()) return;
            job = std::move(c.exportPending_.front());
            c.exportPending_.pop_front();
        }
        const bool succeeded = WriteExportFile(c, *job);
        std::scoped_lock lock(c.exportLock_);
        job->succeeded = succeeded;
        job->completed = true;
    } catch (...) {}
}

// Game alone owns the report and deduplication state. Worker returns the completed export and its immutable warehouse view.
void CollectExportResult(Context& c) {
    std::shared_ptr<ExportFile> job;
    {
        std::scoped_lock lock(c.exportLock_);
        if (!c.exportActive_ || !c.exportActive_->completed) return;
        job = std::move(c.exportActive_);
    }
    if (!job->succeeded) {
        c.report.stage = "failed";
        c.report.error = job->name == "inventory.json"
            ? c.text.Text("export.write_goods", "Could not save inventory.json. Check write access and free space")
            : c.text.Text("export.write_pets", "Could not save pets.json. Check write access and free space");
        c.step = 4;
        return;
    }
    if (job->name == "inventory.json") {
        c.lastGoods = std::move(job->data);
        c.step = 1;
    } else {
        c.lastPets = std::move(job->data);
        c.report.warehouse = std::move(job->warehouse);
        ++c.report.exports;
        cabbird::plugins::usage::Used(c.timedExport ? 3 : 1);
        c.report.stage = "done";
        c.report.error.clear();
        c.step = 4;
    }
}

// Only the numeric player identity returned by the game may own these files.
bool WriteExport(Context& c, const std::string& uid, const char* name, nlohmann::json document) {
    if (c.stateDirectory.empty() || !c.scheduler || !c.scheduler->schedule ||
        uid.empty() || uid == "0" || uid.find_first_not_of("0123456789") != std::string::npos) return false;
    auto job = std::make_shared<ExportFile>();
    job->directory = c.stateDirectory + std::wstring(uid.begin(), uid.end()) + L'\\';
    job->path = job->directory + std::wstring(name, name + std::strlen(name));
    job->name = name;
    job->document = std::move(document);
    job->data = std::move(job->name == "pets.json" ? c.lastPets : c.lastGoods);
    {
        // The file is handed to the worker of the host and not taken away
        // from here, for the worker may never come to it and the file must
        // not be lost.
        std::scoped_lock lock(c.exportLock_);
        c.exportPending_.push_back(job);
        c.exportActive_ = job;
    }
    CabbirdGenerationHandleV1 task{};
    const auto status = c.scheduler->schedule(c.scheduler->user, 0, ExportWriteTask, &c, &task);
    if (!Succeeded(status)) {
        // The worker was not given the task, so the file is taken
        // back out of the queue.  A file that is left there may be
        // written later, and then it is an old file that is written
        // over a new one.
        std::scoped_lock lock(c.exportLock_);
        const auto found = std::find(c.exportPending_.begin(), c.exportPending_.end(), job);
        if (found != c.exportPending_.end()) c.exportPending_.erase(found);
        c.exportActive_.reset();
        return false;
    }
    return true;
}

void CABBIRD_CALL ReleaseRecordWriteTask(void* raw, CabbirdGenerationHandleV1) noexcept {
    auto& c = *static_cast<Context*>(raw);
    try {
        std::shared_ptr<ExportFile> job;
        {
            std::scoped_lock lock(c.releaseRecordLock_);
            if (c.releaseRecordPending_.empty()) return;
            job = std::move(c.releaseRecordPending_.front());
            c.releaseRecordPending_.pop_front();
        }
        const bool succeeded = WriteExportFile(c, *job);
        {
            std::scoped_lock lock(c.releaseRecordLock_);
            job->succeeded = succeeded;
            job->completed = true;
            if (c.releaseRecordUnfinished_ > 0) --c.releaseRecordUnfinished_;
        }
    } catch (...) {}
}

// Hands one local record of a release to the worker.  The record is never
// changed again and every record has a name of its own.
bool QueueReleaseRecord(Context& c, const std::string& data) {
    if (c.stateDirectory.empty() || !c.scheduler || !c.scheduler->schedule) return false;
    SYSTEMTIME now{};
    ::GetLocalTime(&now);
    char stamp[64]{};
    std::snprintf(stamp, sizeof(stamp), "release-%04u%02u%02u-%02u%02u%02u-%03u.json",
        now.wYear, now.wMonth, now.wDay, now.wHour, now.wMinute, now.wSecond, now.wMilliseconds);
    auto job = std::make_shared<ExportFile>();
    job->directory = c.stateDirectory + L"release-history";
    job->name = stamp;
    job->data = data;
    {
        std::scoped_lock lock(c.releaseRecordLock_);
        const auto serial = ++c.releaseRecordSerial_;
        if (serial > 1) {
            const std::string base(stamp, std::strlen(stamp) - 5);
            job->name = base + "-" + std::to_string(serial) + ".json";
        }
        job->path = job->directory + L'\\' + std::wstring(job->name.begin(), job->name.end());
        c.releaseRecordPending_.push_back(job);
        ++c.releaseRecordUnfinished_;
    }
    CabbirdGenerationHandleV1 task{};
    const auto status = c.scheduler->schedule(c.scheduler->user, 0, ReleaseRecordWriteTask, &c, &task);
    if (!Succeeded(status)) {
        std::scoped_lock lock(c.releaseRecordLock_);
        const auto found = std::find(c.releaseRecordPending_.begin(), c.releaseRecordPending_.end(), job);
        if (found != c.releaseRecordPending_.end()) c.releaseRecordPending_.erase(found);
        if (c.releaseRecordUnfinished_ > 0) --c.releaseRecordUnfinished_;
        return false;
    }
    return true;
}

// Resolve each distinct ID once per warehouse scan. A default/mismatched
// row must never classify a new talent using another talent's job.
void ReadTalentTypes(NativeRuntime& runtime, kibo_release::Tables& tables, const std::vector<int>& selected) {
    std::map<int, int> wanted(tables.talentLevel.begin(), tables.talentLevel.end());
    // Previously selected ranks may be absent from today's inventory.
    for (int id : selected) if (id > 0) wanted.try_emplace(id, 0);
    if (wanted.empty()) return;
    constexpr auto type = "Azur.Gameplay.Table.TDHomeTalent";
    const auto* get = runtime.TryMethod("Azur.Gameplay.Table.TDHomeTalentTable", "GetData", type,
                                        {"System.Int32", "System.Boolean"}, true);
    const auto* identity = runtime.TryMethod(type, "get_talentId", "System.Int32");
    const auto* rank = runtime.TryMethod(type, "get_talentLevel", "System.Int32");
    const auto* group = runtime.TryMethod(type, "get_talentGroupId", "System.Int32");
    const auto* capacity = runtime.TryMethod(type, "get_laborCapacityId", "System.Int32");
    const auto* job = runtime.TryMethod(type, "get_laborTypeId", "System.Int32");
    if (!get || !identity || !rank) return;
    for (const auto& [key, level] : wanted) {
        int id = key;
        bool reportMissing{};
        auto* row = runtime.Invoke(get, nullptr, {&id, &reportMissing});
        if (!row || runtime.Read<int>(row, "rowOffset", "System.Int32") <= 0 ||
            runtime.Value<int>(runtime.Invoke(identity, row)) != id) continue;
        const int actual = runtime.Value<int>(runtime.Invoke(rank, row));
        if (actual <= 0 || (level && actual != level)) continue;
        if (group) {
            const int groupId = runtime.Value<int>(runtime.Invoke(group, row));
            if (groupId > 0) tables.talentGroups.emplace(id, groupId);
        }
        if (!level || !capacity || !job) continue;
        const int labor = runtime.Value<int>(runtime.Invoke(job, row));
        // Incubation is an independent ability even though the table also
        // places it under feeding. Smithing has capacity 0 and a real job.
        if (runtime.Value<int>(runtime.Invoke(capacity, row)) == 5001) tables.talentLabor.emplace(id, 0);
        else if (labor > 0) tables.talentLabor.emplace(id, labor);
    }
}

// Each Game callback copies at most sixty pets. Only native snapshots and
// runtime-owned metadata survive between callbacks.
CabbirdStatusV1 ReleaseScanStep(void* user, const CabbirdIl2CppApiV2* api) noexcept {
    auto& c = *static_cast<Context*>(user);
    try {
        NativeRuntime runtime(*api, &c.runtimeMetadata);
        inventory::Data data(runtime);
        if (!c.scanActive) {
            c.scanData.Begin(runtime, data, true);
            c.scanActive = true;
        }
        if (!c.scanData.Batch(runtime, data)) return Success();
        const auto document = c.scanData.Finish(runtime, data, true);
        std::vector<::cabbird::plugins::kibo_release::Pet> pets;
        ::cabbird::plugins::kibo_release::Tables tables;
        std::string uid, error;
        if (!::cabbird::plugins::kibo_release::ParseScan(document.dump(), pets, tables, uid, error))
            throw std::runtime_error(error);
        ReadTalentTypes(runtime, tables, c.releaseConfig.protectedTalentIds);
        c.releaseOwner = c.scanData.owner;
        c.scanData.Clear(); c.scanActive = false;
        c.releaseScanRetry = c.releaseScanDeadline = 0;
        c.releaseTables = std::move(tables);
        c.gameLaborNames = c.releaseTables.laborNames;
        c.gameTalentNames = c.releaseTables.talentNames;
        ApplyNames(c);
        c.releasePets = std::move(pets);
        c.releaseVerdicts = ::cabbird::plugins::kibo_release::JudgeAll(c.releaseConfig, c.releaseTables, c.releasePets);
        std::map<std::string, std::size_t> unknown;
        for (const auto& pet : c.releasePets) for (const auto& field : pet.uncertainReasons) ++unknown[field];
        for (const auto& [field, count] : unknown) c.core->log(c.core->user, CABBIRD_CORE_LOG_LEVEL_V1_WARNING,
            StringView("KiboReleaseSuite: cannot confirm " + field + " for " + std::to_string(count) + " pets"));
        BuildReleaseRows(c);
        LogNamesKept(c);
        const auto count = std::to_string(c.releasePets.size());
        const std::array<std::string_view, 1> values{count};
        SayRelease(c, "ready", c.text.Format("release.status.warehouse", "the warehouse holds {0} pets", values));
        if (!c.releasePets.empty()) cabbird::plugins::usage::Used(4);
        return Success();
    } catch (const std::exception& e) {
        c.scanData.Clear(); c.scanActive = false;
        const std::string why = e.what();
        if (why.find("unavailable") != std::string::npos) {
            if (!c.releaseScanDeadline) c.releaseScanDeadline = GetTickCount64() + 30000;
            c.releaseScanRetry = GetTickCount64() + 1000;
            SayRelease(c, "scanning", c.text.Text("release.status.waiting_game",
                "The game data is unavailable; retrying shortly"));
        } else SayRelease(c, "failed", c.text.Text("release.status.scan_failed", "the warehouse could not be read"));
        c.core->log(c.core->user, CABBIRD_CORE_LOG_LEVEL_V1_WARNING,
            StringView("KiboReleaseSuite: native scan failed: " + why));
    } catch (...) {
        c.scanData.Clear(); c.scanActive = false;
        SayRelease(c, "failed", c.text.Text("release.status.unexpected", "unexpected failure"));
    }
    return Success();
}

std::vector<std::uint64_t> AllowedBySpecies(const Context& c, NativeRuntime& runtime) {
    std::vector<std::pair<std::uint64_t, int>> warehouse;
    for (auto* pet : runtime.Items(inventory::OwnPets(runtime, inventory::Store(runtime)))) {
        if (pet) warehouse.emplace_back(runtime.Read<std::uint64_t>(pet, "guid", "System.UInt64"),
                                        runtime.Read<std::int32_t>(pet, "configId", "System.Int32"));
    }
    return kibo_release::LeaveOnePerSpecies(c.releasePets, warehouse, c.releasePending);
}

// This guard lasts exactly one Begin or Tick call. A later batch can be
// sent seconds after confirmation, so read names and the species quota once
// per actual send, never on a reply-only poll.
inventory::Release::Guard LiveRules(const Context& c, bool checkSpecies) {
    return [&c, checkSpecies, store = static_cast<native::Object*>(nullptr),
            names = std::map<std::uint32_t, std::string>{}, data = std::optional<inventory::Data>{},
            assigned = std::optional<inventory::Export>{},
            raw = std::unordered_map<std::uint64_t, native::Object*>{}]
            (NativeRuntime& runtime, native::Object* pet) mutable {
        if (!store) {
            const auto ask = c.windowAsk.load(std::memory_order_acquire);
            if (!ask || ask->rulesVersion != c.releaseSentRulesVersion ||
                c.releaseRulesVersion != c.releaseSentRulesVersion || c.releaseSentConfig.safetyOnly) return false;
            if (checkSpecies && AllowedBySpecies(c, runtime).size() != c.releasePending.size()) return false;
            store = inventory::Store(runtime);
            names = inventory::ReadBoxNames(runtime, store);
            data.emplace(runtime);
            auto* list = data->Optional(data->petStore, "getPetList");
            if (list) for (auto* key : data->x.Keys(list)) {
                auto* item = data->x.Get(list, key);
                if (auto* field = data->x.Get(item, "guid")) raw.emplace(data->Identity(field), item);
            }
        }
        // inventory::Release already checked live locks and assignments.
        // Reject evolution after confirmation and changes to exempt houses.
        const auto guid = runtime.Read<std::uint64_t>(pet, "guid", "System.UInt64");
        const auto form = runtime.Read<std::int32_t>(pet, "configId", "System.Int32");
        const auto known = std::find_if(c.releasePets.begin(), c.releasePets.end(),
            [guid](const auto& scanned) { return scanned.guid == guid; });
        if (known == c.releasePets.end() || known->petId != form) return false;
        if (const auto building = runtime.Read<std::uint32_t>(pet, "workBuild", "System.UInt32")) {
            if (!assigned) assigned.emplace().ReadAssignments(runtime);
            if (assigned->builds.contains(building)) return false;
        }
        const auto box = inventory::PetBoxNumber(runtime, store, pet, guid);
        auto& name = names[box];
        if (name.empty()) inventory::BoxName(*data, box, name);
        if (name.empty()) return false;

        // A change of grade, aptitudes, talents, genes or work scores invalidates
        // the user's preview, even if the pet is still eligible for release.
        kibo_release::Pet current;
        current.petId = form;
        current.boxName = name;
        const auto item = raw.find(guid);
        for (const auto* method : {"getPetProperty", "getPetProperty_New",
                                   "getPetPropertyMap", "getPetOriginalProperty_New"}) {
            auto* property = item == raw.end() ? nullptr : data->Optional(data->petStore, method, {item->second});
            if (!property) property = data->Optional(data->petStore, method, {data->x.Box(guid)});
            if (!data->x.IsTable(property)) continue;
            current.gradeRank = static_cast<int>(data->Number(data->Get(property, "gradeRank")));
            if (current.gradeRank > 0) break;
        }
        if (current.gradeRank <= 0 || current.gradeRank != known->gradeRank ||
            static_cast<int>(runtime.Read<std::uint32_t>(pet, "grade", "System.UInt32")) != known->grade ||
            static_cast<int>(runtime.Read<std::uint32_t>(pet, "speed", "System.UInt32")) != known->speed) return false;
        auto* attributes = runtime.Ref(pet, "comprehension",
            "System.Collections.Generic.List<Protocal.Cs.Comprehension>");
        if (!attributes) return false;
        for (auto* attribute : runtime.Items(attributes)) {
            if (!attribute) return false;
            current.comprehensionLevels.push_back(static_cast<int>(runtime.Value<std::uint32_t>(
                inventory::Call(runtime, attribute, "get_level", "System.UInt32"))));
        }
        auto* talents = runtime.Ref(pet, "talentIds", "System.Collections.Generic.List<System.UInt32>");
        if (!talents) return false;
        for (auto* talent : runtime.Items(talents)) {
            if (!talent) return false;
            current.talentIds.push_back(static_cast<int>(runtime.Value<std::uint32_t>(talent)));
        }
        auto* genes = runtime.Ref(pet, "geneInfos", "System.Collections.Generic.List<Lens.Gameplay.UI.CNewGeneInfo>");
        if (!genes) return false;
        for (auto* gene : runtime.Items(genes)) {
            if (!gene) return false;
            current.genes.emplace_back(runtime.Read<std::uint32_t>(gene, "geneId", "System.UInt32"),
                                       runtime.Read<std::uint32_t>(gene, "pos", "System.UInt32"));
        }
        auto* labor = inventory::Call(runtime, pet, "GetLaborInfoList",
            "System.Collections.Generic.List<Protocal.Cs.laborInfo>");
        if (!labor) return false;
        for (auto* job : runtime.Items(labor)) {
            if (!job) return false;
            current.laborInfo.emplace_back(
                runtime.Value<std::uint32_t>(inventory::Call(runtime, job, "get_laborId", "System.UInt32")),
                runtime.Value<std::uint32_t>(inventory::Call(runtime, job, "get_laborGrade", "System.UInt32")));
        }
        return current.comprehensionLevels == known->comprehensionLevels &&
            current.talentIds == known->talentIds && current.genes == known->genes &&
            current.laborInfo == known->laborInfo &&
            kibo_release::HomeProtection(c.releaseSentConfig, c.releaseTables, current).empty();
    };
}

CabbirdStatusV1 ReleaseDoStep(void* user, const CabbirdIl2CppApiV2* api) noexcept {
    auto& c = *static_cast<Context*>(user);
    try {
        if (c.releaseSentConfig.safetyOnly) {
            c.releasePending.clear();
            c.releaseDryRun = false;
            SayRelease(c, "ready", c.text.Text("release.status.safety_only",
                "Safety mode is on: no pet may be given away"));
            return Success();
        }
        NativeRuntime runtime(*api, &c.runtimeMetadata);
        // A locked pet never leaves, whether the one-per-species rule is on or
        // off.  Read the live warehouse so a lock set after the scan holds.
        std::unordered_set<std::uint64_t> lockedNow;
        std::unordered_map<std::uint64_t, native::Object*> preview;
        for (auto* pet : runtime.Items(inventory::OwnPets(runtime, inventory::Store(runtime)))) {
            if (!pet) continue;
            if (runtime.Read<bool>(pet, "isLock", "System.Boolean"))
                lockedNow.insert(runtime.Read<std::uint64_t>(pet, "guid", "System.UInt64"));
            else if (c.releaseDryRun) preview.emplace(runtime.Read<std::uint64_t>(pet, "guid", "System.UInt64"), pet);
        }
        if (!lockedNow.empty()) {
            const auto before = c.releasePending.size();
            c.releasePending.erase(std::remove_if(c.releasePending.begin(), c.releasePending.end(),
                [&lockedNow](std::uint64_t guid) { return lockedNow.count(guid) != 0; }),
                c.releasePending.end());
            const auto refused = before - c.releasePending.size();
            if (refused) c.core->log(c.core->user, CABBIRD_CORE_LOG_LEVEL_V1_INFO, StringView(
                "KiboReleaseSuite: " + std::to_string(refused) + " locked pets stay"));
        }
        if (c.releasePending.empty()) {
            c.releaseDryRun = false;
            SayRelease(c, "ready", c.text.Text("release.status.kept_locked",
                "Nothing was released: locked pets are never given away"));
            return Success();
        }
        c.releaseKeepOne = c.releaseSentConfig.keepOnePerSpecies;
        if (c.releaseKeepOne) {
            auto allowed = AllowedBySpecies(c, runtime);
            if (allowed.size() != c.releasePending.size()) {
                c.releaseKept += c.releasePending.size() - allowed.size();
                c.core->log(c.core->user, CABBIRD_CORE_LOG_LEVEL_V1_INFO, StringView("KiboReleaseSuite: " +
                    std::to_string(c.releasePending.size() - allowed.size()) +
                    " pets stay, for one of every species is kept"));
            }
            c.releasePending = std::move(allowed);
            if (c.releasePending.empty()) {
                c.releaseDryRun = false;
                SayRelease(c, "ready", c.text.Text("release.status.kept_one",
                    "nothing was given away: one pet of every species is kept"));
                return Success();
            }
        }
        if (c.releaseDryRun) {
            c.releaseDryRun = false;
            inventory::Export home;
            home.ReadAssignments(runtime);
            const auto guard = LiveRules(c, false);
            if (!c.releaseOwner || inventory::Owner(runtime) != c.releaseOwner ||
                !std::ranges::all_of(c.releasePending, [&](const auto id) {
                    const auto found = preview.find(id);
                    return found != preview.end() && !home.hub.contains(id) && !home.stationed.contains(id) &&
                        !home.ranched.contains(id) && !inventory::Protected(runtime, found->second) &&
                        guard(runtime, found->second);
                })) {
                c.releasePending.clear();
                SayRelease(c, "failed", c.text.Text("release.status.selection_changed",
                    "The warehouse or rules changed; select and confirm again"));
                return Success();
            }
            const auto count = std::to_string(c.releasePending.size());
            const std::array<std::string_view, 1> values{count};
            c.core->log(c.core->user, CABBIRD_CORE_LOG_LEVEL_V1_INFO, StringView(
                "KiboReleaseSuite: dry run, " + count + " pets would have been given away"));
            SayRelease(c, "ready", c.text.Format("release.status.dry_run",
                "Dry run: {0} pets would have been given away; nothing was released", values));
            c.releasePending.clear();
            return Success();
        }
        c.nativeRelease.Begin(runtime, c.releaseOwner, c.releasePending, GetTickCount64(), LiveRules(c, false));
        const auto count = std::to_string(c.releasePending.size());
        const std::array<std::string_view, 1> values{count};
        SayRelease(c, "sending", c.text.Format("release.status.sending", "the game is asked to give {0} pets away", values));
        c.releaseDeadline = GetTickCount64() + 22000 + c.releasePending.size() * 12000;
        c.releaseCheckAt = 0;
    } catch (const std::exception& e) {
        c.releaseDryRun = false;
        SayRelease(c, "failed", c.text.Text("release.status.not_taken", "the game did not take the request"));
        c.core->log(c.core->user, CABBIRD_CORE_LOG_LEVEL_V1_WARNING,
            StringView(std::string("KiboReleaseSuite: native release refused: ") + e.what()));
    } catch (...) {
        c.releaseDryRun = false;
        SayRelease(c, "failed", c.text.Text("release.status.unexpected", "unexpected failure"));
    }
    return Success();
}

nlohmann::json PetRecordJson(const ::cabbird::plugins::kibo_release::Pet& pet) {
    nlohmann::json row;
    row["guid"] = pet.guid;
    row["pet_id"] = pet.petId;
    row["name"] = pet.name;
    row["lv"] = pet.lv;
    row["grade"] = pet.grade;
    row["grade_rank"] = pet.gradeRank;
    row["locked"] = pet.isLock;
    row["box_name"] = pet.boxName;
    row["mount_speed"] = pet.mountSpeed;
    row["pet_talent_id"] = pet.petTalentId;
    row["comprehension_levels"] = pet.comprehensionLevels;
    row["comprehension_fed"] = pet.comprehensionFed;
    row["labor"] = nlohmann::json::array();
    for (const auto& [id, score] : pet.laborInfo)
        row["labor"].push_back({{"id", id}, {"score", score}});
    row["genes"] = nlohmann::json::array();
    for (const auto& [id, position] : pet.genes)
        row["genes"].push_back({{"id", id}, {"position", position}});
    row["talents"] = pet.talentIds;
    row["color_mat_id"] = pet.colorMatId;
    row["special"] = pet.special;
    row["favor_lv"] = pet.favorLv;
    row["catch_lv"] = pet.catchLv;
    row["hero_id"] = pet.heroId;
    row["can_not_release"] = pet.canNotRelease;
    row["uncertain"] = pet.uncertain;
    return row;
}

void RecordConfirmedRelease(Context& c, const std::vector<std::uint64_t>& gone) {
    if (gone.empty()) return;
    cabbird::plugins::usage::Used(8);
    try {
        SYSTEMTIME now{};
        ::GetLocalTime(&now);
        char time[48]{};
        std::snprintf(time, sizeof(time), "%04u-%02u-%02u %02u:%02u:%02u.%03u",
            now.wYear, now.wMonth, now.wDay, now.wHour, now.wMinute, now.wSecond, now.wMilliseconds);
        nlohmann::json document;
        document["time"] = time;
        document["rules_version"] = c.releaseSentRulesVersion;
        document["rules"] = ReadDocument(c.releaseSentConfig.to_json());
        document["pets"] = nlohmann::json::array();
        for (const auto guid : gone) {
            const auto found = std::find_if(c.releasePets.begin(), c.releasePets.end(),
                [guid](const auto& pet) { return pet.guid == guid; });
            if (found != c.releasePets.end()) document["pets"].push_back(PetRecordJson(*found));
        }
        if (!QueueReleaseRecord(c, document.dump())) {
            c.core->log(c.core->user, CABBIRD_CORE_LOG_LEVEL_V1_WARNING,
                StringView("KiboReleaseSuite: the release record could not be queued"));
        }
    } catch (...) {
        c.core->log(c.core->user, CABBIRD_CORE_LOG_LEVEL_V1_WARNING,
            StringView("KiboReleaseSuite: the release record could not be made"));
    }
}

CabbirdStatusV1 ReleaseCheckStep(void* user, const CabbirdIl2CppApiV2* api) noexcept {
    auto& c = *static_cast<Context*>(user);
    try {
        NativeRuntime runtime(*api, &c.runtimeMetadata);
        c.nativeRelease.Tick(runtime, GetTickCount64(),
            LiveRules(c, c.releaseKeepOne || c.releaseConfig.keepOnePerSpecies));
        if (!c.nativeRelease.Done()) return Success();
        const auto& gone = c.nativeRelease.Confirmed();
        RecordConfirmedRelease(c, gone);
        std::erase_if(c.releasePets, [&](const auto& pet) {
            return std::find(gone.begin(), gone.end(), pet.guid) != gone.end();
        });
        c.releaseVerdicts = ::cabbird::plugins::kibo_release::JudgeAll(c.releaseConfig, c.releaseTables, c.releasePets);
        BuildReleaseRows(c);
        const auto code = c.nativeRelease.Code();
        const auto count = std::to_string(gone.size());
        if (code) {
            const auto reason = ReleaseErrorText(c.text, code);
            const std::array<std::string_view, 2> values{count, reason};
            SayRelease(c, "failed", c.text.Format("release.status.gave_some",
                "the server gave {0} pets away and refused the rest: {1}", values));
        } else if (c.releaseKept) {
            SayRelease(c, "ready", c.text.Format("release.done_with_keepers",
                "Released {0} pets, kept {1} to preserve each species",
                std::array<std::string_view, 2>{count, std::to_string(c.releaseKept)}));
        } else {
            const std::array<std::string_view, 1> values{count};
            SayRelease(c, "ready", c.text.Format("release.status.gave_all", "the server gave {0} pets away", values));
        }
        c.releasePending.clear();
    } catch (const std::exception& e) {
        if (GetTickCount64() >= c.releaseDeadline)
            SayRelease(c, "failed", c.text.Text("release.status.no_answer", "the server did not answer"));
        c.core->log(c.core->user, CABBIRD_CORE_LOG_LEVEL_V1_WARNING,
            StringView(std::string("KiboReleaseSuite: native release check failed: ") + e.what()));
    } catch (...) {
        if (GetTickCount64() >= c.releaseDeadline)
            SayRelease(c, "failed", c.text.Text("release.status.no_answer", "the server did not answer"));
    }
    return Success();
}

// The reason a batch of locks stopped, in the words of the player.  The codes
// of the server are the ones of the release.
std::string LockErrorText(const sdk::Localizer& text, int code) {
    switch (code) {
        case -4:
            return text.Text("lock.error.interrupted", "the game data could not be read");
        case -5:
            return text.Text("lock.error.stopped", "stopped by the player");
        case 10846:
            return text.Text("lock.error.not_sent", "the lock request did not go out");
        default:
            return ReleaseErrorText(text, code);
    }
}

// Tells the window how far the batch of locks is, when that has changed.
void SayLockProgress(Context& c) {
    const auto handled = c.lockBatch.Handled();
    if (handled == c.lockReported) return;
    c.lockReported = handled;
    const auto done = std::to_string(handled);
    const auto total = std::to_string(c.lockBatch.Total());
    const std::array<std::string_view, 2> values{done, total};
    SayRelease(c, "locking", c.lockBatch.Lock()
        ? c.text.Format("lock.status.locking", "locking {0}/{1}", values)
        : c.text.Format("lock.status.unlocking", "unlocking {0}/{1}", values));
}

CabbirdStatusV1 LockBeginStep(void* user, const CabbirdIl2CppApiV2* api) noexcept {
    auto& c = *static_cast<Context*>(user);
    try {
        NativeRuntime runtime(*api, &c.runtimeMetadata);
        c.lockStopRequested.store(false, std::memory_order_release);
        c.lockBatch.Begin(runtime, c.releaseOwner, std::move(c.lockPending), c.lockTarget);
        c.lockPending.clear();
        c.lockReported = ~0ull;
        c.lockCheckAt = 0;
        SayLockProgress(c);
    } catch (const std::exception& e) {
        c.lockPending.clear();
        SayRelease(c, "failed", c.text.Text("lock.status.not_taken", "the game did not take the lock request"));
        c.core->log(c.core->user, CABBIRD_CORE_LOG_LEVEL_V1_WARNING,
            StringView(std::string("KiboReleaseSuite: lock batch refused: ") + e.what()));
    } catch (...) {
        c.lockPending.clear();
        SayRelease(c, "failed", c.text.Text("release.status.unexpected", "unexpected failure"));
    }
    return Success();
}

// The batch is over: the pets that changed are changed in the scan as well,
// for the server has said so, and the rows are made again.
void FinishLock(Context& c, NativeRuntime& runtime) {
    const auto lock = c.lockBatch.Lock();
    const auto code = c.lockBatch.Code();
    const std::unordered_set<std::uint64_t> settled(c.lockBatch.Settled().begin(), c.lockBatch.Settled().end());
    if (!settled.empty()) cabbird::plugins::usage::Used(lock ? 16 : 32);
    for (auto& pet : c.releasePets)
        if (settled.count(pet.guid) != 0) pet.isLock = lock;
    c.releaseVerdicts = ::cabbird::plugins::kibo_release::JudgeAll(c.releaseConfig, c.releaseTables, c.releasePets);
    BuildReleaseRows(c);
    const auto count = std::to_string(settled.size());
    const auto total = std::to_string(c.lockBatch.Total());
    c.core->log(c.core->user, CABBIRD_CORE_LOG_LEVEL_V1_INFO, StringView("KiboReleaseSuite: " +
        std::string(lock ? "lock" : "unlock") + " batch done: " + count + "/" + total +
        ", code " + std::to_string(code)));
    if (code) {
        const auto reason = LockErrorText(c.text, code);
        const std::array<std::string_view, 3> values{count, total, reason};
        // A refusal of the server or a stop leaves the scan true.  A batch
        // that was cut off leaves the last pet unknown, so the stage fails
        // and the player reads the warehouse again before the next batch.
        const auto cut = code == -1 || code == -3 || code == -4 || code == 10846;
        SayRelease(c, cut ? "failed" : "ready", lock
            ? c.text.Format("lock.status.locked_some", "locked {0} of {1}; the rest were not done: {2}", values)
            : c.text.Format("lock.status.unlocked_some", "unlocked {0} of {1}; the rest were not done: {2}", values));
    } else {
        const std::array<std::string_view, 1> values{count};
        SayRelease(c, "ready", lock
            ? c.text.Format("lock.status.locked_all", "locked {0} pets", values)
            : c.text.Format("lock.status.unlocked_all", "unlocked {0} pets", values));
    }
    c.lockBatch.Reset(runtime);
    c.lockReported = ~0ull;
    // The game shows the new lock when the server tells it so.  The pets it
    // does not show yet are told in the log, for the next scan reads them.
    // Another account or a warehouse that cannot be read has nothing to show.
    if (settled.empty() || code == -3 || code == -4) return;
    try {
        std::size_t behind = 0;
        for (auto* pet : runtime.Items(inventory::OwnPets(runtime, inventory::Store(runtime)))) {
            if (pet && settled.count(runtime.Read<std::uint64_t>(pet, "guid", "System.UInt64")) != 0 &&
                runtime.Read<bool>(pet, "isLock", "System.Boolean") != lock) ++behind;
        }
        if (behind) c.core->log(c.core->user, CABBIRD_CORE_LOG_LEVEL_V1_INFO, StringView("KiboReleaseSuite: " +
            std::to_string(behind) + " pets do not show the new lock in the game yet"));
    } catch (const std::exception& e) {
        c.core->log(c.core->user, CABBIRD_CORE_LOG_LEVEL_V1_WARNING,
            StringView(std::string("KiboReleaseSuite: the lock state could not be read back: ") + e.what()));
    }
}

CabbirdStatusV1 LockCheckStep(void* user, const CabbirdIl2CppApiV2* api) noexcept {
    auto& c = *static_cast<Context*>(user);
    try {
        NativeRuntime runtime(*api, &c.runtimeMetadata);
        try {
            if (c.lockStopRequested.exchange(false)) c.lockBatch.RequestStop();
            c.lockBatch.Tick(runtime, GetTickCount64(), c.settings.lockDelayMs);
        } catch (const std::exception& e) {
            // The game data went away under the batch, as it does when the
            // map changes.  The batch stops; the pets that changed stay so.
            c.core->log(c.core->user, CABBIRD_CORE_LOG_LEVEL_V1_WARNING,
                StringView(std::string("KiboReleaseSuite: lock batch stopped: ") + e.what()));
            c.lockBatch.Stop(runtime, -4);
        }
        if (c.lockBatch.Finished()) FinishLock(c, runtime);
        else SayLockProgress(c);
    } catch (const std::exception& e) {
        SayRelease(c, "failed", c.text.Text("release.status.unexpected", "unexpected failure"));
        c.core->log(c.core->user, CABBIRD_CORE_LOG_LEVEL_V1_WARNING,
            StringView(std::string("KiboReleaseSuite: lock batch failed: ") + e.what()));
    } catch (...) {
        SayRelease(c, "failed", c.text.Text("release.status.unexpected", "unexpected failure"));
    }
    return Success();
}

// The text of a reason of the rules.
//
// The rules name their texts by a key, for the key is known at the run and
// not at the compile.  The catalog of the plugin has the Chinese of every
// reason, and the English of it is the fallback of the call.
std::string ReasonText(const sdk::Localizer& text, const std::string& key,
                        const std::vector<std::string_view>& arguments) {
    if (key == "release.reason.aptitude_unknown")
        return text.Text("release.reason.aptitude_unknown", "six-dimension aptitude data is incomplete");
    if (key == "release.reason.talent_unknown" && arguments.size() >= 1) {
        const std::array<std::string_view, 1> values{arguments[0]};
        return text.Format("release.reason.talent_unknown", "selected talent {0} has no rank data", values);
    }
    if (key == "release.reason.talent_job_unknown" && !arguments.empty()) {
        const std::array<std::string_view, 1> values{arguments[0]};
        return text.Format("release.reason.talent_job_unknown", "cannot verify the job for {0}, rescan the warehouse", values);
    }
    if (key == "release.reason.talent_group_unknown" && !arguments.empty()) {
        const std::array<std::string_view, 1> values{arguments[0]};
        return text.Format("release.reason.talent_group_unknown", "cannot compare {0} with the protected talents, rescan the warehouse", values);
    }
    if (key == "release.reason.aptitude_threshold" && arguments.size() >= 1) {
        const std::array<std::string_view, 1> values{arguments[0]};
        return text.Format("release.reason.aptitude_threshold", "six-dimension aptitude {0}", values);
    }
    if (key == "release.reason.selected_talent" && arguments.size() >= 2) {
        const std::array<std::string_view, 2> values{arguments[0], arguments[1]};
        return text.Format("release.reason.selected_talent", "selected talent {0} Lv.{1}", values);
    }
    if (key == "release.reason.exempt_box")
        return text.Text("release.reason.exempt_box", "a house that is not looked at");
    if (key == "release.reason.ranch")
        return text.Text("release.reason.ranch", "at work in the pasture");
    if (key == "release.reason.home")
        return text.Text("release.reason.home", "at work in the homestead");
    if (key == "release.reason.show")
        return text.Text("release.reason.show", "on a stand");
    if (key == "release.reason.hero")
        return text.Text("release.reason.hero", "bound to a hero");
    if (key == "release.reason.roulette")
        return text.Text("release.reason.roulette", "on the wheel of a mount");
    if (key == "release.reason.gift")
        return text.Text("release.reason.gift", "given by a hero or the story");
    if (key == "release.reason.special")
        return text.Text("release.reason.special", "of another colour");
    if (key == "release.reason.fed")
        return text.Text("release.reason.fed", "a fruit was given for it");
    if (key == "release.reason.raised")
        return text.Text("release.reason.raised", "it was raised by hand");
    if (key == "release.reason.starter")
        return text.Text("release.reason.starter", "one of the first pets of the game");
    if (key == "release.reason.whitelist")
        return text.Text("release.reason.whitelist", "of a species that is kept");
    if (key == "release.reason.game_says_no")
        return text.Text("release.reason.game_says_no", "the game says it cannot be given away");
    if (key == "release.reason.uncertain")
        return text.Text("release.reason.uncertain", "something about it could not be read");
    if (key == "release.reason.egg_exclusive")
        return text.Text("release.reason.egg_exclusive", "egg-exclusive pet");
    if (key == "release.reason.fastest")
        return text.Text("release.reason.fastest", "the fastest mount of its species");
    if (key == "release.reason.one_gold")
        return text.Text("release.reason.one_gold", "one gold word");
    if (key == "release.reason.one_s")
        return text.Text("release.reason.one_s", "an aptitude of S or better");
    if (key == "release.reason.ss")
        return text.Text("release.reason.ss", "an SS or SSS aptitude");
    if (key == "release.reason.doubles")
        return text.Text("release.reason.doubles", "two or more aptitudes at S or above");
    if (key == "release.reason.talent_weak" && arguments.size() >= 2) {
        const std::array<std::string_view, 2> values{arguments[0], arguments[1]};
        return text.Format("release.reason.talent_weak", "{1} outside the top {0} for this work type", values);
    }
    if (key == "release.reason.talent_unprotected" && !arguments.empty()) {
        const std::array<std::string_view, 1> values{arguments[0]};
        return text.Format("release.reason.talent_unprotected", "talent protection off for {0}", values);
    }
    if (key == "release.reason.mount_coefficient" && !arguments.empty()) {
        const std::array<std::string_view, 1> values{arguments[0]};
        return text.Format("release.reason.mount_coefficient", "mount speed multiplier {0}%", values);
    }
    if (key == "release.reason.last_of_species")
        return text.Text("release.reason.last_of_species", "the last one of its species");
    if (key == "release.reason.favor" && arguments.size() >= 1) {
        const std::array<std::string_view, 1> values{arguments[0]};
        return text.Format("release.reason.favor", "favour {0}", values);
    }
    if (key == "release.reason.grade" && arguments.size() >= 1) {
        const std::array<std::string_view, 1> values{arguments[0]};
        return text.Format("release.reason.grade", "grade {0}", values);
    }
    if (key == "release.reason.gold" && arguments.size() >= 1) {
        const std::array<std::string_view, 1> values{arguments[0]};
        return text.Format("release.reason.gold", "{0} gold words", values);
    }
    if (key == "release.reason.labor" && arguments.size() >= 3) {
        const std::array<std::string_view, 3> values{arguments[0], arguments[1], arguments[2]};
        return text.Format("release.reason.labor", "{0} of the best {1} of the warehouse ({2})", values);
    }
    if (key == "release.reason.labor_score" && arguments.size() >= 2) {
        const std::array<std::string_view, 2> values{arguments[0], arguments[1]};
        return text.Format("release.reason.labor_score", "{0} work score {1}", values);
    }
    if (key == "release.reason.talent" && arguments.size() >= 1) {
        const std::array<std::string_view, 1> values{arguments[0]};
        return text.Format("release.reason.talent", "a talent of the third level: {0}", values);
    }
    if (key == "release.reason.talent_function" && arguments.size() >= 1) {
        const std::array<std::string_view, 1> values{arguments[0]};
        return text.Format("release.reason.talent_function", "a talent of its own: {0} Lv.3", values);
    }
    if (key == "release.reason.mount_speed" && arguments.size() >= 1) {
        const std::array<std::string_view, 1> values{arguments[0]};
        return text.Format("release.reason.mount_speed", "a fast mount (speed {0})", values);
    }
    if (key == "release.reason.custom" && arguments.size() >= 1) {
        const std::array<std::string_view, 1> values{arguments[0]};
        return text.Format("release.reason.custom", "custom rule: {0}", values);
    }
    if (key == "release.reason.safety_only")
        return text.Text("release.reason.safety_only", "safety mode");
    return key;
}

// The name of the colour of a starlit pet.  The game gives the colours no
// names, so they are the names of the plugin.
std::string StarColorName(const sdk::Localizer& text, int id) {
    switch (id) {
        case 1001: return text.Text("star.color.1001", "Flame orange gold");
        case 1002: return text.Text("star.color.1002", "Crimson flame");
        case 1003: return text.Text("star.color.1003", "Amber gold");
        case 1004: return text.Text("star.color.1004", "Emerald green");
        case 1005: return text.Text("star.color.1005", "Spring green");
        case 1006: return text.Text("star.color.1006", "Aqua blue");
        case 1007: return text.Text("star.color.1007", "Sky blue");
        case 1008: return text.Text("star.color.1008", "Deep violet blue");
        case 1009: return text.Text("star.color.1009", "Ocean indigo");
        case 1010: return text.Text("star.color.1010", "Neon purple");
        case 1011: return text.Text("star.color.1011", "Aurora turquoise");
        case 1012: return text.Text("star.color.1012", "Scarlet flame");
        case 1013: return text.Text("star.color.1013", "Rose red");
        case 1014: return text.Text("star.color.1014", "Silver mist blue");
        case 1015: return text.Text("star.color.1015", "Sunset gold");
    }
    return "#" + std::to_string(id);
}

// Gives the strips of the colours of the starlit pets back to the host.
void ReleaseSwatches(Context& c) noexcept {
    if (!c.textures) return;
    for (auto& swatch : c.starSwatches) {
        if (swatch.id) static_cast<void>(c.textures->release(c.textures->user, swatch));
        swatch = {};
    }
}

// The text of the tier of a pet.
std::string TierText(const sdk::Localizer& text, ::cabbird::plugins::kibo_release::Tier tier) {
    switch (tier) {
        case ::cabbird::plugins::kibo_release::Tier::HardProtect:
            return text.Text("release.tier.hard_protect", "already kept");
        case ::cabbird::plugins::kibo_release::Tier::ValueProtect:
            return text.Text("release.tier.value_protect", "recommended to keep");
        case ::cabbird::plugins::kibo_release::Tier::FodderOptional:
            return text.Text("release.tier.fodder_optional", "fodder");
        case ::cabbird::plugins::kibo_release::Tier::SafeRelease:
            return text.Text("release.tier.safe_release", "safe to give away");
    }
    return text.Text("release.tier.safe_release", "safe to give away");
}

// Builds the rows of the list from the pets of the scan.
//
// The rows are built once and not on every frame, for there are hundreds of
// pets and the window is drawn many times a second.  Every pet of the
// warehouse is in the rows, and the window shows the ones that are wanted.
void BuildReleaseRows(Context& c) {
    std::vector<ReleaseRow> rows;
    std::uint32_t counts[4]{};
    const auto tierOf = [](::cabbird::plugins::kibo_release::Tier tier) {
        switch (tier) {
            case ::cabbird::plugins::kibo_release::Tier::HardProtect: return 0;
            case ::cabbird::plugins::kibo_release::Tier::ValueProtect: return 1;
            case ::cabbird::plugins::kibo_release::Tier::FodderOptional: return 2;
            case ::cabbird::plugins::kibo_release::Tier::SafeRelease: return 3;
        }
        return 3;
    };
    using ::cabbird::plugins::kibo_release::Tier;
    const auto language = CurrentNameLanguage(c);
    const auto lockedMark = c.text.Text("release.locked_mark", "locked");
    const auto locateText = c.text.Text("release.locate", "Locate");
    std::size_t kept = 0;
    for (std::size_t index = 0; index < c.releasePets.size(); ++index) {
        const auto& pet = c.releasePets[index];
        const auto& verdict = c.releaseVerdicts[index];
        // A locked pet is already hard protected.  Its worth is still kept in
        // the evaluation for the unlock warning, but its listed tier is the
        // hard-protection tier rather than "recommended to keep".
        const auto tier = tierOf(verdict.tier);
        ++counts[tier];
        ReleaseRow row;
        row.guid = pet.guid;
        row.petId = pet.petId;
        row.petTalentId = pet.petTalentId;
        row.gradeRank = pet.gradeRank;
        row.grade = pet.grade;
        row.lv = pet.lv;
        row.gameName = pet.name;
        const auto* name = c.names.PetName(language, pet.petId, pet.name);
        if (language != ::cabbird::plugins::kibo_release::NameLanguage::Game && !name) ++kept;
        row.name = name ? *name : pet.name.empty() ? "#" + std::to_string(pet.petId) : pet.name;
        row.tier = tier;
        row.hardProtected = verdict.locked || verdict.tier == Tier::HardProtect;
        row.tierText = TierText(c.text, verdict.tier);
        std::string reasons;
        for (const auto& reason : verdict.reasons) {
            if (!reasons.empty()) reasons += " / ";
            std::vector<std::string_view> arguments;
            arguments.reserve(reason.arguments.size());
            for (const auto& argument : reason.arguments) arguments.push_back(argument);
            reasons += ReasonText(c.text, reason.key, arguments);
        }
        // A starlit pet says its kind and its colour first.  The kind of the
        // game tells that it is starlit, and the colour only names it.
        row.starlit = pet.special == kSpecialStarlit || pet.special == kSpecialStarlitFlash;
        if (row.starlit) {
            if (pet.colorMatId >= kStarColorFirst &&
                pet.colorMatId < kStarColorFirst + static_cast<int>(kStarColors.size()))
                row.starColor = pet.colorMatId - kStarColorFirst + 1;
            auto star = pet.special == kSpecialStarlitFlash
                ? c.text.Text("star.kind.flash", "starlit and flashing")
                : c.text.Text("star.kind.starlit", "starlit");
            if (pet.colorMatId) {
                const auto color = StarColorName(c.text, pet.colorMatId);
                const std::array<std::string_view, 2> values{star, color};
                star = c.text.Format("star.text", "{0}: {1}", values);
            }
            reasons = reasons.empty() ? star : star + " / " + reasons;
        }
        row.reasons = reasons;
        row.gradeText = ::cabbird::plugins::kibo_release::GradeLetter(c.releaseTables, pet.gradeRank);
        row.locked = verdict.locked;
        if (row.locked) row.lockText = lockedMark;
        row.keepIfUnlocked = row.locked &&
            ::cabbird::plugins::kibo_release::WorthKeepingWithoutLock(verdict);
        // The marks of the works, the best first.
        auto labors = pet.laborInfo;
        std::stable_sort(labors.begin(), labors.end(),
            [](const auto& left, const auto& right) { return left.second > right.second; });
        for (const auto& [laborId, grade] : labors) {
            if (!row.laborText.empty()) row.laborText += " / ";
            const auto found = std::find_if(c.releaseTables.laborNames.begin(), c.releaseTables.laborNames.end(),
                [laborId = laborId](const auto& entry) { return entry.first == laborId; });
            row.laborText += found != c.releaseTables.laborNames.end() && !found->second.empty()
                ? found->second : "#" + std::to_string(laborId);
            row.laborText += " " + std::to_string(grade);
        }
        if (row.laborText.empty()) row.laborText = "-";
        row.boxName = pet.boxName;
        row.checkName = "##rel" + std::to_string(row.guid);
        row.locateLabel = locateText + "##locate" + std::to_string(row.guid);
        rows.push_back(std::move(row));
    }
    c.releaseNamesKept = kept;
    c.releaseRows = std::move(rows);
    for (int index = 0; index < 4; ++index) c.releaseTierCounts[index] = counts[index];
}

// Publishes the picture of the warehouse for the window to read.
//
// A picture is never changed once it is published, for the window may hold
// it while the game domain makes the next one.
void PublishReleaseView(Context& c) {
    auto view = std::make_shared<ReleaseView>();
    view->generation = ++c.releaseGeneration;
    view->rulesVersion = c.releaseRulesVersion;
    // Keep selections editable after a house is renamed or its last pet leaves.
    view->houses.insert(c.releaseConfig.exemptBoxes.begin(), c.releaseConfig.exemptBoxes.end());
    for (const auto id : c.releaseConfig.whitelistSpeciesIds) view->species[id].id = id;
    for (const auto& pet : c.releasePets) {
        if (!pet.boxName.empty()) view->houses.insert(pet.boxName);
        if (pet.petId > 0) {
            auto& option = view->species[pet.petId];
            option.id = pet.petId;
            if (option.name.empty()) option.name = pet.name;
            ++option.count;
        }
        std::set<int> petTalents;
        for (const auto id : pet.talentIds) {
            if (id <= 0) continue;
            const auto group = kibo_release::TalentGroup(c.releaseTables.talentGroups, id);
            auto& option = view->talents[group];
            if (petTalents.insert(group).second) ++option.count;
            if (option.id && option.id <= id) continue;
            option.id = id;
            option.name.clear();
            option.level = 0;
            for (const auto& row : c.releaseTables.talentNames)
                if (row.first == id) { option.name = row.second; break; }
            for (const auto& row : c.releaseTables.talentLevel)
                if (row.first == id) { option.level = row.second; break; }
        }
    }
    view->talentGroups = c.releaseTables.talentGroups;
    for (const auto id : c.releaseConfig.protectedTalentIds) {
        auto& option = view->talents[kibo_release::TalentGroup(view->talentGroups, id)];
        if (!option.id) option.id = id;
    }
    view->rows = c.releaseRows;
    {
        const auto byName = [](const std::pair<int, std::string>& a, const std::pair<int, std::string>& b) {
            return a.second != b.second ? a.second < b.second : a.first < b.first;
        };
        for (const auto& [id, name] : c.releaseTables.talentNames) {
            if (id <= 0) continue;
            std::string label = name.empty() ? "#" + std::to_string(id) : name;
            const auto job = c.releaseTables.talentLabor.find(id);
            for (const auto& [talentId, level] : c.releaseTables.talentLevel) {
                if (talentId == id) {
                    if (level > 0) label += " Lv" + std::to_string(level);
                    break;
                }
            }
            if (job != c.releaseTables.talentLabor.end() && job->second > 0) {
                for (const auto& [labor, laborName] : c.releaseTables.laborNames) {
                    if (labor == job->second && !laborName.empty()) {
                        label += " · " + laborName;
                        break;
                    }
                }
            }
            view->pickerTalents.emplace_back(id, std::move(label));
        }
        std::sort(view->pickerTalents.begin(), view->pickerTalents.end(), byName);
        auto genes = c.releaseTables.geneRarity;
        genes.erase(std::remove_if(genes.begin(), genes.end(),
            [](const auto& gene) { return gene.first <= 0; }), genes.end());
        std::sort(genes.begin(), genes.end(), [](const auto& a, const auto& b) {
            return a.second != b.second ? a.second > b.second : a.first < b.first;
        });
        for (const auto& [id, rarity] : genes) {
            std::string label = "#" + std::to_string(id);
            for (const auto& [geneId, name] : c.releaseTables.geneNames) {
                if (geneId == id && !name.empty() && name != std::to_string(id)) {
                    label = name;
                    break;
                }
            }
            if (rarity > 0) {
                label += " ";
                for (int star = 0; star < std::min(rarity, 5); ++star) label += "★";
            }
            view->pickerGenes.emplace_back(id, std::move(label));
        }
    }
    for (int index = 0; index < 4; ++index) view->tierCounts[index] = c.releaseTierCounts[index];
    view->stage = c.releaseStage;
    view->status = c.locateError.empty() ? c.releaseStatus : c.locateError;
    // The words of the buttons of the filter are made here, once for the
    // picture, and not in the window every frame.
    {
        const auto& counts = view->tierCounts;
        const std::string all = std::to_string(counts[0] + counts[1] + counts[2] + counts[3]);
        const std::string hard = std::to_string(counts[0]);
        const std::string value = std::to_string(counts[1]);
        const std::string fodder = std::to_string(counts[2]);
        const std::string safe = std::to_string(counts[3]);
        const std::array<std::string_view, 1> allArgs{all};
        const std::array<std::string_view, 1> hardArgs{hard};
        const std::array<std::string_view, 1> valueArgs{value};
        const std::array<std::string_view, 1> fodderArgs{fodder};
        const std::array<std::string_view, 1> safeArgs{safe};
        view->filterLabels[0] = c.text.Format("release.filter.all", "All {0}", allArgs);
        view->filterLabels[1] = c.text.Format("release.filter.hard_protect", "Kept {0}", hardArgs);
        view->filterLabels[2] = c.text.Format("release.filter.value_protect", "Recommended {0}", valueArgs);
        view->filterLabels[3] = c.text.Format("release.filter.fodder_optional", "fodder {0}", fodderArgs);
        view->filterLabels[4] = c.text.Format("release.filter.safe_release", "Safe {0}", safeArgs);
        const std::string starlit = std::to_string(std::count_if(view->rows.begin(), view->rows.end(),
            [](const ReleaseRow& row) { return row.starlit; }));
        const std::array<std::string_view, 1> starArgs{starlit};
        view->filterLabels[5] = c.text.Format("release.filter.starlit", "starlit {0}", starArgs);
        // Every upper filter keeps its own lock-state counts, so the lower
        // row of buttons describes exactly the upper list that was selected.
        for (const auto& row : view->rows) {
            const auto add = [&](int upper) {
                ++view->lockCounts[static_cast<std::size_t>(upper + 1)][row.locked ? 0 : 1];
            };
            add(-1);
            add(row.tier);
            if (row.starlit) add(4);
        }
        for (int upper = -1; upper <= 4; ++upper) {
            const auto slot = static_cast<std::size_t>(upper + 1);
            const std::string locked = std::to_string(view->lockCounts[slot][0]);
            const std::string open = std::to_string(view->lockCounts[slot][1]);
            const std::array<std::string_view, 1> lockedArgs{locked};
            const std::array<std::string_view, 1> openArgs{open};
            view->lockFilterLabels[slot][0] =
                c.text.Text("release.filter.lock_any", "Any lock");
            view->lockFilterLabels[slot][1] =
                c.text.Format("release.filter.locked", "Locked {0}", lockedArgs);
            view->lockFilterLabels[slot][2] =
                c.text.Format("release.filter.unlocked", "Unlocked {0}", openArgs);
        }
    }
    c.releaseView.store(std::move(view), std::memory_order_release);
}

void LogLocate(Context& c, CabbirdCoreLogLevelV1 level, const std::string& detail) {
    if (c.core && c.core->log)
        c.core->log(c.core->user, level, StringView(detail));
}

std::uint32_t LocatePetBox(NativeRuntime& runtime, std::uint64_t guid) {
    auto* store = inventory::Store(runtime);
    auto* owned = inventory::OwnPets(runtime, store);
    native::Require(runtime.Value<bool>(inventory::Call(runtime, owned, "ContainsKey", "System.Boolean",
                                                      {"System.UInt64"}, {&guid})), "The pet left the warehouse");
    auto* pet = inventory::Call(runtime, owned, "get_Item", "Lens.Gameplay.UI.PetData", {"System.UInt64"}, {&guid});
    return inventory::PetBoxNumber(runtime, store, pet, guid);
}

void OpenPetBox(NativeRuntime& runtime, xlua::Values& values) {
    auto* options = runtime.New("Azur.Gameplay.UI.LuaUIOptions");
    runtime.Invoke(runtime.Method("Azur.Gameplay.UI.LuaUIOptions", "SetTable",
        "Azur.Gameplay.UI.LuaUIOptions", {"XLua.LuaTable"}), options, {values.NewTable()});
    bool immediate{};
    runtime.Invoke(runtime.Method("Azur.Gameplay.UI.UIManager", "Open", "System.Void",
        {"System.String", "Azur.Gameplay.UI.UIOptions", "System.Action<System.Boolean>", "System.Boolean"}, true),
        nullptr, {runtime.String("pagePetBox"), options, nullptr, &immediate});
}

// The JP UIManager owns page lookup and opening. The pet-specific actions
// are exposed only by that page's existing controller. Keep no borrowed
// page or cell handles between Game callbacks.
native::Object* PageAction(xlua::Values& values, native::Object* receiver, std::string_view name,
                           std::initializer_list<native::Object*> args = {}) {
    native::Require(values.IsTable(receiver), "Pet house controller unavailable");
    auto* action = values.Get(receiver, name);
    native::Require(values.IsFunction(action), "Pet house action unavailable");
    std::vector<native::Object*> parameters{receiver};
    parameters.insert(parameters.end(), args.begin(), args.end());
    const auto result = values.Call(action, parameters);
    return result.empty() ? nullptr : result.front();
}

void FailLocate(Context& c, const std::string& reason) {
    c.locatePhase = LocatePhase::none;
    LogLocate(c, CABBIRD_CORE_LOG_LEVEL_V1_WARNING,
        "KiboReleaseSuite: could not locate pet " + std::to_string(c.locateGuid) + ": " + reason);
    if (c.releaseStage == "ready") {
        c.locateError = c.text.Text("release.status.locate_failed", "Pet not found. Read the warehouse again");
        PublishReleaseView(c);
    }
}

CabbirdStatusV1 CABBIRD_CALL LocateStep(void* raw, const CabbirdIl2CppApiV2* api) noexcept {
    auto& c = *static_cast<Context*>(raw);
    try {
        NativeRuntime runtime(*api, &c.runtimeMetadata);
        native::Require(c.releaseOwner && inventory::Owner(runtime) == c.releaseOwner, "Account changed");
        xlua::Values values(runtime);
        auto* name = runtime.String("pagePetBox");
        constexpr auto ui = "Azur.Gameplay.UI.UIManager";
        if (c.locatePhase == LocatePhase::opening) {
            c.locateBox = static_cast<int>(LocatePetBox(runtime, c.locateGuid));
            const auto* active = runtime.Method(ui, "IsPageOpeningOrOpened", "System.Boolean", {"System.String"}, true);
            if (!runtime.Value<bool>(runtime.Invoke(active, nullptr, {name}))) OpenPetBox(runtime, values);
            c.locatePhase = LocatePhase::waitingOpen;
        }
        const auto* visible = runtime.Method(ui, "IsPageShowed", "System.Boolean", {"System.String"}, true);
        if (!runtime.Value<bool>(runtime.Invoke(visible, nullptr, {name}))) return Success();
        const auto* getPage = runtime.Method(ui, "GetPage", "Azur.Gameplay.UI.Page", {"System.String"}, true);
        auto* entity = runtime.Invoke(getPage, nullptr, {name});
        if (!entity) return Success();
        auto* page = runtime.Read<native::Object*>(entity,
            runtime.Field("Azur.Gameplay.UI.LuaPage", "scriptObject", "XLua.LuaTable"));
        if (!page) return Success();
        auto* box = PageAction(values, page, "getCurrentPetBox");
        if (!box) return Success();
        if (c.locatePhase == LocatePhase::waitingOpen || c.locatePhase == LocatePhase::waitingFilter) {
            if (values.Boolean(values.Get(page, "isInFilter"))) {
                if (c.locatePhase == LocatePhase::waitingOpen) {
                    PageAction(values, page, "clearFilter");
                    c.locatePhase = LocatePhase::waitingFilter;
                }
                return Success();
            }
            PageAction(values, page, "jumpToPetBoxIndex",
                       {values.Box<std::int32_t>(c.locateBox), values.Box<bool>(false)});
            c.locatePhase = LocatePhase::waitingCell;
            return Success();
        }
        if (c.locatePhase == LocatePhase::waitingCell) {
            auto* guid = values.Box<std::uint64_t>(c.locateGuid);
            if (!PageAction(values, box, "getPetCellByGuid", {guid})) return Success();
            // A pending target otherwise takes precedence over the supplied id.
            values.Set(page, "targetSelectPetId", nullptr);
            PageAction(values, page, "selectPetById", {guid});
            c.locatePhase = LocatePhase::waitingSelection;
            return Success();
        }
        native::Require(values.IsTable(box), "Pet house cell list unavailable");
        if (values.Integer(values.Get(box, "_lastSelectGuid")) == c.locateGuid) {
            cabbird::plugins::usage::Used(64);
            LogLocate(c, CABBIRD_CORE_LOG_LEVEL_V1_INFO, "KiboReleaseSuite: located pet " +
                std::to_string(c.locateGuid) + " in box " + std::to_string(c.locateBox));
            c.locatePhase = LocatePhase::none;
        }
    } catch (const std::exception& error) {
        FailLocate(c, error.what());
    } catch (...) {
        FailLocate(c, "unknown error");
    }
    return Success();
}

// Says what the release assistant is doing now, and shows it to the window.
void SayRelease(Context& c, const char* stage, std::string status) {
    c.locateError.clear();
    c.releaseStage = stage;
    c.releaseStatus = std::move(status);
    PublishReleaseView(c);
}

// The explanation is shown under the control only while the pointer is over
// that control.
void DrawHelp(Context& c, const CabbirdUiServiceV1* ui, HelpSlot slot) noexcept {
    if (ui->struct_size < offsetof(CabbirdUiServiceV1, item_hover_fraction) + sizeof(ui->item_hover_fraction) ||
        !ui->item_hover_fraction || !ui->text_wrapped) return;
    const auto& help = c.helps[static_cast<std::size_t>(slot)];
    float fraction = 0.0f;
    if (ui->item_hover_fraction(ui->user, &fraction))
        ui->text_wrapped(ui->user, StringView(help.text));
}

void FillRuleDrafts(Context& c) {
    c.customRuleDrafts.clear();
    for (const auto& rule : c.releaseRules.customRules) {
        if (c.customRuleDrafts.size() >= 32) break;
        c.customRuleDrafts.emplace_back();
        auto& draft = c.customRuleDrafts.back();
        draft.enabled = rule.enabled ? 1 : 0;
        draft.genesAll = rule.genesAll ? 1 : 0;
        draft.minAptitude = static_cast<std::uint32_t>(std::clamp(rule.minAptitudeRank, 0, 9));
        draft.minLabor = static_cast<std::uint32_t>(std::clamp(rule.minLaborScore, 0, 999));
        std::snprintf(draft.label, sizeof(draft.label), "%s", rule.label.c_str());
        draft.speciesIds = rule.speciesIds;
        draft.talentIds = rule.talentIds;
        draft.geneIds = rule.geneIds;
    }
}

void ApplyRuleDrafts(Context& c) {
    std::vector<cabbird::plugins::kibo_release::CustomRule> rules;
    c.customRuleNotice.clear();
    int emptyKept = 0;
    const auto keepIds = [](std::vector<int> ids) {
        std::erase_if(ids, [](int id) { return id < 1; });
        std::sort(ids.begin(), ids.end());
        ids.erase(std::unique(ids.begin(), ids.end()), ids.end());
        return ids;
    };
    for (std::size_t index = 0; index < c.customRuleDrafts.size(); ++index) {
        const auto& draft = c.customRuleDrafts[index];
        cabbird::plugins::kibo_release::CustomRule rule;
        rule.enabled = draft.enabled != 0;
        rule.genesAll = draft.genesAll != 0;
        rule.speciesIds = keepIds(draft.speciesIds);
        rule.talentIds = keepIds(draft.talentIds);
        rule.geneIds = keepIds(draft.geneIds);
        rule.minAptitudeRank = std::clamp(static_cast<int>(draft.minAptitude), 0, 9);
        rule.minLaborScore = std::clamp(static_cast<int>(draft.minLabor), 0, 999);
        if (rule.speciesIds.empty() && rule.talentIds.empty() && rule.geneIds.empty() &&
            rule.minAptitudeRank == 0 && rule.minLaborScore == 0) ++emptyKept;
        rule.label = draft.label;
        while (!rule.label.empty() && (rule.label.back() == ' ' || rule.label.back() == '\t')) rule.label.pop_back();
        std::size_t first = 0;
        while (first < rule.label.size() && (rule.label[first] == ' ' || rule.label[first] == '\t')) ++first;
        if (first) rule.label.erase(0, first);
        if (rule.label.size() > 60) {
            std::size_t length = 60;
            while (length > 0 && (static_cast<unsigned char>(rule.label[length]) & 0xC0) == 0x80) --length;
            rule.label.resize(length);
        }
        if (rule.label.empty()) {
            rule.label = c.text.Text("release.custom.default_label", "Custom rule");
            rule.label += " " + std::to_string(index + 1);
        }
        rules.push_back(std::move(rule));
    }
    c.releaseRules.customRules = std::move(rules);
    if (emptyKept > 0) {
        const std::string count = std::to_string(emptyKept);
        const std::array<std::string_view, 1> values{count};
        c.customRuleNotice = c.text.Format("release.rule.empty_kept_notice",
            "{0} rule(s) have no condition set: they match nothing yet. Add a condition to use them", values);
    }
}

std::string RuleChoiceText(Context& c, const std::vector<int>& ids) {
    if (ids.empty()) return c.labelRuleAny;
    const std::string count = std::to_string(ids.size());
    const std::array<std::string_view, 1> values{count};
    return c.text.Format("release.rule.selected", "Selected: {0}", values);
}

void FillRulePicker(Context& c, const ReleaseView& view) {
    c.rulePickerItems.clear();
    const auto byName = [](const std::pair<int, std::string>& a, const std::pair<int, std::string>& b) {
        return a.second != b.second ? a.second < b.second : a.first < b.first;
    };
    if (c.rulePickerKind == 1) {
        std::unordered_set<int> seen;
        for (const auto& row : view.rows) {
            if (row.petId <= 0 || !seen.insert(row.petId).second) continue;
            std::string name = row.name.empty() ? "#" + std::to_string(row.petId) : row.name;
            c.rulePickerItems.emplace_back(row.petId, std::move(name));
        }
        std::sort(c.rulePickerItems.begin(), c.rulePickerItems.end(), byName);
    } else if (c.rulePickerKind == 2) {
        c.rulePickerItems = view.pickerTalents;
    } else if (c.rulePickerKind == 3) {
        c.rulePickerItems = view.pickerGenes;
    }
}

// The panel of the release assistant.
//
// The pets of the warehouse are shown with the tier the rules gave them and
// the reasons of it, and the ones that are chosen are given away when the
// player says so.
//
// The window is a thread of its own.  It reads the picture the game domain
// published and it tells the game domain what it wants, and it touches
// nothing else.
bool DrawHomeRules(Context& c, const CabbirdUiServiceV1* ui, const ReleaseView& view) {
    const auto title = c.homeExpanded ? c.text.Text("release.home_close", "Close home protections")
                                      : c.text.Text("release.home_rules", "Home protections");
    if (ui->button(ui->user, StringView(title), 0, 0)) c.homeExpanded = !c.homeExpanded;
    if (!c.homeExpanded || !ui->checkbox) return false;
    auto& rules = c.releaseRules;
    bool rulesChanged = false;
    const auto setRule = [&](auto& setting, auto value) { setting = value; rulesChanged = true; };
    int strict = rules.strictHome;
    if (ui->checkbox(ui->user, StringView(c.text.Text("release.strict_home", "Strict home protections")), &strict))
        setRule(rules.strictHome, strict != 0);
    DrawHelp(c, ui, HelpSlot::strictHome);
    int showLocked = rules.showLockedByValue;
    if (ui->checkbox(ui->user, StringView(c.text.Text("release.show_locked_value",
            "Also list qualifying locked pets under safe fodder")), &showLocked))
        setRule(rules.showLockedByValue, showLocked != 0);
    if (ui->input_uint32) {
        auto aptitude = rules.protectAptitudeThreshold ? 1 : 0;
        if (ui->checkbox(ui->user, StringView(c.text.Text("release.protect_aptitude_threshold",
                            "Protect pets with an aptitude at or above the selected rank")), &aptitude)) {
            setRule(rules.protectAptitudeThreshold, aptitude != 0);
        }
        if (rules.protectAptitudeThreshold) {
            auto rank = static_cast<std::uint32_t>(rules.minAptitudeRank);
            if (ui->input_uint32(ui->user, StringView(c.text.Text("release.min_aptitude_rank",
                                    "Minimum aptitude rank (1 F, 7 S, 8 SS, 9 SSS)")), &rank, 1, 1) &&
                rank >= 1 && rank <= 9) setRule(rules.minAptitudeRank, static_cast<int>(rank));
        }
        auto selectedTalents = rules.protectSelectedTalents ? 1 : 0;
        if (ui->checkbox(ui->user, StringView(c.text.Text("release.protect_selected_talents",
                            "Protect selected talents")), &selectedTalents)) {
            setRule(rules.protectSelectedTalents, selectedTalents != 0);
        }
        if (rules.protectSelectedTalents) {
            auto level = static_cast<std::uint32_t>(rules.minSelectedTalentLevel);
            if (ui->input_uint32(ui->user, StringView(c.text.Text("release.min_selected_talent_level",
                                    "Minimum talent level to protect")), &level, 1, 1) &&
                level >= 1 && level <= 3) setRule(rules.minSelectedTalentLevel, static_cast<int>(level));
        }
    }
    const auto drawList = [&](const char* id, float height, auto&& body) {
        if (!ui->begin_child || !ui->end_child) {
            body();
            return;
        }
        const bool visible = ui->begin_child(ui->user, StringView(id), 0.0f, height, 0) != 0;
        struct EndChild { const CabbirdUiServiceV1* ui; ~EndChild() { ui->end_child(ui->user); } } end{ui};
        if (visible) body();
    };
    if (ui->checkbox && ui->button && ui->text) {
        const auto& houses = view.houses;
        if (!houses.empty()) {
            ui->text(ui->user, StringView(c.text.Text("release.exempt_houses",
                "Protected house names (any selection overrides keywords)")));
            drawList("home-inventory-protected-houses", 90.0f, [&] {
                for (const auto& name : houses) {
                    int selected = std::ranges::find(rules.exemptBoxes, name) != rules.exemptBoxes.end();
                    if (ui->checkbox(ui->user, StringView("##protect-house-" + name), &selected)) {
                        if (selected) rules.exemptBoxes.push_back(name);
                        else std::erase(rules.exemptBoxes, name);
                        rulesChanged = true;
                    }
                    if (ui->same_line) ui->same_line(ui->user, 0, 6);
                    ui->text(ui->user, StringView(name));
                }
            });
        }
        if (rules.exemptBoxes.empty()) {
            int enabled = rules.exemptByKeyword;
            if (ui->checkbox(ui->user, StringView(c.text.Text("release.exempt_by_keyword",
                    "Protect houses by keyword")), &enabled)) setRule(rules.exemptByKeyword, enabled != 0);
            if (rules.exemptByKeyword) {
                if (!rules.exemptKeywords.empty()) drawList("home-inventory-house-keywords", 80.0f, [&] {
                    for (auto it = rules.exemptKeywords.begin(); it != rules.exemptKeywords.end();) {
                        const auto label = c.text.Text("release.remove_keyword", "Remove") + "##keyword-" + *it;
                        const bool remove = ui->button(ui->user, StringView(label), 0, 0) != 0;
                        if (ui->same_line) ui->same_line(ui->user, 0, 6);
                        ui->text(ui->user, StringView(*it));
                        if (remove) {
                            it = rules.exemptKeywords.erase(it);
                            rulesChanged = true;
                        } else ++it;
                    }
                });
                if (ui->input_text) {
                    ui->input_text(ui->user, StringView(c.text.Text("release.house_keyword", "House keyword")),
                        c.houseKeyword, sizeof(c.houseKeyword), 0);
                    if (c.houseKeyword[0] && ui->button(ui->user, StringView(c.text.Text(
                            "release.add_keyword", "Add keyword")), 0, 0)) {
                        if (std::ranges::find(rules.exemptKeywords, c.houseKeyword) == rules.exemptKeywords.end()) {
                            rules.exemptKeywords.emplace_back(c.houseKeyword);
                            rulesChanged = true;
                        }
                        c.houseKeyword[0] = '\0';
                    }
                }
            }
        }
    }

    if (ui->checkbox && !view.species.empty()) {
        ui->text(ui->user, StringView(c.text.Text("release.protected_species_title", "Kibo types to protect")));
        drawList("home-inventory-protected-species", 100.0f, [&] {
            for (const auto& [id, option] : view.species) {
                int selected = std::find(rules.whitelistSpeciesIds.begin(), rules.whitelistSpeciesIds.end(), option.id) !=
                    rules.whitelistSpeciesIds.end();
                const auto name = option.name.empty() ? std::to_string(option.id) : option.name;
                const auto label = c.text.Format("release.protected_species_option", "{0} #{1} ({2})",
                    std::array<std::string_view, 3>{name, std::to_string(option.id), std::to_string(option.count)}) +
                    "##protect-species-" + std::to_string(option.id);
                if (ui->checkbox(ui->user, StringView(label), &selected)) {
                    if (selected) rules.whitelistSpeciesIds.push_back(option.id);
                    else std::erase(rules.whitelistSpeciesIds, option.id);
                    rulesChanged = true;
                }
            }
        });
    }

    if (ui->checkbox && rules.protectSelectedTalents && !view.talents.empty()) {
        ui->text(ui->user, StringView(c.text.Text("release.protected_talents_title", "Talents to protect")));
        drawList("home-inventory-protected-talents", 100.0f, [&] {
            for (const auto& [group, option] : view.talents) {
                const auto matchesGroup = [&](int id) {
                    return kibo_release::TalentGroup(view.talentGroups, id) == group;
                };
                int selected = std::ranges::any_of(rules.protectedTalentIds, matchesGroup);
                const auto name = option.name.empty() ? std::to_string(option.id) : option.name;
                const auto label = c.text.Format("release.protected_talent_option", "{0} Lv.{1} #{2}",
                    std::array<std::string_view, 3>{name, std::to_string(option.level), std::to_string(option.id)}) +
                    "##protect-talent-" + std::to_string(option.id);
                if (ui->checkbox(ui->user, StringView(label), &selected)) {
                    if (selected) rules.protectedTalentIds.push_back(option.id);
                    else std::erase_if(rules.protectedTalentIds, matchesGroup);
                    rulesChanged = true;
                }
            }
        });
    }
    return rulesChanged;
}

void SizeReleaseDialog(const CabbirdUiServiceV1* ui) {
    float width = 1280.0f, height = 720.0f;
    if (ui->overlay_viewport_size) ui->overlay_viewport_size(ui->user, &width, &height);
    const float maxWidth = std::max(1.0f, width - 48.0f);
    const float maxHeight = std::max(1.0f, height - 48.0f);
    if (ui->set_next_window_size_constraints) {
        ui->set_next_window_size_constraints(ui->user,
            std::min(maxWidth, 360.0f), std::min(maxHeight, 300.0f), maxWidth, maxHeight);
    }
    if (ui->set_next_window_size) {
        constexpr std::uint32_t appearing = 1U << 3U;
        ui->set_next_window_size(ui->user, std::min(maxWidth, 640.0f),
            std::min(maxHeight, 520.0f), appearing);
    }
}

void DrawProtection(Context& c, const CabbirdUiServiceV1* ui,
                    const ReleaseView& view, float width, const auto& groupButton) {
    if (ui->begin_popup_modal && ui->end_popup && ui->open_popup && ui->input_text &&
        (ui->button_selected || ui->button)) {
        const bool openRules = ui->button_selected
            ? ui->button_selected(ui->user, StringView(c.labelCustomRules), 240.0f, 38.0f, 1, 1) != 0
            : ui->button(ui->user, StringView(c.labelCustomRules), 0.0f, 0.0f) != 0;
        if (openRules) {
            FillRuleDrafts(c);
            c.rulePickerKind = 0;
            c.rulePickerRule = -1;
            c.customRulesOpen = true;
            c.customRuleNotice.clear();
            ui->open_popup(ui->user, StringView(c.labelCustomRulesTitle));
        }
        DrawHelp(c, ui, HelpSlot::customRules);
    }

    // The language of the names of the pets.
    if (ui->button_selected) {
        ui->text(ui->user, StringView(c.labelNameLanguage));
        for (int value = 0; value < static_cast<int>(c.nameLanguageLabels.size()); ++value) {
            if (groupButton(c.nameLanguageLabels[static_cast<std::size_t>(value)], value, width >= 680 ? 4 : 2,
                            c.uiNameLanguage == value) && c.uiNameLanguage != value) {
                c.uiNameLanguage = value;
                PublishAsk(c);
            }
        }
    }

    // The rules the player may change.
    //
    // The rules are told to the game domain, for the pets of the warehouse
    // are worked out there, and the game domain publishes the rows again.
    const auto rulesChanged = [&c]() {
        c.unlockArmed = false;
        c.releaseChosen.clear();
        c.releasePreview.open = false;
        ++c.releaseRulesWindowVersion;
        PublishAsk(c);
    };
    if (ui->input_uint32 && ui->checkbox) {
        auto minGrade = c.releaseRules.protectMinGrade ? 1 : 0;
        if (ui->checkbox(ui->user, StringView(c.labelProtectMinGrade), &minGrade)) {
            c.releaseRules.protectMinGrade = minGrade != 0;
            rulesChanged();
        }
        DrawHelp(c, ui, HelpSlot::minGrade);
        // The grade is shown by its letter, as the game shows it.
        if (c.releaseRules.protectMinGrade && ui->button_selected) {
            ui->text(ui->user, StringView(c.labelMinGrade));
            for (int rank = 1; rank <= static_cast<int>(c.gradeLabels.size()); ++rank) {
                if (groupButton(c.gradeLabels[static_cast<std::size_t>(rank - 1)], rank - 1,
                                width >= 560 ? 9 : width >= 360 ? 5 : 3, c.releaseRules.minGradeRank == rank) &&
                    c.releaseRules.minGradeRank != rank) {
                    c.releaseRules.minGradeRank = rank;
                    rulesChanged();
                }
            }
        }
        const auto toggle = [&](const std::string& label, bool& flag, HelpSlot slot) {
            int checked = flag;
            if (ui->checkbox(ui->user, StringView(label), &checked)) {
                flag = checked != 0;
                rulesChanged();
            }
            DrawHelp(c, ui, slot);
            return flag;
        };
        const auto threshold = [&](const char* id, int& value, std::uint32_t maximum,
                                   std::uint32_t fast = 1, std::uint32_t minimum = 1) {
            auto input = static_cast<std::uint32_t>(value);
            if (ui->input_uint32(ui->user, StringView(id), &input, 1, fast) && input >= minimum && input <= maximum) {
                value = static_cast<int>(input);
                rulesChanged();
            }
        };
        auto& rules = c.releaseRules;
        if (toggle(c.labelLaborTop, rules.protectLaborTop, HelpSlot::laborTop))
            threshold("##release-labor-top-value", rules.laborTopN, 50);
        if (toggle(c.labelProtectLaborScore, rules.protectLaborScore, HelpSlot::laborScore))
            threshold("##release-labor-score-value", rules.minLaborScore, 999);
        if (toggle(c.labelProtectGoldGenes, rules.protectGoldGenes, HelpSlot::goldGenes))
            threshold("##release-gold-genes-value", rules.minNonInnateGoldGenes, 50);
        if (toggle(c.labelMountSpeed, rules.protectMountSpeed, HelpSlot::mountSpeed))
            threshold("##release-mount-speed-value", rules.minMountSpeed, 20000, 100);
        toggle(c.labelProtectStarters, rules.protectStarters, HelpSlot::starters);
        toggle(c.labelProtectEggExclusive, rules.protectEggExclusive, HelpSlot::eggExclusive);
        toggle(c.labelKeepOne, rules.keepOnePerSpecies, HelpSlot::keepOne);
        toggle(c.labelKeepFastest, rules.protectFastestPerMount, HelpSlot::keepFastest);
        if (!toggle(c.labelProtectSOrAbove, rules.protectSOrAbove, HelpSlot::sOrAbove)) {
            toggle(c.labelProtectSSDim, rules.protectSSDim, HelpSlot::ssDim);
            toggle(c.labelProtectDoubleS, rules.protectDoubleS, HelpSlot::doubleS);
        }
        toggle(c.labelProtectMatchedTalent, rules.protectMatchedLv3Talent, HelpSlot::matchedTalent);
        if (toggle(c.labelTalentRank, rules.limitMatchedTalent, HelpSlot::talentRank))
            threshold("##release-talent-rank", rules.matchedTalentLaborTopN, 50);
        if (toggle(c.labelMountCoefficient, rules.protectMountCoefficient, HelpSlot::mountCoefficient)) {
            if (ui->input_double) {
                auto percent = rules.minMountSpeedCoeff / 100.0;
                const auto label = c.text.Text("release.percent", "Minimum (%)") + "###release-mount-coefficient";
                if (ui->input_double(ui->user, StringView(label), &percent, 0.01, 1.0)) {
                    c.mountPercentInvalid = !(percent >= 1.0 && percent <= 200.0);
                    if (!c.mountPercentInvalid) {
                        const int coefficient = static_cast<int>(std::lround(percent * 100));
                        if (coefficient != rules.minMountSpeedCoeff) {
                            rules.minMountSpeedCoeff = coefficient;
                            rulesChanged();
                        }
                    }
                }
                if (c.mountPercentInvalid)
                    (ui->text_wrapped ? ui->text_wrapped : ui->text)(ui->user, StringView(
                        c.text.Text("release.percent_range", "Outside the 1% to 200% range. The last valid value applies.")));
            } else {
                const auto label = c.text.Text("release.percent_units", "Units of 0.01%") + "###release-mount-coefficient";
                threshold(label.c_str(), rules.minMountSpeedCoeff, 20000, 100, 100);
            }
        } else c.mountPercentInvalid = false;
        if (toggle(c.labelSafetyOnly, rules.safetyOnly, HelpSlot::safetyOnly))
            ui->text(ui->user, StringView(c.labelSafetyOnlyActive));
    }

    if (DrawHomeRules(c, ui, view)) rulesChanged();

    // The custom rules of the player.
    if (c.customRulesOpen && ui->begin_popup_modal && ui->end_popup) {
        int open = 1;
        SizeReleaseDialog(ui);
        if (ui->begin_popup_modal(ui->user, StringView(c.labelCustomRulesTitle), &open, 0)) {
            if (!ui->input_text || !ui->input_uint32 || !ui->checkbox || !ui->button) {
                if (ui->button && ui->button(ui->user, StringView(c.labelPreviewClose), 0.0f, 0.0f))
                    c.customRulesOpen = false;
            } else if (c.rulePickerKind != 0 && c.rulePickerRule >= 0 &&
                       static_cast<std::size_t>(c.rulePickerRule) < c.customRuleDrafts.size()) {
                auto& draft = c.customRuleDrafts[static_cast<std::size_t>(c.rulePickerRule)];
                std::vector<int>& selected = c.rulePickerKind == 1 ? draft.speciesIds :
                    c.rulePickerKind == 2 ? draft.talentIds : draft.geneIds;
                const auto& title = c.rulePickerKind == 1 ? c.labelRulePickerSpecies :
                    c.rulePickerKind == 2 ? c.labelRulePickerTalents : c.labelRulePickerGenes;
                ui->text(ui->user, StringView(title));
                if (c.rulePickerItems.empty()) {
                    ui->text(ui->user, StringView(c.labelRuleNoOptions));
                } else {
                    const bool child = ui->begin_child && ui->end_child;
                    if (child) ui->begin_child(ui->user, StringView("##rule-picker-list"), 0.0f, -64.0f, 0);
                    for (const auto& [itemId, name] : c.rulePickerItems) {
                        auto picked = std::find(selected.begin(), selected.end(), itemId) != selected.end() ? 1 : 0;
                        char itemLabel[256]{};
                        std::snprintf(itemLabel, sizeof(itemLabel), "%s##rule-pick-%d", name.c_str(), itemId);
                        if (ui->checkbox(ui->user, StringView(itemLabel), &picked)) {
                            const auto found = std::find(selected.begin(), selected.end(), itemId);
                            if (picked) {
                                if (found == selected.end()) selected.push_back(itemId);
                            } else if (found != selected.end()) {
                                selected.erase(found);
                            }
                        }
                    }
                    if (child) ui->end_child(ui->user);
                }
                if (ui->button(ui->user, StringView(c.labelRuleClear), 0.0f, 0.0f)) selected.clear();
                if (ui->same_line) ui->same_line(ui->user, 0.0f, 6.0f);
                if (ui->button(ui->user, StringView(c.labelRuleDone), 0.0f, 0.0f)) {
                    c.rulePickerKind = 0;
                    c.rulePickerRule = -1;
                }
            } else {
                const bool child = ui->begin_child && ui->end_child;
                if (child) ui->begin_child(ui->user, StringView("##rule-drafts"), 0.0f, -90.0f, 0);
                if (c.customRuleDrafts.empty()) ui->text(ui->user, StringView(c.labelRuleEmpty));
                if (!c.customRuleNotice.empty()) {
                    if (ui->text_wrapped) ui->text_wrapped(ui->user, StringView(c.customRuleNotice));
                    else ui->text(ui->user, StringView(c.customRuleNotice));
                }
                int removeIndex = -1;
                int copyIndex = -1;
                int moveUpIndex = -1;
                int moveDownIndex = -1;
                for (std::size_t index = 0; index < c.customRuleDrafts.size(); ++index) {
                    auto& draft = c.customRuleDrafts[index];
                    char id[64]{};
                    if (ui->separator) ui->separator(ui->user);
                    char enabledLabel[160]{};
                    std::snprintf(enabledLabel, sizeof(enabledLabel), "%s##rule-enabled-%zu",
                        c.labelRuleEnabled.c_str(), index);
                    auto enabled = draft.enabled;
                    if (ui->checkbox(ui->user, StringView(enabledLabel), &enabled)) draft.enabled = enabled;
                    if (ui->same_line) ui->same_line(ui->user, 0.0f, 6.0f);
                    ui->text(ui->user, StringView(c.labelRuleLabel));
                    if (ui->same_line) ui->same_line(ui->user, 0.0f, 6.0f);
                    std::snprintf(id, sizeof(id), "##rule-label-%zu", index);
                    ui->input_text(ui->user, StringView(id), draft.label, sizeof(draft.label), 0);
                    char copyLabel[160]{};
                    std::snprintf(copyLabel, sizeof(copyLabel), "%s##rule-copy-%zu",
                        c.labelCopyRule.c_str(), index);
                    if (ui->button(ui->user, StringView(copyLabel), 0.0f, 0.0f))
                        copyIndex = static_cast<int>(index);
                    if (ui->same_line) ui->same_line(ui->user, 0.0f, 6.0f);
                    char upLabel[160]{};
                    std::snprintf(upLabel, sizeof(upLabel), "%s##rule-up-%zu",
                        c.labelMoveUpRule.c_str(), index);
                    if (index == 0) {
                        if (ui->button_enabled) ui->button_enabled(ui->user, StringView(upLabel), 0.0f, 0.0f, 0);
                        else if (ui->button) ui->button(ui->user, StringView(upLabel), 0.0f, 0.0f);
                    } else if (ui->button(ui->user, StringView(upLabel), 0.0f, 0.0f)) {
                        moveUpIndex = static_cast<int>(index);
                    }
                    if (ui->same_line) ui->same_line(ui->user, 0.0f, 6.0f);
                    char downLabel[160]{};
                    std::snprintf(downLabel, sizeof(downLabel), "%s##rule-down-%zu",
                        c.labelMoveDownRule.c_str(), index);
                    if (index + 1 >= c.customRuleDrafts.size()) {
                        if (ui->button_enabled) ui->button_enabled(ui->user, StringView(downLabel), 0.0f, 0.0f, 0);
                        else if (ui->button) ui->button(ui->user, StringView(downLabel), 0.0f, 0.0f);
                    } else if (ui->button(ui->user, StringView(downLabel), 0.0f, 0.0f)) {
                        moveDownIndex = static_cast<int>(index);
                    }
                    if (ui->same_line) ui->same_line(ui->user, 0.0f, 6.0f);
                    char deleteLabel[160]{};
                    std::snprintf(deleteLabel, sizeof(deleteLabel), "%s##rule-delete-%zu",
                        c.labelDeleteRule.c_str(), index);
                    if (ui->button(ui->user, StringView(deleteLabel), 0.0f, 0.0f))
                        removeIndex = static_cast<int>(index);

                    const auto pickerButton = [&](const std::vector<int>& ids, int kind) {
                        char pickLabel[192]{};
                        const auto text = RuleChoiceText(c, ids);
                        std::snprintf(pickLabel, sizeof(pickLabel), "%s##rule-pick-button-%d-%zu",
                            text.c_str(), kind, index);
                        if (ui->button(ui->user, StringView(pickLabel), 0.0f, 0.0f)) {
                            c.rulePickerKind = kind;
                            c.rulePickerRule = static_cast<int>(index);
                            FillRulePicker(c, view);
                        }
                    };

                    ui->text(ui->user, StringView(c.labelRuleSpecies));
                    if (ui->same_line) ui->same_line(ui->user, 0.0f, 6.0f);
                    pickerButton(draft.speciesIds, 1);

                    ui->text(ui->user, StringView(c.labelRuleAptitude));
                    if (ui->same_line) ui->same_line(ui->user, 0.0f, 6.0f);
                    std::snprintf(id, sizeof(id), "##rule-aptitude-%zu", index);
                    if (ui->combo) {
                        std::array<CabbirdStringViewV1, 10> choices{};
                        for (std::size_t rank = 0; rank < choices.size(); ++rank)
                            choices[rank] = StringView(c.ruleAptitudeLabels[rank]);
                        std::size_t selected = std::min<std::uint32_t>(draft.minAptitude, 9);
                        if (ui->combo(ui->user, StringView(id), choices.data(), choices.size(), &selected))
                            draft.minAptitude = static_cast<std::uint32_t>(std::min<std::size_t>(selected, 9));
                    } else {
                        ui->input_uint32(ui->user, StringView(id), &draft.minAptitude, 1, 1);
                        draft.minAptitude = std::clamp<std::uint32_t>(draft.minAptitude, 0, 9);
                    }

                    ui->text(ui->user, StringView(c.labelRuleTalents));
                    if (ui->same_line) ui->same_line(ui->user, 0.0f, 6.0f);
                    pickerButton(draft.talentIds, 2);

                    ui->text(ui->user, StringView(c.labelRuleGenes));
                    if (ui->same_line) ui->same_line(ui->user, 0.0f, 6.0f);
                    pickerButton(draft.geneIds, 3);
                    if (!draft.geneIds.empty()) {
                        if (ui->same_line) ui->same_line(ui->user, 0.0f, 6.0f);
                        if (ui->combo) {
                            const CabbirdStringViewV1 choices[2]{
                                StringView(c.labelRuleGenesAll), StringView(c.labelRuleGenesAny)};
                            std::size_t selected = draft.genesAll ? 0 : 1;
                            char modeId[64]{};
                            std::snprintf(modeId, sizeof(modeId), "##rule-genes-mode-%zu", index);
                            if (ui->combo(ui->user, StringView(modeId), choices, 2, &selected))
                                draft.genesAll = selected == 0 ? 1 : 0;
                        } else {
                            auto all = draft.genesAll;
                            char modeLabel[160]{};
                            std::snprintf(modeLabel, sizeof(modeLabel), "%s##rule-genes-mode-%zu",
                                c.labelRuleGenesAll.c_str(), index);
                            if (ui->checkbox(ui->user, StringView(modeLabel), &all)) draft.genesAll = all;
                        }
                    }

                    ui->text(ui->user, StringView(c.labelRuleMinLabor));
                    if (ui->same_line) ui->same_line(ui->user, 0.0f, 6.0f);
                    std::snprintf(id, sizeof(id), "##rule-min-labor-%zu", index);
                    ui->input_uint32(ui->user, StringView(id), &draft.minLabor, 1, 1);
                    if (draft.speciesIds.empty() && draft.talentIds.empty() && draft.geneIds.empty() &&
                        draft.minAptitude == 0 && draft.minLabor == 0) {
                        if (ui->text_wrapped) ui->text_wrapped(ui->user, StringView(c.labelRuleEmptyHint));
                        else ui->text(ui->user, StringView(c.labelRuleEmptyHint));
                    }
                }
                if (removeIndex >= 0)
                    c.customRuleDrafts.erase(c.customRuleDrafts.begin() + removeIndex);
                else if (copyIndex >= 0 && c.customRuleDrafts.size() < 32)
                    c.customRuleDrafts.insert(c.customRuleDrafts.begin() + copyIndex + 1,
                        c.customRuleDrafts[static_cast<std::size_t>(copyIndex)]);
                else if (moveUpIndex > 0)
                    std::swap(c.customRuleDrafts[static_cast<std::size_t>(moveUpIndex)],
                        c.customRuleDrafts[static_cast<std::size_t>(moveUpIndex - 1)]);
                else if (moveDownIndex >= 0 && static_cast<std::size_t>(moveDownIndex + 1) < c.customRuleDrafts.size())
                    std::swap(c.customRuleDrafts[static_cast<std::size_t>(moveDownIndex)],
                        c.customRuleDrafts[static_cast<std::size_t>(moveDownIndex + 1)]);
                if (child) ui->end_child(ui->user);
                if (ui->separator) ui->separator(ui->user);
                if (c.customRuleDrafts.size() < 32) {
                    if (ui->button(ui->user, StringView(c.labelAddRule), 0.0f, 0.0f)) {
                        c.customRuleDrafts.emplace_back();
                        c.customRuleDrafts.back().enabled = 1;
                        c.customRuleDrafts.back().genesAll = 1;
                        c.customRuleNotice.clear();
                    }
                } else {
                    ui->text(ui->user, StringView(c.labelRuleLimit));
                }
                if (ui->button(ui->user, StringView(c.labelRuleApply), 0.0f, 0.0f)) {
                    ApplyRuleDrafts(c);
                    c.rulePickerKind = 0;
                    c.rulePickerRule = -1;
                    rulesChanged();
                    // Keep the window open when a notice was produced, so the
                    // player can read it and fill in the rule at once.
                    if (c.customRuleNotice.empty()) c.customRulesOpen = false;
                }
                if (ui->same_line) ui->same_line(ui->user, 0.0f, 6.0f);
                if (ui->button(ui->user, StringView(c.labelPreviewClose), 0.0f, 0.0f)) {
                    c.customRulesOpen = false;
                    c.rulePickerKind = 0;
                    c.rulePickerRule = -1;
                }
            }
            if (!c.customRulesOpen && ui->close_current_popup) ui->close_current_popup(ui->user);
            ui->end_popup(ui->user);
        }
        if (!open) {
            c.customRulesOpen = false;
            c.rulePickerKind = 0;
            c.rulePickerRule = -1;
        }
    }
}

void DrawRelease(Context& c, const CabbirdUiServiceV1* ui, bool protection = false) {
    const auto view = c.releaseView.load(std::memory_order_acquire);
    if (!view) return;
    const auto& stage = view->stage;
    float width = 520.0f, height = 460.0f;
    if (ui->get_window_size) ui->get_window_size(ui->user, &width, &height);
    const auto wrap = ui->text_wrapped ? ui->text_wrapped : ui->text;
    const auto groupButton = [&](const std::string& label, int index, int columns, bool selected) {
        if (ui->same_line && index % columns) ui->same_line(ui->user, 0.0f, 6.0f);
        const auto cell = (width - 54.0f) / static_cast<float>(columns) - 6.0f;
        return ui->button_selected(ui->user, StringView(label), cell, 0.0f, selected, 1) != 0;
    };

    const bool measure = ui->struct_size >= offsetof(CabbirdUiServiceV1, overlay_measure_text)
        + sizeof(ui->overlay_measure_text) && ui->overlay_measure_text;
    float glyph{}, em{};
    if (measure) ui->overlay_measure_text(ui->user, StringView("Ag"), 0, &glyph, &em);
    const auto labelWidth = [&](const std::string& value) {
        float size{}, line{};
        if (measure) ui->overlay_measure_text(ui->user, StringView(value), 0, &size, &line);
        return size;
    };
    const bool compact = width < (em > 0 ? 66 * em : 860.f);
    const auto lockDelay = [&] {
        if (ui->input_uint32) {
            // The pause is read by the batch on every step, so it may be
            // changed while the batch runs.
            auto delay = c.uiLockDelayMs;
            if (ui->set_next_item_width) ui->set_next_item_width(ui->user, width * 0.45f);
            if (ui->input_uint32(ui->user, StringView(c.labelLockDelay), &delay, 100, 1000)) {
                if (delay >= 300 && delay <= 10000) {
                    c.uiLockDelayMs = delay;
                    PublishAsk(c);
                }
            }
        }
    };
    if (protection) {
        lockDelay();
        DrawProtection(c, ui, *view, width, groupButton);
        return;
    }

    // The rows that are shown: the tier that is wanted and the name that is
    // searched for.  They are found again when the picture changes or when
    // the player asks for another list.
    const auto findVisible = [&c, &view]() {
        c.releaseVisible.clear();
        // The search is a buffer of its own, and it ends with a zero, for
        // the window must not make a string of it every frame.
        const std::string_view search(c.releaseSearch);
        for (std::size_t index = 0; index < view->rows.size(); ++index) {
            const auto& row = view->rows[index];
            if (c.releaseTierFilter == 4) {
                if (!row.starlit) continue;
            } else if (c.releaseTierFilter >= 0 && row.tier != c.releaseTierFilter) {
                continue;
            }
            if (c.releaseLockFilter == 1 && !row.locked) continue;
            if (c.releaseLockFilter == 2 && row.locked) continue;
            if (!search.empty() && row.name.find(search) == std::string::npos &&
                row.gameName.find(search) == std::string::npos &&
                row.boxName.find(search) == std::string::npos) continue;
            c.releaseVisible.push_back(index);
        }
        c.releaseVisibleGeneration = view->generation;
        c.releaseVisibleDirty = false;
    };
    if (c.releaseVisibleDirty || c.releaseVisibleGeneration != view->generation) {
        // The choice of the player is of the pets that are there.
        std::unordered_set<std::uint64_t> present;
        for (const auto& row : view->rows) present.insert(row.guid);
        for (auto it = c.releaseChosen.begin(); it != c.releaseChosen.end();) {
            if (present.count(*it) == 0) it = c.releaseChosen.erase(it);
            else ++it;
        }
        // The names of the pets that were to be given away are of a list
        // that is not there any more.
        c.unlockArmed = false;
        findVisible();
    }

    const bool canScan = stage != "scanning" && stage != "sending" && stage != "locking";
    if (ui->button_enabled ? ui->button_enabled(ui->user, StringView(c.labelScanPets), 0.0f, 0.0f, canScan)
                           : canScan && ui->button(ui->user, StringView(c.labelScanPets), 0.0f, 0.0f)) {
        c.unlockArmed = false;
        c.releaseChosen.clear();
        c.releasePage = 0;
        c.releaseScanRequested.store(true, std::memory_order_release);
    }
    if (!view->status.empty()) {
        if (ui->same_line && em > 0 && stage != "locking" &&
            labelWidth(c.labelScanPets) + labelWidth(view->status) + 3 * em < width - 56.f)
            ui->same_line(ui->user, 0, 8);
        wrap(ui->user, StringView(view->status));
    }
    if (c.releaseRules.safetyOnly) wrap(ui->user, StringView(c.labelSafetyOnlyActive));
    // Before the first scan there is nothing to select. Keep active batch
    // controls, warnings and the preview available while the view updates.
    if (view->rows.empty() && canScan && !c.unlockArmed && !c.releasePreview.open) return;
    if (stage == "locking") {
        if (ui->same_line) ui->same_line(ui->user, 0.0f, 6.0f);
        if (ui->button(ui->user, StringView(c.labelLockStop), 0.0f, 0.0f))
            c.lockStopRequested.store(true, std::memory_order_release);
    }
    if (!c.releaseRules.safetyOnly) {
        // Only the pets that may be given away are counted, for a pet of
        // the hard tier is not given away and the number of the button must
        // not be one that is bigger than what the button does.
        std::size_t marked = 0;
        std::size_t blocked = 0;
        for (const auto index : c.releaseVisible) {
            const auto& row = view->rows[index];
            if (c.releaseChosen.count(row.guid) == 0) continue;
            if (row.hardProtected) ++blocked;
            else ++marked;
        }
        // A list filtered by the lock is one to lock or unlock, and its
        // choice is never given away from there.
        const auto canRelease = marked != 0 && stage == "ready" && c.releaseLockFilter == 0 &&
            view->rulesVersion == c.releaseRulesWindowVersion;
        if (c.releaseLabelCount != marked) {
            c.releaseLabelCount = marked;
            const auto count = std::to_string(marked);
            const std::array<std::string_view, 1> arguments{count};
            c.releaseLabel = c.text.Format("action.release_selected", "Release ({0})", arguments);
        }
        // The word of the note about the pets that are left out is made once
        // and is kept, for the same reason.
        if (c.releaseBlockedCount != blocked) {
            c.releaseBlockedCount = blocked;
            if (blocked == 0) {
                c.releaseBlockedLabel.clear();
            } else {
                const auto count = std::to_string(blocked);
                const std::array<std::string_view, 1> arguments{count};
                c.releaseBlockedLabel = c.text.Format("release.warning.protected",
                    "{0} pets that are already kept are not given away", arguments);
            }
        }
        const auto& label = c.releaseLabel;
        const bool previewPressed = ui->button_enabled
            ? ui->button_enabled(ui->user, StringView(label), 0.0f, 0.0f, canRelease) != 0
            : canRelease && ui->button(ui->user, StringView(label), 0.0f, 0.0f);
        if (canRelease && previewPressed) {
            // The press opens the preview of the release; nothing is sent
            // until the player has read it and pressed the confirm button.
            auto& preview = c.releasePreview;
            preview = {};
            preview.viewGeneration = view->generation;
            preview.rulesVersion = view->rulesVersion;
            std::unordered_set<std::uint64_t> candidates;
            std::vector<const ReleaseRow*> chosenRows;
            for (const auto index : c.releaseVisible) {
                const auto& row = view->rows[index];
                if (c.releaseChosen.count(row.guid) == 0 || row.hardProtected) continue;
                candidates.insert(row.guid);
                chosenRows.push_back(&row);
            }
            preview.chosen = static_cast<int>(candidates.size());
            // The same rule the game domain will apply to the whole warehouse:
            // a species with a pet that is not chosen keeps it, and a species
            // whose every pet is chosen keeps its most capable chosen pet.
            std::unordered_set<std::uint64_t> keptByRule;
            if (c.releaseRules.keepOnePerSpecies) {
                std::unordered_set<int> hasStaying;
                for (const auto& row : view->rows)
                    if (candidates.count(row.guid) == 0) hasStaying.insert(row.petId);
                std::unordered_map<int, const ReleaseRow*> best;
                const auto better = [](const ReleaseRow& left, const ReleaseRow& right) {
                    if (left.petTalentId != right.petTalentId) return left.petTalentId > right.petTalentId;
                    if (left.grade != right.grade) return left.grade > right.grade;
                    return left.lv > right.lv;
                };
                for (const auto* row : chosenRows) {
                    if (hasStaying.count(row->petId)) continue;
                    auto [found, inserted] = best.emplace(row->petId, row);
                    if (!inserted && better(*row, *found->second)) found->second = row;
                }
                for (const auto& [id, row] : best) keptByRule.insert(row->guid);
                if (!keptByRule.empty()) {
                    const auto count = std::to_string(keptByRule.size());
                    const std::array<std::string_view, 1> values{count};
                    preview.keptText = c.text.Format("release.preview.kept",
                        "{0} pets stay: one of every species is kept", values);
                }
            }
            std::map<int, std::pair<int, int>> speciesCounts;
            std::map<int, std::string> speciesNames;
            for (const auto& row : view->rows) {
                ++speciesCounts[row.petId].second;
                if (speciesNames.find(row.petId) == speciesNames.end()) speciesNames[row.petId] = row.name;
            }
            int valuable = 0;
            std::string valuableNames;
            std::string petsText;
            for (const auto* row : chosenRows) {
                if (keptByRule.count(row->guid)) continue;
                preview.guids.push_back(row->guid);
                preview.names.push_back(row->name);
                ++speciesCounts[row->petId].first;
                if (row->tier == 1) {
                    ++valuable;
                    if (!valuableNames.empty()) valuableNames += ", ";
                    valuableNames += row->name;
                }
                if (!petsText.empty()) petsText += "\n";
                petsText += row->name + "  [" + row->tierText + "]";
            }
            preview.count = static_cast<int>(preview.guids.size());
            preview.valuable = valuable;
            {
                const auto count = std::to_string(preview.count);
                const std::array<std::string_view, 1> values{count};
                preview.summary = c.text.Format("release.preview.summary",
                    "{0} pets will be given away", values);
            }
            if (valuable) {
                const auto count = std::to_string(valuable);
                const std::array<std::string_view, 1> values{count};
                preview.valuableText = c.text.Format("release.preview.valuable",
                    "{0} of them are recommended to keep", values);
                preview.valuableNames = std::move(valuableNames);
            }
            for (const auto& [id, counts] : speciesCounts) {
                if (counts.first == 0) continue;
                const auto released = std::to_string(counts.first);
                const auto remaining = std::to_string(counts.second - counts.first);
                const std::array<std::string_view, 3> values{speciesNames[id], released, remaining};
                if (!preview.speciesText.empty()) preview.speciesText += "\n";
                preview.speciesText += c.text.Format("release.preview.species_line",
                    "{0}: give away {1}, remain {2}", values);
            }
            preview.petsText = std::move(petsText);
            preview.open = true;
            c.unlockArmed = false;
            if (ui->open_popup) ui->open_popup(ui->user, StringView(c.labelPreviewTitle));
        }
    }

    // The lock of the chosen pets.  A lock asks once, for it only keeps a
    // pet; an unlock asks twice, for it takes that away.
    //
    // The buttons are drawn whether they can be pressed or not, so the list
    // below does not move when the first pet is chosen.
    if (!view->rows.empty()) {
        std::size_t toLock = 0;
        std::size_t toUnlock = 0;
        std::size_t keep = 0;
        bool armedChoice = true;
        for (const auto index : c.releaseVisible) {
            const auto& row = view->rows[index];
            if (c.releaseChosen.count(row.guid) == 0) continue;
            if (!row.locked) {
                ++toLock;
                continue;
            }
            ++toUnlock;
            if (row.keepIfUnlocked) ++keep;
            if (c.unlockArmedGuids.count(row.guid) == 0) armedChoice = false;
        }
        const auto ready = stage == "ready" && view->rulesVersion == c.releaseRulesWindowVersion;
        // The second press must unlock what the player sees and not what the
        // player saw when the button was armed.
        if (c.unlockArmed && (!ready || !armedChoice || toUnlock != c.unlockArmedGuids.size()))
            c.unlockArmed = false;
        if (c.lockLabelCount != toLock) {
            c.lockLabelCount = toLock;
            const auto count = std::to_string(toLock);
            const std::array<std::string_view, 1> arguments{count};
            c.lockLabel = c.text.Format("lock.action.lock", "Lock ({0})", arguments);
        }
        if (c.unlockLabelCount != toUnlock || c.unlockLabelArmed != c.unlockArmed) {
            c.unlockLabelCount = toUnlock;
            c.unlockLabelArmed = c.unlockArmed;
            const auto count = std::to_string(toUnlock);
            const std::array<std::string_view, 1> arguments{count};
            c.unlockLabel = c.unlockArmed
                ? c.text.Format("lock.action.unlock_confirm", "Confirm the unlock ({0})", arguments)
                : c.text.Format("lock.action.unlock", "Unlock ({0})", arguments);
        }
        const auto send = [&](bool lock) {
            auto request = std::make_shared<LockRequest>();
            request->viewGeneration = view->generation;
            request->rulesVersion = view->rulesVersion;
            request->lock = lock;
            for (const auto index : c.releaseVisible) {
                const auto& row = view->rows[index];
                if (c.releaseChosen.count(row.guid) != 0 && row.locked != lock)
                    request->guids.push_back(row.guid);
            }
            c.lockRequest.store(std::move(request), std::memory_order_release);
            // The pets are done with once they are sent, and the choice is
            // not left behind for a release that the player did not mean.
            c.releaseChosen.clear();
            c.unlockArmed = false;
        };
        const auto button = [&](const std::string& label, bool enabled) {
            if (ui->button_enabled) return ui->button_enabled(ui->user, StringView(label), 0.0f, 0.0f, enabled) != 0;
            return enabled && ui->button(ui->user, StringView(label), 0.0f, 0.0f) != 0;
        };
        const bool fitActions = em > 0
            ? labelWidth(c.releaseLabel) + labelWidth(c.lockLabel) + labelWidth(c.unlockLabel) + 6 * em < width - 48.f
            : width >= 520;
        if (ui->same_line && fitActions && !c.releaseRules.safetyOnly)
            ui->same_line(ui->user, 0.0f, 6.0f);
        if (button(c.lockLabel, ready && toLock != 0)) send(true);
        if (ui->same_line) ui->same_line(ui->user, 0.0f, 6.0f);
        if (button(c.unlockLabel, ready && toUnlock != 0)) {
            if (c.unlockArmed) {
                send(false);
            } else {
                // The pets are named once, on the press, and are kept.
                c.unlockArmed = true;
                c.unlockArmedGuids.clear();
                c.unlockNamesText.clear();
                for (const auto index : c.releaseVisible) {
                    const auto& row = view->rows[index];
                    if (c.releaseChosen.count(row.guid) == 0 || !row.locked) continue;
                    c.unlockArmedGuids.insert(row.guid);
                    if (!c.unlockNamesText.empty()) c.unlockNamesText += ", ";
                    c.unlockNamesText += row.name;
                }
            }
        }
        if (!c.releaseRules.safetyOnly && c.releaseLockFilter == 0 && !c.releaseBlockedLabel.empty())
            wrap(ui->user, StringView(c.releaseBlockedLabel));
        if (!compact || stage == "locking") lockDelay();
        if (c.unlockArmed) {
            wrap(ui->user, StringView(c.labelUnlockWarning));
            if (c.unlockKeepCount != keep) {
                c.unlockKeepCount = keep;
                c.unlockKeepLabel.clear();
                if (keep != 0) {
                    const auto count = std::to_string(keep);
                    const std::array<std::string_view, 1> arguments{count};
                    c.unlockKeepLabel = c.text.Format("lock.warning.keep",
                        "{0} of them are worth keeping without the lock", arguments);
                }
            }
            if (!c.unlockKeepLabel.empty()) wrap(ui->user, StringView(c.unlockKeepLabel));
            if (ui->text_wrapped) ui->text_wrapped(ui->user, StringView(c.unlockNamesText));
            else ui->text(ui->user, StringView(c.unlockNamesText));
            if (ui->same_line) ui->same_line(ui->user, 0.0f, 6.0f);
            if (ui->button(ui->user, StringView(c.labelUnlockCancel), 0.0f, 0.0f)) c.unlockArmed = false;
        }
    }

    // The filter of the list: the tier, the lock, and the name.
    {
        int filter = c.releaseTierFilter;
        int lockFilter = c.releaseLockFilter;
        bool changed = false;
        const bool picker = ui->struct_size >= offsetof(CabbirdUiServiceV1, combo) + sizeof(ui->combo) && ui->combo;
        const bool canHover = ui->struct_size >= offsetof(CabbirdUiServiceV1, item_hover_fraction) +
            sizeof(ui->item_hover_fraction) && ui->item_hover_fraction;
        const HelpEntry* hovered{};
        if (picker && compact) {
            std::array<CabbirdStringViewV1, 6> groups{};
            std::array<CabbirdStringViewV1, 3> locks{};
            for (std::size_t i = 0; i < groups.size(); ++i) groups[i] = StringView(view->filterLabels[i]);
            auto slot = static_cast<std::size_t>(filter + 1);
            auto state = static_cast<std::size_t>(lockFilter);
            // In a small window the two current values are self-describing
            // (for example "Safe 12" and "Unlocked 8"). Keep them beside
            // each other only if the longest option also fits.
            const float fieldWidth = (width - 62.f) * .5f;
            const auto fits = [&](const std::string& option) {
                return labelWidth(option) + 3 * em <= fieldWidth;
            };
            const bool pair = em > 0 && ui->set_next_item_width && ui->same_line &&
                std::ranges::all_of(view->filterLabels, fits) && std::ranges::all_of(view->lockFilterLabels[slot], fits);
            const auto groupLabel = pair ? "###release-group" : c.text.Text("release.group", "Category") + "###release-group";
            const auto lockLabel = pair ? "###release-lock" : c.text.Text("release.lock_filter", "Lock status") + "###release-lock";
            if (pair) ui->set_next_item_width(ui->user, fieldWidth);
            if (ui->combo(ui->user, StringView(groupLabel), groups.data(), groups.size(), &slot)) {
                filter = static_cast<int>(slot) - 1;
                changed = true;
            }
            float fraction{};
            if (canHover && ui->item_hover_fraction(ui->user, &fraction))
                hovered = &c.helps[static_cast<std::size_t>(HelpSlot::filterAll) + slot];
            for (std::size_t i = 0; i < locks.size(); ++i) locks[i] = StringView(view->lockFilterLabels[slot][i]);
            if (pair) {
                ui->same_line(ui->user, 0, 6);
                ui->set_next_item_width(ui->user, fieldWidth);
            }
            if (ui->combo(ui->user, StringView(lockLabel), locks.data(), locks.size(), &state)) {
                lockFilter = static_cast<int>(state);
                changed = true;
            }
        } else if (ui->button_selected) {
            const int columns = width >= 860 ? 6 : width >= 490 ? 3 : 2;
            for (int slot = 0; slot < 6; ++slot) {
                const int value = slot - 1;
                if (groupButton(view->filterLabels[slot], slot, columns, filter == value) && filter != value) {
                    filter = value;
                    changed = true;
                }
                float fraction{};
                if (canHover && ui->item_hover_fraction(ui->user, &fraction))
                    hovered = &c.helps[static_cast<std::size_t>(HelpSlot::filterAll) + slot];
            }
            for (int value = 0; value < 3; ++value) {
                if (groupButton(view->lockFilterLabels[filter + 1][value], value, 3, lockFilter == value) &&
                    lockFilter != value) {
                    lockFilter = value;
                    changed = true;
                }
            }
        }
        if (hovered) wrap(ui->user, StringView(hovered->text));
        // The button that chooses every pet of the list that is shown, and
        // the one that takes the choice away again.
        //
        // The all-tiers view offers only safe pets for bulk selection. Other
        // tiers require an explicit filter or individual choices.  A list
        // filtered by the lock is one to lock or unlock, and every pet of it
        // is offered: the release still leaves out the hard tier.
        const auto offer = [&c](const ReleaseRow& row) {
            if (c.releaseLockFilter != 0) return true;
            return !row.hardProtected && (c.releaseTierFilter >= 0 || row.tier == 3);
        };
        if (ui->button) {
            std::size_t offered = 0;
            std::size_t picked = 0;
            for (const auto index : c.releaseVisible) {
                const auto& row = view->rows[index];
                if (!offer(row)) continue;
                ++offered;
                if (c.releaseChosen.count(row.guid) != 0) ++picked;
            }
            const auto every = offered != 0 && picked == offered;
            const auto kind = c.releaseLockFilter == 0 && c.releaseTierFilter < 0 ? 0 : 1;
            // The word of the button is made once and is kept, for the making
            // of a word is an allocation and the window must not allocate.
            if (c.selectAllCount != offered || c.selectAllEvery != every || c.selectAllKind != kind) {
                c.selectAllCount = offered;
                c.selectAllEvery = every;
                c.selectAllKind = kind;
                const auto count = std::to_string(offered);
                const std::array<std::string_view, 1> countView{count};
                c.selectAllLabel = every
                    ? c.text.Format("release.clear_all", "Clear the choice ({0})", countView)
                    : kind == 0
                        ? c.text.Format("release.select_safe", "Choose safe pets ({0})", countView)
                        : c.text.Format("release.select_all", "Choose every one ({0})", countView);
            }
            const auto& label = c.selectAllLabel;
            if (offered != 0) {
                if (ui->button(ui->user, StringView(label), 0.0f, 0.0f)) {
                    for (const auto index : c.releaseVisible) {
                        const auto& row = view->rows[index];
                        if (every) {
                            c.releaseChosen.erase(row.guid);
                            continue;
                        }
                        // The button chooses every pet that is offered.
                        if (!offer(row)) continue;
                        c.releaseChosen.insert(row.guid);
                    }
                    // The choice is not the one that was armed, for it is a
                    // different one now.
                    c.unlockArmed = false;
                }
            }
        }
        if (ui->input_text) {
            char buffer[sizeof(c.releaseSearch)]{};
            std::memcpy(buffer, c.releaseSearch, sizeof(buffer));
            if (ui->set_next_item_width) ui->set_next_item_width(ui->user, width * 0.45f);
            if (ui->input_text(ui->user, StringView(c.labelSearch),
                    buffer, sizeof(buffer), 0)) {
                const auto search = SearchText(buffer);
                std::memcpy(c.releaseSearch, search.c_str(), search.size() + 1);
                changed = true;
            }
        }
        if (changed) {
            c.releaseTierFilter = filter;
            c.releasePage = 0;
            // A choice made to lock is not carried into a list to release,
            // nor the other way round.
            if (lockFilter != c.releaseLockFilter) c.releaseChosen.clear();
            c.releasePreview.open = false;
            c.releaseLockFilter = lockFilter;
            PublishAsk(c);
            c.releaseVisibleDirty = true;
            // The list is another one, and so is the choice that was armed.
            c.unlockArmed = false;
            findVisible();
        }
    }

    // Only drawing is paged. Selecting all, evaluating protection, and previewing
    // still operate on every matching pet, including those on other pages.
    constexpr std::size_t rowsPerPage = 24;
    const auto count = c.releaseVisible.size();
    const auto pages = (count + rowsPerPage - 1) / rowsPerPage;
    c.releasePage = pages ? std::min(c.releasePage, pages - 1) : 0;
    if (pages > 1) {
        const auto step = [&](const std::string& label, bool enabled) {
            return ui->button_enabled
                ? ui->button_enabled(ui->user, StringView(label), 0, 0, enabled) != 0 && enabled
                : enabled && ui->button(ui->user, StringView(label), 0, 0);
        };
        if (step(c.pageBack, c.releasePage > 0)) --c.releasePage;
        if (ui->same_line) ui->same_line(ui->user, 0, 6);
        if (step(c.pageNext, c.releasePage + 1 < pages)) ++c.releasePage;
        if (ui->input_uint32) {
            if (ui->same_line) ui->same_line(ui->user, 0, 6);
            if (ui->set_next_item_width) ui->set_next_item_width(ui->user, 60);
            auto page = static_cast<std::uint32_t>(c.releasePage + 1);
            const auto label = compact ? "/ " + std::to_string(pages) + "###release-page" : c.pageJump;
            if (ui->input_uint32(ui->user, StringView(label), &page, 0, 0)
                    && page > 0 && page <= pages) c.releasePage = page - 1;
        }
        if (!compact || !ui->input_uint32) {
            if (ui->same_line && width >= 420) ui->same_line(ui->user, 0, 6);
            wrap(ui->user, StringView(std::to_string(c.releasePage + 1) + " / " + std::to_string(pages)));
        }
    } else if (!count && !view->rows.empty()) {
        wrap(ui->user, StringView(c.noMatches));
    }
    // A clipped list must not suppress the confirmation dialog below it.
    const auto drawRows = [&] {
        // This list is the last inline child of the page. Confirmation is modal.
        const bool child = ui->begin_child && ui->end_child;
        if (child && !cabbird::plugins::BeginResponsiveList(ui, "kibo-release-list", 0)) {
            ui->end_child(ui->user);
            return;
        }
        const bool wide = width >= 900 && ui->begin_table && ui->table_next_row &&
            ui->table_next_column && ui->end_table;
        const bool table = wide && ui->begin_table(ui->user, StringView("kibo-release-grid"), 8,
            CABBIRD_UI_TABLE_V1_SIZING_STRETCH_PROP, 0, 0);
        if (table) {
            ui->table_next_row(ui->user);
            ui->table_next_column(ui->user);
            for (const auto& label : c.columnLabels) {
                ui->table_next_column(ui->user);
                wrap(ui->user, StringView(label));
            }
        }
        const bool locateEnabled = stage != "sending" && stage != "locking" && stage != "scanning";
        const auto locate = [&](const ReleaseRow& row) {
            const auto label = StringView(row.locateLabel);
            const bool clicked = ui->button_enabled
                ? ui->button_enabled(ui->user, label, 0.0f, 0.0f, locateEnabled) != 0
                : locateEnabled && ui->button && ui->button(ui->user, label, 0.0f, 0.0f) != 0;
            if (clicked && locateEnabled) {
                c.unlockArmed = false;
                c.releasePreview.open = false;
                c.releaseLocateRequest.store(row.guid, std::memory_order_release);
            }
        };
        const auto first = c.releasePage * rowsPerPage;
        const auto last = std::min(count, first + rowsPerPage);
        if (table || !wide) for (auto i = first; i < last; ++i) {
            const auto& row = view->rows[c.releaseVisible[i]];
            if (table) {
                ui->table_next_row(ui->user);
                ui->table_next_column(ui->user);
            } else if (ui->separator) ui->separator(ui->user);
            int picked = c.releaseChosen.count(row.guid) != 0;
            if (ui->checkbox && ui->checkbox(ui->user, StringView(row.checkName), &picked)) {
                if (picked) c.releaseChosen.insert(row.guid);
                else c.releaseChosen.erase(row.guid);
                c.unlockArmed = false;
                c.releasePreview.open = false;
            }
            if (!table) {
                if (ui->same_line && ui->checkbox) ui->same_line(ui->user, 0.0f, 6.0f);
                locate(row);
                if (!row.boxName.empty()) {
                    if (ui->same_line) ui->same_line(ui->user, 0.0f, 6.0f);
                    wrap(ui->user, StringView(row.boxName));
                }
            }
            for (const auto* cell : {&row.name, &row.gradeText, &row.lockText, &row.tierText, &row.laborText}) {
                if (table) ui->table_next_column(ui->user);
                else if (cell->empty() || (cell == &row.laborText && *cell == "-")) continue;
                else if ((cell == &row.gradeText || cell == &row.lockText) && ui->same_line)
                    ui->same_line(ui->user, 0.0f, 6.0f);
                wrap(ui->user, StringView(*cell));
            }
            if (table) ui->table_next_column(ui->user);
            const auto swatch = row.starColor
                ? c.starSwatches[static_cast<std::size_t>(row.starColor - 1)] : CabbirdGenerationHandleV1{};
            if (swatch.id && Succeeded(c.textures->draw(c.textures->user, swatch, static_cast<float>(kSwatchWidth),
                    static_cast<float>(kSwatchHeight), 0xffffffffu)) && ui->same_line)
                ui->same_line(ui->user, 0.0f, 4.0f);
            wrap(ui->user, StringView(row.reasons));
            if (table) {
                ui->table_next_column(ui->user);
                locate(row);
            }
        }
        if (table) ui->end_table(ui->user);
        if (child) ui->end_child(ui->user);
    };
    if (!c.releaseVisible.empty()) drawRows();

    // The preview of a release: the player reads what will be given away
    // before the button to release may be pressed.
    if (c.releasePreview.open && ui->begin_popup_modal && ui->end_popup) {
        auto& preview = c.releasePreview;
        int open = 1;
        SizeReleaseDialog(ui);
        if (ui->begin_popup_modal(ui->user, StringView(c.labelPreviewTitle), &open, 0)) {
            const bool stale = view->generation != preview.viewGeneration ||
                view->rulesVersion != preview.rulesVersion ||
                c.releaseRulesWindowVersion != preview.rulesVersion || stage != "ready";
            if (stale) {
                if (ui->text_wrapped) ui->text_wrapped(ui->user, StringView(c.labelPreviewStale));
                else ui->text(ui->user, StringView(c.labelPreviewStale));
                if (ui->button && ui->button(ui->user, StringView(c.labelPreviewClose), 0.0f, 0.0f)) {
                    preview.open = false;
                }
            } else {
                wrap(ui->user, StringView(preview.summary));
                const bool child = ui->begin_child && ui->end_child;
                if (child) ui->begin_child(ui->user, StringView("##release-details"), 0.0f, -104.0f, 0);
                if (!preview.keptText.empty()) wrap(ui->user, StringView(preview.keptText));
                if (preview.count == 0) wrap(ui->user, StringView(c.labelPreviewEmpty));
                if (!preview.valuableText.empty()) {
                    wrap(ui->user, StringView(preview.valuableText));
                    if (ui->text_wrapped) ui->text_wrapped(ui->user, StringView(preview.valuableNames));
                    else ui->text(ui->user, StringView(preview.valuableNames));
                }
                if (!preview.speciesText.empty()) {
                    if (ui->separator) ui->separator(ui->user);
                    ui->text(ui->user, StringView(c.labelPreviewSpeciesHeader));
                    if (ui->text_wrapped) ui->text_wrapped(ui->user, StringView(preview.speciesText));
                    else ui->text(ui->user, StringView(preview.speciesText));
                }
                if (!preview.petsText.empty()) {
                    if (ui->separator) ui->separator(ui->user);
                    ui->text(ui->user, StringView(c.labelPreviewPetsHeader));
                    if (ui->text_wrapped) ui->text_wrapped(ui->user, StringView(preview.petsText));
                    else ui->text(ui->user, StringView(preview.petsText));
                }
                if (child) ui->end_child(ui->user);
                if (preview.count) wrap(ui->user, StringView(c.labelWarning));
                const bool ready = preview.count > 0;
                const auto send = [&](bool dryRun) {
                    auto request = std::make_shared<ReleaseRequest>();
                    request->viewGeneration = preview.viewGeneration;
                    request->rulesVersion = preview.rulesVersion;
                    request->guids = preview.guids;
                    request->kept = preview.chosen - preview.count;
                    request->names = preview.names;
                    request->dryRun = dryRun;
                    c.releaseRequest.store(std::move(request), std::memory_order_release);
                    if (!dryRun) c.releaseChosen.clear();
                    preview.open = false;
                };
                if (ui->button) {
                    const bool confirm = ui->button_enabled
                        ? ui->button_enabled(ui->user, StringView(c.labelPreviewConfirm), 0.0f, 0.0f, ready ? 1 : 0) != 0
                        : ready && ui->button(ui->user, StringView(c.labelPreviewConfirm), 0.0f, 0.0f) != 0;
                    if (confirm) send(false);
                    if (ui->button_enabled && ui->same_line) ui->same_line(ui->user, 0.0f, 6.0f);
                    const bool dry = ui->button_enabled
                        ? ui->button_enabled(ui->user, StringView(c.labelPreviewDryRun), 0.0f, 0.0f, preview.count > 0 ? 1 : 0) != 0
                        : preview.count > 0 && ui->button(ui->user, StringView(c.labelPreviewDryRun), 0.0f, 0.0f) != 0;
                    if (dry) send(true);
                    if (ui->button_enabled && ui->same_line) ui->same_line(ui->user, 0.0f, 6.0f);
                    if (ui->button(ui->user, StringView(c.labelPreviewClose), 0.0f, 0.0f)) {
                        preview.open = false;
                    }
                }
            }
            if (!preview.open && ui->close_current_popup) ui->close_current_popup(ui->user);
            ui->end_popup(ui->user);
        }
        if (!open) {
            preview.open = false;
        }
    }


}

// The native export keeps the existing JSON format and Worker write queue.
CabbirdStatusV1 ExportStep(void* user, const CabbirdIl2CppApiV2* api) noexcept {
    auto& c = *static_cast<Context*>(user);
    try {
        c.lastAttempt = GetTickCount64();
        if (c.stateDirectory.empty()) {
            c.report.stage = "failed";
            c.report.error = c.text.Text("export.directory", "Export directory unavailable. Check the path and permissions");
            c.step = 4;
            return Success();
        }
        NativeRuntime runtime(*api, &c.runtimeMetadata);
        inventory::Data data(runtime);
        c.report.stage = "exporting";
        c.report.step = c.step == 0 ? "inventory.json" : "pets.json";
        if (c.step == 0) {
            auto document = inventory::Inventory(runtime, data);
            c.report.uid = document.at("player_uid").get<std::string>();
            if (c.report.warehouse && c.report.warehouse->owner != c.report.uid) c.report.warehouse.reset();
            c.report.goods = std::to_string(document.at("item_count").get<std::size_t>());
            if (WriteExport(c, c.report.uid, "inventory.json", std::move(document))) c.step = 5;
            else throw std::runtime_error("Inventory export could not be queued");
            return Success();
        }
        if (c.step == 1) { c.exportData.Begin(runtime, data); c.step = 2; return Success(); }
        if (c.step == 2) {
            if (c.exportData.Batch(runtime, data)) c.step = 3;
            return Success();
        }
        auto document = c.exportData.Finish(runtime, data);
        c.exportData.Clear();
        if (document.at("player_uid") != c.report.uid) {
            c.report.warehouse.reset();
            throw std::runtime_error("Account changed between inventory and pet export");
        }
        c.report.pets = std::to_string(document.at("total_pets").get<std::size_t>());
        c.report.species = std::to_string(document.at("unique_species").get<std::size_t>());
        if (WriteExport(c, c.report.uid, "pets.json", std::move(document))) c.step = 5;
        else throw std::runtime_error("Pet export could not be queued");
    } catch (const std::exception& e) {
        c.report.stage = "failed";
        const std::string_view reason(e.what());
        const bool loading = reason == "Player is not active" || reason == "Inventory is not active" ||
            reason == "Game scripting values are not ready" || reason == "Game scripting environment is unavailable";
        if (loading) c.report.error = c.text.Text("export.loading", "Wait for game data to load and retry");
        else if (!c.step) c.report.error = c.text.Text("export.read_goods", "Could not read item data. Retry the export");
        else c.report.error = c.text.Text("export.read_pets", "Could not read pet data. Retry the export");
        c.step = 4; c.exportData.Clear();
        c.core->log(c.core->user, CABBIRD_CORE_LOG_LEVEL_V1_WARNING,
            StringView(std::string("KiboReleaseSuite: native export failed: ") + e.what()));
    } catch (...) {
        c.report.stage = "failed";
        c.report.error = c.text.Text("export.error.unexpected", "Unexpected export failure");
        c.step = 4; c.exportData.Clear();
    }
    return Success();
}

CabbirdStatusV1 CABBIRD_CALL CleanupRuntime(void* raw, const CabbirdIl2CppApiV2* api) noexcept {
    try {
        auto& c = *static_cast<Context*>(raw);
        NativeRuntime runtime(*api, &c.runtimeMetadata);
        c.nativeRelease.Reset(runtime);
        c.lockBatch.Reset(runtime);
        c.exportData.Clear(); c.scanData.Clear(); c.scanActive = false;
        return Success();
    } catch (...) { return {CABBIRD_STATUS_V1_FAILED, 0, {}}; }
}

CabbirdStatusV1 CABBIRD_CALL Cleanup(void* raw) noexcept {
    try {
        auto& c = *static_cast<Context*>(raw);
        c.running.store(false, std::memory_order_release);
        return c.il2cpp->with_runtime_v2(c.il2cpp->user, CleanupRuntime, &c);
    } catch (...) { return {CABBIRD_STATUS_V1_FAILED, 0, {}}; }
}

CabbirdStatusV1 Load(const CabbirdHostApiV1* host, void** output) noexcept {
    if (!host || !output) return {CABBIRD_STATUS_V1_INVALID_ARGUMENT, 0, {nullptr, 0}};
    *output = nullptr;
    try {
        auto c = std::make_unique<Context>(host);
        c->core = Host(host).Query<CabbirdCoreServiceV1>(CABBIRD_CORE_SERVICE_V1_ID).get();
        std::filesystem::path package;
        auto check = cabbird::plugins::CheckSuitePackages(c->core, {"KiboRelease", "HomeInventory"}, package);
        if (!Succeeded(check)) return check;
        c->il2cpp = Host(host).Query<CabbirdIl2CppServiceV2>(CABBIRD_IL2CPP_SERVICE_V1_ID, 2).get();
        c->windows = Host(host).Query<CabbirdWindowServiceV1>(CABBIRD_WINDOW_SERVICE_V1_ID).get();
        c->config = Host(host).Query<CabbirdConfigServiceV1>(CABBIRD_CONFIG_SERVICE_V1_ID).get();
        c->state = Host(host).Query<CabbirdPluginStateServiceV1>(CABBIRD_PLUGIN_STATE_SERVICE_V1_ID).get();
        c->scheduler = Host(host).Query<CabbirdSchedulerServiceV1>(
            CABBIRD_SCHEDULER_SERVICE_V1_ID, CABBIRD_SCHEDULER_SERVICE_V1_VERSION).get();
        c->lifecycle = Host(host).Query<CabbirdGameLifecycleServiceV1>(CABBIRD_GAME_LIFECYCLE_SERVICE_V1_ID).get();
        // The pictures are a help and not a need: without them the colour
        // is named only.
        const auto* textures = Host(host).Query<CabbirdTextureServiceV1>(CABBIRD_TEXTURE_SERVICE_V1_ID).get();
        if (textures && textures->request && textures->release && textures->draw) c->textures = textures;
        if (!c->core || !c->core->log || !c->il2cpp || !c->il2cpp->with_runtime_v2 ||
            !c->windows || !c->windows->register_window ||
            !c->windows->release_window || !c->windows->begin || !c->windows->end || !c->config ||
            !c->config->register_schema || !c->config->read || !c->config->write_atomic ||
            !c->scheduler || !c->scheduler->schedule || !c->lifecycle ||
            !c->lifecycle->register_stop_cleanup || !c->lifecycle->unregister_stop_cleanup) {
            return {CABBIRD_STATUS_V1_UNAVAILABLE, 0, {nullptr, 0}};
        }
        c->saves.Bind(host, c->config, kConfig, 1);
        // The schema of the settings of the plugin.
        CabbirdGenerationHandleV1 schema{};
        const auto registered = c->config->register_schema(c->config->user, StringView(kConfig), 1,
                                                           {reinterpret_cast<const std::uint8_t*>(
                                                                kConfigSchema),
                                                            std::strlen(kConfigSchema)},
                                                           &schema);
        if (!Succeeded(registered)) return {CABBIRD_STATUS_V1_UNAVAILABLE, 0, {nullptr, 0}};
        // The settings of the plugin, as they were left the last time.
        {
            std::size_t size{};
            std::uint32_t version{};
            const auto asked = c->config->read(c->config->user, StringView(kConfig), &version, {}, &size);
            if ((Succeeded(asked) || asked.code == CABBIRD_STATUS_V1_BUFFER_TOO_SMALL) && size > 0 &&
                size <= 65536 && version == 1) {
                std::vector<std::uint8_t> bytes(size);
                const auto reading = c->config->read(c->config->user, StringView(kConfig), &version,
                                                     {bytes.data(), bytes.size()}, &size);
                if (Succeeded(reading) && version == 1 && size <= bytes.size())
                    c->settings.from_json(std::string(reinterpret_cast<const char*>(bytes.data()), size));
                // The rules of the release assistant are a part of the
                // settings, and they are given back to the rules.
                if (!c->settings.release.empty())
                    c->releaseConfig.from_json(c->settings.release);
                // The window shows the rules and tells the game domain what
                // the player left, so it starts with the same ones.
                c->releaseRules = c->releaseConfig;
            }
        }
        // The values that the window shows are the ones that were left.
        c->uiAutoRefresh = c->settings.autoRefresh;
        c->uiRefreshSeconds = c->settings.refreshSeconds;
        c->uiLockDelayMs = c->settings.lockDelayMs;
        c->uiNameLanguage = c->settings.nameLanguage;
        c->releaseTierFilter = c->settings.filters.tier;
        c->releaseLockFilter = c->settings.filters.lock;
        std::memcpy(c->releaseSearch, c->settings.filters.search.c_str(), c->settings.filters.search.size() + 1);
        c->releaseNameLanguage = c->settings.nameLanguage;
        // The names of the tables of the game in Chinese, beside the plugin.
        {
            const auto path = package / "assets" / "names.json";
            c->factorNames = ::homeinventory::owned::LoadNames(path.parent_path() / "pet_dna.json");
            if (!c->names.Load(path))
                c->core->log(c->core->user, CABBIRD_CORE_LOG_LEVEL_V1_WARNING,
                    StringView("KiboReleaseSuite: the name table could not be read; the names of the game are shown"));
        }
        // The directory the files of the export are written into.
        if (c->state && c->state->directory) {
            std::vector<char> buffer(4096);
            size_t size = buffer.size();
            const auto status = c->state->directory(c->state->user, buffer.data(), &size);
            if (status.code == CABBIRD_STATUS_V1_OK && size > 0 && size < buffer.size()) {
                std::string text(buffer.data(), size);
                while (!text.empty() && text.back() == '\0') text.pop_back();
                const auto characters = MultiByteToWideChar(CP_UTF8, 0, text.c_str(),
                                                            static_cast<int>(text.size()), nullptr, 0);
                if (characters > 0) {
                    std::wstring wide(static_cast<std::size_t>(characters), L'\0');
                    MultiByteToWideChar(CP_UTF8, 0, text.c_str(), static_cast<int>(text.size()),
                                        wide.data(), characters);
                    while (!wide.empty() && wide.back() == L'\0') wide.pop_back();
                    while (wide.size() > 1 && (wide.back() == L'\\' || wide.back() == L'/')) wide.pop_back();
                    if (!wide.empty()) c->stateDirectory = wide + L'\\';
                }
                if (c->core && c->core->log) {
                    const std::string detail = "KiboReleaseSuite: the files are written into " + text;
                    c->core->log(c->core->user, CABBIRD_CORE_LOG_LEVEL_V1_INFO, StringView(detail));
                }
            }
        }
        const auto cleanup = c->lifecycle->register_stop_cleanup(c->lifecycle->user, Cleanup, c.get(), &c->cleanup);
        if (!Succeeded(cleanup)) return cleanup;
        *output = c.release();
        return Success();
    } catch (...) {
        return {CABBIRD_STATUS_V1_FAILED, 0, {nullptr, 0}};
    }
}

CabbirdStatusV1 Start(void* raw) noexcept {
    try {
        auto& c = *static_cast<Context*>(raw);
        CabbirdWindowSpecV1 spec{};
        spec.struct_size = sizeof(spec);
        spec.id = StringView(kId);
        const auto title = c.text.Text("window.title", "Kibo Release & Home (2-in-1)");
        spec.title = StringView(title);
        spec.initial_width = 660;
        spec.initial_height = 590;
        spec.minimum_width = 280;
        spec.minimum_height = 260;
        spec.default_open = 0;
        // The words of the window that do not change are made here, for the
        // making of a word is an allocation and the window must not
        // allocate.
        c.labelScanPets = c.text.Text("action.scan_pets", "Read warehouse");
        c.pageLabels = {c.text.Text("page.warehouse", "Warehouse"),
                        c.text.Text("page.protection", "Protections"),
                        c.text.Text("page.home", "Home & export")};
        c.pageBack = c.text.Text("page.prev", "Previous");
        c.pageNext = c.text.Text("page.next", "Next");
        c.pageJump = c.text.Text("page.goto", "Page");
        c.noMatches = c.text.Text("release.no_matches", "No matches. Change the filters or search.");
        c.labelExport = c.text.Text("action.export", "Export the data");
        c.labelSearch = c.text.Text("release.search", "Name or house");
        c.labelCancel = c.text.Text("action.release_cancel", "Cancel");
        c.labelWarning = c.text.Text("release.warning",
            "Releasing a pet cannot be undone, please be careful");
        c.labelAutoRefresh = c.text.Text("settings.auto_refresh",
            "Auto export");
        c.labelRefreshSeconds = c.text.Text("settings.refresh_seconds",
            "Interval (s)");
        c.labelLockDelay = c.text.Text("lock.delay", "Lock delay (ms)");
        c.labelUnlockWarning = c.text.Text("lock.warning",
            "Unlocked pets are no longer kept because of the lock");
        // The cancel of the unlock is a button of its own beside the one of
        // the release, and the window tells the two apart by the name.
        c.labelUnlockCancel = c.labelCancel + "##unlock";
        c.labelLockStop = c.text.Text("lock.action.stop", "Stop");
        c.labelProtectMinGrade = c.text.Text("release.protect_min_grade",
            "Keep pets at or above the configured overall grade");
        c.labelMinGrade = c.text.Text("release.min_grade", "The grade that is kept");
        c.labelNameLanguage = c.text.Text("names.language", "Names of pets");
        c.nameLanguageLabels[0] = c.text.Text("names.language.auto", "As the window") + "##name-language";
        c.nameLanguageLabels[1] = c.text.Text("names.language.game", "As the game") + "##name-language";
        c.nameLanguageLabels[2] = c.text.Text("names.language.zh_cn", "Simplified Chinese") + "##name-language";
        c.nameLanguageLabels[3] = c.text.Text("names.language.zh_tw", "Traditional Chinese") + "##name-language";
        {
            static constexpr std::array<const char*, 9> kLetters{"F", "E", "D", "C", "B", "A", "S", "SS", "SSS"};
            for (std::size_t index = 0; index < kLetters.size(); ++index)
                c.gradeLabels[index] = std::string(kLetters[index]) + "##min-grade";
        }
        c.columnLabels[0] = c.text.Text("release.column.name", "Name");
        c.columnLabels[1] = c.text.Text("release.column.grade", "Grade");
        c.columnLabels[2] = c.text.Text("release.column.lock", "Lock");
        c.columnLabels[3] = c.text.Text("release.column.tier", "Worth");
        c.columnLabels[4] = c.text.Text("release.column.labor", "Work scores");
        c.columnLabels[5] = c.text.Text("release.column.reasons", "Why");
        c.columnLabels[6] = c.text.Text("release.locate", "Locate");
        c.labelLaborTop = c.text.Text("release.labor_top",
            "Top N per work type");
        c.labelProtectLaborScore = c.text.Text("release.protect_labor_score",
            "Minimum work score");
        c.labelProtectGoldGenes = c.text.Text("release.protect_gold_genes",
            "Minimum gold traits");
        c.labelMountSpeed = c.text.Text("release.mount_speed",
            "Minimum mount speed");
        c.labelProtectStarters = c.text.Text("release.protect_starters",
            "Starter forms");
        c.labelProtectEggExclusive = c.text.Text("release.protect_egg_exclusive",
            "Kibo egg forms");
        c.labelKeepOne = c.text.Text("release.keep_one", "Keep one per species");
        c.labelKeepFastest = c.text.Text("release.keep_fastest",
            "Fastest per species");
        c.labelProtectSOrAbove = c.text.Text("release.protect_s_above",
            "S or higher aptitude");
        c.labelProtectMatchedTalent = c.text.Text("release.protect_matched_talent",
            "Matching Lv.3 talent");
        c.labelProtectSSDim = c.text.Text("release.protect_ss_dim", "Keep SS or SSS");
        c.labelProtectDoubleS = c.text.Text("release.protect_double_s", "Keep two S or higher");
        c.labelTalentRank = c.text.Text("release.talent_rank", "Limit matching talent to top N");
        c.labelMountCoefficient = c.text.Text("release.mount_coefficient", "Keep mounts by speed multiplier");
        c.labelSafetyOnly = c.text.Text("release.safety_only",
            "Pure safety mode: only protect, never recommend releasing");
        c.labelSafetyOnlyActive = c.text.Text("release.safety_only.active",
            "Safety mode is on: every pet is protected and nothing can be released");
        c.labelCustomRules = c.text.Text("release.custom_rules", "Custom keep rules");
        c.labelCustomRulesTitle = c.text.Text("release.custom_rules.title", "Custom keep rules");
        c.labelAddRule = c.text.Text("release.add_rule", "Add a rule");
        c.labelCopyRule = c.text.Text("release.copy_rule", "Copy");
        c.labelMoveUpRule = c.text.Text("release.move_up_rule", "Up");
        c.labelMoveDownRule = c.text.Text("release.move_down_rule", "Down");
        c.labelRuleEmptyHint = c.text.Text("release.rule.empty_hint",
            "No condition set yet: this rule matches nothing until you choose a species, talent, trait or minimum value");
        c.labelDeleteRule = c.text.Text("release.delete_rule", "Remove");
        c.labelRuleEnabled = c.text.Text("release.rule.enabled", "Enabled");
        c.labelRuleLabel = c.text.Text("release.rule.label", "Name");
        c.labelRuleSpecies = c.text.Text("release.rule.species", "Species");
        c.labelRuleAptitude = c.text.Text("release.rule.aptitude", "Minimum overall grade");
        c.labelRuleTalents = c.text.Text("release.rule.talents", "Talents");
        c.labelRuleGenes = c.text.Text("release.rule.genes", "Traits");
        c.labelRuleGenesAll = c.text.Text("release.rule.genes_all", "All of them");
        c.labelRuleGenesAny = c.text.Text("release.rule.genes_any", "Any of them");
        c.labelRuleMinLabor = c.text.Text("release.rule.min_labor", "Minimum work score (0 = any)");
        c.labelRuleEmpty = c.text.Text("release.rule.empty", "No custom rules");
        c.labelRuleAny = c.text.Text("release.rule.any", "Any");
        c.labelRuleSelected = c.text.Text("release.rule.selected", "Selected: {0}");
        c.labelRuleClear = c.text.Text("release.rule.clear", "Clear");
        c.labelRuleDone = c.text.Text("release.rule.done", "Done");
        c.labelRuleNoOptions = c.text.Text("release.rule.no_options",
            "No choices available from the last scan");
        c.labelRulePickerSpecies = c.text.Text("release.rule.picker_species", "Choose species");
        c.labelRulePickerTalents = c.text.Text("release.rule.picker_talents", "Choose talents");
        c.labelRulePickerGenes = c.text.Text("release.rule.picker_genes", "Choose traits");
        c.labelRuleLimit = c.text.Text("release.rule.limit", "Up to 32 custom rules");
        c.labelRuleApply = c.text.Text("release.rule.apply", "Apply rules");
        c.labelPreviewTitle = c.text.Text("release.preview.title", "Before releasing");
        c.labelPreviewClose = c.text.Text("release.preview.close", "Cancel");
        c.labelPreviewDryRun = c.text.Text("release.preview.dry_run", "Dry run: show only");
        c.labelPreviewConfirm = c.text.Text("release.preview.confirm", "Release");
        c.labelPreviewStale = c.text.Text("release.preview.stale",
            "The list or the rules changed. Close this preview and open it again");
        c.labelPreviewSpeciesHeader = c.text.Text("release.preview.species_header", "By species");
        c.labelPreviewPetsHeader = c.text.Text("release.preview.pets_header", "Pets to release");
        c.labelPreviewEmpty = c.text.Text("release.preview.empty", "No pet will be released with this choice");
        c.ruleAptitudeLabels[0] = c.labelRuleAny;
        {
            static constexpr std::array<const char*, 9> kLetters{"F", "E", "D", "C", "B", "A", "S", "SS", "SSS"};
            for (std::size_t index = 0; index < kLetters.size(); ++index)
                c.ruleAptitudeLabels[index + 1] = kLetters[index];
        }
        {
            static constexpr std::array<std::pair<const char*, const char*>,
                static_cast<std::size_t>(HelpSlot::count)> kHelpTexts{{
                {"settings.help.auto_refresh",
                    "Read and export fresh data automatically at the interval below"},
                {"release.help.min_grade",
                    "Keep pets whose overall grade reaches the chosen letter, including the chosen grade"},
                {"release.help.labor_top",
                    "For each work type, keep pets whose score is among the top N in the warehouse, including ties"},
                {"release.help.protect_labor_score",
                    "Keep pets when any work score reaches the value below, including equal scores"},
                {"release.help.protect_gold_genes",
                    "Keep pets when their non-innate gold words reach the number below"},
                {"release.help.mount_speed",
                    "Keep mounts whose speed reaches the value below, including equal speeds"},
                {"release.help.protect_starters",
                    "Keep the 12 forms of the four starter lines plus both Ur forms"},
                {"release.help.protect_egg_exclusive",
                    "Keep the 39 Kibo egg forms in the built-in list, including the starter and evolved forms; when off, this list alone no longer keeps them"},
                {"release.help.keep_one",
                    "Keep at least one pet of each species when no other rule keeps one; the most capable one is preferred"},
                {"release.help.keep_fastest",
                    "Keep the fastest mount of each species; at equal speed, keep the one with the higher grade"},
                {"release.help.protect_s_above",
                    "Keep pets with any aptitude at S or above, including SS and SSS"},
                {"release.help.protect_matched_talent",
                    "Keep pets with a level 3 talent that matches their work type; general function talents do not count"},
                {"release.help.ss_dim",
                    "Keep pets with at least one SS or SSS aptitude"},
                {"release.help.double_s",
                    "Keep pets with two or more aptitudes at S or above"},
                {"release.help.talent_rank",
                    "Rank work scores across the warehouse, including ties. Unprotected matching talents stay out of the safe batch"},
                {"release.help.mount_coefficient",
                    "Keep mounts at or above this percentage, independent of displayed speed. Enter 103 for 103%"},
                {"release.help.strict_home",
                    "Keep protected starters and egg exclusives even on manual release. Treat non-innate gold traits and usable work talents as optional fodder"},
                {"release.help.safety_only",
                    "Turn on pure safety mode: every pet is protected and none is recommended for release"},
                {"release.help.custom_rules",
                    "Keep specific pets by species, minimum overall grade, talents, traits (all or any) and minimum work score; conditions in the same rule must all match, different rules protect independently, a name is only for display, and locked pets are never released"},
                {"release.help.filter_all",
                    "Show every pet in the warehouse without filtering by value tier"},
                {"release.help.filter_hard_protect",
                    "Show pets protected from release, including every locked pet and pets protected by rules"},
                {"release.help.filter_value_protect",
                    "Show unlocked pets that the current rules recommend keeping"},
                {"release.help.filter_fodder_optional",
                    "Show unprotected pets with S or higher aptitude, plus spare talents when talent ranking is on"},
                {"release.help.filter_safe_release",
                    "Show unlocked pets that trigger no protection rule and may be given away; locked pets never appear here"},
                {"release.help.filter_starlit",
                    "Show starlit and flashing starlit pets; they still belong to their value tier as well"},
            }};
            for (std::size_t index = 0; index < kHelpTexts.size(); ++index) {
                auto& help = c.helps[index];
                help.text = c.text.Text(kHelpTexts[index].first, kHelpTexts[index].second);
            }
        }
        // The strips of the colours of the starlit pets: the first colour of
        // the table on the left, fading into the second on the right.
        ReleaseSwatches(c);
        if (c.textures) {
            constexpr std::uint32_t width = kSwatchWidth, height = kSwatchHeight;
            std::vector<std::uint8_t> pixels(width * height * 4);
            for (std::size_t index = 0; index < kStarColors.size(); ++index) {
                const auto& colors = kStarColors[index];
                for (std::uint32_t x = 0; x < width; ++x) {
                    for (int channel = 0; channel < 3; ++channel) {
                        const auto value = static_cast<std::uint8_t>(
                            (colors[channel] * (width - 1 - x) + colors[channel + 3] * x) / (width - 1));
                        for (std::uint32_t y = 0; y < height; ++y) pixels[(y * width + x) * 4 + channel] = value;
                    }
                    for (std::uint32_t y = 0; y < height; ++y) pixels[(y * width + x) * 4 + 3] = 255;
                }
                CabbirdTextureRequestV1 request{sizeof(request)};
                request.format = CABBIRD_TEXTURE_FORMAT_V1_RGBA8;
                request.width = width;
                request.height = height;
                request.encoded_bytes = {pixels.data(), pixels.size()};
                if (!Succeeded(c.textures->request(c.textures->user, &request, &c.starSwatches[index])))
                    c.starSwatches[index] = {};
            }
        }
        // The game domain is told what the window wants, for the window is
        // another thread and it cannot touch the things of the game.
        PublishAsk(c);
        // The picture of the warehouse is published at once, for the window
        // has to show the panel before the warehouse is read.
        PublishReleaseView(c);
        if (!c.cleanup.id) {
            const auto cleanup = c.lifecycle->register_stop_cleanup(c.lifecycle->user, Cleanup, &c, &c.cleanup);
            if (!Succeeded(cleanup)) {
                ReleaseSwatches(c);
                return cleanup;
            }
        }
        const auto status = c.windows->register_window(c.windows->user, &spec, &c.window);
        if (!Succeeded(status)) {
            ReleaseSwatches(c);
            return status;
        }
        c.running.store(true, std::memory_order_release);
        // The data is written down when the player asks for it, and not
        // when the plugin is loaded, for the game is not ready then and the
        // write would fail.
        return Success();
    } catch (...) {
        ReleaseSwatches(*static_cast<Context*>(raw));
        return {CABBIRD_STATUS_V1_FAILED, 0, {nullptr, 0}};
    }
}

CabbirdStatusV1 Stop(void* raw, std::uint32_t) noexcept {
    try {
        auto& c = *static_cast<Context*>(raw);
        c.running.store(false, std::memory_order_release);
        // Exports are optional snapshots. Cancel an unfinished snapshot instead of
        // doing unbounded file I/O on Lifecycle after Worker callbacks drain.
        bool unfinished{};
        {
            std::scoped_lock lock(c.exportLock_);
            unfinished = c.exportActive_ && !c.exportActive_->completed;
            c.exportPending_.clear();
            c.exportActive_.reset();
        }
        if (unfinished && c.core && c.core->log)
            c.core->log(c.core->user, CABBIRD_CORE_LOG_LEVEL_V1_WARNING,
                StringView("KiboReleaseSuite: unfinished export cancelled during stop"));
        bool unfinishedRecord{};
        {
            std::scoped_lock lock(c.releaseRecordLock_);
            unfinishedRecord = c.releaseRecordUnfinished_ != 0;
            c.releaseRecordPending_.clear();
            c.releaseRecordUnfinished_ = 0;
        }
        if (unfinishedRecord && c.core && c.core->log)
            c.core->log(c.core->user, CABBIRD_CORE_LOG_LEVEL_V1_WARNING,
                StringView("KiboReleaseSuite: unfinished release record cancelled during stop"));
        // The state of the export and of the release is put back to the
        // beginning, for the plugin may be started again and the steps of
        // the export must not go on from where they were.
        c.step = 4;
        c.report = {};
        c.publishedReport = {};
        c.exportReport.store(nullptr, std::memory_order_release);
        c.summaryReport.reset();
        c.viewing = false;
        c.inspected = c.viewedExport = 0;
        c.homeExpanded = false;
        c.houseKeyword[0] = '\0';
        c.summaryText.clear();
        c.lastGoods.clear();
        c.lastPets.clear();
        c.requested.store(false, std::memory_order_release);
        c.releaseStage = "idle";
        c.releaseStatus.clear();
        c.releasePending.clear();
        c.releaseView.store(nullptr, std::memory_order_release);
        c.releaseChosen.clear();
        c.unlockArmed = false;
        c.unlockArmedGuids.clear();
        c.unlockNamesText.clear();
        c.releaseVisible.clear();
        c.releaseVisibleDirty = true;
        c.releaseKeepOne = false;
        c.releaseDryRun = false;
        c.releasePreview.open = false;
        c.customRulesOpen = false;
        c.rulePickerKind = 0;
        c.rulePickerRule = -1;
        c.rulePickerItems.clear();
        c.customRuleDrafts.clear();
        c.releaseDeadline = 0;
        c.releaseCheckAt = 0;
        c.releaseScanRetry = 0;
        c.releaseScanDeadline = 0;
        c.releaseScanRequested.store(false, std::memory_order_release);
        c.releaseRequest.store(nullptr, std::memory_order_release);
        c.releaseLocateRequest.store(0, std::memory_order_release);
        c.locatePhase = LocatePhase::none;
        c.locateGuid = 0;
        c.locateBox = 0;
        c.locateDeadline = 0;
        c.locateError.clear();
        c.lockRequest.store(nullptr, std::memory_order_release);
        c.lockPending.clear();
        c.lockCheckAt = 0;
        c.lockReported = ~0ull;
        c.lockStopRequested.store(false, std::memory_order_release);
        c.releaseOwner = 0;
        c.exportData.Clear(); c.scanData.Clear(); c.scanActive = false;
        c.runtimeMetadata = {};
        bool queued = true;
        if (const auto ask = c.windowAsk.load(std::memory_order_acquire)) {
            c.settings.autoRefresh = ask->autoRefresh;
            c.settings.refreshSeconds = ask->refreshSeconds;
            c.settings.lockDelayMs = ask->lockDelayMs;
            c.settings.nameLanguage = ask->nameLanguage;
            c.settings.filters = ask->filters;
            c.releaseConfig = ask->rules;
            c.releaseRulesVersion = ask->rulesVersion;
            c.settings.release = ask->rules.to_json();
            queued = c.saves.Queue(c.settings.to_json());
        }
        // The warehouse that was read is forgotten: a start shows nothing
        // until the warehouse is read again, and not the pets of before.
        c.releasePets.clear();
        c.releaseVerdicts.clear();
        c.releaseRows.clear();
        std::fill(std::begin(c.releaseTierCounts), std::end(c.releaseTierCounts), 0u);
        c.releaseTables = {};
        c.gameLaborNames.clear();
        c.gameTalentNames.clear();
        c.releaseNamesKept = 0;
        c.releaseNameLanguage = c.settings.nameLanguage;
        const bool saved = c.saves.Flush() && queued;
        if (!saved && c.core && c.core->log) {
            const std::string detail = "KiboReleaseSuite: the settings could not be saved";
            c.core->log(c.core->user, CABBIRD_CORE_LOG_LEVEL_V1_WARNING, StringView(detail));
        }
        if (c.window.id) {
            const auto released = c.windows->release_window(c.windows->user, c.window);
            if (Succeeded(released) || released.code == CABBIRD_STATUS_V1_NOT_FOUND) c.window = {};
        }
        if (c.cleanup.id) {
            const auto status = c.lifecycle->unregister_stop_cleanup(c.lifecycle->user, c.cleanup);
            if (Succeeded(status) || status.code == CABBIRD_STATUS_V1_NOT_FOUND) c.cleanup = {};
        }
        ReleaseSwatches(c);
        const auto released = c.nativeRelease.ReleaseHandles(c.il2cpp);
        const auto unlocked = c.lockBatch.ReleaseHandles(c.il2cpp);
        return released && unlocked && saved ? Success()
            : CabbirdStatusV1{CABBIRD_STATUS_V1_FAILED, 0, {}};
    } catch (...) {
        return {CABBIRD_STATUS_V1_FAILED, 0, {nullptr, 0}};
    }
}

void Unload(void* raw) noexcept {
    try {
        delete static_cast<Context*>(raw);
    } catch (...) {}
}

// The release assistant runs in the game domain, for the pets of the
// warehouse are read there.
void UpdateRelease(void* raw) noexcept;

void Update(void* raw, double) noexcept {
    // The release assistant is asked for on its own, and it is asked for
    // before the export, for the export returns early when it is done.
    UpdateRelease(raw);
    try {
        auto& c = *static_cast<Context*>(raw);
        CollectExportResult(c);
        // What the export has to say is published for the window, for the
        // window is a thread of its own.  It is published when it changes
        // and not on every frame, for the window reads it and the making of
        // a report every frame is an allocation for nothing.
        if (!(c.report == c.publishedReport)) {
            c.publishedReport = c.report;
            c.exportReport.store(std::make_shared<const Report>(c.report));
        }
        if (!c.running.load(std::memory_order_acquire)) return;
        if (!c.il2cpp || !c.il2cpp->with_runtime_v2 || c.step == 5) return;
        // The export runs one step per frame, for the pets are read in
        // batches and the game must not be held still while they are read.
        if (c.step == 4) {
            // The export is done.  It starts again when it is asked for, or
            // when the refresh is on and its time has come.
            const auto ask = c.windowAsk.load(std::memory_order_acquire);
            const auto autoRefresh = ask != nullptr && ask->autoRefresh;
            const auto refreshSeconds = ask != nullptr ? ask->refreshSeconds : 0u;
            if (c.requested.exchange(false)) {
                c.step = 0;
                c.timedExport = false;
            } else if (autoRefresh && refreshSeconds != 0 &&
                       GetTickCount64() - c.lastAttempt >= refreshSeconds * 1000) {
                c.step = 0;
                c.timedExport = true;
                c.lastGoods.clear();
                c.lastPets.clear();
            } else {
                return;
            }
        } else {
            c.requested.store(false, std::memory_order_release);
        }
        const auto status = c.il2cpp->with_runtime_v2(c.il2cpp->user, ExportStep, &c);
        if (status.code == CABBIRD_STATUS_V1_UNAVAILABLE) {
            c.report.stage = "waiting";
        } else if (!Succeeded(status)) {
            c.report.stage = "failed";
            c.report.error = c.text.Text("export.error.unexpected", "Unexpected export failure");
            c.lastAttempt = GetTickCount64();
            c.exportData.Clear();
            c.step = 4;
        }
    } catch (...) {}
}

// The release assistant runs in the game domain, for the pets of the
// warehouse are read there.
void UpdateRelease(void* raw) noexcept {
    try {
        auto& c = *static_cast<Context*>(raw);
        if (!c.running.load(std::memory_order_acquire)) return;
        // The settings the player left are made into a document here and are
        // written down here, for the window must not make a document and
        // must not take the lock of the queue.
        //
        // The rules the player left are worked out with the pets of the
        // warehouse again, and the picture of the warehouse is published
        // anew.
        if (const auto ask = c.windowAsk.load(std::memory_order_acquire)) {
            cabbird::plugins::usage::Enabled(ask->autoRefresh && ask->refreshSeconds != 0, 2);
            bool changed = false;
            if (ask->autoRefresh != c.settings.autoRefresh) {
                c.settings.autoRefresh = ask->autoRefresh;
                changed = true;
            }
            if (ask->refreshSeconds != c.settings.refreshSeconds) {
                c.settings.refreshSeconds = ask->refreshSeconds;
                changed = true;
            }
            if (ask->lockDelayMs != c.settings.lockDelayMs) {
                c.settings.lockDelayMs = ask->lockDelayMs;
                changed = true;
            }
            if (ask->filters != c.settings.filters) {
                c.settings.filters = ask->filters;
                changed = true;
            }
            // The names are shown in another language: the names of the
            // works and the talents go into the reasons as well.
            if (ask->nameLanguage != c.releaseNameLanguage) {
                if (ask->nameLanguage != c.settings.nameLanguage) {
                    c.settings.nameLanguage = ask->nameLanguage;
                    changed = true;
                }
                ApplyNames(c);
                c.releaseVerdicts = ::cabbird::plugins::kibo_release::JudgeAll(
                    c.releaseConfig, c.releaseTables, c.releasePets);
                BuildReleaseRows(c);
                PublishReleaseView(c);
                if (!c.releasePets.empty()) LogNamesKept(c);
            }
            if (ask->rulesVersion != c.releaseRulesVersion) {
                c.releaseRulesVersion = ask->rulesVersion;
                c.releaseConfig = ask->rules;
                c.settings.release = c.releaseConfig.to_json();
                changed = true;
                c.releaseVerdicts = ::cabbird::plugins::kibo_release::JudgeAll(
                    c.releaseConfig, c.releaseTables, c.releasePets);
                BuildReleaseRows(c);
                PublishReleaseView(c);
            }
            if (changed && !c.saves.Queue(c.settings.to_json()) && c.core && c.core->log) {
                const std::string detail = "KiboReleaseSuite: the settings could not be saved";
                c.core->log(c.core->user, CABBIRD_CORE_LOG_LEVEL_V1_WARNING, StringView(detail));
            }
        }
        if (!c.il2cpp || !c.il2cpp->with_runtime_v2) return;
        if (c.releaseStage == "sending" || c.releaseStage == "locking" ||
            c.releaseRequest.load(std::memory_order_acquire) || c.lockRequest.load(std::memory_order_acquire) ||
            c.releaseScanRequested.load(std::memory_order_acquire)) {
            // A locator must never defer a confirmed operation or a new scan.
            c.locatePhase = LocatePhase::none;
            c.releaseLocateRequest.store(0, std::memory_order_release);
        } else if (const auto guid = c.releaseLocateRequest.exchange(0, std::memory_order_acq_rel)) {
            if (!c.locateError.empty()) {
                c.locateError.clear();
                PublishReleaseView(c);
            }
            c.locateGuid = guid;
            c.locateBox = 0;
            c.locateDeadline = GetTickCount64() + 5000;
            c.locatePhase = LocatePhase::opening;
        }
        if (c.locatePhase != LocatePhase::none) {
            if (GetTickCount64() >= c.locateDeadline)
                FailLocate(c, "the pet house did not select the pet within five seconds");
            else if (!Succeeded(c.il2cpp->with_runtime_v2(c.il2cpp->user, LocateStep, &c)))
                FailLocate(c, "game runtime unavailable");
            return;
        }
        // The scan waits for the metadata of the game when the game is
        // still loading, and it gives up when the game has not come in
        // half a minute.
        if (c.releaseScanRetry != 0 && GetTickCount64() >= c.releaseScanRetry) {
            c.releaseScanRetry = 0;
            if (GetTickCount64() < c.releaseScanDeadline) {
                c.il2cpp->with_runtime_v2(c.il2cpp->user, ReleaseScanStep, &c);
                return;
            } else {
                SayRelease(c, "failed", c.text.Text("release.status.scan_failed", "the warehouse could not be read"));
            }
        }
        if (c.scanActive) {
            c.il2cpp->with_runtime_v2(c.il2cpp->user, ReleaseScanStep, &c);
            return;
        }
        if (c.releaseScanRequested.exchange(false)) {
            if (c.releaseStage == "sending" || c.releaseStage == "locking") return;
            c.releaseScanRetry = 0;
            c.releaseScanDeadline = 0;
            SayRelease(c, "scanning", c.text.Text("release.status.scanning",
                "the warehouse is being read"));
            c.il2cpp->with_runtime_v2(c.il2cpp->user, ReleaseScanStep, &c);
            return;
        }
        // The player asked for the pets to be given away.
        if (auto request = c.releaseRequest.exchange(nullptr)) {
            if (c.releaseStage == "sending" || c.releaseStage == "locking") return;
            const auto ask = c.windowAsk.load(std::memory_order_acquire);
            if (c.releaseStage != "ready" || request->viewGeneration != c.releaseGeneration ||
                request->rulesVersion != c.releaseRulesVersion || !ask ||
                request->rulesVersion != ask->rulesVersion) {
                SayRelease(c, c.releaseStage.c_str(), c.text.Text("release.status.selection_changed",
                    "The warehouse or rules changed; select and confirm again"));
                return;
            }
            if (c.releaseConfig.safetyOnly) {
                c.releaseDryRun = false;
                SayRelease(c, c.releaseStage.c_str(), c.text.Text("release.status.safety_only",
                    "Safety mode is on: no pet may be given away"));
                return;
            }
            std::vector<std::uint64_t> eligible;
            for (const auto guid : request->guids) {
                for (std::size_t i = 0; i < c.releasePets.size(); ++i) {
                    if (c.releasePets[i].guid == guid && !c.releaseVerdicts[i].locked &&
                        c.releaseVerdicts[i].tier != ::cabbird::plugins::kibo_release::Tier::HardProtect) {
                        eligible.push_back(guid);
                        break;
                    }
                }
            }
            if (eligible.empty()) return;
            // The log is written here and not in the window, for the log of
            // the host takes a lock and the window must not take one.
            if (c.core && c.core->log) {
                std::string detail = request->dryRun
                    ? "KiboReleaseSuite: dry run, the pets that would be given away: "
                    : "KiboReleaseSuite: the pets that are to be given away: ";
                for (const auto& name : request->names) {
                    detail += name;
                    detail += ", ";
                }
                c.core->log(c.core->user, CABBIRD_CORE_LOG_LEVEL_V1_INFO, StringView(detail));
                const std::string count = std::string(request->dryRun ? "KiboReleaseSuite: dry run, " : "KiboReleaseSuite: ") +
                    std::to_string(request->guids.size()) +
                    (request->dryRun ? " pets would be given away" : " pets are asked to be given away");
                c.core->log(c.core->user, CABBIRD_CORE_LOG_LEVEL_V1_INFO, StringView(count));
            }
            c.releaseKept = request->kept;
            c.releaseDryRun = request->dryRun;
            c.releasePending = std::move(eligible);
            // The rules the player confirmed are the ones that guard this
            // release and that its record names.
            c.releaseSentConfig = c.releaseConfig;
            c.releaseSentRulesVersion = c.releaseRulesVersion;
            c.il2cpp->with_runtime_v2(c.il2cpp->user, ReleaseDoStep, &c);
            return;
        }
        // The player asked for the pets to be locked or unlocked.  It is not
        // done while pets are given away, nor the other way round, for the
        // two would race over the same pets.
        if (auto request = c.lockRequest.exchange(nullptr)) {
            if (c.releaseStage == "sending" || c.releaseStage == "locking") return;
            const auto ask = c.windowAsk.load(std::memory_order_acquire);
            if (c.releaseStage != "ready" || request->viewGeneration != c.releaseGeneration ||
                request->rulesVersion != c.releaseRulesVersion || !ask ||
                request->rulesVersion != ask->rulesVersion) {
                SayRelease(c, c.releaseStage.c_str(), c.text.Text("release.status.selection_changed",
                    "The warehouse or rules changed; select and confirm again"));
                return;
            }
            const std::unordered_set<std::uint64_t> asked(request->guids.begin(), request->guids.end());
            std::vector<std::uint64_t> targets;
            for (const auto& pet : c.releasePets)
                if (asked.count(pet.guid) != 0 && pet.isLock != request->lock) targets.push_back(pet.guid);
            if (targets.empty()) {
                SayRelease(c, "ready", c.text.Text("lock.status.nothing",
                    "the chosen pets are in that state already"));
                return;
            }
            c.core->log(c.core->user, CABBIRD_CORE_LOG_LEVEL_V1_INFO, StringView("KiboReleaseSuite: " +
                std::to_string(targets.size()) + " pets are asked to be " +
                (request->lock ? "locked" : "unlocked")));
            c.lockPending = std::move(targets);
            c.lockTarget = request->lock;
            c.il2cpp->with_runtime_v2(c.il2cpp->user, LockBeginStep, &c);
            return;
        }
        if (c.releaseStage == "locking") {
            const auto now = GetTickCount64();
            if (c.lockStopRequested.load(std::memory_order_acquire) || now >= c.lockCheckAt) {
                c.lockCheckAt = now + 200;
                c.il2cpp->with_runtime_v2(c.il2cpp->user, LockCheckStep, &c);
            }
            return;
        }
        // Poll the managed reply inbox without retaining a borrowed runtime.
        if (c.releaseStage == "sending") {
            const auto now = GetTickCount64();
            if (now >= c.releaseDeadline) {
                SayRelease(c, "failed", c.text.Text("release.status.no_answer", "the server did not answer"));
                return;
            }
            if (now >= c.releaseCheckAt) {
                c.releaseCheckAt = now + 200;
                c.il2cpp->with_runtime_v2(c.il2cpp->user, ReleaseCheckStep, &c);
            }
        }
    } catch (...) {}
}

void DrawOwned(Context& c, const CabbirdUiServiceV1* ui, const ::homeinventory::owned::Summary& report,
               std::uint32_t serial) {
    if (report.rows.empty() || !ui->text_wrapped) return;
    if (c.viewedExport != serial) {
        c.viewedExport = serial;
        if (report.added) c.inspected = 0;
        c.inspected = std::min(c.inspected, report.rows.size() - 1);
    }
    const auto control = c.viewing ? c.text.Text("owned.close", "Close owned stats") :
        c.text.Text("owned.open", "View owned stats");
    if (ui->button(ui->user, StringView(control), 0, 0)) c.viewing = !c.viewing;
    const auto inlineNext = [&] { if (ui->same_line) ui->same_line(ui->user, 0, 6); };
    if (report.added) {
        inlineNext();
        const auto count = std::to_string(report.added);
        const auto jump = c.text.Format("owned.added", "{0} added", std::array<std::string_view, 1>{count});
        if (ui->button(ui->user, StringView(jump), 0, 0)) { c.viewing = true; c.inspected = 0; }
    }
    if (!c.viewing) return;
    const auto total = report.rows.size();
    if (ui->button(ui->user, StringView(c.text.Text("owned.prev", "Previous pet")), 0, 0))
        c.inspected = c.inspected ? c.inspected - 1 : total - 1;
    inlineNext();
    if (ui->button(ui->user, StringView(c.text.Text("owned.next", "Next pet")), 0, 0))
        c.inspected = (c.inspected + 1) % total;
    inlineNext();
    ui->text_wrapped(ui->user, StringView(std::to_string(c.inspected + 1) + " / " + std::to_string(total)));
    if (ui->input_uint32 && total > 2) {
        std::uint32_t index = static_cast<std::uint32_t>(c.inspected + 1);
        if (ui->set_next_item_width) ui->set_next_item_width(ui->user, 112.0f);
        if (ui->input_uint32(ui->user, StringView(c.text.Text("owned.jump", "Go to #")), &index, 0, 0)
                && index > 0 && index <= total) c.inspected = index - 1;
    }
    const auto& row = report.rows[c.inspected];
    const auto line = [&](const std::string& text) { ui->text_wrapped(ui->user, StringView(text)); };
    line(c.text.Format("owned.pet", "{0} Lv.{1}    Box {2} / Slot {3}",
        std::array<std::string_view, 4>{row.name, std::to_string(row.level),
                                       std::to_string(row.box), std::to_string(row.slot)}));
    line(row.ranks);
    if (!row.factors.empty())
        line(c.text.Format("owned.factors", "Factors  {0}", std::array<std::string_view, 1>{row.factors}));
    for (const auto& [name, level] : row.jobs) {
        if (level > 0)
            line(c.text.Format("owned.talent", "Work talent  {0} Lv.{1}",
                               std::array<std::string_view, 2>{name, std::to_string(level)}));
        else line(name);
    }
}

void DrawExport(Context& c, const CabbirdUiServiceV1* ui) {
    // The word of the export is made when the report changes, for the
    // making of a word is an allocation and the window must not
    // allocate.  The report it was made from is kept, for a report that
    // is let go may be made again at the same place.
    const auto report = c.exportReport.load(std::memory_order_acquire);
    if (report) {
        if (c.summaryReport.get() != report.get()) {
            c.summaryReport = report;
            c.summaryText = report->summary(c.text);
        }
        if (!c.summaryText.empty()) (ui->text_wrapped ? ui->text_wrapped : ui->text)(ui->user, StringView(c.summaryText));
        if (report->warehouse)
            DrawOwned(c, ui, *report->warehouse, report->exports);
    }
    if (ui->button(ui->user, StringView(c.labelExport), 0.0f, 0.0f)) {
        c.requested.store(true, std::memory_order_release);
    }
    if (ui->checkbox) {
        auto autoRefresh = c.uiAutoRefresh ? 1 : 0;
        if (ui->checkbox(ui->user, StringView(c.labelAutoRefresh), &autoRefresh)) {
            c.uiAutoRefresh = autoRefresh != 0;
            PublishAsk(c);
        }
        DrawHelp(c, ui, HelpSlot::autoRefresh);
    }
    if (ui->input_uint32) {
        auto seconds = c.uiRefreshSeconds;
        if (ui->set_next_item_width) ui->set_next_item_width(ui->user, 120.0f);
        if (ui->input_uint32(ui->user, StringView(c.labelRefreshSeconds), &seconds, 1, 5)) {
            if (seconds >= 5 && seconds <= 300) {
                c.uiRefreshSeconds = seconds;
                PublishAsk(c);
            }
        }
    }
}

void Draw(void* raw, const CabbirdUiServiceV1* ui) noexcept {
    try {
        auto& c = *static_cast<Context*>(raw);
        if (!c.running.load(std::memory_order_acquire) || !ui ||
            ui->struct_size < offsetof(CabbirdUiServiceV1, button_selected) + sizeof(ui->button_selected) ||
            ui->service_version < CABBIRD_UI_SERVICE_V1_VERSION || !ui->button || !ui->text || !c.window.id) return;
        const WindowFrame window(c.windows, c.window);
        if (!window) return;
        if (!ui->begin_tab_bar || !ui->end_tab_bar || !ui->begin_tab_item || !ui->end_tab_item) {
            DrawRelease(c, ui);
            DrawRelease(c, ui, true);
            DrawExport(c, ui);
            return;
        }
        if (!ui->begin_tab_bar(ui->user, StringView("kibo-release.pages"),
                CABBIRD_UI_TAB_BAR_V1_FITTING_POLICY_SCROLL)) return;
        for (std::size_t i = 0; i < c.pageLabels.size(); ++i) {
            const auto page = StringView(c.pageLabels[i]);
            if (!ui->begin_tab_item(ui->user, page, nullptr, 0, 1)) continue;
            const bool child = ui->begin_child && ui->end_child;
            if (!child || ui->begin_child(ui->user, page, 0, -15.0f, 0)) {
                if (i == 2) DrawExport(c, ui);
                else DrawRelease(c, ui, i == 1);
            }
            if (child) ui->end_child(ui->user);
            ui->end_tab_item(ui->user);
        }
        ui->end_tab_bar(ui->user);
    } catch (...) {}
}

}  // namespace

CABBIRD_SDK_EXPORT CabbirdStatusV1 CABBIRD_CALL CabbirdPluginEntryV1(CabbirdPluginDescriptorV1* descriptor) {
    if (!descriptor || descriptor->struct_size < sizeof(*descriptor) || descriptor->api_major != CABBIRD_PLUGIN_API_V1_MAJOR)
        return {CABBIRD_STATUS_V1_INVALID_ARGUMENT, 0, {nullptr, 0}};
    *descriptor = {sizeof(*descriptor), CABBIRD_PLUGIN_API_V1_MAJOR, CABBIRD_PLUGIN_API_V1_MINOR,
                   StringView(kId), StringView(kName), StringView("Cabbird / Sakuya / tiankongmax / CarolBicsi"), StringView("1.0.5"),
                   Load, Start, Stop, Unload, Update, Draw};
    cabbird::plugins::usage::Attach(*descriptor);
    return Success();
}
