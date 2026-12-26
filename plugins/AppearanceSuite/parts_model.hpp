// Appearance Suite variant of the PartsHide grouping path (Nemophila, CarolBicsi).
// Keep the comparison plugin's native mesh readers, profile keys, labels,
// precise masks, UV connectivity, renderer state and preview formats intact.
#pragma once
#include "../PartsHide/model_state.hpp"
#include <tuple>

namespace partshide {
namespace suite {
struct RawGroup {
    std::string raw;
    std::vector<std::uint8_t> tris;
};
using Weights = std::vector<std::array<float, 4>>;
using Indices = std::vector<std::array<int, 4>>;

// A triangle has at most 3 * 4 influences. Merge numbered bone chains and
// resolve equal weights lexically, preserving the profile's exact branch names.
inline std::string_view ChooseBranch(const std::array<int, 3>& vertices, const Weights& weights,
                                     const Indices& indices, const std::vector<std::string>& branches) {
    std::array<std::pair<std::string_view, double>, 12> scores{};
    std::size_t count{};
    for (const int vertex : vertices) {
        if (vertex < 0 || static_cast<std::size_t>(vertex) >= weights.size()) continue;
        const auto& bw = weights[static_cast<std::size_t>(vertex)];
        const auto& bi = indices[static_cast<std::size_t>(vertex)];
        for (std::size_t j{}; j < bw.size(); ++j) {
            if (bw[j] <= 0 || bi[j] < 0 || static_cast<std::size_t>(bi[j]) >= branches.size()) continue;
            const auto& branch = branches[static_cast<std::size_t>(bi[j])];
            if (branch.empty()) continue;
            std::size_t k{};
            while (k < count && scores[k].first != branch) ++k;
            if (k == count) scores[count++].first = branch;
            scores[k].second += bw[j];
        }
    }
    std::string_view selected;
    double best{};
    for (std::size_t k{}; k < count; ++k) {
        const auto& [name, score] = scores[k];
        if (score > best || (score == best && name < selected)) {
            selected = name;
            best = score;
        }
    }
    return best >= 1.5 ? selected : std::string_view{};
}

inline std::map<std::string, RawGroup> BuildMasks(const MeshGeometry& geometry, const std::string& path,
        const std::vector<std::string>& labels, const std::vector<std::string>& boneNames,
        const Weights* weights, const Indices& indices, const PreciseMask* precise, const std::vector<int>& islands) {
    const auto count = geometry.triangles.size();
    std::map<std::string, RawGroup> masks;
    std::vector<std::uint8_t> covered;
    if (precise) {
        covered.resize(count);
        for (const auto& [name, bits] : precise->groups) {
            if (std::ranges::none_of(bits, [](auto bit) { return bit != 0; })) continue;
            auto& mask = masks[name];
            mask.raw = name;
            mask.tris.resize(count);
            for (std::size_t t{}; t < count && t < bits.size(); ++t)
                if (bits[t]) mask.tris[t] = covered[t] = 1;
        }
    }

    std::vector<std::string> branches;
    if (weights) {
        branches.reserve(boneNames.size());
        for (const auto& bone : boneNames) branches.push_back(BoneBranch(bone).value_or(std::string{}));
    }
    const auto label = [&](std::size_t t) -> const std::string& {
        const auto sub = geometry.submeshOfTri[t];
        return labels[sub >= 0 && static_cast<std::size_t>(sub) < labels.size() ? static_cast<std::size_t>(sub) : 0];
    };
    std::vector<std::string_view> selected(count);
    // Assign piece numbers in first-triangle order for each fallback label.
    std::map<std::string_view, std::map<int, std::size_t>> pieces;
    for (std::size_t t{}; t < count; ++t) {
        if (precise && covered[t]) continue;
        if (weights) selected[t] = ChooseBranch(geometry.triangles[t].vertex, *weights, indices, branches);
        if (!islands.empty() && islands[t] >= 0 && selected[t].empty()) {
            auto& numbers = pieces[label(t)];
            numbers.try_emplace(islands[t], numbers.size() + 1);
        }
    }

    // Allocate and zero one mask per distinct group. The map owns those masks
    // and stays node-stable while successive triangles reuse them.
    using Key = std::tuple<std::string_view, std::string_view, std::size_t>;
    std::map<Key, RawGroup*> groups;
    for (std::size_t t{}; t < count; ++t) {
        if (precise && covered[t]) continue;
        const auto& base = label(t);
        std::size_t piece{};
        if (!islands.empty() && islands[t] >= 0 && selected[t].empty()) {
            const auto& numbers = pieces.at(base);
            if (numbers.size() > 1) piece = numbers.at(islands[t]);
        }
        auto& group = groups[{base, selected[t], piece}];
        if (!group) {
            std::string plain = base;
            if (!selected[t].empty()) plain.append(" / ").append(selected[t]);
            else if (piece) plain += " #" + std::to_string(piece);
            const auto key = GroupHash(path + data::kZhDot + plain, "g_");
            auto [it, inserted] = masks.try_emplace(key);
            if (inserted) {
                it->second.raw = std::move(plain);
                it->second.tris.resize(count);
            }
            group = &it->second;
        }
        group->tris[t] = 1;
    }
    masks.emplace(GroupHash(path + " / whole", "g_"),
                  RawGroup{labels.front() + data::kZhWholeSuffix, std::vector<std::uint8_t>(count, 1)});
    return masks;
}
} // namespace suite

// Builds the universal part model: grouping, legacy precise masks for 101029, side pairing and UI groups.
inline void BuildSuiteModel(Runtime& r, Object* model, ModelState& state, bool uvIslands = false) {
    state.Reset();
    Require(model != nullptr && Alive(r, model), "Current controlled model is unavailable");
    state.model = GcRef(r, model);
    state.modelAddr = reinterpret_cast<std::uintptr_t>(model);
    state.modelName = NameOf(r, model);
    state.known = state.modelName.find("101029") != std::string::npos;

    struct Candidate {
        Object* rr{};
        Object* orig{};
        std::string rendererName;
        std::string path;
        int vertexCount{};
        int subMeshCount{};
        bool legacy{};
        bool shadow{};
        std::vector<std::string> boneNames;
        std::vector<std::string> materialNames;
    };
    std::vector<Candidate> candidates;
    std::map<std::string, int> duplicates;
    std::vector<std::string> signature;
    signature.push_back(detail::StripCloneSuffix(state.modelName));

    const auto renderers = CollectSkinnedRenderers(r, model);
    for (auto* rr : renderers) {
        if (!rr || !Alive(r, rr)) continue;
        const std::string name = NameOf(r, rr);
        if (name.starts_with("AzurLua_Preview_") || name.starts_with("AzurLua_") || name.starts_with("CabbirdParts_")) continue;
        auto* mesh = Call(r, rr, "get_sharedMesh", "UnityEngine.Mesh");
        if (!mesh || !Alive(r, mesh)) continue;
        const std::string meshName = NameOf(r, mesh);
        if (meshName.find("azlua_cut_") != std::string::npos || meshName.find("cabbird_cut_") != std::string::npos) continue;

        Candidate candidate;
        candidate.rr = rr;
        candidate.orig = mesh;
        candidate.rendererName = name;
        candidate.vertexCount = r.Value<int>(Call(r, mesh, "get_vertexCount", "System.Int32"));
        candidate.subMeshCount = r.Value<int>(Call(r, mesh, "get_subMeshCount", "System.Int32"));
        candidate.path = detail::TransformPath(r, rr, model);
        ++duplicates[candidate.path];
        candidate.path += "#" + std::to_string(duplicates[candidate.path]);
        candidate.legacy = state.known &&
            ((name == "mesh_clothtrans" && candidate.vertexCount == 17692) ||
             (name == "mesh_clothtrans01" && candidate.vertexCount == 1796));
        candidate.shadow = LowerAscii(name).find("shadowproxy") != std::string::npos;
        candidate.boneNames = ReadBoneNames(r, rr);
        candidate.materialNames = ReadMaterialNames(r, rr);

        std::string shape = candidate.path + "|" + meshName + "|" + std::to_string(candidate.vertexCount) + "|" + std::to_string(candidate.subMeshCount);
        for (int sub = 0; sub < candidate.subMeshCount; ++sub) {
            auto* desc = Call(r, mesh, "GetSubMesh", "UnityEngine.Rendering.SubMeshDescriptor", {"System.Int32"}, {&sub});
            const auto info = ReadSubMesh(r, desc);
            shape += "|" + std::to_string(info.indexStart) + ":" + std::to_string(info.indexCount) + ":" + std::to_string(info.baseVertex);
        }
        for (const auto& bone : candidate.boneNames) shape += "|" + bone;
        signature.push_back(shape);
        candidates.push_back(std::move(candidate));
    }
    Require(!candidates.empty(), "No editable character renderers");
    float modelMinY = std::numeric_limits<float>::max();
    float modelMaxY = std::numeric_limits<float>::lowest();
    std::string joined;
    for (std::size_t i = 0; i < signature.size(); ++i) {
        if (i) joined += '\n';
        joined += signature[i];
    }
    state.profile = GroupHash(joined, "p_") + "_";

    // Prepare geometry and groups for each renderer.
    for (std::size_t index = 0; index < candidates.size(); ++index) {
        auto& candidate = candidates[index];
        if (candidate.shadow) continue;
        PartItem item;
        item.rr = GcRef(r, candidate.rr);
        item.orig = GcRef(r, candidate.orig);
        item.rrAddr = reinterpret_cast<std::uintptr_t>(candidate.rr);
        item.origAddr = reinterpret_cast<std::uintptr_t>(candidate.orig);
        item.path = candidate.path;
        item.rendererName = candidate.rendererName;
        item.legacy = candidate.legacy;
        Require(ReadMeshGeometry(r, candidate.orig, item.geometry), "Character mesh indices are unavailable");
        bool positionsRead = false;
        try { positionsRead = detail::ReadVertexChannel(r, candidate.orig, candidate.vertexCount, "Position", 3, item.positions); }
        catch (...) {} // Classification is optional; keep the established bone/mask path.
        if (positionsRead) {
            for (const auto& p : item.positions) {
                if (p[1] < modelMinY) modelMinY = p[1];
                if (p[1] > modelMaxY) modelMaxY = p[1];
            }
        } else {
            item.positions.clear();
        }
        const int ntri = static_cast<int>(item.geometry.triangles.size());
        std::vector<std::array<float, 4>> weights;
        std::vector<std::array<int, 4>> boneIndices;
        const bool hasWeights = detail::ReadSkinWeights(r, candidate.orig, item.geometry.vertexCount, weights, boneIndices);
        const int subMeshCount = candidate.subMeshCount;
        std::vector<std::string> fallback(static_cast<std::size_t>(std::max(subMeshCount, 1)));
        for (int sub = 0; sub < subMeshCount; ++sub)
            fallback[static_cast<std::size_t>(sub)] = RendererLabel(r, candidate.rr, candidate.materialNames, sub, subMeshCount);

        const PreciseMask* precise{};
        if (candidate.legacy) {
            const auto& mask = LegacyMaskForLayer(candidate.rendererName, ntri);
            if (mask.ntri == ntri) precise = &mask;
        }
        const auto islands = uvIslands ? detail::ComputeUvIslands(r, candidate.orig, item.geometry, item.positions)
                                       : std::vector<int>{};
        auto rawGroups = suite::BuildMasks(item.geometry, candidate.path, fallback, candidate.boneNames,
                                            hasWeights ? &weights : nullptr, boneIndices, precise, islands);
        for (auto& [key, raw] : rawGroups) {
            GroupTri group;
            group.key = key;
            group.raw = raw.raw;
            group.tris = std::move(raw.tris);
            group.size = 0;
            for (auto v : group.tris) group.size += v ? 1 : 0;
            const std::string display = GroupDisplayLabel(group.raw);
            const auto detailPos = display.find(data::kZhDot);
            const std::string detail = detailPos == std::string::npos ? std::string{} : display.substr(detailPos + std::string_view(data::kZhDot).size());
            std::string armRemainder;
            bool arm = false;
            const std::string leftArm = std::string(data::kZhLeft) + data::kZhArm;
            const std::string rightArm = std::string(data::kZhRight) + data::kZhArm;
            if (detail.starts_with(leftArm)) { arm = true; armRemainder = detail.substr(leftArm.size()); }
            else if (detail.starts_with(rightArm)) { arm = true; armRemainder = detail.substr(rightArm.size()); }
            bool clothingArm = false;
            if (display.find(data::kZhCloth) != std::string::npos && arm) {
                clothingArm = armRemainder.empty() ||
                    std::isspace(static_cast<unsigned char>(armRemainder.front())) ||
                    armRemainder.starts_with(data::kZhOpenParen);
            }
            group.editable = !clothingArm &&
                display.find(data::kZhMain) == std::string::npos &&
                display.find(data::kZhOverallSuffix) == std::string::npos;
            item.groupByKey.emplace(group.key, static_cast<int>(item.groups.size()));
            item.groups.push_back(std::move(group));
        }
        state.items.push_back(std::move(item));
    }

    // PartGroups.merge_sides: pair matching left/right accessory labels into a single "both sides" group.
    struct SideRef { std::size_t item; std::string key; };
    struct Bucket { std::string label; std::vector<SideRef> left, right; };
    std::map<std::string, Bucket> buckets;
    for (std::size_t ii = 0; ii < state.items.size(); ++ii) {
        auto& item = state.items[ii];
        for (auto& group : item.groups) {
            if (!group.editable) continue;
            const std::string display = GroupDisplayLabel(group.raw);
            const auto left = display.find(data::kZhLeft);
            const auto right = display.find(data::kZhRight);
            const bool hasLeft = left != std::string::npos, hasRight = right != std::string::npos;
            if (hasLeft == hasRight) continue;
            std::string label = display;
            label.replace(hasLeft ? left : right, std::string_view(hasLeft ? data::kZhLeft : data::kZhRight).size(), data::kZhBoth);
            const std::string identity = PairPathKey(item.path) + " / " + label;
            auto& bucket = buckets[identity];
            bucket.label = label;
            (hasLeft ? bucket.left : bucket.right).push_back({ii, group.key});
        }
    }
    for (auto& [identity, bucket] : buckets) {
        if (bucket.left.size() != 1 || bucket.right.size() != 1) continue;
        const std::string key = GroupHash("paired / " + identity, "g_");
        auto& leftRef = bucket.left.front();
        auto& rightRef = bucket.right.front();
        std::vector<std::string> children{leftRef.key, rightRef.key};
        std::sort(children.begin(), children.end());
        state.pairs[key] = children;
        for (const auto& ref : {leftRef, rightRef}) {
            auto& item = state.items[ref.item];
            auto existing = item.groupByKey.find(key);
            std::vector<std::uint8_t> combined(static_cast<std::size_t>(item.geometry.triangles.size()), 0);
            std::size_t count = 0;
            if (existing != item.groupByKey.end()) {
                combined = item.groups[static_cast<std::size_t>(existing->second)].tris;
            }
            for (const auto& childKey : children) {
                auto child = item.groupByKey.find(childKey);
                if (child == item.groupByKey.end()) continue;
                auto& childGroup = item.groups[static_cast<std::size_t>(child->second)];
                for (std::size_t t = 0; t < combined.size() && t < childGroup.tris.size(); ++t)
                    if (childGroup.tris[t]) combined[t] = 1;
                childGroup.editable = false; // kept in mask.groups but removed from editable groups
            }
            for (auto v : combined) count += v ? 1 : 0;
            GroupTri paired{key, bucket.label, std::move(combined), static_cast<int>(count), true};
            if (existing != item.groupByKey.end()) {
                item.groups[static_cast<std::size_t>(existing->second)] = std::move(paired);
            } else {
                item.groupByKey.emplace(key, static_cast<int>(item.groups.size()));
                item.groups.push_back(std::move(paired));
            }
        }
    }

    // Remove stale pair children that were merged away from global editable set; collect labels.
    for (const auto& item : state.items) {
        for (const auto& group : item.groups) {
            if (!group.editable) continue;
            state.labels.emplace(group.key, group.raw);
        }
    }

    // Precompute per-triangle pick target (smallest editable group, key tie-break).
    for (auto& item : state.items) {
        const int ntri = static_cast<int>(item.geometry.triangles.size());
        item.pickGroup.assign(static_cast<std::size_t>(ntri), -1);
        for (int tri = 0; tri < ntri; ++tri) {
            int best = -1;
            int bestSize = 0;
            std::string_view bestKey;
            for (std::size_t gi = 0; gi < item.groups.size(); ++gi) {
                const auto& group = item.groups[gi];
                if (!group.editable || tri >= static_cast<int>(group.tris.size()) || !group.tris[static_cast<std::size_t>(tri)]) continue;
                if (best < 0 || group.size < bestSize || (group.size == bestSize && group.key < bestKey)) {
                    best = static_cast<int>(gi);
                    bestSize = group.size;
                    bestKey = group.key;
                }
            }
            item.pickGroup[static_cast<std::size_t>(tri)] = best;
        }
    }

    // Average height of each editable group (for part classification) and its source renderer name.
    std::map<std::string, float> groupY;
    std::map<std::string, std::string> groupRenderer;
    for (const auto& item : state.items) {
        if (item.positions.empty()) continue;
        for (const auto& group : item.groups) {
            if (!group.editable) continue;
            double sum = 0.0;
            long count = 0;
            for (int tri = 0; tri < static_cast<int>(group.tris.size()); ++tri) {
                if (!group.tris[static_cast<std::size_t>(tri)]) continue;
                const auto& t = item.geometry.triangles[static_cast<std::size_t>(tri)];
                for (int k = 0; k < 3; ++k) {
                    const int v = t.vertex[static_cast<std::size_t>(k)];
                    if (v < 0 || v >= item.geometry.vertexCount) continue;
                    sum += item.positions[static_cast<std::size_t>(v)][1];
                    ++count;
                }
            }
            if (count > 0) groupY[group.key] = static_cast<float>(sum / static_cast<double>(count));
            groupRenderer[group.key] = item.rendererName;
        }
    }

    // Global editable group list for UI (sorted by part category, then translated label).
    for (const auto& [key, label] : state.labels) {
        UiGroupInfo info;
        info.key = key;
        info.raw = label;
        info.display = DisplayLabelForKey(key, info.raw);
        info.editable = true;
        float t = 0.5f;
        if (const auto y = groupY.find(key); y != groupY.end() && modelMaxY > modelMinY)
            t = (y->second - modelMinY) / (modelMaxY - modelMinY);
        const std::string renderer = [&] { auto it = groupRenderer.find(key); return it != groupRenderer.end() ? it->second : std::string{}; }();
        info.category = ClassifyPart(info.raw, renderer, t);
        state.groups.push_back(std::move(info));
    }
    std::sort(state.groups.begin(), state.groups.end(), [](const UiGroupInfo& a, const UiGroupInfo& b) {
        if (a.category != b.category) return a.category < b.category;
        if (a.display != b.display) return a.display < b.display;
        return a.key < b.key;
    });
}

} // namespace partshide
