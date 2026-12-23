// jubelle_editing: the per-document editor that joins the model's
// transactions (SPEC-001 section 8) and the history (SPEC-020 section 5).
//
// Every change to the document goes through commit(); undo, redo and jumps
// are applied as model transactions (SPEC-001-R-172) and then recorded in
// the history. The editor runs on the document's writer (editing) thread.
// Journal records (SPEC-020 section 6) are not written here (M03); the
// places where a record is due are listed in editor.cpp.
#pragma once

#include "jubelle/core/result.h"
#include "jubelle/editing/history.h"
#include "jubelle/model/transaction.h"

#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <string>
#include <vector>

namespace jubelle::editing {

// The document's present state as the editor reads it: the published
// revision and its score (an immutable, structurally shared value).
struct DocumentState {
    model::RevisionNumber revision = 0;
    model::Score score;
};

// What the editor needs from the model. ModelDocumentPort adapts the
// model's ModelDocument (T-M01-06h); tests may wrap it to inject faults.
class ModelPort {
public:
    virtual ~ModelPort() = default;
    virtual core::Result<std::shared_ptr<const model::ChangeSet>>
    submit(model::TransactionRequest request) noexcept = 0;
    // Applies `primitives` exactly as given (no AllocateIds among them) as one
    // transaction that may re-create formerly used IDs: the replay of history
    // steps (SPEC-001-R-172).
    virtual core::Result<std::shared_ptr<const model::ChangeSet>>
    replay(std::string label, std::vector<model::Primitive> primitives) noexcept = 0;
    virtual core::Result<std::shared_ptr<const model::ChangeSet>>
    save_stamps(const model::SaveStamps& stamps) noexcept = 0;
    virtual core::Result<DocumentState> current() noexcept = 0;
};

// [confirm] The model's ModelDocument has undo(change) and redo(change) but
// no call that applies several steps as one transaction (SPEC-020-R-09).
// This adapter builds one change set from the steps' primitives and replays
// it with ModelDocument::redo, which applies a primitive list exactly and
// atomically. `reader_slot` is the snapshot slot the editor reads with
// (SPEC-002 reader slots; [confirm] which slot the editing layer owns).
class ModelDocumentPort final : public ModelPort {
public:
    explicit ModelDocumentPort(model::ModelDocument& document, std::size_t reader_slot = 126) noexcept
        : document_(document), slot_(reader_slot) {}
    core::Result<std::shared_ptr<const model::ChangeSet>>
    submit(model::TransactionRequest request) noexcept override;
    core::Result<std::shared_ptr<const model::ChangeSet>>
    replay(std::string label, std::vector<model::Primitive> primitives) noexcept override;
    core::Result<std::shared_ptr<const model::ChangeSet>>
    save_stamps(const model::SaveStamps& stamps) noexcept override;
    core::Result<DocumentState> current() noexcept override;

private:
    model::ModelDocument& document_;
    std::size_t slot_;
};

// Clocks are injected so that tests are deterministic.
class Clock {
public:
    virtual ~Clock() = default;
    virtual std::int64_t monotonic_ms() noexcept = 0; // session timeouts
    virtual std::int64_t wall_ms() noexcept = 0;      // display only
};
class SystemClock final : public Clock {
public:
    std::int64_t monotonic_ms() noexcept override;
    std::int64_t wall_ms() noexcept override;
};

// SPEC-020-R-21: a merge key and an editing-session token, supplied by the
// command (SPEC-021-R-199) for the coalescible families only.
struct MergeKey {
    std::string key;
    std::uint64_t session = 0;
    friend bool operator==(const MergeKey&, const MergeKey&) = default;
};

// What a command hands to the history (SPEC-020 I-6, SPEC-021-R-199).
struct CommitRequest {
    model::TransactionRequest transaction; // base is set by the editor for foreground commits
    StepName name;
    std::optional<StepName> merged_name; // SPEC-020-R-18
    Origin origin = Origin::user_command;
    std::string script_name;
    Selection before, after;
    std::optional<MergeKey> merge;
    std::optional<PartialReport> details;
};

enum class CommitOutcome : std::uint8_t {
    new_step,   // a new node (SPEC-020-R-02)
    merged,     // folded into the current step (SPEC-020-R-21)
    merged_out, // merged step compacted to no change and removed (R-25)
    no_step,    // nothing to record: no change, or a non-undoable commit (R-02, R-134)
};
struct CommitResult {
    CommitOutcome outcome = CommitOutcome::no_step;
    NodeNumber node = no_node; // current node afterwards
    std::shared_ptr<const model::ChangeSet> change; // null if nothing was submitted
};

enum class MoveKind : std::uint8_t { undo, redo, jump };
struct MoveResult {
    MoveKind kind = MoveKind::undo;
    NodeNumber from = no_node, to = no_node;
    std::shared_ptr<const model::ChangeSet> change; // the one transaction; its summary
                                                     // brings the changed region into view
    Selection selection; // to restore in the active view (SPEC-020-R-06 item 4, R-07)
    StepName name;       // the step undone or redone (for SPEC-020-R-13's note)
};

// SPEC-020-R-37: a failed move. The document is unchanged.
struct MoveFailure {
    core::ErrorCode code = core::ErrorCode::model_precondition;
    MoveKind kind = MoveKind::undo;
    StepName name;           // the step that could not be applied; the interface
                             // shows undo_failure_message() for it
    std::vector<NodeNumber> marked; // nodes now unavailable
};

struct EditorOptions {
    std::uint64_t budget = History::default_budget;
    // The lower end of the configurable range (SPEC-020-R-32). Tests lower
    // it to exercise pruning with small documents.
    std::uint64_t min_budget = History::min_budget;
    // SPEC-020-R-22 `[confirm]`.
    std::int64_t session_timeout_ms = 30'000;
    // SPEC-020-R-37 "Debug builds MUST assert". Tests that inject faults
    // switch it off.
#ifdef NDEBUG
    bool assert_on_move_failure = false;
#else
    bool assert_on_move_failure = true;
#endif
};

class Editor {
public:
    Editor(ModelPort& port, Clock& clock, EditorOptions options = {});
    Editor(const Editor&) = delete;
    Editor& operator=(const Editor&) = delete;

    const History& history() const noexcept { return history_; }
    core::Result<DocumentState> state() noexcept { return port_.current(); }

    // --- Commits (SPEC-020-R-02, R-03, R-19, R-21 to R-25, R-134) ---
    // Submits the transaction and records it. A failed transaction leaves
    // the history untouched (R-03); E-STALE from a background producer too
    // (R-11). Refused (E-PRECONDITION) while a modal operation or a large
    // edit is in progress (R-12, R-117); those finish through their own calls.
    core::Result<CommitResult> commit(CommitRequest request) noexcept;

    // --- Moves (SPEC-020-R-06 to R-12, R-37) ---
    bool can_undo() const noexcept;
    bool can_redo() const noexcept;
    std::optional<StepName> undo_name() const;
    std::optional<StepName> redo_name() const;
    core::Result<MoveResult, MoveFailure> undo() noexcept;
    core::Result<MoveResult, MoveFailure> redo() noexcept;
    core::Result<MoveResult, MoveFailure> jump(NodeNumber target) noexcept;
    // "Revert to Saved" when the saved node is retained (R-09).
    core::Result<MoveResult, MoveFailure> revert_to_saved() noexcept;

    // --- Editing sessions (SPEC-020-R-22) ---
    // Leaving the text box or element, Escape, Enter, switching document,
    // or the command ending it.
    void end_session() noexcept { session_.reset(); }
    bool session_open() const noexcept { return session_.has_value(); }
    // A checkpoint barrier (SPEC-020-R-21 item 4, section 6.5).
    void barrier() noexcept { session_.reset(); }

    // --- Saved state (SPEC-020-R-26 to R-31, R-115, R-131, R-132) ---
    // The save snapshot is taken now: every session ends, and the node
    // whose state is being saved is returned.
    NodeNumber begin_save() noexcept;
    // SPEC-010 reports success for the snapshot taken at `node`: the save
    // stamps are set outside the history (R-115) and `node` becomes the
    // saved node if still retained (R-27, R-30). For Save As the stamps carry
    // the new document UUID (R-29).
    core::Result<void> saved(NodeNumber node, const model::SaveStamps& stamps) noexcept;
    void save_failed(NodeNumber) noexcept {} // R-27: the saved node is unchanged
    void external_change() noexcept;          // R-31
    void file_missing() noexcept;             // R-131
    void path_changed() noexcept {}           // R-31: the saved node is kept
    bool is_dirty() const noexcept { return history_.dirty(); }
    // R-132: raised whenever is_dirty() changes, once per change.
    void on_dirty_changed(std::function<void(bool)> listener) { dirty_listener_ = std::move(listener); }

    // --- Limits (SPEC-020-R-32 to R-35, R-118) ---
    std::uint64_t budget() const noexcept { return options_.budget; }
    // Clamped to the configurable range of R-32.
    void set_budget(std::uint64_t bytes);
    // Released steps, for destruction off the editing path (R-35).
    std::vector<std::shared_ptr<const Step>> take_released() noexcept { return history_.take_released(); }

    // --- Modal operations with a scratch transaction (SPEC-020-R-12,
    // SPEC-021-R-015 (c)) ---
    core::Result<void> begin_modal() noexcept;
    // A preview state: the primitives applied to the current snapshot in
    // private. Never published, never journaled, never in the history.
    core::Result<model::Score> preview(const std::vector<model::Primitive>& primitives) noexcept;
    void cancel_modal() noexcept { modal_ = false; } // Escape: no step
    core::Result<CommitResult> finish_modal(CommitRequest request) noexcept;
    bool modal() const noexcept { return modal_; }

    // --- Large edits (SPEC-020-R-117, R-118; SPEC-021-R-203) ---
    // Enters the "working..." state: edits and Undo/Redo of this document are
    // unavailable until finish or cancel. The returned state is what the
    // worker computes from; its revision is the request's base.
    core::Result<DocumentState> begin_large_edit() noexcept;
    void cancel_large_edit() noexcept { working_ = false; } // no step
    core::Result<CommitResult> finish_large_edit(CommitRequest request) noexcept;
    bool working() const noexcept { return working_; }

    // SPEC-020-INV-01 to INV-05 for this editor's history and budget.
    std::string check_invariants() const { return history_.check_invariants(options_.budget); }

private:
    core::Result<CommitResult> commit_impl(CommitRequest request) noexcept;
    core::Result<MoveResult, MoveFailure> move(NodeNumber target, MoveKind kind) noexcept;
    std::optional<MoveFailure> locate_failure(const Path& path, core::ErrorCode code);
    void after_change(bool was_dirty);
    void prune_now();

    struct Session {
        MergeKey key;
        NodeNumber node = no_node;
        std::int64_t last_ms = 0;
    };

    ModelPort& port_;
    Clock& clock_;
    EditorOptions options_;
    History history_;
    std::optional<Session> session_;
    bool modal_ = false;
    bool working_ = false;
    std::function<void(bool)> dirty_listener_;
};

// The plain-language message of SPEC-020-R-37 for a step name already
// resolved to text. [confirm] SPEC-020-R-37 gives the undo wording only; the
// redo and jump wording is this module's.
std::string undo_failure_message(MoveKind kind, const std::string& step_text);

} // namespace jubelle::editing
