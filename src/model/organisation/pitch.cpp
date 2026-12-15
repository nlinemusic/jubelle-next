// jubelle_model: spelled pitches and intervals (SPEC-001-R-003, R-004).
#include "jubelle/model/pitch.h"

#include "errors.h"

#include <limits>

namespace jubelle::model {

using core::Rational;
using core::Result;

namespace {

constexpr std::int64_t letter_semitones[7] = {0, 2, 4, 5, 7, 9, 11};

bool alteration_in_range(Rational alteration) noexcept {
    return alteration >= Rational::integer(-3) && alteration <= Rational::integer(3);
}

// Floor division and the matching non-negative remainder (divisor > 0).
std::int64_t floor_div(std::int64_t a, std::int64_t b) noexcept {
    std::int64_t q = a / b;
    if ((a % b != 0) && (a < 0)) {
        --q;
    }
    return q;
}

} // namespace

std::int64_t letter_semitone(Letter letter) noexcept {
    return letter_semitones[static_cast<std::size_t>(letter)];
}

Result<SpelledPitch> SpelledPitch::make(Letter letter, Rational alteration,
                                        std::int32_t octave) noexcept {
    if (static_cast<std::uint8_t>(letter) > static_cast<std::uint8_t>(Letter::B)) {
        return core::fail(detail::precondition("spelled_pitch.make"));
    }
    if (!alteration_in_range(alteration)) {
        return core::fail(detail::precondition("spelled_pitch.make")
                              .add_param("alteration", core::to_param(alteration)));
    }
    return SpelledPitch(letter, alteration, octave);
}

std::int64_t SpelledPitch::step() const noexcept {
    return 7 * static_cast<std::int64_t>(octave_) + static_cast<std::int64_t>(letter_);
}

Result<Rational> SpelledPitch::semitone() const noexcept {
    // |octave| < 2^31, so the integer part fits comfortably in 64 bits.
    const std::int64_t natural =
        12 * (static_cast<std::int64_t>(octave_) + 1) + letter_semitone(letter_);
    auto base = Rational::from_integer(natural);
    if (!base) {
        return core::fail(std::move(base).error());
    }
    return base->add(alteration_);
}

Result<SpelledInterval> SpelledInterval::negated() const noexcept {
    if (steps_ == std::numeric_limits<std::int64_t>::min()) {
        return core::fail(detail::overflow("spelled_interval.negated"));
    }
    return SpelledInterval(-steps_, semitones_.negated());
}

Result<SpelledPitch> transpose(SpelledPitch pitch, SpelledInterval interval) noexcept {
    const std::int64_t from_step = pitch.step();
    std::int64_t to_step = 0;
    if (!detail::checked_add(from_step, interval.steps(), to_step)) {
        return core::fail(detail::overflow("transpose"));
    }
    const std::int64_t octave = floor_div(to_step, 7);
    const std::int64_t letter_index = to_step - 7 * octave;
    if (octave < std::numeric_limits<std::int32_t>::min() ||
        octave > std::numeric_limits<std::int32_t>::max() - 1) {
        return core::fail(detail::overflow("transpose"));
    }
    const auto letter = static_cast<Letter>(letter_index);
    auto from_semitone = pitch.semitone();
    if (!from_semitone) {
        return core::fail(std::move(from_semitone).error());
    }
    auto target = from_semitone->add(interval.semitones());
    if (!target) {
        return core::fail(std::move(target).error());
    }
    auto natural = Rational::from_integer(12 * (octave + 1) + letter_semitone(letter));
    if (!natural) {
        return core::fail(std::move(natural).error());
    }
    auto alteration = target->subtract(*natural);
    if (!alteration) {
        return core::fail(std::move(alteration).error());
    }
    return SpelledPitch::make(letter, *alteration, static_cast<std::int32_t>(octave));
}

Result<SpelledInterval> interval_between(SpelledPitch from, SpelledPitch to) noexcept {
    // Steps are at most 7 x 2^31 + 6 in magnitude, so the difference fits.
    const std::int64_t steps = to.step() - from.step();
    auto a = from.semitone();
    if (!a) {
        return core::fail(std::move(a).error());
    }
    auto b = to.semitone();
    if (!b) {
        return core::fail(std::move(b).error());
    }
    auto semitones = b->subtract(*a);
    if (!semitones) {
        return core::fail(std::move(semitones).error());
    }
    return SpelledInterval::make(steps, *semitones);
}

} // namespace jubelle::model
