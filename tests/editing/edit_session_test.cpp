// Scripted editing sessions on existing music (T-M02-05): sequences of
// section 9 commands on selections, in several meters, through the
// pipeline, produce the expected music (SPEC-021-R-221 families of section
// 9). After every step the document is valid, the incremental validator
// agrees with the full one, and at the end undoing every step restores the
// original document exactly and redoing them restores the result.
#include "edit_support.h"

#include <catch2/catch_test_macros.hpp>

#include <functional>

using namespace etest;

namespace {

struct Step {
    std::function<Selection(const Doc&, const Score&)> select;
    std::string id;
    std::map<std::string, std::string> params;
    std::string expect;         // voice `voice` of staff 0 after the step (empty: not checked)
    std::int64_t voice = 1;
    std::map<std::string, std::string> prefs = {};
};

std::function<Selection(const Doc&, const Score&)> ev(std::size_t bar, std::size_t index, std::int64_t voice = 1) {
    return [=](const Doc& d, const Score& s) { return single(item(d, s, 0, bar, index, voice)); };
}
std::function<Selection(const Doc&, const Score&)> rg(std::size_t b0, Rational o0, std::size_t b1, Rational o1) {
    return [=](const Doc& d, const Score& s) { return range(d, s, b0, o0, b1, o1); };
}

void play(Doc& d, const std::vector<Step>& steps) {
    EditSession s(d.score);
    const std::string original = Harness::dump_of(s.score());
    std::size_t committed = 0;
    for (std::size_t i = 0; i < steps.size(); ++i) {
        const Step& st = steps[i];
        INFO("step " << i << " " << st.id);
        const Score before = s.score();
        s.selection = st.select(d, before);
        s.prefs = st.prefs;
        const auto node = s.run->editor->history().current();
        INFO(std::string(reason_id(s.last_failure.reason)));
        REQUIRE(s.cmd(st.id, st.params));
        const Score after = s.score();
        must_be_valid(after);
        if (s.run->editor->history().current() != node) {
            ++committed;
            REQUIRE(check_incremental(before, after, *s.last_change).empty());
            REQUIRE(check_moves(before, after, *s.last_change).empty());
        }
        if (!st.expect.empty()) CHECK(music(d, after, 0, st.voice) == st.expect);
    }
    // Every step undoes and redoes exactly (SPEC-020-R-102).
    const std::string result = Harness::dump_of(s.score());
    for (std::size_t i = 0; i < committed; ++i) REQUIRE(s.run->editor->undo());
    CHECK(Harness::dump_of(s.score()) == original);
    for (std::size_t i = 0; i < committed; ++i) REQUIRE(s.run->editor->redo());
    CHECK(Harness::dump_of(s.score()) == result);
}

} // namespace

TEST_CASE("SPEC-021-R-221 editing session in 3/4: durations, delete, ties and markings") {
    Doc d = doc("3/4", 3);
    fill(d, 0, 0, 1, "4C5 4D5 4E5");
    fill(d, 0, 1, 1, "2F5 4G5");
    fill(d, 0, 2, 1, "2.A5");
    play(d, {
                {ev(0, 0), "duration.set", {{"value", "2"}}, "2C5 4E5 | 2F5 4G5 | 2.A5"},
                {ev(0, 1), "duration.set", {{"value", "2"}}, "2C5 4E5~ | 4E5 4r 4G5 | 2.A5"},
                {ev(1, 2), "edit.delete", {}, "2C5 4E5~ | 4E5 4r 4r | 2.A5"},
                {ev(0, 1), "tie.join", {}, "2C5 4E5~ | 4E5 4r 4r | 2.A5"}, // across the barline: nothing to merge
                {ev(0, 0), "marking.add", {{"kind", "accent"}}, ""},
                {ev(2, 0), "note.split", {{"at", "1/4"}}, "2C5 4E5~ | 4E5 4r 4r | 4A5~ 2A5"},
                {ev(2, 1), "tie.remove", {}, ""},
                {ev(2, 0), "tie.remove", {}, "2C5 4E5~ | 4E5 4r 4r | 4A5 2A5"},
                {rg(2, R(0), 2, R(3, 4)), "tie.selection", {}, "2C5 4E5~ | 4E5 4r 4r | 4A5~ 2A5"},
            });
}

TEST_CASE("SPEC-021-R-221 editing session in 6/8: insert and delete time across barlines") {
    Doc d = doc("6/8", 4);
    fill(d, 0, 0, 1, "8C5 8D5 8E5 4.F5");
    fill(d, 0, 1, 1, "4.G5 8A5 8G5 8F5");
    // bar 3 rests and absorbs the insertion; bar 4 does not move (R-083).
    // After it, no bar rests: the deletion pulls everything up to the end
    // of the flow, and the next insertion appends a bar (R-083, R-032).
    fill(d, 0, 3, 1, "2.C6");
    play(d, {
                {ev(0, 1), "time.insert", {{"value", "8"}}, "8C5 8r 8D5 8E5 4F5~ | 8F5 4G5~ 8G5 8A5 8G5 | 8F5 8r 8r 4.r | 2.C6"},
                {rg(0, R(1, 8), 0, R(1, 4)), "time.delete", {}, "8C5 8D5 8E5 4.F5 | 4.G5 8A5 8G5 8F5 | 4.r 4r 8C6~ | 4.C6~ 4C6 8r"},
                {ev(0, 3), "time.insert", {{"value", "4"}, {"dots", "1"}}, "8C5 8D5 8E5 4.r | 4.F5 4.G5 | 8A5 8G5 8F5 4.r | 4r 8C6~ 4.C6~ | 4C6 8r 4.r"},
            });
}

TEST_CASE("SPEC-021-R-221 editing session in 4/4: voices move and exchange, chords") {
    Doc d = doc("4/4", 2);
    fill(d, 0, 0, 1, "4C5,E5 4D5,F5 2E5,G5");
    fill(d, 0, 1, 1, "1C5");
    play(d, {
                {ev(0, 0), "chord.keepTop", {}, "4E5 4D5,F5 2E5,G5 | 1C5"},
                {ev(0, 2), "chord.deleteTop", {}, "4E5 4D5,F5 2E5 | 1C5"},
                {ev(0, 1), "voice.move", {{"voice", "2"}}, "4E5 4r 2E5 | 1C5"},
                {[](const Doc& doc_at, const Score& score_at) { return range(doc_at, score_at, 0, R(0), 0, R(1)); }, "voice.exchange", {}, "4r 4D5,F5 2r | 1C5"},
                {ev(0, 0, 2), "voice.move", {{"voice", "1"}}, "4E5 4D5,F5 2r | 1C5"},
                {ev(0, 1), "chord.addPitch", {{"letter", "A"}}, "4E5 4D5,F5,A5 2r | 1C5"},
            });
}

TEST_CASE("SPEC-021-R-221 editing session in 5/4 and 2+2+3/8: tuplets and grace notes") {
    {
        Doc d = doc("5/4", 1);
        fill(d, 0, 0, 1, "8C5 8D5 4E5 4F5 2G5");
        play(d, {
                    {rg(0, R(0), 0, R(1, 4)), "tuplet.createRange", {{"actual", "3"}, {"normal", "2"}}, "3:2[8C5 8D5 8r] 4E5 4F5 2G5"},
                    {ev(0, 0), "tuplet.ratio", {{"actual", "6"}, {"normal", "4"}, {"unit", "16"}}, "6:4[8C5 8D5 8r] 4E5 4F5 2G5"},
                    {ev(0, 0), "tuplet.remove", {}, "4C5 4E5 4F5 2G5"},
                    {rg(0, R(1, 4), 0, R(3, 4)), "duration.halve", {}, "4C5 8E5 8F5 4r 2G5"},
                });
    }
    {
        Doc d = doc("2+2+3/8", 2);
        fill(d, 0, 0, 1, "4C5 4D5 4.E5");
        fill(d, 0, 1, 1, "4F5 4G5 4.A5");
        EditSession s(d.score);
        s.selection = single(item(d, d.score, 0, 0, 1));
        REQUIRE(s.cmd("grace.add", {{"pitches", "C5"}}));
        Doc d2 = d;
        d2.score = s.score();
        s.run.reset();
        play(d2, {
                     {ev(0, 1), "grace.kind", {{"kind", "appoggiatura"}}, "4C5 g(8C5)4D5 4.E5 | 4F5 4G5 4.A5"},
                     {ev(0, 1), "grace.side", {}, "4C5a(8C5) 4D5 4.E5 | 4F5 4G5 4.A5"},
                     {ev(0, 0), "grace.side", {}, "4C5 g(8C5)4D5 4.E5 | 4F5 4G5 4.A5"},
                     {[](const Doc& doc_at, const Score& score_at) {
                          const Id d5 = item(doc_at, score_at, 0, 0, 1);
                          return single(score_at.children(score_at.children(d5, Slot::event_grace_groups)[0], Slot::grace_events)[0]);
                      },
                      "grace.makeReal", {}, "4C5 8C5 8D5 4.E5 | 4F5 4G5 4.A5"},
                     {ev(1, 2), "duration.set", {{"value", "4"}}, "4C5 8C5 8D5 4.E5 | 4F5 4G5 4A5 8r"},
                 });
    }
}

TEST_CASE("SPEC-021-R-221 editing session in 12/8 and 2/2: beams, markings, set duration across bars") {
    {
        Doc d = doc("12/8", 2);
        fill(d, 0, 0, 1, "8C5 8D5 8E5 4.F5 4.G5 8A5 8G5 8F5");
        play(d, {
                    {rg(0, R(0), 0, R(3, 8)), "beam.together", {}, ""},
                    {ev(0, 1), "beam.set", {{"mode", "breakAll"}}, ""},
                    {rg(0, R(0), 0, R(3, 2)), "marking.add", {{"kind", "staccato"}}, ""},
                    {ev(0, 4), "duration.set", {{"value", "1"}, {"dots", "1"}}, "8C5 8D5 8E5 4.F5 2.G5~ | 2.G5 4.r 4.r"},
                    {ev(0, 4), "duration.dot", {{"cycle", "0,1"}}, ""},
                });
    }
    {
        Doc d = doc("2/2", 2);
        fill(d, 0, 0, 1, "2C5 2D5");
        fill(d, 0, 1, 1, "1E5");
        play(d, {
                    {ev(0, 1), "duration.set", {{"value", "1"}}, "2C5 2D5~ | 2D5 2r"},
                    {rg(0, R(0), 1, R(1)), "duration.halve", {}, "4C5 2D5 4r | R"},
                    {rg(0, R(0), 0, R(1, 4)), "duration.double", {}, "2C5 2r | R"},
                });
    }
}
