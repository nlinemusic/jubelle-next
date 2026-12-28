// Tests of the primitive mutations and their inverses (SPEC-001 section 8.1).
#include "fixture.h"

#include <catch2/catch_test_macros.hpp>
#include <set>

using namespace jm_test;

namespace {

// apply(p) then apply(inverse(p)) gives back the start, exactly
// (SPEC-001-R-200), and the start value itself is untouched.
void check_inverse(const Score& start, const Primitive& p) {
    const std::string before = dump(start);
    auto after = apply_primitive(start, p);
    REQUIRE(after.has_value());
    CHECK(dump(start) == before); // the old value is unchanged
    auto inv = inverse(p);
    REQUIRE(inv.has_value());
    REQUIRE(inv->has_value());
    auto back = apply_primitive(*after, **inv);
    REQUIRE(back.has_value());
    CHECK(*back == start);
    CHECK(dump(*back) == before);
    // And the inverse of the inverse is the primitive again.
    auto inv2 = inverse(**inv);
    REQUIRE(inv2.has_value());
    CHECK(**inv2 == p);
}

} // namespace

TEST_CASE("SPEC-001-R-168 SPEC-001-R-200 Set: apply then inverse restores every property",
          "[model][primitive]") {
    Fixture fx;
    std::set<Property> covered;
    for (const auto& [id, prop, value] : fx.alternatives()) {
        auto set = make_set(fx.b.score, id, prop, value);
        REQUIRE(set.has_value());
        CHECK_FALSE(set->old_value == set->new_value);
        check_inverse(fx.b.score, *set);
        covered.insert(prop);
    }
    CHECK(covered.size() == property_count);
}

TEST_CASE("SPEC-001-R-168 SPEC-001-R-200 Delete and Create: apply then inverse for every kind",
          "[model][primitive]") {
    Fixture fx;
    std::set<ObjectKind> kinds;
    fx.b.score.for_each_object([&](const ObjectRef& o) {
        auto del = make_delete(fx.b.score, o.id);
        REQUIRE(del.has_value());
        check_inverse(fx.b.score, *del); // Delete, then Create restores
        // And the other way round: from the state without the object,
        // Create then Delete restores.
        auto without = apply_primitive(fx.b.score, *del);
        REQUIRE(without.has_value());
        auto create = inverse(*del);
        REQUIRE(create.has_value());
        check_inverse(*without, **create);
        kinds.insert(o.kind());
    });
    CHECK(kinds.size() == object_kind_count);
}

TEST_CASE("SPEC-001-R-168 SPEC-001-R-200 Move: apply then inverse, within and across owners",
          "[model][primitive]") {
    Fixture fx;
    const Score& s = fx.b.score;
    const MovePrimitive moves[] = {
        make_move(s, fx.sax, Id(), Slot::score_players, 0).value(),             // reorder players
        make_move(s, fx.flute, fx.player, Slot::player_instruments, 0).value(), // across players
        make_move(s, fx.staff2, fx.flute, Slot::instrument_staves, 1).value(), // across instruments
        make_move(s, fx.subgroup, Id(), Slot::score_player_groups, 1).value(), // un-nest a group
        make_move(s, fx.change, fx.flow, Slot::flow_instrument_changes, 1).value(),
        make_move(s, fx.tuning2, Id(), Slot::score_tunings, 0).value(),
        make_move(s, fx.flow, Id(), Slot::score_flows, 1).value(),
    };
    for (const MovePrimitive& m : moves) {
        check_inverse(s, m);
        auto moved = apply_primitive(s, m);
        REQUIRE(moved.has_value());
        CHECK(moved->find(m.id) != nullptr); // same ID after the move (SPEC-001-R-157)
        CHECK(moved->find(m.id)->parent == m.new_parent);
    }
}

TEST_CASE("SPEC-001-R-168 AllocateIds advances the counter and has no inverse",
          "[model][primitive]") {
    Fixture fx;
    const auto next = fx.b.score.allocator().next_value();
    auto after = apply_primitive(fx.b.score, AllocateIdsPrimitive{5});
    REQUIRE(after.has_value());
    CHECK(after->allocator().next_value() == next + 5);
    CHECK(canonically_equal(*after, fx.b.score, CompareAllocator::no, CompareSaveStamps::yes));
    auto inv = inverse(AllocateIdsPrimitive{5});
    REQUIRE(inv.has_value());
    CHECK_FALSE(inv->has_value());
    CHECK_FALSE(apply_primitive(fx.b.score, AllocateIdsPrimitive{0}).has_value());
}

TEST_CASE("SPEC-001-R-169 primitives check their preconditions", "[model][primitive]") {
    Fixture fx;
    const Score& s = fx.b.score;
    const std::string before = dump(s);
    auto rejects = [&](const Primitive& p) {
        auto r = apply_primitive(s, p);
        REQUIRE_FALSE(r.has_value());
        CHECK(r.error().code() == ErrorCode::model_precondition);
    };
    // Set: wrong old value, wrong type, property of another kind, root
    // property on an object, missing object.
    auto set = make_set(s, fx.player, Property::player_name_full, std::string("X")).value();
    SetPrimitive stale = set;
    stale.old_value = std::string("not the current name");
    rejects(stale);
    SetPrimitive wrong_type = set;
    wrong_type.new_value = std::int64_t{3};
    rejects(wrong_type);
    rejects(
        SetPrimitive{fx.staff, Property::player_name_full, std::string("Staff"), std::string("X")});
    rejects(SetPrimitive{fx.player, Property::score_title, std::optional<std::string>(),
                         std::optional<std::string>("T")});
    rejects(SetPrimitive{Id::from_value(424242), Property::player_name_full, std::string(),
                         std::string("X")});
    // Delete: missing, stale recorded subtree, stale index.
    auto del = make_delete(s, fx.staff2).value();
    rejects(DeletePrimitive{Id::from_value(424242), Id(), Slot::score_players, 0, {}});
    DeletePrimitive stale_sub = del;
    std::get<StaffData>(stale_sub.subtree[0].data).line_count = 3;
    rejects(stale_sub);
    DeletePrimitive stale_index = del;
    stale_index.index = 0;
    rejects(stale_index);
    // Create: owner without that slot, wrong child kind, index past the end,
    // live ID, subtree not matching its child lists.
    const Id fresh = Id::from_value(s.allocator().next_value());
    auto with_alloc = apply_primitive(s, AllocateIdsPrimitive{2}).value();
    PlayerData pd;
    auto rejects_on = [&](const Score& on, const Primitive& p) {
        auto r = apply_primitive(on, p);
        REQUIRE_FALSE(r.has_value());
        CHECK(r.error().code() == ErrorCode::model_precondition);
    };
    rejects_on(with_alloc, CreatePrimitive{fx.staff,
                                           Slot::player_instruments,
                                           0,
                                           {Object{fresh, fx.staff, Slot::player_instruments,
                                                   InstrumentData{}}}});
    rejects_on(with_alloc, CreatePrimitive{Id(),
                                           Slot::score_players,
                                           0,
                                           {Object{fresh, Id(), Slot::score_players, FlowData{}}}});
    rejects_on(with_alloc,
               CreatePrimitive{
                   Id(), Slot::score_players, 99, {Object{fresh, Id(), Slot::score_players, pd}}});
    rejects_on(with_alloc, CreatePrimitive{Id(),
                                           Slot::score_players,
                                           0,
                                           {Object{fx.player, Id(), Slot::score_players, pd}}});
    PlayerData lists_child;
    lists_child.instruments = {Builder::next(fresh, 1)};
    rejects_on(
        with_alloc,
        CreatePrimitive{
            Id(), Slot::score_players, 0, {Object{fresh, Id(), Slot::score_players, lists_child}}});
    // Move: stale old index, index past the end, into its own subtree, into
    // a slot of the wrong kind.
    auto mv = make_move(s, fx.subgroup, Id(), Slot::score_player_groups, 0).value();
    MovePrimitive stale_move = mv;
    stale_move.old_index = 5;
    rejects(stale_move);
    MovePrimitive far = mv;
    far.new_index = 9;
    rejects(far);
    rejects(make_move(s, fx.group, fx.subgroup, Slot::group_subgroups, 0).value());
    rejects(make_move(s, fx.staff, fx.sax, Slot::player_instruments, 0).value());
    // Nothing changed the fixture (SPEC-001-R-179: a failure has no effect).
    CHECK(dump(s) == before);
}

TEST_CASE("SPEC-001-R-179 errors carry a stable code and the object as location",
          "[model][primitive]") {
    Fixture fx;
    auto r =
        apply_primitive(fx.b.score, SetPrimitive{Id::from_value(424242), Property::player_name_full,
                                                 std::string(), std::string("X")});
    REQUIRE_FALSE(r.has_value());
    CHECK(r.error().id() == "model.E-PRECONDITION");
    bool located = false;
    for (const auto& c : r.error().context()) {
        if (c.kind == jubelle::core::ContextKind::object) {
            located = std::get<std::uint64_t>(c.value) == 424242;
        }
    }
    CHECK(located);
}
