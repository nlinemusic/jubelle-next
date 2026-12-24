#include <algorithm>
#include <stdexcept>
#include <utility>
#include <vector>

double interpolate(const std::vector<std::pair<double,double>>& table, double x) {
    if (table.empty()) throw std::invalid_argument("Empty table");
    for (std::size_t i = 1; i < table.size(); ++i)
        if (!(table[i-1].first < table[i].first))
            throw std::invalid_argument("Table x values not increasing");
    if (x <= table.front().first) return table.front().second;
    if (x >= table.back().first) return table.back().second;
    auto end = std::upper_bound(table.begin(), table.end(), x,
                               [](double value, const auto& p) { return value < p.first; });
    auto start = end - 1;
    double t = (x - start->first) / (end->first - start->first);
    return (1-t)*start->second + t*end->second;
}
