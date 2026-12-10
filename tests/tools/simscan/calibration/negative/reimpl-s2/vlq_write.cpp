// Negative control for SPEC-906-R-104 (a), description 2.
// Written by session T-M01-04b from the plain-language description only.
#include <cstdint>
#include <stdexcept>
#include <vector>

namespace calib_s2 {

void appendVarLen(std::vector<std::uint8_t>& out, std::uint32_t value)
{
    if (value > 0x0FFFFFFFu)
        throw std::out_of_range("variable-length quantity exceeds 28 bits");

    std::uint8_t groups[4];
    int count = 0;
    do {
        groups[count++] = static_cast<std::uint8_t>(value & 0x7Fu);
        value >>= 7;
    } while (value != 0);

    // groups[] holds the least significant group first; emit it reversed.
    for (int i = count - 1; i >= 0; --i) {
        std::uint8_t b = groups[i];
        if (i != 0)
            b |= 0x80u;
        out.push_back(b);
    }
}

} // namespace calib_s2
