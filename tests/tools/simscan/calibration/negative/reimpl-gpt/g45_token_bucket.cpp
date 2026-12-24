#include <algorithm>
#include <cmath>
#include <cstdint>
#include <stdexcept>
#include <limits>

class TokenBucket {
    long double capacity, rate, tokens;
    std::int64_t last;
    void refill(std::int64_t now) {
        if (now <= last) return;
        auto elapsed = static_cast<long double>(now) - last;
        tokens = std::min(capacity, tokens + rate*elapsed/1000000);
        last = now;
    }
public:
    TokenBucket(double cap, double perSecond, std::int64_t startTime = 0)
        : capacity(cap), rate(perSecond), tokens(cap), last(startTime) {
        if (!(cap > 0) || !(perSecond >= 0))
            throw std::invalid_argument("Invalid token bucket");
    }
    bool take(double n, std::int64_t now) {
        refill(now);
        if (n <= 0) return true;
        if (n > tokens) return false;
        tokens -= n;
        return true;
    }
    std::int64_t waitTime(double n, std::int64_t now) {
        refill(now);
        if (n <= tokens) return 0;
        if (n > capacity || rate == 0) return -1;
        long double us = std::ceil((n-tokens)*1000000/rate);
        if (us > std::numeric_limits<std::int64_t>::max())
            throw std::overflow_error("Wait time not representable");
        return static_cast<std::int64_t>(us);
    }
};
