// Description 45: continuously refilled token bucket with microsecond times.
#include <algorithm>
#include <cmath>
#include <cstdint>
#include <optional>

namespace reimpl_s3 {

class TokenBucket {
public:
    static std::optional<TokenBucket> make(double capacity, double per_second, std::int64_t now_us) {
        if (!(capacity > 0) || per_second < 0) return std::nullopt;
        return TokenBucket(capacity, per_second, now_us);
    }

    bool take(double n, std::int64_t now_us) {
        if (n <= 0) return true;
        refill(now_us);
        if (tokens_ < n) return false;
        tokens_ -= n;
        return true;
    }

    // Microseconds until n tokens are available: 0 if now, -1 if never.
    std::int64_t wait_for(double n, std::int64_t now_us) {
        refill(now_us);
        if (n <= tokens_) return 0;
        if (n > capacity_ || rate_ == 0) return -1;
        const double seconds = (n - tokens_) / rate_;
        return static_cast<std::int64_t>(std::ceil(seconds * 1e6));
    }

    double available(std::int64_t now_us) {
        refill(now_us);
        return tokens_;
    }

private:
    TokenBucket(double capacity, double rate, std::int64_t now_us)
        : capacity_(capacity), rate_(rate), tokens_(capacity), last_us_(now_us) {}

    void refill(std::int64_t now_us) {
        if (now_us <= last_us_) return;  // earlier times count as no time passing
        const double elapsed = static_cast<double>(now_us - last_us_) / 1e6;
        tokens_ = std::min(capacity_, tokens_ + elapsed * rate_);
        last_us_ = now_us;
    }

    double capacity_;
    double rate_;
    double tokens_;
    std::int64_t last_us_;
};

}  // namespace reimpl_s3

#ifdef REIMPL_S3_CHECK
#include "check.h"
int main() {
    using reimpl_s3::TokenBucket;
    auto b = TokenBucket::make(10, 2, 0);
    CHECK(b.has_value());
    CHECK(b->take(10, 0));
    CHECK(!b->take(1, 0));
    CHECK(b->wait_for(1, 0) == 500000);
    CHECK(b->take(1, 500000));
    CHECK(!b->take(1, 400000));  // earlier time: nothing refilled
    CHECK(b->take(0, 0) && b->take(-3, 0));
    CHECK(b->wait_for(11, 500000) == -1);
    auto stuck = TokenBucket::make(5, 0, 0);
    stuck->take(5, 0);
    CHECK(stuck->wait_for(1, 10) == -1);
    CHECK(!TokenBucket::make(0, 1, 0));
    CHECK(!TokenBucket::make(1, -1, 0));
    return CHECK_RESULT();
}
#endif
