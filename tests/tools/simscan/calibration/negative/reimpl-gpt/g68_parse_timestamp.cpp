#include <cstdint>
#include <optional>
#include <string>

std::optional<std::int64_t> parseTimestamp(const std::string& s) {
    std::size_t pos = 0;
    auto digits = [&](unsigned count) {
        if (count > s.size()-pos) return -1;
        int value = 0;
        while (count--) {
            char c = s[pos++];
            if (c < '0' || c > '9') return -1;
            value = value*10+c-'0';
        }
        return value;
    };
    auto consume = [&](char c) {
        if (pos == s.size() || s[pos] != c) return false;
        ++pos;
        return true;
    };
    int year = digits(4);
    if (year < 0 || !consume('-')) return std::nullopt;
    int month = digits(2);
    if (month < 1 || month > 12 || !consume('-')) return std::nullopt;
    int day = digits(2);
    bool leap = year%4 == 0 && (year%100 != 0 || year%400 == 0);
    const int lengths[] = {31, leap ? 29 : 28, 31,30,31,30,31,31,30,31,30,31};
    if (day < 1 || day > lengths[month-1]) return std::nullopt;
    std::int64_t days = 0;
    for (int y = 1970; y < year; ++y)
        days += 365 + (y%4 == 0 && (y%100 != 0 || y%400 == 0));
    for (int y = year; y < 1970; ++y)
        days -= 365 + (y%4 == 0 && (y%100 != 0 || y%400 == 0));
    for (int m = 1; m < month; ++m) days += lengths[m-1];
    days += day-1;
    int h = 0, m = 0, sec = 0, offset = 0;
    if (consume('T') || consume(' ')) {
        h = digits(2);
        if (h < 0 || h > 23 || !consume(':')) return std::nullopt;
        m = digits(2);
        if (m < 0 || m > 59) return std::nullopt;
        if (consume(':')) {
            sec = digits(2);
            if (sec < 0 || sec > 59) return std::nullopt;
        }
    }
    if (pos < s.size() && !consume('Z')) {
        int sign = consume('+') ? 1 : consume('-') ? -1 : 0;
        if (!sign) return std::nullopt;
        int hours = digits(2);
        if (hours < 0 || hours > 23 || !consume(':')) return std::nullopt;
        int minutes = digits(2);
        if (minutes < 0 || minutes > 59) return std::nullopt;
        offset = sign*(hours*3600+minutes*60);
    }
    if (pos != s.size()) return std::nullopt;
    return days*86400 + h*3600 + m*60 + sec-offset;
}
