// The command contract, messages and the processing pipeline (SPEC-021
// sections 5.1 to 5.6, 21.1, 21.2).
#include "jubelle/editing/command.h"
#include "jubelle/editing/compaction.h"

namespace jubelle::editing {

using core::ErrorCode;
using model::Primitive;

std::string_view reason_id(Reason reason) noexcept {
    switch (reason) {
    case Reason::none: return "";
    case Reason::tuplet_crosses_bar: return "X-TUPLET-CROSSES-BAR";
    case Reason::splits_atomic: return "X-SPLITS-ATOMIC";
    case Reason::not_notatable: return "X-NOT-NOTATABLE";
    case Reason::no_target: return "X-NO-TARGET";
    case Reason::staff_kind: return "X-STAFF-KIND";
    case Reason::inactive_instrument: return "X-INACTIVE-INSTRUMENT";
    case Reason::structure: return "X-STRUCTURE";
    case Reason::link_refused: return "X-LINK-REFUSED";
    case Reason::range_limit: return "X-RANGE-LIMIT";
    case Reason::voice_limit: return "X-VOICE-LIMIT";
    }
    return "";
}

std::string describe(const Location& location) {
    std::string text;
    if (!location.bar.empty()) text = "bar " + location.bar;
    if (!location.beat.empty()) text += (text.empty() ? "beat " : ", beat ") + location.beat;
    if (!location.staff.empty()) text += (text.empty() ? "" : ", ") + location.staff;
    return text;
}

std::string message(const CommandFailure& failure) {
    // Reference-language wording (SPEC-021-R-011). [confirm] the final texts
    // belong to the interface string catalogue; these follow the examples of
    // the R-011 table, without IDs or technical words (R-229).
    std::string where;
    if (failure.location) {
        const auto place = describe(*failure.location);
        if (!place.empty()) where = " (" + place + ")";
    }
    switch (failure.reason) {
    case Reason::tuplet_crosses_bar:
        return "The tuplet would cross a barline" + where + ". Change or remove the tuplet first.";
    case Reason::splits_atomic:
        return "This would cut a tuplet or tremolo in two" + where + ". Change the tuplet or tremolo first.";
    case Reason::not_notatable:
        return "That length can't be written as one note" + where + ". Enter it as tied notes.";
    case Reason::no_target:
        return "There is nothing here to act on" + where + ". Select a note or rest first.";
    case Reason::staff_kind:
        return "This can't be placed on that staff" + where + ". Choose a staff of the right kind.";
    case Reason::inactive_instrument:
        return "The player isn't holding this instrument here" + where + ". Add an instrument change first.";
    case Reason::structure:
        return "This would break the repeats or endings" + where + ". Change the repeats or endings first.";
    case Reason::link_refused:
        return "A linked passage can't follow this change" + where +
               ". The change was not made. Unlink the passage or change it first.";
    case Reason::range_limit:
        return "That note would be outside the possible range of pitches" + where + ".";
    case Reason::voice_limit:
        return "This staff already uses all its voices" + where + ".";
    case Reason::none:
        break;
    }
    return "This change couldn't be made" + where + ". Your score hasn't changed.";
}

core::Result<void> CommandRegistry::add(CommandInfo info) {
    if (info.id.empty() || info.name.empty() || !info.core || commands_.count(info.id))
        return core::fail(ErrorCode::model_precondition);
    std::string id = info.id;
    commands_.emplace(std::move(id), std::move(info));
    return {};
}
const CommandInfo* CommandRegistry::find(const std::string& id) const noexcept {
    auto it = commands_.find(id);
    return it == commands_.end() ? nullptr : &it->second;
}
std::vector<std::string> CommandRegistry::ids() const {
    std::vector<std::string> out;
    for (const auto& entry : commands_) out.push_back(entry.first);
    return out;
}

namespace {
CommandFailure failure_of(ErrorCode code, Reason reason = Reason::none) {
    CommandFailure f;
    f.code = code;
    f.reason = reason;
    return f;
}
} // namespace

bool Pipeline::enabled(const std::string& id, const Selection& selection, const InputState& input,
                       const std::map<std::string, std::string>& preferences) {
    const CommandInfo* info = registry_.find(id);
    if (!info || editor_.modal() || editor_.working()) return false;
    if (!info->enabled) return true;
    auto snap = editor_.state();
    if (!snap) return false;
    CommandContext ctx{snap->score, selection, input, info->parameter_defaults, preferences};
    return info->enabled(ctx);
}

core::Result<RunResult, CommandFailure>
Pipeline::run(const std::string& id, const Selection& selection, const InputState& input,
              std::map<std::string, std::string> parameters,
              const std::map<std::string, std::string>& preferences, Origin origin,
              std::string script_name) {
    using Fail = core::Unexpected<CommandFailure>;
    const CommandInfo* info = registry_.find(id);
    if (!info) return Fail(failure_of(ErrorCode::model_precondition));
    for (const auto& [k, v] : info->parameter_defaults) parameters.emplace(k, v);
    auto snap = editor_.state();
    if (!snap) return Fail(failure_of(ErrorCode::model_precondition));
    const model::Score& before = snap->score;
    CommandContext ctx{before, selection, input, parameters, preferences};
    if (info->enabled && !info->enabled(ctx)) return Fail(failure_of(ErrorCode::model_precondition));

    // Step 0 (music class): the link pre-step, before the core runs.
    std::vector<Primitive> primitives;
    const bool music = info->edit_class == EditClass::music;
    std::optional<model::Score> stage_after;
    auto run_stage = [&](const Stage& stage) -> core::Result<void, CommandFailure> {
        if (!stage) return {};
        if (!stage_after) {
            auto applied = model::apply_all(before, primitives);
            if (!applied) return Fail(failure_of(applied.error().code()));
            stage_after.emplace(std::move(applied).value());
        }
        std::optional<model::Score> computed;
        StageContext sc{before, *stage_after, ctx, &computed};
        auto result = stage(sc, primitives);
        // Never infer equality from the list's length: a stage can rewrite
        // existing primitives. Only a stage's explicit exact replay is reused.
        stage_after = std::move(computed);
        return result;
    };
    if (music) {
        auto r = run_stage(stages_.link_prestep);
        if (!r) return Fail(r.error());
    }
    // Step 1: the core. [confirm] SPEC-021-R-005 step 0 says the pre-step
    // runs "before the core"; the core still reads the snapshot taken before
    // the command (R-002 makes it a function of that snapshot).
    auto proposal = info->core(ctx);
    if (!proposal) return Fail(proposal.error());
    // The core changes the primitive list independently of the link step.
    stage_after.reset();
    primitives.insert(primitives.end(), std::make_move_iterator(proposal->primitives.begin()),
                      std::make_move_iterator(proposal->primitives.end()));
    if (info->edit_class == EditClass::view && changes_document(primitives))
        return Fail(failure_of(ErrorCode::model_precondition)); // view commands change no document
    // Steps 2 to 5. Layout-class commands skip 2, 4 and 5 (R-006).
    // [confirm] style and metadata commands are treated like layout-class
    // ones (no rhythm tidy, no propagation); SPEC-021-R-005 names music only.
    const Stage* order[] = {music ? &stages_.rhythm_tidy : nullptr, &stages_.reference_repair,
                            music ? &stages_.propagation : nullptr,
                            music ? &stages_.repair_propagated : nullptr};
    for (const Stage* stage : order) {
        if (!stage) continue;
        auto r = run_stage(*stage);
        if (!r) return Fail(r.error());
    }
    // R-202: cancelling primitives compacted; R-200: one AllocateIds first.
    primitives = single_allocation(compact(std::move(primitives)));

    RunResult out;
    out.selection = proposal->selection_after;
    out.input = proposal->input_after;
    out.messages = proposal->messages;
    out.partial = proposal->partial;
    // R-003: no document change, no transaction and no step.
    if (!changes_document(primitives)) {
        out.commit = CommitResult{CommitOutcome::no_step, editor_.history().current(), nullptr};
        return out;
    }
    // Steps 6 and 7: validation and commit, inside the model transaction,
    // through the history (R-199).
    CommitRequest request;
    request.transaction.primitives = std::move(primitives);
    request.name = proposal->name ? *proposal->name : StepName{info->name, {}};
    request.origin = origin;
    request.script_name = std::move(script_name);
    request.before = selection;
    request.after = proposal->selection_after;
    if (info->coalescible) request.merge = proposal->merge; // R-015 (b), R-199
    request.details = proposal->partial;
    auto committed = editor_.commit(std::move(request));
    if (!committed) return Fail(failure_of(committed.error().code()));
    out.commit = std::move(committed).value();
    return out;
}

} // namespace jubelle::editing
