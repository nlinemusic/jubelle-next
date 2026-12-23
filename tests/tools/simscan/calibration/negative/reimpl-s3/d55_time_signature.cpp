// Description 55: read a time-signature text such as "3+2/8", "C" or "C|".
#include <cctype>
#include <cstddef>
#include <optional>
#include <string>
#include <vector>

namespace reimpl_s3 {

struct TimeSignature {
    std::vector<int> top_parts;
    int bottom = 0;
    bool symbol = false;
};

std::optional<TimeSignature> parse_time_signature(const std::string& raw) {
    std::string s;
    for (char c : raw) {
        if (!std::isspace(static_cast<unsigned char>(c))) s += c;
    }

    TimeSignature ts;
    if (s == "C" || s == "c") {
        ts.top_parts = {4};
        ts.bottom = 4;
        ts.symbol = true;
        return ts;
    }
    if (s == "C|" || s == "c|") {
        ts.top_parts = {2};
        ts.bottom = 2;
        ts.symbol = true;
        return ts;
    }

    const std::size_t slash = s.find('/');
    if (slash == std::string::npos) return std::nullopt;
    const std::string top = s.substr(0, slash);
    const std::string bottom = s.substr(slash + 1);

    std::size_t i = 0;
    for (;;) {
        std::size_t digits = 0;
        int value = 0;
        while (i < top.size() && std::isdigit(static_cast<unsigned char>(top[i]))) {
            value = value * 10 + (top[i] - '0');
            ++digits;
            ++i;
        }
        if (digits == 0 || digits > 2 || value < 1) return std::nullopt;
        ts.top_parts.push_back(value);
        if (i == top.size()) break;
        if (top[i] != '+') return std::nullopt;
        ++i;
    }

    if (bottom.empty() || bottom.size() > 2) return std::nullopt;
    int b = 0;
    for (char c : bottom) {
        if (!std::isdigit(static_cast<unsigned char>(c))) return std::nullopt;
        b = b * 10 + (c - '0');
    }
    if (b < 1 || b > 64 || (b & (b - 1)) != 0) return std::nullopt;
    ts.bottom = b;
    return ts;
}

}  // namespace reimpl_s3

#ifdef REIMPL_S3_CHECK
#include "check.h"
int main() {
    using reimpl_s3::parse_time_signature;
    auto c = parse_time_signature(" c ");
    CHECK(c && c->symbol && c->top_parts[0] == 4 && c->bottom == 4);
    auto cut = parse_time_signature("C |");
    CHECK(cut && cut->symbol && cut->bottom == 2);
    auto add = parse_time_signature("3 + 2 + 2 / 8");
    CHECK(add && add->top_parts.size() == 3 && add->bottom == 8 && !add->symbol);
    CHECK(parse_time_signature("99/64"));
    CHECK(!parse_time_signature("100/4"));
    CHECK(!parse_time_signature("0/4"));
    CHECK(!parse_time_signature("3/6"));
    CHECK(!parse_time_signature("3/128"));
    CHECK(!parse_time_signature("3+/4"));
    CHECK(!parse_time_signature("3/4x"));
    CHECK(!parse_time_signature(""));
    return CHECK_RESULT();
}
#endif
