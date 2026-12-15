#include "jubelle/model/pitch.h"

namespace jubelle::model {
namespace {

constexpr std::int32_t natural_semitones[] = {0, 2, 4, 5, 7, 9, 11};

core::Result<void> validate_pitch(PitchLetter letter, core::Rational alteration,
                                  std::int32_t octave) noexcept {
    const auto ordinal = static_cast<std::uint8_t>(letter);
    if (ordinal > static_cast<std::uint8_t>(PitchLetter::B) ||
        alteration < core::Rational::integer(-3) ||
        alteration > core::Rational::integer(3)) {
        auto error = core::Error(core::ErrorCode::model_precondition);
        error.add_context(core::ContextKind::operation, "pitch.make");
        return core::fail(std::move(error));
    }

    // The specified spelling range is C-1 through G9, inclusive.
    const std::int64_t step = static_cast<std::int64_t>(octave) * 7 + ordinal;
    constexpr std::int64_t lowest_step = -7; // C-1
    constexpr std::int64_t highest_step = 9 * 7 + 4; // G9
    if (step < lowest_step || step > highest_step) {
        auto error = core::Error(core::ErrorCode::model_precondition);
        error.add_context(core::ContextKind::operation, "pitch.make");
        return core::fail(std::move(error));
    }

    const auto base = core::Rational::integer(12 * (octave + 1) + natural_semitones[ordinal]);
    const auto total = base.add(alteration);
    if (!total) return core::fail(total.error());
    if (*total < core::Rational::integer(0) || *total > core::Rational::integer(127)) {
        auto error = core::Error(core::ErrorCode::model_precondition);
        error.add_context(core::ContextKind::operation, "pitch.make");
        return core::fail(std::move(error));
    }
    return {};
}

} // namespace

core::Result<SpelledPitch> SpelledPitch::make(PitchLetter letter,
                                               core::Rational alteration,
                                               std::int32_t octave) noexcept {
    const auto valid = validate_pitch(letter, alteration, octave);
    if (!valid) return core::fail(valid.error());
    return SpelledPitch(letter, alteration, octave);
}

core::Result<core::Rational> SpelledPitch::semitone_pitch() const noexcept {
    const auto ordinal = static_cast<std::uint8_t>(letter_);
    const auto base = core::Rational::integer(
        12 * (octave_ + 1) + natural_semitones[ordinal]);
    return base.add(alteration_);
}

core::Result<SpelledInterval> SpelledInterval::make(
    std::int32_t diatonic_steps, core::Rational semitones) noexcept {
    if (diatonic_steps < -max_diatonic_steps ||
        diatonic_steps > max_diatonic_steps) {
        auto error = core::Error(core::ErrorCode::model_precondition);
        error.add_context(core::ContextKind::operation, "interval.make");
        return core::fail(std::move(error));
    }
    return SpelledInterval(diatonic_steps, semitones);
}

} // namespace jubelle::model
