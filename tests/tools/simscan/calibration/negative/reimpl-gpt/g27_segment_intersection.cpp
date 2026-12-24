#include <algorithm>
#include <cmath>

struct Point { double x, y; };
struct Intersection {
    enum Kind { None, Single, Overlap } kind;
    Point first{}, last{};
};

Intersection segmentIntersection(Point a, Point b, Point c, Point d, double tolerance) {
    const double eps = std::max(0.0, tolerance);
    auto sub = [](Point p, Point q) { return Point{p.x - q.x, p.y - q.y}; };
    auto dot = [](Point p, Point q) { return p.x * q.x + p.y * q.y; };
    auto cross = [](Point p, Point q) { return p.x * q.y - p.y * q.x; };
    auto norm = [](Point p) { return std::hypot(p.x, p.y); };
    auto at = [](Point p, Point v, double t) { return Point{p.x + t*v.x, p.y + t*v.y}; };
    Point u = sub(b, a), v = sub(d, c), w = sub(c, a);
    double lenU = norm(u), lenV = norm(v);
    auto on = [&](Point p, Point q, Point r) {
        Point dir = sub(r, q);
        double sq = dot(dir, dir);
        double t = sq == 0 ? 0 : std::clamp(dot(sub(p, q), dir) / sq, 0.0, 1.0);
        return norm(sub(p, at(q, dir, t))) <= eps;
    };
    if (lenU == 0) return on(a, c, d) ? Intersection{Intersection::Single, a, a}
                                      : Intersection{Intersection::None};
    if (lenV == 0) return on(c, a, b) ? Intersection{Intersection::Single, c, c}
                                      : Intersection{Intersection::None};
    if (std::abs(cross(w, u)) <= eps * lenU &&
        std::abs(cross(sub(d, a), u)) <= eps * lenU) {
        double x = dot(w, u) / dot(u, u);
        double y = dot(sub(d, a), u) / dot(u, u);
        double low = std::max(0.0, std::min(x, y));
        double high = std::min(1.0, std::max(x, y));
        if ((low - high) * lenU > eps) return {Intersection::None};
        if ((high - low) * lenU <= eps) {
            Point p = at(a, u, std::clamp((low + high) / 2, 0.0, 1.0));
            return {Intersection::Single, p, p};
        }
        return {Intersection::Overlap, at(a, u, low), at(a, u, high)};
    }
    double det = cross(u, v);
    if (det == 0) return {Intersection::None};
    double t = cross(w, v) / det, s = cross(w, u) / det;
    if (t < -eps/lenU || t > 1 + eps/lenU ||
        s < -eps/lenV || s > 1 + eps/lenV) return {Intersection::None};
    Point p = at(a, u, std::clamp(t, 0.0, 1.0));
    return {Intersection::Single, p, p};
}
