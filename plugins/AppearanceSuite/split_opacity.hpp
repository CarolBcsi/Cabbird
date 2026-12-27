#pragma once
// AppearanceSuite adaptation of LeiACcccc's PR #365 for Lazarites' Special Dorm Outfit. Keep the native
// renderer, its pose, culling, materials and ownership checks in every mode.
#include "../SpecialDormOutfit/readable_mesh.hpp"
#include "../SpecialDormOutfit/store_part.hpp"
#include <algorithm>
#include <map>
#include <numeric>
#include <vector>

namespace special_dorm {

struct StoreFaces {
    std::vector<int> garment;
    std::vector<int> bow;
};

// A connected island stays intact even when some vertices have mixed weights.
inline StoreFaces PartitionStoreFaces(const NativeMeshData& data, const std::vector<bool>& bowBones) {
    const auto count = data.positions.size();
    Require(count && data.weights.size() == count && data.triangles.size() % 3 == 0,
            "Store mesh has incomplete vertex or triangle data");
    std::vector<int> parent(count);
    std::iota(parent.begin(), parent.end(), 0);
    const auto root = [&](int v) {
        while (parent[v] != v) {
            parent[v] = parent[parent[v]];
            v = parent[v];
        }
        return v;
    };
    for (std::size_t i = 0; i < data.triangles.size(); i += 3) {
        const auto* t = &data.triangles[i];
        for (int j = 0; j < 3; ++j)
            Require(t[j] >= 0 && static_cast<std::size_t>(t[j]) < count, "Invalid store triangle index");
        parent[root(t[1])] = root(t[0]);
        parent[root(t[2])] = root(t[0]);
    }
    struct Weights { double sum{}, bow{}; };
    std::vector<Weights> groups(count);
    for (std::size_t i = 0; i < count; ++i) {
        auto& group = groups[root(static_cast<int>(i))];
        const auto& skin = data.weights[i];
        for (int j = 0; j < 4; ++j) {
            const auto w = skin.weights[j];
            if (w == 0) continue;
            const int bone = skin.indices[j];
            Require(std::isfinite(w) && w > 0 && bone >= 0 && static_cast<std::size_t>(bone) < bowBones.size(),
                    "Unrecognized store bone palette or weight");
            group.sum += w;
            if (bowBones[bone]) group.bow += w;
        }
    }
    StoreFaces result;
    for (std::size_t i = 0; i < data.triangles.size(); i += 3) {
        const auto& group = groups[root(data.triangles[i])];
        auto& indices = group.sum > 0 && group.bow >= .99 * group.sum ? result.bow : result.garment;
        indices.insert(indices.end(), data.triangles.begin() + i, data.triangles.begin() + i + 3);
    }
    Require(!result.bow.empty() && !result.garment.empty(), "Store outfit layers could not be identified");
    return result;
}

class StoreLayers {
    struct Entry {
        ManagedRef renderer, original, preview;
        bool bow{};
    };
    std::map<int, Entry> entries_;
    // During a model transition the same skinned mesh can have a shorter
    // palette. Reuse a complete classification only for the exact index and
    // weight streams from the same costume.
    std::vector<int> indices_;
    std::vector<MeshBoneWeight> weights_;
    std::vector<bool> palette_;
    StoreFaces faces_;

    void Classify(Runtime& r, Object* renderer, const NativeMeshData& data) {
        const auto bones = r.Items(Invoke(r, renderer, "get_bones", "UnityEngine.Transform[]"), 2048);
        std::vector<bool> bowBones;
        bowBones.reserve(bones.size());
        for (auto* bone : bones) {
            const auto name = Alive(r, bone)
                ? r.View().ReadString(Invoke(r, bone, "get_name", "System.String")).value_or("") : std::string{};
            bowBones.push_back(name.find("ClothBow") != std::string::npos ||
                               name.find("ClothFlower") != std::string::npos);
        }
        const bool same = !weights_.empty() && indices_ == data.triangles &&
            weights_.size() == data.weights.size() &&
            std::memcmp(weights_.data(), data.weights.data(), weights_.size() * sizeof(MeshBoneWeight)) == 0;
        // The renderer can be rebound with an identical mesh but a different
        // complete palette. Only reuse an identical palette or its known prefix.
        if (same && bowBones.size() <= palette_.size() &&
            std::equal(bowBones.begin(), bowBones.end(), palette_.begin())) return;
        auto faces = PartitionStoreFaces(data, bowBones);
        indices_ = data.triangles;
        weights_ = data.weights;
        palette_ = std::move(bowBones);
        faces_ = std::move(faces);
    }

    static void Destroy(Runtime& r, Object* mesh) {
        if (Alive(r, mesh))
            r.Invoke(r.Method("UnityEngine.Object", "Destroy", "System.Void", {"UnityEngine.Object"}, true),
                     nullptr, {mesh});
    }
    static Object* Current(Runtime& r, Object* renderer) {
        return Invoke(r, renderer, "get_sharedMesh", "UnityEngine.Mesh");
    }
    static void Release(Runtime& r, Entry& entry) {
        auto* renderer = entry.renderer.Get(r);
        auto* preview = entry.preview.Get(r);
        if (!Alive(r, preview)) return;
        // Combat or a costume change may already have installed a new mesh.
        if (Alive(r, renderer) && Current(r, renderer) == preview)
            Invoke(r, renderer, "set_sharedMesh", "System.Void", {"UnityEngine.Mesh"}, {entry.original.Get(r)});
        Destroy(r, preview);
    }
    void Attach(Runtime& r, Object* renderer, Entry& entry, bool bow) {
        auto* source = Current(r, renderer);
        Require(Alive(r, source) && r.Value<int>(Invoke(r, source, "get_subMeshCount", "System.Int32")) == 1,
                "Store outfit requires one loaded submesh");
        entry.renderer = ManagedRef(r, renderer);
        entry.original = ManagedRef(r, source);
        auto data = ReadableMesh::Capture(r, source);
        Classify(r, renderer, data);
        const auto& faces = bow ? faces_.bow : faces_.garment;
        Require(faces.size() <= static_cast<std::size_t>(std::numeric_limits<int>::max()),
                "Store index buffer is too large");
        auto* mesh = ReadableMesh::Create(r, source, data);
        try {
            entry.preview = ManagedRef(r, mesh);
        } catch (...) {
            Destroy(r, mesh);
            throw;
        }
        int zero = 0;
        auto* array = ReadableMesh::Buffer(r, "System.Int32", faces.size(), faces.data(), sizeof(int));
        Invoke(r, mesh, "SetTriangles", "System.Void", {"System.Int32[]", "System.Int32"}, {array, &zero});
        Require(r.Value<std::uint32_t>(Invoke(r, mesh, "GetIndexCount", "System.UInt32",
                                              {"System.Int32"}, {&zero})) == faces.size(),
                "Store layer index assignment failed");
        Invoke(r, renderer, "set_sharedMesh", "System.Void", {"UnityEngine.Mesh"}, {mesh});
        entry.bow = bow;
    }
    void Reconcile(Runtime& r, const std::map<int, Object*>& wanted, bool bow) {
        CleanupBatch cleanup;
        for (auto it = entries_.begin(); it != entries_.end();) {
            auto& e = it->second;
            const auto found = wanted.find(it->first);
            if (found != wanted.end() && found->second == e.renderer.Get(r) && e.bow == bow &&
                Alive(r, e.preview.Get(r)) && Current(r, found->second) == e.preview.Get(r)) {
                ++it;
                continue;
            }
            bool done = false;
            cleanup.Step([&] { Release(r, e); done = true; });
            if (done) it = entries_.erase(it);
            else ++it;
        }
        cleanup.Finish();
        for (const auto& [id, renderer] : wanted) {
            auto [it, added] = entries_.try_emplace(id);
            if (added) Attach(r, renderer, it->second, bow);
        }
    }
public:
    std::size_t Count() const { return entries_.size(); }
    void Clear(Runtime& r) { Reconcile(r, {}, false); }
    void Update(Runtime& r, const std::map<int, std::pair<Object*, int>>& displays, bool bow) {
        std::map<int, Object*> wanted;
        for (const auto& [slot, target] : displays) {
            if (target.second != 104045 || !Alive(r, target.first)) continue;
            auto* part = StoreClothingPart(r, target.first);
            if (!part) continue;
            for (auto* data : r.Items(r.Ref(part, "renderers"), 128)) {
                if (r.View().ReadString(r.Ref(data, "name", "System.String")).value_or("") != "mesh_clothtrans")
                    continue;
                auto* renderer = r.Ref(data, "renderer", "UnityEngine.SkinnedMeshRenderer");
                if (Alive(r, renderer))
                    wanted.emplace(r.Value<int>(Invoke(r, renderer, "GetInstanceID", "System.Int32")), renderer);
            }
        }
        Reconcile(r, wanted, bow);
    }
};
} // namespace special_dorm
