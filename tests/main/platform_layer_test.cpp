#include "jubelle/platform/platform.h"

#include <catch2/catch_test_macros.hpp>
#include <chrono>
#include <filesystem>
#include <string>
#include <vector>

TEST_CASE("platform clocks are available", "[platform][SPEC-002-R-clock]") {
    const auto before = jubelle::platform::monotonic_now();
    const auto wall = jubelle::platform::wall_now();
    const auto after = jubelle::platform::monotonic_now();
    CHECK(after >= before);
    CHECK(wall.time_since_epoch() > std::chrono::system_clock::duration::zero());
}

TEST_CASE("platform durable file round trip", "[platform][SPEC-010-R-117]") {
    const auto root = std::filesystem::temp_directory_path() / "jubelle-platform-test";
    std::error_code ec;
    std::filesystem::create_directories(root, ec);
    REQUIRE_FALSE(ec);
    const auto file = root / "roundtrip.bin";
    const std::vector<std::uint8_t> expected{0, 1, 2, 127, 128, 255};
    REQUIRE(jubelle::platform::write_file_durable(file, expected));
    std::vector<std::uint8_t> actual;
    REQUIRE(jubelle::platform::read_file(file, actual));
    CHECK(actual == expected);
    std::filesystem::remove_all(root, ec);
}

TEST_CASE("platform worker starts and joins", "[platform][SPEC-002-R-thread]") {
    jubelle::platform::Worker worker;
    bool ran = false;
    REQUIRE_FALSE(worker.start("jubelle-test", jubelle::platform::ThreadPriority::normal,
                               [&] { ran = true; }));
    worker.join();
    CHECK(ran);
    CHECK_FALSE(worker.joinable());
}
