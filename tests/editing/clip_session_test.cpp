// Scripted copy, cut and paste sessions (SPEC-021 section 10), T-M02-06:
// music moved across meters, voices and staves, with tuplets, ties across
// the fragment's edges, grace notes and markings, and the expected music
// after every step. Every committed step is checked for validity, the
// incremental validator, R-231 and exact undo and redo; at the end, undoing
// every step restores the document.
#include "clip_support.h"

#include <catch2/catch_test_macros.hpp>
#include <map>
#include <string>
#include <vector>

using namespace ctest;

#define STEP_OK(session, before)                               \
    do {                                                       \
        const std::string why_ = check_step(session, before); \
        INFO(why_);                                            \
        REQUIRE(why_.empty());                                 \
    } while (0)

namespace {

Selection span(const Doc& d, const Score& s, std::size_t b0, Rational o0, std::size_t b1, Rational o1, std::vector<std::size_t> staves = {0}) {
    return range(d, s, b0, o0, b1, o1, std::move(staves));
}
Selection at(const Doc& d, const Score& s, std::size_t bar, Rational offset = Rational(), std::size_t staff = 0) {
    return range(d, s, bar, offset, bar, offset.add(R(1, 32)).value(), {staff});
}

// Runs one step and checks it; returns the music of a staff and voice.
struct Script {
    ClipSession& s;
    const Doc& d;
    std::size_t steps = 0;
    void copy(const Selection& sel, const cl::Filter& f = cl::Filter::defaults()) {
        s.selection = sel;
        REQUIRE(s.copy(f));
    }
    void paste(const Selection& dest, std::map<std::string, std::string> params = {}, const char* id = "edit.paste") {
        s.selection = dest;
        const Score before = s.score();
        const bool ok = s.cmd(id, std::move(params));
        INFO("step " << steps << ": " << reason_id(s.last_failure.reason) << " " << static_cast<int>(s.last_failure.code));
        REQUIRE(ok);
        STEP_OK(s, before);
        ++steps;
    }
    void cut(const Selection& sel, std::map<std::string, std::string> params = {}) {
        s.selection = sel;
        const Score before = s.score();
        REQUIRE(s.cut(std::move(params)));
        STEP_OK(s, before);
        ++steps;
    }
    std::string m(std::size_t staff = 0, std::int64_t voice = 1) { return music(d, s.score(), staff, voice); }
};

} // namespace

TEST_CASE("SPEC-021-R-099 session: music moved between 6/8 and 3/4, across barlines and back") {
    Doc d = doc("6/8", 6, 1, Rational(), {{3, "3/4"}});
    fill(d, 0, 0, 1, "4.C4 8D4 8E4 8F4");
    fill(d, 0, 1, 1, "8G4 8A4 8G4 4.F4~");
    fill(d, 0, 2, 1, "2.F4");
    ClipSession s(d.score);
    const std::string original = Harness::dump_of(s.score());
    Script sc{s, d};
    // One 6/8 bar into a 3/4 bar: same length, values kept.
    sc.copy(span(d, s.score(), 0, Rational(), 1, Rational()));
    sc.paste(at(d, s.score(), 3));
    CHECK(sc.m() == "4.C4 8D4 8E4 8F4 | 8G4 8A4 8G4 4.F4~ | 2.F4 | 4.C4 8D4 8E4 8F4 | R | R");
    // Two 6/8 bars at beat 2 of a 3/4 bar: the tie leaving bar 2 is kept
    // inside the fragment; the dotted quarter crossing a barline is split.
    sc.copy(span(d, s.score(), 0, Rational(), 2, Rational()));
    sc.paste(at(d, s.score(), 4, R(1, 4)), {{"appendBars", "on"}});
    CHECK(sc.m() == "4.C4 8D4 8E4 8F4 | 8G4 8A4 8G4 4.F4~ | 2.F4 | 4.C4 8D4 8E4 8F4 | 4r 4.C4 8D4 | 8E4 8F4 8G4 8A4 8G4 8F4~ | 4F4 4r 4r");
    // A 3/4 bar back into a 6/8 bar: values kept; the overwritten F's tie
    // chain into bar 3 becomes rests (R-029).
    sc.copy(span(d, s.score(), 4, Rational(), 5, Rational()));
    sc.paste(at(d, s.score(), 1));
    CHECK(sc.m() == "4.C4 8D4 8E4 8F4 | 4r 4.C4 8D4 | R | 4.C4 8D4 8E4 8F4 | 4r 4.C4 8D4 | 8E4 8F4 8G4 8A4 8G4 8F4~ | 4F4 4r 4r");
    // Undo every step: the original document.
    for (std::size_t k = 0; k < sc.steps; ++k) REQUIRE(s.run->editor->undo());
    CHECK(Harness::dump_of(s.score()) == original);
}

TEST_CASE("SPEC-021-R-099 SPEC-021-R-100 session: two staves, two voices, tuplets and ties at the fragment's edges") {
    Doc d = doc("4/4", 6, 2);
    fill(d, 0, 0, 1, "3:2/4[ 4C5 4D5 4E5 ] 2F5~");
    fill(d, 0, 1, 1, "4F5 4E5 2D5");
    fill(d, 0, 0, 2, "2C4 2D4");
    fill(d, 1, 0, 1, "1C3~");
    fill(d, 1, 1, 1, "1C3");
    fill(d, 0, 3, 1, "1F5");
    ClipSession s(d.score);
    const std::string original = Harness::dump_of(s.score());
    Script sc{s, d};
    // Bar 1 of both staves: ties leave the fragment on both staves.
    sc.copy(span(d, s.score(), 0, Rational(), 1, Rational(), {0, 1}));
    // At bar 3: staff 1's F5 finds the F5 of bar 4 (re-tied); staff 2's C3 does not.
    sc.paste(at(d, s.score(), 2));
    CHECK(sc.m(0) == "3:2[4C5 4D5 4E5] 2F5~ | 4F5 4E5 2D5 | 3:2[4C5 4D5 4E5] 2F5~ | 1F5 | R | R");
    CHECK(sc.m(0, 2) == "2C4 2D4 | - | 2C4 2D4 | - | - | -");
    CHECK(sc.m(1) == "1C3~ | 1C3 | 1C3 | R | R | R");
    // Voice 2 only, mapped to voice 2 of staff 2.
    cl::Filter v2 = cl::Filter::defaults();
    v2.voices = {2};
    sc.copy(span(d, s.score(), 0, Rational(), 1, Rational()), v2);
    sc.paste(at(d, s.score(), 4, Rational(), 1));
    CHECK(sc.m(1, 2) == "- | - | - | - | 2C4 2D4 | -");
    CHECK(sc.m(1, 1) == "1C3~ | 1C3 | 1C3 | R | R | R");
    // The triplet cannot start on beat 4 (it would cross the barline).
    sc.copy(span(d, s.score(), 0, Rational(), 1, Rational()));
    s.selection = at(d, s.score(), 4, R(3, 4));
    CHECK_FALSE(s.cmd("edit.paste"));
    CHECK(s.last_failure.reason == Reason::tuplet_crosses_bar);
    // Cut bar 2 of staff 1 and paste it in bar 6.
    sc.cut(span(d, s.score(), 1, Rational(), 2, Rational()));
    CHECK(sc.m(0) == "3:2[4C5 4D5 4E5] 2F5 | R | 3:2[4C5 4D5 4E5] 2F5~ | 1F5 | R | R");
    sc.paste(at(d, s.score(), 5));
    CHECK(sc.m(0) == "3:2[4C5 4D5 4E5] 2F5 | R | 3:2[4C5 4D5 4E5] 2F5~ | 1F5 | R | 4F5 4E5 2D5");
    for (std::size_t k = 0; k < sc.steps; ++k) REQUIRE(s.run->editor->undo());
    CHECK(Harness::dump_of(s.score()) == original);
}

TEST_CASE("SPEC-021-R-099 SPEC-021-R-102 session: grace notes and markings in 2+2+3/8, paste special and repeat selection") {
    Doc d = doc("2+2+3/8", 6, 2);
    fill(d, 0, 0, 1, "4C5 4D5 4.E5");
    fill(d, 1, 0, 1, "4C4 4D4 4.E4");
    ClipSession s(d.score);
    REQUIRE(music(d, s.score(), 1) == "4C4 4D4 4.E4 | R | R | R | R | R");
    s.selection = single(item(d, s.score(), 0, 0, 0));
    REQUIRE(s.cmd("marking.add", {{"kind", "accent"}}));
    s.selection = single(item(d, s.score(), 0, 0, 2));
    REQUIRE(s.cmd("grace.add", {{"pitches", "F5"}, {"position", "before"}, {"value", "16"}}));
    s.selection = single(item(d, s.score(), 0, 0, 1));
    REQUIRE(s.cmd("marking.add", {{"kind", "staccato"}}));
    REQUIRE(music(d, s.score(), 1) == "4C4 4D4 4.E4 | R | R | R | R | R");
    const std::string original = Harness::dump_of(s.score());
    Script sc{s, d};
    // The whole bar with its markings and grace note.
    sc.copy(span(d, s.score(), 0, Rational(), 1, Rational()));
    sc.paste(at(d, s.score(), 1));
    CHECK(sc.m(0) == "4C5 4D5 g(16F5)4.E5 | 4C5 4D5 g(16F5)4.E5 | R | R | R | R");
    CHECK(sc.m(1) == "4C4 4D4 4.E4 | R | R | R | R | R");
    CHECK(s.score().find(item(d, s.score(), 0, 1, 0))->get<EventData>().attachments.size() == 1);
    // Markings only onto the lower staff's notes (the phrasing of a lead line).
    sc.paste(at(d, s.score(), 0, Rational(), 1), {{"categories", "articulations"}}, "edit.pasteSpecial");
    CHECK(sc.m(1) == "4C4 4D4 4.E4 | R | R | R | R | R");
    CHECK(s.score().find(item(d, s.score(), 1, 0, 0))->get<EventData>().attachments.size() == 1);
    CHECK(s.score().find(item(d, s.score(), 1, 0, 1))->get<EventData>().attachments.size() == 1);
    // Twice end to end, without the grace notes.
    sc.paste(at(d, s.score(), 2), {{"times", "2"}, {"categories", "notes,articulations"}}, "edit.pasteSpecial");
    CHECK(sc.m(0) == "4C5 4D5 g(16F5)4.E5 | 4C5 4D5 g(16F5)4.E5 | 4C5 4D5 4.E5 | 4C5 4D5 4.E5 | R | R");
    // Repeat selection of bar 4 into bar 5.
    s.selection = span(d, s.score(), 3, Rational(), 4, Rational());
    const Score before = s.score();
    REQUIRE(s.cmd("edit.repeatSelection"));
    STEP_OK(s, before);
    ++sc.steps;
    CHECK(sc.m(0) == "4C5 4D5 g(16F5)4.E5 | 4C5 4D5 g(16F5)4.E5 | 4C5 4D5 4.E5 | 4C5 4D5 4.E5 | 4C5 4D5 4.E5 | R");
    // Merge the upper line's pitches into the lower staff's chords.
    sc.copy(span(d, s.score(), 0, Rational(), 1, Rational()));
    sc.paste(at(d, s.score(), 0, Rational(), 1), {{"mode", "mergeChords"}}, "edit.pasteSpecial");
    CHECK(sc.m(1) == "4C4,C5 4D4,D5 4.E4,E5 | R | R | R | R | R");
    for (std::size_t k = 0; k < sc.steps; ++k) REQUIRE(s.run->editor->undo());
    CHECK(Harness::dump_of(s.score()) == original);
}
