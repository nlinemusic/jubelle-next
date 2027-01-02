// Offline fixture only. Read four mono test stems as native float frames.
#include "router.h"
#include <cassert>
#include <cstdio>
using namespace jubelle::mix;
int main() {
    Channel channels[4]{};
    Route routes[4]{};
    for(unsigned i=0;i<4;++i){
        channels[i].controls={0,0,i==2 ? -0.35 : i==3 ? 0.35 : 0,true};
        routes[i]={i,4};
    }
    Router router;
    Master master;
    assert(router.prepare({1,1},48000,channels,routes).error==Error::none);
    assert(master.prepare(48000,1));
    unsigned skip=master.stats().latency();
    auto emit=[&](float* values){
        Pair inputs[4]{};
        for(unsigned i=0;i<4;++i) inputs[i]={values[i],values[i]};
        auto bus=router.process(inputs);
        auto sample=master.process({&bus,1});
        if(skip) { --skip; return; }
        float stereo[]{sample.left,sample.right};
        if(std::fwrite(stereo,sizeof(float),2,stdout)!=2) std::abort();
    };
    float row[4]{};
    while(std::fread(row,sizeof(row),1,stdin)) emit(row);
    float silence[4]{};
    for(unsigned i=0;i<master.stats().latency();++i) emit(silence);
    return std::ferror(stdin) || std::fflush(stdout);
}
