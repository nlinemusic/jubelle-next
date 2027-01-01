#pragma once
#include "clock.h"
#include <span>

namespace jubelle::perform::clock {
enum class Curve { linear, ease_in, ease_out, power };

struct Ramp {
    core::Rational length; // whole notes
    core::Rational initial; // quarter BPM
    core::Rational target;  // quarter BPM
    Curve curve = Curve::linear;
    core::Rational exponent = core::Rational::integer(1);
};

// Start is the time at enter. Both offsets are from the written ramp origin.
// Call once per visit, measuring each event from that visit's entry point.
[[nodiscard]] Position ramp_visit(Tick start, const Ramp& ramp,
                                  core::Rational enter, core::Rational leave) noexcept;

struct TempoStep {
    core::Rational begin;
    core::Rational quarter_bpm;
    Tick time;
};

struct RampIndex {
    std::span<const TempoStep> steps;
    core::Rational leave;
    Position end;

    [[nodiscard]] Position at(core::Rational offset) const noexcept;
};

// Build once per clipped visit. The caller retains the step buffer for
// subsequent queries. Insufficient capacity returns overflow and no view.
[[nodiscard]] RampIndex index_ramp(Tick start, const Ramp& ramp, core::Rational enter,
                                   core::Rational leave, std::span<TempoStep> storage) noexcept;
} // namespace jubelle::perform::clock
