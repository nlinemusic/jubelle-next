#include <numeric>
#include <stdexcept>
#include <utility>

std::pair<long long, long long> reduceFraction(int numerator, int denominator) {
    if (!denominator)
        throw std::invalid_argument("zero denominator");
    long long a = numerator, b = denominator;
    if (b < 0) {
        a = -a;
        b = -b;
    }
    auto divisor = std::gcd(a, b);
    return {a / divisor, b / divisor};
}
