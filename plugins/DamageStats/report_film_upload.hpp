// SPDX-License-Identifier: AGPL-3.0-only
#pragma once
#include "report_backdrops.hpp"
#include "cabbird/sdk/cpp.hpp"
#include "cabbird/sdk/services/platform.h"
#include "cabbird/sdk/services/ui_resources.h"
#include <cmath>
#include <utility>

namespace damage_stats {
// A raw texture request copies and fingerprints the entire image before
// returning. Keep that work, as well as fitting, off the render thread.
struct FilmUpload {
    struct Frame {
        const CabbirdTextureServiceV1* api{};
        std::shared_ptr<const ReportFilm> film;
        std::vector<std::uint32_t> pixels;
        std::size_t index{},revision{};
        int w{},h{};
        GlassStyle style;
        unsigned scene{};
        CabbirdGenerationHandleV1 handle{};
        std::atomic_bool ready{};
        ~Frame() {
            if (handle.id) api->release(api->user,handle);
        }
    };
    using Mailbox=std::atomic<std::shared_ptr<Frame>>;
    Mailbox queued;
    std::shared_ptr<Frame> active;

    static void CABBIRD_CALL Prepare(void* raw,CabbirdGenerationHandleV1) noexcept {
        auto job=static_cast<Mailbox*>(raw)->exchange({});
        if (!job) return;
        try {
            const auto& film=*job->film;
            ReportFilm::Size box{film.width,film.height};
            const auto* data=film.rgba[job->index].data();
            if (job->style.Blur() || std::abs(double(job->w)*box.h-double(job->h)*box.w)>std::max(box.w,box.h)) {
                box=film.Sample(job->index,job->w,job->h,job->style,job->pixels);
                data=job->pixels.data();
            }
            CabbirdTextureRequestV1 request{sizeof(request)};
            request.format=CABBIRD_TEXTURE_FORMAT_V1_RGBA8;
            request.width=box.w;
            request.height=box.h;
            request.encoded_bytes={reinterpret_cast<const std::uint8_t*>(data),std::size_t(box.w)*box.h*4};
            CabbirdGenerationHandleV1 handle{};
            const auto* api=job->api;
            if (cabbird::sdk::Succeeded(api->request(api->user,&request,&handle))) job->handle=handle;
        } catch (...) {}
        job->film.reset();
        job->ready=true;
    }

    // Render owns active. A cancelled in-flight job releases its unpublished
    // handle on Worker. A callback not started yet only sees the mailbox.
    void Reset() {
        queued.store({});
        active.reset();
    }
    void Start(const CabbirdSchedulerServiceV1& scheduler,const CabbirdTextureServiceV1& api,
               std::shared_ptr<const ReportFilm> film,std::size_t index,std::size_t revision,
               int w,int h,GlassStyle style,unsigned scene,std::vector<std::uint32_t>& storage) {
        if (active) return;
        active=std::make_shared<Frame>();
        active->api=&api;
        active->film=std::move(film);
        active->pixels.swap(storage);
        active->index=index;
        active->revision=revision;
        active->w=w;
        active->h=h;
        active->style=style;
        active->scene=scene;
        queued.store(active);
        CabbirdGenerationHandleV1 task{};
        if (!cabbird::sdk::Succeeded(scheduler.schedule(scheduler.user,0,Prepare,&queued,&task)) || !task.id)
            Reset();
    }
    std::shared_ptr<Frame> Take(int w,int h,GlassStyle style,unsigned scene,std::vector<std::uint32_t>& storage) {
        if (!active || !active->ready.load()) return {};
        auto job=std::move(active);
        job->pixels.swap(storage);
        if (!job->handle.id || job->w!=w || job->h!=h || job->style!=style || job->scene!=scene) return {};
        return job;
    }
};
}
