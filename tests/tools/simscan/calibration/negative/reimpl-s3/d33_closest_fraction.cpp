// Description 33: closest fraction with a bounded denominator (continued fractions).
#include <cmath>
#include <cstdint>
#include <optional>

namespace reimpl_s3 {

struct Fraction {
    std::int64_t num = 0;
    std::int64_t den = 1;
};

std::optional<Fraction> closest_fraction(double value, std::int64_t max_den) {
    if (!std::isfinite(value)) return std::nullopt;
    if (max_den < 1) max_den = 1;
    if (value == 0) return Fraction{0, 1};

    const bool negative = value < 0;
    const long double x = std::fabs(static_cast<long double>(value));

    // Convergents h/k; (h0/k0) is the one before (h1/k1).
    long double h0 = 0, k0 = 1, h1 = 1, k1 = 0;
    long double rest = x;
    for (int step = 0; step < 64; ++step) {
        const long double a = std::floor(rest);
        const long double k2 = k0 + a * k1;
        if (k2 > static_cast<long double>(max_den)) {
            // Best intermediate fraction with the largest allowed term.
            const long double t = std::floor((static_cast<long double>(max_den) - k0) / k1);
            const long double hs = h0 + t * h1;
            const long double ks = k0 + t * k1;
            const long double err_semi = std::fabs(x - hs / ks);
            const long double err_conv = std::fabs(x - h1 / k1);
            if (t >= 1 && err_semi < err_conv) {
                h1 = hs;
                k1 = ks;
            }
            break;
        }
        const long double h2 = h0 + a * h1;
        h0 = h1;
        k0 = k1;
        h1 = h2;
        k1 = k2;
        const long double frac = rest - a;
        if (frac <= 0 || h1 / k1 == x) break;
        rest = 1 / frac;
    }

    Fraction f;
    f.num = static_cast<std::int64_t>(h1);
    f.den = static_cast<std::int64_t>(k1);
    if (negative) f.num = -f.num;
    return f;
}

}  // namespace reimpl_s3

#ifdef REIMPL_S3_CHECK
#include "check.h"
int main() {
    using namespace reimpl_s3;
    auto pi = closest_fraction(3.14159265358979, 1000);
    CHECK(pi && pi->num == 355 && pi->den == 113);
    auto pi7 = closest_fraction(3.14159265358979, 7);
    CHECK(pi7 && pi7->num == 22 && pi7->den == 7);
    auto half = closest_fraction(-0.5, 10);
    CHECK(half && half->num == -1 && half->den == 2);
    auto zero = closest_fraction(0.0, 5);
    CHECK(zero && zero->num == 0 && zero->den == 1);
    auto whole = closest_fraction(2.4, 1);
    CHECK(whole && whole->num == 2 && whole->den == 1);
    auto near = closest_fraction(0.7, 4);
    CHECK(near && near->num == 2 && near->den == 3);
    auto semi = closest_fraction(3.14159265358979, 57);  // intermediate 179/57 beats 22/7
    CHECK(semi && semi->num == 179 && semi->den == 57);
    CHECK(!closest_fraction(NAN, 5));
    CHECK(!closest_fraction(INFINITY, 5));
    return CHECK_RESULT();
}
#endif
