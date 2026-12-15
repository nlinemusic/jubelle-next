#include "boundary.h"
#include <chrono>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <new>
#include <thread>

#define CHECK(...) do { if (!(__VA_ARGS__)) { std::fprintf(stderr,"failure line %d\n",__LINE__); std::abort(); } } while (false)
thread_local bool trapped{};
thread_local unsigned violations{};
#ifndef AUDIO_TSAN
void* operator new(std::size_t size) {
    if (trapped) ++violations;
    if (auto* p = std::malloc(size ? size : 1)) return p;
    throw std::bad_alloc();
}
void operator delete(void* p) noexcept {
    if (trapped) ++violations;
    std::free(p);
}
void operator delete(void* p,std::size_t) noexcept { ::operator delete(p); }
void* operator new[](std::size_t size) { return ::operator new(size); }
void operator delete[](void* p) noexcept { ::operator delete(p); }
void operator delete[](void* p,std::size_t) noexcept { ::operator delete(p); }

#endif
namespace {
using namespace jubelle::audio;
using S = Stream<>;
unsigned warnings{};
Services services{[]() noexcept -> Tick { CHECK(environmentMatches(true)); return 10; },
                  [](Counts c) noexcept { CHECK(c.late); ++warnings; }};
std::unique_ptr<const S::Block> edit(Tick n) {
    S::Block b{n,{}};
    b.targets.fill(static_cast<float>(n%64)/128.F);
    return std::make_unique<const S::Block>(b);
}
std::unique_ptr<const S::Sample> note(Tick length) {
    S::Sample sample{{},length};
    for (std::size_t i=0; i<128; ++i)
        sample.pcm[i] = sample.pcm[255-i] = static_cast<float>(i)/4096.F;
    return std::make_unique<const S::Sample>(sample);
}
void play(S& s,S::Buffer& b) {
    trapped = true;
    s.render(b,11);
    trapped = false;
    CHECK(!violations);
}

// SPEC-002-R-51 SPEC-002-R-52 SPEC-002-R-54 SPEC-002-R-55 SPEC-002-R-56
// SPEC-002-R-59 SPEC-002-R-61 SPEC-002-R-183 SPEC-002-R-184
void parity() {
#ifndef AUDIO_TSAN
    trapped = true;
    ::operator delete(::operator new(8));
    trapped = false;
    CHECK(violations == 2);
    violations = 0;
#endif
    beginJob();
    S device(services), offline(services);
    S::Buffer a{}, b{};
    float previous{};
    Tick seed = 7;
    for (int i=0; i<10005; ++i) {
        seed = seed*1664525+1013904223;
        for (S* s : {&device,&offline}) {
            s->collect();
            auto p = i<10000 ? edit(seed>>12) : nullptr;
            CHECK(s->publish(p) && !p);
            if (i<10000) {
                auto q = note(1+(seed>>16)%4);
                CHECK(s->launch(q) && !q);
            }
        }
        std::fesetround(FE_DOWNWARD);
        play(device,a);
        CHECK(std::fegetround()==FE_DOWNWARD);
        std::fesetround(FE_TONEAREST);
        play(offline,b);
        CHECK(environmentMatches(false));
        beginJob();
        CHECK(std::memcmp(a.data(),b.data(),sizeof(float)*a.size())==0);
        for (float x : a) {
            // [confirm] SPEC-002-R-56: envelope plus four triangle slopes.
            CHECK(std::abs(x-previous)<=5.F/1024);
            previous=x;
        }
    }
    CHECK(previous==0);
}
// SPEC-002-R-53 SPEC-002-R-57 SPEC-002-R-58 SPEC-002-R-183
void pressure() {
    S s(services);
    S::Buffer out{};
    for (Tick i=0;i<S::capacity;++i) {
        auto p=edit(i);
        auto q=note(6-i);
        CHECK(s.publish(p) && s.launch(q));
    }
    auto p=edit(42);
    auto q=note(1);
    CHECK(s.publish(p));
    p=edit(0);
    CHECK(!s.publish(p) && p && !s.launch(q) && q);
    play(s,out);
    CHECK(!s.collect());
    play(s,out);
    CHECK(s.collect()==S::capacity);
    CHECK(s.publish(p));
    for (int i=0;i<4;++i) play(s,out);
    CHECK(out[127]==4.F*127/4096);
    CHECK(!s.launch(q));
    CHECK(s.collect()==S::capacity+1 && s.launch(q));
    CHECK(s.counts().dropped==2);
    s.stop();
    CHECK(!s.publish(p));
    play(s,out);
    CHECK(out==S::Buffer{});
    CHECK(environmentMatches(false));
}
// SPEC-002-R-60 SPEC-002-R-62
void hostAndCache() {
    S::Host host;
    S s(services,&host);
    S::Block block{3,{}};
    S::Block::Cache cache{1,{1,2,3},{}};
    cache.pcm.fill(.25F);
    std::array<Change,2> history{{{2,false,false,false,false},{3,false,false,false,false}}};
    CHECK(!block.adopt(cache,cache.key,0,{}));
    CHECK(!block.adopt(cache,{1,2,4},0,history));
    for (auto flag : {&Change::region,&Change::setup,&Change::plugins,&Change::unknown}) {
        history[0].*flag=true;
        CHECK(!block.adopt(cache,cache.key,0,history));
        history[0].*flag=false;
    }
    CHECK(block.adopt(cache,cache.key,0,history));
    CHECK(!block.adopt(cache,cache.key,0,{}) && !block.usable);
    CHECK(block.adopt(cache,cache.key,0,history));
    auto p=std::make_unique<const S::Block>(block);
    CHECK(s.publish(p));
    S::Buffer out{};
    s.render(out,9,true);
    CHECK(out.back()==.25F && host.signal==1);
    play(s,out);
    CHECK(out.front()==.25F-.25F/256 && out.back()==0.F);
    S::Packet packet{};
    for(int i=0;i<2;++i) {
        CHECK(host.requests.pop(packet));
        packet.pcm.fill(static_cast<float>(i)*.5F);
        CHECK(host.replies.push(packet));
    }
    play(s,out);
    CHECK(out[0]==.5F && s.counts()==Counts{1,1,1,0});
    s.report(0);
    for(int i=0;i<6;++i) play(s,out);
    s.report(999999999);
    CHECK(warnings==1 && s.counts().misses==7 && s.counts().dropped==8);
    s.report(1000000000);
    CHECK(warnings==2);
}
// SPEC-002-R-53 SPEC-002-R-57 SPEC-002-R-183
#if !JUBELLE_SINGLE_THREAD
void concurrent() {
    S s(services);
    std::atomic<bool> done{};
    std::thread reader([&] {
        S::Buffer out{};
        do { play(s,out); } while (!done.load());
    });
    for (Tick i=0;i<10000;++i) {
        auto p=edit(i);
        auto q=note(3);
        while(!s.publish(p)) s.collect();
        while(!s.launch(q)) s.collect();
    }
    done=true;
    reader.join();
    s.stop();
}
#endif

// SPEC-002-R-56 SPEC-002-R-61 SPEC-002-R-62
void waveform() {
    S live(services), hybrid(services);
    S::Buffer wave{}, a{}, b{};
    for (std::size_t i=1; i+1<wave.size(); ++i) wave[i] = i%2 ? .75F : -.75F;
    S::Block block{1,{}};
    block.live = wave;
    auto p = std::make_unique<const S::Block>(block);
    CHECK(live.publish(p));
    S::Block::Cache cache{1,{1,2,3},wave};
    CHECK(block.adopt(cache,cache.key,0,{}));
    p = std::make_unique<const S::Block>(block);
    CHECK(hybrid.publish(p));
    for (int i=0;i<3;++i) {
        play(live,a);
        play(hybrid,b);
        CHECK(a==wave && b==wave);
    }
    // A naturally discontinuous loop must remain exact on subsequent calls.
    block.revision++;
    block.live.front() = 1.F;
    block.live.back() = -1.F;
    p = std::make_unique<const S::Block>(block);
    CHECK(live.publish(p));
    play(live,a);
    CHECK(a.front()==1.F/256);
    play(live,a);
    CHECK(a==block.live);

    // Equal PCM must yield equal output on both cache entry and expiry.
    cache.revision = block.revision;
    cache.pcm = block.live;
    CHECK(block.adopt(cache,cache.key,4,{}));
    p = std::make_unique<const S::Block>(block);
    CHECK(hybrid.publish(p));
    play(hybrid,b);
    CHECK(b.front()==1.F/256);
    play(hybrid,b);
    CHECK(b==block.live);
    hybrid.collect();
    for (int i=0;i<4;++i) {
        play(live,a);
        play(hybrid,b);
        CHECK(a==b && b==block.live);
    }
    // Now expire into genuinely different live PCM, without a revision change.
    block.live.fill(.5F);
    CHECK(block.adopt(cache,cache.key,9,{}));
    p = std::make_unique<const S::Block>(block);
    CHECK(hybrid.publish(p));
    play(hybrid,b);
    CHECK(b==cache.pcm);
    play(hybrid,b);
    CHECK(b.front()==-1.F+1.5F/256 && b.back()==.5F);
    play(hybrid,b);
    CHECK(b==block.live);
}
// SPEC-002-R-167 short synthetic measurement, no device or load qualification.
void measure() {
    using Clock=std::chrono::steady_clock;
    S s(services);
    S::Buffer out{};
    auto p=edit(5);
    CHECK(s.publish(p));
    for (Tick i=0;i<S::capacity;++i) {
        auto q=note(11000);
        CHECK(s.launch(q));
    }
    auto start=Clock::now();
    for (int i=0;i<10000;++i) {
        play(s,out);
        float peak{};
        CHECK(s.meter(peak) && peak>0);
    }
    double ns=std::chrono::duration<double,std::nano>(Clock::now()-start).count()/10000;
    CHECK(s.counts()==Counts{});
    std::printf("R-167 48k/256, four voices, 10000 calls: mean %.1f ns (%.4f%% period)\n",ns,ns*48000/256/1e7);
}
}
int main() {
    parity();
    pressure();
    hostAndCache();
    waveform();
#if !JUBELLE_SINGLE_THREAD
    concurrent();
#endif
    measure();
}
