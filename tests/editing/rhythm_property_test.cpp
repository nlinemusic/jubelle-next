// Property tests of the rhythm notation engine (SPEC-021-R-222, R-223;
// SPEC-021-INV-01 to INV-06), T-M02-02: seeded random writes and regroups
// through the command pipeline with the tidy stage. After each command the
// document passes the model's document validator (every SPEC-001 invariant
// it checks, including full voices, INV-014), other voices are unchanged
// (INV-03), Regroup rhythms is sounding-equivalent (INV-05) and idempotent
// (R-223), a refused command changes nothing (INV-01), undo restores the
// document exactly and redo restores the result exactly (SPEC-020-R-102).
//
// 10^5 writes in total in optimised builds (10 seeded shards of 10^4 writes,
// one meter each, with about one Regroup rhythms per nine writes on top; see
// cases_per_shard); JUBELLE_RHYTHM_CASES overrides the writes per shard.
#include "rhythm_support.h"

#include "jubelle/editing/command.h"

#include <catch2/catch_test_macros.hpp>
#include <catch2/generators/catch_generators.hpp>
#include <catch2/generators/catch_generators_range.hpp>

#include <cstdlib>
#include <memory>
#include <random>

using namespace rtest;

namespace {

struct Run {
    NullServices services;
    ManualClock clock;
    std::unique_ptr<ModelDocument> document;
    std::unique_ptr<ModelDocumentPort> port;
    std::unique_ptr<Editor> editor;
    explicit Run(const Score& s) {
        document = ModelDocument::create(s, services).value();
        port = std::make_unique<ModelDocumentPort>(*document);
        EditorOptions o;
        o.assert_on_move_failure = false;
        o.min_budget = 0;
        editor = std::make_unique<Editor>(*port, clock, o);
    }
    ~Run() {
        editor.reset();
        port.reset();
        document->close();
        while (document->backlog()) document->collect();
    }
    Run(const Run&) = delete;
    Run& operator=(const Run&) = delete;
    Score score() { return document->acquire({1, 0})->score; }
};

// 10 x 10^4 = 10^5 writes in optimised builds (the Release job of every CI
// run, which meets SPEC-021-R-222's 10^4 per run); 10 x 300 in debug and
// sanitizer builds, where one case costs about ten times as much, so that
// the serial jobs stay in time.
std::uint64_t cases_per_shard() {
    if (const char* v = std::getenv("JUBELLE_RHYTHM_CASES")) return std::strtoull(v, nullptr, 10);
#if defined(NDEBUG) && !JUBELLE_SANITIZER_BUILD
    return 10'000;
#else
    return 300;
#endif
}

std::string dump(const Score& s) { return Harness::dump_of(s); }

std::string text(const std::vector<rh::SoundingItem>& items) {
    std::string out;
    for (const auto& it : items) {
        out += "[" + std::to_string(it.onset.num()) + "/" + std::to_string(it.onset.den()) + "+" +
               std::to_string(it.length.num()) + "/" + std::to_string(it.length.den()) + " " +
               std::to_string(static_cast<int>(it.kind));
        for (const auto& p : it.pitches) out += " " + std::to_string(p.second);
        out += "]";
    }
    return out;
}

} // namespace

TEST_CASE("SPEC-021-R-222 seeded writes keep every invariant; undo and redo restore exactly") {
    // SPEC-021-INV-01, INV-02, INV-03, INV-04, INV-05, INV-06; SPEC-020-R-102.
    struct Setup {
        const char* meter;
        Rational pickup;
    };
    const Setup setups[] = {{"4/4", R(0)},     {"3/4", R(0)},  {"6/8", R(0)},     {"2/4", R(0)},
                            {"12/8", R(0)},    {"5/4", R(0)},  {"2+2+3/8", R(0)}, {"2/2", R(0)},
                            {"9/8", R(0)},     {"4/4", R(1, 4)}};
    const int shard = GENERATE(range(0, 10));
    const Setup setup = setups[shard];
    const std::uint64_t cases = cases_per_shard();
    std::mt19937_64 rng(0x5eed0000u + static_cast<std::uint64_t>(shard));
    auto pick = [&](std::uint64_t n) { return static_cast<std::int64_t>(rng() % n); };

    const Doc d = doc(setup.meter, 3, 2, setup.pickup);
    const auto bars = BarMap::build(d.score, d.flow).value();
    const Rational flow_length = bars.length();
    std::unique_ptr<Run> run = std::make_unique<Run>(d.score);

    rh::WriteRequest current;
    CommandRegistry registry;
    CommandInfo write_cmd;
    write_cmd.id = "test.write";
    write_cmd.name = "write";
    write_cmd.edit_class = EditClass::music;
    write_cmd.core = [&](const CommandContext& ctx) -> jubelle::core::Result<Proposal, CommandFailure> {
        auto planned = rh::plan_write(ctx.snapshot, current, rh::Options::from_preferences(ctx.preferences));
        if (!planned) return jubelle::core::Unexpected<CommandFailure>(planned.error());
        Proposal p;
        p.primitives = std::move(planned).value();
        return p;
    };
    REQUIRE(registry.add(write_cmd));
    REQUIRE(registry.add(rh::regroup_command()));
    PipelineStages stages;
    stages.rhythm_tidy = rh::tidy_stage([&](const StageContext& sc) {
        return current.kind == rh::SegmentKind::rest
                   ? rh::rests_in_span(sc.after, current.voice, current.onset, current.length)
                   : std::set<Id>{};
    });
    auto pipeline = std::make_unique<Pipeline>(registry, *run->editor, stages);

    const char* pitches[] = {"C4", "D4", "E4", "F#4", "Bb3", "G5", "A3"};
    std::uint64_t writes = 0, committed = 0, refused = 0, regroups = 0;
    for (std::uint64_t i = 0; writes < cases; ++i) {
        if (i % 400 == 399) {
            // A fresh document now and then, so that histories stay short.
            pipeline.reset();
            run = std::make_unique<Run>(d.score);
            pipeline = std::make_unique<Pipeline>(registry, *run->editor, stages);
        }
        const Score before = run->score();
        const std::string before_dump = dump(before);
        std::map<std::string, std::string> prefs;
        if (pick(4) == 0) prefs["rhythm.allowDottedAcrossHalfBar"] = "on";
        if (pick(6) == 0) prefs["secondaryVoiceFill"] = "spaces";
        if (pick(8) == 0) prefs["rhythm.allowCentralSyncopation"] = pick(2) ? "on" : "off";
        const bool is_regroup = pick(10) == 0;
        const std::size_t staff = static_cast<std::size_t>(pick(2));
        const std::int64_t voice = 1 + pick(3);
        jubelle::core::Result<RunResult, CommandFailure> result = jubelle::core::Unexpected<CommandFailure>(CommandFailure{});
        Selection sel;
        std::size_t a = 0, b = 2;
        if (is_regroup) {
            ++regroups;
            a = static_cast<std::size_t>(pick(3));
            b = a + static_cast<std::size_t>(pick(static_cast<std::uint64_t>(3 - a)));
            sel.kind = SelectionKind::range;
            sel.flow = d.flow;
            sel.start = RangeEnd{d.bars[a], Rational()};
            sel.end = RangeEnd{d.bars[b], bars.duration_of(b)};
            sel.staves = {d.staves[staff]};
            result = pipeline->run("rhythm.regroup", sel, {}, {}, prefs);
        } else {
            ++writes;
            // Onsets and lengths on a sixteenth grid, sometimes a triplet grid
            // (refused outside tuplets: X-NOT-NOTATABLE).
            const std::int64_t grid = pick(12) == 0 ? 24 : 16;
            const std::int64_t slots = (flow_length.num() * grid) / flow_length.den();
            const std::int64_t start = pick(static_cast<std::uint64_t>(slots));
            const std::int64_t span = 1 + pick(static_cast<std::uint64_t>(std::min<std::int64_t>(slots - start, grid * 2)));
            current = rh::WriteRequest{};
            current.voice = rh::VoiceRef{d.flow, d.staves[staff], voice};
            current.onset = R(start, grid);
            current.length = R(span, grid);
            current.kind = pick(4) == 0 ? rh::SegmentKind::rest : rh::SegmentKind::sound;
            if (current.kind == rh::SegmentKind::sound) {
                current.notes.push_back(note(pitches[pick(7)]));
                if (pick(5) == 0) current.notes.push_back(note(pick(2) ? "C6" : "E2"));
            }
            if (pick(5) == 0) {
                if (auto v = rh::single_value(current.length, 2)) current.typed = *v;
            }
            result = pipeline->run("test.write", sel, {}, {}, prefs);
        }
        const Score after = run->score();
        if (!result) {
            ++refused;
            INFO("case " << i << " shard " << shard);
            REQUIRE(dump(after) == before_dump); // INV-01: nothing changed
            continue;
        }
        if (result->commit.outcome == CommitOutcome::no_step) {
            REQUIRE(dump(after) == before_dump); // R-003
            continue;
        }
        ++committed;
        INFO("case " << i << " shard " << shard << (is_regroup ? " regroup" : " write"));
        // Every invariant of the document validator (SPEC-001 section 7).
        auto violations = find_document_violations(after);
        REQUIRE(violations);
        if (!violations->empty()) {
            INFO(std::string(violations->front().invariant.view()) << " " << std::string(violations->front().what.view()));
            REQUIRE(violations->empty());
        }
        // INV-03: other voices and staves keep their sounding content; for
        // a regroup, every voice does (INV-05).
        for (std::size_t st = 0; st < 2; ++st)
            for (std::int64_t v = 1; v <= 3; ++v) {
                if (!is_regroup && st == staff && v == voice) continue;
                const rh::VoiceRef ref{d.flow, d.staves[st], v};
                auto form_before = rh::sounding_form(before, ref, 0, 2).value();
                auto form_after = rh::sounding_form(after, ref, 0, 2).value();
                // An absent voice (a bar without a cell is a bar rest) and
                // one that holds only rests or spaces sound alike.
                auto silent = [](const std::vector<rh::SoundingItem>& x) {
                    for (const auto& it : x)
                        if (it.kind == rh::SegmentKind::sound) return false;
                    return true;
                };
                if (silent(form_before) && silent(form_after)) continue;
                INFO("staff " << st << " voice " << v << ": " << show(d, before, st, v) << "  ->  " << show(d, after, st, v)
                              << "  (written staff " << staff << " voice " << voice << " at " << current.onset.num() << "/"
                              << current.onset.den() << " for " << current.length.num() << "/" << current.length.den() << ")");
                INFO(text(form_before) << "  ->  " << text(form_after));
                REQUIRE(form_before == form_after);
            }
        if (is_regroup) {
            // R-223: regrouping twice equals regrouping once.
            auto again = rh::plan_regroup(after, d.flow, a, b, {d.staves[staff]}, rh::Options::from_preferences(prefs));
            REQUIRE(again);
            if (!again->empty()) {
                Score twice = after;
                apply_all_to(twice, *again);
                INFO(show(d, before, staff, 1) << " -> " << show(d, after, staff, 1) << " -> " << show(d, twice, staff, 1));
                INFO(show(d, before, staff, 2) << " -> " << show(d, after, staff, 2) << " -> " << show(d, twice, staff, 2));
                INFO(show(d, before, staff, 3) << " -> " << show(d, after, staff, 3) << " -> " << show(d, twice, staff, 3));
                CHECK(again->empty());
            }
        }
        // SPEC-020-R-102: undo restores, redo restores.
        const std::string after_dump = dump(after);
        REQUIRE(run->editor->undo());
        REQUIRE(dump(run->score()) == before_dump);
        REQUIRE(run->editor->redo());
        REQUIRE(dump(run->score()) == after_dump);
    }
    INFO("writes " << writes << ", regroups " << regroups << ", committed " << committed << ", refused " << refused);
    CHECK(writes == cases);
    CHECK(committed > cases / 2);
    pipeline.reset();
}

TEST_CASE("SPEC-021-INV-06 writes are deterministic, including IDs") {
    const Doc d = doc("4/4", 3, 2);
    std::mt19937_64 rng(77);
    Score s = d.score;
    for (int i = 0; i < 200; ++i) {
        rh::WriteRequest r = sound(d, R(static_cast<std::int64_t>(rng() % 48), 16), R(1 + static_cast<std::int64_t>(rng() % 16), 16),
                                   "C4", rng() % 2, 1 + static_cast<std::int64_t>(rng() % 2));
        if (r.onset.add(r.length).value() > R(3)) continue;
        auto a = rh::plan_write(s, r, {});
        auto b = rh::plan_write(s, r, {});
        REQUIRE(static_cast<bool>(a) == static_cast<bool>(b));
        if (!a) continue;
        CHECK(*a == *b);
        auto ta = *a, tb = *b;
        REQUIRE(rh::tidy(s, ta, {}, {}));
        REQUIRE(rh::tidy(s, tb, {}, {}));
        CHECK(ta == tb);
        apply_all_to(s, ta);
    }
    must_be_valid(s);
}
