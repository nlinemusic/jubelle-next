// Pseudo-foreign calibration code (invented for the scanner's self-test).
// Shapes slurs and ties as cubic curves that clear the notes underneath.

#include "alpha/slur_shaper.h"

#include <algorithm>
#include <cmath>
#include <vector>

#include "alpha/geometry.h"

namespace alpha {

namespace {

double heightFor(double span, const SlurStyle& style)
{
    // Short slurs are flat; long ones rise with the square root of their
    // length, capped by the style's maximum height.
    double h = style.minHeight + style.heightFactor * std::sqrt(std::max(0.0, span));
    return std::min(h, style.maxHeight);
}

} // namespace

SlurShape SlurShaper::initial(const PointF& start, const PointF& end, bool above) const
{
    SlurShape s;
    s.start = start;
    s.end = end;
    double span = end.x - start.x;
    double h = heightFor(span, style_) * (above ? -1.0 : 1.0);
    double inset = std::clamp(span * style_.controlInset, 0.5, span * 0.45);
    s.c1 = PointF{start.x + inset, start.y + h};
    s.c2 = PointF{end.x - inset, end.y + h};
    s.above = above;
    return s;
}

double SlurShaper::collisionDepth(const SlurShape& s, const std::vector<RectF>& obstacles) const
{
    // How far the curve's inner edge cuts into the deepest obstacle,
    // measured vertically at sampled points along the curve.
    double worst = 0.0;
    const int samples = 32;
    for (int i = 1; i < samples; ++i) {
        double t = static_cast<double>(i) / samples;
        double x = cubicAt(s.start.x, s.c1.x, s.c2.x, s.end.x, t);
        double y = cubicAt(s.start.y, s.c1.y, s.c2.y, s.end.y, t);
        for (const RectF& r : obstacles) {
            if (x < r.left || x > r.right) {
                continue;
            }
            double depth = s.above ? (y + style_.clearance) - r.top : r.bottom - (y - style_.clearance);
            worst = std::max(worst, depth);
        }
    }
    return worst;
}

SlurShape SlurShaper::fit(const PointF& start, const PointF& end, bool above,
                          const std::vector<RectF>& obstacles) const
{
    SlurShape s = initial(start, end, above);
    double dir = above ? -1.0 : 1.0;
    // First raise the control points (keeps the ends on the notes); if that
    // reaches the maximum height, also move the end points outward.
    for (int round = 0; round < style_.maxRounds; ++round) {
        double depth = collisionDepth(s, obstacles);
        if (depth <= 0.0) {
            break;
        }
        double lift = std::min(depth * 1.25, style_.maxStep);
        double currentHeight = std::fabs(s.c1.y - s.start.y);
        if (currentHeight + lift <= style_.maxHeight * 1.5) {
            s.c1.y += dir * lift;
            s.c2.y += dir * lift;
        } else {
            s.start.y += dir * lift * 0.5;
            s.end.y += dir * lift * 0.5;
        }
        s.adjusted = true;
    }
    return s;
}

std::vector<PointF> SlurShaper::outline(const SlurShape& s, int segments) const
{
    // The slur is drawn as a filled shape: the outer curve and an inner curve
    // pulled towards the chord by the mid thickness, meeting at thin ends.
    std::vector<PointF> pts;
    double dir = s.above ? 1.0 : -1.0;
    for (int i = 0; i <= segments; ++i) {
        double t = static_cast<double>(i) / segments;
        pts.push_back(PointF{cubicAt(s.start.x, s.c1.x, s.c2.x, s.end.x, t),
                             cubicAt(s.start.y, s.c1.y, s.c2.y, s.end.y, t)});
    }
    for (int i = segments; i >= 0; --i) {
        double t = static_cast<double>(i) / segments;
        double thick = style_.endThickness + (style_.midThickness - style_.endThickness) * std::sin(t * 3.14159265358979);
        pts.push_back(PointF{cubicAt(s.start.x, s.c1.x, s.c2.x, s.end.x, t),
                             cubicAt(s.start.y, s.c1.y, s.c2.y, s.end.y, t) + dir * thick});
    }
    return pts;
}

TiePlacement placeTie(const PointF& left, const PointF& right, bool stemUp, bool inChord, int chordIndex,
                      int chordSize)
{
    // Ties curve away from the stem; inside a chord the outer ties follow the
    // stem rule and inner ties curve towards the nearer outside.
    TiePlacement p;
    if (!inChord || chordSize <= 1) {
        p.above = !stemUp;
    } else if (chordIndex == 0) {
        p.above = false;
    } else if (chordIndex == chordSize - 1) {
        p.above = true;
    } else {
        p.above = chordIndex >= chordSize / 2;
    }
    double gap = 0.2;
    p.start = PointF{left.x + gap, left.y + (p.above ? -0.25 : 0.25)};
    p.end = PointF{right.x - gap, right.y + (p.above ? -0.25 : 0.25)};
    return p;
}

} // namespace alpha
