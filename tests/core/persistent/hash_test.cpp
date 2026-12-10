// Tests of the deterministic, seedless hash (T-M01-02; SPEC-002-R-115,
// R-116, R-120, R-121, R-122).
#include "jubelle/core/hash.h"

#include <catch2/catch_test_macros.hpp>

#include <array>
#include <cstddef>
#include <cstdint>
#include <set>
#include <string>
#include <string_view>

using namespace jubelle::core;

namespace {
// Not hashable on purpose (SPEC-002-R-116): pointers and floating point.
static_assert(!StablyHashable<int*>);
static_assert(!StablyHashable<const char*>);
static_assert(!StablyHashable<double>);
static_assert(!StablyHashable<float>);
static_assert(StablyHashable<std::uint64_t>);
static_assert(StablyHashable<Id>);
static_assert(StablyHashable<std::string>);
static_assert(StablyHashable<Rational>);

enum class Colour : std::uint8_t { red = 1, green = 2 };
} // namespace

TEST_CASE("SPEC-002-R-115 FNV-1a 64 matches its published test values", "[hash]") {
    // Values from the FNV reference (offset basis for the empty input).
    STATIC_REQUIRE(fnv1a64("") == 0xcbf29ce484222325u);
    STATIC_REQUIRE(fnv1a64("a") == 0xaf63dc4c8601ec8cu);
    STATIC_REQUIRE(fnv1a64("foobar") == 0x85944171f73967e8u);
}

TEST_CASE("SPEC-002-R-115 stable hashes are fixed constants on every platform", "[hash]") {
    // Golden values: any platform, compiler, flavour or run must give exactly
    // these (D1). They were produced by this implementation and are frozen;
    // a change here changes every persistent map's iteration order.
    CHECK(StableHash<std::uint64_t>{}(0) == 0x0000000000000000u);
    CHECK(StableHash<std::uint64_t>{}(1) == 0x5692161d100b05e5u);
    CHECK(StableHash<Id>{}(Id::from_value(42)) == StableHash<std::uint64_t>{}(42));
    CHECK(StableHash<std::string_view>{}("") == 0xd03fb8165a83ed00u);
    CHECK(StableHash<std::string_view>{}("Flute 1") == 0x8131d2ecdd2fccc5u);
    CHECK(StableHash<std::string>{}(std::string("Flute 1")) == StableHash<std::string_view>{}("Flute 1"));
    CHECK(hash_combine(1, 2) == 0x1c6c9ca76a5a810bu);
}

TEST_CASE("SPEC-002-R-116 integers hash by value whatever their type", "[hash]") {
    CHECK(StableHash<int>{}(5) == StableHash<std::uint64_t>{}(5));
    CHECK(StableHash<std::uint8_t>{}(5) == StableHash<std::uint64_t>{}(5));
    CHECK(StableHash<std::int16_t>{}(-1) == StableHash<std::int64_t>{}(-1));
    CHECK(StableHash<std::int64_t>{}(-1) == StableHash<std::uint64_t>{}(~std::uint64_t{0}));
    CHECK(StableHash<Colour>{}(Colour::green) == StableHash<std::uint64_t>{}(2));
}

TEST_CASE("SPEC-002-R-116 the integer hash is a bijection (no collisions among IDs)", "[hash]") {
    std::set<HashValue> seen;
    for (std::uint64_t v = 0; v < 100000; ++v) {
        seen.insert(hash_u64(v));
    }
    CHECK(seen.size() == 100000u);
}

TEST_CASE("SPEC-002-R-120 byte-string hash depends only on the bytes", "[hash]") {
    const std::array<std::byte, 3> bytes{std::byte{'a'}, std::byte{'b'}, std::byte{'c'}};
    CHECK(hash_bytes(std::span<const std::byte>(bytes)) == hash_bytes(std::string_view("abc")));
    CHECK(hash_bytes(std::string_view("abc")) != hash_bytes(std::string_view("abd")));
    CHECK(hash_bytes(std::string_view("")) != hash_bytes(std::string_view("\0", 1)));
}

TEST_CASE("SPEC-002-R-116 hash_combine is order dependent", "[hash]") {
    CHECK(hash_combine(1, 2) != hash_combine(2, 1));
    const Rational a = Rational::make(1, 3).value();
    const Rational b = Rational::make(3, 1).value();
    CHECK(StableHash<Rational>{}(a) != StableHash<Rational>{}(b));
    CHECK(StableHash<Rational>{}(Rational::make(2, 6).value()) == StableHash<Rational>{}(a));
}
