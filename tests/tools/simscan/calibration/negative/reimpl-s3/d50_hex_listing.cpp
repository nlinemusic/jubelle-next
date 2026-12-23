// Description 50: hex listing of bytes, 16 per line, with a text column.
#include <cstddef>
#include <cstdint>
#include <string>
#include <vector>

namespace reimpl_s3 {

std::string hex_listing(const std::vector<std::uint8_t>& bytes, std::uint32_t start_offset) {
    static const char digits[] = "0123456789abcdef";
    std::string out;
    for (std::size_t line = 0; line < bytes.size(); line += 16) {
        const std::uint32_t offset = start_offset + static_cast<std::uint32_t>(line);
        for (int shift = 28; shift >= 0; shift -= 4) out += digits[(offset >> shift) & 0xF];
        out += "  ";

        const std::size_t count = bytes.size() - line < 16 ? bytes.size() - line : 16;
        for (std::size_t k = 0; k < 16; ++k) {
            if (k < count) {
                const std::uint8_t b = bytes[line + k];
                out += digits[b >> 4];
                out += digits[b & 0xF];
                out += ' ';
            } else {
                out += "   ";
            }
            if (k == 7) out += ' ';
        }

        out += '|';
        for (std::size_t k = 0; k < count; ++k) {
            const std::uint8_t b = bytes[line + k];
            out += (b >= 32 && b <= 126) ? static_cast<char>(b) : '.';
        }
        out += "|\n";
    }
    return out;
}

}  // namespace reimpl_s3

#ifdef REIMPL_S3_CHECK
#include "check.h"
int main() {
    using reimpl_s3::hex_listing;
    CHECK(hex_listing({}, 0).empty());
    const std::string one = hex_listing({'A', 0x00, 'z'}, 0x10);
    const std::string expect = "00000010  41 00 7a " + std::string(5 * 3 + 1, ' ') +
                               std::string(8 * 3, ' ') + "|A.z|\n";
    CHECK(one == expect);
    std::vector<std::uint8_t> many(17, 0x41);
    const std::string two = hex_listing(many, 0);
    CHECK(two.find("00000010  41 ") != std::string::npos);
    CHECK(two.substr(0, 10) == "00000000  ");
    const std::size_t first_line = two.find('\n');
    CHECK(first_line == 10 + 16 * 3 + 1 + 18);
    return CHECK_RESULT();
}
#endif
