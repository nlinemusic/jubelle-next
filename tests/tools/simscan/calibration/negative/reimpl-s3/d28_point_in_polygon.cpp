// Description 28: inside / on the boundary / outside a polygon (even-odd rule).
#include <algorithm>
#include <cmath>
#include <cstddef>
#include <vector>

namespace reimpl_s3 {

struct Pt {
    double x = 0;
    double y = 0;
};

enum class Where { Outside, Boundary, Inside };

namespace {

double distance_point_segment(Pt p, Pt a, Pt b) {
    const double dx = b.x - a.x;
    const double dy = b.y - a.y;
    const double len2 = dx * dx + dy * dy;
    double t = 0;
    if (len2 > 0) t = std::clamp(((p.x - a.x) * dx + (p.y - a.y) * dy) / len2, 0.0, 1.0);
    const double qx = a.x + t * dx - p.x;
    const double qy = a.y + t * dy - p.y;
    return std::sqrt(qx * qx + qy * qy);
}

}  // namespace

Where locate_point(const std::vector<Pt>& corners, Pt p, double tolerance) {
    const std::size_t n = corners.size();
    if (n == 0) return Where::Outside;

    for (std::size_t i = 0; i < n; ++i) {
        const Pt a = corners[i];
        const Pt b = corners[(i + 1) % n];
        if (distance_point_segment(p, a, b) <= tolerance) return Where::Boundary;
    }
    if (n < 3) return Where::Outside;

    bool inside = false;
    for (std::size_t i = 0, j = n - 1; i < n; j = i++) {
        const Pt a = corners[i];
        const Pt b = corners[j];
        if ((a.y > p.y) != (b.y > p.y)) {
            const double x_at = a.x + (p.y - a.y) * (b.x - a.x) / (b.y - a.y);
            if (p.x < x_at) inside = !inside;
        }
    }
    return inside ? Where::Inside : Where::Outside;
}

}  // namespace reimpl_s3

#ifdef REIMPL_S3_CHECK
#include "check.h"
int main() {
    using namespace reimpl_s3;
    const std::vector<Pt> square = {{0, 0}, {4, 0}, {4, 4}, {0, 4}};
    CHECK(locate_point(square, {2, 2}, 1e-9) == Where::Inside);
    CHECK(locate_point(square, {5, 2}, 1e-9) == Where::Outside);
    CHECK(locate_point(square, {4, 1}, 1e-9) == Where::Boundary);
    CHECK(locate_point(square, {0, 0}, 1e-9) == Where::Boundary);
    const std::vector<Pt> edge = {{0, 0}, {2, 0}};
    CHECK(locate_point(edge, {1, 0}, 1e-9) == Where::Boundary);
    CHECK(locate_point(edge, {1, 1}, 1e-9) == Where::Outside);
    CHECK(locate_point({}, {0, 0}, 1) == Where::Outside);
    const std::vector<Pt> bow = {{0, 0}, {4, 4}, {4, 0}, {0, 4}};
    CHECK(locate_point(bow, {3, 2}, 1e-9) == Where::Inside);
    CHECK(locate_point(bow, {2, 1}, 1e-9) == Where::Outside);
    return CHECK_RESULT();
}
#endif
