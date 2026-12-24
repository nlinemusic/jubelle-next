#include <vector>
#include <cmath>
#include <functional>

struct Point { double x, y; };

std::vector<Point> flattenCubic(Point a, Point b, Point c, Point d, double tolerance) {
    if (!(tolerance > 0)) tolerance = 0.001;
    auto midpoint = [](Point p, Point q) {
        return Point{p.x/2 + q.x/2, p.y/2 + q.y/2};
    };
    auto distance = [](Point p, Point s, Point t) {
        double dx = t.x - s.x, dy = t.y - s.y;
        double len = std::hypot(dx, dy);
        return len == 0 ? std::hypot(p.x - s.x, p.y - s.y)
            : std::abs((p.x - s.x) * dy - (p.y - s.y) * dx) / len;
    };
    std::vector<Point> result{a};
    std::function<void(Point, Point, Point, Point, int)> visit =
        [&](Point p, Point q, Point r, Point s, int depth) {
            if (depth == 16 || (distance(q, p, s) <= tolerance &&
                                distance(r, p, s) <= tolerance)) {
                result.push_back(s);
                return;
            }
            Point pq = midpoint(p, q), qr = midpoint(q, r), rs = midpoint(r, s);
            Point l = midpoint(pq, qr), m = midpoint(qr, rs);
            Point center = midpoint(l, m);
            visit(p, pq, l, center, depth + 1);
            visit(center, m, rs, s, depth + 1);
        };
    visit(a, b, c, d, 0);
    return result;
}
