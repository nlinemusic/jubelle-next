// Synthetic callback and routing workloads. No instrument or device data.
#include "quantum.h"
#include "router.h"
#include <cassert>
#include <chrono>
#include <ctime>
#include <iostream>
#include <thread>

using namespace jubelle::mix;
using Clock=std::chrono::steady_clock;

static std::uint64_t probe() noexcept {
    return static_cast<std::uint64_t>(std::chrono::duration_cast<std::chrono::nanoseconds>(
        Clock::now().time_since_epoch()).count());
}

template<unsigned Players>
struct Source {
    std::array<Pair,Players> input{};
    Master master;
    Router router;
    unsigned events{};
    Source() {
        std::array<Channel,Players> channels{};
        std::array<Route,Players> edges{};
        for (unsigned i=0; i<Players; ++i) {
            channels[i].controls.pan=2.0*i/(Players-1)-1;
            edges[i]={i,Players};
        }
        assert(router.prepare({1,1},48000,channels,edges).error==Error::none);
        assert(master.prepare(48000,ensemble(Players)));
    }
    void start(Frame) noexcept { input.fill({}); }
    void event(unsigned token) noexcept {
        ++events;
        input[token]={0.5f,-0.25f};
    }
    void release() noexcept { input.fill({}); }
    Pair sample() noexcept {
        auto combined=router.process(input);
        input.fill({});
        return master.process(std::span(&combined,1));
    }
};

// SPEC-070-R-04, R-05, R-06, R-07, R-50, R-57, R-58, R-63, R-66.
// Each synthetic bar occupies 1024 frames. Include an empty tail for latency.
template<unsigned Players,unsigned Bars>
void compare() {
    constexpr unsigned frames=Bars*1024+512;
    std::vector<Stamp> plan;
    plan.reserve(Players*Bars*4);
    for (unsigned bar=0; bar<Bars; ++bar)
        for (unsigned offset : {0u,63u,256u,767u})
            for (unsigned player=0; player<Players; ++player)
                plan.push_back({Frame(bar*1024+offset),player});
    std::vector<Pair> reference(frames);
    for (unsigned run=0; run<3; ++run) {
        Quantum<16> stream;
        Source<Players> source;
        assert(stream.prepare(48000,plan));
        assert(stream.send({Action::play,1,0,frames}));
        constexpr std::array<unsigned,8> sizes{1,63,64,65,441,480,256,4096};
        std::array<Pair,4096> buffer{};
        const auto begin=Clock::now();
        const auto cpu=std::clock();
        unsigned pos=0,block=0;
        Report stats;
        while (pos<frames) {
            const auto want=run==0 ? 4096u : run==1 ? sizes[block%sizes.size()] : 256u;
            const auto count=std::min(frames-pos,want);
            stream.process(std::span(buffer).first(count),source,false,probe);
            assert(stream.poll(stats));
            for (unsigned i=0; i<count; ++i) {
                if (!run) reference[pos+i]=buffer[i];
                else assert(buffer[i].left==reference[pos+i].left &&
                            buffer[i].right==reference[pos+i].right);
            }
            pos+=count;
            ++block;
        }
        const double elapsed=std::chrono::duration<double>(Clock::now()-begin).count();
        const auto used=std::clock()-cpu;
        assert(stats.head==frames && !stats.running && !stats.dropped && !stats.underruns);
        assert(source.events==plan.size() && stats.calls==block);
        const auto latency=source.master.stats().latency();
        assert(latency==240 && reference[latency].left>0 && reference[latency].right<0);
        for (unsigned i=0; i<latency; ++i) assert(reference[i].left==0);
        std::cout<<Players<<','<<Bars<<','<<run<<','<<frames<<','<<plan.size()<<','
                 <<block<<','<<elapsed<<','<<double(used)/CLOCKS_PER_SEC<<','
                 <<stats.late<<','<<stats.maxLoad<<','<<stats.meanLoad<<','<<latency<<'\n';
    }
}

// Separate producer stress. Only the synthetic worker retries on full.
// The consumer takes one item per poll and checks every field in order.
void handover() {
    constexpr unsigned count=250000;
    jubelle::audio::Ring<Stamp,32> queue;
    std::thread worker([&] {
        for (unsigned i=0; i<count; ++i)
            while (!queue.push({Frame(i)*7,i})) std::this_thread::yield();
    });
    for (unsigned i=0; i<count;) {
        Stamp s{};
        if (queue.pop(s)) {
            assert(s.token==i && s.frame==Frame(i)*7);
            ++i;
        } else std::this_thread::yield();
    }
    worker.join();
}

int main() {
    handover();
    std::cout<<"players,bars,pattern,frames,events,calls,wall_s,cpu_s,late,max_load,mean_load,latency_frames\n";
    compare<18,200>();
    compare<40,300>();
}
