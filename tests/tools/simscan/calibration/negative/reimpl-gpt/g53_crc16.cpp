#include <cstdint>
#include <vector>

std::uint16_t crc16(const std::vector<std::uint8_t>& data) {
    std::uint16_t crc = 0xffff;
    for (auto byte : data) {
        crc ^= std::uint16_t(byte) << 8;
        for (int bit = 0; bit < 8; ++bit) {
            bool leading = (crc & 0x8000) != 0;
            crc = static_cast<std::uint16_t>(crc << 1);
            if (leading) crc ^= 0x1021;
        }
    }
    return crc;
}
