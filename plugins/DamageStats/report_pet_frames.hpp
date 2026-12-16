// SPDX-License-Identifier: AGPL-3.0-only
#pragma once
#include <cstdint>
#include <array>
#include <algorithm>
#include <atomic>
#include <cmath>
#include <memory>
#include <span>
#include <vector>

namespace damage_stats {
inline constexpr int petResolution=512;
struct PetSpot {
    int x{}, y{}, w{}, h{};
    unsigned form{};
};
struct PetFrame {
    int w{}, h{};
    std::vector<std::uint8_t> rgba;
    // Store only nontransparent scanline runs. High-rate native poses
    // otherwise cost over two GiB for the three 512px tracks.
    struct Run { unsigned start,count; bool operator==(const Run&) const = default; };
    std::vector<Run> runs;
    bool Packed() const { return !runs.empty(); }
    // The game's emissive trail is composited here over a pale, nearly
    // white sheet. Preserve its own hue and highlight, not a fixed palette.
    static void ForCard(std::vector<std::uint8_t>& pixels) {
        for (std::size_t i=0;i<pixels.size();i+=4) {
            auto* p=pixels.data()+i;
            if (!p[3]) continue;
            const int peak=std::max({p[0],p[1],p[2]});
            const int spread=peak-std::min({p[0],p[1],p[2]});
            if (peak<200 || !spread) continue;
            const int gain=std::min(512,peak*256/spread);
            for (int k=0;k<3;++k)
                p[k]=std::uint8_t(peak-((peak-p[k])*gain+128)/256);
        }
    }
    void Pack(const std::uint8_t* src) {
        const auto count=unsigned(w*h);
        unsigned pixels=0;
        for (unsigned n=0;n<count;) {
            if (!src[4*n+3]) {++n;continue;}
            const auto start=n;
            while (n<count && src[4*n+3]) ++n;
            runs.push_back({start,n-start});
            pixels+=n-start;
        }
        if (pixels*4+runs.size()*sizeof(Run)>=count*4) {
            runs.clear();
            rgba.assign(src,src+count*4);
            return;
        }
        if (!pixels) runs.push_back({0,0});
        rgba.reserve(4*pixels);
        for (const auto& run:runs)
            rgba.insert(rgba.end(),src+4*run.start,src+4*(run.start+run.count));
    }
    std::vector<std::uint8_t> Pixels() const {
        if (!Packed()) return rgba;
        std::vector<std::uint8_t> result(std::size_t(w)*h*4);
        auto from=rgba.begin();
        for (const auto& run:runs) {
            std::copy_n(from,4*run.count,result.begin()+4*run.start);
            from+=4*run.count;
        }
        return result;
    }
};
struct PetSprite {
    int x{}, y{}, w{}, h{};
    std::shared_ptr<const PetFrame> frame;
    unsigned identity{};
};

// A whole native loop is published once. Neither export nor on_draw
// accesses the game sampler, and a missing track never borrows another.
struct PetLoop {
    static constexpr unsigned initial=48;
    static constexpr unsigned maximum=initial*16;
    double duration{};
    std::vector<std::shared_ptr<const PetFrame>> frames;
    unsigned peak{},changes{};
    // Each refinement evaluates only the missing half-phases on the
    // original animation. Never blend two poses or change playback speed.
    unsigned target=initial;
    std::shared_ptr<const PetLoop> previous;
    float NextPhase() const {
        return float(frames.size()+unsigned(bool(previous)))/target;
    }
    void Capture(const std::uint8_t* rgba,int w,int h) {
        if (previous) frames.push_back(previous->frames[frames.size()/2]);
        auto frame=std::make_shared<PetFrame>();
        frame->w=w;
        frame->h=h;
        frame->Pack(rgba);
        PetFrame::ForCard(frame->rgba);
        unsigned visible=0;
        for (std::size_t j=3;j<frame->rgba.size();j+=4) visible+=frame->rgba[j]>=32;
        peak=std::max(peak,visible);
        if (!frames.empty() && frames.back()->rgba==frame->rgba && frames.back()->runs==frame->runs)
            frames.push_back(frames.back());
        else frames.push_back(std::move(frame));
    }
    void Finish() {
        previous.reset();
        changes=0;
        for (std::size_t i=1;i<frames.size();++i)
            changes+=frames[i-1]->rgba!=frames[i]->rgba || frames[i-1]->runs!=frames[i]->runs;
    }
};
struct PetClips {
    std::array<std::atomic<std::shared_ptr<const PetLoop>>,6> loops{};
    std::atomic_uint requested{}, finished{},refine{};
    void Append(std::vector<PetSprite>& out,PetSpot spot,double seconds) {
        const auto form=spot.form==3 ? 2u : spot.form;
        if (form!=2 && form!=4 && form!=5) return;
        const auto loop=loops[form].load();
        if (!loop) {
            if (!(finished.load()&(1u<<form))) requested.fetch_or(1u<<form);
            return;
        }
        if (loop->frames.size()<PetLoop::maximum && !(refine.load()&(1u<<form)))
            refine.fetch_or(1u<<form);
        const double cycle=seconds/loop->duration;
        const auto pos=std::size_t((cycle-std::floor(cycle))*loop->frames.size());
        out.push_back({spot.x,spot.y,spot.w,spot.h,loop->frames[pos%loop->frames.size()],form});
    }
    unsigned Needed() const { return requested.load()&~finished.load(); }
};
}
