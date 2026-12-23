// Writing into the model: voice streams (SPEC-021-R-067), writes with
// overwrite semantics through notate (R-069 to R-072, R-074, R-076), the
// rhythm tidy (R-075, R-065), the decomposition (R-200, R-201, R-202) and
// Regroup rhythms (R-077). T-M02-02.
#include "rhythm_support.h"

#include "jubelle/editing/command.h"

#include <catch2/catch_test_macros.hpp>

using namespace rtest;

namespace {

std::vector<rh::SoundingItem> sounding(const Doc& d, const Score& s, std::size_t staff = 0, std::int64_t voice = 1) {
    return rh::sounding_form(s, rh::VoiceRef{d.flow, d.staves[staff], voice}, 0, d.bars.size() - 1).value();
}

Id first_event(const Doc& d, const Score& s, std::size_t bar, std::int64_t voice = 1) {
    const Id cell = cell_of(d, s, 0, bar);
    for (Id v : s.children(cell, Slot::cell_voices))
        if (std::get<VoiceData>(s.find(v)->data).number == voice) return s.children(v, Slot::voice_items).front();
    return Id();
}

std::vector<Primitive> regroup(const Doc& d, const Score& s, std::size_t first, std::size_t last, rh::Options o = {}) {
    auto r = rh::plan_regroup(s, d.flow, first, last, d.staves, o);
    REQUIRE(r);
    return *r;
}

Score applied(const Score& s, const std::vector<Primitive>& ps) {
    Score out = s;
    apply_all_to(out, ps);
    must_be_valid(out);
    return out;
}

} // namespace

TEST_CASE("SPEC-021-R-067 voice streams join tie chains and rest runs") {
    Doc d = doc("4/4", 2);
    fill(d, 0, 0, 1, "4C4~ 4C4 8r 8r 4E4~");
    fill(d, 0, 1, 1, "2E4 2r");
    auto bars = BarMap::build(d.score, d.flow).value();
    auto st = rh::read_stream(d.score, bars, rh::VoiceRef{d.flow, d.staves[0], 1}, 0, 1).value();
    REQUIRE(st.segments.size() == 4);
    CHECK(st.segments[0].kind == rh::SegmentKind::sound);
    CHECK(st.segments[0].length == R(1, 2));
    CHECK(st.segments[0].events.size() == 2);
    CHECK(st.segments[1].kind == rh::SegmentKind::rest);
    CHECK(st.segments[1].length == R(1, 4));
    CHECK(st.segments[2].kind == rh::SegmentKind::sound); // across the barline
    CHECK(st.segments[2].length == R(3, 4));
    CHECK(st.segments[3].length == R(1, 2));
    // Partial ties (only some notes of a chord tied) do not join events.
    Doc p = doc("4/4", 1);
    fill(p, 0, 0, 1, "2C4,E4 2C4,E4");
    {
        const Id voice = p.score.find(first_event(p, p.score, 0))->parent;
        const auto items = p.score.children(voice, Slot::voice_items);
        const Id from = std::get<EventData>(p.score.find(items[0])->data).notes[0];
        const Id to = std::get<EventData>(p.score.find(items[1])->data).notes[0];
        rtest::detail::set_tie(p.score, from, to);
    }
    must_be_valid(p.score);
    auto bars2 = BarMap::build(p.score, p.flow).value();
    auto st2 = rh::read_stream(p.score, bars2, rh::VoiceRef{p.flow, p.staves[0], 1}, 0, 0).value();
    CHECK(st2.segments.size() == 2);
    // Atomic blocks and absent voices.
    Doc t = doc("4/4", 2);
    fill(t, 0, 0, 1, "2C4 3:2/4[ 4C4 4D4 4E4 ]");
    auto bars3 = BarMap::build(t.score, t.flow).value();
    auto st3 = rh::read_stream(t.score, bars3, rh::VoiceRef{t.flow, t.staves[0], 1}, 0, 1).value();
    REQUIRE(st3.segments.size() == 3);
    CHECK(st3.segments[1].kind == rh::SegmentKind::atomic);
    CHECK(st3.segments[1].length == R(1, 2));
    CHECK(st3.segments[2].absent);
    auto st4 = rh::read_stream(t.score, bars3, rh::VoiceRef{t.flow, t.staves[0], 2}, 0, 0).value();
    CHECK(st4.segments.size() == 1);
    CHECK(st4.segments[0].kind == rh::SegmentKind::space);
    CHECK(st4.segments[0].absent);
}

TEST_CASE("SPEC-021-R-069 writing a quarter over a whole note: remainder as implicit rests") {
    Doc d = doc("4/4", 2);
    fill(d, 0, 0, 1, "1E4");
    const Id whole = first_event(d, d.score, 0);
    Score s = write(d, d.score, sound(d, R(0), R(1, 4)));
    CHECK(show(d, s) == "4 r4 r2 | R");
    // R-029 item 3: the overwritten note's identity is its attack: it is gone.
    CHECK(s.find(whole) == nullptr);
}

TEST_CASE("SPEC-021-R-076 a shortened note keeps its ID and its notes' IDs") {
    Doc d = doc("4/4", 2);
    fill(d, 0, 0, 1, "1E4");
    const Id whole = first_event(d, d.score, 0);
    const Id note_id = std::get<EventData>(d.score.find(whole)->data).notes.front();
    Score s = write(d, d.score, sound(d, R(1, 4), R(1, 2)));
    CHECK(show(d, s) == "4 2 r4 | R");
    CHECK(first_event(d, s, 0) == whole);
    CHECK(std::get<EventData>(s.find(whole)->data).notes.front() == note_id);
    CHECK(std::get<NoteData>(s.find(note_id)->data).pitch == pitch("E4"));
}

TEST_CASE("SPEC-021-R-069 ties across beats and bars; R-007 fragments tied on every note") {
    Doc d = doc("4/4", 3);
    fill(d, 0, 0, 1, "1E4");
    Score s = write(d, d.score, sound(d, R(3, 4), R(3, 4), "G4"));
    CHECK(show(d, s) == "2. 4~ | 2 r2 | R");
    Score t = write(d, d.score, sound(d, R(1, 8), R(1), "G4"));
    CHECK(show(d, t) == "8 8~ 4~ 2~ | 8 r8 r4 r2 | R");
    // A chord: every note tied.
    auto chord = sound(d, R(3, 4), R(1, 2), "C4");
    chord.notes.push_back(note("E4"));
    Score c = write(d, d.score, chord);
    CHECK(show(d, c) == "2. 4~ | 4 r4 r2 | R");
    CHECK(sounding(d, c)[1].pitches.size() == 2);
}

TEST_CASE("SPEC-021-R-069 writes in 6/8, 3/4, 12/8 and cut time") {
    Doc six = doc("6/8", 1);
    Score s = write(six, six.score, sound(six, R(1, 8), R(1, 4)));
    CHECK(show(six, s) == "r8 4 r4.");
    Doc three = doc("3/4", 2);
    Score t = write(three, three.score, sound(three, R(1, 4), R(1, 2)));
    CHECK(show(three, t) == "r4 2 | R");
    Score t2 = write(three, three.score, sound(three, R(1, 2), R(1, 2)));
    CHECK(show(three, t2) == "r2 4~ | 4 r4 r4");
    Doc twelve = doc("12/8", 1);
    Score u = write(twelve, twelve.score, sound(twelve, R(3, 8), R(3, 4)));
    CHECK(show(twelve, u) == "r4. 4.~ 4. r4.");
    Doc cut = doc("2/2", 1);
    Score v = write(cut, cut.score, sound(cut, R(1, 4), R(1, 2)));
    CHECK(show(cut, v) == "r4 2 r4");
}

TEST_CASE("SPEC-021-R-074 a typed value is kept when it fits in the bar") {
    Doc d = doc("4/4", 2);
    auto r = sound(d, R(1, 4), R(3, 4));
    r.typed = NotatedValue::make(BaseValue::half, 1).value();
    Score s = write(d, d.score, r);
    CHECK(show(d, s) == "r4 2. | R");
    // Without the typed value the engine ties at the half-bar (Q-21-09).
    Score t = write(d, d.score, sound(d, R(1, 4), R(3, 4)));
    CHECK(show(d, t) == "r4 4~ 2 | R");
    // A typed value that crosses the barline is split there only (R-029 item 4).
    auto x = sound(d, R(1, 2), R(1));
    x.typed = NotatedValue::make(BaseValue::whole, 0).value();
    Score u = write(d, d.score, x);
    CHECK(show(d, u) == "r2 2~ | 2 r2");
}

TEST_CASE("SPEC-021-R-073 DN-30: allowDottedAcrossHalfBar writes a dotted note across the half-bar") {
    Doc d = doc("4/4", 1);
    rh::Options o;
    o.dotted_across_half_bar = true;
    Score s = write(d, d.score, sound(d, R(1, 4), R(3, 8)), o);
    CHECK(show(d, s) == "r4 4. r8 r4");
    Score t = write(d, d.score, sound(d, R(1, 4), R(3, 8)));
    CHECK(show(d, t) == "r4 4~ 8 r8 r4");
}

TEST_CASE("SPEC-021-R-075 the tidy merges implicit rests and keeps explicit ones") {
    Doc d = doc("4/4", 1);
    fill(d, 0, 0, 1, "4C4 4D4 4E4 4F4");
    // Overwrite beat 2 with an explicit rest: the run is only explicit.
    Score s = write(d, d.score, rest(d, R(1, 4), R(1, 4)));
    CHECK(show(d, s) == "4 r4 4 4");
    // An eighth over beat 3: the remainder of the quarter is an implicit
    // rest; it is not adjacent to the explicit rest.
    Score t = write(d, s, sound(d, R(1, 2), R(1, 8), "G4"));
    CHECK(show(d, t) == "4 r4 8 r8 4");
    // An implicit remainder is written by the rest rules (R-071).
    Doc e = doc("4/4", 1);
    fill(e, 0, 0, 1, "2C4 2D4");
    Score u = write(e, e.score, sound(e, R(0), R(1, 8), "E4"));
    CHECK(show(e, u) == "8 r8 r4 2");
}

TEST_CASE("SPEC-021-R-065 a silent voice 1 is a bar rest and its cell goes (R-201)") {
    Doc d = doc("4/4", 2);
    fill(d, 0, 0, 1, "2C4 2D4");
    Score s = write(d, d.score, rest(d, R(0), R(1, 2)));
    CHECK(show(d, s) == "r2 2 | R");
    Score t = write(d, s, rest(d, R(1, 2), R(1, 2)));
    CHECK(show(d, t) == "R | R");
    CHECK(!cell_of(d, t, 0, 0).is_valid());
}

TEST_CASE("SPEC-021-R-075 item 3: an empty secondary voice disappears; R-029 item 6 creates one") {
    Doc d = doc("4/4", 1);
    fill(d, 0, 0, 1, "1C4");
    Score s = write(d, d.score, sound(d, R(1, 4), R(1, 4), "G4", 0, 2));
    CHECK(show(d, s, 0, 2) == "r4 4 r2");
    CHECK(show(d, s, 0, 1) == "1");
    // An implicit rest over the voice-2 note (no explicit rests): the voice
    // is removed.
    Score t = write(d, s, rest(d, R(1, 4), R(1, 4), 0, 2), {}, {}, false);
    CHECK(show(d, t, 0, 2) == "-");
    // An explicit rest keeps it.
    Score u = write(d, s, rest(d, R(1, 4), R(1, 4), 0, 2));
    CHECK(show(d, u, 0, 2) == "r4 r4 r2");
    // secondaryVoiceFill = spaces
    rh::Options sp;
    sp.secondary_fill_spaces = true;
    Score v = write(d, d.score, sound(d, R(1, 4), R(1, 4), "G4", 0, 2), sp);
    CHECK(show(d, v, 0, 2) == "s4 4 s2");
    // Writing into a bar that has no cell creates the cell (R-201).
    Doc e = doc("4/4", 2);
    Score w = write(e, e.score, sound(e, R(5, 4), R(1, 4), "G4", 0, 2));
    CHECK(show(e, w, 0, 2) == "- | r4 4 r2");
    CHECK(show(e, w, 0, 1) == "R | R");
    CHECK(cell_of(e, w, 0, 1).is_valid());
}

TEST_CASE("SPEC-021-R-029 item 3: overwriting a tie chain's attack turns the rest of the chain into rests") {
    Doc d = doc("4/4", 3);
    fill(d, 0, 0, 1, "2r 2C4~");
    fill(d, 0, 1, 1, "1C4~");
    fill(d, 0, 2, 1, "4C4 2.r");
    Score s = write(d, d.score, sound(d, R(1, 2), R(1, 4), "E4"));
    CHECK(show(d, s) == "r2 4 r4 | R | R");
    // Overwriting the middle of the chain shortens the note before the span;
    // the events after it sound again (their attack was not overwritten).
    Score t = write(d, d.score, sound(d, R(1), R(1, 4), "E4"));
    CHECK(show(d, t) == "r2 2 | 4 r4 r2 | 4 r2.");
}

TEST_CASE("SPEC-021-R-072 atomic blocks: a partial overwrite fails, a whole one replaces") {
    Doc d = doc("4/4", 1);
    fill(d, 0, 0, 1, "2C4 3:2/4[ 4C4 4D4 4E4 ]");
    auto partial = rh::plan_write(d.score, sound(d, R(3, 4), R(1, 4)), {});
    REQUIRE(!partial);
    CHECK(partial.error().reason == Reason::splits_atomic);
    Score s = write(d, d.score, sound(d, R(1, 2), R(1, 2)));
    CHECK(show(d, s) == "2 2");
    Score t = write(d, d.score, sound(d, R(0), R(1, 4)));
    CHECK(show(d, t) == "4 r4 3:2[4 4 4]");
}

TEST_CASE("SPEC-021-R-069 X-NOT-NOTATABLE and other refusals leave nothing written") {
    Doc d = doc("4/4", 1);
    auto r = rh::plan_write(d.score, sound(d, R(0), R(1, 5)), {});
    REQUIRE(!r);
    CHECK(r.error().reason == Reason::not_notatable);
    auto past = rh::plan_write(d.score, sound(d, R(3, 4), R(1, 2)), {});
    CHECK(!past);
    auto voice = rh::plan_write(d.score, sound(d, R(0), R(1, 4), "C4", 0, 9), {});
    REQUIRE(!voice);
    CHECK(voice.error().reason == Reason::voice_limit);
}

TEST_CASE("SPEC-021-R-068 writes follow the local meter of a staff, pickups and irregular bars") {
    Doc d = doc("3/4", 1, 2);
    // A local 6/8 on staff 2 (same bar duration, SPEC-001-R-034).
    LocalMeterChangeData lm{Anchor{d.bars[0], Rational(), 0}, meter("6/8")};
    const Id id = Id::from_value(d.score.allocator().next_value());
    apply_all_to(d.score, {AllocateIdsPrimitive{1}, CreatePrimitive{d.timelines[1], Slot::timeline_local_meters, 0,
                                                                     {{id, d.timelines[1], Slot::timeline_local_meters, lm}}}});
    must_be_valid(d.score);
    Score s = write(d, d.score, sound(d, R(1, 4), R(1, 2), "C4", 0));
    CHECK(show(d, s, 0) == "r4 2");
    Score t = write(d, d.score, sound(d, R(1, 4), R(1, 2), "C4", 1));
    CHECK(show(d, t, 1) == "r4 8~ 4.");
    Doc p = doc("4/4", 2, 1, R(1, 4));
    Score u = write(p, p.score, sound(p, R(0), R(1, 2)));
    CHECK(show(p, u) == "4~ | 4 r4 r2");
}

TEST_CASE("SPEC-021-R-201 a write uses one AllocateIds first and only the listed primitive kinds") {
    Doc d = doc("4/4", 2);
    fill(d, 0, 0, 1, "1E4");
    auto ps = rh::plan_write(d.score, sound(d, R(3, 4), R(3, 4)), {}).value();
    REQUIRE(!ps.empty());
    CHECK(std::holds_alternative<AllocateIdsPrimitive>(ps.front()));
    int allocations = 0;
    for (const auto& p : ps) {
        allocations += std::holds_alternative<AllocateIdsPrimitive>(p);
        CHECK(!std::holds_alternative<MovePrimitive>(p));
    }
    CHECK(allocations == 1);
    // Determinism (SPEC-021-INV-06): the same inputs give the same proposal.
    auto again = rh::plan_write(d.score, sound(d, R(3, 4), R(3, 4)), {}).value();
    CHECK(again == ps);
    // R-202: after the tidy, no ID is created by one primitive and deleted
    // by another.
    auto tidied = ps;
    REQUIRE(rh::tidy(d.score, tidied, {}, {}));
    std::set<Id> created, deleted;
    for (const auto& p : tidied)
        if (const auto* r = std::get_if<ReplaceItemsPrimitive>(&p)) {
            std::set<Id> olds, news;
            for (const auto& sub : r->old_items)
                for (const auto& o : sub) olds.insert(o.id);
            for (const auto& sub : r->new_items)
                for (const auto& o : sub) news.insert(o.id);
            for (Id id : news)
                if (!olds.count(id)) created.insert(id);
            for (Id id : olds)
                if (!news.count(id)) deleted.insert(id);
        }
    for (Id id : created) CHECK(!deleted.count(id));
}

TEST_CASE("SPEC-021-R-077 Regroup rhythms merges tie chains and splits values that hide the beat") {
    Doc d = doc("4/4", 2);
    fill(d, 0, 0, 1, "4C4~ 4C4 4D4~ 8D4~ 8D4");
    fill(d, 0, 1, 1, "4E4 4.F4 8r 4r");
    const Id first = first_event(d, d.score, 0);
    Score s = applied(d.score, regroup(d, d.score, 0, 1));
    CHECK(show(d, s) == "2 2 | 4 4~ 8 r8 r4");
    CHECK(first_event(d, s, 0) == first);            // R-007 merge: the first keeps its ID
    CHECK(sounding(d, s) == sounding(d, d.score));    // SPEC-021-INV-05
    // Idempotence (R-223): regrouping again changes nothing (R-003).
    CHECK(regroup(d, s, 0, 1).empty());
}

TEST_CASE("SPEC-021-R-077 Regroup rhythms regroups explicit rests and tuplet interiors, never removes tuplets") {
    Doc d = doc("4/4", 1);
    fill(d, 0, 0, 1, "1C4");
    fill(d, 0, 0, 2, "8r 8r 4r 2r");
    Score s = applied(d.score, regroup(d, d.score, 0, 0));
    CHECK(show(d, s, 0, 2) == "r1");
    Doc t = doc("4/4", 1);
    fill(t, 0, 0, 1, "2C4 3:2/4[ 4C4~ 4C4 4D4 ]");
    Score u = applied(t.score, regroup(t, t.score, 0, 0));
    CHECK(show(t, u) == "2 3:2[2 4]");
    CHECK(sounding(t, u) == sounding(t, t.score));
}

TEST_CASE("SPEC-021-R-077 chains whose later events carry their own data are left as they are") {
    Doc d = doc("4/4", 1);
    fill(d, 0, 0, 1, "4C4~ 4C4 2r");
    // A different notehead on the second note: the chain is kept.
    Score s = d.score;
    const Id ev2 = s.children(s.find(first_event(d, s, 0))->parent, Slot::voice_items)[1];
    const Id n2 = std::get<EventData>(s.find(ev2)->data).notes.front();
    {
        std::vector<Subtree> items;
        const Id voice = s.find(ev2)->parent;
        for (Id item : s.children(voice, Slot::voice_items)) {
            Subtree sub = subtree_of(s, item).value();
            for (Object& o : sub)
                if (o.id == n2) std::get<NoteData>(o.data).notehead = std::string("noteheadXBlack");
            items.push_back(sub);
        }
        apply_all_to(s, {make_replace_items(s, voice, items).value()});
    }
    CHECK(regroup(d, s, 0, 0).empty());
}

TEST_CASE("SPEC-021-R-077 Regroup rhythms through the pipeline: one step, undo restores, no-op makes none") {
    Harness h;
    CommandRegistry registry;
    REQUIRE(registry.add(rh::regroup_command()));
    PipelineStages stages;
    stages.rhythm_tidy = rh::tidy_stage();
    Pipeline pipeline(registry, *h.editor, stages);
    Selection sel;
    sel.kind = SelectionKind::range;
    sel.flow = h.ids.flow;
    sel.start = RangeEnd{h.ids.bar1, Rational()};
    sel.end = RangeEnd{h.ids.bar2, Rational()};
    sel.staves = {h.ids.staff};
    const std::string before = h.dump();
    // The fixture's whole note is already regular: nothing to do.
    auto none = pipeline.run("rhythm.regroup", sel, {});
    REQUIRE(none);
    CHECK(none->commit.outcome == CommitOutcome::no_step);
    // Make two tied halves and regroup them into the whole note again.
    {
        const Score s = h.score();
        auto items = subtree_of(s, h.ids.event).value();
        auto& e = std::get<EventData>(items.front().data);
        e.value = NoteValue{BaseValue::half, 0};
        const Id ev2 = Id::from_value(s.allocator().next_value());
        const Id n2 = Id::from_value(ev2.value() + 1);
        std::get<NoteData>(items.back().data).tie_target = n2;
        EventData second = e;
        second.notes = {n2};
        NoteData nd = std::get<NoteData>(items.back().data);
        nd.tie_target = Id();
        Subtree two{{ev2, h.ids.voice, Slot::voice_items, second}, {n2, ev2, Slot::event_notes, nd}};
        h.commit({AllocateIdsPrimitive{2}, make_replace_items(s, h.ids.voice, {items, two}).value()});
    }
    const std::string split = h.dump();
    REQUIRE(split != before);
    auto run = pipeline.run("rhythm.regroup", sel, {});
    REQUIRE(run);
    CHECK(run->commit.outcome == CommitOutcome::new_step);
    CHECK(h.editor->undo_name()->key == "regroup-rhythms");
    const Score after = h.score();
    must_be_valid(after);
    CHECK(std::get<EventData>(after.find(h.ids.event)->data).value == NoteValue{BaseValue::whole, 0});
    REQUIRE(h.editor->undo());
    CHECK(h.dump() == split);
    REQUIRE(h.editor->redo());
    CHECK(h.dump() == Harness::dump_of(after));
    // Not enabled without a range.
    CHECK(!pipeline.enabled("rhythm.regroup", Selection{}, {}));
}

TEST_CASE("SPEC-021-R-075 the tidy stage in the pipeline keeps the transaction minimal (R-202)") {
    Doc d = doc("4/4", 2);
    fill(d, 0, 0, 1, "1E4");
    auto ps = rh::plan_write(d.score, sound(d, R(0), R(1, 8)), {}).value();
    const auto untidied = ps;
    REQUIRE(rh::tidy(d.score, ps, {}, {}));
    Score s = applied(d.score, ps);
    CHECK(show(d, s) == "8 r8 r4 r2 | R");
    // One ReplaceItems for the one voice touched.
    int replaces = 0;
    for (const auto& p : ps) replaces += std::holds_alternative<ReplaceItemsPrimitive>(p);
    CHECK(replaces == 1);
    // Nothing to tidy leaves the primitives as they were.
    auto clean = rh::plan_write(d.score, sound(d, R(0), R(1)), {}).value();
    const auto copy = clean;
    REQUIRE(rh::tidy(d.score, clean, {}, {}));
    CHECK(clean == copy);
    (void)untidied;
}

TEST_CASE("SPEC-021-R-069 writes across barlines in 2/4, 9/8, 5/4 and 2+2+3/8 (rests by R-071)") {
    struct Row {
        const char* meter;
        const char* onset;
        const char* length;
        const char* expected;
    };
    const Row rows[] = {
        {"2/4", "1/4", "1/2", "r4 4~ | 4 r4"},
        {"9/8", "3/4", "3/4", "r4. r4. 4.~ | 4. r4. r4."},
        {"5/4", "1", "1/2", "r1 4~ | 4 r4 r4 r4 r4"},           // R-071 (a): no beat groups in 5/4 [confirm]
        {"2+2+3/8", "3/4", "3/8", "r4 r4 r4 8~ | 4 r4 r8 r8 r8"},
        {"6/8", "5/8", "1/4", "r4. r4 8~ | 8 r8 r8 r4."},
        {"12/8", "9/8", "3/4", "r4. r4. r4. 4.~ | 4. r4. r4. r4."},
    };
    for (const Row& r : rows) {
        INFO(r.meter << " at " << r.onset << " for " << r.length);
        Doc d = doc(r.meter, 2);
        auto parse = [](std::string t) {
            const auto slash = t.find('/');
            return slash == std::string::npos ? R(std::stoll(t)) : R(std::stoll(t.substr(0, slash)), std::stoll(t.substr(slash + 1)));
        };
        Score s = write(d, d.score, sound(d, parse(r.onset), parse(r.length)));
        CHECK(show(d, s) == r.expected);
    }
}
