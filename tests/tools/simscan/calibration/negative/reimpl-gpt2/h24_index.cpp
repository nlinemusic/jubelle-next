#include <string_view>
#include <cctype>

int rehearsalIndex(std::string_view label) {
    constexpr std::string_view letters = "ABCDEFGHJKLMNPQRSTUVWXYZ";
    if (label.empty() || label.size() > 6)
        return -1;
    int result = 0;
    for (unsigned char c : label) {
        auto pos = letters.find(std::toupper(c));
        if (pos == letters.npos)
            return -1;
        result = result * 24 + static_cast<int>(pos) + 1;
    }
    return result - 1;
}
