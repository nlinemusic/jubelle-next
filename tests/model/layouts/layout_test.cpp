// Tests of layouts (SPEC-001 section 5.13, T-M01-06f): layout kinds and their
// invariants, page setup, breaks, locks, ranges, width factors, spacers,
// staff and system visibility, element overrides by element and derived key,
// frames, page templates, the resolution order, the deletion policies and
// the bar-deletion rules; and the text-style and convention references of
// attachments (R-073, R-078).
#include "layout_support.h"

#include <catch2/catch_test_macros.hpp>
#include <map>

using namespace jm_test;

namespace {

bool has_mark(const Score& s, Id layout, const LayoutMarkContent& c) {
    for (Id m : s.children(layout, Slot::layout_marks)) {
        if (std::get<LayoutMarkData>(s.find(m)->data).content == c) {
            return true;
        }
    }
    return false;
}

std::size_t mark_count(const Score& s, Id layout) {
    return s.children(layout, Slot::layout_marks).size();
}

ChordSymbol c_major() {
    ChordSymbol c;
    c.harmony.root = ChordStep{Letter::C, rat(0)};
    return c;
}

} // namespace

TEST_CASE("SPEC-001-R-112 SPEC-001-INV-042 one full-score layout, one part layout per player, "
          "custom layouts; players shown are score players without duplicates",
          "[model][layout][invariant]") {
    LayoutFixture fx;
    LayoutDoc& d = fx.d;
    CHECK(d.layout_data(fx.full).kind == LayoutKind::full_score);
    CHECK(d.layout_data(fx.flute_part).players == std::vector<Id>{fx.flute});
    CHECK(d.score.children(Id(), Slot::score_layouts).size() == 3);
    // Defaults: concert pitch off, all flows shown, no system-item players.
    CHECK_FALSE(d.layout_data(fx.flute_part).concert_pitch);
    CHECK(d.layout_data(fx.full).hidden_flows.empty());
    CHECK(d.layout_data(fx.full).page_setup == PageSetup{});
    // A combined part is a custom layout with two players.
    const Id combined = d.layout(LayoutKind::custom, {fx.flute, fx.piano}, "Flute and Piano");
    CHECK(valid_document(d.score));
    {
        LayoutDoc w(d.score);
        w.layout(LayoutKind::full_score, {fx.flute}, "Second score");
        CHECK(violates_all(w.score, "SPEC-001-INV-042"));
    }
    {
        LayoutDoc w(d.score);
        w.layout(LayoutKind::part, {fx.flute}, "Flute again");
        CHECK(violates_all(w.score, "SPEC-001-INV-042"));
    }
    {
        LayoutDoc w(d.score);
        w.set(combined, Property::layout_players, std::vector<Id>{fx.flute, fx.flute});
        CHECK(violates_all(w.score, "SPEC-001-INV-042"));
    }
    {
        LayoutDoc w(d.score);
        w.set(fx.flute_part, Property::layout_players, std::vector<Id>{fx.flute, fx.piano});
        CHECK(violates_all(w.score, "SPEC-001-INV-042"));
    }
    {
        // A reference to something that is not a player.
        LayoutDoc w(d.score);
        w.set(combined, Property::layout_players, std::vector<Id>{fx.flow});
        CHECK(violates_all(w.score, "SPEC-001-INV-003"));
    }
    // The presence part: validate_document only [confirm].
    {
        LayoutDoc w(d.score);
        w.apply_plan(plan_delete(w.score, fx.piano_part).value());
        CHECK(valid_all(w.score));
        CHECK(violates_document(w.score, "SPEC-001-INV-042"));
        CHECK(invariant_of(validate_document(w.score).error()) == "SPEC-001-INV-042");
    }
    {
        LayoutDoc w(d.score);
        w.apply_plan(plan_delete(w.score, fx.full).value());
        CHECK(violates_document(w.score, "SPEC-001-INV-042"));
    }
    {
        // The full score shows every player (R-112) [confirm].
        LayoutDoc w(d.score);
        w.set(fx.full, Property::layout_players, std::vector<Id>{fx.piano});
        CHECK(valid_all(w.score));
        CHECK(violates_document(w.score, "SPEC-001-R-112"));
    }
    const auto labels = layout_presence_invariants();
    CHECK(labels.size() == 2);
    CHECK(flow_start_invariants().size() == 2);
}

TEST_CASE("SPEC-001-R-112 SPEC-001-R-161 a part layout is removed with its player; other "
          "layouts no longer show the player",
          "[model][layout][policy]") {
    LayoutFixture fx;
    LayoutDoc& d = fx.d;
    const Id combined = d.layout(LayoutKind::custom, {fx.piano, fx.flute}, "Combined");
    d.set(combined, Property::layout_system_item_players, std::vector<Id>{fx.flute});
    d.set(combined, Property::layout_hidden_flows, std::vector<Id>{fx.flow});
    REQUIRE(valid_document(d.score));
    // A flow is deleted: the flow sets lose it (nullify).
    {
        LayoutDoc w(d.score);
        w.apply_plan(plan_delete(w.score, fx.flow).value());
        CHECK(w.layout_data(combined).hidden_flows.empty());
    }
    LayoutDoc w(d.score);
    w.apply_plan(plan_delete(w.score, fx.flute).value());
    CHECK(w.score.find(fx.flute_part) == nullptr); // layout_part_player: cascade
    CHECK(w.layout_data(fx.full).players == std::vector<Id>{fx.piano}); // nullify
    CHECK(w.layout_data(combined).players == std::vector<Id>{fx.piano});
    CHECK(w.layout_data(combined).system_item_players.empty());
    CHECK(valid_document(w.score));
    CHECK(ref_field_info(RefField::layout_part_player).on_delete == DeletePolicy::cascade);
    CHECK(ref_field_info(RefField::layout_players).on_delete == DeletePolicy::nullify);
    // System-item players are players shown by the layout [confirm].
    LayoutDoc v(d.score);
    v.set(fx.flute_part, Property::layout_system_item_players, std::vector<Id>{fx.piano});
    CHECK(violates_all(v.score, "SPEC-001-R-112"));
}

TEST_CASE("SPEC-001-R-112 page setup: named page classes with their exact sizes, custom sizes, "
          "orientation, margins, staff size, two-sided flag",
          "[model][layout]") {
    LayoutFixture fx;
    LayoutDoc& d = fx.d;
    // SPEC-035-R-10 sizes in micrometres.
    CHECK(page_class_size(PageClass::letter).width == 215'900);
    CHECK(page_class_size(PageClass::nine_by_twelve).height == 304'800);
    CHECK(page_class_size(PageClass::tabloid).height == 431'800);
    CHECK(page_class_size(PageClass::a3).width == 297'000);
    CHECK(page_class_size(PageClass::b4).height == 353'000);
    PageSetup p;
    p.page_class = PageClass::tabloid;
    p.orientation = Orientation::landscape;
    p.width = 431'800;
    p.height = 279'400;
    p.two_sided = true;
    p.even.inner = 20'000;
    p.staff_height = 5'500;
    d.set(fx.full, Property::layout_page_setup, p);
    CHECK(valid_document(d.score));
    CHECK(d.layout_data(fx.full).page_setup.even.inner == 20'000);
    PageSetup wrong = p;
    wrong.orientation = Orientation::portrait; // size no longer matches the class
    CHECK(set_error(d.score, fx.full, Property::layout_page_setup, wrong) ==
          ErrorCode::model_precondition);
    PageSetup custom;
    custom.page_class = PageClass::custom;
    custom.width = 50'000;
    custom.height = 1'189'000;
    d.set(fx.flute_part, Property::layout_page_setup, custom);
    custom.width = 49'999;
    CHECK(set_error(d.score, fx.flute_part, Property::layout_page_setup, custom) ==
          ErrorCode::model_precondition);
    PageSetup margins;
    margins.odd.top = 60'001;
    CHECK(set_error(d.score, fx.flute_part, Property::layout_page_setup, margins) ==
          ErrorCode::model_precondition);
    PageSetup staff;
    staff.staff_height = 1'999;
    CHECK(set_error(d.score, fx.flute_part, Property::layout_page_setup, staff) ==
          ErrorCode::model_precondition);
    // Layout-held settings (SPEC-030-R-47).
    d.set(fx.flute_part, Property::layout_multibar_rests, true);
    d.set(fx.flute_part, Property::layout_bar_numbers, BarNumberShow::every_bar);
    d.set(fx.flute_part, Property::layout_instrument_names,
          InstrumentNameSettings{InstrumentNameKind::none, InstrumentNameKind::none});
    d.set(fx.flute_part, Property::layout_concert_pitch, true);
    CHECK(valid_document(d.score));
    CHECK(set_error(d.score, fx.flute_part, Property::layout_name, std::string()) ==
          ErrorCode::model_precondition);
    // Flow sets are sorted without duplicates.
    CHECK(set_error(d.score, fx.full, Property::layout_hidden_flows,
                    std::vector<Id>{fx.flow, fx.flow}) == ErrorCode::model_precondition);
    d.set(fx.full, Property::layout_new_page_flows, std::vector<Id>{fx.flow});
    CHECK(valid_document(d.score));
}

TEST_CASE("SPEC-001-R-113 SPEC-001-R-114 layouts own only layout data and layout-only text, "
          "stored in that layout",
          "[model][layout]") {
    LayoutFixture fx;
    LayoutDoc& d = fx.d;
    for (Slot slot : slots_of(ObjectKind::layout)) {
        const ObjectKind child = slot_child_kind(slot);
        CHECK(static_cast<std::size_t>(child) >= static_cast<std::size_t>(ObjectKind::layout));
        CHECK(slot_owner_kind(slot) == ObjectKind::layout);
    }
    CHECK(slots_of(ObjectKind::frame).size() == 1);
    CHECK(slot_child_kind(Slot::frame_items) == ObjectKind::frame_item);
    // An event or an attachment cannot be created in a layout.
    EventData e;
    CHECK(create_error(d, fx.full, Slot::layout_marks, e) == ErrorCode::model_precondition);
    CHECK(create_error(d, fx.full, Slot::layout_frames, att(Text{TextKind::staff_text, {run("x")}, {}})) ==
          ErrorCode::model_precondition);
    // A layout-specific record changes only its layout.
    const std::string before = dump(d.score);
    const Id brk = d.mark(fx.flute_part, LayoutBreak{fx.bar(1), BreakKind::system_break});
    CHECK(d.score.find(brk)->parent == fx.flute_part);
    CHECK(d.score.children(fx.full, Slot::layout_marks).empty());
    CHECK(dump(d.score) != before);
}

TEST_CASE("SPEC-001-R-115 presentation properties resolve highest level first and expose the "
          "winning level",
          "[model][layout]") {
    PresentationLevels<std::int64_t> levels;
    levels.built_in = 6;
    CHECK(resolve_presentation(levels) == Resolved<std::int64_t>{6, PresentationLevel::built_in});
    levels.score_style = 5;
    CHECK(resolve_presentation(levels).level == PresentationLevel::score_style);
    levels.engraving_rule = 4;
    CHECK(resolve_presentation(levels).level == PresentationLevel::engraving_rule);
    levels.layout_style = 3; // Q-21: the layout style override ranks above rules
    CHECK(resolve_presentation(levels) == Resolved<std::int64_t>{3, PresentationLevel::layout_style});
    levels.element_value = 2;
    CHECK(resolve_presentation(levels).level == PresentationLevel::element_value);
    levels.element_override = 1;
    CHECK(resolve_presentation(levels) ==
          Resolved<std::int64_t>{1, PresentationLevel::element_override});

    LayoutFixture fx;
    LayoutDoc& d = fx.d;
    const Id dyn = d.staff_attach(fx.flow, fx.flute_staff, fx.at(1), Dynamic{});
    PresentationLevels<OverridePlacement> outer;
    outer.built_in = OverridePlacement::below;
    auto r = resolve_placement(d.score, fx.flute_part, dyn, outer);
    REQUIRE(r.has_value());
    CHECK(*r == Resolved<OverridePlacement>{OverridePlacement::below, PresentationLevel::built_in});
    outer.layout_style = OverridePlacement::above;
    CHECK(resolve_placement(d.score, fx.flute_part, dyn, outer)->level ==
          PresentationLevel::layout_style);
    // Level 2: the element's own placement (`automatic` is "not set").
    d.set(dyn, Property::attachment_placement, Placement::below);
    CHECK(*resolve_placement(d.score, fx.flute_part, dyn, outer) ==
          Resolved<OverridePlacement>{OverridePlacement::below, PresentationLevel::element_value});
    // Level 1: the element override in this layout only.
    OverrideValues v;
    v.placement = OverridePlacement::above;
    d.element_override(fx.flute_part, OverrideTarget{dyn, {}, 0}, v);
    CHECK(*resolve_placement(d.score, fx.flute_part, dyn, outer) ==
          Resolved<OverridePlacement>{OverridePlacement::above, PresentationLevel::element_override});
    CHECK(resolve_placement(d.score, fx.full, dyn, outer)->level == PresentationLevel::element_value);
    CHECK_FALSE(resolve_placement(d.score, fx.full, fx.flow, outer).has_value());
}

TEST_CASE("SPEC-001-R-116 SPEC-001-INV-043 breaks after a bar with kind and origin; at most one "
          "of each kind per layout and bar",
          "[model][layout][invariant]") {
    LayoutFixture fx;
    LayoutDoc& d = fx.d;
    const Id sys = d.mark(fx.full, LayoutBreak{fx.bar(0), BreakKind::system_break, BreakOrigin::user});
    d.mark(fx.full, LayoutBreak{fx.bar(0), BreakKind::page_break, BreakOrigin::page_turn_tool});
    d.mark(fx.full, LayoutBreak{fx.bar(1), BreakKind::frame_break, BreakOrigin::apply_part_layout});
    d.mark(fx.full, LayoutBreak{fx.bar(2), BreakKind::no_break, BreakOrigin::import});
    // The same bar and kind in another layout is fine.
    d.mark(fx.flute_part, LayoutBreak{fx.bar(0), BreakKind::system_break});
    CHECK(valid_document(d.score));
    // Converting a tool break to a user break changes only its origin.
    d.set(sys, Property::layout_mark_content,
          LayoutMarkContent(LayoutBreak{fx.bar(0), BreakKind::system_break, BreakOrigin::import}));
    CHECK(valid_document(d.score));
    LayoutDoc w(d.score);
    w.mark(fx.full, LayoutBreak{fx.bar(0), BreakKind::system_break, BreakOrigin::user});
    CHECK(violates_all(w.score, "SPEC-001-INV-043"));
    // A break refers to a bar.
    LayoutDoc x(d.score);
    x.mark(fx.full, LayoutBreak{fx.flow, BreakKind::page_break});
    CHECK(violates_all(x.score, "SPEC-001-INV-003"));
    LayoutBreak bad{fx.bar(3), static_cast<BreakKind>(9)};
    CHECK(create_error(d, fx.full, Slot::layout_marks, LayoutMarkData{bad}) ==
          ErrorCode::model_precondition);
}

TEST_CASE("SPEC-001-R-117 SPEC-001-INV-052 system locks, keep-together ranges, bars-per-system "
          "ranges and width factors",
          "[model][layout][invariant]") {
    LayoutFixture fx;
    LayoutDoc& d = fx.d;
    d.mark(fx.full, SystemLock{fx.bar(0), fx.bar(1)});
    d.mark(fx.full, KeepTogether{fx.bar(1), fx.bar(2)});
    d.mark(fx.full, BarsPerSystem{fx.bar(0), fx.bar(1), 2, 4});
    d.mark(fx.full, BarsPerSystem{fx.bar(2), fx.bar(3), 0, 8});
    d.mark(fx.full, WidthFactor{fx.bar(1), 1500});
    d.mark(fx.full, KeepTogether{fx.bar(3), fx.bar(3)});
    CHECK(valid_document(d.score));
    auto broken = [&](LayoutMarkContent c, std::string_view inv) {
        LayoutDoc w(d.score);
        w.mark(fx.full, std::move(c));
        CHECK(violates_all(w.score, inv));
    };
    broken(SystemLock{fx.bar(2), fx.bar(1)}, "SPEC-001-R-117");
    broken(KeepTogether{fx.bar(3), fx.bar(0)}, "SPEC-001-INV-052");
    broken(BarsPerSystem{fx.bar(1), fx.bar(2), 1, 1}, "SPEC-001-INV-052"); // overlaps
    broken(BarsPerSystem{fx.bar(3), fx.bar(3), 5, 4}, "SPEC-001-INV-052"); // min > max
    broken(BarsPerSystem{fx.bar(3), fx.bar(3), 0, 65}, "SPEC-001-INV-052");
    broken(BarsPerSystem{fx.bar(3), fx.bar(3), -1, 0}, "SPEC-001-INV-052");
    broken(WidthFactor{fx.bar(1), 2000}, "SPEC-001-INV-052"); // second at one bar
    broken(WidthFactor{fx.bar(2), 1000}, "SPEC-001-INV-052"); // never exactly 1000
    broken(WidthFactor{fx.bar(2), 99}, "SPEC-001-INV-052");
    broken(WidthFactor{fx.bar(2), 10'001}, "SPEC-001-INV-052");
    // A range across two flows.
    {
        LayoutDoc w(d.score);
        const Id other = w.flow({fx.flute, fx.piano}, 2);
        w.mark(fx.full, KeepTogether{fx.bar(0), w.bar(other, 1)});
        CHECK(violates_all(w.score, "SPEC-001-INV-052"));
    }
    // Ranges of different layouts do not conflict.
    d.mark(fx.flute_part, BarsPerSystem{fx.bar(0), fx.bar(3), 4, 4});
    CHECK(valid_document(d.score));
}

TEST_CASE("SPEC-001-R-117 storing a bars-per-system range clips, splits or deletes older ranges; "
          "a width factor of exactly 1000 is removed",
          "[model][layout]") {
    LayoutFixture fx;
    LayoutDoc& d = fx.d;
    d.apply_plan(plan_insert_bars(d.score, fx.flow, 4, 4, rat(1)).value()); // eight bars
    REQUIRE(valid_document(d.score));
    // One range over bars 0-7.
    d.apply_plan(plan_set_bars_per_system(d.score, fx.full, fx.bar(0), fx.bar(7), 4, 4).value());
    CHECK(has_mark(d.score, fx.full, BarsPerSystem{fx.bar(0), fx.bar(7), 4, 4}));
    // "Measures per system 2" over bars 2-3 splits it (OD-913).
    d.apply_plan(plan_set_bars_per_system(d.score, fx.full, fx.bar(2), fx.bar(3), 2, 2).value());
    CHECK(mark_count(d.score, fx.full) == 3);
    CHECK(has_mark(d.score, fx.full, BarsPerSystem{fx.bar(0), fx.bar(1), 4, 4}));
    CHECK(has_mark(d.score, fx.full, BarsPerSystem{fx.bar(2), fx.bar(3), 2, 2}));
    CHECK(has_mark(d.score, fx.full, BarsPerSystem{fx.bar(4), fx.bar(7), 4, 4}));
    CHECK(valid_document(d.score));
    // A range over bars 1-5 clips the outer ones and deletes the one inside.
    d.apply_plan(plan_set_bars_per_system(d.score, fx.full, fx.bar(1), fx.bar(5), 0, 6).value());
    CHECK(mark_count(d.score, fx.full) == 3);
    CHECK(has_mark(d.score, fx.full, BarsPerSystem{fx.bar(0), fx.bar(0), 4, 4}));
    CHECK(has_mark(d.score, fx.full, BarsPerSystem{fx.bar(1), fx.bar(5), 0, 6}));
    CHECK(has_mark(d.score, fx.full, BarsPerSystem{fx.bar(6), fx.bar(7), 4, 4}));
    CHECK(valid_document(d.score));
    // The plan is undoable as primitives with exact inverses.
    const Score before = d.score;
    const auto plan = plan_set_bars_per_system(d.score, fx.full, fx.bar(0), fx.bar(7), 1, 1).value();
    Score after = applied(d.score, plan);
    for (auto it = plan.rbegin(); it != plan.rend(); ++it) {
        auto inv = inverse(*it);
        REQUIRE(inv.has_value());
        if (inv->has_value()) {
            after = applied(after, {**inv});
        }
    }
    CHECK(canonically_equal(after, before, CompareAllocator::no, CompareSaveStamps::yes));
    CHECK_FALSE(plan_set_bars_per_system(d.score, fx.full, fx.bar(3), fx.bar(2), 1, 1).has_value());
    CHECK_FALSE(plan_set_bars_per_system(d.score, fx.full, fx.bar(0), fx.bar(1), 3, 2).has_value());
    CHECK_FALSE(plan_set_bars_per_system(d.score, fx.flow, fx.bar(0), fx.bar(1), 1, 1).has_value());

    // Width factors.
    d.apply_plan(plan_set_width_factor(d.score, fx.full, fx.bar(2), 1250).value());
    CHECK(has_mark(d.score, fx.full, WidthFactor{fx.bar(2), 1250}));
    const std::size_t n = mark_count(d.score, fx.full);
    d.apply_plan(plan_set_width_factor(d.score, fx.full, fx.bar(2), 800).value());
    CHECK(mark_count(d.score, fx.full) == n);
    CHECK(has_mark(d.score, fx.full, WidthFactor{fx.bar(2), 800}));
    d.apply_plan(plan_set_width_factor(d.score, fx.full, fx.bar(2), 1000).value()); // Reset
    CHECK(mark_count(d.score, fx.full) == n - 1);
    CHECK(plan_set_width_factor(d.score, fx.full, fx.bar(2), 1000)->empty());
    CHECK_FALSE(plan_set_width_factor(d.score, fx.full, fx.bar(2), 99).has_value());
    CHECK(valid_document(d.score));
}

TEST_CASE("SPEC-001-R-118 staff spacers: bar, staff, kind and distance",
          "[model][layout]") {
    LayoutFixture fx;
    LayoutDoc& d = fx.d;
    d.mark(fx.full, StaffSpacer{fx.bar(1), fx.upper, SpacerKind::above, rat(3, 2)});
    d.mark(fx.full, StaffSpacer{fx.bar(1), fx.lower, SpacerKind::fixed, rat(0)});
    d.mark(fx.full, StaffSpacer{fx.bar(2), fx.flute_staff, SpacerKind::below, rat(4)});
    CHECK(valid_document(d.score));
    CHECK(create_error(d, fx.full, Slot::layout_marks,
                       LayoutMarkData{StaffSpacer{fx.bar(1), fx.upper, SpacerKind::above, rat(-1)}}) ==
          ErrorCode::model_precondition);
    // The staff must belong to a player of the bar's flow.
    LayoutDoc w(d.score);
    const Id horn = w.add_player("Horn");
    const Id horn_staff = w.first_staff(w.first_instrument(horn));
    w.mark(fx.full, StaffSpacer{fx.bar(1), horn_staff, SpacerKind::above, rat(1)});
    CHECK(violates_all(w.score, "SPEC-001-R-118"));
    // Deleting the staff deletes its spacers (cascade) [confirm].
    LayoutDoc x(d.score);
    x.apply_plan(plan_delete(x.score, fx.lower).value());
    CHECK(mark_count(x.score, fx.full) == 2);
    CHECK(valid_document(x.score));
}

TEST_CASE("SPEC-001-R-120 SPEC-001-INV-052 staff overrides, staff visibility ranges and system "
          "visibility overrides; effective visibility resolves narrowest first",
          "[model][layout][invariant]") {
    LayoutFixture fx;
    LayoutDoc& d = fx.d;
    StaffOverrideValues v;
    v.visibility = StaffVisibilitySetting::hide_when_empty;
    v.size_factor = rat(3, 4);
    v.line_count = 1;
    v.name = std::string("Pno.");
    v.bracket = BracketHint::brace;
    v.distance_to_next = rat(6);
    const Id so = d.staff_override(fx.full, fx.lower, v);
    CHECK(valid_document(d.score));
    CHECK(create_error(d, fx.full, Slot::layout_staff_overrides, StaffOverrideData{fx.upper, {}}) ==
          ErrorCode::model_precondition); // nothing overridden
    StaffOverrideValues bad_lines;
    bad_lines.line_count = 6;
    CHECK(set_error(d.score, so, Property::staff_override_values, bad_lines) ==
          ErrorCode::model_precondition);
    {
        LayoutDoc w(d.score);
        StaffOverrideValues hide;
        hide.visibility = StaffVisibilitySetting::hidden_always;
        w.staff_override(fx.full, fx.lower, hide);
        CHECK(violates_all(w.score, "SPEC-001-R-120"));
    }
    // Effective visibility of the lower piano staff in a system of bars 1-2.
    auto eff = [&](const Score& s, bool empty, bool hide_empty) {
        auto r = effective_staff_visibility(s, fx.full, fx.lower, fx.bar(1), fx.bar(2), empty, hide_empty);
        REQUIRE(r.has_value());
        return *r;
    };
    // (3) the staff override: hide when empty.
    CHECK(eff(d.score, true, false) == StaffVisibility{false, VisibilityLevel::staff_override});
    CHECK(eff(d.score, false, false) == StaffVisibility{true, VisibilityLevel::staff_override});
    // (4) without a staff override, the layout's hide-empty setting.
    CHECK(eff(fx.d.score, false, true).level == VisibilityLevel::staff_override);
    {
        auto r = effective_staff_visibility(d.score, fx.full, fx.upper, fx.bar(1), fx.bar(2), true, true);
        CHECK(*r == StaffVisibility{false, VisibilityLevel::layout_style});
        r = effective_staff_visibility(d.score, fx.full, fx.upper, fx.bar(1), fx.bar(2), true, false);
        CHECK(*r == StaffVisibility{true, VisibilityLevel::layout_style});
    }
    // (2) a staff visibility range hides only systems wholly inside it.
    const Id range = d.mark(fx.full, StaffVisibilityRange{fx.lower, fx.bar(0), fx.bar(2)});
    CHECK(eff(d.score, false, false) == StaffVisibility{false, VisibilityLevel::visibility_range});
    d.set(range, Property::layout_mark_content,
          LayoutMarkContent(StaffVisibilityRange{fx.lower, fx.bar(0), fx.bar(1)}));
    CHECK(eff(d.score, false, false).level == VisibilityLevel::staff_override); // partly covered
    d.set(range, Property::layout_mark_content,
          LayoutMarkContent(StaffVisibilityRange{fx.lower, fx.bar(0), fx.bar(3)}));
    // (1) a system visibility override ranks above the range; the latest bar wins.
    d.mark(fx.full, SystemVisibilityOverride{fx.lower, fx.bar(1), SystemVisibility::shown});
    CHECK(eff(d.score, false, false) == StaffVisibility{true, VisibilityLevel::system_override});
    d.mark(fx.full, SystemVisibilityOverride{fx.lower, fx.bar(2), SystemVisibility::hidden});
    CHECK(eff(d.score, false, false) == StaffVisibility{false, VisibilityLevel::system_override});
    CHECK(valid_document(d.score));
    // At most one system visibility override per (staff, bar).
    {
        LayoutDoc w(d.score);
        w.mark(fx.full, SystemVisibilityOverride{fx.lower, fx.bar(2), SystemVisibility::shown});
        CHECK(violates_all(w.score, "SPEC-001-INV-052"));
    }
    {
        LayoutDoc w(d.score);
        w.mark(fx.full, StaffVisibilityRange{fx.lower, fx.bar(3), fx.bar(2)});
        CHECK(violates_all(w.score, "SPEC-001-INV-052"));
    }
    CHECK_FALSE(effective_staff_visibility(d.score, fx.full, fx.lower, fx.bar(2), fx.bar(1), false,
                                           false)
                    .has_value());
    // Deleting the staff deletes its override, ranges and system overrides
    // (cascade).
    LayoutDoc x(d.score);
    x.apply_plan(plan_delete(x.score, fx.lower).value());
    CHECK(x.score.find(so) == nullptr);
    CHECK(mark_count(x.score, fx.full) == 0);
    CHECK(valid_document(x.score));
}

TEST_CASE("SPEC-001-R-121 SPEC-001-R-122 SPEC-001-R-213 element overrides by element ID or "
          "derived key; reset removes the record; overrides go with their element",
          "[model][layout][policy]") {
    LayoutFixture fx;
    LayoutDoc& d = fx.d;
    const auto events = d.fill(fx.flow, fx.flute_staff, fx.bar(1),
                               {chord(nv(half), {pitch(Letter::C, 0, 5)}),
                                chord(nv(half), {pitch(Letter::D, 0, 5)})});
    const Id note = d.notes(events[0]).front();
    OverrideValues v = offset_override(1, -2);
    v.keep_position = true;
    v.auto_place = false;
    v.visible = false;
    v.placement = OverridePlacement::below;
    v.curve = {SpaceOffset{rat(1, 2), rat(1)}};
    v.beam_slope = SpaceOffset{rat(0), rat(1, 2)};
    v.stem_length = rat(4);
    v.alignment = TextAlignment::centre;
    const Id on_note = d.element_override(fx.flute_part, OverrideTarget{note, {}, 0}, v);
    // Derived items: the beam of the group starting at an event, the bar
    // number at a bar (any kind of source).
    const Id beam = d.element_override(fx.flute_part, OverrideTarget{events[0], "beam", 0},
                                       offset_override(0, 1));
    d.element_override(fx.full, OverrideTarget{fx.bar(2), "barNumber", 0}, offset_override(0, 2));
    CHECK(valid_document(d.score));
    CHECK(find_element_override(d.score, fx.flute_part, OverrideTarget{note, {}, 0}) == on_note);
    CHECK(find_element_override(d.score, fx.full, OverrideTarget{note, {}, 0}) == Id());
    CHECK(ref_target_accepts(RefField::override_element, ObjectKind::bar));
    CHECK_FALSE(ref_target_accepts(RefField::mark_bar, ObjectKind::event));
    // One override per target and layout.
    {
        LayoutDoc w(d.score);
        w.element_override(fx.flute_part, OverrideTarget{events[0], "beam", 0}, offset_override(2, 2));
        CHECK(violates_all(w.score, "SPEC-001-R-121"));
    }
    // A record with nothing set is not stored; reset is removal (R-122).
    CHECK(create_error(d, fx.full, Slot::layout_element_overrides,
                       ElementOverrideData{OverrideTarget{note, {}, 0}, OverrideValues{}}) ==
          ErrorCode::model_precondition);
    CHECK(set_error(d.score, beam, Property::element_override_values, OverrideValues{}) ==
          ErrorCode::model_precondition);
    // Roles: registry names; an ordinal only with a role.
    CHECK(set_error(d.score, beam, Property::element_override_target,
                    OverrideTarget{events[0], "Beam level", 0}) == ErrorCode::model_precondition);
    CHECK(set_error(d.score, beam, Property::element_override_target,
                    OverrideTarget{events[0], {}, 1}) == ErrorCode::model_precondition);
    {
        LayoutDoc w(d.score);
        w.apply_plan(plan_delete(w.score, beam).value());
        CHECK(find_element_override(w.score, fx.flute_part, OverrideTarget{events[0], "beam", 0}) ==
              Id());
        CHECK(valid_document(w.score));
    }
    // An edit that deletes the note deletes its override (ReplaceItems).
    {
        LayoutDoc w(d.score);
        const Id voice = w.score.find(events[0])->parent;
        auto subs = std::vector<Subtree>{w.make(voice, Slot::voice_items, rest(nv(whole)))};
        w.apply_plan(plan_replace_items(w.score, voice, subs).value());
        CHECK(w.score.find(on_note) == nullptr);
        CHECK(w.score.find(beam) == nullptr);
        CHECK(valid_document(w.score));
    }
    // Deleting the bar deletes the derived bar-number override.
    {
        LayoutDoc w(d.score);
        const Id cut[] = {fx.bar(2)};
        w.apply_plan(plan_delete_bars(w.score, fx.flow, cut).value());
        CHECK(w.score.children(fx.full, Slot::layout_element_overrides).empty());
        CHECK(valid_document(w.score));
    }
}

TEST_CASE("SPEC-001-R-123 multi-bar-rest breaks are stored per layout, one per bar; multi-bar "
          "rests are derived",
          "[model][layout]") {
    LayoutFixture fx;
    LayoutDoc& d = fx.d;
    d.mark(fx.flute_part, MultiBarRestBreak{fx.bar(2)});
    d.mark(fx.piano_part, MultiBarRestBreak{fx.bar(2)});
    CHECK(valid_document(d.score));
    LayoutDoc w(d.score);
    w.mark(fx.flute_part, MultiBarRestBreak{fx.bar(2)});
    CHECK(violates_all(w.score, "SPEC-001-R-123"));
}

TEST_CASE("SPEC-001-R-124 frames: kinds, placement, auto or fixed size, owned items; separate "
          "title frames per layout",
          "[model][layout]") {
    LayoutFixture fx;
    LayoutDoc& d = fx.d;
    FrameData title = text_frame(FramePosition::flow_start, Id(), fx.flow);
    title.kind = FrameKind::title; // height auto
    const Id score_title = d.frame(fx.full, title);
    const Id part_title = d.frame(fx.flute_part, title);
    FrameData spacer;
    spacer.kind = FrameKind::horizontal_spacer;
    spacer.placement = FramePlacement{FramePosition::before_bar, fx.bar(2), Id()};
    spacer.size.width = 20'000;
    d.frame(fx.full, spacer);
    FrameData image = text_frame(FramePosition::after_flow_end, Id(), fx.flow);
    image.kind = FrameKind::image;
    image.size.height = 50'000;
    const Id image_frame = d.frame(fx.full, image);
    TextRun page;
    page.kind = RunKind::field;
    page.value = "title";
    d.frame_item(score_title, FrameItemData{FrameText{{page}}, FrameItemPlacement{}});
    d.frame_item(image_frame, FrameItemData{FrameImage{"logo"},
                                            FrameItemPlacement{HorizontalAlign::right,
                                                               VerticalAlign::bottom, 1000, -500}});
    CHECK(valid_document(d.score));
    CHECK(score_title != part_title);
    CHECK(d.score.children(part_title, Slot::frame_items).empty());
    // Values.
    FrameData bad = spacer;
    bad.size.width.reset();
    CHECK(create_error(d, fx.full, Slot::layout_frames, bad) == ErrorCode::model_precondition);
    bad = title;
    bad.placement.bar = fx.bar(1); // a flow placement names no bar
    CHECK(create_error(d, fx.full, Slot::layout_frames, bad) == ErrorCode::model_precondition);
    bad = image;
    bad.size.height = 0;
    CHECK(create_error(d, fx.full, Slot::layout_frames, bad) == ErrorCode::model_precondition);
    CHECK(create_error(d, image_frame, Slot::frame_items,
                       FrameItemData{FrameImage{""}, FrameItemPlacement{}}) ==
          ErrorCode::model_precondition);
    CHECK(create_error(d, image_frame, Slot::frame_items,
                       FrameItemData{FrameText{{}}, FrameItemPlacement{}}) ==
          ErrorCode::model_precondition);
    // Wrong reference kinds.
    {
        LayoutDoc w(d.score);
        w.frame(fx.full, text_frame(FramePosition::before_bar, fx.flow, Id()));
        CHECK(violates_all(w.score, "SPEC-001-INV-003"));
    }
    // A frame goes with its flow (cascade) [confirm].
    LayoutDoc x(d.score);
    x.apply_plan(plan_delete(x.score, fx.flow).value());
    CHECK(x.score.find(score_title) == nullptr);
    CHECK(x.score.find(image_frame) == nullptr);
}

TEST_CASE("SPEC-001-R-125 SPEC-001-R-073 page templates of rich text with tokens and text "
          "styles; a style in use cannot be deleted",
          "[model][layout][policy]") {
    LayoutFixture fx;
    LayoutDoc& d = fx.d;
    TextStyleData style;
    style.name = "Header";
    const Id header_style = d.add(Id(), Slot::score_text_styles, style);
    TextRun number;
    number.kind = RunKind::field;
    number.value = "page";
    number.style = header_style;
    PageTemplates t;
    t.odd.header_right = {number};
    t.even.header_left = {number};
    t.first.footer_centre = {run("Copyright"), number};
    d.set(fx.full, Property::layout_page_templates, t);
    CHECK(valid_document(d.score));
    CHECK(d.layout_data(fx.full).page_templates.odd.header_right.front().value == "page");
    // R-161: a text style in use cannot be deleted (forbid).
    auto del = plan_delete(d.score, header_style);
    REQUIRE_FALSE(del.has_value());
    CHECK(del.error().code() == ErrorCode::model_referenced);
    // A run style that is not a text style is INV-003.
    LayoutDoc w(d.score);
    number.style = fx.flow;
    t.odd.header_right = {number};
    w.set(fx.full, Property::layout_page_templates, t);
    CHECK(violates_all(w.score, "SPEC-001-INV-003"));
    // Run values are checked as in attachments.
    TextRun bad;
    bad.value = "";
    t.odd.header_right = {bad};
    CHECK(set_error(d.score, fx.full, Property::layout_page_templates, t) ==
          ErrorCode::model_precondition);
}

TEST_CASE("SPEC-001-R-073 SPEC-001-R-078 SPEC-001-R-164 text runs refer to text styles and chord "
          "symbols to conventions of the score library",
          "[model][layout][policy]") {
    LayoutFixture fx;
    LayoutDoc& d = fx.d;
    TextStyleData style;
    style.name = "Expression";
    const Id st = d.add(Id(), Slot::score_text_styles, style);
    ChordConventionData conv;
    conv.name = "Jazz";
    const Id cv = d.add(Id(), Slot::score_chord_conventions, conv);
    TextRun r = run("dolce");
    r.style = st;
    const Id text = d.staff_attach(fx.flow, fx.flute_staff, fx.at(0), Text{TextKind::expression, {r}, {}});
    LyricSyllable lyric;
    lyric.text = {r};
    const auto events = d.fill(fx.flow, fx.flute_staff, fx.bar(1),
                               {chord(nv(whole), {pitch(Letter::C, 0, 5)})});
    d.attach(events[0], lyric);
    PlayingTechnique pizz{"strings.pizzicato", "strings.bowing", {r}};
    d.staff_attach(fx.flow, fx.flute_staff, fx.at(2), pizz);
    ChordSymbol cs = c_major();
    cs.convention = cv;
    const Id chord_symbol = d.staff_attach(fx.flow, fx.flute_staff, fx.at(1), cs);
    CHECK(valid_document(d.score));
    std::size_t style_refs = 0;
    d.score.for_each_referrer(st, [&](Id, std::uint32_t n) { style_refs += n; });
    CHECK(style_refs == 3);
    CHECK(d.score.referrer_count(cv) == 1);
    // Library objects in use cannot be deleted (forbid) [confirm for conventions].
    CHECK(plan_delete(d.score, st).error().code() == ErrorCode::model_referenced);
    CHECK(plan_delete(d.score, cv).error().code() == ErrorCode::model_referenced);
    CHECK(ref_field_info(RefField::run_style).on_copy == CopyPolicy::keep);
    CHECK(ref_field_info(RefField::chord_convention).on_copy == CopyPolicy::keep);
    // Copy and paste keeps the references (keep, with the value check of
    // R-217).
    CHECK(d.score.find(text) != nullptr);
    const Id one[] = {chord_symbol};
    auto frag = copy_fragment(d.score, one);
    REQUIRE(frag.has_value());
    CHECK(frag->library.size() == 1);
    const Id tl = d.timeline(fx.flow, fx.flute_staff);
    auto pasted = paste_fragment(d.score, *frag,
                                 PasteTarget{tl, Slot::timeline_attachments,
                                             d.score.children(tl, Slot::timeline_attachments).size()},
                                 {});
    REQUIRE(pasted.has_value());
    REQUIRE(pasted->pasted_roots.size() == 1);
    const auto& copy = std::get<ChordSymbol>(
        std::get<AttachmentData>(pasted->score.find(pasted->pasted_roots[0])->data).content);
    CHECK(copy.convention == cv);
    // Once nothing refers to them, they can be deleted.
    LayoutDoc w(d.score);
    w.apply_plan(plan_delete(w.score, chord_symbol).value());
    CHECK(plan_delete(w.score, cv).has_value());
}

TEST_CASE("SPEC-001-R-119 SPEC-001-R-162 deleting bars moves breaks and frames, clips ranges, "
          "deletes width factors and system overrides of deleted bars",
          "[model][layout][policy]") {
    LayoutFixture fx;
    LayoutDoc& d = fx.d;
    d.apply_plan(plan_insert_bars(d.score, fx.flow, 4, 4, rat(1)).value()); // eight bars
    const Id b[] = {fx.bar(0), fx.bar(1), fx.bar(2), fx.bar(3),
                    fx.bar(4), fx.bar(5), fx.bar(6), fx.bar(7)};
    const Id moved = d.mark(fx.full, LayoutBreak{b[2], BreakKind::system_break});
    const Id clash = d.mark(fx.full, LayoutBreak{b[3], BreakKind::page_break});
    d.mark(fx.full, LayoutBreak{b[4], BreakKind::page_break}); // already at the destination
    const Id rest_break = d.mark(fx.full, MultiBarRestBreak{b[7]});
    const Id lock = d.mark(fx.full, SystemLock{b[1], b[3]});
    const Id inside = d.mark(fx.full, KeepTogether{b[2], b[3]});
    const Id bps = d.mark(fx.full, BarsPerSystem{b[2], b[6], 2, 2});
    const Id vis = d.mark(fx.full, StaffVisibilityRange{fx.upper, b[0], b[2]});
    const Id factor = d.mark(fx.full, WidthFactor{b[3], 1200});
    const Id sysvis = d.mark(fx.full, SystemVisibilityOverride{fx.upper, b[2], SystemVisibility::hidden});
    const Id spacer = d.mark(fx.full, StaffSpacer{b[3], fx.upper, SpacerKind::above, rat(1)});
    const Id frame = d.frame(fx.full, text_frame(FramePosition::before_bar, b[2], Id()));
    const Id last_frame = d.frame(fx.flute_part, text_frame(FramePosition::before_bar, b[7], Id()));
    REQUIRE(valid_document(d.score));
    // Delete bars 2-3 and bar 7.
    const Id cut[] = {b[2], b[3], b[7]};
    const auto plan = plan_delete_bars(d.score, fx.flow, cut).value();
    LayoutDoc w(applied(d.score, plan));
    CHECK(valid_document(w.score));
    CHECK(w.mark_of(moved) == LayoutMarkContent(LayoutBreak{b[4], BreakKind::system_break}));
    CHECK(w.score.find(clash) == nullptr); // a page break was already at bar 4
    CHECK(w.mark_of(rest_break) == LayoutMarkContent(MultiBarRestBreak{b[6]})); // end of flow
    CHECK(w.mark_of(lock) == LayoutMarkContent(SystemLock{b[1], b[1]}));
    CHECK(w.score.find(inside) == nullptr);
    CHECK(w.mark_of(bps) == LayoutMarkContent(BarsPerSystem{b[4], b[6], 2, 2}));
    CHECK(w.mark_of(vis) == LayoutMarkContent(StaffVisibilityRange{fx.upper, b[0], b[1]}));
    CHECK(w.score.find(factor) == nullptr);
    CHECK(w.score.find(sysvis) == nullptr);
    CHECK(w.score.find(spacer) == nullptr);
    CHECK(w.get<FrameData>(frame).placement ==
          FramePlacement{FramePosition::before_bar, b[4], Id()});
    CHECK(w.get<FrameData>(last_frame).placement ==
          FramePlacement{FramePosition::after_flow_end, Id(), fx.flow});
    // The plan inverts exactly.
    Score back = w.score;
    for (auto it = plan.rbegin(); it != plan.rend(); ++it) {
        auto inv = inverse(*it);
        REQUIRE(inv.has_value());
        if (inv->has_value()) {
            back = applied(back, {**inv});
        }
    }
    CHECK(canonically_equal(back, d.score, CompareAllocator::no, CompareSaveStamps::yes));
}

TEST_CASE("SPEC-001-INV-046 SPEC-001-R-187 layout results are not stored: no field for "
          "positions, systems, pages or multi-bar rests",
          "[model][layout]") {
    for (std::size_t i = structure_property_count; i < layout_property_count; ++i) {
        const std::string name = property_info(static_cast<Property>(i)).name;
        for (const char* derived : {"system_breaks_computed", "position_on_page", "page_number",
                                    "systems", "pages", "multibar_rest_count", "hidden_empty",
                                    "condensed", "texture", "label_text", "show_condensing"}) {
            CHECK(name.find(derived) == std::string::npos);
        }
    }
    // Every property of the new kinds is settable, inverts exactly and is
    // dumped; a value of another type is refused.
    LayoutFixture fx;
    LayoutDoc& d = fx.d;
    std::map<ObjectKind, Id> one;
    one[ObjectKind::layout] = fx.full;
    one[ObjectKind::layout_mark] = d.mark(fx.full, LayoutBreak{fx.bar(1)});
    StaffOverrideValues half_size;
    half_size.size_factor = rat(1, 2);
    one[ObjectKind::staff_override] = d.staff_override(fx.full, fx.upper, half_size);
    one[ObjectKind::element_override] = d.element_override(fx.full, OverrideTarget{fx.bar(1), "barNumber", 0}, offset_override(1, 1));
    one[ObjectKind::frame] = d.frame(fx.full, text_frame(FramePosition::flow_start, Id(), fx.flow));
    one[ObjectKind::frame_item] = d.frame_item(one[ObjectKind::frame], FrameItemData{FrameText{{run("Title")}}, {}});
    one[ObjectKind::condensing_settings] = d.settings_of(fx.full);
    one[ObjectKind::condensing_group] = d.group(fx.full, {fx.flute, fx.piano});
    one[ObjectKind::condensing_change] = d.change(fx.full, change_data(fx.at(1), {fx.flute}));
    // These two players' instruments differ, so the group is incompatible;
    // the properties are checked all the same.
    CHECK(violates_all(d.score, "SPEC-001-INV-044"));
    std::size_t covered = 0;
    for (std::size_t i = structure_property_count; i < layout_property_count; ++i) {
        const auto p = static_cast<Property>(i);
        const PropertyInfo& info = property_info(p);
        REQUIRE(one.count(info.owner) == 1);
        const Id id = one[info.owner];
        auto current = get_property(d.score, id, p);
        REQUIRE(current.has_value());
        exact_inverse(d.score, SetPrimitive{id, p, *current, *current});
        if (current->index() != PropertyValue(Id()).index()) {
            CHECK_FALSE(apply_primitive(d.score, SetPrimitive{id, p, *current, PropertyValue(Id())}).has_value());
        }
        CHECK(dump(d.score).find(info.name) != std::string::npos);
        ++covered;
    }
    CHECK(covered == layout_property_count - structure_property_count);
    for (std::size_t k = structure_object_kind_count; k < layout_object_kind_count; ++k) {
        CHECK(one.count(static_cast<ObjectKind>(k)) == 1);
        CHECK(std::string(object_kind_name(static_cast<ObjectKind>(k))).size() > 0);
    }
    CHECK(root_slot_index(Slot::score_layouts) == score_root_slot_count - 1);
    CHECK(slot_is_root(Slot::score_layouts));
}
