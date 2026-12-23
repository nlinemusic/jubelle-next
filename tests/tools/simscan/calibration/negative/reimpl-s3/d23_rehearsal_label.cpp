// Description 23: letter label for the n-th rehearsal mark (24 letters, no I or O).
#include <algorithm>
#include <cstdint>
#include <limits>
#include <string>

namespace reimpl_s3 {

namespace {
const char kLetters[] = "ABCDEFGHJKLMNPQRSTUVWXYZ";
constexpr std::int64_t kBase = 24;
}  // namespace

std::string rehearsal_label(std::int64_t index) {
    if (index < 0) return std::string();
    int length = 1;
    std::int64_t block = kBase;  // number of labels of the current length
    while (index >= block) {
        index -= block;
        ++length;
        if (block > std::numeric_limits<std::int64_t>::max() / kBase) {
            block = std::numeric_limits<std::int64_t>::max();
        } else {
            block *= kBase;
        }
    }
    std::string label(static_cast<std::size_t>(length), 'A');
    for (int pos = length - 1; pos >= 0; --pos) {
        label[static_cast<std::size_t>(pos)] = kLetters[index % kBase];
        index /= kBase;
    }
    return label;
}

}  // namespace reimpl_s3

#ifdef REIMPL_S3_CHECK
#include "check.h"
int main() {
    using reimpl_s3::rehearsal_label;
    CHECK(rehearsal_label(0) == "A");
    CHECK(rehearsal_label(7) == "H");
    CHECK(rehearsal_label(8) == "J");
    CHECK(rehearsal_label(23) == "Z");
    CHECK(rehearsal_label(24) == "AA");
    CHECK(rehearsal_label(25) == "AB");
    CHECK(rehearsal_label(24 + 576 - 1) == "ZZ");
    CHECK(rehearsal_label(24 + 576) == "AAA");
    CHECK(rehearsal_label(-1).empty());
    return CHECK_RESULT();
}
#endif
