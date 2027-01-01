#include "marks.h"
#include "waits.h"
#include <cassert>

using namespace jubelle::perform::clock;
using Q = jubelle::core::Rational;

int main() {
    constexpr Q zero{}, bar = Q::integer(1);
    const auto quarter = *Q::make(1, 4);
    const auto dotted = *Q::make(3, 8);
    const auto half = *Q::make(1, 2);
    constexpr auto initial = Q::integer(120);
    // SPEC-060-R-21: written tempo, metric modulation and restoration.
    WrittenTempo state;
    Ramp ramp{bar, {}, {}};
    assert(state.restore() == Failure::invalid);
    assert(state.absolute(ramp, initial) == Failure::invalid);
    assert(state.mark(Q::integer(80), dotted) == Failure::none);
    assert(state.quarter_bpm() == initial);
    assert(state.modulate(quarter, dotted) == Failure::none);
    assert(state.quarter_bpm() == Q::integer(180));
    assert(position(0, dotted, state.quarter_bpm(), quarter).time == frequency / 2);
    assert(state.modulate(dotted, quarter) == Failure::none);
    assert(state.percentage(ramp, Q::integer(50)) == Failure::none);
    assert(ramp.initial == initial && ramp.target == Q::integer(60));
    assert(state.quarter_bpm() == ramp.target);

    // T-11 combined with T-13. A note in another part ends right on the
    // fermata. A simultaneous caesura is longer than the requested pause.
    const auto middle = ramp_visit(0, ramp, zero, half);
    const auto end = ramp_visit(0, ramp, zero, bar);
    assert(middle.failure == Failure::none && middle.time == 811948298);
    assert(end.failure == Failure::none && end.time == 1956317071);
    const auto hold = extra_hold(middle.time, default_factor(Fermata::normal));
    assert(hold.failure == Failure::none);
    Wait events[]{{0, middle.time, hold.time, frequency / 4},
                  {middle.time, middle.time, 0, default_caesura}};
    Boundary storage[2]{};
    const auto map = index_waits(events, storage);
    const auto point = map.at(middle.time);
    assert(point && point->arrival == middle.time && point->release == 1623896596);
    assert(point->departure == 1976696596);
    assert(map.at(end.time)->departure == 3121065369LL);
    assert(map.bare_time(point->release + 1) == middle.time);
    assert(map.bare_time(point->departure + 1) == middle.time + 1);
    assert(state.restore() == Failure::none && state.quarter_bpm() == initial);
    assert(state.restore(Q::integer(96)) == Failure::none);
    assert(state.quarter_bpm() == Q::integer(96));

    for (int bpm = 30; bpm <= 300; ++bpm) {
        const auto origin = Q::integer(bpm);
        for (int diff : {-10, 0, 10}) {
            const auto next = Q::integer(bpm + diff);
            for (auto dir : {Direction::slowing, Direction::accelerating}) {
                const bool slow = dir == Direction::slowing;
                const auto fallback = slow ? *Q::make(bpm * 3, 4) : *Q::make(bpm * 4, 3);
                const bool matches = slow ? diff < 0 : diff > 0;
                assert(state.mark(origin, quarter) == Failure::none);
                assert(state.until_mark(ramp, dir, next) == Failure::none);
                assert(ramp.initial == origin && ramp.target == (matches ? next : fallback));
                assert(state.restore() == Failure::none);
                assert(state.until_mark(ramp, dir, {}) == Failure::none);
                assert(ramp.initial == origin && state.quarter_bpm() == fallback);
            }
        }
    }

    const auto prior = state.quarter_bpm();
    const auto previous = ramp.target;
    assert(state.mark(initial, zero) == Failure::invalid);
    assert(state.modulate(zero, quarter) == Failure::invalid);
    assert(state.percentage(ramp, zero) == Failure::invalid);
    assert(state.until_mark(ramp, Direction::slowing, zero) == Failure::invalid);
    assert(state.restore(zero) == Failure::invalid);
    const auto huge = *Q::from_integer(Q::max_component);
    assert(state.mark(huge, bar) == Failure::overflow);
    assert(state.modulate(quarter, huge) == Failure::overflow);
    assert(state.quarter_bpm() == prior && ramp.target == previous);
}
