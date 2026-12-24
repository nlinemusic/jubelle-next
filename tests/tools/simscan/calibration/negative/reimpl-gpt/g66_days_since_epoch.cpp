#include <cstdint>
#include <optional>

std::optional<std::int64_t> daysSinceEpoch(int year, int month, int day) {
    bool leap = year % 4 == 0 && (year % 100 != 0 || year % 400 == 0);
    const int lengths[] = {31,28,31,30,31,30,31,31,30,31,30,31};
    if (month < 1 || month > 12 || day < 1 ||
        day > lengths[month-1]+(month == 2 && leap)) return std::nullopt;
    auto beforeYear = [](std::int64_t y) {
        auto div = [](std::int64_t n, int d) { return n/d - (n%d < 0); };
        --y;
        return 365*y + div(y,4)-div(y,100)+div(y,400);
    };
    std::int64_t result = beforeYear(year)-beforeYear(1970)+day-1;
    for (int m = 1; m < month; ++m) result += lengths[m-1] + (m == 2 && leap);
    return result;
}
