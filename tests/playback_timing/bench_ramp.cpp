// Synthetic timing workload. Report measurements only, never a CI threshold.
#include "tempo.h"
#include <array>
#include <chrono>
#include <iostream>

using namespace jubelle::perform::clock;
using Q = jubelle::core::Rational;
using Timer = std::chrono::steady_clock;

int main() {
    const Ramp ramp{Q::integer(8), Q::integer(160), Q::integer(70), Curve::ease_out};
    std::array<Q, 4096> offsets{};
    for (std::size_t i = 0; i < offsets.size(); ++i)
        offsets[i] = *Q::make(static_cast<Tick>((i * 7919) % offsets.size()), 512);
    std::array<Tick, 4096> direct{};
    const auto begin = Timer::now();
    for (std::size_t i = 0; i < offsets.size(); ++i) {
        const auto result = ramp_visit(0, ramp, {}, offsets[i]);
        if (result.failure != Failure::none) return 1;
        direct[i] = result.time;
    }
    const auto middle = Timer::now();
    std::array<TempoStep, 512> storage{};
    const auto index = index_ramp(0, ramp, {}, ramp.length, storage);
    for (std::size_t i = 0; i < offsets.size(); ++i) {
        const auto result = index.at(offsets[i]);
        if (result.failure != Failure::none || result.time != direct[i]) return 1;
    }
    const auto end = Timer::now();
    using Ms = std::chrono::duration<double, std::milli>;
    std::cout << offsets.size() << " identical times, direct " << Ms(middle - begin).count()
              << " ms, build + indexed " << Ms(end - middle).count() << " ms\n";
}
