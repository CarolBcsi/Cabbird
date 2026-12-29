#include "../shared/activity_provider.hpp"
#include <cctype>

#include "cabbird/plugin_support/responsive_list.hpp"
#include "cabbird/plugin_support/spatial.hpp"
#include "cabbird/plugin_support/page_controls.hpp"

namespace {
using namespace cabbird::plugins;
struct Settings {
    std::array<int, 5> categories{1, 1, 1, 1, 1};
    int searchEnabled{}, relative{}, track{};
    std::string search;
    std::array<double, 3> position{};
    float landingHeight{}, maximumDistance{}, width{720}, height{700};
    std::uint32_t page{}, pageSize{12};
    bool operator==(const Settings&) const = default;
};
NLOHMANN_DEFINE_TYPE_NON_INTRUSIVE(Settings, categories, searchEnabled, relative, track, search, position,
                                   landingHeight, maximumDistance, width, height, page, pageSize)
Json Schema() {
    return ObjectSchema({{"categories", ArraySchema(5, ToggleSchema())},
                         {"searchEnabled", ToggleSchema()},
                         {"relative", ToggleSchema()},
                         {"track", ToggleSchema()},
                         {"search", {{"type", "string"}, {"maxLength", 255}}},
                         {"position", ArraySchema(3, NumberSchema(-1e6, 1e6))},
                         {"landingHeight", NumberSchema(-2, 5)},
                         {"maximumDistance", NumberSchema(0, 10000)},
                         {"width", NumberSchema(100, 8192)},
                         {"height", NumberSchema(100, 8192)},
                         {"page", {{"type", "integer"}, {"minimum", 0}, {"maximum", 1000000}}},
                         {"pageSize", {{"type", "integer"}, {"minimum", 1}, {"maximum", 64}}}});
}
bool Valid(const Settings& s) {
    return std::all_of(s.categories.begin(), s.categories.end(), Toggle) && Toggle(s.searchEnabled) &&
           Toggle(s.relative) && Toggle(s.track) && s.search.size() < 256 &&
           s.search.find('\0') == std::string::npos && InRange(s.position, -1e6, 1e6) &&
           Range(s.landingHeight, -2, 5) && Range(s.maximumDistance, 0, 10000) && Range(s.width, 100, 8192) &&
           Range(s.height, 100, 8192) && s.page <= 1000000 && s.pageSize >= 1 && s.pageSize <= 64;
}
struct Model {
    CabbirdUnityPlayerSnapshotV1 player{sizeof(player)};
    std::shared_ptr<const EntityFrame> entities;
    std::shared_ptr<const EntityIdentities> identities;
};
enum class Panel { List, Filters, Move };
struct Context {
    explicit Context(const CabbirdHostApiV1* host) : text(host) {}
    cabbird::sdk::Localizer text;
    ConfigStore config;
    const CabbirdCoreServiceV1* core{};
    const CabbirdUiServiceV1* ui{};
    const CabbirdUnityPlayerServiceV1* player{};
    const CabbirdUnityEntitiesServiceV1* entities{};
    const CabbirdUnityTransformServiceV1* transforms{};
    Settings settings;
    Panel panel{};
    std::optional<std::array<double, 3>> invalidPosition;
    std::atomic<MoveState> lastMove{MoveState::Idle};
    std::atomic_bool tracking{}, refresh{}, busy{};
    std::atomic<std::shared_ptr<const EntityMove>> intent;
    std::atomic<std::shared_ptr<const Model>> model;
    std::shared_ptr<const EntityFrame> gameEntities;
    std::shared_ptr<const EntityIdentities> gameIdentities;
    EntityMover mover;
    MoveKind activeKind{};  // Game thread, paired with the mover's delayed verification.
    std::uint64_t scene{}, selected{}, selectedScene{};
    EntityIdentity selectedIdentity;
    double scanRemaining{}, scanStep{}, trackingElapsed{};
    bool windowInitialized{}, worldActive{}, bindingFailureLogged{}, saveFailureLogged{};
};
void LogFailure(Context& c, std::string_view message) {
    if (c.core && c.core->log)
        c.core->log(c.core->user, CABBIRD_CORE_LOG_LEVEL_V1_WARNING, StringView(message));
}
std::string MoveFailure(Context& c, MoveState state) {
    switch (state) {
        case MoveState::Reverted:
            return c.text.Text("result.reverted", "The game moved the entity away from the target");
        case MoveState::Unavailable:
            return c.text.Text("result.unavailable", "Entity teleport service unavailable");
        case MoveState::Refused:
            return c.text.Text("result.refused", "The game or host refused the teleport");
        case MoveState::Expired:
            return c.text.Text("result.expired", "The target expired, select an entity from the refreshed list");
        case MoveState::Invalid:
            return c.text.Text("result.invalid", "Coordinates must be finite and within +/-1e6");
        default:
            return {};
    }
}
void FinishMove(Context& c) {
    const auto state = c.mover.Result().state;
    if (state == MoveState::Held)
        cabbird::plugins::usage::Used(c.activeKind == MoveKind::ToPlayer ? 4 : c.activeKind == MoveKind::Relative ? 2 : 1);
    if (state == MoveState::Expired) c.refresh.store(true);
    c.lastMove.store(state);
    c.busy.store(false);
    if (const auto message = MoveFailure(c, state); !message.empty()) LogFailure(c, message);
}
double Distance(const double a[3], const double b[3]) {
    double sum{};
    for (int axis = 0; axis < 3; ++axis) {
        const auto d = a[axis] - b[axis];
        sum += d * d;
    }
    return std::sqrt(sum);
}
bool Matches(const Settings& s, const EntityRow& row, const CabbirdUnityPlayerSnapshotV1& player) {
    const auto& e = row.entity;
    if (!e.entity_id || e.entity_id == player.entity_id || (e.flags & CABBIRD_UNITY_ENTITY_V1_LOCAL_PLAYER) ||
        !(e.flags & CABBIRD_UNITY_ENTITY_V1_VALID) || (e.flags & CABBIRD_UNITY_ENTITY_V1_STALE) ||
        !s.categories[e.kind < 5 ? e.kind : 0])
        return false;
    if (s.maximumDistance > 0 &&
        (!PlayerValid(player) || Distance(e.bounds_center, player.position) > s.maximumDistance))
        return false;
    if (s.searchEnabled && !s.search.empty()) {
        const auto found = std::search(row.label.begin(), row.label.end(), s.search.begin(), s.search.end(),
                                       [](char left, char right) {
                                           return std::tolower(static_cast<unsigned char>(left)) ==
                                                  std::tolower(static_cast<unsigned char>(right));
                                       });
        if (found == row.label.end())
            return false;
    }
    return true;
}
void Queue(Context& c, const Model& model, std::uint64_t entity, MoveKind kind) {
    if (!model.identities || !model.identities->contains(entity))
        return;
    auto move = std::make_shared<EntityMove>();
    move->kind = kind;
    move->entity = entity;
    move->scene = model.player.generation;
    move->player = model.player.entity_id;
    move->identity = model.identities->at(entity);
    move->position = kind == MoveKind::ToPlayer ? std::array<double, 3>{0, c.settings.landingHeight, 0}
                                                : c.settings.position;
    if (c.busy.exchange(true)) return;
    c.lastMove.store(MoveState::Pending);
    c.intent.store(std::move(move));
}
void CABBIRD_CALL Update(void* raw, double delta) noexcept {
    try {
        auto& c = *static_cast<Context*>(raw);
        const auto player = ReadPlayer(c.player);
        const bool live = PlayerValid(player);
        if (c.scene != player.generation || !live) {
            c.gameEntities.reset();
            c.gameIdentities.reset();
            c.scanRemaining = 0;
            c.scene = player.generation;
        }
        if (live && (!c.worldActive || !c.gameEntities))
            c.refresh.store(true);
        c.worldActive = live;
        if (c.mover.Busy()) {
            c.mover.Tick(player, c.entities, c.transforms);
            if (!c.mover.Busy()) FinishMove(c);
        }
        if (const auto intent = c.intent.exchange({})) {
            c.activeKind = intent->kind;
            c.mover.Apply(*intent, player, c.entities, c.transforms);
            if (!c.mover.Busy()) FinishMove(c);
        }
        if (PlayerValid(player) && c.entities) {
            if (c.refresh.exchange(false)) {
                c.scanRemaining = 0.8;
                c.scanStep = 0.4;
            }
            if (c.tracking.load()) {
                c.trackingElapsed += std::max(0.0, delta);
                if (c.trackingElapsed >= 1) {
                    c.trackingElapsed = 0;
                    c.scanRemaining = 0.8;
                    c.scanStep = 0.4;
                }
            }
            if (c.scanRemaining > 0) {
                if (c.entities->set_want_labels)
                    c.entities->set_want_labels(c.entities->user, 1);
                c.scanRemaining -= std::max(0.0, delta);
                c.scanStep += std::max(0.0, delta);
                if (c.scanStep >= 0.4) {
                    c.scanStep = 0;
                    auto frame = std::make_shared<EntityFrame>();
                    frame->player = player;
                    ReadEntities(c.entities, *frame);
                    c.gameIdentities = std::make_shared<EntityIdentities>(c.mover.Capture(*frame));
                    if (!c.mover.Ready() && !c.bindingFailureLogged) {
                        c.bindingFailureLogged = true;
                        LogFailure(c, c.text.Text("error.binding", "Could not validate the game's entity teleport methods"));
                    }
                    c.gameEntities = std::move(frame);
                }
            }
        }
        auto model = std::make_shared<Model>();
        model->player = player;
        model->entities = c.gameEntities;
        model->identities = c.gameIdentities;
        c.model.store(std::move(model));
    } catch (...) {
    }
}
void DrawContent(Context& c) {
    const auto* ui = c.ui;
    auto& s = c.settings;
    Window window(ui, c.text.Label("window.title", "Entity Teleport", "entity-teleport"), s.width, s.height,
                  c.windowInitialized);
    if (!window)
        return;
    const auto model = c.model.load();
    const bool live = model && PlayerValid(model->player);
    const bool available = live && !c.busy.load() && c.transforms && c.entities && c.mover.Available();
    const auto show = ui->text_wrapped ? ui->text_wrapped : ui->text;
    const auto line = [&](const std::string& label) { show(ui->user, StringView(label)); };
    const auto same = [&] { if (ui->same_line) ui->same_line(ui->user, 0, -1); };
    const auto button = [&](const std::string& label, bool enabled = true) {
        return ui->button_enabled(ui->user, StringView(label), 0, 0, enabled) != 0;
    };
    const auto tab = [&](const std::string& label, Panel page) {
        if (ui->button_selected ? ui->button_selected(ui->user, StringView(label), 0, 0, c.panel == page, 1)
                                : button(label, c.panel != page)) c.panel = page;
    };
    tab(c.text.Text("panel.entities", "Targets"), Panel::List);
    same();
    tab(c.text.Text("panel.filters", "Filters"), Panel::Filters);
    same();
    tab(c.text.Text("panel.move", "Move to coordinates"), Panel::Move);
    const auto moveState = c.lastMove.load();
    if (moveState == MoveState::Held) line(c.text.Text("result.held", "Target position verified"));
    else if (moveState == MoveState::Pending) line(c.text.Text("result.pending", "Checking target position"));
    else if (const auto error = MoveFailure(c, moveState); !error.empty()) line(error);
    if (c.panel == Panel::Filters) {
        auto check = [&](const char* key, const char* english, int& value) {
            if (ui->checkbox(ui->user, StringView(c.text.Text(key, english)), &value)) s.page = 0;
        };
        check("kind.unknown", "Unclassified", s.categories[0]);
        same();
        check("kind.player", "Players and roles", s.categories[1]);
        same();
        check("kind.monster", "Monsters", s.categories[2]);
        same();
        check("kind.npc", "NPCs", s.categories[3]);
        same();
        check("kind.world", "World objects", s.categories[4]);
        if (ui->slider_float(ui->user, StringView(c.text.Text("settings.maximum_distance", "Distance from you (m), 0 = any")),
                              &s.maximumDistance, 0, 10000)) s.page = 0;
        ui->slider_float(ui->user, StringView(c.text.Text("settings.landing_height", "Height relative to you (m)")),
                         &s.landingHeight, -2, 5);
        if (ui->input_uint32(ui->user, StringView(c.text.Text("settings.page_size", "Rows per page (1-64)")),
                             &s.pageSize, 1, 4)) {
            s.pageSize = std::clamp(s.pageSize, 1u, 64u);
            s.page = 0;
        }
        return;
    }
    if (c.panel == Panel::List) {
        if (button(c.text.Text("action.refresh", "Refresh targets"), live && c.entities)) {
            c.lastMove.store(MoveState::Idle);
            c.refresh.store(true);
        }
        same();
        ui->checkbox(ui->user, StringView(c.text.Text("settings.track", "Refresh every second")), &s.track);
        std::array<char, 256> input{};
        std::memcpy(input.data(), s.search.data(), s.search.size());
        if (ui->input_text(ui->user, StringView(c.text.Text("settings.search", "Find by name")), input.data(), input.size(), 0)) {
            s.search = input.data();
            s.searchEnabled = !s.search.empty();
            s.page = 0;
        }
        if (!s.search.empty()) {
            if (ui->checkbox(ui->user, StringView(c.text.Text("settings.search_enabled", "Filter by this name")), &s.searchEnabled)) s.page = 0;
            same();
            if (button(c.text.Text("action.clear", "Clear search"))) {
                s.search.clear();
                s.searchEnabled = 0;
                s.page = 0;
            }
        }
    }
    const auto frame = model ? model->entities : nullptr;
    if (!frame || c.selectedScene != model->player.generation) {
        c.selected = 0;
        if (model) c.selectedScene = model->player.generation;
    }
    const auto known = [&](const EntityRow& row) {
        return model->identities && model->identities->contains(row.entity.entity_id);
    };
    const auto name = [&](const EntityRow& row) {
        return row.label.empty() ? c.text.Text("table.unnamed", "Unnamed target") : row.label;
    };
    const EntityRow* chosen{};
    const EntityRow* nearest{};
    double best{};
    std::vector<const EntityRow*> rows;
    if (frame) {
        rows.reserve(frame->rows.size());
        for (const auto& row : frame->rows) {
            if (!Matches(s, row, model->player)) continue;
            rows.push_back(&row);
            if (!known(row)) continue;
            if (row.entity.entity_id == c.selected && model->identities->at(c.selected) == c.selectedIdentity)
                chosen = &row;
            if (live) {
                const auto distance = Distance(row.entity.bounds_center, model->player.position);
                if (!nearest || distance < best) { nearest = &row; best = distance; }
            }
        }
    }
    if (!chosen) c.selected = 0;
    if (c.panel == Panel::Move) {
        if (chosen) line(Format(c.text, "status.selected", "Target: {0}", {name(*chosen)}));
        else if (button(c.text.Text("action.choose", "Choose a target first"))) c.panel = Panel::List;
        ui->checkbox(ui->user, StringView(c.text.Text("settings.relative", "Offset from the target's position")), &s.relative);
        auto position = c.invalidPosition.value_or(s.position);
        ui->input_double(ui->user, StringView(c.text.Text("settings.x", "X")), &position[0], 0, 0);
        ui->input_double(ui->user, StringView(c.text.Text("settings.y", "Y (up)")), &position[1], 0, 0);
        ui->input_double(ui->user, StringView(c.text.Text("settings.z", "Z")), &position[2], 0, 0);
        if (ValidVector(position.data())) {
            s.position = position;
            c.invalidPosition.reset();
        } else {
            c.invalidPosition = position;
            line(MoveFailure(c, MoveState::Invalid));
        }
        const auto label = s.relative ? c.text.Text("action.offset", "Move by this offset") : c.text.Text("action.move", "Move to these coordinates");
        if (button(label, available && !c.invalidPosition && chosen))
            Queue(c, *model, c.selected, s.relative ? MoveKind::Relative : MoveKind::Absolute);
        return;
    }
    if (!frame) {
        line(c.text.Text("table.empty", "Enter the world and refresh targets"));
        return;
    }
    if (rows.empty()) {
        line(c.text.Text("table.no_match", "No targets. Check filters and refresh"));
        return;
    }
    if (!live) line(c.text.Text("table.empty", "Enter the world and refresh targets"));
    else if (!nearest) line(c.text.Text("table.unavailable", "Refresh targets to check which ones can move"));
    if (nearest) {
        if (button(c.text.Text("action.nearest", "Bring nearest to me"), available))
            Queue(c, *model, nearest->entity.entity_id, MoveKind::ToPlayer);
        same();
        line(Format(c.text, "table.nearest", "{0} · {1} m", {name(*nearest), Number(best, 1)}));
    }
    ui->separator(ui->user);
    std::size_t page = s.page;
    DrawPageControls(ui, c.text, rows.size(), s.pageSize, page, "entities");
    s.page = static_cast<std::uint32_t>(page);
    const auto first = page * s.pageSize;
    const auto end = std::min(first + s.pageSize, rows.size());
    const bool scroll = end - first > 3 && ui->begin_child && ui->end_child;
    if (!scroll || BeginResponsiveList(ui, "entity-targets", 0)) {
        for (auto index = first; index < end; ++index) {
            const auto& row = *rows[index];
            const auto id = std::to_string(row.entity.entity_id);
            const auto* center = row.entity.bounds_center;
            line(live ? Format(c.text, "table.nearest", "{0} · {1} m",
                               {name(row), Number(Distance(center, model->player.position), 1)}) : name(row));
            line(Format(c.text, "table.bounds", "Center: {0}, {1}, {2}",
                        {Number(center[0], 1), Number(center[1], 1), Number(center[2], 1)}));
            if (nearest && !known(row))
                line(c.text.Text("table.cannot_move", "Cannot move this target. Try refreshing"));
            if (button(c.text.Label("action.bring", "Bring to me", "bring-" + id), available && known(row)))
                Queue(c, *model, row.entity.entity_id, MoveKind::ToPlayer);
            same();
            if (button(c.text.Label("action.select", "Set coordinates", "select-" + id), known(row))) {
                c.selected = row.entity.entity_id;
                c.selectedIdentity = model->identities->at(c.selected);
                if (!c.busy.load()) c.lastMove.store(MoveState::Idle);
                c.panel = Panel::Move;
            }
            if (index + 1 != end) ui->separator(ui->user);
        }
    }
    if (scroll) ui->end_child(ui->user);
}
void CABBIRD_CALL Draw(void* raw, const CabbirdUiServiceV1*) noexcept {
    try {
        auto& c = *static_cast<Context*>(raw);
        const auto before = c.settings;
        DrawContent(c);
        if (c.settings != before) {
            c.tracking.store(c.settings.track != 0);
            if (!c.config.Queue(Json(c.settings)) && !c.saveFailureLogged) {
                c.saveFailureLogged = true;
                LogFailure(c, c.text.Text("error.save", "Could not save entity teleport settings"));
            }
        }
    } catch (...) {
    }
}
CabbirdStatusV1 CABBIRD_CALL Load(const CabbirdHostApiV1* host, void** output) noexcept {
    if (!host || !output)
        return Status(CABBIRD_STATUS_V1_INVALID_ARGUMENT);
    *output = nullptr;
    try {
        auto c = std::make_unique<Context>(host);
        c->core = Query<CabbirdCoreServiceV1>(host, CABBIRD_CORE_SERVICE_V1_ID);
        c->ui = Query<CabbirdUiServiceV1>(host, CABBIRD_UI_SERVICE_V1_ID);
        if (!UiAvailable(c->ui))
            return Status(CABBIRD_STATUS_V1_UNAVAILABLE);
        const auto status = c->config.Bind(host, "entity-teleport-settings", Schema());
        if (!Succeeded(status))
            return status;
        try {
            if (const auto json = c->config.Read()) {
                const auto loaded = json->get<Settings>();
                if (Valid(loaded))
                    c->settings = loaded;
            }
        } catch (...) {
        }
        c->player = Query<CabbirdUnityPlayerServiceV1>(host, CABBIRD_UNITY_PLAYER_SERVICE_V1_ID);
        if (c->player && !c->player->snapshot)
            c->player = nullptr;
        c->entities = Query<CabbirdUnityEntitiesServiceV1>(host, CABBIRD_UNITY_ENTITIES_SERVICE_V1_ID);
        if (c->entities && (!c->entities->lookup || !c->entities->entity_count || !c->entities->entity_at))
            c->entities = nullptr;
        c->transforms = Query<CabbirdUnityTransformServiceV1>(host, CABBIRD_UNITY_TRANSFORM_SERVICE_V1_ID);
        if (c->transforms && (!c->transforms->resolve || !c->transforms->position))
            c->transforms = nullptr;
        c->mover.Bind(host);
        if (!c->player || !c->entities || !c->transforms || !c->mover.Available())
            LogFailure(*c, c->text.Text("error.services", "Entity teleport services unavailable"));
        c->tracking.store(c->settings.track != 0);
        *output = c.release();
        return cabbird::sdk::Ok();
    } catch (...) {
        return Status(CABBIRD_STATUS_V1_FAILED);
    }
}
CabbirdStatusV1 CABBIRD_CALL Start(void*) noexcept {
    return cabbird::sdk::Ok();
}
CabbirdStatusV1 CABBIRD_CALL Stop(void* raw, std::uint32_t) noexcept {
    auto& c = *static_cast<Context*>(raw);
    if (c.config.Stop())
        return cabbird::sdk::Ok();
    try { LogFailure(c, c.text.Text("error.save", "Could not save entity teleport settings")); } catch (...) {}
    return Status(CABBIRD_STATUS_V1_FAILED);
}
void CABBIRD_CALL Unload(void* raw) noexcept {
    try {
        delete static_cast<Context*>(raw);
    } catch (...) {
    }
}
}  // namespace
CABBIRD_SDK_EXPORT CabbirdStatusV1 CABBIRD_CALL CabbirdPluginEntryV1(CabbirdPluginDescriptorV1* d) {
    if (!d || d->struct_size < sizeof(*d))
        return {CABBIRD_STATUS_V1_INVALID_ARGUMENT, 0, {}};
    *d = {sizeof(*d),
          CABBIRD_PLUGIN_API_V1_MAJOR,
          CABBIRD_PLUGIN_API_V1_MINOR,
          cabbird::sdk::StringView("cabbird.entity-teleport"),
          cabbird::sdk::StringView("Entity Teleport"),
          cabbird::sdk::StringView("Cabbird / CarolBicsi"),
          cabbird::sdk::StringView("1.0.4"),
          Load,
          Start,
          Stop,
          Unload,
          Update,
          Draw};
    cabbird::plugins::usage::Attach(*d);
    return cabbird::sdk::Ok();
}
