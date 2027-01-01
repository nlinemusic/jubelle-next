// Original synthetic scores for first-sound listening and future plan tests.
// This is test support: no performance, audio, device, or import implementation.
#pragma once

#include "../model/structure/structure_support.h"

#include <array>
#include <string_view>
#include <vector>

namespace first_sound_test {
using namespace jm_test;

enum class Study : std::uint8_t {
    endings, coda, tempo_hold, ties_tuplets, graces, dynamics, articulations, big_band
};

struct Demo {
    StructDoc doc;
    Id flow;
    std::vector<Id> staves;
    explicit Demo(std::uint8_t seed) : doc(Score::create(doc_id(seed)).value()) {}

    Id bar(std::size_t i) const { return doc.bar(flow, i); }
    Anchor at(std::size_t i, Rational offset = rat(0)) const { return {bar(i), offset, 0}; }
    Anchor end(std::size_t i) const { return at(i, rat(1)); }
    void setup(std::vector<Id> players, std::size_t bars) {
        flow = doc.flow(players, bars);
        for (Id p : players) {
            staves.push_back(doc.first_staff(doc.first_instrument(p)));
        }
        doc.key(flow, at(0), std_key(0, KeyMode::major));
        doc.tempo(flow, at(0), 120);
    }
    std::vector<Id> fill(std::size_t staff, std::size_t b, std::vector<Item> items) {
        return doc.fill(flow, staves.at(staff), bar(b), std::move(items));
    }
};

inline Item tone(BaseValue value, Letter letter, std::int32_t octave = 4,
                 std::int64_t alteration = 0) {
    return chord(nv(value), {pitch(letter, alteration, octave)});
}

inline void regular_notes(Demo& demo, std::size_t bars) {
    constexpr std::array letters{Letter::C, Letter::F, Letter::D, Letter::A,
                                 Letter::E, Letter::B, Letter::G, Letter::C};
    for (std::size_t i = 0; i < bars; ++i) {
        demo.fill(0, i, {tone(half, letters.at(i)), rest(nv(half))});
    }
}

inline Demo make_demo(Study study, bool repeats_enabled = true) {
    Demo demo(static_cast<std::uint8_t>(20u + static_cast<unsigned>(study)));
    StructDoc& d = demo.doc;
    if (study == Study::big_band) {
        std::vector<Id> players;
        for (std::size_t i = 0; i < 18; ++i) {
            const std::string number = std::to_string(i + 1);
            const bool alto = i < 2;
            const bool tenor = i >= 2 && i < 4;
            const bool bari = i == 4;
            const bool trumpet = i >= 5 && i < 9;
            const bool trombone = i >= 9 && i < 13;
            const SpelledInterval trans = alto ? interval(-5, -9) :
                tenor ? interval(-8, -14) : bari ? interval(-12, -21) :
                trumpet ? interval(-1, -2) : SpelledInterval{};
            const std::string family = alto ? "Alto sax " : tenor ? "Tenor sax " :
                bari ? "Baritone sax " : trumpet ? "Trumpet " :
                trombone ? "Trombone " : "Rhythm ";
            const std::array<std::string_view, 5> rhythm{"Guitar", "Piano", "Bass", "Aux percussion", "Drums"};
            const Id player = d.add_player(i < 13 ? family + number : std::string(rhythm.at(i - 13)),
                                           PlayerKind::individual, trans);
            const Id inst = d.first_instrument(player);
            d.set(inst, Property::instrument_family,
                  i < 5 ? InstrumentFamily::woodwind :
                  i < 13 ? InstrumentFamily::brass :
                  i == 14 ? InstrumentFamily::keyboards :
                  i < 16 ? InstrumentFamily::plucked : InstrumentFamily::percussion);
            if (i >= 16) {
                const Id kit = d.add_kit();
                d.set(inst, Property::instrument_drum_kit, kit);
                StaffTypeSpec type;
                type.kind = StaffKind::percussion;
                d.set(d.first_staff(inst), Property::staff_type, type);
            }
            players.push_back(player);
        }
        demo.setup(players, 4);
        constexpr std::array harmony{Letter::C, Letter::E, Letter::G, Letter::B};
        for (std::size_t staff = 0; staff < players.size(); ++staff) {
            for (std::size_t b = 0; b < 4; ++b) {
                if (staff >= 16) {
                    const Id inst = d.first_instrument(players.at(staff));
                    const Id kit = d.get<InstrumentData>(inst).drum_kit;
                    NoteData drum;
                    drum.kind = PitchKind::unpitched;
                    drum.component = d.score.children(kit, Slot::kit_components).front();
                    if (staff == 16) {
                        drum.variant = d.score.children(drum.component, Slot::component_variants).front();
                    }
                    demo.fill(staff, b, {rest(nv(quarter)), note_item(nv(quarter), drum),
                                         rest(nv(quarter)), note_item(nv(quarter), drum)});
                } else {
                    const auto oct = static_cast<std::int32_t>(staff < 9 ? 4 : 3);
                    const Letter letter = harmony.at((staff + b) % harmony.size());
                    demo.fill(staff, b, {tone(quarter, letter, oct), rest(nv(quarter)),
                                         tone(quarter, letter, oct), rest(nv(quarter))});
                }
            }
        }
        return demo;
    }
    const Id player = d.add_player("Test flute");
    if (study == Study::endings) {
        demo.setup({player}, 5);
        regular_notes(demo, 5);
        d.start_repeat(demo.bar(0));
        d.end_repeat(demo.bar(2), 2, repeats_enabled);
        d.volta(demo.flow, demo.at(2), demo.at(3), {1});
        d.volta(demo.flow, demo.at(3), demo.at(4), {2});
    } else if (study == Study::coda) {
        demo.setup({player}, 8);
        regular_notes(demo, 8);
        const Id segno = d.marker(demo.flow, demo.at(2), MarkerKind::segno, "segno");
        const Id to = d.marker(demo.flow, demo.end(3), MarkerKind::to_coda, "to");
        const Id coda = d.marker(demo.flow, demo.at(6), MarkerKind::coda, "coda");
        d.jump(demo.flow, jump_data(demo.end(5), JumpKind::dal_segno, JumpEnding::al_coda,
                                    segno, to, coda));
    } else if (study == Study::tempo_hold) {
        const Id partner = d.add_player("Test bass");
        demo.setup({player, partner}, 3);
        regular_notes(demo, 3);
        for (std::size_t b = 0; b < 3; ++b) {
            demo.fill(1, b, {tone(quarter, Letter::C, 3), tone(quarter, Letter::G, 3),
                             tone(quarter, Letter::D, 3), tone(quarter, Letter::F, 3)});
        }
        TempoChange rit;
        rit.target = TempoTarget{TempoTargetKind::absolute, rat(60)};
        d.span(demo.flow, spanner_data(rit, time_ends(demo.at(0), demo.at(1)), SpannerScope::system));
        const auto event = demo.fill(0, 2, {tone(whole, Letter::D)});
        AttachmentData fermata = att(Articulation{ArticulationKind::fermata});
        fermata.playback = {{std::string(fermata_added_seconds), rat(1, 2)},
                            {std::string(fermata_pause_after), rat(1, 4)}};
        d.attach(event.front(), fermata);
    } else if (study == Study::ties_tuplets) {
        demo.setup({player}, 2);
        const auto first = demo.fill(0, 0, {rest(nv(half)), tone(half, Letter::G)});
        // A quarter-triplet in the second half of bar two; inside it an eighth
        // triplet occupies one quarter of the outer written duration.
        Item inner = tuplet(3, 2, nv(eighth), {tone(eighth, Letter::A),
            tone(eighth, Letter::B), tone(eighth, Letter::D, 5)});
        Item outer = tuplet(3, 2, nv(quarter), {inner, tone(quarter, Letter::F),
                                                tone(quarter, Letter::E)});
        const auto second = demo.fill(0, 1, {tone(half, Letter::G), outer});
        d.set(d.notes(first.back()).front(), Property::note_tie_target,
              d.notes(second.front()).front());
    } else if (study == Study::graces) {
        demo.setup({player}, 2);
        auto slash = with_grace(tone(quarter, Letter::D), GracePosition::before,
                               {tone(eighth, Letter::C)});
        auto plain = with_grace(tone(quarter, Letter::F), GracePosition::before,
                               {tone(eighth, Letter::E)});
        auto after = with_grace(tone(quarter, Letter::A), GracePosition::after,
                               {tone(sixteenth, Letter::G), tone(sixteenth, Letter::F)});
        auto events = demo.fill(0, 0, {tone(quarter, Letter::B, 3), slash, plain, after});
        const Id unslashed = d.score.children(events.at(2), Slot::event_grace_groups).front();
        d.set(unslashed, Property::grace_kind, GraceKind::appoggiatura);
        demo.fill(0, 1, {tone(whole, Letter::C)});
    } else if (study == Study::dynamics) {
        demo.setup({player}, 3);
        for (std::size_t b = 0; b < 3; ++b) {
            demo.fill(0, b, {tone(quarter, Letter::E), tone(quarter, Letter::E),
                             tone(quarter, Letter::E), tone(quarter, Letter::E)});
        }
        Dynamic soft;
        soft.kind = DynamicKind::p;
        Dynamic loud;
        loud.kind = DynamicKind::f;
        d.staff_attach(demo.flow, demo.staves[0], demo.at(0), soft, 1);
        d.staff_attach(demo.flow, demo.staves[0], demo.at(2), loud, 1);
        Hairpin grow;
        grow.target = DynamicKind::f;
        d.span(demo.flow, spanner_data(grow, time_ends(demo.at(0), demo.at(2)),
                                      SpannerScope::staff, demo.staves[0], 1));
    } else {
        demo.setup({player}, 2);
        const auto events = demo.fill(0, 0, {tone(quarter, Letter::C), tone(quarter, Letter::C),
            tone(quarter, Letter::C), tone(quarter, Letter::C)});
        d.attach(events.at(0), Articulation{ArticulationKind::staccato});
        d.attach(events.at(1), Articulation{ArticulationKind::tenuto});
        d.attach(events.at(2), Articulation{ArticulationKind::accent});
        d.attach(events.at(3), Articulation{ArticulationKind::marcato});
        const auto slurred = demo.fill(0, 1, {tone(half, Letter::F), tone(half, Letter::G)});
        d.span(demo.flow, spanner_data(Slur{}, event_ends(slurred.front(), slurred.back()),
                                      SpannerScope::instrument));
    }
    return demo;
}
} // namespace first_sound_test
