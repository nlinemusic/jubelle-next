// Pseudo-foreign calibration code (invented for the scanner's self-test).
// Clock and calendar text: durations, calendar days and timestamps.

#include <cctype>
#include <cstdint>
#include <cstdio>
#include <optional>
#include <string>
#include <vector>

namespace pgam {

// Milliseconds as "m:ss.mmm", or "h:mm:ss.mmm" from one hour up, with a
// leading '-' for negative values. 'withMillis' false drops the fraction
// (truncating towards zero).
std::string clockText(std::int64_t ms, bool withMillis)
{
    bool neg = ms < 0;
    std::uint64_t v = neg ? static_cast<std::uint64_t>(-(ms + 1)) + 1 : static_cast<std::uint64_t>(ms);
    std::uint64_t millis = v % 1000;
    std::uint64_t totalSec = v / 1000;
    std::uint64_t sec = totalSec % 60;
    std::uint64_t min = (totalSec / 60) % 60;
    std::uint64_t hours = totalSec / 3600;
    char buf[64];
    if (hours > 0) {
        std::snprintf(buf, sizeof buf, "%llu:%02llu:%02llu", static_cast<unsigned long long>(hours),
                      static_cast<unsigned long long>(min), static_cast<unsigned long long>(sec));
    } else {
        std::snprintf(buf, sizeof buf, "%llu:%02llu", static_cast<unsigned long long>(min),
                      static_cast<unsigned long long>(sec));
    }
    std::string out = neg ? "-" : "";
    out += buf;
    if (withMillis) {
        std::snprintf(buf, sizeof buf, ".%03llu", static_cast<unsigned long long>(millis));
        out += buf;
    }
    return out;
}

// Reads "ss", "ss.fff", "m:ss[.fff]" or "h:mm:ss[.fff]" into milliseconds.
// The first field may have any number of digits; later fields need exactly
// two digits below 60. One to three fraction digits; more are an error.
// An optional leading '-' negates the result.
std::optional<std::int64_t> clockValue(const std::string& text)
{
    if (text.empty()) {
        return std::nullopt;
    }
    std::size_t i = 0;
    bool neg = false;
    if (text[0] == '-') {
        neg = true;
        i = 1;
    }
    std::string body = text.substr(i);
    std::string frac;
    std::size_t dot = body.find('.');
    if (dot != std::string::npos) {
        frac = body.substr(dot + 1);
        body = body.substr(0, dot);
        if (frac.empty() || frac.size() > 3) {
            return std::nullopt;
        }
        for (char c : frac) {
            if (!std::isdigit(static_cast<unsigned char>(c))) {
                return std::nullopt;
            }
        }
    }
    std::vector<std::string> fields;
    std::size_t start = 0;
    while (true) {
        std::size_t colon = body.find(':', start);
        fields.push_back(body.substr(start, colon == std::string::npos ? std::string::npos : colon - start));
        if (colon == std::string::npos) {
            break;
        }
        start = colon + 1;
    }
    if (fields.size() > 3) {
        return std::nullopt;
    }
    std::int64_t total = 0;
    for (std::size_t k = 0; k < fields.size(); ++k) {
        const std::string& f = fields[k];
        if (f.empty() || (k > 0 && f.size() != 2) || f.size() > 12) {
            return std::nullopt;
        }
        std::int64_t v = 0;
        for (char c : f) {
            if (!std::isdigit(static_cast<unsigned char>(c))) {
                return std::nullopt;
            }
            v = v * 10 + (c - '0');
        }
        if (k > 0 && v >= 60) {
            return std::nullopt;
        }
        total = total * 60 + v;
    }
    std::int64_t ms = total * 1000;
    if (!frac.empty()) {
        std::int64_t f = 0;
        for (char c : frac) {
            f = f * 10 + (c - '0');
        }
        for (std::size_t k = frac.size(); k < 3; ++k) {
            f *= 10;
        }
        ms += f;
    }
    return neg ? -ms : ms;
}

static bool leapYear(std::int64_t y)
{
    return (y % 4 == 0 && y % 100 != 0) || y % 400 == 0;
}

static int monthDays(std::int64_t y, int m)
{
    static const int days[] = {31, 28, 31, 30, 31, 30, 31, 31, 30, 31, 30, 31};
    return m == 2 && leapYear(y) ? 29 : days[m - 1];
}

// Days from 1970-01-01 to the given proleptic Gregorian date (negative
// before it), or nothing when the date does not exist.
std::optional<std::int64_t> dayNumber(std::int64_t y, int m, int d)
{
    if (m < 1 || m > 12 || d < 1 || d > monthDays(y, m)) {
        return std::nullopt;
    }
    // whole blocks of 400 years (146097 days each) first, then single years
    std::int64_t total = 0;
    std::int64_t year = 1970;
    std::int64_t blocks = (y - year) / 400;
    total += blocks * 146097;
    year += blocks * 400;
    while (year < y) {
        total += leapYear(year) ? 366 : 365;
        ++year;
    }
    while (year > y) {
        --year;
        total -= leapYear(year) ? 366 : 365;
    }
    for (int k = 1; k < m; ++k) {
        total += monthDays(y, k);
    }
    return total + d - 1;
}

// Day of the week of a date, 0 = Monday ... 6 = Sunday; -1 for no date.
int weekday(std::int64_t y, int m, int d)
{
    auto n = dayNumber(y, m, d);
    if (!n) {
        return -1;
    }
    // 1970-01-01 was a Thursday (3)
    std::int64_t w = (*n + 3) % 7;
    return static_cast<int>(w < 0 ? w + 7 : w);
}

// Reads "YYYY-MM-DD", optionally followed by "T" or a space and "HH:MM" or
// "HH:MM:SS", optionally followed by "Z" or an offset "+HH:MM" / "-HH:MM".
// Returns seconds since 1970-01-01T00:00Z; a missing zone means UTC.
std::optional<std::int64_t> readTimestamp(const std::string& s)
{
    auto num = [&s](std::size_t at, std::size_t len, int& out) -> bool {
        if (at + len > s.size()) {
            return false;
        }
        out = 0;
        for (std::size_t k = at; k < at + len; ++k) {
            if (!std::isdigit(static_cast<unsigned char>(s[k]))) {
                return false;
            }
            out = out * 10 + (s[k] - '0');
        }
        return true;
    };
    int y, mo, d;
    if (!num(0, 4, y) || s.size() < 10 || s[4] != '-' || !num(5, 2, mo) || s[7] != '-' || !num(8, 2, d)) {
        return std::nullopt;
    }
    auto day = dayNumber(y, mo, d);
    if (!day) {
        return std::nullopt;
    }
    std::int64_t secs = *day * 86400;
    std::size_t pos = 10;
    if (pos < s.size() && (s[pos] == 'T' || s[pos] == ' ')) {
        int hh, mm, ss = 0;
        if (!num(pos + 1, 2, hh) || pos + 3 >= s.size() || s[pos + 3] != ':' || !num(pos + 4, 2, mm)) {
            return std::nullopt;
        }
        pos += 6;
        if (pos < s.size() && s[pos] == ':') {
            if (!num(pos + 1, 2, ss)) {
                return std::nullopt;
            }
            pos += 3;
        }
        if (hh > 23 || mm > 59 || ss > 59) {
            return std::nullopt;
        }
        secs += hh * 3600 + mm * 60 + ss;
    }
    if (pos < s.size()) {
        if (s[pos] == 'Z' && pos + 1 == s.size()) {
            return secs;
        }
        if ((s[pos] == '+' || s[pos] == '-') && pos + 6 == s.size() && s[pos + 3] == ':') {
            int oh, om;
            if (!num(pos + 1, 2, oh) || !num(pos + 4, 2, om) || oh > 23 || om > 59) {
                return std::nullopt;
            }
            std::int64_t off = oh * 3600 + om * 60;
            return s[pos] == '+' ? secs - off : secs + off;
        }
        return std::nullopt;
    }
    return secs;
}

} // namespace pgam
