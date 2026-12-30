// Unit tests of editing existing music (T-M02-05), by requirement
// (SPEC-021 section 9; R-201 and R-231 decomposition; R-011 messages).
// Every command runs through the pipeline with the section 9 stages; every
// result is validated, and undo and redo restore exactly.
#include "edit_support.h"

#include <catch2/catch_test_macros.hpp>

using namespace etest;

namespace {

// Runs one command with a selection on a fresh session over `d` and returns
// the session (for further checks). The result must be valid, undo must
// restore the document and redo the result.
struct Result {
    std::unique_ptr<EditSession> s;
    bool ok = false;
    Score after = Score::create(DocumentId::from_random_bytes({})).value();
};
Result run(const Doc& d, const Selection& sel, const std::string& id, std::map<std::string, std::string> params = {},
           std::map<std::string, std::string> prefs = {}) {
    Result r;
    r.s = std::make_unique<EditSession>(d.score);
    r.s->prefs = std::move(prefs);
    r.s->selection = sel;
    const Score before = r.s->score();
    const std::string before_dump = Harness::dump_of(before);
    r.ok = r.s->cmd(id, std::move(params));
    r.after = r.s->score();
    if (!r.ok) {
        REQUIRE(Harness::dump_of(r.after) == before_dump); // INV-01: nothing changes
        return r;
    }
    must_be_valid(r.after);
    if (r.s->last_change) {
        INFO(check_moves(before, r.after, *r.s->last_change));
        REQUIRE(check_moves(before, r.after, *r.s->last_change).empty());
        INFO(check_incremental(before, r.after, *r.s->last_change));
        REQUIRE(check_incremental(before, r.after, *r.s->last_change).empty());
        const std::string after_dump = Harness::dump_of(r.after);
        REQUIRE(r.s->run->editor->undo());
        REQUIRE(Harness::dump_of(r.s->score()) == before_dump);
        REQUIRE(r.s->run->editor->redo());
        REQUIRE(Harness::dump_of(r.s->score()) == after_dump);
    }
    return r;
}

std::set<std::size_t> kinds(const ChangeSet& c) {
    std::set<std::size_t> out;
    for (const Primitive& p : c.primitives) out.insert(p.index());
    return out;
}
[[maybe_unused]] constexpr std::size_t k_create = 0, k_delete = 1, k_set = 2, k_move = 3, k_alloc = 4, k_replace = 5;

} // namespace

// --- 9.1 Durations ---------------------------------------------------------------------

TEST_CASE("SPEC-021-R-078 set duration lengthens with overwrite and keeps IDs") {
    Doc d = doc("4/4", 2);
    fill(d, 0, 0, 1, "4C4 4D4 4E4 4F4");
    const Id dd = item(d, d.score, 0, 0, 1), dn = note_of(d.score, dd);
    auto r = run(d, single(dd), "duration.set", {{"value", "2"}});
    REQUIRE(r.ok);
    CHECK(music(d, r.after) == "4C4 2D4 4F4 | R");
    CHECK(item(d, r.after, 0, 0, 1) == dd);       // INV-04: the event keeps its ID
    CHECK(note_of(r.after, dd) == dn);            // and its note
    CHECK(r.s->has_message("notes-overwritten")); // INV-11: E4 was overwritten
}

TEST_CASE("SPEC-021-R-078 shortening leaves an implicit rest") {
    Doc d = doc("4/4", 1);
    fill(d, 0, 0, 1, "2C4 2D4");
    auto r = run(d, single(item(d, d.score, 0, 0, 0)), "duration.set", {{"value", "4"}});
    REQUIRE(r.ok);
    CHECK(music(d, r.after) == "4C4 4r 2D4");
    r = run(d, single(item(d, d.score, 0, 0, 0)), "duration.set", {{"value", "8"}});
    CHECK(music(d, r.after) == "8C4 8r 4r 2D4");
}

TEST_CASE("SPEC-021-R-078 across the barline the value is split and tied") {
    Doc d = doc("4/4", 2);
    fill(d, 0, 0, 1, "2C4 4D4 4E4");
    fill(d, 0, 1, 1, "4F4 4G4 2A4");
    auto r = run(d, single(item(d, d.score, 0, 0, 2)), "duration.set", {{"value", "2"}});
    REQUIRE(r.ok);
    CHECK(music(d, r.after) == "2C4 4D4 4E4~ | 4E4 4G4 2A4");
}

TEST_CASE("SPEC-021-R-078 several events of one voice: from the last to the first") {
    Doc d = doc("4/4", 1);
    fill(d, 0, 0, 1, "4C4 4D4 4E4 4F4");
    const Id c4 = item(d, d.score, 0, 0, 0), e4 = item(d, d.score, 0, 0, 2);
    auto r = run(d, list({c4, e4}), "duration.set", {{"value", "2"}});
    REQUIRE(r.ok);
    // E becomes a half (overwriting F), then C a half (overwriting D).
    CHECK(music(d, r.after) == "2C4 2E4");
}

TEST_CASE("SPEC-021-R-078 a tie chain changes as one sound; the end of the flow shortens") {
    Doc d = doc("4/4", 1);
    fill(d, 0, 0, 1, "4C4~ 4C4 2D4");
    auto r = run(d, single(item(d, d.score, 0, 0, 1)), "duration.set", {{"value", "2", }, {"dots", "1"}});
    REQUIRE(r.ok);
    CHECK(music(d, r.after) == "2.C4 4r");
    r = run(d, single(item(d, d.score, 0, 0, 2)), "duration.set", {{"value", "1"}});
    REQUIRE(r.ok);
    CHECK(music(d, r.after) == "4C4~ 4C4 2D4");
    CHECK(r.s->has_message("duration-shortened-to-fit-last-bar"));
}

TEST_CASE("SPEC-021-R-078 inside a tuplet the value changes within the tuplet") {
    Doc d = doc("4/4", 1);
    fill(d, 0, 0, 1, "3:2/8[ 8C4 8D4 8E4 ] 4F4 2G4");
    const Id tuplet = item(d, d.score, 0, 0, 0);
    const Id first = d.score.children(tuplet, Slot::tuplet_items)[0];
    auto r = run(d, single(first), "duration.set", {{"value", "4"}});
    REQUIRE(r.ok);
    CHECK(music(d, r.after) == "3:2[4C4 8E4] 4F4 2G4");
    r = run(d, single(first), "duration.set", {{"value", "2"}});
    REQUIRE(r.ok);
    CHECK(music(d, r.after) == "3:2[4.C4] 4F4 2G4");
    CHECK(r.s->has_message("duration-shortened-to-fit-tuplet"));
}

TEST_CASE("SPEC-021-R-079 dots cycle 0, 1, 2, 0") {
    Doc d = doc("4/4", 1);
    fill(d, 0, 0, 1, "4C4 4r 2r");
    const Id c4 = item(d, d.score, 0, 0, 0);
    auto r = run(d, single(c4), "duration.dot");
    REQUIRE(r.ok);
    CHECK(music(d, r.after) == "4.C4 8r 2r");
    Doc d2 = d;
    d2.score = r.after;
    r.s.reset();
    r = run(d2, single(c4), "duration.dot");
    CHECK(music(d, r.after) == "4..C4 16r 2r");
    Doc d3 = d;
    d3.score = r.after;
    r.s.reset();
    r = run(d3, single(c4), "duration.dot");
    CHECK(music(d, r.after) == "4C4 4r 2r");
}

TEST_CASE("SPEC-021-R-079 halve and double the durations of a range") {
    Doc d = doc("4/4", 2);
    fill(d, 0, 0, 1, "4C4 4D4 4E4 4F4");
    fill(d, 0, 1, 1, "2G4 2A4");
    auto r = run(d, range(d, d.score, 0, R(0), 0, R(1, 2)), "duration.halve");
    REQUIRE(r.ok);
    CHECK(music(d, r.after) == "8C4 8D4 4r 4E4 4F4 | 2G4 2A4");
    r = run(d, range(d, d.score, 0, R(0), 0, R(1, 2)), "duration.double");
    REQUIRE(r.ok);
    CHECK(music(d, r.after) == "2C4 2D4 | 2G4 2A4");
    // Doubling a whole bar overwrites the next bar.
    r = run(d, range(d, d.score, 0, R(0), 1, R(0)), "duration.double");
    REQUIRE(r.ok);
    CHECK(music(d, r.after) == "2C4 2D4 | 2E4 2F4");
}

// --- 9.2 Delete ------------------------------------------------------------------------

TEST_CASE("SPEC-021-R-080 delete notes of a chord; a chord losing every note becomes a rest") {
    Doc d = doc("4/4", 1);
    fill(d, 0, 0, 1, "4C4,E4,G4 4D4 2r");
    const Id ch = item(d, d.score, 0, 0, 0);
    auto r = run(d, list({note_of(d.score, ch, 1)}), "edit.delete");
    REQUIRE(r.ok);
    CHECK(music(d, r.after) == "4C4,G4 4D4 2r");
    r = run(d, list({note_of(d.score, ch, 0), note_of(d.score, ch, 1), note_of(d.score, ch, 2)}), "edit.delete");
    REQUIRE(r.ok);
    CHECK(music(d, r.after) == "4r 4D4 2r");
    CHECK(item(d, r.after, 0, 0, 0) == ch); // R-065: the event keeps its ID
}

TEST_CASE("SPEC-021-R-080 deleting events: voice 1 keeps rests, a secondary voice disappears") {
    Doc d = doc("4/4", 1);
    fill(d, 0, 0, 1, "4C5 4D5 2E5");
    fill(d, 0, 0, 2, "2C4 2D4");
    const auto v2 = items(d, d.score, 0, 0, 2);
    auto r = run(d, list(v2), "edit.delete");
    REQUIRE(r.ok);
    CHECK(music(d, r.after, 0, 2) == "-");
    r = run(d, list(items(d, d.score, 0, 0, 1)), "edit.delete");
    REQUIRE(r.ok);
    CHECK(music(d, r.after, 0, 1) == "R"); // R-065: a silent voice 1 is a bar rest
}

TEST_CASE("SPEC-021-R-080 deleting every member of a tuplet removes it") {
    Doc d = doc("4/4", 1);
    fill(d, 0, 0, 1, "3:2/8[ 8C4 8D4 8E4 ] 4F4 2G4");
    const Id t = item(d, d.score, 0, 0, 0);
    const auto members = d.score.children(t, Slot::tuplet_items);
    auto r = run(d, list({members[0], members[1]}), "edit.delete");
    REQUIRE(r.ok);
    CHECK(music(d, r.after) == "3:2[8r 8r 8E4] 4F4 2G4");
    r = run(d, list({members.begin(), members.end()}), "edit.delete");
    REQUIRE(r.ok);
    CHECK(music(d, r.after) == "4r 4F4 2G4");
}

TEST_CASE("SPEC-021-R-080 a range deletes events, attachments and spanners inside it") {
    Doc d = doc("4/4", 2);
    fill(d, 0, 0, 1, "4C4 4D4 4E4 4F4");
    fill(d, 0, 1, 1, "4G4 4A4 2F5");
    // A staccato on D (via the command), then delete beats 2-3 of bar 1.
    auto r0 = run(d, single(item(d, d.score, 0, 0, 1)), "marking.add", {{"kind", "staccato"}});
    REQUIRE(r0.ok);
    Doc d2 = d;
    d2.score = r0.after;
    auto r = run(d2, range(d2, d2.score, 0, R(1, 4), 0, R(3, 4)), "edit.delete");
    REQUIRE(r.ok);
    CHECK(music(d, r.after) == "4C4 4r 4r 4F4 | 4G4 4A4 2F5");
    CHECK(r.after.find(item(d, r.after, 0, 0, 1))->get<EventData>().attachments.empty());
    // A whole bar of every staff: the bar stays (R-080).
    r = run(d, range(d, d.score, 1, R(0), 1, R(1)), "edit.delete");
    REQUIRE(r.ok);
    CHECK(music(d, r.after) == "4C4 4D4 4E4 4F4 | R");
    CHECK(r.after.children(d.flow, Slot::flow_bars).size() == 2);
}

TEST_CASE("SPEC-021-R-055 deleting a principal moves its grace notes to the next chord") {
    Doc d = doc("4/4", 1);
    fill(d, 0, 0, 1, "4C5 4D5 2E5");
    EditSession s(d.score);
    s.selection = single(item(d, d.score, 0, 0, 1));
    REQUIRE(s.cmd("grace.add", {{"pitches", "C5"}}));
    s.selection = single(item(d, s.score(), 0, 0, 1));
    REQUIRE(s.cmd("edit.delete"));
    CHECK(music(d, s.score()) == "4C5 4r g(8C5)2E5");
}

// T-M01-14: grace.add on an event that already has an attachment must
// insert the new grace group before the attachments (the event's pre-order:
// notes, grace groups, attachments), or undo cannot restore the document.
TEST_CASE("SPEC-021-R-054 grace.add on an event with attachments; undo and redo restore exactly") {
    Doc d = doc("4/4", 1);
    fill(d, 0, 0, 1, "4C5 4D5 2E5");
    auto r0 = run(d, single(item(d, d.score, 0, 0, 1)), "marking.add", {{"kind", "staccato"}});
    REQUIRE(r0.ok);
    Doc d2 = d;
    d2.score = r0.after;
    REQUIRE(!d2.score.find(item(d2, d2.score, 0, 0, 1))->get<EventData>().attachments.empty());
    // A new group (before), then a second grace chord into the same group,
    // then a group on the other side; run() checks undo and redo each time.
    auto r1 = run(d2, single(item(d2, d2.score, 0, 0, 1)), "grace.add", {{"pitches", "C5"}});
    REQUIRE(r1.ok);
    CHECK(music(d2, r1.after) == "4C5 g(8C5)4D5 2E5");
    Doc d3 = d2;
    d3.score = r1.after;
    auto r2 = run(d3, single(item(d3, d3.score, 0, 0, 1)), "grace.add", {{"pitches", "E5"}});
    REQUIRE(r2.ok);
    Doc d4 = d3;
    d4.score = r2.after;
    auto r3 = run(d4, single(item(d4, d4.score, 0, 0, 1)), "grace.add", {{"pitches", "F5"}, {"position", "after"}});
    REQUIRE(r3.ok);
    const auto& ed = r3.after.find(item(d4, r3.after, 0, 0, 1))->get<EventData>();
    CHECK(ed.grace_groups.size() == 2);
    CHECK(ed.attachments.size() == 1);
}

TEST_CASE("SPEC-021-R-081 clear bar contents leaves the cells absent") {
    Doc d = doc("4/4", 2);
    fill(d, 0, 0, 1, "4C4 4D4 4E4 4F4");
    fill(d, 0, 0, 2, "1C3");
    auto r = run(d, range(d, d.score, 0, R(0), 1, R(0)), "bars.clear");
    REQUIRE(r.ok);
    CHECK(music(d, r.after) == "R | R");
    CHECK(!cell_of(d, r.after, 0, 0).is_valid());
    // Not a bar selection: refused.
    r = run(d, range(d, d.score, 0, R(1, 4), 1, R(0)), "bars.clear");
    CHECK_FALSE(r.ok);
}

// --- 9.3 Time shifting ------------------------------------------------------------------

TEST_CASE("SPEC-021-R-083 SPEC-021-R-084 insert time stops at the next resting bar") {
    Doc d = doc("4/4", 4);
    fill(d, 0, 0, 1, "4C4 4D4 4E4 4F4");
    fill(d, 0, 1, 1, "4G4 4A4 2F5");
    // bar 3 rests; bar 4 has music that must not move.
    fill(d, 0, 3, 1, "1C5");
    const Id e4 = item(d, d.score, 0, 0, 2);
    auto r = run(d, single(item(d, d.score, 0, 0, 1)), "time.insert", {{"value", "4"}});
    REQUIRE(r.ok);
    CHECK(music(d, r.after) == "4C4 4r 4D4 4E4 | 4F4 4G4 4A4 4F5~ | 4F5 4r 2r | 1C5");
    CHECK(item(d, r.after, 0, 0, 3) == e4);      // kept IDs
    CHECK(item(d, r.after, 0, 1, 0) != e4);
    // endOfFlow: everything after moves; bars are appended for what is pushed out.
    r = run(d, single(item(d, d.score, 0, 0, 1)), "time.insert", {{"value", "2"}}, {{"rippleBoundary", "endOfFlow"}});
    REQUIRE(r.ok);
    CHECK(music(d, r.after) == "4C4 4r 4r 4D4 | 4E4 4F4 4G4 4A4 | 2F5 2r | 2r 2C5~ | 2C5 2r");
}

TEST_CASE("SPEC-021-R-084 SPEC-021-R-085 delete time pulls music up to the boundary") {
    Doc d = doc("4/4", 3);
    fill(d, 0, 0, 1, "4C4 4D4 4E4 4F4");
    fill(d, 0, 1, 1, "4G4 4A4 2F5");
    auto r = run(d, range(d, d.score, 0, R(1, 4), 0, R(1, 2)), "time.delete");
    REQUIRE(r.ok);
    CHECK(music(d, r.after) == "4C4 4E4 4F4 4G4 | 4A4 2F5 4r | R");
    CHECK(r.s->has_message("delete-time-moved-bars"));
    // Part of a tuplet: refused (R-085).
    Doc t = doc("4/4", 1);
    fill(t, 0, 0, 1, "3:2/8[ 8C4 8D4 8E4 ] 4F4 2G4");
    r.s.reset(); // one open document per document ID
    r = run(t, range(t, t.score, 0, R(0), 0, R(1, 8)), "time.delete");
    CHECK_FALSE(r.ok);
    CHECK(r.s->last_failure.reason == Reason::splits_atomic);
}

TEST_CASE("SPEC-021-R-082 shifting every staff by whole bars is a bar operation") {
    Doc d = doc("4/4", 2, 2);
    fill(d, 0, 0, 1, "1C4");
    fill(d, 1, 0, 1, "1E4");
    auto r = run(d, range(d, d.score, 0, R(0), 0, R(1), {0, 1}), "time.insert", {{"value", "1"}}, {{"insertScope", "selected"}});
    REQUIRE(r.ok);
    CHECK(r.after.children(d.flow, Slot::flow_bars).size() == 3);
    CHECK(music(d, r.after) == "R | 1C4 | R");
}

// --- 9.4 Voices --------------------------------------------------------------------------

TEST_CASE("SPEC-021-R-086 move to voice: into silence, keeping IDs (Move)") {
    Doc d = doc("4/4", 1);
    fill(d, 0, 0, 1, "4C5 4D5 2E5");
    const Id dd = item(d, d.score, 0, 0, 1);
    auto r = run(d, single(dd), "voice.move", {{"voice", "2"}});
    REQUIRE(r.ok);
    CHECK(music(d, r.after, 0, 1) == "4C5 4r 2E5");
    CHECK(music(d, r.after, 0, 2) == "4r 4D5 2r");
    CHECK(item(d, r.after, 0, 0, 1, 2) == dd);
    CHECK(kinds(*r.s->last_change).count(k_move));
    // Occupied: refused with the place.
    Doc o = d;
    fill(o, 0, 0, 2, "2C4 2r");
    r.s.reset();
    r = run(o, single(item(o, o.score, 0, 0, 1)), "voice.move", {{"voice", "2"}});
    CHECK_FALSE(r.ok);
    CHECK(r.s->last_failure.location.has_value());
}

TEST_CASE("SPEC-021-R-086 merging into a chord of the same onset and length") {
    Doc d = doc("4/4", 1);
    fill(d, 0, 0, 1, "4C5 4D5 2E5");
    fill(d, 0, 0, 2, "4A4 4G3 2C4");
    const Id d5 = item(d, d.score, 0, 0, 1), d5n = note_of(d.score, d5);
    auto r = run(d, single(item(d, d.score, 0, 0, 1, 2)), "voice.move", {{"voice", "1"}});
    REQUIRE(r.ok);
    CHECK(music(d, r.after, 0, 1) == "4C5 4D5,G3 2E5");
    CHECK(note_of(r.after, d5) == d5n);
    // A single note of a chord to an empty voice keeps its ID.
    Doc c = doc("4/4", 1);
    fill(c, 0, 0, 1, "4C5,E5 4r 2r");
    r.s.reset();
    const Id ch = item(c, c.score, 0, 0, 0), e5 = note_of(c.score, ch, 1);
    r = run(c, single(e5), "voice.move", {{"voice", "2"}});
    REQUIRE(r.ok);
    CHECK(music(c, r.after, 0, 1) == "4C5 4r 2r");
    CHECK(music(c, r.after, 0, 2) == "4E5 4r 2r");
    CHECK(note_of(r.after, item(c, r.after, 0, 0, 0, 2)) == e5);
}

TEST_CASE("SPEC-021-R-087 exchange voices within a range") {
    Doc d = doc("4/4", 1);
    fill(d, 0, 0, 1, "4C5 4D5 2E5");
    fill(d, 0, 0, 2, "2C4 2D4");
    auto r = run(d, range(d, d.score, 0, R(0), 0, R(1, 2)), "voice.exchange");
    INFO(reason_id(r.s->last_failure.reason) << " " << static_cast<int>(r.s->last_failure.code));
    REQUIRE(r.ok);
    CHECK(music(d, r.after, 0, 1) == "2C4 2E5");
    CHECK(music(d, r.after, 0, 2) == "4C5 4D5 2D4");
    // Twice is the identity (R-223).
    Doc d2 = d;
    d2.score = r.after;
    const Score first_after = r.after;
    r.s.reset();
    auto r2 = run(d2, range(d, first_after, 0, R(0), 0, R(1, 2)), "voice.exchange");
    REQUIRE(r2.ok);
    CHECK(Harness::dump_of(r2.after) == Harness::dump_of(d.score));
    // A boundary inside a note: refused.
    r = run(d, range(d, d.score, 0, R(0), 0, R(1, 4)), "voice.exchange");
    CHECK_FALSE(r.ok);
    CHECK(r.s->last_failure.reason == Reason::splits_atomic);
}

// --- 9.5 Chords and notes -----------------------------------------------------------------

TEST_CASE("SPEC-021-R-088 add a pitch to selected chords, octave per chord") {
    Doc d = doc("4/4", 1);
    fill(d, 0, 0, 1, "4C4 4G4 2E5");
    auto r = run(d, list(items(d, d.score, 0, 0)), "chord.addPitch", {{"letter", "E"}});
    REQUIRE(r.ok);
    // Nearest to each chord's top note (R-033 rule); E5 is already there (R-041).
    CHECK(music(d, r.after) == "4C4,E4 4G4,E4 2E5");
    CHECK(r.s->has_message("pitch-already-in-chord"));
}

TEST_CASE("SPEC-021-R-088 keep or delete the top or bottom note") {
    Doc d = doc("4/4", 1);
    fill(d, 0, 0, 1, "4C4,E4,G4 4D4 2C4,F4");
    const auto all = items(d, d.score, 0, 0);
    auto r = run(d, list(all), "chord.keepTop");
    REQUIRE(r.ok);
    CHECK(music(d, r.after) == "4G4 4D4 2F4");
    r = run(d, list(all), "chord.keepBottom");
    CHECK(music(d, r.after) == "4C4 4D4 2C4");
    r = run(d, list(all), "chord.deleteTop");
    CHECK(music(d, r.after) == "4C4,E4 4D4 2C4");
    r = run(d, list(all), "chord.deleteBottom");
    CHECK(music(d, r.after) == "4E4,G4 4D4 2F4");
}

TEST_CASE("SPEC-021-R-088 move to the staff above or below (cross-staff)") {
    Doc d = doc("4/4", 1, 2); // one instrument with two staves
    fill(d, 0, 0, 1, "4C4 4D4 2E4");
    const Id c4 = item(d, d.score, 0, 0, 0);
    auto r = run(d, single(c4), "event.staffShift", {{"direction", "down"}});
    REQUIRE(r.ok);
    CHECK(r.after.find(c4)->get<EventData>().staff_shift == 1);
    r = run(d, single(c4), "event.staffShift", {{"direction", "up"}});
    CHECK_FALSE(r.ok); // M INV-021: no staff above
    CHECK(r.s->last_failure.reason == Reason::no_target);
    // Single notes of a chord cannot be shifted alone.
    fill(d, 0, 0, 1, "4C4,E4 4D4 2E4");
    r.s.reset();
    r = run(d, single(note_of(d.score, item(d, d.score, 0, 0, 0))), "event.staffShift", {{"direction", "down"}});
    CHECK_FALSE(r.ok);
}

TEST_CASE("SPEC-021-R-088 notehead, stem, visibility, cue size and colour") {
    Doc d = doc("4/4", 1);
    fill(d, 0, 0, 1, "4C4 4D4 2E4");
    const Id c4 = item(d, d.score, 0, 0, 0), n = note_of(d.score, c4);
    auto r = run(d, single(n), "note.notehead", {{"glyph", "noteheadXBlack"}});
    REQUIRE(r.ok);
    CHECK(*r.after.find(n)->get<NoteData>().notehead == "noteheadXBlack");
    r = run(d, single(c4), "event.stem", {{"direction", "down"}});
    CHECK(r.after.find(c4)->get<EventData>().stem == StemChoice::down);
    r = run(d, single(c4), "element.visible", {{"value", "off"}});
    CHECK_FALSE(r.after.find(c4)->get<EventData>().visible);
    r = run(d, single(n), "element.cue", {{"value", "on"}});
    CHECK(r.after.find(n)->get<NoteData>().cue);
    r = run(d, single(c4), "element.colour", {{"colour", "#ff0080"}});
    CHECK(r.after.find(c4)->get<EventData>().colour == Colour{255, 0, 128, 255});
    r = run(d, single(c4), "element.colour", {{"colour", "red"}});
    CHECK_FALSE(r.ok);
}

// --- 9.6 Ties ----------------------------------------------------------------------------

TEST_CASE("SPEC-021-R-089 remove tie, tie selection, join tied notes, split note") {
    Doc d = doc("4/4", 2);
    fill(d, 0, 0, 1, "4C4~ 4C4 4D4 4D4");
    fill(d, 0, 1, 1, "2D4 2E4");
    auto r = run(d, single(item(d, d.score, 0, 0, 0)), "tie.remove");
    REQUIRE(r.ok);
    CHECK(music(d, r.after) == "4C4 4C4 4D4 4D4 | 2D4 2E4");
    // Tie selection: every note with a target inside the range.
    r = run(d, range(d, d.score, 0, R(0), 1, R(1)), "tie.selection");
    REQUIRE(r.ok);
    CHECK(music(d, r.after) == "4C4~ 4C4 4D4~ 4D4~ | 2D4 2E4");
    // Join tied notes: the chain written as few values as the rules permit.
    r = run(d, list({item(d, d.score, 0, 0, 0), item(d, d.score, 0, 0, 1)}), "tie.join");
    REQUIRE(r.ok);
    CHECK(music(d, r.after) == "2C4 4D4 4D4 | 2D4 2E4");
    CHECK(item(d, r.after, 0, 0, 0) == item(d, d.score, 0, 0, 0));
    // Split a half note at its middle: two tied quarters, the first keeps the ID.
    const Id e4 = item(d, d.score, 0, 1, 1);
    r = run(d, single(e4), "note.split", {{"at", "1/4"}});
    REQUIRE(r.ok);
    CHECK(music(d, r.after) == "4C4~ 4C4 4D4 4D4 | 2D4 4E4~ 4E4");
    CHECK(item(d, r.after, 0, 1, 1) == e4);
    r = run(d, single(e4), "note.split", {{"at", "1/2"}});
    CHECK_FALSE(r.ok);
}

// --- 9.7 Tuplets -----------------------------------------------------------------------------

TEST_CASE("SPEC-021-R-090 create a tuplet on a range keeps values and pitches") {
    Doc d = doc("4/4", 1);
    fill(d, 0, 0, 1, "8C4 8D4 4E4 2F4");
    const Id c4 = item(d, d.score, 0, 0, 0);
    auto r = run(d, range(d, d.score, 0, R(0), 0, R(1, 4)), "tuplet.createRange", {{"actual", "3"}, {"normal", "2"}});
    REQUIRE(r.ok);
    // Two eighths turned into a triplet: eighth, eighth, eighth rest (R-090 example).
    CHECK(music(d, r.after) == "3:2[8C4 8D4 8r] 4E4 2F4");
    CHECK(r.after.children(item(d, r.after, 0, 0, 0), Slot::tuplet_items)[0] == c4);
    // A list selection; a span across a barline or one that cuts a note is refused.
    r = run(d, list({item(d, d.score, 0, 0, 2)}), "tuplet.createRange", {{"actual", "5"}, {"normal", "4"}});
    REQUIRE(r.ok);
    CHECK(music(d, r.after) == "8C4 8D4 5:4[4E4 16r] 2F4");
    r = run(d, range(d, d.score, 0, R(1, 16), 0, R(1, 4)), "tuplet.createRange", {{"actual", "3"}, {"normal", "2"}});
    CHECK_FALSE(r.ok);
    CHECK(r.s->last_failure.reason == Reason::splits_atomic);
    // Nested inside an existing tuplet.
    Doc n = doc("4/4", 1);
    fill(n, 0, 0, 1, "3:2/4[ 8C4 8D4 4E4 4F4 ] 2G4");
    r.s.reset();
    r = run(n, range(n, n.score, 0, R(0), 0, R(1, 6)), "tuplet.createRange", {{"actual", "3"}, {"normal", "2"}});
    REQUIRE(r.ok);
    CHECK(music(n, r.after) == "3:2[3:2[8C4 8D4 8r] 4E4 4F4] 2G4");
}

TEST_CASE("SPEC-021-R-052 remove a tuplet; SPEC-021-R-053 change its ratio") {
    Doc d = doc("4/4", 1);
    fill(d, 0, 0, 1, "3:2/8[ 8r 8D4 8E4 ] 4F4 2G4");
    const Id t = item(d, d.score, 0, 0, 0);
    const Id dd = d.score.children(t, Slot::tuplet_items)[1];
    auto r = run(d, single(t), "tuplet.remove");
    REQUIRE(r.ok);
    // The first sounding chord held for the whole duration, keeping its ID.
    CHECK(music(d, r.after) == "4D4 4F4 2G4");
    CHECK(item(d, r.after, 0, 0, 0) == dd);
    // 3:2 to 6:4 sixteenths... the same length in the bar: kept content.
    r = run(d, single(t), "tuplet.ratio", {{"actual", "6"}, {"normal", "4"}, {"unit", "16"}});
    REQUIRE(r.ok);
    CHECK(music(d, r.after) == "6:4[8r 8D4 8E4] 4F4 2G4");
    // A ratio that changes the tuplet's length in the bar is refused.
    r = run(d, single(t), "tuplet.ratio", {{"actual", "5"}, {"normal", "4"}});
    CHECK_FALSE(r.ok);
    CHECK(r.s->last_failure.reason == Reason::not_notatable);
    r = run(d, single(t), "tuplet.display", {{"number", "ratio"}, {"bracket", "on"}});
    REQUIRE(r.ok);
    CHECK(r.after.find(t)->get<TupletData>().bracket == TupletBracket::on);
    r = run(d, single(dd), "tuplet.select");
    REQUIRE(r.ok);
    CHECK(r.s->selection == single(t));
}

// --- 9.8 Grace notes --------------------------------------------------------------------------

TEST_CASE("SPEC-021-R-091 grace commands on existing music") {
    Doc d = doc("4/4", 1);
    fill(d, 0, 0, 1, "4C5 4D5 2E5");
    EditSession s(d.score);
    s.selection = single(item(d, d.score, 0, 0, 1));
    REQUIRE(s.cmd("grace.add", {{"pitches", "C5"}}));
    CHECK(music(d, s.score()) == "4C5 g(8C5)4D5 2E5");
    const Id grace = s.score().children(s.score().children(item(d, s.score(), 0, 0, 1), Slot::event_grace_groups)[0], Slot::grace_events)[0];
    s.selection = single(grace);
    REQUIRE(s.cmd("grace.kind", {{"kind", "appoggiatura"}}));
    REQUIRE(s.cmd("grace.value", {{"value", "16"}}));
    CHECK(music(d, s.score()) == "4C5 g(16C5)4D5 2E5");
    REQUIRE(s.cmd("grace.playback", {{"placement", "onBeat"}}));
    // Before the D, then after the C, and back.
    REQUIRE(s.cmd("grace.side"));
    CHECK(music(d, s.score()) == "4C5a(16C5) 4D5 2E5");
    REQUIRE(s.cmd("grace.side"));
    CHECK(music(d, s.score()) == "4C5 g(16C5)4D5 2E5");
    // Make grace note real: its time is taken from the principal.
    const Id d5 = item(d, s.score(), 0, 0, 1);
    REQUIRE(s.cmd("grace.makeReal"));
    // (a dotted eighth on the second sixteenth of a beat is not permitted, R-070)
    CHECK(music(d, s.score()) == "4C5 16C5 16D5~ 8D5 2E5");
    CHECK(item(d, s.score(), 0, 0, 2) == d5);
    // Make note grace: the 16th gives its time to the previous event.
    s.selection = single(item(d, s.score(), 0, 0, 1));
    REQUIRE(s.cmd("grace.makeGrace"));
    CHECK(music(d, s.score()) == "4C5~ 16C5 g(16C5)16D5~ 8D5 2E5");
    s.selection = single(item(d, s.score(), 0, 0, 2));
    REQUIRE(s.cmd("grace.delete"));
    CHECK(music(d, s.score()) == "4C5~ 16C5 16D5~ 8D5 2E5");
}

// --- 9.9 Beams ---------------------------------------------------------------------------------

TEST_CASE("SPEC-021-R-092 beam modes, reset, beam together and feathering") {
    Doc d = doc("4/4", 1);
    fill(d, 0, 0, 1, "8C4 8D4 8E4 8F4 2G4");
    const auto all = items(d, d.score, 0, 0);
    auto r = run(d, single(all[1]), "beam.set", {{"mode", "breakAll"}});
    REQUIRE(r.ok);
    CHECK(r.after.find(all[1])->get<EventData>().beam.kind == BeamModeKind::break_all);
    r = run(d, single(all[1]), "beam.set", {{"mode", "breakTo"}, {"level", "1"}});
    CHECK(r.after.find(all[1])->get<EventData>().beam == BeamMode{BeamModeKind::break_to_level, 1});
    r = run(d, range(d, d.score, 0, R(0), 0, R(1, 2)), "beam.together");
    REQUIRE(r.ok);
    CHECK(r.after.find(all[0])->get<EventData>().beam.kind == BeamModeKind::begin);
    CHECK(r.after.find(all[3])->get<EventData>().beam.kind == BeamModeKind::continue_beam);
    CHECK(kinds(*r.s->last_change) == std::set<std::size_t>{k_set}); // R-201: Set only; never durations
    Doc d2 = d;
    d2.score = r.after;
    r.s.reset();
    r = run(d2, range(d2, d2.score, 0, R(0), 0, R(1)), "beam.reset");
    REQUIRE(r.ok);
    CHECK(Harness::dump_of(r.after) != Harness::dump_of(d2.score));
    CHECK(r.after.find(all[0])->get<EventData>().beam == BeamMode{});
    r = run(d2, single(all[0]), "beam.feather", {{"style", "accelerando"}});
    CHECK(r.after.find(all[0])->get<EventData>().feather == Feather::accelerando);
}

// --- 9.10 Markings ------------------------------------------------------------------------------

namespace {
std::vector<std::string> marks(const Score& s, Id host) {
    std::vector<std::string> out;
    ObjectRef o = s.find(host);
    const auto& list = o->get_if<EventData>() ? o->get<EventData>().attachments : o->get<NoteData>().attachments;
    for (Id a : list) {
        const auto& ad = s.find(a)->get<AttachmentData>();
        if (const auto* art = std::get_if<Articulation>(&ad.content)) out.push_back("art" + std::to_string(static_cast<int>(art->kind)));
        else out.push_back("kind" + std::to_string(ad.content.index()));
    }
    return out;
}
} // namespace

TEST_CASE("SPEC-021-R-093 SPEC-021-R-094 add, toggle and exclusive markings") {
    Doc d = doc("4/4", 1);
    fill(d, 0, 0, 1, "4C4~ 4C4 4r 4E4");
    const auto all = items(d, d.score, 0, 0);
    // Staccato on the chain's first event only; rests take none.
    auto r = run(d, range(d, d.score, 0, R(0), 0, R(1)), "marking.add", {{"kind", "staccato"}});
    REQUIRE(r.ok);
    CHECK(marks(r.after, all[0]).size() == 1);
    CHECK(marks(r.after, all[1]).empty());
    CHECK(marks(r.after, all[2]).empty());
    CHECK(marks(r.after, all[3]).size() == 1);
    CHECK(kinds(*r.s->last_change) == std::set<std::size_t>{k_create, k_alloc});
    // Toggle: every host has it, so it is removed from all.
    Doc d2 = d;
    d2.score = r.after;
    r.s.reset();
    auto r2 = run(d2, range(d2, d2.score, 0, R(0), 0, R(1)), "marking.add", {{"kind", "staccato"}});
    REQUIRE(r2.ok);
    CHECK(marks(r2.after, all[0]).empty());
    // Exclusive: tenuto then portato replaces it; accent combines.
    r2 = run(d2, single(all[3]), "marking.add", {{"kind", "staccatissimo"}});
    CHECK(marks(r2.after, all[3]) == std::vector<std::string>{"art" + std::to_string(static_cast<int>(ArticulationKind::staccatissimo_wedge))});
    r2 = run(d2, single(all[3]), "marking.add", {{"kind", "accent"}});
    CHECK(marks(r2.after, all[3]).size() == 2);
    // A fermata goes on the chain's last event, and on rests too.
    r2 = run(d2, list({all[0], all[2]}), "marking.add", {{"kind", "fermata"}});
    REQUIRE(r2.ok);
    CHECK(marks(r2.after, all[1]).size() == 1);
    CHECK(marks(r2.after, all[2]).size() == 1);
    // Note-level fingering; staff-position breath mark at the event's end.
    r2 = run(d2, single(all[3]), "marking.add", {{"kind", "fingering:3"}});
    REQUIRE(r2.ok);
    CHECK(marks(r2.after, note_of(r2.after, all[3])).size() == 1);
    r2 = run(d2, single(all[0]), "marking.add", {{"kind", "breath"}});
    REQUIRE(r2.ok);
    CHECK(r2.after.children(d.timelines[0], Slot::timeline_attachments).size() == 1);
    r2 = run(d2, single(all[3]), "marking.add", {{"kind", "tremolo:3"}});
    REQUIRE(r2.ok);
    CHECK(r2.after.find(all[3])->get<EventData>().tremolo.strokes == 3);
    r2 = run(d2, single(all[3]), "marking.add", {{"kind", "nonsense"}});
    CHECK_FALSE(r2.ok);
}

// --- Section 21 decomposition and section 5 messages ----------------------------------------------

TEST_CASE("SPEC-021-R-201 each command family uses only its primitives") {
    Doc d = doc("4/4", 3);
    fill(d, 0, 0, 1, "4C4 4D4 4E4 4F4");
    fill(d, 0, 1, 1, "4G4 4A4 2C5");
    const std::set<std::size_t> rhythm{k_alloc, k_replace, k_set, k_create, k_delete};
    struct Case {
        Selection sel;
        std::string id;
        std::map<std::string, std::string> params;
        std::set<std::size_t> allowed;
    };
    const auto bar1 = items(d, d.score, 0, 0);
    const std::vector<Case> cases{
        {single(bar1[1]), "duration.set", {{"value", "2"}}, rhythm},
        {range(d, d.score, 0, R(0), 0, R(1, 2)), "duration.halve", {}, rhythm},
        {single(bar1[1]), "edit.delete", {}, {k_replace, k_delete, k_set}},
        {single(bar1[1]), "time.insert", {{"value", "4"}}, {k_alloc, k_move, k_replace, k_set, k_create, k_delete}},
        {single(bar1[1]), "voice.move", {{"voice", "2"}}, {k_alloc, k_move, k_replace, k_create, k_delete, k_set}},
        {single(bar1[1]), "chord.addPitch", {{"letter", "F"}}, {k_alloc, k_replace}},
        {single(bar1[1]), "marking.add", {{"kind", "accent"}}, {k_alloc, k_create, k_delete, k_set}},
        {single(bar1[1]), "beam.set", {{"mode", "none"}}, {k_set}},
        {range(d, d.score, 0, R(0), 0, R(1, 4)), "tuplet.createRange", {{"actual", "3"}, {"normal", "2"}}, rhythm},
    };
    for (const Case& c : cases) {
        INFO(c.id);
        auto r = run(d, c.sel, c.id, c.params);
        REQUIRE(r.ok);
        REQUIRE(r.s->last_change);
        for (std::size_t k : kinds(*r.s->last_change)) CHECK(c.allowed.count(k));
    }
}

TEST_CASE("SPEC-021-R-011 SPEC-021-R-229 failures give a place, plain words and no IDs") {
    Doc d = doc("4/4", 2);
    fill(d, 0, 0, 1, "3:2/8[ 8C4 8D4 8E4 ] 4F4 2G4");
    fill(d, 0, 0, 2, "2C3 2D3");
    std::vector<std::pair<Selection, std::pair<std::string, std::map<std::string, std::string>>>> cases{
        {range(d, d.score, 0, R(0), 0, R(1, 8)), {"time.delete", {}}},
        {single(item(d, d.score, 0, 0, 1)), {"voice.move", {{"voice", "2"}}}},
        {single(item(d, d.score, 0, 0, 1)), {"event.staffShift", {{"direction", "up"}}}},
    };
    for (auto& [sel, cmd] : cases) {
        auto r = run(d, sel, cmd.first, cmd.second);
        REQUIRE_FALSE(r.ok);
        const std::string text = message(r.s->last_failure);
        INFO(cmd.first << ": " << text);
        CHECK(r.s->last_failure.location.has_value());
        CHECK(text.find("bar 1") != std::string::npos);
        for (const char* word : {"transaction", "primitive", "ID", "voice stream", "segment", "fragment"})
            CHECK(text.find(word) == std::string::npos);
    }
}
