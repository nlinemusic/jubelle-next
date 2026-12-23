// Description 20: undo the one-line escaping of description 19.
#include <cstddef>
#include <optional>
#include <string>

namespace reimpl_s3 {

namespace {

int hex_value(char c) {
    if (c >= '0' && c <= '9') return c - '0';
    if (c >= 'A' && c <= 'F') return c - 'A' + 10;
    if (c >= 'a' && c <= 'f') return c - 'a' + 10;
    return -1;
}

}  // namespace

std::optional<std::string> unescape_line(const std::string& in) {
    std::string out;
    out.reserve(in.size());
    for (std::size_t i = 0; i < in.size(); ++i) {
        if (in[i] != '\\') {
            out += in[i];
            continue;
        }
        if (i + 1 >= in.size()) return std::nullopt;
        const char kind = in[++i];
        switch (kind) {
            case '\\': out += '\\'; break;
            case 'n': out += '\n'; break;
            case 't': out += '\t'; break;
            case 'r': out += '\r'; break;
            case 'x': {
                if (i + 2 >= in.size()) return std::nullopt;
                const int hi = hex_value(in[i + 1]);
                const int lo = hex_value(in[i + 2]);
                if (hi < 0 || lo < 0) return std::nullopt;
                out += static_cast<char>(hi * 16 + lo);
                i += 2;
                break;
            }
            default:
                return std::nullopt;
        }
    }
    return out;
}

}  // namespace reimpl_s3

#ifdef REIMPL_S3_CHECK
#include "check.h"
int main() {
    using reimpl_s3::unescape_line;
    CHECK(unescape_line("a\\\\b") == std::optional<std::string>("a\\b"));
    CHECK(unescape_line("x\\ny\\t\\r") == std::optional<std::string>("x\ny\t\r"));
    CHECK(unescape_line("\\x7f\\x7F") == std::optional<std::string>("\x7f\x7f"));
    CHECK(!unescape_line("end\\"));
    CHECK(!unescape_line("\\q"));
    CHECK(!unescape_line("\\x4"));
    CHECK(!unescape_line("\\xg0"));
    return CHECK_RESULT();
}
#endif
