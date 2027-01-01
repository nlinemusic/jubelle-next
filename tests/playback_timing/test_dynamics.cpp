#include "dynamics.h"
#include <cassert>
#include <iostream>

using namespace jubelle::perform::clock;
using Q = jubelle::core::Rational;
using D = Dynamic;
constexpr auto id = jubelle::core::Id::from_value;

int main() {
    // SPEC-060-R-47..51: T-23. Re-query in reverse performance order.
    const auto one = Q::integer(1), two = Q::integer(2);
    const auto half = *Q::make(1,2);
    constexpr Tick ms = frequency/1000;
    DynamicMark marks[]{
        {one,id(1),id(2),0,D::f}, {one,id(1),id(3),0,D::p},
        {one,id(1),id(2),2,D::ff}, {two,id(1),id(3),0,D::sfz}};
    auto query = [&](Q at, unsigned staff = 2, unsigned voice = 1) {
        return dynamics(marks,at,id(1),id(staff),voice).value();
    };
    assert(query(two).level == 400 && query(two).accent == 600);
    assert(query({}).level == 0);
    assert(query(one,2,2).level == 800);
    assert(query(one,3).level == -1000);
    assert(query(one).level == 400);
    assert(dynamics(marks,two,id(4),id(2),1)->level == 0);
    assert(!query(Q::integer(3)).accent);
    Levels score{};
    score[static_cast<unsigned>(D::f)] = 456;
    assert(dynamics(marks,one,id(1),id(2),1,score)->level == 456);
    marks[0].override_mb = 555;
    assert(dynamics(marks,one,id(1),id(2),1,score)->level == 555);
    auto explicitly_set = dynamics(marks,two,id(1),id(2),1,score,33);
    assert(explicitly_set->level == -1500 && !explicitly_set->accent);
    marks[3].kind = D::fp;
    auto fp = query(two);
    assert(attack_level(fp,100*ms) == 400);
    assert(attack_level(fp,175*ms) == -300);
    assert(attack_level(fp,250*ms) == -1000);
    assert(query(Q::integer(3)).level == -1000);
    marks[3].kind = D::sfpp;
    assert(attack_level(query(two),250*ms) == -1500);
    marks[3].kind = D::sffz;
    assert(query(two).accent == 800);
    const int expected[]{-3000,-2500,-2000,-1500,-1000,-400,0,400,800,1100,1300,1500,-6000};
    marks[0].override_mb.reset();
    for (unsigned i = 0; i < 13; ++i) {
        marks[0].kind = static_cast<D>(i);
        assert(query(one).level == expected[i]);
    }

    // SPEC-060-R-52. A sudden p after a crescendo cannot turn it into a diminuendo.
    const auto rise = hairpin({},one,0,true,one,{},Following{one,-1000});
    assert(rise && rise->level(half) == 200 && rise->level(two) == 400);
    assert(hairpin({},one,0,true,one,{},Following{two,800})->target_mb == 800);
    assert(hairpin({},one,0,true,half,{},Following{two,800})->target_mb == 400);
    assert(hairpin({},one,0,false,one,-2000,Following{one,-500})->level(half) == -1000);
    assert(hairpin({},one,0,false,one)->target_mb == -400);
    assert(hairpin({},one,1300,true,one)->target_mb == 1300);
    assert(hairpin({},one,0,false,one,{},{},false,true)->level(one) == -6000);
    assert(hairpin({},one,0,true,one,0,{},true)->level(half) == -3000);
    assert(!hairpin(one,one,0,true,one));
    // SPEC-060-R-53. Keep both sides of a hold without changing the written level.
    CurveSample hold[]{{{},10},{half,110},{half,310},{one,410}};
    LevelPoint points[4]{};
    assert(loudness_curve(*rise,hold,0,points) == 4);
    assert(points[1].mb == 200 && points[2].mb == 200 && points[2].offset == 310);
    assert(!loudness_curve(*rise,hold,0,std::span(points).first(3)));
    CurveSample steady[]{{{},0},{half,50},{one,100}};
    assert(loudness_curve(*rise,steady,0,points) == 2);
    std::cout << "Dynamic precedence, accented dynamics and hairpin curve tests passed\n";
}
