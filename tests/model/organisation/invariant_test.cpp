// Tests of the invariant checker (SPEC-001 section 7, R-181, R-205): for each
// in-scope invariant, a document that breaks it is reported with
// E-INVARIANT naming that invariant.
#include "fixture.h"
#include "jubelle/model/testing.h"

#include <catch2/catch_test_macros.hpp>

#include <algorithm>

using namespace jm_test;

namespace {

// validate() fails with E-INVARIANT naming inv.
void rejected_naming(const Score& s, std::string_view inv) {
    CHECK(violates(s, inv));
    auto r = validate(s);
    REQUIRE_FALSE(r.has_value());
    CHECK(r.error().code() == ErrorCode::model_invariant);
}

Score::Parts parts_of(const Score& s) {
    auto p = s.to_parts();
    REQUIRE(p.has_value());
    return *p;
}

Object& object_in(Score::Parts& parts, Id id) {
    auto it = std::find_if(parts.objects.begin(), parts.objects.end(),
                           [id](const Object& o) { return o.id == id; });
    if (it == parts.objects.end()) {
        FAIL("object not in parts");
    }
    return *it;
}

Score rebuilt(const Score::Parts& parts) {
    auto s = Score::from_parts(parts);
    REQUIRE(s.has_value());
    return *s;
}

} // namespace

TEST_CASE("SPEC-001-R-181 the full validator accepts a valid document and lists its checks",
          "[model][invariant]") {
    Fixture fx;
    CHECK(validate(fx.b.score).has_value());
    CHECK(checked_invariants().size() == 11);
    // A document rebuilt from its parts is equal and valid (the load path).
    const Score again = rebuilt(parts_of(fx.b.score));
    CHECK(again == fx.b.score);
    CHECK(validate(again).has_value());
}

TEST_CASE("SPEC-001-INV-001 IDs are unique, non-zero and not beyond the counter",
          "[model][invariant]") {
    Fixture fx;
    {
        auto parts = parts_of(fx.b.score);
        parts.allocator = jubelle::core::IdAllocator::restore(2).value();
        rejected_naming(rebuilt(parts), "SPEC-001-INV-001");
    }
    {
        // Two objects with one ID cannot even be represented: loading refuses.
        auto parts = parts_of(fx.b.score);
        parts.objects.push_back(parts.objects.front());
        auto s = Score::from_parts(parts);
        REQUIRE_FALSE(s.has_value());
        CHECK(invariant_of(s.error()) == "SPEC-001-INV-001");
    }
    {
        auto parts = parts_of(fx.b.score);
        Object zero = object_in(parts, fx.import);
        zero.id = Id();
        parts.objects.push_back(zero);
        CHECK(violates(rebuilt(parts), "SPEC-001-INV-001"));
    }
}

TEST_CASE("SPEC-001-INV-002 every object has exactly one owner and ownership is a tree",
          "[model][invariant]") {
    Fixture fx;
    {
        // Orphan: an object that no list names.
        auto parts = parts_of(fx.b.score);
        auto& list = parts.root_children[static_cast<std::size_t>(Slot::score_import_records)];
        list.clear();
        rejected_naming(rebuilt(parts), "SPEC-001-INV-002");
    }
    {
        // Listed twice.
        auto parts = parts_of(fx.b.score);
        auto& list = parts.root_children[static_cast<std::size_t>(Slot::score_tunings)];
        list.push_back(list.front());
        rejected_naming(rebuilt(parts), "SPEC-001-INV-002");
    }
    {
        // A cycle: the group becomes a subgroup of its own subgroup.
        auto parts = parts_of(fx.b.score);
        parts.root_children[static_cast<std::size_t>(Slot::score_player_groups)].clear();
        Object& g = object_in(parts, fx.group);
        g.parent = fx.subgroup;
        g.slot = Slot::group_subgroups;
        std::get<PlayerGroupData>(object_in(parts, fx.subgroup).data).subgroups = {fx.group};
        rejected_naming(rebuilt(parts), "SPEC-001-INV-002");
    }
    {
        // The owner's list and the object's recorded owner disagree.
        auto parts = parts_of(fx.b.score);
        object_in(parts, fx.staff2).parent = fx.flute;
        rejected_naming(rebuilt(parts), "SPEC-001-INV-002");
    }
    {
        // A list naming a missing object.
        auto parts = parts_of(fx.b.score);
        parts.root_children[0].push_back(Id::from_value(999999));
        auto s = rebuilt(parts);
        CHECK(violates(s, "SPEC-001-INV-002"));
    }
}

TEST_CASE("SPEC-001-INV-003 every reference resolves to a live object of the declared kind",
          "[model][invariant]") {
    Fixture fx;
    // A raw Delete (without the deletion policies) leaves a dangling
    // reference: the transaction would be rejected.
    auto del = make_delete(fx.b.score, fx.tuning2);
    REQUIRE(del.has_value());
    Builder b(fx.b.score);
    b.set(fx.instrument, Property::instrument_tuning, fx.tuning2);
    b.apply(make_delete(b.score, fx.tuning2).value());
    rejected_naming(b.score, "SPEC-001-INV-003");
    // Wrong kind.
    Builder c(fx.b.score);
    c.set(fx.mirror, Property::staff_mirror_source, fx.instrument);
    rejected_naming(c.score, "SPEC-001-INV-003");
}

TEST_CASE("SPEC-001-INV-004 the reverse-reference index equals a fresh computation",
          "[model][invariant]") {
    Fixture fx;
    CHECK_FALSE(violates(fx.b.score, "SPEC-001-INV-004"));
    auto broken = testing::with_extra_referrer(fx.b.score, fx.kit, fx.staff);
    REQUIRE(broken.has_value());
    rejected_naming(*broken, "SPEC-001-INV-004");
}

TEST_CASE("SPEC-001-INV-005 instruments have staves; line counts fit the staff type",
          "[model][invariant]") {
    Fixture fx;
    {
        Builder b(fx.b.score);
        const Id only = b.score.children(fx.flute, Slot::instrument_staves)[0];
        b.apply(make_delete(b.score, only).value());
        rejected_naming(b.score, "SPEC-001-INV-005");
    }
    {
        Builder b(fx.b.score);
        StaffTypeSpec perc;
        perc.kind = StaffKind::percussion;
        b.set(fx.staff2, Property::staff_type, perc);
        b.set(fx.staff2, Property::staff_line_count, std::int64_t{6});
        rejected_naming(b.score, "SPEC-001-INV-005");
    }
    {
        Builder b(fx.b.score);
        b.set(fx.staff, Property::staff_line_count, std::int64_t{0});
        rejected_naming(b.score, "SPEC-001-INV-005");
    }
    {
        // A tablature staff's line count must equal its tuning's string count.
        Builder b(fx.b.score);
        b.set(fx.mirror, Property::staff_line_count, std::int64_t{4});
        rejected_naming(b.score, "SPEC-001-INV-005");
    }
    {
        // A tablature staff needs a tuning on its instrument.
        Builder b(fx.b.score);
        b.set(fx.instrument, Property::instrument_tuning, Id());
        rejected_naming(b.score, "SPEC-001-INV-005");
    }
}

TEST_CASE("SPEC-001-INV-006 instrument changes name the player's own instruments",
          "[model][invariant]") {
    Fixture fx;
    {
        Builder b(fx.b.score);
        b.set(fx.change, Property::change_instrument, fx.instrument); // the guitarist's
        rejected_naming(b.score, "SPEC-001-INV-006");
    }
    {
        Builder b(fx.b.score);
        b.set(fx.flow, Property::flow_players, std::vector<Id>{fx.player, fx.perc});
        rejected_naming(b.score, "SPEC-001-INV-006"); // sax no longer takes part
    }
    {
        // percussion-multi players are excluded (SPEC-001-R-017).
        Builder b(fx.b.score);
        b.add_change(fx.flow, fx.perc, b.first_instrument(fx.perc));
        CHECK_FALSE(violates(b.score, "SPEC-001-INV-006"));
    }
}

TEST_CASE("SPEC-001-INV-007 a mirror staff's source is a non-mirror staff of the same instrument",
          "[model][invariant]") {
    Fixture fx;
    {
        Builder b(fx.b.score);
        const Id flute_staff = b.score.children(fx.flute, Slot::instrument_staves)[0];
        b.set(fx.mirror, Property::staff_mirror_source, flute_staff);
        rejected_naming(b.score, "SPEC-001-INV-007");
    }
    {
        Builder b(fx.b.score);
        b.set(fx.staff2, Property::staff_mirror_source, fx.mirror); // mirror of a mirror
        rejected_naming(b.score, "SPEC-001-INV-007");
    }
    {
        Builder b(fx.b.score);
        b.set(fx.staff2, Property::staff_mirror_source, fx.staff2); // itself
        rejected_naming(b.score, "SPEC-001-INV-007");
    }
}

TEST_CASE("SPEC-001-INV-008 a flow's players are score players", "[model][invariant]") {
    Fixture fx;
    Builder b(fx.b.score);
    std::vector<Id> players{fx.player, fx.sax, fx.perc, fx.flute};
    std::sort(players.begin(), players.end());
    b.set(fx.flow, Property::flow_players, players); // an instrument is not a player
    rejected_naming(b.score, "SPEC-001-INV-008");
}

TEST_CASE("SPEC-001-INV-009 stored rationals are normalised with a positive denominator",
          "[model][invariant]") {
    // The Rational type normalises on construction, so an unnormalised value
    // cannot be stored: the invariant cannot be broken through the model's
    // interface, and the checker confirms it for every stored rational.
    CHECK(Rational::make(2, -4).value() == rat(-1, 2));
    CHECK(Rational::make(2, -4).value().den() == 2);
    Fixture fx;
    Builder b(fx.b.score);
    b.set(fx.staff, Property::staff_size_factor, Rational::make(6, 8).value());
    CHECK(std::get<StaffData>(b.score.find(fx.staff)->data).size_factor.num() == 3);
    CHECK_FALSE(violates(b.score, "SPEC-001-INV-009"));
}

TEST_CASE("SPEC-001-INV-025 stored concert pitches lie within C-1 to G9", "[model][invariant]") {
    CHECK(concert_pitch_in_range(pitch(Letter::C, 0, -1)));
    CHECK(concert_pitch_in_range(pitch(Letter::G, 0, 9)));
    CHECK_FALSE(concert_pitch_in_range(pitch(Letter::C, -1, -1))); // below MIDI 0
    CHECK_FALSE(concert_pitch_in_range(pitch(Letter::A, 0, 9)));
    CHECK_FALSE(concert_pitch_in_range(pitch(Letter::G, 1, 9)));
    Fixture fx;
    {
        Builder b(fx.b.score);
        b.set(fx.tuning2, Property::tuning_strings,
              std::vector<TuningString>{{pitch(Letter::C, 0, 10), 0}});
        rejected_naming(b.score, "SPEC-001-INV-025");
    }
    {
        Builder b(fx.b.score);
        b.set(fx.flute, Property::instrument_ranges,
              std::optional<InstrumentRanges>(
                  InstrumentRanges{pitch(Letter::B, 0, -2), pitch(Letter::C, 0, 7),
                                   pitch(Letter::C, 0, 4), pitch(Letter::C, 0, 6)}));
        rejected_naming(b.score, "SPEC-001-INV-025");
    }
}

TEST_CASE("SPEC-001-R-014 group members are adjacent; subgroups lie inside their group",
          "[model][invariant]") {
    Fixture fx;
    {
        Builder b(fx.b.score);
        b.set(fx.group, Property::group_members, std::vector<Id>{fx.player, fx.perc});
        rejected_naming(b.score, "SPEC-001-R-014");
    }
    {
        Builder b(fx.b.score);
        b.set(fx.subgroup, Property::group_members, std::vector<Id>{fx.perc});
        b.set(fx.group, Property::group_members, std::vector<Id>{fx.player, fx.sax});
        rejected_naming(b.score, "SPEC-001-R-014");
    }
}
