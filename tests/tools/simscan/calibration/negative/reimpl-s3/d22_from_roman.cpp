// Description 22: read a Roman numeral, accepting only the canonical spelling.
#include <cctype>
#include <cstddef>
#include <optional>
#include <string>

namespace reimpl_s3 {

namespace {

int letter_value(char c) {
    switch (c) {
        case 'I': return 1;
        case 'V': return 5;
        case 'X': return 10;
        case 'L': return 50;
        case 'C': return 100;
        case 'D': return 500;
        case 'M': return 1000;
        default: return 0;
    }
}

std::string canonical(int value) {
    static const int amounts[] = {1000, 900, 500, 400, 100, 90, 50, 40, 10, 9, 5, 4, 1};
    static const char* const texts[] = {"M",  "CM", "D",  "CD", "C",  "XC", "L",
                                        "XL", "X",  "IX", "V",  "IV", "I"};
    std::string out;
    for (int k = 0; k < 13; ++k) {
        while (value >= amounts[k]) {
            out += texts[k];
            value -= amounts[k];
        }
    }
    return out;
}

}  // namespace

std::optional<int> from_roman(const std::string& text) {
    if (text.empty() || text.size() > 15) return std::nullopt;
    std::string upper;
    upper.reserve(text.size());
    for (char c : text) {
        const char u = static_cast<char>(std::toupper(static_cast<unsigned char>(c)));
        if (letter_value(u) == 0) return std::nullopt;
        upper += u;
    }
    int total = 0;
    for (std::size_t i = 0; i < upper.size(); ++i) {
        const int v = letter_value(upper[i]);
        const int after = i + 1 < upper.size() ? letter_value(upper[i + 1]) : 0;
        total += v < after ? -v : v;
    }
    if (total < 1 || total > 3999) return std::nullopt;
    if (canonical(total) != upper) return std::nullopt;
    return total;
}

}  // namespace reimpl_s3

#ifdef REIMPL_S3_CHECK
#include "check.h"
int main() {
    using reimpl_s3::from_roman;
    CHECK(from_roman("XIV") == 14);
    CHECK(from_roman("mCmXcIv") == 1994);
    CHECK(!from_roman("IIII"));
    CHECK(!from_roman("IC"));
    CHECK(!from_roman(""));
    CHECK(!from_roman("XA"));
    CHECK(!from_roman("MMMDCCCLXXXVIIIX"));
    CHECK(from_roman("MMMDCCCLXXXVIII") == 3888);
    return CHECK_RESULT();
}
#endif
