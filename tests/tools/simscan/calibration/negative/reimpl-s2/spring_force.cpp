// Negative control for SPEC-906-R-104 (a), description 8.
// Written by session T-M01-04b from the plain-language description only.
#include <algorithm>
#include <vector>

namespace calib_s2 {

struct Spring {
    double restLength;
    double minLength;
    double stiffness; // > 0
};

// Length of one spring under force f: it never gets shorter than its minimum.
static double lengthUnder(const Spring& sp, double f)
{
    return std::max(sp.minLength, sp.restLength + f / sp.stiffness);
}

static double rowWidth(const std::vector<Spring>& row, double f)
{
    double w = 0.0;
    for (const Spring& sp : row)
        w += lengthUnder(sp, f);
    return w;
}

// Finds the force that makes the row 'target' wide (negative = compression).
double solveRowForce(const std::vector<Spring>& row, double target, int iterations = 60)
{
    if (row.empty())
        return 0.0;
    double lo = -1.0;
    double hi = 1.0;
    // Widen the bracket until it contains the target (width is monotone in f).
    for (int n = 0; n < 200 && rowWidth(row, lo) > target; ++n) {
        if (rowWidth(row, lo * 2.0) == rowWidth(row, lo))
            break; // every spring is at its minimum already
        lo *= 2.0;
    }
    for (int n = 0; n < 200 && rowWidth(row, hi) < target; ++n)
        hi *= 2.0;

    for (int n = 0; n < iterations; ++n) {
        const double mid = 0.5 * (lo + hi);
        if (rowWidth(row, mid) < target)
            lo = mid;
        else
            hi = mid;
    }
    return 0.5 * (lo + hi);
}

} // namespace calib_s2
