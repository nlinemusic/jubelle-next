#include <vector>
#include <string_view>
#include <algorithm>
#include <numeric>

std::size_t editDistance(std::string_view a, std::string_view b, int limit) {
    if (limit < 0)
        return 0;
    if (a.size() < b.size())
        std::swap(a, b);
    std::size_t k = limit;
    if (a.size() - b.size() > k)
        return k + 1;
    std::vector<std::size_t> last(b.size()+1), row(b.size()+1);
    std::iota(last.begin(), last.end(), std::size_t{0});
    for (std::size_t i = 1; i <= a.size(); ++i) {
        auto lo = i > k ? i - k : 1;
        auto hi = std::min(b.size(), i + k);
        row[lo - 1] = lo == 1 ? i : k + 1;
        auto best = row[lo - 1];
        for (auto j = lo; j <= hi; ++j) {
            row[j] = std::min({last[j] + 1, row[j-1] + 1, last[j-1] + (a[i-1] != b[j-1])});
            best = std::min(best, row[j]);
        }
        if (best > k)
            return k + 1;
        if (hi < b.size())
            row[hi+1] = k + 1;
        last.swap(row);
    }
    return std::min(last.back(), k + 1);
}
