// Description 67: day of the week, 0 = Monday ... 6 = Sunday, -1 for no such date.
#include <cstdint>

namespace reimpl_s3 {

namespace {

bool leap_year(std::int64_t y) { return (y % 4 == 0 && y % 100 != 0) || y % 400 == 0; }

int days_in(std::int64_t y, int m) {
    static const int table[] = {31, 28, 31, 30, 31, 30, 31, 31, 30, 31, 30, 31};
    return (m == 2 && leap_year(y)) ? 29 : table[m - 1];
}

std::int64_t mod(std::int64_t a, std::int64_t n) {
    const std::int64_t r = a % n;
    return r < 0 ? r + n : r;
}

}  // namespace

int day_of_week(std::int64_t year, int month, int day) {
    if (month < 1 || month > 12 || day < 1 || day > days_in(year, month)) return -1;

    // Days since a reference Monday, 1 January 2001, by whole 400-year cycles
    // (146097 days, a multiple of 7) plus the years and months in between.
    const std::int64_t cycles = (year - 2001) >= 0 ? (year - 2001) / 400 : -((2001 - year + 399) / 400);
    std::int64_t y = 2001 + cycles * 400;
    std::int64_t offset = 0;  // in days, modulo 7
    while (y < year) {
        offset += leap_year(y) ? 366 : 365;
        ++y;
    }
    for (int m = 1; m < month; ++m) offset += days_in(year, m);
    offset += day - 1;
    return static_cast<int>(mod(offset, 7));
}

}  // namespace reimpl_s3

#ifdef REIMPL_S3_CHECK
#include "check.h"
int main() {
    using reimpl_s3::day_of_week;
    CHECK(day_of_week(1970, 1, 1) == 3);   // Thursday
    CHECK(day_of_week(2001, 1, 1) == 0);   // Monday
    CHECK(day_of_week(2000, 2, 29) == 1);  // Tuesday
    CHECK(day_of_week(2026, 12, 25) == 4); // Friday
    CHECK(day_of_week(1600, 1, 1) == 5);   // Saturday
    CHECK(day_of_week(-1, 12, 31) == 4);
    CHECK(day_of_week(2023, 2, 29) == -1);
    CHECK(day_of_week(2023, 0, 1) == -1);
    return CHECK_RESULT();
}
#endif
