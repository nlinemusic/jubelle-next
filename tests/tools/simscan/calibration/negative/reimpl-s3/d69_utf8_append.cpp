// Description 69: append the UTF-8 encoding of a code point.
#include <cstdint>
#include <string>

namespace reimpl_s3 {

bool append_utf8(std::string& out, std::uint32_t cp) {
    if (cp > 0x10FFFF || (cp >= 0xD800 && cp <= 0xDFFF)) return false;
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
    return true;
}

}  // namespace reimpl_s3

#ifdef REIMPL_S3_CHECK
#include "check.h"
int main() {
    using reimpl_s3::append_utf8;
    std::string s;
    CHECK(append_utf8(s, 'A') && s == "A");
    s.clear();
    CHECK(append_utf8(s, 0xE9) && s == "\xC3\xA9");
    s.clear();
    CHECK(append_utf8(s, 0x266F) && s == "\xE2\x99\xAF");
    s.clear();
    CHECK(append_utf8(s, 0x1D11E) && s == "\xF0\x9D\x84\x9E");
    s.clear();
    CHECK(!append_utf8(s, 0xD834) && s.empty());
    CHECK(!append_utf8(s, 0x110000) && s.empty());
    return CHECK_RESULT();
}
#endif
