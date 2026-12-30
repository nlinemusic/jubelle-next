// Copy, cut and paste (SPEC-021 section 10), T-M02-06: unit tests by
// requirement. Each test that commits checks validity, the incremental
// validator, R-231 and exact undo and redo (check_step).
#include "clip_support.h"

#include <catch2/catch_test_macros.hpp>
#include <map>
#include <set>
#include <string>
#include <vector>

using namespace ctest;

#define CHECK_STEP(session, before)                       \
    do {                                                  \
        const std::string why_ = check_step(session, before); \
        INFO(why_);                                       \
        CHECK(why_.empty());                              \
    } while (0)

namespace {

// A range selection of bars [b0, b1) (whole bars) on the given staves.
Selection bars_range(const Doc& d, const Score& s, std::size_t b0, std::size_t b1, std::vector<std::size_t> staves = {0}) {
    const auto list = s.children(d.flow, Slot::flow_bars);
    if (b1 < list.size()) return range(d, s, b0, Rational(), b1, Rational(), staves);
    const Rational end = s.find(list.back())->get<BarData>().actual_duration;
    return range(d, s, b0, Rational(), list.size() - 1, end, staves);
}

Selection at_bar(const Doc& d, const Score& s, std::size_t b, std::size_t staff = 0, Rational offset = Rational()) {
    return range(d, s, b, offset, b, offset.add(R(1, 16)).value(), {staff});
}

} // namespace

TEST_CASE("SPEC-021-R-099 paste at the same metrical position into the same meter reproduces the notation") {
    Doc d = doc("4/4", 4, 2);
    fill(d, 0, 0, 1, "4C4 8D4 8E4 4.F4 8G4");
    fill(d, 0, 1, 1, "2A4~ 4A4 4r");
    ClipSession s(d.score);
    s.selection = bars_range(d, s.score(), 0, 2);
    REQUIRE(s.copy());
    s.selection = at_bar(d, s.score(), 2);
    const Score before = s.score();
    REQUIRE(s.cmd("edit.paste"));
    CHECK_STEP(s, before);
    CHECK(music(d, s.score()) == "4C4 8D4 8E4 4.F4 8G4 | 2A4~ 4A4 4r | 4C4 8D4 8E4 4.F4 8G4 | 2A4~ 4A4 4r");
    // R-099 item 8: the pasted range is selected.
    CHECK(s.selection.kind == SelectionKind::range);
    CHECK(s.selection.start.bar == s.score().children(d.flow, Slot::flow_bars)[2]);
}

TEST_CASE("SPEC-021-R-099 paste across meters keeps values inside bars and ties across the destination's barlines") {
    // A 3/4 bar pasted at beat 3 of a 4/4 bar: the dotted half crosses the
    // barline and is split into tied notes; values that fit are kept.
    Doc d = doc("4/4", 4, 1, Rational(), {{2, "3/4"}});
    fill(d, 0, 2, 1, "2.G4");
    fill(d, 0, 3, 1, "4C4 4D4 4E4");
    ClipSession s(d.score);
    s.selection = bars_range(d, s.score(), 3, 4);
    REQUIRE(s.copy());
    s.selection = at_bar(d, s.score(), 0, 0, R(1, 2));
    Score before = s.score();
    REQUIRE(s.cmd("edit.paste"));
    CHECK_STEP(s, before);
    CHECK(music(d, s.score()) == "2r 4C4 4D4 | 4E4 4r 2r | 2.G4 | 4C4 4D4 4E4");
    s.selection = bars_range(d, s.score(), 2, 3);
    REQUIRE(s.copy());
    s.selection = at_bar(d, s.score(), 0, 0, R(1, 4));
    before = s.score();
    REQUIRE(s.cmd("edit.paste"));
    CHECK_STEP(s, before);
    CHECK(music(d, s.score()) == "4r 2.G4 | 4E4 4r 2r | 2.G4 | 4C4 4D4 4E4");
    s.selection = at_bar(d, s.score(), 0, 0, R(1, 2));
    before = s.score();
    REQUIRE(s.cmd("edit.paste"));
    CHECK_STEP(s, before);
    CHECK(music(d, s.score()) == "4r 4G4 2G4~ | 4G4 4r 2r | 2.G4 | 4C4 4D4 4E4");
}

TEST_CASE("SPEC-021-R-096 SPEC-021-R-100 a tie leaving the fragment is re-tied to the next note of equal pitch") {
    Doc d = doc("4/4", 4, 1);
    fill(d, 0, 0, 1, "2C4 2E4~");
    fill(d, 0, 1, 1, "1E4");
    fill(d, 0, 3, 1, "1E4");
    ClipSession s(d.score);
    s.selection = bars_range(d, s.score(), 0, 1);
    REQUIRE(s.copy());
    const auto frag = s.clipboard.get();
    std::size_t tie_outs = 0;
    for (const auto& p : frag->pieces) tie_outs += p.tie_out.size();
    CHECK(tie_outs == 1);
    s.selection = at_bar(d, s.score(), 2);
    const Score before = s.score();
    REQUIRE(s.cmd("edit.paste"));
    CHECK_STEP(s, before);
    CHECK(music(d, s.score()) == "2C4 2E4~ | 1E4 | 2C4 2E4~ | 1E4");
    // Pasted before a different pitch: left untied.
    Doc d2 = doc("4/4", 4, 1);
    fill(d2, 0, 1, 1, "1F4");
    ClipSession t(d2.score);
    t.clipboard.set(frag);
    t.selection = at_bar(d, t.score(), 0);
    REQUIRE(t.cmd("edit.paste"));
    CHECK(music(d2, t.score()) == "2C4 2E4 | 1F4 | R | R");
}

TEST_CASE("SPEC-021-R-100 a destination tie into the span is kept when the pasted note at its start has the pitch") {
    Doc d = doc("4/4", 4, 1);
    fill(d, 0, 0, 1, "2C4 2D4~");
    fill(d, 0, 1, 1, "1D4");
    fill(d, 0, 2, 1, "4D4 4E4 2F4");
    fill(d, 0, 3, 1, "4G4 4E4 2F4");
    ClipSession s(d.score);
    s.selection = bars_range(d, s.score(), 2, 3);
    REQUIRE(s.copy());
    s.selection = at_bar(d, s.score(), 1);
    Score before = s.score();
    REQUIRE(s.cmd("edit.paste"));
    CHECK_STEP(s, before);
    CHECK(music(d, s.score()) == "2C4 2D4~ | 4D4 4E4 2F4 | 4D4 4E4 2F4 | 4G4 4E4 2F4");
    s.selection = bars_range(d, s.score(), 3, 4);
    REQUIRE(s.copy());
    s.selection = at_bar(d, s.score(), 1);
    before = s.score();
    REQUIRE(s.cmd("edit.paste"));
    CHECK_STEP(s, before);
    CHECK(music(d, s.score()) == "2C4 2D4 | 4G4 4E4 2F4 | 4D4 4E4 2F4 | 4G4 4E4 2F4");
}

TEST_CASE("SPEC-021-R-099 tuplets, grace notes and markings are pasted; a tuplet across a barline fails the paste") {
    Doc d = doc("4/4", 4, 1);
    fill(d, 0, 0, 1, "3:2/8[ 8C4 8D4 8E4 ] 4F4 2G4");
    ClipSession s0(d.score);
    s0.selection = single(item(d, s0.score(), 0, 0, 1));
    REQUIRE(s0.cmd("marking.add", {{"kind", "staccato"}}));
    s0.selection = single(item(d, s0.score(), 0, 0, 2));
    REQUIRE(s0.cmd("grace.add", {{"pitches", "A4"}, {"position", "before"}, {"value", "8"}}));
    d.score = s0.score();
    ClipSession s(d.score);
    s.selection = bars_range(d, s.score(), 0, 1);
    REQUIRE(s.copy());
    s.selection = at_bar(d, s.score(), 2);
    const Score before = s.score();
    REQUIRE(s.cmd("edit.paste"));
    CHECK_STEP(s, before);
    CHECK(music(d, s.score(), 0) == "3:2[8C4 8D4 8E4] 4F4 g(8A4)2G4 | R | 3:2[8C4 8D4 8E4] 4F4 g(8A4)2G4 | R");
    const Id f4 = item(d, s.score(), 0, 2, 1);
    CHECK(s.score().find(f4)->get<EventData>().attachments.size() == 1);
    // Fresh IDs (R-099 item 7).
    CHECK(f4 != item(d, s.score(), 0, 0, 1));
    // The triplet would cross the barline: the whole paste fails.
    s.selection = at_bar(d, s.score(), 1, 0, R(7, 8));
    const std::string dump = Harness::dump_of(s.score());
    CHECK_FALSE(s.cmd("edit.paste"));
    CHECK(s.last_failure.reason == Reason::tuplet_crosses_bar);
    CHECK(s.last_failure.location.has_value());
    CHECK(Harness::dump_of(s.score()) == dump);
}

TEST_CASE("SPEC-021-R-099 a destination tuplet cut by the span fails with X-SPLITS-ATOMIC") {
    Doc d = doc("4/4", 2, 1);
    fill(d, 0, 0, 1, "4C4 4D4 2E4");
    fill(d, 0, 1, 1, "3:2/4[ 4C4 4D4 4E4 ] 2F4");
    ClipSession s(d.score);
    s.selection = range(d, s.score(), 0, Rational(), 0, R(1, 4));
    REQUIRE(s.copy());
    s.selection = at_bar(d, s.score(), 1, 0, R(1, 4));
    CHECK_FALSE(s.cmd("edit.paste"));
    CHECK(s.last_failure.reason == Reason::splits_atomic);
}

TEST_CASE("SPEC-021-R-099 past the end of the flow: refused with the offer to add bars; Add bars and paste appends them") {
    Doc d = doc("4/4", 2, 1);
    fill(d, 0, 0, 1, "1C4");
    fill(d, 0, 1, 1, "1D4");
    ClipSession s(d.score);
    s.selection = bars_range(d, s.score(), 0, 2);
    REQUIRE(s.copy());
    s.selection = at_bar(d, s.score(), 1);
    const std::string dump = Harness::dump_of(s.score());
    CHECK_FALSE(s.cmd("edit.paste"));
    CHECK(s.last_failure.reason == Reason::no_target);
    CHECK(Harness::dump_of(s.score()) == dump);
    CHECK(cl::past_end_message(s.last_failure).find("Add bars and paste") != std::string::npos);
    const Score before = s.score();
    REQUIRE(s.cmd("edit.paste", {{"appendBars", "on"}}));
    CHECK_STEP(s, before);
    CHECK(music(d, s.score()) == "1C4 | 1C4 | 1D4");
    CHECK(s.has_message("paste-bars-appended"));
}

TEST_CASE("SPEC-021-R-099 staves map by relative offset; staves past the last are left out and reported") {
    Doc d = doc("4/4", 2, 3);
    fill(d, 0, 0, 1, "1C4");
    fill(d, 2, 0, 1, "1E4");
    ClipSession s(d.score);
    s.selection = bars_range(d, s.score(), 0, 1, {0, 2});
    REQUIRE(s.copy());
    CHECK(s.clipboard.get()->staves.size() == 2);
    CHECK(s.clipboard.get()->staves[1].offset == 2);
    s.selection = at_bar(d, s.score(), 1, 1);
    const Score before = s.score();
    REQUIRE(s.cmd("edit.paste"));
    CHECK_STEP(s, before);
    CHECK(music(d, s.score(), 1) == "R | 1C4");
    CHECK(s.last_partial.has_value());
    CHECK(s.has_message("paste-staves-left-out"));
}

TEST_CASE("SPEC-021-R-099 voices: a fragment with voice 2 only leaves voice 1 alone; voice 1 is always overwritten") {
    Doc d = doc("4/4", 2, 1);
    fill(d, 0, 0, 1, "1C5");
    fill(d, 0, 0, 2, "2C4 2D4");
    fill(d, 0, 1, 1, "1G4");
    ClipSession s(d.score);
    cl::Filter v2 = cl::Filter::defaults();
    v2.voices = {2};
    s.selection = bars_range(d, s.score(), 0, 1);
    REQUIRE(s.copy(v2));
    s.selection = at_bar(d, s.score(), 1);
    Score before = s.score();
    REQUIRE(s.cmd("edit.paste"));
    CHECK_STEP(s, before);
    CHECK(music(d, s.score(), 0, 1) == "1C5 | 1G4");
    CHECK(music(d, s.score(), 0, 2) == "2C4 2D4 | 2C4 2D4");
    // Voice 1 only, onto a bar with voice 2: voice 2 untouched.
    cl::Filter v1 = cl::Filter::defaults();
    v1.voices = {1};
    s.selection = bars_range(d, s.score(), 0, 1);
    REQUIRE(s.copy(v1));
    s.selection = at_bar(d, s.score(), 1);
    before = s.score();
    REQUIRE(s.cmd("edit.paste"));
    CHECK_STEP(s, before);
    CHECK(music(d, s.score(), 0, 1) == "1C5 | 1C5");
    CHECK(music(d, s.score(), 0, 2) == "2C4 2D4 | 2C4 2D4");
}

TEST_CASE("SPEC-021-R-099 pitch: notes keep their concert pitch across transposing instruments; written mode keeps the written pitch") {
    Multi m = multi("4/4", 2, {"trumpet", "alto"});
    Doc& d = m.d;
    fill(d, 0, 0, 1, "2C4 2E4"); // concert pitches on the trumpet
    ClipSession s(d.score);
    s.selection = bars_range(d, s.score(), 0, 1, {0});
    REQUIRE(s.copy());
    s.selection = at_bar(d, s.score(), 0, 1);
    Score before = s.score();
    REQUIRE(s.cmd("edit.paste"));
    CHECK_STEP(s, before);
    CHECK(music(d, s.score(), 1) == "2C4 2E4 | R"); // sounding the same (R-099 item 5)
    s.selection = at_bar(d, s.score(), 1, 1);
    before = s.score();
    REQUIRE(s.cmd("edit.pasteSpecial", {{"pitch", "written"}}));
    CHECK_STEP(s, before);
    // Written D4 on the trumpet (concert C4) is written D4 on the alto:
    // concert F3; E4 (written F#4) becomes concert A3.
    CHECK(music(d, s.score(), 1) == "2C4 2E4 | 2F3 2A3");
}

TEST_CASE("SPEC-021-R-101 SPEC-021-R-012 pitched notes onto a percussion staff are left out and reported") {
    Multi m = multi("4/4", 2, {"piano", "drums"});
    Doc& d = m.d;
    fill(d, 0, 0, 1, "4C4 4D4 2E4");
    ClipSession s(d.score);
    s.selection = bars_range(d, s.score(), 0, 1, {0});
    REQUIRE(s.copy());
    s.selection = at_bar(d, s.score(), 0, 1);
    REQUIRE(s.cmd("edit.paste"));
    CHECK_FALSE(s.last_change); // only rests were left: nothing changed (R-003)
    REQUIRE(s.last_partial.has_value());
    CHECK(s.last_partial->left_out == 3);
    CHECK(s.last_partial->first_locations.size() == 3);
    CHECK(s.last_partial->first_locations[0].find("bar 1") != std::string::npos);
    CHECK(s.has_message("paste-partial"));
    CHECK(music(d, s.score(), 1) == "R | R");
}

TEST_CASE("SPEC-021-R-101 a span where the player holds another instrument fails with X-INACTIVE-INSTRUMENT") {
    Multi m = multi("4/4", 3, {"piano", "trumpet"});
    Doc& d = m.d;
    fill(d, 0, 0, 1, "1C4");
    // The trumpet player changes to a second instrument (flugelhorn) at bar 2.
    Score& sc = d.score;
    const Id flugel = Id::from_value(sc.allocator().next_value());
    apply_all_to(sc, {AllocateIdsPrimitive{3}});
    const Id fstaff = Id::from_value(flugel.value() + 1), ch = Id::from_value(flugel.value() + 2);
    InstrumentData fd;
    fd.type_id = "test.flugelhorn";
    fd.name_full = "Flugelhorn";
    fd.name_short = "Flg.";
    fd.staves = {fstaff};
    apply_all_to(sc, {CreatePrimitive{m.players[1], Slot::player_instruments, 1, {{flugel, m.players[1], Slot::player_instruments, fd},
                                                                                   {fstaff, flugel, Slot::instrument_staves, StaffData{}}}}});
    InstrumentChangeData change;
    change.player = m.players[1];
    change.instrument = flugel;
    change.position = Anchor{d.bars[1], Rational(), 0};
    apply_all_to(sc, {CreatePrimitive{d.flow, Slot::flow_instrument_changes, sc.children(d.flow, Slot::flow_instrument_changes).size(),
                                      {{ch, d.flow, Slot::flow_instrument_changes, change}}}});
    ClipSession s(sc);
    s.selection = bars_range(d, s.score(), 0, 1, {0});
    REQUIRE(s.copy());
    s.selection = at_bar(d, s.score(), 1, 1);
    CHECK_FALSE(s.cmd("edit.paste"));
    CHECK(s.last_failure.reason == Reason::inactive_instrument);
    s.selection = at_bar(d, s.score(), 0, 1);
    CHECK(s.cmd("edit.paste"));
}

TEST_CASE("SPEC-021-R-098 Cut is one step labelled Cut; the clipboard holds the music; paste puts it back") {
    Doc d = doc("4/4", 3, 1);
    fill(d, 0, 0, 1, "4C4 4D4 2E4");
    fill(d, 0, 1, 1, "1F4");
    ClipSession s(d.score);
    const std::string original = Harness::dump_of(s.score());
    s.selection = bars_range(d, s.score(), 0, 2);
    Score before = s.score();
    REQUIRE(s.cut());
    CHECK_STEP(s, before);
    CHECK(s.run->editor->undo_name()->key == "cut");
    CHECK(music(d, s.score()) == "R | R | R");
    REQUIRE(s.clipboard.get());
    // R-223: cut then paste at the same place gives the same music (IDs differ).
    s.selection = at_bar(d, s.score(), 0);
    before = s.score();
    REQUIRE(s.cmd("edit.paste"));
    CHECK_STEP(s, before);
    CHECK(music(d, s.score()) == "4C4 4D4 2E4 | 1F4 | R");
    REQUIRE(s.run->editor->undo());
    REQUIRE(s.run->editor->undo());
    CHECK(Harness::dump_of(s.score()) == original);
}

TEST_CASE("SPEC-021-R-098 SPEC-021-R-020 Cut with a voice filter deletes only what was copied") {
    Doc d = doc("4/4", 2, 1);
    fill(d, 0, 0, 1, "1C5");
    fill(d, 0, 0, 2, "2C4 2D4");
    ClipSession s(d.score);
    s.selection = bars_range(d, s.score(), 0, 1);
    const Score before = s.score();
    REQUIRE(s.cut({{"filterVoices", "2"}}));
    CHECK_STEP(s, before);
    CHECK(music(d, s.score(), 0, 1) == "1C5 | R");
    CHECK(s.clipboard.get()->staves[0].voices == std::vector<std::int64_t>{2});
}

TEST_CASE("SPEC-021-R-097 copy of a list: unselected events become rests; a list of markings copies relative positions") {
    Doc d = doc("4/4", 3, 1);
    fill(d, 0, 0, 1, "4C4 4D4 4E4 4F4");
    ClipSession s(d.score);
    const Score sc = s.score();
    s.selection = list({item(d, sc, 0, 0, 0), item(d, sc, 0, 0, 2)});
    REQUIRE(s.copy());
    CHECK(s.clipboard.get()->kind == cl::FragmentKind::list);
    CHECK(s.clipboard.get()->duration == R(3, 4));
    s.selection = at_bar(d, s.score(), 1);
    Score before = s.score();
    REQUIRE(s.cmd("edit.paste"));
    CHECK_STEP(s, before);
    CHECK(music(d, s.score()) == "4C4 4D4 4E4 4F4 | 4C4 4r 4E4 4r | R");
    // Markings: accents on the first and third notes, copied as a list.
    s.selection = list({item(d, s.score(), 0, 0, 0), item(d, s.score(), 0, 0, 2)});
    REQUIRE(s.cmd("marking.add", {{"kind", "accent"}}));
    const Score sc2 = s.score();
    const Id a1 = sc2.find(item(d, sc2, 0, 0, 0))->get<EventData>().attachments.front();
    const Id a2 = sc2.find(item(d, sc2, 0, 0, 2))->get<EventData>().attachments.front();
    s.selection = list({a1, a2});
    REQUIRE(s.copy());
    CHECK(s.clipboard.get()->markings_only);
    s.selection = single(item(d, s.score(), 0, 1, 0));
    before = s.score();
    REQUIRE(s.cmd("edit.paste"));
    CHECK_STEP(s, before);
    const Score sc3 = s.score();
    CHECK(sc3.find(item(d, sc3, 0, 1, 0))->get<EventData>().attachments.size() == 1);
    CHECK(sc3.find(item(d, sc3, 0, 1, 2))->get<EventData>().attachments.size() == 1);
    CHECK(music(d, sc3) == "4C4 4D4 4E4 4F4 | 4C4 4r 4E4 4r | R");
}

TEST_CASE("SPEC-021-R-104 one copied accent pasted onto twenty notes gives twenty accents") {
    Doc d = doc("4/4", 6, 1);
    for (std::size_t b = 0; b < 5; ++b) fill(d, 0, b, 1, "4C4 4D4 4E4 4F4");
    ClipSession s(d.score);
    s.selection = single(item(d, s.score(), 0, 0, 0));
    REQUIRE(s.cmd("marking.add", {{"kind", "accent"}}));
    const Id accent = s.score().find(item(d, s.score(), 0, 0, 0))->get<EventData>().attachments.front();
    s.selection = single(accent);
    REQUIRE(s.copy());
    s.selection = range(d, s.score(), 0, R(1, 4), 5, Rational());
    const Score before = s.score();
    REQUIRE(s.cmd("edit.paste"));
    CHECK_STEP(s, before);
    std::size_t count = 0;
    for (std::size_t b = 0; b < 5; ++b)
        for (Id e : items(d, s.score(), 0, b)) count += s.score().find(e)->get<EventData>().attachments.size();
    CHECK(count == 20);
}

TEST_CASE("SPEC-021-R-096 spanners: time-anchored ones are clipped to the range end; half-copied slurs are dropped") {
    Doc d = doc("4/4", 4, 1);
    fill(d, 0, 0, 1, "4C4 4D4 4E4 4F4");
    fill(d, 0, 1, 1, "4G4 4A4 4C5 4D5");
    Score& sc = d.score;
    auto note = [&](std::size_t bar, std::size_t i) { return sc.find(item(d, sc, 0, bar, i))->get<EventData>().notes.front(); };
    add_slur(d, note(0, 0), note(0, 2)); // inside bar 1
    add_slur(d, note(0, 3), note(1, 1)); // leaves bar 1
    add_hairpin(d, 0, 0, R(1, 2), 1, R(1, 2)); // from beat 3 into bar 2
    add_staff_item(d, 0, 0, R(1, 4), staff_text("dolce"));
    add_staff_item(d, 0, 0, Rational(), dynamic(DynamicKind::p));
    {
        auto v = find_document_violations(sc);
        REQUIRE(v);
        INFO((v->empty() ? std::string() : std::string(v->front().what.view())));
        REQUIRE(v->empty());
    }
    ClipSession s(sc);
    s.selection = bars_range(d, s.score(), 0, 1);
    REQUIRE(s.copy());
    std::size_t sp = 0, staff_items = 0;
    for (const auto& p : s.clipboard.get()->pieces) {
        if (p.role == cl::PieceRole::spanner) {
            ++sp;
            if (std::holds_alternative<Hairpin>(p.tree.front().get<SpannerData>().content)) CHECK(p.length == R(1, 2));
        }
        if (p.role == cl::PieceRole::staff_item) ++staff_items;
    }
    CHECK(sp == 2);
    CHECK(staff_items == 2);
    s.selection = at_bar(d, s.score(), 2);
    const Score before = s.score();
    REQUIRE(s.cmd("edit.paste"));
    CHECK_STEP(s, before);
    CHECK(spanners(d, s.score()).size() == 5);
    CHECK(s.score().children(d.timelines[0], Slot::timeline_attachments).size() == 4);
    // The pasted slur joins the pasted notes.
    const Score after = s.score();
    const auto& slur = after.find(spanners(d, after)[3])->get<SpannerData>();
    CHECK(slur.ends.start.element == after.find(item(d, after, 0, 2, 0))->get<EventData>().notes.front());
}

TEST_CASE("SPEC-021-R-102 paste special: markings only attaches the phrasing without changing notes") {
    Doc d = doc("4/4", 2, 2);
    fill(d, 0, 0, 1, "4C5 4D5 4E5 4F5");
    fill(d, 1, 0, 1, "4C4 4D4 2E4");
    ClipSession s0(d.score);
    s0.selection = list({item(d, s0.score(), 0, 0, 0), item(d, s0.score(), 0, 0, 1), item(d, s0.score(), 0, 0, 3)});
    REQUIRE(s0.cmd("marking.add", {{"kind", "staccato"}}));
    d.score = s0.score();
    add_staff_item(d, 0, 0, Rational(), dynamic(DynamicKind::f));
    ClipSession s(d.score);
    s.selection = bars_range(d, s.score(), 0, 1, {0});
    REQUIRE(s.copy());
    s.selection = at_bar(d, s.score(), 0, 1);
    const std::string notes_before = music(d, s.score(), 1);
    const Score before = s.score();
    REQUIRE(s.cmd("edit.pasteSpecial", {{"categories", "articulations,dynamics"}}));
    CHECK_STEP(s, before);
    const Score after = s.score();
    CHECK(music(d, after, 1) == notes_before);
    CHECK(after.find(item(d, after, 1, 0, 0))->get<EventData>().attachments.size() == 1);
    CHECK(after.find(item(d, after, 1, 0, 1))->get<EventData>().attachments.size() == 1);
    CHECK(after.find(item(d, after, 1, 0, 2))->get<EventData>().attachments.empty());
    CHECK(after.children(d.timelines[1], Slot::timeline_attachments).size() == 1);
    // The fourth staccato had no counterpart (the half note covers beat 4).
    REQUIRE(s.last_partial.has_value());
    CHECK(s.last_partial->left_out == 1);
}

TEST_CASE("SPEC-021-R-102 paste special: voiceMap moves voice 1 to voice 2") {
    Doc d = doc("4/4", 2, 1);
    fill(d, 0, 0, 1, "2C4 2D4");
    fill(d, 0, 1, 1, "1G4");
    ClipSession s(d.score);
    s.selection = bars_range(d, s.score(), 0, 1);
    REQUIRE(s.copy());
    s.selection = at_bar(d, s.score(), 1);
    const Score before = s.score();
    REQUIRE(s.cmd("edit.pasteSpecial", {{"voiceMap", "1:2,2:1"}}));
    CHECK_STEP(s, before);
    CHECK(music(d, s.score(), 0, 1) == "2C4 2D4 | 1G4");
    CHECK(music(d, s.score(), 0, 2) == "- | 2C4 2D4");
    CHECK_FALSE(s.cmd("edit.pasteSpecial", {{"voiceMap", "1:2"}})); // two voices onto voice 2
}

TEST_CASE("SPEC-021-R-102 paste special: mergeChords adds pitches where the rhythm matches and refuses a different rhythm") {
    Doc d = doc("4/4", 3, 1);
    fill(d, 0, 0, 1, "4E4 4F4 2G4");
    fill(d, 0, 1, 1, "4C4 4D4 2r");
    fill(d, 0, 2, 1, "2C4 2D4");
    ClipSession s(d.score);
    s.selection = bars_range(d, s.score(), 0, 1);
    REQUIRE(s.copy());
    s.selection = at_bar(d, s.score(), 1);
    const Score before = s.score();
    REQUIRE(s.cmd("edit.pasteSpecial", {{"mode", "mergeChords"}}));
    CHECK_STEP(s, before);
    CHECK(music(d, s.score()) == "4E4 4F4 2G4 | 4C4,E4 4D4,F4 2G4 | 2C4 2D4");
    s.selection = at_bar(d, s.score(), 2);
    CHECK_FALSE(s.cmd("edit.pasteSpecial", {{"mode", "mergeChords"}}));
    CHECK(s.last_failure.location.has_value());
}

TEST_CASE("SPEC-021-R-102 paste special: insert shifts the destination later") {
    Doc d = doc("4/4", 4, 1);
    fill(d, 0, 0, 1, "4C4 4D4 2r");
    fill(d, 0, 1, 1, "1G4");
    ClipSession s(d.score);
    s.selection = range(d, s.score(), 0, Rational(), 0, R(1, 2));
    REQUIRE(s.copy());
    s.selection = at_bar(d, s.score(), 1);
    s.prefs["rippleBoundary"] = "endOfFlow";
    const Score before = s.score();
    const bool inserted = s.cmd("edit.pasteSpecial", {{"mode", "insert"}});
    INFO(reason_id(s.last_failure.reason) << " code " << static_cast<int>(s.last_failure.code));
    REQUIRE(inserted);
    CHECK_STEP(s, before);
    CHECK(music(d, s.score()) == "4C4 4D4 2r | 4C4 4D4 2G4~ | 2G4 2r | R");
}

TEST_CASE("SPEC-021-R-102 paste special: times = n pastes end to end in one step") {
    Doc d = doc("4/4", 4, 1);
    fill(d, 0, 0, 1, "2C4 2D4~");
    ClipSession s(d.score);
    s.selection = range(d, s.score(), 0, Rational(), 0, R(1));
    REQUIRE(s.copy());
    s.selection = at_bar(d, s.score(), 1);
    const Score before = s.score();
    REQUIRE(s.cmd("edit.pasteSpecial", {{"times", "3"}}));
    CHECK_STEP(s, before);
    // The tie leaving each copy goes nowhere: the next copy starts on C.
    CHECK(music(d, s.score()) == "2C4 2D4 | 2C4 2D4 | 2C4 2D4 | 2C4 2D4");
    CHECK(s.run->editor->history().current() != 0);
}

TEST_CASE("SPEC-021-R-103 Repeat selection pastes a range after itself and repeats markings at the next event") {
    Doc d = doc("4/4", 4, 1);
    fill(d, 0, 0, 1, "4C4 4D4 2E4");
    ClipSession s(d.score);
    s.selection = bars_range(d, s.score(), 0, 1);
    Score before = s.score();
    REQUIRE(s.cmd("edit.repeatSelection"));
    CHECK_STEP(s, before);
    CHECK(music(d, s.score()) == "4C4 4D4 2E4 | 4C4 4D4 2E4 | R | R");
    CHECK(s.run->editor->undo_name()->key == "repeat-selection");
    s.selection = single(item(d, s.score(), 0, 0, 0));
    REQUIRE(s.cmd("marking.add", {{"kind", "accent"}}));
    const Id accent = s.score().find(item(d, s.score(), 0, 0, 0))->get<EventData>().attachments.front();
    s.selection = single(accent);
    before = s.score();
    REQUIRE(s.cmd("edit.repeatSelection"));
    CHECK_STEP(s, before);
    CHECK(s.score().find(item(d, s.score(), 0, 0, 1))->get<EventData>().attachments.size() == 1);
    // At the end of the flow: refused without appendBars, appended with it.
    s.selection = bars_range(d, s.score(), 3, 4);
    CHECK_FALSE(s.cmd("edit.repeatSelection"));
    before = s.score();
    REQUIRE(s.cmd("edit.repeatSelection", {{"appendBars", "on"}}));
    CHECK_STEP(s, before);
    CHECK(s.score().children(d.flow, Slot::flow_bars).size() == 5);
}

TEST_CASE("SPEC-021-R-201 a paste uses only Create, ReplaceItems per cell, Set and the deletions its overwrite needs") {
    Doc d = doc("4/4", 4, 2);
    fill(d, 0, 0, 1, "4C4 4D4 2E4~");
    fill(d, 0, 1, 1, "2E4 2F4");
    fill(d, 1, 0, 1, "1G3");
    fill(d, 0, 2, 1, "1A4");
    add_staff_item(d, 0, 0, Rational(), dynamic(DynamicKind::f));
    ClipSession s(d.score);
    s.selection = bars_range(d, s.score(), 0, 2, {0, 1});
    REQUIRE(s.copy());
    s.selection = at_bar(d, s.score(), 2);
    const Score before = s.score();
    REQUIRE(s.cmd("edit.paste"));
    REQUIRE(s.last_change);
    const auto kinds = primitive_kinds(*s.last_change);
    CHECK_FALSE(kinds.count("Move"));
    for (const std::string& k : kinds) CHECK((k == "Create" || k == "ReplaceItems" || k == "Set" || k == "AllocateIds" || k == "Delete"));
    // One ReplaceItems per voice.
    std::set<Id> voices;
    for (const Primitive& p : s.last_change->primitives)
        if (const auto* r = std::get_if<ReplaceItemsPrimitive>(&p)) CHECK(voices.insert(r->voice).second);
    // One AllocateIds, first (R-200).
    CHECK(std::holds_alternative<AllocateIdsPrimitive>(s.last_change->primitives.front()));
    CHECK_STEP(s, before);
}

TEST_CASE("SPEC-021-R-229 SPEC-021-R-011 paste messages are plain language with a location and no technical terms") {
    Doc d = doc("4/4", 2, 1);
    fill(d, 0, 0, 1, "1C4");
    ClipSession s(d.score);
    s.selection = bars_range(d, s.score(), 0, 2);
    REQUIRE(s.copy());
    s.selection = at_bar(d, s.score(), 1);
    REQUIRE_FALSE(s.cmd("edit.paste"));
    const std::string texts[] = {cl::past_end_message(s.last_failure), message(s.last_failure), cl::refusal_message(cl::Refusal::newer_version),
                                 cl::refusal_message(cl::Refusal::malformed)};
    CHECK(texts[0].find("bar 2") != std::string::npos);
    for (const std::string& t : texts) {
        INFO(t);
        for (const char* term : {"transaction", "primitive", " ID", "voice stream", "fragment", "segment", "JSON", "package"})
            CHECK(t.find(term) == std::string::npos);
    }
}

TEST_CASE("SPEC-021-R-020 the selection filter's names and defaults") {
    const cl::Filter f = cl::Filter::defaults();
    CHECK(f.voices.size() == 8);
    CHECK(f.has(cl::Category::notes_rests));
    CHECK_FALSE(f.has(cl::Category::breaks));
    CHECK_FALSE(f.has(cl::Category::playback_passages));
    CHECK_FALSE(f.has(cl::Category::link_markers));
    auto g = cl::Filter::from_parameters({{"filterVoices", "1,3"}, {"filterCategories", "notes,ties,slurs"}});
    REQUIRE(g);
    CHECK(g->voices == std::set<std::int64_t>{1, 3});
    CHECK(g->categories.size() == 3);
    CHECK_FALSE(cl::Filter::from_parameters({{"filterVoices", "9"}}));
    CHECK_FALSE(cl::Filter::from_parameters({{"filterCategories", "everything"}}));
    for (int k = 0; k <= static_cast<int>(cl::Category::link_markers); ++k) {
        const auto c = static_cast<cl::Category>(k);
        CHECK(cl::category_of(cl::category_name(c)) == c);
    }
}

TEST_CASE("SPEC-021-R-096 copy refuses a range that cuts a tuplet (R-023) and copies nothing from an empty selection") {
    Doc d = doc("4/4", 2, 1);
    fill(d, 0, 0, 1, "3:2/4[ 4C4 4D4 4E4 ] 2F4");
    ClipSession s(d.score);
    auto f = cl::copy(s.score(), range(d, s.score(), 0, R(1, 4), 0, R(3, 4)));
    REQUIRE_FALSE(f);
    CHECK(f.error().reason == Reason::splits_atomic);
    CHECK_FALSE(cl::copy(s.score(), Selection{}));
    // Copy changes nothing.
    const std::string dump = Harness::dump_of(s.score());
    REQUIRE(cl::copy(s.score(), bars_range(d, s.score(), 0, 1)));
    CHECK(Harness::dump_of(s.score()) == dump);
}
