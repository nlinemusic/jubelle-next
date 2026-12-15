// jubelle_model: spelled pitches and spelled intervals (SPEC-001 section 5.1,
// SPEC-001-R-003, R-004) and per-element colour (R-005).
//
// A spelled pitch keeps its letter, so that e.g. C sharp 4 and D flat 4 are
// different values with the same semitone pitch. Alterations are exact
// rationals of a semitone (quarter tones are 1/2), never floating point
// (SPEC-001-R-001, P2). Every arithmetic step is checked (SPEC-001-R-002).
#pragma once

#include "jubelle/core/rational.h"
#include "jubelle/core/result.h"

#include <cstdint>

namespace jubelle::model {

// The seven letter names, in diatonic order from C (SPEC-001-R-003).
enum class Letter : std::uint8_t { C, D, E, F, G, A, B };

// The semitone of a letter above C in the same octave: 0, 2, 4, 5, 7, 9, 11.
std::int64_t letter_semitone(Letter letter) noexcept;

// A spelled pitch: letter, alteration in semitones (-3 to +3; 0 natural,
// +-1 sharp or flat, +-1/2 quarter tones, other fractions for microtonal
// systems) and octave in scientific pitch notation (C4 = middle C)
// (SPEC-001-R-003).
//
// The range of stored concert pitches (C-1 to G9, SPEC-001-INV-025) is an
// invariant of the document, checked by the validator, not by this type, so
// that intermediate values (e.g. during transposition) may lie outside it.
class SpelledPitch {
public:
    static constexpr std::int64_t max_alteration = 3;

    // Middle C.
    constexpr SpelledPitch() noexcept = default;

    // An alteration outside [-3, +3] is model.E-PRECONDITION.
    [[nodiscard]] static core::Result<SpelledPitch> make(Letter letter, core::Rational alteration,
                                                         std::int32_t octave) noexcept;

    constexpr Letter letter() const noexcept { return letter_; }
    constexpr core::Rational alteration() const noexcept { return alteration_; }
    constexpr std::int32_t octave() const noexcept { return octave_; }

    // The diatonic step count from C0: 7 x octave + the letter's index
    // (SPEC-001-R-003 "pitch class step"). Never overflows.
    std::int64_t step() const noexcept;

    // 12 x (octave + 1) + letter semitone + alteration: the MIDI-compatible
    // semitone pitch, fractional for microtones (SPEC-001-R-003).
    // model.E-OVERFLOW if the exact sum cannot be represented.
    [[nodiscard]] core::Result<core::Rational> semitone() const noexcept;

    friend constexpr bool operator==(SpelledPitch, SpelledPitch) noexcept = default;

private:
    constexpr SpelledPitch(Letter letter, core::Rational alteration, std::int32_t octave) noexcept
        : letter_(letter), alteration_(alteration), octave_(octave) {}
    Letter letter_ = Letter::C;
    core::Rational alteration_{};
    std::int32_t octave_ = 4;
};

// A spelled interval: a signed diatonic step count and a signed chromatic
// semitone count, so that e.g. a major ninth (+8 steps, +14 semitones) and a
// diminished tenth (+9 steps, +14 semitones) are distinct (SPEC-001-R-004).
class SpelledInterval {
public:
    // The unison (0 steps, 0 semitones).
    constexpr SpelledInterval() noexcept = default;
    static constexpr SpelledInterval make(std::int64_t steps, core::Rational semitones) noexcept {
        return SpelledInterval(steps, semitones);
    }

    constexpr std::int64_t steps() const noexcept { return steps_; }
    constexpr core::Rational semitones() const noexcept { return semitones_; }

    // The inverse direction (e.g. down a major second from up a major
    // second). model.E-OVERFLOW only for the most negative step count.
    [[nodiscard]] core::Result<SpelledInterval> negated() const noexcept;

    friend constexpr bool operator==(SpelledInterval, SpelledInterval) noexcept = default;

private:
    constexpr SpelledInterval(std::int64_t steps, core::Rational semitones) noexcept
        : steps_(steps), semitones_(semitones) {}
    std::int64_t steps_ = 0;
    core::Rational semitones_{};
};

// Transposes a spelled pitch by a spelled interval, exactly and
// deterministically (SPEC-001-R-004): the letter and octave move by the
// interval's steps, and the alteration is whatever makes the semitone pitch
// move by exactly the interval's semitones.
// Errors: model.E-OVERFLOW if a step, octave or semitone value cannot be
// represented; model.E-PRECONDITION if the resulting alteration lies outside
// [-3, +3] (e.g. a triple flat transposed down an augmented interval).
// [confirm] SPEC-001-R-003/R-004: the specification does not say what a
// transposition whose spelling needs more than three sharps or flats yields;
// this reports it instead of respelling silently.
[[nodiscard]] core::Result<SpelledPitch> transpose(SpelledPitch pitch,
                                                   SpelledInterval interval) noexcept;

// The spelled interval from `from` to `to` (so transpose(from, result) == to).
[[nodiscard]] core::Result<SpelledInterval> interval_between(SpelledPitch from,
                                                             SpelledPitch to) noexcept;

// sRGB colour with alpha, 8 bits per channel (SPEC-001-R-005). An element
// stores std::optional<Colour>; absence means "style default".
// [confirm] SPEC-001-R-005: the bit depth per channel is not specified; 8 bits
// per channel is assumed.
struct Colour {
    std::uint8_t red = 0;
    std::uint8_t green = 0;
    std::uint8_t blue = 0;
    std::uint8_t alpha = 255;
    friend constexpr bool operator==(Colour, Colour) noexcept = default;
};

} // namespace jubelle::model
