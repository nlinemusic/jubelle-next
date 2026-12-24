#include <string>
#include <optional>

std::optional<std::string> unescapeField(const std::string& input) {
    auto hex = [](char c) {
        if (c >= '0' && c <= '9') return c - '0';
        if (c >= 'a' && c <= 'f') return c - 'a' + 10;
        if (c >= 'A' && c <= 'F') return c - 'A' + 10;
        return -1;
    };
    std::string result;
    for (std::size_t i = 0; i < input.size(); ++i) {
        char c = input[i];
        if (c != '\\') { result += c; continue; }
        if (++i == input.size()) return std::nullopt;
        switch (input[i]) {
        case '\\': result += '\\'; break;
        case 'n': result += '\n'; break;
        case 't': result += '\t'; break;
        case 'r': result += '\r'; break;
        case 'x': {
            if (input.size() - i < 3) return std::nullopt;
            int a = hex(input[++i]);
            int b = hex(input[++i]);
            if (a < 0 || b < 0) return std::nullopt;
            result += static_cast<char>(a * 16 + b);
            break;
        }
        default: return std::nullopt;
        }
    }
    return result;
}
