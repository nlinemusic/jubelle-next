#include <string_view>

char32_t nextCharacter(std::string_view bytes, std::size_t& pos) {
    constexpr char32_t bad = 0xfffd;
    if (pos >= bytes.size())
        return bad;
    unsigned char lead = bytes[pos++];
    if (lead < 128)
        return lead;
    if (lead < 0xc2 || lead > 0xf4)
        return bad;
    int count = lead < 0xe0 ? 1 : lead < 0xf0 ? 2 : 3;
    char32_t value = lead & (0x3f >> count);
    for (int i = 0; i < count; ++i) {
        if (pos == bytes.size())
            return bad;
        unsigned char b = bytes[pos];
        if ((b & 0xc0) != 0x80)
            return bad;
        if (i == 0 && ((lead == 0xe0 && b < 0xa0) || (lead == 0xed && b >= 0xa0)
                    || (lead == 0xf0 && b < 0x90) || (lead == 0xf4 && b >= 0x90)))
            return bad;
        value = (value << 6) | (b & 63);
        ++pos;
    }
    return value;
}
