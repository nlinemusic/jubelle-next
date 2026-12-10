// Unit tests of IDs and the ID allocator (SPEC-001-R-155, R-156, R-157,
// R-216; SPEC-002-R-122).
#include "jubelle/core/id.h"

#include <catch2/catch_test_macros.hpp>
#include <cstdint>
#include <set>
#include <type_traits>

using jubelle::core::ErrorCode;
using jubelle::core::Id;
using jubelle::core::IdAllocator;

TEST_CASE("SPEC-001-R-155 IDs are 64-bit unsigned, never 0, unique within a document",
          "[core][id]") {
    STATIC_REQUIRE(std::is_same_v<decltype(Id().value()), std::uint64_t>);
    STATIC_REQUIRE(sizeof(Id) == sizeof(std::uint64_t));
    CHECK_FALSE(Id().is_valid());
    CHECK(Id().value() == 0);
    IdAllocator allocator;
    std::set<std::uint64_t> seen;
    for (int i = 0; i < 10000; ++i) {
        const Id id = allocator.allocate().value();
        CHECK(id.is_valid());
        CHECK(seen.insert(id.value()).second);
    }
    CHECK(seen.count(0) == 0);
}

TEST_CASE("SPEC-001-R-156 the counter is monotonic and an ID is never reused", "[core][id]") {
    IdAllocator allocator;
    CHECK(allocator.allocate().value() == Id::from_value(1));
    CHECK(allocator.allocate().value() == Id::from_value(2));
    const Id block = allocator.allocate_block(5).value();
    CHECK(block == Id::from_value(3));
    CHECK(allocator.next_value() == 8);
    CHECK(allocator.allocate().value() == Id::from_value(8));
    // Reserving an ID already below the counter never lowers it.
    REQUIRE(allocator.reserve_through(Id::from_value(2)));
    CHECK(allocator.next_value() == 9);
    // Reserving an ID above it skips past it.
    REQUIRE(allocator.reserve_through(Id::from_value(100)));
    CHECK(allocator.allocate().value() == Id::from_value(101));
    CHECK_FALSE(allocator.reserve_through(Id()));
}

TEST_CASE("SPEC-001-R-156 a discarded copy of the counter leaves the original unchanged",
          "[core][id]") {
    // A transaction works on a copy of the document state; if it fails, the
    // copy is dropped and the stored counter is as before (SPEC-001-R-179).
    IdAllocator document;
    (void)document.allocate_block(10).value();
    IdAllocator working = document;
    (void)working.allocate_block(3).value();
    CHECK(working.next_value() == 14);
    CHECK(document.next_value() == 11);
    // On commit the working counter replaces the stored one; IDs continue.
    document = working;
    CHECK(document.allocate().value() == Id::from_value(14));
}

TEST_CASE("SPEC-001-R-216 the counter is saved and restored verbatim", "[core][id]") {
    IdAllocator original;
    (void)original.allocate_block(12345).value();
    const auto restored = IdAllocator::restore(original.next_value());
    REQUIRE(restored);
    CHECK(*restored == original);
    IdAllocator a = original;
    IdAllocator b = *restored;
    CHECK(a.allocate().value() == b.allocate().value());
    CHECK(Id::from_value(987654321).value() == 987654321u);
    const auto zero = IdAllocator::restore(0);
    REQUIRE_FALSE(zero);
    CHECK(zero.error().code() == ErrorCode::model_precondition);
    // An exhausted counter is a valid stored value; allocating from it fails.
    auto exhausted = IdAllocator::restore(IdAllocator::max_id + 1);
    REQUIRE(exhausted);
    CHECK_FALSE(exhausted->allocate());
}

TEST_CASE("SPEC-001-R-156 an exhausted counter fails with E-OVERFLOW and stays unchanged",
          "[core][id]") {
    auto almost = IdAllocator::restore(IdAllocator::max_id - 1);
    REQUIRE(almost);
    IdAllocator allocator = *almost;
    const auto too_many = allocator.allocate_block(3);
    REQUIRE_FALSE(too_many);
    CHECK(too_many.error().code() == ErrorCode::model_overflow);
    CHECK(allocator.next_value() == IdAllocator::max_id - 1);
    CHECK(allocator.allocate().value().value() == IdAllocator::max_id - 1);
    CHECK(allocator.allocate().value().value() == IdAllocator::max_id);
    const auto none_left = allocator.allocate();
    REQUIRE_FALSE(none_left);
    CHECK(none_left.error().code() == ErrorCode::model_overflow);
    CHECK(allocator.next_value() == IdAllocator::max_id + 1);
    CHECK_FALSE(allocator.allocate_block(0));
    CHECK_FALSE(allocator.reserve_through(Id::from_value(UINT64_MAX)));
}

TEST_CASE("SPEC-002-R-122 IDs depend only on the stored counter (deterministic)", "[core][id]") {
    IdAllocator a;
    IdAllocator b;
    for (std::uint64_t i = 1; i <= 1000; ++i) {
        const Id x = (i % 7 == 0) ? a.allocate_block(i % 13 + 1).value() : a.allocate().value();
        const Id y = (i % 7 == 0) ? b.allocate_block(i % 13 + 1).value() : b.allocate().value();
        CHECK(x == y);
    }
    CHECK(a == b);
    // IDs order by value, a fixed tie-break independent of addresses.
    CHECK(Id::from_value(3) < Id::from_value(10));
}

TEST_CASE("SPEC-002-R-78 ID functions are noexcept", "[core][id]") {
    IdAllocator a;
    STATIC_REQUIRE(noexcept(a.allocate()));
    STATIC_REQUIRE(noexcept(a.allocate_block(2)));
    STATIC_REQUIRE(noexcept(a.reserve_through(Id())));
    STATIC_REQUIRE(noexcept(IdAllocator::restore(1)));
    STATIC_REQUIRE(std::is_trivially_copyable_v<IdAllocator>);
}
