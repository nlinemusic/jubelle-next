#pragma once
#include <algorithm>
#include <cstdint>
#include <cstdlib>
#include <map>
#include <numeric>
#include <optional>
#include <span>
#include <vector>

namespace jubelle::geometry {
using Q = std::int64_t;
struct Pitch { int octave, letter; };
inline Q step(Pitch note, Pitch reference, int line) {
    return 7*(Q(note.octave)-reference.octave)+note.letter-reference.letter+line;
}

enum class Side { down=-1, automatic=0, up=1 };
struct Head {
    std::int16_t step, alteration;
    int left, right, upAnchor, downAnchor; // scaled ink and anchor x coordinates
};
struct Context {
    Side event{}, voice{}, beam{}, role{};
    bool grace{};
    Side middle{Side::down};
};
inline Side direction(std::span<const Head> notes, Context c) {
    for (auto d : {c.event,c.voice,c.beam,c.role}) if (d!=Side::automatic) return d;
    if (c.grace) return Side::up;
    if (notes.empty()) return c.middle;
    auto [lo,hi]=std::minmax_element(notes.begin(),notes.end(),
        [](auto a,auto b){ return a.step<b.step; });
    Q balance=Q(lo->step)+hi->step;
    if (!balance) for (auto n:notes) balance+=(n.step>0)-(n.step<0);
    return balance<0 ? Side::up : balance>0 ? Side::down : c.middle;
}

// Positive distances here point up. Convert to page y only at emission.
inline Q tip(int outer, Side side, unsigned flags, std::optional<int> length={}) {
    const Q sign=int(side), distance=sign*outer;
    Q len=3584+(flags>2 ? (Q(flags)-2)*512 : 0);
    if (distance<0) len=std::max(len,-distance*512);
    if (distance>=4) len=std::max<Q>(2560,len-(distance-3)*256);
    if (length) len=std::clamp(*length,512,12288);
    return Q(outer)*512+sign*len;
}

struct Placement {
    Q x{}, space{};
    unsigned column{};
    bool displaced{};
};
struct Interval { Q low, high; };
struct Cluster {
    std::vector<Placement> heads;
    std::map<int,Interval> ledgers;
};

// Input from a validated staff, with five lines and synthetic scaled metrics.
// The stem edge is x=0. Output indices preserve caller identity.
inline Cluster shape(std::span<const Head> notes, Side stem, Side role,
                     int thickness, int extension) {
    Cluster out;
    out.heads.resize(notes.size());
    std::vector<std::size_t> order(notes.size());
    std::iota(order.begin(),order.end(),std::size_t{0});
    auto sortBy=[&](bool ascending) {
        std::stable_sort(order.begin(),order.end(),[&](auto i,auto j) {
            const auto a=notes[i], b=notes[j];
            if (a.step==b.step) return a.alteration<b.alteration;
            return ascending ? a.step<b.step : a.step>b.step;
        });
    };
    const bool up=stem==Side::up;
    sortBy(up);
    std::optional<Q> normal;
    for (auto i:order) {
        const auto h=notes[i];
        auto& p=out.heads[i];
        p.displaced=normal && std::abs(Q(h.step)-*normal)<=1;
        if (p.displaced) normal.reset();
        else normal=h.step;
        p.x=up ? (p.displaced ? -Q(thickness)-h.downAnchor : -Q(h.upAnchor))
               : (p.displaced ? Q(thickness)-h.upAnchor : -Q(h.downAnchor));
        const int sign=h.step<0 ? -1 : 1;
        const Interval ink{p.x+h.left-extension,p.x+h.right+extension};
        for (Q line=6; line<=Q(h.step)*sign; line+=2) {
            auto [it,inserted]=out.ledgers.emplace(int(line*sign),ink);
            if (!inserted) {
                it->second.low=std::min(it->second.low,ink.low);
                it->second.high=std::max(it->second.high,ink.high);
            }
        }
    }
    const bool lower=role==Side::down;
    sortBy(lower);
    std::map<Q,unsigned> used;
    for (auto i:order) {
        auto& p=out.heads[i];
        const Q n=notes[i].step;
        const Q preferred=n%2 ? n : n+(lower ? -1 : 1);
        p.space=preferred;
        for (int delta : {0,-2,2,-4,4}) {
            const auto candidate=preferred+(lower ? -delta : delta);
            if (!used.contains(candidate)) { p.space=candidate; break; }
        }
        p.column=used[p.space]++;
    }
    return out;
}

// Overlapping-time obstacles are nominal step ranges. Jump past each
// collision while preserving the reference line's parity.
inline Q rest(int reference, Side role, Interval extent,
              std::span<const Interval> obstacles, std::optional<int> overrideStep={}) {
    if (overrideStep) return *overrideStep;
    if (role==Side::automatic) return reference;
    Q pos=Q(reference)+2*int(role);
    for (;;) {
        Q before=pos;
        for (auto b:obstacles) {
            if (pos+extent.low>b.high || pos+extent.high<b.low) continue;
            if (role==Side::up) pos+=2*((b.high-pos-extent.low)/2+1);
            else pos-=2*((pos+extent.high-b.low)/2+1);
        }
        if (pos==before) return pos;
    }
}

enum class Mode { normal, none, begin, join, split };
struct Beat {
    unsigned levels;
    bool primaryBreak{}, tupletBreak{};
    unsigned secondaryBreak{}; // bit k indicates a boundary at level k
    Mode mode{};
    unsigned splitAt{};
};
inline unsigned joined(Beat a, Beat b) {
    if (a.mode==Mode::none || b.mode==Mode::none || b.mode==Mode::begin || b.tupletBreak)
        return 0;
    const auto levels=std::min({a.levels,b.levels,9u});
    if (!levels || b.mode==Mode::join) return levels;
    if (b.mode==Mode::split) return b.splitAt<2 ? 0 : std::min(levels,b.splitAt-1);
    if (b.primaryBreak) return 0;
    for (unsigned k=2; k<=levels; ++k)
        if ((b.secondaryBreak & (1u<<k))!=0) return k-1;
    return levels;
}

// Desired page-y delta in q, before the constrained beam placement search.
inline Q slant(std::span<const int> steps, Side stem, int width) {
    if (steps.size()<2 || width<=0 || steps.front()==steps.back()) return 0;
    for (auto s:steps)
        if (stem==Side::up ? s>std::max(steps.front(),steps.back())
                           : s<std::min(steps.front(),steps.back())) return 0;
    for (std::size_t n=2; n<=steps.size()/2; ++n)
        if (steps.size()%n==0 && std::equal(steps.begin()+std::ptrdiff_t(n),steps.end(),steps.begin()))
            return 0;
    const Q diff=Q(steps.front())-steps.back();
    return (diff>0 ? 1 : -1)*std::min<Q>({std::abs(diff)*256,1024,width/2});
}
}

namespace jubelle::geometry {
inline Side tupletSide(std::span<const Side> stems,Side role) {
    if (role!=Side::automatic) return role;
    return std::find(stems.begin(),stems.end(),Side::down)!=stems.end() &&
           std::find(stems.begin(),stems.end(),Side::up)==stems.end() ? Side::down : Side::up;
}
struct Bracket {
    Q centreTwice, gapLeftTwice, gapRightTwice, startY, endY;
};
// Coordinates measured outwards. Parallel beamed tuplets use the beam
// endpoints directly. gap edges are retained in half quanta.
inline Bracket beamed(int left,int right,int y1,int y2,int numberWidth,
                      int numberGap=205,int beamGap=512) {
    const auto centre=Q(left)+right, halfGap2=Q(numberWidth)+2*Q(numberGap);
    return {centre,centre-halfGap2,centre+halfGap2,Q(y1)+beamGap,Q(y2)+beamGap};
}
struct Point { Q x,y; };
struct Anchors { Point head, stem; bool beamed; Side direction; };
inline Anchors articulation(Point outerInk,Point stemEnd,Side stem,
                            std::optional<Q> outerBeam) {
    if (outerBeam) stemEnd.y=*outerBeam;
    return {outerInk,stemEnd,outerBeam.has_value(),stem};
}
}
