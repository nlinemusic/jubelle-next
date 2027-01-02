// Original offline test fixture. No score editor or hardware required.
#include "passes.h"
#include "dynamics.h"
#include "router.h"
#include <cassert>
#include <fstream>
#include <numbers>

using namespace jubelle::perform::clock;
using namespace jubelle::mix;
using Q=jubelle::core::Rational;
constexpr auto id=jubelle::core::Id::from_value;
constexpr int rate=48000;
struct Written {
    unsigned part,bar,slot,length;
    int key;
    Mark mark;
};
struct Event {
    unsigned part;
    Tick begin,end;
    int key,initial,target;
    Mark mark;
};

std::vector<Event> plan(std::span<const Written> score,std::span<const unsigned> masks) {
    const auto one=Q::integer(1);
    PlayedRange section[]{{id(1),{},one},{id(2),{},one}};
    PlayedBar bars[6]{};
    Pass scratch[4]{};
    auto order=expand_section(resolve_passes(3,true,{},{},scratch),section,{},bars);
    assert(order.failure==Failure::none && order.bars.size()==6);
    Segment storage[6]{};
    Timeline line(storage);
    for(unsigned i=0;i<6;++i)
        assert(line.append({i,{}},one,Q::integer(120))==Failure::none);
    std::vector<Event> result;
    for(unsigned i=0;i<6;++i) {
        auto bar=bars[i];
        for(auto n:score) {
            if(n.bar!=bar.range.bar.value() || !(masks[n.part]&(1u<<(bar.pass-1)))) continue;
            auto offset=Q::make(n.slot,8).value();
            auto length=Q::make(n.length,8).value();
            auto w=note_window(line,{{},Failure::none},bar.range,{i,offset},length).value();
            auto instrument=id(10+n.part);
            DynamicMark marks[]{{{},instrument,id(50),0,Dynamic::p},
                                 {one,instrument,id(50),0,Dynamic::f}};
            int p=dynamics(marks,{},instrument,id(50),1)->level;
            int f=dynamics(marks,one,instrument,id(50),1)->level;
            Hairpin hp{{},one,n.bar==1?p:f,n.bar==1?f:p};
            int level=hp.level(offset).value();
            MarkSettings mark{n.mark};
            auto style=resolve_marks({&mark,1},level).value();
            auto stop=sounding_end(w,w.start,style,false,w.end);
            assert(stop.failure==Failure::none);
            auto elapsed=Q::make(stop.time-w.start,2*frequency).value();
            auto last=hp.level(offset.add(elapsed).value()).value();
            const int accent=style.addition ? style.addition->value : 0;
            result.push_back({n.part,frame(w.start,rate).value(),frame(stop.time,rate).value(),
                              n.key,level+accent,last+accent,n.mark});
        }
    }
    return result;
}

// Render a half-open interval. Restore phase and expression at the
// requested position. Fade both ends of the selection independently.
std::vector<Pair> render(std::span<const Event> events,Tick from,Tick to) {
    assert(0<=from && from<to && to<=12*rate);
    Channel channels[3]{};
    Route routes[3]{{0,3},{1,3},{2,3}};
    channels[0].controls.pan=-.6;
    channels[1].controls.pan=.6;
    Router router;
    Master master;
    assert(router.prepare({1,1},rate,channels,routes).error==Error::none);
    assert(master.prepare(rate,1));
    std::vector<Pair> out;
    out.reserve(std::size_t(to-from));
    constexpr Tick block=256;
    auto pending=events;
    for(Tick cursor=from;cursor<to;cursor+=block){
        std::array<Pair,3> inputs[block]{};
        Tick limit=std::min(cursor+block,to);
        // Each bar is a contiguous group. Skip completed prefixes.
        while(!pending.empty() && pending.front().end<=cursor) pending=pending.subspan(1);
        for(auto n:pending){
            if(n.begin/96000>(limit-1)/96000) break;
            Tick first=std::max(n.begin,cursor),end=std::min(limit,n.end);
            if(first>=end) continue;
            double step=2*std::numbers::pi*440*std::exp2((n.key-69)/12.)/rate;
            double slope=(n.target-n.initial)/double(n.end-n.begin);
            for(auto t=first;t<end;++t){
                double pos=double(t-n.begin);
                double env=std::min(1.,double(std::min({t-n.begin,n.end-1-t,t-from,to-1-t}))/240);
                double phase=step*pos;
                float x=float(.08*env*std::pow(10.,(n.initial+slope*pos)/2000.)*
                              (std::sin(phase)+.2*std::sin(2*phase)));
                auto& sample=inputs[t-cursor][n.part];
                sample.left+=x;
                sample.right+=x;
            }
        }
        for(Tick t=cursor;t<limit;++t){
            auto mixed=router.process(inputs[t-cursor]);
            auto value=master.process({&mixed,1});
            if(t-from>=master.stats().latency()) out.push_back(value);
        }
    }
    for(unsigned i=0;i<master.stats().latency();++i){
        auto value=master.process({});
        if(to-from+i>=master.stats().latency()) out.push_back(value);
    }
    assert(out.size()==std::size_t(to-from));
    assert(master.l.clips==0 && master.r.clips==0);
    return out;
}

int main(int argc,char** argv){
    constexpr auto shortNote=Mark::staccato, longNote=Mark::tenuto, hit=Mark::accent;
    Written score[]={{0,1,0,3,69,longNote},{0,1,3,1,72,shortNote},{0,1,4,4,76,hit},
        {0,2,0,2,74,hit},{0,2,3,1,72,shortNote},{0,2,4,4,69,longNote},
        {1,1,0,4,53,longNote},{1,1,4,2,57,hit},{1,1,7,1,60,shortNote},
        {1,2,0,3,58,hit},{1,2,3,1,55,shortNote},{1,2,4,4,53,longNote},
        {2,1,0,2,38,hit},{2,1,2,2,45,shortNote},{2,1,4,2,41,hit},{2,1,6,2,40,shortNote},
        {2,2,0,2,43,hit},{2,2,2,2,46,shortNote},{2,2,4,2,45,hit},{2,2,6,2,37,shortNote}};
    unsigned masks[]{5,6,7};
    auto events=plan(score,masks);
    assert(events.size()==48);
    assert(events[0].initial<events[0].target && events[1].end-events[1].begin<12000);
    for(auto& n:events) {
        auto pass=unsigned(n.begin/(4*rate));
        assert(pass<3 && (masks[n.part]&(1u<<pass)));
    }
    auto full=render(events,0,12*rate);
    auto cut=render(events,rate/4,rate*5);
    assert(cut.front().left==0 && cut.back().right==0);
    for(std::size_t i=240;i+240<cut.size();++i)
        assert(cut[i].left==full[i+rate/4].left && cut[i].right==full[i+rate/4].right);
    assert(render(events,5,6).size()==1);
    for(int pass=0;pass<3;++pass){
        Meter l,r;
        for(int i=0;i<4*rate;++i){
            auto v=full[std::size_t(pass*4*rate+i)];
            l.observe(v.left);r.observe(v.right);
        }
        assert(l.rms()>0 && r.rms()>0 && !l.clips && !r.clips);
        if(pass==0) assert(l.rms()>r.rms());
        if(pass==1) assert(l.rms()<r.rms());
    }
    if(argc==2){
        std::ofstream file(argv[1],std::ios::binary);
        for(auto x:full) for(float v:{x.left,x.right}){
            auto s=std::uint16_t(std::lround(v*32767));
            file.put(char(s&255)).put(char(s>>8));
        }
        std::ofstream records(std::string(argv[1])+".events");
        for(auto n:events)
            records<<n.part<<' '<<n.begin<<' '<<n.end<<' '<<n.key<<' '
                   <<velocity(n.initial)<<' '<<velocity(n.target)<<' '<<int(n.mark)<<'\n';
        records.close();
        assert(records);
        file.close();
        assert(file);
    }
}
