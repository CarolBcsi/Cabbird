// SPDX-License-Identifier: AGPL-3.0-only
#pragma once

#include "cabbird/plugin_support/native_runtime.hpp"
#include <vector>

namespace easy_rotation {
// Reuse the same metadata-checked config interface for charge discovery
// and the damage/collider properties of an enemy ability.
struct SkillConfig {
    using Runtime = cabbird::plugins::native::Runtime;
    using Object = cabbird::plugins::native::Object;
    static Object* Get(Runtime& r, Object* object, std::string_view name, std::string_view type) {
        cabbird::plugins::native::Require(object, "Skill config is unavailable");
        return r.Invoke(r.Method(r.Api().v1.il2cpp_object_get_class(object), std::string("get_") + std::string(name), type), object);
    }
    static int Int(Runtime& r, Object* object, std::string_view name) {
        return r.Value<std::int32_t>(Get(r, object, name, "System.Int32"));
    }
    static float Float(Runtime& r, Object* object, std::string_view name) {
        return r.Value<float>(Get(r, object, name, "System.Single"));
    }
    static bool Bool(Runtime& r, Object* object, std::string_view name) {
        return r.Value<bool>(Get(r, object, name, "System.Boolean"));
    }
    static bool Valid(Runtime& r, Object* object) { return r.Value<bool>(Get(r, object, "isValidConfig", "System.Boolean")); }
    static std::vector<Object*> Array(Runtime& r, Object* array, std::string_view itemType) {
        const auto count = Int(r, array, "Count");
        cabbird::plugins::native::Require(count >= 0 && count <= 4096, "Skill config array exceeds traversal bound");
        const auto item = r.Method(r.Api().v1.il2cpp_object_get_class(array), "get_Item", itemType, {"System.Int32"});
        std::vector<Object*> result;
        for (int i = 0; i < count; ++i) result.push_back(r.Invoke(item, array, {&i}));
        return result;
    }
    static std::vector<Object*> List(Runtime& r, Object* object, std::string_view key, const std::string& itemType) {
        return Array(r, Get(r, object, key, "Azur.Core.Collection.ConfigArray<" + itemType + ">"), itemType);
    }
    static Object* Config(Runtime& r, Object* reference) {
        auto* object = r.Invoke(r.Method("Azur.Core.MMap.ConfigUObjectTable", "GetConfigObject",
            "Azur.Core.MMap.ConfigObject", {"Azur.Core.MMap.UObjectId"}, true), nullptr, {r.Payload(reference)});
        cabbird::plugins::native::Require(r.Value<bool>(Get(r, object, "isValid", "System.Boolean")), "Invalid skill config reference");
        return object;
    }
    static std::string ConfigType(Runtime& r, Object* object) {
        auto* type = Get(r, object, "runtimeType", "System.Type");
        auto name = r.View().ReadString(r.Invoke(r.Method("System.Type", "get_FullName", "System.String"), type));
        cabbird::plugins::native::Require(name.has_value(), "Skill config type unavailable");
        return *name;
    }
    static Object* Wrap(Runtime& r, Object* object, const std::string& type) {
        auto* cls = r.Class(type);
        auto* boxed = r.New(cls, false);
        static_cast<void>(r.Payload(boxed, sizeof(std::int32_t)));
        auto pointer = r.Read<std::int32_t>(object, "pointerOffset", "System.Int32");
        r.Invoke(r.Method(cls, "set_pointerOffset", "System.Void", {"System.Int32"}), boxed, {&pointer});
        cabbird::plugins::native::Require(Valid(r, boxed), "Skill config wrapper is invalid");
        return boxed;
    }
};
} // namespace easy_rotation
