#include <vector>
#include <algorithm>
#include <optional>
#include <limits>

struct Spring { double rest, minimum, stiffness; };

std::optional<double> stretchingForce(const std::vector<Spring>& springs, double target) {
    if (springs.empty())
        return target == 0 ? std::optional<double>(0) : std::nullopt;
    double floor = 0;
    double low = std::numeric_limits<double>::infinity();
    for (auto s : springs) {
        if (s.stiffness <= 0)
            return std::nullopt;
        floor += s.minimum;
        low = std::min(low, (s.minimum - s.rest) * s.stiffness);
    }
    if (target < floor)
        return std::nullopt;
    if (target == floor)
        return low;
    double high = low;
    for (auto s : springs)
        high = std::max(high, (s.minimum + (target - floor) - s.rest) * s.stiffness);
    for (int i = 0; i < 100; ++i) {
        double mid = low * 0.5 + high * 0.5;
        double width = 0;
        for (auto s : springs)
            width += std::max(s.minimum, s.rest + mid / s.stiffness);
        if (width < target)
            low = mid;
        else
            high = mid;
    }
    return high;
}
