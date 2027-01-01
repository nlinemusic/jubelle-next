#pragma once
#include "jubelle/core/rational.h"
#include <cstdint>
#include <optional>

namespace jubelle::perform::clock {
using Tick = std::int64_t;
inline constexpr Tick frequency = 705600000;

// Signed positions include pickup and pre-beat grace notes. Empty means
// invalid rate or a rounded frame outside the signed 64-bit range.
[[nodiscard]] std::optional<Tick> frame(Tick time, std::uint32_t rate) noexcept;
[[nodiscard]] double seconds(Tick time) noexcept;

enum class Failure { none, invalid, overflow };
struct Position {
    Tick time;
    Failure failure;
};

enum class Rounding { half_up, down };
[[nodiscard]] Position scaled_ticks(Tick ticks, core::Rational factor,
                                    Rounding mode = Rounding::half_up) noexcept;

// Always measure from the current visit/tempo boundary, not the last note.
// Distance and metronome beat are fractions of a whole note.
[[nodiscard]] Position position(Tick start, core::Rational distance,
                                core::Rational bpm, core::Rational beat) noexcept;
} // namespace jubelle::perform::clock
