#include "jubelle/model/pitch.h"

#include <catch2/catch_test_macros.hpp>

using jubelle::core::Rational;
using jubelle::model::PitchLetter;
using jubelle::model::SpelledInterval;
using jubelle::model::SpelledPitch;

namespace {
Rational r(std::int64_t n, std::int64_t d = 1) {
    return Rational::make(n, d).value();
}
}

TEST_CASE("SPEC-001-R-003 spelled pitches preserve letter, alteration and octave",
          "[model][pitch]") {
    const auto c4 = SpelledPitch::make(PitchLetter::C, r(0), 4);
    const auto eb4 = SpelledPitch::make(PitchLetter::E, r(-1), 4);
    const auto quarter_sharp = SpelledPitch::make(PitchLetter::F, r(1, 2), 4);
    REQUIRE(c4);
    REQUIRE(eb4);
    REQUIRE(quarter_sharp);
    CHECK(c4->pitch_class_step() == 28);
    CHECK(c4->semitone_pitch().value() == r(60));
    CHECK(eb4->semitone_pitch().value() == r(63));
    CHECK(quarter_sharp->semitone_pitch().value() == r(65, 2));
    CHECK(SpelledPitch::make(PitchLetter::C, r(0), -1)->semitone_pitch().value() == r(0));
    CHECK(SpelledPitch::make(PitchLetter::G, r(0), 9)->semitone_pitch().value() == r(127));
}

TEST_CASE("SPEC-001-R-003 pitch spelling rejects invalid letters, range and alterations",
          "[model][pitch][errors]") {
    CHECK_FALSE(SpelledPitch::make(static_cast<PitchLetter>(255), r(0), 4));
    CHECK_FALSE(SpelledPitch::make(PitchLetter::C, r(7, 2), 4));
    CHECK_FALSE(SpelledPitch::make(PitchLetter::C, r(0), -2));
    CHECK_FALSE(SpelledPitch::make(PitchLetter::A, r(0), 9));
    CHECK_FALSE(SpelledPitch::make(PitchLetter::G, r(1), 9));
}

TEST_CASE("SPEC-001-R-004 spelled intervals retain diatonic and chromatic components",
          "[model][pitch]") {
    const auto major_ninth = SpelledInterval::make(8, r(14));
    const auto diminished_tenth = SpelledInterval::make(9, r(14));
    REQUIRE(major_ninth);
    REQUIRE(diminished_tenth);
    CHECK(major_ninth->diatonic_steps() == 8);
    CHECK(major_ninth->semitones() == r(14));
    CHECK(diminished_tenth->diatonic_steps() == 9);
    CHECK(*major_ninth != *diminished_tenth);
}

TEST_CASE("SPEC-001-R-005 colour stores sRGB channels and alpha",
          "[model][colour]") {
    const jubelle::model::Colour opaque_blue{0, 0, 255, 255};
    const jubelle::model::Colour translucent_red{255, 0, 0, 128};
    CHECK(opaque_blue.red == 0);
    CHECK(opaque_blue.blue == 255);
    CHECK(translucent_red.alpha == 128);
    CHECK(opaque_blue != translucent_red);
}

TEST_CASE("SPEC-001-R-004 transposition preserves exact enharmonic spelling", "[model][pitch]") {
    const auto c4 = SpelledPitch::make(PitchLetter::C, r(0), 4);
    const auto major_ninth = SpelledInterval::make(8, r(14));
    const auto diminished_tenth = SpelledInterval::make(9, r(14));
    REQUIRE(c4); REQUIRE(major_ninth); REQUIRE(diminished_tenth);
    const auto d5 = transpose(*c4, *major_ninth);
    const auto e5_flat_flat = transpose(*c4, *diminished_tenth);
    REQUIRE(d5); REQUIRE(e5_flat_flat);
    CHECK(d5->letter() == PitchLetter::D);
    CHECK(d5->octave() == 5);
    CHECK(d5->alteration() == r(0));
    CHECK(e5_flat_flat->letter() == PitchLetter::E);
    CHECK(e5_flat_flat->octave() == 5);
    CHECK(e5_flat_flat->alteration() == r(-2));
    CHECK(d5->semitone_pitch().value() == e5_flat_flat->semitone_pitch().value());
}


TEST_CASE("SPEC-001-R-003 and R-004 default pitch values are valid neutral values", "[model][pitch]") {
    const SpelledPitch pitch{};
    const auto semitones = pitch.semitone_pitch();
    REQUIRE(semitones);
    CHECK(semitones.value() == core::Rational::integer(60));
    const SpelledInterval interval{};
    CHECK(interval.diatonic_steps() == 0);
    CHECK(interval.semitones() == core::Rational{});
}
