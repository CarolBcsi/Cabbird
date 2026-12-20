#pragma once

#include "cabbird/plugin_support/native_runtime.hpp"
#include "cabbird/sdk/cpp.hpp"
#include "cabbird/sdk/services/unity_method_hook.h"
#include <Windows.h>
#include <atomic>
#include <cstring>
#include <memory>
#include <new>
#include <utility>
#include <vector>

namespace cabbird::plugins::appearance {
using native::Object;

struct ModelEntry { std::int32_t row; Object* model; };
struct Swap {
    explicit Swap(const CabbirdIl2CppServiceV2* api) : service(api) {}
    Swap(const Swap&) = delete;
    Swap& operator=(const Swap&) = delete;
    ~Swap() {
        if (!handles.empty()) static_cast<void>(service->release_handles(service->user, handles.data(), handles.size()));
    }
    void Add(std::int32_t row, Object* model, CabbirdIl2CppGCHandleV1 handle) {
        handles.push_back(handle);
        models.push_back({row, model});
    }
    const CabbirdIl2CppServiceV2* service;
    std::vector<CabbirdIl2CppGCHandleV1> handles;
    std::vector<ModelEntry> models;
};

// Private coordination for two separately mapped DLLs, not a public SDK service.
// IPC sync requests cannot run on Game, and async requests cannot order snapshot
// withdrawal before formation restoration and unload. No STL object, function
// pointer or DLL-owned synchronization crosses the module boundary here.
class ModelHook final {
    using Original = Object*(CABBIRD_CALL*)(void*, const CabbirdMethodInfoV1*);
    struct Contribution { const ModelEntry* entries{}; std::size_t count{}; };
    struct State {
        SRWLOCK lock{};
        std::uint32_t references{}, owner{};
        bool attached[2]{}; // guarded by the named gate, including overlapping generations
        std::uint64_t revision{};
        DWORD bypass{FLS_OUT_OF_INDEXES};
        Contribution contributions[2]; // dorm first, explicit ModelSwap wins
    };
    struct SharedLock {
        explicit SharedLock(State* s) : state(s) { AcquireSRWLockShared(&state->lock); }
        ~SharedLock() { ReleaseSRWLockShared(&state->lock); }
        State* state;
    };
    struct ExclusiveLock {
        explicit ExclusiveLock(State* s) : state(s) { AcquireSRWLockExclusive(&state->lock); }
        ~ExclusiveLock() { ReleaseSRWLockExclusive(&state->lock); }
        State* state;
    };

public:
    enum class Layer : std::uint32_t { Dorm, ModelSwap };
    ModelHook() = default;
    ModelHook(const ModelHook&) = delete;
    ModelHook& operator=(const ModelHook&) = delete;
    ~ModelHook() {
        if (!state_) return;
        Publish(nullptr);
        const auto wait = WaitForSingleObject(gate_, INFINITE);
        if (wait == WAIT_OBJECT_0 || wait == WAIT_ABANDONED) {
            state_->attached[layer_] = false;
            if (--state_->references == 0) {
                FlsFree(state_->bypass);
                HeapFree(GetProcessHeap(), 0, state_);
                *view_ = nullptr;
            }
            ReleaseMutex(gate_);
        }
        UnmapViewOfFile(view_);
        CloseHandle(mapping_);
        CloseHandle(gate_);
    }

    void Bind(const CabbirdUnityMethodHookServiceV1* service, Layer layer) {
        service_ = service;
        layer_ = static_cast<std::uint32_t>(layer);
        wchar_t name[128]{};
        swprintf_s(name, L"Local\\Cabbird.TDUnitModel.v1.%lu.gate", GetCurrentProcessId());
        gate_ = CreateMutexW(nullptr, FALSE, name);
        native::Require(gate_ != nullptr, "Appearance coordination mutex is unavailable");
        const auto wait = WaitForSingleObject(gate_, INFINITE);
        if (wait != WAIT_OBJECT_0 && wait != WAIT_ABANDONED) {
            CloseHandle(std::exchange(gate_, nullptr));
            native::Require(false, "Appearance coordination lock failed");
        }
        swprintf_s(name, L"Local\\Cabbird.TDUnitModel.v1.%lu.state", GetCurrentProcessId());
        mapping_ = CreateFileMappingW(INVALID_HANDLE_VALUE, nullptr, PAGE_READWRITE, 0, sizeof(State*), name);
        if (mapping_) view_ = static_cast<State**>(MapViewOfFile(mapping_, FILE_MAP_ALL_ACCESS, 0, 0, sizeof(State*)));
        if (view_) {
            if (!*view_) {
                auto* storage = HeapAlloc(GetProcessHeap(), 0, sizeof(State));
                auto* state = storage ? new (storage) State{} : nullptr;
                if (state) {
                    state->bypass = FlsAlloc(nullptr); // no callback into an unloaded DLL
                    if (state->bypass == FLS_OUT_OF_INDEXES) HeapFree(GetProcessHeap(), 0, state);
                    else *view_ = state;
                }
            }
            if (*view_ && !(*view_)->attached[layer_]) {
                state_ = *view_;
                state_->attached[layer_] = true;
                ++state_->references;
            }
        }
        ReleaseMutex(gate_);
        if (!state_) {
            if (view_) UnmapViewOfFile(std::exchange(view_, nullptr));
            if (mapping_) CloseHandle(std::exchange(mapping_, nullptr));
            CloseHandle(std::exchange(gate_, nullptr));
            native::Require(false, "Appearance coordination is unavailable or this plugin generation is still attached");
        }
    }

    // runtime_invoke preserves boxed/interpreted dispatch. Both DLLs see this FLS
    // slot, so reading a source bypasses every layer on this thread only.
    Object* ReadOriginal(native::Runtime& r, Object* row) {
        struct Bypass {
            DWORD key; void* previous;
            ~Bypass() { FlsSetValue(key, previous); }
        } bypass{state_->bypass, FlsGetValue(state_->bypass)};
        native::Require(FlsSetValue(bypass.key, reinterpret_cast<void*>(1)) != FALSE, "Original model read is unavailable");
        return r.Invoke(r.Method("Azur.Gameplay.Table.TDUnit", "get_model", "System.String[]", {}, false), row);
    }

    void Install(native::Runtime& r, Object* row) {
        if (info_.handle.id) {
            native::Require(sdk::Succeeded(service_->refresh(service_->user, info_.handle)), "Appearance model hook changed");
            return;
        }
        {
            ExclusiveLock lock(state_);
            if (state_->owner) return;
            state_->owner = layer_ + 1;
        }
        try {
            constexpr auto type = "Azur.Gameplay.Table.TDUnit";
            method_ = r.Method(type, "get_model", "System.String[]", {}, false);
            native::Require(row && r.Api().il2cpp_class_is_valuetype(r.Api().v1.il2cpp_object_get_class(row)),
                "TDUnit row is not a boxed value type");
            const auto boxed = r.Api().il2cpp_field_get_offset(r.Field(type, "rowOffset", "System.Int32"));
            const auto header = static_cast<std::size_t>(static_cast<const char*>(r.Api().v1.il2cpp_object_unbox(row)) - reinterpret_cast<const char*>(row));
            native::Require(boxed >= header, "TDUnit.rowOffset layout is unexpected");
            rowOffset_ = boxed - header;
            CabbirdUnityMethodHookRequestV1 request{sizeof(request)};
            request.method = {sizeof(request.method), CABBIRD_UNITY_METHOD_V1_INSTANCE, sdk::StringView("GameAssembly.dll"),
                sdk::StringView(type), sdk::StringView("get_model"), sdk::StringView("System.String[]"), nullptr, 0};
            request.detour = reinterpret_cast<void*>(Detour);
            request.passthrough = &passthrough_;
            request.label = sdk::StringView("cabbird.appearance.model");
            active_.store(this, std::memory_order_release);
            const auto status = service_->create(service_->user, &request, &info_);
            native::Require(sdk::Succeeded(status) && info_.handle.id, "Unit model hook is unavailable");
            ExclusiveLock lock(state_);
            ++state_->revision;
        } catch (...) {
            // A failed create with a live handle still needs Cleanup to drain it.
            if (!info_.handle.id) {
                active_.store(nullptr, std::memory_order_release);
                ExclusiveLock lock(state_);
                state_->owner = 0;
            }
            throw;
        }
    }

    void Publish(std::shared_ptr<const Swap> swap) {
        std::shared_ptr<const Swap> previous;
        {
            ExclusiveLock lock(state_);
            previous = std::exchange(swap_, std::move(swap));
            state_->contributions[layer_] = swap_ ? Contribution{swap_->models.data(), swap_->models.size()} : Contribution{};
            if (previous || swap_) ++state_->revision;
        } // drain readers before this DLL releases its previous GC handles
    }
    bool CompositionChanged() {
        SharedLock lock(state_);
        return std::exchange(seenRevision_, state_->revision) != state_->revision;
    }
    bool Released() const noexcept { return !info_.handle.id; }
    bool Release() noexcept {
        Publish(nullptr);
        if (!info_.handle.id) return true;
        const auto status = service_->release(service_->user, info_.handle);
        if (!sdk::Succeeded(status) && status.code != CABBIRD_STATUS_V1_NOT_FOUND) return false;
        info_ = {sizeof(info_)};
        active_.store(nullptr, std::memory_order_release);
        ExclusiveLock lock(state_);
        state_->owner = 0;
        ++state_->revision;
        return true;
    }

private:
    static Object* CallOriginal(Original original, void* self, const CabbirdMethodInfoV1* method) noexcept {
        try { return original ? original(self, method) : nullptr; }
        catch (...) { return nullptr; }
    }
    static Object* CABBIRD_CALL Detour(void* self, const CabbirdMethodInfoV1* method) noexcept {
        const auto original = reinterpret_cast<Original>(passthrough_);
        try {
            auto* owner = active_.load(std::memory_order_acquire);
            if (!owner) return CallOriginal(original, self, method);
            CabbirdGenerationHandleV1 lease{};
            if (!sdk::Succeeded(owner->service_->begin_callback(owner->service_->user, owner->info_.handle, &lease)))
                return CallOriginal(original, self, method);
            struct End {
                const CabbirdUnityMethodHookServiceV1* service; CabbirdGenerationHandleV1 lease;
                ~End() { try { static_cast<void>(service->end_callback(service->user, lease)); } catch (...) {} }
            } end{owner->service_, lease};
            try {
                if (self && !FlsGetValue(owner->state_->bypass) &&
                    !((owner->info_.flags & CABBIRD_UNITY_METHOD_HOOK_V1_INTERPRETED) && method != owner->method_)) {
                    std::int32_t row{};
                    std::memcpy(&row, static_cast<const char*>(self) + owner->rowOffset_, sizeof(row));
                    SharedLock lock(owner->state_);
                    for (int layer = 1; layer >= 0; --layer) {
                        const auto& contribution = owner->state_->contributions[layer];
                        // Preserve the last mapping for aliases of the same rowOffset.
                        for (std::size_t i = contribution.count; i > 0; --i)
                            if (contribution.entries[i - 1].row == row) return contribution.entries[i - 1].model;
                    }
                }
            } catch (...) {} // Keep the callback lease through original fallback.
            return CallOriginal(original, self, method);
        } catch (...) {
            return CallOriginal(original, self, method);
        }
    }
    inline static std::atomic<ModelHook*> active_{};
    inline static std::uintptr_t passthrough_{};
    const CabbirdUnityMethodHookServiceV1* service_{};
    CabbirdUnityMethodHookInfoV1 info_{sizeof(info_)};
    const CabbirdMethodInfoV1* method_{};
    std::size_t rowOffset_{};
    std::uint32_t layer_{};
    std::uint64_t seenRevision_{};
    HANDLE gate_{}, mapping_{};
    State** view_{};
    State* state_{};
    std::shared_ptr<const Swap> swap_;
};
} // namespace cabbird::plugins::appearance
