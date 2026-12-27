// SPDX-License-Identifier: AGPL-3.0-only
// Native data management for the repository layout proposed by crow48690 in #344.
#pragma once
#include <cstdint>
#include <filesystem>
#include <functional>
#include <string>
#include <vector>

namespace cabbird::launcher::mods {
enum class Action { Refresh, Import, Enable, Disable, OpenFolder, Export, Catalog, Detail };
enum class Error { None, File, Unsupported, Duplicate, Empty, Archive, Network };
struct Request {
    Action action{};
    std::filesystem::path path;
    std::uint64_t number{};
};
struct Controls {
    std::string label, keys, reverse, type, condition, values, source;
};
struct Entry {
    std::filesystem::path folder;
    std::string name, author, version;
    bool enabled{}, editable{};
    std::vector<Controls> controls;
};
struct Item {
    std::uint64_t id{};
    std::string name, author, version, category;
    bool obsolete{};
};
struct Variant {
    std::uint64_t id{}, size{};
    std::string name, description;
    bool downloadable{};
};
struct Library {
    std::vector<Entry> local;
    std::vector<Item> online;
    std::vector<Variant> variants;
    std::vector<std::string> requirements;
    std::string description;
    std::uint64_t page{}, detail{};
    bool has_next{}, scanned{};
    Error error{};
    Action last{};
};
using Fetch = std::function<std::string(const std::string&)>;

// Run on the launcher worker. Nothing in a package is loaded or executed.
void Apply(Library& library, const std::filesystem::path& payload_root, const Request& request,
           const Fetch& fetch = {});
} // namespace cabbird::launcher::mods
