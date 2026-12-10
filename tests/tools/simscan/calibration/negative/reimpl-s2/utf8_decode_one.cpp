// Negative control for SPEC-906-R-104 (a), description 7.
// Written by session T-M01-04b from the plain-language description only.
#include <cstddef>
#include <string_view>

namespace calib_s2 {

constexpr char32_t kReplacement = 0xFFFD;

// Decodes the character at 'at' and advances 'at' by at least one byte.
char32_t nextCodePoint(std::string_view s, std::size_t& at)
{
    if (at >= s.size())
        return kReplacement;

    const auto lead = static_cast<unsigned char>(s[at]);
    if (lead < 0x80) {
        ++at;
        return lead;
    }

    int extra;
    char32_t cp;
    char32_t smallest;
    if (lead >= 0xC2 && lead <= 0xDF) {
        extra = 1; cp = lead & 0x1F; smallest = 0x80;
    } else if (lead >= 0xE0 && lead <= 0xEF) {
        extra = 2; cp = lead & 0x0F; smallest = 0x800;
    } else if (lead >= 0xF0 && lead <= 0xF4) {
        extra = 3; cp = lead & 0x07; smallest = 0x10000;
    } else {
        ++at; // stray continuation byte or invalid lead
        return kReplacement;
    }

    std::size_t i = at + 1;
    for (int k = 0; k < extra; ++k, ++i) {
        if (i >= s.size())
            break;
        const auto b = static_cast<unsigned char>(s[i]);
        if ((b & 0xC0) != 0x80)
            break;
        cp = (cp << 6) | (b & 0x3F);
    }
    const std::size_t consumed = i - at;
    if (consumed != static_cast<std::size_t>(extra) + 1) {
        at = i; // skip the well-formed prefix, resynchronise on the bad byte
        return kReplacement;
    }
    at = i;
    if (cp < smallest || cp > 0x10FFFF || (cp >= 0xD800 && cp <= 0xDFFF))
        return kReplacement;
    return cp;
}

} // namespace calib_s2
