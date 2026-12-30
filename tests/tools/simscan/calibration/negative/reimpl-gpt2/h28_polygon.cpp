#include <algorithm>
#include <vector>
#include <cmath>

struct Vertex { double x, y; };
enum class Location { outside, boundary, inside };

Location locate(Vertex p, const std::vector<Vertex>& polygon, double tolerance) {
    bool inside = false;
    for (std::size_t i = 0; i < polygon.size(); ++i) {
        auto a = polygon[i], b = polygon[(i+1) % polygon.size()];
        double dx = b.x - a.x, dy = b.y - a.y;
        double px = p.x - a.x, py = p.y - a.y;
        double square = dx*dx + dy*dy;
        double t = square == 0 ? 0 : std::clamp((px*dx + py*dy) / square, 0.0, 1.0);
        if (std::hypot(px - t*dx, py - t*dy) <= std::max(0.0, tolerance))
            return Location::boundary;
        if ((a.y > p.y) != (b.y > p.y) && px < dx * py / dy)
            inside = !inside;
    }
    return inside && polygon.size() >= 3 ? Location::inside : Location::outside;
}
