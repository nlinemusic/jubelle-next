// Property tests of exact rational arithmetic (SPEC-001-R-001, R-002,
// SPEC-001-R-199, SPEC-901-R-25/R-26): at least 100,000 seeded cases each.
#include "jubelle/core/rational.h"
#include "jubelle/core/time.h"
#include "property.h"

#include <array>
#include <catch2/catch_test_macros.hpp>
#include <compare>
#include <cstdint>
#include <limits>
#include <string>

using jubelle::core::BaseValue;
using jubelle::core::ErrorCode;
using jubelle::core::NotatedValue;
using jubelle::core::Rational;
using jubelle::core::Result;
using jubelle::core::TupletRatio;
using jubelle::test::run_property;
using jubelle::test::SplitMix64;

namespace {

constexpr std::uint64_t cases = 100'000;
constexpr std::int64_t max64 = std::numeric_limits<std::int64_t>::max();

#define CHECK_PROPERTY(outcome)                                                                    \
    do {                                                                                           \
        const auto& property_outcome = (outcome);                                                  \
        INFO(property_outcome.report());                                                           \
        CHECK(property_outcome.failures == 0);                                                     \
        if (!property_outcome.replay) {                                                            \
            CHECK(property_outcome.cases_run >= cases);                                            \
        }                                                                                          \
    } while (false)

std::string text(Rational r) {
    return std::to_string(r.num()) + "/" + std::to_string(r.den());
}

std::uint64_t gcd(std::uint64_t a, std::uint64_t b) {
    while (b != 0) {
        const std::uint64_t t = a % b;
        a = b;
        b = t;
    }
    return a;
}

bool normalised(Rational r) {
    if (r.den() <= 0 || r.num() == std::numeric_limits<std::int64_t>::min()) {
        return false;
    }
    const auto n = static_cast<std::uint64_t>(r.num() < 0 ? -r.num() : r.num());
    if (n == 0) {
        return r.den() == 1;
    }
    return gcd(n, static_cast<std::uint64_t>(r.den())) == 1;
}

// A positive magnitude <= 2^63 - 1 with a random number of significant bits.
std::int64_t magnitude(SplitMix64& rng) {
    const auto shift = static_cast<unsigned>(rng.below(63));
    return static_cast<std::int64_t>((rng.next() >> 1) >> shift);
}

std::int64_t random_sign(SplitMix64& rng, std::int64_t v) {
    return (rng.next() & 1u) != 0 ? -v : v;
}

// A random rational from a mix of families: small fractions, musical values
// (powers of two times products of tuplet terms), medium and large values,
// and values next to the limits.
Rational random_rational(SplitMix64& rng) {
    for (;;) {
        std::int64_t n = 0;
        std::int64_t d = 1;
        switch (rng.below(6)) {
        case 0:
            n = rng.between(-64, 64);
            d = rng.between(1, 64);
            break;
        case 1: {
            n = random_sign(rng, rng.between(1, 31) << rng.below(4));
            d = std::int64_t{1} << rng.below(15);
            const auto levels = rng.below(5);
            for (std::uint64_t i = 0; i < levels; ++i) {
                d *= rng.between(1, 64);
            }
            break;
        }
        case 2:
            n = random_sign(rng, rng.between(0, std::int64_t{1} << 31));
            d = rng.between(1, std::int64_t{1} << 31);
            break;
        case 3:
            n = random_sign(rng, magnitude(rng));
            d = magnitude(rng);
            break;
        case 4:
            n = random_sign(rng, max64 - rng.between(0, 1000));
            d = rng.between(1, 1000);
            break;
        default:
            n = random_sign(rng, rng.between(0, 1000));
            d = max64 - rng.between(0, 1000);
            break;
        }
        if (d == 0) {
            continue;
        }
        auto r = Rational::make(n, d);
        if (r) {
            return *r;
        }
    }
}

// A small rational whose sums and products of three never overflow.
Rational small_rational(SplitMix64& rng) {
    return Rational::make(rng.between(-1000, 1000), rng.between(1, 1000)).value();
}

} // namespace

TEST_CASE("SPEC-001-R-001 property: make and every arithmetic result are normalised",
          "[core][rational][property]") {
    CHECK_PROPERTY(run_property(0x101, cases, [](SplitMix64& rng, std::string& message) {
        const std::int64_t n = random_sign(rng, magnitude(rng));
        const std::int64_t d = random_sign(rng, magnitude(rng) | 1);
        auto made = Rational::make(n, d);
        if (!made || !normalised(*made)) {
            message = "make(" + std::to_string(n) + ", " + std::to_string(d) + ")";
            return false;
        }
        const Rational a = random_rational(rng);
        const Rational b = random_rational(rng);
        const std::array<Result<Rational>, 4> results{a.add(b), a.subtract(b), a.multiply(b),
                                                      b.is_zero() ? Result<Rational>(Rational())
                                                                  : a.divide(b)};
        for (const auto& r : results) {
            if (r && !normalised(*r)) {
                message = text(a) + " op " + text(b) + " gave " + text(*r);
                return false;
            }
            if (!r && r.error().code() != ErrorCode::model_overflow) {
                message = "unexpected error code for " + text(a) + ", " + text(b);
                return false;
            }
        }
        return true;
    }));
}

#if defined(__SIZEOF_INT128__)
namespace {
__extension__ typedef __int128 i128;
__extension__ typedef unsigned __int128 u128;

u128 gcd128(u128 a, u128 b) {
    while (b != 0) {
        const u128 t = a % b;
        a = b;
        b = t;
    }
    return a;
}

// The oracle: exact value n/d (d != 0) reduced with 128-bit integers, then
// whether it fits the representable range, compared with the result.
bool agrees(i128 n, i128 d, const Result<Rational>& r) {
    if (d < 0) {
        n = -n;
        d = -d;
    }
    const u128 mag = static_cast<u128>(n < 0 ? -n : n);
    if (mag == 0) {
        return r && r->num() == 0 && r->den() == 1;
    }
    const u128 g = gcd128(mag, static_cast<u128>(d));
    const u128 rn = mag / g;
    const u128 rd = static_cast<u128>(d) / g;
    const bool fits = rn <= static_cast<u128>(max64) && rd <= static_cast<u128>(max64);
    if (!fits) {
        return !r && r.error().code() == ErrorCode::model_overflow;
    }
    if (!r) {
        return false;
    }
    const i128 signed_n = n < 0 ? -static_cast<i128>(rn) : static_cast<i128>(rn);
    return static_cast<i128>(r->num()) == signed_n &&
           static_cast<i128>(r->den()) == static_cast<i128>(rd);
}
} // namespace

TEST_CASE("SPEC-001-R-002 property: overflow is reported exactly when the exact result is "
          "not representable (128-bit oracle)",
          "[core][rational][property]") {
    CHECK_PROPERTY(run_property(0x102, cases, [](SplitMix64& rng, std::string& message) {
        const Rational a = random_rational(rng);
        const Rational b = random_rational(rng);
        const i128 an = a.num();
        const i128 ad = a.den();
        const i128 bn = b.num();
        const i128 bd = b.den();
        bool ok = agrees(an * bd + bn * ad, ad * bd, a.add(b)) &&
                  agrees(an * bd - bn * ad, ad * bd, a.subtract(b)) &&
                  agrees(an * bn, ad * bd, a.multiply(b));
        if (!b.is_zero()) {
            ok = ok && agrees(an * bd, ad * bn, a.divide(b));
        }
        const i128 left = an * bd;
        const i128 right = bn * ad;
        const auto expected = left < right   ? std::strong_ordering::less
                              : left > right ? std::strong_ordering::greater
                                             : std::strong_ordering::equal;
        ok = ok && (a <=> b) == expected;
        if (!ok) {
            message = text(a) + " and " + text(b);
        }
        return ok;
    }));
}
#else
TEST_CASE("SPEC-001-R-002 property: overflow is reported exactly when the exact result is "
          "not representable (128-bit oracle)",
          "[core][rational][property]") {
    SKIP("this compiler has no 128-bit integer type for the oracle; the other properties run");
}
#endif

TEST_CASE("SPEC-001-R-001 property: addition and multiplication are commutative",
          "[core][rational][property]") {
    CHECK_PROPERTY(run_property(0x103, cases, [](SplitMix64& rng, std::string& message) {
        const Rational a = random_rational(rng);
        const Rational b = random_rational(rng);
        const auto ab = a.add(b);
        const auto ba = b.add(a);
        const auto mab = a.multiply(b);
        const auto mba = b.multiply(a);
        const bool ok = ab.has_value() == ba.has_value() && (!ab || *ab == *ba) &&
                        mab.has_value() == mba.has_value() && (!mab || *mab == *mba);
        if (!ok) {
            message = text(a) + ", " + text(b);
        }
        return ok;
    }));
}

TEST_CASE("SPEC-001-R-001 property: addition and multiplication are associative and "
          "multiplication distributes over addition",
          "[core][rational][property]") {
    CHECK_PROPERTY(run_property(0x104, cases, [](SplitMix64& rng, std::string& message) {
        // Small values: every grouping is representable and must agree.
        const Rational a = small_rational(rng);
        const Rational b = small_rational(rng);
        const Rational c = small_rational(rng);
        const auto left_sum = a.add(b).value().add(c);
        const auto right_sum = a.add(b.add(c).value());
        const auto left_product = a.multiply(b).value().multiply(c);
        const auto right_product = a.multiply(b.multiply(c).value());
        const auto distributed = a.multiply(b).value().add(a.multiply(c).value());
        const auto factored = a.multiply(b.add(c).value());
        bool ok = left_sum && right_sum && *left_sum == *right_sum && left_product &&
                  right_product && *left_product == *right_product && distributed && factored &&
                  *distributed == *factored;
        // Any values: where both groupings are representable they agree.
        const Rational x = random_rational(rng);
        const Rational y = random_rational(rng);
        const Rational z = random_rational(rng);
        const auto xy = x.add(y);
        const auto yz = y.add(z);
        if (xy && yz) {
            const auto l = xy->add(z);
            const auto r = x.add(*yz);
            if (l && r) {
                ok = ok && *l == *r;
            }
        }
        const auto pxy = x.multiply(y);
        const auto pyz = y.multiply(z);
        if (pxy && pyz) {
            const auto l = pxy->multiply(z);
            const auto r = x.multiply(*pyz);
            if (l && r) {
                ok = ok && *l == *r;
            }
        }
        if (!ok) {
            message = text(a) + ", " + text(b) + ", " + text(c) + " / " + text(x) + ", " + text(y) +
                      ", " + text(z);
        }
        return ok;
    }));
}

TEST_CASE("SPEC-001-R-001 property: identities and inverses hold exactly",
          "[core][rational][property]") {
    CHECK_PROPERTY(run_property(0x105, cases, [](SplitMix64& rng, std::string& message) {
        const Rational a = random_rational(rng);
        const Rational b = random_rational(rng);
        const Rational zero;
        const Rational one = Rational::integer(1);
        bool ok = a.add(zero).value() == a && a.multiply(one).value() == a &&
                  a.subtract(a).value() == zero && a.negated().negated() == a &&
                  a.add(a.negated()).value() == zero && a.absolute().sign() >= 0;
        if (!a.is_zero()) {
            // 1/a is always representable (the numerator -2^63 is excluded).
            const auto reciprocal = one.divide(a);
            ok = ok && reciprocal && a.multiply(*reciprocal).value() == one &&
                 a.divide(a).value() == one;
        }
        const auto difference = a.subtract(b);
        if (difference) {
            const auto back = difference->add(b);
            ok = ok && back && *back == a;
        }
        const auto product = a.multiply(b);
        if (product && !b.is_zero()) {
            const auto back = product->divide(b);
            ok = ok && back && *back == a;
        }
        if (!ok) {
            message = text(a) + ", " + text(b);
        }
        return ok;
    }));
}

TEST_CASE("SPEC-001-R-001 property: comparison is a total order consistent with subtraction",
          "[core][rational][property]") {
    CHECK_PROPERTY(run_property(0x106, cases, [](SplitMix64& rng, std::string& message) {
        const Rational a = random_rational(rng);
        const Rational b = random_rational(rng);
        const Rational c = random_rational(rng);
        const auto ab = a <=> b;
        const auto ba = b <=> a;
        bool ok = (ab == 0) == (a == b) && ((ab < 0) == (ba > 0)) && ((ab > 0) == (ba < 0));
        const auto difference = a.subtract(b);
        if (difference) {
            ok = ok && ((ab < 0) == (difference->sign() < 0)) &&
                 ((ab == 0) == (difference->sign() == 0));
        }
        if (a <= b && b <= c) {
            ok = ok && a <= c;
        }
        if (!ok) {
            message = text(a) + ", " + text(b) + ", " + text(c);
        }
        return ok;
    }));
}

TEST_CASE("SPEC-001-R-001 property: make(n k, d k) equals make(n, d)",
          "[core][rational][property]") {
    CHECK_PROPERTY(run_property(0x107, cases, [](SplitMix64& rng, std::string& message) {
        const std::int64_t n = rng.between(-(std::int64_t{1} << 31), std::int64_t{1} << 31);
        const std::int64_t d = random_sign(rng, rng.between(1, std::int64_t{1} << 31));
        const std::int64_t k = random_sign(rng, rng.between(1, std::int64_t{1} << 30));
        const auto direct = Rational::make(n, d);
        const auto scaled = Rational::make(n * k, d * k);
        const bool ok = direct && scaled && *direct == *scaled && normalised(*direct);
        if (!ok) {
            message =
                std::to_string(n) + "/" + std::to_string(d) + " scaled by " + std::to_string(k);
        }
        return ok;
    }));
}

TEST_CASE("SPEC-001-R-002 property: every notated value with 0-4 dots inside 4 nested tuplets "
          "with terms up to 64 has an exact logical duration",
          "[core][rational][time][property]") {
    CHECK_PROPERTY(run_property(0x108, cases, [](SplitMix64& rng, std::string& message) {
        const auto base = static_cast<BaseValue>(rng.below(14));
        const int dots = static_cast<int>(rng.below(5));
        const NotatedValue value = NotatedValue::make(base, dots).value();
        std::array<TupletRatio, 4> tuplets{
            TupletRatio::make(1, 1).value(), TupletRatio::make(1, 1).value(),
            TupletRatio::make(1, 1).value(), TupletRatio::make(1, 1).value()};
        // Independent oracle: numerator and denominator products, reduced once.
        std::uint64_t num = static_cast<std::uint64_t>(value.plain_duration().num());
        std::uint64_t den = static_cast<std::uint64_t>(value.plain_duration().den());
        for (auto& t : tuplets) {
            t = TupletRatio::make(rng.between(1, 64), rng.between(1, 64)).value();
            num *= static_cast<std::uint64_t>(t.normal());
            den *= static_cast<std::uint64_t>(t.actual());
        }
        const std::uint64_t g = gcd(num, den);
        const auto d = jubelle::core::logical_duration(value, tuplets);
        const bool ok = d && static_cast<std::uint64_t>(d->num()) == num / g &&
                        static_cast<std::uint64_t>(d->den()) == den / g;
        if (!ok) {
            message =
                "base " + std::to_string(static_cast<int>(base)) + " dots " + std::to_string(dots);
        }
        return ok;
    }));
}

TEST_CASE("SPEC-002-R-115 rational arithmetic on a seeded sequence gives a fixed digest (D1)",
          "[core][rational][determinism]") {
    // The same inputs give bit-identical results on every platform, build
    // flavour and run (D1). The digest folds 20,000 results (values and
    // overflow outcomes) of a fixed seed with FNV-1a; it is a golden value.
    SplitMix64 rng(1);
    std::uint64_t digest = 0xCBF29CE484222325u;
    const auto fold = [&digest](std::uint64_t v) {
        for (int i = 0; i < 8; ++i) {
            digest ^= (v >> (8 * i)) & 0xFFu;
            digest *= 0x100000001B3u;
        }
    };
    const auto fold_result = [&fold](const Result<Rational>& r) {
        if (r) {
            fold(static_cast<std::uint64_t>(r->num()));
            fold(static_cast<std::uint64_t>(r->den()));
        } else {
            fold(static_cast<std::uint64_t>(r.error().code()));
        }
    };
    for (int i = 0; i < 5000; ++i) {
        const Rational a = random_rational(rng);
        const Rational b = random_rational(rng);
        fold_result(a.add(b));
        fold_result(a.subtract(b));
        fold_result(a.multiply(b));
        fold_result(b.is_zero() ? Result<Rational>(Rational()) : a.divide(b));
    }
    INFO("digest " << digest);
    CHECK(digest == 31680265630819362u);
}
