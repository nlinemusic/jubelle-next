#include <vector>
#include <algorithm>
#include <cstdint>
#include <utility>

class SpanSet {
    using Span = std::pair<int, int>;
    std::vector<Span> spans;
public:
    void add(int lo, int hi) {
        if (hi <= lo) return;
        auto first = std::lower_bound(spans.begin(), spans.end(), lo,
                     [](Span s, int x) { return s.second < x; });
        auto last = first;
        while (last != spans.end() && last->first <= hi) {
            lo = std::min(lo, last->first);
            hi = std::max(hi, last->second);
            ++last;
        }
        first = spans.erase(first, last);
        spans.insert(first, {lo, hi});
    }
    void remove(int lo, int hi) {
        if (hi <= lo) return;
        std::vector<Span> remainder;
        for (auto s : spans) {
            if (s.second <= lo || s.first >= hi) remainder.push_back(s);
            else {
                if (s.first < lo) remainder.emplace_back(s.first, lo);
                if (s.second > hi) remainder.emplace_back(hi, s.second);
            }
        }
        spans.swap(remainder);
    }
    bool contains(int x) const {
        auto pos = std::upper_bound(spans.begin(), spans.end(), x,
                     [](int value, Span s) { return value < s.first; });
        return pos != spans.begin() && x < (pos-1)->second;
    }
    std::int64_t count() const {
        std::int64_t n = 0;
        for (auto s : spans) n += std::int64_t(s.second) - s.first;
        return n;
    }
    const std::vector<Span>& ranges() const { return spans; }
};
