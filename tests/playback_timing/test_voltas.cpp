#include "navigation.h"
#include <array>
#include <cassert>
#include <iostream>

using namespace jubelle::perform::clock;
using Q = jubelle::core::Rational;
int main() {
    constexpr auto one = Q::integer(1);
    const auto half = *Q::make(1, 2);
    std::array<SignBar, 7> bars{};
    for (std::size_t i = 0; i < bars.size(); ++i)
        bars[i] = {jubelle::core::Id::from_value(i+1), one};
    SectionState states[7]{};
    PlayedBar visits[64]{};
    bool taken[2]{};
    Ending endings[2]{};
    Pass passes[6]{};
    Number first[]{1}, second[]{2}, third[]{3}, shared[]{1,2};
    Volta v[]{{2,4,first}, {4,5,second}};
    VoltaGroup groups[]{{v}};
    bars[3].end_count = 2;
    auto check = [&](std::initializer_list<unsigned> expected, std::span<const Jump> jumps = {}) {
        auto route = navigate(bars,jumps,states,taken,visits,groups,{endings,passes});
        assert(route.error == NavigationError::none && route.visits.size() == expected.size());
        std::size_t i = 0;
        for (auto id : expected) assert(visits[i++].range.bar.value() == id);
    };
    // SPEC-060-R-09 to R-12. T-02, T-03, T-04.
    check({1,2,3,4,1,2,5,6,7});
    assert(states[3].ignored_count && visits[4].pass == 2);
    bars[3].enabled = false;
    check({1,2,5,6,7});
    assert(visits[0].pass == 2);
    v[1].play = false;
    check({1,2,6,7});
    bars[3].enabled = true;
    check({1,2,3,4,6,7});
    v[1].play = true;
    bars[4].end_count = 2;
    check({1,2,3,4,1,2,5,1,2,6,7});
    bars[4].end_count = 0;
    v[1].numbers = third;
    check({1,2,3,4,1,2,6,7});
    assert(states[0].unserved == 2); // SPEC-060-R-16
    // An inner repeat at the end of the first volta runs on BOTH outer passes.
    v[0].numbers = shared;
    bars[2].repeat_start = true;
    check({1,2,3,4,3,4,1,2,3,4,3,4,1,2,5,6,7});
    assert(visits[8].outer_pass == 2 && visits[8].pass == 1);
    assert(visits[10].outer_pass == 2 && visits[10].pass == 2);
    assert(!states[3].ignored_count);
    assert(!states[0].unserved);
    bars[2].repeat_start = false;
    // SPEC-060-R-13 to R-15. Jump only on the last use of a shared volta.
    Jump dc[]{{{3,one},{0,{}},Point{1,half}}};
    check({1,2,3,4,1,2,3,4,1,2},dc);
    assert(visits[8].pass == 3 && visits[9].range.to == half);
    Jump ds[]{{{5,one},{3,half},Point{3,one}}};
    check({1,2,3,4,1,2,3,4,1,2,5,6,4},ds);
    assert(visits[12].pass == 2 && visits[12].range.from == half);
    ds[0].replay = true;
    check({1,2,3,4,1,2,3,4,1,2,5,6,4,1,2,3,4},ds);
    v[0].play = false;
    check({1,2,5,6,4},ds);
    assert(visits[4].pass == 1);
    assert(navigate(bars,{},states,taken,visits,groups,{}).error == NavigationError::capacity);
    v[1].begin = 3;
    assert(navigate(bars,{},states,taken,visits,groups,{endings,passes}).error == NavigationError::invalid);
    std::cout << "Combined voltas, nested repeats and jump landings passed\n";
}
