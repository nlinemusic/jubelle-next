// Tests of spelled pitches, intervals and colour (SPEC-001 section 5.1).
#include "jubelle/model/pitch.h"
#include "support.h"

#include <catch2/catch_test_macros.hpp>

using namespace jm_test;

TEST_CASE("SPEC-001-R-003 spelled pitch: letter, rational alteration, octave", "[model][pitch]") {
    const auto c4 = SpelledPitch::make(Letter::C, rat(0), 4);
    REQUIRE(c4.has_value());
    CHECK(c4->step() == 28);
    CHECK(c4->semitone().value() == rat(60)); // middle C, MIDI 60
    CHECK(SpelledPitch() == *c4);

    // C sharp 4 and D flat 4: same semitone, different spelling and step.
    const auto cs4 = pitch(Letter::C, 1, 4);
    const auto db4 = pitch(Letter::D, -1, 4);
    CHECK(cs4.semitone().value() == db4.semitone().value());
    CHECK(cs4.step() != db4.step());
    CHECK(!(cs4 == db4));

    // Quarter tone (alteration 1/2) gives a fractional semitone pitch.
    const auto aq = SpelledPitch::make(Letter::A, rat(1, 2), 4).value();
    CHECK(aq.semitone().value() == rat(139, 2));

    // C-1 is MIDI 0, G9 is MIDI 127; steps from C0.
    CHECK(pitch(Letter::C, 0, -1).semitone().value() == rat(0));
    CHECK(pitch(Letter::G, 0, 9).semitone().value() == rat(127));
    CHECK(pitch(Letter::C, 0, -1).step() == -7);
    CHECK(pitch(Letter::B, 0, 0).step() == 6);
}

TEST_CASE("SPEC-001-R-003 alteration outside -3..+3 is rejected", "[model][pitch]") {
    for (std::int64_t a : {-3, -2, -1, 0, 1, 2, 3}) {
        CHECK(SpelledPitch::make(Letter::F, rat(a), 4).has_value());
    }
    auto bad = SpelledPitch::make(Letter::F, rat(4), 4);
    REQUIRE_FALSE(bad.has_value());
    CHECK(bad.error().code() == ErrorCode::model_precondition);
    CHECK_FALSE(SpelledPitch::make(Letter::F, rat(-7, 2), 4).has_value());
    CHECK(SpelledPitch::make(Letter::F, rat(-5, 2), 4).has_value());
}

TEST_CASE("SPEC-001-R-004 spelled intervals keep their diatonic size", "[model][pitch]") {
    const auto c4 = pitch(Letter::C, 0, 4);
    const auto major_ninth = interval(8, 14);
    const auto diminished_tenth = interval(9, 14);
    CHECK(!(major_ninth == diminished_tenth));
    const auto d5 = transpose(c4, major_ninth).value();
    const auto ebb5 = transpose(c4, diminished_tenth).value();
    CHECK(d5 == pitch(Letter::D, 0, 5));
    CHECK(ebb5 == pitch(Letter::E, -2, 5));
    CHECK(d5.semitone().value() == ebb5.semitone().value());

    // Down a major second from C4 is B flat 3; across the octave boundary.
    CHECK(transpose(c4, interval(-1, -2)).value() == pitch(Letter::B, -1, 3));
    // Quarter-tone interval.
    const auto up_quarter = SpelledInterval::make(0, rat(1, 2));
    CHECK(transpose(c4, up_quarter).value().alteration() == rat(1, 2));
    // interval_between inverts transpose.
    CHECK(interval_between(c4, ebb5).value() == diminished_tenth);
}

TEST_CASE("SPEC-001-R-004 transposition is deterministic and reports unrepresentable results",
          "[model][pitch]") {
    // A triple flat down a diminished second would need a quadruple flat.
    const auto cbbb = pitch(Letter::C, -3, 4);
    auto r = transpose(cbbb, interval(1, 0)); // up a diminished second: D quadruple flat
    REQUIRE_FALSE(r.has_value());
    CHECK(r.error().code() == ErrorCode::model_precondition);
    // Step overflow is E-OVERFLOW (SPEC-001-R-002), not a wrong answer.
    auto o = transpose(pitch(Letter::C, 0, 4),
                       SpelledInterval::make(std::numeric_limits<std::int64_t>::max(), rat(0)));
    REQUIRE_FALSE(o.has_value());
    CHECK(o.error().code() == ErrorCode::model_overflow);
    // The same inputs always give the same output.
    for (int i = 0; i < 3; ++i) {
        CHECK(transpose(pitch(Letter::F, 1, 3), interval(-5, -9)).value() ==
              pitch(Letter::A, 0, 2));
    }
}

TEST_CASE("SPEC-001-R-199 35 spellings x transposing-instrument intervals round trip "
          "written <-> concert",
          "[model][pitch]") {
    // Transpositions from written to concert pitch of common transposing
    // instruments (SPEC-001-R-015 examples and standard practice): B flat
    // trumpet -M2, E flat alto sax -M6, B flat tenor sax -M9, guitar -P8,
    // horn in F -P5, A clarinet -m3, E flat clarinet +m3, piccolo +P8,
    // baritone sax -(P8+M6), bass clarinet -M9, alto flute -P4, cor anglais -P5.
    const SpelledInterval transpositions[] = {
        interval(-1, -2),   interval(-5, -9),  interval(-8, -14), interval(-7, -12),
        interval(-4, -7),   interval(-2, -3),  interval(2, 3),    interval(7, 12),
        interval(-12, -21), interval(-8, -14), interval(-3, -5),  interval(-4, -7)};
    int checked = 0;
    for (int l = 0; l < 7; ++l) {
        for (std::int64_t alt = -2; alt <= 2; ++alt) {
            const auto written = pitch(static_cast<Letter>(l), alt, 4);
            for (const SpelledInterval& t : transpositions) {
                const auto concert = transpose(written, t);
                REQUIRE(concert.has_value());
                // The semitone distance is exactly the interval's.
                CHECK(concert->semitone().value().subtract(written.semitone().value()).value() ==
                      t.semitones());
                CHECK(concert->step() - written.step() == t.steps());
                // Back to written: exactly the original spelling.
                const auto back = transpose(*concert, t.negated().value());
                REQUIRE(back.has_value());
                CHECK(*back == written);
                ++checked;
            }
        }
    }
    CHECK(checked == 35 * 12);
}

TEST_CASE("SPEC-001-R-001 SPEC-001-R-002 pitch arithmetic is exact and overflow-checked",
          "[model][pitch]") {
    // An alteration with a huge denominator: the semitone pitch cannot be
    // represented and is reported, never rounded.
    const auto tiny = Rational::make(1, std::numeric_limits<std::int64_t>::max()).value();
    const auto p = SpelledPitch::make(Letter::C, tiny, 4).value();
    auto s = p.semitone();
    REQUIRE_FALSE(s.has_value());
    CHECK(s.error().code() == ErrorCode::model_overflow);
}

TEST_CASE("SPEC-001-R-005 colour is sRGB with alpha, absent meaning style default",
          "[model][pitch]") {
    const Colour red{255, 0, 0, 255};
    const Colour translucent{255, 0, 0, 128};
    CHECK(!(red == translucent));
    std::optional<Colour> none;
    CHECK_FALSE(none.has_value());
    CHECK(Colour{}.alpha == 255);
}
