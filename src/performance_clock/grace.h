#pragma once
#include "clock.h"
#include <span>

namespace jubelle::perform::clock {
enum class Placement { automatic, before, on, after };

struct GraceContext {
    Tick principal_duration;
    core::Rational quarter_bpm;
    Placement placement = Placement::automatic;
    bool slashed = false;
    bool written_after = false;
    bool dotted = false;
    std::optional<Tick> previous_gap{};
    std::optional<Tick> stored_duration{};
};

// All times relative to the principal's nominal attack. Add the same
// performance offset to the group and to the limit it sets.
struct GraceSlice { Tick shift, duration; };
struct GraceTiming {
    Failure failure;
    Tick principal_shift{};
    std::optional<Tick> previous_limit{};
    std::optional<Tick> principal_limit{};
};

// One value per rhythmic event, including a chord as one event.
// Discard scratch output on failure.
[[nodiscard]] GraceTiming grace_timing(const GraceContext& context,
    std::span<const core::Rational> values, std::span<GraceSlice> output) noexcept;
} // namespace jubelle::perform::clock
