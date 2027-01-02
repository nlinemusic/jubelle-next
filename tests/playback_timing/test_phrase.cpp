#include "phrase.h"
#include <cassert>
using namespace jubelle::perform::clock;
using Q=jubelle::core::Rational;
int main(){
    const auto id=jubelle::core::Id::from_value;
    const auto one=Q::integer(1),quarter=*Q::make(1,4),rate=Q::integer(120);
    TempoStep steps[128]{};
    Segment data[256]{};
    Timeline line(data);
    for (unsigned i=0;i<2;++i){
        Ramp r{one,i?Q::integer(80):rate,i?rate:Q::integer(80)};
        auto clip=index_ramp(0,r,{},one,steps);
        assert(line.append_ramp({i,{}},clip)==Failure::none);
    }
    WaitIndex plain{{},Failure::none};
    Tick at=line.times({0,quarter},plain)->bare;
    Wait wait{0,at,extra_hold(at,default_factor(Fermata::normal)).time,0};
    Boundary point{};
    auto waits=index_waits({&wait,1},{&point,1});
    const auto ornament=id(12);
    PhraseInput n{id(1),{id(4),{},one},{0,{}},quarter,Beat{0,quarter},{},0,{&ornament,1}};
    SlurSpan slur{id(1),n.at,*n.next_in_voice};
    GraceContext context{0,rate,Placement::on};
    auto play=[&](WaitIndex w){return phrase(line,w,n,{&slur,1},context,{},{}).value();};
    auto root=play(waits);
    assert(root.connected && root.principal.end>at && root.deferred.front()==ornament);
    assert(play(plain).principal.end==at);
    n.voice=id(2);
    assert(!play(plain).connected && play(plain).principal.end<at);
    n.voice=id(1);
    GraceSlice slices[2]{};
    Q values[]{*Q::make(1,32),*Q::make(1,32)};
    for(auto mode:{Placement::on,Placement::before,Placement::after}){
        context.placement=mode;
        auto p=phrase(line,plain,n,{&slur,1},context,values,slices);
        assert(p && p->principal.end<=at && p->principal.start<p->principal.end);
        if(mode==Placement::on)assert(p->principal.start>0);
        if(mode==Placement::after)assert(p->principal.end<at);
        if(mode==Placement::before)assert(slices[0].shift<0);
    }
    n.at=slur.last;
    n.next_in_voice.reset();
    assert(!play(plain).connected);
    assert(!cursor(line,plain,239,240,48000,0,48000,true));
    assert(!cursor(line,plain,48240,240,48000,0,48000,false));
    assert(cursor(line,plain,48240,240,48000,0,48000,true)==Beat{});
    auto mid=frame(at+wait.hold/2,48000).value();
    assert(cursor(line,waits,mid,0,48000,0,96000,false)==slur.last);
}
