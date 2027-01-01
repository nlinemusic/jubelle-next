#include "mix.h"
#include <cassert>
#include <limits>
using namespace jubelle::mix;
int main() {
    for (int i=-900; i<=120; ++i)
        assert(std::abs(20*std::log10(level(i/10.0))-i/10.0)<1e-9);
    assert(level(-INFINITY)==0 && level(-100)==level(-90) && level(18)==level(12));
    for (int i=-1000; i<=1000; ++i) {
        auto p = i/1000.0;
        auto [a,b] = targets({0,0,p,true}).output;
        assert(std::abs(a*a+b*b-1)<1e-12);
        auto [x,y] = targets({0,0,p,false}).output;
        assert(std::max(x,y)==1 && std::min(x,y)>=0);
    }
    assert(ensemble(0)==1 && ensemble(4)==0.5 && ensemble(26)==ensemble(200));
    Strip s;
    s.set(targets({30,-INFINITY}));
    auto taps = s.process({1,1});
    assert(taps.pre.left==float(linear(24)) && taps.post.left==0);
    s.set(targets({}));
    for (int i=1; i<=480; ++i) {
        s.set(targets({0,0,0,false,true}),480);
        auto v = s.process({1,1});
        assert(v.post.right==float((480-i)/480.0) && v.pre.left==v.post.right);
    }
    s.set(targets({0,0,0,false,false,false}));
    assert(s.process({1,1}).pre.left==0);
    Limiter l;
    assert(!l.prepare(0) && !l.prepare(384001));
    for (auto rate : {44100u,48000u,96000u,384000u}) {
        assert(l.prepare(rate));
        auto n = (rate+199)/200;
        assert(l.latency()==n);
        for (unsigned i=0; i<2*n; ++i) {
            auto out = l.process({0.25f,-0.5f});
            assert(out.right==(i<n ? 0.f : -0.5f));
        }
        for (unsigned i=0; i<=n; ++i) {
            auto v = l.process(i==0 ? Pair{4,-2} : Pair{});
            if (i==n) assert(v.left==Limiter::ceiling && v.right==-v.left/2);
        }
        for (unsigned i=0; i<rate/10; ++i) (void)l.process({});
        assert(l.reduction()==0);
        (void)l.process({NAN,INFINITY});
        assert(l.rejected()==2);
        double prev = 0;
        for (unsigned i=0; i<rate; ++i) {
            float a = i<rate/4 ? 8.f : 1.f;
            auto out = l.process({a,-a});
            assert(std::abs(out.left)<=Limiter::ceiling && out.right==-out.left);
            assert(std::abs(l.reduction()-prev)<=1.001/n);
            prev = l.reduction();
        }
        assert(l.reduction()<0.11);
    }
    Master m;
    assert(m.prepare(48000,ensemble(4)));
    const Pair band[] = {{2,0.25f},{2,0.75f}};
    for (int i=0; i<1000; ++i) (void)m.process(band);
    assert(m.l.clips==1000 && m.r.rms()==0.5 && m.stats().reduction()>0.5);
    assert(m.prepare(48000,1));
    assert(m.stats().reduction()==0 && m.l.clips==0);
    for (int i=0; i<240; ++i) assert(m.process({}).left==0);
}
