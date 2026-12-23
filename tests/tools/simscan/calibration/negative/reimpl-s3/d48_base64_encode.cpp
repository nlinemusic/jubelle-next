// Description 48: base-64 encoding, standard or URL-safe, optional padding and line breaks.
#include <cstddef>
#include <cstdint>
#include <string>
#include <vector>

namespace reimpl_s3 {

std::string base64_encode(const std::vector<std::uint8_t>& data, bool url_safe, bool pad,
                          std::size_t line_length) {
    const char* alphabet = url_safe
        ? "ABCDEFGHIJKLMNOPQRSTUVWXYZabcdefghijklmnopqrstuvwxyz0123456789-_"
        : "ABCDEFGHIJKLMNOPQRSTUVWXYZabcdefghijklmnopqrstuvwxyz0123456789+/";

    std::string text;
    text.reserve((data.size() + 2) / 3 * 4);
    std::size_t i = 0;
    for (; i + 3 <= data.size(); i += 3) {
        const std::uint32_t group = (std::uint32_t{data[i]} << 16) |
                                    (std::uint32_t{data[i + 1]} << 8) | data[i + 2];
        text += alphabet[(group >> 18) & 63];
        text += alphabet[(group >> 12) & 63];
        text += alphabet[(group >> 6) & 63];
        text += alphabet[group & 63];
    }
    const std::size_t left = data.size() - i;
    if (left == 1) {
        const std::uint32_t group = std::uint32_t{data[i]} << 16;
        text += alphabet[(group >> 18) & 63];
        text += alphabet[(group >> 12) & 63];
        if (pad) text += "==";
    } else if (left == 2) {
        const std::uint32_t group = (std::uint32_t{data[i]} << 16) | (std::uint32_t{data[i + 1]} << 8);
        text += alphabet[(group >> 18) & 63];
        text += alphabet[(group >> 12) & 63];
        text += alphabet[(group >> 6) & 63];
        if (pad) text += '=';
    }

    if (line_length == 0 || text.size() <= line_length) return text;
    std::string wrapped;
    wrapped.reserve(text.size() + text.size() / line_length);
    for (std::size_t pos = 0; pos < text.size(); pos += line_length) {
        if (pos != 0) wrapped += '\n';
        wrapped.append(text, pos, line_length);
    }
    return wrapped;
}

}  // namespace reimpl_s3

#ifdef REIMPL_S3_CHECK
#include "check.h"
int main() {
    using reimpl_s3::base64_encode;
    auto bytes = [](const std::string& s) { return std::vector<std::uint8_t>(s.begin(), s.end()); };
    CHECK(base64_encode(bytes("Man"), false, true, 0) == "TWFu");
    CHECK(base64_encode(bytes("Ma"), false, true, 0) == "TWE=");
    CHECK(base64_encode(bytes("M"), false, true, 0) == "TQ==");
    CHECK(base64_encode(bytes("M"), false, false, 0) == "TQ");
    CHECK(base64_encode({0xFB, 0xFF}, false, true, 0) == "+/8=");
    CHECK(base64_encode({0xFB, 0xFF}, true, false, 0) == "-_8");
    CHECK(base64_encode(bytes("abcdefghi"), false, true, 4) == "YWJj\nZGVm\nZ2hp");
    CHECK(base64_encode({}, false, true, 4).empty());
    return CHECK_RESULT();
}
#endif
