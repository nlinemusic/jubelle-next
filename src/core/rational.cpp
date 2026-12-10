// jubelle_core: exact rational arithmetic with overflow detection
// (SPEC-001-R-001, SPEC-001-R-002).
//
// Signs are handled separately from magnitudes. Magnitudes of intermediate
// results are kept in a small portable unsigned 128-bit type (no compiler
// extension, so every platform runs the same code, SPEC-002-R-116/R-118).
// Addition follows the classical reduction by the gcd of the denominators
// (Knuth, TAOCP vol. 2, section 4.5.1), multiplication cross-cancels before
// multiplying; both give a normalised result directly.
#include "jubelle/core/rational.h"

#include <charconv>
#include <cstddef>

namespace jubelle::core {

namespace {

using u64 = std::uint64_t;
using i64 = std::int64_t;

constexpr u64 max_magnitude = static_cast<u64>(Rational::max_component);

struct U128 {
    u64 hi = 0;
    u64 lo = 0;
};

constexpr bool operator==(U128 a, U128 b) noexcept {
    return a.hi == b.hi && a.lo == b.lo;
}
constexpr std::strong_ordering compare(U128 a, U128 b) noexcept {
    if (a.hi != b.hi) {
        return a.hi <=> b.hi;
    }
    return a.lo <=> b.lo;
}

// Full 64 x 64 -> 128-bit product from 32-bit halves.
constexpr U128 mul_wide(u64 a, u64 b) noexcept {
    const u64 a_lo = a & 0xFFFFFFFFu;
    const u64 a_hi = a >> 32;
    const u64 b_lo = b & 0xFFFFFFFFu;
    const u64 b_hi = b >> 32;
    const u64 p0 = a_lo * b_lo;
    const u64 p1 = a_lo * b_hi;
    const u64 p2 = a_hi * b_lo;
    const u64 p3 = a_hi * b_hi;
    const u64 middle = (p0 >> 32) + (p1 & 0xFFFFFFFFu) + (p2 & 0xFFFFFFFFu);
    U128 r;
    r.lo = (middle << 32) | (p0 & 0xFFFFFFFFu);
    r.hi = p3 + (p1 >> 32) + (p2 >> 32) + (middle >> 32);
    return r;
}

// a + b; callers guarantee that the sum is below 2^128.
constexpr U128 add_wide(U128 a, U128 b) noexcept {
    U128 r;
    r.lo = a.lo + b.lo;
    r.hi = a.hi + b.hi + (r.lo < a.lo ? 1u : 0u);
    return r;
}

// a - b; callers guarantee a >= b.
constexpr U128 sub_wide(U128 a, U128 b) noexcept {
    U128 r;
    r.lo = a.lo - b.lo;
    r.hi = a.hi - b.hi - (a.lo < b.lo ? 1u : 0u);
    return r;
}

struct DivMod {
    U128 quotient;
    u64 remainder;
};

// n / d and n % d for d > 0, by schoolbook division in base 2^64: the high
// word natively, the low word bit by bit with a remainder below d.
constexpr DivMod divmod_wide(U128 n, u64 d) noexcept {
    DivMod r;
    r.quotient.hi = n.hi / d;
    u64 rem = n.hi % d;
    if (rem == 0) {
        r.quotient.lo = n.lo / d;
        r.remainder = n.lo % d;
        return r;
    }
    u64 q = 0;
    for (int bit = 63; bit >= 0; --bit) {
        const u64 carry = rem >> 63;
        rem = (rem << 1) | ((n.lo >> bit) & 1u);
        q <<= 1;
        // With carry set the true remainder is 2^64 + rem >= d; the
        // subtraction below is then exact modulo 2^64.
        if (carry != 0 || rem >= d) {
            rem -= d;
            q |= 1u;
        }
    }
    r.quotient.lo = q;
    r.remainder = rem;
    return r;
}

constexpr u64 gcd64(u64 a, u64 b) noexcept {
    while (b != 0) {
        const u64 t = a % b;
        a = b;
        b = t;
    }
    return a;
}

constexpr u64 magnitude(i64 v) noexcept {
    // Correct for every value, including -2^63.
    return v < 0 ? (~static_cast<u64>(v) + 1u) : static_cast<u64>(v);
}

constexpr bool fits(U128 v) noexcept {
    return v.hi == 0 && v.lo <= max_magnitude;
}

constexpr i64 signed_from(bool negative, u64 mag) noexcept {
    // mag <= 2^63 - 1 here.
    return negative ? -static_cast<i64>(mag) : static_cast<i64>(mag);
}

Unexpected<Error> overflow(StaticText operation, Rational a, Rational b) noexcept {
    Error e(ErrorCode::model_overflow);
    e.add_param("a", to_param(a)).add_param("b", to_param(b));
    e.add_context(ContextKind::operation, operation);
    return fail(std::move(e));
}

Unexpected<Error> division_by_zero(StaticText operation) noexcept {
    Error e(ErrorCode::model_precondition);
    e.add_param("reason", StaticText("division by zero"));
    e.add_context(ContextKind::operation, operation);
    return fail(std::move(e));
}

// Signed value with a 128-bit magnitude.
struct Wide {
    bool negative = false;
    U128 mag;
};

constexpr Wide add_signed(Wide a, Wide b) noexcept {
    if (a.negative == b.negative) {
        return Wide{a.negative, add_wide(a.mag, b.mag)};
    }
    if (compare(a.mag, b.mag) >= 0) {
        return Wide{a.negative, sub_wide(a.mag, b.mag)};
    }
    return Wide{b.negative, sub_wide(b.mag, a.mag)};
}

// (sign, num/den) * (cnum/cden): all magnitudes, both fractions in lowest
// terms, dens > 0, nums > 0.
struct Parts {
    bool negative;
    u64 num;
    u64 den;
};

bool multiply_parts(Parts a, Parts c, Parts& out) noexcept {
    const u64 g1 = gcd64(a.num, c.den);
    const u64 g2 = gcd64(c.num, a.den);
    const U128 num = mul_wide(a.num / g1, c.num / g2);
    const U128 den = mul_wide(a.den / g2, c.den / g1);
    if (!fits(num) || !fits(den)) {
        return false;
    }
    out = Parts{a.negative != c.negative, num.lo, den.lo};
    return true;
}

} // namespace

Result<Rational> Rational::make(std::int64_t num, std::int64_t den) noexcept {
    if (den == 0) {
        return division_by_zero("rational.make");
    }
    const bool negative = (num < 0) != (den < 0);
    u64 n = magnitude(num);
    u64 d = magnitude(den);
    if (n == 0) {
        return Rational();
    }
    const u64 g = gcd64(n, d);
    n /= g;
    d /= g;
    if (n > max_magnitude || d > max_magnitude) {
        Error e(ErrorCode::model_overflow);
        e.add_param("num", num).add_param("den", den);
        e.add_context(ContextKind::operation, "rational.make");
        return fail(std::move(e));
    }
    return Rational(signed_from(negative, n), static_cast<i64>(d));
}

Result<Rational> Rational::from_integer(std::int64_t value) noexcept {
    return make(value, 1);
}

Result<Rational> Rational::add(Rational other) const noexcept {
    if (num_ == 0) {
        return other;
    }
    if (other.num_ == 0) {
        return *this;
    }
    const u64 b = static_cast<u64>(den_);
    const u64 d = static_cast<u64>(other.den_);
    const u64 g = gcd64(b, d);
    const u64 b1 = b / g;
    const u64 d1 = d / g;
    // t = a * (d / g) + c * (b / g), exactly (|t| < 2^127).
    const Wide t = add_signed(Wide{num_ < 0, mul_wide(magnitude(num_), d1)},
                              Wide{other.num_ < 0, mul_wide(magnitude(other.num_), b1)});
    if (t.mag == U128{}) {
        return Rational();
    }
    // g2 = gcd(t, g); the result t/g2 over (b/g)(d/g2) is in lowest terms.
    const u64 g2 = gcd64(divmod_wide(t.mag, g).remainder, g);
    const U128 num = divmod_wide(t.mag, g2).quotient;
    const U128 den = mul_wide(b1, d / g2);
    if (!fits(num) || !fits(den)) {
        return overflow("rational.add", *this, other);
    }
    return Rational(signed_from(t.negative, num.lo), static_cast<i64>(den.lo));
}

Result<Rational> Rational::subtract(Rational other) const noexcept {
    auto r = add(other.negated());
    if (!r) {
        Error e(ErrorCode::model_overflow);
        e.add_param("a", to_param(*this)).add_param("b", to_param(other));
        e.add_context(ContextKind::operation, "rational.subtract");
        return fail(std::move(e));
    }
    return r;
}

Result<Rational> Rational::multiply(Rational other) const noexcept {
    if (num_ == 0 || other.num_ == 0) {
        return Rational();
    }
    Parts out{};
    if (!multiply_parts(Parts{num_ < 0, magnitude(num_), static_cast<u64>(den_)},
                        Parts{other.num_ < 0, magnitude(other.num_), static_cast<u64>(other.den_)},
                        out)) {
        return overflow("rational.multiply", *this, other);
    }
    return Rational(signed_from(out.negative, out.num), static_cast<i64>(out.den));
}

Result<Rational> Rational::divide(Rational other) const noexcept {
    if (other.num_ == 0) {
        return division_by_zero("rational.divide");
    }
    if (num_ == 0) {
        return Rational();
    }
    // The reciprocal of c/d is d/c with the sign moved to the numerator; it is
    // in lowest terms because c/d is.
    Parts out{};
    if (!multiply_parts(Parts{num_ < 0, magnitude(num_), static_cast<u64>(den_)},
                        Parts{other.num_ < 0, static_cast<u64>(other.den_), magnitude(other.num_)},
                        out)) {
        return overflow("rational.divide", *this, other);
    }
    return Rational(signed_from(out.negative, out.num), static_cast<i64>(out.den));
}

std::strong_ordering operator<=>(Rational a, Rational b) noexcept {
    // Compare a.num * b.den with b.num * a.den exactly (denominators > 0).
    const int sa = a.sign();
    const int sb = b.sign();
    if (sa != sb) {
        return sa <=> sb;
    }
    if (sa == 0) {
        return std::strong_ordering::equal;
    }
    const U128 left = mul_wide(magnitude(a.num()), static_cast<u64>(b.den()));
    const U128 right = mul_wide(magnitude(b.num()), static_cast<u64>(a.den()));
    const std::strong_ordering by_magnitude = compare(left, right);
    return sa > 0 ? by_magnitude : (0 <=> by_magnitude);
}

char* to_chars(char* first, char* last, Rational value) noexcept {
    auto r = std::to_chars(first, last, value.num());
    if (r.ec != std::errc{} || r.ptr == last) {
        return nullptr;
    }
    *r.ptr = '/';
    r = std::to_chars(r.ptr + 1, last, value.den());
    if (r.ec != std::errc{}) {
        return nullptr;
    }
    return r.ptr;
}

} // namespace jubelle::core
