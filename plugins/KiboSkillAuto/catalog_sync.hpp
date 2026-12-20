// SPDX-License-Identifier: AGPL-3.0-only
// Original: mayuzumi (#281, 3df2634) | Native C++ port: CarolBicsi
#pragma once
#include "live_catalog.hpp"
#include "cabbird/plugin_support/native_runtime.hpp"
#include <mutex>
namespace ksa {
namespace n = cabbird::plugins::native;
inline constexpr auto Int = "System.Int32";
inline constexpr auto UInt = "System.UInt32";
inline constexpr auto ULong = "System.UInt64";
inline constexpr auto Bool = "System.Boolean";
inline constexpr auto Void = "System.Void";
inline constexpr auto String = "System.String";
inline n::Object* Call(n::Runtime& r, n::Object* o, std::string_view name, std::string_view result,
        std::initializer_list<std::string_view> types = {}, std::initializer_list<void*> args = {}) {
    n::Require(o, "Native receiver unavailable: " + std::string(name));
    return r.Invoke(r.Method(r.Api().v1.il2cpp_object_get_class(o),name,result,types),o,args);
}
template<class T> inline T Number(n::Runtime& r, n::Object* o, std::string_view name) {
    return r.Value<T>(Call(r,o,name,n::ScalarName<T>()));
}
inline std::string Text(n::Runtime& r, n::Object* o) {
    if (!o) return {};
    if (r.TypeName(o) != String) o = Call(r,o,"get_value",String);
    return r.View().ReadString(o).value_or("");
}
// No managed response survives OnSocket_11020: protobuf responses are pooled.
// Partial syncs never imply zero counts; this cache belongs to one login session.
struct CatalogSync {
    std::mutex mutex; Account owner{};
    std::map<int,std::vector<Task>> tasks;
    bool Owner(Account id) {
        std::scoped_lock lock(mutex);
        if (owner == id) return false;
        owner=id; tasks.clear(); return true;
    }
    void Copy(n::Runtime& r, n::Object* response, Account source) {
        std::map<int,std::vector<Task>> incoming;
        for (auto* info : r.Items(Call(r,response,"get_infos","System.Collections.Generic.List<Protocal.Cs.PetHandbookInfo>"),4096)) {
            const auto id=Number<std::uint32_t>(r,info,"get_petId");
            n::Require(id && id<=INT32_MAX,"Invalid catalog species ID");
            for (auto* t : r.Items(Call(r,info,"get_tasks","System.Collections.Generic.List<Protocal.Cs.PetHandbookInvestigate>"),256)) {
                const auto tid=Number<std::uint32_t>(r,t,"get_taskId"), count=Number<std::uint32_t>(r,t,"get_count");
                n::Require(tid && tid<=INT32_MAX && count<=INT32_MAX,"Invalid catalog task counters");
                incoming[static_cast<int>(id)].push_back({static_cast<int>(tid),static_cast<int>(count),Number<bool>(r,t,"get_complete")});
            }
        }
        std::scoped_lock lock(mutex);
        if (!owner || owner != source) return;
        for (const auto& [id,list] : incoming) for (const auto& t:list) {
            auto& dest=tasks[id]; auto found=std::find_if(dest.begin(),dest.end(),[&](const Task& old){return old.id==t.id;});
            if(found==dest.end()) dest.push_back(t); else *found=t;
        }
    }
    // A preview only contains observations for this login. It is not a
    // completion signal and cannot authorize workflow or step commands.
    std::map<int,std::vector<Task>> Observed(const std::map<int,TaskRow>& rows) {
        std::map<int,std::vector<Task>> observed;
        std::scoped_lock lock(mutex);
        if (!owner) return observed;
        for (const auto& [species,list] : tasks) {
            for (const auto& task : list) {
                const auto it = rows.find(task.id);
                if (it != rows.end() && it->second.species == species && it->second.condition == 13081)
                    observed[species].push_back(task);
            }
        }
        return observed;
    }
    template<class Values>
    CatalogRead Snapshot(Values& values, Account account, const std::map<int,TaskRow>& rows,
                         const std::set<int>& candidates, bool focused = false) {
        {
            std::scoped_lock lock(mutex);
            n::Require(owner && owner == account, "Live catalog owner changed");
        }
        return ReadCatalog(values,rows,candidates,focused);
    }
};
}
