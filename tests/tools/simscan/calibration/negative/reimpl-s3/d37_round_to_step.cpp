// Description 37: round a number to a multiple of a step, five ways.
#include <cmath>
#include <optional>

namespace reimpl_s3 {

enum class RoundMode { Down, Up, TowardZero, HalfAwayFromZero, HalfToEven };

std::optional<double> round_to_step(double value, double step, RoundMode mode) {
    if (!(step > 0)) return std::nullopt;
    constexpr double kTol = 1e-9;

    const double q = value / step;
    const double nearest = std::round(q);
    double m = 0;
    if (std::fabs(q - nearest) <= kTol) {
        m = nearest;  // already a multiple
    } else {
        const double below = std::floor(q);
        const double frac = q - below;
        const bool tie = std::fabs(frac - 0.5) <= kTol;
        switch (mode) {
            case RoundMode::Down: m = below; break;
            case RoundMode::Up: m = below + 1; break;
            case RoundMode::TowardZero: m = q < 0 ? below + 1 : below; break;
            case RoundMode::HalfAwayFromZero:
                if (tie) {
                    m = q < 0 ? below : below + 1;
                } else {
                    m = frac < 0.5 ? below : below + 1;
                }
                break;
            case RoundMode::HalfToEven:
                if (tie) {
                    m = std::fmod(below, 2.0) == 0 ? below : below + 1;
                } else {
                    m = frac < 0.5 ? below : below + 1;
                }
                break;
        }
    }
    const double result = m * step;
    return result == 0 ? 0.0 : result;
}

}  // namespace reimpl_s3

#ifdef REIMPL_S3_CHECK
#include "check.h"
int main() {
    using namespace reimpl_s3;
    auto r = [](double v, double s, RoundMode m) { return *round_to_step(v, s, m); };
    CHECK(r(7, 5, RoundMode::Down) == 5);
    CHECK(r(7, 5, RoundMode::Up) == 10);
    CHECK(r(-7, 5, RoundMode::TowardZero) == -5);
    CHECK(r(-7, 5, RoundMode::Down) == -10);
    CHECK(r(2.5, 1, RoundMode::HalfAwayFromZero) == 3);
    CHECK(r(-2.5, 1, RoundMode::HalfAwayFromZero) == -3);
    CHECK(r(2.5, 1, RoundMode::HalfToEven) == 2);
    CHECK(r(3.5, 1, RoundMode::HalfToEven) == 4);
    CHECK(r(-2.5, 1, RoundMode::HalfToEven) == -2);
    CHECK(std::fabs(r(0.3, 0.1, RoundMode::Up) - 0.3) < 1e-12);
    const double z = r(-0.2, 1, RoundMode::TowardZero);
    CHECK(z == 0 && !std::signbit(z));
    CHECK(!round_to_step(1, 0, RoundMode::Up));
    CHECK(!round_to_step(1, -2, RoundMode::Up));
    return CHECK_RESULT();
}
#endif
