// Description 60: playback loudness (1..127) for a dynamic marking.
#include <algorithm>
#include <cstddef>
#include <string>

namespace reimpl_s3 {

int dynamic_loudness(std::string marking, int previous) {
    previous = std::clamp(previous, 1, 127);

    if (marking.rfind("subito ", 0) == 0) {
        marking.erase(0, 7);
    } else if (marking.rfind("sub.", 0) == 0) {
        std::size_t k = 4;
        while (k < marking.size() && marking[k] == ' ') ++k;
        marking.erase(0, k);
    }

    struct Level {
        const char* name;
        int value;
    };
    static const Level levels[] = {
        {"pppp", 12}, {"ppp", 20}, {"pp", 33}, {"p", 46},   {"mp", 60},
        {"mf", 74},   {"f", 88},   {"ff", 102}, {"fff", 114}, {"ffff", 124},
    };
    for (const Level& l : levels) {
        if (marking == l.name) return l.value;
    }
    if (marking == "sf" || marking == "sfz" || marking == "fz" || marking == "rf") {
        return std::min(previous + 20, 127);
    }
    if (marking == "fp") return 88;
    return previous;
}

}  // namespace reimpl_s3

#ifdef REIMPL_S3_CHECK
#include "check.h"
int main() {
    using reimpl_s3::dynamic_loudness;
    CHECK(dynamic_loudness("mf", 10) == 74);
    CHECK(dynamic_loudness("subito pp", 100) == 33);
    CHECK(dynamic_loudness("sub.   ff", 1) == 102);
    CHECK(dynamic_loudness("sfz", 60) == 80);
    CHECK(dynamic_loudness("sf", 120) == 127);
    CHECK(dynamic_loudness("fp", 20) == 88);
    CHECK(dynamic_loudness("cresc.", 300) == 127);
    CHECK(dynamic_loudness("", -5) == 1);
    return CHECK_RESULT();
}
#endif
