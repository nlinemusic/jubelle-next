#include "clock.h"
#include <array>
#include <bit>
#include <cstddef>
#include <limits>

namespace jubelle::perform::clock {
namespace {
using U = std::uint64_t;
using Word = std::uint32_t;
constexpr Tick maximum = std::numeric_limits<Tick>::max();
constexpr Tick minimum = std::numeric_limits<Tick>::min();
constexpr U magnitude(Tick t) noexcept {
    return t < 0 ? static_cast<U>(-(t + 1)) + 1 : static_cast<U>(t);
}

// Exact segment and hold conversions share wide division. Three rational
// factors of at most 63 bits and a 36-bit scale fit in 225 bits.
using Wide = std::array<Word, 8>; // most significant first for comparisons

void multiply(Wide& value, U factor) noexcept {
    Wide product{};
    for (std::size_t shift = 0; shift < 2; ++shift) {
        const auto digit = static_cast<Word>(factor >> (32 * shift));
        if (!digit) continue;
        U carry = 0;
        for (auto i = value.size(); i > shift; --i) {
            const auto j = i - 1 - shift;
            const U part = U{value[i-1]} * digit + product[j] + carry;
            product[j] = static_cast<Word>(part);
            carry = part >> 32;
        }
    }
    value = product;
}

void twice(Wide& n, Word carry) noexcept {
    for (auto i = n.size(); i > 0; --i) {
        auto& w = n[i-1];
        const Word next = w >> 31;
        w = (w << 1) | carry;
        carry = next;
    }
}

std::optional<U> duration(const Wide& numerator, const Wide& denominator, bool round = true) noexcept {
    // Most ordinary tuplets and metronome marks fit in two words.
    bool compact = true;
    for (std::size_t i = 0; i < numerator.size()-2; ++i) {
        if (numerator[i] || denominator[i]) { compact = false; break; }
    }
    if (compact) {
        const U n = (U{numerator[6]} << 32) | numerator[7];
        const U d = (U{denominator[6]} << 32) | denominator[7];
        const U remainder = n % d;
        return n / d + (round && remainder >= d - remainder ? 1U : 0U);
    }
    Wide rest{};
    U result = 0;
    for (Word word : numerator) {
        for (int bit = 31; bit >= 0; --bit) {
            twice(rest, (word >> bit) & 1U);
            if (result >> 63) return {};
            result <<= 1;
            if (rest < denominator) continue;
            U borrow = 0;
            for (auto i = rest.size(); i > 0; --i) {
                const U sub = denominator[i-1] + borrow;
                const U prior = rest[i-1];
                rest[i-1] = static_cast<Word>(prior - sub);
                borrow = prior < sub ? 1U : 0U;
            }
            ++result;
        }
    }
    twice(rest, 0);
    if (round && rest >= denominator) {
        if (result == std::numeric_limits<U>::max()) return {};
        ++result;
    }
    return result;
}
} // namespace

std::optional<Tick> frame(Tick time, Word rate) noexcept {
    if (!rate) return {};
    const Tick whole = time / frequency;
    const Tick r = static_cast<Tick>(rate);
    if (whole > maximum / r || whole < minimum / r) return {};
    const Tick base = whole * r;
    // The remainder product fits even at UINT32_MAX. Correct truncation
    // toward zero to floor for negative half-frame boundaries.
    const Tick scaled = (time % frequency) * r + frequency / 2;
    const Tick tail = scaled / frequency - (scaled % frequency < 0 ? 1 : 0);
    if ((tail > 0 && base > maximum - tail) || (tail < 0 && base < minimum - tail)) return {};
    return base + tail;
}

double seconds(Tick time) noexcept {
    static_assert(std::numeric_limits<double>::is_iec559 && sizeof(double) == 8);
    if (!time) return 0;
    // Normalize the exact quotient before rounding. Converting a large
    // tick count to double first can lose the deciding bit.
    U n = magnitude(time);
    U d = frequency;
    int exponent = 0;
    while (n < d) { n <<= 1; --exponent; }
    while (n / 2 >= d) { d <<= 1; ++exponent; }
    U rest = n - d;
    U fraction = 0;
    for (int i = 0; i < 52; ++i) {
        rest <<= 1;
        fraction <<= 1;
        if (rest >= d) { rest -= d; ++fraction; }
    }
    if (rest > d-rest || (rest == d-rest && (fraction & 1U))) ++fraction;
    const U sign = time < 0 ? U{1} << 63 : 0;
    return std::bit_cast<double>(sign | ((static_cast<U>(exponent + 1023) << 52) + fraction));
}

Position scaled_ticks(Tick ticks, core::Rational factor, Rounding mode) noexcept {
    if (ticks < 0 || factor.sign() < 0) return {0, Failure::invalid};
    Wide n{}, d{};
    n.back() = d.back() = 1;
    multiply(n, static_cast<U>(ticks));
    multiply(n, static_cast<U>(factor.num()));
    multiply(d, static_cast<U>(factor.den()));
    const auto value = duration(n, d, mode == Rounding::half_up);
    if (!value || *value > static_cast<U>(maximum)) return {0, Failure::overflow};
    return {static_cast<Tick>(*value), Failure::none};
}

Position position(Tick start, core::Rational distance, core::Rational bpm,
                  core::Rational beat) noexcept {
    if (distance.sign() < 0 || bpm.sign() <= 0 || beat.sign() <= 0)
        return {0, Failure::invalid};
    if (distance.is_zero()) return {start, Failure::none};
    Wide n{}, d{};
    n.back() = d.back() = 1;
    multiply(n, static_cast<U>(distance.num()));
    multiply(n, static_cast<U>(bpm.den()));
    multiply(n, static_cast<U>(beat.den()));
    multiply(n, 60 * frequency);
    multiply(d, static_cast<U>(distance.den()));
    multiply(d, static_cast<U>(bpm.num()));
    multiply(d, static_cast<U>(beat.num()));
    const auto elapsed = duration(n, d);
    if (!elapsed || *elapsed > static_cast<U>(maximum) - static_cast<U>(start))
        return {0, Failure::overflow};
    if (*elapsed <= static_cast<U>(maximum))
        return {start + static_cast<Tick>(*elapsed), Failure::none};
    // A negative origin can accommodate a duration beyond INT64_MAX.
    return {static_cast<Tick>(*elapsed - magnitude(start)), Failure::none};
}
} // namespace jubelle::perform::clock
