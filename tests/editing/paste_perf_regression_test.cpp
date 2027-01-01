// Synthetic paste/tidy equivalence and reference preservation; ENV-I.
#include "clip_support.h"
#include <catch2/catch_test_macros.hpp>

namespace {
using namespace ctest;
void stage_equivalent(const Score& before, const Selection& destination, const InputState& input,
                      const std::map<std::string,std::string>& params, const std::map<std::string,std::string>& prefs,
                      const CommandInfo& command, bool expect_rewrite) {
    // Compare the public one-shot tidy (which derives its own after state)
    // with the actual stage on the already-applied core result, including
    // structural rewrites and exact IDs, not just note counts.
    const CommandContext ctx{before, destination, input, params, prefs};
    const auto proposal = command.core(ctx);
    REQUIRE(proposal);
    auto staged = proposal->primitives;
    auto direct = staged;
    const auto after = jubelle::model::apply_all(before, staged);
    REQUIRE(after);
    std::optional<Score> computed;
    const StageContext sc{before, *after, ctx, &computed};
    REQUIRE(rh::tidy(before, direct, rh::Options::from_preferences(prefs), {}));
    CHECK((direct != proposal->primitives) == expect_rewrite);
    REQUIRE(rh::tidy_stage()(sc, staged));
    CHECK(staged == direct);
    const auto x = jubelle::model::apply_all(before, staged);
    const auto y = jubelle::model::apply_all(before, direct);
    REQUIRE(x);
    REQUIRE(y);
    CHECK(Harness::dump_of(*x) == Harness::dump_of(*y));
    REQUIRE(computed);
    CHECK(*computed == *x);
    CHECK(Harness::dump_of(*computed) == Harness::dump_of(*x));
}
}

TEST_CASE("SPEC-021-R-005 SPEC-021-R-075 SPEC-021-R-202 paste tidy snapshot matches standalone replay") {
    using namespace ctest;
    auto d = doc("4/4", 6, 2);
    fill(d, 0, 0, 1, "4C4 4E4 4G4 4A4");
    fill(d, 0, 1, 1, "1D4");
    fill(d, 0, 2, 1, "1E4");
    fill(d, 0, 3, 1, "2F4 2G4");
    fill(d, 1, 0, 1, "1C3");
    fill(d, 1, 3, 1, "1E3");
    ClipSession session(d.score);
    const auto initial = session.score();
    const auto original = Harness::dump_of(initial);
    const auto* command = session.registry.find("edit.paste");
    REQUIRE(command);
    session.selection = range(d, initial, 0, R(0), 1, R(0), {0, 1});
    REQUIRE(session.copy());
    const auto dense = range(d, initial, 2, R(0), 3, R(0), {0});
    stage_equivalent(initial, dense, session.input, command->parameter_defaults, session.prefs, *command, false);
    // Source's absent cells on two staves must overwrite the destination's
    // old notes; the tidy can then remove a redundant rest-only cell.
    session.selection = range(d, initial, 4, R(0), 5, R(0), {0, 1});
    REQUIRE(session.copy());
    const auto sparse = range(d, initial, 3, R(0), 4, R(0), {0});
    stage_equivalent(initial, sparse, session.input, command->parameter_defaults, session.prefs, *command, true);
    session.selection = sparse;
    REQUIRE(session.cmd("edit.paste"));
    CHECK(music(d, session.score(), 0) == "4C4 4E4 4G4 4A4 | 1D4 | 1E4 | R | R | R");
    CHECK(music(d, session.score(), 1) == "1C3 | R | R | R | R | R");
    CHECK(check_step(session, initial).empty());
    REQUIRE(session.run->editor->undo());
    CHECK(Harness::dump_of(session.score()) == original);
}

TEST_CASE("SPEC-021-R-099 SPEC-021-R-100 paste tie sweep preserves nested notes and edge ties") {
    using namespace ctest;
    auto d = doc("4/4", 5, 2);
    fill(d, 0, 0, 1, "3:2/4[ 4C5 4D5 4E5 ] 2F5~");
    fill(d, 0, 1, 1, "1F5");
    fill(d, 0, 2, 1, "1G5~");
    fill(d, 0, 3, 1, "1G5");
    fill(d, 1, 0, 1, "1A3~");
    fill(d, 1, 1, 1, "1A3");
    fill(d, 1, 2, 1, "1E3~");
    fill(d, 1, 3, 1, "1E3");
    ClipSession session(d.score);
    const auto before = session.score();
    const auto dump = Harness::dump_of(before);
    session.selection = range(d, before, 0, R(0), 1, R(0), {0, 1});
    REQUIRE(session.copy());
    session.selection = range(d, before, 3, R(0), 4, R(0), {0});
    REQUIRE(session.cmd("edit.paste"));
    CHECK(music(d, session.score(), 0) == "3:2[4C5 4D5 4E5] 2F5~ | 1F5 | 1G5 | 3:2[4C5 4D5 4E5] 2F5 | R");
    CHECK(music(d, session.score(), 1) == "1A3~ | 1A3 | 1E3 | 1A3 | R");
    CHECK(check_step(session, before).empty());
    REQUIRE(session.run->editor->undo());
    CHECK(Harness::dump_of(session.score()) == dump);
}

TEST_CASE("SPEC-021-R-005 stage replay cache is explicit and never reused across unreported edits") {
    using namespace ctest;
    auto d = doc("4/4", 2, 1);
    ClipSession s(d.score);
    const auto before = s.score();
    // One stage supplies an exact snapshot. The next rewrites a primitive
    // in place, keeping the count unchanged, and supplies no snapshot. The
    // later stage must observe the actual rewritten list, not trust a stale
    // cache. Also exercise clearing the cache between link pre-step and core.
    CommandRegistry registry;
    CommandInfo command;
    command.id = "test.cachedStage";
    command.name = "test-cached-stage";
    command.edit_class = EditClass::music;
    command.core = [](const CommandContext& ctx) -> jubelle::core::Result<Proposal, CommandFailure> {
        Proposal proposal;
        proposal.primitives.push_back(make_set(ctx.snapshot, Id(), Property::score_subtitle,
                                               std::optional<std::string>("original")).value());
        return proposal;
    };
    REQUIRE(registry.add(command));
    PipelineStages stages;
    stages.link_prestep = [](const StageContext& sc, std::vector<Primitive>&) -> jubelle::core::Result<void, CommandFailure> {
        REQUIRE(sc.computed_after);
        sc.computed_after->emplace(sc.after);
        return {};
    };
    stages.rhythm_tidy = [](const StageContext& sc, std::vector<Primitive>&) -> jubelle::core::Result<void, CommandFailure> {
        CHECK(sc.after.metadata().subtitle == "original");
        REQUIRE(sc.computed_after);
        sc.computed_after->emplace(sc.after);
        return {};
    };
    stages.reference_repair = [](const StageContext& sc, std::vector<Primitive>& p) -> jubelle::core::Result<void, CommandFailure> {
        CHECK(sc.after.metadata().subtitle == "original");
        REQUIRE(p.size() == 1);
        p.front() = make_set(sc.before, Id(), Property::score_subtitle, std::optional<std::string>("rewritten")).value();
        return {};
    };
    stages.propagation = [](const StageContext& sc, std::vector<Primitive>& p) -> jubelle::core::Result<void, CommandFailure> {
        CHECK(sc.after.metadata().subtitle == "rewritten");
        const auto replay = jubelle::model::apply_all(sc.before, p);
        REQUIRE(replay);
        CHECK(*replay == sc.after);
        return {};
    };
    Pipeline pipeline(registry, *s.run->editor, stages);
    const auto result = pipeline.run(command.id, Selection{}, InputState{}, {});
    REQUIRE(result);
    CHECK(s.score().metadata().subtitle == "rewritten");
    REQUIRE(s.run->editor->undo());
    CHECK(Harness::dump_of(s.score()) == Harness::dump_of(before));
}
