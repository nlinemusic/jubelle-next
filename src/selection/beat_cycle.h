#pragma once

#include "jubelle/core/rational.h"
#include <cstdint>
#include <limits>
#include <optional>

namespace jubelle::selection::detail {
// Rational::integer takes a 32-bit input. Check before conversion, including
// the final one-based beat of the group in the bound.
inline std::optional<core::Rational> cycle_shift(core::Rational period, std::int64_t cycles,
                                                 std::int64_t beats_per_cycle) {
    constexpr auto limit = std::numeric_limits<std::int32_t>::max();
    if (cycles < 0 || beats_per_cycle <= 0 || beats_per_cycle > limit ||
        cycles > (limit - beats_per_cycle) / beats_per_cycle) return {};
    const auto factor = core::Rational::from_integer(cycles);
    if (!factor) return {};
    const auto shift = period.multiply(*factor);
    if (!shift) return {};
    return *shift;
}
} // namespace jubelle::selection::detail
