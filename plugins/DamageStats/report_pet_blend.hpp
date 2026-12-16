// SPDX-License-Identifier: AGPL-3.0-only
#pragma once

// Included in damage_stats::pet_effect. Recover straight RGBA for the same
// pose rendered over black and white, without assuming how alpha was written.
inline bool Straight(const std::uint8_t* dark,const std::uint8_t* light,
                     std::uint8_t* dst,int size,bool srgb) {
    const auto linear=[srgb](unsigned byte) {
        const float x=byte/255.f;
        return !srgb ? x : x<=.04045f ? x/12.92f : std::pow((x+.055f)/1.055f,2.4f);
    };
    const auto byte=[](float x){return std::uint8_t(std::clamp(x,0.f,1.f)*255.f+.5f);};
    const float tolerance=srgb ? .019f : .008f;
    bool resolved=false;
    std::vector<int> rejected;
    for (int y=size-1;y>=0;--y) {
        auto* row=dst+y*size*4;
        for (int x=0;x<size;++x,dark+=4,light+=4,row+=4) {
            const bool white=(light[0]&light[1]&light[2])==255;
            const bool lit=(dark[0]|dark[1]|dark[2])!=0;
            if (white && !lit) {
                std::fill_n(row,4,std::uint8_t{});
                resolved=true;
                continue;
            }
            const float rgb[]{linear(dark[0]),linear(dark[1]),linear(dark[2])};
            float alpha{};
            bool glow{};
            if (white) {
                // Only a glow that leaves all three white channels white can
                // use this screen approximation. A single alpha cannot express
                // three different transmissions: preserve black-pass color
                // with the least coverage that keeps every channel in gamut.
                const auto [lo,hi]=std::minmax({rgb[0],rgb[1],rgb[2]});
                alpha=hi;
                // A faint source-over edge can round to white on all axes.
                // Preserve it unless the alpha pair or channel spread
                // actually distinguishes emission from ordinary coverage.
                glow=(!dark[3] && light[3]==255) || hi-lo>tolerance;
            } else {
                float opacity[3];
                for (int k=0;k<3;++k) opacity[k]=1.f-linear(light[k])+rgb[k];
                const auto [lo,hi]=std::minmax({opacity[0],opacity[1],opacity[2]});
                // A normal layer can overlap a glow. The white sample can
                // then clip on just one or two channels. Unclipped channels
                // must still agree; clipping can only raise apparent opacity.
                glow=hi-lo>tolerance;
                bool inconsistent=false;
                if (glow) for (int k=0;k<3;++k)
                    if (light[k]!=255 && opacity[k]>lo+tolerance) inconsistent=true;
                alpha=glow ? lo : (opacity[0]+opacity[1]+opacity[2])/3.f;
                // SrcAlpha can round A*A to zero on soft edges. Require
                // matching coverage on white in that case. A nonrepresentable
                // pixel must not cancel the entire animation.
                if (inconsistent || hi>1.f+tolerance ||
                    (!dark[3] && lit && (light[3]==255 ||
                     std::abs((255-light[3])/255.f-alpha)>tolerance))) {
                    std::fill_n(row,4,std::uint8_t{});
                    if (lit && x>0 && x+1<size && y>0 && y+1<size)
                        rejected.push_back(y*size+x);
                    continue;
                }
                if (glow) alpha=hi;
            }
            resolved=true;
            if (glow && srgb) {
                // The overlay blends UNORM bytes, not linear RGB. Preserve
                // measured channel differences on a neutral background:
                // out[max] - out[k] = dark[max] - dark[k]. Retain at least
                // the linear coverage, increasing it only to fit the chroma.
                const auto [low,high]=std::minmax({dark[0],dark[1],dark[2]});
                const int coverage=std::max(int(byte(alpha)),high-low);
                row[3]=std::uint8_t(coverage);
                for (int k=0;k<3;++k)
                    row[k]=coverage ? std::uint8_t(255-((high-dark[k])*255+coverage/2)/coverage) : 0;
                continue;
            }
            row[3]=byte(alpha);
            for (int k=0;k<3;++k) {
                const float c=row[3] ? rgb[k]/alpha : 0.f;
                row[k]=byte(!srgb ? c : c<=.0031308f ? 12.92f*c : 1.055f*std::pow(c,1.f/2.4f)-.055f);
            }
        }
    }
    // Clipped highlight samples used to punch dark pinholes through the
    // star on dark art. Only bridge rejected, lit pixels inside a glow;
    // never filter a valid sample or fill genuinely transparent art.
    for (const int pos:rejected) {
        auto* p=dst+pos*4;
        const auto stride=size*4;
        for (const int offset:{4,stride,stride+4,stride-4}) {
            const auto* before=p-offset;
            const auto* after=p+offset;
            if (std::min(before[3],after[3])<32) continue;
            const int sum=before[3]+after[3];
            for (int k=0;k<3;++k)
                p[k]=std::uint8_t((before[k]*before[3]+after[k]*after[3]+sum/2)/sum);
            p[3]=std::uint8_t((sum+1)/2);
            break;
        }
    }
    return resolved;
}
