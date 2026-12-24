#include <string>
#include <cstdint>

bool appendUtf8(std::string& bytes, std::uint32_t cp) {
    if (cp > 0x10ffff || (cp >= 0xd800 && cp <= 0xdfff)) return false;
    auto emit = [&](unsigned byte) { bytes += static_cast<char>(byte); };
    if (cp < 0x80) emit(cp);
    else if (cp < 0x800) {
        emit(0xc0 | (cp >> 6));
        emit(0x80 | (cp & 63));
    } else if (cp < 0x10000) {
        emit(0xe0 | (cp >> 12));
        emit(0x80 | ((cp >> 6) & 63));
        emit(0x80 | (cp & 63));
    } else {
        emit(0xf0 | (cp >> 18));
        emit(0x80 | ((cp >> 12) & 63));
        emit(0x80 | ((cp >> 6) & 63));
        emit(0x80 | (cp & 63));
    }
    return true;
}
