// Description 38: piecewise-linear lookup in a table of (x, y) points.
#include <algorithm>
#include <cstddef>
#include <optional>
#include <utility>
#include <vector>

namespace reimpl_s3 {

class LinearTable {
public:
    static std::optional<LinearTable> make(std::vector<std::pair<double, double>> points) {
        if (points.empty()) return std::nullopt;
        for (std::size_t i = 1; i < points.size(); ++i) {
            if (!(points[i].first > points[i - 1].first)) return std::nullopt;
        }
        LinearTable t;
        t.points_ = std::move(points);
        return t;
    }

    double at(double x) const {
        if (x <= points_.front().first) return points_.front().second;
        if (x >= points_.back().first) return points_.back().second;
        const auto upper = std::upper_bound(
            points_.begin(), points_.end(), x,
            [](double v, const std::pair<double, double>& p) { return v < p.first; });
        const auto& b = *upper;
        const auto& a = *(upper - 1);
        const double f = (x - a.first) / (b.first - a.first);
        return a.second + f * (b.second - a.second);
    }

private:
    std::vector<std::pair<double, double>> points_;
};

}  // namespace reimpl_s3

#ifdef REIMPL_S3_CHECK
#include "check.h"
int main() {
    using reimpl_s3::LinearTable;
    auto t = LinearTable::make({{0, 0}, {10, 100}, {20, 50}});
    CHECK(t.has_value());
    CHECK(t->at(5) == 50);
    CHECK(t->at(15) == 75);
    CHECK(t->at(-3) == 0);
    CHECK(t->at(99) == 50);
    CHECK(t->at(10) == 100);
    CHECK(!LinearTable::make({}));
    CHECK(!LinearTable::make({{1, 1}, {1, 2}}));
    CHECK(!LinearTable::make({{2, 1}, {1, 2}}));
    auto one = LinearTable::make({{3, 7}});
    CHECK(one && one->at(0) == 7 && one->at(9) == 7);
    return CHECK_RESULT();
}
#endif
