#pragma once
#include <optional>
#include <utility>

namespace special_dorm {
// A configured direct source is authoritative, including an unknown result.
// The fallback is only valid when no direct source is installed.
template<class Direct, class Fallback>
std::optional<bool> ResolveDormOwnership(bool hasDirect, Direct&& direct, Fallback&& fallback) {
    return hasDirect ? std::forward<Direct>(direct)() : std::forward<Fallback>(fallback)();
}
}
