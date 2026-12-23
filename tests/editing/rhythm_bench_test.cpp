// Latency measurements of the rhythm notation engine (SPEC-021-R-208,
// R-205 and R-219 command share), T-M02-02. These tests measure and print;
// they do not gate on time (SPEC-021-R-230 puts the gated benchmarks in the
// benchmark suite, ARCH-R-44). The M01 score generator JG1 builds no model
// documents yet, so the "big score" here is built by this file: 18 staves x
// 200 bars of 4/4 quarter notes (the size of SPEC-900's BB-18x200, not its
// content).
#include "rhythm_support.h"

#include "jubelle/editing/command.h"

#include <catch2/catch_test_macros.hpp>

#include <algorithm>
#include <chrono>
#include <memory>
#include <cstdio>
#include <random>

using namespace rtest;

namespace {

using Steady = std::chrono::steady_clock;

double micros(Steady::duration d) { return std::chrono::duration<double, std::micro>(d).count(); }

struct Stats {
    double median, p95, p99;
};
Stats stats(std::vector<double> v) {
    std::sort(v.begin(), v.end());
    auto at = [&](double q) { return v[std::min(v.size() - 1, static_cast<std::size_t>(q * static_cast<double>(v.size())))]; };
    return {at(0.5), at(0.95), at(0.99)};
}

#ifdef NDEBUG
constexpr int repeats = 5000;
constexpr std::size_t big_staves = 18, big_bars = 200;
constexpr int edits = 300;
#else
constexpr int repeats = 500;
constexpr std::size_t big_staves = 6, big_bars = 40;
constexpr int edits = 60;
#endif

} // namespace

TEST_CASE("SPEC-021-R-208 notate of one bar of one voice (32 segments): measured") {
    const auto h = rh::Hierarchy::for_bar(meter("4/4"), R(1), rh::BarShape::regular).value();
    // 32 segments on a 64th grid: (1, 3) pairs, i.e. 64th and dotted 32nd.
    std::vector<std::pair<Rational, Rational>> segs;
    for (std::int64_t at = 0; at < 64; at += 4) {
        segs.push_back({R(at, 64), R(1, 64)});
        segs.push_back({R(at + 1, 64), R(3, 64)});
    }
    REQUIRE(segs.size() == 32);
    std::vector<double> samples;
    std::size_t values = 0;
    for (int r = 0; r < repeats; ++r) {
        const auto t0 = Steady::now();
        for (const auto& [on, len] : segs) {
            auto w = rh::write_values(r % 2 ? rh::SegmentKind::sound : rh::SegmentKind::rest, on, len, h, {});
            values += w ? w->size() : 0;
        }
        samples.push_back(micros(Steady::now() - t0));
    }
    const Stats s = stats(samples);
    std::printf("[T-M02-02] R-208 notate one 4/4 bar, %zu segments: median %.1f us, p95 %.1f us (target <= 20 us median)\n",
                segs.size(), s.median, s.p95);
    CHECK(values > 0);
}

TEST_CASE("SPEC-021-R-205 write latency on a big score: core and tidy, and the whole pipeline") {
    Doc d = doc("4/4", static_cast<int>(big_bars), static_cast<int>(big_staves));
    for (std::size_t st = 0; st < big_staves; ++st)
        for (std::size_t b = 0; b < big_bars; ++b) fill(d, st, b, 1, "4C4 4D4 4E4 4F4");
    must_be_valid(d.score);
    std::mt19937_64 rng(2026);
    auto random_write = [&] {
        const std::size_t st = rng() % big_staves;
        const std::int64_t beat = static_cast<std::int64_t>(rng() % (big_bars * 4 - 2));
        return sound(d, R(beat, 4), R(1 + static_cast<std::int64_t>(rng() % 3), 8), "G4", st, 1);
    };
    // Core + tidy (the edit layer without validation and commit).
    std::vector<double> core;
    for (int i = 0; i < edits; ++i) {
        const auto r = random_write();
        const auto t0 = Steady::now();
        auto ps = rh::plan_write(d.score, r, {});
        REQUIRE(ps);
        REQUIRE(rh::tidy(d.score, *ps, {}, {}));
        core.push_back(micros(Steady::now() - t0));
    }
    const Stats c = stats(core);
    std::printf("[T-M02-02] write core+tidy, %zu staves x %zu bars: median %.0f us, p95 %.0f us, p99 %.0f us\n",
                big_staves, big_bars, c.median, c.p95, c.p99);
    // The whole pipeline: core, tidy, model validation and commit through the
    // history (SPEC-021 section 22 "command time").
    NullServices services;
    ManualClock clock;
    auto document = ModelDocument::create(d.score, services).value();
    auto port = std::make_unique<ModelDocumentPort>(*document);
    auto editor = std::make_unique<Editor>(*port, clock);
    rh::WriteRequest current;
    CommandRegistry registry;
    CommandInfo info;
    info.id = "test.write";
    info.name = "write";
    info.core = [&](const CommandContext& ctx) -> jubelle::core::Result<Proposal, CommandFailure> {
        auto ps = rh::plan_write(ctx.snapshot, current, {});
        if (!ps) return jubelle::core::Unexpected<CommandFailure>(ps.error());
        Proposal p;
        p.primitives = std::move(ps).value();
        return p;
    };
    REQUIRE(registry.add(info));
    PipelineStages stages;
    stages.rhythm_tidy = rh::tidy_stage();
    std::vector<double> full;
    {
        Pipeline pipeline(registry, *editor, stages);
        for (int i = 0; i < edits / 3; ++i) {
            current = random_write();
            const auto t0 = Steady::now();
            auto run = pipeline.run("test.write", {}, {});
            full.push_back(micros(Steady::now() - t0));
            REQUIRE(run);
        }
    }
    const Stats f = stats(full);
    std::printf("[T-M02-02] write through the pipeline (incl. model validation, commit): median %.0f us, p95 %.0f us\n",
                f.median, f.p95);
    editor.reset();
    port.reset();
    document->close();
    while (document->backlog()) document->collect();
    CHECK(!core.empty());
}
