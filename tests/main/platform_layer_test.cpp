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

TEST_CASE("SPEC-010-R-043 atomic replacement leaves new file and backup", "[platform][atomic]") {
    const auto root = std::filesystem::temp_directory_path() / "jubelle-platform-atomic";
    std::error_code ec;
    std::filesystem::remove_all(root, ec);
    std::filesystem::create_directories(root, ec);
    REQUIRE_FALSE(ec);
    const auto source = root / "pending";
    const auto destination = root / "score.dat";
    const auto backup = root / "score.bak";
    const std::vector<std::uint8_t> old_data{'o','l','d'};
    const std::vector<std::uint8_t> new_data{'n','e','w'};
    REQUIRE(jubelle::platform::write_file_durable(destination, old_data));
    REQUIRE(jubelle::platform::write_file_durable(source, new_data));
    REQUIRE(jubelle::platform::atomic_replace(source, destination, backup));
    std::vector<std::uint8_t> actual, saved;
    REQUIRE(jubelle::platform::read_file(destination, actual));
    REQUIRE(jubelle::platform::read_file(backup, saved));
    CHECK(actual == new_data);
    CHECK(saved == old_data);
    std::filesystem::remove_all(root, ec);
}

TEST_CASE("SPEC-010-R-117 directory flush reports a result", "[platform][durability]") {
    const auto root = std::filesystem::temp_directory_path() / "jubelle-platform-dirflush";
    std::error_code ec;
    std::filesystem::create_directories(root, ec);
    REQUIRE_FALSE(ec);
    CHECK(jubelle::platform::flush_directory(root));
    std::filesystem::remove_all(root, ec);
}

TEST_CASE("SPEC-010-R-043 atomic replacement creates a new destination", "[platform][atomic]") {
    const auto root = std::filesystem::temp_directory_path() / "jubelle-platform-atomic-new";
    std::error_code ec;
    std::filesystem::remove_all(root, ec);
    std::filesystem::create_directories(root, ec);
    REQUIRE_FALSE(ec);
    const auto source = root / "pending";
    const auto destination = root / "score.dat";
    const auto backup = root / "score.bak";
    const std::vector<std::uint8_t> new_data{'n','e','w'};
    REQUIRE(jubelle::platform::write_file_durable(source, new_data));
    REQUIRE(jubelle::platform::atomic_replace(source, destination, backup));
    std::vector<std::uint8_t> actual;
    REQUIRE(jubelle::platform::read_file(destination, actual));
    CHECK(actual == new_data);
    CHECK_FALSE(std::filesystem::exists(source));
    CHECK_FALSE(std::filesystem::exists(backup));
    std::filesystem::remove_all(root, ec);
}

TEST_CASE("SPEC-010-R-043 failed replacement preserves the current destination", "[platform][atomic][errors]") {
    const auto root = std::filesystem::temp_directory_path() / "jubelle-platform-atomic-failure";
    std::error_code ec;
    std::filesystem::remove_all(root, ec);
    std::filesystem::create_directories(root, ec);
    REQUIRE_FALSE(ec);
    const auto missing_source = root / "missing-pending";
    const auto destination = root / "score.dat";
    const auto backup = root / "score.bak";
    const std::vector<std::uint8_t> old_data{'o','l','d'};
    REQUIRE(jubelle::platform::write_file_durable(destination, old_data));
    const auto result = jubelle::platform::atomic_replace(missing_source, destination, backup);
    CHECK_FALSE(result);
    std::vector<std::uint8_t> actual;
    REQUIRE(jubelle::platform::read_file(destination, actual));
    CHECK(actual == old_data);
    CHECK_FALSE(std::filesystem::exists(backup));
    std::filesystem::remove_all(root, ec);
}
