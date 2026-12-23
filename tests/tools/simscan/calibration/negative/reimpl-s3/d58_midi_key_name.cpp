// Description 58: name a MIDI key number (middle C 60 = C4).
#include <string>

namespace reimpl_s3 {

std::string midi_key_name(int key, bool use_flats) {
    if (key < 0 || key > 127) return std::string();
    static const char* const sharp_names[] = {"C", "C#", "D", "D#", "E", "F",
                                              "F#", "G", "G#", "A", "A#", "B"};
    static const char* const flat_names[] = {"C", "Db", "D", "Eb", "E", "F",
                                             "Gb", "G", "Ab", "A", "Bb", "B"};
    const int pitch_class = key % 12;
    const int octave = key / 12 - 1;
    return std::string(use_flats ? flat_names[pitch_class] : sharp_names[pitch_class]) +
           std::to_string(octave);
}

}  // namespace reimpl_s3

#ifdef REIMPL_S3_CHECK
#include "check.h"
int main() {
    using reimpl_s3::midi_key_name;
    CHECK(midi_key_name(60, false) == "C4");
    CHECK(midi_key_name(61, false) == "C#4");
    CHECK(midi_key_name(61, true) == "Db4");
    CHECK(midi_key_name(0, false) == "C-1");
    CHECK(midi_key_name(127, false) == "G9");
    CHECK(midi_key_name(128, false).empty() && midi_key_name(-1, true).empty());
    return CHECK_RESULT();
}
#endif
