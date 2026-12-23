// Regroup rhythms (SPEC-021-R-077, NOT-062), T-M02-02.
#include "jubelle/editing/rhythm.h"

#include "rhythm_model.h"

namespace jubelle::editing::rhythm {

using namespace detail;
using model::Primitive;

core::Result<std::vector<Primitive>, CommandFailure> plan_regroup(const model::Score& score, Id flow,
                                                                  std::size_t first_bar, std::size_t last_bar,
                                                                  const std::vector<Id>& staves,
                                                                  const Options& o) {
    return guarded<std::vector<Primitive>>([&]() -> core::Result<std::vector<Primitive>, CommandFailure> {
        using Fail = core::Unexpected<CommandFailure>;
        auto built = model::BarMap::build(score, flow);
        if (!built) return Fail(failure(built.error().code()));
        const model::BarMap& bars = *built;
        if (first_bar > last_bar || last_bar >= bars.size()) return Fail(failure(core::ErrorCode::model_precondition));
        IdSource ids{score.allocator().next_value(), 0};
        std::vector<CellContent> targets;
        for (Id staff : staves) {
            const Id timeline = find_timeline(score, flow, staff);
            if (!timeline.is_valid()) continue;
            std::set<std::int64_t> numbers;
            std::vector<CellContent> cells;
            for (std::size_t i = first_bar; i <= last_bar; ++i) {
                cells.push_back(read_cell(score, timeline, bars.bar_at(i)));
                for (const VoiceContent& v : cells.back().voices) numbers.insert(v.data.number);
            }
            // Explicit rests are regrouped too; user-typed values are not
            // kept (R-074 does not apply); tuplets are regrouped inside.
            for (std::int64_t number : numbers) {
                auto stream = read_stream(score, bars, VoiceRef{flow, staff, number}, first_bar, last_bar);
                if (!stream) return Fail(stream.error());
                const auto frames = bar_frames(score, bars, timeline, first_bar, last_bar, number);
                auto written = notate_frames(score, stream->segments, frames, o, ids, true);
                for (std::size_t i = 0; i < cells.size(); ++i) place(cells[i], number, std::move(written[i]), ids);
            }
            for (CellContent& c : cells) targets.push_back(std::move(c));
        }
        std::vector<Primitive> out;
        Score cur = score;
        if (ids.used) push(cur, model::AllocateIdsPrimitive{ids.used}, out);
        emit(cur, targets, out);
        if (out.size() == 1 && ids.used) out.clear(); // R-003: nothing changed
        return out;
    });
}

CommandInfo regroup_command() {
    CommandInfo info;
    info.id = "rhythm.regroup";
    info.name = "regroup-rhythms";
    info.edit_class = EditClass::music;
    // R-077: the user's rests are regrouped, never removed by the tidy.
    info.parameter_defaults[rests_explicit_parameter] = "all";
    info.enabled = [](const CommandContext& ctx) { return ctx.selection.kind == SelectionKind::range; };
    info.core = [](const CommandContext& ctx) -> core::Result<Proposal, CommandFailure> {
        using Fail = core::Unexpected<CommandFailure>;
        const Selection& sel = ctx.selection;
        if (sel.kind != SelectionKind::range) return Fail(failure(core::ErrorCode::model_precondition));
        auto bars = model::BarMap::build(ctx.snapshot, sel.flow);
        if (!bars) return Fail(failure(bars.error().code()));
        const auto first = bars->index_of(sel.start.bar);
        auto last = bars->index_of(sel.end.bar);
        if (!first || !last) return Fail(failure(core::ErrorCode::model_precondition));
        // A range ending at the start of a bar does not touch that bar.
        std::size_t end = *last;
        if (sel.end.offset.is_zero() && end > *first) --end;
        auto planned = plan_regroup(ctx.snapshot, sel.flow, *first, end, sel.staves,
                                    Options::from_preferences(ctx.preferences));
        if (!planned) return Fail(planned.error());
        Proposal p;
        p.primitives = std::move(planned).value();
        p.selection_after = sel;
        p.input_after = ctx.input;
        return p;
    };
    return info;
}

} // namespace jubelle::editing::rhythm
