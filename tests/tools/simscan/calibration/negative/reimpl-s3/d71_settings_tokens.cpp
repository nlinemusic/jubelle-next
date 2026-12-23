// Description 71: break a settings text into tokens with line and column.
#include <cstddef>
#include <cstdint>
#include <cstdlib>
#include <string>
#include <vector>

namespace reimpl_s3 {

enum class TokenKind { Punct, String, Number, Word, End, Error };

struct Token {
    TokenKind kind = TokenKind::End;
    std::string text;   // punctuation, decoded string, number text, word, or error message
    double value = 0;   // numbers only
    int line = 1;
    int column = 1;
};

namespace {

bool is_alpha(char c) { return (c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z'); }
bool is_digit(char c) { return c >= '0' && c <= '9'; }
bool is_word_char(char c) { return is_alpha(c) || is_digit(c) || c == '_' || c == '$' || c == '.'; }

int hex_digit(char c) {
    if (is_digit(c)) return c - '0';
    if (c >= 'a' && c <= 'f') return c - 'a' + 10;
    if (c >= 'A' && c <= 'F') return c - 'A' + 10;
    return -1;
}

void put_utf8(std::string& out, std::uint32_t cp) {
    if (cp < 0x80) {
        out += static_cast<char>(cp);
    } else if (cp < 0x800) {
        out += static_cast<char>(0xC0 | (cp >> 6));
        out += static_cast<char>(0x80 | (cp & 0x3F));
    } else if (cp < 0x10000) {
        out += static_cast<char>(0xE0 | (cp >> 12));
        out += static_cast<char>(0x80 | ((cp >> 6) & 0x3F));
        out += static_cast<char>(0x80 | (cp & 0x3F));
    } else {
        out += static_cast<char>(0xF0 | (cp >> 18));
        out += static_cast<char>(0x80 | ((cp >> 12) & 0x3F));
        out += static_cast<char>(0x80 | ((cp >> 6) & 0x3F));
        out += static_cast<char>(0x80 | (cp & 0x3F));
    }
}

std::size_t number_length(const std::string& s, std::size_t pos) {
    std::size_t i = pos;
    const std::size_t n = s.size();
    if (i < n && s[i] == '-') ++i;
    if (i >= n || !is_digit(s[i])) return 0;
    if (s[i] == '0') {
        ++i;
        if (i < n && is_digit(s[i])) return 0;
    } else {
        while (i < n && is_digit(s[i])) ++i;
    }
    if (i < n && s[i] == '.') {
        ++i;
        if (i >= n || !is_digit(s[i])) return 0;
        while (i < n && is_digit(s[i])) ++i;
    }
    if (i < n && (s[i] == 'e' || s[i] == 'E')) {
        ++i;
        if (i < n && (s[i] == '+' || s[i] == '-')) ++i;
        if (i >= n || !is_digit(s[i])) return 0;
        while (i < n && is_digit(s[i])) ++i;
    }
    return i - pos;
}

class Lexer {
public:
    explicit Lexer(const std::string& src) : s_(src) {}

    std::vector<Token> run() {
        std::vector<Token> out;
        for (;;) {
            if (!skip_space_and_comments()) {
                out.push_back(error_here("unterminated comment"));
                return out;
            }
            if (pos_ >= s_.size()) {
                Token end;
                end.kind = TokenKind::End;
                end.line = line_;
                end.column = column_;
                out.push_back(end);
                return out;
            }
            Token t = next();
            const bool stop = t.kind == TokenKind::Error;
            out.push_back(t);
            if (stop) return out;
        }
    }

private:
    char peek(std::size_t ahead = 0) const {
        return pos_ + ahead < s_.size() ? s_[pos_ + ahead] : '\0';
    }

    void advance() {
        if (s_[pos_] == '\n') {
            ++line_;
            column_ = 1;
        } else {
            ++column_;
        }
        ++pos_;
    }

    Token error_at(int line, int column, const std::string& message) const {
        Token t;
        t.kind = TokenKind::Error;
        t.text = message;
        t.line = line;
        t.column = column;
        return t;
    }

    Token error_here(const std::string& message) const { return error_at(err_line_, err_column_, message); }

    // Returns false on an unterminated block comment (position recorded).
    bool skip_space_and_comments() {
        while (pos_ < s_.size()) {
            const char c = peek();
            if (c == ' ' || c == '\t' || c == '\r' || c == '\n') {
                advance();
            } else if (c == '#' || (c == '/' && peek(1) == '/')) {
                while (pos_ < s_.size() && peek() != '\n') advance();
            } else if (c == '/' && peek(1) == '*') {
                err_line_ = line_;
                err_column_ = column_;
                advance();
                advance();
                bool closed = false;
                while (pos_ < s_.size()) {
                    if (peek() == '*' && peek(1) == '/') {
                        advance();
                        advance();
                        closed = true;
                        break;
                    }
                    advance();
                }
                if (!closed) return false;
            } else {
                break;
            }
        }
        return true;
    }

    Token next() {
        const int line = line_;
        const int column = column_;
        const char c = peek();

        if (c == '{' || c == '}' || c == '[' || c == ']' || c == ':' || c == ',' || c == '=') {
            advance();
            Token t;
            t.kind = TokenKind::Punct;
            t.text = std::string(1, c);
            t.line = line;
            t.column = column;
            return t;
        }
        if (c == '"' || c == '\'') return string_token(line, column);
        if (c == '-' || is_digit(c)) {
            const std::size_t len = number_length(s_, pos_);
            if (len == 0 || is_word_char(peek(len))) return error_at(line, column, "malformed number");
            Token t;
            t.kind = TokenKind::Number;
            t.text = s_.substr(pos_, len);
            t.value = std::strtod(t.text.c_str(), nullptr);
            t.line = line;
            t.column = column;
            for (std::size_t k = 0; k < len; ++k) advance();
            return t;
        }
        if (is_alpha(c) || c == '_' || c == '$') {
            Token t;
            t.kind = TokenKind::Word;
            t.line = line;
            t.column = column;
            while (pos_ < s_.size() && is_word_char(peek())) {
                t.text += peek();
                advance();
            }
            return t;
        }
        return error_at(line, column, std::string("unknown character '") + c + "'");
    }

    bool read_hex4(std::uint32_t& out) {
        std::uint32_t v = 0;
        for (int k = 0; k < 4; ++k) {
            const int d = hex_digit(peek());
            if (d < 0) return false;
            v = v * 16 + static_cast<std::uint32_t>(d);
            advance();
        }
        out = v;
        return true;
    }

    Token string_token(int line, int column) {
        const char quote = peek();
        advance();
        Token t;
        t.kind = TokenKind::String;
        t.line = line;
        t.column = column;
        for (;;) {
            if (pos_ >= s_.size() || peek() == '\n') return error_at(line, column, "unterminated string");
            const char c = peek();
            if (c == quote) {
                advance();
                return t;
            }
            if (c != '\\') {
                t.text += c;
                advance();
                continue;
            }
            const int esc_line = line_;
            const int esc_column = column_;
            advance();
            if (pos_ >= s_.size()) return error_at(line, column, "unterminated string");
            const char e = peek();
            advance();
            switch (e) {
                case 'n': t.text += '\n'; break;
                case 't': t.text += '\t'; break;
                case 'r': t.text += '\r'; break;
                case 'b': t.text += '\b'; break;
                case 'f': t.text += '\f'; break;
                case '0': t.text += '\0'; break;
                case '\\': t.text += '\\'; break;
                case '/': t.text += '/'; break;
                case '"': t.text += '"'; break;
                case '\'': t.text += '\''; break;
                case 'u': {
                    std::uint32_t cp = 0;
                    if (!read_hex4(cp)) return error_at(esc_line, esc_column, "bad escape");
                    if (cp >= 0xDC00 && cp <= 0xDFFF) return error_at(esc_line, esc_column, "lone surrogate");
                    if (cp >= 0xD800 && cp <= 0xDBFF) {
                        if (peek() != '\\' || peek(1) != 'u') {
                            return error_at(esc_line, esc_column, "lone surrogate");
                        }
                        advance();
                        advance();
                        std::uint32_t low = 0;
                        if (!read_hex4(low)) return error_at(esc_line, esc_column, "bad escape");
                        if (low < 0xDC00 || low > 0xDFFF) return error_at(esc_line, esc_column, "lone surrogate");
                        cp = 0x10000 + ((cp - 0xD800) << 10) + (low - 0xDC00);
                    }
                    put_utf8(t.text, cp);
                    break;
                }
                default:
                    return error_at(esc_line, esc_column, "bad escape");
            }
        }
    }

    const std::string& s_;
    std::size_t pos_ = 0;
    int line_ = 1;
    int column_ = 1;
    int err_line_ = 1;
    int err_column_ = 1;
};

}  // namespace

std::vector<Token> tokenize_settings(const std::string& text) { return Lexer(text).run(); }

}  // namespace reimpl_s3

#ifdef REIMPL_S3_CHECK
#include "check.h"
int main() {
    using namespace reimpl_s3;
    auto a = tokenize_settings("# comment\nname = \"Flute\" // note\nsize: [1, -2.5e1]\n");
    CHECK(a.size() == 11);
    CHECK(a[0].kind == TokenKind::Word && a[0].text == "name" && a[0].line == 2 && a[0].column == 1);
    CHECK(a[2].kind == TokenKind::String && a[2].text == "Flute" && a[2].column == 8);
    CHECK(a[8].kind == TokenKind::Number && a[8].value == -25 && a[8].line == 3);
    CHECK(a.back().kind == TokenKind::End);

    auto s = tokenize_settings("'a\\tb\\u00e9\\uD834\\uDD1E\\''");
    CHECK(s[0].kind == TokenKind::String && s[0].text == "a\tb\xC3\xA9\xF0\x9D\x84\x9E'");

    CHECK(tokenize_settings("/* x */ $v.w_2").at(0).text == "$v.w_2");
    CHECK(tokenize_settings("/* open").at(0).kind == TokenKind::Error);
    CHECK(tokenize_settings("\"abc").at(0).text == "unterminated string");
    CHECK(tokenize_settings("\"a\nb\"").at(0).kind == TokenKind::Error);
    CHECK(tokenize_settings("\"\\q\"").at(0).text == "bad escape");
    CHECK(tokenize_settings("\"\\uD834x\"").at(0).text == "lone surrogate");
    CHECK(tokenize_settings("\"\\uDD1E\"").at(0).text == "lone surrogate");
    CHECK(tokenize_settings("012").at(0).text == "malformed number");
    CHECK(tokenize_settings("12px").at(0).text == "malformed number");
    auto bad = tokenize_settings("a ; b");
    CHECK(bad.size() == 2 && bad[1].kind == TokenKind::Error && bad[1].column == 3);
    CHECK(tokenize_settings("").size() == 1);
    return CHECK_RESULT();
}
#endif
