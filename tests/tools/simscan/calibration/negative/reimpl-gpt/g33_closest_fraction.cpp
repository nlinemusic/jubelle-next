#include <cmath>
#include <stdexcept>
#include <limits>
#include <cstdint>

struct Fraction { long double numerator; std::int64_t denominator; };

Fraction closestFraction(double number, int maxDenominator) {
    if (!std::isfinite(number)) throw std::invalid_argument("Non-finite number");
    const std::int64_t bound = maxDenominator < 1 ? 1 : maxDenominator;
    long double value = std::abs(static_cast<long double>(number));
    if (value == 0) return {0, 1};
    long double p0 = 0, p1 = 1, remainder = value;
    std::int64_t q0 = 1, q1 = 0;
    for (;;) {
        long double a = std::floor(remainder);
        if (q1 && a > (bound - q0) / q1) break;
        auto q2 = q1 ? q0 + static_cast<std::int64_t>(a)*q1 : q0;
        long double p2 = p0 + a*p1;
        p0 = p1; p1 = p2;
        q0 = q1; q1 = q2;
        long double tail = remainder - a;
        if (tail == 0) return {number < 0 ? -p1 : p1, q1};
        remainder = 1 / tail;
    }
    auto k = (bound - q0) / q1;
    long double numerator = p0 + k*p1;
    std::int64_t denominator = q0 + k*q1;
    if (std::abs(p1/q1 - value) <= std::abs(numerator/denominator - value)) {
        numerator = p1;
        denominator = q1;
    }
    return {number < 0 ? -numerator : numerator, denominator};
}
