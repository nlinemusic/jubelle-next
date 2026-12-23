// Golden tests of the command contract and pipeline (SPEC-021 section 5,
// section 21.1), by requirement ID.
#include "support.h"

#include "jubelle/editing/command.h"

#include <catch2/catch_test_macros.hpp>

#include <algorithm>
#include <cctype>
#include <sstream>

using namespace edtest;

namespace {

CommandInfo set_title_command() {
    CommandInfo c;
    c.id = "score.setTitle";
    c.name = "set-title";
    c.edit_class = EditClass::metadata;
    c.coalescible = true;
    c.parameter_defaults = {{"title", "Untitled"}};
    c.enabled = [](const CommandContext&) { return true; };
    c.core = [](const CommandContext& ctx) -> jubelle::core::Result<Proposal, CommandFailure> {
        Proposal p;
        auto set = make_set(ctx.snapshot, Id(), Property::score_title,
                            std::optional<std::string>(ctx.parameters.at("title")));
        if (!set) return jubelle::core::Unexpected<CommandFailure>(CommandFailure{});
        p.primitives.push_back(*set);
        p.selection_after = ctx.selection;
        if (auto s = ctx.parameters.find("session"); s != ctx.parameters.end())
            p.merge = MergeKey{"field:title", std::stoull(s->second)};
        return p;
    };
    return c;
}

// Changes the pitch of the selected note; refuses without a selection.
CommandInfo pitch_command(FixtureIds ids) {
    CommandInfo c;
    c.id = "note.setPitch";
    c.name = "change-pitch";
    c.edit_class = EditClass::music;
    c.enabled = [](const CommandContext& ctx) { return ctx.selection.kind != SelectionKind::none; };
    c.core = [ids](const CommandContext& ctx) -> jubelle::core::Result<Proposal, CommandFailure> {
        if (ctx.selection.kind == SelectionKind::none) {
            CommandFailure f;
            f.reason = Reason::no_target;
            f.location = Location{"1", "1", "Oboe"};
            return jubelle::core::Unexpected<CommandFailure>(f);
        }
        auto items = subtree_of(ctx.snapshot, ids.event).value();
        const auto letter = ctx.parameters.at("letter") == "G" ? Letter::G : Letter::E;
        std::get<NoteData>(items.back().data).pitch = SpelledPitch::make(letter, Rational(), 4).value();
        Proposal p;
        p.primitives.push_back(make_replace_items(ctx.snapshot, ids.voice, {items}).value());
        p.selection_after.kind = SelectionKind::single;
        p.selection_after.ids = {ids.note};
        p.input_after.note_input = true;
        p.name = StepName{"change-pitch", {{"count", std::int64_t{1}, false}}};
        p.merge = MergeKey{"never", 1}; // not coalescible: must be ignored
        return p;
    };
    c.parameter_defaults = {{"letter", "G"}};
    return c;
}

} // namespace

TEST_CASE("SPEC-021-R-001 commands register an ID, name, edit class, parameters and an enabled predicate") {
    CommandRegistry reg;
    REQUIRE(reg.add(set_title_command()));
    CHECK(!reg.add(set_title_command())); // duplicate ID
    CommandInfo nameless = set_title_command();
    nameless.id = "x";
    nameless.name.clear();
    CHECK(!reg.add(nameless));
    CHECK(reg.find("score.setTitle") != nullptr);
    CHECK(reg.find("score.setTitle")->edit_class == EditClass::metadata);
    CHECK(reg.ids() == std::vector<std::string>{"score.setTitle"});
    Harness h;
    FixtureIds ids = h.ids;
    REQUIRE(reg.add(pitch_command(ids)));
    Pipeline pipe(reg, *h.editor);
    CHECK(!pipe.enabled("note.setPitch", Selection{}, InputState{}));
    Selection one;
    one.kind = SelectionKind::single;
    one.ids = {ids.note};
    CHECK(pipe.enabled("note.setPitch", one, InputState{}));
    CHECK(!pipe.enabled("missing", one, InputState{}));
}

TEST_CASE("SPEC-021-R-002 SPEC-021-INV-06 a core is deterministic: the same inputs give equal proposals") {
    Harness h;
    auto cmd = pitch_command(h.ids);
    Selection one;
    one.kind = SelectionKind::single;
    one.ids = {h.ids.note};
    InputState input;
    std::map<std::string, std::string> params{{"letter", "G"}}, prefs;
    const Score s = h.score();
    CommandContext ctx{s, one, input, params, prefs};
    auto a = cmd.core(ctx);
    auto b = cmd.core(ctx);
    REQUIRE(a);
    REQUIRE(b);
    CHECK(a->primitives == b->primitives);
    CHECK(a->selection_after == b->selection_after);
}

TEST_CASE("SPEC-021-R-003 a command that changes nothing creates no transaction and no step") {
    Harness h;
    CommandRegistry reg;
    REQUIRE(reg.add(set_title_command()));
    Pipeline pipe(reg, *h.editor);
    REQUIRE(pipe.run("score.setTitle", Selection{}, InputState{}, {{"title", "Same"}}));
    h.editor->end_session();
    auto queue = h.document->subscribe().value();
    auto r = pipe.run("score.setTitle", Selection{}, InputState{}, {{"title", "Same"}});
    REQUIRE(r);
    CHECK(r->commit.outcome == CommitOutcome::no_step);
    CHECK(r->commit.change == nullptr);
    CHECK(!queue->take());
    CHECK(h.editor->history().size() == 2);
    queue.reset();
}

TEST_CASE("SPEC-021-R-005 SPEC-021-R-199 SPEC-021-INV-01 a command is one transaction and one step, with name, selections and origin") {
    Harness h;
    CommandRegistry reg;
    REQUIRE(reg.add(pitch_command(h.ids)));
    std::vector<std::string> seen;
    PipelineStages stages;
    stages.link_prestep = [&](const StageContext&, std::vector<Primitive>&) -> jubelle::core::Result<void, CommandFailure> {
        seen.push_back("link");
        return {};
    };
    stages.rhythm_tidy = [&](const StageContext& sc, std::vector<Primitive>& p) -> jubelle::core::Result<void, CommandFailure> {
        seen.push_back("tidy");
        // The stage sees the state after the core.
        CHECK(std::get<NoteData>(sc.after.find(h.ids.note)->data).pitch.letter() == Letter::G);
        CHECK(p.size() == 1);
        return {};
    };
    stages.reference_repair = [&](const StageContext&, std::vector<Primitive>&) -> jubelle::core::Result<void, CommandFailure> {
        seen.push_back("repair");
        return {};
    };
    stages.propagation = [&](const StageContext& sc, std::vector<Primitive>& p) -> jubelle::core::Result<void, CommandFailure> {
        seen.push_back("propagate");
        // Follower primitives join the same transaction.
        p.push_back(make_set(sc.after, Id(), Property::score_subtitle, std::optional<std::string>("follower")).value());
        return {};
    };
    stages.repair_propagated = [&](const StageContext&, std::vector<Primitive>&) -> jubelle::core::Result<void, CommandFailure> {
        seen.push_back("repair2");
        return {};
    };
    Pipeline pipe(reg, *h.editor, stages);
    auto queue = h.document->subscribe().value();
    Selection one;
    one.kind = SelectionKind::single;
    one.ids = {h.ids.note};
    auto r = pipe.run("note.setPitch", one, InputState{}, {}, {}, Origin::user_command);
    REQUIRE(r);
    CHECK(seen == std::vector<std::string>{"link", "tidy", "repair", "propagate", "repair2"});
    CHECK(r->commit.outcome == CommitOutcome::new_step);
    int notes = 0;
    while (queue->take()) ++notes;
    CHECK(notes == 1);
    const auto& step = *h.editor->history().node(r->commit.node)->step;
    CHECK(step.name.key == "change-pitch");
    CHECK(step.before == one);
    CHECK(step.after.ids == std::vector<Id>{h.ids.note});
    CHECK(step.primitives->size() == 2);
    CHECK(r->input.note_input);
    REQUIRE(h.editor->undo());
    CHECK(h.score().metadata().subtitle == std::nullopt);
    queue.reset();
}

TEST_CASE("SPEC-021-R-005 step 6 a validation failure discards the whole transaction") {
    Harness h;
    CommandRegistry reg;
    CommandInfo c;
    c.id = "layouts.removeAll";
    c.name = "remove-layouts";
    c.edit_class = EditClass::layout;
    c.core = [](const CommandContext& ctx) -> jubelle::core::Result<Proposal, CommandFailure> {
        Proposal p;
        // Each primitive is applicable, but the document would have no
        // full-score layout (SPEC-001-R-181).
        p.primitives.push_back(make_delete(ctx.snapshot, ctx.snapshot.children(Id(), Slot::score_layouts).front()).value());
        return p;
    };
    REQUIRE(reg.add(c));
    Pipeline pipe(reg, *h.editor);
    const auto d = h.dump();
    auto r = pipe.run("layouts.removeAll", Selection{}, InputState{});
    REQUIRE(!r);
    CHECK(r.error().code == ErrorCode::model_invariant);
    CHECK(h.dump() == d);
    CHECK(h.editor->history().size() == 1);
}

TEST_CASE("SPEC-021-R-006 layout-class commands skip rhythm tidy and propagation") {
    Harness h;
    CommandRegistry reg;
    CommandInfo c;
    c.id = "layout.add";
    c.name = "add-layout";
    c.edit_class = EditClass::layout;
    FixtureIds ids = h.ids;
    c.core = [ids](const CommandContext& ctx) -> jubelle::core::Result<Proposal, CommandFailure> {
        Proposal p;
        p.primitives = plan_create_layout(ctx.snapshot, LayoutKind::custom, "Extra", {ids.player}).value().primitives;
        return p;
    };
    REQUIRE(reg.add(c));
    std::vector<std::string> seen;
    auto note = [&](const char* what) {
        return [&seen, what](const StageContext&, std::vector<Primitive>&) -> jubelle::core::Result<void, CommandFailure> {
            seen.push_back(what);
            return {};
        };
    };
    PipelineStages stages{note("link"), note("tidy"), note("repair"), note("propagate"), note("repair2")};
    Pipeline pipe(reg, *h.editor, stages);
    REQUIRE(pipe.run("layout.add", Selection{}, InputState{}));
    CHECK(seen == std::vector<std::string>{"repair"});
}

TEST_CASE("SPEC-021-R-011 SPEC-021-R-229 a failure carries a reason code, a location and a plain message") {
    Harness h;
    CommandRegistry reg;
    REQUIRE(reg.add(pitch_command(h.ids)));
    Pipeline pipe(reg, *h.editor);
    // Disabled commands are refused before the core runs.
    auto refused = pipe.run("note.setPitch", Selection{}, InputState{});
    REQUIRE(!refused);
    CHECK(refused.error().reason == Reason::none);
    // A core failure carries its reason and location; nothing changes.
    CommandInfo raw = pitch_command(h.ids);
    raw.id = "note.setPitchRaw";
    raw.enabled = nullptr;
    REQUIRE(reg.add(raw));
    const auto d = h.dump();
    auto r = pipe.run("note.setPitchRaw", Selection{}, InputState{});
    REQUIRE(!r);
    CHECK(r.error().reason == Reason::no_target);
    CHECK(reason_id(r.error().reason) == "X-NO-TARGET");
    CHECK(h.dump() == d);
    const auto text = message(r.error());
    CHECK(text.find("bar 1, beat 1, Oboe") != std::string::npos);
    // Every reason's message: a location, no IDs, no technical words.
    const char* deny[] = {"transaction", "primitive", "id", "voice stream", "fragment", "segment",
                          "journal", "checksum", "snapshot", "node", "hash"};
    for (int k = 0; k <= static_cast<int>(Reason::voice_limit); ++k) {
        CommandFailure f;
        f.reason = static_cast<Reason>(k);
        f.location = Location{"12", "3", "Trumpet 1"};
        std::string m = message(f);
        CHECK(m.find("bar 12, beat 3, Trumpet 1") != std::string::npos);
        std::string lower = m;
        std::transform(lower.begin(), lower.end(), lower.begin(), [](unsigned char ch) { return static_cast<char>(std::tolower(ch)); });
        for (const char* term : deny) {
            // whole-word match
            std::string t = term;
            for (std::size_t at = lower.find(t); at != std::string::npos; at = lower.find(t, at + 1)) {
                const bool left = at == 0 || !std::isalpha(static_cast<unsigned char>(lower[at - 1]));
                const bool right = at + t.size() >= lower.size() ||
                                   !std::isalpha(static_cast<unsigned char>(lower[at + t.size()]));
                CHECK_FALSE((left && right));
            }
        }
        CHECK((k == 0 || !reason_id(f.reason).empty()));
    }
}

TEST_CASE("SPEC-020-R-112 undo-failure messages use no forbidden terms") {
    const char* deny[] = {"journal", "checksum", "crc", "checkpoint", "transaction", "segment",
                          "snapshot", "record", "node", "id", "hash"};
    for (auto kind : {MoveKind::undo, MoveKind::redo, MoveKind::jump}) {
        std::string lower = undo_failure_message(kind, "Add slur");
        std::transform(lower.begin(), lower.end(), lower.begin(), [](unsigned char ch) { return static_cast<char>(std::tolower(ch)); });
        std::istringstream words(lower);
        std::string w;
        while (words >> w) {
            while (!w.empty() && !std::isalpha(static_cast<unsigned char>(w.back()))) w.pop_back();
            for (const char* term : deny) CHECK(w != term);
        }
    }
}

TEST_CASE("SPEC-021-R-012 a partial completion is reported and kept with the step") {
    Harness h;
    CommandRegistry reg;
    CommandInfo c = set_title_command();
    c.id = "paste.partial";
    c.coalescible = false;
    auto inner = c.core;
    c.core = [inner](const CommandContext& ctx) -> jubelle::core::Result<Proposal, CommandFailure> {
        auto p = inner(ctx);
        if (p) p->partial = PartialReport{4, 12, {"bar 3, Drums", "bar 4, Drums"}};
        return p;
    };
    REQUIRE(reg.add(c));
    Pipeline pipe(reg, *h.editor);
    auto r = pipe.run("paste.partial", Selection{}, InputState{}, {{"title", "Pasted"}});
    REQUIRE(r);
    REQUIRE(r->partial);
    CHECK(r->partial->left_out == 12);
    const auto& step = *h.editor->history().node(r->commit.node)->step;
    REQUIRE(step.details);
    CHECK(step.details->first_locations.size() == 2);
}

TEST_CASE("SPEC-021-R-013 undo and redo restore the selection before and after the command") {
    Harness h;
    CommandRegistry reg;
    REQUIRE(reg.add(pitch_command(h.ids)));
    Pipeline pipe(reg, *h.editor);
    Selection before;
    before.kind = SelectionKind::list;
    before.ids = {h.ids.event, h.ids.note};
    REQUIRE(pipe.run("note.setPitch", before, InputState{}));
    auto u = h.editor->undo();
    REQUIRE(u);
    CHECK(u->selection == before);
    auto r = h.editor->redo();
    REQUIRE(r);
    CHECK(r->selection.ids == std::vector<Id>{h.ids.note});
}

TEST_CASE("SPEC-021-R-015 SPEC-021-R-199 only coalescible commands merge, per field editing session") {
    Harness h;
    CommandRegistry reg;
    REQUIRE(reg.add(set_title_command()));
    REQUIRE(reg.add(pitch_command(h.ids)));
    Pipeline pipe(reg, *h.editor);
    for (const char* t : {"A", "Al", "All"}) REQUIRE(pipe.run("score.setTitle", Selection{}, InputState{}, {{"title", t}, {"session", "5"}}));
    CHECK(h.editor->history().size() == 2);
    // A non-coalescible command never merges even if its core offers a key.
    Selection one;
    one.kind = SelectionKind::single;
    one.ids = {h.ids.note};
    auto p1 = pipe.run("note.setPitch", one, InputState{});
    REQUIRE(p1);
    auto p2 = pipe.run("note.setPitch", one, InputState{}, {{"letter", "E"}});
    REQUIRE(p2);
    CHECK(p2->commit.outcome == CommitOutcome::new_step);
    CHECK(h.editor->history().size() == 4);
}

TEST_CASE("SPEC-021-R-202 cancelling primitives are compacted before commit") {
    Harness h;
    CommandRegistry reg;
    CommandInfo c;
    c.id = "title.twice";
    c.name = "set-title";
    c.edit_class = EditClass::metadata;
    c.core = [](const CommandContext& ctx) -> jubelle::core::Result<Proposal, CommandFailure> {
        Proposal p;
        auto first = make_set(ctx.snapshot, Id(), Property::score_title, std::optional<std::string>("tmp")).value();
        SetPrimitive second{Id(), Property::score_title, first.new_value, std::optional<std::string>("final")};
        p.primitives = {first, second};
        return p;
    };
    REQUIRE(reg.add(c));
    Pipeline pipe(reg, *h.editor);
    auto r = pipe.run("title.twice", Selection{}, InputState{});
    REQUIRE(r);
    CHECK(h.editor->history().node(r->commit.node)->step->primitives->size() == 1);
    CHECK(h.score().metadata().title == std::optional<std::string>("final"));
}
