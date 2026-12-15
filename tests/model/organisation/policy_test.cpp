// Tests of deletion policies (SPEC-001 section 6.3) and copy semantics
// (section 6.4) for the organisation objects.
#include "fixture.h"

#include <catch2/catch_test_macros.hpp>
#include <set>

using namespace jm_test;

namespace {

// Applies a plan, checks the result is valid, then undoes it (inverses in
// reverse order) and checks the original comes back exactly.
Score apply_and_undo(const Score& start, const std::vector<Primitive>& plan) {
    auto after = apply_all(start, plan);
    REQUIRE(after.has_value());
    CHECK(validate(*after).has_value());
    Score undo = *after;
    for (auto it = plan.rbegin(); it != plan.rend(); ++it) {
        auto inv = inverse(*it);
        REQUIRE(inv.has_value());
        if (inv->has_value()) {
            auto next = apply_primitive(undo, **inv);
            REQUIRE(next.has_value());
            undo = *next;
        }
    }
    CHECK(canonically_equal(undo, start, CompareAllocator::no, CompareSaveStamps::yes));
    return *after;
}

std::set<Id> ids_of(const Score& s) {
    std::set<Id> out;
    s.for_each_object([&](const Object& o) { out.insert(o.id); });
    return out;
}

} // namespace

TEST_CASE("SPEC-001-R-161 deleting a player: flows and groups drop it, its changes cascade",
          "[model][policy]") {
    Fixture fx;
    auto plan = plan_delete(fx.b.score, fx.sax);
    REQUIRE(plan.has_value());
    const Score after = apply_and_undo(fx.b.score, *plan);
    CHECK(after.find(fx.sax) == nullptr);
    CHECK(after.find(fx.flute) == nullptr);  // owned: deleted with the player
    CHECK(after.find(fx.change) == nullptr); // change_player: cascade
    const auto& flow = std::get<FlowData>(after.find(fx.flow)->data);
    CHECK(flow.players == std::vector<Id>{fx.player, fx.perc}); // flow_players: nullify
    CHECK(flow.instrument_changes.empty());
    CHECK(std::get<PlayerGroupData>(after.find(fx.group)->data).members ==
          std::vector<Id>{fx.player, fx.perc}); // group_members: nullify
    CHECK(std::get<PlayerGroupData>(after.find(fx.subgroup)->data).members ==
          std::vector<Id>{fx.player});
}

TEST_CASE("SPEC-001-R-161 a group left empty is deleted with its last player", "[model][policy]") {
    Fixture fx;
    Builder b(fx.b.score);
    const Id solo = b.add_group({fx.perc}, "Percussion");
    auto plan = plan_delete(b.score, fx.perc);
    REQUIRE(plan.has_value());
    const Score after = apply_and_undo(b.score, *plan);
    CHECK(after.find(solo) == nullptr);
    CHECK(after.find(fx.group) != nullptr);
}

TEST_CASE("SPEC-001-R-161 deleting an instrument cascades to its instrument changes",
          "[model][policy]") {
    Fixture fx;
    auto plan = plan_delete(fx.b.score, fx.flute);
    REQUIRE(plan.has_value());
    const Score after = apply_and_undo(fx.b.score, *plan);
    CHECK(after.find(fx.flute) == nullptr);
    CHECK(after.find(fx.change) != nullptr); // that one names the alto sax
    CHECK(after.children(fx.flow, Slot::flow_instrument_changes).size() == 1);
}

TEST_CASE("SPEC-001-R-161 deleting a mirror staff's source deletes the mirror (cascade)",
          "[model][policy]") {
    Fixture fx;
    auto plan = plan_delete(fx.b.score, fx.staff);
    REQUIRE(plan.has_value());
    const Score after = apply_and_undo(fx.b.score, *plan);
    CHECK(after.find(fx.mirror) == nullptr);
    CHECK(after.find(fx.staff2) != nullptr);
}

TEST_CASE("SPEC-001-R-161 a drum kit or tuning in use cannot be deleted (forbid)",
          "[model][policy]") {
    Fixture fx;
    for (Id used : {fx.kit, fx.tuning}) {
        auto plan = plan_delete(fx.b.score, used);
        REQUIRE_FALSE(plan.has_value());
        CHECK(plan.error().code() == ErrorCode::model_referenced);
    }
    // An unused tuning can.
    auto plan = plan_delete(fx.b.score, fx.tuning2);
    REQUIRE(plan.has_value());
    apply_and_undo(fx.b.score, *plan);
    // And a kit can once its instrument stops using it, in the same plan.
    Builder b(fx.b.score);
    b.set(b.first_instrument(fx.perc), Property::instrument_drum_kit, Id());
    auto kit_plan = plan_delete(b.score, fx.kit);
    REQUIRE(kit_plan.has_value());
    apply_and_undo(b.score, *kit_plan);
}

TEST_CASE("SPEC-001-R-161 deleting a flow or a whole player keeps the document valid",
          "[model][policy]") {
    Fixture fx;
    for (Id id : {fx.flow, fx.player, fx.perc, fx.group, fx.import}) {
        // The guitarist owns the tuning's referrer; perc owns the kit's referrer.
        auto plan = plan_delete(fx.b.score, id);
        REQUIRE(plan.has_value());
        apply_and_undo(fx.b.score, *plan);
    }
}

TEST_CASE("SPEC-001-R-164 copying a player: fresh IDs, internal references remapped, "
          "library kept",
          "[model][policy]") {
    Fixture fx;
    const Id roots[] = {fx.player};
    auto frag = copy_fragment(fx.b.score, roots);
    REQUIRE(frag.has_value());
    CHECK(frag->roots.size() == 1);
    CHECK(frag->library.size() == 1); // the tuning's value is carried
    auto pasted = paste_fragment(fx.b.score, *frag, PasteTarget{Id(), Slot::score_players, 3}, {});
    REQUIRE(pasted.has_value());
    CHECK(validate(pasted->score).has_value());
    REQUIRE(pasted->pasted_roots.size() == 1);
    const Id copy = pasted->pasted_roots[0];
    CHECK(copy != fx.player);
    // No ID in common with the source subtree (SPEC-001-R-201 property 7).
    std::set<Id> source;
    for (const Object& o : frag->roots[0]) {
        source.insert(o.id);
    }
    auto copied = subtree_of(pasted->score, copy);
    REQUIRE(copied.has_value());
    for (const Object& o : *copied) {
        CHECK(source.count(o.id) == 0);
        for (const OutgoingRef& r : references_of(o.data)) {
            CHECK(source.count(r.target) == 0); // no reference back into the source
        }
    }
    // The mirror staff of the copy presents the copy's own staff.
    const Id inst = pasted->score.children(copy, Slot::player_instruments)[0];
    const auto staves = pasted->score.children(inst, Slot::instrument_staves);
    CHECK(std::get<StaffData>(pasted->score.find(staves[2])->data).mirror_source == staves[0]);
    // Same document, same tuning value: the reference is kept (keep).
    CHECK(std::get<InstrumentData>(pasted->score.find(inst)->data).tuning == fx.tuning);
    CHECK(pasted->score.children(Id(), Slot::score_tunings).size() == 2);
}

TEST_CASE("SPEC-001-R-165 SPEC-001-R-217 pasting into another document copies library objects "
          "by value",
          "[model][policy]") {
    Fixture fx;
    const Id roots[] = {fx.perc};
    auto frag = copy_fragment(fx.b.score, roots);
    REQUIRE(frag.has_value());
    // A second document from the same "template": the same kit ID exists but
    // holds a different value.
    Fixture other;
    other.b.set(other.component, Property::component_midi_note, std::int64_t{41});
    auto pasted =
        paste_fragment(other.b.score, *frag, PasteTarget{Id(), Slot::score_players, 0}, {});
    REQUIRE(pasted.has_value());
    CHECK(validate(pasted->score).has_value());
    const Id inst = pasted->score.children(pasted->pasted_roots[0], Slot::player_instruments)[0];
    const Id kit = std::get<InstrumentData>(pasted->score.find(inst)->data).drum_kit;
    CHECK(kit != fx.kit); // not kept: the value differs
    CHECK(pasted->score.children(Id(), Slot::score_drum_kits).size() == 2);
    const Id comp = pasted->score.children(kit, Slot::kit_components)[0];
    CHECK(std::get<DrumComponentData>(pasted->score.find(comp)->data).midi_note == 38);
    // No foreign ID was reused for a new object.
    const std::set<Id> before = ids_of(other.b.score);
    for (const Primitive& p : pasted->primitives) {
        if (const auto* c = std::get_if<CreatePrimitive>(&p)) {
            for (const Object& o : c->subtree) {
                CHECK(before.count(o.id) == 0);
                CHECK(o.id.value() >= other.b.score.allocator().next_value());
            }
        }
    }
    // The same value in the destination: kept.
    auto same = paste_fragment(fx.b.score, *frag, PasteTarget{Id(), Slot::score_players, 0}, {});
    REQUIRE(same.has_value());
    const Id inst2 = same->score.children(same->pasted_roots[0], Slot::player_instruments)[0];
    CHECK(std::get<InstrumentData>(same->score.find(inst2)->data).drum_kit == fx.kit);
}

TEST_CASE("SPEC-001-R-164 copying a flow: player references rebound or dropped",
          "[model][policy]") {
    Fixture fx;
    const Id roots[] = {fx.flow};
    auto frag = copy_fragment(fx.b.score, roots);
    REQUIRE(frag.has_value());
    // Same document: the paste command maps the players and instruments to
    // themselves, so the references stay.
    const RebindMap identity{{fx.player, fx.player},
                             {fx.sax, fx.sax},
                             {fx.perc, fx.perc},
                             {fx.b.first_instrument(fx.sax), fx.b.first_instrument(fx.sax)},
                             {fx.flute, fx.flute}};
    auto same =
        paste_fragment(fx.b.score, *frag, PasteTarget{Id(), Slot::score_flows, 2}, identity);
    REQUIRE(same.has_value());
    CHECK(validate(same->score).has_value());
    const Id f = same->pasted_roots[0];
    CHECK(std::get<FlowData>(same->score.find(f)->data).players.size() == 3);
    CHECK(same->score.children(f, Slot::flow_instrument_changes).size() == 2);
    // Another document, no rebinding (even though ID 1 is a player there
    // too): dropped, and the changes that name them are not pasted.
    Builder empty;
    const Id trumpet = empty.add_player("Trumpet");
    auto other = paste_fragment(empty.score, *frag, PasteTarget{Id(), Slot::score_flows, 0}, {});
    REQUIRE(other.has_value());
    CHECK(validate(other->score).has_value());
    const Id g = other->pasted_roots[0];
    CHECK(std::get<FlowData>(other->score.find(g)->data).players.empty());
    CHECK(other->score.children(g, Slot::flow_instrument_changes).empty());
    // With a rebind map chosen by the paste command (sax -> trumpet).
    const RebindMap rebind{{fx.sax, trumpet},
                           {fx.b.first_instrument(fx.sax), empty.first_instrument(trumpet)},
                           {fx.flute, empty.first_instrument(trumpet)}};
    auto bound =
        paste_fragment(empty.score, *frag, PasteTarget{Id(), Slot::score_flows, 0}, rebind);
    REQUIRE(bound.has_value());
    CHECK(validate(bound->score).has_value());
    const Id h = bound->pasted_roots[0];
    CHECK(std::get<FlowData>(bound->score.find(h)->data).players == std::vector<Id>{trumpet});
    CHECK(bound->score.children(h, Slot::flow_instrument_changes).size() == 2);
}

TEST_CASE("SPEC-001-R-164 copying a mirror staff alone drops its source reference",
          "[model][policy]") {
    Fixture fx;
    const Id roots[] = {fx.mirror};
    auto frag = copy_fragment(fx.b.score, roots);
    REQUIRE(frag.has_value());
    Builder empty;
    const Id p = empty.add_player("Bass");
    auto pasted = paste_fragment(
        empty.score, *frag, PasteTarget{empty.first_instrument(p), Slot::instrument_staves, 1}, {});
    REQUIRE(pasted.has_value());
    const Id st = pasted->pasted_roots[0];
    CHECK_FALSE(std::get<StaffData>(pasted->score.find(st)->data).mirror_source.is_valid());
}

TEST_CASE("SPEC-001-R-164 copy_fragment refuses nested or mixed roots", "[model][policy]") {
    Fixture fx;
    const Id nested[] = {fx.player, fx.instrument};
    CHECK_FALSE(copy_fragment(fx.b.score, nested).has_value());
    const Id mixed[] = {fx.player, fx.flow};
    CHECK_FALSE(copy_fragment(fx.b.score, mixed).has_value());
}
