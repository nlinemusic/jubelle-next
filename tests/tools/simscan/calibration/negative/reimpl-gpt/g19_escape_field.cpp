#include <string>

std::string escapeField(const std::string& input) {
    const char hex[] = "0123456789ABCDEF";
    std::string result;
    for (unsigned char c : input) {
        switch (c) {
        case '\\': result += "\\\\"; break;
        case '\n': result += "\\n"; break;
        case '\t': result += "\\t"; break;
        case '\r': result += "\\r"; break;
        default:
            if (c < 32 || c == 127) {
                result += "\\x";
                result += hex[c >> 4];
                result += hex[c & 15];
            } else result += static_cast<char>(c);
        }
    }
    return result;
}
