// Negative control for SPEC-906-R-104 (a), description 5.
// Written by session T-M01-04b from the plain-language description only.
#include <cstdint>

namespace calib_s2 {

struct QuotRem {
    std::int64_t quot;
    std::int64_t rem;
};

// Precondition: b != 0. The remainder takes the sign of the divisor.
QuotRem floorDivMod(std::int64_t a, std::int64_t b)
{
    std::int64_t q = a / b;
    std::int64_t r = a % b;
    const bool signsDiffer = (r < 0) != (b < 0);
    if (r != 0 && signsDiffer) {
        q -= 1;
        r += b;
    }
    return {q, r};
}

std::int64_t floorDiv(std::int64_t a, std::int64_t b) { return floorDivMod(a, b).quot; }
std::int64_t floorMod(std::int64_t a, std::int64_t b) { return floorDivMod(a, b).rem; }

} // namespace calib_s2
