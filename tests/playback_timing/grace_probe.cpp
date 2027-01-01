#include "grace.h"
#include <iostream>
#include <vector>

int main() {
    using namespace jubelle::perform::clock;
    using Q = jubelle::core::Rational;
    Tick duration, bpm, gap, stored, numerator, denominator;
    int placement, flags;
    std::size_t count;
    while (std::cin >> duration >> bpm >> placement >> flags >> gap >> stored >> count) {
        GraceContext c{duration, *Q::make(bpm, 100), static_cast<Placement>(placement),
                       bool(flags & 1), bool(flags & 2), bool(flags & 4)};
        if (gap >= 0) c.previous_gap = gap;
        if (stored >= 0) c.stored_duration = stored;
        std::vector<Q> weights;
        std::vector<GraceSlice> notes(count);
        for (std::size_t i = 0; i < count; ++i) {
            if (!(std::cin >> numerator >> denominator)) return 1;
            weights.push_back(*Q::make(numerator, denominator));
        }
        const auto r = grace_timing(c, weights, notes);
        if (r.failure == Failure::none) {
            std::cout << r.principal_shift << ' ';
            if (r.previous_limit) std::cout << *r.previous_limit;
            else std::cout << '-';
            std::cout << ' ';
            if (r.principal_limit) std::cout << *r.principal_limit;
            else std::cout << '-';
            for (const auto& n : notes) std::cout << ' ' << n.shift << ' ' << n.duration;
        } else std::cout << (r.failure == Failure::invalid ? "invalid" : "overflow");
        std::cout << '\n';
    }
}
