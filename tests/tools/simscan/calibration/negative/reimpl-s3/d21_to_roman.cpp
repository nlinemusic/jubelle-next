// Description 21: write 1..3999 as a Roman numeral.
#include <cctype>
#include <string>

namespace reimpl_s3 {

std::string to_roman(int value, bool upper_case) {
    if (value < 1 || value > 3999) return std::string();
    struct Step {
        int amount;
        const char* text;
    };
    static const Step steps[] = {
        {1000, "M"}, {900, "CM"}, {500, "D"}, {400, "CD"}, {100, "C"}, {90, "XC"},
        {50, "L"},   {40, "XL"},  {10, "X"},  {9, "IX"},   {5, "V"},   {4, "IV"},
        {1, "I"},
    };
    std::string out;
    for (const Step& s : steps) {
        while (value >= s.amount) {
            out += s.text;
            value -= s.amount;
        }
    }
    if (!upper_case) {
        for (char& c : out) c = static_cast<char>(std::tolower(static_cast<unsigned char>(c)));
    }
    return out;
}

}  // namespace reimpl_s3

#ifdef REIMPL_S3_CHECK
#include "check.h"
int main() {
    using reimpl_s3::to_roman;
    CHECK(to_roman(4, true) == "IV");
    CHECK(to_roman(900, true) == "CM");
    CHECK(to_roman(1994, true) == "MCMXCIV");
    CHECK(to_roman(3999, false) == "mmmcmxcix");
    CHECK(to_roman(0, true).empty());
    CHECK(to_roman(4000, true).empty());
    return CHECK_RESULT();
}
#endif
