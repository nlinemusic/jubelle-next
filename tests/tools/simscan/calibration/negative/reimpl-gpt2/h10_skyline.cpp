#include <map>
#include <iterator>
#include <algorithm>

class Skyline {
    std::map<double, double> changes;
public:
    double height(double x) const {
        auto after = changes.upper_bound(x);
        return after == changes.begin() ? 0.0 : std::prev(after)->second;
    }

    void addRectangle(double left, double right, double top) {
        if (right <= left)
            return;
        changes.emplace(right, height(right));
        auto begin = changes.emplace(left, height(left)).first;
        for (auto it = begin; it->first < right; ++it)
            it->second = std::max(it->second, top);
    }
};
