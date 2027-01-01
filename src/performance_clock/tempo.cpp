#include "tempo.h"
#include <algorithm>

namespace jubelle::perform::clock {
namespace {
using Q = core::Rational;
constexpr auto one = Q::integer(1);
constexpr Position invalid{0, Failure::invalid};
constexpr Position overflow{0, Failure::overflow};

std::optional<Q> weight(Q u, Curve curve, unsigned power) noexcept {
    if (curve == Curve::linear) return u;
    if (curve == Curve::ease_out) {
        auto complement = one.subtract(u);
        if (!complement) return {};
        auto square = complement->multiply(*complement);
        if (!square) return {};
        auto result = one.subtract(*square);
        if (!result) return {};
        return *result;
    }
    if (curve == Curve::ease_in) power = 2;
    Q result = one;
    while (power) {
        if (power & 1u) {
            auto product = result.multiply(u);
            if (!product) return {};
            result = *product;
        }
        power >>= 1;
        if (power) {
            auto square = u.multiply(u);
            if (!square) return {};
            u = *square;
        }
    }
    return result;
}

// Extract fractional bits without scaling a potentially large numerator.
// Twice the remainder always fits in an unsigned 64-bit word.
std::optional<Q> quantize(Q bpm) noexcept {
    constexpr Tick grid = 1 << 20;
    const auto divisor = static_cast<std::uint64_t>(bpm.den());
    auto remainder = static_cast<std::uint64_t>(bpm.num()) % divisor;
    Tick units = bpm.num() / bpm.den();
    if (units > Q::max_component / grid) return {};
    for (int bit = 0; bit < 20; ++bit) {
        remainder *= 2;
        units *= 2;
        if (remainder >= divisor) {
            ++units;
            remainder -= divisor;
        }
    }
    if (remainder * 2 >= divisor) {
        if (units == Q::max_component) return {};
        ++units;
    }
    return *Q::make(units, grid);
}
} // namespace

Position ramp_visit(Tick start, const Ramp& ramp, Q enter, Q leave) noexcept {
    if (ramp.length.sign() <= 0 || ramp.initial.sign() <= 0 || ramp.target.sign() <= 0 ||
        enter.sign() < 0 || enter > leave || leave > ramp.length ||
        ramp.curve < Curve::linear || ramp.curve > Curve::power || !ramp.exponent)
        return invalid;
    if (enter == leave) return {start, Failure::none};

    const auto index = enter.multiply(Q::integer(64));
    const auto delta = ramp.target.subtract(ramp.initial);
    if (!index || !delta) return overflow;
    Q left = *Q::make(index->num() / index->den(), 64);
    const Q step = *Q::make(1, 64);
    const Q quarter = *Q::make(1, 4);
    while (left < leave) {
        const auto next = left.add(step);
        if (!next) return overflow;
        const Q right = std::min(*next, ramp.length);
        // Sample before clipping, including the final short written step.
        const auto sum = left.add(right);
        if (!sum) return overflow;
        const auto middle = sum->divide(Q::integer(2));
        if (!middle) return overflow;
        const auto u = middle->divide(ramp.length);
        if (!u) return overflow;
        const auto w = weight(*u, ramp.curve, ramp.exponent);
        if (!w) return overflow;
        const auto offset = delta->multiply(*w);
        if (!offset) return overflow;
        const auto raw = ramp.initial.add(*offset);
        if (!raw) return overflow;
        const auto speed = quantize(*raw);
        const auto span = std::min(right, leave).subtract(std::max(left, enter));
        if (!speed || !span) return overflow;
        const auto end = position(start, *span, *speed, quarter);
        if (end.failure != Failure::none) return end;
        start = end.time;
        left = right;
    }
    return {start, Failure::none};
}
} // namespace jubelle::perform::clock
