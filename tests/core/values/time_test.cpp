// Unit tests of musical time values (SPEC-001-R-035, R-036, R-038, R-040).
#include "jubelle/core/time.h"

#include <array>
#include <catch2/catch_test_macros.hpp>
#include <cstdint>
#include <limits>

using jubelle::core::BaseValue;
using jubelle::core::EndOfBar;
using jubelle::core::ErrorCode;
using jubelle::core::FlowInstant;
using jubelle::core::Id;
using jubelle::core::logical_duration;
using jubelle::core::NotatedValue;
using jubelle::core::Position;
using jubelle::core::Rational;
using jubelle::core::TremoloMember;
using jubelle::core::TupletRatio;

namespace {

Rational r(std::int64_t n, std::int64_t d) {
    return Rational::make(n, d).value();
}

NotatedValue nv(BaseValue base, int dots) {
    return NotatedValue::make(base, dots).value();
}

TupletRatio ratio(std::int64_t actual, std::int64_t normal) {
    return TupletRatio::make(actual, normal).value();
}

} // namespace

TEST_CASE("SPEC-001-R-035 plain durations of every base value with 0 to 4 dots", "[core][time]") {
    // Base durations, longest first: 8, 4, 2, 1, 1/2, ... 1/1024.
    const std::array<Rational, 14> bases{r(8, 1),   r(4, 1),   r(2, 1),   r(1, 1),   r(1, 2),
                                         r(1, 4),   r(1, 8),   r(1, 16),  r(1, 32),  r(1, 64),
                                         r(1, 128), r(1, 256), r(1, 512), r(1, 1024)};
    for (std::size_t i = 0; i < bases.size(); ++i) {
        const auto base = static_cast<BaseValue>(i);
        // Independent definition: each dot adds half of the previous addition.
        Rational expected = bases[i];
        Rational addition = bases[i];
        for (int dots = 0; dots <= 4; ++dots) {
            const NotatedValue value = nv(base, dots);
            CAPTURE(i, dots);
            CHECK(value.base_duration() == bases[i]);
            CHECK(value.plain_duration() == expected);
            addition = addition.multiply(r(1, 2)).value();
            expected = expected.add(addition).value();
        }
    }
    CHECK(nv(BaseValue::quarter, 1).plain_duration() == r(3, 8));
    CHECK(nv(BaseValue::half, 2).plain_duration() == r(7, 8));
    CHECK(nv(BaseValue::maxima, 4).plain_duration() == r(31, 2));
    CHECK(nv(BaseValue::n1024th, 4).plain_duration() == r(31, 16384));
}

TEST_CASE("SPEC-001-R-035 a notated value needs a known base value and 0 to 4 dots",
          "[core][time]") {
    CHECK(NotatedValue::make(BaseValue::eighth, 0));
    CHECK(NotatedValue::make(BaseValue::eighth, 4));
    const auto five = NotatedValue::make(BaseValue::eighth, 5);
    REQUIRE_FALSE(five);
    CHECK(five.error().code() == ErrorCode::model_precondition);
    CHECK_FALSE(NotatedValue::make(BaseValue::eighth, -1));
    CHECK_FALSE(NotatedValue::make(static_cast<BaseValue>(14), 0));
}

TEST_CASE("SPEC-001-R-036 logical duration is the plain duration scaled by enclosing tuplets",
          "[core][time]") {
    // A triplet eighth is exactly 1/12.
    const std::array triplet{ratio(3, 2)};
    CHECK(logical_duration(nv(BaseValue::eighth, 0), triplet).value() == r(1, 12));
    // No tuplet: the plain duration.
    CHECK(logical_duration(nv(BaseValue::quarter, 1), {}).value() == r(3, 8));
    // A quintuplet sixteenth inside a triplet: 1/16 x 4/5 x 2/3 = 1/30.
    const std::array nested{ratio(3, 2), ratio(5, 4)};
    CHECK(logical_duration(nv(BaseValue::n16th, 0), nested).value() == r(1, 30));
    // Order of the enclosing tuplets does not change the exact product.
    const std::array reversed{ratio(5, 4), ratio(3, 2)};
    CHECK(logical_duration(nv(BaseValue::n16th, 0), reversed).value() == r(1, 30));
    // Four levels: 7:4, 5:4, 3:2, 11:8 on a dotted 32nd.
    const std::array four{ratio(7, 4), ratio(5, 4), ratio(3, 2), ratio(11, 8)};
    CHECK(logical_duration(nv(BaseValue::n32nd, 1), four).value() ==
          r(3 * 4 * 4 * 2 * 8, 64 * 7 * 5 * 3 * 11));
}

TEST_CASE("SPEC-001-R-036 members of a two-note tremolo group have half the duration",
          "[core][time]") {
    CHECK(logical_duration(nv(BaseValue::half, 0), {}, TremoloMember::yes).value() == r(1, 4));
    const std::array triplet{ratio(3, 2)};
    CHECK(logical_duration(nv(BaseValue::quarter, 0), triplet, TremoloMember::yes).value() ==
          r(1, 12));
}

TEST_CASE("SPEC-001-R-002 a logical duration that cannot be represented fails with E-OVERFLOW",
          "[core][time]") {
    const std::int64_t big = std::numeric_limits<std::int64_t>::max();
    const std::array huge{ratio(big, 1)};
    const auto d = logical_duration(nv(BaseValue::n1024th, 0), huge);
    REQUIRE_FALSE(d);
    CHECK(d.error().code() == ErrorCode::model_overflow);
    // The context chain records the operation that failed, then the caller.
    REQUIRE(d.error().context().size() == 2);
    CHECK(std::get<jubelle::core::StaticText>(d.error().context()[1].value).view() ==
          "time.logical_duration");
    CHECK_FALSE(TupletRatio::make(0, 2));
    CHECK_FALSE(TupletRatio::make(3, -2));
}

TEST_CASE("SPEC-001-R-038 a position is a bar ID, an offset inside the bar and a grace slot",
          "[core][time]") {
    const Id bar = Id::from_value(42);
    const Rational bar_length = r(3, 4);
    const auto start = Position::make(bar, Rational(), 0, bar_length, EndOfBar::not_allowed);
    REQUIRE(start);
    CHECK(start->bar() == bar);
    CHECK(start->offset() == Rational());
    CHECK(start->grace_slot() == 0);
    // Grace positions are counted backwards before the principal time.
    const auto grace = Position::make(bar, r(1, 4), -2, bar_length, EndOfBar::not_allowed);
    REQUIRE(grace);
    CHECK(grace->grace_slot() == -2);
    CHECK(Position::make(bar, r(11, 16), 0, bar_length, EndOfBar::not_allowed));
    // The end of the bar only for anchors that may lie there.
    CHECK_FALSE(Position::make(bar, bar_length, 0, bar_length, EndOfBar::not_allowed));
    CHECK(Position::make(bar, bar_length, 0, bar_length, EndOfBar::allowed));
    // Everything else is refused.
    const auto past = Position::make(bar, r(1, 1), 0, bar_length, EndOfBar::allowed);
    REQUIRE_FALSE(past);
    CHECK(past.error().code() == ErrorCode::model_precondition);
    CHECK_FALSE(Position::make(bar, r(-1, 8), 0, bar_length, EndOfBar::allowed));
    CHECK_FALSE(Position::make(bar, Rational(), 1, bar_length, EndOfBar::allowed));
    CHECK_FALSE(Position::make(Id(), Rational(), 0, bar_length, EndOfBar::allowed));
    CHECK_FALSE(Position::make(bar, Rational(), 0, Rational(), EndOfBar::allowed));
    // Positions compare by their parts.
    CHECK(*start == Position::make(bar, Rational(), 0, r(4, 4), EndOfBar::not_allowed).value());
    CHECK_FALSE(*start == *grace);
}

TEST_CASE("SPEC-001-R-040 positions are ordered by flow time, then grace slot", "[core][time]") {
    const FlowInstant grace_before{r(1, 1), -2};
    const FlowInstant last_grace{r(1, 1), -1};
    const FlowInstant principal{r(1, 1), 0};
    const FlowInstant later_grace{r(9, 8), -3};
    CHECK(grace_before < last_grace);
    CHECK(last_grace < principal);
    CHECK(principal < later_grace);
    CHECK(FlowInstant{r(1, 3), 0} < FlowInstant{r(1, 2), -5});
    CHECK(((FlowInstant{r(2, 4), -1} <=> FlowInstant{r(1, 2), -1}) == 0));
    CHECK(FlowInstant{r(2, 4), -1} == FlowInstant{r(1, 2), -1});
}

TEST_CASE("SPEC-002-R-78 time value functions are noexcept", "[core][time]") {
    const NotatedValue value = nv(BaseValue::quarter, 0);
    STATIC_REQUIRE(noexcept(NotatedValue::make(BaseValue::quarter, 0)));
    STATIC_REQUIRE(noexcept(value.plain_duration()));
    STATIC_REQUIRE(noexcept(TupletRatio::make(3, 2)));
    STATIC_REQUIRE(noexcept(logical_duration(value, {})));
    STATIC_REQUIRE(noexcept(Position::make(Id(), Rational(), 0, Rational(), EndOfBar::allowed)));
    STATIC_REQUIRE(noexcept(FlowInstant{} < FlowInstant{}));
}
