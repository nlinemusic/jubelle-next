// Description 16: "natural" ordering of strings for display.
#include <cctype>
#include <cstddef>
#include <string>

namespace reimpl_s3 {

namespace {

bool digit(char c) { return c >= '0' && c <= '9'; }

int sign_of(long long v) { return v < 0 ? -1 : (v > 0 ? 1 : 0); }

}  // namespace

int natural_compare(const std::string& a, const std::string& b) {
    std::size_t i = 0;
    std::size_t j = 0;
    int zero_padding_tiebreak = 0;

    while (i < a.size() && j < b.size()) {
        if (digit(a[i]) && digit(b[j])) {
            std::size_t ri = i;
            std::size_t rj = j;
            while (ri < a.size() && digit(a[ri])) ++ri;
            while (rj < b.size() && digit(b[rj])) ++rj;
            // Skip leading zeros, then compare significant digits.
            std::size_t si = i;
            std::size_t sj = j;
            while (si + 1 < ri && a[si] == '0') ++si;
            while (sj + 1 < rj && b[sj] == '0') ++sj;
            const std::size_t len_a = ri - si;
            const std::size_t len_b = rj - sj;
            if (len_a != len_b) return len_a < len_b ? -1 : 1;
            for (std::size_t k = 0; k < len_a; ++k) {
                if (a[si + k] != b[sj + k]) return a[si + k] < b[sj + k] ? -1 : 1;
            }
            if (zero_padding_tiebreak == 0 && (ri - i) != (rj - j)) {
                zero_padding_tiebreak = (ri - i) < (rj - j) ? -1 : 1;
            }
            i = ri;
            j = rj;
            continue;
        }
        const int ca = std::tolower(static_cast<unsigned char>(a[i]));
        const int cb = std::tolower(static_cast<unsigned char>(b[j]));
        if (ca != cb) return ca < cb ? -1 : 1;
        ++i;
        ++j;
    }

    const std::size_t rest_a = a.size() - i;
    const std::size_t rest_b = b.size() - j;
    if (rest_a != rest_b) return rest_a < rest_b ? -1 : 1;
    if (zero_padding_tiebreak != 0) return zero_padding_tiebreak;
    return sign_of(a.compare(b));
}

}  // namespace reimpl_s3

#ifdef REIMPL_S3_CHECK
#include "check.h"
int main() {
    using reimpl_s3::natural_compare;
    CHECK(natural_compare("file2", "file10") < 0);
    CHECK(natural_compare("File10", "file10") != 0);
    CHECK(natural_compare("abc", "ABD") < 0);
    CHECK(natural_compare("x01", "x1") > 0);
    CHECK(natural_compare("x1", "x01") < 0);
    CHECK(natural_compare("same", "same") == 0);
    CHECK(natural_compare("n123456789012345678901234567890", "n123456789012345678901234567891") < 0);
    CHECK(natural_compare("a", "a1") < 0);
    CHECK(natural_compare("B", "b") < 0);
    return CHECK_RESULT();
}
#endif
