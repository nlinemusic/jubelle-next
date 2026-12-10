// Build-flavour and build-mode contract tests (T-M01-00).
#include <catch2/catch_test_macros.hpp>
#include <cfloat>
#include <string_view>

#if !defined(JUBELLE_CHECK_LEVEL) || !defined(JUBELLE_BUILD_FLAVOUR) ||                            \
    !defined(JUBELLE_SANITIZER_BUILD) || !defined(JUBELLE_SINGLE_THREAD)
#error "jubelle_target_settings() must define the flavour and mode macros"
#endif

TEST_CASE("SPEC-002-R-91 each build flavour sets its contract-check level (SPEC-002-R-92)",
          "[build][flavour]") {
    const std::string_view flavour = JUBELLE_BUILD_FLAVOUR;
    INFO("flavour " << flavour << ", check level " << JUBELLE_CHECK_LEVEL);
    if (JUBELLE_SANITIZER_BUILD) {
        CHECK(flavour == "Sanitizer");
        CHECK(JUBELLE_CHECK_LEVEL == 3);
    } else if (flavour == "Debug") {
        CHECK(JUBELLE_CHECK_LEVEL == 2);
    } else {
        CHECK(JUBELLE_CHECK_LEVEL == 0);
    }
}

TEST_CASE("SPEC-002-R-118 floating point: no fast math, no extended precision, no contraction",
          "[build][fp]") {
#if defined(__FAST_MATH__)
    FAIL("compiled with fast math");
#endif
    // Intermediate results are evaluated in the type's own precision.
    CHECK(FLT_EVAL_METHOD == 0);

    // a * b = 1 - 2^-60 exactly, which rounds to 1.0 in binary64; with a
    // separately rounded product the sum is 0, with a fused multiply-add it
    // would be -2^-60. Volatile operands stop constant folding.
    volatile double a = 1.0 + 0x1p-30;
    volatile double b = 1.0 - 0x1p-30;
    volatile double c = -1.0;
    const double x = a;
    const double y = b;
    const double z = c;
    const double result = x * y + z;
    CHECK(result == 0.0);
}

TEST_CASE("SPEC-002-R-150 the suite is built for one threading mode, chosen at configure time",
          "[build][single-thread]") {
    // JUBELLE_SINGLE_THREAD comes from the CMake option of the same name; the
    // CI runs the whole suite once with it on (linux-clang-single-thread).
    STATIC_REQUIRE((JUBELLE_SINGLE_THREAD == 0 || JUBELLE_SINGLE_THREAD == 1));
    INFO("single-thread mode " << (JUBELLE_SINGLE_THREAD ? "on" : "off"));
    SUCCEED();
}
