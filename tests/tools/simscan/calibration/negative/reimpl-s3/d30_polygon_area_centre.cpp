// Description 30: signed area and centre of area of a polygon.
#include <cmath>
#include <cstddef>
#include <vector>

namespace reimpl_s3 {

struct Corner {
    double x = 0;
    double y = 0;
};

struct AreaCentre {
    double area = 0;
    double cx = 0;
    double cy = 0;
};

AreaCentre polygon_area_centre(const std::vector<Corner>& poly) {
    AreaCentre r;
    const std::size_t n = poly.size();
    if (n == 0) return r;

    double twice_area = 0;
    double sx = 0;
    double sy = 0;
    for (std::size_t i = 0; i < n; ++i) {
        const Corner& p = poly[i];
        const Corner& q = poly[(i + 1) % n];
        const double w = p.x * q.y - q.x * p.y;
        twice_area += w;
        sx += (p.x + q.x) * w;
        sy += (p.y + q.y) * w;
    }
    r.area = twice_area / 2;

    if (std::fabs(r.area) < 1e-12) {
        for (const Corner& c : poly) {
            r.cx += c.x;
            r.cy += c.y;
        }
        r.cx /= static_cast<double>(n);
        r.cy /= static_cast<double>(n);
        return r;
    }
    r.cx = sx / (3 * twice_area);
    r.cy = sy / (3 * twice_area);
    return r;
}

}  // namespace reimpl_s3

#ifdef REIMPL_S3_CHECK
#include "check.h"
int main() {
    using namespace reimpl_s3;
    auto sq = polygon_area_centre({{0, 0}, {2, 0}, {2, 2}, {0, 2}});
    CHECK(std::fabs(sq.area - 4) < 1e-12 && std::fabs(sq.cx - 1) < 1e-12 && std::fabs(sq.cy - 1) < 1e-12);
    auto cw = polygon_area_centre({{0, 0}, {0, 2}, {2, 2}, {2, 0}});
    CHECK(std::fabs(cw.area + 4) < 1e-12 && std::fabs(cw.cx - 1) < 1e-12);
    auto flat = polygon_area_centre({{0, 0}, {1, 0}, {2, 0}});
    CHECK(flat.area == 0 && std::fabs(flat.cx - 1) < 1e-12 && flat.cy == 0);
    auto none = polygon_area_centre({});
    CHECK(none.area == 0 && none.cx == 0 && none.cy == 0);
    auto tri = polygon_area_centre({{0, 0}, {3, 0}, {0, 3}});
    CHECK(std::fabs(tri.cx - 1) < 1e-12 && std::fabs(tri.cy - 1) < 1e-12);
    return CHECK_RESULT();
}
#endif
