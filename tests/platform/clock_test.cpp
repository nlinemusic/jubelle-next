#include "jubelle/platform/clock.h"

#include <catch2/catch_test_macros.hpp>

using namespace jubelle::platform;

TEST_CASE("SPEC-002-R-67 the monotonic clock never goes backwards", "[platform][clock]") {
    std::int64_t last = monotonic_ns();
    for (int i = 0; i < 100000; ++i) {
        const auto now = monotonic_ns();
        REQUIRE(now >= last);
        last = now;
    }
}

TEST_CASE("SPEC-002-R-67 the wall clock is UTC nanoseconds since 1970", "[platform][clock]") {
    constexpr std::int64_t k2020 = 1577836800LL * 1000000000LL;
    constexpr std::int64_t k2100 = 4102444800LL * 1000000000LL;
    const auto t = wall_clock_utc_ns();
    CHECK(t > k2020);
    CHECK(t < k2100);
}

TEST_CASE("SPEC-002-R-122 an injected clock moves only when told to", "[platform][clock]") {
    ManualClock c;
    const Clock& base = c;
    CHECK(base.monotonic_ns() == 0);
    c.advance(1500);
    CHECK(base.monotonic_ns() == 1500);
    CHECK(base.wall_clock_utc_ns() == 1500);
    c.set_wall(-5); // wall-clock jump backwards leaves the monotonic clock alone
    CHECK(base.monotonic_ns() == 1500);
    CHECK(base.wall_clock_utc_ns() == -5);
    SystemClock s;
    CHECK(s.monotonic_ns() > 0);
}
