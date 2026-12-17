// Tests of spanners (SPEC-001 section 5.9): kinds with their anchors and
// scopes, extents, and the invariants INV-013, INV-030, INV-031 and the rules
// R-086 to R-089, R-221. T-M01-06d.
#include "../attachments/marking_support.h"

#include <catch2/catch_test_macros.hpp>

using namespace jm_test;

TEST_CASE("SPEC-001-R-083 SPEC-001-R-085 SPEC-001-R-022 every spanner kind with its anchors and scope",
          "[model][spanner]") {
    MarkFixture fx;
    MarkDoc& d = fx.d;
    const auto f0 = fx.quarters(fx.flute_staff, 0);
    const auto up = fx.quarters(fx.upper, 0);
    const auto low = fx.quarters(fx.lower, 0);
    const Id n0 = fx.note_of(f0[0]);
    const Id n1 = fx.note_of(f0[1]);
    const Id n3 = fx.note_of(f0[3]);
    using S = SpannerScope;
    // Note- and event-anchored kinds.
    d.span(fx.flow, spanner_data(Slur{}, note_ends(n0, n3), S::instrument));
    d.span(fx.flow, spanner_data(Slur{CurveDirection::up, LineStyle::dashed}, event_ends(f0[0], f0[2]), S::instrument));
    // Nested slurs (a phrase over slurs) are allowed.
    d.span(fx.flow, spanner_data(Slur{}, event_ends(f0[0], f0[1]), S::instrument));
    Glissando g;
    g.text = "gliss.";
    g.line = LineStyle::wavy;
    g.playback = GlissandoPlayback::chromatic;
    g.start = GlissandoStart{true, rat(1, 2)};
    g.speed = SpeedCurve::accelerating;
    d.span(fx.flow, spanner_data(g, note_ends(n1, n3), S::instrument));
    d.span(fx.flow, spanner_data(HammerOn{}, note_ends(n0, n1), S::staff));
    d.span(fx.flow, spanner_data(PullOff{std::string("p.o.")}, note_ends(n1, fx.note_of(f0[2])), S::staff));
    d.span(fx.flow, spanner_data(StaffArpeggio{ArpeggioDirection::up}, event_ends(up[0], low[0]), S::instrument));
    d.span(fx.flow, spanner_data(CrossStaffTremolo{3}, event_ends(up[2], low[3]), S::instrument));
    // Time-anchored kinds.
    d.span(fx.flow, spanner_data(Hairpin{HairpinKind::diminuendo, true, HairpinStyle::text, DynamicKind::pp},
                                 time_ends(fx.at(0), fx.at(1)), S::staff, fx.flute_staff, 1));
    d.span(fx.flow, spanner_data(OctaveLine{OctaveKind::quindicesima_bassa}, time_ends(fx.at(0), fx.at(2)), S::staff, fx.lower));
    Pedal pedal;
    pedal.changes = {fx.at(1), fx.at(1, rat(1, 2))};
    d.span(fx.flow, spanner_data(pedal, time_ends(fx.at(0), fx.at(3)), S::staff, fx.lower));
    GenericLine rit;
    rit.start_text = "rit.";
    rit.end = LineEnd::hook_down;
    rit.line = LineStyle::dashed;
    d.span(fx.flow, spanner_data(rit, time_ends(fx.at(2), fx.at(3, rat(1))), S::system));
    d.span(fx.flow, spanner_data(GenericLine{std::string("let ring"), {}, {}, LineEnd::none, LineStyle::dotted},
                                 time_ends(fx.at(1), fx.at(2)), S::staff, fx.flute_staff));
    d.span(fx.flow, spanner_data(SlashRegion{}, time_ends(fx.at(2), fx.at(3)), S::staff, fx.flute_staff));
    CHECK(valid_all(d.score));
    CHECK(d.score.children(fx.flow, Slot::flow_spanners).size() == 14);

    // A kind with the wrong anchors or scope, a voice where the kind has
    // none, a time anchor naming an element: refused by the value check.
    const std::vector<SpannerData> bad = {
        spanner_data(Hairpin{}, note_ends(n0, n1), S::staff),
        spanner_data(Slur{}, time_ends(fx.at(0), fx.at(1)), S::instrument),
        spanner_data(Slur{}, note_ends(n0, n1), S::staff),
        spanner_data(Glissando{}, event_ends(f0[0], f0[1]), S::instrument),
        spanner_data(OctaveLine{}, time_ends(fx.at(0), fx.at(1)), S::staff, fx.flute_staff, 1),
        spanner_data(TrillLine{}, time_ends(fx.at(0), fx.at(1)), S::voice, fx.flute_staff),
        spanner_data(OctaveLine{}, time_ends(fx.at(0), fx.at(1)), S::staff),
        spanner_data(GenericLine{}, time_ends(fx.at(0), fx.at(1)), S::system, fx.flute_staff),
        spanner_data(Slur{CurveDirection::automatic, LineStyle::wavy}, note_ends(n0, n1), S::instrument),
        spanner_data(Glissando{GlissandoKind::slide, LineStyle::dashed, {}, GlissandoPlayback::automatic, {}, SpeedCurve::linear},
                     note_ends(n0, n1), S::instrument),
        spanner_data(Glissando{GlissandoKind::glissando, LineStyle::solid, {}, GlissandoPlayback::automatic,
                               GlissandoStart{true, rat(19, 20)}, SpeedCurve::linear},
                     note_ends(n0, n1), S::instrument),
        spanner_data(CrossStaffTremolo{6}, event_ends(up[0], low[0]), S::instrument),
    };
    for (const SpannerData& s : bad) {
        CHECK(create_error(d, fx.flow, Slot::flow_spanners, s) == ErrorCode::model_precondition);
    }
    SpannerData with_element = spanner_data(OctaveLine{}, time_ends(fx.at(0), fx.at(1)), S::staff, fx.flute_staff);
    with_element.ends.start.element = n0;
    CHECK(create_error(d, fx.flow, Slot::flow_spanners, with_element) == ErrorCode::model_precondition);
    // Common properties as for attachments (R-064).
    const Id slur = d.score.children(fx.flow, Slot::flow_spanners)[0];
    d.set(slur, Property::spanner_placement, Placement::above);
    d.set(slur, Property::spanner_colour, std::optional<Colour>(Colour{1, 2, 3, 4}));
    d.set(slur, Property::spanner_layout_scope, LayoutScope{LayoutScopeKind::score_only, {}});
    d.set(slur, Property::spanner_playback, PlaybackOverrides{{"legato", rat(1)}});
    d.set(slur, Property::spanner_visible, false);
    CHECK(valid_all(d.score));
    CHECK(violates_all(apply_primitive(d.score, make_set(d.score, slur, Property::spanner_layout_scope,
                                LayoutScope{LayoutScopeKind::explicit_set, {fx.flow}})
                           .value()).value(), "SPEC-001-INV-003"));
    // The rules table.
    CHECK(rules_allow(spanner_rules(SpannerKind::slur), AnchorKind::event));
    CHECK_FALSE(rules_allow(spanner_rules(SpannerKind::glissando), AnchorKind::event));
    CHECK(spanner_rules(SpannerKind::hammer_on).pitched);
    CHECK(spanner_rules(SpannerKind::ossia).bar_aligned);
    CHECK(spanner_rules(SpannerKind::trill_line).voice == VoiceUse::required);
}

TEST_CASE("SPEC-001-R-084 SPEC-001-INV-030 time ranges are half-open with start < end; note "
          "and event spanners include both items",
          "[model][spanner][invariant]") {
    MarkFixture fx;
    MarkDoc& d = fx.d;
    const auto f0 = fx.quarters(fx.flute_staff, 0);
    const auto f1 = fx.quarters(fx.flute_staff, 1);
    const Id hairpin = d.span(fx.flow, spanner_data(Hairpin{}, time_ends(fx.at(0, rat(1, 4)), fx.at(1)),
                                                    SpannerScope::staff, fx.flute_staff));
    const Id slur = d.span(fx.flow, spanner_data(Slur{}, note_ends(fx.note_of(f0[2]), fx.note_of(f1[1])),
                                                 SpannerScope::instrument));
    REQUIRE(valid_all(d.score));
    const BarMap map = BarMap::build(d.score, fx.flow).value();
    const ContentIndex index = ContentIndex::build(d.score).value();
    auto h = spanner_extent(d.score, hairpin, map, index);
    REQUIRE(h.has_value());
    CHECK(h->start.flow_time == rat(1, 4));
    CHECK(h->end.flow_time == rat(1));
    CHECK(h->end_time == rat(1));
    auto s = spanner_extent(d.score, slur, map, index);
    REQUIRE(s.has_value());
    CHECK(s->start.flow_time == rat(1, 2));
    CHECK(s->end.flow_time == rat(5, 4));
    CHECK(s->end_time == rat(3, 2)); // the end note is included
    // start = end: an empty time range; a slur from a note to itself; a
    // slur ending before it starts.
    {
        MarkDoc w(d.score);
        w.set(hairpin, Property::spanner_ends, time_ends(fx.at(1), fx.at(1)));
        CHECK(violates_all(w.score, "SPEC-001-INV-030"));
    }
    {
        MarkDoc w(d.score);
        w.set(slur, Property::spanner_ends, note_ends(fx.note_of(f0[2]), fx.note_of(f0[2])));
        CHECK(violates_all(w.score, "SPEC-001-INV-030"));
    }
    {
        MarkDoc w(d.score);
        w.set(slur, Property::spanner_ends, note_ends(fx.note_of(f1[1]), fx.note_of(f0[2])));
        CHECK(violates_all(w.score, "SPEC-001-INV-030"));
    }
    // An event-anchored arpeggio may start and end at one time (start <=
    // end); ends in another flow are refused.
    {
        MarkDoc w(d.score);
        const Id other = w.flow({fx.flute, fx.piano}, 1);
        const auto e = w.fill(other, fx.flute_staff, w.bar(other, 0), {chord(nv(whole), {pitch(Letter::C, 0, 5)})});
        w.span(fx.flow, spanner_data(Slur{}, note_ends(fx.note_of(f0[0]), w.notes(e[0])[0]), SpannerScope::instrument));
        CHECK(violates_all(w.score, "SPEC-001-INV-030"));
    }
}

TEST_CASE("SPEC-001-INV-031 spanner ends stay within their scope; bar-aligned spanners sit at "
          "bar boundaries",
          "[model][spanner][invariant]") {
    MarkFixture fx;
    MarkDoc& d = fx.d;
    const auto f0 = fx.quarters(fx.flute_staff, 0);
    const auto up = fx.quarters(fx.upper, 0);
    const auto low = fx.quarters(fx.lower, 0);
    // A slur across the piano's two staves is within its instrument.
    d.span(fx.flow, spanner_data(Slur{}, event_ends(up[0], low[1]), SpannerScope::instrument));
    REQUIRE(valid_all(d.score));
    {
        MarkDoc w(d.score);
        w.span(fx.flow, spanner_data(Slur{}, event_ends(f0[0], low[1]), SpannerScope::instrument));
        CHECK(violates_all(w.score, "SPEC-001-INV-031"));
    }
    {
        MarkDoc w(d.score);
        w.span(fx.flow, spanner_data(HammerOn{}, note_ends(fx.note_of(up[0]), fx.note_of(low[1])), SpannerScope::staff));
        CHECK(violates_all(w.score, "SPEC-001-INV-031"));
    }
    {
        MarkDoc w(d.score); // a cross-staff tremolo on one staff
        w.span(fx.flow, spanner_data(CrossStaffTremolo{}, event_ends(up[0], up[1]), SpannerScope::instrument));
        CHECK(violates_all(w.score, "SPEC-001-INV-031"));
    }
    {
        MarkDoc w(d.score); // an ossia not at bar boundaries
        w.span(fx.flow, spanner_data(Ossia{}, time_ends(fx.at(0, rat(1, 4)), fx.at(1)), SpannerScope::staff, fx.flute_staff));
        CHECK(violates_all(w.score, "SPEC-001-INV-031"));
    }
    {
        MarkDoc w(d.score); // bar-aligned with an end-of-bar end anchor
        w.span(fx.flow, spanner_data(Ossia{}, time_ends(fx.at(1), fx.at(1, rat(1))), SpannerScope::staff, fx.flute_staff));
        CHECK(valid_all(w.score));
    }
}

TEST_CASE("SPEC-001-INV-013 time anchors refer to bars of the flow; only ends may be end-of-bar "
          "anchors",
          "[model][spanner][invariant]") {
    MarkFixture fx;
    MarkDoc& d = fx.d;
    d.fill(fx.flow, fx.flute_staff, fx.bar(1),
           {with_grace(chord(nv(whole), {pitch(Letter::C, 0, 5)}), GracePosition::before,
                       {chord(nv(eighth), {pitch(Letter::D, 0, 5)})})});
    // An end at the end of the last bar, and a start at a grace slot.
    const Id line = d.span(fx.flow, spanner_data(OctaveLine{}, time_ends(fx.at(1, rat(0), -1), fx.at(3, rat(1))),
                                                 SpannerScope::staff, fx.flute_staff));
    REQUIRE(valid_all(d.score));
    const std::vector<SpannerEnds> bad = {
        time_ends(fx.at(1, rat(1)), fx.at(2)),                 // start at end-of-bar
        time_ends(fx.at(0), fx.at(1, rat(5, 4))),              // end past the bar
        time_ends(fx.at(0, rat(0), -1), fx.at(1)),             // no grace position there
        time_ends(Anchor{fx.flow, rat(0), 0}, fx.at(1)),       // not a bar
    };
    for (const SpannerEnds& e : bad) {
        MarkDoc w(d.score);
        w.set(line, Property::spanner_ends, e);
        CHECK(violates_all(w.score, "SPEC-001-INV-013"));
    }
    // Pedal change points lie strictly inside the span, in order.
    Pedal pedal;
    pedal.changes = {fx.at(2), fx.at(1)};
    MarkDoc w(d.score);
    w.span(fx.flow, spanner_data(pedal, time_ends(fx.at(0), fx.at(3)), SpannerScope::staff, fx.flute_staff));
    CHECK(violates_all(w.score, "SPEC-001-INV-030"));
}

TEST_CASE("SPEC-001-R-086 an octave line never changes stored pitches; its display shift is derived",
          "[model][spanner]") {
    MarkFixture fx;
    MarkDoc& d = fx.d;
    const auto f0 = fx.quarters(fx.flute_staff, 0);
    const Score before = d.score;
    d.span(fx.flow, spanner_data(OctaveLine{OctaveKind::ottava_alta}, time_ends(fx.at(0), fx.at(1)),
                                 SpannerScope::staff, fx.flute_staff));
    for (Id e : f0) {
        const Id n = fx.note_of(e);
        CHECK(std::get<NoteData>(d.score.find(n)->data) == std::get<NoteData>(before.find(n)->data));
    }
    CHECK(octave_shift(OctaveKind::ottava_alta) == 1);
    CHECK(octave_shift(OctaveKind::ottava_bassa) == -1);
    CHECK(octave_shift(OctaveKind::quindicesima_alta) == 2);
    CHECK(octave_shift(OctaveKind::quindicesima_bassa) == -2);
    CHECK(octave_shift(OctaveKind::ventiduesima_alta) == 3);
    CHECK(octave_shift(OctaveKind::ventiduesima_bassa) == -3);
}

TEST_CASE("SPEC-001-R-087 a trill line starts at an event with a trill ornament or carries its "
          "own symbol",
          "[model][spanner]") {
    MarkFixture fx;
    MarkDoc& d = fx.d;
    const auto f0 = fx.quarters(fx.flute_staff, 0);
    d.attach(f0[1], Ornament{});
    d.span(fx.flow, spanner_data(TrillLine{}, time_ends(fx.at(0, rat(1, 4)), fx.at(1)), SpannerScope::voice,
                                 fx.flute_staff, 1));
    d.span(fx.flow, spanner_data(TrillLine{true}, time_ends(fx.at(2), fx.at(3)), SpannerScope::voice, fx.flute_staff, 1));
    CHECK(valid_all(d.score));
    MarkDoc w(d.score);
    w.span(fx.flow, spanner_data(TrillLine{}, time_ends(fx.at(0, rat(1, 2)), fx.at(1)), SpannerScope::voice,
                                 fx.flute_staff, 1));
    CHECK(violates_all(w.score, "SPEC-001-R-087"));
    MarkDoc x(d.score); // the trill is in voice 1, the line names voice 2
    x.span(fx.flow, spanner_data(TrillLine{}, time_ends(fx.at(0, rat(1, 4)), fx.at(1)), SpannerScope::voice,
                                 fx.flute_staff, 2));
    CHECK(violates_all(x.score, "SPEC-001-R-087"));
}

TEST_CASE("SPEC-001-R-088 an ossia owns the cells of the bars it covers, which follow the cell "
          "invariants",
          "[model][spanner]") {
    MarkFixture fx;
    MarkDoc& d = fx.d;
    const Id ossia = d.span(fx.flow, spanner_data(Ossia{}, time_ends(fx.at(1), fx.at(3)), SpannerScope::staff,
                                                  fx.flute_staff));
    // A cell for bar 1 with voice 1 holding two halves.
    auto add_cell = [&](MarkDoc& doc, std::size_t bar_index, std::vector<Item> items) {
        const Id cell = doc.allocate(1);
        const std::size_t n = doc.score.children(ossia, Slot::spanner_cells).size();
        doc.apply(CreatePrimitive{ossia, Slot::spanner_cells, n,
                                  {Object{cell, ossia, Slot::spanner_cells, CellData{fx.bar(bar_index), {}}}}});
        const Id voice = doc.allocate(1);
        doc.apply(CreatePrimitive{cell, Slot::cell_voices, 0, {Object{voice, cell, Slot::cell_voices, VoiceData{}}}});
        std::vector<Subtree> subs;
        for (const Item& i : items) {
            subs.push_back(doc.make(voice, Slot::voice_items, i));
        }
        doc.apply_plan(plan_replace_items(doc.score, voice, subs).value());
        return voice;
    };
    add_cell(d, 1, {chord(nv(half), {pitch(Letter::G, 0, 5)}), rest(nv(half))});
    add_cell(d, 2, {bar_rest()});
    CHECK(valid_all(d.score));
    CHECK(d.spanner_of(ossia).cells.size() == 2);
    {
        MarkDoc w(d.score); // a voice that does not fill its bar (INV-014)
        add_cell(w, 1, {rest(nv(half))});
        CHECK(violates_all(w.score, "SPEC-001-INV-014"));
        CHECK(violates_all(w.score, "SPEC-001-R-088")); // and a second cell for bar 1
    }
    {
        MarkDoc w(d.score); // a cell of a bar outside the ossia
        add_cell(w, 3, {bar_rest()});
        CHECK(violates_all(w.score, "SPEC-001-R-088"));
    }
    // Only an ossia owns cells.
    SpannerData line = spanner_data(OctaveLine{}, time_ends(fx.at(0), fx.at(1)), SpannerScope::staff, fx.flute_staff);
    line.cells = {Id::from_value(999)};
    CHECK(create_error(d, fx.flow, Slot::flow_spanners, line) == ErrorCode::model_precondition);
    // Deleting the ossia deletes its cells.
    MarkDoc x(d.score);
    x.apply_plan(plan_delete(x.score, ossia).value());
    std::size_t cells = 0;
    x.score.for_each_object([&](const Object& o) { cells += o.slot == Slot::spanner_cells; });
    CHECK(cells == 0);
    CHECK(valid_all(x.score));
}

TEST_CASE("SPEC-001-R-089 a cue references its source player, instrument, staff and voices",
          "[model][spanner]") {
    MarkFixture fx;
    MarkDoc& d = fx.d;
    Cue cue;
    cue.player = fx.piano;
    cue.instrument = fx.piano_inst;
    cue.staff = fx.upper;
    cue.voices = {1, 2};
    cue.clef = Clef{ClefKind::g, 2, -1};
    cue.octave = -1;
    cue.label = "Pno.";
    SpannerData data = spanner_data(cue, time_ends(fx.at(1), fx.at(3)), SpannerScope::staff, fx.flute_staff);
    data.layout_scope.kind = LayoutScopeKind::parts_only;
    const Id id = d.span(fx.flow, data);
    CHECK(valid_all(d.score));
    // The cue's notes are derived: nothing else is stored.
    CHECK(d.spanner_of(id).cells.empty());
    {
        Cue bad = cue;
        bad.staff = fx.flute_staff; // not a staff of the source instrument
        MarkDoc w(d.score);
        w.set(id, Property::spanner_content, SpannerContent(bad));
        CHECK(violates_all(w.score, "SPEC-001-R-089"));
    }
    Cue unsorted = cue;
    unsorted.voices = {2, 1};
    CHECK(d.fails_with(make_set(d.score, id, Property::spanner_content, SpannerContent(unsorted)).value()) ==
          ErrorCode::model_precondition);
    Cue no_source = cue;
    no_source.player = Id();
    CHECK(d.fails_with(make_set(d.score, id, Property::spanner_content, SpannerContent(no_source)).value()) ==
          ErrorCode::model_precondition);
    // Deleting the source staff deletes the cue (cascade).
    MarkDoc x(d.score);
    x.apply_plan(plan_delete(x.score, fx.upper).value());
    CHECK(x.score.find(id) == nullptr);
}

TEST_CASE("SPEC-001-R-221 SPEC-001-INV-030 hammer-ons and pull-offs join pitched notes on one "
          "staff, start strictly before end",
          "[model][spanner]") {
    MarkFixture fx;
    MarkDoc& d = fx.d;
    NoteData slash;
    slash.kind = PitchKind::slash;
    const auto e = d.fill(fx.flow, fx.flute_staff, fx.bar(0),
                          {chord(nv(half), {pitch(Letter::A, 0, 4)}), note_item(nv(half), slash)});
    const auto f = fx.quarters(fx.flute_staff, 1);
    d.span(fx.flow, spanner_data(HammerOn{}, note_ends(fx.note_of(f[0]), fx.note_of(f[1])), SpannerScope::staff));
    CHECK(valid_all(d.score));
    MarkDoc w(d.score);
    w.span(fx.flow, spanner_data(PullOff{}, note_ends(fx.note_of(e[0]), fx.note_of(e[1])), SpannerScope::staff));
    CHECK(violates_all(w.score, "SPEC-001-INV-030"));
    MarkDoc x(d.score);
    x.span(fx.flow, spanner_data(HammerOn{}, note_ends(fx.note_of(f[1]), fx.note_of(f[1])), SpannerScope::staff));
    CHECK(violates_all(x.score, "SPEC-001-INV-030"));
}
