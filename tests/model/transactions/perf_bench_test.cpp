// Model memory and latency measurements (T-M01-12; SPEC-001-R-190, R-194;
// SPEC-900 PB-113, PB-119, B-MEM-1, B-EDIT-1), on the generated equivalents
// of ORCH-40x300 and BB-18x200 (perf_support.h). Measured on the machine the
// test runs on (not a reference machine), printed, not gated:
// - model memory: the heap bytes a Score holds exclusively (live bytes with
//   it minus live bytes after dropping it), per event and per object;
// - one superseded snapshot: the bytes an old revision holds exclusively
//   after a single-note edit (median and largest over 20 edits), and the
//   bytes per revision of 1 000 successive single-note edits all held;
// - latency: a single-note edit (the primitive alone), the model work of a
//   submitted single-note edit (ModelDocument::submit: primitives,
//   incremental validation, change summary, publication), and snapshot
//   acquire with release (20 000 calls; allocations counted);
// - the canonical dumps: a 64-bit FNV-1a digest of each, and the dumps
//   written to $JUBELLE_PERF_DUMP_DIR when it is set (to prove them
//   byte-identical before and after a change with sha256sum).
#include "perf_support.h"

#include <catch2/catch_test_macros.hpp>

#include <algorithm>
#include <chrono>
#include <cstdio>
#include <cstdlib>
#include <fstream>
#include <optional>

using namespace jm_perf;

namespace {

using Clock = std::chrono::steady_clock;
double ns_since(Clock::time_point t0) {
    return std::chrono::duration<double, std::nano>(Clock::now() - t0).count();
}
double pct(std::vector<double> v, double p) {
    if (v.empty()) {
        return 0;
    }
    std::sort(v.begin(), v.end());
    return v[static_cast<std::size_t>(p * static_cast<double>(v.size() - 1))];
}
std::uint64_t fnv1a(const std::string& s) {
    std::uint64_t h = 0xcbf29ce484222325u;
    for (char c : s) {
        h = (h ^ static_cast<std::uint8_t>(c)) * 0x100000001b3u;
    }
    return h;
}

// A middle note of a voice of the document (not tied in or out).
Id middle_note(const Generated& g, std::size_t staff, std::size_t bar) {
    const Id voice = g.voices[staff][bar];
    const auto items = g.score.children(voice, Slot::voice_items);
    Id ev = items[items.size() / 2];
    if (g.score.find(ev)->kind() == ObjectKind::tuplet) {
        ev = g.score.children(ev, Slot::tuplet_items)[0];
    }
    const auto notes = g.score.children(ev, Slot::event_notes);
    return notes.empty() ? Id() : notes[0];
}

std::vector<std::pair<std::size_t, std::size_t>> edit_places(const Generated& g, std::size_t count) {
    std::vector<std::pair<std::size_t, std::size_t>> out;
    IncRng rng{12};
    while (out.size() < count) {
        const std::size_t s = rng.below(g.staves.size());
        const std::size_t b = 1 + rng.below(g.voices[s].size() - 2);
        if (g.voices[s][b].is_valid() && middle_note(g, s, b).is_valid()) {
            out.push_back({s, b});
        }
    }
    return out;
}

SpelledPitch other_pitch(const Score& s, Id note) {
    const auto& n = std::get<NoteData>(s.find(note)->data);
    return n.pitch == pitch(Letter::G, 1, 4) ? pitch(Letter::A, -1, 4) : pitch(Letter::G, 1, 4);
}

} // namespace

TEST_CASE("SPEC-001-R-190 SPEC-001-R-194 SPEC-900-R-46 model memory and snapshot cost on generated documents "
          "(measured, not gated)") {
#if defined(NDEBUG) && !JUBELLE_SANITIZER_BUILD
    const std::size_t orch_staves = 40, orch_players = 37, orch_bars = 300, bb_bars = 200;
    const std::size_t edits = 500, acquires = 20000;
#else
    const std::size_t orch_staves = 6, orch_players = 5, orch_bars = 12, bb_bars = 12;
    const std::size_t edits = 20, acquires = 2000;
#endif
    for (int which = 0; which < 2; ++which) {
        const char* name = which == 0 ? "ORCH" : "BB";
        auto t_build = Clock::now();
        Generated g = which == 0 ? orch_like(orch_staves, orch_players, orch_bars) : bb_like(bb_bars);
        std::printf("[T-M01-12] %s built in %.0f ms\n", name, ns_since(t_build) / 1e6);
        const bool counting = heap_counting_active();
        // The canonical dump.
        {
            auto dump = canonical_dump(g.score);
            REQUIRE(dump.has_value());
            std::printf("[T-M01-12] %s canonical dump: %zu bytes, FNV-1a %016llx\n", name, dump->size(),
                        static_cast<unsigned long long>(fnv1a(*dump)));
            if (const char* dir = std::getenv("JUBELLE_PERF_DUMP_DIR")) {
                std::ofstream out(std::string(dir) + "/" + name + ".dump", std::ios::binary);
                out << *dump;
            }
        }
        {
            auto violations = find_document_violations(g.score);
            REQUIRE(violations.has_value());
            INFO(violation_text(*violations).substr(0, 2000));
            REQUIRE(violations->empty());
        }
        const std::size_t objects = g.score.object_count();
        std::printf("[T-M01-12] %s: %zu staves, %zu objects, %zu events, %zu notes\n", name, g.staves.size(),
                    objects, g.events, g.notes);
        // Model memory: the bytes of an unshared Score (rebuilt from its
        // parts), everything included (objects, child lists, the object
        // table, the reverse-reference index, the root).
        {
            auto parts = g.score.to_parts();
            REQUIRE(parts.has_value());
            const std::int64_t before_build = heap_counts().live_bytes;
            std::optional<Score> fresh(Score::from_parts(*parts).value());
            const std::int64_t after_build = heap_counts().live_bytes;
            REQUIRE(canonically_equal(*fresh, g.score, CompareAllocator::yes, CompareSaveStamps::yes));
            fresh.reset();
            const double model = static_cast<double>(after_build - before_build);
            if (counting) {
                std::printf("[T-M01-12] %s model memory %.1f MiB: %.0f B per event (budget 800), %.0f B per "
                            "object\n",
                            name, model / 1048576.0, model / static_cast<double>(g.events),
                            model / static_cast<double>(objects));
            }
        }
        // One superseded snapshot after a single-note edit.
        const auto places = edit_places(g, std::max<std::size_t>(edits, 20));
        if (counting) {
            std::vector<double> superseded;
            for (std::size_t i = 0; i < 20; ++i) {
                const Id note = middle_note(g, places[i].first, places[i].second);
                std::optional<Score> old(std::move(g.score)); // the only holder of the old revision
                g.score = apply_primitive(*old, make_set(*old, note, Property::note_pitch, other_pitch(*old, note))
                                                    .value())
                              .value();
                const std::int64_t both = heap_counts().live_bytes;
                old.reset();
                const std::int64_t one = heap_counts().live_bytes;
                superseded.push_back(static_cast<double>(both - one));
            }
            std::printf("[T-M01-12] %s superseded snapshot after a single-note edit: median %.1f KiB, largest %.1f "
                        "KiB (budget 64 KB)\n",
                        name, pct(superseded, 0.5) / 1024.0, pct(superseded, 1.0) / 1024.0);
            // 1 000 successive single-note edits, every revision held.
            std::vector<Score> history;
            history.reserve(1000);
            const std::int64_t start = heap_counts().live_bytes;
            Score cur = g.score;
            for (std::size_t i = 0; i < 1000; ++i) {
                const Id note = middle_note(g, places[i % places.size()].first, places[i % places.size()].second);
                history.push_back(cur);
                cur = apply_primitive(cur, make_set(cur, note, Property::note_pitch, other_pitch(cur, note)).value())
                          .value();
            }
            const std::int64_t held = heap_counts().live_bytes - start;
            std::printf("[T-M01-12] %s 1000 single-note revisions held: %.1f MiB (%.1f KiB per revision)\n", name,
                        static_cast<double>(held) / 1048576.0, static_cast<double>(held) / 1000.0 / 1024.0);
        }
        // Latency: the single-note edit alone.
        {
            std::vector<double> edit_ns;
            Score cur = g.score;
            for (std::size_t i = 0; i < 2000; ++i) {
                const auto& [s, b] = places[i % places.size()];
                const Id note = middle_note(g, s, b);
                const Primitive p = make_set(cur, note, Property::note_pitch, other_pitch(cur, note)).value();
                auto t0 = Clock::now();
                auto next = apply_primitive(cur, p);
                edit_ns.push_back(ns_since(t0));
                REQUIRE(next.has_value());
                cur = std::move(next).value();
            }
            std::printf("[T-M01-12] %s single-note edit (primitive): median %.1f us, p99 %.1f us\n", name,
                        pct(edit_ns, 0.5) / 1000.0, pct(edit_ns, 0.99) / 1000.0);
        }
        // The model work of submitted single-note edits, and snapshot acquire.
        {
            PerfServices services;
            auto doc = ModelDocument::create(g.score, services);
            REQUIRE(doc.has_value());
            // The very first acquire of a new document is counted too.
            std::vector<double> acquire_ns;
            acquire_ns.reserve(acquires); // before counting: the samples' own storage
            const std::int64_t a0 = heap_counts().allocations;
            for (std::size_t i = 0; i < acquires; ++i) {
                auto t0 = Clock::now();
                {
                    Snapshot snap = (*doc)->acquire({1, 0});
                    if (!snap) {
                        FAIL("no snapshot");
                    }
                }
                acquire_ns.push_back(ns_since(t0));
            }
            const std::int64_t acquire_allocations = heap_counts().allocations - a0;
            std::vector<double> submit_ns;
            for (std::size_t i = 0; i < edits; ++i) {
                const Snapshot snap = (*doc)->acquire({0, 0});
                const Score& cur = snap->score;
                const auto& [s, b] = places[i % places.size()];
                const Id note = middle_note(g, s, b);
                std::vector<Primitive> tx{
                    make_set(cur, note, Property::note_pitch, other_pitch(cur, note)).value()};
                const RevisionNumber rev = snap->number;
                auto t0 = Clock::now();
                auto change = (*doc)->submit({rev, false, false, 0, "pitch", std::move(tx)});
                submit_ns.push_back(ns_since(t0));
                REQUIRE(change.has_value());
                (*doc)->collect();
            }
            std::printf("[T-M01-12] %s submitted single-note edit (model work, incremental validation): median "
                        "%.1f us, p99 %.1f us\n",
                        name, pct(submit_ns, 0.5) / 1000.0, pct(submit_ns, 0.99) / 1000.0);
            if (counting) {
                std::printf("[T-M01-12] %s snapshot acquire+release: median %.0f ns, p99 %.0f ns; %lld "
                            "allocations in %zu calls\n",
                            name, pct(acquire_ns, 0.5), pct(acquire_ns, 0.99),
                            static_cast<long long>(acquire_allocations), acquires);
            }
            (*doc)->close();
        }
    }
}
