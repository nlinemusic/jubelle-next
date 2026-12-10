// jubelle_core: exact rational numbers (SPEC-001 section 5.1).
//
// A Rational is n/d with 64-bit signed components, always normalised:
// d > 0 and gcd(|n|, d) = 1 (SPEC-001-R-001). Every operation that can leave
// the representable range is checked and returns model.E-OVERFLOW instead of
// wrapping or rounding (SPEC-001-R-002). Intermediate products are computed
// exactly in 128 bits, so an operation fails only when its exact, normalised
// result is not representable. No floating point is used anywhere.
//
// Representable range: numerator in [-(2^63 - 1), 2^63 - 1] (the value -2^63
// is excluded so that negation and absolute value can never overflow),
// denominator in [1, 2^63 - 1].
#pragma once

#include "jubelle/core/result.h"

#include <compare>
#include <cstdint>
#include <limits>

namespace jubelle::core {

class Rational {
public:
    static constexpr std::int64_t max_component = std::numeric_limits<std::int64_t>::max();

    // Zero (0/1).
    constexpr Rational() noexcept = default;

    // Any 32-bit integer is representable, so this cannot fail.
    static constexpr Rational integer(std::int32_t value) noexcept { return Rational(value, 1); }

    // n/d, normalised. d = 0 fails with model.E-PRECONDITION; a value whose
    // normalised form is outside the representable range fails with
    // model.E-OVERFLOW.
    [[nodiscard]] static Result<Rational> make(std::int64_t num, std::int64_t den) noexcept;
    [[nodiscard]] static Result<Rational> from_integer(std::int64_t value) noexcept;

    constexpr std::int64_t num() const noexcept { return num_; }
    constexpr std::int64_t den() const noexcept { return den_; }
    constexpr bool is_zero() const noexcept { return num_ == 0; }
    constexpr bool is_integer() const noexcept { return den_ == 1; }
    // -1, 0 or +1.
    constexpr int sign() const noexcept { return (num_ > 0) - (num_ < 0); }

    // Exact arithmetic. Each returns model.E-OVERFLOW if the exact result is
    // not representable; divide by zero returns model.E-PRECONDITION. The
    // operands are values and are never changed.
    [[nodiscard]] Result<Rational> add(Rational other) const noexcept;
    [[nodiscard]] Result<Rational> subtract(Rational other) const noexcept;
    [[nodiscard]] Result<Rational> multiply(Rational other) const noexcept;
    [[nodiscard]] Result<Rational> divide(Rational other) const noexcept;

    // Cannot overflow (the numerator -2^63 is never representable).
    constexpr Rational negated() const noexcept { return Rational(-num_, den_); }
    constexpr Rational absolute() const noexcept { return Rational(num_ < 0 ? -num_ : num_, den_); }

    // Normalised form makes equality of values equality of components.
    friend constexpr bool operator==(Rational, Rational) noexcept = default;
    // Exact comparison (computed in 128 bits; never overflows).
    friend std::strong_ordering operator<=>(Rational a, Rational b) noexcept;

private:
    constexpr Rational(std::int64_t num, std::int64_t den) noexcept : num_(num), den_(den) {}

    std::int64_t num_ = 0;
    std::int64_t den_ = 1;
};

// Writes "n/d" (always both parts, e.g. "3/1", "-1/12") into [first, last),
// locale-independent (SPEC-002-R-120). Returns the end of the text written, or
// nullptr if the buffer is too small (41 characters always suffice).
char* to_chars(char* first, char* last, Rational value) noexcept;

// Converts to the parameter form used in error descriptions.
constexpr RationalParam to_param(Rational value) noexcept {
    return RationalParam{value.num(), value.den()};
}

} // namespace jubelle::core
