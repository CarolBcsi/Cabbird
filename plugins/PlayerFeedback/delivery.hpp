// SPDX-License-Identifier: AGPL-3.0-only
#pragma once
#include "report.hpp"
#include <memory>
#include <optional>

namespace feedback {
enum class Outcome { Sent, Unavailable, Unknown };
struct Receipt {
    Outcome status{Outcome::Unknown};
    std::string url;
};
// Only the signed-in GitHub CLI at its system installation path is used.
// A user action is required for every publication. No access to credentials.
bool Installed() noexcept;
bool Browser(const std::string& url) noexcept;
Receipt CheckReceipt(std::string_view result);
class Delivery {
    struct Process;
    std::unique_ptr<Process> process_;
public:
    Delivery();
    ~Delivery();
    bool Start(const Report& report,const fs::path& state);
    std::optional<Receipt> Poll() noexcept;
};
} // namespace feedback
