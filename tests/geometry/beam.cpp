#include "beam.h"
#include <cassert>
using namespace jubelle::geometry;
int main() {
    for (int direction:{-1,1}) {
        assert(beamDelta(direction*128,1,256)==0);
        assert(beamDelta(direction*128,3,256)==2*direction);
        assert(beamDelta(direction*128,5,256)==2*direction);
        assert(beamDelta(direction*128,5,255)==3*direction);
        assert(beamDelta(direction*128,-5,255)==-3*direction);
    }
    int lines[]{-2048,-1024,0,1024,2048};
    BeamRun runs[]{{0,4096,0,512},{1024,2048,768,512}};
    StemSite stems[]{{0,0,2560,3584},{2048,-256,2560,3584},{4096,-512,2560,3584}};
    auto fit=[&](Side d,int s,std::span<const RestInk> rests={}) {
        return placeBeam(d,s,stems,runs,rests,lines,50);
    };
    auto plain=fit(Side::up,-512);
    assert(plain && plain->first==-3584 && plain->last==-4096 && !plain->cost);
    RestInk rest[]{{1500,1800,-3500,0}};
    auto moved=fit(Side::up,-512,rest);
    assert(moved && moved->first<=-4480 && moved->cost>0);
    rest[0].top=-9000;
    assert(fit(Side::up,0,rest)->extended);
    stems[2].noteY=0;
    stems[1].noteY=-3072;
    assert(fit(Side::up,0)->first<=-5632);
    stems[1].noteY=0;
    assert(fit(Side::down,0)->first==3712); // Secondary ink clears the line.
    for (auto& site:stems) site.noteY=1792;
    // Ideal primary edge leaves a 206-q gap above the next line.
    assert(fit(Side::up,0)->first!=-1792);
    stems[1].x=0;
    assert(!fit(Side::up,0));
}
