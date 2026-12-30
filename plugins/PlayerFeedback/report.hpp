// SPDX-License-Identifier: AGPL-3.0-only
#pragma once

#include <filesystem>
#include <string>
#include <string_view>
#include <vector>

namespace feedback {
namespace fs=std::filesystem;

struct Draft {
    bool feature{}, attach{};
    std::string title, problem, steps, expected;
};

struct Headings {
    std::string problem, steps, expected, diagnostics;
};

struct Report {
    bool feature{}, noLog{};
    std::string title, body, diagnostics, display;
    std::string Payload() const;
    std::string WebUrl() const;
};

inline constexpr std::string_view Issues="https://github.com/CarolBcsi/Cabbird/issues";
bool Valid(const Draft& draft) noexcept;
Report Prepare(const Draft& draft,const fs::path& state,const Headings& labels={});
std::string ReadDiagnostics(const fs::path& state);
fs::path SaveZip(const fs::path& state,const Report& report);
} // namespace feedback
