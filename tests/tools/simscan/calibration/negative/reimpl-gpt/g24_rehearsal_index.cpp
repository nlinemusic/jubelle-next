#include <string>
#include <cctype>

int rehearsalIndex(const std::string& label) {
    static const std::string letters = "ABCDEFGHJKLMNPQRSTUVWXYZ";
    if (label.empty() || label.size() > 6) return -1;
    int result = 0;
    for (unsigned char c : label) {
        auto pos = letters.find(static_cast<char>(std::toupper(c)));
        if (pos == std::string::npos) return -1;
        result = result * 24 + static_cast<int>(pos) + 1;
    }
    return result - 1;
}
