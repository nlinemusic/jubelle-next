// Tests of musical content (SPEC-001 sections 5.6.5 and 5.7): cells, voices,
// events, tuplets, tremolos, grace notes and notes, with their invariants
// (SPEC-001-INV-006 to INV-008 cell parts, INV-014 to INV-028).
#include "../time/time_support.h"

#include <catch2/catch_test_macros.hpp>

using namespace jm_test;

namespace {
const SpelledPitch C5 = pitch(Letter::C, 0, 5);
const SpelledPitch E5 = pitch(Letter::E, 0, 5);
const SpelledPitch G4 = pitch(Letter::G, 0, 4);
} // namespace

TEST_CASE("SPEC-001-R-045 a missing cell is a bar rest; cells are per staff and bar",
          "[model][content]") {
    TimeFixture fx;
    // No cell anywhere: every bar is a bar rest, and the document is valid.
    CHECK(fx.d.score.children(fx.flow, Slot::flow_staff_timelines).empty());
    CHECK(valid_all(fx.d.score));
    // An explicit bar rest is the same music.
    fx.d.fill(fx.flow, fx.flute_staff, fx.bar(0), {bar_rest()});
    CHECK(valid_all(fx.d.score));
    // Two cells for one (staff, bar).
    const Id tl = fx.d.timeline(fx.flow, fx.flute_staff);
    const Id extra = fx.d.allocate(1);
    fx.d.apply(CreatePrimitive{tl,
                               Slot::timeline_cells,
                               1,
                               {Object{extra, tl, Slot::timeline_cells, CellData{fx.bar(0), {}}}}});
    CHECK(violates_all(fx.d.score, "SPEC-001-R-045"));
    // A cell of a bar of another flow.
    const Id other = fx.d.flow({fx.flute}, 1);
    fx.d.set(extra, Property::cell_bar, fx.d.bar(other, 0));
    CHECK(violates_all(fx.d.score, "SPEC-001-R-045"));
    fx.d.set(extra, Property::cell_bar, fx.bar(1));
    CHECK(valid_all(fx.d.score));
    // Two timelines for one staff in a flow.
    const Id tl2 = fx.d.allocate(1);
    StaffTimelineData td;
    td.staff = fx.flute_staff;
    fx.d.apply(CreatePrimitive{fx.flow,
                               Slot::flow_staff_timelines,
                               1,
                               {Object{tl2, fx.flow, Slot::flow_staff_timelines, td}}});
    CHECK(violates_all(fx.d.score, "SPEC-001-R-045"));
}

TEST_CASE("SPEC-001-R-046 SPEC-001-INV-014 SPEC-001-INV-022 voices 1 to 8 each fill the bar "
          "exactly",
          "[model][content]") {
    TimeFixture fx;
    fx.d.fill(fx.flow, fx.flute_staff, fx.bar(0),
              {chord(nv(half), {C5}), rest(nv(quarter)), chord(nv(quarter), {E5})});
    // Voice 2 absent for part of the bar: spaces fill it (R-050).
    fx.d.fill(fx.flow, fx.flute_staff, fx.bar(0), {space(nv(half)), chord(nv(half), {G4})}, 2);
    for (std::int64_t v = 3; v <= 8; ++v) {
        fx.d.fill(fx.flow, fx.flute_staff, fx.bar(0), {space(nv(whole))}, v);
    }
    // Spaces in voice 1 are permitted by the model (proofreading reports them).
    fx.d.fill(fx.flow, fx.trumpet_staff, fx.bar(1), {space(nv(whole))});
    CHECK(valid_all(fx.d.score));
    // A voice that is short of the bar.
    const Id v1 = fx.d.voice(fx.flow, fx.flute_staff, fx.bar(1));
    fx.d.set_items(v1, {chord(nv(half), {C5})});
    CHECK(violates_all(fx.d.score, "SPEC-001-INV-014"));
    // ... or too long.
    fx.d.set_items(v1, {chord(nv(whole), {C5}), rest(nv(quarter))});
    CHECK(violates_all(fx.d.score, "SPEC-001-INV-014"));
    fx.d.set_items(v1, {chord(nv(whole), {C5})});
    CHECK(valid_all(fx.d.score));
    // Voice numbers 1-8, distinct in a cell.
    fx.d.set(v1, Property::voice_number, std::int64_t{9});
    CHECK(violates_all(fx.d.score, "SPEC-001-INV-022"));
    fx.d.set(v1, Property::voice_number, std::int64_t{2});
    fx.d.voice(fx.flow, fx.flute_staff, fx.bar(1), 1);
    CHECK_FALSE(violates_all(fx.d.score, "SPEC-001-INV-022"));
    fx.d.set(v1, Property::voice_number, std::int64_t{1});
    CHECK(violates_all(fx.d.score, "SPEC-001-INV-022"));
}

TEST_CASE("SPEC-001-R-047 SPEC-001-R-049 SPEC-001-R-051 SPEC-001-R-061 voice stem, rest "
          "position, beam modes and single-note tremolos are stored overrides",
          "[model][content]") {
    TimeFixture fx;
    const auto items = fx.d.fill(fx.flow, fx.flute_staff, fx.bar(0),
                                 {chord(nv(eighth), {C5}), chord(nv(eighth), {E5}),
                                  rest(nv(quarter)), chord(nv(half), {G4})});
    const Id v = fx.d.voice(fx.flow, fx.flute_staff, fx.bar(0));
    fx.d.set(v, Property::voice_stem, StemChoice::down);
    fx.d.set(items[2], Property::event_rest_position, std::optional<std::int64_t>(-4));
    fx.d.set(items[0], Property::event_beam, BeamMode{BeamModeKind::begin, 1});
    fx.d.set(items[1], Property::event_beam, BeamMode{BeamModeKind::break_to_level, 1});
    fx.d.set(items[0], Property::event_feather, Feather::accelerando);
    fx.d.set(items[3], Property::event_tremolo, SingleTremolo{TremoloKind::strokes, 3});
    fx.d.set(items[3], Property::event_tremolo, SingleTremolo{TremoloKind::buzz, 0});
    fx.d.set(items[3], Property::event_stem, StemChoice::up);
    fx.d.set(items[3], Property::event_cue, true);
    fx.d.set(items[3], Property::event_visible, false);
    fx.d.set(items[3], Property::event_colour, std::optional<Colour>(Colour{200, 0, 0, 255}));
    CHECK(valid_all(fx.d.score));
    // Values out of range are refused.
    for (const PropertyValue& bad :
         {PropertyValue(SingleTremolo{TremoloKind::strokes, 6}),
          PropertyValue(SingleTremolo{TremoloKind::none, 2})}) {
        auto set = make_set(fx.d.score, items[3], Property::event_tremolo, bad);
        CHECK_FALSE(apply_primitive(fx.d.score, *set).has_value());
    }
    auto beam = make_set(fx.d.score, items[0], Property::event_beam,
                         BeamMode{BeamModeKind::break_to_level, 0});
    CHECK_FALSE(apply_primitive(fx.d.score, *beam).has_value());
}

TEST_CASE("SPEC-001-R-048 SPEC-001-R-209 an event's variant is a property: changing it keeps "
          "the ID",
          "[model][content]") {
    TimeFixture fx;
    const auto items = fx.d.fill(fx.flow, fx.flute_staff, fx.bar(0), {chord(nv(whole), {C5})});
    const Id ev = items[0];
    const Id v = fx.d.voice(fx.flow, fx.flute_staff, fx.bar(0));
    // Chord -> rest with ReplaceItems: same event ID, the note deleted in
    // the same step (it cannot be held by a rest, INV-019).
    Subtree changed = subtree_of(fx.d.score, ev).value();
    changed.resize(1);
    auto& e = std::get<EventData>(changed[0].data);
    e.variant = EventVariant::rest;
    e.notes.clear();
    auto plan = plan_replace_items(fx.d.score, v, {changed});
    REQUIRE(plan.has_value());
    fx.d.apply_plan(*plan);
    CHECK(fx.d.data<EventData>(ev).variant == EventVariant::rest);
    CHECK(valid_all(fx.d.score));
    // A rest holding a note violates INV-019; a chord without one INV-018.
    fx.d.set(ev, Property::event_variant, EventVariant::chord);
    CHECK(violates_all(fx.d.score, "SPEC-001-INV-018"));
}

TEST_CASE("SPEC-001-R-050 SPEC-001-INV-019 spaces and rests hold no notes; a bar rest is "
          "alone in its voice",
          "[model][content]") {
    TimeFixture fx;
    const auto items = fx.d.fill(fx.flow, fx.flute_staff, fx.bar(0), {chord(nv(whole), {C5})});
    fx.d.set(items[0], Property::event_variant, EventVariant::space);
    CHECK(violates_all(fx.d.score, "SPEC-001-INV-019"));
    fx.d.set(items[0], Property::event_variant, EventVariant::chord);
    const Id v = fx.d.voice(fx.flow, fx.flute_staff, fx.bar(1));
    fx.d.set_items(v, {bar_rest()});
    CHECK(valid_all(fx.d.score));
    // A bar rest with another item; a bar rest that is not a rest.
    fx.d.set_items(v, {bar_rest(), space(nv(quarter))});
    CHECK(violates_all(fx.d.score, "SPEC-001-INV-019"));
    const auto br = fx.d.set_items(v, {bar_rest()});
    fx.d.set(br[0], Property::event_variant, EventVariant::space);
    CHECK(violates_all(fx.d.score, "SPEC-001-INV-019"));
    // A bar rest in a 3/4 bar lasts 3/4 (displayed as a whole-bar rest).
    Doc d;
    const Id p = d.add_player("Viola");
    const Id f = d.flow({p}, 2, meter(3, 4));
    d.fill(f, d.first_staff(d.first_instrument(p)), d.bar(f, 0), {bar_rest()});
    CHECK(valid_all(d.score));
}

TEST_CASE("SPEC-001-R-035 SPEC-001-R-036 SPEC-001-R-037 logical durations are derived from the "
          "notated value; explicit durations only flagged",
          "[model][content]") {
    CHECK(plain_duration(nv(quarter, 1)).value() == rat(3, 8));
    CHECK(plain_duration(nv(half, 2)).value() == rat(7, 8));
    CHECK(plain_duration(nv(BaseValue::maxima, 0)).value() == rat(8));
    CHECK(plain_duration(nv(BaseValue::n1024th, 4)).value() == rat(31, 16384));
    CHECK_FALSE(plain_duration(nv(quarter, 5)).has_value());
    TimeFixture fx;
    const auto items = fx.d.fill(fx.flow, fx.flute_staff, fx.bar(0),
                                 {chord(nv(half, 1), {C5}), chord(nv(quarter), {E5})});
    auto index = ContentIndex::build(fx.d.score).value();
    CHECK(index.find(items[0])->duration == rat(3, 4));
    CHECK(index.find(items[1])->offset == rat(3, 4));
    CHECK(index.find(items[1])->flow_start == rat(3, 4));
    // An imported rhythm with no notated value: the explicit duration is the
    // logical duration (R-037).
    fx.d.set(items[1], Property::event_explicit_duration, std::optional<Rational>(rat(1, 5)));
    CHECK(violates_all(fx.d.score, "SPEC-001-INV-014"));
    fx.d.set(items[0], Property::event_explicit_duration, std::optional<Rational>(rat(4, 5)));
    CHECK(valid_all(fx.d.score));
    auto zero = make_set(fx.d.score, items[0], Property::event_explicit_duration,
                         std::optional<Rational>(rat(0)));
    CHECK_FALSE(apply_primitive(fx.d.score, *zero).has_value());
}

TEST_CASE("SPEC-001-R-041 SPEC-001-R-042 SPEC-001-R-043 SPEC-001-INV-015 tuplets scale their "
          "content and nest to 4 levels",
          "[model][content]") {
    TimeFixture fx;
    // A quarter-note triplet (3 quarters in the time of 2) plus a half.
    fx.d.fill(fx.flow, fx.flute_staff, fx.bar(0),
              {tuplet(3, 2, nv(quarter),
                      {chord(nv(quarter), {C5}), chord(nv(quarter), {E5}), rest(nv(quarter))}),
               chord(nv(half), {G4})});
    CHECK(valid_all(fx.d.score));
    // Four nested levels: 3:2 in 5:4 in 7:4 in 3:2 (eighths), within one bar
    // (R-043: a tuplet is an item of one cell).
    Item inner = tuplet(3, 2, nv(sixteenth), {rest(nv(sixteenth)), rest(nv(sixteenth)), rest(nv(sixteenth))});
    // Level 3: 5 sixteenths in the time of 4; content: the inner triplet
    // (2 sixteenths) + 3 sixteenths.
    Item l3 = tuplet(5, 4, nv(sixteenth),
                     {inner, rest(nv(sixteenth)), rest(nv(sixteenth)), rest(nv(sixteenth))});
    // Level 2: 7 sixteenths in the time of 4: l3 (4 sixteenths) + 3.
    Item l2 = tuplet(7, 4, nv(sixteenth),
                     {l3, rest(nv(sixteenth)), rest(nv(sixteenth)), rest(nv(sixteenth))});
    // Level 1: 3 quarters in the time of 2: l2 (4 sixteenths = 1 quarter) + 2 quarters.
    Item l1 = tuplet(3, 2, nv(quarter), {l2, rest(nv(quarter)), rest(nv(quarter))});
    fx.d.fill(fx.flow, fx.trumpet_staff, fx.bar(0), {l1, rest(nv(half))});
    CHECK(valid_all(fx.d.score));
    auto index = ContentIndex::build(fx.d.score).value();
    // The innermost sixteenth lasts 1/16 x 2/3 x 4/5 x 4/7 x 2/3.
    bool found = false;
    for (const EventPlace& p : index.places()) {
        found = found || p.duration == rat(1 * 2 * 4 * 4 * 2, 16 * 3 * 5 * 7 * 3);
    }
    CHECK(found);
    // A tuplet whose content does not fill actual x unit.
    const Id v = fx.d.voice(fx.flow, fx.flute_staff, fx.bar(1));
    fx.d.set_items(v, {tuplet(3, 2, nv(quarter), {chord(nv(quarter), {C5}), chord(nv(quarter), {E5})}),
                       chord(nv(half, 1), {G4})});
    CHECK(violates_all(fx.d.score, "SPEC-001-INV-015"));
    // An empty tuplet, a ratio term of 0.
    const auto t = fx.d.set_items(v, {tuplet(3, 2, nv(quarter), {}), chord(nv(half), {G4})});
    CHECK(violates_all(fx.d.score, "SPEC-001-INV-015"));
    fx.d.set_items(v, {tuplet(3, 2, nv(quarter), {chord(nv(quarter), {C5}), chord(nv(quarter), {E5}),
                                                  chord(nv(quarter), {G4})}),
                       chord(nv(half), {G4})});
    fx.d.set(fx.d.score.children(v, Slot::voice_items)[0], Property::tuplet_actual,
             std::int64_t{0});
    CHECK(violates_all(fx.d.score, "SPEC-001-INV-015"));
    (void)t;
}

TEST_CASE("SPEC-001-R-062 SPEC-001-INV-016 a two-note tremolo lasts one member's value",
          "[model][content]") {
    TimeFixture fx;
    // Two half notes in a tremolo last one half note.
    fx.d.fill(fx.flow, fx.flute_staff, fx.bar(0),
              {tremolo(3, chord(nv(half), {C5}), chord(nv(half), {E5})), rest(nv(half))});
    CHECK(valid_all(fx.d.score));
    auto index = ContentIndex::build(fx.d.score).value();
    std::vector<Rational> durations;
    for (const EventPlace& p : index.places()) {
        if (p.staff == fx.flute_staff) {
            durations.push_back(p.duration);
        }
    }
    CHECK(durations == std::vector<Rational>{rat(1, 4), rat(1, 4), rat(1, 2)});
    // Unequal values, a rest member, a single member.
    const Id v = fx.d.voice(fx.flow, fx.flute_staff, fx.bar(1));
    fx.d.set_items(v, {tremolo(3, chord(nv(half), {C5}), chord(nv(quarter), {E5})),
                       rest(nv(half)), rest(nv(eighth, 1))});
    CHECK(violates_all(fx.d.score, "SPEC-001-INV-016"));
    fx.d.set_items(v, {tremolo(2, chord(nv(half), {C5}), rest(nv(half))), rest(nv(half))});
    CHECK(violates_all(fx.d.score, "SPEC-001-INV-016"));
    auto strokes = make_set(fx.d.score, fx.d.score.children(v, Slot::voice_items)[0],
                            Property::tremolo_strokes, std::int64_t{6});
    CHECK_FALSE(apply_primitive(fx.d.score, *strokes).has_value());
}

TEST_CASE("SPEC-001-R-052 SPEC-001-R-053 SPEC-001-INV-017 grace notes have no duration and "
          "belong to a grace group of an event",
          "[model][content]") {
    TimeFixture fx;
    // Acciaccatura before, a Nachschlag after (a trill termination).
    Item principal = with_grace(chord(nv(half), {C5}), GracePosition::before,
                                {chord(nv(eighth), {pitch(Letter::B, 0, 4)})});
    principal = with_grace(principal, GracePosition::after,
                           {chord(nv(sixteenth), {pitch(Letter::B, 0, 4)}),
                            chord(nv(sixteenth), {C5})});
    const auto items =
        fx.d.fill(fx.flow, fx.flute_staff, fx.bar(0), {principal, chord(nv(half), {E5})});
    CHECK(valid_all(fx.d.score));
    auto index = ContentIndex::build(fx.d.score).value();
    const Id before_group = fx.d.score.children(items[0], Slot::event_grace_groups)[0];
    const Id after_group = fx.d.score.children(items[0], Slot::event_grace_groups)[1];
    const Id g0 = fx.d.score.children(before_group, Slot::grace_events)[0];
    const Id a0 = fx.d.score.children(after_group, Slot::grace_events)[0];
    const Id a1 = fx.d.score.children(after_group, Slot::grace_events)[1];
    CHECK(index.find(g0)->duration == rat(0));
    CHECK(index.find(g0)->grace_slot == -1);
    CHECK(index.find(g0)->principal == items[0]);
    // The after-group sits at the principal's end, before the next event.
    CHECK(index.find(a0)->offset == rat(1, 2));
    CHECK(index.find(a0)->grace_slot == -2);
    CHECK(index.find(a1)->grace_slot == -1);
    CHECK(index.grace_positions(fx.flow, fx.flute_staff, rat(1, 2)) == 2);
    // Group properties (R-052), beams within a group (R-053).
    fx.d.set(before_group, Property::grace_kind, GraceKind::appoggiatura);
    fx.d.set(before_group, Property::grace_slur, true);
    fx.d.set(before_group, Property::grace_playback, GracePlayback::on_beat);
    fx.d.set(before_group, Property::grace_playback_duration,
             std::optional<GraceDuration>(GraceDuration{true, rat(1, 2)}));
    fx.d.set(a0, Property::event_beam, BeamMode{BeamModeKind::begin, 1});
    CHECK(valid_all(fx.d.score));
    // A grace event with a duration, a space, a bar rest; an empty group;
    // two groups on one side; a group on a grace event.
    fx.d.set(g0, Property::event_explicit_duration, std::optional<Rational>(rat(1, 8)));
    CHECK(violates_all(fx.d.score, "SPEC-001-INV-017"));
    fx.d.set(g0, Property::event_explicit_duration, std::optional<Rational>());
    fx.d.set(after_group, Property::grace_position, GracePosition::before);
    CHECK(violates_all(fx.d.score, "SPEC-001-INV-017"));
    fx.d.set(after_group, Property::grace_position, GracePosition::after);
    CHECK(valid_all(fx.d.score));
    auto bad_duration = make_set(fx.d.score, before_group, Property::grace_playback_duration,
                                 std::optional<GraceDuration>(GraceDuration{true, rat(2)}));
    CHECK_FALSE(apply_primitive(fx.d.score, *bad_duration).has_value());
    const Id v = fx.d.voice(fx.flow, fx.flute_staff, fx.bar(1));
    fx.d.set_items(v, {with_grace(chord(nv(whole), {C5}), GracePosition::before, {})});
    CHECK(violates_all(fx.d.score, "SPEC-001-INV-017"));
    fx.d.set_items(v, {with_grace(chord(nv(whole), {C5}), GracePosition::before,
                                  {with_grace(chord(nv(eighth), {E5}), GracePosition::before,
                                              {chord(nv(eighth), {G4})})})});
    CHECK(violates_all(fx.d.score, "SPEC-001-INV-017"));
}

TEST_CASE("SPEC-001-R-054 SPEC-001-R-056 SPEC-001-INV-018 SPEC-001-INV-025 notes store concert "
          "pitch and their overrides",
          "[model][content]") {
    TimeFixture fx;
    const auto items = fx.d.fill(fx.flow, fx.trumpet_staff, fx.bar(0),
                                 {chord(nv(whole), {pitch(Letter::B, -1, 4), pitch(Letter::D, 0, 5)})});
    const Id n = fx.d.notes(items[0])[0];
    fx.d.set(n, Property::note_accidental, AccidentalDisplay::courtesy_parentheses);
    fx.d.set(n, Property::note_accidental_glyph, std::optional<std::string>("accidentalFlat"));
    fx.d.set(n, Property::note_notehead, std::optional<std::string>("noteheadDiamondWhole"));
    fx.d.set(n, Property::note_parenthesised, true);
    fx.d.set(n, Property::note_tuning_cents, std::optional<Rational>(rat(-14)));
    fx.d.set(n, Property::note_velocity, std::optional<std::int64_t>(90));
    fx.d.set(n, Property::note_playback_skip, true);
    fx.d.set(n, Property::note_cue, true);
    fx.d.set(n, Property::note_visible, false);
    fx.d.set(n, Property::note_colour, std::optional<Colour>(Colour{0, 0, 255, 255}));
    CHECK(valid_all(fx.d.score));
    // Concert pitch is stored, whatever the transposition (R-056).
    CHECK(fx.d.data<NoteData>(n).pitch == pitch(Letter::B, -1, 4));
    for (const PropertyValue& bad : {PropertyValue(std::optional<Rational>(rat(101))),
                                     PropertyValue(std::optional<Rational>(rat(-101)))}) {
        CHECK_FALSE(apply_primitive(fx.d.score,
                                    *make_set(fx.d.score, n, Property::note_tuning_cents, bad))
                        .has_value());
    }
    CHECK_FALSE(apply_primitive(fx.d.score, *make_set(fx.d.score, n, Property::note_velocity,
                                                      std::optional<std::int64_t>(0)))
                    .has_value());
    CHECK_FALSE(apply_primitive(fx.d.score, *make_set(fx.d.score, n, Property::note_notehead,
                                                      std::optional<std::string>("Not a glyph")))
                    .has_value());
    // INV-018: two notes of one spelled pitch in a chord (an enharmonic pair
    // is allowed).
    const Id n2 = fx.d.notes(items[0])[1];
    fx.d.set(n2, Property::note_pitch, pitch(Letter::A, 1, 4));
    CHECK(valid_all(fx.d.score));
    fx.d.set(n2, Property::note_pitch, pitch(Letter::B, -1, 4));
    CHECK(violates_all(fx.d.score, "SPEC-001-INV-018"));
    // INV-025: concert pitch within C-1 to G9.
    fx.d.set(n2, Property::note_pitch, pitch(Letter::A, 0, 9));
    CHECK(violates_all(fx.d.score, "SPEC-001-INV-025"));
}

TEST_CASE("SPEC-001-R-055 SPEC-001-INV-023 a written spelling override is enharmonic to the "
          "transposed pitch",
          "[model][content]") {
    TimeFixture fx;
    // B-flat trumpet: concert B-flat 4 is written C5; D-sharp-double... write
    // it as B-sharp 4 (same semitone as C5).
    const auto items =
        fx.d.fill(fx.flow, fx.trumpet_staff, fx.bar(0), {chord(nv(whole), {pitch(Letter::B, -1, 4)})});
    const Id n = fx.d.notes(items[0])[0];
    fx.d.set(n, Property::note_written_override, std::optional<SpelledPitch>(pitch(Letter::B, 1, 4)));
    CHECK(valid_all(fx.d.score));
    fx.d.set(n, Property::note_written_override, std::optional<SpelledPitch>(pitch(Letter::B, -1, 4)));
    CHECK(violates_all(fx.d.score, "SPEC-001-INV-023"));
}

TEST_CASE("SPEC-001-R-057 SPEC-001-INV-026 SPEC-001-INV-027 SPEC-001-INV-028 ties connect equal "
          "pitches at adjacent times",
          "[model][content]") {
    TimeFixture fx;
    // Across a barline, and between voices.
    const auto e0 = fx.d.fill(fx.flow, fx.flute_staff, fx.bar(0),
                              {rest(nv(half)), chord(nv(half), {C5})});
    const auto e1 = fx.d.fill(fx.flow, fx.flute_staff, fx.bar(1),
                              {chord(nv(half), {C5}), chord(nv(half), {C5})});
    const auto v2 = fx.d.fill(fx.flow, fx.flute_staff, fx.bar(1),
                              {space(nv(half)), chord(nv(half), {pitch(Letter::B, 1, 4)})}, 2);
    const Id a = fx.d.notes(e0[1])[0];
    const Id b = fx.d.notes(e1[0])[0];
    const Id c = fx.d.notes(e1[1])[0];
    const Id enharmonic = fx.d.notes(v2[1])[0];
    fx.d.set(a, Property::note_tie_target, b);
    fx.d.set(b, Property::note_tie_target, enharmonic); // B-sharp = C, another voice
    CHECK(valid_all(fx.d.score));
    fx.d.set(b, Property::note_laissez_vibrer, false);
    // INV-027: not adjacent.
    fx.d.set(a, Property::note_tie_target, c);
    CHECK(violates_all(fx.d.score, "SPEC-001-INV-027"));
    fx.d.set(a, Property::note_tie_target, b);
    // INV-028: two incoming ties.
    const auto e1b = fx.d.fill(fx.flow, fx.flute_staff, fx.bar(0),
                               {rest(nv(half)), chord(nv(half), {C5})}, 3);
    fx.d.fill(fx.flow, fx.flute_staff, fx.bar(1), {space(nv(whole))}, 3);
    fx.d.set(fx.d.notes(e1b[1])[0], Property::note_tie_target, b);
    CHECK(violates_all(fx.d.score, "SPEC-001-INV-028"));
    fx.d.set(fx.d.notes(e1b[1])[0], Property::note_tie_target, Id());
    // INV-026: different pitch.
    fx.d.set(b, Property::note_pitch, pitch(Letter::D, 0, 5));
    CHECK(violates_all(fx.d.score, "SPEC-001-INV-026"));
    fx.d.set(b, Property::note_pitch, C5);
    CHECK(valid_all(fx.d.score));
    // Laissez vibrer has no target; with a target it is refused.
    fx.d.set(c, Property::note_laissez_vibrer, true);
    auto both = make_set(fx.d.score, c, Property::note_tie_target, a);
    CHECK_FALSE(apply_primitive(fx.d.score, *both).has_value());
    // The tie-from-elsewhere flag is stored.
    fx.d.set(c, Property::note_tie_from_elsewhere, true);
    // Ties between instruments are not adjacent ties (INV-027 "same instrument").
    const auto t0 = fx.d.fill(fx.flow, fx.trumpet_staff, fx.bar(2), {chord(nv(whole), {C5})});
    const auto f0 = fx.d.fill(fx.flow, fx.flute_staff, fx.bar(3), {chord(nv(whole), {C5})});
    fx.d.set(fx.d.notes(t0[0])[0], Property::note_tie_target, fx.d.notes(f0[0])[0]);
    CHECK(violates_all(fx.d.score, "SPEC-001-INV-027"));
}

TEST_CASE("SPEC-001-R-058 SPEC-001-INV-024 a string assignment gives a fret in range",
          "[model][content]") {
    Doc d;
    const Id gtr = d.add_player("Guitar", PlayerKind::individual, interval(-7, -12));
    const Id inst = d.first_instrument(gtr);
    d.set(inst, Property::instrument_tuning, d.add_tuning());
    const Id staff = d.first_staff(inst);
    const Id f = d.flow({gtr}, 2);
    // A4 on the first string (E4): fret 5; on the sixth (E2): fret 29 > 22.
    const auto e = d.fill(f, staff, d.bar(f, 0), {chord(nv(whole), {pitch(Letter::A, 0, 4)})});
    const Id n = d.notes(e[0])[0];
    d.set(n, Property::note_string, std::optional<std::int64_t>(0));
    CHECK(valid_all(d.score));
    d.set(n, Property::note_string, std::optional<std::int64_t>(5));
    CHECK(violates_all(d.score, "SPEC-001-INV-024"));
    // Below the open string; a missing string; a capo raises the open pitch.
    d.set(n, Property::note_string, std::optional<std::int64_t>(9));
    CHECK(violates_all(d.score, "SPEC-001-INV-024"));
    d.set(n, Property::note_string, std::optional<std::int64_t>(0));
    d.set(d.data<InstrumentData>(inst).tuning, Property::tuning_capo,
          std::optional<std::int64_t>(7));
    CHECK(violates_all(d.score, "SPEC-001-INV-024"));
}

TEST_CASE("SPEC-001-R-059 SPEC-001-R-060 SPEC-001-INV-020 slash notes on any staff; unpitched "
          "notes on a kit's component",
          "[model][content]") {
    Doc d;
    const Id kit = d.add_kit();
    const Id comp = d.score.children(kit, Slot::kit_components)[0];
    const Id var = d.score.children(comp, Slot::component_variants)[0];
    const Id perc = d.add_player("Drums");
    const Id pinst = d.first_instrument(perc);
    d.set(pinst, Property::instrument_drum_kit, kit);
    const Id pstaff = d.first_staff(pinst);
    StaffTypeSpec perc_type;
    perc_type.kind = StaffKind::percussion;
    d.set(pstaff, Property::staff_type, perc_type);
    const Id gtr = d.add_player("Guitar");
    const Id gstaff = d.first_staff(d.first_instrument(gtr));
    const Id f = d.flow({perc, gtr}, 2);
    NoteData snare;
    snare.kind = PitchKind::unpitched;
    snare.component = comp;
    NoteData rim = snare;
    rim.variant = var;
    EventData ev;
    ev.variant = EventVariant::chord;
    ev.value = nv(whole);
    Item two{ev, {}, {}};
    two.add(Slot::event_notes, Item{snare, {}, {}});
    two.add(Slot::event_notes, Item{rim, {}, {}});
    const auto e = d.fill(f, pstaff, d.bar(f, 0), {two});
    // Slash notes (rhythm only) with accents on the guitar staff.
    NoteData slash;
    slash.kind = PitchKind::slash;
    d.fill(f, gstaff, d.bar(f, 0), {note_item(nv(half), slash), note_item(nv(half), slash)});
    CHECK(valid_all(d.score));
    // Same component and variant twice in one chord (INV-018).
    const Id rim_note = d.notes(e[0])[1];
    d.set(rim_note, Property::note_variant, Id());
    CHECK(violates_all(d.score, "SPEC-001-INV-018"));
    d.set(rim_note, Property::note_variant, var);
    // A pitched note on the percussion staff; an unpitched one on the guitar.
    d.set(rim_note, Property::note_kind, PitchKind::pitched);
    CHECK(violates_all(d.score, "SPEC-001-INV-020"));
    d.set(rim_note, Property::note_kind, PitchKind::unpitched);
    const Id gn = d.notes(d.score.children(d.voice(f, gstaff, d.bar(f, 0)), Slot::voice_items)[0])[0];
    d.set(gn, Property::note_kind, PitchKind::unpitched);
    CHECK(violates_all(d.score, "SPEC-001-INV-020"));
    d.set(gn, Property::note_kind, PitchKind::slash);
    CHECK(valid_all(d.score));
    // A component of another kit.
    const Id kit2 = d.add_kit();
    const Id comp2 = d.score.children(kit2, Slot::kit_components)[0];
    d.set(rim_note, Property::note_variant, Id());
    d.set(rim_note, Property::note_component, comp2);
    CHECK(violates_all(d.score, "SPEC-001-INV-020"));
}

TEST_CASE("SPEC-001-INV-021 a staff shift targets a staff of the same instrument",
          "[model][content]") {
    TimeFixture fx;
    const Id lower = fx.d.add_staff(fx.flute_inst);
    (void)lower;
    const auto e = fx.d.fill(fx.flow, fx.flute_staff, fx.bar(0), {chord(nv(whole), {C5})});
    fx.d.set(e[0], Property::event_staff_shift, std::int64_t{1});
    CHECK(valid_all(fx.d.score));
    fx.d.set(e[0], Property::event_staff_shift, std::int64_t{2});
    CHECK(violates_all(fx.d.score, "SPEC-001-INV-021"));
    fx.d.set(e[0], Property::event_staff_shift, std::int64_t{-1});
    CHECK(violates_all(fx.d.score, "SPEC-001-INV-021"));
}

TEST_CASE("SPEC-001-R-016 SPEC-001-INV-006 instrument changes start at the flow start, are "
          "ordered, and content is only on the active instrument",
          "[model][content]") {
    TimeFixture fx;
    const Id flugel = fx.d.add_instrument(fx.trumpet, "Flugelhorn", interval(-1, -2));
    const Id flugel_staff = fx.d.first_staff(flugel);
    fx.d.change(fx.flow, fx.trumpet, flugel, Anchor{fx.bar(2), rat(0), 0});
    fx.d.fill(fx.flow, fx.trumpet_staff, fx.bar(1), {chord(nv(whole), {C5})});
    fx.d.fill(fx.flow, fx.trumpet_staff, fx.bar(2), {bar_rest()}); // rests are allowed
    fx.d.fill(fx.flow, flugel_staff, fx.bar(2), {chord(nv(whole), {C5})});
    CHECK(valid_all(fx.d.score));
    // Content on the inactive trumpet in bar 3.
    fx.d.fill(fx.flow, fx.trumpet_staff, fx.bar(3), {chord(nv(whole), {C5})});
    CHECK(violates_all(fx.d.score, "SPEC-001-INV-006"));
    fx.d.fill(fx.flow, fx.trumpet_staff, fx.bar(3), {rest(nv(whole))});
    CHECK(valid_all(fx.d.score));
    // Not strictly ordered.
    const Id again = fx.d.change(fx.flow, fx.trumpet, fx.trumpet_inst, Anchor{fx.bar(1), rat(0), 0});
    CHECK(violates_all(fx.d.score, "SPEC-001-INV-006"));
    fx.d.apply(make_delete(fx.d.score, again).value());
    // The first change not at the flow start.
    const Id first = fx.d.score.children(fx.flow, Slot::flow_instrument_changes)[0];
    fx.d.set(first, Property::change_position, Anchor{fx.bar(0), rat(1, 2), 0});
    CHECK(violates_all(fx.d.score, "SPEC-001-INV-006"));
    // A player taking part with no change at all.
    fx.d.apply(make_delete(fx.d.score, first).value());
    CHECK(violates_all(fx.d.score, "SPEC-001-INV-006"));
    // Percussion players with several instruments are excluded (R-017).
    Doc d;
    const Id perc = d.add_player("Percussion", PlayerKind::percussion_multi);
    const Id f = d.add_flow({perc});
    (void)d.allocate(1);
    auto plan = plan_insert_bars(d.score, f, 0, 1, rat(1));
    REQUIRE(plan.has_value());
    d.apply_plan(*plan);
    d.add_meter(f, d.bar(f, 0), meter(4, 4));
    CHECK(valid_all(d.score));
}

TEST_CASE("SPEC-001-R-018 instrument changes are at bar starts or at voice-1 event positions",
          "[model][content]") {
    TimeFixture fx;
    const Id flugel = fx.d.add_instrument(fx.trumpet, "Flugelhorn", interval(-1, -2));
    fx.d.fill(fx.flow, fx.trumpet_staff, fx.bar(1), {chord(nv(half), {C5}), rest(nv(half))});
    const Id c = fx.d.change(fx.flow, fx.trumpet, flugel, Anchor{fx.bar(1), rat(1, 2), 0});
    CHECK(valid_all(fx.d.score));
    fx.d.set(c, Property::change_position, Anchor{fx.bar(1), rat(1, 4), 0});
    CHECK(violates_all(fx.d.score, "SPEC-001-R-018"));
    fx.d.set(c, Property::change_position, Anchor{fx.bar(3), rat(0), 0});
    CHECK(valid_all(fx.d.score));
}

TEST_CASE("SPEC-001-INV-007 SPEC-001-INV-008 no cells on mirror staves or for players not "
          "taking part",
          "[model][content]") {
    TimeFixture fx;
    StaffData tab;
    tab.mirror_source = fx.flute_staff;
    const Id mirror = fx.d.add_staff(fx.flute_inst, tab);
    // A mirror staff may have clef changes (R-020) but no cells.
    fx.d.clef(fx.flow, mirror, Anchor{fx.bar(0), rat(0), 0}, Clef{ClefKind::g, 2, -1});
    CHECK(valid_all(fx.d.score));
    fx.d.fill(fx.flow, mirror, fx.bar(0), {rest(nv(whole))});
    CHECK(violates_all(fx.d.score, "SPEC-001-INV-007"));
    TimeFixture fx2;
    fx2.d.fill(fx2.flow, fx2.trumpet_staff, fx2.bar(0), {rest(nv(whole))});
    fx2.d.set(fx2.flow, Property::flow_players, std::vector<Id>{fx2.flute});
    CHECK(violates_all(fx2.d.score, "SPEC-001-INV-008"));
}
