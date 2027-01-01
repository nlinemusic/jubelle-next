// Supplementary synthetic 48-staff scale fixture, DOT-ORCH-SCALE-v1.
// Not an official JG1 reference document or a substitute for its budgets.
#pragma once
#include "../model/time/time_support.h"
#include "../jg1/plan.h"
#include "jubelle/model/keys.h"
#include "jubelle/model/tempo.h"

namespace dot_orch {
using namespace jm_test;
inline constexpr unsigned staves = 48;
inline constexpr unsigned period = 24;

struct Fixture {
    Score score;
    Id flow;
};

// Bulk creation of one staff timeline still uses the public primitives.
// IDs are allocated immediately before publishing its entire subtree.
struct Tree {
    Subtree objects;
    std::uint64_t next;
    explicit Tree(const Score& score) : next(score.allocator().next_value()) {}
    std::size_t add(Id parent, Slot slot, ObjectData data) {
        objects.push_back(Object{Id::from_value(next++), parent, slot, std::move(data)});
        return objects.size() - 1;
    }
    std::size_t child(std::size_t owner, Slot slot, ObjectData data) {
        const auto index = add(objects[owner].id, slot, std::move(data));
        children_of(objects[owner].data, slot)->push_back(objects[index].id);
        return index;
    }
};

inline Fixture generate(unsigned periods) {
    REQUIRE(periods > 0);
    REQUIRE(periods <= 10);
    const unsigned bars = periods * period;
    Doc d(Score::create(doc_id(71)).value());
    std::vector<Id> players;
    std::vector<Id> staff_ids;
    using F = InstrumentFamily;
    constexpr const char* names[]{"Flute", "Clarinet Bb", "Horn F", "Trumpet Bb",
                                  "Violin", "Cello", "Timpani", "Harp"};
    constexpr F families[]{F::woodwind, F::woodwind, F::brass, F::brass,
                           F::strings, F::strings, F::percussion, F::plucked};
    for (unsigned s = 0; s < staves; ++s) {
        const auto kind = s % 8;
        const auto tr = kind == 1 || kind == 3 ? interval(-1, -2) :
                        kind == 2 ? interval(-4, -7) : interval(0, 0);
        const Id p = d.add_player(std::string(names[kind]) + " " + std::to_string(s / 8 + 1),
                                  PlayerKind::individual, tr);
        players.push_back(p);
        const Id instrument = d.first_instrument(p);
        d.set(instrument, Property::instrument_family, families[kind]);
        staff_ids.push_back(d.first_staff(instrument));
    }
    const Id flow = d.flow(players, bars);
    for (unsigned b = 0; b < bars; ++b) {
        const unsigned mode = (b / 8) % 3;
        const Id bar = d.bar(flow, b);
        if (b % 8 == 0 && b != 0) {
            d.add_meter(flow, bar, mode == 0 ? meter(4, 4) : mode == 1 ? meter(3, 4) : meter(6, 8));
        }
        if (mode != 0) d.set(bar, Property::bar_actual_duration, rat(3, 4));
        if (b % 8 == 0) {
            KeySignature key;
            key.fifths = static_cast<std::int64_t>((b / 8) % 7) - 3;
            const auto id = d.allocate(1);
            d.apply(CreatePrimitive{flow, Slot::flow_key_changes,
                d.score.children(flow, Slot::flow_key_changes).size(),
                {Object{id, flow, Slot::flow_key_changes, KeyChangeData{Anchor{bar, rat(0), 0}, key,
                  CancellationDisplay::style_default, {}}}}});
            TempoMarkData tempo;
            tempo.position = Anchor{bar, rat(0), 0};
            tempo.bpm = rat(84 + 12 * static_cast<std::int64_t>(mode));
            tempo.beat_unit = nv(quarter);
            const auto tid = d.allocate(1);
            d.apply(CreatePrimitive{flow, Slot::flow_tempo_marks,
                d.score.children(flow, Slot::flow_tempo_marks).size(),
                {Object{tid, flow, Slot::flow_tempo_marks, tempo}}});
        }
    }
    constexpr Letter letters[]{Letter::C, Letter::D, Letter::E, Letter::F, Letter::G, Letter::A, Letter::B};
    for (unsigned s = 0; s < staves; ++s) {
        Tree tree(d.score);
        StaffTimelineData timeline;
        timeline.staff = staff_ids[s];
        const auto root = tree.add(flow, Slot::flow_staff_timelines, timeline);
        for (unsigned b = 0; b < bars; ++b) {
            // Borrow the vetted JG1 coordinate-seeded SplitMix64 stream only;
            // do not change the original JG1 parameter sets or baselines.
            auto rng = jubelle::jg1::stream(jubelle::jg1::Score::orchestra,
                                           jubelle::jg1::Purpose::pitch, s, b, 71);
            const auto c = tree.child(root, Slot::timeline_cells, CellData{d.bar(flow, b), {}});
            const unsigned beats = (b / 8) % 3 == 0 ? 4U : 3U;
            const unsigned voices = s % 4 == 0 ? 2U : 1U;
            for (unsigned v = 0; v < voices; ++v) {
                VoiceData voice;
                voice.number = static_cast<std::int64_t>(v + 1);
                const auto vi = tree.child(c, Slot::cell_voices, voice);
                const unsigned events = v == 0 ? beats * 2 : beats;
                for (unsigned e = 0; e < events; ++e) {
                    EventData event;
                    event.value = nv(v == 0 ? eighth : quarter);
                    const bool silence = v == 0 && e % 4 == 3;
                    event.variant = silence ? EventVariant::rest : EventVariant::chord;
                    const auto ev = tree.child(vi, Slot::voice_items, event);
                    if (silence) continue;
                    const auto degree = rng.uniform(0, 6);
                    const auto alteration = static_cast<std::int64_t>(rng.uniform(0, 2)) - 1;
                    const auto octave = static_cast<std::int32_t>(v == 0 ? 4 : 3);
                    NoteData note;
                    note.pitch = pitch(letters[degree], alteration, octave);
                    tree.child(ev, Slot::event_notes, note);
                    if (v == 0 && s % 3 == 0) {
                        note.pitch = pitch(letters[degree], alteration, octave + 1);
                        tree.child(ev, Slot::event_notes, note);
                    }
                }
            }
        }
        REQUIRE(d.allocate(tree.objects.size()) == tree.objects.front().id);
        d.apply(CreatePrimitive{flow, Slot::flow_staff_timelines,
            d.score.children(flow, Slot::flow_staff_timelines).size(), std::move(tree.objects)});
        // Builder keeps a test log; not needed for this generated fixture.
        d.log.clear();
    }
    return {std::move(d.score), flow};
}
} // namespace dot_orch
