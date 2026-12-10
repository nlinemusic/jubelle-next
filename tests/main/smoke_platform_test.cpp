// Smoke test for jubelle_platform (T-M01-00): the library builds, links and runs.
#include "jubelle/platform/placeholder.h"

#include <catch2/catch_test_macros.hpp>
#include <string_view>

TEST_CASE("smoke: jubelle_platform builds and links", "[smoke][platform]") {
    CHECK(std::string_view(jubelle::platform::library_name()) == "jubelle_platform");
}
