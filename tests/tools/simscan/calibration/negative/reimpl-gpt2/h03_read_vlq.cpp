#include <vector>
#include <cstdint>
#include <optional>

std::optional<uint32_t> readVlq(const std::vector<uint8_t>& bytes, std::size_t& pos) {
    uint32_t value = 0;
    auto cursor = pos;
    for (int i = 0; i < 4 && cursor < bytes.size(); ++i) {
        auto byte = bytes[cursor++];
        value = (value << 7) | (byte & 127);
        if (!(byte & 128)) {
            pos = cursor;
            return value;
        }
    }
    return std::nullopt;
}
