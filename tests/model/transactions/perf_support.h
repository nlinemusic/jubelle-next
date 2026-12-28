// Test support for the model performance work (T-M01-12): two generated
// documents standing in for the M01 generator's scores (T-M01-11's generator
// is not on this branch), a heap counter, and a snapshot-services stub.
//
// - orch_like: an ORCH-40x300 equivalent as SPEC-900 section 4 describes it
//   (40 staves of 37 players, 300 bars, every staff playing every bar): 34
//   one-staff and 3 two-staff players, 300 bars of 4/4, every staff-bar 8
//   sixteenths and 4 eighths (12 events, every sixth a dyad), a staccato on
//   every sixteenth's first note, a slur per staff-bar, a hairpin every 4
//   bars per staff, a tie across every fourth barline, the full-score layout
//   and one part per player. Built as parts (Score::from_parts), about
//   144 000 events.
// - bb_like: a BB-18x200 equivalent (18 staves of 17 players, 200 bars of
//   4/4), built through the primitives (Builder::apply): swing eighths,
//   quarter-note triplets, rests, dyads, accents and dynamics, ties, slurs,
//   hairpins, bars without a cell (rests) and a second voice on the piano.
//
// Both are deterministic: building them twice gives byte-identical canonical
// dumps. The heap counter counts the bytes the allocator hands out
// (malloc_usable_size) for the whole test executable that links
// perf_alloc.cpp.
#pragma once

#include "incremental_support.h"

#include "jubelle/model/dump.h"
#include "jubelle/model/transaction.h"

#include <cstdint>
#include <string>
#include <vector>

// Whether this build runs under a sanitizer (ASan+UBSan or TSan), which
// brings its own allocation functions: then the heap counter is off and the
// measurements and properties run at their small sizes.
#if JUBELLE_SANITIZER_BUILD || defined(__SANITIZE_ADDRESS__) || defined(__SANITIZE_THREAD__)
#define JM_PERF_SANITIZED 1
#elif defined(__has_feature)
#if __has_feature(address_sanitizer) || __has_feature(thread_sanitizer)
#define JM_PERF_SANITIZED 1
#endif
#endif
#ifndef JM_PERF_SANITIZED
#define JM_PERF_SANITIZED 0
#endif

namespace jm_perf {

using namespace jm_test;

// --- Heap counter (perf_alloc.cpp) --------------------------------------------------

struct HeapCounts {
    std::int64_t live_bytes = 0; // bytes currently allocated
    std::int64_t allocations = 0; // allocations ever made (monotonic)
};
HeapCounts heap_counts() noexcept;
// Whether this executable's operator new is the counting one (false when a
// sanitizer replaces the allocator).
bool heap_counting_active() noexcept;

// --- Snapshot services ------------------------------------------------------------------

struct PerfServices final : jubelle::snapshots::Services {
    jubelle::snapshots::Word milliseconds() noexcept override { return 0; }
    void schedule(bool) noexcept override {}
    void cancelJobs() noexcept override {}
    void dropHistory() noexcept override {}
    void infoLongHold(jubelle::snapshots::Word) noexcept override {}
    void chargeHistory(jubelle::snapshots::Word, jubelle::snapshots::Word) noexcept override {}
};

// --- Generated documents ------------------------------------------------------------------

struct Generated {
    Score score = Score::create(doc_id()).value();
    Id flow;
    std::vector<Id> staves;
    std::vector<std::vector<Id>> voices; // [staff][bar] voice 1, or none (no cell)
    std::size_t events = 0;
    std::size_t notes = 0;
};

inline Generated orch_like(std::size_t staff_count, std::size_t player_count, std::size_t bars) {
    Generated g;
    Score::Parts parts;
    parts.document_id = doc_id(12);
    std::uint64_t next = 1;
    auto fresh = [&]() { return Id::from_value(next++); };
    // Objects by ID - 1 (IDs are dense from 1).
    auto add = [&](Id id, Id parent, Slot slot, ObjectData data) -> std::size_t {
        parts.objects.push_back(Object{id, parent, slot, std::move(data)});
        return parts.objects.size() - 1;
    };
    auto at = [&](Id id) -> Object& { return parts.objects[static_cast<std::size_t>(id.value() - 1)]; };

    std::vector<Id> players, instruments;
    const std::size_t two_staff = staff_count - player_count;
    for (std::size_t p = 0; p < player_count; ++p) {
        const Id pid = fresh(), iid = fresh();
        PlayerData pd;
        pd.name_full = "Player " + std::to_string(p + 1);
        pd.name_short = "Pl. " + std::to_string(p + 1);
        pd.instruments = {iid};
        InstrumentData idata;
        idata.type_id = "perf.instrument";
        idata.name_full = pd.name_full;
        idata.name_short = pd.name_short;
        std::vector<Id> st(p < two_staff ? 2 : 1);
        for (Id& s : st) {
            s = fresh();
        }
        idata.staves = st;
        add(pid, Id(), Slot::score_players, pd);
        add(iid, pid, Slot::player_instruments, idata);
        for (Id s : st) {
            add(s, iid, Slot::instrument_staves, StaffData{});
            g.staves.push_back(s);
        }
        players.push_back(pid);
        instruments.push_back(iid);
    }
    parts.root_children[root_slot_index(Slot::score_players)] = players;
    g.flow = fresh();
    add(g.flow, Id(), Slot::score_flows, FlowData{});
    parts.root_children[root_slot_index(Slot::score_flows)] = {g.flow};
    std::vector<Id> bar_ids;
    for (std::size_t b = 0; b < bars; ++b) {
        BarData bd;
        bd.actual_duration = rat(1);
        bar_ids.push_back(fresh());
        add(bar_ids.back(), g.flow, Slot::flow_bars, bd);
    }
    const Anchor start{bar_ids.front(), Rational(), 0};
    const Id mc = fresh();
    add(mc, g.flow, Slot::flow_meter_changes, MeterChangeData{start, meter(4, 4)});
    std::vector<Id> changes;
    for (std::size_t p = 0; p < player_count; ++p) {
        InstrumentChangeData cd;
        cd.player = players[p];
        cd.instrument = instruments[p];
        cd.position = start;
        changes.push_back(fresh());
        add(changes.back(), g.flow, Slot::flow_instrument_changes, cd);
    }
    KeyChangeData key;
    key.position = start;
    const Id kc = fresh();
    add(kc, g.flow, Slot::flow_key_changes, key);
    const Id tm = fresh();
    add(tm, g.flow, Slot::flow_tempo_marks, tempo_data(start, 120));

    const Letter letters[] = {Letter::C, Letter::D, Letter::E, Letter::F, Letter::G, Letter::A, Letter::B};
    auto scale = [&](std::size_t step) { return pitch(letters[step % 7], 0, static_cast<std::int32_t>(4 + step / 7 % 2)); };
    std::vector<Id> timelines, spanners;
    g.voices.assign(g.staves.size(), {});
    for (std::size_t si = 0; si < g.staves.size(); ++si) {
        const Id tl = fresh();
        StaffTimelineData td;
        td.staff = g.staves[si];
        add(tl, g.flow, Slot::flow_staff_timelines, td);
        timelines.push_back(tl);
        std::vector<Id> cells;
        Id carried; // the last note of the previous bar when it ties over the barline
        for (std::size_t b = 0; b < bars; ++b) {
            const Id cell = fresh(), voice = fresh();
            cells.push_back(cell);
            add(cell, tl, Slot::timeline_cells, CellData{bar_ids[b], {voice}});
            add(voice, cell, Slot::cell_voices, VoiceData{});
            g.voices[si].push_back(voice);
            std::vector<Id> items;
            Id first_note, last_note;
            for (std::size_t e = 0; e < 12; ++e) {
                const Id ev = fresh();
                EventData ed;
                ed.variant = EventVariant::chord;
                ed.value = nv(e < 8 ? sixteenth : eighth);
                add(ev, voice, Slot::voice_items, ed);
                ++g.events;
                std::vector<Id> ns;
                for (std::size_t k = 0; k < (e % 6 == 5 ? 2u : 1u); ++k) {
                    const Id n = fresh();
                    NoteData nd;
                    nd.pitch = scale(e + 2 * k + b + si);
                    if (e == 0 && k == 0 && carried.is_valid()) {
                        nd.pitch = std::get<NoteData>(at(carried).data).pitch; // tied: same pitch
                    }
                    add(n, ev, Slot::event_notes, nd);
                    ++g.notes;
                    ns.push_back(n);
                    if (e < 8 && k == 0) {
                        const Id a = fresh();
                        add(a, n, Slot::note_attachments, att(Articulation{ArticulationKind::staccato}));
                        std::get<NoteData>(at(n).data).attachments = {a};
                    }
                }
                std::get<EventData>(at(ev).data).notes = ns;
                items.push_back(ev);
                if (e == 0) {
                    first_note = ns.front();
                }
                last_note = ns.front();
            }
            std::get<VoiceData>(at(voice).data).items = items;
            if (carried.is_valid()) {
                std::get<NoteData>(at(carried).data).tie_target = first_note;
            }
            carried = b % 4 == 3 ? last_note : Id();
            const Id slur = fresh();
            add(slur, g.flow, Slot::flow_spanners,
                spanner_data(Slur{}, note_ends(first_note, last_note), SpannerScope::instrument));
            spanners.push_back(slur);
            if (b % 4 == 0 && b + 1 < bars) {
                const Id hp = fresh();
                add(hp, g.flow, Slot::flow_spanners,
                    spanner_data(Hairpin{},
                                 time_ends(Anchor{bar_ids[b], Rational(), 0}, Anchor{bar_ids[b + 1], rat(1, 2), 0}),
                                 SpannerScope::staff, g.staves[si]));
                spanners.push_back(hp);
            }
        }
        std::get<StaffTimelineData>(at(tl).data).cells = cells;
    }
    auto& fd = std::get<FlowData>(at(g.flow).data);
    fd.title = "ORCH";
    fd.players = players;
    std::sort(fd.players.begin(), fd.players.end());
    fd.bars = bar_ids;
    fd.meter_changes = {mc};
    fd.instrument_changes = changes;
    fd.key_changes = {kc};
    fd.tempo_marks = {tm};
    fd.staff_timelines = timelines;
    fd.spanners = spanners;
    parts.allocator = jubelle::core::IdAllocator::restore(next).value();
    g.score = Score::from_parts(parts).value();
    auto add_layout = [&](LayoutKind kind, std::vector<Id> shown, const std::string& name) {
        auto plan = plan_create_layout(g.score, kind, name, std::move(shown));
        REQUIRE(plan.has_value());
        g.score = apply_all(g.score, plan->primitives).value();
    };
    add_layout(LayoutKind::full_score, players, "Full score");
    for (Id p : players) {
        add_layout(LayoutKind::part, {p}, "Part");
    }
    return g;
}

inline Generated bb_like(std::size_t bars) {
    Generated g;
    LayoutDoc d;
    const char* names[] = {"Alto 1", "Alto 2", "Tenor 1", "Tenor 2", "Baritone", "Trumpet 1", "Trumpet 2",
                           "Trumpet 3", "Trumpet 4", "Trombone 1", "Trombone 2", "Trombone 3", "Bass Trombone",
                           "Guitar", "Piano", "Bass", "Vibraphone"};
    std::vector<Id> players;
    for (const char* n : names) {
        players.push_back(d.add_player(n));
    }
    const Id piano_inst = d.first_instrument(players[14]);
    d.add_staff(piano_inst);
    for (Id p : players) {
        for (Id i : d.score.children(p, Slot::player_instruments)) {
            for (Id s : d.score.children(i, Slot::instrument_staves)) {
                g.staves.push_back(s);
            }
        }
    }
    g.flow = d.flow(players, bars, meter(4, 4));
    d.key(g.flow, Anchor{d.bar(g.flow, 0), Rational(), 0}, std_key(-2, KeyMode::major));
    d.tempo(g.flow, Anchor{d.bar(g.flow, 0), Rational(), 0}, 160);
    const Letter letters[] = {Letter::C, Letter::D, Letter::E, Letter::F, Letter::G, Letter::A, Letter::B};
    auto p = [&](std::size_t step) { return pitch(letters[step % 7], 0, static_cast<std::int32_t>(3 + step / 7 % 3)); };
    g.voices.assign(g.staves.size(), {});
    for (std::size_t si = 0; si < g.staves.size(); ++si) {
        const Id staff = g.staves[si];
        Id carried;
        for (std::size_t b = 0; b < bars; ++b) {
            const Id bar = d.bar(g.flow, b);
            // Brass rest every eighth bar: no cell at all.
            if (si >= 5 && si <= 12 && b % 8 == 7) {
                g.voices[si].push_back(Id());
                carried = Id();
                continue;
            }
            std::vector<Item> items;
            switch ((b + si) % 4) {
            case 0: // swing eighths
                for (std::size_t e = 0; e < 8; ++e) {
                    items.push_back(chord(nv(eighth), {p(si + b + e)}));
                }
                break;
            case 1: // a quarter-note triplet, a half
                items.push_back(tuplet(3, 2, nv(quarter),
                                       {chord(nv(quarter), {p(si + b)}), chord(nv(quarter), {p(si + b + 2)}),
                                        chord(nv(quarter), {p(si + b + 4)})}));
                items.push_back(chord(nv(half), {p(si + b + 1), p(si + b + 3)}));
                break;
            case 2: // rests and accents
                items.push_back(rest(nv(quarter)));
                items.push_back(chord(nv(eighth), {p(si + b)}));
                items.push_back(chord(nv(eighth), {p(si + b + 1)}));
                items.push_back(rest(nv(half)));
                break;
            default: // a dyad and quarters
                items.push_back(chord(nv(quarter), {p(si + b), p(si + b + 2)}));
                items.push_back(chord(nv(quarter), {p(si + b + 1)}));
                items.push_back(chord(nv(half), {p(si + b + 3)}));
                break;
            }
            const std::vector<Id> ids = d.fill(g.flow, staff, bar, items);
            const Id voice = d.score.find(ids.front())->parent;
            g.voices[si].push_back(voice);
            std::vector<Id> events;
            for (Id item : ids) {
                if (d.score.find(item)->kind() == ObjectKind::tuplet) {
                    for (Id e : d.score.children(item, Slot::tuplet_items)) {
                        events.push_back(e);
                    }
                } else {
                    events.push_back(item);
                }
            }
            Id first_note, last_note;
            for (Id e : events) {
                ++g.events;
                const auto ns = d.notes(e);
                g.notes += ns.size();
                if (!ns.empty()) {
                    if (!first_note.is_valid()) {
                        first_note = ns.front();
                    }
                    last_note = ns.front();
                }
            }
            const auto head = d.notes(events.front()); // the bar's first event
            if (carried.is_valid() && !head.empty() && head.front() == first_note &&
                d.data<NoteData>(carried).pitch == d.data<NoteData>(first_note).pitch) {
                d.set(carried, Property::note_tie_target, first_note);
            }
            carried = Id();
            if (const auto tail = d.notes(events.back()); !tail.empty() && b % 4 == 3) {
                carried = tail.front(); // the bar's last event is a chord: tie over the barline
            }
            if (first_note.is_valid()) {
                d.attach(first_note, Articulation{ArticulationKind::accent});
            }
            if (b % 8 == 0) {
                Dynamic dyn;
                dyn.kind = b % 16 == 0 ? DynamicKind::mf : DynamicKind::f;
                d.staff_attach(g.flow, staff, Anchor{bar, Rational(), 0}, dyn);
            }
            if (first_note.is_valid() && last_note.is_valid() && first_note != last_note) {
                d.span(g.flow, spanner_data(Slur{}, note_ends(first_note, last_note), SpannerScope::instrument));
            }
            if (b % 8 == 4 && b + 1 < bars) {
                d.span(g.flow, spanner_data(Hairpin{},
                                            time_ends(Anchor{bar, Rational(), 0},
                                                      Anchor{d.bar(g.flow, b + 1), Rational(), 0}),
                                            SpannerScope::staff, staff));
            }
        }
    }
    // A second voice on the piano's lower staff every other bar.
    const Id lower = g.staves[15];
    for (std::size_t b = 0; b < bars; b += 2) {
        const auto ids = d.fill(g.flow, lower, d.bar(g.flow, b),
                                {chord(nv(whole), {pitch(Letter::C, 0, 2)})}, 2);
        ++g.events;
        g.notes += d.notes(ids.front()).size();
    }
    d.layout(LayoutKind::full_score, players, "Score");
    for (Id pl : players) {
        d.layout(LayoutKind::part, {pl}, "Part");
    }
    g.score = d.score;
    return g;
}

} // namespace jm_perf
