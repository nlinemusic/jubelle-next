#include <string>

std::string alteredLetters(int fifths) {
    if (fifths > 7 || fifths < -7 || fifths == 0) return {};
    if (fifths > 0) return std::string("FCGDAEB", fifths);
    return std::string("BEADGCF", -fifths);
}
