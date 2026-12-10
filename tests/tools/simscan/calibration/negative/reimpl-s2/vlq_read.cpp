// Negative control for SPEC-906-R-104 (a), description 3.
// Written by session T-M01-04b from the plain-language description only.
#include <cstddef>
#include <cstdint>
#include <optional>
#include <vector>

namespace calib_s2 {

// Reads a MIDI variable-length number starting at 'pos'. On success 'pos'
// points just past the last byte read. On failure 'pos' is left unchanged.
std::optional<std::uint32_t> readVarLen(const std::vector<std::uint8_t>& bytes, std::size_t& pos)
{
    std::size_t cursor = pos;
    std::uint32_t result = 0;
    for (int used = 1; used <= 4; ++used) {
        if (cursor >= bytes.size())
            return std::nullopt; // ran off the end of the buffer
        const std::uint8_t b = bytes[cursor++];
        result = (result << 7) | (b & 0x7Fu);
        if ((b & 0x80u) == 0) {
            pos = cursor;
            return result;
        }
    }
    return std::nullopt; // a fifth byte would be needed
}

} // namespace calib_s2
