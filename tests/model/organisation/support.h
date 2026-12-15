// Test support for the organisation model (T-M01-06b): builds small scores
// through the primitives, as editing commands will.
#pragma once

#include "jubelle/model/dump.h"
#include "jubelle/model/edit.h"
#include "jubelle/model/primitive.h"
#include "jubelle/model/score.h"
#include "jubelle/model/validate.h"

#include <algorithm>
#include <array>
#include <catch2/catch_test_macros.hpp>
#include <cstdint>
#include <string>
#include <vector>

namespace jm_test {

using namespace jubelle::model;
using jubelle::core::ErrorCode;
using jubelle::core::Id;
using jubelle::core::Rational;

inline DocumentId doc_id(std::uint8_t seed = 1) {
    std::array<std::uint8_t, 16> b{};
    for (std::size_t i = 0; i < b.size(); ++i) {
        b[i] = static_cast<std::uint8_t>(seed * 31u + i * 7u);
    }
    return DocumentId::from_random_bytes(b);
}

inline Rational rat(std::int64_t n, std::int64_t d = 1) {
    return Rational::make(n, d).value();
}

inline SpelledPitch pitch(Letter l, std::int64_t alt, std::int32_t octave) {
    return SpelledPitch::make(l, rat(alt), octave).value();
}

inline SpelledInterval interval(std::int64_t steps, std::int64_t semitones) {
    return SpelledInterval::make(steps, rat(semitones));
}

// The invariant named by an E-INVARIANT error, or "" for another error.
inline std::string invariant_of(const jubelle::core::Error& e) {
    if (e.code() != ErrorCode::model_invariant) {
        return "";
    }
    for (const auto& p : e.params()) {
        if (p.name.view() == "invariant") {
            return std::string(std::get<jubelle::core::StaticText>(p.value).view());
        }
    }
    return "";
}

// True if find_violations reports `inv`.
inline bool violates(const Score& s, std::string_view inv) {
    auto v = find_violations(s);
    REQUIRE(v.has_value());
    for (const Violation& x : *v) {
        if (x.invariant.view() == inv) {
            return true;
        }
    }
    return false;
}

inline std::string dump(const Score& s) {
    auto d = canonical_dump(s);
    REQUIRE(d.has_value());
    return *d;
}

// Builds a score through primitives; every step must succeed.
class Builder {
public:
    Score score;
    std::vector<Primitive> log; // every primitive applied, in order

    Builder() : score(Score::create(doc_id()).value()) {}
    explicit Builder(Score s) : score(std::move(s)) {}

    void apply(Primitive p) {
        auto next = apply_primitive(score, p);
        if (!next) {
            FAIL("primitive failed: "
                 << next.error().id() << " "
                 << (next.error().context().empty()
                         ? std::string_view()
                         : std::get<jubelle::core::StaticText>(next.error().context().front().value)
                               .view()));
        }
        score = std::move(next).value();
        log.push_back(std::move(p));
    }

    Id allocate(std::uint64_t n) {
        const Id first = Id::from_value(score.allocator().next_value());
        apply(AllocateIdsPrimitive{n});
        return first;
    }

    static Id next(Id id, std::uint64_t k) { return Id::from_value(id.value() + k); }

    // A player with one instrument with one standard staff.
    Id add_player(const std::string& name, PlayerKind kind = PlayerKind::individual,
                  SpelledInterval transposition = {}) {
        const Id p = allocate(3);
        const Id i = next(p, 1);
        const Id st = next(p, 2);
        PlayerData pd;
        pd.name_full = name;
        pd.name_short = name.substr(0, 3) + ".";
        pd.kind = kind;
        pd.instruments = {i};
        InstrumentData id;
        id.type_id = "test." + name;
        id.name_full = name;
        id.name_short = pd.name_short;
        id.transposition = transposition;
        id.staves = {st};
        StaffData sd;
        const std::size_t at = score.children(Id(), Slot::score_players).size();
        apply(CreatePrimitive{Id(),
                              Slot::score_players,
                              at,
                              {Object{p, Id(), Slot::score_players, pd},
                               Object{i, p, Slot::player_instruments, id},
                               Object{st, i, Slot::instrument_staves, sd}}});
        return p;
    }

    // Another instrument (with one staff) for a player; returns the instrument.
    Id add_instrument(Id player, const std::string& name, SpelledInterval transposition = {}) {
        const Id i = allocate(2);
        const Id st = next(i, 1);
        InstrumentData id;
        id.type_id = "test." + name;
        id.name_full = name;
        id.name_short = name.substr(0, 3) + ".";
        id.transposition = transposition;
        id.staves = {st};
        const std::size_t at = score.children(player, Slot::player_instruments).size();
        apply(CreatePrimitive{player,
                              Slot::player_instruments,
                              at,
                              {Object{i, player, Slot::player_instruments, id},
                               Object{st, i, Slot::instrument_staves, StaffData{}}}});
        return i;
    }

    Id add_staff(Id instrument, StaffData data = {}) {
        const Id st = allocate(1);
        const std::size_t at = score.children(instrument, Slot::instrument_staves).size();
        apply(CreatePrimitive{instrument,
                              Slot::instrument_staves,
                              at,
                              {Object{st, instrument, Slot::instrument_staves, std::move(data)}}});
        return st;
    }

    Id first_instrument(Id player) const {
        return score.children(player, Slot::player_instruments)[0];
    }
    Id first_staff(Id instrument) const {
        return score.children(instrument, Slot::instrument_staves)[0];
    }

    Id add_flow(std::vector<Id> players, const std::string& title = "Flow") {
        std::sort(players.begin(), players.end());
        const Id f = allocate(1);
        FlowData fd;
        fd.title = title;
        fd.players = std::move(players);
        const std::size_t at = score.children(Id(), Slot::score_flows).size();
        apply(
            CreatePrimitive{Id(), Slot::score_flows, at, {Object{f, Id(), Slot::score_flows, fd}}});
        return f;
    }

    Id add_change(Id flow, Id player, Id instrument, Rational offset = Rational()) {
        const Id c = allocate(1);
        InstrumentChangeData cd;
        cd.player = player;
        cd.instrument = instrument;
        cd.position = Anchor{Id::from_value(1000000), offset, 0};
        const std::size_t at = score.children(flow, Slot::flow_instrument_changes).size();
        apply(CreatePrimitive{flow,
                              Slot::flow_instrument_changes,
                              at,
                              {Object{c, flow, Slot::flow_instrument_changes, cd}}});
        return c;
    }

    Id add_group(std::vector<Id> members, const std::string& name = "Group", Id parent = Id()) {
        const Id g = allocate(1);
        PlayerGroupData gd;
        gd.name = name;
        gd.members = std::move(members);
        const Slot slot = parent.is_valid() ? Slot::group_subgroups : Slot::score_player_groups;
        const std::size_t at = score.children(parent, slot).size();
        apply(CreatePrimitive{parent, slot, at, {Object{g, parent, slot, gd}}});
        return g;
    }

    // A kit with one component (snare, MIDI 38) with one variant (rim shot).
    Id add_kit() {
        const Id k = allocate(3);
        const Id c = next(k, 1);
        const Id v = next(k, 2);
        DrumComponentData cd;
        cd.name = "Snare";
        cd.short_name = "S.D.";
        cd.category = StemExportCategory{StemExportCategoryKind::snare, ""};
        cd.staff_position = 1;
        cd.variants = {v};
        DrumVariantData vd;
        vd.name = "Rim shot";
        vd.notehead = "noteheadXBlack";
        vd.midi_note = 37;
        const std::size_t at = score.children(Id(), Slot::score_drum_kits).size();
        apply(CreatePrimitive{Id(),
                              Slot::score_drum_kits,
                              at,
                              {Object{k, Id(), Slot::score_drum_kits, DrumKitData{{c}}},
                               Object{c, k, Slot::kit_components, cd},
                               Object{v, c, Slot::component_variants, vd}}});
        return k;
    }

    // Standard six-string guitar tuning (E4 B3 G3 D3 A2 E2), 22 frets.
    Id add_tuning() {
        const Id t = allocate(1);
        TuningData td;
        td.strings = {{pitch(Letter::E, 0, 4), 0}, {pitch(Letter::B, 0, 3), 0},
                      {pitch(Letter::G, 0, 3), 0}, {pitch(Letter::D, 0, 3), 0},
                      {pitch(Letter::A, 0, 2), 0}, {pitch(Letter::E, 0, 2), 0}};
        td.frets = 22;
        const std::size_t at = score.children(Id(), Slot::score_tunings).size();
        apply(CreatePrimitive{
            Id(), Slot::score_tunings, at, {Object{t, Id(), Slot::score_tunings, td}}});
        return t;
    }

    void set(Id id, Property p, PropertyValue v) {
        auto prim = make_set(score, id, p, std::move(v));
        REQUIRE(prim.has_value());
        apply(*prim);
    }
};

} // namespace jm_test
