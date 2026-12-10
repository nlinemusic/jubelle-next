// Smoke test for jubelle_model (T-M01-00): the library builds, links and runs.
#include "jubelle/model/placeholder.h"

#include <catch2/catch_test_macros.hpp>
#include <string_view>

TEST_CASE("smoke: jubelle_model builds and links", "[smoke][model]") {
    CHECK(std::string_view(jubelle::model::library_name()) == "jubelle_model");
}
