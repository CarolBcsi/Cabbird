// SPDX-License-Identifier: AGPL-3.0-only
#pragma once
#include "report_pet_frames.hpp"
#include "cabbird/sdk/cpp.hpp"
#include "cabbird/sdk/services/platform.h"
#include "cabbird/sdk/services/ui.h"
#include "cabbird/sdk/services/ui_resources.h"
#include <algorithm>
#include <cmath>
#include <utility>

namespace damage_stats {
// Render owns placement and texture selection. Worker only reads immutable
// frames; it never borrows a slot, a sprite span or a window callback.
struct PetOverlay {
private:
    struct Raster {
        int w{},h{},total{};
        bool operator==(const Raster&) const = default;
    };
    static Raster Fit(const PetSprite& s,float scale) {
        // Upload at least one sample per displayed pixel, never upscale
        // past the original. Keep the host's 16K limit for very tall columns.
        const int w=std::min(s.frame->w,int(std::ceil(s.w*scale)));
        const int h=std::min({s.frame->h,int(std::ceil(s.h*scale)),int(16384.*s.h/(double(s.y)+s.h))});
        return {w,h,h+int(std::round(double(s.y)*h/s.h))};
    }

    // Use the same source-space box for dense and sparse imagery. An
    // all-white 512x512 pose reduced to one pixel exceeds a 32-bit sum.
    struct Sum {
        std::uint64_t r{},g{},b{};
        unsigned a{};
        void Add(const std::uint8_t* p) {
            r+=p[0]*p[3]; g+=p[1]*p[3]; b+=p[2]*p[3]; a+=p[3];
        }
        void Write(std::uint8_t* dst,unsigned n) const {
            if (!a) return;
            dst[0]=std::uint8_t((r+a/2)/a);
            dst[1]=std::uint8_t((g+a/2)/a);
            dst[2]=std::uint8_t((b+a/2)/a);
            dst[3]=std::uint8_t((a+n/2)/n);
        }
    };
    static void Reduce(const PetFrame& src,int w,int h,std::uint8_t* dst) {
        const int sw=src.w,sh=src.h;
        if (!src.Packed()) {
            for (int y=0;y<h;++y) {
                const int top=y*sh/h,bottom=(y+1)*sh/h;
                for (int x=0;x<w;++x,dst+=4) {
                    const int left=x*sw/w,right=(x+1)*sw/w;
                    Sum sum;
                    for (int row=top;row<bottom;++row) {
                        const auto* p=src.rgba.data()+4*(row*sw+left);
                        for (int col=left;col<right;++col,p+=4) sum.Add(p);
                    }
                    sum.Write(dst,(right-left)*(bottom-top));
                }
            }
            return;
        }
        // Runs contain only nontransparent pixels and can cross scanlines.
        // Map source pixels to the box above without expanding the entire
        // frame. Empty pixels still count in the alpha denominator.
        std::vector<int> column(sw);
        for (int x=0;x<sw;++x) column[x]=((x+1)*w-1)/sw;
        std::vector<Sum> sums(w);
        int row=-1;
        const auto flush=[&] {
            const int lines=(row+1)*sh/h-row*sh/h;
            for (int x=0;x<w;++x) if (sums[x].a) {
                sums[x].Write(dst+4*(row*w+x),lines*((x+1)*sw/w-x*sw/w));
                sums[x]={};
            }
        };
        const auto* data=src.rgba.data();
        for (auto run:src.runs) {
            for (unsigned pos=run.start;pos<run.start+run.count;) {
                const int sy=int(pos)/sw,sx=int(pos)%sw;
                const int y=((sy+1)*h-1)/sh;
                if (row!=y) {
                    if (row>=0) flush();
                    row=y;
                }
                const int count=std::min(sw-sx,int(run.start+run.count-pos));
                for (int x=sx;x<sx+count;++x,data+=4) sums[column[x]].Add(data);
                pos+=count;
            }
        }
        if (row>=0) flush();
    }
    struct Image {
        const CabbirdTextureServiceV1* api{};
        std::shared_ptr<const PetFrame> frame;
        Raster size;
        CabbirdGenerationHandleV1 handle{};
        std::atomic_bool sent{};
        ~Image() {
            if (handle.id) api->release(api->user,handle);
        }
        void Upload(std::vector<std::uint8_t>& storage) {
            const auto [w,h,total]=size;
            const auto* data=frame->rgba.data();
            const auto bytes=std::size_t(total)*w*4;
            if (total!=h || frame->Packed() || w!=frame->w || h!=frame->h) {
                storage.assign(bytes,0);
                auto* dst=storage.data()+std::size_t(total-h)*w*4;
                if (w!=frame->w || h!=frame->h) Reduce(*frame,w,h,dst);
                else if (!frame->Packed()) std::copy_n(data,std::size_t(w)*h*4,dst);
                else for (const auto& run:frame->runs) if (run.count) {
                    std::copy_n(data,4*run.count,dst+4*run.start);
                    data+=4*run.count;
                }
                data=storage.data();
            }
            CabbirdTextureRequestV1 req{sizeof(req)};
            req.format=CABBIRD_TEXTURE_FORMAT_V1_RGBA8;
            req.width=w;
            req.height=total;
            req.encoded_bytes={data,bytes};
            CabbirdGenerationHandleV1 id{};
            if (cabbird::sdk::Succeeded(api->request(api->user,&req,&id))) handle=id;
        }
    };
    using Ptr=std::shared_ptr<Image>;
    using Batch=std::vector<std::weak_ptr<Image>>;
    using Mailbox=std::atomic<std::shared_ptr<Batch>>;
    Mailbox queued;
    // The mailbox is a stable member of the generation-owned overlay.
    // Cancelled items expire before pickup; a request already in flight
    // releases its own unclaimed handle without touching the draw state.
    static void CABBIRD_CALL Prepare(void* raw,CabbirdGenerationHandleV1) noexcept {
        auto batch=static_cast<Mailbox*>(raw)->exchange({});
        if (!batch) return;
        std::vector<std::uint8_t> storage;
        for (auto& weak:*batch) if (auto item=weak.lock()) {
            try { item->Upload(storage); } catch (...) {}
            item->sent=true;
        }
    }
    static bool Ready(Ptr& ptr) {
        if (!ptr || !ptr->sent.load()) return false;
        CabbirdTextureStateV1 state{sizeof(state)};
        const auto& api=*ptr->api;
        if (!ptr->handle.id || !cabbird::sdk::Succeeded(api.state(api.user,ptr->handle,&state)) ||
            state.flags&(CABBIRD_TEXTURE_STATE_V1_FAILED|CABBIRD_TEXTURE_STATE_V1_STALE_DEVICE)) {
            ptr.reset();
            return false;
        }
        return state.flags&CABBIRD_TEXTURE_STATE_V1_READY;
    }
    struct Slot {
        int x{},y{},w{},h{};
        unsigned identity{};
        Raster size;
        // Two independent uploads let a new phase progress while a
        // previous texture awaits its device fence. Never draw backwards.
        Ptr current,previous,first,last;
        bool Showing(const std::shared_ptr<const PetFrame>& frame) const {
            return current && current->frame==frame && current->size==size;
        }
        void Select(const std::shared_ptr<const PetFrame>& frame) {
            if (Showing(frame)) {
                if (first) previous=std::move(last ? last : first);
                first.reset();
                last.reset();
                return;
            }
            if (previous && previous->frame==frame && previous->size==size) {
                first=std::move(previous);
                last.reset();
            } else if (first && first->frame==frame) last.reset();
            if (Ready(last)) {
                previous=std::move(current);
                current=std::move(last);
                first.reset();
            } else if (Ready(first)) {
                previous=std::move(current);
                current=std::move(first);
            }
            if (!first) first=std::move(last);
        }
    };
    std::vector<Slot> slots;
    unsigned reported{};
    unsigned replacements{};

public:
    unsigned Replacements() const noexcept { return replacements; }
    void Release(const CabbirdTextureServiceV1&) {
        queued.store({});
        slots.clear();
    }
    unsigned Paint(const CabbirdUiServiceV1& ui,const CabbirdTextureServiceV1& textures,
                   float scale,std::span<const PetSprite> sprites,const CabbirdSchedulerServiceV1& scheduler) {
        if (!ui.same_line || !ui.set_cursor_pos_x || !textures.state || !textures.request ||
            !textures.draw || !textures.release || !scheduler.schedule || scale<=0) return 0;
        unsigned advanced=0;
        slots.resize(sprites.size());
        const bool accepting=!queued.load();
        std::shared_ptr<Batch> batch;
        for (std::size_t i=0;i<sprites.size();++i) {
            const auto& s=sprites[i];
            auto& slot=slots[i];
            if (!s.frame || s.y<0 || s.w<=0 || s.h<=0 || s.frame->w<=0 || s.frame->h<=0 ||
                (!s.frame->Packed() && s.frame->rgba.size()!=std::size_t(s.frame->w)*s.frame->h*4)) {
                slot={};
                continue;
            }
            const auto size=Fit(s,scale);
            if (slot.x!=s.x || slot.y!=s.y || slot.w!=s.w || slot.h!=s.h || slot.identity!=s.identity)
                slot={s.x,s.y,s.w,s.h,s.identity,size};
            else if (slot.size!=size) {
                // Keep the last good pose while resizing the same spot.
                // Never carry that pose across an identity or layout change.
                slot.size=size;
                slot.first.reset();
                slot.last.reset();
                slot.previous.reset();
            }
            if (!size.h) { slot={}; continue; }
            const auto old=slot.current;
            slot.Select(s.frame);
            if (accepting && !slot.last && !slot.Showing(s.frame) &&
                (!slot.first || slot.first->frame!=s.frame)) {
                if (!batch) batch=std::make_shared<Batch>();
                auto& target=slot.first ? slot.last : slot.first;
                // Same phase and raster may occur at several X positions.
                for (auto& weak:*batch) if (auto p=weak.lock(); p && p->frame==s.frame && p->size==size) {
                    target=std::move(p);
                    break;
                }
                if (!target) {
                    target=std::make_shared<Image>();
                    target->api=&textures;
                    target->frame=s.frame;
                    target->size=size;
                    batch->push_back(target);
                }
            }
            if (!slot.current) continue;
            ui.same_line(ui.user,0,0);
            ui.set_cursor_pos_x(ui.user,s.x*scale);
            if (!cabbird::sdk::Succeeded(textures.draw(textures.user,slot.current->handle,
                    s.w*scale,(float(s.y)+s.h)*scale,0xffffffff))) slot.current.reset();
            else if (old && old->frame!=slot.current->frame && s.identity<32) advanced|=1u<<s.identity;
        }
        if (batch) {
            queued.store(batch);
            CabbirdGenerationHandleV1 task{};
            if (!cabbird::sdk::Succeeded(scheduler.schedule(scheduler.user,0,Prepare,&queued,&task)) || !task.id) {
                queued.store({});
                for (auto& weak:*batch) if (auto item=weak.lock()) item->sent=true;
            }
        }
        if (advanced) ++replacements;
        advanced&=~reported;
        reported|=advanced;
        return advanced;
    }
};
}
