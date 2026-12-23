// Tests of swing (T-M01-06e; SPEC-001 section 5.11.3): feels, the three
// assignment scopes and their resolution with its source, swing markings,
// the automatic marking setting, and the swing invariants INV-040, INV-041.
#include "../structure/structure_support.h"

#include <catch2/catch_test_macros.hpp>

using namespace jm_test;

TEST_CASE("SPEC-001-R-104 custom swing feels: name, subdivision, one ratio, per-role adjustments",
          "[model][swing]") {
    StructFixture fx;
    StructDoc& d = fx.d;
    SwingFeelData basie;
    basie.name = "Count";
    basie.fixed_ratio.reset();
    basie.tempo_ratio = TempoDependentRatio{};
    basie.roles = {RoleAdjustment{SwingRole::drums, rat(-1, 20), rat(1), 0},
                   RoleAdjustment{SwingRole::horns, rat(1, 20), rat(9, 10), -5}};
    const Id feel = d.add(Id(), Slot::score_swing_feels, basie);
    CHECK(valid_complete(d.score));
    CHECK(dump(d.score).find("feel.roles [{ role=e0 onset=-1/20") != std::string::npos);
    SwingFeelData bad = basie;
    bad.fixed_ratio = rat(2); // both ratios
    CHECK(create_error(d, Id(), Slot::score_swing_feels, bad) == ErrorCode::model_precondition);
    bad = basie;
    bad.tempo_ratio.reset(); // neither
    CHECK(create_error(d, Id(), Slot::score_swing_feels, bad) == ErrorCode::model_precondition);
    bad = basie;
    std::swap(bad.roles[0], bad.roles[1]);
    CHECK(create_error(d, Id(), Slot::score_swing_feels, bad) == ErrorCode::model_precondition);
    bad = basie;
    bad.tempo_ratio->high_tempo = bad.tempo_ratio->low_tempo;
    CHECK(create_error(d, Id(), Slot::score_swing_feels, bad) == ErrorCode::model_precondition);
    bad = basie;
    bad.name = "";
    CHECK(create_error(d, Id(), Slot::score_swing_feels, bad) == ErrorCode::model_precondition);
    // Names are unique [confirm].
    StructDoc w(d.score);
    w.add(Id(), Slot::score_swing_feels, basie);
    CHECK(violates_all(w.score, "SPEC-001-R-104"));
    (void)feel;
}

TEST_CASE("SPEC-001-R-105 SPEC-001-R-106 the effective feel: instrument override, then positional "
          "change, then score default, with its source",
          "[model][swing]") {
    StructFixture fx;
    StructDoc& d = fx.d;
    auto resolve = [&](Id inst, Anchor at) {
        auto r = resolve_swing(d.score, fx.flow, inst, at);
        REQUIRE(r.has_value());
        return *r;
    };
    // No settings: Straight from the built-in default.
    ResolvedFeel r = resolve(fx.flute_inst, fx.at(0));
    CHECK(r.feel.builtin == BuiltInFeel::straight);
    CHECK(r.source == FeelSource::score_default);
    CHECK_FALSE(r.object.is_valid());
    // The score default.
    const Id mine = d.feel("Mine", rat(5, 2));
    const Id settings = d.settings(custom_feel(mine));
    r = resolve(fx.flute_inst, fx.at(0));
    CHECK(r.feel.custom == mine);
    CHECK(r.object == settings);
    // A positional change for all players from bar 1.
    const Id all = d.swing_change(fx.flow, fx.at(1), builtin_feel(BuiltInFeel::medium));
    CHECK(resolve(fx.flute_inst, fx.at(0)).source == FeelSource::score_default);
    r = resolve(fx.flute_inst, fx.at(1));
    CHECK(r.source == FeelSource::positional_change);
    CHECK(r.object == all);
    // A change for the piano only from bar 2 does not apply to the flute.
    const Id piano_only = d.swing_change(fx.flow, fx.at(2), builtin_feel(BuiltInFeel::heavy), {fx.piano});
    CHECK(resolve(fx.flute_inst, fx.at(2)).object == all);
    CHECK(resolve(fx.piano_inst, fx.at(2)).object == piano_only);
    // A per-instrument override from bar 3 wins over every change.
    const Id ov = d.swing_override(fx.flow, fx.piano_inst, builtin_feel(BuiltInFeel::two_to_one), fx.at(3));
    CHECK(resolve(fx.piano_inst, fx.at(2)).object == piano_only);
    r = resolve(fx.piano_inst, fx.at(3));
    CHECK(r.source == FeelSource::instrument_override);
    CHECK(r.object == ov);
    CHECK(r.feel.builtin == BuiltInFeel::two_to_one);
    // A whole-flow override applies from the start.
    const Id whole_flow = d.swing_override(fx.flow, fx.flute_inst, builtin_feel(BuiltInFeel::basie));
    CHECK(resolve(fx.flute_inst, fx.at(0)).object == whole_flow);
    CHECK(valid_complete(d.score));
    // Players and instruments must take part in the flow [confirm].
    {
        StructDoc w(d.score);
        const Id other = w.add_player("Other");
        w.set(piano_only, Property::swing_change_players, std::vector<Id>{other});
        CHECK(violates_all(w.score, "SPEC-001-R-105"));
    }
    {
        StructDoc w(d.score);
        const Id other = w.add_player("Other");
        w.set(ov, Property::swing_override_instrument, w.first_instrument(other));
        CHECK(violates_all(w.score, "SPEC-001-R-105"));
    }
    // The text of a swing marking never changes the feel (SPEC-001-R-107).
    {
        StructDoc w(d.score);
        MarkDoc m(w.score);
        m.system_attach(fx.flow, fx.at(0), Text{TextKind::system_text, {run("Swing")}, {}});
        auto rr = resolve_swing(m.score, fx.flow, fx.flute_inst, fx.at(0));
        REQUIRE(rr.has_value());
        CHECK(rr->object == whole_flow);
    }
}

TEST_CASE("SPEC-001-INV-040 every swing assignment names exactly one built-in or library feel",
          "[model][swing][invariant]") {
    StructFixture fx;
    StructDoc& d = fx.d;
    const Id feel = d.feel("Mine", rat(2));
    const Id change = d.swing_change(fx.flow, fx.at(1), custom_feel(feel));
    CHECK(valid_complete(d.score));
    {
        StructDoc w(d.score);
        w.set(change, Property::swing_change_feel, FeelRef{BuiltInFeel::light, feel});
        CHECK(violates_all(w.score, "SPEC-001-INV-040"));
    }
    {
        StructDoc w(d.score);
        w.set(change, Property::swing_change_feel, FeelRef{std::nullopt, Id()});
        CHECK(violates_all(w.score, "SPEC-001-INV-040"));
    }
    {
        StructDoc w(d.score);
        const Id s = w.settings(FeelRef{std::nullopt, Id()});
        (void)s;
        CHECK(violates_all(w.score, "SPEC-001-INV-040"));
    }
    {
        StructDoc w(d.score);
        w.swing_override(fx.flow, fx.flute_inst, FeelRef{std::nullopt, fx.flow});
        CHECK(violates_all(w.score, "SPEC-001-INV-040"));
    }
}

TEST_CASE("SPEC-001-R-161 SPEC-001-R-164 a swing feel in use cannot be deleted; pasting into "
          "another document copies it by value",
          "[model][swing][policy]") {
    StructFixture fx;
    StructDoc& d = fx.d;
    const Id feel = d.feel("Mine", rat(2));
    const Id change = d.swing_change(fx.flow, fx.at(1), custom_feel(feel));
    auto refused = plan_delete(d.score, feel);
    REQUIRE_FALSE(refused.has_value());
    CHECK(refused.error().code() == ErrorCode::model_referenced);
    // Copy the flow into another document (same players, no feel).
    StructFixture other;
    const std::vector<Id> roots{fx.flow};
    const Fragment frag = copy_fragment(d.score, roots).value();
    CHECK(frag.library.size() == 1); // the feel's value travels with the fragment
    RebindMap rebind{{fx.flute, other.flute},           {fx.piano, other.piano},
                     {fx.flute_inst, other.flute_inst}, {fx.piano_inst, other.piano_inst},
                     {fx.flute_staff, other.flute_staff}, {fx.upper, other.upper},
                     {fx.lower, other.lower}};
    auto pasted = paste_fragment(other.d.score, frag, PasteTarget{Id(), Slot::score_flows, 1}, rebind);
    REQUIRE(pasted.has_value());
    const auto feels = pasted->score.children(Id(), Slot::score_swing_feels);
    REQUIRE(feels.size() == 1);
    const auto& fd = std::get<FlowData>(pasted->score.find(pasted->pasted_roots.front())->data);
    REQUIRE(fd.swing_changes.size() == 1);
    CHECK(std::get<SwingChangeData>(pasted->score.find(fd.swing_changes[0])->data).feel.custom == feels[0]);
    CHECK(valid_complete(pasted->score));
    // Within the document the feel is kept.
    auto same = paste_fragment(d.score, frag, PasteTarget{Id(), Slot::score_flows, 1},
                               RebindMap{{fx.flute, fx.flute}, {fx.piano, fx.piano}});
    REQUIRE(same.has_value());
    CHECK(same->score.children(Id(), Slot::score_swing_feels).size() == 1);
    // Once unused, it can be deleted.
    d.apply_plan(plan_delete(d.score, change).value());
    CHECK(plan_delete(d.score, feel).has_value());
}

TEST_CASE("SPEC-001-R-105 a swing change loses deleted players and goes with its last one",
          "[model][swing][policy]") {
    StructFixture fx;
    StructDoc& d = fx.d;
    const Id change = d.swing_change(fx.flow, fx.at(1), builtin_feel(BuiltInFeel::light),
                                     {std::min(fx.flute, fx.piano), std::max(fx.flute, fx.piano)});
    d.apply_plan(plan_delete(d.score, fx.flute).value());
    CHECK(d.get<SwingChangeData>(change).players == std::vector<Id>{fx.piano});
    d.apply_plan(plan_delete(d.score, fx.piano).value());
    CHECK(d.score.find(change) == nullptr);
}

TEST_CASE("SPEC-001-R-107 SPEC-001-INV-041 SPEC-001-R-214 swing markings link to one source; "
          "each source has at most one marking per flow",
          "[model][swing][invariant]") {
    StructFixture fx;
    StructDoc& d = fx.d;
    const Id change = d.swing_change(fx.flow, fx.at(1), builtin_feel(BuiltInFeel::medium));
    const Id linked = d.swing_marking(fx.flow, fx.at(1), change);
    const Id generated = d.swing_marking(fx.flow, fx.at(0), Id(), true); // the default at the flow start
    CHECK(valid_complete(d.score));
    CHECK(d.get<SwingMarkingData>(generated).generated);
    {
        StructDoc w(d.score);
        w.swing_marking(fx.flow, fx.at(2), change);
        CHECK(violates_all(w.score, "SPEC-001-INV-041"));
    }
    {
        StructDoc w(d.score);
        w.swing_marking(fx.flow, fx.at(2), Id(), true);
        CHECK(violates_all(w.score, "SPEC-001-INV-041"));
    }
    {
        StructDoc w(d.score);
        const Id other = w.flow({fx.flute}, 2);
        const Id foreign = w.swing_change(other, Anchor{w.bar(other, 0), rat(0), 0},
                                          builtin_feel(BuiltInFeel::light));
        w.set(linked, Property::swing_marking_change, foreign);
        CHECK(violates_all(w.score, "SPEC-001-INV-041"));
    }
    // Style rules: custom text exactly for the custom style.
    SwingMarkingData bad;
    bad.position = fx.at(3);
    bad.style = SwingMarkingStyle::custom;
    CHECK(create_error(d, fx.flow, Slot::flow_swing_markings, bad) == ErrorCode::model_precondition);
    bad.custom_text = "Medium shuffle";
    CHECK(creates(d, fx.flow, Slot::flow_swing_markings, bad));
    bad.style = SwingMarkingStyle::text;
    CHECK(create_error(d, fx.flow, Slot::flow_swing_markings, bad) == ErrorCode::model_precondition);
    // The marking goes with its change (cascade).
    {
        StructDoc w(d.score);
        w.apply_plan(plan_delete(w.score, change).value());
        CHECK(w.score.find(linked) == nullptr);
        CHECK(valid_complete(w.score));
    }
    // R-214: the automatic marking setting; off by default [confirm].
    PlaybackSettingsData settings;
    CHECK_FALSE(settings.auto_marking.enabled);
    settings.auto_marking.enabled = true;
    settings.auto_marking.style = SwingMarkingStyle::custom;
    CHECK(create_error(d, Id(), Slot::score_playback_settings, settings) == ErrorCode::model_precondition);
    settings.auto_marking.custom_text = "Swing";
    const Id s = d.add(Id(), Slot::score_playback_settings, settings);
    CHECK(valid_complete(d.score));
    CHECK(dump(d.score).find("settings.auto_swing_marking { enabled=true") != std::string::npos);
    exact_inverse(d.score, make_set(d.score, s, Property::settings_auto_marking, AutoSwingMarking{}).value());
}
