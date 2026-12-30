#include <string>
#include <cctype>

std::string roman(int value, bool lowercase = false) {
    if (value < 1 || value > 3999)
        return {};
    struct Symbol { int amount; const char* letters; };
    constexpr Symbol symbols[] = {
        {1000,"M"}, {900,"CM"}, {500,"D"}, {400,"CD"}, {100,"C"},
        {90,"XC"}, {50,"L"}, {40,"XL"}, {10,"X"}, {9,"IX"},
        {5,"V"}, {4,"IV"}, {1,"I"}
    };
    std::string result;
    for (auto s : symbols) {
        while (value >= s.amount) {
            value -= s.amount;
            result += s.letters;
        }
    }
    if (lowercase)
        for (char& c : result)
            c = std::tolower(c);
    return result;
}
