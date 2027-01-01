#pragma once
#include "clock.h"
#include <span>

namespace jubelle::perform::clock {
// All input times are plan ticks before any added waits, in performance order.
// A point (begin == end) is a pause only. Omit grace fermatas upstream.
struct Wait {
    Tick begin;
    Tick end;
    Tick hold;
    Tick pause;
};

enum class Fermata { short_hold, normal, long_hold, very_long };
[[nodiscard]] core::Rational default_factor(Fermata type) noexcept;
[[nodiscard]] Position extra_hold(Tick duration, core::Rational factor) noexcept;
// [confirm] SPEC-060-R-24: audition the default caesura and breath cap.
// For a breath without a stored pause, apply only to the affected staff.
[[nodiscard]] Position breath_shortening(Tick sounding_duration) noexcept;
inline constexpr Tick default_caesura = frequency / 2;

struct Boundary {
    Tick bare;
    Tick arrival;   // before any wait
    Tick release;   // end of sustained sound
    Tick departure; // start of new attacks
};

struct WaitIndex {
    std::span<const Boundary> points;
    Failure failure;

    [[nodiscard]] std::optional<Boundary> at(Tick bare) const noexcept;
    // Collapse a playback time inside either portion of a wait to its anchor.
    [[nodiscard]] std::optional<Tick> bare_time(Tick playback) const noexcept;
};

// Offline. Reorders and compacts input. Storage must have at least input.size()
// entries and outlive the index. No partial view is returned on error.
[[nodiscard]] WaitIndex index_waits(std::span<Wait> input,
                                    std::span<Boundary> storage) noexcept;
} // namespace jubelle::perform::clock
