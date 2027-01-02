#include "router.h"
#include <cassert>
using namespace jubelle::mix;

// SPEC-070-R-08, R-09, R-10, R-11, R-12, R-15 and R-20
void routes() {
    Channel channels[5]{};
    channels[1].solo=true;
    const Route edges[]={{0,1},{1,3},{2,3},{3,5},{1,4,Tap::post}};
    Router r;
    assert(r.prepare({2,1},48000,channels,edges).error==Error::none);
    assert(r.audible(0) && r.audible(1) && !r.audible(2) && r.audible(3) && !r.audible(4));
    const Pair inputs[]={{1,2},{},{9,9},{},{}};
    assert(r.process(inputs).left==1);
    Route cycle[]={{0,1},{1,3},{3,2},{2,1,Tap::pre,-INFINITY},{3,5,Tap::post}};
    auto v=r.prepare({2,2},48000,channels,cycle);
    assert(v.error==Error::feedback && v.cycle.size()==4 && v.cycle.front()==v.cycle.back());
    assert(r.process(inputs).right==2);
    Route bad[]={{5,1}};
    assert(r.prepare({2,2},48000,channels,bad).error==Error::invalid);
    Route dup[]={{0,1},{0,2}};
    assert(r.prepare({2,2},48000,channels,dup).error==Error::duplicateOutput);
    assert(r.prepare({2,2},48000,channels,edges).error==Error::none);
    for (auto rev : {Revision{2,1},Revision{2,2},Revision{1,999}})
        assert(r.prepare(rev,48000,channels,edges).error==Error::stale);
}

// SPEC-070-R-16, R-17, R-19, R-49, R-50
void sends() {
    Router r;
    Channel ch[3]{};
    ch[0].controls.fader=-INFINITY;
    ch[0].latency=3;
    const Route edges[]={{0,2,Tap::pre},{0,2,Tap::post},{1,2},{2,3}};
    assert(r.prepare({1,0},48000,ch,edges).error==Error::none);
    assert(r.latency()==3);
    Pair inputs[]={{},{1,1},{2,2}};
    assert(r.process(inputs).left==0);
    inputs[1]=inputs[2]={};
    assert(r.process(inputs).left==0 && r.process(inputs).left==0);
    inputs[0]={2,3};
    const auto x=r.process(inputs);
    assert(x.left==5 && x.right==6);
    assert(!r.adjustSend(2,0) && !r.adjustSend(4,0) && r.adjustSend(0,0));
    for (int i=1; i<=480; ++i) assert(r.process(inputs).left==float((480-i)/240.0));
    ch[0].latency=48001;
    assert(r.prepare({1,1},48000,ch,edges).error==Error::delayLimit);
    ch[0].latency=0;
    ch[0].controls.muted=true;
    assert(r.prepare({1,1},48000,ch,edges).error==Error::none);
    assert(r.process(inputs).right==0);
}

// Compare all directed graphs on four channels with independent reachability.
// Includes disconnected loops, multiple loops, and self sends at zero gain.
void exhaustive() {
    constexpr unsigned n=4;
    Channel ch[n]{};
    for (unsigned mask=0; mask<65536; ++mask) {
        bool path[n][n]{};
        std::vector<Route> edges;
        for (unsigned i=0; i<n; ++i)
            for (unsigned j=0; j<n; ++j)
                if (mask & (1u<<(i*n+j))) {
                    path[i][j]=true;
                    edges.push_back({i,j,Tap::pre,-INFINITY});
                }
        for (unsigned k=0; k<n; ++k)
            for (unsigned i=0; i<n; ++i)
                for (unsigned j=0; j<n; ++j)
                    if (path[i][k] && path[k][j]) path[i][j]=true;
        bool loop=false;
        for (unsigned i=0; i<n; ++i) loop |= path[i][i];
        Router r;
        auto v=r.prepare({1,0},48000,ch,edges);
        if (loop) {
            assert(v.error==Error::feedback && r.sequence().empty());
            assert(v.cycle.size()>=2 && v.cycle.front()==v.cycle.back());
            for (std::size_t i=1; i<v.cycle.size(); ++i)
                assert(mask & (1u<<(v.cycle[i-1]*n+v.cycle[i])));
        } else {
            assert(v.error==Error::none && r.sequence().size()==n+1);
            std::size_t index[n+1]{};
            for (std::size_t i=0; i<=n; ++i) index[r.sequence()[i]]=i;
            for (auto e:edges) assert(index[e.from]<index[e.to]);
            if (!mask) for (unsigned i=0; i<=n; ++i) assert(index[i]==i);
        }
    }
}
int main() { routes(); sends(); exhaustive();
    {
        Channel channels[96]{};
        Pair signals[96]{};
        Route edges[96]{};
        for (unsigned i=0;i<96;++i) {
            edges[i]={i,i<18 ? 96u : 95u};
            signals[i]={1,-1};
        }
        edges[95]={95,94};
        Router graph;
        assert(graph.prepare({1,1},48000,channels,edges).error==Error::feedback);
        assert(graph.prepare({1,2},48000,channels,std::span(edges).first(95)).error==Error::none);
        assert(graph.sequence().size()==97);
        for (int i=0;i<4096;++i) {
            auto sample=graph.process(signals);
            assert(sample.left==18 && sample.right==-18);
        }
    }
}
