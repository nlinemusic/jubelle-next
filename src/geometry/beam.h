#pragma once
#include "chord.h"
#include <tuple>

namespace jubelle::geometry {
// SPEC-033 R-35. Single staff, page y grows down, staff centre at zero.
// Supply resolved lengths, ink bounds including clearance and actual runs
// (including hooks). All coordinates in 1/1024 staff spaces.
struct StemSite { int x, noteY, minimum, ideal; };
struct BeamRun { int left,right,offset,thickness; };
struct RestInk { int left,right,top,bottom; };
struct BeamFit { Q first,last,cost; bool extended; };

// R-130. The grid origin is always even. Round the displacement
// once, without bias for either slope direction. Width is positive.
inline Q beamDelta(int slant,Q distance,Q width) noexcept {
    const Q n=slant*distance;
    const Q whole=n/width;
    const Q twice=2*std::abs(n%width);
    if (twice<width || (twice==width && whole%2==0)) return whole;
    return whole+(n<0 ? -1 : 1);
}

inline std::optional<BeamFit> placeBeam(Side side,int desired,
    std::span<const StemSite> sites,std::span<const BeamRun> runs,
    std::span<const RestInk> rests,std::span<const int> lines,
    int halfLine,int minWedge=307) {
    if (sites.size()<2 || sites.size()>65536 || lines.empty() || runs.empty() ||
        !std::is_sorted(lines.begin(),lines.end()) || halfLine<0 || minWedge<0 ||
        std::abs(Q(desired))>1024 || side==Side::automatic) return {};
    const Q dir=side==Side::up ? -1 : 1;
    const Q origin=sites.front().x, width=Q(sites.back().x)-origin;
    if (width<=0 || runs.front().offset!=0 || runs.front().left>origin ||
        runs.front().right<sites.back().x) return {};
    Q low=0,high=0,previous=origin-1;
    for (auto site:sites) {
        if (site.x<=previous || site.minimum<=0 || site.ideal<=0) return {};
        const Q aim=dir*site.noteY+site.ideal;
        if (site.x==origin) low=high=aim;
        low=std::min(low,aim);
        high=std::max(high,aim);
        previous=site.x;
    }
    // Avoid unbounded searches for corrupt coordinates.
    if (high-low>128*1024 || std::abs(low)>256*1024 || std::abs(high)>256*1024 ||
        std::abs(Q(lines.front()))>128*1024 || std::abs(Q(lines.back()))>128*1024) return {};
    for (auto r:runs)
        if (r.left>r.right || r.offset<0 || r.thickness<=0) return {};
    for (auto r:rests) if (r.left>r.right || r.top>r.bottom) return {};
    auto grid=[&](Q y) {
        const Q half=runs.front().thickness/2;
        return y%(y>=Q(lines.front())-half && y<=Q(lines.back())+half ? 256 : 128)==0;
    };
    using Rank=std::tuple<Q,Q,Q,Q>;
    std::optional<Rank> best;
    BeamFit result{};
    const Q limit=std::max<Q>(0,dir*(dir>0 ? lines.back() : lines.front()))+12288;
    const Q stop=high+4096;
    for (Q upper=stop;;upper+=1024) {
        Q lower=upper==stop ? low-2048 : upper-1024+1;
        for (Q h=lower+(128-lower%128)%128; h<=upper; h+=128) {
            const Q y=dir*h;
            if (!grid(y)) continue;
            for (Q mag=0;mag<=(desired ? std::max<Q>(256,std::abs(desired)) : 0);mag+=128) {
                const Q slope=desired<0 ? -mag : mag;
                if (!grid(y+slope)) continue;
                auto at=[&](int x) {
                    return y+beamDelta(int(slope),Q(x)-origin,width);
                };
                Q cost=4*std::abs(slope-desired);
                bool legal=true;
                for (auto site:sites) {
                    Q length=dir*(at(site.x)-site.noteY);
                    if (length<site.minimum) { legal=false; break; }
                    Q extra=length-site.ideal;
                    cost+=extra<0 ? -3*extra : extra;
                }
                Rank rank{cost,mag,std::abs(y),y};
                if (!legal || (best && rank>=*best)) continue;
                for (auto r:runs) {
                    for (int x:{r.left,r.right}) {
                        Q outer=dir*at(x)-r.offset;
                        for (int line:lines) {
                            Q gap=std::max(dir*line-outer,outer-r.thickness-dir*line)-halfLine;
                            if (gap>0 && gap<minWedge) legal=false;
                        }
                    }
                    for (auto rest:rests) {
                        int a=std::max(rest.left,r.left),b=std::min(rest.right,r.right);
                        if (a>b) continue;
                        Q inner=std::min(dir*at(a),dir*at(b))-r.offset-r.thickness;
                        if (inner<dir*(dir>0 ? rest.bottom : rest.top)) legal=false;
                    }
                    if (!legal) break;
                }
                if (legal) {
                    best=rank;
                    result={y,y+slope,cost,upper!=stop};
                }
            }
        }
        if (best) return result;
        if (upper>=limit) return {};
    }
}
}
