// Copy, cut and paste (SPEC-021 section 10): the commands, T-M02-06.
//
// Command IDs and parameters: see clipboard.h.
#include "clip_paste.h"

#include "edit_cores.h"

#include <algorithm>
#include <map>
#include <memory>
#include <optional>
#include <string>
#include <vector>

namespace jubelle::editing::clip {

using namespace detail;

namespace {

// The fragment a paste uses: the `fragment` parameter, else the clipboard.
core::Result<std::shared_ptr<const Fragment>, CommandFailure> fragment_for(const CommandContext& c, const Clipboard& clipboard) {
    const std::string text = param(c, "fragment");
    if (text.empty()) {
        auto f = clipboard.get();
        if (!f) return Fail(precondition(Reason::no_target));
        return f;
    }
    auto pkg = from_text(text);
    if (!pkg) return Fail(precondition());
    auto f = deserialise(*pkg);
    if (!f) {
        // R-107: a fragment from a newer version is refused in plain words
        // (refusal_message); the code says which.
        return Fail(failure(f.error() == Refusal::newer_version ? core::ErrorCode::model_unsupported : core::ErrorCode::model_precondition));
    }
    return std::make_shared<const Fragment>(std::move(f).value());
}

// The selection that Cut deletes: the selection itself, or with a filter
// that is not the default the elements Copy took (R-098 "with the same
// filter"), as a list.
std::optional<Selection> cut_selection(const CommandContext& c) {
    auto f = Filter::from_parameters(c.parameters);
    if (!f) return std::nullopt;
    const Filter all = Filter::defaults();
    if (c.selection.kind != SelectionKind::range || (f->voices == all.voices && f->categories == all.categories)) return c.selection;
    auto frag = copy(c.snapshot, c.selection, *f);
    if (!frag) return std::nullopt;
    Selection out;
    out.kind = SelectionKind::list;
    for (const Piece& p : frag->pieces) {
        if (p.role == PieceRole::fill || p.role == PieceRole::system_item || p.tree.empty()) continue;
        const Object& root = p.tree.front();
        if (root.get_if<model::ClefChangeData>() || root.get_if<model::LocalKeyChangeData>()) continue;
        out.ids.push_back(root.id);
    }
    if (out.ids.empty()) return std::nullopt;
    return out;
}

Out cut_core(const CommandContext& c) {
    auto sel = cut_selection(c);
    if (!sel) return Fail(precondition(Reason::no_target));
    CommandContext dc{c.snapshot, *sel, c.input, c.parameters, c.preferences};
    auto p = edit::detail::delete_selection(dc);
    if (!p) return p;
    p->name = StepName{"cut", {}};
    p->selection_after = c.selection.kind == SelectionKind::range ? c.selection : p->selection_after;
    return p;
}

Out paste_core(const CommandContext& c, const Clipboard& clipboard) {
    auto f = fragment_for(c, clipboard);
    if (!f) return Fail(f.error());
    return paste_fragment(c, **f, c.selection);
}

// R-103 Repeat selection.
Out repeat_core(const CommandContext& c) {
    return guarded_out([&]() -> Out {
        auto filter = Filter::from_parameters(c.parameters);
        if (!filter) return Fail(precondition());
        const Score& s = c.snapshot;
        if (c.selection.kind == SelectionKind::range) {
            auto frag = copy(s, c.selection, *filter);
            if (!frag) return Fail(frag.error());
            auto pp = PasteParams::from(c);
            if (!pp) return Fail(precondition());
            Paster p(c, *frag, *pp);
            Bars bars;
            bars.reset(s);
            auto sp = span_of(s, bars, c.selection);
            if (!sp) return Fail(precondition(Reason::no_target));
            p.flow = sp->flow;
            p.t = sp->end;
            const auto order = staff_order(s);
            for (Id st : order)
                if (std::find(sp->staves.begin(), sp->staves.end(), st) != sp->staves.end()) {
                    p.first_staff = st;
                    break;
                }
            p.preset = true;
            auto out = p.run(c.selection);
            if (out) out->name = StepName{"repeat-selection", {}};
            return out;
        }
        if (c.selection.kind != SelectionKind::list && c.selection.kind != SelectionKind::single) return Fail(precondition(Reason::no_target));
        // A list of attachments: each pasted at the next event of its
        // host's voice. [confirm] R-103: staff-position attachments, which
        // have no host event, are not repeated.
        Score cur = s;
        std::vector<Primitive> prims;
        std::vector<Id> made;
        for (Id a : c.selection.ids) {
            model::ObjectRef o = cur.find(a);
            if (!o || !o->get_if<AttachmentData>()) continue;
            if (o->slot != Slot::event_attachments && o->slot != Slot::note_attachments) continue;
            Selection one = in_selection(a);
            auto frag = copy(cur, one, *filter);
            if (!frag) continue;
            Bars bars;
            bars.reset(cur);
            const Id host = o->slot == Slot::note_attachments ? cur.find(o->parent)->parent : o->parent;
            auto pl = place_of(cur, bars, host);
            if (!pl || pl->grace) continue;
            const Rational next = add(pl->onset, pl->length);
            if (next >= bars.of(pl->flow).length()) continue;
            CommandContext cc{cur, one, c.input, c.parameters, c.preferences};
            auto pp = PasteParams::from(cc);
            if (!pp) return Fail(precondition());
            Paster p(cc, *frag, *pp);
            p.flow = pl->flow;
            p.t = next;
            p.first_staff = pl->staff;
            p.anchor_voice = pl->voice_number;
            p.preset = true;
            auto out = p.run(one);
            if (!out) continue;
            for (Primitive& pr : out->primitives) push(cur, std::move(pr), prims);
        }
        if (prims.empty()) return Fail(precondition(Reason::no_target));
        return proposal(c, std::move(prims), c.selection, "repeat-selection");
    });
}

CommandInfo make(const std::string& id, const std::string& name, CommandCore core, EnabledPredicate enabled) {
    CommandInfo info;
    info.id = id;
    info.name = name;
    info.edit_class = EditClass::music;
    info.core = std::move(core);
    info.enabled = std::move(enabled);
    // The pasted rests are the fragment's own: the tidy leaves them as they
    // are (section 8.5), so a paste reproduces the copied notation.
    info.parameter_defaults[rhythm::rests_explicit_parameter] = "all";
    return info;
}

} // namespace

Selection detail::in_selection(Id id) {
    Selection s;
    s.kind = SelectionKind::single;
    s.ids = {id};
    return s;
}

std::vector<CommandInfo> commands(const Clipboard& clipboard) {
    const Clipboard* cb = &clipboard;
    std::vector<CommandInfo> out;
    auto any = [](const CommandContext& c) { return c.selection.kind != SelectionKind::none; };
    auto can_paste = [cb](const CommandContext& c) {
        return c.selection.kind != SelectionKind::none && (cb->get() || !param(c, "fragment").empty());
    };
    CommandInfo cut = make("edit.cut", "cut", [](const CommandContext& c) { return cut_core(c); }, any);
    cut.parameter_defaults.erase(rhythm::rests_explicit_parameter);
    out.push_back(std::move(cut));
    out.push_back(make("edit.paste", "paste", [cb](const CommandContext& c) { return paste_core(c, *cb); }, can_paste));
    out.push_back(make("edit.pasteSpecial", "paste-special", [cb](const CommandContext& c) {
        auto p = paste_core(c, *cb);
        if (p) p->name->key = "paste-special";
        return p;
    }, can_paste));
    out.push_back(make("edit.repeatSelection", "repeat-selection", [](const CommandContext& c) { return repeat_core(c); }, any));
    return out;
}

core::Result<void> register_commands(CommandRegistry& registry, const Clipboard& clipboard) {
    for (CommandInfo& info : commands(clipboard)) {
        auto r = registry.add(std::move(info));
        if (!r) return r;
    }
    return {};
}

core::Result<RunResult, CommandFailure> cut(Pipeline& pipeline, Clipboard& clipboard, const model::Score& snapshot,
                                            const Selection& selection, const InputState& input,
                                            std::map<std::string, std::string> parameters,
                                            const std::map<std::string, std::string>& preferences) {
    auto filter = Filter::from_parameters(parameters);
    if (!filter) return Fail(precondition());
    auto frag = copy(snapshot, selection, *filter);
    if (!frag) return Fail(frag.error());
    auto r = pipeline.run("edit.cut", selection, input, std::move(parameters), preferences);
    if (r && r->commit.change) clipboard.set(std::make_shared<const Fragment>(std::move(frag).value()));
    return r;
}

PipelineStages stages() { return edit::stages(); }

} // namespace jubelle::editing::clip
