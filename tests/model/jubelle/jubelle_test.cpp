// Tests of the Jubelle-specific records (SPEC-001 section 5.15; SPEC-141
// section 6; R-064 explicit layout sets). T-M01-06g.
#include "jubelle_support.h"

#include <catch2/catch_test_macros.hpp>

using namespace jm_test;

namespace {

CategorySet cats(std::initializer_list<SyncCategory> list) {
    CategorySet c;
    for (SyncCategory x : list) {
        c.bits = static_cast<std::uint8_t>(c.bits | static_cast<std::uint8_t>(x));
    }
    return c;
}

const LinkFollowerData& follower(const JubelleDoc& d, Id id) {
    return d.get<LinkFollowerData>(id);
}

FontRecord font(const std::string& family, std::vector<std::string> roles, bool resolved,
                const std::string& version = "1.0") {
    FontRecord r;
    r.reference.family = family;
    r.roles = std::move(roles);
    r.class_hint = FontClassHint::music;
    r.category = MusicFontCategory::engraved;
    if (resolved) {
        ResolvedFace f;
        f.family = family;
        f.subfamily = "Regular";
        f.postscript_name = family + "-Regular";
        f.version = version;
        f.content_hash = "0123456789abcdef";
        r.face = f;
    }
    return r;
}

// Applies the inverses of a plan to its result and checks the start comes
// back exactly (SPEC-001-R-172).
void undo_restores(const Score& before, const std::vector<Primitive>& plan) {
    Score after = applied(before, plan);
    for (auto it = plan.rbegin(); it != plan.rend(); ++it) {
        auto inv = inverse(*it);
        REQUIRE(inv.has_value());
        if (inv->has_value()) {
            after = applied(after, {**inv});
        }
    }
    CHECK(canonically_equal(after, before, CompareAllocator::no, CompareSaveStamps::yes));
}

} // namespace

TEST_CASE("SPEC-001-R-131 SPEC-141-R-03 SPEC-141-R-04 SPEC-141-R-05 SPEC-141-R-17 a linked-passage "
          "group stores its leader, followers, correspondence, own marks and guessed notes",
          "[model][jubelle][link]") {
    JubelleFixture fx;
    JubelleDoc& d = fx.d;
    const auto le = fx.quarters(fx.flute_staff, 0);
    const auto fe = fx.quarters(fx.upper, 0);
    const Id other = fx.quarters(fx.lower, 0).front();
    const Id g = d.link(fx.flow, passage_data(fx.flute_staff, fx.at(0), fx.bar_end(1)),
                        {passage_data(fx.upper, fx.at(0), fx.bar_end(1))});
    CHECK(valid_document(d.score));
    const Id fol = d.followers_of(g).front();
    d.set(fol, Property::link_follower_correspondence,
          std::vector<CorrespondenceEntry>{{le[0], {fe[0]}}, {le[1], {fe[1]}}});
    d.set(fol, Property::link_follower_own_marks,
          std::vector<OwnMark>{{fe[1], cats({SyncCategory::rhythm})}});
    const Id guessed = d.notes(fe[2]).front();
    d.set(fol, Property::link_follower_guessed_notes, std::vector<Id>{guessed});
    d.set(fol, Property::link_follower_pitch,
          PitchRelation{PitchRelationKind::sounding_interval, SpelledInterval::make(-7, rat(-12)), 0});
    CHECK(valid_document(d.score));
    // Inherit by default; an explicit set overrides the group's (R-05).
    CHECK(effective_categories(d.get<LinkGroupData>(g), follower(d, fol)) == CategorySet::all());
    d.set(fol, Property::link_follower_categories, std::optional<CategorySet>(cats({SyncCategory::rhythm})));
    CHECK(effective_categories(d.get<LinkGroupData>(g), follower(d, fol)) == cats({SyncCategory::rhythm}));
    // Queries (SPEC-141-R-17).
    CHECK(link_role(d.score, le[0]).value().kind == LinkRoleKind::leader);
    const LinkRole role = link_role(d.score, fe[1]).value();
    CHECK(role.kind == LinkRoleKind::follower);
    CHECK(role.group == g);
    CHECK(role.follower == fol);
    CHECK(role.own == std::optional<CategorySet>(cats({SyncCategory::rhythm})));
    CHECK(link_role(d.score, guessed).value().guessed);
    CHECK(link_role(d.score, other).value().kind == LinkRoleKind::none);
    CHECK_FALSE(rhythm_paused(d.score, g).value());
    CHECK(passage_duration(d.score, d.leader_of(g)).value() == rat(2));
    CHECK(passages_intersecting(d.score, fx.flow, fx.upper, {1}, rat(1), rat(3)).value() ==
          std::vector<Id>{d.passage_of(fol)});
    CHECK(passages_intersecting(d.score, fx.flow, fx.upper, {2}, rat(0), rat(4)).value().empty());
    // Different durations: rhythm paused (derived, SPEC-141-R-16).
    d.set(d.passage_of(fol), Property::link_passage_end, fx.bar_end(2));
    CHECK(rhythm_paused(d.score, g).value());
    CHECK(valid_document(d.score));
    // Value checks.
    CHECK(set_error(d.score, g, Property::link_group_categories, CategorySet{64}) ==
          ErrorCode::model_precondition);
    CHECK(set_error(d.score, d.leader_of(g), Property::link_passage_voices,
                    std::vector<std::int64_t>{1, 1}) == ErrorCode::model_precondition);
    CHECK(set_error(d.score, d.leader_of(g), Property::link_passage_voices,
                    std::vector<std::int64_t>{}) == ErrorCode::model_precondition);
    CHECK(set_error(d.score, fol, Property::link_follower_pitch,
                    PitchRelation{PitchRelationKind::scale_steps, {}, 22}) == ErrorCode::model_precondition);
    CHECK(set_error(d.score, fol, Property::link_follower_pitch,
                    PitchRelation{PitchRelationKind::independent, {}, 2}) == ErrorCode::model_precondition);
    CHECK(set_error(d.score, fol, Property::link_follower_correspondence,
                    std::vector<CorrespondenceEntry>{{le[1], {fe[1]}}, {le[0], {fe[0]}}}) ==
          ErrorCode::model_precondition);
    CHECK(set_error(d.score, fol, Property::link_follower_own_marks,
                    std::vector<OwnMark>{{fe[1], CategorySet{}}}) == ErrorCode::model_precondition);
    d.set(fol, Property::link_follower_pitch,
          PitchRelation{PitchRelationKind::scale_steps, {}, -2});
    CHECK(valid_document(d.score));
}

TEST_CASE("SPEC-001-INV-047 SPEC-141-INV-01 SPEC-141-INV-02 SPEC-141-INV-03 SPEC-141-INV-04 "
          "SPEC-141-INV-05 SPEC-141-INV-06 each broken invariant of linked passages is detected",
          "[model][jubelle][link][invariant]") {
    JubelleFixture fx;
    const auto le = fx.quarters(fx.flute_staff, 0);
    const auto fe = fx.quarters(fx.upper, 0);
    const auto outside = fx.quarters(fx.upper, 3);
    const JubelleDoc base = fx.d;
    {
        JubelleDoc d = base; // no follower
        d.link(fx.flow, passage_data(fx.flute_staff, fx.at(0), fx.bar_end(0)), {});
        CHECK(violates_doc(d.score, "SPEC-001-INV-047"));
        CHECK(violates_doc(d.score, "SPEC-141-INV-01"));
    }
    {
        JubelleDoc d = base; // end at a bar start (not normal form)
        d.link(fx.flow, passage_data(fx.flute_staff, fx.at(0), fx.at(1)),
               {passage_data(fx.upper, fx.at(0), fx.at(1))});
        CHECK(violates_doc(d.score, "SPEC-141-INV-02"));
    }
    {
        JubelleDoc d = base; // voice lists of different lengths
        d.link(fx.flow, passage_data(fx.flute_staff, fx.at(0), fx.bar_end(0)),
               {passage_data(fx.upper, fx.at(0), fx.bar_end(0), {1, 2})});
        CHECK(violates_doc(d.score, "SPEC-141-INV-02"));
    }
    {
        JubelleDoc d = base; // start not before end
        d.link(fx.flow, passage_data(fx.flute_staff, fx.at(1), fx.bar_end(0)),
               {passage_data(fx.upper, fx.at(1), fx.bar_end(0))});
        CHECK(violates_doc(d.score, "SPEC-141-INV-02"));
    }
    {
        JubelleDoc d = base; // one element, one passage
        d.link(fx.flow, passage_data(fx.flute_staff, fx.at(0), fx.bar_end(1)),
               {passage_data(fx.upper, fx.at(0), fx.bar_end(1))});
        d.link(fx.flow, passage_data(fx.lower, fx.at(1), fx.bar_end(2)),
               {passage_data(fx.upper, fx.at(1), fx.bar_end(2))});
        CHECK(violates_doc(d.score, "SPEC-141-INV-03"));
    }
    {
        JubelleDoc d = base; // correspondence outside the passages
        const Id g = d.link(fx.flow, passage_data(fx.flute_staff, fx.at(0), fx.bar_end(0)),
                            {passage_data(fx.upper, fx.at(0), fx.bar_end(0))});
        const Id fol = d.followers_of(g).front();
        d.set(fol, Property::link_follower_correspondence,
              std::vector<CorrespondenceEntry>{{le[0], {outside[0]}}});
        CHECK(violates_doc(d.score, "SPEC-141-INV-04"));
        CHECK(violates_doc(d.score, "SPEC-001-INV-047"));
        d.set(fol, Property::link_follower_correspondence,
              std::vector<CorrespondenceEntry>{{le[0], {fe[0]}}, {le[1], {fe[0]}}});
        CHECK(violates_doc(d.score, "SPEC-141-INV-04"));
        d.set(fol, Property::link_follower_correspondence,
              std::vector<CorrespondenceEntry>{{le[0], {fe[0]}}, {le[1], {fe[1]}}});
        CHECK(valid_document(d.score));
        // Own marks and guessed notes outside the follower passage.
        d.set(fol, Property::link_follower_own_marks,
              std::vector<OwnMark>{{outside[1], cats({SyncCategory::durations})}});
        CHECK(violates_doc(d.score, "SPEC-141-INV-05"));
        d.set(fol, Property::link_follower_own_marks, std::vector<OwnMark>{});
        const Id note = d.notes(fe[1]).front();
        d.set(fol, Property::link_follower_guessed_notes, std::vector<Id>{note});
        CHECK(valid_document(d.score));
        d.set(fol, Property::link_follower_own_marks,
              std::vector<OwnMark>{{note, cats({SyncCategory::pitch})}});
        CHECK(violates_doc(d.score, "SPEC-141-INV-05"));
        d.set(fol, Property::link_follower_own_marks, std::vector<OwnMark>{});
        // A pitch relation on a rhythm-slash staff (SPEC-141-INV-06).
        d.set(fol, Property::link_follower_guessed_notes, std::vector<Id>{});
        d.set(fol, Property::link_follower_pitch,
              PitchRelation{PitchRelationKind::written_interval, SpelledInterval::make(0, rat(0)), 0});
        CHECK(valid_document(d.score));
        const Score slash = with_data(d.score, fx.upper, [](ObjectData& o) {
            std::get<StaffData>(o).type.kind = StaffKind::slash;
        });
        CHECK(violates_doc(slash, "SPEC-141-INV-06"));
    }
}

TEST_CASE("SPEC-141-R-08 SPEC-141-R-15 SPEC-001-R-161 SPEC-001-R-209 deleted events leave the "
          "correspondence; a removed leader promotes a follower; a group without followers goes",
          "[model][jubelle][link][policy]") {
    JubelleFixture fx;
    JubelleDoc& d = fx.d;
    const auto le = fx.quarters(fx.flute_staff, 0);
    const auto up = fx.quarters(fx.upper, 0);
    const auto lo = fx.quarters(fx.lower, 0);
    const Id g = d.link(fx.flow, passage_data(fx.flute_staff, fx.at(0), fx.bar_end(0)),
                        {passage_data(fx.lower, fx.at(0), fx.bar_end(0)),
                         passage_data(fx.upper, fx.at(0), fx.bar_end(0))});
    const Id f_lower = d.followers_of(g)[0];
    const Id f_upper = d.followers_of(g)[1];
    d.set(f_lower, Property::link_follower_correspondence,
          std::vector<CorrespondenceEntry>{{le[0], {lo[0]}}, {le[1], {lo[1]}}});
    d.set(f_upper, Property::link_follower_correspondence,
          std::vector<CorrespondenceEntry>{{le[0], {up[0]}}, {le[1], {up[1]}}});
    d.set(f_upper, Property::link_follower_own_marks,
          std::vector<OwnMark>{{d.notes(up[0]).front(), cats({SyncCategory::pitch})}});
    REQUIRE(valid_document(d.score));
    // Replacing the upper staff's music removes its entries and marks
    // (nullify, SPEC-141-R-08) in the same plan.
    d.fill(fx.flow, fx.upper, fx.bar(0), {bar_rest()});
    CHECK(follower(d, f_upper).correspondence.empty());
    CHECK(follower(d, f_upper).own_marks.empty());
    CHECK(follower(d, f_lower).correspondence.size() == 2);
    CHECK(valid_document(d.score));
    const auto up2 = fx.quarters(fx.upper, 0);
    d.set(f_upper, Property::link_follower_correspondence,
          std::vector<CorrespondenceEntry>{{le[0], {up2[0]}}});
    // Removing the leader passage promotes the first follower in score
    // order (the upper piano staff), whose record goes; the others'
    // correspondence is cleared (R-15).
    const Id upper_passage = d.passage_of(f_upper);
    auto plan = plan_delete(d.score, d.leader_of(g));
    REQUIRE(plan.has_value());
    undo_restores(d.score, *plan);
    d.apply_plan(*plan);
    CHECK(d.leader_of(g) == upper_passage);
    CHECK(d.followers_of(g) == std::vector<Id>{f_lower});
    CHECK(d.score.find(f_upper) == nullptr);
    CHECK(follower(d, f_lower).correspondence.empty());
    CHECK(valid_document(d.score));
    // Deleting the lower staff cascades its follower's passage: no follower
    // is left, so the group goes (R-15 item 2).
    auto staff_plan = plan_delete(d.score, fx.lower);
    REQUIRE(staff_plan.has_value());
    d.apply_plan(*staff_plan);
    CHECK(d.score.find(g) == nullptr);
    CHECK(d.score.children(fx.flow, Slot::flow_link_groups).empty());
    CHECK(valid_document(d.score));
}

TEST_CASE("SPEC-001-R-132 SPEC-001-R-162 SPEC-141-R-09 passages are clipped to their surviving bars "
          "in normal form; a passage with nothing left is removed with group repair",
          "[model][jubelle][link][bars]") {
    JubelleFixture fx;
    JubelleDoc& d = fx.d;
    const Id g = d.link(fx.flow, passage_data(fx.flute_staff, fx.at(1), fx.bar_end(2)),
                        {passage_data(fx.upper, fx.at(1, rat(1, 2)), fx.bar_end(2))});
    const Id b1 = fx.bar(1);
    const Id b2 = fx.bar(2);
    const Id b3 = fx.bar(3);
    auto plan = plan_delete_bars(d.score, fx.flow, std::vector<Id>{b1});
    REQUIRE(plan.has_value());
    d.apply_plan(*plan);
    CHECK(d.get<LinkPassageData>(d.leader_of(g)).start == (Anchor{b2, Rational(), 0}));
    CHECK(d.get<LinkPassageData>(d.passage_of(d.followers_of(g).front())).start == (Anchor{b2, Rational(), 0}));
    CHECK(d.get<LinkPassageData>(d.leader_of(g)).end == (Anchor{b2, rat(1), 0}));
    CHECK(valid_document(d.score));
    // A passage ending in a deleted bar ends at the end of the last
    // surviving bar before it.
    const Id g2 = d.link(fx.flow, passage_data(fx.flute_staff, Anchor{b3, Rational(), 0}, Anchor{b3, rat(1), 0}),
                         {passage_data(fx.upper, Anchor{b3, Rational(), 0}, Anchor{b3, rat(1), 0})});
    CHECK(valid_document(d.score));
    auto plan2 = plan_delete_bars(d.score, fx.flow, std::vector<Id>{b2});
    REQUIRE(plan2.has_value());
    undo_restores(d.score, *plan2);
    d.apply_plan(*plan2);
    CHECK(d.score.find(g) == nullptr); // wholly in the deleted bar
    CHECK(d.score.find(g2) != nullptr);
    CHECK(valid_document(d.score));
}

TEST_CASE("SPEC-001-R-134 SPEC-001-R-135 SPEC-001-R-136 SPEC-001-R-137 SPEC-001-R-138 articulation "
          "playback resolves element, passage, instrument, score and built-in levels",
          "[model][jubelle][playback]") {
    JubelleFixture fx;
    JubelleDoc& d = fx.d;
    const auto ev = fx.quarters(fx.flute_staff, 0);
    const Id art = d.attach(ev[1], Articulation{ArticulationKind::staccato});
    const EventData before = d.get<EventData>(ev[1]);
    auto resolve = [&] { return resolve_articulation_playback(d.score, art, "staccato", "length").value(); };
    CHECK(resolve().level == PlaybackLevel::built_in);
    CHECK_FALSE(resolve().value.has_value());
    const Id score_level = d.root(Slot::score_articulation_playback,
                                  ArticulationPlaybackData{Id(), {{"staccato", {{"length", rat(1, 2)}}}}, {}, std::nullopt});
    CHECK(resolve() == (ResolvedPlayback{rat(1, 2), PlaybackLevel::score, score_level}));
    const Id inst_level = d.root(Slot::score_articulation_playback,
                                 ArticulationPlaybackData{fx.flute_inst, {{"staccato", {{"length", rat(3, 5)}}}}, {}, std::nullopt});
    CHECK(resolve() == (ResolvedPlayback{rat(3, 5), PlaybackLevel::instrument, inst_level}));
    PlaybackPassage pp;
    pp.instrument = fx.flute_inst;
    pp.blocks = {ArticulationOverrideBlock{"staccato", {{"length", rat(1, 3)}}}};
    const Id early = d.span(fx.flow, spanner_data(pp, time_ends(fx.at(0), fx.at(1)), SpannerScope::instrument));
    CHECK(resolve() == (ResolvedPlayback{rat(1, 3), PlaybackLevel::passage, early}));
    pp.blocks = {ArticulationOverrideBlock{"staccato", {{"length", rat(1, 5)}}}};
    const Id later = d.span(fx.flow, spanner_data(pp, time_ends(fx.at(0, rat(1, 8)), fx.at(2)),
                                                  SpannerScope::instrument));
    CHECK(resolve() == (ResolvedPlayback{rat(1, 5), PlaybackLevel::passage, later}));
    // A parameter the passage does not set inherits from the next level.
    CHECK(resolve_articulation_playback(d.score, art, "staccato", "velocity").value().level ==
          PlaybackLevel::built_in);
    d.set(art, Property::attachment_playback, PlaybackOverrides{{"length", rat(1, 10)}});
    CHECK(resolve() == (ResolvedPlayback{rat(1, 10), PlaybackLevel::element, art}));
    CHECK(valid_document(d.score));
    // Playback settings never change notation data (R-138).
    CHECK(d.get<EventData>(ev[1]) == before);
    // At most one record per level; the table only at the score level.
    JubelleDoc twice = d;
    twice.root(Slot::score_articulation_playback, ArticulationPlaybackData{});
    CHECK(violates_doc(twice.score, "SPEC-001-R-134"));
    CHECK(create_error(d, Id(), Slot::score_articulation_playback,
                       ArticulationPlaybackData{Id(), {}, {}, rat(1)}) == ErrorCode::model_precondition);
    CHECK(create_error(d, Id(), Slot::score_articulation_playback,
                       ArticulationPlaybackData{fx.flute_inst, {}, {DynamicLevel{}}, std::nullopt}) ==
          ErrorCode::model_precondition);
    // The instrument level goes with its instrument (cascade).
    auto del = plan_delete(d.score, fx.flute);
    REQUIRE(del.has_value());
    CHECK(applied(d.score, *del).find(inst_level) == nullptr);
    CHECK(applied(d.score, *del).find(score_level) != nullptr);
}

TEST_CASE("SPEC-001-R-139 the dynamic level table per instrument family with per-instrument trims",
          "[model][jubelle][playback]") {
    JubelleFixture fx;
    JubelleDoc& d = fx.d;
    const InstrumentFamily family = d.get<InstrumentData>(fx.flute_inst).family;
    d.root(Slot::score_articulation_playback,
           ArticulationPlaybackData{Id(), {}, {DynamicLevel{family, "ff", rat(9)}, DynamicLevel{family, "pp", rat(-12)}}, std::nullopt});
    CHECK(dynamic_level(d.score, fx.flute_inst, "ff").value() == std::optional<Rational>(rat(9)));
    CHECK_FALSE(dynamic_level(d.score, fx.flute_inst, "mp").value().has_value());
    d.root(Slot::score_articulation_playback, ArticulationPlaybackData{fx.flute_inst, {}, {}, rat(-2)});
    CHECK(dynamic_level(d.score, fx.flute_inst, "pp").value() == std::optional<Rational>(rat(-14)));
    CHECK(valid_document(d.score));
    // Rows sorted by (family, dynamic), each once.
    CHECK(create_error(d, Id(), Slot::score_articulation_playback,
                       ArticulationPlaybackData{Id(), {}, {DynamicLevel{family, "pp", rat(1)}, DynamicLevel{family, "ff", rat(1)}}, std::nullopt}) ==
          ErrorCode::model_precondition);
}

TEST_CASE("SPEC-001-R-140 the repeats overview lists the playback switches; Play all and Play none",
          "[model][jubelle][structure]") {
    JubelleFixture fx;
    JubelleDoc& d = fx.d;
    d.start_repeat(fx.bar(0));
    d.end_repeat(fx.bar(1));
    const Id volta = d.volta(fx.flow, fx.at(1), fx.bar_end(1), {1});
    const Id jump = d.add(fx.flow, Slot::flow_jumps, jump_data(fx.bar_end(3), JumpKind::da_capo));
    const auto rows = repeat_switches(d.score, fx.flow).value();
    REQUIRE(rows.size() == 3);
    CHECK(rows[0] == (RepeatSwitch{volta, ObjectKind::spanner, true}));
    CHECK(rows[1] == (RepeatSwitch{fx.bar(1), ObjectKind::bar, true}));
    CHECK(rows[2] == (RepeatSwitch{jump, ObjectKind::jump, true}));
    auto none = plan_set_repeat_switches(d.score, fx.flow, false);
    REQUIRE(none.has_value());
    CHECK(none->size() == 3); // one undo step
    d.apply_plan(*none);
    const auto off = repeat_switches(d.score, fx.flow).value();
    for (const RepeatSwitch& r : off) {
        CHECK_FALSE(r.play);
    }
    d.apply_plan(plan_set_repeat_switches(d.score, fx.flow, true).value());
    const auto on = repeat_switches(d.score, fx.flow).value();
    for (const RepeatSwitch& r : on) {
        CHECK(r.play);
    }
}

TEST_CASE("SPEC-001-R-141 SPEC-001-R-162 timeline markers never print, and move to the next bar "
          "when theirs is deleted (one already there wins)",
          "[model][jubelle][marker]") {
    JubelleFixture fx;
    JubelleDoc& d = fx.d;
    TimelineMarkerData m;
    m.name = "Solo starts";
    m.position = fx.at(1, rat(1, 2));
    m.colour = Colour{200, 0, 0, 255};
    m.comment = "check the cue";
    m.created = "2026-12-17";
    const Id a = d.add(fx.flow, Slot::flow_timeline_markers, m);
    m.position = fx.at(3);
    const Id c = d.add(fx.flow, Slot::flow_timeline_markers, m);
    m.position = fx.at(2, rat(1, 4));
    const Id b = d.add(fx.flow, Slot::flow_timeline_markers, m);
    CHECK(valid_document(d.score));
    const Id b2 = fx.bar(2);
    const Id b3 = fx.bar(3);
    d.apply_plan(plan_delete_bars(d.score, fx.flow, std::vector<Id>{fx.bar(1)}).value());
    CHECK(d.get<TimelineMarkerData>(a).position == (Anchor{b2, Rational(), 0}));
    d.apply_plan(plan_delete_bars(d.score, fx.flow, std::vector<Id>{b2}).value());
    CHECK(d.score.find(a) == nullptr); // one is already at the start of bar 3
    CHECK(d.score.find(b) == nullptr);
    CHECK(d.get<TimelineMarkerData>(c).position == (Anchor{b3, Rational(), 0}));
    CHECK(valid_document(d.score));
    // Values: a name, an ISO 8601 date.
    m.name = "";
    CHECK(create_error(d, fx.flow, Slot::flow_timeline_markers, m) == ErrorCode::model_precondition);
    m.name = "x";
    m.created = "17/12/2026";
    CHECK(create_error(d, fx.flow, Slot::flow_timeline_markers, m) == ErrorCode::model_precondition);
    // A marker on a bar of another flow breaks SPEC-001-INV-013.
    const Id other = d.flow({fx.flute}, 1);
    m.created = "2026-12-17";
    m.position = Anchor{d.bar(other, 0), Rational(), 0};
    d.add(fx.flow, Slot::flow_timeline_markers, m);
    CHECK(violates_all(d.score, "SPEC-001-INV-013"));
}

TEST_CASE("SPEC-001-R-142 SPEC-001-R-161 SPEC-001-R-164 proofread dismissals: stale by fingerprint, "
          "removed with their elements, dropped on copy",
          "[model][jubelle][dismissal]") {
    JubelleFixture fx;
    JubelleDoc& d = fx.d;
    const auto ev = fx.quarters(fx.flute_staff, 0);
    DismissalData x;
    x.check = "range.professional";
    x.check_version = 3;
    x.elements = {d.notes(ev[0]).front()};
    x.position = fx.at(0);
    x.kind = DismissalKind::intentional;
    x.fingerprint = "9f3a";
    const Id dis = d.root(Slot::score_dismissals, x);
    CHECK(valid_document(d.score));
    CHECK_FALSE(dismissal_is_stale(x, "9f3a", 3));
    CHECK(dismissal_is_stale(x, "9f3b", 3));
    CHECK(dismissal_is_stale(x, "9f3a", 4));
    // Copy: the element references are dropped, so the dismissal is not
    // pasted.
    const std::vector<Id> roots{dis};
    auto frag = copy_fragment(d.score, roots);
    REQUIRE(frag.has_value());
    auto pasted = paste_fragment(d.score, *frag, PasteTarget{Id(), Slot::score_dismissals, 1}, {});
    REQUIRE(pasted.has_value());
    CHECK(pasted->pasted_roots.empty());
    // Values.
    x.elements = {};
    CHECK(create_error(d, Id(), Slot::score_dismissals, x) == ErrorCode::model_precondition);
    x.elements = {ev[0]};
    x.fingerprint = "XYZ";
    CHECK(create_error(d, Id(), Slot::score_dismissals, x) == ErrorCode::model_precondition);
    // The element deleted: the dismissal goes (cascade).
    d.fill(fx.flow, fx.flute_staff, fx.bar(0), {bar_rest()});
    CHECK(d.score.find(dis) == nullptr);
    CHECK(valid_document(d.score));
    // A dismissal positioned in a deleted bar goes too [confirm].
    const auto ev2 = fx.quarters(fx.flute_staff, 2);
    x.elements = {ev2[0]};
    x.fingerprint = "1";
    x.position = fx.at(2);
    const Id dis2 = d.root(Slot::score_dismissals, x);
    d.apply_plan(plan_delete_bars(d.score, fx.flow, std::vector<Id>{fx.bar(2)}).value());
    CHECK(d.score.find(dis2) == nullptr);
}

TEST_CASE("SPEC-001-R-143 SPEC-001-R-144 SPEC-001-R-154 SPEC-001-R-112 SPEC-001-R-078 the score "
          "style and layout style overrides are typed dictionaries; levels 3 to 5 resolve",
          "[model][jubelle][style]") {
    JubelleFixture fx;
    JubelleDoc& d = fx.d;
    const Id conv = d.root(Slot::score_chord_conventions, ChordConventionData{});
    FontReference bravura;
    bravura.family = "Bravura";
    const Id st = d.style({{std::string(chord_convention_setting), LibraryRef{conv}},
                           {"courtesy.preset", std::string("standard")},
                           {std::string(music_font_setting), bravura},
                           {"spacing.staff", std::int64_t{3500}}});
    const Id ov = d.style({{"spacing.staff", std::int64_t{4000}}}, fx.flute_part);
    CHECK(valid_document(d.score));
    CHECK(score_style(d.score) == st);
    CHECK(layout_style(d.score, fx.flute_part) == ov);
    CHECK(layout_style(d.score, fx.full) == Id());
    auto levels = style_levels(d.score, fx.flute_part, fx.flute_inst, "staff", "spacing.staff").value();
    CHECK(resolve_presentation(levels.levels).value == StyleValue(std::int64_t{4000}));
    CHECK(resolve_presentation(levels.levels).level == PresentationLevel::layout_style);
    levels = style_levels(d.score, fx.full, fx.flute_inst, "staff", "spacing.staff").value();
    CHECK(resolve_presentation(levels.levels).level == PresentationLevel::score_style);
    CHECK(levels.score_style == st);
    // The music font is never replaced by the model; a convention in use
    // cannot be deleted (forbid).
    CHECK(*find_setting(d.get<StyleData>(st).settings, music_font_setting) == StyleValue(bravura));
    CHECK(plan_delete(d.score, conv).error().code() == ErrorCode::model_referenced);
    // One style per score and per layout.
    JubelleDoc two = d;
    two.style({});
    CHECK(violates_doc(two.score, "SPEC-001-R-143"));
    two = d;
    two.style({}, fx.flute_part);
    CHECK(violates_doc(two.score, "SPEC-001-R-112"));
    // The music font is a font reference; the convention setting names a
    // convention.
    CHECK(violates_doc(applied(d.score, {make_set(d.score, st, Property::style_settings,
                                                 StyleSettings{{std::string(music_font_setting), true}})
                                            .value()}),
                       "SPEC-001-R-143"));
    // IDs sorted, unique and dotted.
    CHECK(set_error(d.score, st, Property::style_settings,
                    StyleSettings{{"b", true}, {"a", true}}) == ErrorCode::model_precondition);
    CHECK(set_error(d.score, st, Property::style_settings, StyleSettings{{"a..b", true}}) ==
          ErrorCode::model_precondition);
    FontReference heavy = bravura;
    heavy.weight = 1001;
    CHECK(set_error(d.score, st, Property::style_settings, StyleSettings{{"fonts.music", heavy}}) ==
          ErrorCode::model_precondition);
    // Deleting the layout deletes its overrides with it.
    const Id custom = d.layout(LayoutKind::custom, {fx.flute}, "Custom");
    const Id cst = d.style({{"page.width", std::int64_t{210000}}}, custom);
    d.apply_plan(plan_delete(d.score, custom).value());
    CHECK(d.score.find(cst) == nullptr);
    CHECK(valid_document(d.score));
}

TEST_CASE("SPEC-001-R-219 SPEC-031-R-116 last-resolved font records are save stamps; a missing "
          "font keeps its record",
          "[model][jubelle][fonts]") {
    JubelleFixture fx;
    const Score before = fx.d.score;
    SaveStamps st;
    st.fonts = std::vector<FontRecord>{font("Bravura", {"music"}, true), font("Academico", {"text"}, true)};
    const Score saved = apply_save_stamps(before, st).value();
    REQUIRE(saved.font_records().size() == 2);
    CHECK(saved.font_records()[0].reference.family == "Academico"); // sorted
    CHECK(canonically_equal(saved, before, CompareAllocator::yes, CompareSaveStamps::no));
    CHECK_FALSE(canonically_equal(saved, before, CompareAllocator::yes, CompareSaveStamps::yes));
    CHECK(canonical_dump(saved, CompareAllocator::yes, CompareSaveStamps::yes).value().find("score.font_record") !=
          std::string::npos);
    CHECK(canonical_dump(saved, CompareAllocator::yes, CompareSaveStamps::no).value() ==
          canonical_dump(before, CompareAllocator::yes, CompareSaveStamps::no).value());
    // Next save: Bravura is missing (kept unchanged), Academico is no longer
    // used (dropped), Leland is new.
    SaveStamps again;
    FontRecord missing = font("Bravura", {"music"}, false);
    missing.class_hint = FontClassHint::serif;
    again.fonts = std::vector<FontRecord>{missing, font("Leland", {"music"}, true, "2.0")};
    const Score resaved = apply_save_stamps(saved, again).value();
    REQUIRE(resaved.font_records().size() == 2);
    CHECK(resaved.font_records()[0] == saved.font_records()[1]);
    CHECK(resaved.font_records()[1].reference.family == "Leland");
    // A save stamp: stored with the document, kept by from_parts.
    CHECK(Score::from_parts(resaved.to_parts().value()).value() == resaved);
    // Invalid records are refused.
    SaveStamps bad;
    FontRecord wrong = font("Bravura", {"music"}, true);
    wrong.face->content_hash = "123";
    bad.fonts = std::vector<FontRecord>{wrong};
    CHECK_FALSE(apply_save_stamps(saved, bad).has_value());
    bad.fonts = std::vector<FontRecord>{font("Bravura", {}, true)};
    CHECK_FALSE(apply_save_stamps(saved, bad).has_value());
    bad.fonts = std::vector<FontRecord>{font("Bravura", {"music"}, true), font("Bravura", {"text"}, true)};
    CHECK_FALSE(apply_save_stamps(saved, bad).has_value());
}

TEST_CASE("SPEC-001-R-145 engraving rules: the narrowest scope wins, the later rule at equal scope; "
          "the layout scope only filters; a deleted layout leaves the explicit set",
          "[model][jubelle][rules]") {
    JubelleFixture fx;
    JubelleDoc& d = fx.d;
    auto rule = [&](RuleScope scope, std::int64_t value, LayoutScope layouts = {}) {
        EngravingRuleData r;
        r.scope = scope;
        r.target = "dynamics";
        r.setting = "dynamics.distance";
        r.value = value;
        r.layouts = std::move(layouts);
        return d.root(Slot::score_engraving_rules, r);
    };
    const InstrumentFamily family = d.get<InstrumentData>(fx.flute_inst).family;
    const Id whole1 = rule(RuleScope{}, 1);
    const Id whole2 = rule(RuleScope{}, 2);
    RuleScope fam;
    fam.kind = RuleScopeKind::family;
    fam.family = family;
    const Id by_family = rule(fam, 3);
    RuleScope one;
    one.kind = RuleScopeKind::instrument;
    one.instrument = fx.flute_inst;
    const Id custom = d.layout(LayoutKind::custom, {fx.flute}, "Custom");
    const Id by_inst = rule(one, 4, LayoutScope{LayoutScopeKind::explicit_set, {custom}});
    CHECK(valid_document(d.score));
    auto win = [&](Id layout, Id inst) {
        return winning_engraving_rule(d.score, layout, inst, "dynamics", "dynamics.distance").value();
    };
    CHECK(win(custom, fx.flute_inst) == std::optional<Id>(by_inst));
    CHECK(win(fx.full, fx.flute_inst) == std::optional<Id>(by_family)); // filtered by layout scope
    CHECK(win(fx.full, Id()) == std::optional<Id>(whole2));              // later at equal scope
    d.set(whole2, Property::rule_enabled, false);
    CHECK(win(fx.full, Id()) == std::optional<Id>(whole1));
    CHECK(winning_engraving_rule(d.score, fx.full, Id(), "slurs", "dynamics.distance").value() ==
          std::nullopt);
    // Score-only and parts-only scopes.
    d.set(by_family, Property::rule_layouts, LayoutScope{LayoutScopeKind::parts_only, {}});
    CHECK(win(fx.full, fx.flute_inst) == std::optional<Id>(whole1));
    CHECK(win(fx.flute_part, fx.flute_inst) == std::optional<Id>(by_family));
    // A deleted layout leaves the set; the rule is kept, applying nowhere.
    d.apply_plan(plan_delete(d.score, custom).value());
    CHECK(d.get<EngravingRuleData>(by_inst).layouts ==
          (LayoutScope{LayoutScopeKind::explicit_set, {}}));
    CHECK(valid_document(d.score));
    // A rule whose instrument is deleted goes (cascade) [confirm].
    d.apply_plan(plan_delete(d.score, fx.flute).value());
    CHECK(d.score.find(by_inst) == nullptr);
    // Scope fields must match the kind.
    EngravingRuleData bad;
    bad.scope.kind = RuleScopeKind::instrument;
    CHECK(create_error(d, Id(), Slot::score_engraving_rules, bad) == ErrorCode::model_precondition);
}

TEST_CASE("SPEC-001-R-146 applied-style records are kept oldest first; the newest names the "
          "provenance of score style values",
          "[model][jubelle][style]") {
    JubelleFixture fx;
    JubelleDoc& d = fx.d;
    CHECK(newest_applied_style(d.score) == Id());
    d.root(Slot::score_applied_styles,
           AppliedStyleData{AppliedStyleKind::engraving_preset, "Standard", "preset.standard", "1", "2026-12-01"});
    const Id newest = d.root(Slot::score_applied_styles,
                             AppliedStyleData{AppliedStyleKind::house_style, "Big band", "house.bigband", "3", "2026-12-17"});
    CHECK(newest_applied_style(d.score) == newest);
    d.style({{"spacing.staff", std::int64_t{3000}}});
    CHECK(style_levels(d.score, fx.full, Id(), "staff", "spacing.staff").value().applied_style == newest);
    CHECK(valid_document(d.score));
    CHECK(create_error(d, Id(), Slot::score_applied_styles,
                       AppliedStyleData{AppliedStyleKind::style_file, "", "x", "1", "2026-12-17"}) ==
          ErrorCode::model_precondition);
}

TEST_CASE("SPEC-001-R-147 SPEC-001-R-116 page-turn breaks are removed in one transaction; user "
          "breaks stay",
          "[model][jubelle][layout]") {
    JubelleFixture fx;
    JubelleDoc& d = fx.d;
    const Id turn = d.mark(fx.flute_part, LayoutBreak{fx.bar(1), BreakKind::page_break, BreakOrigin::page_turn_tool});
    const Id user = d.mark(fx.flute_part, LayoutBreak{fx.bar(2), BreakKind::system_break, BreakOrigin::user});
    const Id other = d.mark(fx.piano_part, LayoutBreak{fx.bar(1), BreakKind::page_break, BreakOrigin::page_turn_tool});
    auto one = plan_remove_page_turn_breaks(d.score, fx.flute_part).value();
    CHECK(applied(d.score, one).find(other) != nullptr);
    auto all = plan_remove_page_turn_breaks(d.score, Id()).value();
    undo_restores(d.score, all);
    d.apply_plan(all);
    CHECK(d.score.find(turn) == nullptr);
    CHECK(d.score.find(other) == nullptr);
    CHECK(d.score.find(user) != nullptr);
    CHECK(valid_document(d.score));
}

TEST_CASE("SPEC-001-R-148 Apply Part Layout replaces breaks, locks, ranges, width factors, page "
          "setup and spacing values, and touches nothing else",
          "[model][jubelle][layout]") {
    JubelleFixture fx;
    JubelleDoc& d = fx.d;
    d.mark(fx.flute_part, LayoutBreak{fx.bar(1), BreakKind::system_break, BreakOrigin::user});
    d.mark(fx.flute_part, WidthFactor{fx.bar(2), 1500});
    d.mark(fx.flute_part, KeepTogether{fx.bar(0), fx.bar(1)});
    d.mark(fx.flute_part, StaffSpacer{fx.bar(0), fx.flute_staff, SpacerKind::below, rat(2)});
    PageSetup page = d.layout_data(fx.flute_part).page_setup;
    page.two_sided = !page.two_sided;
    d.set(fx.flute_part, Property::layout_page_setup, page);
    d.style({{"page.margin", std::int64_t{12000}}, {"spacing.note", std::int64_t{1200}}, {"text.size", std::int64_t{1000}}},
            fx.flute_part);
    const Id old_break = d.mark(fx.piano_part, LayoutBreak{fx.bar(3), BreakKind::system_break, BreakOrigin::user});
    const Id mmrest = d.mark(fx.piano_part, MultiBarRestBreak{fx.bar(2)});
    const Id own = d.style({{"spacing.note", std::int64_t{800}}, {"text.size", std::int64_t{900}}}, fx.piano_part);
    REQUIRE(valid_document(d.score));
    auto plan = plan_apply_part_layout(d.score, fx.flute_part, {fx.piano_part});
    REQUIRE(plan.has_value());
    undo_restores(d.score, *plan);
    d.apply_plan(*plan);
    CHECK(valid_document(d.score));
    CHECK(d.score.find(old_break) == nullptr);
    CHECK(d.score.find(mmrest) != nullptr);
    std::size_t breaks = 0;
    std::size_t factors = 0;
    std::size_t spacers = 0;
    for (Id mk : d.score.children(fx.piano_part, Slot::layout_marks)) {
        const LayoutMarkContent& c = d.mark_of(mk);
        if (const auto* b = std::get_if<LayoutBreak>(&c)) {
            ++breaks;
            CHECK(b->origin == BreakOrigin::apply_part_layout);
            CHECK(b->bar == fx.bar(1));
        }
        factors += std::holds_alternative<WidthFactor>(c) ? 1u : 0u;
        spacers += std::holds_alternative<StaffSpacer>(c) ? 1u : 0u;
    }
    CHECK(breaks == 1);
    CHECK(factors == 1);
    CHECK(spacers == 0); // the piano part shows two staves, the flute part one
    CHECK(d.layout_data(fx.piano_part).page_setup == page);
    CHECK(d.get<StyleData>(own).settings ==
          (StyleSettings{{"page.margin", std::int64_t{12000}}, {"spacing.note", std::int64_t{1200}},
                         {"text.size", std::int64_t{900}}}));
    CHECK(plan_apply_part_layout(d.score, fx.flute_part, {fx.flute_part}).error().code() ==
          ErrorCode::model_precondition);
}

TEST_CASE("SPEC-001-R-149 SPEC-001-R-150 SPEC-001-R-151 generation records store the technique, "
          "options, ranges and report; ranges follow bar deletion",
          "[model][jubelle][generation]") {
    JubelleFixture fx;
    JubelleDoc& d = fx.d;
    GenerationRecordData g;
    g.technique = "four-way-close";
    g.options = {ImportOption{"drop", std::int64_t{2}}, ImportOption{"voicing", std::string("close")}};
    g.melody = GenerationRange{fx.flute_staff, fx.at(0), fx.bar_end(2)};
    g.targets = {GenerationRange{fx.upper, fx.at(0), fx.bar_end(2)},
                 GenerationRange{fx.lower, fx.at(2), fx.bar_end(2)}};
    g.chord_sources = {fx.upper};
    g.rule_set_version = "bbh-1";
    g.created = "2026-12-17";
    g.report = "4 bars voiced";
    const Id rec = d.add(fx.flow, Slot::flow_generation_records, g);
    CHECK(valid_document(d.score));
    // Bar 2 deleted: ranges clipped, the target wholly inside it removed.
    d.apply_plan(plan_delete_bars(d.score, fx.flow, std::vector<Id>{fx.bar(2)}).value());
    const auto& now = d.get<GenerationRecordData>(rec);
    CHECK(now.targets.size() == 1);
    CHECK(now.melody.end == (Anchor{fx.bar(1), rat(1), 0}));
    CHECK(valid_document(d.score));
    // A deleted target staff removes its target and source (nullify).
    d.apply_plan(plan_delete(d.score, fx.upper).value());
    CHECK(d.get<GenerationRecordData>(rec).targets.empty());
    CHECK(d.get<GenerationRecordData>(rec).chord_sources.empty());
    CHECK(valid_document(d.score));
    // Options sorted by ID; ranges start before end.
    std::swap(g.options[0], g.options[1]);
    CHECK(create_error(d, fx.flow, Slot::flow_generation_records, g) == ErrorCode::model_precondition);
    GenerationRecordData back;
    back.melody = GenerationRange{fx.flute_staff, fx.at(1), fx.at(0, rat(1, 2))};
    d.add(fx.flow, Slot::flow_generation_records, back);
    CHECK(violates_doc(d.score, "SPEC-001-R-149"));
}

TEST_CASE("SPEC-001-R-152 a playback setup per instrument with an opaque plug-in state; it goes "
          "with its instrument",
          "[model][jubelle][playback]") {
    JubelleFixture fx;
    JubelleDoc& d = fx.d;
    PlaybackSetupData p;
    p.instrument = fx.flute_inst;
    p.source = SoundSource{SoundSourceKind::plugin, "vst3.flute", std::nullopt, std::nullopt};
    p.plugin_state = PluginState{"vst3.flute", "1.2", {0x00, 0xff, 0x10}};
    p.mixer = MixerState{rat(-3), rat(-1, 2), false, true, {MixerSend{"reverb", rat(-12)}}};
    p.trim = rat(1, 2);
    p.bend_range = 12;
    p.keyswitch_map = "flute.default";
    const Id setup = d.root(Slot::score_playback_setups, p);
    CHECK(valid_document(d.score));
    JubelleDoc twice = d;
    twice.root(Slot::score_playback_setups, p);
    CHECK(violates_doc(twice.score, "SPEC-001-R-152"));
    PlaybackSetupData bad = p;
    bad.source = SoundSource{SoundSourceKind::builtin, "flute", std::nullopt, std::nullopt};
    CHECK(create_error(d, Id(), Slot::score_playback_setups, bad) == ErrorCode::model_precondition);
    bad = p;
    bad.mixer.pan = rat(2);
    CHECK(create_error(d, Id(), Slot::score_playback_setups, bad) == ErrorCode::model_precondition);
    bad = p;
    bad.source = SoundSource{SoundSourceKind::soundfont, "GM", 0, 128};
    bad.plugin_state.reset();
    CHECK(create_error(d, Id(), Slot::score_playback_setups, bad) == ErrorCode::model_precondition);
    d.apply_plan(plan_delete(d.score, fx.flute).value());
    CHECK(d.score.find(setup) == nullptr);
}

TEST_CASE("SPEC-001-R-153 SPEC-001-INV-049 a stem-export setup groups the kit's components, each in "
          "at most one group",
          "[model][jubelle][playback]") {
    JubelleFixture fx;
    JubelleDoc& d = fx.d;
    const Id perc = d.add_player("Percussion", PlayerKind::percussion_multi);
    const Id inst = d.first_instrument(perc);
    const Id kit = d.add_kit();
    d.set(inst, Property::instrument_drum_kit, kit);
    const Id snare = d.score.children(kit, Slot::kit_components).front();
    const Id setup = d.root(Slot::score_stem_exports, StemExportData{inst, {StemGroup{"Snares", {snare}}}});
    CHECK(valid_all(d.score));
    CHECK_FALSE(violates_all(d.score, "SPEC-001-INV-049"));
    d.set(setup, Property::stem_export_groups,
          std::vector<StemGroup>{{"A", {snare}}, {"B", {snare}}});
    CHECK(violates_all(d.score, "SPEC-001-INV-049"));
    const Id other_kit = d.add_kit();
    const Id foreign = d.score.children(other_kit, Slot::kit_components).front();
    d.set(setup, Property::stem_export_groups, std::vector<StemGroup>{{"A", {foreign}}});
    CHECK(violates_all(d.score, "SPEC-001-INV-049"));
    d.set(setup, Property::stem_export_groups, std::vector<StemGroup>{{"A", {snare}}});
    CHECK(valid_all(d.score));
    // Only instruments with a kit; one setup per instrument.
    d.root(Slot::score_stem_exports, StemExportData{fx.flute_inst, {}});
    CHECK(violates_all(d.score, "SPEC-001-R-153"));
    CHECK(create_error(d, Id(), Slot::score_stem_exports,
                       StemExportData{inst, {StemGroup{"A", {snare}}, StemGroup{"A", {foreign}}}}) ==
          ErrorCode::model_precondition);
}

TEST_CASE("SPEC-001-R-064 SPEC-001-R-161 explicit layout sets of attachments and spanners refer to "
          "layouts; a deleted layout is removed from them and the marking is kept",
          "[model][jubelle][layout]") {
    JubelleFixture fx;
    JubelleDoc& d = fx.d;
    const Id custom = d.layout(LayoutKind::custom, {fx.flute}, "Solo");
    const Id text = d.staff_attach(fx.flow, fx.flute_staff, fx.at(1), Text{TextKind::staff_text, {run("Solo")}, {}});
    d.set(text, Property::attachment_layout_scope,
          LayoutScope{LayoutScopeKind::explicit_set, {fx.flute_part, custom}});
    const auto ev = fx.quarters(fx.flute_staff, 0);
    const Id slur = d.span(fx.flow, spanner_data(Slur{}, event_ends(ev[0], ev[2]), SpannerScope::instrument));
    d.set(slur, Property::spanner_layout_scope, LayoutScope{LayoutScopeKind::explicit_set, {custom}});
    CHECK(valid_document(d.score));
    CHECK(layout_in_scope(d.get<AttachmentData>(text).layout_scope, custom, LayoutKind::custom));
    CHECK_FALSE(layout_in_scope(d.get<AttachmentData>(text).layout_scope, fx.full, LayoutKind::full_score));
    CHECK(layout_in_scope(LayoutScope{LayoutScopeKind::score_only, {}}, fx.full, LayoutKind::full_score));
    CHECK_FALSE(layout_in_scope(LayoutScope{LayoutScopeKind::parts_only, {}}, fx.full, LayoutKind::full_score));
    auto plan = plan_delete(d.score, custom);
    REQUIRE(plan.has_value());
    undo_restores(d.score, *plan);
    d.apply_plan(*plan);
    CHECK(d.get<AttachmentData>(text).layout_scope ==
          (LayoutScope{LayoutScopeKind::explicit_set, {fx.flute_part}}));
    CHECK(d.get<SpannerData>(slur).layout_scope == (LayoutScope{LayoutScopeKind::explicit_set, {}}));
    CHECK(valid_document(d.score));
    // Unsorted sets are refused.
    CHECK(set_error(d.score, text, Property::attachment_layout_scope,
                    LayoutScope{LayoutScopeKind::explicit_set, {fx.piano_part, fx.flute_part}}) ==
          ErrorCode::model_precondition);
}

TEST_CASE("SPEC-001-R-155 SPEC-001-R-159 SPEC-001-R-168 SPEC-001-R-208 the kinds of T-M01-06g have "
          "names, slots and properties; every property round-trips and inverts",
          "[model][jubelle]") {
    for (std::size_t k = layout_object_kind_count; k < jubelle_object_kind_count; ++k) {
        CHECK(object_kind_name(static_cast<ObjectKind>(k)) != nullptr);
    }
    std::size_t covered = 0;
    for (std::size_t i = layout_property_count; i < jubelle_property_count; ++i) {
        const PropertyInfo& info = property_info(static_cast<Property>(i));
        CHECK(static_cast<std::size_t>(info.owner) >= layout_object_kind_count);
        CHECK(static_cast<std::size_t>(info.owner) < jubelle_object_kind_count);
        ++covered;
    }
    CHECK(covered == jubelle_property_count - layout_property_count);
    for (Slot slot : {Slot::score_dismissals, Slot::score_style, Slot::score_engraving_rules,
                      Slot::score_applied_styles, Slot::score_playback_setups,
                      Slot::score_stem_exports, Slot::score_articulation_playback}) {
        CHECK(slot_is_root(slot));
        CHECK(root_slot_index(slot) >= score_root_slot_count);
        CHECK(root_slot_index(slot) < jubelle_root_slot_count);
    }
    CHECK(root_slot_index(Slot::score_articulation_playback) == jubelle_root_slot_count - 1);
    // A document holding every kind: dump, parts and Set inverses.
    JubelleFixture fx;
    JubelleDoc& d = fx.d;
    d.link(fx.flow, passage_data(fx.flute_staff, fx.at(0), fx.bar_end(0)),
           {passage_data(fx.upper, fx.at(0), fx.bar_end(0))});
    TimelineMarkerData marker;
    marker.position = fx.at(0);
    d.add(fx.flow, Slot::flow_timeline_markers, marker);
    DismissalData x;
    x.elements = {fx.flute};
    d.root(Slot::score_dismissals, x);
    d.style({{"a", true}});
    d.root(Slot::score_engraving_rules, EngravingRuleData{});
    d.root(Slot::score_applied_styles, AppliedStyleData{});
    GenerationRecordData g;
    g.melody = GenerationRange{fx.flute_staff, fx.at(0), fx.bar_end(0)};
    d.add(fx.flow, Slot::flow_generation_records, g);
    d.root(Slot::score_playback_setups, PlaybackSetupData{fx.flute_inst, {}, {}, {}, {}, {}, {}});
    d.root(Slot::score_articulation_playback, ArticulationPlaybackData{});
    const Id perc = d.add_player("Percussion", PlayerKind::percussion_multi);
    const Id kit = d.add_kit();
    d.set(d.first_instrument(perc), Property::instrument_drum_kit, kit);
    d.root(Slot::score_stem_exports, StemExportData{d.first_instrument(perc), {}});
    CHECK(valid_all(d.score));
    std::uint64_t kinds = 0;
    d.score.for_each_object([&](const Object& o) {
        const auto k = static_cast<std::size_t>(o.kind());
        if (k >= layout_object_kind_count) {
            kinds |= std::uint64_t{1} << (k - layout_object_kind_count);
            for (std::size_t i = layout_property_count; i < jubelle_property_count; ++i) {
                const auto p = static_cast<Property>(i);
                if (property_info(p).owner != o.kind()) {
                    continue;
                }
                auto v = get_property(d.score, o.id, p);
                REQUIRE(v.has_value());
                auto set = make_set(d.score, o.id, p, *v);
                REQUIRE(set.has_value());
                exact_inverse(d.score, *set);
            }
        }
    });
    CHECK(kinds == (std::uint64_t{1} << (jubelle_object_kind_count - layout_object_kind_count)) - 1);
    const std::string text = dump(d.score);
    CHECK(text.find("link_group.categories") != std::string::npos);
    CHECK(text.find("[score.stem_exports]") != std::string::npos);
    CHECK(Score::from_parts(d.score.to_parts().value()).value() == d.score);
}
