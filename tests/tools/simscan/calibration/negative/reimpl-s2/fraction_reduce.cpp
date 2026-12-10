// Negative control for SPEC-906-R-104 (a), description 1.
// Written by session T-M01-04b from the plain-language description only.
#include <cstdint>
#include <numeric>
#include <optional>

namespace calib_s2 {

struct Ratio {
    std::int64_t num = 0;
    std::int64_t den = 1;
};

// Returns nothing when the denominator is zero.
std::optional<Ratio> makeReducedRatio(std::int64_t num, std::int64_t den)
{
    if (den == 0)
        return std::nullopt;
    if (num == 0)
        return Ratio{0, 1};
    if (den < 0) {
        num = -num;
        den = -den;
    }
    const std::int64_t g = std::gcd(num, den);
    return Ratio{num / g, den / g};
}

} // namespace calib_s2
