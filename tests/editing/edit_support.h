// Test support for editing existing music (T-M02-05): a session with every
// editing command (note input, Regroup rhythms and section 9) running
// through the pipeline with the section 9 stages, selection helpers that
// name events by (staff, bar, voice, index), and checks of the change sets
// (SPEC-021-R-201, R-231) and of the incremental validator against the
// full one (T-M02-04).
#pragma once

#include "input_support.h"

#include "jubelle/editing/edit_existing.h"
#include "jubelle/model/validate.h"

#include <algorithm>
#include <functional>
#include <map>
#include <memory>
#include <set>
#include <string>
#include <vector>

namespace etest {

using namespace itest;
namespace ed = jubelle::editing::edit;

struct EditSession {
    std::unique_ptr<Run> run;
    CommandRegistry registry;
    std::unique_ptr<Pipeline> pipeline;
    InputState input;
    Selection selection;
    std::map<std::string, std::string> prefs;
    std::vector<std::string> messages;
    CommandFailure last_failure;
    std::shared_ptr<const ChangeSet> last_change;
    std::string last_name;

    explicit EditSession(const Score& s) {
        run = std::make_unique<Run>(s);
        require(static_cast<bool>(in::register_commands(registry)), "register input");
        require(static_cast<bool>(registry.add(rh::regroup_command())), "regroup");
        require(static_cast<bool>(ed::register_commands(registry)), "register edit");
        pipeline = std::make_unique<Pipeline>(registry, *run->editor, ed::stages());
    }
    ~EditSession() { pipeline.reset(); }

    // Runs one command on the current selection. On success the selection
    // follows the command and is remapped against the new document
    // (SPEC-021-R-024, as the application does after every commit).
    bool cmd(const std::string& id, std::map<std::string, std::string> params = {}) {
        messages.clear();
        last_change.reset();
        auto r = pipeline->run(id, selection, input, std::move(params), prefs);
        if (!r) {
            last_failure = r.error();
            return false;
        }
        input = r->input;
        selection = in::remap(r->selection, score());
        last_change = r->commit.change;
        for (const auto& m : r->messages) messages.push_back(m.key);
        return true;
    }
    bool has_message(const std::string& key) const {
        return std::find(messages.begin(), messages.end(), key) != messages.end();
    }
    Score score() { return run->score(); }
};

// The root items of a voice in a bar (empty if absent).
inline std::vector<Id> items(const Doc& d, const Score& s, std::size_t staff, std::size_t bar, std::int64_t voice = 1) {
    const auto bars = s.children(d.flow, Slot::flow_bars);
    Id cell;
    for (Id c : s.children(d.timelines[staff], Slot::timeline_cells))
        if (s.find(c)->get<CellData>().bar == bars[bar]) cell = c;
    if (!cell.is_valid()) return {};
    for (Id v : s.children(cell, Slot::cell_voices))
        if (s.find(v)->get<VoiceData>().number == voice) {
            const auto list = s.children(v, Slot::voice_items);
            return {list.begin(), list.end()};
        }
    return {};
}
inline Id item(const Doc& d, const Score& s, std::size_t staff, std::size_t bar, std::size_t index, std::int64_t voice = 1) {
    auto v = items(d, s, staff, bar, voice);
    require(index < v.size(), "item index");
    return v[index];
}
inline Id note_of(const Score& s, Id event, std::size_t index = 0) {
    return s.find(event)->get<EventData>().notes.at(index);
}

inline Selection single(Id id) { return in::select_single(id); }
inline Selection list(std::vector<Id> ids) {
    Selection s;
    s.kind = SelectionKind::list;
    s.ids = std::move(ids);
    return s;
}
// A range from (bar, offset) to (bar, offset) on the given staves (all if empty).
inline Selection range(const Doc& d, const Score& s, std::size_t b0, Rational o0, std::size_t b1, Rational o1,
                       std::vector<std::size_t> staves = {0}) {
    const auto bars = s.children(d.flow, Slot::flow_bars);
    Selection r;
    r.kind = SelectionKind::range;
    r.flow = d.flow;
    r.start = RangeEnd{bars[b0], o0};
    r.end = RangeEnd{bars[b1], o1};
    for (std::size_t st : staves) r.staves.push_back(d.staves[st]);
    return r;
}

// The IDs a change set creates and deletes, and those deleted before being
// created again (SPEC-021-R-231: an ID is never deleted and re-created in
// one transaction).
struct Churn {
    std::set<Id> created, deleted, moved, recreated;
};
inline Churn churn(const ChangeSet& c) {
    Churn out;
    auto created = [&](Id x) {
        if (out.deleted.count(x)) out.recreated.insert(x);
        out.created.insert(x);
    };
    for (const Primitive& p : c.primitives) {
        if (const auto* cr = std::get_if<CreatePrimitive>(&p)) {
            for (const Object& o : cr->subtree) created(o.id);
        } else if (const auto* dl = std::get_if<DeletePrimitive>(&p)) {
            for (const Object& o : dl->subtree) out.deleted.insert(o.id);
        } else if (const auto* ri = std::get_if<ReplaceItemsPrimitive>(&p)) {
            std::set<Id> before, after;
            for (const auto& sub : ri->old_items)
                for (const Object& o : sub) before.insert(o.id);
            for (const auto& sub : ri->new_items)
                for (const Object& o : sub) after.insert(o.id);
            for (Id x : before)
                if (!after.count(x)) out.deleted.insert(x);
            for (Id x : after)
                if (!before.count(x)) created(x);
        } else if (const auto* mv = std::get_if<MovePrimitive>(&p)) {
            out.moved.insert(mv->id);
        }
    }
    return out;
}

// The voice holding an object (walking up), or none.
inline Id voice_holding(const Score& s, Id id) {
    for (Id x = id; x.is_valid();) {
        ObjectRef o = s.find(x);
        if (!o) return Id();
        if (o->get_if<VoiceData>()) return x;
        x = o->parent;
    }
    return Id();
}

// SPEC-021-R-231 on one committed change: no ID is both deleted and created,
// and every event or tuplet kept across the change whose voice changed was
// relocated by a Move (of itself or of an ancestor that is a voice item).
inline std::string check_moves(const Score& before, const Score& after, const ChangeSet& c) {
    const Churn ch = churn(c);
    for (Id x : ch.recreated) return "re-created " + std::to_string(x.value());
    for (const Primitive& p : c.primitives) {
        const auto* ri = std::get_if<ReplaceItemsPrimitive>(&p);
        if (!ri) continue;
        for (const auto& sub : ri->new_items)
            for (const Object& o : sub) {
                ObjectRef was = before.find(o.id);
                if (!was || !(was->get_if<EventData>() || was->get_if<TupletData>())) continue;
                const Id v0 = voice_holding(before, o.id), v1 = voice_holding(after, o.id);
                if (v0 == v1 || !v1.is_valid()) continue;
                bool moved = false;
                for (Id x = o.id; x.is_valid() && !moved;) {
                    if (ch.moved.count(x)) moved = true;
                    ObjectRef xo = before.find(x);
                    if (!xo) break;
                    x = xo->parent;
                }
                if (!moved) return "kept object changed voice without Move: " + std::to_string(o.id.value());
            }
    }
    return {};
}

// T-M02-04: the incremental validator agrees with the full validator on a
// committed change.
inline std::string check_incremental(const Score& before, const Score& after, const ChangeSet& c) {
    auto full = find_document_violations(after);
    if (!full) return "full validator failed";
    auto inc = find_incremental_violations(before, after, c.primitives);
    if (!inc) return "incremental validator failed";
    if (inc->violations.size() != full->size()) return "incremental and full validators disagree";
    for (std::size_t i = 0; i < full->size(); ++i)
        if (inc->violations[i].invariant.view() != (*full)[i].invariant.view()) return "incremental and full validators disagree";
    auto scoped = find_scoped_violations(before, after, c.primitives);
    if (!scoped) return "scoped validator failed";
    if (*scoped && (*scoped)->empty() && !full->empty()) return "scoped checks and full validator disagree";
    return {};
}

// Runs a command's core and the section 9 stages by hand (as the pipeline
// does) and returns the first violation of the result, if any: a diagnosis
// for a command whose commit the validator refused.
inline std::string diagnose(const Score& before, const Selection& sel, const std::string& id,
                            std::map<std::string, std::string> params, const std::map<std::string, std::string>& prefs) {
    CommandRegistry registry;
    require(static_cast<bool>(in::register_commands(registry)), "register input");
    require(static_cast<bool>(ed::register_commands(registry)), "register edit");
    const CommandInfo* info = registry.find(id);
    if (!info) return "no such command";
    for (const auto& [k, v] : info->parameter_defaults) params.emplace(k, v);
    const InputState input;
    CommandContext ctx{before, sel, input, params, prefs};
    auto p = info->core(ctx);
    if (!p) return std::string("core refused: ") + std::string(reason_id(p.error().reason));
    std::vector<Primitive> prims = p->primitives;
    const PipelineStages st = ed::stages();
    for (const Stage* stage : {&st.rhythm_tidy, &st.reference_repair}) {
        auto after = apply_all(before, prims);
        if (!after) return "primitives do not apply";
        StageContext sc{before, *after, ctx};
        if (!(*stage)(sc, prims)) return "stage refused";
    }
    auto after = apply_all(before, prims);
    if (!after) return "primitives do not apply";
    auto v = find_document_violations(*after);
    if (!v || v->empty()) return "valid";
    return std::string(v->front().invariant.view()) + " " + std::string(v->front().what.view());
}

} // namespace etest
