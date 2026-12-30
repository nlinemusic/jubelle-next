#include <vector>
#include <cmath>

struct Coordinate { double x, y; };
struct AreaInfo { double area; Coordinate centre; };

AreaInfo measurePolygon(const std::vector<Coordinate>& polygon, double epsilon = 1e-12) {
    if (polygon.empty())
        return {0, {0, 0}};
    auto origin = polygon.front();
    long double twiceArea = 0, mx = 0, my = 0, sumX = 0, sumY = 0;
    for (std::size_t i = 0; i < polygon.size(); ++i) {
        auto a = polygon[i], b = polygon[(i+1) % polygon.size()];
        long double x = a.x - origin.x, y = a.y - origin.y;
        long double u = b.x - origin.x, v = b.y - origin.y;
        long double cross = x*v - y*u;
        twiceArea += cross;
        mx += (x+u)*cross;
        my += (y+v)*cross;
        sumX += x;
        sumY += y;
    }
    double area = static_cast<double>(twiceArea / 2);
    bool flat = std::abs(area) <= std::abs(epsilon);
    long double cx = flat ? sumX / polygon.size() : mx / (3 * twiceArea);
    long double cy = flat ? sumY / polygon.size() : my / (3 * twiceArea);
    return {area, {double(origin.x + cx), double(origin.y + cy)}};
}
