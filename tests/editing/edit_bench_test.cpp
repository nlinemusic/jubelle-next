// Latency of editing existing music (SPEC-021 section 22: R-204, R-205,
// R-207), T-M02-05, on the ORCH-40x300 equivalent of T-M01-12's
// performance support (tests/model/transactions/perf_support.h, used
// unchanged: 40 staves, 300 bars of 4/4, about 144 000 events, staccatos,
// slurs, hairpins and ties). Command time is the full pipeline (core,
// tidy, repair, validation and commit, SPEC-021 section 22), measured with
// the step undone after each run so that every run edits the same music.
// The reference machines of SPEC-900 section 5.1 are not available; the
// numbers are the container's. In optimised builds without a sanitizer the
// single-command commands are checked against R-205's p99 bound (2 ms) with
// a margin of two for the container; the p95 figures are printed.
#include "../model/transactions/perf_support.h"
#include "edit_support.h"

#include <catch2/catch_test_macros.hpp>

#include <algorithm>
#include <chrono>
#include <cstdio>
#include <cstdlib>

namespace {

double percentile(std::vector<double> v, double p) {
    std::sort(v.begin(), v.end());
    return v[static_cast<std::size_t>(p * static_cast<double>(v.size() - 1))];
}

} // namespace

TEST_CASE("SPEC-021-R-205 SPEC-021-R-207 single-command latency on an ORCH-40x300 equivalent (measured)") {
#if defined(NDEBUG) && !JUBELLE_SANITIZER_BUILD && !JM_PERF_SANITIZED
    std::size_t staves = 40, players = 37, bar_count = 300, runs = 200;
    if (const char* v = std::getenv("JUBELLE_BENCH_BARS")) bar_count = std::strtoull(v, nullptr, 10);
    if (const char* v = std::getenv("JUBELLE_BENCH_RUNS")) runs = std::strtoull(v, nullptr, 10);
    bool gate = true; // not const: a constant condition is MSVC C4127 (T-M01-14)
#else
    const std::size_t staves = 4, players = 4, bar_count = 12, runs = 10;
    bool gate = false;
#endif
    jm_perf::Generated g = jm_perf::orch_like(staves, players, bar_count);
    etest::EditSession s(g.score);
    const jubelle::model::Score base = s.score();
    // An event in the middle of the score: staff 20, bars 100.. (12 events a bar:
    // eight sixteenths, then four eighths).
    const std::size_t staff = staves / 2;
    auto event_at = [&](std::size_t bar, std::size_t index) {
        return base.children(g.voices[staff][bar], jubelle::model::Slot::voice_items)[index];
    };
    struct Bench {
        const char* id;
        std::map<std::string, std::string> params;
        std::function<jubelle::editing::Selection(std::size_t)> select;
        bool single_command; // checked against R-205
    };
    auto one = [&](std::size_t index) {
        return [&, index](std::size_t k) { return etest::single(event_at(bar_count / 3 + k % (bar_count / 3), index)); };
    };
    const std::vector<Bench> benches{
        {"marking.add", {{"kind", "accent"}}, one(9), true},                 // R-207 add one articulation
        {"duration.set", {{"value", "8"}}, one(2), true},                    // lengthen a sixteenth
        {"edit.delete", {}, one(9), true},
        {"voice.move", {{"voice", "2"}}, one(9), true},
        {"note.split", {{"at", "1/16"}}, one(9), true},
        {"tie.remove", {},
         [&](std::size_t k) { // the last eighth of every fourth bar is tied over the barline
             const std::size_t n = std::max<std::size_t>(1, bar_count / 12);
             return etest::single(event_at(4 * (n + k % n) + 3, 11));
         },
         true},
        {"beam.set", {{"mode", "breakAll"}}, one(3), true},
        {"chord.addPitch", {{"letter", "A"}, {"alteration", "1"}}, one(4), true}, // A sharp: never in the chord
        {"tuplet.createRange", {{"actual", "3"}, {"normal", "2"}},
         [&](std::size_t k) {
             const std::size_t b = bar_count / 3 + k % (bar_count / 3);
             return etest::list({event_at(b, 0), event_at(b, 1)});
         },
         true},
    };
    for (const Bench& b : benches) {
        if (const char* only = std::getenv("JUBELLE_BENCH_ONLY"); only && std::string(only) != b.id) continue;
        std::vector<double> us;
        for (std::size_t k = 0; k < runs; ++k) {
            s.selection = b.select(k);
            const auto node = s.run->editor->history().current();
            const auto t0 = std::chrono::steady_clock::now();
            const bool ok = s.cmd(b.id, b.params);
            const auto t1 = std::chrono::steady_clock::now();
            INFO(b.id << " run " << k << " " << std::string(jubelle::editing::reason_id(s.last_failure.reason)));
            REQUIRE(ok);
            REQUIRE(s.run->editor->history().current() != node);
            us.push_back(std::chrono::duration<double, std::micro>(t1 - t0).count());
            REQUIRE(s.run->editor->undo());
        }
        const double p50 = percentile(us, 0.5), p95 = percentile(us, 0.95), p99 = percentile(us, 0.99);
        std::printf("[T-M02-05] %-20s %zu staves x %zu bars: median %.0f us, p95 %.0f us, p99 %.0f us (R-205: <= 1 ms p95, <= 2 ms p99)\n",
                    b.id, staves, bar_count, p50, p95, p99);
        if (gate && b.single_command) CHECK(p99 <= 4000.0);
    }
    // R-204: the enabled predicate of every command.
    {
        std::vector<double> us;
        const auto ids = s.registry.ids();
        for (std::size_t k = 0; k < runs; ++k)
            for (const std::string& id : ids) {
                const auto t0 = std::chrono::steady_clock::now();
                (void)s.pipeline->enabled(id, etest::single(event_at(bar_count / 2, 0)), s.input);
                const auto t1 = std::chrono::steady_clock::now();
                us.push_back(std::chrono::duration<double, std::micro>(t1 - t0).count());
            }
        std::printf("[T-M02-05] enabled predicates: p99 %.1f us (R-204: <= 50 us p99)\n", percentile(us, 0.99));
        if (gate) CHECK(percentile(us, 0.99) <= 50.0);
    }
    CHECK(etest::Harness::dump_of(s.score()) == etest::Harness::dump_of(base));
}
