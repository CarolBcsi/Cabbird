#include "cabbird/plugin_enablement.hpp"

#include <Windows.h>

#include <nlohmann/json.hpp>

#include <algorithm>
#include <deque>
#include <fstream>
#include <set>

namespace cabbird {
namespace {

bool InitiallyEnabled(const PluginEnablementState& state, const PluginCatalogEntry& entry) {
    if (state.default_enabled) return true;
#if defined(CABBIRD_DEFAULT_PLUGIN_ID) && defined(CABBIRD_DEFAULT_PLUGIN_PACKAGE)
    return entry.LoadCandidate() && entry.Id() == CABBIRD_DEFAULT_PLUGIN_ID &&
           entry.package_root.filename() == CABBIRD_DEFAULT_PLUGIN_PACKAGE;
#else
    (void)entry;
    return false;
#endif
}

bool LoadPluginStates(
    const nlohmann::json& json, PluginEnablementState& state, std::string* error) {
    if (!json.is_object() || json.size() > 10000) {
        if (error) *error = "plugin enablement map is invalid";
        return false;
    }
    for (auto iterator = json.begin(); iterator != json.end(); ++iterator) {
        if (!iterator.value().is_boolean() || iterator.key().empty() ||
            iterator.key().size() > 255) {
            if (error) *error = "plugin enablement entry is invalid";
            return false;
        }
        state.plugins.emplace(iterator.key(), iterator.value().get<bool>());
    }
    return true;
}

void CollectDependencies(
    const PluginCatalogSnapshot& catalog, std::string_view id,
    std::set<std::string>& visited, const PluginEnablementState* existing = nullptr) {
    if (!visited.insert(std::string(id)).second) return;
    const auto* entry = catalog.Find(id);
    if (entry == nullptr || !entry->manifest) return;
    for (const auto& dependency : entry->manifest->dependencies) {
        if (dependency.optional) continue;
        if (existing) {
            const auto flag = existing->plugins.find(dependency.id);
            if (flag != existing->plugins.end() && !flag->second) continue;
        }
        CollectDependencies(catalog, dependency.id, visited, existing);
    }
}

void DisableDependents(
    const PluginCatalogSnapshot& catalog, PluginEnablementState& state,
    std::string_view id, std::set<std::string>& visited) {
    if (!visited.insert(std::string(id)).second) return;
    state.plugins[std::string(id)] = false;
    for (const auto& candidate : catalog.Entries()) {
        if (!candidate.manifest) continue;
        const bool depends = std::any_of(
            candidate.manifest->dependencies.begin(), candidate.manifest->dependencies.end(),
            [&](const auto& dependency) { return !dependency.optional && dependency.id == id; });
        if (depends) DisableDependents(catalog, state, candidate.manifest->id, visited);
    }
}

}  // namespace

PluginEnablementStore::PluginEnablementStore(std::filesystem::path file)
    : file_(std::move(file)) {}

bool PluginEnablementStore::Load(std::string* error) {
    try {
        std::error_code file_error;
        if (!std::filesystem::exists(file_, file_error)) {
            if (file_error) throw std::runtime_error("plugin enablement file is unavailable");
            state_ = {};
            return Save(error);
        }
        if (std::filesystem::file_size(file_, file_error) > 1024U * 1024U || file_error) {
            if (error) *error = "plugin enablement file is too large";
            return false;
        }
        std::ifstream input(file_, std::ios::binary);
        const nlohmann::json json = nlohmann::json::parse(input);
        if (!json.is_object() || json.size() != 3 ||
            !json.contains("schemaVersion") || json.at("schemaVersion") != 1 ||
            !json.contains("defaultEnabled") || !json.at("defaultEnabled").is_boolean() ||
            !json.contains("plugins")) {
            if (error) *error = "plugin enablement document is invalid";
            return false;
        }
        PluginEnablementState loaded;
        loaded.default_enabled = json.at("defaultEnabled").get<bool>();
        if (!LoadPluginStates(json.at("plugins"), loaded, error)) return false;
        state_ = std::move(loaded);
        return true;
    } catch (const std::exception& exception) {
        if (error) *error = exception.what();
        return false;
    }
}

bool PluginEnablementStore::Save(std::string* error) const {
    try {
        if (state_.plugins.size() > 10000) throw std::runtime_error("plugin enablement map is too large");
        nlohmann::json plugins = nlohmann::json::object();
        for (const auto& [id, enabled] : state_.plugins) plugins[id] = enabled;
        nlohmann::json json{{"schemaVersion", 1},
            {"defaultEnabled", state_.default_enabled}, {"plugins", std::move(plugins)}};
        std::error_code file_error;
        std::filesystem::create_directories(file_.parent_path(), file_error);
        if (file_error) throw std::runtime_error("enablement directory create failed");
        const std::string document = json.dump(2) + '\n';
        if (document.size() > 1024U * 1024U) throw std::runtime_error("plugin enablement file is too large");
        const auto temporary = file_.wstring() + L".tmp-" + std::to_wstring(GetCurrentProcessId());
        std::ofstream output(temporary, std::ios::binary | std::ios::trunc);
        output << document;
        output.flush();
        output.close();
        if (!output || !MoveFileExW(temporary.c_str(), file_.c_str(),
                MOVEFILE_REPLACE_EXISTING | MOVEFILE_WRITE_THROUGH)) {
            std::filesystem::remove(temporary, file_error);
            throw std::runtime_error(output ? "plugin enablement publish failed"
                                            : "plugin enablement write failed");
        }
        return true;
    } catch (const std::exception& exception) {
        if (error) *error = exception.what();
        return false;
    }
}

bool PluginEnablementStore::SetPluginEnabled(
    const PluginCatalogSnapshot& catalog, std::string_view plugin_id,
    bool enabled, std::string* error) {
    if (catalog.Find(plugin_id) == nullptr) {
        if (error) *error = "plugin is not present in the catalog";
        return false;
    }
    // Publish the in-memory decision only after the same set is on disk.
    PluginEnablementStore next = *this;
    const auto publish = [&] {
        if (!next.Save(error)) return false;
        state_ = std::move(next.state_);
        return true;
    };
    std::set<std::string> visited;
    if (!enabled) {
        DisableDependents(catalog, next.state_, plugin_id, visited);
        return publish();
    }

    // Only the requested closure can override explicit disables. Include it in
    // the comparison so two new requirements cannot conflict with each other.
    CollectDependencies(catalog, plugin_id, visited);
    auto intended = visited;
    for (const auto& entry : catalog.Entries()) {
        if (!entry.LoadCandidate() || !entry.manifest) continue;
        const auto flag = state_.plugins.find(entry.Id());
        if (flag == state_.plugins.end() ? InitiallyEnabled(state_, entry) : flag->second)
            CollectDependencies(catalog, entry.Id(), intended, &state_);
    }
    for (const auto& id : visited) {
        const auto* target = catalog.Find(id);
        if (!target) {
            if (error) *error = "required dependency is not available: " + id;
            return false;
        }
        for (const auto& other : intended) {
            if (other == id) continue;
            const auto* peer = catalog.Find(other);
            if (peer && target->manifest->ConflictsWith(*peer->manifest)) {
                if (error) *error = "plugin conflict: " + id + " cannot coexist with " + other;
                return false;
            }
        }
    }
    for (const auto& id : visited) next.state_.plugins[id] = true;
    return publish();
}

std::map<std::string, PluginEnablementDecision, std::less<>>
PluginEnablementStore::Resolve(const PluginCatalogSnapshot& catalog) const {
    std::map<std::string, PluginEnablementDecision, std::less<>> decisions;
    std::map<std::string, std::vector<std::string>, std::less<>> consumers;
    std::set<std::string> blocked;
    std::deque<std::string> pending;
    for (const auto& entry : catalog.Entries()) {
        if (!entry.manifest) continue;
        const auto configured = state_.plugins.find(entry.manifest->id);
        decisions[entry.manifest->id] = {
            configured == state_.plugins.end() ? InitiallyEnabled(state_, entry) : configured->second,
            configured != state_.plugins.end(),
            configured == state_.plugins.end() ? "enablement default" : "enablement override"};
        if (configured != state_.plugins.end() && !configured->second &&
            blocked.insert(entry.manifest->id).second) {
            pending.push_back(entry.manifest->id);
        }
        for (const auto& dependency : entry.manifest->dependencies) {
            if (!dependency.optional) consumers[dependency.id].push_back(entry.manifest->id);
        }
    }
    // Propagate explicit disables first. Otherwise A requiring B can repeatedly
    // enable B while B's explicitly disabled dependency C turns it off.
    while (!pending.empty()) {
        const auto& id = pending.front();
        for (const auto& dependent : consumers[id]) {
            if (!blocked.insert(dependent).second) continue;
            auto& decision = decisions.at(dependent);
            decision.enabled = false;
            decision.reason = "disabled because dependency " + id + " is disabled";
            pending.push_back(dependent);
        }
        pending.pop_front();
    }
    // Only remaining enabled roots can pull in default-off requirements.
    // Graph validity, including cycle diagnostics, stays with the resolver.
    for (const auto& [id, decision] : decisions) {
        if (decision.enabled) pending.push_back(id);
    }
    while (!pending.empty()) {
        const auto* entry = catalog.Find(pending.front());
        pending.pop_front();
        if (!entry) continue;
        for (const auto& dependency : entry->manifest->dependencies) {
            if (dependency.optional) continue;
            const auto found = decisions.find(dependency.id);
            if (found == decisions.end() || found->second.enabled) continue;
            found->second.enabled = true;
            found->second.reason = "enabled as dependency of " + entry->manifest->id;
            pending.push_back(dependency.id);
        }
    }
    return decisions;
}

}  // namespace cabbird
