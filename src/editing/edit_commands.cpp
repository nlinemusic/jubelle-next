// Editing existing music (SPEC-021 section 9): registration, T-M02-05.
//
// Command IDs and parameters ([confirm] the names are this task's):
//   duration.set        value = B|1|2|4|8|16|32|64|128, dots = 0..4      R-078
//   duration.dot        cycle = "0,1,2" (the dot counts cycled through)    R-079
//   duration.halve / duration.double   (range)                           R-079
//   edit.delete         (any selection)                                   R-080
//   bars.clear          (a range of whole bars)                           R-081
//   time.insert         value, dots | length = "3/8"; voice              R-082 to R-084
//   time.delete         (range); voice                                    R-084, R-085
//   voice.move          voice = 1..8                                      R-086
//   voice.exchange      first, second (default 1, 2), on a range          R-087
//   percussion.resetVoice                                                 R-079, R-064
//   chord.addPitch      letter = A..G, alteration (optional), concertView R-088
//   chord.keepTop / chord.keepBottom / chord.deleteTop / chord.deleteBottom  R-088
//   event.staffShift    direction = up | down | reset                    R-088
//   note.notehead       glyph (SMuFL name; empty or "auto": derived)      R-088
//   event.stem          direction = auto | up | down                     R-088
//   element.visible     value = on | off                                  R-088
//   element.cue         value = on | off                                  R-088
//   element.colour      colour = #rrggbb | auto                           R-088
//   tie.remove / tie.selection / tie.join                                 R-089
//   note.split          at = offset from the event's start ("1/8")        R-089
//   tuplet.createRange  actual, normal; voice (range)                     R-090
//   tuplet.remove                                                         R-052, R-090
//   tuplet.ratio        actual, normal, unit                              R-053
//   tuplet.display      number = none|actual|ratio|ratioWithNote, bracket = auto|on|off   R-090
//   tuplet.select       (view)                                            R-090
//   grace.kind          kind = acciaccatura | appoggiatura                R-091
//   grace.value         value, dots                                       R-091
//   grace.side / grace.delete / grace.makeReal / grace.makeGrace         R-091
//   grace.playback      placement = auto | onBeat | beforeBeat           R-091
//   beam.set            mode = begin|continue|breakAll|breakTo|none|auto, level   R-092
//   beam.reset / beam.together                                            R-092
//   beam.feather        style = none | accelerando | ritardando          R-092
//   marking.add         kind = staccato | accent | fermata | trill | fall | breath |
//                       fingering:3 | string:2 | tremolo:3 | ...          R-093, R-094
#include "edit_cores.h"

#include <algorithm>
#include <sstream>

namespace jubelle::editing::edit {

using namespace detail;

Preferences Preferences::from_preferences(const std::map<std::string, std::string>& preferences) {
    Preferences p;
    p.input = input::Preferences::from_preferences(preferences);
    auto it = preferences.find("rippleBoundary");
    if (it != preferences.end()) {
        if (it->second == "endOfFlow") p.ripple = RippleBoundary::end_of_flow;
        else if (it->second == "nextRestingBar") p.ripple = RippleBoundary::next_resting_bar;
    }
    return p;
}

std::vector<Id> range_events(const model::Score& score, const Selection& range) {
    try {
        Bars bars;
        bars.reset(score);
        auto sp = span_of(score, bars, range);
        if (!sp) return {};
        std::vector<Id> out;
        for (const Place& p : events_in(score, bars, *sp)) out.push_back(p.event);
        return out;
    } catch (...) {
        return {};
    }
}

namespace {

CommandInfo make(const std::string& id, const std::string& name, EditClass cls, CommandCore core, bool range_only = false) {
    CommandInfo info;
    info.id = id;
    info.name = name;
    info.edit_class = cls;
    info.core = std::move(core);
    // R-001 / R-204: a cheap enabled predicate (the selection's kind only).
    info.enabled = [range_only](const CommandContext& c) {
        if (range_only) return c.selection.kind == SelectionKind::range;
        return c.selection.kind != SelectionKind::none;
    };
    return info;
}

std::optional<model::NoteValue> fixed_value(const CommandContext& c) {
    auto b = base_of(param(c, "value"));
    std::int64_t dots = 0;
    if (!param(c, "dots").empty() && !param_int(c, "dots", dots)) return std::nullopt;
    if (!b || dots < 0 || dots > 4) return std::nullopt;
    return model::NoteValue{*b, dots};
}

} // namespace

std::vector<CommandInfo> commands() {
    std::vector<CommandInfo> out;
    const EditClass music = EditClass::music;
    // 9.1
    out.push_back(make("duration.set", "set-duration", music, [](const CommandContext& c) -> Out {
        auto v = fixed_value(c);
        if (!v) return Fail(precondition());
        const model::NoteValue value = *v;
        return set_durations(c, [value](const EventData&) { return std::optional<model::NoteValue>(value); }, "set-duration");
    }));
    out.push_back(make("duration.dot", "change-dots", music, [](const CommandContext& c) -> Out {
        std::vector<std::int64_t> cycle;
        std::stringstream ss(param(c, "cycle", "0,1,2"));
        for (std::string t; std::getline(ss, t, ',');) {
            try {
                cycle.push_back(std::stoll(t));
            } catch (...) {
                return Fail(precondition());
            }
        }
        if (cycle.empty() || std::any_of(cycle.begin(), cycle.end(), [](std::int64_t d) { return d < 0 || d > 4; })) return Fail(precondition());
        return set_durations(c, [cycle](const EventData& e) -> std::optional<model::NoteValue> {
            if (e.bar_rest) return std::nullopt;
            auto at = std::find(cycle.begin(), cycle.end(), e.value.dots);
            const std::int64_t next = at == cycle.end() || at + 1 == cycle.end() ? cycle.front() : *(at + 1);
            return model::NoteValue{e.value.base, next};
        }, "change-dots");
    }));
    out.push_back(make("duration.halve", "halve-durations", music, [](const CommandContext& c) { return halve_double(c, true); }, true));
    out.push_back(make("duration.double", "double-durations", music, [](const CommandContext& c) { return halve_double(c, false); }, true));
    // 9.2
    out.push_back(make("edit.delete", "delete", music, [](const CommandContext& c) { return delete_selection(c); }));
    out.push_back(make("bars.clear", "clear-bars", music, [](const CommandContext& c) { return clear_bars(c); }, true));
    // 9.3
    out.push_back(make("time.insert", "insert-time", music, [](const CommandContext& c) { return insert_time(c); }));
    out.push_back(make("time.delete", "delete-time", music, [](const CommandContext& c) { return delete_time(c); }, true));
    // 9.4
    out.push_back(make("voice.move", "move-to-voice", music, [](const CommandContext& c) { return move_to_voice(c); }));
    out.push_back(make("voice.exchange", "exchange-voices", music, [](const CommandContext& c) { return exchange_voices(c); }, true));
    out.push_back(make("percussion.resetVoice", "reset-to-default-voice", music, [](const CommandContext& c) { return reset_default_voice(c); }));
    // 9.5
    out.push_back(make("chord.addPitch", "add-pitch", music, [](const CommandContext& c) { return add_pitch(c); }));
    out.push_back(make("chord.keepTop", "keep-top-note", music, [](const CommandContext& c) { return keep_or_delete_edge(c, true, true); }));
    out.push_back(make("chord.keepBottom", "keep-bottom-note", music, [](const CommandContext& c) { return keep_or_delete_edge(c, false, true); }));
    out.push_back(make("chord.deleteTop", "delete-top-note", music, [](const CommandContext& c) { return keep_or_delete_edge(c, true, false); }));
    out.push_back(make("chord.deleteBottom", "delete-bottom-note", music, [](const CommandContext& c) { return keep_or_delete_edge(c, false, false); }));
    out.push_back(make("event.staffShift", "move-to-staff", music, [](const CommandContext& c) { return staff_shift(c); }));
    out.push_back(make("note.notehead", "change-notehead", music, [](const CommandContext& c) { return set_notehead(c); }));
    out.push_back(make("event.stem", "stem-direction", music, [](const CommandContext& c) { return set_stem(c); }));
    out.push_back(make("element.visible", "show-hide", music, [](const CommandContext& c) { return set_flag(c, true); }));
    out.push_back(make("element.cue", "cue-size", music, [](const CommandContext& c) { return set_flag(c, false); }));
    out.push_back(make("element.colour", "colour", music, [](const CommandContext& c) { return set_colour(c); }));
    // 9.6
    out.push_back(make("tie.remove", "remove-tie", music, [](const CommandContext& c) { return remove_ties(c); }));
    out.push_back(make("tie.selection", "tie-selection", music, [](const CommandContext& c) { return tie_selection(c); }));
    out.push_back(make("tie.join", "join-tied-notes", music, [](const CommandContext& c) { return join_tied(c); }));
    out.push_back(make("note.split", "split-note", music, [](const CommandContext& c) { return split_note(c); }));
    // 9.7
    out.push_back(make("tuplet.createRange", "create-tuplet", music, [](const CommandContext& c) { return create_tuplet_range(c); }));
    out.push_back(make("tuplet.remove", "remove-tuplet", music, [](const CommandContext& c) { return remove_tuplets(c); }));
    out.push_back(make("tuplet.ratio", "change-tuplet", music, [](const CommandContext& c) { return change_tuplet(c); }));
    out.push_back(make("tuplet.display", "tuplet-display", music, [](const CommandContext& c) { return tuplet_display(c); }));
    out.push_back(make("tuplet.select", "select-tuplet", EditClass::view, [](const CommandContext& c) { return select_tuplet(c); }));
    // 9.8
    out.push_back(make("grace.kind", "grace-kind", music, [](const CommandContext& c) { return grace_kind(c); }));
    out.push_back(make("grace.value", "grace-value", music, [](const CommandContext& c) { return grace_value(c); }));
    out.push_back(make("grace.side", "move-grace-notes", music, [](const CommandContext& c) { return grace_side(c); }));
    out.push_back(make("grace.delete", "delete-grace-notes", music, [](const CommandContext& c) { return grace_delete(c); }));
    out.push_back(make("grace.playback", "grace-playback", music, [](const CommandContext& c) { return grace_playback(c); }));
    out.push_back(make("grace.makeReal", "make-grace-note-real", music, [](const CommandContext& c) { return grace_make_real(c); }));
    out.push_back(make("grace.makeGrace", "make-grace-note", music, [](const CommandContext& c) { return make_grace(c); }));
    // 9.9
    out.push_back(make("beam.set", "beam", music, [](const CommandContext& c) { return beam_set(c); }));
    out.push_back(make("beam.reset", "reset-beams", music, [](const CommandContext& c) { return beam_reset(c); }));
    out.push_back(make("beam.together", "beam-together", music, [](const CommandContext& c) { return beam_together(c); }));
    out.push_back(make("beam.feather", "feathered-beam", music, [](const CommandContext& c) { return beam_feather(c); }));
    // 9.10
    out.push_back(make("marking.add", "add-marking", music, [](const CommandContext& c) { return add_marking(c); }));
    return out;
}

core::Result<void> register_commands(CommandRegistry& registry) {
    for (CommandInfo& info : commands()) {
        auto r = registry.add(std::move(info));
        if (!r) return r;
    }
    return {};
}

// R-049 (R-005 step 3) as note input's tie repair stage decides it (a tie
// whose notes no longer have the same sound, or whose events are no longer
// adjacent in one flow on staves of one instrument, is removed), with each
// event located through its own voice instead of an index of the whole
// score, so that the stage's cost follows the edited region (R-219).
Stage local_tie_repair() {
    return [](const StageContext& sc, std::vector<Primitive>& primitives) -> core::Result<void, CommandFailure> {
        return rd::guarded<void>([&]() -> core::Result<void, CommandFailure> {
            const Score& after = sc.after;
            std::set<Id> touched;
            for (const Primitive& p : primitives) {
                if (const auto* r = std::get_if<model::ReplaceItemsPrimitive>(&p)) {
                    for (const Subtree& sub : r->new_items)
                        for (const Object& o : sub) touched.insert(o.id);
                } else if (const auto* st = std::get_if<model::SetPrimitive>(&p)) {
                    touched.insert(st->id);
                } else if (const auto* m = std::get_if<model::MovePrimitive>(&p)) {
                    if (auto sub = model::subtree_of(after, m->id))
                        for (const Object& o : *sub) touched.insert(o.id);
                } else if (const auto* cr = std::get_if<model::CreatePrimitive>(&p)) {
                    for (const Object& o : cr->subtree) touched.insert(o.id);
                }
            }
            std::set<Id> notes;
            for (Id x : touched) {
                if (rd::data_of<NoteData>(after, x)) notes.insert(x);
                else if (const auto* e = rd::data_of<EventData>(after, x))
                    for (Id n : e->notes) notes.insert(n);
            }
            std::set<Id> check;
            for (Id n : notes) {
                const auto* nd = rd::data_of<NoteData>(after, n);
                if (!nd) continue;
                if (nd->tie_target.is_valid()) check.insert(n);
                after.for_each_referrer(n, [&](Id referrer, std::uint32_t) {
                    const auto* r = rd::data_of<NoteData>(after, referrer);
                    if (r && r->tie_target == n) check.insert(referrer);
                });
            }
            if (check.empty()) return {};
            Score cur = after;
            for (Id n : check) {
                const auto* nd = rd::data_of<NoteData>(cur, n);
                const auto* td = nd ? rd::data_of<NoteData>(cur, nd->tie_target) : nullptr;
                if (!nd || !td) continue;
                bool ok = id::same_sound(*nd, *td);
                if (ok) {
                    const Id from_event = after.find(n)->parent, to_event = after.find(nd->tie_target)->parent;
                    auto from = bar_place(after, from_event);
                    auto to = bar_place(after, to_event);
                    ok = from && to && from_event != to_event && adjacent(after, *from, *to) &&
                         after.find(from->staff)->parent == after.find(to->staff)->parent;
                }
                if (!ok) push_set(cur, primitives, n, model::Property::note_tie_target, Id());
            }
            return {};
        });
    };
}

PipelineStages stages() {
    PipelineStages st = input::stages();
    st.reference_repair = local_tie_repair();
    return st;
}

} // namespace jubelle::editing::edit
