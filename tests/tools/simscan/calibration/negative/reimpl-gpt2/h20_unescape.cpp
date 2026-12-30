#include <string_view>
#include <string>
#include <optional>

std::optional<std::string> unescapeField(std::string_view input) {
    auto hex = [](char c) {
        if (c >= '0' && c <= '9') return c - '0';
        if (c >= 'A' && c <= 'F') return 10 + c - 'A';
        if (c >= 'a' && c <= 'f') return 10 + c - 'a';
        return -1;
    };
    std::string result;
    for (std::size_t i = 0; i < input.size(); ++i) {
        if (input[i] != '\\') {
            result += input[i];
            continue;
        }
        if (++i == input.size())
            return std::nullopt;
        switch (input[i]) {
        case '\\': result += '\\'; break;
        case 'n': result += '\n'; break;
        case 't': result += '\t'; break;
        case 'r': result += '\r'; break;
        case 'x': {
            if (input.size() - i < 3)
                return std::nullopt;
            int hi = hex(input[i+1]), lo = hex(input[i+2]);
            if (hi < 0 || lo < 0)
                return std::nullopt;
            result += static_cast<char>(hi * 16 + lo);
            i += 2;
            break;
        }
        default: return std::nullopt;
        }
    }
    return result;
}
