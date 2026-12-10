// Negative control for SPEC-906-R-104 (a), description 11.
// Written by session T-M01-04b from the plain-language description only.
#include <cmath>
#include <vector>

namespace calib_s2 {

struct HeadPoint {
    double x;
    double y; // staff spaces, positive = up
};

// 'up' says whether the stems point up (inner notes bulge upwards past the
// line) or down.
double pickBeamSlope(const std::vector<HeadPoint>& heads, bool stemsUp,
                     double maxSlope, double shortBeamWidth)
{
    if (heads.size() < 2)
        return 0.0;
    const HeadPoint& a = heads.front();
    const HeadPoint& b = heads.back();
    const double dx = b.x - a.x;
    if (dx <= 0.0 || a.y == b.y)
        return 0.0;

    const double slope = (b.y - a.y) / dx;
    for (std::size_t i = 1; i + 1 < heads.size(); ++i) {
        const double onLine = a.y + slope * (heads[i].x - a.x);
        const bool beyond = stemsUp ? heads[i].y > onLine : heads[i].y < onLine;
        if (beyond)
            return 0.0;
    }

    double limit = maxSlope;
    if (dx < shortBeamWidth)
        limit *= 0.5;
    if (std::fabs(slope) > limit)
        return std::copysign(limit, slope);
    return slope;
}

} // namespace calib_s2
