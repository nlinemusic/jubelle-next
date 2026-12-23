// Description 56: split a length in 128ths into written note values, greedily.
#include <algorithm>
#include <vector>

namespace reimpl_s3 {

struct NoteValue {
    int base;    // 128 = whole note ... 1 = 128th note
    int dots;    // 0, 1 or 2
    int length;  // in 128ths
};

std::vector<NoteValue> split_note_values(int length) {
    std::vector<NoteValue> choices;
    for (int base = 128; base >= 1; base /= 2) {
        choices.push_back({base, 0, base});
        if (base % 2 == 0) choices.push_back({base, 1, base + base / 2});
        if (base % 4 == 0) choices.push_back({base, 2, base + base / 2 + base / 4});
    }
    std::sort(choices.begin(), choices.end(), [](const NoteValue& a, const NoteValue& b) {
        if (a.length != b.length) return a.length > b.length;
        return a.dots < b.dots;
    });

    std::vector<NoteValue> out;
    while (length > 0) {
        for (const NoteValue& v : choices) {
            if (v.length <= length) {
                out.push_back(v);
                length -= v.length;
                break;
            }
        }
    }
    return out;
}

}  // namespace reimpl_s3

#ifdef REIMPL_S3_CHECK
#include "check.h"
int main() {
    using reimpl_s3::split_note_values;
    CHECK(split_note_values(0).empty() && split_note_values(-4).empty());
    auto whole = split_note_values(128);
    CHECK(whole.size() == 1 && whole[0].base == 128 && whole[0].dots == 0);
    auto dotted_half = split_note_values(96);
    CHECK(dotted_half.size() == 1 && dotted_half[0].base == 64 && dotted_half[0].dots == 1);
    auto dd = split_note_values(112);
    CHECK(dd.size() == 1 && dd[0].base == 64 && dd[0].dots == 2);
    auto longer = split_note_values(256 + 3);
    CHECK(longer.size() == 3 && longer[0].base == 128 && longer[2].base == 2 && longer[2].dots == 1);
    auto tiny = split_note_values(1);
    CHECK(tiny.size() == 1 && tiny[0].base == 1);
    return CHECK_RESULT();
}
#endif
