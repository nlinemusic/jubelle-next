// Description 65: read "s", "m:s" or "h:m:s" with an optional fraction into milliseconds.
#include <cstddef>
#include <cstdint>
#include <optional>
#include <string>
#include <vector>

namespace reimpl_s3 {

namespace {

bool all_digits(const std::string& s) {
    if (s.empty()) return false;
    for (char c : s) {
        if (c < '0' || c > '9') return false;
    }
    return true;
}

std::int64_t to_int(const std::string& s) {
    std::int64_t v = 0;
    for (char c : s) v = v * 10 + (c - '0');
    return v;
}

}  // namespace

std::optional<std::int64_t> parse_duration(const std::string& text) {
    std::string s = text;
    bool negative = false;
    if (!s.empty() && s[0] == '-') {
        negative = true;
        s.erase(0, 1);
    }

    std::int64_t fraction_ms = 0;
    const std::size_t dot = s.find('.');
    if (dot != std::string::npos) {
        const std::string frac = s.substr(dot + 1);
        if (!all_digits(frac) || frac.size() > 3) return std::nullopt;
        fraction_ms = to_int(frac);
        for (std::size_t k = frac.size(); k < 3; ++k) fraction_ms *= 10;
        s.erase(dot);
    }

    std::vector<std::string> fields;
    std::size_t start = 0;
    for (;;) {
        const std::size_t colon = s.find(':', start);
        fields.push_back(s.substr(start, colon == std::string::npos ? std::string::npos : colon - start));
        if (colon == std::string::npos) break;
        start = colon + 1;
    }
    if (fields.size() > 3) return std::nullopt;

    std::int64_t total_seconds = 0;
    for (std::size_t i = 0; i < fields.size(); ++i) {
        const std::string& f = fields[i];
        if (!all_digits(f)) return std::nullopt;
        if (i == 0) {
            if (f.size() > 12) return std::nullopt;
        } else {
            if (f.size() != 2 || to_int(f) >= 60) return std::nullopt;
        }
        total_seconds = total_seconds * 60 + to_int(f);
    }
    // Hours are multiplied by 60 twice above, minutes once.
    const std::int64_t ms = total_seconds * 1000 + fraction_ms;
    return negative ? -ms : ms;
}

}  // namespace reimpl_s3

#ifdef REIMPL_S3_CHECK
#include "check.h"
int main() {
    using reimpl_s3::parse_duration;
    CHECK(parse_duration("90") == 90000);
    CHECK(parse_duration("1:05.4") == 65400);
    CHECK(parse_duration("1:00:00") == 3600000);
    CHECK(parse_duration("-0:01.001") == -1001);
    CHECK(parse_duration("999999999999:59:59.999").has_value());
    CHECK(!parse_duration("1:5"));
    CHECK(!parse_duration("1:60"));
    CHECK(!parse_duration("1:00:00:00"));
    CHECK(!parse_duration("1."));
    CHECK(!parse_duration("1.2345"));
    CHECK(!parse_duration("1234567890123"));
    CHECK(!parse_duration(""));
    CHECK(!parse_duration("-"));
    CHECK(!parse_duration("+5"));
    return CHECK_RESULT();
}
#endif
