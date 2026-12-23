// Description 25: parse "1-4, 7, 9-" against an allowed range and merge.
#include <algorithm>
#include <cstddef>
#include <cstdint>
#include <string>
#include <utility>
#include <vector>

namespace reimpl_s3 {

struct RangeList {
    std::vector<std::pair<std::int64_t, std::int64_t>> ranges;
    std::string error;  // empty on success
};

namespace {

bool read_number(const std::string& s, std::int64_t& out) {
    if (s.empty()) return false;
    std::int64_t v = 0;
    for (char c : s) {
        if (c < '0' || c > '9') return false;
        if (v > (INT64_MAX - (c - '0')) / 10) return false;
        v = v * 10 + (c - '0');
    }
    out = v;
    return true;
}

RangeList error_result(const std::string& message) {
    RangeList r;
    r.error = message;
    return r;
}

}  // namespace

RangeList parse_ranges(const std::string& text, std::int64_t lo, std::int64_t hi) {
    std::string compact;
    for (char c : text) {
        if (c != ' ' && c != '\t') compact += c;
    }
    RangeList result;
    if (compact.empty()) return result;

    std::vector<std::pair<std::int64_t, std::int64_t>> items;
    std::size_t start = 0;
    for (;;) {
        const std::size_t comma = compact.find(',', start);
        const std::string item = compact.substr(
            start, comma == std::string::npos ? std::string::npos : comma - start);
        if (item.empty()) return error_result("empty item");
        if (item == "-") return error_result("lone dash");

        std::int64_t first = 0;
        std::int64_t last = 0;
        const std::size_t dash = item.find('-');
        if (dash == std::string::npos) {
            if (!read_number(item, first)) return error_result("not a number: " + item);
            last = first;
        } else {
            const std::string left = item.substr(0, dash);
            const std::string right = item.substr(dash + 1);
            if (left.empty()) {
                first = lo;
            } else if (!read_number(left, first)) {
                return error_result("not a number: " + item);
            }
            if (right.empty()) {
                last = hi;
            } else if (!read_number(right, last)) {
                return error_result("not a number: " + item);
            }
        }
        if (first < lo || first > hi || last < lo || last > hi) {
            return error_result("outside the allowed range: " + item);
        }
        if (first > last) return error_result("reversed range: " + item);
        items.emplace_back(first, last);

        if (comma == std::string::npos) break;
        start = comma + 1;
    }

    std::sort(items.begin(), items.end());
    for (const auto& r : items) {
        if (!result.ranges.empty() && r.first <= result.ranges.back().second + 1) {
            result.ranges.back().second = std::max(result.ranges.back().second, r.second);
        } else {
            result.ranges.push_back(r);
        }
    }
    return result;
}

}  // namespace reimpl_s3

#ifdef REIMPL_S3_CHECK
#include "check.h"
int main() {
    using reimpl_s3::parse_ranges;
    auto a = parse_ranges("1-4, 7, 9-", 1, 12);
    CHECK(a.error.empty() && a.ranges.size() == 3 && a.ranges[2].second == 12);
    auto b = parse_ranges("5,3-4,6", 1, 10);
    CHECK(b.error.empty() && b.ranges.size() == 1 && b.ranges[0].first == 3 && b.ranges[0].second == 6);
    auto c = parse_ranges("-3", 2, 10);
    CHECK(c.error.empty() && c.ranges[0].first == 2);
    CHECK(!parse_ranges("1,,2", 1, 5).error.empty());
    CHECK(!parse_ranges("-", 1, 5).error.empty());
    CHECK(!parse_ranges("x", 1, 5).error.empty());
    CHECK(!parse_ranges("4-2", 1, 5).error.empty());
    CHECK(!parse_ranges("9", 1, 5).error.empty());
    CHECK(parse_ranges("  ", 1, 5).ranges.empty());
    return CHECK_RESULT();
}
#endif
