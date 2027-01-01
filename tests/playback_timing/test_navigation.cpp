#include "navigation.h"
#include <array>
#include <cassert>
#include <iostream>
#include <vector>

using namespace jubelle::perform::clock;
using Q = jubelle::core::Rational;
using Id = jubelle::core::Id;
constexpr auto one = Q::integer(1);
constexpr auto ok = NavigationError::none;

int main() {
    std::array<SignBar,8> bars{};
    for (std::size_t i = 0; i < bars.size(); ++i) bars[i] = {Id::from_value(i+1), one};
    SectionState states[8]{};
    PlayedBar visits[64]{};
    bool taken[2]{};
    auto check = [&](std::span<const Jump> jumps, std::initializer_list<unsigned> expected) {
        auto route = navigate(bars, jumps, states, taken, visits);
        assert(route.error == ok && route.visits.size() == expected.size());
        std::size_t i = 0;
        for (auto id : expected) {
            const auto& v = route.visits[i++];
            assert(v.range.bar.value() == id && v.range.from < v.range.to);
        }
    };
    // SPEC-060-R-09, R-10. Latest start wins. Unused starts remain visible.
    bars[0].repeat_start = bars[1].repeat_start = true;
    bars[2].end_count = 2;
    bars[4].end_count = 2;
    check({}, {1,2,3,2,3,4,5,4,5,6,7,8});
    assert(states[0].unused_start && !states[1].unused_start);
    bars[2].section_start = true;
    check({}, {1,2,3,3,4,5,4,5,6,7,8});
    bars[2].enabled = false;
    check({}, {1,2,3,4,5,4,5,6,7,8});
    for (auto& b : bars) b = {b.id, one};

    // SPEC-060-R-13, R-14. T-05 and a previously unheard repeated Coda.
    Jump ds[]{{{5,one},{2,{}},Point{3,one},Point{6,{}}}};
    check(ds, {1,2,3,4,5,6,3,4,7,8});
    bars[6].repeat_start = true;
    bars[7].end_count = 2;
    check(ds, {1,2,3,4,5,6,3,4,7,8,7,8});
    bars[6].repeat_start = false;
    bars[7].end_count = 0;

    // T-06. After D.C., the default return keeps the last pass number.
    bars[1].end_count = 2;
    Jump dc[]{{{3,one},{0,{}},Point{1,one}}};
    check(dc, {1,2,1,2,3,4,1,2});
    assert(visits[6].pass == 2);
    dc[0].replay = true;
    check(dc, {1,2,1,2,3,4,1,2,1,2});
    dc[0].enabled = false;
    check(dc, {1,2,1,2,3,4,5,6,7,8});
    assert(!taken[0]);

    // SPEC-060-R-07, R-08, R-15. Partial Fine, pickup and Segno.
    const auto half = *Q::make(1,2);
    bars[0].length = *Q::make(1,4);
    dc[0] = {{3,half},{1,half},Point{2,half}};
    check(dc, {1,2,1,2,3,4,2,3});
    assert(visits[0].range.to == bars[0].length && visits[5].range.to == half);
    assert(visits[6].range.from == half && visits[7].range.to == half);
    dc[0].replay = true;
    check(dc, {1,2,1,2,3,4,2,1,2,3});
    assert(visits[6].pass == 1 && visits[8].pass == 2);
    bars[1].end_count = 0;
    Jump twice[]{{{1,one},{0,{}}}, {{3,{}},{1,one},Point{2,half}}};
    check(twice, {1,2,1,2,3,3});
    assert(taken[0] && taken[1]);
    Jump self[]{{{0,{}},{0,{}}}};
    check(self, {1,2,3,4,5,6,7,8});

    // SPEC-060-R-16. Fail atomically and identify the largest repeat.
    bars[0].end_count = 200001;
    std::vector<PlayedBar> large(200000);
    auto first = std::span(bars).first(1);
    const auto failure = navigate(first, {}, states, {}, large);
    assert(failure.error == NavigationError::too_long && failure.visits.empty());
    assert(failure.largest_repeat_end == 0);
    bars[0].end_count = 200000;
    assert(navigate(first, {}, states, {}, large).visits.size() == 200000);
    assert(navigate(first, {}, states, {}, visits).error == NavigationError::capacity);
    std::cout << "Repeat detection, D.C., D.S., Coda, Fine and flow bounds passed\n";
}
