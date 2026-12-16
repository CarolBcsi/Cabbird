// SPDX-License-Identifier: AGPL-3.0-only
#pragma once
#include "report_pet_frames.hpp"

namespace damage_stats {
// Sample only the rainbow head, not the unrelated gold and cyan glints
// of the combined clip. Work in fitted overlay space, before card tint.
struct PetTrail {
    struct Head { float x{},y{},strength{}; };
    std::array<Head,PetLoop::initial> keys{};

    static Head Locate(const std::uint8_t* src,int size) {
        // The violet halo surrounds a much smaller, nearly white core.
        float sx=0,sy=0,weight=0;
        for (int y=0;y<size;++y) for (int x=0;x<size;++x) {
            const auto* p=src+4*(y*size+x);
            const int violet=std::min(p[0],p[2])-p[1];
            if (violet<15 || p[3]<24) continue;
            const float w=float(violet*p[3]);
            sx+=w*x;sy+=w*y;weight+=w;
        }
        if (!weight) return {};
        const int cx=int(sx/weight),cy=int(sy/weight),r=size/9;
        sx=sy=0;
        float total=0;
        for (int y=std::max(0,cy-r);y<=std::min(size-1,cy+r);++y)
            for (int x=std::max(0,cx-r);x<=std::min(size-1,cx+r);++x) {
                const auto* p=src+4*(y*size+x);
                const int intensity=std::min({p[0],p[1],p[2],p[3]});
                if (intensity<180) continue;
                const float w=float(intensity-180);
                sx+=w*x;sy+=w*y;total+=w;
            }
        if (!total) return {};
        const float area=float(size*size);
        return {sx/total,sy/total,std::min({1.f,weight/(area*3.f),total/(area*.08f)})};
    }
    // Reuse the chronological baseline for every refinement. Neighbouring
    // captures at higher density are NOT neighbours in animation time.
    void Apply(std::uint8_t* rgba,int size,float phase,float duration) {
        const float pos=phase*PetLoop::initial;
        const auto k=unsigned(pos+.0001f)%PetLoop::initial;
        const float t=std::max(0.f,pos-std::floor(pos+.0001f));
        const auto h=Locate(rgba,size);
        if (t<.0001f) keys[k]=h;
        if (h.strength<.01f) return;
        const float dx=h.x-size*.5f,dy=h.y-size*.5f;
        const float radius=std::hypot(dx,dy);
        if (radius<size*.16f) return;
        // Project recent motion onto the local tangent. Never bridge the
        // gap between the two independent passes on opposite sides.
        float tx=-dy/radius,ty=dx/radius;
        float travel=0,age=0,mx=0,my=0;
        for (unsigned j=0;j<=k;++j) {
            const float dt=(j+t)*duration/PetLoop::initial;
            if (dt>.55f) break;
            auto prev=keys[k-j];
            const float x=prev.x-h.x,y=prev.y-h.y;
            if (!prev.strength || x*x+y*y>size*size*.09f) break;
            age=dt;
            const float weight=std::min(1.f,(.55f-dt)/.23f);
            travel=std::max(travel,(x*tx+y*ty)*weight);
            mx+=weight*x;
            my+=weight*y;
        }
        // Trust the measured direction in motion. At a pause the radial
        // tangent stabilizes small shifts as the highlights rotate.
        if (mx*tx+my*ty>0) {
            mx+=tx*size*.03f;
            my+=ty*size*.03f;
            const float norm=std::hypot(mx,my);
            tx=mx/norm;
            ty=my/norm;
        }
        const float length=std::min(size*.265f,size*.215f+.6f*travel);
        const float opacity=h.strength*std::min(1.f,age/.14f);
        if (opacity<=0) return;
        // A short, tapered wake under the native star. Integrate coverage
        // across its width rather than stamping successive star sprites.
        const float width=size*.011f;
        const int reach=int(length+width*4)+1;
        for (int y=std::max(0,int(h.y)-reach);y<=std::min(size-1,int(h.y)+reach);++y)
            for (int x=std::max(0,int(h.x)-reach);x<=std::min(size-1,int(h.x)+reach);++x) {
                const float u=((x-h.x)*tx+(y-h.y)*ty)/length;
                if (u<=0 || u>=1) continue;
                const float d=(x-h.x)*ty-(y-h.y)*tx+.5f*u*u*length*length/radius;
                const float q=std::abs(d)/(width*(1-.72f*u));
                if (q>=3) continue;
                const float light=.59f*std::max(0.f,1-q*q)+.26f*(1-q/3);
                const float fade=(1-u*u*u)*std::min(1.f,8*u);
                auto* p=rgba+4*(y*size+x);
                const float added=(255-p[3])*opacity*light*fade;
                if (added<.5f) continue;
                // ForCard doubles chroma. Keep a luminous centre, with
                // cyan, lilac and rose separating along the fading edge.
                const float rim=std::min(1.f,q*1.5f);
                const float rgb[]{255-(1-u)*112*(.55f+.45f*rim),
                    255-std::sin(3.141593f*u)*(.57f+.43f*rim)*86,255-51*u*u};
                const float alpha=p[3]+added;
                for (int j=0;j<3;++j) p[j]=std::uint8_t((p[j]*p[3]+rgb[j]*added)/alpha+.5f);
                p[3]=std::uint8_t(alpha+.5f);
            }
    }
};
} // namespace damage_stats
