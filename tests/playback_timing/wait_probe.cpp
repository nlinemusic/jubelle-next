#include "waits.h"
#include <cassert>
#include <iostream>
#include <limits>
#include <vector>

using namespace jubelle::perform::clock;
using Q = jubelle::core::Rational;

int main() {
    const auto max = std::numeric_limits<Tick>::max();
    // SPEC-060-R-24: staff-local breath gap, with no ensemble wait.
    assert(breath_shortening(-1).failure == Failure::invalid);
    assert(breath_shortening(0).time == 0);
    assert(breath_shortening(1).time == 0);
    assert(breath_shortening(2).time == 1);
    assert(breath_shortening(frequency / 5).time == frequency / 20);
    assert(breath_shortening(3 * frequency / 5).time == 105840000);
    assert(breath_shortening(max).time == 105840000);
    // SPEC-060-R-23: added time, including fractional factors and overflow.
    assert(extra_hold(3, default_factor(Fermata::short_hold)).time == 2);
    assert(extra_hold(3, default_factor(Fermata::normal)).time == 3);
    assert(extra_hold(3, default_factor(Fermata::long_hold)).time == 6);
    assert(extra_hold(3, default_factor(Fermata::very_long)).time == 9);
    assert(extra_hold(max, *Q::make(max, max - 1)).time == 1);
    assert(extra_hold(max, Q::integer(3)).failure == Failure::overflow);
    assert(extra_hold(10, *Q::make(1, 2)).failure == Failure::invalid);
    assert(extra_hold(-1, Q::integer(2)).failure == Failure::invalid);
    assert(scaled_ticks(frequency, *Q::make(1, 2)).time == default_caesura);
    Boundary storage[2]{};
    for (auto w : {Wait{-1,1,1,0}, Wait{2,1,1,0}, Wait{1,1,1,0},
                   Wait{0,1,-1,0}, Wait{0,1,0,-1}}) {
        assert(index_waits({&w, 1}, storage).failure == Failure::invalid);
    }
    Wait delayed[]{{0,1,1,1}};
    assert(index_waits(delayed, {}).failure == Failure::invalid);
    assert(!index_waits(delayed, storage).at(max));
    for (auto w : {Wait{1,max,1,0}, Wait{1,max,0,1}, Wait{1,max-1,0,1}}) {
        Wait bad[]{{0,1,0,1}, w};
        const auto result = index_waits(bad, storage);
        assert(result.failure == Failure::overflow && result.points.empty());
        assert(!result.at(0) && !result.bare_time(0));
        if (w.end == max)
            assert(index_waits({&w, 1}, storage).failure == Failure::overflow);
    }

    std::size_t count;
    while (std::cin >> count) {
        std::vector<Wait> events(count);
        std::vector<Boundary> memory(count);
        for (auto& w : events) std::cin >> w.begin >> w.end >> w.hold >> w.pause;
        const auto index = index_waits(events, memory);
        assert(index.failure == Failure::none);
        std::cout << index.points.size();
        for (auto p : index.points) {
            std::cout << ' ' << p.bare << ' ' << p.arrival << ' ' << p.release
                      << ' ' << p.departure;
        }
        std::cout << '\n';
        // SPEC-060-R-25: inverse queries at every tick inside the wait.
        Tick delay = 0;
        const Tick last = index.points.empty() ? 0 : index.points.back().departure;
        for (Tick t = -2; t <= last + 2; ++t) {
            const auto p = index.at(t);
            assert(p && p->bare == t);
            assert(p->arrival == t + delay);
            assert(index.bare_time(p->arrival) == t);
            assert(index.bare_time(p->departure) == t);
            for (Tick s = p->arrival; s <= p->departure; ++s)
                assert(index.bare_time(s) == t);
            delay = p->departure - t;
        }
    }
}
