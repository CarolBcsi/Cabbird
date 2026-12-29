#include "../shared/activity_provider.hpp"
#include "../shared/suite_packages.hpp"
#include "../AppearanceTools/combined_components.hpp"
#include "../AppearanceTools/extra_components.hpp"
#include "cabbird/sdk/cpp.hpp"
#include <algorithm>
#include <array>
#include <chrono>
#include <cstdio>
#include <memory>

using cabbird::sdk::Ok;
using cabbird::sdk::StringView;
using cabbird::sdk::Succeeded;

CabbirdStatusV1 AppearancePanel::RegisterWindow(AppearancePage page, CabbirdWindowSpecV1 spec) {
    if (!navigation) return windows->register_window(windows->user, &spec, &window);
    const auto index = static_cast<std::size_t>(page);
    const bool main = page == AppearancePage::Main;
    const std::string sourceId(spec.id.data, spec.id.size);
    const std::string id = main ? "appearance-suite" : "appearance-suite." + sourceId;
    const auto title = main ? text.Text("window.title", "Appearance Suite (5-in-1)")
                            : std::string(spec.title.data, spec.title.size);
    spec.id = StringView(id);
    spec.title = StringView(title);
    spec.default_open = main;
    navigation->links[index] = main
        ? text.Label("nav.back", "Back to Appearance Suite (5-in-1)", "appearance-suite-nav-main")
        : title + "###appearance-suite-nav-" + sourceId;
    const auto status = windows->register_window(windows->user, &spec, &window);
    if (Succeeded(status)) {
        navigation->windows = windows;
        navigation->handles[index] = window;
    }
    return status;
}

CabbirdStatusV1 AppearanceNavigation::Restore() {
    // The host restores open flags before applying the group toggle. Existing
    // profiles can have several open defaults. Keep geometry and an all-hidden
    // group, and resume a single previously visible page as-is.
    std::array<bool, count> open{};
    std::size_t visible{};
    for (std::size_t i = 0; i < count; ++i) {
        CabbirdWindowStateV1 state{sizeof(state)};
        const auto status = windows->state(windows->user, handles[i], &state);
        if (!Succeeded(status)) return status;
        open[i] = state.open != 0;
        if (open[i]) {
            current = i;
            ++visible;
        }
    }
    if (visible <= 1) return Ok();
    current = 0;
    for (std::size_t i = 0; i < count; ++i) {
        if (open[i] == (i == 0)) continue;
        const auto status = windows->set_open(windows->user, handles[i], i == 0);
        if (!Succeeded(status)) return status;
    }
    return Ok();
}

bool AppearanceNavigation::BeginDraw() {
    if (current != 0) {
        // Host hide/show reopens the default window, not the last child.
        CabbirdWindowStateV1 state{sizeof(state)};
        if (!Succeeded(windows->state(windows->user, handles[current], &state))) return false;
        if (!state.open) current = 0;
    }
    requested = current;
    return true;
}

bool AppearanceNavigation::Header(const CabbirdUiServiceV1* ui) {
    const auto button = [&](std::size_t page, float width) {
        const auto label = StringView(links[page]);
        const bool clicked = ui->button_selected
            ? ui->button_selected(ui->user, label, width, 0, 0, 1) != 0
            : ui->button(ui->user, label, width, 0) != 0;
        if (clicked) requested = page;
        return clicked;
    };
    if (current != 0) {
        if (button(0, -1.f)) return false;
    } else {
        float width{}, height{};
        if (ui->get_window_size) ui->get_window_size(ui->user, &width, &height);
        // Reserve space for the window padding and scroll bar. Size the
        // links using the translated titles, not their hidden widget IDs.
        float cell = 172.f;
        if (ui->struct_size >= offsetof(CabbirdUiServiceV1, overlay_measure_text) + sizeof(ui->overlay_measure_text) &&
            ui->overlay_measure_text) {
            cell = 0;
            for (std::size_t i = 1; i < count; ++i) {
                const auto label = std::string_view(links[i]).substr(0, links[i].find("###"));
                float labelWidth{}, em{};
                ui->overlay_measure_text(ui->user, StringView(label), 0, &labelWidth, &em);
                cell = (std::max)(cell, labelWidth + 2 * em);
            }
        }
        const auto available = width - 56.f;
        const auto columns = !ui->same_line || !ui->button_selected ? 1 :
            available >= 4 * cell + 24 ? 4 : available >= 2 * cell + 8 ? 2 : 1;
        const float size = columns == 1 ? -1.f : (available - 8.f * (columns - 1)) / columns;
        for (std::size_t i = 1; i < count; ++i) {
            if ((i - 1) % columns) ui->same_line(ui->user, 0, 8.f);
            if (button(i, size)) return false;
        }
    }
    ui->separator(ui->user);
    return true;
}

void AppearanceNavigation::EndDraw() {
    // Never switch until the active window has paired its Begin/End. Closing
    // a child via the title bar returns home; closing home hides the group.
    if (requested == current) {
        if (current == 0) return;
        CabbirdWindowStateV1 state{sizeof(state)};
        if (Succeeded(windows->state(windows->user, handles[current], &state)) && !state.open) {
            current = 0;
            windows->set_open(windows->user, handles[0], 1);
        }
        return;
    }
    if (!Succeeded(windows->set_open(windows->user, handles[requested], 1))) return;
    if (!Succeeded(windows->set_open(windows->user, handles[current], 0))) {
        windows->set_open(windows->user, handles[requested], 0);
        return;
    }
    current = requested;
}

namespace {
struct Component {
    CabbirdPluginDescriptorV1 descriptor{sizeof(CabbirdPluginDescriptorV1),
        CABBIRD_PLUGIN_API_V1_MAJOR, CABBIRD_PLUGIN_API_V1_MINOR};
    void* context{};
};

struct Combined {
    explicit Combined(const CabbirdHostApiV1* host) : host(host), navigation(host) {}
    const CabbirdHostApiV1* host;
    AppearanceNavigation navigation;
    std::array<Component, AppearanceNavigation::count> components{};
    bool startAttempted{};
    std::size_t started{};
    std::chrono::steady_clock::time_point nextTimingLog{};
};
using ComponentLoad = decltype(&AppearanceComponentLoad);
struct Factory { CabbirdPluginEntryV1Fn entry; ComponentLoad load; };
constexpr std::array<Factory, AppearanceNavigation::count> factories{{
    {AppearanceComponentEntry, AppearanceComponentLoad},
    {SpecialDormComponentEntry, SpecialDormComponentLoad},
    {DormOutfitComponentEntry, DormOutfitComponentLoad},
    {ModelSwapComponentEntry, ModelSwapComponentLoad},
    {PartsHideComponentEntry, PartsHideComponentLoad}
}};

CabbirdStatusV1 Status(std::uint32_t code) noexcept { return {code,0,{}}; }
CabbirdStatusV1 CABBIRD_CALL Load(const CabbirdHostApiV1* host,void** output) noexcept {
    if (!host || !output) return Status(CABBIRD_STATUS_V1_INVALID_ARGUMENT);
    *output = nullptr;
    try {
        auto* core = cabbird::sdk::Host(host).Query<CabbirdCoreServiceV1>(CABBIRD_CORE_SERVICE_V1_ID).get();
        std::filesystem::path package;
        auto check = cabbird::plugins::CheckSuitePackages(core, {
            "AppearanceTools", "SpecialDormOutfit", "DormOutfit", "ModelSwap", "PartsHide"}, package);
        if (!Succeeded(check)) return check;
        auto c = std::make_unique<Combined>(host);
        for (std::size_t i = 0; i < factories.size(); ++i) {
            const auto status = factories[i].entry(&c->components[i].descriptor);
            if (!Succeeded(status)) return status;
        }
        auto& main = c->components.front();
        const auto status = factories.front().load(host, &main.context, c->navigation);
        if (!Succeeded(status)) {
            if (main.context) main.descriptor.on_unload(main.context);
            return status;
        }
        *output = c.release();
        return Ok();
    } catch (...) { return Status(CABBIRD_STATUS_V1_FAILED); }
}

CabbirdStatusV1 CABBIRD_CALL Start(void* raw) noexcept {
    if (!raw) return Status(CABBIRD_STATUS_V1_INVALID_ARGUMENT);
    auto& c = *static_cast<Combined*>(raw);
    if (c.startAttempted) return Status(CABBIRD_STATUS_V1_CONFLICT);
    c.startAttempted = true;
    try {
        // Keep even a partially started context alive: its Load may already
        // have registered a Game cleanup. Rollback drains those before Unload.
        for (std::size_t i = 0; i < factories.size(); ++i) {
            auto& part = c.components[i];
            if (i != 0) {
                const auto status = factories[i].load(c.host, &part.context, c.navigation);
                if (!Succeeded(status)) return status;
            }
            if (i == static_cast<std::size_t>(AppearancePage::Special))
                SpecialDormBindOwnership(part.context, c.components.front().context, AppearanceAuthenticOwnership);
            const auto status = part.descriptor.on_start(part.context);
            if (!Succeeded(status)) return status;
            ++c.started;
        }
        const auto restored = c.navigation.Restore();
        if (!Succeeded(restored)) return restored;
        // No migration worker may outlive a failed component registration.
        if (!QueueAppearanceMigration(c.components.front().context) ||
            !QueueSpecialDormMigration(c.components[static_cast<std::size_t>(AppearancePage::Special)].context))
            return Status(CABBIRD_STATUS_V1_FAILED);
        return Ok();
    } catch (...) { return Status(CABBIRD_STATUS_V1_FAILED); }
}

CabbirdStatusV1 CABBIRD_CALL Stop(void* raw, std::uint32_t deadline) noexcept {
    if (!raw) return Status(CABBIRD_STATUS_V1_INVALID_ARGUMENT);
    auto& c = *static_cast<Combined*>(raw);
    while (c.started) {
        auto& part = c.components[c.started - 1];
        const auto status = part.descriptor.on_stop(part.context, deadline);
        if (!Succeeded(status)) return status;
        --c.started;
    }
    return Ok();
}

void CABBIRD_CALL Unload(void* raw) noexcept {
    std::unique_ptr<Combined> c(static_cast<Combined*>(raw));
    if (!c) return;
    // RollbackActivation skips on_stop and revokes the whole scope (including
    // schemas) before on_unload. Stop the live prefix locally, never re-release.
    c->navigation.revoked = true;
    if (c->started) static_cast<void>(Stop(c.get(), 0));
    for (auto it = c->components.rbegin(); it != c->components.rend(); ++it)
        if (it->context) it->descriptor.on_unload(it->context);
}

void CABBIRD_CALL Update(void* raw, double delta) noexcept {
    auto& c = *static_cast<Combined*>(raw);
    const auto begin = std::chrono::steady_clock::now();
    auto previous = begin;
    std::array<long long, AppearanceNavigation::count> elapsed{};
    for (std::size_t i = 0; i < c.started; ++i) {
        auto& part = c.components[i];
        part.descriptor.on_update(part.context, delta);
        const auto now = std::chrono::steady_clock::now();
        elapsed[i] = std::chrono::duration_cast<std::chrono::microseconds>(now - previous).count();
        previous = now;
    }
    if (previous - begin >= std::chrono::milliseconds(50) && previous >= c.nextTimingLog) {
        c.nextTimingLog = previous + std::chrono::seconds(10);
        const auto core = cabbird::sdk::Host(c.host).Query<CabbirdCoreServiceV1>(CABBIRD_CORE_SERVICE_V1_ID);
        if (core && core.get()->log) {
            char message[256]{};
            std::snprintf(message, sizeof(message),
                "AppearanceSuite: appearance_us=%lld special_us=%lld dorm_us=%lld model_us=%lld parts_us=%lld",
                elapsed[0], elapsed[1], elapsed[2], elapsed[3], elapsed[4]);
            core.get()->log(core.get()->user, CABBIRD_CORE_LOG_LEVEL_V1_WARNING, StringView(message));
        }
    }
}

void CABBIRD_CALL Draw(void* raw, const CabbirdUiServiceV1* ui) noexcept {
    auto& c = *static_cast<Combined*>(raw);
    if (c.started != c.components.size() || !ui || !c.navigation.BeginDraw()) return;
    auto& part = c.components[c.navigation.current];
    part.descriptor.on_draw(part.context, ui);
    c.navigation.EndDraw();
}
}
CABBIRD_SDK_EXPORT CabbirdStatusV1 CABBIRD_CALL CabbirdPluginEntryV1(CabbirdPluginDescriptorV1* descriptor) {
    if(!descriptor||descriptor->struct_size<sizeof(*descriptor)||descriptor->api_major!=CABBIRD_PLUGIN_API_V1_MAJOR)
        return Status(CABBIRD_STATUS_V1_INVALID_ARGUMENT);
    *descriptor={sizeof(*descriptor),CABBIRD_PLUGIN_API_V1_MAJOR,CABBIRD_PLUGIN_API_V1_MINOR,
        cabbird::sdk::StringView("carolbicsi.appearance-suite"),cabbird::sdk::StringView("Appearance Suite (5-in-1)"),
        cabbird::sdk::StringView("Cabbird / DayDreamerDD / Lazarites / 1pineappleduck / Sakuya / Nemophila / LeiACcccc / CarolBicsi"),cabbird::sdk::StringView("1.4.3"),
        Load,Start,Stop,Unload,Update,Draw};
    cabbird::plugins::usage::Attach(*descriptor);
    return cabbird::sdk::Ok();
}
