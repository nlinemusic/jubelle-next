// Tests of key signatures (T-M01-06e; SPEC-001 section 5.12): key values,
// the global key map, local keys, the key in force, written keys and their
// overrides, and the key part of SPEC-001-INV-011.
#include "../structure/structure_support.h"

#include <catch2/catch_test_macros.hpp>

using namespace jm_test;

namespace {

KeySignature custom_key(std::vector<KeyAccidental> accidentals) {
    KeySignature k;
    k.form = KeyForm::custom;
    k.accidentals = std::move(accidentals);
    return k;
}

// StructFixture with a B-flat trumpet (sounding a major second below
// written) taking part in the flow.
struct TrumpetFixture : StructFixture {
    Id trumpet, trumpet_inst, trumpet_staff;
    TrumpetFixture() {
        trumpet = d.add_player("Trumpet", PlayerKind::individual, interval(-1, -2));
        trumpet_inst = d.first_instrument(trumpet);
        trumpet_staff = d.first_staff(trumpet_inst);
        std::vector<Id> players = std::get<FlowData>(d.score.find(flow)->data).players;
        players.push_back(trumpet);
        std::sort(players.begin(), players.end());
        d.set(flow, Property::flow_players, players);
        d.change(flow, trumpet, trumpet_inst, at(0));
        REQUIRE(valid_complete(d.score));
    }
};

KeySignature written(const KeySignature& concert, SpelledInterval t,
                     EnharmonicPolicy p = EnharmonicPolicy::fewer_accidentals) {
    auto w = written_key(concert, t, p);
    REQUIRE(w.has_value());
    return *w;
}

} // namespace

TEST_CASE("SPEC-001-R-108 key signatures: standard (fifths and mode), custom accidentals, open",
          "[model][keys]") {
    StructFixture fx;
    StructDoc& d = fx.d;
    CHECK(creates(d, fx.flow, Slot::flow_key_changes, KeyChangeData{fx.at(1), std_key(-15), {}, {}}));
    CHECK(creates(d, fx.flow, Slot::flow_key_changes, KeyChangeData{fx.at(1), std_key(3, KeyMode::dorian), {}, {}}));
    CHECK(create_error(d, fx.flow, Slot::flow_key_changes, KeyChangeData{fx.at(1), std_key(16), {}, {}}) ==
          ErrorCode::model_precondition);
    const KeySignature microtonal =
        custom_key({KeyAccidental{Letter::B, rat(-1, 2), 4}, KeyAccidental{Letter::E, rat(-1), std::nullopt}});
    const Id custom = d.key(fx.flow, fx.at(1), microtonal);
    CHECK(valid_complete(d.score));
    CHECK(dump(d.score).find("key.key { form=e1 fifths=0 mode=- accidentals=[B(-1/2)4, E(-1/1)-] }") !=
          std::string::npos);
    exact_inverse(d.score, make_set(d.score, custom, Property::key_value, open_key()).value());
    // Each form keeps the other forms' fields at their defaults.
    KeySignature bad = microtonal;
    bad.fifths = 2;
    CHECK(create_error(d, fx.flow, Slot::flow_key_changes, KeyChangeData{fx.at(2), bad, {}, {}}) ==
          ErrorCode::model_precondition);
    CHECK(create_error(d, fx.flow, Slot::flow_key_changes, KeyChangeData{fx.at(2), custom_key({}), {}, {}}) ==
          ErrorCode::model_precondition);
    bad = custom_key({KeyAccidental{Letter::F, rat(4), std::nullopt}});
    CHECK(create_error(d, fx.flow, Slot::flow_key_changes, KeyChangeData{fx.at(2), bad, {}, {}}) ==
          ErrorCode::model_precondition);
    KeySignature open = open_key();
    open.mode = KeyMode::major;
    CHECK(create_error(d, fx.flow, Slot::flow_key_changes, KeyChangeData{fx.at(2), open, {}, {}}) ==
          ErrorCode::model_precondition);
}

TEST_CASE("SPEC-001-R-109 SPEC-001-INV-011 the global key map: changes at bar starts or event "
          "positions; the first bar has a key",
          "[model][keys][invariant]") {
    StructFixture fx;
    StructDoc& d = fx.d;
    d.key(fx.flow, fx.at(1), std_key(2));
    CHECK(valid_complete(d.score));
    // Mid-bar only at an event position.
    {
        StructDoc w(d.score);
        w.key(fx.flow, fx.at(2, rat(1, 4)), std_key(-1));
        CHECK(violates_all(w.score, "SPEC-001-R-109"));
        w.fill(fx.flow, fx.flute_staff, fx.bar(2),
               {chord(nv(quarter), {pitch(Letter::C, 0, 5)}), chord(nv(half, 1), {pitch(Letter::D, 0, 5)})});
        CHECK(valid_complete(w.score));
    }
    // Two changes at one position [confirm].
    {
        StructDoc w(d.score);
        w.key(fx.flow, fx.at(1), std_key(3));
        CHECK(violates_all(w.score, "SPEC-001-R-109"));
    }
    // INV-011: without a key at the first bar (the complete validator).
    {
        StructDoc w(d.score);
        w.apply_plan(plan_delete(w.score, fx.start_key).value());
        CHECK(violates_complete(w.score, "SPEC-001-INV-011"));
        CHECK(validate_all(w.score).has_value()); // [confirm] not in validate_all yet
    }
    // INV-013: a key change in a bar of another flow.
    {
        StructDoc w(d.score);
        const Id other = w.flow({fx.flute}, 1);
        w.key(fx.flow, Anchor{w.bar(other, 0), rat(0), 0}, std_key(1));
        CHECK(violates_all(w.score, "SPEC-001-INV-013"));
    }
    // The key in force.
    auto k = key_at(d.score, fx.flow, fx.upper, fx.at(0, rat(1, 2)));
    REQUIRE(k.has_value());
    CHECK(k->key == std_key(0, KeyMode::major));
    CHECK(k->source == fx.start_key);
    k = key_at(d.score, fx.flow, fx.upper, fx.at(3));
    REQUIRE(k.has_value());
    CHECK(k->key == std_key(2));
    CHECK_FALSE(k->local);
}

TEST_CASE("SPEC-001-R-110 local key changes replace the global key on one staff until the next "
          "local or (when yielding) global change",
          "[model][keys]") {
    StructFixture fx;
    StructDoc& d = fx.d;
    const Id local = d.local_key(fx.flow, fx.flute_staff, fx.at(1), std_key(-2));
    const Id global = d.key(fx.flow, fx.at(2), std_key(4));
    CHECK(valid_complete(d.score));
    auto key = [&](Id staff, std::size_t bar) {
        auto k = key_at(d.score, fx.flow, staff, fx.at(bar));
        REQUIRE(k.has_value());
        return *k;
    };
    CHECK(key(fx.flute_staff, 0).source == fx.start_key);
    CHECK(key(fx.flute_staff, 1).source == local);
    CHECK(key(fx.flute_staff, 1).local);
    CHECK(key(fx.upper, 1).source == fx.start_key); // other staves keep the global key
    CHECK(key(fx.flute_staff, 2).source == global); // it yields to the next global change
    d.set(local, Property::local_key_yields, false);
    CHECK(key(fx.flute_staff, 3).source == local); // until the next local change only
    d.local_key(fx.flow, fx.flute_staff, fx.at(3), open_key());
    CHECK(key(fx.flute_staff, 3).key.form == KeyForm::open);
    // Mid-bar local changes only at an event of the staff; one per position.
    {
        StructDoc w(d.score);
        w.local_key(fx.flow, fx.flute_staff, fx.at(2, rat(1, 2)), std_key(1));
        CHECK(violates_all(w.score, "SPEC-001-R-110"));
        w.fill(fx.flow, fx.flute_staff, fx.bar(2),
               {chord(nv(half), {pitch(Letter::C, 0, 5)}), chord(nv(half), {pitch(Letter::D, 0, 5)})});
        CHECK(valid_complete(w.score));
        w.local_key(fx.flow, fx.flute_staff, fx.at(2, rat(1, 2)), std_key(2));
        CHECK(violates_all(w.score, "SPEC-001-R-110"));
    }
    // A local key in a deleted bar moves to the next bar (SPEC-001-R-211).
    const std::vector<Id> cut{fx.bar(1)};
    const Score after = applied(d.score, plan_delete_bars(d.score, fx.flow, cut).value());
    CHECK(std::get<LocalKeyChangeData>(after.find(local)->data).position.bar == fx.bar(2));
    CHECK(valid_complete(after));
}

TEST_CASE("SPEC-001-R-111 the written key of a transposing instrument is derived and enharmonically "
          "simplified; overrides are stored per instrument and key change",
          "[model][keys]") {
    // Positions on the line of fifths.
    CHECK(interval_fifths(interval(1, 2)).value() == 2);     // major second up
    CHECK(interval_fifths(interval(-1, -2)).value() == -2);  // major second down (B flat)
    CHECK(interval_fifths(interval(-5, -9)).value() == -3);  // major sixth down (E flat alto)
    CHECK(interval_fifths(interval(-4, -7)).value() == -1);  // perfect fifth down (F horn)
    CHECK(interval_fifths(interval(7, 12)).value() == 0);    // octave
    CHECK_FALSE(interval_fifths(SpelledInterval::make(0, rat(1, 2))).has_value());
    const SpelledInterval b_flat = interval(-1, -2);
    const SpelledInterval e_flat = interval(-5, -9);
    const SpelledInterval f_horn = interval(-4, -7);
    CHECK(written(std_key(0), b_flat).fifths == 2);   // concert C: D
    CHECK(written(std_key(-3), b_flat).fifths == -1); // concert E flat: F
    CHECK(written(std_key(4), b_flat).fifths == -6);  // concert E: 6 at a tie, flats for B flat
    CHECK(written(std_key(3), e_flat).fifths == -6);  // concert A: flats for E flat
    CHECK(written(std_key(5), f_horn).fifths == 6);   // concert B: sharps otherwise [confirm]
    CHECK(written(std_key(5), b_flat).fifths == -5);  // 7 sharps -> 5 flats
    CHECK(written(std_key(5), b_flat, EnharmonicPolicy::as_transposed).fifths == 7);
    CHECK(written(std_key(7), interval(7, 12)).fifths == 7); // no transposition: unchanged
    CHECK(written(std_key(-2, KeyMode::minor), b_flat).mode == KeyMode::minor);
    CHECK(written(open_key(), b_flat).form == KeyForm::open);
    const KeySignature custom_written =
        written(custom_key({KeyAccidental{Letter::B, rat(-1), 4}, KeyAccidental{Letter::E, rat(-1), std::nullopt}}),
                b_flat);
    REQUIRE(custom_written.accidentals.size() == 2);
    CHECK(custom_written.accidentals[0].letter == Letter::C);
    CHECK(custom_written.accidentals[0].alteration == rat(0));
    CHECK(custom_written.accidentals[0].octave == 4);
    CHECK(custom_written.accidentals[1].letter == Letter::F);
    CHECK_FALSE(written_key(std_key(0), SpelledInterval::make(0, rat(1, 2)), EnharmonicPolicy::fewer_accidentals)
                    .has_value());

    TrumpetFixture fx;
    StructDoc& d = fx.d;
    d.set(fx.start_key, Property::key_value, std_key(4)); // concert E major
    auto shown = [&](Id staff) {
        auto w = written_key_at(d.score, fx.flow, staff, fx.at(0), EnharmonicPolicy::fewer_accidentals);
        REQUIRE(w.has_value());
        return *w;
    };
    CHECK(shown(fx.flute_staff).fifths == 4);
    CHECK(shown(fx.trumpet_staff).fifths == -6); // G flat
    // A written-key override: force F sharp for the trumpet.
    d.set(fx.start_key, Property::key_written,
          std::vector<WrittenKeyOverride>{WrittenKeyOverride{fx.trumpet_inst, std_key(6)}});
    CHECK(valid_complete(d.score));
    CHECK(shown(fx.trumpet_staff).fifths == 6);
    // An instrument with the "no key signature" policy shows the open key.
    {
        StructDoc w(d.score);
        w.set(fx.trumpet_inst, Property::instrument_key_signature_policy, KeySignaturePolicy::none);
        auto k = written_key_at(w.score, fx.flow, fx.trumpet_staff, fx.at(0), EnharmonicPolicy::fewer_accidentals);
        REQUIRE(k.has_value());
        CHECK(k->form == KeyForm::open);
    }
    // An override for an instrument outside the flow is reported.
    {
        StructDoc w(d.score);
        const Id other = w.add_player("Other");
        std::vector<WrittenKeyOverride> list{WrittenKeyOverride{fx.trumpet_inst, std_key(6)},
                                             WrittenKeyOverride{w.first_instrument(other), std_key(1)}};
        std::sort(list.begin(), list.end(), [](const auto& a, const auto& b) { return a.instrument < b.instrument; });
        w.set(fx.start_key, Property::key_written, list);
        CHECK(violates_all(w.score, "SPEC-001-R-111"));
    }
    // Unsorted override lists are refused.
    CHECK(d.fails_with(make_set(d.score, fx.start_key, Property::key_written,
                                std::vector<WrittenKeyOverride>{WrittenKeyOverride{fx.trumpet_inst, std_key(6)},
                                                                WrittenKeyOverride{fx.flute_inst, std_key(1)}})
                           .value()) == ErrorCode::model_precondition);
    // Deleting the instrument removes its override (nullify) [confirm].
    d.apply_plan(plan_delete(d.score, fx.trumpet).value());
    CHECK(d.get<KeyChangeData>(fx.start_key).written.empty());
    CHECK(valid_complete(d.score));
}
