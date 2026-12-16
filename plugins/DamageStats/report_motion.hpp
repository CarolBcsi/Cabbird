// SPDX-License-Identifier: AGPL-3.0-only
#pragma once
#include "report_image.hpp"
#include <cmath>

namespace damage_stats::motion {
// Coordinates are shared by the host overlay and the APNG delta renderer.
// Colors are in the SDK's ABGR order. Never bake accents into the poster.
constexpr unsigned ice=0xffffdf72, gold=0xff73cfff, mint=0xffb6ee64;
constexpr float tau=6.283185307f;
inline unsigned Tint(unsigned ink,float alpha) {
    return (ink&0xffffffu)|(unsigned(255.f*std::clamp(alpha,0.f,1.f))<<24);
}
inline float Wrap(float t) { return t-std::floor(t); }
inline float Ease(float t) {
    t=std::clamp(t,0.f,1.f);
    return t*t*(3-2*t);
}

void Flare(auto& out,float x,float y,float radius,unsigned ink,float a) {
    out.Line(x-radius,y,x+radius,y,Tint(ink,.66f*a),1.4f);
    out.Line(x,y-radius*.65f,x,y+radius*.65f,Tint(0xffffff,.88f*a),1.2f);
}

void Beacon(auto& out,float x,float y,float r,unsigned ink,float strength=1.f) {
    out.Dot(x,y,2.3f*r,Tint(ink,.15f*strength));
    out.Dot(x,y,1.35f*r,Tint(ink,.42f*strength));
    out.Dot(x,y,.78f*r,Tint(0xffffff,strength));
}

// Light runs only over the painted span. A tapered tail and a brief pulse
// at the measured endpoint distinguish this from an indeterminate loader.
void Sweep(auto& out,float x,float end,float y,float phase,unsigned ink,float size=1.f) {
    if (end<=x+1) return;
    const float u=Ease(phase*1.3f);
    const float a=Ease(std::min(phase*9,(1-phase)*5));
    const float head=std::lerp(x,end,u);
    const float tail=std::min({head-x,92.f,(end-x)*(u-Ease((phase-.14f)*1.3f))});
    for (int i=0;i<4;++i) {
        const float f=i*.25f;
        out.Line(head-tail*(1-f),y,head-tail*(.75f-f),y,Tint(ink,(.17f+.65f*f)*a),(3+3*f)*size);
    }
    out.Line(head-tail*.54f,y,head,y,Tint(0xffffff,.88f*a),2.1f*size);
    Beacon(out,head,y,4.2f*size,ink,a);
    if (u>.95f) {
        const float p=Ease((phase-.66f)*3);
        out.Ring(end,y,(4+9*p)*size,Tint(ink,(1-p)*.87f),1.6f);
        Flare(out,end,y,size*(6+9*p),ink,a);
    }
}

// Decorative pass clipped to the last image, never to the game viewport.
// One small primitive batch; the character and scenery textures stay resident.
void Sky(auto& layer,float width,float high,float phase) {
    if (!layer.Available()) return;
    const auto shine=[&](float x,float y,float r,float strength) {
        const unsigned white=(unsigned(240*strength)<<24)|0x00ffffffu;
        layer.Dot(x,y,r*1.6f,(unsigned(42*strength)<<24)|0x0095dfff);
        layer.Dot(x,y,r*.72f,(unsigned(86*strength)<<24)|0x00a5edff);
        layer.Line(x-r,y,x+r,y,white,1.35f);
        layer.Line(x,y-r*1.35f,x,y+r*1.35f,white,1.35f);
        layer.Dot(x,y,r*.33f,white);
    };
    // The orbit stays in the open sky above the line-up.
    const float turn=tau*phase;
    for (int i=0;i<2;++i) {
        const float u=turn+i*tau*.5f;
        const float x=width*(.853f+.117f*std::cos(u));
        const float y=high*(.145f+.09f*std::sin(u));
        const float light=.55f+.4f*std::sin(u);
        const float r=4+3*light, bloom=Ease((light-.35f)/.6f);
        // Let the nearer light bloom into the existing gold trail. Keep the
        // far side quiet and reuse each segment's endpoint on the next step.
        if (bloom>0) for (int k=4;k>0;--k)
            layer.Dot(x,y,r*(1.6f+k*.34f*bloom),Tint(gold,(5-k)*.019f*bloom));
        float px=x,py=y;
        for (int j=1;j<=6;++j) {
            const auto a=u-.075f*j;
            const float tx=width*(.853f+.117f*std::cos(a)),ty=high*(.145f+.09f*std::sin(a));
            if (j<=4 && bloom>0)
                layer.Line(tx,ty,px,py,Tint(gold,(5-j)*.034f*bloom),7.f-j);
            layer.Line(tx,ty,px,py,Tint(i?0xffffff:gold,(7-j)*light*.12f),1.65f);
            px=tx; py=ty;
        }
        shine(x,y,r,light);
    }
    // Two passing stars with a tapering tail, plus drifting dust at the
    // horizon. Nothing is painted over the numbers, labels or chart marks.
    for (int i=0;i<2;++i) {
        const float t=std::fmod(phase+i*.57f,1.f)*3.3f;
        if (t>=1) continue;
        const float x=width*(1.02f-t*(i?.24f:.32f)), y=high*(.09f+i*.17f+t*.60f);
        const float alpha=std::sin(t*3.14159265f);
        for (int j=0;j<10;++j) {
            const float k=j*.011f;
            layer.Line(x+k*width,y-k*high*1.7f,x+(k+.011f)*width,y-(k+.011f)*high*1.7f,
                       (unsigned(204*alpha*(1-j*.1f))<<24)|0x00ffffffu,2.2f-j*.15f);
        }
        shine(x,y,8,alpha);
    }
    for (int i=0;i<10;++i) {
        const float t=std::fmod(phase*2+i*.381966f,1.f);
        const float alpha=std::sin(t*3.14159265f);
        const float x=width*(.69f+.030f*i)+7*std::sin(6.2831853f*t);
        const float y=high*(.88f-.77f*t);
        if (i%3==0) shine(x,y,3+3*alpha,alpha);
        else layer.Dot(x,y,1+1.7f*alpha,(unsigned(222*alpha)<<24)|0x00f4ffffu);
    }
}

// A travelling reflection beneath a number, not a progress bar. Both ends
// fade before the loop wraps; the glyphs and their values never move.
void Glint(auto& out,float left,float right,float y,float t,unsigned ink) {
    const float a=Ease(std::min(t*5,(1-t)*4));
    if (a<=0 || right<=left) return;
    const float x=std::lerp(left,right,Ease(t));
    const float r=std::min(34.f,(right-left)*.36f);
    for (int i=0;i<3;++i) {
        const float radius=r*(1-i*.34f);
        out.Line(std::max(left,x-radius),y,std::min(right,x+radius),y,
                 Tint(ink,a*(.16f+.28f*i)),4.f-1.4f*i);
    }
    out.Dot(x,y,1.7f,Tint(0xffffff,.95f*a));
}

inline bool InBand(bool hover,float y,float top,float bottom) {
    return hover && y>=top && y<bottom;
}

void OverviewAccents(auto& out,const Encounter& e,const ReportLayout& layout,float phase) {
    const bool narrow=layout.compact;
    if (!InBand(out.hover,out.y,0,narrow?258.f:204.f)) {
        int digits=1;
        for (auto n=e.damage;n>=10;n/=10) ++digits;
        const float span=std::min(narrow?364.f:320.f,(digits+(digits-1)/3*.5f)*(narrow?31:35));
        Glint(out,43,43+span,narrow?155.f:164.f,Wrap(phase*2),gold);
        const float pass=Wrap(phase)*3;
        const int k=int(pass);
        const bool available=k==0 ? e.seconds && *e.seconds>0 :
            k==1 ? !(e.local_observation && e.damage && !e.hits && !e.official.empty()) : true;
        if (available) {
            const float x=narrow ? 89.f+238*k : 574.f;
            Glint(out,x,x+(narrow?132:121),narrow?252.f:108.f+41*k,Wrap(pass),k?ice:gold);
        }
    }
    const float dy=float(layout.trendY);
    if (!layout.charts || e.damage_curve.empty() ||
        (InBand(out.hover,out.y,224+dy,484+dy) && out.x<=740)) return;
    const auto& bins=e.damage_curve;
    const auto peak=std::max_element(bins.begin(),bins.end());
    if (!*peak) return;
    // Follow the real peak shard to its existing tip, then echo the pulse
    // on the matching legend dot. Leave the interactive time cursor alone.
    const float x=74+639.f*((peak-bins.begin())+.5f)/bins.size();
    const float t=Wrap(phase*2),a=Ease(std::min(t*5,(1-t)*4));
    const float y=434+dy-122*Ease(t*1.45f);
    out.Line(x,std::min(434+dy,y+23),x,y,Tint(gold,.42f*a),3.f);
    out.Dot(x,y,2.6f,Tint(0xffffff,.9f*a));
    const float pulse=Ease((t-.5f)*2);
    if (pulse>0) {
        out.Ring(x,312+dy,5+14*pulse,Tint(gold,.6f*(1-pulse)),1.35f);
        out.Ring(538,253+dy,5+8*pulse,Tint(gold,.85f*(1-pulse)),1.4f);
    }
}

// A few soft flecks rising just inside the tilted mount. Keep the
// centre clear for the portrait; rarity FX belong to PetBox, not here.
void PaperLight(auto& out,const Sheet& sheet,float phase) {
    if (!sheet.UnitSheet()) return;
    const auto count=sheet.rows.size();
    for (std::size_t i=0;i<count;++i) {
        const auto side=sheet.BesideCard(i);
        if (!side || sheet.rows[i].companion ||
            InBand(out.hover,out.y,float(sheet.RowTop(i)),float(sheet.RowTop(i)+sheet.RowHeight(i)))) continue;
        const auto box=sheet.Artwork(i,side);
        if (box.h<180 || box.w<150) continue;
        const auto a=AlbumMount::Detail(box.x,sheet.RowTop(i)+box.y,box.w,box.h);
        const float at=Wrap(phase+float(i%6)/6);
        if (count>3 && at>=1.f/6) continue;
        const float t=count>3 ? at*6 : at;
        const float fade=count>3 ? Ease(7*std::min(t,1-t)) : 1.f;
        constexpr auto rad=AlbumMount::angle*tau/360;
        const float cs=std::cos(rad),sn=std::sin(rad);
        for (int j=0;j<4;++j) {
            const float u=Wrap(phase+.237f*j+.147f*i);
            const float opacity=fade*Ease(std::min(5*u,4*(1-u)));
            const float v=tau*(u+.19f*j);
            const float px=(j%2 ? 1.f:-1.f)*a.w*(.406f+.044f*std::sin(v));
            const float py=a.h*(.435f-.85f*u);
            const float x=a.cx+cs*px-sn*py,y=a.cy+sn*px+cs*py;
            const auto color=j%2 ? gold : ice;
            out.Dot(x,y,11.f+3*std::cos(v),Tint(color,.115f*opacity));
            out.Dot(x,y,5.f,Tint(color,.26f*opacity));
            out.Dot(x,y,2.15f,Tint(0xffffff,.93f*opacity));
            Flare(out,x,y,6.5f*opacity,color,.92f*opacity);
        }
    }
}

void SheetAccents(auto& out,const Sheet& s,float phase) {
    PaperLight(out,s,phase);
    const auto numeric=[](const std::string& value){return value.find_first_of("0123456789")!=value.npos;};
    if (!InBand(out.hover,out.y,0,float(s.Top()))) {
        const float x=s.compact?298.f:358.f;
        if (numeric(s.metric)) Glint(out,x,x+std::min(s.compact?170.f:232.f,16.f*s.metric.size()),
                                    78,Wrap(phase*2),gold);
        if (s.duel && numeric(s.duel->dpsDelta)) {
            const float dx=s.compact?505.f:642.f;
            Glint(out,dx,dx+std::min(170.f,16.f*s.duel->dpsDelta.size()),78,Wrap(phase*2-.14f),ice);
        }
    }
    if (s.rows.empty()) return;
    const float pass=Wrap(phase)*s.rows.size();
    const auto i=std::min(std::size_t(pass),s.rows.size()-1);
    const auto& row=s.rows[i];
    const float top=float(s.RowTop(i));
    if (InBand(out.hover,out.y,top,top+s.RowHeight(i))) return;
    const auto ink=row.companion ? mint : ice;
    if (numeric(row.value)) {
        float right=s.Width()-36.f, y=top+(s.compact?65.f:74.f);
        if (s.section==10) {
            right=float(s.RosterTrack(i).second);
            y=top+68;
        } else if (s.section==8) { right=s.Width()-40.f; y=top+79; }
        else if (s.Chronology()) y=top+s.RowHeight()*.5f+28;
        else if (s.duel) { right=s.TrackRight()+(s.compact?107.f:147.f); y=top+82; }
        Glint(out,right-std::min(114.f,15.f*row.value.size()),right,y,Wrap(pass),ink);
    }
    if (!s.UnitSheet() || row.readouts.empty()) return;
    // Follow the divider already highlighted by Row(), not every cell at
    // once. Use the actual group bounds; the artwork may occupy column 3.
    const float clock=Wrap(phase)*std::max(std::size_t{1},row.groups.size());
    const auto group=row.groups.empty()?0:std::min(std::size_t(clock),row.groups.size()-1);
    const auto first=row.groups.empty()?0:row.groups[group].first;
    const auto end=group+1<row.groups.size()?row.groups[group+1].first:row.readouts.size();
    const auto columns=first<s.BesideCard(i)?2:s.ReadoutColumns();
    for (auto j=first;j<end && j<first+columns;++j) {
        if (row.readouts[j].fraction>=0 || !numeric(row.readouts[j].value)) continue;
        const auto [x,cy]=s.ReadoutPos(i,j);
        Glint(out,x,x+s.ReadoutPitch()-32,top+cy+6.5f,(Wrap(clock)-(j-first)*.07f)*1.17f,ink);
    }
}

// Give even a very small slice a readable turn. The arc length is still
// proportional to actual damage, and all targets of that skill light together.
void SkillOrbit(auto& out,const ReportComposition& card,const ReportLayout& l,
                std::uint64_t damage,float phase) {
    constexpr unsigned colors[]{ice,mint,0xff9484ff,gold,0xffffabdc};
    if (!card.playerSkills.empty()) {
        const int count=int(card.playerSkills.size());
        for (int i=0;i<count;++i) {
            const auto& ring=card.playerSkills[i];
            if (!ring.total || ring.slices.empty()) continue;
            const auto box=PlayerRingBox::At(l,count,i);
            const float t=Wrap(phase+.17f*i);
            double end{};
            for (int j=0;j<int(ring.slices.size());++j) {
                const auto& part=ring.slices[j];
                end+=double(part.damage)/ring.total;
                if (t>=end) continue;
                if (part.key=="?") break;
                Beacon(out,box.Center()+36*std::sin(t*tau),box.y-36*std::cos(t*tau),2.6f,colors[j],.94f);
                const float y=box.Legend(j)+9.f;
                out.Line(box.x+11.f,y,box.x+box.width-11.f,y,Tint(colors[j],.13f),17);
                break;
            }
        }
        return;
    }
    damage=card.Denominator(damage);
    if (!damage || card.slices.empty()) return;
    const float step=phase*card.slices.size();
    const auto slot=std::min(std::size_t(step),card.slices.size()-1);
    const float u=step-slot,bright=Ease(std::min(u*6,(1-u)*4));
    const auto ink=colors[slot];
    std::uint64_t previous{};
    for (std::size_t i=0;i<slot;++i) previous+=card.slices[i].damage;
    const float start=tau*float(double(previous)/damage);
    const float arc=tau*float(double(card.slices[slot].damage)/damage);
    const auto point=[&](float a) {
        return std::pair{868.f+l.ringX+83*std::sin(a),371.f+l.ringY-83*std::cos(a)};
    };
    auto [x,y]=point(start);
    const float sweep=arc*Ease(u*1.22f);
    const int n=1+int(sweep*7);
    for (int i=1;i<=n;++i) {
        const auto [nx,ny]=point(start+sweep*i/n);
        out.Line(x,y,nx,ny,Tint(ink,bright*(.38f+.62f*i/n)),3.f);
        x=nx; y=ny;
    }
    Beacon(out,x,y,5,ink,bright);
    Flare(out,x,y,12,ink,bright);
    const float pulse=Ease((u-.52f)*2);
    if (pulse>0) out.Ring(x,y,5+pulse*11,Tint(ink,bright*(1-pulse)),1.5f);
    const float row=l.ringY+card.LegendTop()+slot*card.LegendStep()+16.f;
    out.Line(977.f+l.ringX,row,1209.f+l.ringX,row,Tint(ink,.20f*bright),28);
    out.Ring(971.f+l.ringX,row,6+u*5,Tint(ink,bright),1.8f);
    if (!l.skills) return;
    const int pitch=(l.detailSize-68)/l.skills;
    for (int i=0;i<l.skills;++i) if (card.detailSlices[i]==slot) {
        const float cy=l.detailTop+59.f+pitch*(i+.5f);
        out.Ring(84,cy,25,Tint(ink,.9f*bright),2);
        out.Line(110,cy,1200.f+l.detailX,cy,Tint(ink,.12f*bright),44);
    }
}

void Totals(auto& out,const Encounter& e,const ReportLayout& l,float t) {
    if (!e.damage) return;
    for (int i=0;i<l.skills;++i) {
        const int pitch=(l.detailSize-68)/l.skills;
        const float y=l.detailTop+102.f+i*pitch+(pitch-64)/2;
        const float x=981.f+l.detailX;
        Sweep(out,x,x+int(229.*e.details[i].damage/e.damage),y,Wrap(t*2-i*.12f),ice,.83f);
    }
    const bool paired=!l.compact && l.players && l.skills;
    const float left=paired?786.f:66.f;
    const int span=(l.compact?706:paired?480:1200)-52;
    for (int i=0;i<l.players;++i) {
        const auto& p=e.players[i];
        const int pitch=(l.teamSize-68)/l.players;
        const float top=l.top+59.f+i*pitch;
        Sweep(out,left,left+int(span*double(p.damage)/e.damage),top+43,Wrap(t*2-i*.15f),mint);
        if (p.HasBreakdown() && pitch>=154)
            Sweep(out,left,left+span,top+(pitch>=230 && pitch<304 ? 171 : 143),Wrap(t*2-.24f),ice);
    }
    if (l.statusHeight) {
        const float at=t*4;
        const float x=40+int(at)*(l.StatusWidth()+12.f);
        Sweep(out,x+18,x+l.StatusWidth()-18,l.StatusTop()+62.f,Wrap(at),gold,.8f);
    }
}

void BuffScan(auto& out,const Encounter& e,const ReportLayout& l,float t) {
    const float left=float(l.BuffLeft()),right=float(l.BuffRight());
    const float x=std::lerp(left,right,t),y=l.BuffTop()+52.f;
    out.Line(x,y,x,l.Height()-34.f,0x1db5831d,10);
    out.Line(x,y,x,l.Height()-34.f,0xaab5831d,1.5f);
    out.Dot(x,y,3.5f,0xffbd8121);
    for (int i=0;i<l.buffRows;++i) {
        if (!e.buffTracks[i].Active(e.duration*t)) continue;
        const float cy=y+28+44*i;
        out.Line(62,cy,left-24,cy,0x175db18b,36);
        out.Line(48,cy-11,48,cy+11,0xb3968929,3);
        Beacon(out,x,cy,5,mint);
    }
}


void Duel(auto& out,const Sheet& s,float t) {
    if (!s.duel || !s.duel->peak) return;
    using D=DuelPanel;
    const float span=float(s.Width()-D::left-D::right);
    const float x=D::left+span*t;
    out.Line(x,D::top,x,D::baseline,0x50ffffff,7);
    out.Line(x,D::top,x,D::baseline,0xceffffff,1.5f);
    for (unsigned i=0;i<2;++i) {
        const auto& values=s.duel->sides[i].cumulative;
        if (values.empty()) continue;
        const auto y=[&](float u) {
            const float at=u*(values.size()-1);
            const auto l=std::size_t(at),r=std::min(l+1,values.size()-1);
            return std::lerp(s.duel->CurveY(values[l]),s.duel->CurveY(values[r]),at-l);
        };
        const auto ink=i?gold:ice;
        for (int j=0;j<7 && t>j*.01f;++j) {
            const float p=t-j*.01f,q=std::max(0.f,p-.01f);
            out.Line(D::left+span*p,y(p),D::left+span*q,y(q),Tint(ink,.84f-j*.11f),4.f);
        }
        Beacon(out,x,y(t),6,ink);
        out.Ring(x,y(t),8,ink,1.6f);
    }
}

void Row(auto& out,const Sheet& s,std::size_t i,float phase) {
    const auto& row=s.rows[i];
    const float t=Wrap(phase*2-.105f*i);
    const auto ink=row.companion || s.section==4 || s.section==5 ? mint : ice;
    const float top=float(s.RowTop(i));
    const float y=top+s.TrackY();
    const float left=float(s.TrackLeft());
    const auto at=[&](double f) {return std::lerp(left,float(s.TrackRight()),float(std::clamp(f,0.,1.)));};
    if (s.section==10) {
        const auto [a,b]=s.RosterTrack(i);
        if (row.first>0) Sweep(out,float(a),float(a+std::max(3,int((b-a)*row.first))),top+75.5f,t,ink,.8f);
    } else if (row.chart==SheetChart::Compare) {
        Sweep(out,left,at(row.first),y-14,t,ice);
        Sweep(out,left,at(row.second),y+14,t,gold);
    } else if (row.chart==SheetChart::Interval) {
        Sweep(out,at(row.first),at(row.second),y,t,ink);
    } else if (row.chart==SheetChart::Moment) {
        if (row.first>=0) out.Ring(at(row.first),y,8+10*t,Tint(0xd48b20,1-t),2);
    } else if (!s.UnitSheet()) {
        const auto f=row.chart==SheetChart::Split ? std::max(row.second,row.splitTotal) : row.first;
        Sweep(out,left,at(f),y,t,ink);
    }
    // A zero-damage companion still participates in the roster focus.
    // Illuminate the edge of the card, never fabricate a filled gauge.
    if (s.section==10 || (row.first<=0 && row.second<=0 && !s.duel && row.readouts.empty())) {
        const float x=s.section==10 ? s.RosterStart(i)+4.f : 20.f;
        const float cy=top+20+40*t, a=std::sin(t*tau*.5f);
        out.Line(x,cy-14,x,cy+14,Tint(0xbb8824,a*.76f),2.6f);
        Beacon(out,x,cy,3,ink,a);
    }
    // Trace the actual gauges.
    for (std::size_t j=0;j<row.readouts.size();++j) {
        const auto& cell=row.readouts[j];
        if (cell.fraction<=0) continue;
        const auto [x,cy]=s.ReadoutPos(i,j);
        Sweep(out,x,x+(s.ReadoutPitch()-28)*float(std::min(1.,cell.fraction)),top+cy,
              Wrap(t-j*.08f),j?ice:mint,.77f);
    }
    if (row.readouts.empty()) return;
    if (!row.groups.empty()) {
        // Long build sheets may contain fifty or more values. Follow a
        // chapter divider instead of flashing through individual cells.
        const float group=phase*row.groups.size();
        const auto start=row.groups[std::min(std::size_t(group),row.groups.size()-1)].first;
        if (start>=row.readouts.size()) return;
        const float dividerY=top+int(s.ReadoutPos(i,start).second)-48-Sheet::groupHeight+17;
        const float end=start<s.BesideCard(i) ? 30.f+2*s.ReadoutPitch() : s.Width()-42.f;
        const float p=Wrap(group);
        out.Ring(50,dividerY-1,6+8*p,Tint(0xbf8231,1-p),1.8f);
        Sweep(out,std::max(248.f,end*.45f),end,dividerY,p,ink);
        return;
    }
    const float atCell=phase*row.readouts.size();
    const auto j=std::min(std::size_t(atCell),row.readouts.size()-1);
    const auto [x,cy]=s.ReadoutPos(i,j);
    const float light=std::sin(Wrap(atCell)*tau*.5f);
    out.Line(x+16,top+cy-23,x+s.ReadoutPitch()-42,top+cy-23,Tint(ink,light*.17f),46);
    out.Line(x-7,top+cy-38,x-7,top+cy-9,Tint(0xbb8625,light*.88f),3);
}

void Journal(auto& out,const Sheet& s,float phase) {
    const float x=s.compact?103.f:125.f;
    const float cursor=phase*s.rows.size();
    const float u=Wrap(cursor),a=Ease(std::min(u*5,(1-u)*3));
    const float y=s.Top()+(std::floor(cursor)+.5f)*s.RowHeight();
    const float r=s.RowHeight()*.5f-9;
    const unsigned ink=s.section==6?gold:ice;
    out.Line(x+24+r,y,s.Width()-24-r,y,Tint(ink,.17f*a),r*2);
    out.Line(x+16,y-18*a,x+16,y+18*a,Tint(ink,a),3);
    // Carry the marker down the rail instead of blinking from row to row.
    const float next=std::floor(cursor)+1<s.rows.size() ? Ease((u-.57f)/.43f) : 0;
    const float cy=y+next*s.RowHeight();
    out.Ring(x,y,7+u*11,Tint(ink,a),2);
    if (next>0) out.Line(x,y,x,cy,Tint(ink,(1-next)*.84f),3);
    Beacon(out,x,cy,5,ink,std::max(a,4*next*(1-next)));
    Flare(out,x,cy,10,ink,a);
    Sweep(out,x+40,float(s.Width()-40),y+r+1,u,ink,.8f);
}

// The cursor is shared by every lane; the highlighted marks come from the
// grouped icons and intervals actually drawn, not a second guess at hit times.
void Playhead(auto& out,float x,float top,float bottom) {
    out.Line(x,top,x,bottom,0x1db57f16,10);
    out.Line(x,top,x,bottom,0xbbc08318,1.5f);
    out.Dot(x,top,4,0xffc28c31);
    Beacon(out,x,top,3.4f,ice);
}
void Hit(auto& out,float x,float y,float distance) {
    const float k=1.f-std::abs(distance)/37.f;
    if (k<=0) return;
    out.Ring(x,y,19+(1-k)*3,Tint(gold,k),2.8f);
    out.Ring(x,y,17,Tint(0xffffff,k),1.3f);
    Beacon(out,x,y-19,3.8f,gold,k);
}
// A highlight travels along the real foil, not across names or values.
// Phase offsets keep adjacent cards from blinking together.
void Foil(auto& out,AlbumMount a,float phase,float duty=.68f) {
    if (a.w<62 || a.h<62) return;
    const float t=Wrap(phase*2);
    if (t>=duty) return;
    const float u=t/duty;
    const float strength=Ease(std::min(u,1-u)*5);
    const float rad=AlbumMount::angle*tau/360.f;
    const float cs=std::cos(rad),sn=std::sin(rad);
    const float local=(Ease(u)-.5f)*(a.w-38);
    const float bottom=a.h*.5f-std::clamp(a.w/92.f,1.f,2.5f);
    const float x=a.cx+local*cs-bottom*sn,y=a.cy+local*sn+bottom*cs;
    const float d=std::min(40.f,a.w*.16f)*strength;
    out.Line(x-d*cs,y-d*sn,x+d*cs,y+d*sn,Tint(gold,.26f*strength),6.f);
    out.Line(x-d*cs,y-d*sn,x+d*cs,y+d*sn,Tint(0xffffff,.9f*strength),1.6f);
    Beacon(out,x,y,2.7f,gold,strength);
    Flare(out,x,y,7.f,gold,strength);
}

void AlbumLights(auto& out,const ReportComposition& data,float phase) {
    for (std::size_t i=0;i<data.mounts.size();++i)
        Foil(out,data.mounts[i],phase+.137f*i,data.mounts.size()>13 ? .56f : .68f);
}
void AlbumLights(auto& out,const Sheet& sheet,float phase) {
    if (!sheet.UnitSheet()) return;
    // At 18 expanded cards the original cadence can light 14 at once
    // (98 primitives). Tighten the window, not the number of cards.
    const float duty=sheet.rows.size()>13 ? .56f : .68f;
    for (std::size_t i=0;i<sheet.rows.size();++i) {
        const auto side=sheet.BesideCard(i);
        if (side) {
            const auto box=sheet.Artwork(i,side);
            if (box.h>=68) Foil(out,AlbumMount::Detail(box.x,sheet.RowTop(i)+box.y,box.w,box.h),phase+.137f*i,duty);
        } else if (sheet.Duo(i+1)) {
            Foil(out,AlbumMount::Header(sheet.RowRight(i)+76,sheet.RowTop(i)+1,166),phase+.137f*i,duty);
        }
    }
}
// The letters are printed only once. Refract light through the occupied
// pixels of one caption at a time, without substituting intermediate values.
void LetterLight(auto& out,const ReportLettering& words,float phase) {
    const float cycle=Wrap(phase);
    const bool title=cycle<.39f;
    const auto& runs=title ? words.title.runs : words.amount.runs;
    const float t=title ? cycle/.39f : (cycle-.39f)/.48f;
    if (runs.empty() || t>=1 || InBand(out.hover,out.y,0,175)) return;
    const float radius=title?9.f:14.f;
    const float center=std::lerp(runs.front().x-radius,runs.back().x+radius,t);
    if (title) {
        // Narrow lacquer reflection over the dark title capsule only.
        const float a=Ease(6*std::min(t,1-t));
        out.Line(center-7,55,center+7,34,Tint(ice,.13f*a),16);
        out.Line(center+3,58,center+19,32,Tint(0xffffff,.22f*a),2);
        Beacon(out,center+10,32,2.1f,gold,a);
    }
    auto it=std::lower_bound(runs.begin(),runs.end(),center-radius,
        [](const auto& run,float x){return run.x<x;});
    for (int count=0;it!=runs.end() && it->x<center+radius && count<90;++it,++count) {
        const float u=(it->x-center)/radius;
        const auto tint=title ? (u<0 ? gold : ice) : (u<0 ? 0xffc99f19u : 0xff9e62aeu);
        const float fade=Ease(1-std::abs(u));
        out.Line(it->x+.5f,it->top+.5f,it->x+.5f,it->end-.5f,
                 Tint(tint,fade*(title?.92f:.83f)),1.08f);
    }
}

// Indeterminate activity has no filled portion. It never implies a
// completion percentage for a queued image or a pending asset.
void Loading(auto& out,float width,float y,float phase) {
    const float t=Wrap(phase);
    out.Line(2,y,width-2,y,0x507d8897,2);
    for (int i=0;i<2;++i) {
        const float u=Wrap(t+.5f*i);
        const float x=2+(width-4)*Ease(u);
        const float a=Ease(6*std::min(u,1-u));
        const auto ink=i ? mint : ice;
        out.Line(std::max(2.f,x-width*.22f),y,x,y,Tint(ink,.54f*a),2.f);
        Beacon(out,x,y,1.75f,ink,a);
    }
}

// Light caught on the two sides of a tilted frame. The rays stay on
// the rim, leaving the actual portrait, crown and variant marks upright.
void Rim(auto& out,const AlbumMount& a,float phase) {
    if (a.h<90 || a.w<70) return;
    constexpr float rad=AlbumMount::angle*tau/360.f;
    const float cs=std::cos(rad),sn=std::sin(rad);
    const float t=Wrap(phase);
    const bool right=t>=.5f;
    const float u=Wrap(2*t);
    const float power=Ease(5*std::min(u,1-u));
    const float side=(right?1.f:-1.f)*(a.w*.5f-std::clamp(a.w/92.f,1.f,2.5f));
    const float y0=(right?1.f:-1.f)*(Ease(u)-.5f)*(a.h-54.f);
    const float x=a.cx+side*cs-y0*sn,y=a.cy+side*sn+y0*cs;
    const auto ink=right?gold:ice;
    const float length=std::min(42.f,a.h*.13f)*power;
    for (int i=0;i<3;++i) {
        const float d=length*(1-i*.29f);
        out.Line(x-d*sn,y+d*cs,x+d*sn,y-d*cs,Tint(i==2?0xffffff:ink,(.14f+i*.27f)*power),7.f-2.8f*i);
    }
    Beacon(out,x,y,2.8f,ink,power);
    if (a.w>160) Flare(out,x,y,9,ink,power);
}

void PortraitLight(auto& out,const ReportComposition& data,float phase) {
    const auto count=data.mounts.size();
    if (!count) return;
    for (std::size_t i=0;i<count;++i) {
        const float t=Wrap(phase+i*.147f);
        if (t<.46f) Rim(out,data.mounts[i],t/.46f);
    }
}

void PortraitLight(auto& out,const Sheet& s,float phase) {
    if (!s.UnitSheet() || s.rows.empty()) return;
    const auto n=s.rows.size();
    // Stagger the visible album mounts; long lists don't speed up the
    // animation. The host accepts at most 96 primitives in this pass.
    for (std::size_t i=0;i<n;++i) {
        const float turn=Wrap(phase+(i/2)*.137f+(i%2)*.5f);
        if (n>9 && turn>=.5f) continue;
        const float clock=n>9 ? turn*2 : phase+.17f*i;
        const auto side=s.BesideCard(i);
        if (side) {
            const auto box=s.Artwork(i,side);
            Rim(out,AlbumMount::Detail(box.x,s.RowTop(i)+box.y,box.w,box.h),clock);
        } else if (s.Duo(i+1)) {
            Rim(out,AlbumMount::Header(s.RowRight(i)+76,s.RowTop(i)+1,166),clock);
        }
    }
    // A long party gets one active avatar per six rows. Even at eighteen
    // expanded cards the three arcs and nine rims fit the same batch.
    const auto count=std::min<std::size_t>(n,6);
    const auto first=std::min(std::size_t(Wrap(phase)*count),count-1);
    for (auto i=first;i<n;i+=count) {
        if (s.Duo(i)||s.Duo(i+1)) continue;
        const auto& row=s.rows[i];
        if (row.portrait.empty() && row.illustration.empty()) continue;
        const auto spot=s.PortraitSpot(i);
        const float cx=spot.x+spot.w*.5f,cy=spot.y+spot.h*.5f;
        const float t=Wrap(phase*count),alpha=Ease(5*std::min(t,1-t));
        const float r=.5f*spot.w-1;
        const auto ink=row.companion?mint:gold;
        const float a=tau*(.6f*t+.34f);
        // Build portraits have rounded-square windows; roster avatars
        // are circles. Follow the real perimeter of each.
        const auto coord=[&](float v) {
            return s.section==8 ? (r-21)*std::clamp(5*v,-1.f,1.f)+21*v : r*v;
        };
        float x=cx+coord(std::cos(a)),y=cy+coord(std::sin(a));
        Beacon(out,x,y,2.3f,ink,alpha);
        for (int j=1;j<=5;++j) {
            const float angle=a-.18f*j;
            const float xx=cx+coord(std::cos(angle)),yy=cy+coord(std::sin(angle));
            out.Line(x,y,xx,yy,Tint(ink,(6-j)*.17f*alpha),2.4f-.29f*j);
            x=xx;y=yy;
        }
    }
}
} // namespace damage_stats::motion
