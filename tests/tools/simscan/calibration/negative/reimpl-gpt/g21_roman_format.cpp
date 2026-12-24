#include <string>
#include <cctype>

std::string romanNumeral(int n, bool lowerCase) {
    if (n < 1 || n > 3999) return {};
    const int values[] = {1000, 900, 500, 400, 100, 90, 50, 40, 10, 9, 5, 4, 1};
    const char* symbols[] = {"M", "CM", "D", "CD", "C", "XC", "L", "XL", "X", "IX", "V", "IV", "I"};
    std::string result;
    for (int i = 0; i < 13; ++i) {
        while (n >= values[i]) {
            result += symbols[i];
            n -= values[i];
        }
    }
    if (lowerCase)
        for (auto& c : result) c = static_cast<char>(std::tolower(c));
    return result;
}
