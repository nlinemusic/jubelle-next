// Tests of time in a flow (SPEC-001 section 5.6, R-023): bars, meters,
// pickups, positions, the bar map, staff timelines and clef changes, and
// their invariants (SPEC-001-INV-009 to INV-013, R-012).
#include "time_support.h"

#include <catch2/catch_test_macros.hpp>

using namespace jm_test;

TEST_CASE("SPEC-001-R-028 SPEC-001-R-029 bars have stable IDs; the index is derived",
          "[model][time]") {
    TimeFixture fx;
    auto map = BarMap::build(fx.d.score, fx.flow);
    REQUIRE(map.has_value());
    REQUIRE(map->size() == 4);
    const Id b0 = fx.bar(0);
    const Id b2 = fx.bar(2);
    CHECK(map->index_of(b2) == std::optional<std::size_t>(2));
    CHECK(map->start_of(2) == rat(2));
    // A bar's fields (R-028), each settable.
    fx.d.set(b2, Property::bar_display_text, std::optional<std::string>("12a"));
    fx.d.set(b2, Property::bar_end_barline, BarlineKind::double_bar);
    fx.d.set(b2, Property::bar_numbering_restart, std::optional<std::int64_t>(10));
    fx.d.set(b2, Property::bar_section_start, true);
    fx.d.set(b2, Property::bar_section_pause, std::optional<Rational>(rat(3, 2)));
    fx.d.set(b0, Property::bar_start_barline, BarlineKind::heavy);
    CHECK(valid_all(fx.d.score));
    // Moving a bar keeps its ID; its index changes (R-029, R-163).
    auto mv = make_move(fx.d.score, b2, fx.flow, Slot::flow_bars, 3);
    REQUIRE(mv.has_value());
    fx.d.apply(*mv);
    map = BarMap::build(fx.d.score, fx.flow);
    REQUIRE(map.has_value());
    CHECK(map->index_of(b2) == std::optional<std::size_t>(3));
    CHECK(fx.d.score.find(b2) != nullptr);
    CHECK(valid_all(fx.d.score));
    // No index or number is stored (R-029, R-187): the dump has no such field.
    const std::string text = dump(fx.d.score);
    CHECK(text.find("bar.index") == std::string::npos);
    CHECK(text.find("bar.number ") == std::string::npos);
}

TEST_CASE("SPEC-001-R-029 SPEC-001-R-039 displayed bar numbers and beats are derived",
          "[model][time]") {
    TimeFixture fx;
    fx.d.set(fx.bar(1), Property::bar_display_text, std::optional<std::string>("2a"));
    fx.d.set(fx.bar(2), Property::bar_counts_for_numbering, false);
    fx.d.set(fx.bar(3), Property::bar_numbering_restart, std::optional<std::int64_t>(20));
    auto map = BarMap::build(fx.d.score, fx.flow).value();
    auto b0 = map.bar_and_beat(Anchor{fx.bar(0), rat(3, 8), 0});
    REQUIRE(b0.has_value());
    CHECK(b0->number == std::optional<std::int64_t>(1));
    CHECK(b0->beat == 2);
    CHECK(b0->beat_offset == rat(1, 8));
    auto b1 = map.bar_and_beat(Anchor{fx.bar(1), rat(0), 0}).value();
    CHECK(b1.number == std::optional<std::int64_t>(2));
    CHECK(b1.display_text == std::optional<std::string>("2a"));
    CHECK(map.bar_and_beat(Anchor{fx.bar(2), rat(0), 0}).value().number == std::nullopt);
    CHECK(map.bar_and_beat(Anchor{fx.bar(3), rat(3, 4), 0}).value().number ==
          std::optional<std::int64_t>(20));
    CHECK(map.bar_and_beat(Anchor{fx.bar(3), rat(3, 4), 0}).value().beat == 4);
}

TEST_CASE("SPEC-001-R-030 a pickup is an irregular, uncounted, short first bar; no completing bar "
          "is required",
          "[model][time]") {
    Doc d;
    const Id p = d.add_player("Voice");
    const Id f = d.flow({p}, 3, meter(4, 4), rat(1, 4));
    CHECK(valid_all(d.score));
    CHECK(has_pickup(d.score, f).value());
    auto map = BarMap::build(d.score, f).value();
    CHECK(map.is_pickup(0));
    // A quarter pickup in 4/4 is beat 4 (counted from the bar's end).
    auto beat = map.bar_and_beat(Anchor{d.bar(f, 0), rat(0), 0}).value();
    CHECK(beat.beat == 4);
    CHECK_FALSE(beat.number.has_value());
    CHECK(map.bar_and_beat(Anchor{d.bar(f, 1), rat(0), 0}).value().number ==
          std::optional<std::int64_t>(1));
    // The final bar may also be irregular, anywhere.
    d.set(d.bar(f, 2), Property::bar_actual_duration, rat(3, 4));
    CHECK(violates_all(d.score, "SPEC-001-INV-010"));
    d.set(d.bar(f, 2), Property::bar_irregular, true);
    CHECK(valid_all(d.score));
    CHECK_FALSE(has_pickup(Doc().score, Id()).has_value());
}

TEST_CASE("SPEC-001-R-031 a section start may carry a pause in rational seconds",
          "[model][time]") {
    TimeFixture fx;
    // A pause only with the section-start flag, and >= 0.
    auto pause = make_set(fx.d.score, fx.bar(1), Property::bar_section_pause,
                          std::optional<Rational>(rat(2)));
    REQUIRE(pause.has_value());
    auto r = apply_primitive(fx.d.score, *pause);
    REQUIRE_FALSE(r.has_value());
    CHECK(r.error().code() == ErrorCode::model_precondition);
    fx.d.set(fx.bar(1), Property::bar_section_start, true);
    fx.d.set(fx.bar(1), Property::bar_section_pause, std::optional<Rational>(rat(2)));
    auto neg = make_set(fx.d.score, fx.bar(1), Property::bar_section_pause,
                        std::optional<Rational>(rat(-1)));
    CHECK_FALSE(apply_primitive(fx.d.score, *neg).has_value());
    CHECK(valid_all(fx.d.score));
}

TEST_CASE("SPEC-001-R-032 meters: groups, bar duration, beat grouping, display, open",
          "[model][time]") {
    CHECK(meter_bar_duration(meter(3, 4)).value() == rat(3, 4));
    CHECK(meter_bar_duration(meter(6, 8)).value() == rat(3, 4));
    Meter additive;
    additive.groups = {MeterGroup{{2, 2, 3}, 8}};
    CHECK(meter_bar_duration(additive).value() == rat(7, 8));
    CHECK(meter_beats(additive).value() == std::vector<Rational>{rat(1, 4), rat(1, 4), rat(3, 8)});
    // Compound meters beat in dotted values; simple meters in their unit.
    CHECK(meter_beats(meter(6, 8)).value() == std::vector<Rational>{rat(3, 8), rat(3, 8)});
    CHECK(meter_beats(meter(12, 8)).value().size() == 4);
    CHECK(meter_beats(meter(3, 4)).value() ==
          std::vector<Rational>{rat(1, 4), rat(1, 4), rat(1, 4)});
    CHECK(meter_beats(meter(3, 8)).value().size() == 3);
    // Combined signatures: the first group sounds (3/4 + 6/8 interchangeable).
    Meter combined;
    combined.groups = {MeterGroup{{3}, 4}, MeterGroup{{6}, 8}};
    CHECK(meter_bar_duration(combined).value() == rat(3, 4));
    // An explicit grouping must sum to the bar.
    Meter m = meter(4, 4);
    m.beats = {rat(3, 8), rat(3, 8), rat(1, 4)};
    CHECK(meter_beats(m).value() == m.beats);
    TimeFixture fx;
    const Id change = fx.d.score.children(fx.flow, Slot::flow_meter_changes)[0];
    fx.d.set(change, Property::meter_value, m);
    CHECK(valid_all(fx.d.score));
    Meter wrong = meter(4, 4);
    wrong.beats = {rat(1, 2)};
    auto set = make_set(fx.d.score, change, Property::meter_value, wrong);
    CHECK_FALSE(apply_primitive(fx.d.score, *set).has_value());
    // Display styles; a custom display needs glyph names.
    Meter common = meter(4, 4);
    common.display = MeterDisplay::common;
    fx.d.set(change, Property::meter_value, common);
    Meter custom = meter(4, 4);
    custom.display = MeterDisplay::custom;
    CHECK_FALSE(apply_primitive(fx.d.score, *make_set(fx.d.score, change, Property::meter_value,
                                                       custom))
                     .has_value());
    custom.custom_glyphs = {"timeSig4", "timeSigCommon"};
    fx.d.set(change, Property::meter_value, custom);
    // Groups and numerators must be >= 1.
    Meter empty;
    empty.groups.clear();
    CHECK_FALSE(meter_bar_duration(empty).has_value());
    CHECK_FALSE(apply_primitive(fx.d.score, *make_set(fx.d.score, change, Property::meter_value,
                                                       meter(0, 4)))
                     .has_value());
    // Open (senza misura): bars of any length, set explicitly.
    Meter open = meter(4, 4);
    open.open = true;
    fx.d.set(change, Property::meter_value, open);
    fx.d.set(fx.bar(1), Property::bar_actual_duration, rat(7, 4));
    CHECK(valid_all(fx.d.score));
}

TEST_CASE("SPEC-001-R-033 SPEC-001-INV-010 the meter in force at a bar defines its nominal "
          "duration",
          "[model][time]") {
    TimeFixture fx;
    fx.d.add_meter(fx.flow, fx.bar(2), meter(3, 4));
    // Bars 2 and 3 are now 3/4 but still last a whole note.
    CHECK(violates_all(fx.d.score, "SPEC-001-INV-010"));
    fx.d.set(fx.bar(2), Property::bar_actual_duration, rat(3, 4));
    fx.d.set(fx.bar(3), Property::bar_actual_duration, rat(3, 4));
    CHECK(valid_all(fx.d.score));
    auto map = BarMap::build(fx.d.score, fx.flow).value();
    CHECK(*map.meter_at(1) == meter(4, 4));
    CHECK(*map.meter_at(3) == meter(3, 4));
    CHECK(map.length() == rat(7, 2));
}

TEST_CASE("SPEC-001-INV-011 the first bar of every flow has a global meter", "[model][time]") {
    TimeFixture fx;
    const Id change = fx.d.score.children(fx.flow, Slot::flow_meter_changes)[0];
    fx.d.set(change, Property::meter_position, Anchor{fx.bar(1), rat(0), 0});
    CHECK(violates_all(fx.d.score, "SPEC-001-INV-011"));
}

TEST_CASE("SPEC-001-R-034 SPEC-001-INV-012 meters change at bar starts; local meters keep the "
          "global bar duration",
          "[model][time]") {
    TimeFixture fx;
    // 8/8 (3+3+2 beaming) against 4/4 on one staff.
    // [confirm] SPEC-001-R-034 gives "12/8 against 4/4" as an example, but
    // 12/8 lasts 3/2 and 4/4 lasts 1, which its own rule (same bar duration)
    // forbids; the rule is implemented.
    Meter eight = meter(8, 8);
    eight.beats = {rat(3, 8), rat(3, 8), rat(1, 4)};
    fx.d.local_meter(fx.flow, fx.flute_staff, fx.bar(1), eight);
    CHECK(valid_all(fx.d.score));
    // 3/4 against 4/4 is not allowed (non-aligned polymeter is reserved).
    const Id bad = fx.d.local_meter(fx.flow, fx.trumpet_staff, fx.bar(2), meter(3, 4));
    CHECK(violates_all(fx.d.score, "SPEC-001-INV-012"));
    fx.d.set(bad, Property::local_meter_value, meter(2, 2));
    CHECK(valid_all(fx.d.score));
    // A global meter change in mid-bar, or at a grace slot.
    const Id change = fx.d.add_meter(fx.flow, fx.bar(3), meter(4, 4));
    fx.d.set(change, Property::meter_position, Anchor{fx.bar(3), rat(1, 4), 0});
    CHECK(violates_all(fx.d.score, "SPEC-001-INV-012"));
    fx.d.set(change, Property::meter_position, Anchor{fx.bar(3), rat(0), 0});
    CHECK(valid_all(fx.d.score));
    // Two global meter changes at one bar.
    fx.d.add_meter(fx.flow, fx.bar(3), meter(4, 4));
    CHECK(violates_all(fx.d.score, "SPEC-001-INV-012"));
}

TEST_CASE("SPEC-001-R-038 SPEC-001-INV-013 positions refer to a live bar of their flow and lie "
          "in it",
          "[model][time]") {
    TimeFixture fx;
    const Id c = fx.d.clef(fx.flow, fx.flute_staff, Anchor{fx.bar(1), rat(1, 2), 0},
                           Clef{ClefKind::f, 4, 0});
    CHECK(valid_all(fx.d.score));
    // Offset at the end of the bar: not allowed for a clef change.
    fx.d.set(c, Property::clef_position, Anchor{fx.bar(1), rat(1), 0});
    CHECK(violates_all(fx.d.score, "SPEC-001-INV-013"));
    // A bar of another flow.
    const Id other = fx.d.flow({fx.flute}, 1);
    fx.d.set(c, Property::clef_position, Anchor{fx.d.bar(other, 0), rat(0), 0});
    CHECK(violates_all(fx.d.score, "SPEC-001-INV-013"));
    // A missing bar.
    fx.d.set(c, Property::clef_position, Anchor{Id::from_value(999999), rat(0), 0});
    CHECK(violates_all(fx.d.score, "SPEC-001-INV-013"));
    // A grace slot where no grace note is.
    fx.d.set(c, Property::clef_position, Anchor{fx.bar(1), rat(1, 2), -1});
    CHECK(violates_all(fx.d.score, "SPEC-001-INV-013"));
    // ... and where one is (SPEC-001-R-023: a clef before grace notes).
    fx.d.fill(fx.flow, fx.flute_staff, fx.bar(1),
              {rest(nv(half)),
               with_grace(chord(nv(half), {pitch(Letter::C, 0, 5)}), GracePosition::before,
                          {chord(nv(eighth), {pitch(Letter::D, 0, 5)})})});
    CHECK(valid_all(fx.d.score));
    // A positive grace slot or negative offset is refused by the value check.
    auto pos = make_set(fx.d.score, c, Property::clef_position, Anchor{fx.bar(1), rat(0), 1});
    CHECK_FALSE(apply_primitive(fx.d.score, *pos).has_value());
    // Instrument changes are positions too.
    const Id ic = fx.d.score.children(fx.flow, Slot::flow_instrument_changes)[0];
    fx.d.set(ic, Property::change_position, Anchor{Id::from_value(999998), rat(0), 0});
    CHECK(violates_all(fx.d.score, "SPEC-001-INV-013"));
}

TEST_CASE("SPEC-001-R-039 SPEC-001-R-040 conversions between positions and flow time; positions "
          "are ordered by (flow time, grace slot)",
          "[model][time]") {
    Doc d;
    const Id p = d.add_player("Piano");
    const Id f = d.flow({p}, 1000, meter(3, 4), rat(1, 4));
    auto map = BarMap::build(d.score, f);
    REQUIRE(map.has_value());
    // Flow time of bar 500, offset 1/8: 1/4 + 499 x 3/4 + 1/8.
    const Anchor a{d.bar(f, 500), rat(1, 8), 0};
    const Rational t = rat(1, 4).add(rat(499 * 3, 4)).value().add(rat(1, 8)).value();
    CHECK(map->flow_time(a).value() == t);
    // Back to the position (half-open bar intervals).
    CHECK(map->position_at(t).value() == a);
    CHECK(map->position_at(map->start_of(7)).value() == Anchor{d.bar(f, 7), rat(0), 0});
    // The end of the flow is the end-of-bar anchor of the last bar.
    CHECK(map->position_at(map->length()).value() == Anchor{d.bar(f, 999), rat(3, 4), 0});
    CHECK_FALSE(map->position_at(rat(-1)).has_value());
    CHECK_FALSE(map->position_at(map->length().add(rat(1)).value()).has_value());
    // Ordering (R-040): flow time first, then grace slot.
    const auto x = map->instant(Anchor{d.bar(f, 3), rat(1, 4), -2}).value();
    const auto y = map->instant(Anchor{d.bar(f, 3), rat(1, 4), -1}).value();
    const auto z = map->instant(Anchor{d.bar(f, 3), rat(1, 4), 0}).value();
    CHECK(x < y);
    CHECK(y < z);
    CHECK(map->instant(Anchor{d.bar(f, 2), rat(3, 4), 0}).value() ==
          map->instant(Anchor{d.bar(f, 3), rat(0), 0}).value());
    CHECK_FALSE(map->flow_time(Anchor{Id::from_value(1), rat(0), 0}).has_value());
    CHECK_FALSE(map->flow_time(Anchor{d.bar(f, 3), rat(5, 4), 0}).has_value());
}

TEST_CASE("SPEC-001-R-001 SPEC-001-R-002 SPEC-001-INV-009 durations and offsets are exact; "
          "overflow is reported, never wrapped",
          "[model][time]") {
    TimeFixture fx;
    // Bars whose total length overflows: the bar map refuses with E-OVERFLOW.
    const Rational huge = Rational::make(std::numeric_limits<std::int64_t>::max() / 2, 1).value();
    fx.d.set(fx.bar(0), Property::bar_irregular, true);
    fx.d.set(fx.bar(1), Property::bar_irregular, true);
    fx.d.set(fx.bar(2), Property::bar_irregular, true);
    fx.d.set(fx.bar(0), Property::bar_actual_duration, huge);
    fx.d.set(fx.bar(1), Property::bar_actual_duration, huge);
    fx.d.set(fx.bar(2), Property::bar_actual_duration, huge);
    auto map = BarMap::build(fx.d.score, fx.flow);
    REQUIRE_FALSE(map.has_value());
    CHECK(map.error().code() == ErrorCode::model_overflow);
    // A meter whose numerator sum overflows.
    Meter m;
    m.groups = {MeterGroup{{std::numeric_limits<std::int64_t>::max(), 1}, 1}};
    CHECK(meter_bar_duration(m).error().code() == ErrorCode::model_overflow);
    // Durations stay exact (normalised rationals; INV-009 never fires on
    // values built by the model).
    TimeFixture ok;
    CHECK_FALSE(violates_all(ok.d.score, "SPEC-001-INV-009"));
}

TEST_CASE("SPEC-001-R-012 a flow contains at least one bar", "[model][time]") {
    Doc d;
    const Id p = d.add_player("Voice");
    const Id f = d.add_flow({p});
    CHECK(violates_all(d.score, "SPEC-001-R-012"));
    // Deleting the last bar of a flow is refused by the bar edit.
    TimeFixture fx;
    const std::vector<Id> all{fx.bar(0), fx.bar(1), fx.bar(2), fx.bar(3)};
    CHECK_FALSE(plan_delete_bars(fx.d.score, fx.flow, all).has_value());
    (void)f;
}

TEST_CASE("SPEC-001-R-023 clef changes: kind, line, octave, applies-to, at a position",
          "[model][time]") {
    TimeFixture fx;
    const Id c = fx.d.clef(fx.flow, fx.trumpet_staff, Anchor{fx.bar(2), rat(0), 0},
                           Clef{ClefKind::f, 4, 0}, ClefAppliesTo::concert_only);
    fx.d.clef(fx.flow, fx.trumpet_staff, Anchor{fx.bar(2), rat(0), 0}, Clef{ClefKind::g, 2, 0},
              ClefAppliesTo::transposed_only);
    fx.d.set(c, Property::clef_value, Clef{ClefKind::c, 3, 0}); // alto
    fx.d.set(c, Property::clef_value, Clef{ClefKind::g, 2, -1}); // treble 8vb
    fx.d.set(c, Property::clef_applies_to, ClefAppliesTo::both);
    CHECK(valid_all(fx.d.score));
    for (const Clef bad : {Clef{ClefKind::g, 0, 0}, Clef{ClefKind::g, 2, 3}}) {
        auto set = make_set(fx.d.score, c, Property::clef_value, bad);
        CHECK_FALSE(apply_primitive(fx.d.score, *set).has_value());
    }
}

TEST_CASE("SPEC-001-R-044 the reserved polymeter field is refused with E-UNSUPPORTED",
          "[model][time]") {
    TimeFixture fx;
    const Id tl = fx.d.timeline(fx.flow, fx.flute_staff);
    auto set = make_set(fx.d.score, tl, Property::timeline_independent_barlines, true);
    REQUIRE(set.has_value());
    auto r = apply_primitive(fx.d.score, *set);
    REQUIRE_FALSE(r.has_value());
    CHECK(r.error().code() == ErrorCode::model_unsupported);
    // A loaded document with the field set is rejected, not misread.
    auto parts = fx.d.score.to_parts().value();
    for (Object& o : parts.objects) {
        if (o.id == tl) {
            std::get<StaffTimelineData>(o.data).independent_barlines = true;
        }
    }
    auto loaded = Score::from_parts(parts);
    REQUIRE_FALSE(loaded.has_value());
    CHECK(loaded.error().code() == ErrorCode::model_unsupported);
}

TEST_CASE("SPEC-001-R-210 inserting bars at the flow start moves the flow-start objects",
          "[model][time]") {
    TimeFixture fx;
    const Id old_first = fx.bar(0);
    auto plan = plan_insert_bars(fx.d.score, fx.flow, 0, 2, rat(1));
    REQUIRE(plan.has_value());
    fx.d.apply_plan(*plan);
    CHECK(valid_all(fx.d.score));
    const Id first = fx.bar(0);
    CHECK(first != old_first);
    CHECK(fx.d.score.children(fx.flow, Slot::flow_bars).size() == 6);
    const Id meter_change = fx.d.score.children(fx.flow, Slot::flow_meter_changes)[0];
    CHECK(fx.d.data<MeterChangeData>(meter_change).position.bar == first);
    for (Id c : fx.d.score.children(fx.flow, Slot::flow_instrument_changes)) {
        CHECK(fx.d.data<InstrumentChangeData>(c).position.bar == first);
    }
    // Inserting in the middle changes no other object; an irregular length
    // gives irregular bars.
    auto mid = plan_insert_bars(fx.d.score, fx.flow, 3, 1, rat(3, 4));
    REQUIRE(mid.has_value());
    fx.d.apply_plan(*mid);
    CHECK(fx.d.data<BarData>(fx.bar(3)).irregular);
    CHECK(valid_all(fx.d.score));
    // Undo: the inverses restore the document exactly.
    Score undo = fx.d.score;
    for (auto it = mid->rbegin(); it != mid->rend(); ++it) {
        auto inv = inverse(*it).value();
        if (inv) {
            undo = apply_primitive(undo, *inv).value();
        }
    }
    CHECK(fx.d.score.children(fx.flow, Slot::flow_bars).size() == 7);
    CHECK(undo.children(fx.flow, Slot::flow_bars).size() == 6);
    CHECK_FALSE(plan_insert_bars(fx.d.score, fx.flow, 99, 1, rat(1)).has_value());
    CHECK_FALSE(plan_insert_bars(fx.d.score, fx.flow, 0, 0, rat(1)).has_value());
}

TEST_CASE("SPEC-001-R-162 SPEC-001-R-211 deleting bars deletes their cells and carries the "
          "state-carrying objects to the next bar",
          "[model][time]") {
    TimeFixture fx;
    // Content in bars 1 and 2, a 3/4 meter from bar 1 (bars 1-3 shortened),
    // clef changes in bar 1, an instrument change in bar 2.
    fx.d.add_meter(fx.flow, fx.bar(1), meter(3, 4));
    for (std::size_t i = 1; i < 4; ++i) {
        fx.d.set(fx.bar(i), Property::bar_actual_duration, rat(3, 4));
    }
    const Id flute2 = fx.d.add_instrument(fx.flute, "Piccolo");
    fx.d.change(fx.flow, fx.flute, flute2, Anchor{fx.bar(2), rat(0), 0});
    fx.d.clef(fx.flow, fx.flute_staff, Anchor{fx.bar(1), rat(0), 0}, Clef{ClefKind::f, 4, 0});
    const Id last_clef = fx.d.clef(fx.flow, fx.flute_staff, Anchor{fx.bar(1), rat(1, 4), 0},
                                   Clef{ClefKind::c, 3, 0});
    fx.d.fill(fx.flow, fx.flute_staff, fx.bar(1), {rest(nv(half, 1))});
    fx.d.fill(fx.flow, fx.trumpet_staff, fx.bar(2), {chord(nv(half, 1), {pitch(Letter::C, 0, 5)})});
    REQUIRE(valid_all(fx.d.score));
    const Id b1 = fx.bar(1);
    const Id b2 = fx.bar(2);
    const Id b3 = fx.bar(3);
    const std::vector<Id> cut{b1, b2};
    auto plan = plan_delete_bars(fx.d.score, fx.flow, cut);
    REQUIRE(plan.has_value());
    Doc after(fx.d.score);
    after.apply_plan(*plan);
    CHECK(valid_all(after.score));
    CHECK(after.score.find(b1) == nullptr);
    CHECK(after.score.find(b2) == nullptr);
    // The cells went with their bars.
    const Id tl = after.timeline(fx.flow, fx.flute_staff);
    CHECK(after.score.children(tl, Slot::timeline_cells).empty());
    // The 3/4 meter moved to bar 3 (the music after the cut keeps it).
    bool meter_at_b3 = false;
    for (Id c : after.score.children(fx.flow, Slot::flow_meter_changes)) {
        meter_at_b3 = meter_at_b3 || after.data<MeterChangeData>(c).position.bar == b3;
    }
    CHECK(meter_at_b3);
    // The last clef change of the range moved; the other was deleted.
    CHECK(after.data<ClefChangeData>(last_clef).position == Anchor{b3, rat(0), 0});
    CHECK(after.score.children(tl, Slot::timeline_clef_changes).size() == 1);
    // The piccolo change moved to bar 3.
    bool piccolo = false;
    for (Id c : after.score.children(fx.flow, Slot::flow_instrument_changes)) {
        piccolo = piccolo || (after.data<InstrumentChangeData>(c).instrument == flute2 &&
                              after.data<InstrumentChangeData>(c).position.bar == b3);
    }
    CHECK(piccolo);
    // Deleting the first bar carries the flow-start objects (R-210 via R-211).
    const std::vector<Id> head{fx.bar(0)};
    auto plan2 = plan_delete_bars(fx.d.score, fx.flow, head);
    REQUIRE(plan2.has_value());
    Doc after2(fx.d.score);
    after2.apply_plan(*plan2);
    CHECK(valid_all(after2.score));
    // Errors: a bar of another flow; a repeated bar.
    const std::vector<Id> twice{b3, b3};
    CHECK_FALSE(plan_delete_bars(fx.d.score, fx.flow, twice).has_value());
}

TEST_CASE("SPEC-001-R-162 deleting bars removes ties that crossed the cut", "[model][time]") {
    TimeFixture fx;
    const auto e0 = fx.d.fill(fx.flow, fx.flute_staff, fx.bar(0), {chord(nv(whole), {pitch(Letter::G, 0, 4)})});
    const auto e1 = fx.d.fill(fx.flow, fx.flute_staff, fx.bar(1), {chord(nv(whole), {pitch(Letter::G, 0, 4)})});
    const auto e2 = fx.d.fill(fx.flow, fx.flute_staff, fx.bar(2), {chord(nv(whole), {pitch(Letter::G, 0, 4)})});
    const Id n0 = fx.d.notes(e0[0])[0];
    const Id n1 = fx.d.notes(e1[0])[0];
    const Id n2 = fx.d.notes(e2[0])[0];
    fx.d.set(n0, Property::note_tie_target, n1);
    fx.d.set(n1, Property::note_tie_target, n2);
    REQUIRE(valid_all(fx.d.score));
    // Delete bar 1: the tie into it is removed (its target is deleted), and
    // nothing dangles.
    const std::vector<Id> cut{fx.bar(1)};
    auto plan = plan_delete_bars(fx.d.score, fx.flow, cut);
    REQUIRE(plan.has_value());
    Doc after(fx.d.score);
    after.apply_plan(*plan);
    CHECK(valid_all(after.score));
    CHECK_FALSE(after.data<NoteData>(n0).tie_target.is_valid());
}
