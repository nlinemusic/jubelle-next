#include "quantum.h"
#include <cassert>
#include <cstdlib>
#include <new>

using namespace jubelle::mix;
static thread_local bool realtime{};
void* operator new(std::size_t n) {
    if (realtime) std::abort();
    if (auto p = std::malloc(n ? n : 1)) return p;
    throw std::bad_alloc{};
}
void operator delete(void* p) noexcept {
    if (realtime) std::abort();
    std::free(p);
}
void operator delete(void* p,std::size_t) noexcept { ::operator delete(p); }
void* operator new[](std::size_t n) { return ::operator new(n); }
void operator delete[](void* p) noexcept { ::operator delete(p); }
void operator delete[](void* p,std::size_t) noexcept { ::operator delete(p); }

static std::uint64_t now() noexcept {
    static std::uint64_t t{};
    assert(jubelle::audio::environmentMatches(true));
    return t+=50000;
}
struct Probe {
    float value{};
    void start(Frame) noexcept { value=0; }
    void release() noexcept { value=0; }
    void event(unsigned token) noexcept { value=value*10+float(token); }
    Pair sample() noexcept { return {value,-value}; }
};
constexpr Stamp timeline[]={{-2,1},{0,3},{0,2},{62,4},{65,5},{66,6}};
using Output = std::array<Pair,8192>;
Output run(unsigned size) {
    Quantum<8> q;
    Probe source;
    const Stamp bad[]={{3,1},{2,2}};
    assert(!q.prepare(48000,bad) && q.prepare(48000,timeline));
    assert(!q.send({Action::play,1,0,0}));
    assert(q.send({Action::play,2,0,4}));
    assert(q.send({Action::play,3,-2,66,true}));
    Output out{};
    for (unsigned i=0; i<out.size();) {
        unsigned n=std::min(size ? size : 1u+(i*31u)%511u,unsigned(out.size())-i);
        realtime=true;
        q.process(std::span(out).subspan(i,n),source,i==0,now);
        realtime=false;
        i+=n;
    }
    Report r;
    assert(q.poll(r) && r.underruns==1 && r.serial==3 && r.running);
    if (size==1) assert(r.late==1 && r.maxLoad==2.4);
    while (q.poll(r)) {}
    Pair more[128]{};
    assert(q.send({Action::lost,4}) && q.send({Action::play,5,-1,1}));
    q.process(more,source,false,now);
    assert(q.poll(r) && r.lost && r.serial==4 && !r.running && more[127].left==0);
    if (size==1) assert(r.dropped==8192-8);
    return out;
}
int main() {
    const auto reference=run(8192);
    for (unsigned i=0; i<reference.size(); ++i) {
        auto j=i%68;
        assert(reference[i].left==(j<2 ? 1 : j<64 ? 132 : j<67 ? 1324 : 13245));
    }
    for (auto n : {0u,1u,63u,64u,65u,256u,441u,480u,4096u}) {
        auto out=run(n);
        for (unsigned i=0; i<out.size(); ++i)
            assert(out[i].left==reference[i].left && out[i].right==reference[i].right);
    }
    Quantum<2> q;
    assert(q.prepare(44100,timeline));
    Probe source;
    Pair a[64]{};
    assert(q.send({Action::play,1,0,2}) && q.send({Action::play,2,0,1}));
    assert(!q.send({Action::stop,3}));
    q.process(a,source,false,now);
    assert(a[0].left==32 && a[1].left==0);
    assert(q.send({Action::play,4,0,100}));
    q.process(a,source,false,now);
    assert(a[0].left==0 && a[1].left==32);
    assert(q.send({Action::stop,5}));
    q.process(a,source,false,now);
    assert(a[1].left==0);

    // One short host read leaves 63 old frames. Seek starts exactly
    // at the next render boundary, including events at the landing.
    Quantum<8> seek;
    assert(seek.prepare(48000,timeline));
    assert(seek.send({Action::play,1,-2,100}));
    auto one=std::span(a).first(1);
    seek.process(one,source,false,now);
    Report report;
    assert(seek.poll(report) && report.buffered==63);
    assert(seek.send({Action::play,2,62,200}));
    seek.process(a,source,false,now);
    assert(a[62].left==132 && a[63].left==4);
    assert(seek.poll(report) && report.serial==2 && report.buffered==63);
    assert(seek.send({Action::lost,3}));
    seek.process(one,source,false,now);
    assert(seek.send({Action::play,4,0,2}));
    seek.process(a,source,false,now);
    assert(a[61].left!=0 && a[62].left==0 && a[63].left==0);
    assert(seek.poll(report) && seek.poll(report) && report.lost && report.serial==3);
    Quantum<8> player;
    assert(player.prepare(48000,timeline));
    assert(player.send({Action::play,1,-2,66,true}));
    player.process(a,source,false,now);
    assert(player.send({Action::pause,2}));
    player.process(a,source,false,now);
    for(auto x:a) assert(x.left==0);
    assert(player.poll(report) && player.poll(report) && report.paused && report.head==62);
    assert(player.send({Action::resume,3}));
    player.process(a,source,false,now);
    for(unsigned i=0;i<64;++i) assert(a[i].left==reference[64+i].left);
    assert(player.poll(report) && !report.paused && report.serial==3);
    assert(player.send({Action::pause,4}));
    player.process(a,source,false,now);
    assert(player.send({Action::lost,5}));
    player.process(a,source,false,now);
    assert(player.poll(report) && player.poll(report) && report.lost && !report.paused);
}
