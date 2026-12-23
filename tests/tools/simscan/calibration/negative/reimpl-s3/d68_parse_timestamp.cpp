// Description 68: read "YYYY-MM-DD[(T| )HH:MM[:SS]][Z|+HH:MM|-HH:MM]" as UTC seconds.
#include <cstddef>
#include <cstdint>
#include <optional>
#include <string>

namespace reimpl_s3 {

namespace {

bool read_fixed(const std::string& s, std::size_t pos, std::size_t width, int& out) {
    if (pos + width > s.size()) return false;
    int v = 0;
    for (std::size_t k = 0; k < width; ++k) {
        const char c = s[pos + k];
        if (c < '0' || c > '9') return false;
        v = v * 10 + (c - '0');
    }
    out = v;
    return true;
}

bool leap(std::int64_t y) { return (y % 4 == 0 && y % 100 != 0) || y % 400 == 0; }

int month_days(std::int64_t y, int m) {
    static const int t[] = {31, 28, 31, 30, 31, 30, 31, 31, 30, 31, 30, 31};
    return m == 2 && leap(y) ? 29 : t[m - 1];
}

std::int64_t days_from_epoch(std::int64_t y, int m, int d) {
    std::int64_t days = 0;
    if (y >= 1970) {
        for (std::int64_t k = 1970; k < y; ++k) days += leap(k) ? 366 : 365;
    } else {
        for (std::int64_t k = y; k < 1970; ++k) days -= leap(k) ? 366 : 365;
    }
    for (int k = 1; k < m; ++k) days += month_days(y, k);
    return days + d - 1;
}

}  // namespace

std::optional<std::int64_t> parse_timestamp(const std::string& s) {
    int year = 0, month = 0, day = 0;
    if (!read_fixed(s, 0, 4, year) || s.size() < 10 || s[4] != '-' || !read_fixed(s, 5, 2, month) ||
        s[7] != '-' || !read_fixed(s, 8, 2, day)) {
        return std::nullopt;
    }
    if (month < 1 || month > 12 || day < 1 || day > month_days(year, month)) return std::nullopt;

    std::size_t pos = 10;
    int hour = 0, minute = 0, second = 0;
    if (pos < s.size() && (s[pos] == 'T' || s[pos] == ' ')) {
        ++pos;
        if (!read_fixed(s, pos, 2, hour) || pos + 2 >= s.size() || s[pos + 2] != ':' ||
            !read_fixed(s, pos + 3, 2, minute)) {
            return std::nullopt;
        }
        pos += 5;
        if (pos < s.size() && s[pos] == ':') {
            if (!read_fixed(s, pos + 1, 2, second)) return std::nullopt;
            pos += 3;
        }
        if (hour > 23 || minute > 59 || second > 59) return std::nullopt;
    }

    std::int64_t offset_seconds = 0;
    if (pos < s.size() && s[pos] == 'Z') {
        ++pos;
    } else if (pos < s.size() && (s[pos] == '+' || s[pos] == '-')) {
        const int sign = s[pos] == '-' ? -1 : 1;
        int oh = 0, om = 0;
        if (!read_fixed(s, pos + 1, 2, oh) || pos + 3 >= s.size() || s[pos + 3] != ':' ||
            !read_fixed(s, pos + 4, 2, om)) {
            return std::nullopt;
        }
        if (oh > 23 || om > 59) return std::nullopt;
        offset_seconds = sign * (oh * 3600 + om * 60);
        pos += 6;
    }
    if (pos != s.size()) return std::nullopt;

    const std::int64_t local = days_from_epoch(year, month, day) * 86400 + hour * 3600 + minute * 60 + second;
    return local - offset_seconds;
}

}  // namespace reimpl_s3

#ifdef REIMPL_S3_CHECK
#include "check.h"
int main() {
    using reimpl_s3::parse_timestamp;
    CHECK(parse_timestamp("1970-01-01") == 0);
    CHECK(parse_timestamp("1970-01-02T00:00") == 86400);
    CHECK(parse_timestamp("2000-03-01 01:02:03Z") == 11017LL * 86400 + 3723);
    CHECK(parse_timestamp("1970-01-01T01:00+01:00") == 0);
    CHECK(parse_timestamp("1970-01-01-00:30") == 1800);
    CHECK(parse_timestamp("1969-12-31T23:59:59") == -1);
    CHECK(!parse_timestamp("1970-1-01"));
    CHECK(!parse_timestamp("1970-02-30"));
    CHECK(!parse_timestamp("1970-01-01T24:00"));
    CHECK(!parse_timestamp("1970-01-01T12:60"));
    CHECK(!parse_timestamp("1970-01-01T12"));
    CHECK(!parse_timestamp("1970-01-01T+01:00"));
    CHECK(!parse_timestamp("1970-01-01Zjunk"));
    CHECK(!parse_timestamp("1970-01-01T00:00:00+0100"));
    return CHECK_RESULT();
}
#endif
