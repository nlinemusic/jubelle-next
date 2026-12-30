#include <algorithm>
#include <charconv>
#include <string>
#include <string_view>
#include <vector>
#include <stdexcept>
#include <utility>

using Range = std::pair<int, int>;

std::vector<Range> parseRanges(std::string text, int lo, int hi) {
    text.erase(std::remove_if(text.begin(), text.end(), [](char c) {
        return c == ' ' || c == '\t';
    }), text.end());
    if (text.empty())
        return {};
    auto number = [&](std::string_view token) {
        int value;
        auto end = token.data() + token.size();
        auto result = std::from_chars(token.data(), end, value);
        if (result.ptr != end || result.ec == std::errc::invalid_argument || token.front() == '-')
            throw std::invalid_argument("expected a number");
        if (result.ec != std::errc{} || value < lo || value > hi)
            throw std::invalid_argument("value outside allowed range");
        return value;
    };
    std::vector<Range> ranges;
    std::string_view rest(text);
    while (true) {
        auto comma = rest.find(',');
        auto item = rest.substr(0, comma);
        if (item.empty())
            throw std::invalid_argument("empty item");
        if (item == "-")
            throw std::invalid_argument("missing both endpoints");
        auto dash = item.find('-');
        int a = dash == 0 ? lo : number(item.substr(0, dash));
        int b = a;
        if (dash != item.npos)
            b = dash + 1 == item.size() ? hi : number(item.substr(dash+1));
        if (a > b)
            throw std::invalid_argument("reversed range");
        ranges.emplace_back(a, b);
        if (comma == rest.npos)
            break;
        rest.remove_prefix(comma+1);
    }
    std::sort(ranges.begin(), ranges.end());
    std::vector<Range> merged;
    for (auto r : ranges) {
        if (merged.empty() || r.first > merged.back().second + 1LL)
            merged.push_back(r);
        else
            merged.back().second = std::max(merged.back().second, r.second);
    }
    return merged;
}
