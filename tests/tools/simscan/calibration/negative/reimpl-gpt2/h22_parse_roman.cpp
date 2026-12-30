#include <optional>
#include <string>
#include <cctype>

std::optional<int> parseRoman(std::string s) {
    if (s.empty() || s.size() > 15)
        return std::nullopt;
    for (char& c : s)
        c = std::toupper(static_cast<unsigned char>(c));
    std::size_t i = 0;
    auto take = [&](char c) {
        if (i == s.size() || s[i] != c)
            return false;
        ++i;
        return true;
    };
    auto digit = [&](char one, char five, char ten) {
        if (take(one)) {
            if (take(ten)) return 9;
            if (take(five)) return 4;
            int n = 1;
            while (n < 3 && take(one)) ++n;
            return n;
        }
        if (!take(five))
            return 0;
        int n = 5;
        while (n < 8 && take(one)) ++n;
        return n;
    };
    int value = 0;
    while (value < 3000 && take('M'))
        value += 1000;
    value += 100 * digit('C', 'D', 'M');
    value += 10 * digit('X', 'L', 'C');
    value += digit('I', 'V', 'X');
    if (i != s.size())
        return std::nullopt;
    return value;
}
