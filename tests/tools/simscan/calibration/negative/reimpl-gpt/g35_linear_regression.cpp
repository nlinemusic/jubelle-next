#include <vector>
#include <algorithm>
#include <optional>

struct LineFit { double slope, intercept, rSquared; };

std::optional<LineFit> linearRegression(const std::vector<double>& x, const std::vector<double>& y) {
    auto n = std::min(x.size(), y.size());
    if (n < 2) return std::nullopt;
    long double mx = 0, my = 0;
    for (std::size_t i = 0; i < n; ++i) {
        mx += (static_cast<long double>(x[i]) - mx)/(i+1);
        my += (static_cast<long double>(y[i]) - my)/(i+1);
    }
    long double xx = 0, xy = 0, yy = 0;
    for (std::size_t i = 0; i < n; ++i) {
        long double dx = x[i] - mx, dy = y[i] - my;
        xx += dx*dx;
        xy += dx*dy;
        yy += dy*dy;
    }
    if (xx == 0) return std::nullopt;
    if (yy == 0) return LineFit{0, double(my), 1};
    auto slope = xy / xx;
    return LineFit{double(slope), double(my - slope*mx),
        double(std::clamp(xy*xy/(xx*yy), 0.L, 1.L))};
}
