#include <complex>
#include <algorithm>
#include <vector>

using Point = std::complex<double>;

// The number of returned points distinguishes no contact, a point and an overlap.
std::vector<Point> segmentContact(Point a, Point b, Point c, Point d, double tolerance) {
    double eps = std::max(0.0, tolerance);
    auto dot = [](Point u, Point v) { return (std::conj(u) * v).real(); };
    auto cross = [](Point u, Point v) { return (std::conj(u) * v).imag(); };
    auto near = [&](Point p, Point x, Point y) {
        Point delta = y - x;
        double t = x == y ? 0 : std::clamp(dot(p-x, delta) / std::norm(delta), 0.0, 1.0);
        return std::abs(p - (x + t * delta)) <= eps;
    };
    if (a == b)
        return near(a,c,d) ? std::vector<Point>{a} : std::vector<Point>{};
    if (c == d)
        return near(c,a,b) ? std::vector<Point>{c} : std::vector<Point>{};

    Point u = b-a, v = d-c;
    double length = std::abs(u);
    if (std::abs(cross(u,c-a)) <= eps * length && std::abs(cross(u,d-a)) <= eps * length) {
        Point axis = u / length;
        double left = dot(c-a, axis), right = dot(d-a, axis);
        if (left > right)
            std::swap(left, right);
        left = std::max(0.0, left);
        right = std::min(length, right);
        if (right - left > eps)
            return {a + left * axis, a + right * axis};
        if (left <= right)
            return {a + (left + right) * 0.5 * axis};
    }
    double determinant = cross(u,v);
    if (determinant != 0) {
        double t = cross(c-a,v) / determinant;
        double s = cross(c-a,u) / determinant;
        if (t >= 0 && t <= 1 && s >= 0 && s <= 1)
            return {a + t*u};
    }
    if (near(a,c,d)) return {a};
    if (near(b,c,d)) return {b};
    if (near(c,a,b)) return {c};
    if (near(d,a,b)) return {d};
    return {};
}
