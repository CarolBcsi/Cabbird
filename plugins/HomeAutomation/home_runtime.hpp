#pragma once

#include "cabbird/plugin_support/native_runtime.hpp"

namespace cabbird::plugins::home {
constexpr auto HomeStore = "Lens.Gameplay.UI.Home.HomeStore";

// The login dependencies are top-level types. While their assemblies are still
// loading, a miss must not trigger the optional full scan for nested classes.
// Keep this view local to the current callback and leave the host table intact.
inline CabbirdIl2CppApiV2 LookupApi(const CabbirdIl2CppApiV2& api, const native::Cache& metadata) {
    auto view = api;
    if (!metadata.classes.contains(HomeStore)) {
        view.il2cpp_image_get_class_count = nullptr;
        view.il2cpp_image_get_class = nullptr;
    }
    return view;
}
} // namespace cabbird::plugins::home
