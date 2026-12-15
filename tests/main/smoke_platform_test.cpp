// Smoke test for the platform library: verifies its public API links.
#include "jubelle/platform/platform.h"
#include <catch2/catch_test_macros.hpp>

TEST_CASE("platform clocks are available", "[smoke][platform]") {
    CHECK(jubelle::platform::monotonic_now() <= jubelle::platform::monotonic_now());
}
