// Description 34: evaluate a cubic easing curve from (0,0) to (1,1) at a given x.
#include <optional>

namespace reimpl_s3 {

namespace {

double bezier(double p1, double p2, double t) {
    const double u = 1 - t;
    return 3 * u * u * t * p1 + 3 * u * t * t * p2 + t * t * t;
}

}  // namespace

std::optional<double> ease(double x1, double y1, double x2, double y2, double x) {
    if (!(x1 >= 0 && x1 <= 1 && x2 >= 0 && x2 <= 1)) return std::nullopt;
    if (x <= 0) return 0.0;
    if (x >= 1) return 1.0;

    // With both control x values in 0..1 the curve's x grows with t,
    // so bisection on t finds the parameter.
    double lo = 0;
    double hi = 1;
    double t = x;
    for (int i = 0; i < 100; ++i) {
        t = (lo + hi) / 2;
        const double bx = bezier(x1, x2, t);
        if (bx - x > -1e-9 && bx - x < 1e-9) break;
        if (bx < x) {
            lo = t;
        } else {
            hi = t;
        }
    }
    return bezier(y1, y2, t);
}

}  // namespace reimpl_s3

#ifdef REIMPL_S3_CHECK
#include <cmath>
#include "check.h"
int main() {
    using reimpl_s3::ease;
    CHECK(std::fabs(*ease(0, 0, 1, 1, 0.3) - 0.3) < 1e-6);
    CHECK(*ease(0.4, 0, 0.2, 1, -1) == 0.0);
    CHECK(*ease(0.4, 0, 0.2, 1, 2) == 1.0);
    CHECK(std::fabs(*ease(0.42, 0, 0.58, 1, 0.5) - 0.5) < 1e-6);
    CHECK(*ease(0.25, 0.1, 0.25, 1, 0.5) > 0.7);
    CHECK(!ease(1.5, 0, 0.5, 1, 0.5));
    CHECK(!ease(0.5, 0, -0.1, 1, 0.5));
    return CHECK_RESULT();
}
#endif
