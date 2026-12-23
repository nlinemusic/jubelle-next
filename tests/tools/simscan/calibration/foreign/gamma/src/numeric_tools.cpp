// Pseudo-foreign calibration code (invented for the scanner's self-test).
// Numeric routines: rational approximation, easing-curve inversion, a
// straight-line fit, a sliding median, step rounding and table lookup.

#include <algorithm>
#include <cmath>
#include <cstdint>
#include <iterator>
#include <optional>
#include <set>
#include <stdexcept>
#include <utility>
#include <vector>

namespace pgam {

struct Ratio {
    long long num = 0;
    long long den = 1;
};

// Closest fraction to x with a denominator no larger than maxDen, from the
// continued-fraction expansion; between the last convergent and the best
// semiconvergent, the nearer one wins (the smaller denominator on a tie).
Ratio nearestRatio(double x, long long maxDen)
{
    if (maxDen < 1) {
        maxDen = 1;
    }
    if (!std::isfinite(x)) {
        throw std::invalid_argument("value must be finite");
    }
    bool neg = x < 0.0;
    double v = std::fabs(x);
    long long p0 = 0, q0 = 1, p1 = 1, q1 = 0;
    double rest = v;
    for (int iter = 0; iter < 64; ++iter) {
        double a = std::floor(rest);
        if (a > 9.0e15) {
            break;
        }
        long long ai = static_cast<long long>(a);
        long long q2 = q0 + ai * q1;
        if (q2 > maxDen) {
            long long k = (maxDen - q0) / q1;
            long long ps = p0 + k * p1;
            long long qs = q0 + k * q1;
            double errConv = std::fabs(v - static_cast<double>(p1) / static_cast<double>(q1));
            double errSemi = std::fabs(v - static_cast<double>(ps) / static_cast<double>(qs));
            if (errSemi < errConv) {
                p1 = ps;
                q1 = qs;
            }
            break;
        }
        long long p2 = p0 + ai * p1;
        p0 = p1;
        q0 = q1;
        p1 = p2;
        q1 = q2;
        double frac = rest - a;
        if (frac < 1e-12) {
            break;
        }
        rest = 1.0 / frac;
    }
    Ratio r{neg ? -p1 : p1, q1};
    if (r.num == 0) {
        r.den = 1;
    }
    return r;
}

namespace {

double bez1(double a, double b, double t)
{
    // one coordinate of a cubic from (0) through a, b to (1)
    double u = 1.0 - t;
    return 3.0 * u * u * t * a + 3.0 * u * t * t * b + t * t * t;
}

double bez1Slope(double a, double b, double t)
{
    double u = 1.0 - t;
    return 3.0 * u * u * a + 6.0 * u * t * (b - a) + 3.0 * t * t * (1.0 - b);
}

} // namespace

// Easing curve from (0,0) to (1,1) with control points (x1,y1) and (x2,y2),
// x1 and x2 in [0,1]. Returns y for a given x: the curve parameter is found
// by Newton steps, falling back to bisection when the slope is too flat or a
// step leaves [0,1].
double easeAt(double x1, double y1, double x2, double y2, double x)
{
    if (x <= 0.0) {
        return 0.0;
    }
    if (x >= 1.0) {
        return 1.0;
    }
    if (x1 < 0.0 || x1 > 1.0 || x2 < 0.0 || x2 > 1.0) {
        throw std::invalid_argument("control x outside [0,1]");
    }
    double t = x;
    bool solved = false;
    for (int i = 0; i < 8; ++i) {
        double err = bez1(x1, x2, t) - x;
        if (std::fabs(err) < 1e-7) {
            solved = true;
            break;
        }
        double d = bez1Slope(x1, x2, t);
        if (std::fabs(d) < 1e-6) {
            break;
        }
        double nt = t - err / d;
        if (nt < 0.0 || nt > 1.0) {
            break;
        }
        t = nt;
    }
    if (!solved) {
        double lo = 0.0;
        double hi = 1.0;
        t = x;
        for (int i = 0; i < 60; ++i) {
            double v = bez1(x1, x2, t);
            if (std::fabs(v - x) < 1e-7) {
                break;
            }
            if (v < x) {
                lo = t;
            } else {
                hi = t;
            }
            t = (lo + hi) / 2.0;
        }
    }
    return bez1(y1, y2, t);
}

struct LineFit {
    double slope = 0.0;
    double intercept = 0.0;
    double r2 = 0.0;
    bool ok = false;
};

// Least-squares straight line through (x, y) pairs. Needs at least two
// distinct x values. r2 is 1 when every y is equal (a perfect flat fit).
LineFit fitLine(const std::vector<double>& xs, const std::vector<double>& ys)
{
    LineFit f;
    const std::size_t n = std::min(xs.size(), ys.size());
    if (n < 2) {
        return f;
    }
    double mx = 0.0;
    double my = 0.0;
    for (std::size_t i = 0; i < n; ++i) {
        mx += xs[i];
        my += ys[i];
    }
    mx /= static_cast<double>(n);
    my /= static_cast<double>(n);
    double sxx = 0.0;
    double sxy = 0.0;
    double syy = 0.0;
    for (std::size_t i = 0; i < n; ++i) {
        double dx = xs[i] - mx;
        double dy = ys[i] - my;
        sxx += dx * dx;
        sxy += dx * dy;
        syy += dy * dy;
    }
    if (sxx <= 0.0) {
        return f;
    }
    f.slope = sxy / sxx;
    f.intercept = my - f.slope * mx;
    f.r2 = syy <= 0.0 ? 1.0 : (sxy * sxy) / (sxx * syy);
    f.ok = true;
    return f;
}

// Median of each full window of 'width' consecutive values (the mean of the
// two middle values when width is even). Fewer values than the width give
// an empty result.
std::vector<double> slidingMedian(const std::vector<double>& v, std::size_t width)
{
    std::vector<double> out;
    if (width == 0 || v.size() < width) {
        return out;
    }
    std::multiset<double> win(v.begin(), v.begin() + static_cast<std::ptrdiff_t>(width));
    auto mid = std::next(win.begin(), static_cast<std::ptrdiff_t>((width - 1) / 2));
    auto report = [&]() {
        if (width % 2 == 1) {
            out.push_back(*mid);
        } else {
            out.push_back((*mid + *std::next(mid)) / 2.0);
        }
    };
    report();
    for (std::size_t i = width; i < v.size(); ++i) {
        // rebuild the middle pointer simply; windows are short in practice
        win.insert(v[i]);
        win.erase(win.find(v[i - width]));
        mid = std::next(win.begin(), static_cast<std::ptrdiff_t>((width - 1) / 2));
        report();
    }
    return out;
}

enum class StepRounding { NearestAway, NearestEven, Down, Up, TowardZero };

// Rounds x to a multiple of a positive step with the chosen rule. Ties are
// decided on the quotient x / step with a small tolerance.
double roundToStep(double x, double step, StepRounding mode)
{
    if (!(step > 0.0)) {
        throw std::invalid_argument("step must be positive");
    }
    double q = x / step;
    double r = 0.0;
    switch (mode) {
    case StepRounding::Down:
        r = std::floor(q + 1e-9);
        break;
    case StepRounding::Up:
        r = std::ceil(q - 1e-9);
        break;
    case StepRounding::TowardZero:
        r = q < 0.0 ? std::ceil(q - 1e-9) : std::floor(q + 1e-9);
        break;
    case StepRounding::NearestAway: {
        double f = std::floor(q);
        double frac = q - f;
        if (std::fabs(frac - 0.5) < 1e-9) {
            r = q < 0.0 ? f : f + 1.0;
        } else {
            r = std::floor(q + 0.5);
        }
        break;
    }
    case StepRounding::NearestEven: {
        double f = std::floor(q);
        double frac = q - f;
        if (std::fabs(frac - 0.5) < 1e-9) {
            r = std::fmod(f, 2.0) == 0.0 ? f : f + 1.0;
        } else {
            r = std::floor(q + 0.5);
        }
        break;
    }
    }
    double result = r * step;
    return result == 0.0 ? 0.0 : result;
}

// Lookup in a table of (x, y) points with strictly increasing x: linear
// between points, held flat beyond the ends. An empty table or one that is
// not strictly increasing is rejected.
double tableLookup(const std::vector<std::pair<double, double>>& table, double x)
{
    if (table.empty()) {
        throw std::invalid_argument("empty table");
    }
    for (std::size_t i = 1; i < table.size(); ++i) {
        if (!(table[i].first > table[i - 1].first)) {
            throw std::invalid_argument("table x must increase");
        }
    }
    if (x <= table.front().first) {
        return table.front().second;
    }
    if (x >= table.back().first) {
        return table.back().second;
    }
    auto it = std::upper_bound(table.begin(), table.end(), x,
                               [](double v, const std::pair<double, double>& p) { return v < p.first; });
    const auto& hi = *it;
    const auto& lo = *(it - 1);
    double t = (x - lo.first) / (hi.first - lo.first);
    return lo.second + t * (hi.second - lo.second);
}

} // namespace pgam
