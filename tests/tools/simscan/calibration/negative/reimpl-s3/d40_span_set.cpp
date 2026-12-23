// Description 40: a set of whole numbers kept as sorted half-open spans.
#include <algorithm>
#include <cstdint>
#include <utility>
#include <vector>

namespace reimpl_s3 {

class SpanSet {
public:
    using Span = std::pair<std::int64_t, std::int64_t>;  // [first, second)

    void add(std::int64_t lo, std::int64_t hi) {
        if (lo >= hi) return;
        std::vector<Span> merged;
        merged.reserve(spans_.size() + 1);
        bool placed = false;
        for (const Span& s : spans_) {
            if (s.second < lo) {
                merged.push_back(s);
            } else if (s.first > hi) {
                if (!placed) {
                    merged.emplace_back(lo, hi);
                    placed = true;
                }
                merged.push_back(s);
            } else {
                // Overlapping or touching: absorb into the new span.
                lo = std::min(lo, s.first);
                hi = std::max(hi, s.second);
            }
        }
        if (!placed) merged.emplace_back(lo, hi);
        spans_.swap(merged);
    }

    void remove(std::int64_t lo, std::int64_t hi) {
        if (lo >= hi) return;
        std::vector<Span> kept;
        kept.reserve(spans_.size() + 1);
        for (const Span& s : spans_) {
            if (s.second <= lo || s.first >= hi) {
                kept.push_back(s);
                continue;
            }
            if (s.first < lo) kept.emplace_back(s.first, lo);
            if (s.second > hi) kept.emplace_back(hi, s.second);
        }
        spans_.swap(kept);
    }

    bool contains(std::int64_t v) const {
        auto it = std::upper_bound(spans_.begin(), spans_.end(), v,
                                   [](std::int64_t x, const Span& s) { return x < s.first; });
        if (it == spans_.begin()) return false;
        --it;
        return v < it->second;
    }

    std::int64_t count() const {
        std::int64_t total = 0;
        for (const Span& s : spans_) total += s.second - s.first;
        return total;
    }

    const std::vector<Span>& spans() const { return spans_; }

private:
    std::vector<Span> spans_;
};

}  // namespace reimpl_s3

#ifdef REIMPL_S3_CHECK
#include "check.h"
int main() {
    reimpl_s3::SpanSet s;
    s.add(1, 5);
    s.add(10, 12);
    s.add(5, 7);  // touches
    CHECK(s.spans().size() == 2 && s.spans()[0].second == 7);
    s.add(6, 11);
    CHECK(s.spans().size() == 1 && s.count() == 11);
    s.remove(3, 4);
    CHECK(s.spans().size() == 2 && !s.contains(3) && s.contains(2) && s.contains(4));
    s.add(9, 3);  // reversed: ignored
    CHECK(s.count() == 10);
    s.remove(0, 100);
    CHECK(s.spans().empty() && !s.contains(1));
    return CHECK_RESULT();
}
#endif
