// Description 70: length of a strict decimal number starting at a position.
#include <cstddef>
#include <string>

namespace reimpl_s3 {

namespace {
bool is_digit(char c) { return c >= '0' && c <= '9'; }
}  // namespace

std::size_t measure_number(const std::string& text, std::size_t pos) {
    const std::size_t n = text.size();
    std::size_t i = pos;
    if (i < n && text[i] == '-') ++i;

    if (i >= n || !is_digit(text[i])) return 0;
    if (text[i] == '0') {
        ++i;
        if (i < n && is_digit(text[i])) return 0;  // leading zero
    } else {
        while (i < n && is_digit(text[i])) ++i;
    }

    if (i < n && text[i] == '.') {
        ++i;
        if (i >= n || !is_digit(text[i])) return 0;
        while (i < n && is_digit(text[i])) ++i;
    }

    if (i < n && (text[i] == 'e' || text[i] == 'E')) {
        ++i;
        if (i < n && (text[i] == '+' || text[i] == '-')) ++i;
        if (i >= n || !is_digit(text[i])) return 0;
        while (i < n && is_digit(text[i])) ++i;
    }
    return i - pos;
}

}  // namespace reimpl_s3

#ifdef REIMPL_S3_CHECK
#include "check.h"
int main() {
    using reimpl_s3::measure_number;
    CHECK(measure_number("0", 0) == 1);
    CHECK(measure_number("x=-12.5e+3,", 2) == 8);
    CHECK(measure_number("120 ", 0) == 3);
    CHECK(measure_number("1E5", 0) == 3);
    CHECK(measure_number("01", 0) == 0);
    CHECK(measure_number("1.", 0) == 0);
    CHECK(measure_number("1e", 0) == 0);
    CHECK(measure_number("1e+", 0) == 0);
    CHECK(measure_number("-", 0) == 0);
    CHECK(measure_number(".5", 0) == 0);
    CHECK(measure_number("abc", 5) == 0);
    return CHECK_RESULT();
}
#endif
