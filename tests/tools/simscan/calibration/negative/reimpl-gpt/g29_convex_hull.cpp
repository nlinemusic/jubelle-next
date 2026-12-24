#include <algorithm>
#include <vector>

struct Point { double x, y; };

std::vector<Point> convexHull(std::vector<Point> points) {
    auto less = [](Point a, Point b) {
        return a.y != b.y ? a.y < b.y : a.x < b.x;
    };
    std::sort(points.begin(), points.end(), less);
    points.erase(std::unique(points.begin(), points.end(), [](Point a, Point b) {
        return a.x == b.x && a.y == b.y;
    }), points.end());
    if (points.size() < 3) return points;
    auto turn = [](Point a, Point b, Point c) {
        return (b.x - a.x)*(c.y - a.y) - (b.y - a.y)*(c.x - a.x);
    };
    auto chain = [&](auto first, auto last) {
        std::vector<Point> result;
        for (; first != last; ++first) {
            while (result.size() > 1 && turn(result[result.size() - 2],
                 result.back(), *first) <= 0) result.pop_back();
            result.push_back(*first);
        }
        return result;
    };
    auto right = chain(points.begin(), points.end());
    auto left = chain(points.rbegin(), points.rend());
    right.pop_back();
    left.pop_back();
    right.insert(right.end(), left.begin(), left.end());
    return right;
}
