#include <cstdint>
#include <cstdlib>
#include <string>
#include <vector>

enum class TokenKind { Punctuation, String, Number, Word, End, Error };
struct Token {
    TokenKind kind;
    std::string text;
    std::size_t line, column;
    double number = 0;
};

std::vector<Token> tokenizeSettings(const std::string& input) {
    std::vector<Token> tokens;
    std::size_t pos = 0, line = 1, col = 1;
    auto more = [&]() { return pos < input.size(); };
    auto peek = [&](char c) { return more() && input[pos] == c; };
    auto advance = [&]() {
        char c = input[pos++];
        if (c == '\r') {
            ++line; col = 1;
        } else if (c == '\n') {
            if (pos < 2 || input[pos-2] != '\r') ++line;
            col = 1;
        } else ++col;
        return c;
    };
    auto accept = [&](char c) {
        if (!peek(c)) return false;
        advance();
        return true;
    };
    auto digit = [](char c) { return c >= '0' && c <= '9'; };
    auto word = [&](char c) {
        return (c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z') ||
               digit(c) || c == '_' || c == '$' || c == '.';
    };
    auto error = [&](std::string message) {
        tokens.push_back({TokenKind::Error, message, line, col});
        return tokens;
    };
    auto hex = [](char c) {
        if (c >= '0' && c <= '9') return c-'0';
        if (c >= 'A' && c <= 'F') return c-'A'+10;
        if (c >= 'a' && c <= 'f') return c-'a'+10;
        return -1;
    };
    auto fourHex = [&]() {
        int value = 0;
        for (int k = 0; k < 4; ++k) {
            if (!more() || hex(input[pos]) < 0) return -1;
            value = 16*value + hex(advance());
        }
        return value;
    };
    auto utf8 = [](std::string& out, int cp) {
        auto byte = [&](int b) { out.push_back(static_cast<char>(b)); };
        if (cp <= 0x7f) byte(cp);
        else {
            if (cp > 0xffff) {
                byte(0xf0 | (cp >> 18));
                byte(0x80 | ((cp >> 12) & 63));
            } else if (cp > 0x7ff) byte(0xe0 | (cp >> 12));
            else byte(0xc0 | (cp >> 6));
            if (cp > 0x7ff) byte(0x80 | ((cp >> 6) & 63));
            byte(0x80 | (cp & 63));
        }
    };
    while (more()) {
        char c = input[pos];
        if (c == ' ' || c == '\t' || c == '\r' || c == '\n') { advance(); continue; }
        if (c == '#' || input.compare(pos, 2, "//") == 0) {
            while (more() && !peek('\r') && !peek('\n')) advance();
            continue;
        }
        if (input.compare(pos, 2, "/*") == 0) {
            advance(); advance();
            while (more() && input.compare(pos, 2, "*/") != 0) advance();
            if (!more()) return error("Unterminated comment");
            advance(); advance();
            continue;
        }
        std::size_t start = pos, startLine = line, startCol = col;
        Token token{TokenKind::Word, "", startLine, startCol};
        if (std::string("{}[]:,=").find(c) != std::string::npos) {
            token.kind = TokenKind::Punctuation;
            token.text += advance();
        } else if (c == '"' || c == '\'') {
            token.kind = TokenKind::String;
            char quote = advance();
            bool closed = false;
            while (more()) {
                if (peek(quote)) { advance(); closed = true; break; }
                if (peek('\n') || peek('\r')) return error("Unterminated string");
                if (!accept('\\')) { token.text += advance(); continue; }
                if (!more()) return error("Unterminated string");
                switch (input[pos]) {
                case 'n': token.text += '\n'; advance(); break;
                case 't': token.text += '\t'; advance(); break;
                case 'r': token.text += '\r'; advance(); break;
                case 'b': token.text += '\b'; advance(); break;
                case 'f': token.text += '\f'; advance(); break;
                case '0': token.text += '\0'; advance(); break;
                case '\\': case '/': case '"': case '\'':
                    token.text += advance();
                    break;
                case 'u': {
                    advance();
                    int cp = fourHex();
                    if (cp < 0) return error("Bad Unicode escape");
                    if (cp >= 0xd800 && cp <= 0xdbff) {
                        if (!accept('\\') || !accept('u')) return error("Lone high surrogate");
                        int low = fourHex();
                        if (low < 0xdc00 || low > 0xdfff) return error("Lone high surrogate");
                        cp = 0x10000 + (cp-0xd800)*1024 + low-0xdc00;
                    } else if (cp >= 0xdc00 && cp <= 0xdfff) return error("Lone low surrogate");
                    utf8(token.text, cp);
                    break;
                }
                default: return error("Bad escape");
                }
            }
            if (!closed) return error("Unterminated string");
        } else if (c == '-' || digit(c)) {
            token.kind = TokenKind::Number;
            auto atDigit = [&]() { return more() && digit(input[pos]); };
            accept('-');
            if (!atDigit()) return error("Malformed number");
            if (accept('0')) {
                if (atDigit()) return error("Leading zero in number");
            } else while (atDigit()) advance();
            if (accept('.')) {
                if (!atDigit()) return error("Malformed fraction");
                while (atDigit()) advance();
            }
            if (accept('e') || accept('E')) {
                if (!accept('+')) accept('-');
                if (!atDigit()) return error("Malformed exponent");
                while (atDigit()) advance();
            }
            if (more() && word(input[pos])) return error("Word character after number");
            token.text = input.substr(start, pos-start);
            token.number = std::strtod(token.text.c_str(), nullptr);
        } else if (word(c) && c != '.') {
            token.kind = TokenKind::Word;
            while (more() && word(input[pos])) token.text += advance();
        } else return error("Unknown character");
        tokens.push_back(token);
    }
    tokens.push_back({TokenKind::End, "", line, col});
    return tokens;
}
