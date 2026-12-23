// Description 31: flatten a cubic curve into straight pieces by halving.
#include <cmath>
#include <vector>

namespace reimpl_s3 {

struct CPoint {
    double x = 0;
    double y = 0;
};

namespace {

CPoint mid(CPoint a, CPoint b) { return {(a.x + b.x) / 2, (a.y + b.y) / 2}; }

double distance_to_chord(CPoint p, CPoint a, CPoint b) {
    const double dx = b.x - a.x;
    const double dy = b.y - a.y;
    const double len = std::sqrt(dx * dx + dy * dy);
    if (len == 0) return std::sqrt((p.x - a.x) * (p.x - a.x) + (p.y - a.y) * (p.y - a.y));
    return std::fabs((p.x - a.x) * dy - (p.y - a.y) * dx) / len;
}

void subdivide(CPoint p0, CPoint p1, CPoint p2, CPoint p3, double tol, int depth,
               std::vector<CPoint>& out) {
    const bool flat = distance_to_chord(p1, p0, p3) <= tol && distance_to_chord(p2, p0, p3) <= tol;
    if (flat || depth >= 16) {
        out.push_back(p3);
        return;
    }
    const CPoint a = mid(p0, p1);
    const CPoint b = mid(p1, p2);
    const CPoint c = mid(p2, p3);
    const CPoint ab = mid(a, b);
    const CPoint bc = mid(b, c);
    const CPoint centre = mid(ab, bc);
    subdivide(p0, a, ab, centre, tol, depth + 1, out);
    subdivide(centre, bc, c, p3, tol, depth + 1, out);
}

}  // namespace

std::vector<CPoint> flatten_cubic(CPoint p0, CPoint p1, CPoint p2, CPoint p3, double tolerance) {
    if (!(tolerance > 0)) tolerance = 0.001;
    std::vector<CPoint> out;
    out.push_back(p0);
    subdivide(p0, p1, p2, p3, tolerance, 0, out);
    return out;
}

}  // namespace reimpl_s3

#ifdef REIMPL_S3_CHECK
#include "check.h"
int main() {
    using namespace reimpl_s3;
    auto line = flatten_cubic({0, 0}, {1, 0}, {2, 0}, {3, 0}, 0.01);
    CHECK(line.size() == 2 && line[1].x == 3);
    auto curve = flatten_cubic({0, 0}, {0, 10}, {10, 10}, {10, 0}, 0.05);
    CHECK(curve.size() > 8 && curve.front().x == 0 && curve.back().x == 10);
    auto coarse = flatten_cubic({0, 0}, {0, 10}, {10, 10}, {10, 0}, 0);
    CHECK(coarse.size() > curve.size());
    return CHECK_RESULT();
}
#endif
