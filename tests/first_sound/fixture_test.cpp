#include "fixtures.h"
#include <catch2/catch_test_macros.hpp>
#include <array>
#include <cstddef>

using namespace first_sound_test;

TEST_CASE("SPEC-060-R-02 SPEC-060-R-26 all eight listening score fixtures are valid and deterministic",
          "[first_sound][fixture]") {
    struct Golden {
        Study study;
        std::size_t bars, staves, notes, graces;
    };
    constexpr std::array goldens{
        Golden{Study::endings, 5, 1, 5, 0},
        Golden{Study::coda, 8, 1, 8, 0},
        Golden{Study::tempo_hold, 3, 2, 15, 0},
        Golden{Study::ties_tuplets, 2, 1, 7, 0},
        Golden{Study::graces, 2, 1, 9, 4},
        Golden{Study::dynamics, 3, 1, 12, 0},
        Golden{Study::articulations, 2, 1, 6, 0},
        Golden{Study::big_band, 4, 18, 144, 0},
    };
    for (const auto& g : goldens) {
        CAPTURE(static_cast<unsigned>(g.study));
        const Demo demo = make_demo(g.study);
        const auto& score = demo.doc.score;
        REQUIRE(valid_complete(score));
        const std::string before = dump(score);
        CHECK(dump(make_demo(g.study).doc.score) == before);
        CHECK(score.children(demo.flow, Slot::flow_bars).size() == g.bars);
        CHECK(demo.staves.size() == g.staves);
        const auto index = ContentIndex::build(score);
        REQUIRE(index.has_value());
        std::size_t notes = 0;
        std::size_t graces = 0;
        for (const auto& place : index->places()) {
            const auto event_notes = score.children(place.event, Slot::event_notes);
            notes += event_notes.size();
            if (place.grace_slot < 0) {
                graces += event_notes.size();
                CHECK(place.duration == rat(0));
            } else {
                CHECK(place.duration > rat(0));
            }
        }
        CHECK(notes == g.notes);
        CHECK(graces == g.graces);
        CHECK(dump(score) == before);
    }
}

TEST_CASE("SPEC-060-R-11 SPEC-060-R-12 SPEC-060-R-14 prepared navigation model fixtures",
          "[first_sound][fixture]") {
    const Demo demo = make_demo(Study::endings);
    const auto steps = playback_order(demo.doc.score, demo.flow);
    REQUIRE(steps.has_value());
    std::vector<Id> played;
    for (const auto& step : *steps) played.push_back(step.bar);
    CHECK(played == std::vector<Id>{demo.bar(0), demo.bar(1), demo.bar(2), demo.bar(0),
                                   demo.bar(1), demo.bar(3), demo.bar(4)});
    const Demo off = make_demo(Study::endings, false);
    REQUIRE(valid_complete(off.doc.score));
    REQUIRE(off.doc.get<BarData>(off.bar(2)).end_repeat.has_value());
    CHECK_FALSE(off.doc.get<BarData>(off.bar(2)).end_repeat->play);
    // SPEC-060 R-12 goldens for future FS1: off visits 1,2,4,5.
    // The existing model playback_order is not the future FS1 implementation.
    const Demo coda = make_demo(Study::coda);
    const auto jumps = coda.doc.score.children(coda.flow, Slot::flow_jumps);
    REQUIRE(jumps.size() == 1);
    CHECK(coda.doc.get<JumpData>(jumps.front()).kind == JumpKind::dal_segno);
    CHECK(coda.doc.get<JumpData>(jumps.front()).ending == JumpEnding::al_coda);
    CHECK(coda.doc.score.children(coda.flow, Slot::flow_markers).size() == 3);
}

TEST_CASE("SPEC-060-R-27 SPEC-060-R-29 SPEC-060-R-34 precise nested duration and grace fixtures",
          "[first_sound][fixture]") {
    const Demo tied = make_demo(Study::ties_tuplets);
    const auto index = ContentIndex::build(tied.doc.score);
    REQUIRE(index.has_value());
    std::size_t short_events = 0;
    std::size_t ties = 0;
    for (const auto& place : index->places()) {
        if (place.duration == rat(1, 18)) ++short_events;
        for (Id note : tied.doc.score.children(place.event, Slot::event_notes)) {
            if (tied.doc.get<NoteData>(note).tie_target.is_valid()) ++ties;
        }
    }
    CHECK(short_events == 3);
    CHECK(ties == 1);
    const Demo g = make_demo(Study::graces);
    const auto gi = ContentIndex::build(g.doc.score);
    REQUIRE(gi.has_value());
    std::vector<Rational> positions;
    for (const auto& p : gi->places()) if (p.grace_slot < 0) positions.push_back(p.flow_start);
    CHECK(positions == std::vector<Rational>{rat(1, 4), rat(1, 2), rat(1), rat(1)});
}

TEST_CASE("SPEC-060-R-28 SPEC-060-R-30 SPEC-060-R-32 big band fixture has concert pitches and two drum keys",
          "[first_sound][fixture]") {
    const Demo demo = make_demo(Study::big_band);
    const Score& s = demo.doc.score;
    const auto index = ContentIndex::build(s);
    REQUIRE(index.has_value());
    const auto players = s.children(Id(), Slot::score_players);
    REQUIRE(players.size() == 18);
    // Explicit concert-minus-written semitones for alto, tenor, baritone,
    // trumpet; the low-brass and rhythm fixture parts do not transpose here.
    const std::array<std::int64_t, 18> offsets{-9,-9,-14,-14,-21,-2,-2,-2,-2,
                                               0,0,0,0,0,0,0,0,0};
    for (std::size_t i = 0; i < players.size(); ++i) {
        const Id instrument = demo.doc.first_instrument(players[i]);
        CHECK(demo.doc.get<InstrumentData>(instrument).transposition.semitones() == rat(offsets[i]));
    }
    std::size_t snare = 0;
    std::size_t rim = 0;
    std::size_t pitched = 0;
    for (const auto& p : index->places()) {
        for (Id n : s.children(p.event, Slot::event_notes)) {
            const NoteData& note = demo.doc.get<NoteData>(n);
            if (note.kind == PitchKind::unpitched) {
                if (note.variant.is_valid()) {
                    CHECK(demo.doc.get<DrumVariantData>(note.variant).midi_note == 37);
                    ++rim;
                } else {
                    CHECK(demo.doc.get<DrumComponentData>(note.component).midi_note == 38);
                    ++snare;
                }
                CHECK((p.offset == rat(1, 4) || p.offset == rat(3, 4)));
            } else {
                CHECK(note.kind == PitchKind::pitched);
                CHECK((p.offset == rat(0) || p.offset == rat(1, 2)));
                const auto midi = note.pitch.semitone();
                REQUIRE(midi.has_value());
                CHECK((*midi >= rat(48) && *midi <= rat(71)));
                ++pitched;
            }
        }
    }
    CHECK(pitched == 128);
    CHECK(snare == 8);
    CHECK(rim == 8);
}
