// Description 53: 16-bit CRC, polynomial 0x1021, initial 0xFFFF, MSB first.
#include <cstddef>
#include <cstdint>

namespace reimpl_s3 {

std::uint16_t crc16(const std::uint8_t* data, std::size_t length) {
    std::uint16_t crc = 0xFFFF;
    for (std::size_t i = 0; i < length; ++i) {
        crc = static_cast<std::uint16_t>(crc ^ (static_cast<std::uint16_t>(data[i]) << 8));
        for (int bit = 0; bit < 8; ++bit) {
            if (crc & 0x8000) {
                crc = static_cast<std::uint16_t>((crc << 1) ^ 0x1021);
            } else {
                crc = static_cast<std::uint16_t>(crc << 1);
            }
        }
    }
    return crc;
}

}  // namespace reimpl_s3

#ifdef REIMPL_S3_CHECK
#include "check.h"
int main() {
    const std::uint8_t digits[] = {'1', '2', '3', '4', '5', '6', '7', '8', '9'};
    CHECK(reimpl_s3::crc16(digits, sizeof digits) == 0x29B1);
    CHECK(reimpl_s3::crc16(nullptr, 0) == 0xFFFF);
    return CHECK_RESULT();
}
#endif
