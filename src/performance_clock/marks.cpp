#include "marks.h"

namespace jubelle::perform::clock {
Failure WrittenTempo::mark(Rate bpm, Rate beat) noexcept {
    if (bpm.sign() <= 0 || beat.sign() <= 0) return Failure::invalid;
    const auto quarters = beat.multiply(Rate::integer(4));
    if (!quarters) return Failure::overflow;
    const auto speed = bpm.multiply(*quarters);
    if (!speed) return Failure::overflow;
    current_ = *speed;
    return Failure::none;
}

Failure WrittenTempo::modulate(Rate old_beat, Rate new_beat) noexcept {
    if (current_.is_zero() || old_beat.sign() <= 0 || new_beat.sign() <= 0)
        return Failure::invalid;
    const auto ratio = new_beat.divide(old_beat);
    if (!ratio) return Failure::overflow;
    const auto speed = current_.multiply(*ratio);
    if (!speed) return Failure::overflow;
    current_ = *speed;
    return Failure::none;
}

Failure WrittenTempo::restore(std::optional<Rate> reference) noexcept {
    const auto speed = reference.value_or(before_change_);
    if (speed.sign() <= 0) return Failure::invalid;
    current_ = speed;
    return Failure::none;
}

Failure WrittenTempo::absolute(Ramp& ramp, Rate target) noexcept {
    if (current_.is_zero() || target.sign() <= 0 || ramp.length.sign() <= 0 ||
        ramp.curve < Curve::linear || ramp.curve > Curve::power || ramp.exponent.sign() <= 0)
        return Failure::invalid;
    ramp.initial = current_;
    ramp.target = target;
    before_change_ = current_;
    current_ = target;
    return Failure::none;
}

Failure WrittenTempo::percentage(Ramp& ramp, Rate percent) noexcept {
    if (percent.sign() <= 0) return Failure::invalid;
    const auto fraction = percent.divide(Rate::integer(100));
    if (!fraction) return Failure::overflow;
    const auto target = current_.multiply(*fraction);
    if (!target) return Failure::overflow;
    return absolute(ramp, *target);
}

Failure WrittenTempo::until_mark(Ramp& ramp, Direction direction,
                                 std::optional<Rate> next) noexcept {
    if ((next && next->sign() <= 0) ||
        (direction != Direction::slowing && direction != Direction::accelerating))
        return Failure::invalid;
    const bool slowing = direction == Direction::slowing;
    if (next && (slowing ? *next < current_ : *next > current_))
        return absolute(ramp, *next);
    // [confirm] SPEC-060-R-21: audition fallback rates with no matching mark.
    const auto ratio = slowing ? Rate::make(3, 4) : Rate::make(4, 3);
    const auto target = current_.multiply(*ratio);
    if (!target) return Failure::overflow;
    return absolute(ramp, *target);
}
} // namespace jubelle::perform::clock
