#include <cstdint>
#include <string>
#include <vector>

std::string encodeBase64(const std::vector<std::uint8_t>& bytes, bool urlSafe,
                         bool padding, std::size_t lineLength) {
    const char* alphabet = urlSafe ?
        "ABCDEFGHIJKLMNOPQRSTUVWXYZabcdefghijklmnopqrstuvwxyz0123456789-_" :
        "ABCDEFGHIJKLMNOPQRSTUVWXYZabcdefghijklmnopqrstuvwxyz0123456789+/";
    std::string out;
    std::size_t column = 0;
    auto emit = [&](char c) {
        if (lineLength && column == lineLength) { out += '\n'; column = 0; }
        out += c;
        ++column;
    };
    for (std::size_t i = 0; i < bytes.size(); i += 3) {
        unsigned value = unsigned(bytes[i]) << 16;
        auto left = bytes.size() - i;
        if (left >= 2) value |= unsigned(bytes[i+1]) << 8;
        if (left >= 3) value |= bytes[i+2];
        emit(alphabet[(value >> 18) & 63]);
        emit(alphabet[(value >> 12) & 63]);
        if (left >= 2) emit(alphabet[(value >> 6) & 63]);
        else if (padding) emit('=');
        if (left >= 3) emit(alphabet[value & 63]);
        else if (padding) emit('=');
    }
    return out;
}
