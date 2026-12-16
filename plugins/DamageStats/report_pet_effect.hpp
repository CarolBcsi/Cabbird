// SPDX-License-Identifier: AGPL-3.0-only
#pragma once

#include "cabbird/sdk/cpp.hpp"
#include "cabbird/plugin_support/world_hud_icons.hpp"
#include "kibo_appearance.hpp"
#include "report_pet_trail.hpp"

#include <algorithm>
#include <array>
#include <chrono>
#include <cmath>
#include <memory>
#include <tuple>
#include <optional>
#include <set>
#include <vector>

namespace damage_stats {
namespace pet_effect {
using cabbird::plugins::native::Runtime;
using cabbird::plugins::native::Root;
using cabbird::plugins::native::Object;
using cabbird::plugins::native::Require;
inline constexpr auto go="UnityEngine.GameObject", obj="UnityEngine.Object", comp="UnityEngine.Component";
inline constexpr auto v="System.Void", b="System.Boolean", i="System.Int32", f="System.Single", str="System.String";
inline constexpr auto animation="UnityEngine.Animation", animator="UnityEngine.Animator", clip="UnityEngine.AnimationClip";
inline constexpr auto transform="UnityEngine.Transform", mesh="UnityEngine.Mesh", matrix="UnityEngine.Matrix4x4";
inline constexpr auto renderer="UnityEngine.Renderer", mat="UnityEngine.Material", cb="UnityEngine.Rendering.CommandBuffer";
inline constexpr auto controller="UnityEngine.RuntimeAnimatorController", prop="UnityEngine.MaterialPropertyBlock";
inline constexpr auto targetId="UnityEngine.Rendering.RenderTargetIdentifier", rt="UnityEngine.RenderTexture";
inline constexpr auto readback="UnityEngine.Rendering.AsyncGPUReadbackRequest", handle="YooAsset.AssetHandle";
inline constexpr auto path="UI/UIEffect/PetFlash/ShiningFlashFX_Lod2.prefab";

// CellconPetCardEffects uses "shining" for shiny and "flash" for starlit.
constexpr const char* ClipName(unsigned form) {
    if (IsShiny(form)) return IsStarlit(form) ? "anim_petbox_shiningflashfx_opt" : "anim_petbox_shiningfx_opt";
    return IsStarlit(form) ? "anim_petbox_flashfx_opt" : nullptr;
}
inline Object* Get(Runtime& r,Object* owner,const char* type,const char* method,const char* result) {
    return r.Invoke(r.Method(type,method,result),owner);
}
inline auto Components(Runtime& r,Object* root,const char* type) {
    bool inactive=true;
    return r.Items(r.Invoke(r.Method(go,"GetComponentsInChildren","UnityEngine.Component[]",{"System.Type",b}),
                   root,{r.SystemType(type),&inactive}));
}
inline Object* RequestAsset(Runtime& r,bool alternateLod) {
    constexpr auto assets="Lens.Framework.AzurAssets",package="YooAsset.ResourcePackage";
    auto* name=r.String(alternateLod ? "UI/UIEffect/PetFlash/ShiningFlashFX_Lod0.prefab" : path);
    Require(r.Value<bool>(r.Invoke(r.Method(assets,"CheckLocationValid",b,{str},true),nullptr,{name})),
            "pet effect location unavailable");
    int priority=r.Enum("YooAsset.LoadPriority","Mid");
    for (const auto getter:{"get_DefaultPackageName","get_StaticPackageName"}) {
        auto* id=r.Invoke(r.Method(assets,getter,str,{},true));
        auto* bundle=r.Invoke(r.Method("YooAsset.YooAssets","TryGetPackage",package,{str},true),nullptr,{id});
        if (!bundle || !r.Value<bool>(r.Invoke(r.Method(package,"CheckLocationValid",b,{str}),bundle,{name}))) continue;
        auto* asset=r.Invoke(r.Method(package,"LoadAssetAsync",handle,{str,"System.Type","YooAsset.LoadPriority"}),
                             bundle,{name,r.SystemType(go),&priority});
        Require(asset,"pet effect request failed");
        return asset;
    }
    throw std::runtime_error("pet effect package missing");
}

#include "report_pet_mirror.hpp"

struct Track {
    Object* owner{};
    Object* asset{};
    float duration{};
};
inline Track Resolve(Runtime& r,Object* copy,const char* key) {
    Require(copy && !r.Value<bool>(Get(r,copy,go,"get_activeInHierarchy",b)),"pet effect not isolated");
    Track track;
    const auto add=[&](Object* component,Object* asset) {
        if (!asset) return;
        Require(!track.asset,"ambiguous pet effect clip");
        auto* events=Get(r,asset,clip,"get_events","UnityEngine.AnimationEvent[]");
        Require(events && r.Items(events).empty(),"pet effect clip has unverified events");
        track={Get(r,component,comp,"get_gameObject",go),asset,r.Value<float>(Get(r,asset,clip,"get_length",f))};
    };
    for (auto* a:Components(r,copy,animation))
        add(a,r.Invoke(r.Method(animation,"GetClip",clip,{str}),a,{r.String(key)}));
    for (auto* a:Components(r,copy,animator)) {
        auto* ctl=Get(r,a,animator,"get_runtimeAnimatorController",controller);
        if (!ctl) continue;
        for (auto* c:r.Items(Get(r,ctl,controller,"get_animationClips","UnityEngine.AnimationClip[]")))
            if (c && r.View().ReadString(Get(r,c,obj,"get_name",str),128).value_or("")==key) add(a,c);
    }
    Require(track.asset && track.owner && track.duration>0 && std::isfinite(track.duration),"pet effect track unavailable");
    return track;
}

struct Rect { float x,y,w,h; };
inline Object* Projection(Runtime& r,Rect box) {
    Require(box.w>0 && box.h>0 && std::isfinite(box.w) && std::isfinite(box.h),"invalid pet effect canvas");
    float x=box.x,y=box.y;
    float right=x+box.w,top=y+box.h,nearZ=-1000,farZ=1000;
    // SetViewProjectionMatrices consumes the camera projection. Converting
    // here as well can reverse winding on the private render target.
    return r.Invoke(r.Method(matrix,"Ortho",matrix,{f,f,f,f,f,f},true),nullptr,{&x,&right,&y,&top,&nearZ,&farZ});
}
using Model=std::array<float,16>;
struct Layer { Object* draw; Model model; Object* data{}; };
struct Coverage {
    float origin[2]{},span{},radius{};
    // The nominal root can be just the attachment point. Use a square
    // around that same centre, leaving a texel for the filtered edge.
    float Side(int size) const {
        return std::max(span,2*radius*size/std::max(1,size-2));
    }
    void Measure(Runtime& r,Object* data,const Model& model,const Model& view) {
        struct Box { float center[3],extent[3]; };
        const auto box=r.Value<Box>(Get(r,data,mesh,"get_bounds","UnityEngine.Bounds"),"UnityEngine.Bounds");
        for (int axis=0;axis<2;++axis) {
            float center=0,extent=0;
            for (int j=0;j<4;++j) {
                float coefficient=0;
                for (int k=0;k<4;++k) coefficient+=view[4*k+axis]*model[4*j+k];
                if (j==3) center+=coefficient;
                else {center+=coefficient*box.center[j];extent+=std::abs(coefficient)*box.extent[j];}
            }
            radius=std::max(radius,std::abs(center-origin[axis])+extent);
        }
    }
};
// The prefab's attachment is not the centre of the orbit. Its mesh
// quads include substantial transparent padding. Locate actual light in
// several native poses, then render the entire loop at the fitted resolution.
struct Orbit {
    static constexpr unsigned probes=24;
    unsigned poses{};
    int left{},right{},top{},bottom{};
    Rect window{};
    bool Ready() const { return poses==probes; }
    void Measure(const std::uint8_t* rgba,int size) {
        if (!poses) {left=top=size;right=bottom=0;}
        for (int y=0;y<size;++y) for (int x=0;x<size;++x) {
            if (rgba[(y*size+x)*4+3]<12) continue;
            left=std::min(left,x);right=std::max(right,x+1);
            top=std::min(top,y);bottom=std::max(bottom,y+1);
        }
        if (++poses!=probes || right<=left || bottom<=top) return;
        const float unit=window.w/size;
        const float cx=window.x+(left+right)*.5f*unit;
        const float cy=window.y+window.h-(top+bottom)*.5f*unit;
        // Keep a small guard for subpixel glints between measured phases.
        const float guard=6.f*size/256.f;
        const float w=(right-left+guard)*unit,h=(bottom-top+guard)*unit;
        window={cx-w*.5f,cy-h*.5f,w,h};
    }
};
inline auto Visible(Runtime& r,const mirror::Scene& scene,Object* root) {
    std::vector<Layer> ordered;
    for (const auto& draw:scene.draws) {
        auto* mr=draw.Get();
        if (!r.Value<bool>(Get(r,mr,renderer,"get_enabled",b))) continue;
        auto* local=Get(r,mr,comp,"get_transform",transform);
        auto* tr=local;
        while (tr!=root) {
            Require(tr,"pet effect mesh outside clone");
            auto* owner=Get(r,tr,comp,"get_gameObject",go);
            if (!r.Value<bool>(Get(r,owner,go,"get_activeSelf",b))) break;
            tr=Get(r,tr,transform,"get_parent",transform);
        }
        // The inactive renderer does not participate in scene culling.
        // Read the transform the animation actually wrote, once per pose.
        if (tr==root) ordered.push_back({mr,r.Value<Model>(Get(r,local,transform,"get_localToWorldMatrix",matrix),matrix)});
    }
    return ordered;
}
inline Object* MeshData(Runtime& r,Object* mr) {
    constexpr auto filter="UnityEngine.MeshFilter";
    auto* mf=r.Invoke(r.Method(comp,"GetComponent",comp,{"System.Type"}),mr,{r.SystemType(filter)});
    Require(mf,"pet effect mesh filter missing");
    auto* m=Get(r,mf,filter,"get_sharedMesh",mesh);
    Require(m,"pet effect mesh missing");
    return m;
}
inline void DrawMesh(Runtime& r,Object* cmd,Object* block,Layer& layer) {
    auto* mr=layer.draw;
    auto* m=layer.data;
    const auto materials=r.Items(Get(r,mr,renderer,"get_sharedMaterials","UnityEngine.Material[]"));
    const int count=r.Value<int>(Get(r,m,mesh,"get_subMeshCount",i));
    Require(count>0 && materials.size()==std::size_t(count),"pet effect submesh mismatch");
    const auto* draw=r.Method(cb,"DrawMesh",v,{mesh,matrix,mat,i,i,prop});
    int pass=0;
    for (int j=0;j<count;++j) {
        Require(materials[j] && r.Value<int>(Get(r,materials[j],mat,"get_passCount",i))==1,"unsupported pet effect material");
        r.Invoke(r.Method(renderer,"GetPropertyBlock",v,{prop,i}),mr,{block,&j});
        if (r.Value<bool>(Get(r,block,prop,"get_isEmpty",b)))
            r.Invoke(r.Method(renderer,"GetPropertyBlock",v,{prop}),mr,{block});
        r.Invoke(draw,cmd,{m,layer.model.data(),materials[j],&j,&pass,block});
    }
}

#include "report_pet_blend.hpp"

struct Pass {
    using Surface=cabbird::plugins::world_hud::HudIcons;
    std::optional<Root> buffer,target,request;
    std::vector<std::uint8_t> pixels;
    unsigned retries{};
    bool deferred{};

    void Open(Runtime& r,int size) {
        auto* surface=r.New(rt,false);
        int depth=24,format=r.Enum("UnityEngine.RenderTextureFormat","ARGB32");
        r.Invoke(r.Method(rt,".ctor",v,{i,i,i,"UnityEngine.RenderTextureFormat"}),surface,{&size,&size,&depth,&format});
        buffer.emplace(r,surface);
        Require(r.Value<bool>(Get(r,surface,rt,"Create",b)),"pet effect surface unavailable");
        auto* id=r.New(targetId,false);
        r.Invoke(r.Method(targetId,".ctor",v,{"UnityEngine.Texture"}),id,{surface});
        target.emplace(r,id);
    }
    void Submit(Runtime& r) {
        try {
            auto* next=Surface::RequestPixels(r,buffer->Get());
            Require(next,"pet effect readback request failed");
            request.emplace(r,next);
            deferred=false;
        } catch (const std::runtime_error& ex) {
            // As with movies, a busy readback queue can reject submission.
            // Do not discard the other pass or advance the pose clock.
            if (std::string_view(ex.what()).find("AsyncGPUReadback.Request raised System.NullReferenceException")
                ==std::string_view::npos || retries>=2) throw;
            ++retries;
            deferred=true;
        }
    }
    bool Poll(Runtime& r,int size) {
        if (deferred) { Submit(r);return false; }
        if (!request) return true;
        auto* req=request->Get();
        if (!r.Value<bool>(Get(r,req,readback,"get_done",b))) return false;
        if (r.Value<bool>(Get(r,req,readback,"get_hasError",b))) {
            // A completed Unity request is readable for just one frame.
            // The pair of surfaces is immutable until both reads succeed.
            Require(retries<2,"pet effect readback unavailable after two retries");
            request.reset();
            ++retries;
            Submit(r);
            return false;
        }
        Surface::VisitPixels(r,req,size,size,1.f,[&](const CabbirdTextureRequestV1& image,float) {
            const auto& bytes=image.encoded_bytes;
            pixels.assign(bytes.data,bytes.data+bytes.size);
            return true;
        },[](const char* reason)->bool {throw std::runtime_error(reason);});
        request.reset();
        return true;
    }
    void Drain(Runtime& r) noexcept {
        deferred=false;
        // Cancellation only. Normal samples are always polled, never waited.
        if (request) try {
            if (!r.Value<bool>(Get(r,request->Get(),readback,"get_done",b)))
                r.Invoke(r.Method(readback,"WaitForCompletion",v),request->Get());
        } catch (...) {}
        request.reset();
    }
    void Close(Runtime& r) noexcept {
        target.reset();
        if (buffer) {
            try { r.Invoke(r.Method(rt,"Release",v),buffer->Get()); } catch (...) {}
            try { r.Invoke(r.Method(obj,"Destroy",v,{obj},true),nullptr,{buffer->Get()}); } catch (...) {}
            buffer.reset();
        }
    }
};
} // namespace pet_effect

// Game-domain only. All managed references retained across ticks are SDK
// roots; no active page, camera, shared material or scene renderer is edited.
class PetEffect {
    using Runtime=cabbird::plugins::native::Runtime;
    using Object=cabbird::plugins::native::Object;
    using Root=cabbird::plugins::native::Root;
    using Clock=std::chrono::steady_clock;
    std::optional<Root> file_,owner_,copy_,trackOwner_,clip_,command_,block_,projection_;
    pet_effect::Pass passes_[2];
    pet_effect::mirror::Scene scene_;
    std::vector<pet_effect::Model> pose_;
    unsigned poseChanges_{},front_{},back_{};
    bool reopened_{};
    pet_effect::Coverage coverage_;
    std::array<pet_effect::Orbit,6> orbits_{};
    std::array<PetTrail,6> trails_{};
    std::array<bool,6> alternateLod_{};
    unsigned form_{};
    float phase_{},duration_{};
    int size_{};
    bool srgb_{};
    Clock::time_point deadline_{};
    std::vector<std::uint8_t> out_;
    std::string detail_;

    void Open(Runtime& r) {
        using namespace pet_effect;
        const auto status=r.Value<int>(Get(r,file_->Get(),handle,"get_Status","YooAsset.EOperationStatus"));
        Require(status==r.Enum("YooAsset.EOperationStatus","Succeed"),"pet effect asset failed");
        auto* owner=r.New(go,false);
        r.Invoke(r.Method(go,".ctor",v,{str}),owner,{r.String("DamageStats Card FX")});
        owner_.emplace(r,owner);
        bool inactive=false;
        r.Invoke(r.Method(go,"SetActive",v,{b}),owner,{&inactive});
        auto* source=Get(r,file_->Get(),handle,"get_AssetObject",obj);
        Require(r.Is(source,r.Class(go)),"pet effect prefab unavailable");
        const auto track=Resolve(r,source,ClipName(form_));
        const auto [copy,target]=Mirror(r,source,owner,track.owner,scene_);
        copy_.emplace(r,copy);
        trackOwner_.emplace(r,target);
        clip_.emplace(r,track.asset);
        duration_=track.duration;
        command_.emplace(r,r.New(cb));
        block_.emplace(r,r.New(prop));
        for (auto& pass:passes_) pass.Open(r,size_);
        srgb_=r.Value<bool>(Get(r,passes_[0].buffer->Get(),rt,"get_sRGB",b));
        out_.resize(std::size_t(size_)*size_*4);
    }
    void Sample(Runtime& r,float phase) {
        using namespace pet_effect;
        phase_=phase;
        float time=phase*duration_;
        auto* copy=copy_->Get();
        Require(!r.Value<bool>(Get(r,copy,go,"get_activeInHierarchy",b)),"pet effect hierarchy became active");
        const auto* sample=r.Method(clip,"SampleAnimation",v,{go,f});
        r.Invoke(sample,clip_->Get(),{trackOwner_->Get(),&time});
        for (const auto& layer:scene_.children) {
            float local=layer.Time(time);
            r.Invoke(sample,layer.asset.Get(),{layer.owner.Get(),&local});
        }
        auto* root=Get(r,copy,go,"get_transform",transform);
        auto view=r.Value<Model>(Get(r,root,transform,"get_worldToLocalMatrix",matrix),matrix);
        // An inactive hierarchy does not run the UI update. Flush the
        // sampled channels through the original writer once for both passes.
        for (const auto& writer:scene_.colors)
            r.Invoke(r.Method(mirror::tintType,"Refresh",v),writer.Get());
        // The native line material scrolls independently of SampleAnimation.
        // Keep its entire footprint for fitting, but not its wall-clock
        // phase in the interleaved cache. Filter only our private draw list.
        if (!projection_ && orbits_[form_].Ready() && IsStarlit(form_)) {
            std::vector<Root> stars;
            stars.reserve(scene_.draws.size());
            for (auto& draw:scene_.draws) {
                auto* material=Get(r,draw.Get(),renderer,"get_sharedMaterial",mat);
                Require(material,"pet effect material missing");
                const auto name=r.View().ReadString(Get(r,material,obj,"get_name",str),128).value_or("");
                if (name=="mat_shiningflash_line_custom_back") ++back_;
                else if (name=="mat_shiningflash_line_custom") ++front_;
                else stars.emplace_back(std::move(draw));
            }
            scene_.draws.swap(stars);
        }
        auto layers=Visible(r,scene_,root);
        for (auto& layer:layers) layer.data=MeshData(r,layer.draw);
        // Fit once, not on every pose: a rotating ring must not pump in
        // and out as its axis-aligned bounds change.
        if (!projection_) {
            auto& orbit=orbits_[form_];
            if (!orbit.Ready()) {
                const auto bounds=r.Value<Rect>(Get(r,root,mirror::rect,"get_rect","UnityEngine.Rect"),"UnityEngine.Rect");
                coverage_.origin[0]=bounds.x+.5f*bounds.w;
                coverage_.origin[1]=bounds.y+.5f*bounds.h;
                coverage_.span=std::max(bounds.w,bounds.h);
                for (const auto& layer:layers) coverage_.Measure(r,layer.data,layer.model,view);
                const float side=coverage_.Side(size_)*1.2f;
                orbit.window={coverage_.origin[0]-side*.5f,coverage_.origin[1]-side*.5f,side,side};
            }
            projection_.emplace(r,Projection(r,orbit.window));
        }
        if (!pose_.empty() && !std::equal(pose_.begin(),pose_.end(),layers.begin(),layers.end(),
                [](const Model& prev,const Layer& next){return prev==next.model;})) ++poseChanges_;
        pose_.clear();
        for (const auto& layer:layers) pose_.push_back(layer.model);
        auto* cmd=command_->Get();
        r.Invoke(r.Method(cb,"Clear",v),cmd);
        bool yes=true;
        Rect viewport{0,0,float(size_),float(size_)};
        for (auto& pass:passes_) {
            const float c=&pass==passes_ ? 0.f : 1.f;
            float rgba[]{c,c,c,c};
            r.Invoke(r.Method(cb,"SetRenderTarget",v,{targetId}),cmd,{r.Payload(pass.target->Get())});
            r.Invoke(r.Method(cb,"SetViewport",v,{"UnityEngine.Rect"}),cmd,{&viewport});
            r.Invoke(r.Method(cb,"ClearRenderTarget",v,{b,b,"UnityEngine.Color"}),cmd,{&yes,&yes,rgba});
            r.Invoke(r.Method(cb,"SetViewProjectionMatrices",v,{matrix,matrix}),cmd,
                     {view.data(),r.Payload(projection_->Get(),sizeof(float)*16)});
            for (auto& layer:layers) DrawMesh(r,cmd,block_->Get(),layer);
        }
        r.Invoke(r.Method("UnityEngine.Graphics","ExecuteCommandBuffer",v,{cb},true),nullptr,{cmd});
        for (auto& pass:passes_) {
            pass.retries=0;
            pass.Submit(r);
        }
    }
public:
    std::string Summary() const {
        const auto& fit=orbits_[form_].window;
        return std::string(alternateLod_[form_] ? ", Lod0" : ", Lod2")+", child tracks="+std::to_string(scene_.children.size())+", layers="+std::to_string(pose_.size())+
            ", pose changes="+std::to_string(poseChanges_)+", fitted="+std::to_string(fit.w)+"x"+std::to_string(fit.h)+
            (IsStarlit(form_) ? ", time-based ribbons skipped="+std::to_string(front_)+"/"+std::to_string(back_) : "");
    }
    float Duration() const noexcept { return duration_; }
    bool Pending() const noexcept { return file_.has_value(); }
    bool Reading() const noexcept {
        return passes_[0].request || passes_[1].request || passes_[0].deferred || passes_[1].deferred;
    }
    std::string TakeDetail() { return std::exchange(detail_,{}); }
    void Stop(Runtime& r) noexcept {
        using namespace pet_effect;
        for (auto& pass:passes_) pass.Drain(r);
        if (command_) try { r.Invoke(r.Method(cb,"Release",v),command_->Get()); } catch (...) {}
        command_.reset(); block_.reset(); projection_.reset();
        for (auto& pass:passes_) pass.Close(r);
        scene_.Release(r);
        pose_.clear();
        poseChanges_=front_=back_=0;
        coverage_={};
        trackOwner_.reset(); clip_.reset(); copy_.reset();
        if (owner_) try { r.Invoke(r.Method(obj,"Destroy",v,{obj},true),nullptr,{owner_->Get()}); } catch (...) {}
        owner_.reset();
        if (file_) try { r.Invoke(r.Method(handle,"Dispose",v),file_->Get()); } catch (...) {}
        file_.reset();
        form_=0; duration_=0;
    }

    template<class Receive>
    bool Tick(Runtime& r,unsigned form,float phase,int size,Receive&& receive) {
        using namespace pet_effect;
        try {
            Require(ClipName(form) && size>0 && size<=petResolution && phase>=0 && phase<=1,"invalid pet effect selection");
            const auto now=Clock::now();
            if (form!=form_ || size!=size_) {
                Stop(r);
                detail_.clear();
                file_.emplace(r,RequestAsset(r,alternateLod_[form]));
                form_=form; size_=size;
                deadline_=now+std::chrono::seconds(10);
                return true;
            }
            Require(now<deadline_,"pet effect timed out");
            if (!copy_) {
                if (!r.Value<bool>(Get(r,file_->Get(),handle,"get_IsDone",b))) return true;
                Open(r);
            }
            auto& orbit=orbits_[form_];
            if (!orbit.Ready()) phase=float(orbit.poses)/Orbit::probes;
            if (Reading()) {
                const bool dark=passes_[0].Poll(r,size_);
                const bool light=passes_[1].Poll(r,size_);
                if (!dark || !light) return true;
                if (phase==phase_) {
                    Require(Straight(passes_[0].pixels.data(),passes_[1].pixels.data(),out_.data(),size_,srgb_),
                            "unsupported pet effect blending");
                    deadline_=now+std::chrono::seconds(5);
                    reopened_=false;
                    if (!orbit.Ready()) {
                        orbit.Measure(out_.data(),size_);
                        if (orbit.Ready()) projection_.reset();
                        return true;
                    }
                    if (IsStarlit(form_) && (front_ || back_))
                        trails_[form_].Apply(out_.data(),size_,phase_,duration_);
                    receive(static_cast<const std::uint8_t*>(out_.data()),size_,size_);
                    return true;
                }
            }
            Sample(r,phase);
            return true;
        } catch (const std::exception& error) { detail_=error.what(); }
          catch (...) { detail_="pet effect sampling failed"; }
        Stop(r);
        // A 512px pair can also expire repeatedly after successful submission.
        // Reopen once at this exact pose, keeping prior samples and timing.
        if (!reopened_ && (detail_=="pet effect readback unavailable after two retries" ||
            detail_.find("AsyncGPUReadback.Request raised System.NullReferenceException")!=std::string::npos)) {
            reopened_=true;
            return true;
        }
        reopened_=false;
        // Prefer the PetBox variant with the animated ribbon. Only
        // change prefab before the first pose, never mix LODs in a loop.
        if (form<alternateLod_.size() && ClipName(form) && !alternateLod_[form] && !orbits_[form].Ready()) {
            orbits_[form]={};
            alternateLod_[form]=true;
            return true;
        }
        return false;
    }
};

} // namespace damage_stats
