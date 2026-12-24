#include <string>
#include <cstdint>
#include <optional>

std::optional<std::int64_t> parseDuration(const std::string& text) {
    std::size_t p = 0;
    bool negative = !text.empty() && text[0] == '-';
    if (negative) ++p;
    auto digit = [&](std::size_t i) {
        return i < text.size() && text[i] >= '0' && text[i] <= '9';
    };
    auto first = p;
    std::int64_t seconds = 0;
    while (digit(p)) {
        if (p-first == 12) return std::nullopt;
        seconds = seconds*10 + text[p++]-'0';
    }
    if (p == first) return std::nullopt;
    for (int fields = 1; p < text.size() && text[p] == ':'; ++fields) {
        ++p;
        if (fields == 3 || !digit(p) || !digit(p+1)) return std::nullopt;
        int part = (text[p]-'0')*10 + text[p+1]-'0';
        if (part >= 60) return std::nullopt;
        p += 2;
        seconds = seconds*60 + part;
    }
    int milliseconds = 0;
    if (p < text.size() && text[p] == '.') {
        auto start = ++p;
        int weight = 100;
        while (digit(p) && weight) {
            milliseconds += (text[p++]-'0')*weight;
            weight /= 10;
        }
        if (p == start) return std::nullopt;
    }
    if (p != text.size()) return std::nullopt;
    auto total = seconds*1000 + milliseconds;
    return negative ? -total : total;
}
