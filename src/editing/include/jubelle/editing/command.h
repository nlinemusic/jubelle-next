// jubelle_editing: the command contract and processing pipeline
// (SPEC-021 section 5).
//
// A command's core is a pure function of (snapshot, selection, input state,
// parameters, preferences) that proposes primitives, a new selection and a
// new input state (SPEC-021 E1, R-002). The pipeline turns a proposal into
// exactly one transaction through the history (SPEC-021-R-005, R-199).
// The specific editing operations (SPEC-021 section 7 onward) and the
// rhythm tidy, reference repair and linked-passage propagation stages are
// later tasks; they plug into the stage hooks declared here.
#pragma once

#include "jubelle/core/result.h"
#include "jubelle/editing/editor.h"

#include <cstdint>
#include <functional>
#include <map>
#include <memory>
#include <optional>
#include <string>
#include <utility>
#include <vector>

namespace jubelle::editing {

// SPEC-021 section 4 / E8.
enum class EditClass : std::uint8_t { music, layout, style, metadata, view };

// [confirm] SPEC-021 section 7.1 defines the note-input state; until that
// task, it is carried as an opaque value that the history does not read.
struct InputState {
    bool note_input = false;
    std::string state; // owned by the note-input task
    friend bool operator==(const InputState&, const InputState&) = default;
};

// SPEC-021-R-011 editing reason codes.
enum class Reason : std::uint8_t {
    none,
    tuplet_crosses_bar,  // X-TUPLET-CROSSES-BAR
    splits_atomic,       // X-SPLITS-ATOMIC
    not_notatable,       // X-NOT-NOTATABLE
    no_target,           // X-NO-TARGET
    staff_kind,          // X-STAFF-KIND
    inactive_instrument, // X-INACTIVE-INSTRUMENT
    structure,           // X-STRUCTURE
    link_refused,        // X-LINK-REFUSED
    range_limit,         // X-RANGE-LIMIT
    voice_limit,         // X-VOICE-LIMIT
};
std::string_view reason_id(Reason reason) noexcept; // "X-NO-TARGET"

// A location as displayed (bar number and beat as shown, staff name).
struct Location {
    std::string bar;   // displayed bar number, e.g. "12" or "12a"
    std::string beat;  // displayed beat, e.g. "3" or "2.5"; may be empty
    std::string staff; // staff name as shown; may be empty
    friend bool operator==(const Location&, const Location&) = default;
};
std::string describe(const Location& location); // "bar 12, beat 3, Trumpet 1"

// SPEC-021-R-011: a command failure. The document, selection and input
// state are unchanged (R-005 step 6).
struct CommandFailure {
    core::ErrorCode code = core::ErrorCode::model_precondition; // SPEC-001 error code
    Reason reason = Reason::none;
    std::optional<Location> location;
};
// The plain-language message (reference language), with location and a
// suggestion; no IDs or technical words (R-011, R-229).
std::string message(const CommandFailure& failure);

struct CommandContext {
    const model::Score& snapshot;
    const Selection& selection;
    const InputState& input;
    const std::map<std::string, std::string>& parameters;
    const std::map<std::string, std::string>& preferences;
};

// The output of a command's core (SPEC-021 section 4 "Proposal").
struct Proposal {
    std::vector<model::Primitive> primitives;
    Selection selection_after;
    InputState input_after;
    std::vector<StepName> messages;          // status messages, by key
    std::optional<StepName> name;            // parameters for the step name (R-199)
    std::optional<MergeKey> merge;           // coalescible families only (R-015 (b))
    std::optional<PartialReport> partial;    // R-012
    std::uint64_t provisional_count = 0;     // large-edit path (R-200)
};

using CommandCore =
    std::function<core::Result<Proposal, CommandFailure>(const CommandContext&)>;
using EnabledPredicate = std::function<bool(const CommandContext&)>;

// SPEC-021-R-001: what every command registers.
struct CommandInfo {
    std::string id;     // stable command ID, e.g. "note.enterPitch"
    std::string name;   // message key of the plain-language undo label
    EditClass edit_class = EditClass::music;
    bool coalescible = false; // SPEC-021-R-015 (b)
    std::map<std::string, std::string> parameter_defaults;
    EnabledPredicate enabled; // cheap (R-204)
    CommandCore core;
};

class CommandRegistry {
public:
    // model.E-PRECONDITION for an empty or duplicate ID, a missing core or
    // name.
    core::Result<void> add(CommandInfo info);
    const CommandInfo* find(const std::string& id) const noexcept;
    std::vector<std::string> ids() const;

private:
    std::map<std::string, CommandInfo> commands_;
};

// A pipeline stage after the core (SPEC-021-R-005 steps 0 and 2 to 5): it
// sees the snapshot before the command and the state after the primitives
// so far, and appends its own primitives.
struct StageContext {
    const model::Score& before;
    const model::Score& after;
    const CommandContext& command;
    // Optional internal pipeline handoff. A stage that has already applied
    // its final primitive list in order to `before` may supply that exact
    // snapshot here. Leave empty for any stage that has not done so. The
    // pipeline will replay its primitives as before. The final commit still
    // applies, validates and records the complete transaction independently.
    std::optional<model::Score>* computed_after = nullptr;
};
using Stage = std::function<core::Result<void, CommandFailure>(
    const StageContext&, std::vector<model::Primitive>& primitives)>;

struct PipelineStages {
    Stage link_prestep;    // step 0
    Stage rhythm_tidy;     // step 2
    Stage reference_repair; // step 3
    Stage propagation;     // step 4
    Stage repair_propagated; // step 5
};

struct RunResult {
    CommitResult commit;     // outcome no_step when the command changed nothing (R-003)
    Selection selection;     // the selection afterwards
    InputState input;        // the input state afterwards
    std::vector<StepName> messages;
    std::optional<PartialReport> partial;
};

// Runs one command through the pipeline of SPEC-021-R-005 (R-006 for
// layout-class commands) and commits it through the editor's history as
// exactly one transaction (R-199, INV-01). On failure nothing changes.
class Pipeline {
public:
    Pipeline(const CommandRegistry& registry, Editor& editor, PipelineStages stages = {})
        : registry_(registry), editor_(editor), stages_(std::move(stages)) {}

    bool enabled(const std::string& id, const Selection& selection, const InputState& input,
                 const std::map<std::string, std::string>& preferences = {});

    core::Result<RunResult, CommandFailure>
    run(const std::string& id, const Selection& selection, const InputState& input,
        std::map<std::string, std::string> parameters = {},
        const std::map<std::string, std::string>& preferences = {},
        Origin origin = Origin::user_command, std::string script_name = {});

private:
    const CommandRegistry& registry_;
    Editor& editor_;
    PipelineStages stages_;
};

} // namespace jubelle::editing
