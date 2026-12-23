// Pseudo-foreign calibration code (invented for the scanner's self-test).
// Text helpers of the pseudo-gamma code base: delimited fields, word wrap,
// natural ordering, wildcard patterns, bounded edit distance and field escaping.

#include <algorithm>
#include <cctype>
#include <cstdint>
#include <cstdlib>
#include <optional>
#include <string>
#include <vector>

namespace pgam {

struct FieldSplitResult {
    std::vector<std::string> fields;
    bool ok = true;
    std::size_t errorColumn = 0;
};

static std::string stripSpaces(const std::string& s)
{
    std::size_t b = 0;
    std::size_t e = s.size();
    while (b < e && (s[b] == ' ' || s[b] == '\t')) {
        ++b;
    }
    while (e > b && (s[e - 1] == ' ' || s[e - 1] == '\t')) {
        --e;
    }
    return s.substr(b, e - b);
}

// Splits one record line into fields separated by 'sep'. A field may be
// enclosed in double quotes; inside quotes, a doubled quote stands for one
// quote and the separator has no effect. Unquoted fields are optionally
// trimmed. Text after a closing quote up to the next separator is an error,
// except spaces and tabs.
FieldSplitResult splitRecordLine(const std::string& line, char sep, bool trimBare)
{
    FieldSplitResult out;
    std::string cur;
    std::size_t i = 0;
    const std::size_t n = line.size();
    bool fieldStarted = false;

    auto finishBare = [&]() {
        out.fields.push_back(trimBare ? stripSpaces(cur) : cur);
        cur.clear();
    };

    while (i <= n) {
        if (i == n) {
            if (fieldStarted || !out.fields.empty() || !cur.empty()) {
                finishBare();
            }
            break;
        }
        char c = line[i];
        if (!fieldStarted) {
            std::size_t j = i;
            while (j < n && (line[j] == ' ' || line[j] == '\t')) {
                ++j;
            }
            if (j < n && line[j] == '"') {
                std::size_t k = j + 1;
                std::string quoted;
                bool closed = false;
                while (k < n) {
                    if (line[k] == '"') {
                        if (k + 1 < n && line[k + 1] == '"') {
                            quoted.push_back('"');
                            k += 2;
                            continue;
                        }
                        closed = true;
                        ++k;
                        break;
                    }
                    quoted.push_back(line[k]);
                    ++k;
                }
                if (!closed) {
                    out.ok = false;
                    out.errorColumn = j;
                    return out;
                }
                while (k < n && (line[k] == ' ' || line[k] == '\t')) {
                    ++k;
                }
                if (k < n && line[k] != sep) {
                    out.ok = false;
                    out.errorColumn = k;
                    return out;
                }
                out.fields.push_back(quoted);
                if (k == n) {
                    return out;
                }
                i = k + 1;
                fieldStarted = false;
                if (i == n) {
                    out.fields.emplace_back();
                    return out;
                }
                continue;
            }
            fieldStarted = true;
        }
        if (c == sep) {
            finishBare();
            fieldStarted = false;
            ++i;
            if (i == n) {
                out.fields.emplace_back();
                return out;
            }
            continue;
        }
        cur.push_back(c);
        ++i;
    }
    return out;
}

// Greedy word wrap. Explicit newlines are kept; runs of spaces between words
// collapse to one; a word longer than the width is cut into width-sized
// pieces. Width below 1 is treated as 1.
std::vector<std::string> wrapParagraphs(const std::string& text, int width)
{
    if (width < 1) {
        width = 1;
    }
    const std::size_t w = static_cast<std::size_t>(width);
    std::vector<std::string> lines;
    std::size_t start = 0;
    while (true) {
        std::size_t nl = text.find('\n', start);
        std::string para = text.substr(start, nl == std::string::npos ? std::string::npos : nl - start);
        std::vector<std::string> words;
        std::string word;
        for (char c : para) {
            if (c == ' ' || c == '\t') {
                if (!word.empty()) {
                    words.push_back(word);
                    word.clear();
                }
            } else {
                word.push_back(c);
            }
        }
        if (!word.empty()) {
            words.push_back(word);
        }
        std::string line;
        bool emitted = false;
        for (std::string wd : words) {
            while (wd.size() > w) {
                if (!line.empty()) {
                    lines.push_back(line);
                    line.clear();
                }
                lines.push_back(wd.substr(0, w));
                emitted = true;
                wd = wd.substr(w);
            }
            if (wd.empty()) {
                continue;
            }
            if (line.empty()) {
                line = wd;
            } else if (line.size() + 1 + wd.size() <= w) {
                line += ' ';
                line += wd;
            } else {
                lines.push_back(line);
                emitted = true;
                line = wd;
            }
        }
        if (!line.empty() || !emitted) {
            lines.push_back(line);
        }
        if (nl == std::string::npos) {
            break;
        }
        start = nl + 1;
    }
    return lines;
}

// Ordering for display lists: letters compare without regard to case, runs of
// digits compare by value; equal values with different leading zeros order
// the shorter run first; a full tie falls back to plain byte order.
int naturalOrder(const std::string& a, const std::string& b)
{
    std::size_t i = 0;
    std::size_t j = 0;
    int zeroTie = 0;
    while (i < a.size() && j < b.size()) {
        unsigned char ca = static_cast<unsigned char>(a[i]);
        unsigned char cb = static_cast<unsigned char>(b[j]);
        if (std::isdigit(ca) && std::isdigit(cb)) {
            std::size_t ia = i;
            std::size_t jb = j;
            while (ia < a.size() && a[ia] == '0') {
                ++ia;
            }
            while (jb < b.size() && b[jb] == '0') {
                ++jb;
            }
            std::size_t ea = ia;
            std::size_t eb = jb;
            while (ea < a.size() && std::isdigit(static_cast<unsigned char>(a[ea]))) {
                ++ea;
            }
            while (eb < b.size() && std::isdigit(static_cast<unsigned char>(b[eb]))) {
                ++eb;
            }
            std::size_t la = ea - ia;
            std::size_t lb = eb - jb;
            if (la != lb) {
                return la < lb ? -1 : 1;
            }
            int c = a.compare(ia, la, b, jb, lb);
            if (c != 0) {
                return c < 0 ? -1 : 1;
            }
            std::size_t runA = ea - i;
            std::size_t runB = eb - j;
            if (zeroTie == 0 && runA != runB) {
                zeroTie = runA < runB ? -1 : 1;
            }
            i = ea;
            j = eb;
            continue;
        }
        int la = std::tolower(ca);
        int lb = std::tolower(cb);
        if (la != lb) {
            return la < lb ? -1 : 1;
        }
        ++i;
        ++j;
    }
    if (i < a.size()) {
        return 1;
    }
    if (j < b.size()) {
        return -1;
    }
    if (zeroTie != 0) {
        return zeroTie;
    }
    int c = a.compare(b);
    return c < 0 ? -1 : (c > 0 ? 1 : 0);
}

namespace {

// Matches a bracket class at pattern position p against character c. Returns
// the position after the closing bracket, or npos when the class is not
// closed (then the bracket is taken literally by the caller).
std::size_t matchClass(const std::string& pat, std::size_t p, char c, bool& matched)
{
    std::size_t k = p + 1;
    bool negate = false;
    if (k < pat.size() && pat[k] == '!') {
        negate = true;
        ++k;
    }
    bool any = false;
    bool first = true;
    while (k < pat.size() && (pat[k] != ']' || first)) {
        first = false;
        char lo = pat[k];
        char hi = lo;
        if (k + 2 < pat.size() && pat[k + 1] == '-' && pat[k + 2] != ']') {
            hi = pat[k + 2];
            k += 3;
        } else {
            ++k;
        }
        if (lo <= c && c <= hi) {
            any = true;
        }
    }
    if (k >= pat.size()) {
        return std::string::npos;
    }
    matched = negate ? !any : any;
    return k + 1;
}

} // namespace

// Wildcard pattern match over the whole subject: '*' any run, '?' one
// character, [..] classes with ranges and '!' negation, backslash escapes.
bool wildcardMatch(const std::string& pat, const std::string& s)
{
    std::size_t p = 0;
    std::size_t i = 0;
    std::size_t starP = std::string::npos;
    std::size_t starI = 0;
    while (i < s.size()) {
        if (p < pat.size()) {
            char pc = pat[p];
            if (pc == '*') {
                starP = p++;
                starI = i;
                continue;
            }
            if (pc == '?') {
                ++p;
                ++i;
                continue;
            }
            if (pc == '[') {
                bool m = false;
                std::size_t next = matchClass(pat, p, s[i], m);
                if (next != std::string::npos) {
                    if (m) {
                        p = next;
                        ++i;
                        continue;
                    }
                } else if (s[i] == '[') {
                    ++p;
                    ++i;
                    continue;
                }
            } else {
                if (pc == '\\' && p + 1 < pat.size()) {
                    if (pat[p + 1] == s[i]) {
                        p += 2;
                        ++i;
                        continue;
                    }
                } else if (pc == s[i]) {
                    ++p;
                    ++i;
                    continue;
                }
            }
        }
        if (starP != std::string::npos) {
            p = starP + 1;
            i = ++starI;
            continue;
        }
        return false;
    }
    while (p < pat.size() && pat[p] == '*') {
        ++p;
    }
    return p == pat.size();
}

// Edit distance (insert, delete, substitute, each cost 1) that gives up once
// every entry of a row exceeds 'limit' and then returns limit + 1.
int boundedEditDistance(const std::string& a, const std::string& b, int limit)
{
    if (limit < 0) {
        return 0;
    }
    const int la = static_cast<int>(a.size());
    const int lb = static_cast<int>(b.size());
    if (std::abs(la - lb) > limit) {
        return limit + 1;
    }
    std::vector<int> prev(lb + 1);
    std::vector<int> row(lb + 1);
    for (int j = 0; j <= lb; ++j) {
        prev[j] = j;
    }
    for (int i = 1; i <= la; ++i) {
        row[0] = i;
        int best = row[0];
        for (int j = 1; j <= lb; ++j) {
            int sub = prev[j - 1] + (a[i - 1] == b[j - 1] ? 0 : 1);
            int del = prev[j] + 1;
            int ins = row[j - 1] + 1;
            row[j] = std::min(sub, std::min(del, ins));
            best = std::min(best, row[j]);
        }
        if (best > limit) {
            return limit + 1;
        }
        std::swap(prev, row);
    }
    return prev[lb] > limit ? limit + 1 : prev[lb];
}

// Escapes a field for a one-line text record: backslash, newline, tab and
// carriage return get two-character escapes; other control bytes become
// \xHH with upper-case hex.
std::string escapeRecordField(const std::string& s)
{
    static const char* hex = "0123456789ABCDEF";
    std::string out;
    out.reserve(s.size());
    for (unsigned char c : s) {
        switch (c) {
        case '\\': out += "\\\\"; break;
        case '\n': out += "\\n"; break;
        case '\t': out += "\\t"; break;
        case '\r': out += "\\r"; break;
        default:
            if (c < 0x20 || c == 0x7F) {
                out += "\\x";
                out.push_back(hex[c >> 4]);
                out.push_back(hex[c & 15]);
            } else {
                out.push_back(static_cast<char>(c));
            }
        }
    }
    return out;
}

static int hexValue(char c)
{
    if (c >= '0' && c <= '9') {
        return c - '0';
    }
    if (c >= 'a' && c <= 'f') {
        return c - 'a' + 10;
    }
    if (c >= 'A' && c <= 'F') {
        return c - 'A' + 10;
    }
    return -1;
}

// Inverse of escapeRecordField; lower-case hex is accepted. Unknown escapes,
// a trailing lone backslash or bad hex digits make the whole input invalid.
std::optional<std::string> unescapeRecordField(const std::string& s)
{
    std::string out;
    for (std::size_t i = 0; i < s.size(); ++i) {
        char c = s[i];
        if (c != '\\') {
            out.push_back(c);
            continue;
        }
        if (i + 1 >= s.size()) {
            return std::nullopt;
        }
        char e = s[++i];
        if (e == '\\') {
            out.push_back('\\');
        } else if (e == 'n') {
            out.push_back('\n');
        } else if (e == 't') {
            out.push_back('\t');
        } else if (e == 'r') {
            out.push_back('\r');
        } else if (e == 'x') {
            if (i + 2 >= s.size()) {
                return std::nullopt;
            }
            int hi = hexValue(s[i + 1]);
            int lo = hexValue(s[i + 2]);
            if (hi < 0 || lo < 0) {
                return std::nullopt;
            }
            out.push_back(static_cast<char>(hi * 16 + lo));
            i += 2;
        } else {
            return std::nullopt;
        }
    }
    return out;
}

} // namespace pgam
