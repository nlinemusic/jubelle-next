// Tests of the identity, reference, deletion and copy rules for attachments
// (SPEC-001 sections 6.1 to 6.4, 8.1), their part of bar deletion (R-162,
// R-211) and of ReplaceItems (R-209), and the canonical dump (R-208).
// T-M01-06d.
#include "marking_support.h"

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

LyricSyllable syllable(const std::string& text, Id extender = Id()) {
    LyricSyllable l;
    l.text = {run(text)};
    l.extender = extender;
    return l;
}

} // namespace

TEST_CASE("SPEC-001-R-168 SPEC-001-R-200 Set, Delete and Create of attachments invert exactly",
          "[model][attachment][primitive]") {
    MarkFixture fx;
    MarkDoc& d = fx.d;
    const auto events = fx.quarters(fx.flute_staff, 0);
    const Id a = d.staff_attach(fx.flow, fx.flute_staff, fx.at(0), Dynamic{}, 1);
    d.attach(events[0], Articulation{});
    d.attach(fx.note_of(events[0]), Fingering{"1", {}});
    d.system_attach(fx.flow, fx.at(1), RehearsalMark{});
    std::size_t covered = 0;
    for (std::size_t i = all_property_count; i < model_property_count; ++i) {
        const auto p = static_cast<Property>(i);
        const PropertyInfo& info = property_info(p);
        if (info.owner != ObjectKind::attachment) {
            continue;
        }
        auto current = get_property(d.score, a, p);
        REQUIRE(current.has_value());
        check_exact_inverse(d.score, SetPrimitive{a, p, *current, *current});
        CHECK_FALSE(apply_primitive(d.score, SetPrimitive{a, p, *current, PropertyValue(std::int64_t{3})})
                        .has_value());
        ++covered;
    }
    CHECK(covered == 8);
    check_exact_inverse(d.score, make_set(d.score, a, Property::attachment_content,
                                          AttachmentContent(Dynamic{DynamicKind::ff, "", {}, {}, {}}))
                                     .value());
    // Delete and Create of every attachment, and of an event with its
    // attachments and notes (whose attachments go with it).
    d.score.for_each_object([&](const Object& o) {
        if (o.kind() == ObjectKind::attachment) {
            check_exact_inverse(d.score, make_delete(d.score, o.id).value());
        }
    });
    check_exact_inverse(d.score, make_delete(d.score, events[0]).value());
    // An attachment's old value must match (SPEC-001-R-169).
    CHECK_FALSE(apply_primitive(d.score, SetPrimitive{a, Property::attachment_visible, false, true})
                    .has_value());
}

TEST_CASE("SPEC-001-R-161 SPEC-001-R-159 SPEC-001-R-160 deleting a host deletes its attachments; lyric extenders and fretboard "
          "links to deleted objects are cleared",
          "[model][attachment][policy]") {
    MarkFixture fx;
    MarkDoc& d = fx.d;
    const auto events = fx.quarters(fx.flute_staff, 0);
    const Id lyric = d.attach(events[0], syllable("ah", events[2]));
    const Id art = d.attach(events[2], Articulation{});
    const Id fing = d.attach(fx.note_of(events[2]), Fingering{"2", {}});
    ChordSymbol c;
    c.harmony.root = ChordStep{Letter::G, rat(0)};
    const Id sym = d.staff_attach(fx.flow, fx.flute_staff, fx.at(1), c);
    FretboardDiagram f;
    f.strings.assign(6, StringState{});
    f.chord_symbol = sym;
    const Id diagram = d.staff_attach(fx.flow, fx.flute_staff, fx.at(1), f);
    REQUIRE(valid_all(d.score));
    CHECK(d.score.referrer_count(events[2]) == 1);

    // Deleting the event that ends the melisma: its own attachments go with
    // it (they are its children); the extender reverts to none (nullify).
    MarkDoc w(d.score);
    w.apply_plan(plan_delete(w.score, events[2]).value());
    CHECK(w.score.find(art) == nullptr);
    CHECK(w.score.find(fing) == nullptr);
    CHECK(w.content_of<LyricSyllable>(lyric).extender == Id());
    // Deleting the chord symbol clears the diagram's link.
    w.apply_plan(plan_delete(w.score, sym).value());
    CHECK(w.content_of<FretboardDiagram>(diagram).chord_symbol == Id());
    // Undo of the whole plan restores everything (SPEC-001-R-161 "so undo
    // restores everything").
    Score undo = w.score;
    for (auto it = w.log.rbegin(); it != w.log.rend(); ++it) {
        auto inv = inverse(*it);
        REQUIRE(inv.has_value());
        if (inv->has_value()) {
            undo = apply_primitive(undo, **inv).value();
        }
    }
    CHECK(canonically_equal(undo, d.score, CompareAllocator::no, CompareSaveStamps::yes));
    // Deleting the staff's timeline holder (the flow) deletes everything.
    MarkDoc x(d.score);
    x.apply_plan(plan_delete(x.score, fx.flow).value());
    CHECK(x.score.find(sym) == nullptr);
    CHECK(x.score.find(lyric) == nullptr);
}

TEST_CASE("SPEC-001-R-209 ReplaceItems: attachments of deleted items go; extenders to deleted "
          "events are cleared",
          "[model][attachment][policy]") {
    MarkFixture fx;
    MarkDoc& d = fx.d;
    const auto bar0 = fx.quarters(fx.flute_staff, 0);
    const auto bar1 = fx.quarters(fx.flute_staff, 1);
    // An extender from bar 0 into bar 1, and one inside bar 1.
    const Id outside = d.attach(bar0[3], syllable("ah", bar1[1]));
    const Id art = d.attach(bar1[1], Articulation{});
    const Id inside = d.attach(bar1[0], syllable("oh", bar1[2]));
    REQUIRE(valid_all(d.score));
    // Replace bar 1 keeping its first event (with its lyric) and replacing
    // the others by a dotted half.
    const Id voice = d.score.find(bar1[0])->parent;
    std::vector<Subtree> items{subtree_of(d.score, bar1[0]).value(),
                               d.make(voice, Slot::voice_items,
                                      chord(nv(half, 1), {pitch(Letter::G, 0, 5)}))};
    auto plan = plan_replace_items(d.score, voice, items);
    REQUIRE(plan.has_value());
    d.apply_plan(*plan);
    CHECK(d.score.find(art) == nullptr);
    CHECK(d.content_of<LyricSyllable>(outside).extender == Id());
    CHECK(d.score.find(inside) != nullptr);
    CHECK(d.content_of<LyricSyllable>(inside).extender == Id());
    CHECK(valid_all(d.score));
}

TEST_CASE("SPEC-001-R-162 SPEC-001-R-211 deleting bars deletes their staff and system "
          "attachments and moves capo changes",
          "[model][attachment][policy]") {
    MarkDoc d;
    const Id guitar = d.add_player("Guitar");
    const Id inst = d.first_instrument(guitar);
    const Id tuning = d.allocate(1);
    TuningData td;
    td.strings = {TuningString{pitch(Letter::E, 0, 4), 0}};
    d.apply(CreatePrimitive{Id(), Slot::score_tunings, 0, {Object{tuning, Id(), Slot::score_tunings, td}}});
    d.set(inst, Property::instrument_tuning, tuning);
    const Id staff = d.first_staff(inst);
    const Id flow = d.flow({guitar}, 4);
    auto at = [&](std::size_t i, Rational o = Rational()) { return Anchor{d.bar(flow, i), o, 0}; };
    const Id dyn = d.staff_attach(flow, staff, at(1, rat(1, 4)), Dynamic{});
    const Id keep = d.staff_attach(flow, staff, at(3), Dynamic{});
    const Id mark = d.system_attach(flow, at(2), RehearsalMark{});
    const Id capo1 = d.staff_attach(flow, staff, at(1), CapoChange{2});
    const Id capo2 = d.staff_attach(flow, staff, at(2, rat(1, 2)), CapoChange{3});
    REQUIRE(valid_all(d.score));
    const std::vector<Id> cut{d.bar(flow, 1), d.bar(flow, 2)};
    const Id after = d.bar(flow, 3);
    auto plan = plan_delete_bars(d.score, flow, cut);
    REQUIRE(plan.has_value());
    d.apply_plan(*plan);
    CHECK(d.score.find(dyn) == nullptr);
    CHECK(d.score.find(mark) == nullptr);
    CHECK(d.score.find(keep) != nullptr);
    // The last capo change of the run moves to the start of the bar after
    // the cut; the earlier one is deleted (R-211).
    CHECK(d.score.find(capo1) == nullptr);
    REQUIRE(d.score.find(capo2) != nullptr);
    CHECK(std::get<AttachmentData>(d.score.find(capo2)->data).position == (Anchor{after, Rational(), 0}));
    CHECK(valid_all(d.score));
}

TEST_CASE("SPEC-001-R-164 copying a flow copies its attachments with fresh IDs; references outside "
          "the fragment are dropped",
          "[model][attachment][policy]") {
    MarkFixture fx;
    MarkDoc& d = fx.d;
    const auto events = fx.quarters(fx.flute_staff, 0);
    d.attach(events[0], syllable("la", events[1]));
    const Id dyn = d.staff_attach(fx.flow, fx.flute_staff, fx.at(2), Dynamic{});
    d.system_attach(fx.flow, fx.at(1), RehearsalMark{});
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
    // The pasted copies: new IDs, anchors on the pasted bars, the extender
    // remapped to the pasted event.
    std::size_t attachments = 0;
    pasted->score.for_each_object([&](const Object& o) {
        const auto* a = std::get_if<AttachmentData>(&o.data);
        if (a == nullptr || d.score.find(o.id) != nullptr) {
            return;
        }
        ++attachments;
        if (const auto* l = std::get_if<LyricSyllable>(&a->content)) {
            CHECK(l->extender.is_valid());
            CHECK(d.score.find(l->extender) == nullptr);
        }
        if (o.slot == Slot::timeline_attachments || o.slot == Slot::flow_attachments) {
            CHECK(d.score.find(a->position.bar) == nullptr);
        }
    });
    CHECK(attachments == 3);
    // Copying an event alone: its lyric's extender (outside) is dropped.
    const std::vector<Id> one{events[0]};
    auto frag2 = copy_fragment(d.score, one);
    REQUIRE(frag2.has_value());
    const Id voice = d.score.find(events[0])->parent;
    auto pasted2 = paste_fragment(d.score, *frag2, PasteTarget{voice, Slot::voice_items, 0}, {});
    REQUIRE(pasted2.has_value());
    const Id copy = pasted2->pasted_roots.front();
    const Id lyric = pasted2->score.children(copy, Slot::event_attachments)[0];
    CHECK(std::get<LyricSyllable>(std::get<AttachmentData>(pasted2->score.find(lyric)->data).content)
              .extender == Id());
    (void)dyn;
}

TEST_CASE("SPEC-001-R-208 canonical equality and the dump cover attachments",
          "[model][attachment][dump]") {
    MarkFixture a;
    MarkFixture b;
    for (MarkFixture* fx : {&a, &b}) {
        const auto events = fx->quarters(fx->flute_staff, 0);
        fx->d.attach(events[0], syllable("la"));
        ChordSymbol c;
        c.harmony.root = ChordStep{Letter::E, rat(-1)};
        c.typed = "Eb";
        fx->d.staff_attach(fx->flow, fx->flute_staff, fx->at(1), c);
    }
    CHECK(a.d.score == b.d.score);
    CHECK(dump(a.d.score) == dump(b.d.score));
    const std::string text = dump(a.d.score);
    for (std::string_view want : {"[event.attachments]", "[timeline.attachments]", "[flow.attachments]",
                                  "attachment.content lyric", "attachment.content chord",
                                  "typed=\"Eb\"", "root=E(-1/1)", "attachment.voice -"}) {
        CHECK(text.find(want) != std::string::npos);
    }
    // A changed value shows in both.
    MarkDoc c(a.d.score);
    Id lyric;
    c.score.for_each_object([&](const Object& o) {
        if (o.kind() == ObjectKind::attachment && o.slot == Slot::event_attachments) {
            lyric = o.id;
        }
    });
    LyricSyllable changed = c.content_of<LyricSyllable>(lyric);
    changed.elision = true;
    c.set(lyric, Property::attachment_content, AttachmentContent(changed));
    CHECK_FALSE(c.score == a.d.score);
    CHECK(dump(c.score) != dump(a.d.score));
    // The load path: rebuilt from parts, equal and valid.
    auto again = Score::from_parts(a.d.score.to_parts().value());
    REQUIRE(again.has_value());
    CHECK(*again == a.d.score);
    CHECK(valid_all(*again));
}
