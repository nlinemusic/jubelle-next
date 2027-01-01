#include "tempo.h"
#include <iostream>
#include <array>
#include <cassert>

int main() {
    using namespace jubelle::perform::clock;
    using Q = jubelle::core::Rational;
    Tick start, length, enter, leave, initial, target, denominator;
    int shape;
    Tick power, divisor;
    while (std::cin >> start >> length >> enter >> leave >> initial >> target
                    >> denominator >> shape >> power >> divisor) {
        Ramp ramp{*Q::make(length, 192), *Q::make(initial, denominator),
                  *Q::make(target, denominator), static_cast<Curve>(shape), *Q::make(power, divisor)};
        auto result = ramp_visit(start, ramp, *Q::make(enter, 192), *Q::make(leave, 192));
        std::array<TempoStep, 256> storage{};
        const auto first = *Q::make(enter, 192);
        const auto last = *Q::make(leave, 192);
        const auto index = index_ramp(start, ramp, first, last, storage);
        assert(index.end.failure == result.failure);
        if (result.failure == Failure::none) {
            assert(index.at(last).time == result.time);
            assert(index.at(first).time == start);
            assert(index.at(*Q::make(enter - 1, 192)).failure == Failure::invalid);
            assert(index.at(*Q::make(leave + 1, 192)).failure == Failure::invalid);
            for (Tick part : {7, 1, 3, 5, 2, 6, 4}) {
                const auto offset = *Q::make(8 * enter + part * (leave - enter), 1536);
                const auto direct = ramp_visit(start, ramp, first, offset);
                const auto cached = index.at(offset);
                assert(cached.failure == Failure::none && direct.failure == Failure::none);
                assert(cached.time == direct.time);
            }
            if (!ramp.exponent.is_integer()) {
                for (const auto& step : index.steps) {
                    const auto units = step.quarter_bpm.multiply(Q::integer(1 << 20));
                    assert(units && units->is_integer());
                    std::cout << units->num() << ' ';
                }
            }
            if (!index.steps.empty()) {
                auto small = std::span(storage).first(index.steps.size() - 1);
                const auto failed = index_ramp(start, ramp, first, last, small);
                assert(failed.steps.empty() && failed.at(last).failure == Failure::overflow);
            }
        } else {
            assert(index.steps.empty());
        }
        if (result.failure == Failure::invalid) std::cout << "invalid";
        else if (result.failure == Failure::overflow) std::cout << "overflow";
        else std::cout << result.time;
        std::cout << '\n';
    }
}
