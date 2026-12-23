// Description 24: turn a rehearsal-mark letter label back into its index.
#include <cctype>
#include <cstdint>
#include <string>

namespace reimpl_s3 {

namespace {

int digit_of(char c) {
    const char u = static_cast<char>(std::toupper(static_cast<unsigned char>(c)));
    if (u < 'A' || u > 'Z' || u == 'I' || u == 'O') return -1;
    int d = u - 'A';
    if (u > 'I') --d;
    if (u > 'O') --d;
    return d;
}

}  // namespace

std::int64_t rehearsal_index(const std::string& label) {
    if (label.empty() || label.size() > 6) return -1;
    std::int64_t offset = 0;  // labels shorter than this one
    std::int64_t block = 24;
    for (std::size_t len = 1; len < label.size(); ++len) {
        offset += block;
        block *= 24;
    }
    std::int64_t value = 0;
    for (char c : label) {
        const int d = digit_of(c);
        if (d < 0) return -1;
        value = value * 24 + d;
    }
    return offset + value;
}

}  // namespace reimpl_s3

#ifdef REIMPL_S3_CHECK
#include "check.h"
int main() {
    using reimpl_s3::rehearsal_index;
    CHECK(rehearsal_index("A") == 0);
    CHECK(rehearsal_index("j") == 8);
    CHECK(rehearsal_index("Z") == 23);
    CHECK(rehearsal_index("AA") == 24);
    CHECK(rehearsal_index("zz") == 24 + 575);
    CHECK(rehearsal_index("AAA") == 600);
    CHECK(rehearsal_index("I") == -1);
    CHECK(rehearsal_index("") == -1);
    CHECK(rehearsal_index("AAAAAAA") == -1);
    CHECK(rehearsal_index("A1") == -1);
    return CHECK_RESULT();
}
#endif
