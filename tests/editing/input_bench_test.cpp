// Latency measurements of note input (SPEC-021-R-205, R-204), T-M02-03.
// The reference documents (RD-2 = BB-18x200) need the M01 generator, which
// is not complete; an 18-staff, 200-bar document of this test's own is used
// instead, on the container's machine (not a reference machine). The
// numbers are printed, not gated.
#include "input_support.h"

#include <catch2/catch_test_macros.hpp>

#include <algorithm>
#include <chrono>

using namespace itest;

namespace {

double percentile(std::vector<double> v, double p) {
    std::sort(v.begin(), v.end());
    return v[static_cast<std::size_t>(p * static_cast<double>(v.size() - 1))];
}

} // namespace

TEST_CASE("SPEC-021-R-205 step-time entry latency (measured, not gated)") {
#if defined(NDEBUG) && !JUBELLE_SANITIZER_BUILD
    const int staves = 18, bars = 200, notes = 200;
#else
    const int staves = 4, bars = 20, notes = 20;
#endif
    Doc d = doc("4/4", bars, staves);
    // Some music on every staff so that the document is not empty.
    for (int st = 0; st < staves; ++st)
        for (int b = 0; b < bars; b += 2) fill(d, static_cast<std::size_t>(st), static_cast<std::size_t>(b), 1, "4C4 4E4 4G4 4C5");
    Session s(d.score);
    REQUIRE(s.cmd("input.start", {{"staff", std::to_string(d.staves[staves / 2].value())}}));
    REQUIRE(s.key("d8"));
    const CommandInfo* enter = s.registry.find("note.enterPitch");
    REQUIRE(enter);
    std::vector<double> core_us, total_us;
    const char* letters[] = {"C", "E", "G", "E", "C", "A"}; // stays within one octave
    for (int i = 0; i < notes; ++i) {
        const Score snap = s.score();
        std::map<std::string, std::string> params{{"letter", letters[i % 6]}, {"chord", "off"}};
        const auto t0 = std::chrono::steady_clock::now();
        CommandContext ctx{snap, s.selection, s.input, params, s.prefs};
        auto proposal = enter->core(ctx);
        const auto t1 = std::chrono::steady_clock::now();
        INFO("case " << i << " reason " << std::string(reason_id(proposal ? Reason::none : proposal.error().reason)) << " code " << static_cast<int>(proposal ? 0 : static_cast<int>(proposal.error().code)));
        REQUIRE(proposal);
        REQUIRE(s.key(letters[i % 6]));
        const auto t2 = std::chrono::steady_clock::now();
        core_us.push_back(std::chrono::duration<double, std::micro>(t1 - t0).count());
        total_us.push_back(std::chrono::duration<double, std::micro>(t2 - t1).count());
        if (s.data().offset.is_zero() && i > 0 && s.data().bar == d.bars.back()) break;
    }
    UNSCOPED_INFO("[T-M02-03] R-205 entry core (" << staves << " staves x " << bars << " bars): p95 "
                                                 << percentile(core_us, 0.95) << " us; full pipeline incl. validation p95 "
                                                 << percentile(total_us, 0.95) << " us (target 1 ms p95 for command time)");
    std::printf("[T-M02-03] R-205 entry core (%d staves x %d bars): median %.1f us, p95 %.1f us; full pipeline incl. "
                "validation: median %.1f us, p95 %.1f us (target <= 1 ms p95)\n",
                staves, bars, percentile(core_us, 0.5), percentile(core_us, 0.95), percentile(total_us, 0.5),
                percentile(total_us, 0.95));
    CHECK(!core_us.empty());
}
