#include <string>
#include <optional>
#include <cctype>
#include <cstdint>

std::optional<int> parseNoteName(const std::string& text) {
    if (text.empty()) return std::nullopt;
    int note = std::toupper(static_cast<unsigned char>(text[0]));
    if (note < 'A' || note > 'G') return std::nullopt;
    const int pitches[] = {9, 11, 0, 2, 4, 5, 7};
    std::int64_t pitch = pitches[note-'A'];
    std::size_t p = 1;
    while (p < text.size()) {
        char c = text[p];
        if (c == '#') ++pitch;
        else if (c == 'b') --pitch;
        else if (c == 'x') pitch += 2;
        else break;
        ++p;
    }
    int octave = 4;
    if (p < text.size()) {
        bool minus = text[p] == '-';
        if (minus) ++p;
        auto start = p;
        octave = 0;
        while (p < text.size() && text[p] >= '0' && text[p] <= '9') {
            if (p-start == 2) return std::nullopt;
            octave = octave*10 + text[p++]-'0';
        }
        if (p == start || p != text.size()) return std::nullopt;
        if (minus) octave = -octave;
    }
    auto result = pitch + 12*(octave+1);
    if (result < 0 || result > 127) return std::nullopt;
    return static_cast<int>(result);
}
