#include <string>

std::size_t decimalLength(const std::string& text, std::size_t start) {
    if (start >= text.size()) return 0;
    std::size_t pos = start;
    auto digit = [&]() { return pos < text.size() && text[pos] >= '0' && text[pos] <= '9'; };
    auto consume = [&](char c) {
        if (pos < text.size() && text[pos] == c) { ++pos; return true; }
        return false;
    };
    consume('-');
    if (!digit()) return 0;
    if (consume('0')) {
        if (digit()) return 0;
    } else while (digit()) ++pos;
    if (consume('.')) {
        if (!digit()) return 0;
        while (digit()) ++pos;
    }
    if (consume('e') || consume('E')) {
        if (!consume('+')) consume('-');
        if (!digit()) return 0;
        while (digit()) ++pos;
    }
    return pos-start;
}
