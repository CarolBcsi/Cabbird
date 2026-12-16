// SPDX-License-Identifier: AGPL-3.0-only
#pragma once
#include "kibo_appearance.hpp"
#include "report_pet_frames.hpp"
#include "encounter.hpp"
#include <algorithm>
#include <functional>
#include <memory>
#include <set>

namespace damage_stats {
struct GlassStyle;
enum class SheetChart { Share, Split, Moment, Interval, Compare };
struct Readout {
    std::string label, value;
    double fraction{-1};
    std::uint32_t attribute{};
    std::string skill,buff,essence;
    std::string picture;
    bool operator==(const Readout&) const = default;
};

// Dimensions of the visible alpha crop, not the atlas or the species.
struct PetShape {
    int w{},h{};
    bool operator==(const PetShape&) const = default;
    PetSpot Fit(PetSpot area) const {
        if (w<=0 || h<=0) return area;
        const float scale=std::min(float(area.w)/w,float(area.h)/h);
        const int width=std::max(1,int(w*scale+.5f)),height=std::max(1,int(h*scale+.5f));
        return {area.x+(area.w-width)/2,area.y+(area.h-height)/2,width,height,area.form};
    }
    PetSpot Surround(PetSpot area,int pad) const {
        if (!w || !h) {
            const auto size=std::min(area.w,area.h)+pad*2;
            return {area.x+(area.w-size)/2,area.y+(area.h-size)/2,size,size,area.form};
        }
        const auto body=Fit(area);
        // Leave room for the ribbon around the silhouette without
        // flattening the orbit to a thin line on a long tail or wing.
        const int minimum=3*std::max(body.w,body.h)/4;
        const int width=std::min(area.w,std::max(body.w,minimum))+pad*2;
        const int height=std::min(area.h,std::max(body.h,minimum))+pad*2;
        return {body.x-(width-body.w)/2,body.y-(height-body.h)/2,width,height,area.form};
    }
};
struct SheetRow {
    std::string title, subtitle, value, secondary, note;
    // Share: [0, first], Split: [0, first] + [first, second],
    // Moment: first, Interval: [first, second], Compare: [0, first] vs [0, second].
    SheetChart chart{SheetChart::Share};
    double first{}, second{};
    bool start_unknown{}, end_unknown{};
    std::vector<Readout> readouts;
    std::vector<std::uint8_t> portrait;
    std::string badge, illustration;
    bool companion{};
    std::vector<std::pair<std::size_t, std::string>> groups;
    std::string partyTitle, partyCounts, partyScore;
    std::string level, partner;
    bool linked{}, duo{}, portraitPanel{};
    unsigned form{};
    bool alternate{};
    bool partySelf{};
    double splitTotal{};
    std::string skill, buff;
    struct Portrait {
        bool pet{};
        std::string id;
        unsigned form{};
        KiboColors colors;
        bool operator==(const Portrait&) const = default;
    };
    std::vector<Portrait> party;
    // Detail-only visual reference. Never part of the recorded formation.
    std::vector<std::pair<std::string,std::string>> variants;
    std::array<int,3> viewport{};
    std::string crown;
    PetShape petShape;
    bool operator==(const SheetRow&) const = default;
};
// One immutable chart for both screen and export, on a common time/damage scale.
struct DuelPanel {
    struct Side {
        std::string label, map, date, score, duration, dps;
        std::vector<std::uint64_t> cumulative;
    };
    std::array<Side,2> sides;
    std::string context, damageLabel, damageDelta, dpsLabel, dpsDelta, chartLabel;
    double begin{},end{};
    std::uint64_t peak{};
    int Height() const { return peak ? 332 : 138; }
    static constexpr int left=92, right=46, top=286, baseline=403;
    float CurveY(std::uint64_t n) const { return baseline-float(double(n)/peak*(baseline-top)); }
};
struct Sheet {
    std::string title, metric, metricLabel, context, scene;
    std::vector<SheetRow> rows;
    unsigned section{};
    std::size_t offset{}, total{};
    bool compact{};
    bool collapsible{};
    std::set<std::size_t> expanded;
    bool operator==(const Sheet&) const = default;
    int extraWidth{}; // Screen only: give long labels and value tracks more room.
    int Width() const { return compact ? 740 : 1120+extraWidth; }
    bool Duo(std::size_t i) const {
        return section==10 && !compact && i>0 && i<rows.size() &&
            rows[i].duo && rows[i-1].readouts.empty() && rows[i].readouts.empty();
    }
    int RowRight(std::size_t i) const { return Width()-(Duo(i) || Duo(i+1) ? 287 : 16); }
    int RosterStart(std::size_t i) const {
        const auto& row=rows[i];
        return row.companion && row.linked && row.readouts.empty() ? (compact?37:53) : 16;
    }
    int RosterArtWidth(std::size_t i) const { return Duo(i) || Duo(i+1) ? 30 : compact?92:132; }
    PetSpot PortraitSpot(std::size_t i) const {
        if (Duo(i)) return {RowRight(i-1)+10,RowTop(i-1)+54,119,119,rows[i].form};
        if (section==8) return {40,RowTop(i)+16,76,76,rows[i].form};
        return {RosterStart(i)+(RosterArtWidth(i)-78)/2,RowTop(i)+5,78,78,rows[i].form};
    }
    void AppendEffects(PetClips& clips,std::vector<PetSprite>& target,double seconds) const {
        if (!UnitSheet()) return;
        for (std::size_t i=0;i<rows.size();++i) {
            const auto& row=rows[i];
            if (!row.companion || (!IsShiny(row.form) && !IsStarlit(row.form))) continue;
            const auto spot=PortraitSpot(i);
            clips.Append(target,Duo(i) ? row.petShape.Surround(spot,0) : spot,seconds);
            if (const auto n=BesideCard(i)) {
                const auto box=Artwork(i,n);
                if (box.h>=68) clips.Append(target,PetEffectSpot(box.x,RowTop(i)+box.y,box.w,box.h,row.form,row.petShape),seconds);
            }
        }
    }
    std::pair<int,int> RosterTrack(std::size_t i) const {
        return {RosterStart(i)+RosterArtWidth(i)+5,RowRight(i)-(collapsible?71:24)};
    }
    std::shared_ptr<const DuelPanel> duel;
    int Top() const { return 114+(duel ? duel->Height() : 0); }
    bool UnitSheet() const { return section == 8 || section == 10; }
    int MetricTop() const { return section==10 ? 84 : UnitSheet() ? (compact ? 128 : 104) : compact ? 108 : 84; }
    int ReadoutColumns() const { return UnitSheet() ? 3 : 4; }
    int ReadoutPitch() const { return (Width() - 72) / ReadoutColumns(); }
    static constexpr int groupHeight = 34;
    // The first two groups sit beside the unit illustration. Later groups
    // use all three columns, so the six aptitudes always make two full lines.
    std::size_t BesideCard(std::size_t i) const {
        const auto& row=rows[i];
        if (!UnitSheet() || row.groups.empty() || !row.portraitPanel) return 0;
        return row.groups.size()>2 ? row.groups[2].first : row.readouts.size();
    }
    // Row-local origin of a gauge. A new group always starts a fresh line.
    std::pair<float,float> ReadoutPos(std::size_t i, std::size_t j) const {
        const auto side=BesideCard(i);
        auto columns = static_cast<std::size_t>(ReadoutColumns());
        const int step = UnitSheet() ? 64 : 60;
        int top = MetricTop();
        if (UnitSheet()) {
            std::size_t first{};
            for (const auto& [start, label] : rows[i].groups) {
                if (start > j) break;
                top += int((start - first + columns - 1) / columns) * step + groupHeight;
                first = start;
                columns=start<side ? 2 : ReadoutColumns();
            }
            j -= first;
        }
        return {50.f + int(j % columns) * ReadoutPitch(), top + int(j / columns) * step + 48.5f};
    }
    struct Illustration { int x,y,w,h,strip; };
    static Illustration PetSubject(int x,int y,int w,int h) {
        const int pad=std::max(4,std::min(w,h)/24),top=std::min(48,h/5);
        return {x+pad,y+top,w-2*pad,h-top-pad,0};
    }
    static PetSpot PetEffectSpot(int x,int y,int w,int h,unsigned form,PetShape shape={}) {
        const auto art=PetSubject(x,y,w,h);
        return shape.Surround({art.x,art.y,art.w,art.h,form},art.x-x);
    }
    Illustration Artwork(std::size_t i,std::size_t count) const {
        const int x=50+ReadoutPitch()*2,w=Width()-44-x;
        const int end=int(ReadoutPos(i,count-1).second)+8;
        const int h=std::min(end-MetricTop()-10,w*3/2);
        const int strip=rows[i].variants.size()>1 && h>=260 ? std::min(122,h/3) : 0;
        return {x,MetricTop()+(end-MetricTop()-h)/2,w,h-strip,strip};
    }
    int RowHeight(std::size_t i) const {
        if (!UnitSheet()) return RowHeight();
        const auto count = rows[i].readouts.size();
        return count ? int(ReadoutPos(i,count-1).second) + 26 : MetricTop() + 8;
    }
    bool Chronology() const { return section==2 || section==6; }
    int RowHeight() const {
        if (duel) return 102;
        if (Chronology()) return compact ? 86 : 76;
        if (UnitSheet()) {
            int largest{};
            for (std::size_t i=0; i<rows.size(); ++i) largest=std::max(largest, RowHeight(i));
            return largest;
        }
        std::size_t cells{};
        for (const auto& row : rows) cells = std::max(cells, row.readouts.size());
        return (compact ? 112 : 90) + 60 * static_cast<int>((cells+3)/4);
    }
    int PartyHeight(std::size_t i) const {
        return i<rows.size() && !rows[i].partyTitle.empty() ? (compact ? 86 : 70) : 0;
    }
    int RowTop(std::size_t i) const {
        if (!UnitSheet()) return Top() + int(i) * RowHeight();
        int top = Top();
        for (std::size_t n=0; n<i; ++n) top += PartyHeight(n) + RowHeight(n);
        return top + PartyHeight(i);
    }
    int Height() const { return RowTop(rows.size()) + 22; }
    int TrackLeft() const { return (duel ? (compact?220:310) : UnitSheet() ? (compact ? 135 : 506) : compact ? 74 : 448)+extraWidth/4; }
    int TrackRight() const { return (duel ? (compact?444:745) : UnitSheet() ? (compact ? 696 : 860) : compact ? 662 : 846)+extraWidth; }
    int TrackY() const { return duel ? 51 : UnitSheet() ? (compact ? 111 : 69) : compact ? 85 : 57; }
};
// Logical-pixel ink runs, captured once alongside the poster on Worker.
// Only the narrow illuminated columns are submitted on a render tick.
struct ReportInk {
    struct Run { int x,top,end; };
    std::vector<Run> runs;
};
struct ReportLettering { ReportInk title,amount; };
class ReportIcons;
std::vector<std::uint8_t> SheetPng(const Sheet&, const ReportIcons* icons=nullptr,
                                   const GlassStyle* playerStyle=nullptr,int displayWidth=0,
                                   ReportLettering* lettering=nullptr);

struct TimelineArt {
    static constexpr int width=880, keyWidth=288, bandWidth=width+keyWidth;
    static constexpr int laneHeight=48, buffHeight=64, pageRows=16;
    struct Band {
        const BuffRange* data;
        int left, right;
    };
    std::array<std::vector<std::uint32_t>, 6> lanes, labels;
    std::array<std::vector<const Timeline*>, 6> actions;
    std::array<std::vector<int>,6> centers; // Visible icons after hit grouping
    std::vector<std::uint32_t> bands;
    std::array<std::vector<Band>, pageRows> bandRows;
    int rows{}, totalRows{};

    const BuffRange* BuffAt(int x, int y) const {
        if (y < 0 || y >= rows * buffHeight || y % buffHeight == 0 || y % buffHeight == buffHeight - 1)
            return nullptr;
        const auto& row = bandRows[y / buffHeight];
        if (x<0 || x>=width || row.empty()) return nullptr;
        // Include the visible diamond on sub-pixel intervals at either edge.
        for (const auto& band:row) if (band.right-band.left<8) {
            const int cx=std::clamp((band.left+band.right)/2,6,width-7);
            if (std::abs(x-cx)<=6) return band.data;
        }
        const auto it = std::upper_bound(row.begin(), row.end(), x,
            [](int pixel, const Band& band) { return pixel < band.left; });
        if (it == row.begin()) return nullptr;
        const auto& band = *std::prev(it);
        return x < band.right ? band.data : nullptr;
    }
};
struct Fight;
TimelineArt PaintTimeline(const Encounter&, const Formation&, const nlohmann::json&, const ReportIcons&,
    std::span<const Timeline* const>, std::span<const BuffRange* const>, double from, double to, int page, int density=1);
struct ReportLabels {
    std::string title, damage, dps, hits, time, player, share, hero, pet, skill, source, target, partial, map;
    std::string timeline, buffs;
    std::string trend, composition, peak, other, noTiming;
    std::string team, breakdown, cumulative;
    std::string actions, attributes, coverage, events, snapshot, observed;
    std::string heroDamage, petDamage, castShare, casts, noHitData, unassigned, ringBasis, teamBasis;
};
struct ReportSlice {
    std::string name;
    std::uint64_t damage{}, hits{};
    std::string key, source_id;
};

// Only the mount tilts. Portraits, badges and their effect anchors keep
// the same upright coordinates in the poster and both animation paths.
struct AlbumMount {
    float cx,cy;
    int w,h;
    static constexpr float angle=-4.f;
    static AlbumMount Detail(int x,int y,int w,int h) {
        return {x+w*.5f,y+h*.5f,w-(h*7+99)/100-4,h-(w*7+99)/100-4};
    }
    static AlbumMount Header(int x,int y,int size) {
        return {x+size*.5f,y+size*.5f+size/18.f,size*3/4,size*8/9};
    }
};

struct LineupPlacement {
    int x{}, y{}, size{};
    static LineupPlacement At(int i,int count,bool compact) {
        const int ground=compact ? 172 : 203;
        const int span=compact ? 300 : 530, step=span/count;
        const int d=count==1 ? (compact?146:193) : std::min(compact?108:148,step-15);
        const int center=count==1 ? (compact?575:886) : (compact?786:1280)-24-span+step*i+step/2;
        return {center-d/2,ground-d,d};
    }
    LineupPlacement Partner() const {
        const int d=size*52/100;
        return {x-d/6,y+size-d-4,d};
    }
};

struct SkillRing {
    std::vector<ReportSlice> slices;
    std::size_t distinct{};
    std::string player, name;
    std::uint64_t total{};
    std::uint64_t contribution{};
};
struct ReportComposition : SkillRing {
    std::vector<PetSpot> pets;
    std::vector<AlbumMount> mounts;
    ReportLettering lettering;
    std::vector<SkillRing> playerSkills;
    std::uint64_t casts{};
    std::uint64_t Denominator(std::uint64_t damage) const { return casts ? casts : damage; }
    std::vector<std::size_t> detailSlices;
    int LegendStep() const { return slices.size() <= 3 ? 54 : 34; }
    int LegendTop() const { return 371 - LegendStep() * static_cast<int>(slices.size()) / 2; }
};
// Cubic controls with a shared monotone tangent on either side of a hit.
// Use the same segment for the static stroke and the moving playhead.
inline std::pair<double,double> TrendSegment(const std::vector<std::uint64_t>& bins,std::size_t i,
                                             std::uint64_t before) {
    const double step=double(bins[i]);
    const auto tangent=[&](double other) {
        return step && other ? 2*step*other/(step+other) : 0.;
    };
    return {before+(i?tangent(double(bins[i-1])):step)/3,
            before+step-(i+1<bins.size()?tangent(double(bins[i+1])):step)/3};
}

struct ReportLayout {
    int players{},skills{},top{},teamSize{},detailSize{},detailTop{};
    int trendY{}, ringX{}, ringY{}, detailX{}, buffRows{};
    int statusHeight{};
    bool compact{}, charts{};
    explicit ReportLayout(const Encounter& e,bool exportAll=false,bool narrow=false) : compact(narrow) {
        players = static_cast<int>(std::min<std::size_t>(e.players.size(),exportAll?16:3));
        skills = static_cast<int>(std::min<std::size_t>(e.details.size(),exportAll?12:4));
        if (e.duration > 0 && (players || skills))
            buffRows = static_cast<int>(std::min<std::size_t>(e.buffTracks.size(),exportAll ? 16 : 6));
        charts = e.damage && (!e.damage_curve.empty() || skills);
        top = charts ? 504 : 224;
        if (players) teamSize=68+(players==1?176:players*92);
        if (skills) detailSize=68+skills*64;
        if (compact) {
            // Offsets also drive hit testing and motion in the scrolled window.
            trendY=66;
            ringX=-608;
            ringY=trendY+261;
            detailX=-496;
            top=charts ? 504+ringY : 223+trendY;
        } else if (players && skills) {
            teamSize=detailSize=std::max(teamSize,detailSize);
            detailX=-496;
        }
        if (!e.timeline.empty() || !e.builds.empty() || !e.buffs.empty()) statusHeight = 94;
        detailTop=top+(compact && players ? teamSize+18 : 0);
    }
    int Width() const {return compact ? 786 : 1280;}
    int StatusTop() const {
        return skills ? detailTop+detailSize+12 : players ? top+teamSize+12 : top;
    }
    int StatusWidth() const { return (Width() - 80 - 36) / 4; }
    int BuffTop() const {return StatusTop()+statusHeight+6;}
    int Height() const {return BuffTop() + (buffRows ? 94 + buffRows * 44 : 0);}
    int BuffLeft() const {return compact ? 306 : 458;}
    int BuffRight() const {return Width()-145;}
};
inline int OverviewHeight(const Encounter& e) { return ReportLayout(e).Height(); }
// Logical pixels shared by the poster, animated export and pointer hit test.
struct PlayerRingBox {
    int x,width,y;
    int Center() const {return x+width/2;}
    int Legend(int i) const {return y+41+19*i;}
    static PlayerRingBox At(const ReportLayout& l,int count,int index) {
        const int w=(l.compact ? 686 : 462)/count;
        return {(l.compact ? 50 : 768)+w*index,w,l.ringY+337};
    }
};
std::vector<std::uint8_t> OverviewPng(const Encounter&, const HistoryLabel&, const ReportLabels&, const ReportIcons&, const Fight* live=nullptr, ReportComposition* composition=nullptr, bool compact=false, float density=1.f,
                                      const GlassStyle* playerStyle=nullptr);
struct TimelineView {
    std::span<const Timeline* const> events;
    std::span<const BuffRange* const> ranges;
    std::size_t formation{};
    double from{}, to{};
};
// Each pull materializes at most one sheet. An empty sheet terminates the stream.
using NextSheet=std::function<Error(Sheet&)>;
enum class ExportScope { Current, Summary, Roster, Clip };

// A worker-owned accent pass in report coordinates. It shares the chart
// geometry with the interactive overlay, without a host UI or game clock.
struct MotionLayer {
    std::vector<PetSprite> sprites;
    double seconds{};
    struct Mark { float x,y,x2,y2,pen; unsigned ink; bool line; };
    std::vector<Mark> marks;
    static constexpr bool hover=false;
    static constexpr float x=0,y=0;
    bool Available() const { return true; }
    void Line(float a,float b,float c,float d,unsigned ink,float pen=1.f) {
        marks.push_back({a,b,c,d,pen,ink,true});
    }
    void Ring(float cx,float cy,float r,unsigned ink,float pen=1.f) {
        marks.push_back({cx,cy,r,0,pen,ink,false});
    }
    void Dot(float cx,float cy,float r,unsigned ink) { Ring(cx,cy,r,ink,0); }
};
using MotionPass=std::function<void(MotionLayer&,float,const ReportComposition&,const Sheet*)>;
struct ImageExport {
    ExportScope scope{ExportScope::Current};
    MotionPass motion;
    Cancelled cancelled{};
    const void* context{};
    bool ambient{true};
};
Error SavePng(const Encounter&, const HistoryLabel&, const ReportLabels&, const std::filesystem::path&,
              const nlohmann::json&, const ReportIcons&, const NextSheet& next,bool dashboard,
              const TimelineView* lanes=nullptr, unsigned pixelWidth=2560,const ImageExport& options={});
}
