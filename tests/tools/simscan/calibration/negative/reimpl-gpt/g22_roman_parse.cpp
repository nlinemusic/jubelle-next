#include <string>
#include <optional>
#include <cctype>

std::optional<int> parseRoman(std::string text) {
    if (text.empty() || text.size() > 15) return std::nullopt;
    for (char& c : text) c = static_cast<char>(std::toupper(static_cast<unsigned char>(c)));
    const int values[] = {1000, 900, 500, 400, 100, 90, 50, 40, 10, 9, 5, 4, 1};
    const char* symbols[] = {"M", "CM", "D", "CD", "C", "XC", "L", "XL", "X", "IX", "V", "IV", "I"};
    int number = 0;
    std::size_t pos = 0;
    for (int i = 0; i < 13; ++i) {
        std::string symbol = symbols[i];
        while (text.compare(pos, symbol.size(), symbol) == 0) {
            number += values[i];
            pos += symbol.size();
        }
    }
    if (pos != text.size() || number > 3999) return std::nullopt;
    std::string canonical;
    int remainder = number;
    for (int i = 0; i < 13; ++i) {
        while (remainder >= values[i]) {
            remainder -= values[i];
            canonical += symbols[i];
        }
    }
    return canonical == text ? std::optional<int>(number) : std::nullopt;
}
