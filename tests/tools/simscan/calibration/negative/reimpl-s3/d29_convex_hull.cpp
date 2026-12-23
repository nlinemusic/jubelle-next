// Description 29: convex hull, counter-clockwise from the lowest (then leftmost) point.
#include <algorithm>
#include <cstddef>
#include <vector>

namespace reimpl_s3 {

struct P2 {
    double x = 0;
    double y = 0;
    bool operator==(const P2& o) const { return x == o.x && y == o.y; }
};

namespace {

double turn(const P2& o, const P2& a, const P2& b) {
    return (a.x - o.x) * (b.y - o.y) - (a.y - o.y) * (b.x - o.x);
}

bool lower_then_left(const P2& a, const P2& b) {
    return a.y < b.y || (a.y == b.y && a.x < b.x);
}

}  // namespace

std::vector<P2> convex_hull(std::vector<P2> pts) {
    std::sort(pts.begin(), pts.end(), [](const P2& a, const P2& b) {
        return a.x < b.x || (a.x == b.x && a.y < b.y);
    });
    pts.erase(std::unique(pts.begin(), pts.end()), pts.end());

    if (pts.size() < 3) {
        std::sort(pts.begin(), pts.end(), lower_then_left);
        return pts;
    }

    // Monotone chain over x; points on a straight stretch are dropped.
    std::vector<P2> hull(2 * pts.size());
    std::size_t k = 0;
    for (const P2& p : pts) {
        while (k >= 2 && turn(hull[k - 2], hull[k - 1], p) <= 0) --k;
        hull[k++] = p;
    }
    const std::size_t lower_size = k + 1;
    for (std::size_t i = pts.size() - 1; i-- > 0;) {
        while (k >= lower_size && turn(hull[k - 2], hull[k - 1], pts[i]) <= 0) --k;
        hull[k++] = pts[i];
    }
    hull.resize(k - 1);

    const auto start = std::min_element(hull.begin(), hull.end(), lower_then_left);
    std::rotate(hull.begin(), start, hull.end());
    return hull;
}

}  // namespace reimpl_s3

#ifdef REIMPL_S3_CHECK
#include "check.h"
int main() {
    using namespace reimpl_s3;
    auto h = convex_hull({{0, 0}, {2, 0}, {1, 1}, {2, 2}, {0, 2}, {1, 0}, {2, 2}});
    CHECK(h.size() == 4);
    CHECK(h[0] == (P2{0, 0}) && h[1] == (P2{2, 0}) && h[2] == (P2{2, 2}) && h[3] == (P2{0, 2}));
    auto line = convex_hull({{3, 3}, {1, 1}, {2, 2}, {0, 0}});
    CHECK(line.size() == 2 && line[0] == (P2{0, 0}) && line[1] == (P2{3, 3}));
    auto two = convex_hull({{5, 1}, {0, 2}, {5, 1}});
    CHECK(two.size() == 2 && two[0] == (P2{5, 1}));
    auto tri = convex_hull({{1, 0}, {3, 0}, {0, 0.5}, {4, 3}});
    CHECK(tri.size() == 4 && tri[0] == (P2{1, 0}));
    auto low = convex_hull({{5, -1}, {0, 0}, {6, 4}, {-3, 2}});
    CHECK(low[0] == (P2{5, -1}) && low[1] == (P2{6, 4}));
    return CHECK_RESULT();
}
#endif
