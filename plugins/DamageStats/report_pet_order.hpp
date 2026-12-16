// SPDX-License-Identifier: AGPL-3.0-only
#pragma once

// Included inside damage_stats::pet_effect::mirror. Copies inherit the
// enclosing groups and share one encounter sequence for this prefab only.
struct Order {
    // The component review has already excluded disabled groups.
    void Group(Runtime& r,Object* part) {
        constexpr auto group="UnityEngine.Rendering.SortingGroup";
        if (r.Value<bool>(Get(r,part,group,"get_sortAtRoot",b))) {
            path_.clear();
            leaf_=false;
        }
        Append(r,part,group,false);
    }
    void Renderer(Runtime& r,Object* part) { Append(r,part,renderer,true); }
    void Canvas(Runtime& r,Object* part) {
        constexpr auto canvas="UnityEngine.Canvas";
        if (!r.Value<bool>(Get(r,part,canvas,"get_overrideSorting",b))) return;
        path_.clear();
        leaf_=false;
        Append(r,part,canvas,false);
    }
    bool operator<(const Order& other) const { return path_<other.path_; }

private:
    // A group's tie-break precedes all descendant keys, keeping equal
    // priority groups contiguous even when their renderer orders overlap.
    std::vector<std::tuple<int,int,std::size_t>> path_;
    std::shared_ptr<std::size_t> next_=std::make_shared<std::size_t>();
    bool leaf_{};

    void Append(Runtime& r,Object* part,const char* type,bool leaf) {
        int id=r.Value<int>(Get(r,part,type,"get_sortingLayerID",i));
        const auto* value=r.Method("UnityEngine.SortingLayer","GetLayerValueFromID",i,{i},true);
        const int layer=r.Value<int>(r.Invoke(value,nullptr,{&id}));
        const int order=r.Value<int>(Get(r,part,type,"get_sortingOrder",i));
        // A renderer on the parent is a sibling, not a sorting group.
        if (leaf_) path_.pop_back();
        path_.emplace_back(layer,order,(*next_)++);
        leaf_=leaf;
    }
};
