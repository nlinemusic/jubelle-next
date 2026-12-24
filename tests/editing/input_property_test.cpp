// Property tests of note input (SPEC-021-R-222; INV-01 to INV-04, INV-06,
// INV-11 by count), T-M02-03: seeded random key presses (every note-input
// command family) through the pipeline with the note-input stages. After
// each committed command the document passes the model's document
// validator (every SPEC-001 invariant it checks, including full voices,
// INV-014), undo restores the document exactly and redo restores the result
// exactly (SPEC-020-R-102); a refused command changes nothing (INV-01).
//
// 10^5 input actions in optimised builds (10 seeded shards of 10^4, one
// meter each); JUBELLE_INPUT_CASES overrides the actions per shard.
#include "input_support.h"

#include <catch2/catch_test_macros.hpp>
#include <catch2/generators/catch_generators.hpp>
#include <catch2/generators/catch_generators_range.hpp>

#include <cstdlib>
#include <random>

using namespace itest;

namespace {

std::uint64_t cases_per_shard() {
    if (const char* v = std::getenv("JUBELLE_INPUT_CASES")) return std::strtoull(v, nullptr, 10);
#if defined(NDEBUG) && !JUBELLE_SANITIZER_BUILD
    return 10'000;
#else
    return 300;
#endif
}

const char* const tokens[] = {
    "C", "D", "E", "F", "G", "A", "B", "C", "E", "G", "D", "F", "A", "B",      // letters (weighted)
    "+E", "+G", "+C", "r", "r", "#", "b", "n",                                // chords, rests, accidentals
    "d4", "d8", "d2", "d16", "d4.", "d8.", "d1", "d2.",                       // durations
    "v1", "v1", "v2", "v3", "t", "~", "3:2", "5:4", "3:2", "g8", "g16", "g-", // voices, ties, tuplets, grace
    "o+", "o-", "s+", "s-", "a+", "a-", "i3", "i-3", "i5", "i8",              // pitch changes, intervals
    "ins", "ovr", "ovr", "rep", "ovr", ">", "<", ">>", "<<", "_", "^",       // modes, caret
    "k60", "k66", "m60 m64 m64. m60.", "stop", "start"};

} // namespace

TEST_CASE("SPEC-021-R-222 seeded note-input actions keep every invariant; undo and redo restore exactly") {
    const char* meters[] = {"4/4", "3/4", "6/8", "2/4", "12/8", "5/4", "2+2+3/8", "2/2", "9/8", "3/8"};
    const int shard = GENERATE(range(0, 10));
    const std::uint64_t cases = cases_per_shard();
    std::mt19937_64 rng(0x1a9u + static_cast<std::uint64_t>(shard) * 7919u);
    auto pick = [&](std::uint64_t n) { return static_cast<std::size_t>(rng() % n); };
    const Doc d = doc(meters[shard], 3, 2);
    std::unique_ptr<Session> s = std::make_unique<Session>(d.score);
    s->key("start");
    std::uint64_t committed = 0, refused = 0, view = 0;
    std::map<std::string, std::uint64_t> reasons;
    const std::size_t n_tokens = sizeof(tokens) / sizeof(tokens[0]);
    for (std::uint64_t i = 0; i < cases; ++i) {
        if (i % 300 == 299) {
            s = std::make_unique<Session>(d.score);
            s->key("start");
        }
        std::map<std::string, std::string> prefs;
        if (pick(5) == 0) prefs["accidentalTarget"] = "last";
        if (pick(6) == 0) prefs["secondaryVoiceFill"] = "spaces";
        if (pick(8) == 0) prefs["insertScope"] = "staff";
        if (pick(8) == 0) prefs["appendBarsAtEnd"] = "always";
        if (pick(10) == 0) prefs["letterUsesBarAccidentals"] = "on";
        if (pick(10) == 0) prefs["tieExtendsInInput"] = "off";
        s->prefs = prefs;
        std::string tok = tokens[pick(n_tokens)];
        if (tok == "stop") tok = "input.stop";
        if (!s->data().active && tok != "start") tok = "start";
        {
            // Back to the start when the caret has reached the flow's end,
            // so that most actions write music.
            const auto data = s->data();
            const Score cur = s->score();
            auto bars = BarMap::build(cur, d.flow);
            if (data.active && bars && data.bar == bars->bar_at(bars->size() - 1) && data.offset == bars->duration_of(bars->size() - 1))
                tok = pick(2) ? "<<" : "start";
        }
        const Score before = s->score();
        const std::string before_dump = Harness::dump_of(before);
        const InputState input_before = s->input;
        const auto node_before = s->run->editor->history().current();
        bool ok = true;
        std::stringstream ss(tok);
        std::vector<std::string> keys;
        for (std::string k; ss >> k;) keys.push_back(k);
        // A multi-key token (a MIDI chord) is checked after its last key.
        for (std::size_t k = 0; k < keys.size(); ++k) {
            const bool last = k + 1 == keys.size();
            ok = keys[k] == "input.stop" ? s->cmd("input.stop") : s->key(keys[k]);
            if (!ok || !last) {
                if (!ok) break;
            }
        }
        const Score after = s->score();
        INFO("shard " << shard << " case " << i << " token " << tok);
        if (!ok) {
            ++refused;
            ++reasons[std::string(reason_id(s->last_failure.reason))];
            REQUIRE(Harness::dump_of(after) == before_dump); // INV-01
            if (keys.size() == 1) REQUIRE(s->input == input_before);
            continue;
        }
        if (s->run->editor->history().current() == node_before) {
            ++view;
            REQUIRE(Harness::dump_of(after) == before_dump); // R-003
            continue;
        }
        ++committed;
        auto violations = find_document_violations(after);
        REQUIRE(violations);
        if (!violations->empty()) {
            INFO(std::string(violations->front().invariant.view()) << " " << std::string(violations->front().what.view()));
            INFO(music(d, before, 0, 1) << "  ->  " << music(d, after, 0, 1));
            REQUIRE(violations->empty());
        }
        // SPEC-020-R-102: undo restores, redo restores.
        const std::string after_dump = Harness::dump_of(after);
        REQUIRE(s->run->editor->undo());
        if (keys.size() == 1) REQUIRE(Harness::dump_of(s->score()) == before_dump);
        REQUIRE(s->run->editor->redo());
        REQUIRE(Harness::dump_of(s->score()) == after_dump);
    }
    std::string why;
    for (const auto& [k, v] : reasons) why += " " + (k.empty() ? std::string("other") : k) + "=" + std::to_string(v);
    INFO("refusals:" << why);
    INFO("committed " << committed << ", refused " << refused << ", view-only " << view);
    CHECK(committed > cases / 8);
    UNSCOPED_INFO("[T-M02-03] shard " << shard << ": " << cases << " actions, committed " << committed << ", refused "
                                      << refused << ", view-only " << view);
    s.reset();
}

TEST_CASE("SPEC-021-INV-06 note input is deterministic, including IDs") {
    const Doc d = doc("4/4", 3, 2);
    std::mt19937_64 rng(4242);
    std::string script = "start";
    const std::size_t n_tokens = sizeof(tokens) / sizeof(tokens[0]);
    for (int i = 0; i < 300; ++i) {
        std::string t = tokens[rng() % n_tokens];
        if (t == "stop") continue;
        script += " " + t;
    }
    Session a(d.score), b(d.score);
    a.script(script);
    b.script(script);
    CHECK(Harness::dump_of(a.score()) == Harness::dump_of(b.score()));
    CHECK(a.input == b.input);
}
