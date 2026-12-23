// The editor: commits, undo, redo, jumps, sessions, saved state, limits,
// modal operations and large edits (SPEC-020 section 5).
//
// Journal (SPEC-020 section 6, M03): a record is due at each point marked
// "journal:" below; none is written by this module yet.
#include "jubelle/editing/editor.h"
#include "jubelle/editing/compaction.h"
#include "jubelle/model/validate.h"

#include <algorithm>
#include <chrono>

namespace jubelle::editing {

using core::ErrorCode;
using model::ChangeSet;
using model::Primitive;
using Change = std::shared_ptr<const ChangeSet>;

// --- ModelDocumentPort ---------------------------------------------------

core::Result<Change> ModelDocumentPort::submit(model::TransactionRequest request) noexcept {
    return document_.submit(std::move(request));
}
core::Result<Change> ModelDocumentPort::replay(std::string label,
                                               std::vector<Primitive> primitives) noexcept {
    auto now = current();
    if (!now) return core::fail(now.error());
    try {
        ChangeSet steps{now->score.document_id(), now->revision, now->revision, std::move(label),
                        std::move(primitives), {}, true};
        return document_.redo(steps);
    } catch (const std::bad_alloc&) {
        return core::fail(ErrorCode::memory_nomem);
    }
}
core::Result<Change> ModelDocumentPort::save_stamps(const model::SaveStamps& stamps) noexcept {
    return document_.save(stamps);
}
core::Result<DocumentState> ModelDocumentPort::current() noexcept {
    auto snap = document_.acquire({slot_, 0});
    if (!snap) return core::fail(ErrorCode::model_precondition);
    return DocumentState{snap->number, snap->score};
}

std::int64_t SystemClock::monotonic_ms() noexcept {
    using namespace std::chrono;
    return duration_cast<milliseconds>(steady_clock::now().time_since_epoch()).count();
}
std::int64_t SystemClock::wall_ms() noexcept {
    using namespace std::chrono;
    return duration_cast<milliseconds>(system_clock::now().time_since_epoch()).count();
}

std::string undo_failure_message(MoveKind kind, const std::string& step_text) {
    const std::string report = " You can report this problem from Help \u203a Report a Bug.";
    switch (kind) {
    case MoveKind::undo:
        return "Jubelle couldn't undo " + step_text +
               ". Your score hasn't changed. Steps before this point can no longer be undone." + report;
    case MoveKind::redo:
        return "Jubelle couldn't redo " + step_text +
               ". Your score hasn't changed. Steps after this point can no longer be redone." + report;
    case MoveKind::jump:
        break;
    }
    return "Jubelle couldn't go to " + step_text +
           " in the history. Your score hasn't changed. Some steps can no longer be undone or redone." +
           report;
}

// --- Editor ----------------------------------------------------------------

namespace {
core::Unexpected<MoveFailure> refuse(MoveKind kind) {
    MoveFailure failure;
    failure.kind = kind;
    return core::Unexpected<MoveFailure>(std::move(failure));
}
bool merges_allowed(Origin origin) noexcept {
    // SPEC-020-R-21 item 5: scripts and generators never merge.
    return origin != Origin::script && origin != Origin::generator;
}
std::vector<Primitive> inverse_steps(const std::vector<Primitive>& primitives) {
    std::vector<Primitive> out;
    out.reserve(primitives.size());
    for (auto it = primitives.rbegin(); it != primitives.rend(); ++it) {
        auto inv = model::inverse(*it);
        if (inv && *inv) out.push_back(std::move(**inv));
    }
    return out;
}
void forward_steps(const std::vector<Primitive>& primitives, std::vector<Primitive>& out) {
    for (const auto& p : primitives)
        if (!std::holds_alternative<model::AllocateIdsPrimitive>(p)) out.push_back(p);
}
} // namespace

Editor::Editor(ModelPort& port, Clock& clock, EditorOptions options)
    : port_(port), clock_(clock), options_(options) {
    options_.budget = std::clamp(options_.budget, std::min(options_.min_budget, History::max_budget), History::max_budget);
}

bool Editor::can_undo() const noexcept { return !modal_ && !working_ && history_.can_undo(); }
bool Editor::can_redo() const noexcept { return !modal_ && !working_ && history_.can_redo(); }

std::optional<StepName> Editor::undo_name() const {
    if (!can_undo()) return std::nullopt;
    return history_.node(history_.current())->step->name;
}
std::optional<StepName> Editor::redo_name() const {
    if (!can_redo()) return std::nullopt;
    return history_.node(history_.node(history_.current())->preferred)->step->name;
}

core::Result<CommitResult> Editor::commit(CommitRequest request) noexcept {
    if (modal_ || working_) return core::fail(ErrorCode::model_precondition);
    return commit_impl(std::move(request));
}

core::Result<CommitResult> Editor::commit_impl(CommitRequest request) noexcept {
    try {
        const bool was_dirty = history_.dirty();
        const std::int64_t now = clock_.monotonic_ms();
        // SPEC-020-R-22: 30 s without a commit ends the session.
        if (session_ && now - session_->last_ms > options_.session_timeout_ms) session_.reset();

        auto& tx = request.transaction;
        const bool allocates = std::any_of(tx.primitives.begin(), tx.primitives.end(), [](const auto& p) {
            return std::holds_alternative<model::AllocateIdsPrimitive>(p);
        });
        // SPEC-020-R-02: a commit with no primitives, or only Sets of values
        // already there, creates nothing.
        const bool noop = std::all_of(tx.primitives.begin(), tx.primitives.end(), [](const auto& p) {
            const auto* set = std::get_if<model::SetPrimitive>(&p);
            return set && set->old_value == set->new_value;
        });
        if (noop && !allocates && tx.provisional_count == 0)
            return CommitResult{CommitOutcome::no_step, history_.current(), nullptr};
        if (!tx.from_background) {
            auto snap = port_.current();
            if (!snap) return core::fail(snap.error());
            tx.base = snap->revision;
        }
        if (tx.label.empty()) tx.label = request.name.key;
        // SPEC-020-R-03, R-11: a failed or stale transaction leaves the
        // history as it is.
        auto submitted = port_.submit(std::move(tx));
        if (!submitted) return core::fail(submitted.error());
        Change change = std::move(submitted).value();

        CommitResult result{CommitOutcome::no_step, history_.current(), change};
        if (!change->undoable) {
            // SPEC-020-R-02 (no-op) and R-134 (allocation only): no node.
            // journal: Commit record flagged "no step" (R-134).
            return result;
        }

        const std::int64_t wall = clock_.wall_ms();
        const Node* current = history_.node(history_.current());
        const bool can_merge = request.merge && session_ && merges_allowed(request.origin) &&
                               session_->key == *request.merge && session_->node == current->number &&
                               current->number != history_.root() && current->children.empty() &&
                               current->number != history_.saved() && !current->unavailable;
        if (can_merge) {
            // SPEC-020-R-21, R-24: the merged change set is the concatenation,
            // compacted only by exact rules.
            std::vector<Primitive> joined = *current->step->primitives;
            joined.insert(joined.end(), change->primitives.begin(), change->primitives.end());
            joined = compact(std::move(joined));
            if (!changes_document(joined)) {
                // SPEC-020-R-25. journal: history move to the parent.
                history_.remove_current_leaf();
                session_.reset();
                result.outcome = CommitOutcome::merged_out;
            } else {
                auto step = std::make_shared<Step>(*current->step);
                step->size = estimate_step_size(joined);
                step->primitives = std::make_shared<const std::vector<Primitive>>(std::move(joined));
                step->last_commit_ms = wall;
                step->after = std::move(request.after);
                if (request.merged_name) step->name = std::move(*request.merged_name);
                if (request.details) step->details = std::move(request.details);
                history_.replace_current_step(std::move(step));
                session_->last_ms = now;
                result.outcome = CommitOutcome::merged;
            }
            // journal: Commit record (merged into the current step).
        } else {
            auto step = std::make_shared<Step>();
            // The step shares the model's change set: no copy (SPEC-020-R-04).
            step->primitives = std::shared_ptr<const std::vector<Primitive>>(change, &change->primitives);
            step->size = estimate_step_size(change->primitives);
            step->name = std::move(request.name);
            step->first_commit_ms = step->last_commit_ms = wall;
            step->before = std::move(request.before);
            step->after = std::move(request.after);
            step->origin = request.origin;
            step->script_name = std::move(request.script_name);
            step->details = std::move(request.details);
            const NodeNumber made = history_.add_child(std::move(step));
            // journal: Commit record with the new node number.
            if (request.merge && merges_allowed(request.origin))
                session_ = Session{*request.merge, made, now};
            else
                session_.reset();
            result.outcome = CommitOutcome::new_step;
        }
        result.node = history_.current();
        after_change(was_dirty);
        return result;
    } catch (const std::bad_alloc&) {
        return core::fail(ErrorCode::memory_nomem);
    }
}

core::Result<MoveResult, MoveFailure> Editor::undo() noexcept {
    if (!can_undo()) return refuse(MoveKind::undo);
    return move(history_.node(history_.current())->parent, MoveKind::undo);
}
core::Result<MoveResult, MoveFailure> Editor::redo() noexcept {
    if (!can_redo()) return refuse(MoveKind::redo);
    return move(history_.node(history_.current())->preferred, MoveKind::redo);
}
core::Result<MoveResult, MoveFailure> Editor::jump(NodeNumber target) noexcept {
    if (modal_ || working_ || target == history_.current()) return refuse(MoveKind::jump);
    return move(target, MoveKind::jump);
}
core::Result<MoveResult, MoveFailure> Editor::revert_to_saved() noexcept {
    if (history_.saved() == no_node) return refuse(MoveKind::jump);
    return jump(history_.saved());
}

core::Result<MoveResult, MoveFailure> Editor::move(NodeNumber target, MoveKind kind) noexcept {
    try {
        session_.reset(); // SPEC-020-R-06 item 1, R-22
        auto path = history_.path_to(target);
        if (!path) return refuse(kind);
        const bool was_dirty = history_.dirty();
        // SPEC-020-R-09: undos up to the common ancestor, then redos down to
        // the target, applied as one transaction.
        std::vector<Primitive> batch;
        for (NodeNumber n : path->up) {
            auto inv = inverse_steps(*history_.node(n)->step->primitives);
            batch.insert(batch.end(), std::make_move_iterator(inv.begin()), std::make_move_iterator(inv.end()));
        }
        for (NodeNumber n : path->down) forward_steps(*history_.node(n)->step->primitives, batch);

        StepName name;
        if (kind == MoveKind::undo) name = history_.node(path->up.front())->step->name;
        else if (kind == MoveKind::redo) name = history_.node(path->down.front())->step->name;
        else if (const auto& to = history_.node(target)->step) name = to->name;
        else name = history_.node(path->up.back())->step->name; // jump to the root
        std::string label = kind == MoveKind::jump ? std::string("history-jump") : name.key;

        auto applied = port_.replay(std::move(label), std::move(batch));
        if (!applied) {
            // SPEC-020-R-37: the model rolled the whole move back.
            auto failure = locate_failure(*path, applied.error().code());
            failure->kind = kind;
            if (failure->name.empty()) failure->name = name;
            if (options_.assert_on_move_failure) core::detail::contract_failure("history move failed");
            after_change(was_dirty);
            return core::Unexpected<MoveFailure>(std::move(*failure));
        }
        // journal: Move record (SPEC-020-R-10).
        MoveResult result;
        result.kind = kind;
        result.from = history_.current();
        result.to = target;
        result.change = std::move(applied).value();
        result.name = std::move(name);
        Selection stored;
        if (!path->down.empty()) stored = history_.node(path->down.back())->step->after;
        else stored = history_.node(path->up.back())->step->before;
        history_.move_to(target, *path);
        auto snap = port_.current();
        if (snap) result.selection = restorable(stored, snap->score);
        after_change(was_dirty);
        return result;
    } catch (const std::bad_alloc&) {
        MoveFailure failure;
        failure.kind = kind;
        failure.code = ErrorCode::memory_nomem;
        return core::Unexpected<MoveFailure>(std::move(failure));
    }
}

std::optional<MoveFailure> Editor::locate_failure(const Path& path, ErrorCode code) {
    MoveFailure failure;
    failure.code = code;
    // Find the failing step by applying the steps one by one to a private
    // copy of the current state (primitives are pure, SPEC-001-R-168).
    auto snap = port_.current();
    NodeNumber failed = no_node;
    bool going_up = true;
    if (snap) {
        model::Score state = snap->score;
        auto attempt = [&](const std::vector<Primitive>& primitives) {
            auto next = model::apply_all(state, primitives);
            if (!next || !model::validate_document(*next)) return false;
            state = std::move(next).value();
            return true;
        };
        for (NodeNumber n : path.up)
            if (!attempt(inverse_steps(*history_.node(n)->step->primitives))) {
                failed = n;
                break;
            }
        if (failed == no_node) {
            for (NodeNumber n : path.down) {
                std::vector<Primitive> forward;
                forward_steps(*history_.node(n)->step->primitives, forward);
                if (!attempt(forward)) {
                    failed = n;
                    going_up = false;
                    break;
                }
            }
        }
    }
    if (failed == no_node) {
        // The fault is not reproducible on a private copy (for instance a
        // resource failure): mark the first step of the move.
        // [confirm] SPEC-020-R-37 assumes the failing step is known.
        if (!path.up.empty()) failed = path.up.front();
        else {
            failed = path.down.front();
            going_up = false;
        }
    }
    failure.name = history_.node(failed)->step->name;
    if (going_up) history_.mark_unavailable_upwards(failed);
    else history_.mark_unavailable_subtree(failed);
    // journal: Prune record with reason "unavailable" (R-134).
    for (NodeNumber n = failed; n != no_node && n != history_.root(); n = history_.node(n)->parent) {
        failure.marked.push_back(n);
        if (!going_up) break;
    }
    return failure;
}

void Editor::after_change(bool was_dirty) {
    prune_now();
    if (history_.dirty() != was_dirty && dirty_listener_) dirty_listener_(history_.dirty());
}

void Editor::prune_now() {
    // journal: Prune record (SPEC-020-R-35) when something was removed.
    (void)history_.prune(options_.budget);
}

void Editor::set_budget(std::uint64_t bytes) {
    const bool was_dirty = history_.dirty();
    options_.budget = std::clamp(bytes, std::min(options_.min_budget, History::max_budget), History::max_budget);
    after_change(was_dirty);
}

NodeNumber Editor::begin_save() noexcept {
    session_.reset(); // SPEC-020-R-27: every session ends at the save snapshot
    return history_.current();
}

core::Result<void> Editor::saved(NodeNumber node, const model::SaveStamps& stamps) noexcept {
    const bool was_dirty = history_.dirty();
    // SPEC-020-R-115: stamps are set outside the history.
    auto stamped = port_.save_stamps(stamps);
    if (!stamped) return core::fail(stamped.error());
    // journal: Saved record (or PathChange for Save As) with the stamps.
    history_.set_saved(node); // R-27; none if no longer retained (R-30)
    session_.reset();
    after_change(was_dirty);
    return {};
}

void Editor::external_change() noexcept {
    const bool was_dirty = history_.dirty();
    history_.clear_saved();
    // journal: ExternalChange record.
    after_change(was_dirty);
}
void Editor::file_missing() noexcept { external_change(); }

core::Result<void> Editor::begin_modal() noexcept {
    if (modal_ || working_) return core::fail(ErrorCode::model_precondition);
    session_.reset();
    modal_ = true;
    return {};
}
core::Result<model::Score> Editor::preview(const std::vector<Primitive>& primitives) noexcept {
    if (!modal_) return core::fail(ErrorCode::model_precondition);
    auto snap = port_.current();
    if (!snap) return core::fail(snap.error());
    return model::apply_all(snap->score, primitives);
}
core::Result<CommitResult> Editor::finish_modal(CommitRequest request) noexcept {
    if (!modal_) return core::fail(ErrorCode::model_precondition);
    modal_ = false;
    return commit_impl(std::move(request));
}

core::Result<DocumentState> Editor::begin_large_edit() noexcept {
    if (modal_ || working_) return core::fail(ErrorCode::model_precondition);
    auto snap = port_.current();
    if (!snap) return core::fail(snap.error());
    session_.reset();
    working_ = true;
    return snap;
}
core::Result<CommitResult> Editor::finish_large_edit(CommitRequest request) noexcept {
    if (!working_) return core::fail(ErrorCode::model_precondition);
    working_ = false;
    return commit_impl(std::move(request));
}

} // namespace jubelle::editing
