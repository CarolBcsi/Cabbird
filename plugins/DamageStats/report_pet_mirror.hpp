// SPDX-License-Identifier: AGPL-3.0-only
#pragma once

// Included inside damage_stats::pet_effect. The source is a catalog prefab,
// never an active instance. Only the mesh colour writer is reproduced,
// on a private mesh under an inactive parent.
namespace mirror {
#include "report_pet_order.hpp"
inline constexpr auto rect="UnityEngine.RectTransform",filter="UnityEngine.MeshFilter",mr="UnityEngine.MeshRenderer";
inline constexpr auto tintType="Lens.Framework.UI.LRendererColorController";
inline constexpr auto childClip="UnityEngine.AnimationClip";
// The selected petbox clip switches groups. The individual ring and star
// animations have their own owners, clocks and default clips. Do not start
// the source components or substitute the default for the selected track.
struct ChildTrack {
    Root owner,asset;
    float length;
    bool loop;
    float Time(float seconds) const { return loop ? std::fmod(seconds,length) : std::min(seconds,length); }
};
struct Scene {
    std::vector<Root> meshes,colors,draws;
    std::vector<ChildTrack> children;
    void Bind(Runtime& r,Object* anim,Object* dest) {
        if (!r.Value<bool>(Get(r,anim,"UnityEngine.Behaviour","get_enabled",b)) ||
            !r.Value<bool>(Get(r,anim,animation,"get_playAutomatically",b))) return;
        auto* asset=Get(r,anim,animation,"get_clip",childClip);
        if (!asset) return;
        const float length=r.Value<float>(Get(r,asset,childClip,"get_length",f));
        if (!(length>0 && std::isfinite(length))) return;
        auto* events=Get(r,asset,childClip,"get_events","UnityEngine.AnimationEvent[]");
        Require(events && r.Items(events).empty(),"pet child clip has unverified events");
        const bool loop=r.Value<bool>(Get(r,asset,"UnityEngine.Motion","get_isLooping",b));
        children.push_back({Root(r,dest),Root(r,asset),length,loop});
    }
    void Release(Runtime& r) noexcept {
        children.clear();
        draws.clear();
        for (auto& part:colors) try {
            r.Invoke(r.Method(tintType,"ReclaimInstanceMesh",v),part.Get());
        } catch (...) {}
        colors.clear();
        for (auto& data:meshes) try {
            r.Invoke(r.Method(obj,"Destroy",v,{obj},true),nullptr,{data.Get()});
        } catch (...) {}
        meshes.clear();
    }
};
struct Node {
    Object* source{};
    Object* tr{};
    std::size_t parent{};
    bool self{},visible{},isRect{};
    Object* meshFilter{};
    Object* draw{};
    Object* result{};
    Object* color{};
    Object* anim{};
    Order order{};
};
struct Review {
    int sprites{},empty{},alpha{},meshes{};
    std::set<std::string> unsupported;

    void Inspect(Runtime& r,Node& node) {
        auto* all=r.Invoke(r.Method(go,"GetComponents","UnityEngine.Component[]",{"System.Type"}),
                           node.source,{r.SystemType(comp)});
        for (auto* part:r.Items(all)) {
            const auto type=part ? r.TypeName(part) : "missing";
            if (type==animation) { node.anim=part; continue; }
            if (type==transform || type==rect || type==animator || type=="LAnimation") continue;
            if (type==filter) { node.meshFilter=part; continue; }
            if (type==mr) {
                if (r.Value<bool>(Get(r,part,renderer,"HasPropertyBlock",b))) unsupported.insert("property block");
                node.draw=part;
                ++meshes;
                continue;
            }
            if (type=="UnityEngine.Canvas") {
                // Lod0 has a canvas for ordering, not a graphic. Its
                // renderers and image components still go through review.
                if (r.Value<bool>(Get(r,part,"UnityEngine.Behaviour","get_enabled",b))) node.order.Canvas(r,part);
                continue;
            }
            if (!node.visible && type!=tintType && type!="UnityEngine.Rendering.SortingGroup") continue;
            // These bridges alone contain no renderable geometry. Controllers
            // and actual graphics are checked separately, not cloned.
            if (type=="UnityEngine.CanvasRenderer") {
                if (r.Value<int>(Get(r,part,type.c_str(),"get_materialCount",i))) unsupported.insert("CanvasRenderer material");
                continue;
            }
            if (type=="Lens.Framework.UI.LRendererGroup" ||
                type=="Lens.Framework.UI.LCanvasGroupRendererBridge" || type=="Lens.Framework.UI.LRendererMaskBridge" ||
                type=="Lens.Framework.UI.LSortingOrderFromCanvas") continue;
            if (type!="Lens.Framework.UI.LImage" && type!="UnityEngine.CanvasGroup" &&
                type!="Lens.Framework.UI.LRendererGroupController" && type!=tintType &&
                type!="UnityEngine.Rendering.SortingGroup") {
                unsupported.insert(type);
                continue;
            }
            if (!r.Value<bool>(Get(r,part,"UnityEngine.Behaviour","get_enabled",b))) continue;
            if (type=="Lens.Framework.UI.LImage") {
                constexpr auto image="UnityEngine.UI.Image",sprite="UnityEngine.Sprite";
                if (Get(r,part,image,"get_overrideSprite",sprite) || Get(r,part,image,"get_sprite",sprite)) ++sprites;
                else {
                    ++empty;
                    if (!r.Value<bool>(Get(r,part,type.c_str(),"get_cullNoneSprite",b))) unsupported.insert("unculled LImage");
                }
            } else if (type==tintType) {
                node.color=part;
            } else if (type=="UnityEngine.Rendering.SortingGroup") {
                node.order.Group(r,part);
            } else {
                const auto getter=type=="UnityEngine.CanvasGroup" ? "get_alpha" : "get_alphaValue";
                if (r.Value<float>(Get(r,part,type.c_str(),getter,f))!=1.f) ++alpha;
            }
        }
        if (node.draw && !node.meshFilter) unsupported.insert("missing mesh filter");
    }
    void Validate() const {
        if (meshes && !sprites && !alpha && unsupported.empty()) return;
        std::string msg="pet effect mesh-only: mesh="+std::to_string(meshes)+" LImage sprite="+std::to_string(sprites)+
            " null="+std::to_string(empty)+" alpha="+std::to_string(alpha);
        for (const auto& type:unsupported) msg+=" "+type;
        throw std::runtime_error(msg);
    }
};

inline void CopyColor(Runtime& r,Object* source,Object* target) {
    constexpr auto color="UnityEngine.Color",vec="UnityEngine.Vector4";
    const auto read=[&](const char* key,const char* type) {
        return r.Payload(Get(r,source,tintType,key,type),sizeof(float)*4);
    };
    const auto flag=[&](const char* key){return r.Value<bool>(Get(r,source,tintType,key,b));};
    bool uv=flag("get_writeCustom2ToUV3W"),first=flag("get_useCustom1"),second=flag("get_useCustom2");
    r.Invoke(r.Method(tintType,"set_color",v,{color}),target,{read("get_color",color)});
    r.Invoke(r.Method(tintType,"set_writeCustom2ToUV3W",v,{b}),target,{&uv});
    r.Invoke(r.Method(tintType,"SetCustomData",v,{vec,vec,b,b}),target,
             {read("get_custom1",vec),read("get_custom2",vec),&first,&second});
}

inline Object* Build(Runtime& r,Node& node,Object* parent,Object* rectTypes,Scene& scene) {
    auto* name=Get(r,node.source,obj,"get_name",str);
    auto* result=r.New(go,false);
    if (node.isRect) r.Invoke(r.Method(go,".ctor",v,{str,"System.Type[]"}),result,{name,rectTypes});
    else r.Invoke(r.Method(go,".ctor",v,{str}),result,{name});
    Object* dest{};
    try {
        // The constructor above creates only an empty native transform.
        // Attach it before adding any renderer. The parent owns all children.
        bool keepWorld=false;
        dest=Get(r,result,go,"get_transform",transform);
        r.Invoke(r.Method(transform,"SetParent",v,{transform,b}),dest,{parent,&keepWorld});
        Require(!r.Value<bool>(Get(r,result,go,"get_activeInHierarchy",b)),"pet mirror parent is active");
    } catch (...) {
        try { r.Invoke(r.Method(obj,"Destroy",v,{obj},true),nullptr,{result}); } catch (...) {}
        throw;
    }
    if (!node.self) {
        bool off=false;
        r.Invoke(r.Method(go,"SetActive",v,{b}),result,{&off});
    }
    const auto copy=[&](const char* cls,const char* key,const char* type,std::size_t count) {
        auto* src=Get(r,node.tr,cls,(std::string("get_")+key).c_str(),type);
        r.Invoke(r.Method(cls,std::string("set_")+key,v,{type}),dest,{r.Payload(src,sizeof(float)*count)});
    };
    constexpr auto vec="UnityEngine.Vector3";
    if (node.isRect) {
        for (const char* key:{"anchorMin","anchorMax","pivot","sizeDelta"}) copy(rect,key,"UnityEngine.Vector2",2);
        copy(rect,"anchoredPosition3D",vec,3);
    } else copy(transform,"localPosition",vec,3);
    copy(transform,"localRotation","UnityEngine.Quaternion",4);
    copy(transform,"localScale",vec,3);

    const auto add=[&](const char* type) {
        return r.Invoke(r.Method(go,"AddComponent",comp,{"System.Type"}),result,{r.SystemType(type)});
    };
    if (node.meshFilter) {
        auto* data=Get(r,node.meshFilter,filter,"get_sharedMesh",mesh);
        if (node.color && node.draw && data) {
            auto* localMesh=r.Invoke(r.Method(tintType,"CreateRuntimeMeshCopyFromBaseline",mesh,{mesh},true),nullptr,{data});
            Require(localMesh && localMesh!=data,"pet effect mesh copy unavailable");
            scene.meshes.emplace_back(r,localMesh);
            data=localMesh;
        }
        r.Invoke(r.Method(filter,"set_sharedMesh",v,{mesh}),add(filter),{data});
    }
    if (node.draw) {
        auto* target=add(mr);
        constexpr auto materials="UnityEngine.Material[]";
        auto* shared=Get(r,node.draw,renderer,"get_sharedMaterials",materials);
        r.Invoke(r.Method(renderer,"set_sharedMaterials",v,{materials}),target,{shared});
        bool enabled=r.Value<bool>(Get(r,node.draw,renderer,"get_enabled",b));
        r.Invoke(r.Method(renderer,"set_enabled",v,{b}),target,{&enabled});
        if (node.color) {
            auto* writer=add(tintType);
            Require(writer,"pet effect colour controller unavailable");
            scene.colors.emplace_back(r,writer);
            CopyColor(r,node.color,writer);
        }
        node.order.Renderer(r,node.draw);
        node.draw=target;
    }
    return result;
}
} // namespace mirror

inline std::pair<Object*,Object*> Mirror(Runtime& r,Object* source,Object* privateParent,Object* sourceTrackOwner,
                                         mirror::Scene& scene) {
    Require(r.Is(source,r.Class(go)) && !r.Value<bool>(Get(r,source,go,"get_activeInHierarchy",b)),
            "pet effect requires a prefab");
    Require(source!=privateParent && !r.Value<bool>(Get(r,privateParent,go,"get_activeSelf",b)),
            "pet effect requires a private inactive parent");
    std::vector<mirror::Node> nodes{{source}};
    mirror::Review review;
    std::size_t owner=std::size_t(-1);
    // Preflight the whole hierarchy before creating anything. Retain sibling
    // order and the exact names used by the original animation bindings.
    for (std::size_t n=0;n<nodes.size();++n) {
        auto& node=nodes[n];
        Require(node.source!=privateParent,"pet effect parent is inside the prefab");
        if (node.source==sourceTrackOwner) owner=n;
        auto* tr=Get(r,node.source,go,"get_transform",transform);
        node.tr=tr;
        node.isRect=r.Is(tr,r.Class(mirror::rect));
        node.self=r.Value<bool>(Get(r,node.source,go,"get_activeSelf",b));
        // The prefab root is a container, not a visibility switch for its
        // authored children. Its entire private parent is already inactive.
        node.visible=!n || (node.self && nodes[node.parent].visible);
        if (n) node.order=nodes[node.parent].order;
        review.Inspect(r,node);
        const int count=r.Value<int>(Get(r,tr,transform,"get_childCount",i));
        for (int j=0;j<count;++j) {
            auto* child=r.Invoke(r.Method(transform,"GetChild",transform,{i}),tr,{&j});
            nodes.push_back({Get(r,child,comp,"get_gameObject",go),child,n});
        }
    }
    Require(owner<nodes.size(),"pet track owner outside prefab");
    if (!nodes[0].isRect) review.unsupported.insert("no root RectTransform");
    else {
        struct Bounds { float x,y,w,h; };
        const auto canvas=r.Value<Bounds>(Get(r,nodes[0].tr,mirror::rect,"get_rect","UnityEngine.Rect"),"UnityEngine.Rect");
        if (!(canvas.w>0 && canvas.h>0)) review.unsupported.insert("empty root canvas");
    }
    review.Validate();
    auto* rectTypes=r.Array(r.Class("System.Type"),1);
    r.ArraySet(rectTypes,0,r.SystemType(mirror::rect));
    std::vector<const mirror::Node*> layers;
    for (std::size_t n=0;n<nodes.size();++n) {
        auto& node=nodes[n];
        auto* parent=n ? nodes[node.parent].result : privateParent;
        node.result=mirror::Build(r,node,Get(r,parent,go,"get_transform",transform),rectTypes,scene);
        if (node.anim && n!=owner) scene.Bind(r,node.anim,node.result);
        if (node.draw) layers.push_back(&node);
    }
    std::stable_sort(layers.begin(),layers.end(),[](auto* a,auto* other){return a->order<other->order;});
    for (auto* node:layers) scene.draws.emplace_back(r,node->draw);
    return {nodes[0].result,nodes[owner].result};
}
