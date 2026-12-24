#include <vector>
#include <string>
#include <algorithm>
#include <cstdint>

std::string compactNumbers(std::vector<int> values) {
    std::sort(values.begin(), values.end());
    values.erase(std::unique(values.begin(), values.end()), values.end());
    std::string result;
    auto append = [&](const std::string& s) {
        if (!result.empty()) result += ", ";
        result += s;
    };
    for (std::size_t i = 0; i < values.size();) {
        std::size_t j = i + 1;
        while (j < values.size() && std::int64_t(values[j]) - values[j - 1] == 1) ++j;
        if (j - i >= 3)
            append(std::to_string(values[i]) + "-" + std::to_string(values[j - 1]));
        else for (auto k = i; k < j; ++k) append(std::to_string(values[k]));
        i = j;
    }
    return result;
}
