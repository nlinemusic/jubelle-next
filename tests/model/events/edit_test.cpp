// Tests of the ReplaceItems primitive (SPEC-001-R-168, R-169, R-209), the
// deletion and copy policies of the content references (R-161, R-164),
// identity (R-155 to R-157), the full validator (R-181) and canonical
// equality (R-208) for the time and content objects.
#include "../time/time_support.h"

#include <catch2/catch_test_macros.hpp>

using namespace jm_test;

namespace {

const SpelledPitch C5 = pitch(Letter::C, 0, 5);
const SpelledPitch E5 = pitch(Letter::E, 0, 5);

void check_exact_inverse(const Score& before, const Primitive& p) {
    auto after = apply_primitive(before, p);
    REQUIRE(after.has_value());
    auto inv = inverse(p);
    REQUIRE(inv.has_value());
    REQUIRE(inv->has_value());
    auto back = apply_primitive(*after, **inv);
    REQUIRE(back.has_value());
    CHECK(canonically_equal(*back, before, CompareAllocator::yes, CompareSaveStamps::yes));
    CHECK(inverse(**inv).value().value() == p);
}

} // namespace

TEST_CASE("SPEC-001-R-168 SPEC-001-R-209 ReplaceItems replaces a voice's items; kept IDs are the "
          "same objects",
          "[model][replace]") {
    TimeFixture fx;
    const auto items = fx.d.fill(fx.flow, fx.flute_staff, fx.bar(0),
                                 {chord(nv(half), {C5}), chord(nv(half), {E5})});
    const Id v = fx.d.voice(fx.flow, fx.flute_staff, fx.bar(0));
    const Id kept_note = fx.d.notes(items[0])[0];
    // Change the first chord's duration keeping its ID and its note's ID;
    // replace the second chord by two new quarters.
    Subtree first = subtree_of(fx.d.score, items[0]).value();
    std::get<EventData>(first[0].data).value = nv(half, 1);
    Subtree q = fx.d.make(v, Slot::voice_items, chord(nv(quarter), {E5}));
    auto rep = make_replace_items(fx.d.score, v, {first, q});
    REQUIRE(rep.has_value());
    CHECK(rep->old_items.size() == 2);
    check_exact_inverse(fx.d.score, *rep);
    fx.d.apply(*rep);
    CHECK(fx.d.score.find(items[0]) != nullptr);
    CHECK(fx.d.score.find(kept_note) != nullptr);
    CHECK(fx.d.score.find(items[1]) == nullptr); // deleted with its note
    CHECK(fx.d.data<EventData>(items[0]).value == nv(half, 1));
    CHECK(valid_all(fx.d.score));
}

TEST_CASE("SPEC-001-R-169 SPEC-001-R-209 ReplaceItems checks its preconditions",
          "[model][replace]") {
    TimeFixture fx;
    const auto items = fx.d.fill(fx.flow, fx.flute_staff, fx.bar(0), {chord(nv(whole), {C5})});
    const Id v = fx.d.voice(fx.flow, fx.flute_staff, fx.bar(0));
    const auto other = fx.d.fill(fx.flow, fx.trumpet_staff, fx.bar(0), {chord(nv(whole), {C5})});
    const Score s = fx.d.score;
    auto expect_pre = [&](const ReplaceItemsPrimitive& p) {
        auto r = apply_primitive(s, p);
        REQUIRE_FALSE(r.has_value());
        CHECK(r.error().code() == ErrorCode::model_precondition);
    };
    Subtree current = subtree_of(s, items[0]).value();
    // Old items differ (stale).
    ReplaceItemsPrimitive stale{v, {}, {current}};
    expect_pre(stale);
    // Not a voice.
    expect_pre(ReplaceItemsPrimitive{items[0], {current}, {current}});
    // A new ID that was never allocated.
    Subtree fresh = current;
    fresh[0].id = Id::from_value(s.allocator().next_value() + 5);
    fresh.resize(1);
    std::get<EventData>(fresh[0].data).notes.clear();
    std::get<EventData>(fresh[0].data).variant = EventVariant::rest;
    expect_pre(ReplaceItemsPrimitive{v, {current}, {fresh}});
    // An object live in another voice would move in (R-209 (d)).
    Subtree moved = subtree_of(s, other[0]).value();
    for (Object& o : moved) {
        if (o.parent == fx.d.voice(fx.flow, fx.trumpet_staff, fx.bar(0))) {
            o.parent = v;
        }
    }
    expect_pre(ReplaceItemsPrimitive{v, {current}, {moved}});
    // A kept ID changing kind (event -> tuplet).
    Subtree kind = current;
    kind.resize(1);
    kind[0].data = TupletData{};
    expect_pre(ReplaceItemsPrimitive{v, {current}, {kind}});
    // A child list that does not match its subtree.
    Subtree broken = current;
    broken.pop_back();
    expect_pre(ReplaceItemsPrimitive{v, {current}, {broken}});
    // An item rooted elsewhere.
    Subtree misplaced = current;
    misplaced[0].slot = Slot::tuplet_items;
    expect_pre(ReplaceItemsPrimitive{v, {current}, {misplaced}});
    // Nothing changed in any of these.
    CHECK(s == fx.d.score);
}

TEST_CASE("SPEC-001-R-161 SPEC-001-R-209 deleting a tied-to note removes the tie; drum "
          "components used by notes cannot be deleted",
          "[model][policy]") {
    TimeFixture fx;
    const auto e0 = fx.d.fill(fx.flow, fx.flute_staff, fx.bar(0), {chord(nv(whole), {C5})});
    const auto e1 = fx.d.fill(fx.flow, fx.flute_staff, fx.bar(1), {chord(nv(whole), {C5})});
    const Id a = fx.d.notes(e0[0])[0];
    const Id b = fx.d.notes(e1[0])[0];
    fx.d.set(a, Property::note_tie_target, b);
    REQUIRE(valid_all(fx.d.score));
    // Replacing bar 1's content: the tie into it is removed in the same plan.
    const Id v1 = fx.d.voice(fx.flow, fx.flute_staff, fx.bar(1));
    auto plan = plan_replace_items(fx.d.score, v1, {fx.d.make(v1, Slot::voice_items, rest(nv(whole)))});
    REQUIRE(plan.has_value());
    CHECK(plan->size() == 2); // Set (tie removed), then ReplaceItems
    Doc after(fx.d.score);
    after.apply_plan(*plan);
    CHECK_FALSE(after.data<NoteData>(a).tie_target.is_valid());
    CHECK(valid_all(after.score));
    // plan_delete of the note: the same nullify policy.
    auto del = plan_delete(fx.d.score, b);
    REQUIRE(del.has_value());
    Doc after2(fx.d.score);
    after2.apply_plan(*del);
    CHECK_FALSE(after2.data<NoteData>(a).tie_target.is_valid());
    // A drum component used by a note: forbid (E-REFERENCED).
    Doc d;
    const Id kit = d.add_kit();
    const Id comp = d.score.children(kit, Slot::kit_components)[0];
    const Id perc = d.add_player("Drums");
    d.set(d.first_instrument(perc), Property::instrument_drum_kit, kit);
    StaffTypeSpec pt;
    pt.kind = StaffKind::percussion;
    const Id st = d.first_staff(d.first_instrument(perc));
    d.set(st, Property::staff_type, pt);
    const Id f = d.flow({perc}, 1);
    NoteData snare;
    snare.kind = PitchKind::unpitched;
    snare.component = comp;
    d.fill(f, st, d.bar(f, 0), {note_item(nv(whole), snare)});
    REQUIRE(valid_all(d.score));
    auto refused = plan_delete(d.score, comp);
    REQUIRE_FALSE(refused.has_value());
    CHECK(refused.error().code() == ErrorCode::model_referenced);
    // Deleting the staff deletes its timelines and cells (cascade).
    auto staff_plan = plan_delete(fx.d.score, fx.flute_staff);
    REQUIRE(staff_plan.has_value());
    Doc after3(fx.d.score);
    after3.apply_plan(*staff_plan);
    CHECK(after3.score.children(fx.flow, Slot::flow_staff_timelines).empty());
    // Deleting a bar with plan_delete cascades its cells (R-162 item 1).
    auto bar_plan = plan_delete(fx.d.score, fx.bar(1));
    REQUIRE(bar_plan.has_value());
    Doc after4(fx.d.score);
    after4.apply_plan(*bar_plan);
    CHECK(after4.score.find(e1[0]) == nullptr);
}

TEST_CASE("SPEC-001-R-157 SPEC-001-R-155 moving an event between voices keeps its ID",
          "[model][identity]") {
    TimeFixture fx;
    const auto e = fx.d.fill(fx.flow, fx.flute_staff, fx.bar(0), {chord(nv(whole), {C5})});
    const Id v2 = fx.d.voice(fx.flow, fx.flute_staff, fx.bar(0), 2);
    auto mv = make_move(fx.d.score, e[0], v2, Slot::voice_items, 0);
    REQUIRE(mv.has_value());
    check_exact_inverse(fx.d.score, *mv);
    fx.d.apply(*mv);
    CHECK(fx.d.score.find(e[0])->parent == v2);
    // The note keeps its ID too (moved with its owner).
    CHECK(fx.d.score.find(fx.d.notes(e[0])[0])->parent == e[0]);
    // A tuplet may move into a tuplet slot; a note may not move into a voice.
    const Id n = fx.d.notes(e[0])[0];
    auto bad = make_move(fx.d.score, n, v2, Slot::voice_items, 0);
    REQUIRE(bad.has_value());
    CHECK_FALSE(apply_primitive(fx.d.score, *bad).has_value());
    // Every new ID is unique, non-zero and allocated (INV-001 over the
    // content objects).
    CHECK(valid_all(fx.d.score) == false); // voice 1 is now empty: INV-014
    CHECK_FALSE(violates_all(fx.d.score, "SPEC-001-INV-001"));
    CHECK(violates_all(fx.d.score, "SPEC-001-INV-014"));
}

TEST_CASE("SPEC-001-R-164 copying a flow remaps bars, anchors, cells and ties inside the fragment",
          "[model][copy]") {
    TimeFixture fx;
    const auto e0 = fx.d.fill(fx.flow, fx.flute_staff, fx.bar(0), {chord(nv(whole), {C5})});
    const auto e1 = fx.d.fill(fx.flow, fx.flute_staff, fx.bar(1), {chord(nv(whole), {C5})});
    fx.d.set(fx.d.notes(e0[0])[0], Property::note_tie_target, fx.d.notes(e1[0])[0]);
    fx.d.clef(fx.flow, fx.flute_staff, Anchor{fx.bar(2), rat(0), 0}, Clef{ClefKind::f, 4, 0});
    REQUIRE(valid_all(fx.d.score));
    const Id roots[] = {fx.flow};
    auto frag = copy_fragment(fx.d.score, roots);
    REQUIRE(frag.has_value());
    // Within the document: players and staves map to themselves.
    RebindMap same;
    for (Id id : {fx.flute, fx.trumpet, fx.flute_inst, fx.trumpet_inst, fx.flute_staff,
                  fx.trumpet_staff}) {
        same.emplace_back(id, id);
    }
    auto pasted = paste_fragment(fx.d.score, *frag,
                                 PasteTarget{Id(), Slot::score_flows, 1}, same);
    REQUIRE(pasted.has_value());
    CHECK(valid_all(pasted->score));
    const Id copy = pasted->pasted_roots[0];
    Doc d(pasted->score);
    // New bar IDs; the meter, instrument changes and clef anchor follow them.
    const Id nb0 = d.bar(copy, 0);
    CHECK(nb0 != fx.bar(0));
    const Id meter_change = d.score.children(copy, Slot::flow_meter_changes)[0];
    CHECK(d.data<MeterChangeData>(meter_change).position.bar == nb0);
    // The tie inside the fragment is remapped to the copy's note.
    const Id tl = d.score.children(copy, Slot::flow_staff_timelines)[0];
    std::vector<Id> notes;
    d.score.for_each_object([&](const ObjectRef& o) {
        if (o.kind() == ObjectKind::note && o.id.value() >= copy.value()) {
            notes.push_back(o.id);
        }
    });
    REQUIRE(notes.size() == 2);
    const Id target = d.data<NoteData>(notes[0]).tie_target.is_valid()
                          ? d.data<NoteData>(notes[0]).tie_target
                          : d.data<NoteData>(notes[1]).tie_target;
    CHECK(target.value() >= copy.value());
    CHECK(d.data<StaffTimelineData>(tl).staff == fx.flute_staff);
    // Without a rebind map the staff reference is dropped (the paste
    // command must supply the equivalent staff); the validator says so.
    auto unbound = paste_fragment(fx.d.score, *frag, PasteTarget{Id(), Slot::score_flows, 1}, {});
    REQUIRE(unbound.has_value());
    CHECK_FALSE(valid_all(unbound->score));
}

TEST_CASE("SPEC-001-R-181 the full validator runs the organisation checks and the registered "
          "checkers",
          "[model][invariant]") {
    TimeFixture fx;
    CHECK(validate_all(fx.d.score).has_value());
    const auto labels = all_checked_invariants();
    for (std::string_view want :
         {"SPEC-001-INV-001", "SPEC-001-INV-006", "SPEC-001-INV-010", "SPEC-001-INV-013",
          "SPEC-001-INV-014", "SPEC-001-INV-022", "SPEC-001-INV-028", "SPEC-001-R-012",
          "SPEC-001-R-018", "SPEC-001-R-045"}) {
        CHECK(std::any_of(labels.begin(), labels.end(),
                          [&](jubelle::core::StaticText t) { return t.view() == want; }));
    }
    // No label is listed twice.
    for (std::size_t i = 0; i < labels.size(); ++i) {
        for (std::size_t j = i + 1; j < labels.size(); ++j) {
            CHECK(labels[i].view() != labels[j].view());
        }
    }
    CHECK(registered_checkers().size() == 1);
    // The organisation-only validator keeps its scope (T-M01-06b).
    Doc d;
    const Id p = d.add_player("Solo");
    d.add_flow({p});
    CHECK(validate(d.score).has_value());
    auto all = validate_all(d.score);
    REQUIRE_FALSE(all.has_value());
    CHECK(invariant_of(all.error()) == "SPEC-001-R-012");
}

TEST_CASE("SPEC-001-R-208 canonical equality and the dump cover the time and content objects",
          "[model][dump]") {
    TimeFixture a;
    TimeFixture b;
    a.d.fill(a.flow, a.flute_staff, a.bar(0), {tuplet(3, 2, nv(half), {chord(nv(half), {C5}), rest(nv(half)), chord(nv(half), {E5})})});
    b.d.fill(b.flow, b.flute_staff, b.bar(0), {tuplet(3, 2, nv(half), {chord(nv(half), {C5}), rest(nv(half)), chord(nv(half), {E5})})});
    CHECK(a.d.score == b.d.score);
    CHECK(dump(a.d.score) == dump(b.d.score));
    const std::string text = dump(a.d.score);
    for (std::string_view want : {"[flow.bars]", "bar.actual_duration 1/1", "meter_change.meter 4/4",
                                  "[voice.items]", "tuplet.actual 3", "note.pitch C(0/1)5"}) {
        CHECK(text.find(want) != std::string::npos);
    }
    // Rebuilt from parts (the load path): equal and valid.
    auto again = Score::from_parts(a.d.score.to_parts().value());
    REQUIRE(again.has_value());
    CHECK(*again == a.d.score);
    CHECK(valid_all(*again));
    // A changed note pitch is visible to both.
    Doc c(a.d.score);
    Id note;
    c.score.for_each_object([&](const ObjectRef& o) {
        if (o.kind() == ObjectKind::note && !note.is_valid()) {
            note = o.id;
        }
    });
    c.set(note, Property::note_pitch, pitch(Letter::D, 0, 5));
    CHECK_FALSE(c.score == a.d.score);
    CHECK(dump(c.score) != dump(a.d.score));
}

TEST_CASE("SPEC-001-R-168 SPEC-001-R-200 Set on every time and content property inverts exactly",
          "[model][primitive]") {
    TimeFixture fx;
    Doc& d = fx.d;
    const auto e = d.fill(fx.flow, fx.flute_staff, fx.bar(0),
                          {with_grace(chord(nv(half), {C5}), GracePosition::before, {chord(nv(eighth), {E5})}),
                           tuplet(3, 2, nv(quarter), {rest(nv(quarter)), rest(nv(quarter)), rest(nv(quarter))}),
                           });
    d.fill(fx.flow, fx.flute_staff, fx.bar(1),
           {tremolo(3, chord(nv(half), {C5}), chord(nv(half), {E5})), rest(nv(half))});
    const Id clef = d.clef(fx.flow, fx.flute_staff, Anchor{fx.bar(2), rat(0), 0}, Clef{ClefKind::f, 4, 0});
    const Id local = d.local_meter(fx.flow, fx.flute_staff, fx.bar(2), meter(2, 2));
    std::map<ObjectKind, Id> one;
    d.score.for_each_object([&](const ObjectRef& o) { one.emplace(o.kind(), o.id); });
    one[ObjectKind::clef_change] = clef;
    one[ObjectKind::local_meter_change] = local;
    std::size_t covered = 0;
    for (std::size_t i = property_count; i < all_property_count; ++i) {
        const auto p = static_cast<Property>(i);
        const PropertyInfo& info = property_info(p);
        REQUIRE(one.count(info.owner) == 1);
        const Id id = one[info.owner];
        auto current = get_property(d.score, id, p);
        REQUIRE(current.has_value());
        // Setting the current value is an identity Set; its inverse restores.
        check_exact_inverse(d.score, SetPrimitive{id, p, *current, *current});
        // The wrong value type is refused.
        auto wrong = apply_primitive(d.score, SetPrimitive{id, p, *current, PropertyValue(false)});
        if (current->index() != 0) {
            CHECK_FALSE(wrong.has_value());
        }
        ++covered;
    }
    CHECK(covered == all_property_count - property_count);
    // And kinds: every new kind is in the fixture; Delete then Create of each
    // restores exactly.
    for (std::size_t k = object_kind_count; k < all_object_kind_count; ++k) {
        REQUIRE(one.count(static_cast<ObjectKind>(k)) == 1);
        auto del = make_delete(d.score, one[static_cast<ObjectKind>(k)]);
        REQUIRE(del.has_value());
        check_exact_inverse(d.score, *del);
    }
    (void)e;
}
