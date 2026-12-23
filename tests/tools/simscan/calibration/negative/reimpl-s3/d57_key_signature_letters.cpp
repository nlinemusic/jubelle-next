// Description 57: letters altered by a key signature of -7..7 fifths.
#include <vector>

namespace reimpl_s3 {

std::vector<char> key_signature_letters(int fifths) {
    static const char sharps[] = {'F', 'C', 'G', 'D', 'A', 'E', 'B'};
    static const char flats[] = {'B', 'E', 'A', 'D', 'G', 'C', 'F'};
    std::vector<char> out;
    if (fifths > 0 && fifths <= 7) {
        out.assign(sharps, sharps + fifths);
    } else if (fifths < 0 && fifths >= -7) {
        out.assign(flats, flats - fifths);
    }
    return out;
}

}  // namespace reimpl_s3

#ifdef REIMPL_S3_CHECK
#include "check.h"
int main() {
    using reimpl_s3::key_signature_letters;
    CHECK((key_signature_letters(2) == std::vector<char>{'F', 'C'}));
    CHECK((key_signature_letters(-3) == std::vector<char>{'B', 'E', 'A'}));
    CHECK(key_signature_letters(7).size() == 7);
    CHECK(key_signature_letters(0).empty());
    CHECK(key_signature_letters(8).empty() && key_signature_letters(-8).empty());
    return CHECK_RESULT();
}
#endif
