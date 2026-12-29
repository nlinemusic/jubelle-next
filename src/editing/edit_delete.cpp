// Editing existing music: delete (SPEC-021 section 9.2) and chords and
// notes (9.5), T-M02-05.
#include "edit_cores.h"

#include "jubelle/model/keys.h"

#include <algorithm>

namespace jubelle::editing::edit::detail {

using model::TupletData;

namespace {

// The IDs a single or list selection names, by kind; a range names events.
struct Named {
    std::vector<Id> notes, events, graces, attachments, spanners;
};
Named named(const Score& s, Bars& bars, const Selection& sel) {
    Named out;
    auto add_u = [](std::vector<Id>& v, Id x) {
        if (std::find(v.begin(), v.end(), x) == v.end()) v.push_back(x);
    };
    if (sel.kind == SelectionKind::range) {
        for (Id e : selected_events(s, bars, sel)) add_u(out.events, e);
        return out;
    }
    if (sel.kind != SelectionKind::single && sel.kind != SelectionKind::list) return out;
    for (Id x : sel.ids) {
        model::ObjectRef o = s.find(x);
        if (!o) continue;
        if (o->get_if<NoteData>()) {
            if (is_grace_event(s, o->parent)) add_u(out.notes, x);
            else add_u(out.notes, x);
        } else if (o->get_if<EventData>()) {
            add_u(is_grace_event(s, x) ? out.graces : out.events, x);
        } else if (o->get_if<TupletData>()) {
            Selection one;
            one.kind = SelectionKind::single;
            one.ids = {x};
            for (Id e : selected_events(s, bars, one)) add_u(out.events, e);
        } else if (o->get_if<model::AttachmentData>()) {
            add_u(out.attachments, x);
        } else if (o->get_if<model::SpannerData>()) {
            add_u(out.spanners, x);
        }
    }
    // A note whose event is named goes with the event.
    std::vector<Id> notes;
    for (Id n : out.notes) {
        const Id ev = s.find(n)->parent;
        if (std::find(out.events.begin(), out.events.end(), ev) == out.events.end() &&
            std::find(out.graces.begin(), out.graces.end(), ev) == out.graces.end())
            notes.push_back(n);
    }
    out.notes = std::move(notes);
    return out;
}

// The event's subtree without the given notes (and what they own).
Subtree without_notes(const Score& s, Id event, const std::set<Id>& gone) {
    auto sub_e = model::subtree_of(s, event);
    if (!sub_e) rd::broken();
    Subtree tree;
    std::set<Id> dropped;
    for (const Object& o : *sub_e) {
        if (gone.count(o.id) || dropped.count(o.parent)) {
            dropped.insert(o.id);
            continue;
        }
        tree.push_back(o);
    }
    auto& ed = std::get<EventData>(tree.front().data);
    std::vector<Id> keep;
    for (Id n : ed.notes)
        if (!gone.count(n)) keep.push_back(n);
    ed.notes = keep;
    return tree;
}

// Whether every event inside a tuplet (at any depth) is a rest or a space.
bool only_rests(const Score& s, Id container) {
    const Slot slot = rd::data_of<TupletData>(s, container) ? Slot::tuplet_items : Slot::tremolo_items;
    for (Id item : s.children(container, slot)) {
        if (const auto* e = rd::data_of<EventData>(s, item)) {
            if (e->variant == EventVariant::chord) return false;
        } else if (!only_rests(s, item)) {
            return false;
        }
    }
    return true;
}

// R-080: tuplets every sounding member of which this command deleted are
// replaced by an implicit rest of their logical duration (the outermost
// such tuplet).
void collapse_tuplets(Score& cur, Bars& bars, const std::set<Id>& touched, const rhythm::Options& o, std::vector<Primitive>& out) {
    std::vector<Id> todo;
    for (Id t : touched) {
        if (!rd::data_of<TupletData>(cur, t) || !only_rests(cur, t)) continue;
        Id top = t;
        for (Id x = cur.find(t)->parent; rd::data_of<TupletData>(cur, x) && only_rests(cur, x); x = cur.find(x)->parent) top = x;
        if (std::find(todo.begin(), todo.end(), top) == todo.end()) todo.push_back(top);
    }
    for (Id t : todo) {
        if (!rd::data_of<TupletData>(cur, t)) continue;
        const Id container = cur.find(t)->parent;
        auto segs = container_segments(cur, bars, container);
        for (Segment& g : segs)
            if (!g.events.empty() && g.events.front() == t) g = free_segment(SegmentKind::rest, g.onset, g.length);
        rewrite_container(cur, bars, container, std::move(segs), o, out);
    }
}

void enclosing_tuplets(const Score& s, Id event, std::set<Id>& out) {
    for (Id x = s.find(event)->parent; rd::data_of<TupletData>(s, x); x = s.find(x)->parent) out.insert(x);
}

} // namespace

Out delete_selection(const CommandContext& c) {
    return guarded_out([&]() -> Out {
        const Score& s = c.snapshot;
        Bars bars;
        bars.reset(s);
        const Named n = named(s, bars, c.selection);
        const rhythm::Options o = rhythm::Options::from_preferences(c.preferences);
        Score cur = s;
        std::vector<Primitive> prims;
        std::vector<StepName> messages;
        std::set<Id> touched_tuplets;
        const bool range = c.selection.kind == SelectionKind::range;
        if (range) {
            auto sp = span_of(s, bars, c.selection);
            if (!sp) return Fail(precondition(Reason::no_target));
            const model::BarMap& bm = bars.of(sp->flow);
            auto inside_time = [&](const model::Anchor& a) {
                auto t = bm.flow_time(a);
                return t && *t >= sp->start && *t < sp->end;
            };
            // Spanners starting in the range and wholly inside it.
            std::set<Id> range_events(n.events.begin(), n.events.end());
            auto event_in = [&](Id el) {
                model::ObjectRef e = cur.find(el);
                if (!e) return false;
                const Id ev = e->get_if<NoteData>() ? e->parent : el;
                return range_events.count(ev) > 0;
            };
            for (Id sp_id : std::vector<Id>(s.children(sp->flow, Slot::flow_spanners).begin(), s.children(sp->flow, Slot::flow_spanners).end())) {
                const auto* sd = rd::data_of<model::SpannerData>(cur, sp_id);
                if (!sd) continue;
                // Markings only: structural and derived spanners have their own
                // commands (R-080 [confirm]).
                switch (model::kind_of(sd->content)) {
                case model::SpannerKind::volta:
                case model::SpannerKind::tempo_change:
                case model::SpannerKind::bar_repeat:
                case model::SpannerKind::playback_passage:
                case model::SpannerKind::ossia:
                case model::SpannerKind::cue:
                case model::SpannerKind::slash_region: continue;
                default: break;
                }
                bool inside = false;
                if (sd->ends.kind == model::AnchorKind::time) {
                    auto a = bm.flow_time(sd->ends.start.position), b = bm.flow_time(sd->ends.end.position);
                    inside = a && b && *a >= sp->start && *b <= sp->end && sd->staff.is_valid() &&
                             std::find(sp->staves.begin(), sp->staves.end(), sd->staff) != sp->staves.end();
                } else {
                    inside = event_in(sd->ends.start.element) && event_in(sd->ends.end.element);
                }
                if (inside) push_delete(cur, prims, sp_id);
            }
            // Staff-position attachments in the range (state-carrying capo
            // changes stay, R-080 [confirm]).
            for (Id staff : sp->staves) {
                const Id timeline = rd::find_timeline(cur, sp->flow, staff);
                if (!timeline.is_valid()) continue;
                const auto list = cur.children(timeline, Slot::timeline_attachments);
                for (Id a : std::vector<Id>(list.begin(), list.end())) {
                    const auto* ad = rd::data_of<model::AttachmentData>(cur, a);
                    if (!ad || model::kind_of(ad->content) == model::AttachmentKind::capo_change || !inside_time(ad->position)) continue;
                    push_delete(cur, prims, a);
                }
            }
            for (Id ev : n.events) {
                if (!rd::data_of<EventData>(cur, ev)) continue;
                const auto* ed = rd::data_of<EventData>(cur, ev);
                for (Id g : std::vector<Id>(ed->grace_groups)) push_delete(cur, prims, g);
                ed = rd::data_of<EventData>(cur, ev);
                const std::vector<Id> attachments = ed->attachments, notes = ed->notes;
                for (Id a : attachments) push_delete(cur, prims, a);
                for (Id note : notes) {
                    const auto* nd = rd::data_of<NoteData>(cur, note);
                    for (Id a : std::vector<Id>(nd->attachments)) push_delete(cur, prims, a);
                }
                to_rest(cur, bars, ev, true, true, prims, messages);
                enclosing_tuplets(cur, ev, touched_tuplets);
            }
        } else {
            if (n.notes.empty() && n.events.empty() && n.graces.empty() && n.attachments.empty() && n.spanners.empty())
                return Fail(precondition(Reason::no_target));
            for (Id a : n.attachments)
                if (cur.find(a)) push_delete(cur, prims, a);
            for (Id sp_id : n.spanners)
                if (cur.find(sp_id)) push_delete(cur, prims, sp_id);
            // Grace chords (R-091): the chord, or its group when it is the last.
            for (Id g : n.graces) {
                model::ObjectRef go = cur.find(g);
                if (!go) continue;
                const Id group = go->parent;
                if (cur.children(group, Slot::grace_events).size() <= 1) push_delete(cur, prims, group);
                else push_delete(cur, prims, g);
            }
            // Notes inside chords (a chord losing every note becomes a rest).
            std::map<Id, std::set<Id>> by_event;
            for (Id note : n.notes)
                if (cur.find(note)) by_event[cur.find(note)->parent].insert(note);
            std::vector<Id> to_rests = n.events;
            for (const auto& [ev, gone] : by_event) {
                const auto* ed = rd::data_of<EventData>(cur, ev);
                if (!ed) continue;
                if (gone.size() >= ed->notes.size()) {
                    if (is_grace_event(cur, ev)) {
                        const Id group = cur.find(ev)->parent;
                        if (cur.children(group, Slot::grace_events).size() <= 1) push_delete(cur, prims, group);
                        else push_delete(cur, prims, ev);
                    } else {
                        to_rests.push_back(ev);
                    }
                    continue;
                }
                replace_event(cur, ev, without_notes(cur, ev, gone), prims);
            }
            for (Id ev : to_rests) {
                if (!rd::data_of<EventData>(cur, ev)) continue;
                to_rest(cur, bars, ev, false, false, prims, messages);
                enclosing_tuplets(cur, ev, touched_tuplets);
            }
        }
        collapse_tuplets(cur, bars, touched_tuplets, o, prims);
        Selection after = c.selection;
        if (!range) {
            std::vector<Id> live;
            for (Id x : c.selection.ids) {
                model::ObjectRef xo = cur.find(x);
                if (xo) live.push_back(x);
                else if (auto* srcn = rd::data_of<NoteData>(s, x)) {
                    (void)srcn;
                    const Id ev = s.find(x)->parent;
                    if (cur.find(ev) && std::find(live.begin(), live.end(), ev) == live.end()) live.push_back(ev);
                }
            }
            after = Selection{};
            if (!live.empty()) {
                after.kind = live.size() == 1 ? SelectionKind::single : SelectionKind::list;
                after.ids = live;
            }
        }
        Proposal p = proposal(c, std::move(prims), after, "delete");
        p.messages = std::move(messages);
        return p;
    });
}

Out clear_bars(const CommandContext& c) {
    return guarded_out([&]() -> Out {
        const Score& s = c.snapshot;
        Bars bars;
        bars.reset(s);
        auto sp = span_of(s, bars, c.selection);
        if (!sp) return Fail(precondition(Reason::no_target));
        const model::BarMap& bm = bars.of(sp->flow);
        const std::size_t first = id::bar_index(bm, sp->start), last = id::bar_index(bm, sp->end, true);
        // A bar selection: whole bars (R-081).
        if (bm.start_of(first) != sp->start || add(bm.start_of(last), bm.duration_of(last)) != sp->end)
            return Fail(precondition(Reason::no_target));
        Score cur = s;
        std::vector<Primitive> prims;
        std::set<Id> bar_ids;
        for (std::size_t i = first; i <= last; ++i) bar_ids.insert(bm.bar_at(i));
        for (Id staff : sp->staves) {
            const Id timeline = rd::find_timeline(cur, sp->flow, staff);
            if (!timeline.is_valid()) continue;
            // Staff-position attachments in those cells, except state-carrying
            // ones (capo changes; clefs and local keys and meters are not
            // attachments), R-081 [confirm].
            const auto list = cur.children(timeline, Slot::timeline_attachments);
            for (Id a : std::vector<Id>(list.begin(), list.end())) {
                const auto* ad = rd::data_of<model::AttachmentData>(cur, a);
                if (ad && bar_ids.count(ad->position.bar) && model::kind_of(ad->content) != model::AttachmentKind::capo_change)
                    push_delete(cur, prims, a);
            }
            for (std::size_t i = first; i <= last; ++i) {
                const Id cell = rd::find_cell(cur, timeline, bm.bar_at(i));
                if (cell.is_valid()) push_delete(cur, prims, cell);
            }
        }
        return proposal(c, std::move(prims), c.selection, "clear-bars");
    });
}

// --- Chords and notes (R-088) ----------------------------------------------------------

namespace {

std::int64_t semis(const model::SpelledPitch& p) { return p.semitone().value().num() / p.semitone().value().den(); }

bool pitched_chord(const Score& s, Id ev) {
    const auto* ed = rd::data_of<EventData>(s, ev);
    if (!ed || ed->variant != EventVariant::chord || ed->notes.empty()) return false;
    return std::all_of(ed->notes.begin(), ed->notes.end(), [&](Id n) {
        const auto* nd = rd::data_of<NoteData>(s, n);
        return nd && nd->kind == model::PitchKind::pitched;
    });
}

input::InputData at_place(const Place& p, const model::BarMap& bm, bool concert) {
    input::InputData in;
    in.flow = p.flow;
    in.staff = p.staff;
    in.voice = p.voice_number;
    in.bar = p.bar;
    in.offset = sub(p.onset, bm.start_of(p.bar_index));
    in.concert_view = concert;
    return in;
}

} // namespace

Out add_pitch(const CommandContext& c) {
    return guarded_out([&]() -> Out {
        const Score& s = c.snapshot;
        const std::string letter_text = param(c, "letter");
        if (letter_text.size() != 1) return Fail(precondition());
        const auto at = std::string("CDEFGAB").find(static_cast<char>(std::toupper(static_cast<unsigned char>(letter_text[0]))));
        if (at == std::string::npos) return Fail(precondition());
        const auto letter = static_cast<model::Letter>(at);
        std::optional<Rational> alteration;
        if (!param(c, "alteration").empty()) {
            alteration = param_rational(c, "alteration");
            if (!alteration || *alteration > rat(3) || *alteration < rat(-3)) return Fail(precondition());
        }
        const bool concert = param(c, "concertView", "on") != "off";
        Bars bars;
        bars.reset(s);
        Score cur = s;
        std::vector<Primitive> prims;
        std::vector<StepName> messages;
        std::vector<std::pair<Id, NoteData>> adds;
        bool any = false;
        for (Id ev : selected_events(s, bars, c.selection)) {
            if (!pitched_chord(s, ev)) continue;
            auto pl = place_of(s, bars, ev);
            if (!pl) continue;
            any = true;
            const model::BarMap& bm = bars.of(pl->flow);
            const input::InputData in = at_place(*pl, bm, concert);
            // The caret's context (as input::detail::here), from the cached bar map.
            std::optional<id::Here> hr = id::Here{};
            hr->bars = bm;
            hr->t = pl->onset;
            hr->staff = rd::data_of<model::StaffData>(s, pl->staff);
            hr->instrument_id = s.find(pl->staff)->parent;
            hr->instrument = rd::data_of<model::InstrumentData>(s, hr->instrument_id);
            hr->timeline = pl->timeline;
            if (!hr->staff) rd::broken();
            // R-088 with R-039..R-041: the octave nearest to the chord's top
            // note (displayed). [confirm] R-088 says "octave chosen per chord";
            // the reference is the top note here.
            std::optional<model::SpelledPitch> top;
            for (Id note : id::event_notes(s, ev)) {
                auto d = id::to_displayed(s.find(note)->get<NoteData>(), in, *hr);
                if (d && (!top || semis(*d) > semis(*top))) top = *d;
            }
            if (!top) continue;
            const Rational alt = alteration ? *alteration : input::key_alteration(id::displayed_key(s, in, *hr, hr->t), letter);
            auto disp = model::SpelledPitch::make(letter, alt, input::octave_for(letter, *top));
            if (!disp) return Fail(located(precondition(Reason::range_limit), s, pl->flow, pl->staff, pl->onset));
            auto concert_pitch = id::to_concert(*disp, in, *hr);
            if (!concert_pitch || !id::in_range(*concert_pitch))
                return Fail(located(precondition(Reason::range_limit), s, pl->flow, pl->staff, pl->onset));
            bool duplicate = false;
            for (Id note : id::event_notes(s, ev))
                if (s.find(note)->get<NoteData>().pitch == *concert_pitch) duplicate = true;
            if (duplicate) {
                messages.push_back(StepName{"pitch-already-in-chord", {}}); // R-041
                continue;
            }
            NoteData nd;
            nd.pitch = *concert_pitch;
            adds.push_back({ev, nd});
        }
        if (!any) return Fail(precondition(Reason::no_target));
        rd::IdSource ids{cur.allocator().next_value(), 0};
        std::vector<std::pair<Id, Id>> fresh;
        for (auto& a : adds) fresh.push_back({a.first, ids.take()});
        if (ids.used) push(cur, model::AllocateIdsPrimitive{ids.used}, prims);
        for (std::size_t i = 0; i < adds.size(); ++i) {
            auto sub_e = model::subtree_of(cur, adds[i].first);
            if (!sub_e) rd::broken();
            Subtree tree = std::move(sub_e).value();
            append_notes(tree, {Object{fresh[i].second, adds[i].first, Slot::event_notes, adds[i].second}});
            replace_event(cur, adds[i].first, std::move(tree), prims);
        }
        Proposal p = proposal(c, std::move(prims), c.selection, "add-pitch");
        p.messages = std::move(messages);
        return p;
    });
}

Out keep_or_delete_edge(const CommandContext& c, bool top, bool keep) {
    return guarded_out([&]() -> Out {
        const Score& s = c.snapshot;
        Bars bars;
        bars.reset(s);
        Score cur = s;
        std::vector<Primitive> prims;
        bool any = false;
        for (Id ev : selected_events(s, bars, c.selection)) {
            if (!pitched_chord(s, ev)) continue;
            any = true;
            const auto notes = id::event_notes(s, ev);
            if (notes.size() < 2) continue; // a single note stays (reductions)
            Id edge = notes.front();
            for (Id note : notes) {
                const auto& a = s.find(note)->get<NoteData>().pitch;
                const auto& b = s.find(edge)->get<NoteData>().pitch;
                const bool better = top ? (semis(a) > semis(b) || (semis(a) == semis(b) && a.step() > b.step()))
                                        : (semis(a) < semis(b) || (semis(a) == semis(b) && a.step() < b.step()));
                if (better) edge = note;
            }
            std::set<Id> gone;
            if (keep) {
                for (Id note : notes)
                    if (note != edge) gone.insert(note);
            } else {
                gone.insert(edge);
            }
            replace_event(cur, ev, without_notes(cur, ev, gone), prims);
        }
        if (!any) return Fail(precondition(Reason::no_target));
        return proposal(c, std::move(prims), c.selection,
                        keep ? (top ? "keep-top-note" : "keep-bottom-note") : (top ? "delete-top-note" : "delete-bottom-note"));
    });
}

Out staff_shift(const CommandContext& c) {
    return guarded_out([&]() -> Out {
        const Score& s = c.snapshot;
        Bars bars;
        bars.reset(s);
        const std::string dir = param(c, "direction", "up");
        if (dir != "up" && dir != "down" && dir != "reset") return Fail(precondition());
        const Named n = named(s, bars, c.selection);
        // R-088: single notes of a chord cannot be shifted alone (staff shift
        // is an event property).
        for (Id note : n.notes) {
            const auto* ed = rd::data_of<EventData>(s, s.find(note)->parent);
            const auto named_notes = static_cast<std::size_t>(std::count_if(n.notes.begin(), n.notes.end(), [&](Id x) { return s.find(x)->parent == s.find(note)->parent; }));
            if (ed && named_notes < ed->notes.size()) return Fail(precondition(Reason::no_target));
        }
        std::vector<Id> events = n.events;
        for (Id note : n.notes)
            if (std::find(events.begin(), events.end(), s.find(note)->parent) == events.end()) events.push_back(s.find(note)->parent);
        Score cur = s;
        std::vector<Primitive> prims;
        for (Id ev : events) {
            const auto* ed = rd::data_of<EventData>(cur, ev);
            auto pl = place_of(cur, bars, ev);
            if (!ed || !pl || pl->grace || ed->variant == EventVariant::space) continue;
            const Id instrument = cur.find(pl->staff)->parent;
            const auto* idata = rd::data_of<model::InstrumentData>(cur, instrument);
            if (!idata) rd::broken();
            const auto it = std::find(idata->staves.begin(), idata->staves.end(), pl->staff);
            const auto index = static_cast<std::int64_t>(it - idata->staves.begin());
            const std::int64_t shift = dir == "reset" ? 0 : ed->staff_shift + (dir == "up" ? -1 : 1);
            const std::int64_t target = index + shift;
            // M INV-021: an adjacent staff of the same instrument.
            if (target < 0 || target >= static_cast<std::int64_t>(idata->staves.size()))
                return Fail(located(precondition(Reason::no_target), cur, pl->flow, pl->staff, pl->onset));
            push_set(cur, prims, ev, model::Property::event_staff_shift, shift);
        }
        return proposal(c, std::move(prims), c.selection, "move-to-staff");
    });
}

Out set_notehead(const CommandContext& c) {
    return guarded_out([&]() -> Out {
        Bars bars;
        bars.reset(c.snapshot);
        const std::string glyph = param(c, "glyph");
        Score cur = c.snapshot;
        std::vector<Primitive> prims;
        const auto notes = selected_notes(c.snapshot, bars, c.selection);
        if (notes.empty()) return Fail(precondition(Reason::no_target));
        for (Id note : notes)
            push_set(cur, prims, note, model::Property::note_notehead,
                     glyph.empty() || glyph == "auto" ? std::optional<std::string>() : std::optional<std::string>(glyph));
        return proposal(c, std::move(prims), c.selection, "change-notehead");
    });
}

Out set_stem(const CommandContext& c) {
    return guarded_out([&]() -> Out {
        Bars bars;
        bars.reset(c.snapshot);
        const std::string dir = param(c, "direction", "auto");
        model::StemChoice choice;
        if (dir == "auto") choice = model::StemChoice::automatic;
        else if (dir == "up") choice = model::StemChoice::up;
        else if (dir == "down") choice = model::StemChoice::down;
        else return Fail(precondition());
        Score cur = c.snapshot;
        std::vector<Primitive> prims;
        bool any = false;
        for (Id ev : selected_events(c.snapshot, bars, c.selection)) {
            const auto* ed = rd::data_of<EventData>(cur, ev);
            if (!ed || ed->variant != EventVariant::chord) continue;
            any = true;
            push_set(cur, prims, ev, model::Property::event_stem, choice);
        }
        if (!any) return Fail(precondition(Reason::no_target));
        return proposal(c, std::move(prims), c.selection, "stem-direction");
    });
}

// Hide/show (visibility) or cue size, on the named notes and events (R-088).
Out set_flag(const CommandContext& c, bool visibility) {
    return guarded_out([&]() -> Out {
        Bars bars;
        bars.reset(c.snapshot);
        const std::string v = param(c, "value", "on");
        if (v != "on" && v != "off") return Fail(precondition());
        const bool on = v == "on";
        const Named n = named(c.snapshot, bars, c.selection);
        if (n.notes.empty() && n.events.empty() && n.graces.empty()) return Fail(precondition(Reason::no_target));
        Score cur = c.snapshot;
        std::vector<Primitive> prims;
        for (Id note : n.notes) push_set(cur, prims, note, visibility ? model::Property::note_visible : model::Property::note_cue, on);
        for (const auto* list : {&n.events, &n.graces})
            for (Id ev : *list) push_set(cur, prims, ev, visibility ? model::Property::event_visible : model::Property::event_cue, on);
        return proposal(c, std::move(prims), c.selection, visibility ? "show-hide" : "cue-size");
    });
}

Out set_colour(const CommandContext& c) {
    return guarded_out([&]() -> Out {
        Bars bars;
        bars.reset(c.snapshot);
        const std::string v = param(c, "colour", "auto");
        std::optional<model::Colour> colour;
        if (v != "auto") {
            if (v.size() != 7 || v[0] != '#') return Fail(precondition());
            auto hex = [&](std::size_t at) -> int {
                int out = 0;
                for (std::size_t i = at; i < at + 2; ++i) {
                    const char ch = static_cast<char>(std::tolower(static_cast<unsigned char>(v[i])));
                    const int d = ch >= '0' && ch <= '9' ? ch - '0' : ch >= 'a' && ch <= 'f' ? ch - 'a' + 10 : -1;
                    if (d < 0) return -1;
                    out = out * 16 + d;
                }
                return out;
            };
            const int r = hex(1), g = hex(3), b = hex(5);
            if (r < 0 || g < 0 || b < 0) return Fail(precondition());
            colour = model::Colour{static_cast<std::uint8_t>(r), static_cast<std::uint8_t>(g), static_cast<std::uint8_t>(b), 255};
        }
        const Named n = named(c.snapshot, bars, c.selection);
        if (n.notes.empty() && n.events.empty() && n.graces.empty()) return Fail(precondition(Reason::no_target));
        Score cur = c.snapshot;
        std::vector<Primitive> prims;
        for (Id note : n.notes) push_set(cur, prims, note, model::Property::note_colour, colour);
        for (const auto* list : {&n.events, &n.graces})
            for (Id ev : *list) push_set(cur, prims, ev, model::Property::event_colour, colour);
        return proposal(c, std::move(prims), c.selection, "colour");
    });
}

} // namespace jubelle::editing::edit::detail
