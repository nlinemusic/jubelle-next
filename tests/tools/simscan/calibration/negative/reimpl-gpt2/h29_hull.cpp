#include <vector>
#include <algorithm>
#include <utility>

using Corner = std::pair<double, double>;

std::vector<Corner> convexHull(std::vector<Corner> points) {
    std::sort(points.begin(), points.end(), [](Corner a, Corner b) {
        return a.second == b.second ? a.first < b.first : a.second < b.second;
    });
    points.erase(std::unique(points.begin(), points.end()), points.end());
    if (points.size() < 3)
        return points;
    auto turn = [](Corner a, Corner b, Corner c) {
        return (b.first-a.first)*(c.second-a.second) - (b.second-a.second)*(c.first-a.first);
    };
    std::vector<Corner> hull;
    auto chain = [&](auto begin, auto end) {
        auto base = hull.size();
        for (auto it = begin; it != end; ++it) {
            while (hull.size() >= base + 2 && turn(hull[hull.size()-2], hull.back(), *it) <= 0)
                hull.pop_back();
            hull.push_back(*it);
        }
        hull.pop_back();
    };
    chain(points.begin(), points.end());
    chain(points.rbegin(), points.rend());
    return hull;
}
