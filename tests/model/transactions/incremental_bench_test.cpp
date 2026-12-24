// Edit latency with the incremental validator (T-M02-04; SPEC-001-R-170,
// R-180; the M02 exit criterion "edit-operation latency <= 2 ms of model
// work on ORCH-40x300"; SPEC-900 PB-005 B-EDIT-1).
//
// The M01 score generator (T-M01-11) is not on this branch, so this test
// builds an equivalent of ORCH-40x300 itself (SPEC-900 section 4: 40 staves
// of 37 players, 300 bars, every staff playing every bar): 34 one-staff and
// 3 two-staff players, 300 bars of 4/4, every staff-bar 8 sixteenths and 4
// eighths (12 events, every sixth a dyad), a staccato on every sixteenth
// note, a slur per staff-bar and a hairpin every 4 bars per staff, a tie
// across every fourth barline: about 144 000 events, 168 000 notes, 96 000
// attachments and 15 000 spanners. It is built directly as parts
// (Score::from_parts) and checked once by the full validator.
//
// Measured on the machine the test runs on (not a reference machine),
// printed, not gated: "model work" is ModelDocument::submit (primitives,
// validation, change summary, snapshot publication); "validation" is the
// incremental validator alone; the full validator is timed for comparison.
// The edits: one note's pitch (B-EDIT-1), one articulation added, a voice's
// items rewritten (two sixteenths merged into an eighth, through the
// ReplaceItems planner), and the undo of each.
#include "incremental_support.h"

#include "jubelle/model/transaction.h"

#include <catch2/catch_test_macros.hpp>

#include <chrono>
#include <set>
#include <cstdio>

using namespace jm_test;

namespace {

double percentile(std::vector<double> v, double p) {
    if (v.empty()) {
        return 0;
    }
    std::sort(v.begin(), v.end());
    return v[static_cast<std::size_t>(p * static_cast<double>(v.size() - 1))];
}

struct Orch {
    Score score = Score::create(doc_id()).value();
    Id flow;
    std::vector<Id> staves;
    std::vector<std::vector<Id>> voices; // [staff][bar] voice 1
    std::size_t events = 0, notes = 0, attachments = 0, spanners = 0;
};

Orch build_orch(std::size_t staff_count, std::size_t player_count, std::size_t bars) {
    Orch o;
    Score::Parts parts;
    parts.document_id = doc_id(7);
    std::uint64_t next = 1;
    auto fresh = [&]() { return Id::from_value(next++); };
    auto add = [&](Id id, Id parent, Slot slot, ObjectData data) {
        parts.objects.push_back(Object{id, parent, slot, std::move(data)});
        return parts.objects.size() - 1;
    };
    auto data = [&](std::size_t at) -> ObjectData& { return parts.objects[at].data; };
    // Players, instruments, staves.
    std::vector<Id> players, instruments;
    const std::size_t two_staff = staff_count - player_count; // players with two staves
    for (std::size_t p = 0; p < player_count; ++p) {
        const Id pid = fresh(), iid = fresh();
        PlayerData pd;
        pd.name_full = "Player " + std::to_string(p + 1);
        pd.name_short = "P" + std::to_string(p + 1);
        pd.instruments = {iid};
        InstrumentData id;
        id.type_id = "test.instrument";
        id.name_full = pd.name_full;
        id.name_short = pd.name_short;
        const std::size_t staves_here = p < two_staff ? 2 : 1;
        std::vector<Id> st;
        for (std::size_t k = 0; k < staves_here; ++k) {
            st.push_back(fresh());
        }
        id.staves = st;
        add(pid, Id(), Slot::score_players, pd);
        add(iid, pid, Slot::player_instruments, id);
        for (Id s : st) {
            add(s, iid, Slot::instrument_staves, StaffData{});
            o.staves.push_back(s);
        }
        players.push_back(pid);
        instruments.push_back(iid);
    }
    parts.root_children[root_slot_index(Slot::score_players)] = players;
    // The flow.
    o.flow = fresh();
    const std::size_t flow_at = add(o.flow, Id(), Slot::score_flows, FlowData{});
    parts.root_children[root_slot_index(Slot::score_flows)] = {o.flow};
    std::vector<Id> bar_ids;
    for (std::size_t b = 0; b < bars; ++b) {
        BarData bd;
        bd.actual_duration = rat(1);
        bar_ids.push_back(fresh());
        add(bar_ids.back(), o.flow, Slot::flow_bars, bd);
    }
    const Anchor start{bar_ids.front(), Rational(), 0};
    const Id mc = fresh();
    add(mc, o.flow, Slot::flow_meter_changes, MeterChangeData{start, meter(4, 4)});
    std::vector<Id> changes;
    for (std::size_t p = 0; p < player_count; ++p) {
        InstrumentChangeData cd;
        cd.player = players[p];
        cd.instrument = instruments[p];
        cd.position = start;
        changes.push_back(fresh());
        add(changes.back(), o.flow, Slot::flow_instrument_changes, cd);
    }
    KeyChangeData key;
    key.position = start;
    const Id kc = fresh();
    add(kc, o.flow, Slot::flow_key_changes, key);
    const Id tm = fresh();
    add(tm, o.flow, Slot::flow_tempo_marks, tempo_data(start, 120));
    std::vector<Id> timelines, spanners;
    const SpelledPitch scale[] = {pitch(Letter::C, 0, 4), pitch(Letter::D, 0, 4), pitch(Letter::E, 0, 4),
                                  pitch(Letter::F, 0, 4), pitch(Letter::G, 0, 4), pitch(Letter::A, 0, 4),
                                  pitch(Letter::B, 0, 4), pitch(Letter::C, 0, 5)};
    o.voices.assign(o.staves.size(), {});
    for (std::size_t si = 0; si < o.staves.size(); ++si) {
        const Id tl = fresh();
        StaffTimelineData td;
        td.staff = o.staves[si];
        const std::size_t tl_at = add(tl, o.flow, Slot::flow_staff_timelines, td);
        timelines.push_back(tl);
        std::vector<Id> cells;
        Id previous_last_note; // tie into the next bar every fourth barline
        for (std::size_t b = 0; b < bars; ++b) {
            const Id cell = fresh(), voice = fresh();
            cells.push_back(cell);
            add(cell, tl, Slot::timeline_cells, CellData{bar_ids[b], {voice}});
            const std::size_t v_at = add(voice, cell, Slot::cell_voices, VoiceData{});
            o.voices[si].push_back(voice);
            std::vector<Id> items, first_notes;
            Id last_note;
            for (int e = 0; e < 12; ++e) {
                const Id ev = fresh();
                EventData ed;
                ed.variant = EventVariant::chord;
                ed.value = nv(e < 8 ? sixteenth : eighth);
                const std::size_t e_at = add(ev, voice, Slot::voice_items, ed);
                ++o.events;
                const std::size_t pitches = e % 6 == 5 ? 2 : 1;
                std::vector<Id> ns;
                for (std::size_t k = 0; k < pitches; ++k) {
                    const Id n = fresh();
                    NoteData nd;
                    nd.pitch = scale[(static_cast<std::size_t>(e) + 2 * k + b) % 8];
                    if (e == 0 && k == 0 && previous_last_note.is_valid()) {
                        // The tie comes from the previous bar's last note: same pitch.
                        nd.pitch = std::get<NoteData>(parts.objects[static_cast<std::size_t>(
                                                                         previous_last_note.value()) -
                                                                     1]
                                                          .data)
                                       .pitch;
                    }
                    const std::size_t n_at = add(n, ev, Slot::event_notes, nd);
                    ++o.notes;
                    ns.push_back(n);
                    if (e < 8 && k == 0) {
                        const Id a = fresh();
                        add(a, n, Slot::note_attachments, att(Articulation{ArticulationKind::staccato}));
                        std::get<NoteData>(data(n_at)).attachments = {a};
                        ++o.attachments;
                    }
                }
                std::get<EventData>(data(e_at)).notes = ns;
                items.push_back(ev);
                if (e == 0) {
                    first_notes = ns;
                }
                last_note = ns.front();
            }
            std::get<VoiceData>(data(v_at)).items = items;
            // The tie from the previous bar's last note into this bar's first.
            if (previous_last_note.is_valid()) {
                auto& from = parts.objects[static_cast<std::size_t>(previous_last_note.value()) - 1];
                std::get<NoteData>(from.data).tie_target = first_notes.front();
            }
            previous_last_note = b % 4 == 3 ? last_note : Id();
            // A slur from the bar's first to its last note.
            const Id slur = fresh();
            add(slur, o.flow, Slot::flow_spanners,
                spanner_data(Slur{}, note_ends(first_notes.front(), last_note), SpannerScope::instrument));
            spanners.push_back(slur);
            ++o.spanners;
            if (b % 4 == 0 && b + 1 < bars) {
                const Id hp = fresh();
                add(hp, o.flow, Slot::flow_spanners,
                    spanner_data(Hairpin{}, time_ends(Anchor{bar_ids[b], Rational(), 0},
                                                      Anchor{bar_ids[b + 1], rat(1, 2), 0}),
                                 SpannerScope::staff, o.staves[si]));
                spanners.push_back(hp);
                ++o.spanners;
            }
        }
        std::get<StaffTimelineData>(data(tl_at)).cells = cells;
    }
    // The parts' object vector is indexed by ID - 1 above: keep it so.
    for (std::size_t i = 0; i < parts.objects.size(); ++i) {
        REQUIRE(parts.objects[i].id.value() == i + 1);
    }
    auto& fd = std::get<FlowData>(data(flow_at));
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
    auto score = Score::from_parts(parts);
    REQUIRE(score.has_value());
    o.score = std::move(*score);
    // Layouts: the full score and a part per player.
    auto add_layout = [&](LayoutKind kind, std::vector<Id> shown, const std::string& name) {
        auto plan = plan_create_layout(o.score, kind, name, std::move(shown));
        REQUIRE(plan.has_value());
        auto next_score = apply_all(o.score, plan->primitives);
        REQUIRE(next_score.has_value());
        o.score = std::move(*next_score);
    };
    add_layout(LayoutKind::full_score, players, "Full score");
    for (Id p : players) {
        add_layout(LayoutKind::part, {p}, "Part");
    }
    return o;
}

struct BenchServices final : jubelle::snapshots::Services {
    jubelle::snapshots::Word milliseconds() noexcept override { return 0; }
    void schedule(bool) noexcept override {}
    void cancelJobs() noexcept override {}
    void dropHistory() noexcept override {}
    void infoLongHold(jubelle::snapshots::Word) noexcept override {}
    void chargeHistory(jubelle::snapshots::Word, jubelle::snapshots::Word) noexcept override {}
};

using Clock = std::chrono::steady_clock;
double us_since(Clock::time_point t0) {
    return std::chrono::duration<double, std::micro>(Clock::now() - t0).count();
}

} // namespace

TEST_CASE("SPEC-001-R-170 SPEC-001-R-180 edit latency on an ORCH-40x300 equivalent (measured, not gated)") {
#if defined(NDEBUG) && !JUBELLE_SANITIZER_BUILD
    const std::size_t staves = 40, players = 37, bars = 300, edits = 200;
#else
    const std::size_t staves = 6, players = 5, bars = 12, edits = 20;
#endif
    auto t_build = Clock::now();
    Orch o = build_orch(staves, players, bars);
    const double build_ms = us_since(t_build) / 1000.0;
    auto t_full = Clock::now();
    auto issues = find_document_violations(o.score);
    const double full_ms = us_since(t_full) / 1000.0;
    REQUIRE(issues.has_value());
    INFO(violation_text(*issues).substr(0, 2000));
    REQUIRE(issues->empty());
    std::printf("[T-M02-04] document: %zu staves x %zu bars: %zu objects, %zu events, %zu notes, %zu attachments, "
                "%zu spanners (built in %.0f ms); full validator %.1f ms\n",
                staves, bars, o.score.object_count(), o.events, o.notes, o.attachments, o.spanners, build_ms,
                full_ms);

    BenchServices services;
    auto created = ModelDocument::create(o.score, services);
    REQUIRE(created.has_value());
    auto& doc = *created;
    IncRng rng{42};
    std::map<std::string, std::vector<double>> model_us, validate_us, apply_us;
    IncrementalCache cache; // every edit below is decided by the scoped checks
    std::vector<double> full_sample_us;
    std::size_t scoped = 0, total = 0;
    std::set<Id> rewritten; // voices whose edit was kept
    for (std::size_t i = 0; i < edits; ++i) {
        const Score cur = doc->acquire({0, 0})->score;
        const RevisionNumber rev = doc->acquire({0, 0})->number;
        Id voice;
        do {
            voice = o.voices[rng.below(o.staves.size())][1 + rng.below(bars - 2)];
        } while (rewritten.count(voice) != 0);
        const auto items = cur.children(voice, Slot::voice_items);
        std::vector<Primitive> tx;
        std::string kind;
        switch (i % 3) {
        case 0: { // B-EDIT-1: one note's pitch (a middle note, not tied)
            const Id ev = items[3];
            const Id n = cur.children(ev, Slot::event_notes)[0];
            tx = {make_set(cur, n, Property::note_pitch, pitch(Letter::G, 1, 4)).value()};
            kind = "pitch";
            break;
        }
        case 1: { // add one articulation (an accent on an eighth's note)
            const Id ev = items[9];
            const Id n = cur.children(ev, Slot::event_notes)[0];
            const Id a = Id::from_value(cur.allocator().next_value());
            tx = {AllocateIdsPrimitive{1},
                  CreatePrimitive{n, Slot::note_attachments, cur.children(n, Slot::note_attachments).size(),
                                  {Object{a, n, Slot::note_attachments, att(Articulation{ArticulationKind::accent})}}}};
            kind = "articulation";
            break;
        }
        default: { // rewrite the voice: two sixteenths (items 2 and 3) merged into an eighth
            std::vector<Subtree> subs;
            for (std::size_t k = 0; k < items.size(); ++k) {
                if (k == 3) {
                    continue;
                }
                Subtree sub = subtree_of(cur, items[k]).value();
                if (k == 2) {
                    std::get<EventData>(sub.front().data).value = nv(eighth);
                }
                subs.push_back(std::move(sub));
            }
            tx = plan_replace_items(cur, voice, std::move(subs)).value();
            kind = "rewrite";
            break;
        }
        }
        // The model work of the edit, measured first (cold): submit.
        auto t0 = Clock::now();
        auto change = doc->submit({rev, false, false, 0, kind, tx});
        model_us[kind].push_back(us_since(t0));
        REQUIRE(change.has_value());
        // Then, on the same states (now warm in the processor's caches): the
        // primitives alone, and the validation alone (with a cache, as the
        // document keeps one).
        auto t_a = Clock::now();
        const Score after = apply_all(cur, tx).value();
        apply_us[kind].push_back(us_since(t_a));
        auto t_v = Clock::now();
        auto inc = find_incremental_violations(cur, after, tx, &cache);
        validate_us[kind].push_back(us_since(t_v));
        REQUIRE(inc.has_value());
        REQUIRE(inc->violations.empty());
        scoped += inc->route == IncrementalRoute::scoped ? 1 : 0;
        ++total;
        if (i < 3) {
            auto t_f = Clock::now();
            auto f = find_document_violations(after);
            full_sample_us.push_back(us_since(t_f));
            REQUIRE(f.has_value());
        }
        // And its undo.
        auto t1 = Clock::now();
        auto undone = doc->undo(**change);
        model_us["undo " + kind].push_back(us_since(t1));
        INFO("undo of " << kind << ": " << (undone ? std::string() : std::string(undone.error().id()) + " " + invariant_of(undone.error())));
        REQUIRE(undone.has_value());
        // Keep the edit (redo), so that later edits see a changed score.
        if (i % 2 == 0) {
            auto redone = doc->redo(**change);
            REQUIRE(redone.has_value());
            rewritten.insert(voice); // a kept edit: not edited again (a repeated
                                     // pitch change would be no change, not undoable)
        }
    }
    std::vector<double> all;
    for (const auto& [k, v] : model_us) {
        if (k.rfind("undo", 0) != 0) {
            all.insert(all.end(), v.begin(), v.end());
        }
        if (validate_us.count(k) != 0) {
            std::printf("[T-M02-04] %-12s n %3zu: model work (submit) median %5.0f us, p99 %5.0f us; of which "
                        "primitives median %5.0f us, p99 %5.0f us; incremental validation median %4.0f us, p99 "
                        "%4.0f us\n",
                        k.c_str(), v.size(), percentile(v, 0.5), percentile(v, 0.99), percentile(apply_us[k], 0.5),
                        percentile(apply_us[k], 0.99), percentile(validate_us[k], 0.5),
                        percentile(validate_us[k], 0.99));
        } else {
            std::printf("[T-M02-04] %-12s n %3zu: model work (submit) median %5.0f us, p99 %5.0f us\n", k.c_str(),
                        v.size(), percentile(v, 0.5), percentile(v, 0.99));
        }
    }
    std::printf("[T-M02-04] model work, all edits: median %.0f us, p99 %.0f us (target <= 2000 us); %zu of %zu "
                "edits validated by the scoped checks; full validator for comparison: median %.0f us\n",
                percentile(all, 0.5), percentile(all, 0.99), scoped, total, percentile(full_sample_us, 0.5));
    CHECK(scoped == total);
    doc->close();
}
