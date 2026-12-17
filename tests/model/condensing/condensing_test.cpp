// Tests of condensing data (SPEC-001 section 5.14, T-M01-06f): per-layout
// condensing settings with their defaults, custom groups and their
// compatibility rule, manual changes anchored to Positions with option
// overrides, their policies and the bar-deletion rules; nothing of the
// condensed presentation is stored.
#include "../layouts/layout_support.h"

#include <catch2/catch_test_macros.hpp>

using namespace jm_test;

namespace {

// LayoutFixture plus two trumpets (same type, B-flat), a third trumpet in C
// and a horn, each with its part layout and shown by the full score.
struct BrassFixture : LayoutFixture {
    Id tpt1, tpt2, tpt3_c, horn, brass; // brass: a custom layout of the trumpets

    Id player(const std::string& name, SpelledInterval transposition) {
        const Id p = d.add_player(name, PlayerKind::individual, transposition);
        // add_player names the instrument type after the player; the trumpets
        // share one type.
        const Id inst = d.first_instrument(p);
        d.set(inst, Property::instrument_type_id,
              std::string(name.rfind("Trumpet", 0) == 0 ? "brass.trumpet" : "brass.horn"));
        d.layout(LayoutKind::part, {p}, name);
        std::vector<Id> shown = d.layout_data(full).players;
        shown.push_back(p);
        d.set(full, Property::layout_players, shown);
        return p;
    }

    BrassFixture() {
        tpt1 = player("Trumpet 1", interval(-1, -2));
        tpt2 = player("Trumpet 2", interval(-1, -2));
        tpt3_c = player("Trumpet 3", interval(0, 0));
        horn = player("Horn", interval(-4, -7));
        brass = d.layout(LayoutKind::custom, {tpt1, tpt2, tpt3_c, horn}, "Brass");
        REQUIRE(valid_document(d.score));
    }
};

} // namespace

TEST_CASE("SPEC-001-R-126 SPEC-001-INV-045 every layout has condensing settings with the "
          "defaults; single-player parts have condensing disabled",
          "[model][condensing][invariant]") {
    LayoutFixture fx;
    LayoutDoc& d = fx.d;
    const Id s = d.settings_of(fx.full);
    REQUIRE(s.is_valid());
    // A copy: the Sets below replace the document the reference would point into.
    const CondensingSettingsData cs = d.get<CondensingSettingsData>(s);
    CHECK_FALSE(cs.enabled); // off for the full score
    const CondensingOptions& o = cs.options;
    CHECK(o.families == std::vector<InstrumentFamily>{InstrumentFamily::woodwind, InstrumentFamily::brass});
    CHECK(o.max_chord_span == 12);
    CHECK_FALSE(o.allow_crossing);
    CHECK(o.phrase_rest == PhraseRestThreshold{rat(1), rat(1)});
    CHECK(o.min_phrase_bars == rat(1));
    CHECK(o.rests_in_two_voice);
    CHECK_FALSE(o.rests_in_solo);
    CHECK(o.label_style == CondensedLabelStyle::abbreviated);
    CHECK(o.condense_when_tacet);
    CHECK_FALSE(o.mix_transpositions);
    d.set(s, Property::condensing_enabled, true);
    CondensingOptions changed = o;
    changed.unison_label = UnisonLabel::unis;
    changed.solo_labels = SoloLabel::solo;
    changed.horn_pairing = HornPairing::one_two_three_four;
    changed.families = {InstrumentFamily::woodwind, InstrumentFamily::brass, InstrumentFamily::strings};
    d.set(s, Property::condensing_options, changed);
    CHECK(valid_document(d.score));
    CondensingOptions bad = changed;
    bad.families = {InstrumentFamily::brass, InstrumentFamily::woodwind}; // not sorted
    CHECK(set_error(d.score, s, Property::condensing_options, bad) == ErrorCode::model_precondition);
    bad = changed;
    bad.max_chord_span = 49;
    CHECK(set_error(d.score, s, Property::condensing_options, bad) == ErrorCode::model_precondition);
    bad = changed;
    bad.min_phrase_bars = rat(0);
    CHECK(set_error(d.score, s, Property::condensing_options, bad) == ErrorCode::model_precondition);
    // INV-045.
    {
        LayoutDoc w(d.score);
        w.set(w.settings_of(fx.flute_part), Property::condensing_enabled, true);
        CHECK(violates_all(w.score, "SPEC-001-INV-045"));
    }
    // Exactly one settings object per layout (R-126).
    {
        LayoutDoc w(d.score);
        w.apply_plan(plan_delete(w.score, w.settings_of(fx.piano_part)).value());
        CHECK(violates_all(w.score, "SPEC-001-R-126"));
    }
    {
        LayoutDoc w(d.score);
        w.add(fx.full, Slot::layout_condensing_settings, CondensingSettingsData{});
        CHECK(violates_all(w.score, "SPEC-001-R-126"));
    }
}

TEST_CASE("SPEC-001-R-127 SPEC-001-INV-044 custom condensing groups: 2 to 4 distinct compatible "
          "players, each in at most one group of a layout",
          "[model][condensing][invariant]") {
    BrassFixture fx;
    LayoutDoc& d = fx.d;
    const Id g = d.group(fx.brass, {fx.tpt2, fx.tpt1}); // ordered
    CHECK(valid_document(d.score));
    CHECK(d.get<CondensingGroupData>(g).players == std::vector<Id>{fx.tpt2, fx.tpt1});
    const std::vector<Id> pair{fx.tpt1, fx.tpt2};
    CHECK(condensing_group_compatible(d.score, fx.brass, pair));
    const std::vector<Id> mixed{fx.tpt1, fx.tpt3_c};
    CHECK_FALSE(condensing_group_compatible(d.score, fx.brass, mixed)); // transposition
    const std::vector<Id> other{fx.tpt1, fx.horn};
    CHECK_FALSE(condensing_group_compatible(d.score, fx.brass, other)); // instrument type
    const std::vector<Id> single{fx.tpt1};
    CHECK_FALSE(condensing_group_compatible(d.score, fx.brass, single));
    auto broken = [&](std::vector<Id> players) {
        LayoutDoc w(d.score);
        w.group(fx.brass, std::move(players));
        CHECK(violates_all(w.score, "SPEC-001-INV-044"));
    };
    broken({fx.tpt3_c});                                  // one player
    broken({fx.tpt3_c, fx.tpt3_c});                       // not distinct
    broken({fx.tpt1, fx.tpt3_c});                         // tpt1 already grouped; incompatible
    broken({fx.horn, fx.tpt3_c});                         // incompatible
    broken({fx.tpt1, fx.tpt2, fx.tpt1, fx.tpt2, fx.tpt1}); // more than 4
    {
        // A player not shown by the layout [confirm].
        LayoutDoc w(d.score);
        w.group(fx.flute_part, {fx.tpt1, fx.tpt2});
        CHECK(violates_all(w.score, "SPEC-001-INV-044"));
    }
    // The transposition-mixing option permits different transpositions in a
    // concert-pitch layout [confirm].
    {
        LayoutDoc w(d.score);
        w.apply_plan(plan_delete(w.score, g).value());
        CondensingOptions mix;
        mix.mix_transpositions = true;
        w.set(w.settings_of(fx.brass), Property::condensing_options, mix);
        CHECK_FALSE(condensing_group_compatible(w.score, fx.brass, mixed));
        w.set(fx.brass, Property::layout_concert_pitch, true);
        CHECK(condensing_group_compatible(w.score, fx.brass, mixed));
        w.group(fx.brass, mixed);
        CHECK(valid_document(w.score));
    }
    // Deleting a player removes it from groups; a group left with one player
    // is deleted [confirm].
    {
        LayoutDoc w(d.score);
        w.apply_plan(plan_delete(w.score, fx.tpt2).value());
        CHECK(w.score.find(g) == nullptr);
        CHECK(valid_document(w.score));
    }
}

TEST_CASE("SPEC-001-R-128 SPEC-001-INV-013 condensing changes anchored to Positions with a "
          "group or player set, an action, an optional end and sparse option overrides",
          "[model][condensing][invariant]") {
    BrassFixture fx;
    LayoutDoc& d = fx.d;
    const Id g = d.group(fx.brass, {fx.tpt1, fx.tpt2});
    CondensingChangeData sep = change_data(fx.at(1, rat(1, 2)), {}, g, fx.at(3),
                                           CondensingAction::separate_from_here);
    sep.overrides.unison_label = UnisonLabel::unis;
    sep.overrides.phrase_rest = PhraseRestThreshold{rat(2), rat(1, 2)};
    const Id c1 = d.change(fx.brass, sep);
    const Id c2 = d.change(fx.brass, change_data(fx.at(2), {fx.horn}, Id(), std::nullopt,
                                                 CondensingAction::reset_to_automatic));
    d.change(fx.brass, change_data(fx.bar_end(3), {fx.tpt3_c, fx.horn})); // end-of-bar Position
    CHECK(valid_document(d.score));
    // The options in force for the change's group.
    const CondensingOptions eff =
        apply_condensing_overrides(d.get<CondensingSettingsData>(d.settings_of(fx.brass)).options,
                                   d.get<CondensingChangeData>(c1).overrides);
    CHECK(eff.unison_label == UnisonLabel::unis);
    CHECK(eff.phrase_rest.one_player_bars == rat(1, 2));
    CHECK(eff.label_style == CondensedLabelStyle::abbreviated); // not overridden
    // Values: exactly one of group or players; sorted player sets; actions.
    CondensingChangeData both = change_data(fx.at(0), {fx.tpt1}, g);
    CHECK(create_error(d, fx.brass, Slot::layout_condensing_changes, both) ==
          ErrorCode::model_precondition);
    CondensingChangeData none = change_data(fx.at(0), {});
    CHECK(create_error(d, fx.brass, Slot::layout_condensing_changes, none) ==
          ErrorCode::model_precondition);
    CondensingChangeData unsorted = change_data(fx.at(0), {});
    unsorted.players = {fx.horn, fx.tpt3_c};
    if (fx.horn < fx.tpt3_c) {
        unsorted.players = {fx.tpt3_c, fx.horn};
    }
    CHECK(create_error(d, fx.brass, Slot::layout_condensing_changes, unsorted) ==
          ErrorCode::model_precondition);
    CondensingChangeData bad_override = change_data(fx.at(0), {fx.horn});
    bad_override.overrides.max_chord_span = -1;
    CHECK(create_error(d, fx.brass, Slot::layout_condensing_changes, bad_override) ==
          ErrorCode::model_precondition);
    auto broken = [&](CondensingChangeData c, std::string_view inv) {
        LayoutDoc w(d.score);
        w.change(fx.brass, std::move(c));
        CHECK(violates_all(w.score, inv));
    };
    broken(change_data(fx.at(1, rat(5, 4)), {fx.horn}), "SPEC-001-INV-013"); // beyond the bar
    broken(change_data(fx.at(2), {fx.horn}, Id(), fx.at(1)), "SPEC-001-R-128"); // end before start
    broken(change_data(fx.at(2), {fx.horn}, Id(), fx.at(2)), "SPEC-001-R-128"); // empty range
    broken(change_data(fx.at(2), {fx.flute}), "SPEC-001-R-128"); // not shown by the layout
    broken(change_data(Anchor{fx.flow, Rational(), 0}, {fx.horn}), "SPEC-001-INV-013"); // not a bar
    {
        LayoutDoc w(d.score);
        const Id other = w.flow({fx.flute, fx.piano}, 2);
        w.change(fx.brass, change_data(fx.at(0), {fx.horn}, Id(), Anchor{w.bar(other, 1), Rational(), 0}));
        CHECK(violates_all(w.score, "SPEC-001-R-128")); // end in another flow
    }
    {
        // A group of another layout.
        LayoutDoc w(d.score);
        const Id other_group = w.group(fx.full, {fx.tpt1, fx.tpt2});
        w.change(fx.brass, change_data(fx.at(0), {}, other_group));
        CHECK(violates_all(w.score, "SPEC-001-R-128"));
    }
    // Deleting the group deletes its changes (cascade); deleting a player
    // removes it from player sets, and a change left with none is deleted.
    {
        LayoutDoc w(d.score);
        w.apply_plan(plan_delete(w.score, g).value());
        CHECK(w.score.find(c1) == nullptr);
        CHECK(valid_document(w.score));
    }
    {
        LayoutDoc w(d.score);
        w.apply_plan(plan_delete(w.score, fx.horn).value());
        CHECK(w.score.find(c2) == nullptr);
        CHECK(valid_document(w.score));
    }
}

TEST_CASE("SPEC-001-R-128 SPEC-001-R-162 condensing changes follow bar deletion: point changes "
          "move, ranges are clipped",
          "[model][condensing][policy]") {
    BrassFixture fx;
    LayoutDoc& d = fx.d;
    d.apply_plan(plan_insert_bars(d.score, fx.flow, 4, 2, rat(1)).value()); // six bars
    const Id b[] = {fx.bar(0), fx.bar(1), fx.bar(2), fx.bar(3), fx.bar(4), fx.bar(5)};
    const Id point = d.change(fx.brass, change_data(Anchor{b[2], rat(1, 4), 0}, {fx.horn}));
    const Id clash = d.change(fx.brass, change_data(Anchor{b[3], rat(1, 2), 0}, {fx.tpt3_c}));
    d.change(fx.brass, change_data(Anchor{b[4], Rational(), 0}, {fx.tpt3_c})); // at the destination
    const Id range = d.change(fx.brass, change_data(Anchor{b[1], Rational(), 0}, {fx.tpt1},
                                                    Id(), Anchor{b[3], rat(1, 2), 0}));
    const Id starts_inside = d.change(fx.brass, change_data(Anchor{b[2], Rational(), 0}, {fx.tpt2},
                                                            Id(), Anchor{b[5], Rational(), 0}));
    const Id inside = d.change(fx.brass, change_data(Anchor{b[2], Rational(), 0}, {fx.horn},
                                                     Id(), Anchor{b[3], rat(1), 0}));
    const Id at_end = d.change(fx.flute_part, change_data(Anchor{b[5], rat(1, 2), 0}, {fx.flute}));
    REQUIRE(valid_document(d.score));
    const Id cut[] = {b[2], b[3], b[5]};
    LayoutDoc w(applied(d.score, plan_delete_bars(d.score, fx.flow, cut).value()));
    CHECK(valid_document(w.score));
    CHECK(w.get<CondensingChangeData>(point).position == Anchor{b[4], Rational(), 0});
    CHECK(w.score.find(clash) == nullptr);
    CHECK(w.get<CondensingChangeData>(range).end == std::optional<Anchor>(Anchor{b[1], rat(1), 0}));
    CHECK(w.get<CondensingChangeData>(starts_inside).position == Anchor{b[4], Rational(), 0});
    CHECK(w.get<CondensingChangeData>(starts_inside).end ==
          std::optional<Anchor>(Anchor{b[4], rat(1), 0}));
    CHECK(w.score.find(inside) == nullptr);
    CHECK(w.get<CondensingChangeData>(at_end).position == Anchor{b[4], rat(1), 0}); // end of flow
}

TEST_CASE("SPEC-001-R-129 SPEC-001-R-130 SPEC-001-INV-046 the condensed presentation and the "
          "Show condensing toggle are not document data",
          "[model][condensing]") {
    for (std::size_t i = structure_property_count; i < layout_property_count; ++i) {
        const std::string name = property_info(static_cast<Property>(i)).name;
        CHECK(name.find("show") == std::string::npos);
        CHECK(name.find("texture") == std::string::npos);
        CHECK(name.find("shared_staves") == std::string::npos);
        CHECK(name.find("label_text") == std::string::npos);
    }
    // The condensing kinds hold settings, groups and changes only.
    CHECK(slots_of(ObjectKind::condensing_settings).empty());
    CHECK(slots_of(ObjectKind::condensing_group).empty());
    CHECK(slots_of(ObjectKind::condensing_change).empty());
}
