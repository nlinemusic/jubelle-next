#include <vector>
#include <cmath>

struct Point { double x, y; };
struct AreaCenter { double area; Point center; };

AreaCenter polygonAreaCenter(const std::vector<Point>& corners) {
    if (corners.empty()) return {0, {0, 0}};
    long double area2 = 0, x = 0, y = 0;
    const Point origin = corners.front();
    for (std::size_t i = 0; i < corners.size(); ++i) {
        const Point a = corners[i], b = corners[(i + 1) % corners.size()];
        long double ax = a.x-origin.x, ay = a.y-origin.y;
        long double bx = b.x-origin.x, by = b.y-origin.y;
        long double weight = ax*by - ay*bx;
        area2 += weight;
        x += (ax+bx)*weight;
        y += (ay+by)*weight;
    }
    if (std::abs(area2) <= 1e-12L) {
        x = y = 0;
        for (Point p : corners) { x += p.x; y += p.y; }
        return {double(area2 / 2), {double(x/corners.size()), double(y/corners.size())}};
    }
    return {double(area2/2), {double(origin.x + x/(3*area2)), double(origin.y + y/(3*area2))}};
}
