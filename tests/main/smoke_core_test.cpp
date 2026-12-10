// Smoke test for jubelle_core (T-M01-00): the library builds, links and runs.
#include "jubelle/core/placeholder.h"

#include <catch2/catch_test_macros.hpp>
#include <string_view>

TEST_CASE("smoke: jubelle_core builds and links", "[smoke][core]") {
    CHECK(std::string_view(jubelle::core::library_name()) == "jubelle_core");
}
