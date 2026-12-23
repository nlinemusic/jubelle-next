// Golden tests of the history (SPEC-020 section 5), by requirement ID.
#include "support.h"

#include "jubelle/editing/compaction.h"

#include <catch2/catch_test_macros.hpp>

#include <thread>

using namespace edtest;

namespace {
MergeKey typing(std::uint64_t session) { return MergeKey{"text:title", session}; }
} // namespace

TEST_CASE("SPEC-020-R-02 SPEC-020-R-19 SPEC-020-R-20 commits make nodes; a new edit after undo keeps a branch") {
    Harness h;
    const NodeNumber root = h.editor->history().root();
    auto a = h.commit({h.set_title("A")});
    CHECK(a.outcome == CommitOutcome::new_step);
    CHECK(h.editor->history().node(a.node)->parent == root);
    auto b = h.commit({h.set_title("B")});
    REQUIRE(h.editor->undo());
    CHECK(h.editor->history().current() == a.node);
    CHECK(h.editor->can_redo());
    auto c = h.commit({h.set_subtitle("C")});
    CHECK(c.node != b.node);
    // The undone node is kept as a branch, Redo is unavailable (R-20).
    CHECK(h.editor->history().retained(b.node));
    CHECK(!h.editor->can_redo());
    CHECK(h.editor->history().node(a.node)->preferred == c.node);
    CHECK(h.editor->history().node(a.node)->children.size() == 2);
    // The branch is reachable by a jump.
    REQUIRE(h.editor->jump(b.node));
    CHECK(h.score().metadata().title == "B");
    CHECK(h.editor->check_invariants().empty());
}

TEST_CASE("SPEC-020-R-02 a no-op commit creates no node and does not dirty the document") {
    Harness h;
    const NodeNumber saved = h.editor->begin_save();
    REQUIRE(h.editor->saved(saved, {}));
    CHECK(!h.editor->is_dirty());
    auto r = h.commit({make_set(h.score(), Id(), Property::score_title, h.score().metadata().title).value()});
    CHECK(r.outcome == CommitOutcome::no_step);
    auto empty = h.commit({});
    CHECK(empty.outcome == CommitOutcome::no_step);
    CHECK(h.editor->history().size() == 1);
    CHECK(!h.editor->is_dirty());
}

TEST_CASE("SPEC-020-R-03 a failed transaction does not touch the history") {
    Harness h;
    h.commit({h.set_title("A")});
    auto bad = h.set_title("B");
    bad.old_value = std::optional<std::string>("not the old value");
    auto r = h.editor->commit(Harness::request({bad}));
    CHECK(!r);
    CHECK(r.error().code() == ErrorCode::model_precondition);
    CHECK(h.editor->history().size() == 2);
    CHECK(h.score().metadata().title == "A");
}

TEST_CASE("SPEC-020-R-134 an allocation-only commit creates no step") {
    Harness h;
    const auto before = h.score().allocator().next_value();
    auto r = h.commit({AllocateIdsPrimitive{3}});
    CHECK(r.outcome == CommitOutcome::no_step);
    CHECK(r.change != nullptr);
    CHECK(h.score().allocator().next_value() == before + 3);
    CHECK(h.editor->history().size() == 1);
}

TEST_CASE("SPEC-020-R-04 SPEC-020-R-14 SPEC-020-R-15 a step stores name, times, selections, origin and size") {
    Harness h;
    auto r = Harness::request({h.set_title("A")}, "edit-title");
    r.name.params = {{"count", std::int64_t{1}, false}};
    r.origin = Origin::script;
    r.script_name = "Tidy";
    r.before.kind = SelectionKind::single;
    r.before.ids = {h.ids.note};
    r.after.kind = SelectionKind::list;
    r.after.ids = {h.ids.note, h.ids.event};
    h.clock.wall = 42;
    auto made = h.editor->commit(std::move(r));
    REQUIRE(made);
    const auto& step = *h.editor->history().node(made->node)->step;
    CHECK(step.name.key == "edit-title");
    CHECK(step.first_commit_ms == 42);
    CHECK(step.last_commit_ms == 42);
    CHECK(step.before.ids.size() == 1);
    CHECK(step.after.ids.size() == 2);
    CHECK(step.origin == Origin::script);
    CHECK(step.script_name == "Tidy");
    CHECK(step.size > 0);
    CHECK(step.primitives->size() == 1);
    NameResolver resolve = [](const StepName& n) -> std::optional<std::string> {
        if (n.key == "edit-title") return std::string("Edit title");
        return std::nullopt;
    };
    CHECK(undo_entry(h.editor->undo_name(), resolve).text == "Undo Edit title");
    CHECK(undo_entry(h.editor->undo_name(), resolve).enabled);
    CHECK(redo_entry(h.editor->redo_name(), resolve).text == "Redo");
    CHECK(!redo_entry(h.editor->redo_name(), resolve).enabled);
}

TEST_CASE("SPEC-020-R-16 diagnostics omit content parameters and carry no IDs") {
    StepName name{"edit-text", {{"kind", std::string("tempo"), false},
                                {"text", std::string("Allegro moderato"), true},
                                {"count", std::int64_t{2}, false}}};
    const auto d = diagnostic_form(name);
    CHECK(d == "edit-text{kind=tempo, count=2}");
    CHECK(d.find("Allegro") == std::string::npos);
    CHECK(diagnostic_form(StepName{"paste", {}}) == "paste");
}

TEST_CASE("SPEC-020-R-06 SPEC-020-R-07 SPEC-020-R-08 undo and redo restore exact states and selections") {
    Harness h;
    const auto d0 = h.dump();
    auto r = Harness::request(h.pitch(Letter::G, 4), "change-pitch");
    r.before.kind = SelectionKind::single;
    r.before.ids = {h.ids.note};
    r.after.kind = SelectionKind::single;
    r.after.ids = {h.ids.event};
    REQUIRE(h.editor->commit(std::move(r)));
    const auto d1 = h.dump();
    CHECK(d0 != d1);
    auto u = h.editor->undo();
    REQUIRE(u);
    CHECK(h.dump() == d0);
    CHECK(u->selection.ids == std::vector<Id>{h.ids.note});
    CHECK(u->change->summary.objects.size() >= 1); // the region to bring into view
    CHECK(!h.editor->can_undo()); // unavailable at the root
    CHECK(!h.editor->undo());
    auto re = h.editor->redo();
    REQUIRE(re);
    CHECK(h.dump() == d1);
    CHECK(re->selection.ids == std::vector<Id>{h.ids.event});
    CHECK(!h.editor->can_redo());
}

TEST_CASE("SPEC-020-R-08 the allocator is not rolled back and redo recreates the same IDs") {
    Harness h;
    const auto created = h.commit(h.new_layout("Custom"));
    const auto ids_after = h.layouts();
    const auto counter = h.score().allocator().next_value();
    REQUIRE(h.editor->undo());
    CHECK(h.score().allocator().next_value() == counter);
    CHECK(h.layouts().size() + 1 == ids_after.size());
    REQUIRE(h.editor->redo());
    CHECK(h.layouts() == ids_after);
    CHECK(h.editor->history().current() == created.node);
}

TEST_CASE("SPEC-020-R-09 SPEC-020-R-10 a jump is one transaction, creates no node and follows preferred children") {
    Harness h;
    auto queue = h.document->subscribe().value();
    auto a = h.commit({h.set_title("A")});
    auto b = h.commit({h.set_title("B")});
    REQUIRE(h.editor->undo());
    REQUIRE(h.editor->undo());
    auto c = h.commit({h.set_subtitle("C")});
    auto d = h.commit({h.set_subtitle("D")});
    while (queue->take()) {
    }
    const auto nodes = h.editor->history().size();
    auto j = h.editor->jump(b.node); // up two, down two
    REQUIRE(j);
    CHECK(h.editor->history().size() == nodes);
    CHECK(h.score().metadata().title == "B");
    CHECK(h.score().metadata().subtitle == std::nullopt);
    // Exactly one notification for the whole jump.
    int notes = 0;
    while (queue->take()) ++notes;
    CHECK(notes == 1);
    // The walked edges made b's branch the main line again.
    CHECK(h.editor->history().node(h.editor->history().root())->preferred == a.node);
    CHECK(h.editor->history().node(a.node)->preferred == b.node);
    REQUIRE(h.editor->jump(d.node));
    CHECK(h.score().metadata().subtitle == std::optional<std::string>("D"));
    CHECK(h.editor->history().node(h.editor->history().root())->preferred == c.node);
    queue.reset();
}

TEST_CASE("SPEC-020-R-11 a stale background transaction is rejected during undo and leaves the history intact") {
    Harness h;
    h.commit({h.set_title("A")});
    const auto old = h.score();
    auto snap = h.document->acquire({2, 0});
    const auto base = snap->number;
    snap = {};
    REQUIRE(h.editor->undo());
    auto r = Harness::request({make_set(old, Id(), Property::score_subtitle,
                                        std::optional<std::string>("late")).value()});
    r.transaction.base = base;
    r.transaction.from_background = true;
    const auto size = h.editor->history().size();
    const auto current = h.editor->history().current();
    auto stale = h.editor->commit(std::move(r));
    REQUIRE(!stale);
    CHECK(stale.error().code() == ErrorCode::model_stale);
    CHECK(h.editor->history().size() == size);
    CHECK(h.editor->history().current() == current);
}

TEST_CASE("SPEC-020-R-12 undo is unavailable during a modal scratch operation; Escape creates no step") {
    Harness h;
    h.commit({h.set_title("A")});
    REQUIRE(h.editor->begin_modal());
    CHECK(!h.editor->can_undo());
    CHECK(!h.editor->undo());
    CHECK(!h.editor->commit(Harness::request({h.set_title("X")})));
    auto preview = h.editor->preview({h.set_title("Dragging")});
    REQUIRE(preview);
    CHECK(preview->metadata().title == "Dragging");
    CHECK(h.score().metadata().title == "A"); // never published
    h.editor->cancel_modal();
    CHECK(h.editor->history().size() == 2);
    REQUIRE(h.editor->begin_modal());
    auto done = h.editor->finish_modal(Harness::request({h.set_title("Dropped")}, "drag"));
    REQUIRE(done);
    CHECK(done->outcome == CommitOutcome::new_step);
    CHECK(h.editor->can_undo());
}

TEST_CASE("SPEC-020-R-17 SPEC-020-R-21 a composite commit is one step and scripts never merge") {
    Harness h;
    auto prims = h.new_layout("Cues");
    prims.push_back(h.set_title("With cues"));
    auto one = h.commit(prims, "apply-part-layout");
    CHECK(one.outcome == CommitOutcome::new_step);
    REQUIRE(h.editor->undo());
    CHECK(h.score().metadata().title != std::optional<std::string>("With cues"));
    REQUIRE(h.editor->redo());
    // Scripts never merge.
    for (int i = 0; i < 2; ++i) {
        auto r = Harness::request({h.set_subtitle(i ? "s2" : "s1")}, "script");
        r.origin = Origin::script;
        r.merge = typing(9);
        auto made = h.editor->commit(std::move(r));
        REQUIRE(made);
        CHECK(made->outcome == CommitOutcome::new_step);
    }
}

TEST_CASE("SPEC-020-R-103 SPEC-020-R-18 SPEC-020-R-21 SPEC-020-R-22 SPEC-020-R-23 typing merges into one step per session") {
    Harness h;
    const auto d0 = h.dump();
    std::string text;
    for (char ch : std::string("Allegro moderato")) {
        text += ch;
        auto r = h.commit({h.set_title(text)}, "edit-text", typing(1));
        CHECK(r.outcome == (text.size() == 1 ? CommitOutcome::new_step : CommitOutcome::merged));
        h.clock.advance(200);
    }
    CHECK(h.editor->history().size() == 2);
    const auto& step = *h.editor->history().node(h.editor->history().current())->step;
    CHECK(step.name.key == "edit-text");
    CHECK(step.primitives->size() == 1); // compacted (R-24)
    CHECK(step.last_commit_ms > step.first_commit_ms);
    // Leaving the box and typing again makes a second step.
    h.editor->end_session();
    CHECK(h.commit({h.set_title("Allegro")}, "edit-text", typing(1)).outcome == CommitOutcome::new_step);
    // A 30 s pause splits the session.
    h.commit({h.set_title("Allegro m")}, "edit-text", typing(2));
    h.clock.advance(30'001);
    CHECK(h.commit({h.set_title("Allegro mo")}, "edit-text", typing(2)).outcome == CommitOutcome::new_step);
    // A different key does not merge.
    CHECK(h.commit({h.set_subtitle("x")}, "edit-text", MergeKey{"text:subtitle", 2}).outcome ==
          CommitOutcome::new_step);
    // A merged name replaces the first commit's name.
    auto r = Harness::request({h.set_subtitle("xy")}, "edit-text");
    r.merge = MergeKey{"text:subtitle", 2};
    r.merged_name = StepName{"edit-text-merged", {}};
    auto merged = h.editor->commit(std::move(r));
    REQUIRE(merged);
    CHECK(merged->outcome == CommitOutcome::merged);
    CHECK(h.editor->undo_name()->key == "edit-text-merged");
    // Undo of a merged step returns to the state before the session.
    while (h.editor->can_undo()) REQUIRE(h.editor->undo());
    CHECK(h.dump() == d0);
}

TEST_CASE("SPEC-020-R-103 SPEC-020-R-21 SPEC-020-R-27 a save in the middle splits the step; undo then typing makes a new node") {
    Harness h;
    h.commit({h.set_title("Al")}, "edit-text", typing(1));
    const NodeNumber at = h.editor->begin_save();
    REQUIRE(h.editor->saved(at, {}));
    CHECK(h.commit({h.set_title("All")}, "edit-text", typing(1)).outcome == CommitOutcome::new_step);
    const auto nodes = h.editor->history().size();
    REQUIRE(h.editor->undo());
    auto again = h.commit({h.set_title("Ale")}, "edit-text", typing(1));
    CHECK(again.outcome == CommitOutcome::new_step);
    CHECK(h.editor->history().size() == nodes + 1);
}

TEST_CASE("SPEC-020-R-103 SPEC-020-R-24 SPEC-020-R-25 typing and deleting back removes the node and restores the clean state") {
    Harness h;
    h.commit({h.set_title("T")});
    const NodeNumber at = h.editor->begin_save();
    REQUIRE(h.editor->saved(at, {}));
    const std::string original = "T";
    const auto d0 = h.dump();
    h.commit({h.set_title(original + "a")}, "edit-text", typing(3));
    CHECK(h.editor->is_dirty());
    h.commit({h.set_title(original + "ab")}, "edit-text", typing(3));
    h.commit({h.set_title(original + "a")}, "edit-text", typing(3));
    auto back = h.commit({h.set_title(original)}, "edit-text", typing(3));
    CHECK(back.outcome == CommitOutcome::merged_out);
    CHECK(h.editor->history().current() == at);
    CHECK(h.editor->history().size() == 2);
    CHECK(!h.editor->is_dirty());
    CHECK(h.dump() == d0);
    CHECK(!h.editor->can_redo());
}

TEST_CASE("SPEC-020-R-24 compaction rules are exact") {
    SetPrimitive ab{Id(), Property::score_title, std::optional<std::string>("a"), std::optional<std::string>("b")};
    SetPrimitive bc{Id(), Property::score_title, std::optional<std::string>("b"), std::optional<std::string>("c")};
    SetPrimitive other{Id(), Property::score_subtitle, std::optional<std::string>("x"), std::optional<std::string>("y")};
    auto out = compact({ab, bc});
    REQUIRE(out.size() == 1);
    CHECK(std::get<SetPrimitive>(out[0]).old_value == PropertyValue(std::optional<std::string>("a")));
    CHECK(std::get<SetPrimitive>(out[0]).new_value == PropertyValue(std::optional<std::string>("c")));
    CHECK(compact({ab, other, bc}).size() == 3); // not consecutive
    SetPrimitive ba{Id(), Property::score_title, std::optional<std::string>("b"), std::optional<std::string>("a")};
    CHECK(compact({ab, ba}).empty());
    // Create directly followed by the Delete of the same subtree cancels.
    Harness h;
    auto made = h.new_layout("Temp");
    auto after = apply_all(h.score(), made).value();
    const Id layout = after.children(Id(), Slot::score_layouts).back();
    auto del = make_delete(after, layout).value();
    std::vector<Primitive> seq = made;
    seq.push_back(del);
    auto c = compact(seq);
    CHECK(!changes_document(c));
    // The compacted list gives the same document (allocator aside).
    auto direct = apply_all(h.score(), seq).value();
    auto compacted = apply_all(h.score(), c).value();
    CHECK(canonically_equal(direct, compacted, CompareAllocator::yes, CompareSaveStamps::yes));
}

TEST_CASE("SPEC-021-R-200 allocations are folded into one at the start, giving the same IDs") {
    Harness h;
    const auto s = h.score();
    std::vector<Primitive> two = {AllocateIdsPrimitive{2}, h.set_title("x"), AllocateIdsPrimitive{3}};
    auto one = single_allocation(two);
    REQUIRE(one.size() == 2);
    CHECK(std::get<AllocateIdsPrimitive>(one[0]).count == 5);
    CHECK(canonically_equal(apply_all(s, two).value(), apply_all(s, one).value(), CompareAllocator::yes,
                            CompareSaveStamps::yes));
}

TEST_CASE("SPEC-020-R-26 SPEC-020-R-28 SPEC-020-R-132 SPEC-020-INV-03 dirty state follows the saved node") {
    Harness h;
    std::vector<bool> events;
    h.editor->on_dirty_changed([&](bool d) { events.push_back(d); });
    CHECK(h.editor->is_dirty()); // never saved
    const NodeNumber n0 = h.editor->begin_save();
    REQUIRE(h.editor->saved(n0, {}));
    CHECK(!h.editor->is_dirty());
    h.commit({h.set_title("A")});
    CHECK(h.editor->is_dirty());
    REQUIRE(h.editor->undo());
    CHECK(!h.editor->is_dirty()); // undo back to the saved node is clean (R-28)
    REQUIRE(h.editor->redo());
    CHECK(h.editor->is_dirty());
    CHECK(events == std::vector<bool>{false, true, false, true});
    // Saving does not shorten the history (R-28).
    const NodeNumber n1 = h.editor->begin_save();
    REQUIRE(h.editor->saved(n1, {}));
    CHECK(h.editor->history().size() == 2);
    REQUIRE(h.editor->undo());
    CHECK(h.editor->is_dirty()); // undo past the save
}

TEST_CASE("SPEC-020-R-27 a save completing after further edits marks the snapshot node; a failed save changes nothing") {
    Harness h;
    h.commit({h.set_title("A")});
    const NodeNumber snap = h.editor->begin_save();
    h.commit({h.set_title("B")}); // edit while the save runs
    REQUIRE(h.editor->saved(snap, {}));
    CHECK(h.editor->history().saved() == snap);
    CHECK(h.editor->is_dirty());
    REQUIRE(h.editor->undo());
    CHECK(!h.editor->is_dirty());
    const NodeNumber other = h.editor->begin_save();
    (void)other;
    h.editor->save_failed(other);
    CHECK(h.editor->history().saved() == snap);
}

TEST_CASE("SPEC-020-R-29 SPEC-020-R-115 Save As stamps a new UUID outside the history") {
    Harness h;
    h.commit({h.set_title("A")});
    const auto d = h.dump();
    const auto nodes = h.editor->history().size();
    SaveStamps stamps;
    stamps.new_document_id = DocumentId::from_random_bytes({});
    stamps.saved_by = "0.0.1";
    const NodeNumber n = h.editor->begin_save();
    REQUIRE(h.editor->saved(n, stamps));
    CHECK(h.editor->history().size() == nodes); // no step
    CHECK(!h.editor->is_dirty());
    CHECK(h.score().document_id() == *stamps.new_document_id);
    REQUIRE(h.editor->undo());
    CHECK(h.score().document_id() == *stamps.new_document_id); // not reverted
    REQUIRE(h.editor->redo());
    CHECK(h.dump() == d); // history equality ignores the stamps
    CHECK(!h.editor->is_dirty());
}

TEST_CASE("SPEC-020-R-30 SPEC-020-R-31 SPEC-020-R-131 the saved node becomes none when pruned, changed or missing") {
    Harness h;
    const NodeNumber n = h.editor->begin_save();
    REQUIRE(h.editor->saved(n, {}));
    h.editor->path_changed();
    CHECK(!h.editor->is_dirty()); // rebinding keeps the saved node
    h.editor->external_change();
    CHECK(h.editor->is_dirty());
    CHECK(h.editor->history().saved() == no_node);
    REQUIRE(h.editor->saved(h.editor->begin_save(), {}));
    h.editor->file_missing();
    CHECK(h.editor->is_dirty());
    // Pruned: the saved node is the root, then main-line pruning moves it.
    REQUIRE(h.editor->saved(h.editor->begin_save(), {}));
    for (int i = 0; i < 25; ++i) h.commit({h.set_title("t" + std::to_string(i))});
    h.editor->set_budget(1);
    CHECK(h.editor->history().saved() == no_node);
    CHECK(h.editor->is_dirty());
}

TEST_CASE("SPEC-020-R-32 SPEC-020-R-34 SPEC-020-R-35 SPEC-020-INV-05 pruning order: branches first, then the oldest main-line steps") {
    EditorOptions options = Harness::test_options();
    Harness h(options);
    CHECK(h.editor->budget() == History::default_budget);
    for (int i = 0; i < 30; ++i) h.commit({h.set_title("m" + std::to_string(i))});
    REQUIRE(h.editor->undo());
    const NodeNumber branch = h.editor->history().node(h.editor->history().current())->preferred;
    h.commit({h.set_subtitle("new")}); // the undone step becomes a branch
    const auto per_step = h.editor->history().node(h.editor->history().current())->step->size;
    // Budget for everything except one step: the branch goes first.
    h.editor->set_budget(h.editor->history().accounted_bytes() - 1);
    CHECK(!h.editor->history().retained(branch));
    CHECK(h.editor->history().root() == 1);
    CHECK(h.editor->history().pruned_once());
    // Then main-line steps from the root forward, keeping 20.
    h.editor->set_budget(per_step * 5);
    CHECK(h.editor->history().main_line().size() == History::protected_steps + 1);
    CHECK(h.editor->check_invariants().empty());
    CHECK(!h.editor->take_released().empty());
    // Pruning never changes the document.
    const auto d = h.dump();
    h.editor->set_budget(1);
    CHECK(h.dump() == d);
    int undos = 0;
    while (h.editor->can_undo()) {
        REQUIRE(h.editor->undo());
        ++undos;
    }
    CHECK(undos == static_cast<int>(History::protected_steps));
    // The Preferences range is 32 MB to 4 GB.
    Harness p;
    EditorOptions defaults;
    Editor clamped(*p.port, p.clock, defaults);
    clamped.set_budget(1);
    CHECK(clamped.budget() == History::min_budget);
    clamped.set_budget(~0ull);
    CHECK(clamped.budget() == History::max_budget);
}

TEST_CASE("SPEC-020-R-118 a single step larger than the budget is kept") {
    Harness h;
    h.editor->set_budget(1);
    h.commit({h.set_title("big")});
    CHECK(h.editor->can_undo());
    CHECK(h.editor->check_invariants().empty());
    REQUIRE(h.editor->undo());
}

namespace {
// A port that fails the n-th replay: the fault injection of SPEC-020-R-127 item 4.
struct FaultyPort final : ModelPort {
    ModelPort& inner;
    int fail_at = -1;
    int calls = 0;
    explicit FaultyPort(ModelPort& p) : inner(p) {}
    jubelle::core::Result<std::shared_ptr<const ChangeSet>> submit(TransactionRequest r) noexcept override {
        return inner.submit(std::move(r));
    }
    jubelle::core::Result<std::shared_ptr<const ChangeSet>>
    replay(std::string label, std::vector<Primitive> p) noexcept override {
        if (calls++ == fail_at) return jubelle::core::fail(ErrorCode::model_invariant);
        return inner.replay(std::move(label), std::move(p));
    }
    jubelle::core::Result<std::shared_ptr<const ChangeSet>> save_stamps(const SaveStamps& s) noexcept override {
        return inner.save_stamps(s);
    }
    jubelle::core::Result<DocumentState> current() noexcept override { return inner.current(); }
};
} // namespace

TEST_CASE("SPEC-020-R-37 a failed undo leaves the document unchanged and marks earlier steps unavailable") {
    Harness h;
    FaultyPort faulty(*h.port);
    Editor editor(faulty, h.clock, Harness::test_options());
    for (const char* t : {"A", "B", "C"}) {
        auto r = editor.commit(Harness::request({h.set_title(t)}, "edit-title"));
        REQUIRE(r);
    }
    const auto d = h.dump();
    faulty.fail_at = 0;
    auto failed = editor.undo();
    REQUIRE(!failed);
    CHECK(failed.error().code == ErrorCode::model_invariant);
    CHECK(failed.error().name.key == "edit-title");
    CHECK(failed.error().marked.size() == 3);
    CHECK(h.dump() == d);
    CHECK(!editor.can_undo());
    const auto msg = undo_failure_message(MoveKind::undo, "Edit title");
    CHECK(msg.find("Jubelle couldn't undo Edit title. Your score hasn't changed.") == 0);
    // New edits still work and can be undone to the failure point.
    REQUIRE(editor.commit(Harness::request({h.set_title("D")})));
    REQUIRE(editor.undo());
    CHECK(h.dump() == d);
    CHECK(!editor.can_undo());
}

TEST_CASE("SPEC-020-R-37 a failed redo marks the step and everything beyond it") {
    Harness h;
    FaultyPort faulty(*h.port);
    Editor editor(faulty, h.clock, Harness::test_options());
    REQUIRE(editor.commit(Harness::request({h.set_title("A")})));
    REQUIRE(editor.commit(Harness::request({h.set_title("B")})));
    REQUIRE(editor.undo());
    REQUIRE(editor.undo());
    faulty.fail_at = faulty.calls;
    REQUIRE(!editor.redo());
    CHECK(!editor.can_redo());
    CHECK(editor.can_undo() == false);
    CHECK(editor.check_invariants().empty());
}

TEST_CASE("SPEC-020-R-38 SPEC-020-R-39 selection and view state are not history steps") {
    Harness h;
    h.commit({h.set_title("A")});
    // Restoring a selection is not a step; a selection whose IDs are gone
    // is restored without them.
    Selection s;
    s.kind = SelectionKind::list;
    s.ids = {h.ids.note, Id::from_value(999'999)};
    auto r = restorable(s, h.score());
    CHECK(r.ids == std::vector<Id>{h.ids.note});
    Selection range;
    range.kind = SelectionKind::range;
    range.flow = h.ids.flow;
    range.start = {h.ids.bar1, Rational()};
    range.end = {Id::from_value(999'999), Rational()};
    CHECK(restorable(range, h.score()).kind == SelectionKind::none);
    CHECK(h.editor->history().size() == 2);
}

TEST_CASE("SPEC-020-R-82 one history per document; no cross-document undo") {
    Harness a;
    Harness b;
    a.commit({a.set_title("A")});
    b.commit({b.set_title("B")});
    REQUIRE(a.editor->undo());
    CHECK(b.score().metadata().title == std::optional<std::string>("B"));
    CHECK(b.editor->can_undo());
}

TEST_CASE("SPEC-020-R-117 SPEC-021-R-203 a large edit computed off the editing thread is one step; editing waits") {
    Harness h;
    h.commit({h.set_title("before")});
    auto snap = h.editor->begin_large_edit();
    REQUIRE(snap);
    CHECK(h.editor->working());
    CHECK(!h.editor->can_undo());
    CHECK(!h.editor->commit(Harness::request({h.set_title("blocked")})));
    // The worker builds the edit from the snapshot alone.
    TransactionRequest built;
    auto work = [&] {
        const Score& s = snap->score;
        built.base = snap->revision;
        built.from_background = true;
        built.primitives.push_back(
            make_set(s, Id(), Property::score_subtitle, std::optional<std::string>("big edit")).value());
        built.primitives.push_back(
            make_set(s, Id(), Property::score_composer, std::optional<std::string>("generated")).value());
    };
#if JUBELLE_SINGLE_THREAD
    work();
#else
    std::thread worker(work);
    worker.join();
#endif
    CommitRequest r;
    r.transaction = std::move(built);
    r.name = StepName{"apply-big-band-harmony", {}};
    r.origin = Origin::generator;
    auto done = h.editor->finish_large_edit(std::move(r));
    REQUIRE(done);
    CHECK(done->outcome == CommitOutcome::new_step);
    CHECK(h.editor->history().size() == 3);
    CHECK(!h.editor->working());
    // Cancel creates no step.
    REQUIRE(h.editor->begin_large_edit());
    h.editor->cancel_large_edit();
    CHECK(h.editor->can_undo());
}

TEST_CASE("SPEC-020-R-117 a background large edit with provisional IDs commits as one undoable step") {
    Harness h;
    auto snap = h.editor->begin_large_edit();
    REQUIRE(snap);
    const Score s = snap->score;
    TransactionRequest t;
    t.base = snap->revision;
    t.from_background = true;
    t.provisional_count = 2;
    const Id layout = provisional_id(0), settings = provisional_id(1);
    LayoutData data;
    data.name = "Worker layout";
    data.kind = LayoutKind::custom;
    data.condensing_settings = {settings};
    t.primitives.push_back(CreatePrimitive{Id(), Slot::score_layouts, s.children(Id(), Slot::score_layouts).size(),
                                           {{layout, Id(), Slot::score_layouts, data},
                                            {settings, layout, Slot::layout_condensing_settings,
                                             CondensingSettingsData{}}}});
    CommitRequest r;
    r.transaction = std::move(t);
    r.name = StepName{"create-layout", {}};
    const auto before = h.dump();
    auto done = h.editor->finish_large_edit(std::move(r));
    REQUIRE(done);
    CHECK(done->outcome == CommitOutcome::new_step);
    REQUIRE(h.editor->undo());
    CHECK(h.dump() == before);
    REQUIRE(h.editor->redo());
}

TEST_CASE("SPEC-020-R-36 SPEC-020-R-35 the History panel lists main-line steps, markers and collapsed branches") {
    Harness h;
    h.clock.wall = 1000;
    auto a = h.commit({h.set_title("A")}, "step-a");
    h.clock.wall = 2000;
    auto b = h.commit({h.set_title("B")}, "step-b");
    h.clock.wall = 3000;
    auto c = h.commit({h.set_title("C")}, "step-c");
    REQUIRE(h.editor->saved(h.editor->begin_save(), {}));
    REQUIRE(h.editor->undo());
    REQUIRE(h.editor->undo());
    h.clock.wall = 4000;
    auto d = h.commit({h.set_subtitle("D")}, "step-d");
    const auto entries = panel_entries(h.editor->history());
    REQUIRE(entries.size() == 4);
    CHECK(entries[0].kind == PanelEntry::Kind::start);
    CHECK(!entries[0].earlier_removed);
    CHECK(entries[1].kind == PanelEntry::Kind::step);
    CHECK(entries[1].name.key == "step-a");
    CHECK(entries[1].target == a.node);
    // The branch with the two undone steps, under the node it leaves.
    CHECK(entries[2].kind == PanelEntry::Kind::branch);
    CHECK(entries[2].branch_steps == 2);
    CHECK(entries[2].time_ms == 3000);
    CHECK(entries[2].target == c.node);
    CHECK(entries[3].name.key == "step-d");
    CHECK(entries[3].current);
    CHECK(entries[3].target == d.node);
    (void)b;
    // The Saved marker is on the branch's tip, which is not on the main
    // line; jumping there from the panel restores it and shows the marker.
    REQUIRE(h.editor->jump(entries[2].target));
    CHECK(!h.editor->is_dirty());
    const auto after = panel_entries(h.editor->history());
    CHECK(after.back().saved);
    CHECK(after.back().current);
    // After pruning the start entry says earlier steps were removed.
    h.editor->set_budget(1);
    CHECK(panel_entries(h.editor->history()).front().earlier_removed);
}
