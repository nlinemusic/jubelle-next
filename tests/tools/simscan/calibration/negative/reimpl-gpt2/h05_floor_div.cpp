#include <utility>
#include <stdexcept>

std::pair<long long, long long> floorDiv(int a, int b) {
    if (!b)
        throw std::domain_error("division by zero");
    long long q = static_cast<long long>(a) / b;
    long long r = static_cast<long long>(a) % b;
    if (r && (r < 0) != (b < 0)) {
        --q;
        r += b;
    }
    return {q, r};
}
