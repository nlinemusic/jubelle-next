// Tests of canonical equality and the canonical dump (SPEC-001-R-208).
#include "fixture.h"

#include <catch2/catch_test_macros.hpp>

using namespace jm_test;

TEST_CASE("SPEC-001-R-208 canonical equality and dump agree and ignore derived data",
          "[model][dump]") {
    const Fixture a;
    const Fixture b;
    // Built the same way: equal, with equal dumps, though stored separately.
    CHECK(a.b.score == b.b.score);
    CHECK(dump(a.b.score) == dump(b.b.score));
    // A change of one property: neither equal nor the same dump.
    Builder c(a.b.score);
    c.set(a.staff, Property::staff_line_count, std::int64_t{4});
    CHECK_FALSE(c.score == a.b.score);
    CHECK(dump(c.score) != dump(a.b.score));
    // The allocator counter: compared or not, as asked.
    auto more = apply_primitive(a.b.score, AllocateIdsPrimitive{1});
    REQUIRE(more.has_value());
    CHECK_FALSE(*more == a.b.score);
    CHECK(canonically_equal(*more, a.b.score, CompareAllocator::no, CompareSaveStamps::yes));
    CHECK(canonical_dump(*more, CompareAllocator::no).value() ==
          canonical_dump(a.b.score, CompareAllocator::no).value());
    // Rebuilding from parts (as a loader does) gives an equal document; the
    // reverse index is recomputed, not compared.
    auto parts = a.b.score.to_parts();
    REQUIRE(parts.has_value());
    auto again = Score::from_parts(*parts);
    REQUIRE(again.has_value());
    CHECK(*again == a.b.score);
    CHECK(dump(*again) == dump(a.b.score));
}

TEST_CASE("SPEC-001-R-208 the dump lists objects in owner order with every property",
          "[model][dump]") {
    const Fixture fx;
    const std::string d = dump(fx.b.score);
    CHECK(d.rfind("score\n", 0) == 0);
    CHECK(d.find("player #1 in - score.players") != std::string::npos);
    CHECK(d.find("instrument.tuning #") != std::string::npos);
    CHECK(d.find("[flow.instrument_changes]") != std::string::npos);
    CHECK(d.find("unowned") == std::string::npos);
    // Text is escaped, so the dump stays one record per line.
    Builder b(fx.b.score);
    b.set(Id(), Property::score_title, std::optional<std::string>("Line\nbreak \"quoted\""));
    const std::string e = dump(b.score);
    CHECK(e.find("score.title \"Line\\x0abreak \\\"quoted\\\"\"") != std::string::npos);
}
