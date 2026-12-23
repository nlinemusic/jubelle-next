// Description 17: whole-string wildcard matching with '*', '?', classes and escapes.
#include <cstddef>
#include <string>

namespace reimpl_s3 {

namespace {

// Tries to match one pattern element starting at p against c. On success,
// sets next to the index after the element.
bool match_element(const std::string& pat, std::size_t p, char c, std::size_t& next) {
    const char pc = pat[p];
    if (pc == '?') {
        next = p + 1;
        return true;
    }
    if (pc == '\\') {
        if (p + 1 < pat.size()) {
            next = p + 2;
            return pat[p + 1] == c;
        }
        next = p + 1;
        return c == '\\';
    }
    if (pc == '[') {
        std::size_t q = p + 1;
        bool negate = false;
        if (q < pat.size() && pat[q] == '!') {
            negate = true;
            ++q;
        }
        const std::size_t members_start = q;
        std::size_t close = std::string::npos;
        for (std::size_t k = members_start; k < pat.size(); ++k) {
            if (pat[k] == ']' && k != members_start) {
                close = k;
                break;
            }
        }
        if (close == std::string::npos) {
            next = p + 1;
            return c == '[';
        }
        bool found = false;
        for (std::size_t k = members_start; k < close; ++k) {
            const char lo = pat[k];
            if (k + 2 < close && pat[k + 1] == '-') {
                const char hi = pat[k + 2];
                if (static_cast<unsigned char>(c) >= static_cast<unsigned char>(lo) &&
                    static_cast<unsigned char>(c) <= static_cast<unsigned char>(hi)) {
                    found = true;
                }
                k += 2;
            } else if (lo == c) {
                found = true;
            }
        }
        next = close + 1;
        return found != negate;
    }
    next = p + 1;
    return pc == c;
}

}  // namespace

bool wildcard_match(const std::string& pattern, const std::string& text) {
    std::size_t s = 0;
    std::size_t p = 0;
    std::size_t resume_p = std::string::npos;
    std::size_t resume_s = 0;

    while (s < text.size()) {
        if (p < pattern.size() && pattern[p] == '*') {
            ++p;
            resume_p = p;
            resume_s = s;
            continue;
        }
        std::size_t next = 0;
        if (p < pattern.size() && match_element(pattern, p, text[s], next)) {
            p = next;
            ++s;
            continue;
        }
        if (resume_p == std::string::npos) return false;
        p = resume_p;
        s = ++resume_s;
    }
    while (p < pattern.size() && pattern[p] == '*') ++p;
    return p == pattern.size();
}

}  // namespace reimpl_s3

#ifdef REIMPL_S3_CHECK
#include "check.h"
int main() {
    using reimpl_s3::wildcard_match;
    CHECK(wildcard_match("*.txt", "notes.txt"));
    CHECK(!wildcard_match("*.txt", "notes.txt.bak"));
    CHECK(wildcard_match("a?c", "abc"));
    CHECK(!wildcard_match("a?c", "ac"));
    CHECK(wildcard_match("[a-c]x", "bx"));
    CHECK(!wildcard_match("[!a-c]x", "bx"));
    CHECK(wildcard_match("[]]", "]"));
    CHECK(wildcard_match("[!]]", "a"));
    CHECK(wildcard_match("a[b", "a[b"));
    CHECK(wildcard_match("\\*", "*"));
    CHECK(!wildcard_match("\\*", "x"));
    CHECK(wildcard_match("", ""));
    CHECK(wildcard_match("*", ""));
    CHECK(wildcard_match("a*b*c", "aXXbYYc"));
    return CHECK_RESULT();
}
#endif
