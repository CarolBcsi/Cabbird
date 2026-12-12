#pragma once

#include <algorithm>
#include <array>
#include <filesystem>
#include <fstream>
#include <string>
#include <unordered_map>
#include <unordered_set>
#include <utility>
#include <vector>
#include <nlohmann/json.hpp>

namespace homeinventory::owned {
using Json = nlohmann::json;
using Names = std::unordered_map<std::string, std::string>;

inline Names LoadNames(const std::filesystem::path& path) {
    Names names;
    std::ifstream file(path, std::ios::binary);
    if (!file) return names;
    const auto rows = Json::parse(file, nullptr, false);
    if (!rows.is_array()) return names;
    for (const auto& row : rows) {
        if (row.contains("id") && row["id"].is_number_integer() && row.contains("name") && row["name"].is_string())
            names.emplace(row["id"].dump(), row["name"].get<std::string>());
    }
    return names;
}

struct Row {
    std::string name, ranks, factors;
    int box{}, slot{}, level{};
    std::vector<std::pair<std::string, int>> jobs;
    bool added{};
};

struct Summary {
    std::string owner;
    std::unordered_set<std::string> ids;
    std::vector<Row> rows;
    std::size_t added{};
};

inline std::string NumberKey(const Json& value) {
    return value.is_string() ? value.get<std::string>() : value.dump();
}

inline void Append(std::string& line, const std::string& value, const char* separator) {
    if (!line.empty()) line += separator;
    line += value;
}

// Worker only. The warehouse, not a species match, identifies each owned pet.
// A missing display name must not override a real name in another locale.
inline Summary Summarize(Json& doc, const Names& fallback, const Summary* previous) {
    auto& labels = doc.at("gene_names");
    for (auto& [id, name] : labels.items()) {
        if (name.is_string() && !name.get_ref<const std::string&>().empty() && name != id) continue;
        if (const auto it = fallback.find(id); it != fallback.end()) name = it->second;
    }
    Summary result;
    result.owner = NumberKey(doc.at("player_uid"));
    const bool compare = previous && !result.owner.empty() && previous->owner == result.owner;
    const auto& rankNames = doc.at("comprehension_rank_names");
    const auto& attributes = doc.at("six_dim_names");
    const auto& talents = doc.at("home_talents");
    const auto& pets = doc.at("pets");
    result.rows.reserve(pets.size());
    result.ids.reserve(pets.size());
    for (const auto& pet : pets) {
        auto& row = result.rows.emplace_back();
        row.name = pet.value("name", "");
        row.level = pet.value("lv", 0);
        row.box = pet.value("box_index", 0);
        row.slot = pet.value("box_slot", 0);
        auto id = NumberKey(pet.at("guid"));
        if (!id.empty() && id != "0") {
            row.added = compare && !previous->ids.contains(id);
            result.added += row.added;
            result.ids.insert(std::move(id));
        }

        // The game can change the array order, including for two of the same species.
        constexpr std::array order{"1", "3", "5", "7", "229", "230"};
        std::array<std::string, order.size()> values;
        for (const auto& a : pet.at("comprehension")) {
            const auto key = NumberKey(a.at("attr_id"));
            const auto pos = std::ranges::find(order, key);
            if (pos == order.end()) continue;
            const auto grade = NumberKey(a.at("level"));
            values[pos - order.begin()] = rankNames.value(grade, grade);
        }
        for (std::size_t i = 0; i < order.size(); ++i)
            Append(row.ranks, attributes.value(order[i], order[i]) + " " + (values[i].empty() ? "-" : values[i]), "   ");

        std::vector<std::pair<int, std::string>> factors;
        for (const auto& gene : pet.at("genes")) {
            const auto key = NumberKey(gene.at("gene_id"));
            const auto name = labels.value(key, key);
            // Zero is the unset level in the JP export. Quality is part of the
            // localized name. Neither is the level of a homestead talent.
            const auto& slot = gene.at("pos");
            factors.emplace_back(slot.is_string() ? std::stoi(slot.get<std::string>()) : slot.get<int>(), name);
        }
        std::ranges::stable_sort(factors, {}, &std::pair<int, std::string>::first);
        for (const auto& item : factors) Append(row.factors, item.second, " / ");
        for (const auto& talent : pet.at("talent_ids")) {
            const auto key = NumberKey(talent);
            const auto it = talents.find(key);
            if (it == talents.end()) row.jobs.emplace_back(key, 0);
            else row.jobs.emplace_back(it->value("name", key), it->value("level", 0));
        }
    }
    std::ranges::stable_sort(result.rows, [](const Row& a, const Row& b) {
        if (a.added != b.added) return a.added;
        if (a.box != b.box) return a.box < b.box;
        return a.slot < b.slot;
    });
    return result;
}
} // namespace homeinventory::owned
