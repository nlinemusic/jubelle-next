#pragma once
#include "tempo.h"

namespace jubelle::perform::clock {
enum class Direction { slowing, accelerating };

// Process one flow in written order, including hidden marks. Ignore text
// without a metronome value. Save the resulting rates at written anchors
// for repeats and jumps. A failed edit leaves the prior state intact.
class WrittenTempo {
public:
    using Rate = core::Rational;
    [[nodiscard]] Rate quarter_bpm() const noexcept { return current_; }
    [[nodiscard]] Failure mark(Rate bpm, Rate beat) noexcept;
    [[nodiscard]] Failure modulate(Rate old_beat, Rate new_beat) noexcept;
    // Pass an already resolved earlier mark in quarter BPM for an explicit ID.
    [[nodiscard]] Failure restore(std::optional<Rate> reference = {}) noexcept;

    // Advance to the end of a written ramp. Use the returned Ramp for visits.
    // On failure the output parameter is unchanged.
    [[nodiscard]] Failure absolute(Ramp& ramp, Rate quarter_target) noexcept;
    [[nodiscard]] Failure percentage(Ramp& ramp, Rate percent) noexcept;
    [[nodiscard]] Failure until_mark(Ramp& ramp, Direction direction,
                                     std::optional<Rate> next_quarter_bpm) noexcept;
private:
    Rate current_{};
    Rate before_change_{};
};
} // namespace jubelle::perform::clock
