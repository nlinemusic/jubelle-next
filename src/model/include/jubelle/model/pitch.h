// Foundational score-domain value types (SPEC-001-R-003, R-004, R-005).
#pragma once

#include "jubelle/core/rational.h"
#include "jubelle/core/result.h"

#include <cstdint>

namespace jubelle::model {

// Scientific pitch letter. The ordinal is the diatonic order C through B.
enum class PitchLetter : std::uint8_t { C, D, E, F, G, A, B };

// A concert-pitch spelling. Alteration is an exact rational number of
// semitones; octave uses scientific pitch notation (C4 is middle C).
class SpelledPitch final {
public:
    // C4 is the neutral default spelling used by default-constructed model values.
    constexpr SpelledPitch() noexcept = default;

    [[nodiscard]] static core::Result<SpelledPitch> make(
        PitchLetter letter, core::Rational alteration, std::int32_t octave) noexcept;

    constexpr PitchLetter letter() const noexcept { return letter_; }
    constexpr core::Rational alteration() const noexcept { return alteration_; }
    constexpr std::int32_t octave() const noexcept { return octave_; }

    // Diatonic step count from C0; C-1 is -7.
    constexpr std::int64_t pitch_class_step() const noexcept {
        return static_cast<std::int64_t>(octave_) * 7 +
               static_cast<std::uint8_t>(letter_);
    }

    // MIDI-compatible semitone pitch, possibly fractional.
    [[nodiscard]] core::Result<core::Rational> semitone_pitch() const noexcept;


    friend constexpr bool operator==(SpelledPitch, SpelledPitch) noexcept = default;

private:
    constexpr SpelledPitch(PitchLetter letter, core::Rational alteration,
                           std::int32_t octave) noexcept
        : letter_(letter), alteration_(alteration), octave_(octave) {}

    PitchLetter letter_ = PitchLetter::C;
    core::Rational alteration_{};
    std::int32_t octave_ = 4;
};

// A spelled interval preserves both diatonic and chromatic identity.
class SpelledInterval final {
public:
    // A zero-step, zero-semitone unison is the neutral default interval.
    constexpr SpelledInterval() noexcept = default;

    [[nodiscard]] static core::Result<SpelledInterval> make(
        std::int32_t diatonic_steps, core::Rational semitones) noexcept;

    constexpr std::int32_t diatonic_steps() const noexcept { return diatonic_steps_; }
    constexpr core::Rational semitones() const noexcept { return semitones_; }

    friend constexpr bool operator==(SpelledInterval, SpelledInterval) noexcept = default;

private:
    constexpr SpelledInterval(std::int32_t steps, core::Rational semitones) noexcept
        : diatonic_steps_(steps), semitones_(semitones) {}
    std::int32_t diatonic_steps_ = 0;
    core::Rational semitones_{};
};

// Transposes both spelling dimensions exactly: the diatonic component chooses
// the destination letter/octave, while the chromatic component determines
// its rational alteration.
[[nodiscard]] core::Result<SpelledPitch> transpose(
    SpelledPitch pitch, SpelledInterval interval) noexcept;

// Optional sRGB colour with alpha. No colour means the style default.
struct Colour final {
    std::uint8_t red = 0;
    std::uint8_t green = 0;
    std::uint8_t blue = 0;
    std::uint8_t alpha = 255;

    friend constexpr bool operator==(Colour, Colour) noexcept = default;
};

} // namespace jubelle::model
