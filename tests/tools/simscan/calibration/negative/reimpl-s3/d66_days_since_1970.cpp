// Description 66: days from 1 January 1970 to a proleptic Gregorian date.
#include <cstdint>
#include <optional>

namespace reimpl_s3 {

namespace {

std::int64_t floor_div(std::int64_t a, std::int64_t b) {
    std::int64_t q = a / b;
    if ((a % b != 0) && ((a < 0) != (b < 0))) --q;
    return q;
}

bool is_leap(std::int64_t y) { return (y % 4 == 0 && y % 100 != 0) || y % 400 == 0; }

// Leap years among the years up to and including y (counting through year 0).
std::int64_t leaps_through(std::int64_t y) {
    return floor_div(y, 4) - floor_div(y, 100) + floor_div(y, 400);
}

int month_length(std::int64_t year, int month) {
    static const int lengths[] = {31, 28, 31, 30, 31, 30, 31, 31, 30, 31, 30, 31};
    return month == 2 && is_leap(year) ? 29 : lengths[month - 1];
}

}  // namespace

std::optional<std::int64_t> days_since_1970(std::int64_t year, int month, int day) {
    if (month < 1 || month > 12) return std::nullopt;
    if (day < 1 || day > month_length(year, month)) return std::nullopt;

    std::int64_t days = 365 * (year - 1970) + (leaps_through(year - 1) - leaps_through(1969));
    for (int m = 1; m < month; ++m) days += month_length(year, m);
    days += day - 1;
    return days;
}

}  // namespace reimpl_s3

#ifdef REIMPL_S3_CHECK
#include "check.h"
int main() {
    using reimpl_s3::days_since_1970;
    CHECK(days_since_1970(1970, 1, 1) == 0);
    CHECK(days_since_1970(2000, 3, 1) == 11017);
    CHECK(days_since_1970(1969, 12, 31) == -1);
    CHECK(days_since_1970(1600, 1, 1) == -135140);
    CHECK(days_since_1970(2024, 2, 29).has_value());
    CHECK(!days_since_1970(2023, 2, 29));
    CHECK(!days_since_1970(1900, 2, 29));
    CHECK(days_since_1970(2000, 2, 29).has_value());
    CHECK(!days_since_1970(2020, 13, 1));
    CHECK(!days_since_1970(2020, 4, 31));
    CHECK(!days_since_1970(2020, 4, 0));
    return CHECK_RESULT();
}
#endif
