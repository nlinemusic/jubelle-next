#include <string>
#include <vector>
#include <algorithm>
#include <numeric>
#include <cstdint>

std::int64_t editDistance(const std::string& a, const std::string& b, int limit) {
    if (limit < 0) return 0;
    std::size_t m = a.size(), n = b.size(), k = limit;
    const std::int64_t excess = static_cast<std::int64_t>(limit) + 1;
    if (std::max(m, n) - std::min(m, n) > k) return excess;
    std::vector<std::int64_t> prev(n + 1, excess), row(n + 1);
    for (std::size_t j = 0; j <= std::min(n, k); ++j) prev[j] = j;
    for (std::size_t i = 1; i <= m; ++i) {
        std::size_t lo = i > k ? i - k : 0;
        std::size_t hi = std::min(n, i + k);
        row[lo] = excess;
        if (lo == 0) row[0] = i;
        else row[lo - 1] = excess;
        std::int64_t best = row[lo];
        for (std::size_t j = std::max<std::size_t>(1, lo); j <= hi; ++j) {
            row[j] = std::min({prev[j] + 1, row[j - 1] + 1,
                               prev[j - 1] + (a[i - 1] != b[j - 1]), excess});
            best = std::min(best, row[j]);
        }
        if (best > limit) return excess;
        if (hi < n) row[hi + 1] = excess;
        prev.swap(row);
    }
    return prev[n];
}
