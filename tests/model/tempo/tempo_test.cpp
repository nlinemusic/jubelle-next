// Tests of tempo and recorded tempo (T-M01-06e; SPEC-001 section 5.11.1,
// 5.11.2): tempo marks, gradual changes, fermata playback, the effective
// tempo function and seconds, takes and points, recording, and the
// flow-start and state-carrying rules of bar edits for keys, tempo and
// swing.
#include "../structure/structure_support.h"

#include <catch2/catch_test_macros.hpp>
#include <cmath>

using namespace jm_test;

namespace {

bool near(double a, double b, double eps = 1e-6) {
    return std::fabs(a - b) <= eps;
}

double qpm(const Score& s, Id flow, Rational t) {
    auto m = TempoMap::build(s, flow);
    REQUIRE(m.has_value());
    return m->quarters_per_minute(t);
}

SpannerData tempo_change(TempoChange c, Anchor a, Anchor b) {
    return spanner_data(c, time_ends(a, b), SpannerScope::system);
}

} // namespace

TEST_CASE("SPEC-001-R-097 tempo marks store BPM, beat unit, text, display options, relative "
          "references and metric modulations",
          "[model][tempo]") {
    StructFixture fx;
    StructDoc& d = fx.d;
    TempoMarkData t = tempo_data(fx.at(2), 60, nv(quarter, 1));
    t.text = "Andante";
    t.parenthesised = true;
    t.equation = BeatEquation{nv(quarter, 1), nv(quarter)};
    const Id mark = d.tempo(fx.flow, t);
    CHECK(valid_complete(d.score));
    CHECK(near(qpm(d.score, fx.flow, rat(0)), 120));
    CHECK(near(qpm(d.score, fx.flow, rat(2)), 90)); // dotted quarter = 60
    // "a tempo": the tempo of the start mark.
    TempoMarkData a_tempo = tempo_data(fx.at(3), 72);
    a_tempo.relative = RelativeTempo{RelativeTempoKind::earlier_mark, fx.start_tempo};
    const Id rel = d.tempo(fx.flow, a_tempo);
    CHECK(valid_complete(d.score));
    CHECK(near(qpm(d.score, fx.flow, rat(3)), 120));
    // Value rules.
    CHECK(create_error(d, fx.flow, Slot::flow_tempo_marks, tempo_data(fx.at(1), 0)) ==
          ErrorCode::model_precondition);
    TempoMarkData bad = tempo_data(fx.at(1), 80);
    bad.relative = RelativeTempo{RelativeTempoKind::earlier_mark, Id()};
    CHECK(create_error(d, fx.flow, Slot::flow_tempo_marks, bad) == ErrorCode::model_precondition);
    bad.relative = RelativeTempo{RelativeTempoKind::before_last_gradual, fx.start_tempo};
    CHECK(create_error(d, fx.flow, Slot::flow_tempo_marks, bad) == ErrorCode::model_precondition);
    bad.relative.reset();
    bad.text = "";
    CHECK(create_error(d, fx.flow, Slot::flow_tempo_marks, bad) == ErrorCode::model_precondition);
    // A relative mark must name an earlier mark of its flow.
    {
        StructDoc w(d.score);
        w.set(fx.start_tempo, Property::tempo_relative,
              std::optional<RelativeTempo>(RelativeTempo{RelativeTempoKind::earlier_mark, rel}));
        CHECK(violates_all(w.score, "SPEC-001-R-097"));
    }
    // Two marks at one position [confirm].
    {
        StructDoc w(d.score);
        w.tempo(fx.flow, fx.at(2), 100);
        CHECK(violates_all(w.score, "SPEC-001-R-097"));
    }
    // Deleting the referenced mark makes the relative mark absolute at its
    // tempo (nullify, as SPEC-001-R-211 says for moved marks).
    {
        StructDoc w(d.score);
        w.set(rel, Property::tempo_relative,
              std::optional<RelativeTempo>(RelativeTempo{RelativeTempoKind::earlier_mark, mark}));
        w.apply_plan(plan_delete(w.score, mark).value());
        const auto& td = w.get<TempoMarkData>(rel);
        CHECK_FALSE(td.relative.has_value());
        CHECK(td.bpm == rat(60));
        CHECK(td.beat_unit == nv(quarter, 1));
        CHECK(valid_complete(w.score));
    }
}

TEST_CASE("SPEC-001-INV-038 every flow has a tempo mark at its start (the complete validator), "
          "which may be a hidden default",
          "[model][tempo][invariant]") {
    StructFixture fx;
    StructDoc& d = fx.d;
    d.set(fx.start_tempo, Property::tempo_display, TempoDisplay::hidden);
    CHECK(valid_complete(d.score));
    StructDoc w(d.score);
    w.apply_plan(plan_delete(w.score, fx.start_tempo).value());
    CHECK(violates_complete(w.score, "SPEC-001-INV-038"));
    // [confirm] validate_all does not run the flow-start presence checks
    // (the fixtures of T-M01-06c and T-M01-06d have no tempo marks).
    CHECK(validate_all(w.score).has_value());
    CHECK(invariant_of(validate_complete(w.score).error()) == "SPEC-001-INV-038");
    const auto labels = flow_start_invariants();
    CHECK(labels.size() == 2);
    // A mark not at the flow start does not count.
    w.tempo(fx.flow, fx.at(0, rat(1, 4)), 100);
    CHECK(violates_complete(w.score, "SPEC-001-INV-038"));
}

TEST_CASE("SPEC-001-R-098 SPEC-001-R-100 gradual tempo changes: targets, curves and the derived "
          "tempo function and seconds",
          "[model][tempo]") {
    StructFixture fx;
    StructDoc& d = fx.d;
    TempoChange rit;
    rit.target = TempoTarget{TempoTargetKind::absolute, rat(60)};
    const Id change = d.span(fx.flow, tempo_change(rit, fx.at(1), fx.at(2)));
    CHECK(valid_complete(d.score));
    CHECK(spanner_rules(SpannerKind::tempo_change).scopes ==
          (1u << static_cast<unsigned>(SpannerScope::system)));
    CHECK(near(qpm(d.score, fx.flow, rat(1)), 120));
    CHECK(near(qpm(d.score, fx.flow, rat(3, 2)), 90));
    CHECK(near(qpm(d.score, fx.flow, rat(2)), 60)); // the target holds after the change
    CHECK(near(qpm(d.score, fx.flow, rat(7, 2)), 60));
    // Seconds: a 4/4 bar at 120 quarters per minute lasts 2 s; the linear
    // change from 120 to 60 over one bar lasts 4 ln 2 s.
    auto map = TempoMap::build(d.score, fx.flow);
    REQUIRE(map.has_value());
    CHECK(near(map->seconds_between(rat(0), rat(1)), 2.0));
    CHECK(near(map->seconds_between(rat(1), rat(2)), 4.0 * std::log(2.0), 1e-7));
    CHECK(near(map->seconds_between(rat(2), rat(3)), 4.0));
    // A mark after the change sets a new tempo.
    {
        StructDoc w(d.score);
        w.tempo(fx.flow, fx.at(3), 100);
        CHECK(near(qpm(w.score, fx.flow, rat(3)), 100));
        // Target "until the next tempo mark": towards 100.
        TempoChange to_next;
        w.set(change, Property::spanner_content, SpannerContent(to_next));
        CHECK(near(qpm(w.score, fx.flow, rat(2)), 100));
        CHECK(near(qpm(w.score, fx.flow, rat(3, 2)), 110));
    }
    // Percentage target and an ease-in curve.
    {
        StructDoc w(d.score);
        TempoChange pct;
        pct.target = TempoTarget{TempoTargetKind::percentage, rat(50)};
        pct.curve = TempoCurve{TempoCurveKind::ease_in, rat(1)};
        w.set(change, Property::spanner_content, SpannerContent(pct));
        CHECK(near(qpm(w.score, fx.flow, rat(3, 2)), 105)); // 120 - 60 x 0.25
        CHECK(near(qpm(w.score, fx.flow, rat(2)), 60));
    }
    // "Tempo primo" before the last gradual change.
    {
        StructDoc w(d.score);
        TempoMarkData primo = tempo_data(fx.at(3), 50);
        primo.relative = RelativeTempo{RelativeTempoKind::before_last_gradual, Id()};
        w.tempo(fx.flow, primo);
        CHECK(valid_complete(w.score));
        CHECK(near(qpm(w.score, fx.flow, rat(3)), 120));
    }
    // Value rules.
    TempoChange custom;
    custom.direction = TempoChangeDirection::custom;
    CHECK(create_error(d, fx.flow, Slot::flow_spanners, tempo_change(custom, fx.at(2), fx.at(3))) ==
          ErrorCode::model_precondition);
    custom.text = "poco rit.";
    CHECK(creates(d, fx.flow, Slot::flow_spanners, tempo_change(custom, fx.at(2), fx.at(3))));
    TempoChange bad;
    bad.target = TempoTarget{TempoTargetKind::next_mark, rat(5)};
    CHECK(create_error(d, fx.flow, Slot::flow_spanners, tempo_change(bad, fx.at(2), fx.at(3))) ==
          ErrorCode::model_precondition);
    bad.target = TempoTarget{};
    bad.curve = TempoCurve{TempoCurveKind::power, rat(0)};
    CHECK(create_error(d, fx.flow, Slot::flow_spanners, tempo_change(bad, fx.at(2), fx.at(3))) ==
          ErrorCode::model_precondition);
    bad.curve = TempoCurve{TempoCurveKind::ease_out, rat(2)};
    CHECK(create_error(d, fx.flow, Slot::flow_spanners, tempo_change(bad, fx.at(2), fx.at(3))) ==
          ErrorCode::model_precondition);
    // Staff scope is not allowed for the kind.
    CHECK(create_error(d, fx.flow, Slot::flow_spanners,
                       spanner_data(rit, time_ends(fx.at(2), fx.at(3)), SpannerScope::staff,
                                    fx.flute_staff)) == ErrorCode::model_precondition);
}

TEST_CASE("SPEC-001-R-099 fermatas carry a hold factor or added time, and a pause after, in their "
          "playback block",
          "[model][tempo]") {
    StructFixture fx;
    StructDoc& d = fx.d;
    const auto here = d.fill(fx.flow, fx.flute_staff, fx.bar(0), {chord(nv(whole), {pitch(Letter::C, 0, 5)})});
    const std::string hold(fermata_hold_factor);
    const std::string added(fermata_added_seconds);
    const std::string pause(fermata_pause_after);
    AttachmentData f = att(Articulation{ArticulationKind::fermata});
    f.playback = {{hold, rat(2)}, {pause, rat(1, 2)}};
    const Id a = d.attach(here[0], f);
    CHECK(valid_complete(d.score));
    CHECK(dump(d.score).find("[\"fermata.hold_factor\":2/1, \"fermata.pause_after\":1/2]") != std::string::npos);
    exact_inverse(d.score, make_set(d.score, a, Property::attachment_playback,
                                    PlaybackOverrides{{added, rat(3)}})
                               .value());
    // Not both, not negative, fermata kinds only.
    CHECK(d.fails_with(make_set(d.score, a, Property::attachment_playback,
                                PlaybackOverrides{{added, rat(1)}, {hold, rat(2)}})
                           .value()) == ErrorCode::model_precondition);
    CHECK(d.fails_with(make_set(d.score, a, Property::attachment_playback, PlaybackOverrides{{hold, rat(0)}})
                           .value()) == ErrorCode::model_precondition);
    CHECK(d.fails_with(make_set(d.score, a, Property::attachment_playback, PlaybackOverrides{{pause, rat(-1)}})
                           .value()) == ErrorCode::model_precondition);
    CHECK(d.fails_with(make_set(d.score, a, Property::attachment_content,
                                AttachmentContent(Articulation{ArticulationKind::staccato}))
                           .value()) == ErrorCode::model_precondition);
}

TEST_CASE("SPEC-001-R-101 SPEC-001-R-102 SPEC-001-R-103 SPEC-001-INV-039 recorded tempo: an "
          "enabled track's takes define the tempo; points and takes are ordered and positive",
          "[model][tempo][invariant]") {
    StructFixture fx;
    StructDoc& d = fx.d;
    const Id track = d.track(fx.flow, true);
    const Id take = d.take(track, fx.at(1), fx.at(3));
    d.point(take, fx.at(1), 100, TempoTransition::linear);
    const Id p2 = d.point(take, fx.at(2), 80);
    CHECK(valid_complete(d.score));
    CHECK(near(qpm(d.score, fx.flow, rat(0)), 120));     // printed
    CHECK(near(qpm(d.score, fx.flow, rat(1)), 100));     // recorded
    CHECK(near(qpm(d.score, fx.flow, rat(3, 2)), 90));   // linear to the next point
    CHECK(near(qpm(d.score, fx.flow, rat(5, 2)), 80));   // step after the last point
    CHECK(near(qpm(d.score, fx.flow, rat(3)), 120));     // printed again after the take
    // A disabled track leaves the printed tempo; printed marks never change.
    {
        StructDoc w(d.score);
        w.set(track, Property::track_enabled, false);
        CHECK(near(qpm(w.score, fx.flow, rat(1)), 120));
        CHECK(w.get<TempoMarkData>(fx.start_tempo).bpm == rat(120));
    }
    // The pass number is reserved (SPEC-001-R-103).
    CHECK(d.fails_with(make_set(d.score, p2, Property::point_pass, std::optional<std::int64_t>(2)).value()) ==
          ErrorCode::model_unsupported);
    // INV-039: BPM > 0; points inside the take and ordered; takes do not
    // overlap.
    {
        StructDoc w(d.score);
        w.set(p2, Property::point_bpm, rat(0));
        CHECK(violates_all(w.score, "SPEC-001-INV-039"));
    }
    {
        StructDoc w(d.score);
        w.set(p2, Property::point_position, fx.at(3));
        CHECK(violates_all(w.score, "SPEC-001-INV-039"));
    }
    {
        StructDoc w(d.score);
        w.set(p2, Property::point_position, fx.at(1));
        CHECK(violates_all(w.score, "SPEC-001-INV-039"));
    }
    {
        StructDoc w(d.score);
        w.take(track, fx.at(2), fx.at(3));
        CHECK(violates_all(w.score, "SPEC-001-INV-039"));
    }
    {
        StructDoc w(d.score);
        w.track(fx.flow, false);
        CHECK(violates_all(w.score, "SPEC-001-R-101"));
    }
    // Value rules: an ISO 8601 date; a curve shape only for curves.
    TempoTakeData bad_take;
    bad_take.start = fx.at(0);
    bad_take.end = fx.at(1);
    bad_take.date = "16 Dec";
    CHECK(create_error(d, track, Slot::track_takes, bad_take) == ErrorCode::model_precondition);
    TempoPointData bad_point;
    bad_point.position = fx.at(1);
    bad_point.shape = rat(2);
    CHECK(create_error(d, take, Slot::take_points, bad_point) == ErrorCode::model_precondition);
}

TEST_CASE("SPEC-001-R-102 recording a take replaces the parts of existing takes in its range, "
          "splitting them, in one transaction",
          "[model][tempo]") {
    StructFixture fx;
    StructDoc& d = fx.d;
    const Id track = d.track(fx.flow, true);
    const Id old = d.take(track, fx.at(0), fx.bar_end(3));
    for (std::size_t b = 0; b < 4; ++b) {
        d.point(old, fx.at(b), 100 + static_cast<std::int64_t>(b));
    }
    REQUIRE(valid_complete(d.score));
    TempoTakeData take;
    take.start = fx.at(1);
    take.end = fx.at(3);
    take.source = TakeSource::midi_note;
    TempoPointData p;
    p.position = fx.at(1);
    p.bpm = rat(70);
    auto plan = plan_record_take(d.score, fx.flow, take, {p});
    REQUIRE(plan.has_value());
    const Score after = applied(d.score, *plan);
    CHECK(valid_complete(after));
    const auto takes = after.children(track, Slot::track_takes);
    REQUIRE(takes.size() == 3);
    CHECK(takes[0] == old);
    CHECK(after.children(takes[0], Slot::take_points).size() == 1); // bar 0
    CHECK(after.children(takes[1], Slot::take_points).size() == 1); // the new one
    CHECK(after.children(takes[2], Slot::take_points).size() == 1); // bar 3, moved
    CHECK(near(qpm(after, fx.flow, rat(0)), 100));
    CHECK(near(qpm(after, fx.flow, rat(2)), 70));
    CHECK(near(qpm(after, fx.flow, rat(3)), 103));
    // One transaction: the inverses in reverse order restore the start.
    Score undo = after;
    for (auto it = plan->rbegin(); it != plan->rend(); ++it) {
        auto inv = inverse(*it).value();
        if (inv) {
            undo = apply_primitive(undo, *inv).value();
        }
    }
    CHECK(canonically_equal(undo, d.score, CompareAllocator::no, CompareSaveStamps::yes));
    // Recording over everything deletes the old take; a flow without a
    // track gets one.
    take.start = fx.at(0);
    take.end = fx.bar_end(3);
    p.position = fx.at(0);
    const Score all = applied(d.score, plan_record_take(d.score, fx.flow, take, {p}).value());
    CHECK(all.find(old) == nullptr);
    CHECK(valid_complete(all));
    StructDoc fresh(d.score);
    fresh.apply_plan(plan_delete(fresh.score, track).value());
    const Score made = applied(fresh.score, plan_record_take(fresh.score, fx.flow, take, {p}).value());
    CHECK(made.children(fx.flow, Slot::flow_tempo_tracks).size() == 1);
    // Points outside the range are refused.
    p.position = fx.bar_end(3);
    CHECK_FALSE(plan_record_take(d.score, fx.flow, take, {p}).has_value());
}

TEST_CASE("SPEC-001-R-100 SPEC-001-R-103 the time in seconds follows the playback order",
          "[model][tempo]") {
    StructFixture fx;
    fx.d.end_repeat(fx.bar(1));
    auto timing = playback_timing(fx.d.score, fx.flow);
    REQUIRE(timing.has_value());
    REQUIRE(timing->size() == 6);
    for (std::size_t i = 0; i < timing->size(); ++i) {
        CHECK(near((*timing)[i].start_seconds, 2.0 * static_cast<double>(i)));
        CHECK(near((*timing)[i].duration_seconds, 2.0));
    }
    CHECK((*timing)[3].pass == 2);
}

TEST_CASE("SPEC-001-R-210 inserting bars at the flow start moves the first key and tempo mark",
          "[model][tempo][time]") {
    StructFixture fx;
    StructDoc& d = fx.d;
    d.apply_plan(plan_insert_bars(d.score, fx.flow, 0, 2, rat(1)).value());
    const Id first = d.bar(fx.flow, 0);
    CHECK(d.get<KeyChangeData>(fx.start_key).position.bar == first);
    CHECK(d.get<TempoMarkData>(fx.start_tempo).position.bar == first);
    CHECK(valid_complete(d.score));
}

TEST_CASE("SPEC-001-R-211 deleting bars keeps the key, tempo and swing in force after the cut",
          "[model][tempo][time]") {
    StructFixture fx;
    StructDoc& d = fx.d;
    const Id g_major = d.key(fx.flow, fx.at(1), std_key(1));
    const Id slow = d.tempo(fx.flow, fx.at(1, rat(1, 2)), 90);
    const Id swing = d.swing_change(fx.flow, fx.at(1), builtin_feel(BuiltInFeel::medium));
    const Id local = d.local_key(fx.flow, fx.flute_staff, fx.at(1), std_key(-1));
    TempoMarkData rel = tempo_data(fx.at(2), 120);
    rel.relative = RelativeTempo{RelativeTempoKind::earlier_mark, slow};
    const Id relative = d.tempo(fx.flow, rel);
    REQUIRE(valid_complete(d.score));
    const std::vector<Id> cut{fx.bar(1)};
    const Score after = applied(d.score, plan_delete_bars(d.score, fx.flow, cut).value());
    CHECK(valid_complete(after));
    const Id bar2 = fx.bar(2);
    CHECK(std::get<KeyChangeData>(after.find(g_major)->data).position == Anchor{bar2, rat(0), 0});
    CHECK(std::get<SwingChangeData>(after.find(swing)->data).position.bar == bar2);
    CHECK(std::get<LocalKeyChangeData>(after.find(local)->data).position.bar == bar2);
    // Bar 2 already had a tempo mark at its start: the moved one is deleted,
    // and the relative mark naming it becomes absolute at its tempo.
    CHECK(after.find(slow) == nullptr);
    const auto& rd = std::get<TempoMarkData>(after.find(relative)->data);
    CHECK_FALSE(rd.relative.has_value());
    CHECK(rd.bpm == rat(90));
    auto key = key_at(after, fx.flow, fx.upper, Anchor{bar2, rat(1, 2), 0});
    REQUIRE(key.has_value());
    CHECK(key->key == std_key(1));
    // Deleting the first bar carries the flow-start key and tempo on.
    const std::vector<Id> first{fx.bar(0)};
    const Score cut_start = applied(d.score, plan_delete_bars(d.score, fx.flow, first).value());
    CHECK(valid_complete(cut_start));
}
