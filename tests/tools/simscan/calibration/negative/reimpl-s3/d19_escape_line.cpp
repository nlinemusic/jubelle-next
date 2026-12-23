// Description 19: escape a text field so that it fits on one line.
#include <string>

namespace reimpl_s3 {

std::string escape_line(const std::string& in) {
    static const char hex[] = "0123456789ABCDEF";
    std::string out;
    out.reserve(in.size());
    for (char ch : in) {
        const unsigned char c = static_cast<unsigned char>(ch);
        switch (c) {
            case '\\': out += "\\\\"; break;
            case '\n': out += "\\n"; break;
            case '\t': out += "\\t"; break;
            case '\r': out += "\\r"; break;
            default:
                if (c < 32 || c == 127) {
                    out += "\\x";
                    out += hex[c >> 4];
                    out += hex[c & 0x0F];
                } else {
                    out += ch;
                }
        }
    }
    return out;
}

}  // namespace reimpl_s3

#ifdef REIMPL_S3_CHECK
#include "check.h"
int main() {
    using reimpl_s3::escape_line;
    CHECK(escape_line("a\\b") == "a\\\\b");
    CHECK(escape_line("x\ny\tz\r") == "x\\ny\\tz\\r");
    CHECK(escape_line(std::string("\x01\x7f", 2)) == "\\x01\\x7F");
    CHECK(escape_line("plain é") == "plain é");
    return CHECK_RESULT();
}
#endif
