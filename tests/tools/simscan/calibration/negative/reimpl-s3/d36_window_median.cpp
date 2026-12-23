// Description 36: median of every full sliding window.
#include <algorithm>
#include <cstddef>
#include <vector>

namespace reimpl_s3 {

std::vector<double> window_medians(const std::vector<double>& values, std::size_t width) {
    std::vector<double> out;
    if (width == 0 || values.size() < width) return out;

    // Keep the current window sorted; replace one value per step.
    std::vector<double> window(values.begin(), values.begin() + static_cast<std::ptrdiff_t>(width));
    std::sort(window.begin(), window.end());

    auto median = [&window, width]() {
        const std::size_t half = width / 2;
        if (width % 2 == 1) return window[half];
        return (window[half - 1] + window[half]) / 2;
    };

    out.reserve(values.size() - width + 1);
    out.push_back(median());
    for (std::size_t i = width; i < values.size(); ++i) {
        const double leaving = values[i - width];
        window.erase(std::lower_bound(window.begin(), window.end(), leaving));
        window.insert(std::upper_bound(window.begin(), window.end(), values[i]), values[i]);
        out.push_back(median());
    }
    return out;
}

}  // namespace reimpl_s3

#ifdef REIMPL_S3_CHECK
#include "check.h"
int main() {
    using reimpl_s3::window_medians;
    auto a = window_medians({1, 3, 2, 6, 5, 4}, 3);
    CHECK(a.size() == 4 && a[0] == 2 && a[1] == 3 && a[2] == 5 && a[3] == 5);
    auto b = window_medians({1, 2, 3, 4}, 2);
    CHECK(b.size() == 3 && b[0] == 1.5 && b[2] == 3.5);
    CHECK(window_medians({1, 2}, 3).empty());
    CHECK(window_medians({1, 2}, 0).empty());
    auto c = window_medians({5, 5, 5}, 3);
    CHECK(c.size() == 1 && c[0] == 5);
    return CHECK_RESULT();
}
#endif
