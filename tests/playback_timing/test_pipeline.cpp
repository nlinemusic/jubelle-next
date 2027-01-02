#include "passes.h"
#include "projection.h"
#include "dynamics.h"
#include "quantum.h"
#include "router.h"
#include <cassert>
#include <iostream>

using namespace jubelle::perform::clock;
using namespace jubelle::mix;
using Q = jubelle::core::Rational;
constexpr auto id = jubelle::core::Id::from_value;
constexpr unsigned hz = 48000;
constexpr auto ok = Failure::none;

// PLY-184 prototype. One section with two tied eighths per part.
// A bit per local traversal, never per occurrence or per audio channel.
using Choices = std::array<unsigned,6>;
std::vector<Stamp> build(Choices choices) {
    const auto eighth = *Q::make(1,8);
    PlayedRange body[]{{id(1),{},eighth},{id(2),{},eighth}};
    Pass scratch[4]{};
    PlayedBar bars[6]{};
    auto order = expand_section(resolve_passes(3,true,{},{},scratch),body,{},bars);
    assert(order.failure==ok && order.bars.size()==6);
    Segment rows[6]{};
    Timeline timeline(rows);
    WrittenSegment marks[]{{body[0],Q::integer(120)},{body[1],Q::integer(120)}};
    PrintedTempo tempo;
    assert(tempo.bind(marks)==ok);
    for (auto bar:bars) assert(timeline.append_visit(bar.range,tempo)==ok);
    std::vector<Stamp> stamps;
    for (unsigned part=0;part<choices.size();++part) {
        const auto instrument=id(20+part);
        Tone a[]{{id(30),{60,0},id(31)}}, b[]{{id(31),{60,0}}};
        WrittenEvent first[]{{id(3),id(4),{},eighth,a}}, last[]{{id(5),id(4),{},eighth,b}};
        std::span<const WrittenEvent> events[]{first,last};
        SourceBar sources[2]{};
        assert(resolve_sources({},sources)==ok);
        StaffVisit visits[6]{};
        for (unsigned i=0;i<6;++i)
            visits[i]={bars[i].range,i%2,bars[i].pass,instrument};
        Chord chords[6]{};
        auto written=project(visits,sources,events,chords);
        assert(written.failure==ok && written.chords.size()==6);
        auto end=std::remove_if(chords,chords+6,[&](const Chord& c){
            return !(choices[part] & (1u<<(bars[c.beat.visit].pass-1)));
        });
        ChainNote notes[6]{};
        std::size_t ends[6]{};
        auto chains=assemble(timeline,{{},ok},{chords,end},notes,ends);
        assert(chains.failure==ok && chains.notes.size()==2*chains.attacks);
        for (auto& n:chains.notes) if (!n.continuation) {
            assert(n.next);
            stamps.push_back({frame(n.window.start,hz).value(),part+6});
            stamps.push_back({frame(n.window.end,hz).value(),part});
        }
    }
    std::sort(stamps.begin(),stamps.end(),[](Stamp a,Stamp b){
        return std::tie(a.frame,a.token)<std::tie(b.frame,b.token);
    });
    return stamps;
}

// Constant test signals carry independent binary weights for decoding.
// All musical decisions and graph preparation happen before process().
struct Probe {
    Router router;
    Master master;
    std::array<Pair,7> inputs{};
    float weights[6]{};
    explicit Probe(double gain) {
        Channel channels[7]{};
        Route routes[7]{};
        for (unsigned i=0;i<6;++i) {
            DynamicMark mark[]{{{},id(i+20),id(8),0,Dynamic::f}};
            auto levelAtStart=dynamics(mark,{},id(i+20),id(8),1);
            assert(levelAtStart && levelAtStart->level==400);
            weights[i]=float((1u<<i)*linear(levelAtStart->level/100.0)/128);
            channels[i].controls={0,-4,i<4 ? -1.0 : 1.0,true};
            routes[i]={i,6};
        }
        routes[6]={6,7};
        assert(router.prepare({1,0},hz,channels,routes).error==Error::none);
        assert(master.prepare(hz,gain));
    }
    void release() noexcept { inputs={}; }
    void start(Frame) noexcept { release(); }
    void event(unsigned token) noexcept {
        const float value=token<6 ? 0 : weights[token-6];
        inputs[token%6]={value,value};
    }
    Pair sample() noexcept {
        auto bus=router.process(inputs);
        return master.process({&bus,1});
    }
};
std::uint64_t clockNs() noexcept { return 0; }
void verify(Choices choices,unsigned block,double gain=1) {
    auto stamps=build(choices);
    Probe probe(gain);
    Quantum<8> q;
    assert(q.prepare(hz,stamps) && q.send({Action::play,1,0,72000}));
    const unsigned delay=probe.master.stats().latency();
    std::vector<Pair> out(72000+delay+1);
    for (auto data=std::span(out);!data.empty();) {
        auto slice=data.first(std::min<std::size_t>(data.size(),block));
        q.process(slice,probe,false,clockNs);
        data=data.subspan(slice.size());
    }
    for (unsigned i=0;i<out.size();++i) {
        auto [l,r]=out[i];
        assert(std::abs(l)<=Limiter::ceiling && std::abs(r)<=Limiter::ceiling);
        if (i<delay || i==72000+delay) { assert(!l && !r); continue; }
        unsigned pass=(i-delay)/24000;
        unsigned mask=0;
        for (unsigned j=0;j<6;++j) if (choices[j]&(1u<<pass)) mask|=1u<<j;
        if (gain==1) {
            assert(std::abs(l-float(mask&15)/128)<1e-6);
            assert(std::abs(r-float(mask&48)/128)<1e-6);
        } else assert(std::abs(r-Limiter::ceiling)<1e-6);
    }
}
int main() {
    for (unsigned block:{1u,63u,64u,257u,8192u})
        verify({1,2,4,5,7,7},block);
    for (unsigned mask=1;mask<=7;++mask) verify({1,mask,4,5,7,7},127);
    verify({1,5,4,5,7,7},511,4);
    std::cout<<"13 playback passes through stereo master verified\n";
}
