// Description 59: read a note name such as "Bb3" or "f#" into a MIDI key number.
#include <cctype>
#include <cstddef>
#include <optional>
#include <string>

namespace reimpl_s3 {

std::optional<int> parse_note_name(const std::string& s) {
    if (s.empty()) return std::nullopt;
    static const int letter_offset[] = {9, 11, 0, 2, 4, 5, 7};  // A B C D E F G
    const char letter = static_cast<char>(std::toupper(static_cast<unsigned char>(s[0])));
    if (letter < 'A' || letter > 'G') return std::nullopt;
    int semitone = letter_offset[letter - 'A'];

    std::size_t i = 1;
    for (; i < s.size(); ++i) {
        if (s[i] == '#') {
            semitone += 1;
        } else if (s[i] == 'b') {
            semitone -= 1;
        } else if (s[i] == 'x') {
            semitone += 2;
        } else {
            break;
        }
        if (semitone > 1000 || semitone < -1000) return std::nullopt;
    }

    int octave = 4;
    if (i < s.size()) {
        bool negative = false;
        if (s[i] == '-') {
            negative = true;
            ++i;
        }
        const std::size_t digits_start = i;
        int value = 0;
        while (i < s.size() && std::isdigit(static_cast<unsigned char>(s[i]))) {
            value = value * 10 + (s[i] - '0');
            ++i;
        }
        const std::size_t digits = i - digits_start;
        if (digits == 0 || digits > 2 || i != s.size()) return std::nullopt;
        octave = negative ? -value : value;
    }

    const int key = (octave + 1) * 12 + semitone;
    if (key < 0 || key > 127) return std::nullopt;
    return key;
}

}  // namespace reimpl_s3

#ifdef REIMPL_S3_CHECK
#include "check.h"
int main() {
    using reimpl_s3::parse_note_name;
    CHECK(parse_note_name("C4") == 60);
    CHECK(parse_note_name("c") == 60);
    CHECK(parse_note_name("Bb3") == 58);
    CHECK(parse_note_name("Cx4") == 62);
    CHECK(parse_note_name("C-1") == 0);
    CHECK(parse_note_name("Cb-1") == std::nullopt);
    CHECK(parse_note_name("G9") == 127);
    CHECK(!parse_note_name("G#9"));
    CHECK(!parse_note_name("H4"));
    CHECK(!parse_note_name("C4x"));
    CHECK(!parse_note_name("C123"));
    CHECK(!parse_note_name("C-"));
    CHECK(parse_note_name("B#3") == 60);
    return CHECK_RESULT();
}
#endif
