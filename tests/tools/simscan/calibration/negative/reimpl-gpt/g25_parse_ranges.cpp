#include <string>
#include <vector>
#include <utility>
#include <algorithm>
#include <charconv>
#include <stdexcept>
#include <limits>

std::vector<std::pair<int, int>> parseRanges(std::string input, int lo, int hi) {
    input.erase(std::remove_if(input.begin(), input.end(),
                [](char c) { return c == ' ' || c == '\t'; }), input.end());
    std::vector<std::pair<int, int>> ranges;
    if (input.empty()) return ranges;
    auto value = [&](const std::string& s) {
        int v = 0;
        auto parsed = std::from_chars(s.data(), s.data() + s.size(), v);
        if (parsed.ec != std::errc{} || parsed.ptr != s.data() + s.size())
            throw std::runtime_error("Invalid number: " + s);
        if (v < lo || v > hi) throw std::runtime_error("Value outside allowed range");
        return v;
    };
    std::size_t start = 0;
    do {
        auto end = input.find(',', start);
        auto item = input.substr(start, end - start);
        if (item.empty()) throw std::runtime_error("Empty item");
        auto dash = item.find('-');
        int first, last;
        if (dash == std::string::npos) first = last = value(item);
        else {
            if (item == "-") throw std::runtime_error("Lone dash");
            first = dash == 0 ? lo : value(item.substr(0, dash));
            last = dash + 1 == item.size() ? hi : value(item.substr(dash + 1));
        }
        if (first > last) throw std::runtime_error("Reversed range");
        ranges.emplace_back(first, last);
        if (end == std::string::npos) break;
        start = end + 1;
    } while (true);
    std::sort(ranges.begin(), ranges.end());
    std::vector<std::pair<int, int>> merged;
    for (auto r : ranges) {
        if (!merged.empty() && (r.first <= merged.back().second ||
            (merged.back().second < std::numeric_limits<int>::max() &&
             r.first == merged.back().second + 1))) {
            merged.back().second = std::max(merged.back().second, r.second);
        } else merged.push_back(r);
    }
    return merged;
}
