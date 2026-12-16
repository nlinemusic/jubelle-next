// Tests of the identity, reference, deletion and copy rules for spanners
// (SPEC-001 sections 6.2 to 6.4, 8.1): retarget-nearest (R-161), ReplaceItems
// (R-209), bar deletion (R-162 items 1 and 2), copy and paste (R-164), exact
// inverses and the canonical dump (R-168, R-208). T-M01-06d.
#include "../attachments/marking_support.h"

#include <catch2/catch_test_macros.hpp>

using namespace jm_test;

namespace {

void check_exact_inverse(const Score& s, const Primitive& p) {
    auto after = apply_primitive(s, p);
    REQUIRE(after.has_value());
    auto inv = inverse(p);
    REQUIRE(inv.has_value());
    REQUIRE(inv->has_value());
    auto back = apply_primitive(*after, **inv);
    REQUIRE(back.has_value());
    CHECK(canonically_equal(*back, s, CompareAllocator::yes, CompareSaveStamps::yes));
}

Score undo_all(const Score& end, const std::vector<Primitive>& log) {
    Score s = end;
    for (auto it = log.rbegin(); it != log.rend(); ++it) {
        auto inv = inverse(*it);
        REQUIRE(inv.has_value());
        if (inv->has_value()) {
            s = apply_primitive(s, **inv).value();
        }
    }
    return s;
}

} // namespace

TEST_CASE("SPEC-001-R-161 deleting a spanner's end note moves the end to the nearest surviving "
          "event; with both ends deleted the spanner goes",
          "[model][spanner][policy]") {
    MarkFixture fx;
    MarkDoc& d = fx.d;
    const auto f0 = fx.quarters(fx.flute_staff, 0);
    const auto f1 = fx.quarters(fx.flute_staff, 1);
    const Id slur = d.span(fx.flow, spanner_data(Slur{}, note_ends(fx.note_of(f0[1]), fx.note_of(f1[2])),
                                                 SpannerScope::instrument));
    const Id arp = d.span(fx.flow, spanner_data(StaffArpeggio{}, event_ends(f0[0], f0[0]), SpannerScope::instrument));
    REQUIRE(valid_all(d.score));
    CHECK(d.score.referrer_count(fx.note_of(f1[2])) == 1);

    // Deleting the end event (with its note): the end moves to the nearest
    // event of the same staff and voice within the original span: bar 1's
    // second quarter.
    MarkDoc w(d.score);
    w.apply_plan(plan_delete(w.score, f1[2]).value());
    REQUIRE(w.score.find(slur) != nullptr);
    CHECK(w.spanner_of(slur).ends.end.element == fx.note_of(f1[1]));
    CHECK(w.spanner_of(slur).ends.start.element == fx.note_of(f0[1]));
    CHECK(canonically_equal(undo_all(w.score, w.log), d.score, CompareAllocator::no, CompareSaveStamps::yes));

    // Deleting the start note's event: the start moves forward.
    MarkDoc x(d.score);
    x.apply_plan(plan_delete(x.score, f0[1]).value());
    CHECK(x.spanner_of(slur).ends.start.element == fx.note_of(f0[2]));

    // Deleting one note of a chord keeps the event: the end moves to the
    // chord's other note at the same time.
    MarkDoc y(d.score);
    const Id voice1 = y.score.find(f1[0])->parent;
    std::vector<Subtree> items;
    for (Id e : f1) {
        items.push_back(subtree_of(y.score, e).value());
    }
    // Add a second note to bar 1's third quarter.
    Subtree& third = items[2];
    const Id extra = y.allocate(1);
    NoteData nd;
    nd.pitch = pitch(Letter::G, 0, 5);
    third.push_back(Object{extra, third.front().id, Slot::event_notes, nd});
    std::get<EventData>(third.front().data).notes.push_back(extra);
    y.apply_plan(plan_replace_items(y.score, voice1, items).value());
    REQUIRE(valid_all(y.score));
    y.apply_plan(plan_delete(y.score, fx.note_of(f1[2])).value());
    CHECK(y.spanner_of(slur).ends.end.element == extra);

    // Deleting the only event of an event-anchored spanner (both ends): the
    // spanner is deleted (cascade).
    MarkDoc z(d.score);
    z.apply_plan(plan_delete(z.score, f0[0]).value());
    CHECK(z.score.find(arp) == nullptr);

    // A slur over two adjacent notes loses its end with no event left in
    // the span: deleted.
    MarkDoc v(d.score);
    const Id tight = v.span(fx.flow, spanner_data(Slur{}, note_ends(fx.note_of(f0[2]), fx.note_of(f0[3])),
                                                  SpannerScope::instrument));
    v.apply_plan(plan_delete(v.score, f0[3]).value());
    CHECK(v.score.find(tight) == nullptr);
    // (The voice no longer fills its bar: the editing command would fill
    // it; the spanners are consistent.)
    CHECK_FALSE(violates_all(v.score, "SPEC-001-INV-030"));

    // Deleting the staff of a time-anchored spanner deletes it (cascade).
    MarkDoc u(d.score);
    const Id hairpin = u.span(fx.flow, spanner_data(Hairpin{}, time_ends(fx.at(0), fx.at(1)), SpannerScope::staff,
                                                    fx.lower));
    u.apply_plan(plan_delete(u.score, fx.lower).value());
    CHECK(u.score.find(hairpin) == nullptr);
}

TEST_CASE("SPEC-001-R-209 ReplaceItems applies retarget-nearest to spanner ends on deleted notes",
          "[model][spanner][policy]") {
    MarkFixture fx;
    MarkDoc& d = fx.d;
    const auto f0 = fx.quarters(fx.flute_staff, 0);
    const auto f1 = fx.quarters(fx.flute_staff, 1);
    const Id slur = d.span(fx.flow, spanner_data(Slur{}, note_ends(fx.note_of(f0[0]), fx.note_of(f1[3])),
                                                 SpannerScope::instrument));
    const Id inner = d.span(fx.flow, spanner_data(Slur{}, event_ends(f1[1], f1[3]), SpannerScope::instrument));
    REQUIRE(valid_all(d.score));
    // Bar 1 becomes a half note, then two quarters; the old events go.
    const Id voice = d.score.find(f1[0])->parent;
    std::vector<Subtree> items{
        d.make(voice, Slot::voice_items, chord(nv(half), {pitch(Letter::A, 0, 5)})),
        d.make(voice, Slot::voice_items, chord(nv(quarter), {pitch(Letter::B, 0, 5)})),
        d.make(voice, Slot::voice_items, chord(nv(quarter), {pitch(Letter::C, 0, 6)}))};
    const Id last_new = items[2].front().id;
    auto plan = plan_replace_items(d.score, voice, items);
    REQUIRE(plan.has_value());
    d.apply_plan(*plan);
    // The long slur's end moves to the event nearest its old end (the new
    // last quarter, at the same time); the inner slur lost both ends.
    REQUIRE(d.score.find(slur) != nullptr);
    CHECK(d.spanner_of(slur).ends.end.element == d.notes(last_new)[0]);
    CHECK(d.score.find(inner) == nullptr);
    CHECK(valid_all(d.score));
}

TEST_CASE("SPEC-001-R-162 deleting bars clips time-anchored spanners and deletes those wholly "
          "inside; note spanners follow their notes",
          "[model][spanner][policy]") {
    MarkFixture fx;
    MarkDoc& d = fx.d;
    const auto f0 = fx.quarters(fx.flute_staff, 0);
    const auto f2 = fx.quarters(fx.flute_staff, 2);
    using S = SpannerScope;
    const Id across = d.span(fx.flow, spanner_data(Hairpin{}, time_ends(fx.at(0, rat(1, 2)), fx.at(3)), S::staff, fx.flute_staff));
    const Id into = d.span(fx.flow, spanner_data(OctaveLine{}, time_ends(fx.at(0, rat(1, 4)), fx.at(1, rat(1, 2))), S::staff, fx.flute_staff));
    const Id from = d.span(fx.flow, spanner_data(OctaveLine{}, time_ends(fx.at(1, rat(1, 4)), fx.at(3, rat(1, 2))), S::staff, fx.flute_staff));
    const Id inside = d.span(fx.flow, spanner_data(GenericLine{}, time_ends(fx.at(1), fx.at(1, rat(1))), S::system));
    Pedal pedal;
    pedal.changes = {fx.at(1), fx.at(2, rat(1, 2))};
    const Id ped = d.span(fx.flow, spanner_data(pedal, time_ends(fx.at(0), fx.at(3, rat(1))), S::staff, fx.lower));
    const Id ossia = d.span(fx.flow, spanner_data(Ossia{}, time_ends(fx.at(1), fx.at(3)), S::staff, fx.flute_staff));
    const Id slur = d.span(fx.flow, spanner_data(Slur{}, note_ends(fx.note_of(f0[1]), fx.note_of(f2[2])), S::instrument));
    REQUIRE(valid_all(d.score));
    // Anchors by bar ID (fx.at reads the current bar map).
    const std::vector<Id> bars(d.score.children(fx.flow, Slot::flow_bars).begin(),
                               d.score.children(fx.flow, Slot::flow_bars).end());
    auto at = [&](std::size_t i, Rational o = Rational()) { return Anchor{bars[i], o, 0}; };
    const std::vector<Id> cut{fx.bar(1)};
    auto plan = plan_delete_bars(d.score, fx.flow, cut);
    REQUIRE(plan.has_value());
    d.apply_plan(*plan);
    CHECK(valid_all(d.score));
    // Unchanged: both ends survive.
    CHECK(d.spanner_of(across).ends == time_ends(at(0, rat(1, 2)), at(3)));
    // End in the cut: moved to the end of the bar before.
    CHECK(d.spanner_of(into).ends == time_ends(at(0, rat(1, 4)), at(0, rat(1))));
    // Start in the cut: moved to the start of the bar after.
    CHECK(d.spanner_of(from).ends == time_ends(at(2), at(3, rat(1, 2))));
    // Wholly inside: deleted.
    CHECK(d.score.find(inside) == nullptr);
    // A pedal change point in the cut is removed.
    CHECK(std::get<Pedal>(d.spanner_of(ped).content).changes == std::vector<Anchor>{at(2, rat(1, 2))});
    // The ossia keeps its bar alignment.
    CHECK(d.spanner_of(ossia).ends == time_ends(at(2), at(3)));
    // The slur's notes were not in the cut.
    CHECK(d.spanner_of(slur).ends == note_ends(fx.note_of(f0[1]), fx.note_of(f2[2])));
    // Deleting bar 2 too moves the slur's end back to bar 0 (retarget).
    const std::vector<Id> cut2{bars[2]};
    d.apply_plan(plan_delete_bars(d.score, fx.flow, cut2).value());
    CHECK(d.spanner_of(slur).ends.end.element == fx.note_of(f0[3]));
    CHECK(valid_all(d.score));
}

TEST_CASE("SPEC-001-R-164 copying a flow copies its spanners; a spanner whose anchored notes are "
          "outside the fragment is not pasted",
          "[model][spanner][policy]") {
    MarkFixture fx;
    MarkDoc& d = fx.d;
    const auto f0 = fx.quarters(fx.flute_staff, 0);
    d.span(fx.flow, spanner_data(Slur{}, note_ends(fx.note_of(f0[0]), fx.note_of(f0[3])), SpannerScope::instrument));
    Pedal pedal;
    pedal.changes = {fx.at(1)};
    d.span(fx.flow, spanner_data(pedal, time_ends(fx.at(0), fx.at(2)), SpannerScope::staff, fx.lower));
    REQUIRE(valid_all(d.score));
    const std::vector<Id> roots{fx.flow};
    auto frag = copy_fragment(d.score, roots);
    REQUIRE(frag.has_value());
    const RebindMap rebind{{fx.flute, fx.flute}, {fx.piano, fx.piano}, {fx.flute_inst, fx.flute_inst},
                           {fx.piano_inst, fx.piano_inst}, {fx.flute_staff, fx.flute_staff},
                           {fx.upper, fx.upper}, {fx.lower, fx.lower}};
    auto pasted = paste_fragment(d.score, *frag, PasteTarget{Id(), Slot::score_flows, 1}, rebind);
    REQUIRE(pasted.has_value());
    CHECK(valid_all(pasted->score));
    const Id copy = pasted->pasted_roots.front();
    const auto spanners = pasted->score.children(copy, Slot::flow_spanners);
    REQUIRE(spanners.size() == 2);
    for (Id s : spanners) {
        const auto& sd = std::get<SpannerData>(pasted->score.find(s)->data);
        if (sd.ends.kind == AnchorKind::note) {
            CHECK(d.score.find(sd.ends.start.element) == nullptr); // remapped
        } else {
            CHECK(d.score.find(sd.ends.start.position.bar) == nullptr);
            CHECK(d.score.find(std::get<Pedal>(sd.content).changes[0].bar) == nullptr);
            CHECK(sd.staff == fx.lower); // rebound
        }
    }
    // Without the staff in the rebind map the pedal is not pasted (its
    // staff is dropped); the slur still is.
    RebindMap partial = rebind;
    partial.pop_back();
    auto pasted2 = paste_fragment(d.score, *frag, PasteTarget{Id(), Slot::score_flows, 1}, partial);
    REQUIRE(pasted2.has_value());
    CHECK(pasted2->score.children(pasted2->pasted_roots.front(), Slot::flow_spanners).size() == 1);
}

TEST_CASE("SPEC-001-R-168 SPEC-001-R-200 Set, Delete and Create of spanners invert exactly",
          "[model][spanner][primitive]") {
    MarkFixture fx;
    MarkDoc& d = fx.d;
    const auto f0 = fx.quarters(fx.flute_staff, 0);
    const Id h = d.span(fx.flow, spanner_data(Hairpin{}, time_ends(fx.at(0), fx.at(1)), SpannerScope::staff,
                                              fx.flute_staff, 1));
    d.span(fx.flow, spanner_data(Slur{}, note_ends(fx.note_of(f0[0]), fx.note_of(f0[1])), SpannerScope::instrument));
    std::size_t covered = 0;
    for (std::size_t i = all_property_count; i < model_property_count; ++i) {
        const auto p = static_cast<Property>(i);
        if (property_info(p).owner != ObjectKind::spanner) {
            continue;
        }
        auto current = get_property(d.score, h, p);
        REQUIRE(current.has_value());
        check_exact_inverse(d.score, SetPrimitive{h, p, *current, *current});
        ++covered;
    }
    CHECK(covered == 10);
    check_exact_inverse(d.score, make_set(d.score, h, Property::spanner_ends,
                                          time_ends(fx.at(1), fx.at(2))).value());
    d.score.for_each_object([&](const Object& o) {
        if (o.kind() == ObjectKind::spanner) {
            check_exact_inverse(d.score, make_delete(d.score, o.id).value());
        }
    });
    // The kinds and slots of T-M01-06d.
    CHECK(model_object_kind_count == all_object_kind_count + 2);
    CHECK(std::string(object_kind_name(ObjectKind::spanner)) == "spanner");
    CHECK(slot_accepts(Slot::flow_spanners, ObjectKind::spanner));
    CHECK(slot_accepts(Slot::spanner_cells, ObjectKind::cell));
    CHECK_FALSE(slot_accepts(Slot::flow_spanners, ObjectKind::attachment));
    CHECK(slot_owner_kind(Slot::note_attachments) == ObjectKind::note);
}

TEST_CASE("SPEC-001-R-208 canonical equality and the dump cover spanners", "[model][spanner][dump]") {
    MarkFixture a;
    MarkFixture b;
    for (MarkFixture* fx : {&a, &b}) {
        Pedal p;
        p.changes = {fx->at(1)};
        fx->d.span(fx->flow, spanner_data(p, time_ends(fx->at(0), fx->at(2)), SpannerScope::staff, fx->lower));
    }
    CHECK(a.d.score == b.d.score);
    CHECK(dump(a.d.score) == dump(b.d.score));
    const std::string text = dump(a.d.score);
    for (std::string_view want : {"[flow.spanners]", "spanner.content pedal", "spanner.ends e2 start -",
                                  "[spanner.cells]", "spanner.scope e2"}) {
        CHECK(text.find(want) != std::string::npos);
    }
    MarkDoc c(a.d.score);
    const Id s = c.score.children(a.flow, Slot::flow_spanners)[0];
    c.set(s, Property::spanner_content, SpannerContent(Pedal{PedalKind::una_corda, PedalStyle::lines, {a.at(1)}}));
    CHECK_FALSE(c.score == a.d.score);
    CHECK(dump(c.score) != dump(a.d.score));
}
