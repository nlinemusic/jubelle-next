#include <vector>
#include <cmath>
#include <algorithm>

struct Point { double x, y; };
enum class Location { Outside, Boundary, Inside };

Location pointInPolygon(Point point, const std::vector<Point>& polygon, double tolerance) {
    bool inside = false;
    double eps = std::max(0.0, tolerance);
    for (std::size_t i = 0; i < polygon.size(); ++i) {
        Point a = polygon[i], b = polygon[(i + 1) % polygon.size()];
        double dx = b.x - a.x, dy = b.y - a.y;
        double square = dx*dx + dy*dy;
        double t = square == 0 ? 0.0 :
            std::clamp(((point.x-a.x)*dx + (point.y-a.y)*dy)/square, 0.0, 1.0);
        if (std::hypot(point.x - (a.x+t*dx), point.y - (a.y+t*dy)) <= eps)
            return Location::Boundary;
        if ((a.y > point.y) != (b.y > point.y)) {
            double crossing = a.x + (point.y - a.y) * dx / dy;
            if (point.x < crossing) inside = !inside;
        }
    }
    return polygon.size() >= 3 && inside ? Location::Inside : Location::Outside;
}
