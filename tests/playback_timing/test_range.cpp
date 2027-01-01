#include "range.h"
#include <cassert>
#include <iostream>

using namespace jubelle::perform::clock;
using Q = jubelle::core::Rational;
int main() {
    // SPEC-060-R-04, R-25. The same written beat occurs three times.
    const auto id = jubelle::core::Id::from_value(7);
    const auto one = Q::integer(1);
    const auto half = *Q::make(1,2);
    SignBar score[]{{id,one,false,true,3}};
    SectionState state[1]{};
    PlayedBar visits[3]{};
    auto route = navigate(score, {}, state, {}, visits);
    const auto select = [&](Beat a, Beat b) { return PlaybackRange::select(route,a,b); };
    auto range = select({1,half},{2,half});
    assert(range && range->first_visit() == 1 && range->size() == 2);
    assert(range->at(0)->pass == 2 && range->at(0)->range.from == half);
    assert(range->at(1)->pass == 3 && range->at(1)->range.to == half);
    assert(!range->at(2) && visits[1].range.from.is_zero());
    auto single = select({0,one},{2,{}});
    assert(single && single->size() == 1 && single->at(0)->pass == 2);
    assert(!select({0,one},{1,{}}));
    assert(!select({1,half},{1,half}));
    assert(!select({2,half},{0,one}));
    assert(!select({1,{}},{3,{}}));
    assert(!select({0,Q::integer(-1)},{2,{}}));
    Segment segments[6]{};
    Timeline line(segments);
    for (std::size_t i = 0; i < 3; ++i) {
        assert(line.append({i,{}},half,Q::integer(120)) == Failure::none);
        assert(line.append({i,half},one,Q::integer(120)) == Failure::none);
    }
    assert(range->duration(line, {{},Failure::none}) == 2 * frequency);
    Wait events[]{{3*frequency,3*frequency,0,50},{4*frequency,4*frequency,0,80},
                   {4*frequency,5*frequency,100,120}};
    Boundary boundaries[3]{};
    assert(range->duration(line,index_waits(events,boundaries)) == 2*frequency+180);
    visits[1].range.from = half;
    assert(!select({1,{}},{2,one}));
    route.error = NavigationError::invalid;
    assert(!select({0,{}},{2,one}));
    std::cout << "Range clipping, repeat passes and release timing passed\n";
}
