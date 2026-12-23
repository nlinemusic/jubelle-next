// Pseudo-foreign calibration code (invented for the scanner's self-test).
// Tokenizer for the relaxed settings text of pseudo-gamma: brace-and-bracket
// structure, '#' and '//' comments, bare words, quoted strings with escapes
// and strict numbers.

#include <cctype>
#include <cstdint>
#include <optional>
#include <string>
#include <vector>

namespace pgam {

enum class Tok { LBrace, RBrace, LBracket, RBracket, Colon, Comma, Equals, String, Number, Word, End, Error };

struct Token {
    Tok kind = Tok::End;
    std::string text;   // decoded string, number spelling, word, or error message
    double number = 0.0;
    int line = 1;       // 1-based
    int column = 1;     // 1-based, in bytes
};

// Appends the UTF-8 form of a code point. Surrogate halves and values above
// 0x10FFFF are refused.
bool appendUtf8(std::string& out, std::uint32_t cp)
{
    if (cp >= 0xD800 && cp <= 0xDFFF) {
        return false;
    }
    if (cp < 0x80) {
        out.push_back(static_cast<char>(cp));
    } else if (cp < 0x800) {
        out.push_back(static_cast<char>(0xC0 | (cp >> 6)));
        out.push_back(static_cast<char>(0x80 | (cp & 0x3F)));
    } else if (cp < 0x10000) {
        out.push_back(static_cast<char>(0xE0 | (cp >> 12)));
        out.push_back(static_cast<char>(0x80 | ((cp >> 6) & 0x3F)));
        out.push_back(static_cast<char>(0x80 | (cp & 0x3F)));
    } else if (cp <= 0x10FFFF) {
        out.push_back(static_cast<char>(0xF0 | (cp >> 18)));
        out.push_back(static_cast<char>(0x80 | ((cp >> 12) & 0x3F)));
        out.push_back(static_cast<char>(0x80 | ((cp >> 6) & 0x3F)));
        out.push_back(static_cast<char>(0x80 | (cp & 0x3F)));
    } else {
        return false;
    }
    return true;
}

// Strict number spelling: optional '-', then "0" or a digit run not starting
// with 0, optional '.' with at least one digit, optional exponent 'e'/'E'
// with optional sign and at least one digit. Returns the length matched at
// 'pos', or 0 if there is no number there.
std::size_t matchNumber(const std::string& s, std::size_t pos)
{
    std::size_t i = pos;
    auto digit = [&s](std::size_t k) { return k < s.size() && std::isdigit(static_cast<unsigned char>(s[k])); };
    if (i < s.size() && s[i] == '-') {
        ++i;
    }
    if (!digit(i)) {
        return 0;
    }
    if (s[i] == '0') {
        ++i;
        if (digit(i)) {
            return 0; // leading zero
        }
    } else {
        while (digit(i)) {
            ++i;
        }
    }
    if (i < s.size() && s[i] == '.') {
        if (!digit(i + 1)) {
            return 0;
        }
        ++i;
        while (digit(i)) {
            ++i;
        }
    }
    if (i < s.size() && (s[i] == 'e' || s[i] == 'E')) {
        std::size_t k = i + 1;
        if (k < s.size() && (s[k] == '+' || s[k] == '-')) {
            ++k;
        }
        if (!digit(k)) {
            return 0;
        }
        while (digit(k)) {
            ++k;
        }
        i = k;
    }
    return i - pos;
}

class Tokenizer {
public:
    explicit Tokenizer(const std::string& src) : s_(src) {}

    std::vector<Token> all()
    {
        std::vector<Token> out;
        while (true) {
            Token t = next();
            out.push_back(t);
            if (t.kind == Tok::End || t.kind == Tok::Error) {
                break;
            }
        }
        return out;
    }

    Token next()
    {
        skipSpaceAndComments();
        Token t;
        t.line = line_;
        t.column = col_;
        if (failed_) {
            t.kind = Tok::Error;
            t.text = error_;
            return t;
        }
        if (i_ >= s_.size()) {
            t.kind = Tok::End;
            return t;
        }
        char c = s_[i_];
        switch (c) {
        case '{': advance(1); t.kind = Tok::LBrace; return t;
        case '}': advance(1); t.kind = Tok::RBrace; return t;
        case '[': advance(1); t.kind = Tok::LBracket; return t;
        case ']': advance(1); t.kind = Tok::RBracket; return t;
        case ':': advance(1); t.kind = Tok::Colon; return t;
        case ',': advance(1); t.kind = Tok::Comma; return t;
        case '=': advance(1); t.kind = Tok::Equals; return t;
        case '"':
        case '\'':
            return readString(t, c);
        default:
            break;
        }
        if (c == '-' || std::isdigit(static_cast<unsigned char>(c))) {
            std::size_t n = matchNumber(s_, i_);
            if (n == 0) {
                return fail(t, "malformed number");
            }
            t.kind = Tok::Number;
            t.text = s_.substr(i_, n);
            t.number = std::stod(t.text);
            advance(n);
            if (i_ < s_.size() && isWordChar(s_[i_])) {
                return fail(t, "number runs into a word");
            }
            return t;
        }
        if (isWordStart(c)) {
            std::size_t k = i_;
            while (k < s_.size() && isWordChar(s_[k])) {
                ++k;
            }
            t.kind = Tok::Word;
            t.text = s_.substr(i_, k - i_);
            advance(k - i_);
            return t;
        }
        return fail(t, std::string("unexpected character '") + c + "'");
    }

private:
    static bool isWordStart(char c)
    {
        return std::isalpha(static_cast<unsigned char>(c)) || c == '_' || c == '$';
    }

    static bool isWordChar(char c)
    {
        return std::isalnum(static_cast<unsigned char>(c)) || c == '_' || c == '$' || c == '.';
    }

    void advance(std::size_t n)
    {
        for (std::size_t k = 0; k < n && i_ < s_.size(); ++k) {
            if (s_[i_] == '\n') {
                ++line_;
                col_ = 1;
            } else {
                ++col_;
            }
            ++i_;
        }
    }

    Token fail(Token t, const std::string& why)
    {
        failed_ = true;
        error_ = why;
        t.kind = Tok::Error;
        t.text = why;
        return t;
    }

    void skipSpaceAndComments()
    {
        while (i_ < s_.size()) {
            char c = s_[i_];
            if (c == ' ' || c == '\t' || c == '\r' || c == '\n') {
                advance(1);
            } else if (c == '#' || (c == '/' && i_ + 1 < s_.size() && s_[i_ + 1] == '/')) {
                while (i_ < s_.size() && s_[i_] != '\n') {
                    advance(1);
                }
            } else if (c == '/' && i_ + 1 < s_.size() && s_[i_ + 1] == '*') {
                std::size_t end = s_.find("*/", i_ + 2);
                if (end == std::string::npos) {
                    failed_ = true;
                    error_ = "unterminated comment";
                    i_ = s_.size();
                    return;
                }
                advance(end + 2 - i_);
            } else {
                return;
            }
        }
    }

    int hex4(std::size_t at) const
    {
        if (at + 4 > s_.size()) {
            return -1;
        }
        int v = 0;
        for (std::size_t k = at; k < at + 4; ++k) {
            char c = s_[k];
            int d;
            if (c >= '0' && c <= '9') d = c - '0';
            else if (c >= 'a' && c <= 'f') d = c - 'a' + 10;
            else if (c >= 'A' && c <= 'F') d = c - 'A' + 10;
            else return -1;
            v = v * 16 + d;
        }
        return v;
    }

    Token readString(Token t, char quote)
    {
        advance(1);
        std::string out;
        while (true) {
            if (i_ >= s_.size()) {
                return fail(t, "unterminated string");
            }
            char c = s_[i_];
            if (c == quote) {
                advance(1);
                break;
            }
            if (c == '\n') {
                return fail(t, "newline in string");
            }
            if (c != '\\') {
                out.push_back(c);
                advance(1);
                continue;
            }
            if (i_ + 1 >= s_.size()) {
                return fail(t, "unterminated string");
            }
            char e = s_[i_ + 1];
            switch (e) {
            case 'n': out.push_back('\n'); advance(2); break;
            case 't': out.push_back('\t'); advance(2); break;
            case 'r': out.push_back('\r'); advance(2); break;
            case 'b': out.push_back('\b'); advance(2); break;
            case 'f': out.push_back('\f'); advance(2); break;
            case '0': out.push_back('\0'); advance(2); break;
            case '\\': case '/': case '"': case '\'':
                out.push_back(e);
                advance(2);
                break;
            case 'u': {
                int hi = hex4(i_ + 2);
                if (hi < 0) {
                    return fail(t, "bad \\u escape");
                }
                advance(6);
                std::uint32_t cp = static_cast<std::uint32_t>(hi);
                if (cp >= 0xD800 && cp <= 0xDBFF) {
                    if (i_ + 1 >= s_.size() || s_[i_] != '\\' || s_[i_ + 1] != 'u') {
                        return fail(t, "lone high surrogate");
                    }
                    int lo = hex4(i_ + 2);
                    if (lo < 0xDC00 || lo > 0xDFFF) {
                        return fail(t, "bad low surrogate");
                    }
                    advance(6);
                    cp = 0x10000 + ((cp - 0xD800) << 10) + (static_cast<std::uint32_t>(lo) - 0xDC00);
                } else if (cp >= 0xDC00 && cp <= 0xDFFF) {
                    return fail(t, "lone low surrogate");
                }
                appendUtf8(out, cp);
                break;
            }
            default:
                return fail(t, std::string("unknown escape \\") + e);
            }
        }
        t.kind = Tok::String;
        t.text = out;
        return t;
    }

    const std::string& s_;
    std::size_t i_ = 0;
    int line_ = 1;
    int col_ = 1;
    bool failed_ = false;
    std::string error_;
};

// Convenience: the token list of a whole text; the last token is End or Error.
std::vector<Token> tokenizeSettings(const std::string& src)
{
    return Tokenizer(src).all();
}

} // namespace pgam
