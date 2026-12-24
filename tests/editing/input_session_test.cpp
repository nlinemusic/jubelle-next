// Scripted note-input sessions (T-M02-03): sequences of key presses, run as
// commands through the pipeline, produce the expected music in several
// meters, with chords, ties, tuplets, grace notes and voices
// (SPEC-021-R-221 families of section 7).
#include "input_support.h"

#include <catch2/catch_test_macros.hpp>

using namespace itest;

namespace {

std::string after(Doc& d, const std::string& script, int expect_refused = 0, std::size_t staff = 0, std::int64_t voice = 1,
                  std::map<std::string, std::string> prefs = {}) {
    Session s(d.score);
    s.prefs = std::move(prefs);
    const int refused = s.script(script);
    INFO(script);
    CHECK(refused == expect_refused);
    const Score out = s.score();
    must_be_valid(out);
    return music(d, out, staff, voice);
}

} // namespace

TEST_CASE("SPEC-021-R-029 step-time overwrite entry in 4/4") {
    Doc d = doc("4/4", 2);
    CHECK(after(d, "start d4 C D E F") == "4C5 4D5 4E5 4F5 | R");
    // Barline crossing: the half on beat 4 is split and tied (R-029 item 4).
    CHECK(after(d, "start d2. C d2 D") == "2.C5 4D5~ | 4D5 4r 2r");
    // A rest is split without ties.
    CHECK(after(d, "start d2. C d2 r E") == "2.C5 4r | 4r 2E5 4r");
    // Eighths and dotted values.
    CHECK(after(d, "start d8 C D E F d4. G d8 A") == "8C5 8D5 8E5 8F5 4.G5 8A5 | R");
}

TEST_CASE("SPEC-021-R-029 partial overwrite leaves rests, never a partial note") {
    Doc d = doc("4/4", 1);
    // A whole note overwritten on beat 1 by a quarter: its remainder becomes rests.
    CHECK(after(d, "start d1 C < d4 D") == "4D5 4r 2r");
    // Overwriting the attack of a half leaves its remainder as rests.
    CHECK(after(d, "start d2 C D < < > d8 E") == "2C5 8E5 8r 4r");
}

TEST_CASE("SPEC-021-R-029 item 5 end of the flow: shortened and reported") {
    Doc d = doc("4/4", 1);
    Session s(d.score);
    CHECK(s.script("start d2. C d2 D") == 0);
    CHECK(music(d, s.score()) == "2.C5 4D5");
    CHECK(std::find(s.messages.begin(), s.messages.end(), "input-shortened-to-fit-last-bar") != s.messages.end());
    // At the very end: refused, nothing changes.
    const std::string before = Harness::dump_of(s.score());
    CHECK_FALSE(s.key("E"));
    CHECK(s.last_failure.reason == Reason::no_target);
    CHECK(Harness::dump_of(s.score()) == before);
}

TEST_CASE("SPEC-021-R-060 appendBarsAtEnd always appends bars") {
    Doc d = doc("4/4", 1);
    CHECK(after(d, "start d2. C d2 D", 0, 0, 1, {{"appendBarsAtEnd", "always"}}) == "2.C5 4D5~ | 4D5 4r 2r");
}

TEST_CASE("SPEC-021-R-029 entry in 3/4, 6/8, 2/2 and 5/4") {
    {
        Doc d = doc("3/4", 2);
        CHECK(after(d, "start d4 C d2 D d2. E") == "4C5 2D5 | 2.E5");
    }
    {
        Doc d = doc("6/8", 2);
        CHECK(after(d, "start d8 C D E d4. F") == "8C5 8D5 8E5 4.F5 | R");
        CHECK(after(d, "start d4. C d2. D") == "4.C5 4.D5~ | 4.D5 4.r");
    }
    {
        Doc d = doc("2/2", 1);
        CHECK(after(d, "start d2 C r") == "2C5 2r");
    }
    {
        Doc d = doc("5/4", 1);
        CHECK(after(d, "start d4 C D E F G") == "4C5 4D5 4E5 4F5 4G5");
    }
}

TEST_CASE("SPEC-021-R-033 letter octave: nearest within three steps; middle line with no reference") {
    Doc d = doc("4/4", 2);
    // From the treble middle line B4: C -> C5; then B: four steps up or three
    // down -> B4; A -> A4; E from A4: three down -> E4.
    CHECK(after(d, "start d4 C B A E") == "4C5 4B4 4A4 4E4 | R");
    // R-033's own examples: reference E4, typed B -> B3; typed A -> A4.
    CHECK(in::octave_for(Letter::B, pitch("E4")) == 3);
    CHECK(in::octave_for(Letter::A, pitch("E4")) == 4);
    CHECK(in::octave_for(Letter::E, pitch("E4")) == 4);
}

TEST_CASE("SPEC-021-R-033 key signature alteration; R-035 pending accidental") {
    Doc d = doc("4/4", 1);
    set_key(d, 2); // D major: F# and C#
    CHECK(after(d, "start d4 F C n F b B") == "4F#4 4C#4 4F4 4Bb4");
}

TEST_CASE("SPEC-021-R-035 accidentalTarget last changes the last entered note") {
    Doc d = doc("4/4", 1);
    CHECK(after(d, "start d4 C # D b E", 0, 0, 1, {{"accidentalTarget", "last"}}) == "4C#5 4Db5 4E5 4r");
}

TEST_CASE("SPEC-021-R-036 chromatic steps: sharps up, flats down; R-037 diatonic steps") {
    Doc d = doc("4/4", 1);
    CHECK(after(d, "start d4 C s+ D s- E s+ G a+") == "4C#5 4Db5 4F5 4A5");
}

TEST_CASE("SPEC-021-R-034 octave up and down of the last entered note") {
    Doc d = doc("4/4", 1);
    CHECK(after(d, "start d4 C o+ D o- o-") == "4C6 4D4 2r");
}

TEST_CASE("SPEC-021-R-039 R-040 R-041 chords by letter and interval") {
    Doc d = doc("4/4", 1);
    CHECK(after(d, "start d2 C +E +G i3 D i-3") == "2C5,E5,G5,B5 2D6,B5");
    // R-041: the same spelled pitch again does nothing.
    Session s(d.score);
    CHECK(s.script("start d2 C +C") == 0);
    CHECK(music(d, s.score()) == "2C5 2r");
    CHECK(std::find(s.messages.begin(), s.messages.end(), "input-already-in-chord") != s.messages.end());
}

TEST_CASE("SPEC-021-R-043 R-044 voices: entry in voice 2 leaves voice 1") {
    Doc d = doc("4/4", 1);
    Session s(d.score);
    CHECK(s.script("start d4 C D E F") == 0);
    CHECK(s.script("< < < < v2 d2 A G") == 0);
    CHECK(music(d, s.score(), 0, 1) == "4C5 4D5 4E5 4F5");
    CHECK(music(d, s.score(), 0, 2) == "2A5 2G5"); // reference: the last entered F5
    must_be_valid(s.score());
}

TEST_CASE("SPEC-021-R-029 item 6 a new voice is filled with rests (or spaces)") {
    Doc d = doc("4/4", 1);
    CHECK(after(d, "start v2 > > d4 C", 0, 0, 2) == "2r 4C5 4r");
    CHECK(after(d, "start v2 > > d4 C", 0, 0, 2, {{"secondaryVoiceFill", "spaces"}}) == "2s 4C5 4s");
}

TEST_CASE("SPEC-021-R-045 tie extends in input; R-046 pending tie") {
    Doc d = doc("4/4", 2);
    CHECK(after(d, "start d2 C t") == "2C5~ 2C5 | R");
    CHECK(after(d, "start d2. C ~ d2 C") == "2.C5~ 4C5~ | 4C5 4r 2r");
    // Tie with no next note and tieExtendsInInput off: refused.
    CHECK(after(d, "start d2 C t", 1, 0, 1, {{"tieExtendsInInput", "off"}}) == "2C5 2r | R");
}

TEST_CASE("SPEC-021-R-050 R-051 tuplets entered at the caret") {
    Doc d = doc("4/4", 1);
    // A triplet of eighths on beat 1 (a quarter divided 3:2), filled.
    CHECK(after(d, "start d4 3:2 C D E d4 F d2 G") == "3:2[8C5 8D5 8E5] 4F5 2G5");
    // A value longer than the space left is shortened to fit (R-051).
    Session s(d.score);
    CHECK(s.script("start d4 3:2 C D d4 E") == 0);
    CHECK(music(d, s.score()) == "3:2[8C5 8D5 8E5] 4r 2r");
    CHECK(std::find(s.messages.begin(), s.messages.end(), "input-shortened-to-fit-tuplet") != s.messages.end());
    CHECK(s.data().tuplets.empty()); // the caret left the tuplet
}

TEST_CASE("SPEC-021-R-050 tuplet unit must be a notated value") {
    Doc d = doc("4/4", 1);
    Session s(d.score);
    CHECK(s.script("start d4") == 0);
    CHECK_FALSE(s.key("3:5"));
    CHECK(s.last_failure.reason == Reason::not_notatable);
}

TEST_CASE("SPEC-021-R-050 nested tuplets") {
    Doc d = doc("4/4", 1);
    CHECK(after(d, "start d2 3:2 3:2 C D E F G") == "3:2[3:2[8C5 8D5 8E5] 8F5 8G5 4r] 2r");
}

TEST_CASE("SPEC-021-R-054 grace notes in grace mode, before the event at the caret") {
    Doc d = doc("4/4", 1);
    CHECK(after(d, "start d4 C D < g16 E F g- ") == "4C5 g(16E5 16F5)4D5 2r");
    // At the end of a bar with no following event: after the last event.
    Doc d2 = doc("4/4", 1);
    CHECK(after(d2, "start d1 C g8 D") == "1C5a(8D5)");
}

TEST_CASE("SPEC-021-R-056 MIDI step-time: held keys form one chord") {
    Doc d = doc("4/4", 1);
    CHECK(after(d, "start d2 m60 m64 m67 m64. m60. m67. m61 m61.") == "2C4,E4,G4 2C#4");
    Doc d2 = doc("4/4", 1);
    set_key(d2, -3); // E-flat major: degrees spelled in the key
    CHECK(after(d2, "start d4 k63 k66 k68 k64") == "4Eb4 4Gb4 4Ab4 4E4");
}

TEST_CASE("SPEC-021-R-061 rests are explicit; R-065 silent bars are bar rests") {
    // R-075 item 1: a run of rests holding an implicit one is rewritten,
    // so two entered quarters next to the implicit remainder become a half.
    Doc d = doc("4/4", 2);
    CHECK(after(d, "start d4 r r C") == "2r 4C5 4r | R");
    CHECK(after(d, "start d1 r") == "R | R");
}

TEST_CASE("SPEC-021-R-062 R-066 repitch keeps rhythm and IDs") {
    Doc d = doc("4/4", 1);
    Session s(d.score);
    CHECK(s.script("start d4 C d2 D d4 r") == 0);
    const Score before = s.score();
    CHECK(s.script("<< rep E +G") == 0); // chord onto the quarter, then +G adds
    CHECK(s.script("F") == 0);
    CHECK(music(d, s.score()) == "4E5,G5 2F5 4r");
    CHECK_FALSE(s.key("A")); // no more notes: refused (R-066)
    // Event IDs are unchanged.
    const auto items_before = before.children(before.children(cell_of(d, before, 0, 0), Slot::cell_voices).front(), Slot::voice_items);
    const Score now = s.score();
    const auto items_now = now.children(now.children(cell_of(d, now, 0, 0), Slot::cell_voices).front(), Slot::voice_items);
    CHECK(std::vector<Id>(items_before.begin(), items_before.end()) == std::vector<Id>(items_now.begin(), items_now.end()));
}

TEST_CASE("SPEC-021-R-032 insert mode pushes the voice later and appends bars") {
    Doc d = doc("4/4", 1);
    Session s(d.score);
    CHECK(s.script("start d4 C D E F") == 0);
    CHECK(s.script("< < < ins G") == 0);
    CHECK(music(d, s.score()) == "4C5 4G5 4D5 4E5 | 4F5 4r 2r");
    must_be_valid(s.score());
}

TEST_CASE("SPEC-021-R-063 percussion entry by letters, default voices, chords") {
    Doc d = doc("4/4", 1);
    make_percussion(d);
    Session s(d.score);
    CHECK(s.script("start d4 pS pH") == 0);
    CHECK(music(d, s.score(), 0, 1) == "4x 4x 2r");
    CHECK(s.script("<< pF") == 0); // the kick goes to voice 2
    CHECK(music(d, s.score(), 0, 2) == "4x 4r 2r");
    CHECK_FALSE(s.key("C")); // pitched entry refused on a percussion staff
}

TEST_CASE("SPEC-021-R-009 transposed view: typed letters are written pitch") {
    Doc d = doc("4/4", 1);
    set_transposition(d, -1, -2); // B-flat instrument
    Session s(d.score);
    CHECK(s.cmd("input.start", {{"concertView", "off"}}));
    CHECK(s.script("d4 D") == 0);
    // Written D5 sounds C5.
    CHECK(music(d, s.score()) == "4C5 4r 2r");
}

TEST_CASE("SPEC-021-R-029 sessions in 12/8, 9/8 and 2+2+3/8 with ties and voices") {
    {
        Doc d = doc("12/8", 1);
        CHECK(after(d, "start d4. C D d8 E F G d4. A") == "4.C5 4.D5 8E5 8F5 8G5 4.A5");
    }
    {
        Doc d = doc("9/8", 2);
        CHECK(after(d, "start d4. C d2. D") == "4.C5 2.D5 | R");
        CHECK(after(d, "start d4. C D d2. E") == "4.C5 4.D5 4.E5~ | 4.E5 4.r 4.r");
    }
    {
        Doc d = doc("2+2+3/8", 1);
        CHECK(after(d, "start d4 C D d4. E") == "4C5 4D5 4.E5");
    }
    {
        Doc d = doc("3/4", 1);
        Session s(d.score);
        CHECK(s.script("start d2. C << v2 d4 E E E") == 0);
        CHECK(music(d, s.score(), 0, 1) == "2.C5");
        CHECK(music(d, s.score(), 0, 2) == "4E5 4E5 4E5");
    }
}

TEST_CASE("SPEC-021-R-050 a triplet in 6/8 and a quintuplet in 2/4") {
    {
        Doc d = doc("6/8", 1);
        CHECK(after(d, "start d4. 2:3 C D d4. E") == "2:3[8C5 8D5] 4.E5");
    }
    {
        Doc d = doc("2/4", 1);
        CHECK(after(d, "start d4 5:4 C D E F G d4 A") == "5:4[16C5 16D5 16E5 16F5 16G5] 4A5");
    }
}

TEST_CASE("SPEC-021-R-060 autoAdvanceAfterChordAdd moves on after an added note") {
    Doc d = doc("4/4", 1);
    // The caret back on the chord, then a note added: on, the caret moves
    // past the chord; off, it stays on it (the next letter overwrites it).
    CHECK(after(d, "start d4 C < +E G", 0, 0, 1, {{"autoAdvanceAfterChordAdd", "on"}}) == "4C5,E5 4G5 2r");
    CHECK(after(d, "start d4 C < +E G") == "4G5 4r 2r");
    CHECK(after(d, "start d4 C +E G") == "4C5,E5 4G5 2r");
}

TEST_CASE("SPEC-021-R-032 R-061 a rest entered in insert mode") {
    Doc d = doc("4/4", 1);
    Session s(d.score);
    CHECK(s.script("start d4 C D E F << ins r") == 0);
    CHECK(music(d, s.score()) == "4r 4C5 4D5 4E5 | 4F5 4r 2r");
}
