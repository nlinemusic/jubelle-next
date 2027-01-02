#include "file.h"
#include "page_dimensions.h"
#include <cassert>
using namespace jubelle::midi;
int main() {
    // SPEC-013-R-109, R-12. Rounding at absolute positions.
    Position exact[]={{1,4},{1,7},{1,3}};
    Position rounded[]={{1,37},{1,7}};
    assert(grid(exact)->ppqn==6720 && !grid(exact)->rounded);
    assert(grid(rounded)->ppqn==960 && grid(rounded)->rounded);
    assert(tick({1,7680},960)==1 && tick({37,37},960)==3840 && !tick({1,0},960));
    for (unsigned d=1; d<=4096; ++d) {
        Position p[]={{1,d}};
        auto result=grid(p);
        unsigned k=1;
        while (k<=34 && (k*3840)%d) ++k;
        assert(result && result->rounded==(k>34) && result->ppqn==(k>34 ? 960 : k*960));
    }
    // SPEC-013-R-110, R-114, R-118
    assert(velocity(Level::mf,false,false)==80 && velocity(Level::f,true,true)==127);
    assert(velocity(Level::pp,false,true,45)==45 && !velocity(Level::p,false,false,0));
    assert(tempo(80,{3,2})->micros==500000 && tempo(2,{1,1})->clipped);
    assert(!tempo(0,{1,1}) && !tempo(1,{1,0}));
    assert(bend(-200,2)==0 && bend(200,2)==16383 && bend(0,12)==8192 && !bend(201,2));
    // SPEC-013-R-11, R-13, R-16
    for (auto v:{0u,127u,128u,16383u,16384u,2097151u,2097152u,0xfffffffu}) {
        Bytes b;
        assert(vlq(b,v));
        std::span<const std::uint8_t> data=b;
        assert(readQuantity(data)==v && data.empty());
        data=std::span(b).first(b.size()-1);
        assert(!readQuantity(data) && data.size()==b.size()-1);
    }
    Bytes bad{128,128,128,128,0};
    std::span<const std::uint8_t> in=bad;
    assert(!readQuantity(in) && in.size()==5 && !vlq(bad,0x10000000));
    // SPEC-013-R-106, R-107, R-112, R-119, R-127. Synthetic event tokens.
    Change map[]={{0,500000}};
    Part tracks[]={{"P","I",0,100,64,false,{{10,15,64,45},{0,20,64,80},{10,20,60,90}}}};
    auto file=encode("T",960,128,map,tracks);
    assert(file && file->restrikes==1);
    const Bytes conductor={'M','T','h','d',0,0,0,6,0,1,0,2,3,192,
        'M','T','r','k',0,0,0,17,0,255,3,1,'T',0,255,81,3,7,161,32,129,0,255,47,0};
    assert(file->bytes.size()>conductor.size() &&
           std::equal(conductor.begin(),conductor.end(),file->bytes.begin()));
    const Bytes expected={'M','T','r','k',0,0,0,49,0,255,3,1,'P',0,255,4,1,'I',
        0,192,0,0,176,7,100,0,176,10,64,0,144,64,80,10,128,64,0,
        0,144,60,90,0,144,64,45,10,128,60,0,0,128,64,0,0,255,47,0};
    assert(std::equal(expected.begin(),expected.end(),file->bytes.begin()+
                      std::ptrdiff_t(conductor.size()),file->bytes.end()));
    std::reverse(tracks[0].notes.begin(),tracks[0].notes.end());
    assert(encode("T",960,128,map,tracks)->bytes==file->bytes);
    tracks[0].notes.front().velocity=0;
    assert(!encode("T",960,128,map,tracks));
    std::vector<Part> band(16);
    assert(!encode("T",960,128,map,band));
    band.back().percussion=true;
    assert(encode("T",960,128,map,band));
    // SPEC-013-R-107, R-113. Thirty pitched parts plus a kit.
    band.resize(31);
    auto routes=allocate(band,true);
    assert(routes && routes->at(15).channel==9 && routes->at(15).port==0);
    for (unsigned i=0;i<30;++i) {
        auto a=routes->at(i+(i>=15));
        assert(a.port==i/15 && a.channel==i%15+(i%15>=9));
    }
    Meter meters[]={{0,6,8,36},{96,4,4,24}};
    Key keys[]={{0,-3,true},{100,2,false}};
    Options options{true,meters,keys};
    auto large=encode("T",960,128,map,band,options);
    assert(large);
    auto has=[&](Bytes pattern) {
        auto& bytes=large->bytes;
        return std::search(bytes.begin(),bytes.end(),pattern.begin(),pattern.end())!=bytes.end();
    };
    assert(has({0,255,88,4,6,3,36,8,0,255,89,2,253,1,0,255,81,3,7,161,32,
                96,255,88,4,4,2,24,8,4,255,89,2,2,0,28,255,47,0}));
    assert(has({0,255,33,1,1,0,255,3}));
    meters[1].denominator=3;
    assert(!encode("T",960,128,map,band,options));
    meters[1].denominator=4;
    keys[1].at=129;
    assert(!encode("T",960,128,map,band,options));
    keys[1].at=0;
    assert(!encode("T",960,128,map,band,options));
    band.resize(1921);
    assert(allocate(band,true));
    band.emplace_back();
    assert(!allocate(band,true));
    // SPEC-051-R-15, R-81, R-101, R-103
    using namespace jubelle::output;
    auto letter=dimensions(215900,279400,102400,132500,300);
    assert(letter && letter->pdfBox=="[0 0 612.0000 792.0000]");
    assert(letter->svgWidth=="215.9000mm" && letter->viewBox=="0 0 102400 132500");
    assert(letter->pixelsWide==2550 && letter->pixelsHigh==3300 && letter->perMetre==11811);
    assert(!dimensions(100,100,1,1,1201) && !dimensions(100,100,1,1,35));
    Pixels pixels;
    assert(pixels.observe(20,20,20,255) && pixels.format==Format::grey);
    assert(pixels.observe(1,2,3,255) && pixels.format==Format::rgb);
    assert(pixels.observe(5,5,5,10) && pixels.format==Format::rgba);
    assert(Pixels::straight(5,10)==128 && Pixels::straight(0,0)==0 && !Pixels::straight(2,1));
}
