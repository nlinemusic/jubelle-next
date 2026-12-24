#include <string>
#include <vector>
#include <optional>
#include <algorithm>
#include <cctype>

struct Meter { std::vector<int> parts; int bottom; bool symbol; };

std::optional<Meter> parseMeter(std::string text) {
    text.erase(std::remove_if(text.begin(), text.end(), [](unsigned char c) {
        return std::isspace(c);
    }), text.end());
    if (text == "C" || text == "c") return Meter{{4}, 4, true};
    if (text == "C|" || text == "c|") return Meter{{2}, 2, true};
    Meter result{{}, 0, false};
    std::size_t p = 0;
    auto number = [&]() {
        std::size_t start = p;
        int n = 0;
        while (p < text.size() && text[p] >= '0' && text[p] <= '9') {
            if (p-start == 2) return -1;
            n = n*10 + text[p++]-'0';
        }
        return p == start ? -1 : n;
    };
    for (;;) {
        int part = number();
        if (part < 1) return std::nullopt;
        result.parts.push_back(part);
        if (p == text.size()) return std::nullopt;
        if (text[p] == '/') { ++p; break; }
        if (text[p++] != '+') return std::nullopt;
    }
    int bottom = 0;
    while (p < text.size() && text[p] >= '0' && text[p] <= '9') {
        bottom = bottom*10 + text[p++]-'0';
        if (bottom > 64) return std::nullopt;
    }
    if (p != text.size() || bottom < 1 || (bottom & (bottom - 1))) return std::nullopt;
    result.bottom = bottom;
    return result;
}
