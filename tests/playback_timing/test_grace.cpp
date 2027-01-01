#include "grace.h"
#include <cassert>
#include <iostream>

using namespace jubelle::perform::clock;
using Q = jubelle::core::Rational;

int main() {
    // SPEC-060-R-34 and R-35. Automatic placement and explicit overrides.
    constexpr Tick ms = frequency / 1000;
    GraceContext c{500 * ms, Q::integer(120)};
    const Q values[]{*Q::make(1, 16), *Q::make(1, 8)};
    GraceSlice out[2]{};
    auto run = [&]() {
        auto r = grace_timing(c, values, out);
        assert(r.failure == Failure::none);
        assert(out[0].shift + out[0].duration == out[1].shift);
        return r;
    };
    assert(run().principal_shift == 250 * ms);
    assert(out[0].duration == 250 * ms / 3);
    c.dotted = true;
    assert(run().principal_shift == 500 * ms * 2 / 3);
    c.slashed = true;
    assert(!run().previous_limit && out[0].shift == -125 * ms);
    assert(out[1].shift + out[1].duration == 0);
    c.previous_gap = 101;
    assert(run().previous_limit == -50 && out[0].duration == 25);
    c.written_after = true;
    assert(run().principal_limit == 375 * ms);
    assert(out[1].shift + out[1].duration == c.principal_duration);
    c.placement = Placement::before;
    c.stored_duration = 47;
    assert(run().previous_limit == -47);
    assert(out[0].duration == 15 && out[1].duration == 32);
    c.placement = Placement::on;
    assert(run().principal_shift == 47 && out[0].shift == 0);
    c.placement = Placement::after;
    assert(run().principal_limit == c.principal_duration - 47);
    c.stored_duration.reset();
    c.quarter_bpm = Q::integer(30);
    assert(run().principal_limit == 320 * ms);
    c.quarter_bpm = Q::integer(300);
    assert(run().principal_limit == 420 * ms);

    // T-39: apply the same feel offset to all grace times and release limits.
    for (auto placement : {Placement::before, Placement::on, Placement::after}) {
        c.placement = placement;
        for (Tick total = 3; total <= 10002; ++total) {
            c.previous_gap = 2 * total;
            c.stored_duration = total;
            const auto r = run();
            assert(out[0].duration == total / 3);
            assert(out[1].duration == total - total / 3);
            const Tick origin = frequency + 30 * ms;
            const auto end = origin + out[1].shift + out[1].duration;
            if (placement == Placement::before) {
                assert(end == origin && r.previous_limit == -total);
            } else if (placement == Placement::after) {
                assert(end == origin + c.principal_duration);
                assert(r.principal_limit == out[0].shift);
            } else assert(end == origin + r.principal_shift);
        }
    }
    c.stored_duration = 1;
    assert(grace_timing(c, values, out).failure == Failure::invalid);
    assert(grace_timing(c, values, {}).failure == Failure::overflow);
    c.stored_duration = Q::max_component;
    c.placement = Placement::before;
    c.previous_gap.reset();
    const Q wide[]{*Q::make(4, 7), *Q::make(3, 7)};
    assert(grace_timing(c, wide, out).failure == Failure::none);
    assert(out[0].duration == (Q::max_component / 7) * 4);
    std::cout << "Grace placements and 30000 proportional splits passed\n";
}
