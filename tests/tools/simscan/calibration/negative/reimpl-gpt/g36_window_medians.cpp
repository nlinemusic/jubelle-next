#include <algorithm>
#include <vector>

std::vector<double> slidingMedians(const std::vector<double>& values, std::size_t width) {
    std::vector<double> result;
    if (!width || values.size() < width) return result;
    std::vector<double> window(width);
    for (std::size_t i = 0; i <= values.size()-width; ++i) {
        std::copy_n(values.begin() + i, width, window.begin());
        auto mid = window.begin() + width/2;
        std::nth_element(window.begin(), mid, window.end());
        double median = *mid;
        if (width % 2 == 0) median = median/2 + *std::max_element(window.begin(), mid)/2;
        result.push_back(median);
    }
    return result;
}
