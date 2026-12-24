#include <cstdint>

int weekday(int year, int month, int day) {
    bool leap = year%4 == 0 && (year%100 != 0 || year%400 == 0);
    int lengths[] = {31,leap ? 29 : 28,31,30,31,30,31,31,30,31,30,31};
    if (month < 1 || month > 12 || day < 1 || day > lengths[month-1]) return -1;
    std::int64_t y = std::int64_t(year)-1;
    auto floorDiv = [](std::int64_t a, int b) { return a/b - (a%b < 0); };
    // January 1 of year 1 was Monday in the proleptic Gregorian calendar.
    std::int64_t serial = y*365 + floorDiv(y,4)-floorDiv(y,100)+floorDiv(y,400)+day-1;
    for (int m = 1; m < month; ++m) serial += lengths[m-1];
    return (serial%7+7)%7;
}
