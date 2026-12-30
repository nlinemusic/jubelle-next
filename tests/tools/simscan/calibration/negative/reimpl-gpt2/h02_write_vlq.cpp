#include <vector>
#include <cstdint>

bool appendVlq(std::vector<uint8_t>& out, uint32_t value) {
    if (value >= (1u << 28))
        return false;
    int shift = 0;
    while (value >> (shift + 7))
        shift += 7;
    for (; shift > 0; shift -= 7)
        out.push_back(0x80 | ((value >> shift) & 127));
    out.push_back(value & 127);
    return true;
}
