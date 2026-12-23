// Description 35: least-squares straight line with r squared.
#include <algorithm>
#include <cstddef>
#include <optional>
#include <vector>

namespace reimpl_s3 {

struct LineFit {
    double slope = 0;
    double intercept = 0;
    double r_squared = 0;
};

std::optional<LineFit> fit_line(const std::vector<double>& xs, const std::vector<double>& ys) {
    const std::size_t n = std::min(xs.size(), ys.size());
    if (n < 2) return std::nullopt;

    double mean_x = 0;
    double mean_y = 0;
    for (std::size_t i = 0; i < n; ++i) {
        mean_x += xs[i];
        mean_y += ys[i];
    }
    mean_x /= static_cast<double>(n);
    mean_y /= static_cast<double>(n);

    double sxx = 0;
    double sxy = 0;
    double syy = 0;
    for (std::size_t i = 0; i < n; ++i) {
        const double dx = xs[i] - mean_x;
        const double dy = ys[i] - mean_y;
        sxx += dx * dx;
        sxy += dx * dy;
        syy += dy * dy;
    }
    if (sxx == 0) return std::nullopt;

    LineFit fit;
    if (syy == 0) {
        fit.slope = 0;
        fit.intercept = mean_y;
        fit.r_squared = 1;
        return fit;
    }
    fit.slope = sxy / sxx;
    fit.intercept = mean_y - fit.slope * mean_x;
    fit.r_squared = (sxy * sxy) / (sxx * syy);
    return fit;
}

}  // namespace reimpl_s3

#ifdef REIMPL_S3_CHECK
#include <cmath>
#include "check.h"
int main() {
    using reimpl_s3::fit_line;
    auto a = fit_line({0, 1, 2, 3}, {1, 3, 5, 7, 99});
    CHECK(a && std::fabs(a->slope - 2) < 1e-12 && std::fabs(a->intercept - 1) < 1e-12 &&
          std::fabs(a->r_squared - 1) < 1e-12);
    auto flat = fit_line({1, 2, 3}, {4, 4, 4});
    CHECK(flat && flat->slope == 0 && flat->intercept == 4 && flat->r_squared == 1);
    CHECK(!fit_line({1}, {1}));
    CHECK(!fit_line({2, 2, 2}, {1, 2, 3}));
    auto noisy = fit_line({0, 1, 2, 3}, {0, 2, 1, 3});
    CHECK(noisy && noisy->r_squared > 0 && noisy->r_squared < 1);
    return CHECK_RESULT();
}
#endif
