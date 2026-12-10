// Unit tests of exact rationals (SPEC-001-R-001, R-002, R-199).
#include "jubelle/core/rational.h"

#include <array>
#include <catch2/catch_test_macros.hpp>
#include <cstdint>
#include <limits>
#include <string_view>
#include <type_traits>
#include <variant>

using jubelle::core::ContextKind;
using jubelle::core::ErrorCode;
using jubelle::core::Rational;
using jubelle::core::RationalParam;
using jubelle::core::StaticText;

namespace {

constexpr std::int64_t max64 = std::numeric_limits<std::int64_t>::max();
constexpr std::int64_t min64 = std::numeric_limits<std::int64_t>::min();

Rational r(std::int64_t n, std::int64_t d) {
    return Rational::make(n, d).value();
}

bool is(const jubelle::core::Result<Rational>& result, std::int64_t n, std::int64_t d) {
    return result && result->num() == n && result->den() == d;
}

bool overflows(const jubelle::core::Result<Rational>& result) {
    return !result && result.error().code() == ErrorCode::model_overflow;
}

} // namespace

TEST_CASE("SPEC-001-R-001 rationals are stored normalised with a positive denominator",
          "[core][rational]") {
    CHECK(is(Rational::make(2, 4), 1, 2));
    CHECK(is(Rational::make(-6, 8), -3, 4));
    CHECK(is(Rational::make(6, -8), -3, 4));
    CHECK(is(Rational::make(-6, -8), 3, 4));
    CHECK(is(Rational::make(0, -7), 0, 1));
    CHECK(is(Rational::make(12, 1), 12, 1));
    CHECK(is(Rational::make(max64, max64), 1, 1));
    CHECK(is(Rational::make(-max64, max64), -1, 1));
    // -2^63 cannot be a numerator, but -2^63 / 2 = -2^62 can.
    CHECK(is(Rational::make(min64, 2), -(std::int64_t{1} << 62), 1));
    CHECK(is(Rational::make(2, min64), -1, std::int64_t{1} << 62));
    CHECK(is(Rational::make(min64, min64), 1, 1));
    CHECK(Rational() == r(0, 5));
    CHECK(Rational::integer(-7) == r(-14, 2));
    CHECK(is(Rational::from_integer(max64), max64, 1));
}

TEST_CASE("SPEC-001-R-001 equal values compare equal and order exactly", "[core][rational]") {
    CHECK(r(1, 3) == r(2, 6));
    CHECK(r(1, 3) < r(1, 2));
    CHECK(r(-1, 2) < r(-1, 3));
    CHECK(r(-1, 3) < Rational());
    CHECK(r(max64 - 1, max64 - 2) > r(max64, max64 - 1));
    CHECK(r(1, max64) < r(1, max64 - 1));
    CHECK(r(-max64, 1) < r(max64, 1));
    CHECK(((r(-max64, 3) <=> r(-max64, 3)) == 0));
}

TEST_CASE("SPEC-001-R-001 exact arithmetic of musical values", "[core][rational]") {
    // A triplet eighth is exactly 1/12; three of them make a quarter.
    const Rational triplet_eighth = r(1, 8).multiply(r(2, 3)).value();
    CHECK(triplet_eighth == r(1, 12));
    CHECK(triplet_eighth.add(triplet_eighth).value().add(triplet_eighth).value() == r(1, 4));
    // Five quintuplet sixteenths make a quarter.
    Rational sum;
    for (int i = 0; i < 5; ++i) {
        sum = sum.add(r(1, 16).multiply(r(4, 5)).value()).value();
    }
    CHECK(sum == r(1, 4));
    CHECK(is(r(3, 4).subtract(r(5, 6)), -1, 12));
    CHECK(is(r(3, 4).divide(r(-3, 8)), -2, 1));
    CHECK(r(-5, 7).negated() == r(5, 7));
    CHECK(r(-5, 7).absolute() == r(5, 7));
    CHECK(r(9, 3).is_integer());
    CHECK(r(-9, 4).sign() == -1);
}

TEST_CASE("SPEC-001-R-002 results that fit are exact even when naive intermediates overflow",
          "[core][rational]") {
    const std::int64_t p62 = std::int64_t{1} << 62;
    // 1/2^62 + 1/2^62 = 1/2^61 (the naive common denominator is 2^124).
    CHECK(is(r(1, p62).add(r(1, p62)), 1, p62 / 2));
    // (2^40 / 3) x (3 / 2^40) = 1 (naive products 3 x 2^40 each side).
    CHECK(is(r(std::int64_t{1} << 40, 3).multiply(r(3, std::int64_t{1} << 40)), 1, 1));
    // (max/2) x (2/max) = 1.
    CHECK(is(r(max64, 2).multiply(r(2, max64)), 1, 1));
    // max - max = 0; max + (-max) = 0; max - 1 fits.
    CHECK(is(r(max64, 1).subtract(r(max64, 1)), 0, 1));
    CHECK(is(r(max64, 1).add(r(-1, 1)), max64 - 1, 1));
    // (max/(max-1)) - (1/(max-1)) = 1.
    CHECK(is(r(max64, max64 - 1).subtract(r(1, max64 - 1)), 1, 1));
    // max / max = 1; dividing by a value with a huge numerator.
    CHECK(is(r(max64, 1).divide(r(max64, 1)), 1, 1));
    CHECK(is(r(1, 1).divide(r(-max64, 1)), -1, max64));
}

TEST_CASE("SPEC-001-R-002 every operation that would overflow fails with E-OVERFLOW",
          "[core][rational]") {
    const std::int64_t p62 = std::int64_t{1} << 62;
    CHECK(overflows(Rational::make(min64, 1)));
    CHECK(overflows(Rational::make(1, min64)));
    CHECK(overflows(Rational::from_integer(min64)));
    CHECK(overflows(r(max64, 1).add(r(1, 1))));
    CHECK(overflows(r(-max64, 1).subtract(r(1, 1))));
    CHECK(overflows(r(p62, 3).add(r(p62, 3))));
    CHECK(overflows(r(1, max64).add(r(1, max64 - 1))));
    CHECK(overflows(r(max64, 1).multiply(r(2, 1))));
    CHECK(overflows(r(1, max64).multiply(r(1, 2))));
    CHECK(overflows(r(max64, 1).divide(r(1, 2))));
    CHECK(overflows(r(1, max64).divide(r(2, 1))));
    CHECK(overflows(r(std::int64_t{1} << 32, 1).multiply(r(std::int64_t{1} << 31, 1))));
}

TEST_CASE("SPEC-001-R-002 an overflow error names the operation and its operands, and the "
          "operands are unchanged",
          "[core][rational]") {
    const Rational a = r(max64, 1);
    const Rational b = r(1, 1);
    const auto result = a.add(b);
    REQUIRE(overflows(result));
    const auto& e = result.error();
    CHECK(e.id() == "model.E-OVERFLOW");
    REQUIRE(e.params().size() == 2);
    CHECK(e.params()[0].name.view() == "a");
    CHECK(std::get<RationalParam>(e.params()[0].value) == RationalParam{max64, 1});
    CHECK(std::get<RationalParam>(e.params()[1].value) == RationalParam{1, 1});
    REQUIRE(e.context().size() == 1);
    CHECK(e.context()[0].kind == ContextKind::operation);
    CHECK(std::get<StaticText>(e.context()[0].value).view() == "rational.add");
    CHECK(a == r(max64, 1));
    CHECK(b == r(1, 1));
    const auto subtracted = r(-max64, 1).subtract(b);
    REQUIRE(overflows(subtracted));
    CHECK(std::get<StaticText>(subtracted.error().context()[0].value).view() ==
          "rational.subtract");
}

TEST_CASE("SPEC-001-R-179 division by zero is a precondition error, not an overflow",
          "[core][rational]") {
    const auto made = Rational::make(1, 0);
    REQUIRE_FALSE(made);
    CHECK(made.error().code() == ErrorCode::model_precondition);
    const auto divided = r(1, 2).divide(Rational());
    REQUIRE_FALSE(divided);
    CHECK(divided.error().code() == ErrorCode::model_precondition);
    CHECK(is(Rational().divide(r(3, 4)), 0, 1));
}

TEST_CASE("SPEC-001-R-002 the representable range covers the required note values and tuplets",
          "[core][rational]") {
    // Maxima with 4 dots: 8 x 31/16 = 31/2. 1024th with 4 dots: 31/16384.
    const Rational longest = r(8, 1).multiply(r(31, 16)).value();
    const Rational shortest = r(1, 1024).multiply(r(31, 16)).value();
    CHECK(longest == r(31, 2));
    CHECK(shortest == r(31, 16384));
    // Four nested tuplets with the largest terms <= 64 (coprime primes):
    // 61:64, 59:64, 53:64, 47:64 applied to the shortest value.
    Rational d = shortest;
    for (std::int64_t actual : {61, 59, 53, 47}) {
        d = d.multiply(r(64, actual)).value();
    }
    CHECK(d == r(31 * 64 * 64 * 64 * 64 / 16384, 61 * 59 * 53 * 47));
    // Sums of many such values (a long run of them in a bar) stay exact.
    Rational total;
    for (int i = 0; i < 1000; ++i) {
        total = total.add(d).value();
    }
    CHECK(total == d.multiply(Rational::integer(1000)).value());
}

TEST_CASE("SPEC-002-R-120 rationals are formatted locale-independently as n/d",
          "[core][rational]") {
    std::array<char, 48> buffer{};
    const auto write = [&buffer](Rational v) {
        char* end = jubelle::core::to_chars(buffer.data(), buffer.data() + buffer.size(), v);
        REQUIRE(end != nullptr);
        return std::string_view(buffer.data(), static_cast<std::size_t>(end - buffer.data()));
    };
    CHECK(write(r(-1, 12)) == "-1/12");
    CHECK(write(r(3, 1)) == "3/1");
    CHECK(write(Rational()) == "0/1");
    CHECK(write(r(-max64, max64 - 1)) == "-9223372036854775807/9223372036854775806");
    std::array<char, 4> small{};
    CHECK(jubelle::core::to_chars(small.data(), small.data() + small.size(), r(-1, 12)) == nullptr);
}

TEST_CASE("SPEC-002-R-78 rational operations are noexcept and Rational holds no floating point",
          "[core][rational]") {
    const Rational a;
    STATIC_REQUIRE(noexcept(Rational::make(1, 2)));
    STATIC_REQUIRE(noexcept(Rational::from_integer(1)));
    STATIC_REQUIRE(noexcept(a.add(a)));
    STATIC_REQUIRE(noexcept(a.subtract(a)));
    STATIC_REQUIRE(noexcept(a.multiply(a)));
    STATIC_REQUIRE(noexcept(a.divide(a)));
    STATIC_REQUIRE(noexcept(a <=> a));
    STATIC_REQUIRE(noexcept(a == a));
    STATIC_REQUIRE(std::is_trivially_copyable_v<Rational>);
    STATIC_REQUIRE(sizeof(Rational) == 2 * sizeof(std::int64_t));
    STATIC_REQUIRE(std::is_same_v<decltype(a.num()), std::int64_t>);
    STATIC_REQUIRE(std::is_same_v<decltype(a.den()), std::int64_t>);
}
