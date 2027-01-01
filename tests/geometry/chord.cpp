#include "chord.h"
#include <cassert>
using namespace jubelle::geometry;
int main() {
    // SPEC-033-R-10, R-14, R-16
    assert(step({4,6},{4,4},-2)==0 && step({3,1},{3,3},2)==0);
    assert(step({5,3},{4,4},-2)==4 && step({4,0},{4,0},2)==2);
    Head cluster[]={{8,0,0,980,980,0},{6,0,0,900,900,0},{7,0,0,920,920,0}};
    auto a=shape(cluster,Side::up,Side::automatic,100,200);
    assert(a.heads[1].x==-900 && a.heads[2].x==-100 && a.heads[0].x==-980);
    assert(a.ledgers.size()==2 && a.ledgers[6].high==1020 && a.ledgers[8].high==200);
    assert(a.ledgers[6].low==-1180);
    auto b=shape(cluster,Side::down,Side::down,100,200);
    assert(b.heads[2].x==-820 && b.heads[0].x==0);
    Head unison[]={{0,1,0,900,900,0},{0,-1,0,900,900,0}};
    assert(shape(unison,Side::down,Side::up,100,0).heads[0].displaced);
    // SPEC-033-R-20, R-22, R-23, R-25
    assert(direction(cluster,{})==Side::down);
    assert(direction(cluster,{.grace=true})==Side::up);
    assert(direction(cluster,{Side::down,Side::up})==Side::down);
    assert(direction(cluster,{.beam=Side::up,.role=Side::down})==Side::up);
    assert(tip(-12,Side::up,1)==0 && tip(12,Side::down,2)==0);
    assert(tip(4,Side::up,0)==2048+3328 && tip(8,Side::up,0)==4096+2560);
    assert(tip(0,Side::down,3)==-4096 && tip(0,Side::up,0,100)==512);
    // SPEC-033-R-40, R-41, R-45, R-46
    Interval obstacles[]={{5,8},{-4,3}};
    assert(rest(2,Side::automatic,{-1,1},obstacles)==2);
    assert(rest(0,Side::up,{-1,1},obstacles)==10);
    assert(rest(0,Side::down,{-1,1},obstacles)==-6);
    assert(rest(0,Side::down,{-1,1},obstacles,3)==3);
    assert(a.heads[0].space==9 && a.heads[2].space==7 && a.heads[1].space==5);
    assert(b.heads[1].space==5 && b.heads[2].space==7 && b.heads[0].space==9);
    Head dense[6]{};
    assert(shape(dense,Side::up,Side::up,100,0).heads[5].column==1);
    // SPEC-033-R-31, R-32, R-34, R-35
    Beat first{3}, next{3,true};
    assert(joined(first,next)==0);
    next.mode=Mode::join;
    assert(joined(first,next)==3);
    next.tupletBreak=true;
    assert(joined(first,next)==0);
    assert(joined(first,{3,false,false,4})==1);
    assert(joined(first,{3,true,false,0,Mode::split,3})==2);
    int repeated[]={0,2,0,2}, peak[]={1,5,3}, rising[]={0,2,6};
    assert(slant(repeated,Side::up,3000)==0 && slant(peak,Side::up,3000)==0);
    assert(slant(rising,Side::up,3000)==-1024 && slant(rising,Side::up,800)==-400);
    // SPEC-033-R-61, R-63, R-80
    Side stems[]={Side::down,Side::up};
    assert(tupletSide(stems,Side::automatic)==Side::up);
    assert(tupletSide(stems,Side::down)==Side::down);
    auto t=beamed(20,2021,3000,3300,600);
    assert(t.centreTwice==2041 && t.gapLeftTwice==1031 && t.endY-t.startY==300);
    auto anchors=articulation({100,200},{900,500},Side::up,610);
    assert(anchors.beamed && anchors.stem.y==610 && anchors.head.x==100);
}
