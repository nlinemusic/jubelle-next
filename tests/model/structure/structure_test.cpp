// Tests of structure and navigation (T-M01-06e; SPEC-001 section 5.10):
// repeat flags, voltas, markers, jumps, bar repeats, playback passages, the
// derived playback order, bar deletion, the libraries, and the structure
// invariants INV-035 to INV-037, INV-048, INV-051.
#include "structure_support.h"

#include <catch2/catch_test_macros.hpp>

using namespace jm_test;

TEST_CASE("SPEC-001-R-090 repeat flags are bar properties with play count and playRepeat, "
          "independent of the barline",
          "[model][structure]") {
    StructFixture fx;
    StructDoc& d = fx.d;
    CHECK_FALSE(d.get<BarData>(fx.bar(0)).start_repeat);
    CHECK_FALSE(d.get<BarData>(fx.bar(1)).end_repeat.has_value());
    d.start_repeat(fx.bar(0));
    d.end_repeat(fx.bar(1));
    const auto& er = *d.get<BarData>(fx.bar(1)).end_repeat;
    CHECK(er.play_count == 2); // default: played twice
    CHECK(er.play);            // default: playRepeat on
    CHECK(d.get<BarData>(fx.bar(1)).end_barline == BarlineKind::single);
    d.set(fx.bar(1), Property::bar_end_barline, BarlineKind::final_bar);
    CHECK(d.get<BarData>(fx.bar(1)).end_repeat.has_value());
    CHECK(valid_complete(d.score));
    const std::string text = dump(d.score);
    CHECK(text.find("bar.start_repeat true") != std::string::npos);
    CHECK(text.find("bar.end_repeat { play_count=2 play=true }") != std::string::npos);
    exact_inverse(d.score, make_set(d.score, fx.bar(1), Property::bar_end_repeat,
                                    std::optional<EndRepeat>(EndRepeat{3, false}))
                               .value());
}

TEST_CASE("SPEC-001-INV-035 an end repeat with a play count below 2 is detected",
          "[model][structure][invariant]") {
    StructFixture fx;
    StructDoc& d = fx.d;
    d.end_repeat(fx.bar(1), 1);
    CHECK(violates_all(d.score, "SPEC-001-INV-035"));
    d.end_repeat(fx.bar(1), 3);
    CHECK(valid_complete(d.score));
}

TEST_CASE("SPEC-001-R-091 SPEC-001-INV-036 voltas are bar-aligned system spanners; groups need an "
          "end repeat, unique ending numbers and no overlap",
          "[model][structure][invariant]") {
    StructFixture fx;
    StructDoc& d = fx.d;
    d.end_repeat(fx.bar(1));
    const Id first = d.volta(fx.flow, fx.at(1), fx.at(2), {1});
    const Id second = d.volta(fx.flow, fx.at(2), fx.bar_end(2), {2});
    CHECK(valid_complete(d.score));
    const Volta& v = std::get<Volta>(d.spanner_of(first).content);
    CHECK(v.play);
    CHECK(v.hook == VoltaHook::closed);
    CHECK(spanner_rules(SpannerKind::volta).bar_aligned);
    CHECK(rules_allow(spanner_rules(SpannerKind::volta), SpannerScope::system));
    // Value rules: endings positive, ascending, unique; custom text not empty.
    Volta bad;
    bad.endings = {2, 1};
    CHECK(create_error(d, fx.flow, Slot::flow_spanners,
                       spanner_data(bad, time_ends(fx.at(3), fx.bar_end(3)), SpannerScope::system)) ==
          ErrorCode::model_precondition);
    bad.endings = {};
    CHECK(create_error(d, fx.flow, Slot::flow_spanners,
                       spanner_data(bad, time_ends(fx.at(3), fx.bar_end(3)), SpannerScope::system)) ==
          ErrorCode::model_precondition);
    // Not bar-aligned: INV-031 (the spanner checks).
    {
        StructDoc w(d.score);
        w.volta(fx.flow, fx.at(3, rat(1, 4)), fx.bar_end(3), {3});
        CHECK(violates_all(w.score, "SPEC-001-INV-031"));
    }
    // A repeated ending number within the group.
    {
        StructDoc w(d.score);
        w.set(second, Property::spanner_content, SpannerContent(Volta{{1}, {}, VoltaHook::open, true}));
        CHECK(violates_all(w.score, "SPEC-001-INV-036"));
    }
    // No end repeat in the first volta.
    {
        StructDoc w(d.score);
        w.set(fx.bar(1), Property::bar_end_repeat, std::optional<EndRepeat>());
        CHECK(violates_all(w.score, "SPEC-001-INV-036"));
    }
    // Overlapping voltas.
    {
        StructDoc w(d.score);
        w.volta(fx.flow, fx.at(2), fx.bar_end(3), {3});
        CHECK(violates_all(w.score, "SPEC-001-INV-036"));
    }
}

TEST_CASE("SPEC-001-R-092 SPEC-001-R-093 SPEC-001-INV-037 markers and jumps refer to markers of "
          "their flow of the right kind",
          "[model][structure][invariant]") {
    StructFixture fx;
    StructDoc& d = fx.d;
    const Id segno = d.marker(fx.flow, fx.at(1), MarkerKind::segno, "segno");
    const Id fine = d.marker(fx.flow, fx.bar_end(2), MarkerKind::fine, "fine");
    const Id jump = d.jump(fx.flow, jump_data(fx.bar_end(3), JumpKind::dal_segno, JumpEnding::al_fine,
                                              segno, fine));
    CHECK(valid_complete(d.score));
    const JumpData& jd = d.get<JumpData>(jump);
    CHECK_FALSE(jd.play_repeats); // default: repeats not taken after D.S.
    CHECK(jd.play);
    // Value rules.
    CHECK(create_error(d, fx.flow, Slot::flow_markers,
                       marker_data(fx.at(0), MarkerKind::coda, "")) == ErrorCode::model_precondition);
    MarkerData glyph = marker_data(fx.at(0), MarkerKind::coda, "coda");
    glyph.glyph = "Coda Square";
    CHECK(create_error(d, fx.flow, Slot::flow_markers, glyph) == ErrorCode::model_precondition);
    glyph.glyph = "codaSquare";
    CHECK(creates(d, fx.flow, Slot::flow_markers, glyph));
    // Wrong kinds.
    {
        StructDoc w(d.score);
        w.set(jump, Property::jump_target, fine);
        CHECK(violates_all(w.score, "SPEC-001-INV-037"));
    }
    {
        StructDoc w(d.score);
        w.set(jump, Property::jump_ending, JumpEnding::al_coda);
        CHECK(violates_all(w.score, "SPEC-001-INV-037"));
    }
    {
        StructDoc w(d.score);
        w.set(jump, Property::jump_kind, JumpKind::da_capo);
        CHECK(violates_all(w.score, "SPEC-001-INV-037"));
    }
    // A marker of another flow.
    {
        StructDoc w(d.score);
        const Id other = w.flow({fx.flute}, 2);
        const Id foreign = w.marker(other, Anchor{w.bar(other, 0), rat(0), 0}, MarkerKind::segno, "s");
        w.set(jump, Property::jump_target, foreign);
        CHECK(violates_all(w.score, "SPEC-001-INV-037"));
    }
    // al Coda with To Coda and Coda.
    {
        StructDoc w(d.score);
        const Id to_coda = w.marker(fx.flow, fx.bar_end(1), MarkerKind::to_coda, "coda");
        const Id coda = w.marker(fx.flow, fx.at(3), MarkerKind::coda, "coda");
        w.jump(fx.flow, jump_data(fx.bar_end(2), JumpKind::da_capo, JumpEnding::al_coda, Id(), to_coda, coda));
        CHECK(valid_all(w.score));
    }
    // Markers and jumps may stand at the barline (end-of-bar anchors).
    CHECK(d.get<MarkerData>(fine).position.offset == rat(1));
}

TEST_CASE("SPEC-001-R-161 a navigation marker referenced by a jump cannot be deleted until the jump "
          "is",
          "[model][structure][policy]") {
    StructFixture fx;
    StructDoc& d = fx.d;
    const Id segno = d.marker(fx.flow, fx.at(1), MarkerKind::segno, "segno");
    const Id jump = d.jump(fx.flow, jump_data(fx.bar_end(3), JumpKind::dal_segno, JumpEnding::none, segno));
    auto refused = plan_delete(d.score, segno);
    REQUIRE_FALSE(refused.has_value());
    CHECK(refused.error().code() == ErrorCode::model_referenced);
    d.apply_plan(plan_delete(d.score, jump).value());
    d.apply_plan(plan_delete(d.score, segno).value());
    CHECK(d.score.find(segno) == nullptr);
    CHECK(valid_complete(d.score));
}

TEST_CASE("SPEC-001-R-094 SPEC-001-INV-051 bar repeats: group size, multiples, bars before, covered "
          "cells",
          "[model][structure][invariant]") {
    StructFixture fx;
    StructDoc& d = fx.d;
    const Id one = d.span(fx.flow, spanner_data(BarRepeat{1, std::nullopt},
                                                time_ends(fx.at(1), fx.at(3)), SpannerScope::staff,
                                                fx.flute_staff));
    CHECK(valid_complete(d.score));
    CHECK(create_error(d, fx.flow, Slot::flow_spanners,
                       spanner_data(BarRepeat{3, std::nullopt}, time_ends(fx.at(1), fx.at(3)),
                                    SpannerScope::staff, fx.flute_staff)) ==
          ErrorCode::model_precondition);
    CHECK(create_error(d, fx.flow, Slot::flow_spanners,
                       spanner_data(BarRepeat{1, 0}, time_ends(fx.at(1), fx.at(3)),
                                    SpannerScope::staff, fx.flute_staff)) ==
          ErrorCode::model_precondition);
    // Two bars of a two-bar repeat need two bars before it.
    {
        StructDoc w(d.score);
        w.set(one, Property::spanner_content, SpannerContent(BarRepeat{2, 1}));
        CHECK(violates_all(w.score, "SPEC-001-INV-051"));
        w.set(one, Property::spanner_ends, time_ends(fx.at(2), fx.bar_end(3)));
        CHECK(valid_all(w.score));
        // Three bars are not a multiple of 2.
        w.set(one, Property::spanner_ends, time_ends(fx.at(1), fx.bar_end(3)));
        CHECK(violates_all(w.score, "SPEC-001-INV-051"));
    }
    // A covered cell holding music.
    {
        StructDoc w(d.score);
        w.fill(fx.flow, fx.flute_staff, fx.bar(2), {chord(nv(whole), {pitch(Letter::C, 0, 5)})});
        CHECK(violates_all(w.score, "SPEC-001-INV-051"));
    }
    // A covered cell with only a voice-1 bar rest is allowed.
    {
        StructDoc w(d.score);
        w.fill(fx.flow, fx.flute_staff, fx.bar(2), {bar_rest()});
        CHECK(valid_all(w.score));
    }
}

TEST_CASE("SPEC-001-R-136 SPEC-001-INV-048 a playback passage is scoped to one instrument with "
          "start < end; it goes with its instrument",
          "[model][structure][invariant]") {
    StructFixture fx;
    StructDoc& d = fx.d;
    PlaybackPassage pp;
    pp.instrument = fx.flute_inst;
    pp.blocks = {ArticulationOverrideBlock{"accent", {{"velocity", rat(10)}}},
                 ArticulationOverrideBlock{"staccato", {{"length", rat(1, 2)}}}};
    const Id passage = d.span(fx.flow, spanner_data(pp, time_ends(fx.at(0), fx.at(2)),
                                                    SpannerScope::instrument));
    CHECK(valid_complete(d.score));
    // Blocks must be sorted by articulation without duplicates.
    PlaybackPassage unsorted = pp;
    std::swap(unsorted.blocks[0], unsorted.blocks[1]);
    CHECK(create_error(d, fx.flow, Slot::flow_spanners,
                       spanner_data(unsorted, time_ends(fx.at(0), fx.at(2)), SpannerScope::instrument)) ==
          ErrorCode::model_precondition);
    // An instrument of a player not in the flow.
    {
        StructDoc w(d.score);
        const Id other = w.add_player("Other");
        PlaybackPassage x = pp;
        x.instrument = w.first_instrument(other);
        w.set(passage, Property::spanner_content, SpannerContent(x));
        CHECK(violates_all(w.score, "SPEC-001-INV-048"));
    }
    // start = end (with the spanner rule INV-030).
    {
        StructDoc w(d.score);
        w.set(passage, Property::spanner_ends, time_ends(fx.at(1), fx.at(1)));
        CHECK(violates_all(w.score, "SPEC-001-INV-048"));
    }
    // Deleting the player (with its instrument) deletes the passage
    // (cascade).
    auto plan = plan_delete(d.score, fx.flute);
    REQUIRE(plan.has_value());
    const Score after = applied(d.score, *plan);
    CHECK(after.find(passage) == nullptr);
}

TEST_CASE("SPEC-001-R-096 SPEC-001-R-095 the playback order follows repeats, play counts, "
          "playRepeat, section starts and voltas",
          "[model][structure][playback]") {
    using V = std::vector<std::size_t>;
    {
        StructFixture fx;
        CHECK(fx.order() == V{0, 1, 2, 3});
        fx.d.end_repeat(fx.bar(1));
        CHECK(fx.order() == V{0, 1, 0, 1, 2, 3}); // implicit start at the flow start
        fx.d.start_repeat(fx.bar(1));
        CHECK(fx.order() == V{0, 1, 1, 2, 3});
        fx.d.end_repeat(fx.bar(1), 3);
        CHECK(fx.order() == V{0, 1, 1, 1, 2, 3});
        fx.d.end_repeat(fx.bar(1), 3, false); // playRepeat off: straight on
        CHECK(fx.order() == V{0, 1, 2, 3});
        // Pass numbers.
        fx.d.end_repeat(fx.bar(1), 2);
        auto o = playback_order(fx.d.score, fx.flow);
        REQUIRE(o.has_value());
        CHECK((*o)[1].pass == 1);
        CHECK((*o)[2].pass == 2);
    }
    {
        // A section start is an implicit repeat start; the bar after an end
        // repeat starts the next section.
        StructFixture fx;
        fx.d.set(fx.bar(1), Property::bar_section_start, true);
        fx.d.end_repeat(fx.bar(2));
        CHECK(fx.order() == V{0, 1, 2, 1, 2, 3});
        fx.d.end_repeat(fx.bar(3));
        CHECK(fx.order() == V{0, 1, 2, 1, 2, 3, 3});
    }
    {
        // |: 0 | 1. 1 :| 2. 2 | 3
        StructFixture fx;
        fx.d.end_repeat(fx.bar(1));
        fx.d.volta(fx.flow, fx.at(1), fx.at(2), {1});
        const Id second = fx.d.volta(fx.flow, fx.at(2), fx.at(3), {2});
        CHECK(valid_complete(fx.d.score));
        CHECK(fx.order() == V{0, 1, 0, 2, 3});
        // A volta whose play switch is off is skipped [confirm].
        fx.d.set(second, Property::spanner_content, SpannerContent(Volta{{2}, {}, VoltaHook::closed, false}));
        CHECK(fx.order() == V{0, 1, 0, 3});
    }
    {
        // Three passes with endings 1.-2. and 3.
        StructFixture fx;
        fx.d.end_repeat(fx.bar(1), 3);
        fx.d.volta(fx.flow, fx.at(1), fx.at(2), {1, 2});
        fx.d.volta(fx.flow, fx.at(2), fx.at(3), {3});
        CHECK(fx.order() == V{0, 1, 0, 1, 0, 2, 3});
    }
}

TEST_CASE("SPEC-001-R-096 SPEC-001-R-093 the playback order follows D.C. al Fine, D.S. al Coda, "
          "the play-repeats flag and the play switches",
          "[model][structure][playback]") {
    using V = std::vector<std::size_t>;
    {
        // 0 |: 1 :| 2 (Fine at its end) | 3 D.C. al Fine
        StructFixture fx;
        fx.d.start_repeat(fx.bar(1));
        fx.d.end_repeat(fx.bar(1));
        const Id fine = fx.d.marker(fx.flow, fx.bar_end(2), MarkerKind::fine, "fine");
        const Id dc = fx.d.jump(fx.flow, jump_data(fx.bar_end(3), JumpKind::da_capo, JumpEnding::al_fine,
                                                   Id(), fine));
        CHECK(valid_complete(fx.d.score));
        CHECK(fx.order() == V{0, 1, 1, 2, 3, 0, 1, 2}); // repeats not taken after the jump
        fx.d.set(dc, Property::jump_play_repeats, true);
        CHECK(fx.order() == V{0, 1, 1, 2, 3, 0, 1, 1, 2});
        fx.d.set(dc, Property::jump_play, false);
        CHECK(fx.order() == V{0, 1, 1, 2, 3});
    }
    {
        // 0 | 1 (segno) | 2 (To Coda at its end) D.S. al Coda at 2? Layout:
        // bar 0, bar 1 (Segno), bar 2 (To Coda at end), bar 3 (Coda) with the
        // D.S. al Coda at the end of bar 2 [it is taken once].
        StructFixture fx;
        StructDoc& d = fx.d;
        const Id segno = d.marker(fx.flow, fx.at(1), MarkerKind::segno, "segno");
        const Id to_coda = d.marker(fx.flow, fx.bar_end(1), MarkerKind::to_coda, "coda");
        const Id coda = d.marker(fx.flow, fx.at(3), MarkerKind::coda, "coda");
        d.jump(fx.flow, jump_data(fx.bar_end(2), JumpKind::dal_segno, JumpEnding::al_coda, segno, to_coda,
                                  coda));
        CHECK(valid_complete(d.score));
        CHECK(fx.order() == V{0, 1, 2, 1, 3});
    }
}

TEST_CASE("SPEC-001-R-162 deleting bars deletes markers and jumps in them, jumps naming them, and "
          "clips voltas and bar repeats",
          "[model][structure][policy]") {
    StructFixture fx;
    StructDoc& d = fx.d;
    // A fifth and sixth bar.
    d.apply_plan(plan_insert_bars(d.score, fx.flow, 4, 2, rat(1)).value());
    const Id segno = d.marker(fx.flow, fx.at(1), MarkerKind::segno, "segno");
    const Id jump = d.jump(fx.flow, jump_data(fx.bar_end(4), JumpKind::dal_segno, JumpEnding::none, segno));
    const Id kept = d.marker(fx.flow, fx.at(4), MarkerKind::coda, "coda");
    const Id repeat = d.span(fx.flow, spanner_data(BarRepeat{2, std::nullopt}, time_ends(fx.at(2), fx.at(4)),
                                                   SpannerScope::staff, fx.flute_staff));
    CHECK(valid_complete(d.score));
    const std::vector<Id> cut{fx.bar(1)};
    const Score after = applied(d.score, plan_delete_bars(d.score, fx.flow, cut).value());
    CHECK(after.find(segno) == nullptr);
    CHECK(after.find(jump) == nullptr); // it named a deleted marker
    CHECK(after.find(kept) != nullptr);
    // The two-bar repeat keeps its two bars but would have only one bar
    // before it: deleted [confirm].
    CHECK(after.find(repeat) == nullptr);
    CHECK(valid_complete(after));
}

TEST_CASE("SPEC-001-R-094 deleting a covered bar clips a bar repeat to the largest remaining "
          "multiple of its group size, or deletes it",
          "[model][structure][policy]") {
    StructFixture fx;
    StructDoc& d = fx.d;
    d.apply_plan(plan_insert_bars(d.score, fx.flow, 4, 4, rat(1)).value()); // eight bars
    const Id two = d.span(fx.flow, spanner_data(BarRepeat{2, std::nullopt}, time_ends(fx.at(2), fx.at(6)),
                                                SpannerScope::staff, fx.flute_staff));
    CHECK(valid_complete(d.score));
    // Four covered bars (2-5); deleting bar 3 leaves three: clipped to two.
    const std::vector<Id> cut{fx.bar(3)};
    const Score after = applied(d.score, plan_delete_bars(d.score, fx.flow, cut).value());
    REQUIRE(after.find(two) != nullptr);
    const SpannerData& sd = std::get<SpannerData>(after.find(two)->data);
    BarMap map = BarMap::build(after, fx.flow).value();
    const auto first = map.index_of(sd.ends.start.position.bar).value();
    const auto last = map.index_of(sd.ends.end.position.bar).value();
    CHECK(first == 2);
    CHECK(last == 3); // end of the fourth bar after the cut: two bars covered
    CHECK(sd.ends.end.position.offset == map.duration_of(last));
    CHECK(valid_complete(after));
    // Deleting two of the covered bars of a one-group repeat deletes it.
    StructDoc w(d.score);
    const std::vector<Id> both{fx.bar(2), fx.bar(3), fx.bar(4)};
    const Score gone = applied(w.score, plan_delete_bars(w.score, fx.flow, both).value());
    CHECK(gone.find(two) == nullptr);
    CHECK(valid_complete(gone));
}

TEST_CASE("SPEC-001-R-073 SPEC-001-R-078 SPEC-001-R-215 SPEC-001-R-006 the text-style, "
          "chord-convention and technique libraries are root slots of the Score",
          "[model][structure][library]") {
    StructFixture fx;
    StructDoc& d = fx.d;
    TextStyleData style;
    style.name = "Expression";
    style.italic = true;
    style.size = rat(12);
    const Id s1 = d.add(Id(), Slot::score_text_styles, style);
    ChordConventionData conv;
    conv.name = "Jazz";
    conv.symbols = {ConventionSymbol{"quality.major_seventh", "\xce\x94"},
                    ConventionSymbol{"quality.minor", "-"}};
    conv.handwritten = true;
    const Id c1 = d.add(Id(), Slot::score_chord_conventions, conv);
    TechniqueData tech;
    tech.identifier = "user.harmon_stem_in";
    tech.cancel_group = "brass.mute";
    tech.name = "Harmon (stem in)";
    const Id t1 = d.add(Id(), Slot::score_techniques, tech);
    CHECK(valid_complete(d.score));
    CHECK(slot_is_root(Slot::score_text_styles));
    CHECK(d.score.children(Id(), Slot::score_text_styles).size() == 1);
    CHECK(d.score.children(Id(), Slot::score_techniques)[0] == t1);
    const std::string text = dump(d.score);
    CHECK(text.find("[score.chord_conventions]") != std::string::npos);
    CHECK(text.find("style.name \"Expression\"") != std::string::npos);
    // Unique names and identifiers.
    {
        StructDoc w(d.score);
        w.add(Id(), Slot::score_text_styles, style);
        CHECK(violates_all(w.score, "SPEC-001-R-073"));
    }
    {
        StructDoc w(d.score);
        w.add(Id(), Slot::score_chord_conventions, conv);
        CHECK(violates_all(w.score, "SPEC-001-R-078"));
    }
    {
        StructDoc w(d.score);
        tech.name = "Other";
        w.add(Id(), Slot::score_techniques, tech);
        CHECK(violates_all(w.score, "SPEC-001-R-215"));
    }
    // Value rules.
    TechniqueData bad_tech;
    bad_tech.identifier = "User Technique";
    CHECK(create_error(d, Id(), Slot::score_techniques, bad_tech) == ErrorCode::model_precondition);
    ChordConventionData bad_conv = conv;
    std::swap(bad_conv.symbols[0], bad_conv.symbols[1]);
    CHECK(create_error(d, Id(), Slot::score_chord_conventions, bad_conv) == ErrorCode::model_precondition);
    TextStyleData bad_style;
    bad_style.size = rat(0);
    CHECK(create_error(d, Id(), Slot::score_text_styles, bad_style) == ErrorCode::model_precondition);
    // At most one playback settings object.
    {
        StructDoc w(d.score);
        w.settings(FeelRef{});
        CHECK(valid_all(w.score));
        w.settings(FeelRef{});
        CHECK(violates_all(w.score, "SPEC-001-R-006"));
    }
    // Library objects are deleted and restored exactly.
    for (Id x : {s1, c1, t1}) {
        exact_inverse(d.score, make_delete(d.score, x).value());
    }
}

TEST_CASE("SPEC-001-R-164 SPEC-001-R-165 copying a flow remaps markers and jumps inside it and "
          "rebinds instruments",
          "[model][structure][copy]") {
    StructFixture fx;
    StructDoc& d = fx.d;
    const Id segno = d.marker(fx.flow, fx.at(1), MarkerKind::segno, "segno");
    d.jump(fx.flow, jump_data(fx.bar_end(3), JumpKind::dal_segno, JumpEnding::none, segno));
    PlaybackPassage pp;
    pp.instrument = fx.flute_inst;
    d.span(fx.flow, spanner_data(pp, time_ends(fx.at(0), fx.at(1)), SpannerScope::instrument));
    d.end_repeat(fx.bar(2));
    const std::vector<Id> roots{fx.flow};
    const Fragment frag = copy_fragment(d.score, roots).value();
    RebindMap rebind;
    for (Id x : {fx.flute, fx.piano, fx.flute_inst, fx.piano_inst, fx.flute_staff, fx.upper, fx.lower}) {
        rebind.emplace_back(x, x);
    }
    auto pasted = paste_fragment(d.score, frag, PasteTarget{Id(), Slot::score_flows, 1}, rebind);
    REQUIRE(pasted.has_value());
    const Id copy = pasted->pasted_roots.front();
    CHECK(valid_complete(pasted->score));
    const auto& fd = std::get<FlowData>(pasted->score.find(copy)->data);
    REQUIRE(fd.jumps.size() == 1);
    REQUIRE(fd.markers.size() == 1);
    const auto& jd = std::get<JumpData>(pasted->score.find(fd.jumps[0])->data);
    CHECK(jd.target == fd.markers[0]); // remapped inside the fragment
    CHECK(fd.spanners.size() == 1);
    CHECK(fd.key_changes.size() == 1);
    CHECK(fd.tempo_marks.size() == 1);
    // Without rebinding the instrument, the playback passage is not pasted.
    auto unbound = paste_fragment(d.score, frag, PasteTarget{Id(), Slot::score_flows, 1}, RebindMap{});
    REQUIRE(unbound.has_value());
    const auto& ud = std::get<FlowData>(unbound->score.find(unbound->pasted_roots.front())->data);
    CHECK(ud.spanners.empty());
    CHECK(ud.jumps.size() == 1);
}

TEST_CASE("SPEC-001-R-168 SPEC-001-R-200 SPEC-001-R-208 every property of T-M01-06e inverts "
          "exactly and is in the canonical dump",
          "[model][structure][primitive]") {
    StructFixture fx;
    StructDoc& d = fx.d;
    std::map<ObjectKind, Id> one;
    one[ObjectKind::bar] = fx.bar(0);
    one[ObjectKind::marker] = d.marker(fx.flow, fx.at(1), MarkerKind::segno, "segno");
    one[ObjectKind::jump] = d.jump(fx.flow, jump_data(fx.bar_end(3), JumpKind::dal_segno, JumpEnding::none,
                                                      one[ObjectKind::marker]));
    one[ObjectKind::tempo_mark] = fx.start_tempo;
    one[ObjectKind::key_change] = fx.start_key;
    one[ObjectKind::local_key_change] = d.local_key(fx.flow, fx.flute_staff, fx.at(2), std_key(2));
    one[ObjectKind::swing_feel] = d.feel("Mine", rat(3, 2));
    one[ObjectKind::playback_settings] = d.settings(custom_feel(one[ObjectKind::swing_feel]));
    one[ObjectKind::swing_change] = d.swing_change(fx.flow, fx.at(1), builtin_feel(BuiltInFeel::medium));
    one[ObjectKind::swing_override] = d.swing_override(fx.flow, fx.flute_inst, builtin_feel(BuiltInFeel::light));
    one[ObjectKind::swing_marking] = d.swing_marking(fx.flow, fx.at(1), one[ObjectKind::swing_change]);
    one[ObjectKind::tempo_track] = d.track(fx.flow);
    one[ObjectKind::tempo_take] = d.take(one[ObjectKind::tempo_track], fx.at(1), fx.at(3));
    one[ObjectKind::tempo_point] = d.point(one[ObjectKind::tempo_take], fx.at(1), 100);
    one[ObjectKind::text_style] = d.add(Id(), Slot::score_text_styles, TextStyleData{});
    one[ObjectKind::chord_convention] = d.add(Id(), Slot::score_chord_conventions, ChordConventionData{});
    one[ObjectKind::technique] = d.add(Id(), Slot::score_techniques, TechniqueData{});
    REQUIRE(valid_complete(d.score));
    std::size_t covered = 0;
    for (std::size_t i = model_property_count; i < structure_property_count; ++i) {
        const auto p = static_cast<Property>(i);
        const PropertyInfo& info = property_info(p);
        REQUIRE(one.count(info.owner) == 1);
        const Id id = one[info.owner];
        auto current = get_property(d.score, id, p);
        REQUIRE(current.has_value());
        exact_inverse(d.score, SetPrimitive{id, p, *current, *current});
        // A value of another type is refused.
        if (current->index() != PropertyValue(Id()).index()) {
            CHECK_FALSE(apply_primitive(d.score, SetPrimitive{id, p, *current, PropertyValue(Id())}).has_value());
        }
        CHECK(dump(d.score).find(info.name) != std::string::npos);
        ++covered;
    }
    CHECK(covered == structure_property_count - model_property_count);
    // Every new kind: Delete then Create restores exactly.
    for (std::size_t k = model_object_kind_count; k < structure_object_kind_count; ++k) {
        const auto kind = static_cast<ObjectKind>(k);
        REQUIRE(one.count(kind) == 1);
        auto del = make_delete(d.score, one[kind]);
        REQUIRE(del.has_value());
        exact_inverse(d.score, *del);
    }
    CHECK(std::string(object_kind_name(ObjectKind::technique)) == "technique");
    CHECK(root_slot_index(Slot::score_players) == 0);
    CHECK(root_slot_index(Slot::score_import_records) == 5);
    CHECK(root_slot_index(Slot::score_playback_settings) == root_slot_count - 1);
    // Rebuilding from parts (as a loader does) gives an equal document.
    auto again = Score::from_parts(d.score.to_parts().value());
    REQUIRE(again.has_value());
    CHECK(*again == d.score);
}
