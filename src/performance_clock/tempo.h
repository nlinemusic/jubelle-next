#pragma once
#include "clock.h"

namespace jubelle::perform::clock {
enum class Curve { linear, ease_in, ease_out, power };

struct Ramp {
    core::Rational length; // whole notes
    core::Rational initial; // quarter BPM
    core::Rational target;  // quarter BPM
    Curve curve = Curve::linear;
    unsigned exponent = 1;
};

// Start is the time at enter. Both offsets are from the written ramp origin.
// Call once per visit, measuring each event from that visit's entry point.
[[nodiscard]] Position ramp_visit(Tick start, const Ramp& ramp,
                                  core::Rational enter, core::Rational leave) noexcept;
} // namespace jubelle::perform::clock
