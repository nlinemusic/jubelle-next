#include <cstdint>
#include <optional>
#include <string>
#include <vector>

std::optional<std::vector<std::uint8_t>> decodeBase64(const std::string& text) {
    auto decode = [](char c) {
        if (c >= 'A' && c <= 'Z') return c-'A';
        if (c >= 'a' && c <= 'z') return c-'a'+26;
        if (c >= '0' && c <= '9') return c-'0'+52;
        if (c == '+' || c == '-') return 62;
        if (c == '/' || c == '_') return 63;
        return -1;
    };
    std::vector<std::uint8_t> bytes;
    unsigned buffer = 0, bits = 0, group = 0, pads = 0;
    for (char c : text) {
        if (c == ' ' || c == '\t' || c == '\r' || c == '\n') continue;
        if (c == '=') {
            if (++pads > 2) return std::nullopt;
            continue;
        }
        int digit = decode(c);
        if (pads || digit < 0) return std::nullopt;
        group = (group+1) % 4;
        buffer = (buffer << 6) | unsigned(digit);
        bits += 6;
        if (bits >= 8) {
            bits -= 8;
            bytes.push_back(static_cast<std::uint8_t>(buffer >> bits));
            buffer &= (1u << bits)-1;
        }
    }
    if (group == 1 || (pads && (group == 0 || group + pads != 4))) return std::nullopt;
    return bytes;
}
