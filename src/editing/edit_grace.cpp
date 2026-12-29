// Editing existing music: grace notes (SPEC-021 section 9.8), T-M02-05.
#include "edit_cores.h"

#include <algorithm>

namespace jubelle::editing::edit::detail {

using model::GraceGroupData;
using model::GracePosition;

namespace {

// The grace groups a selection names: the groups of named grace chords, and
// every group of named principal events.
std::vector<Id> target_groups(const Score& s, Bars& bars, const Selection& sel) {
    std::vector<Id> out;
    auto add_g = [&](Id g) {
        if (std::find(out.begin(), out.end(), g) == out.end()) out.push_back(g);
    };
    for (Id ev : selected_events(s, bars, sel)) {
        if (is_grace_event(s, ev)) {
            add_g(s.find(ev)->parent);
            continue;
        }
        for (Id g : s.children(ev, Slot::event_grace_groups)) add_g(g);
    }
    if (sel.kind == SelectionKind::single || sel.kind == SelectionKind::list)
        for (Id x : sel.ids)
            if (rd::data_of<GraceGroupData>(s, x)) add_g(x);
    return out;
}

// The grace chords a selection names (every chord of named principals' groups).
std::vector<Id> target_chords(const Score& s, Bars& bars, const Selection& sel) {
    std::vector<Id> out;
    for (Id ev : selected_events(s, bars, sel)) {
        if (is_grace_event(s, ev)) {
            if (std::find(out.begin(), out.end(), ev) == out.end()) out.push_back(ev);
            continue;
        }
        for (Id g : s.children(ev, Slot::event_grace_groups))
            for (Id x : s.children(g, Slot::grace_events))
                if (std::find(out.begin(), out.end(), x) == out.end()) out.push_back(x);
    }
    return out;
}

Id group_at(const Score& s, Id event, GracePosition pos) {
    for (Id g : s.children(event, Slot::event_grace_groups)) {
        const auto* gd = rd::data_of<GraceGroupData>(s, g);
        if (gd && gd->position == pos) return g;
    }
    return Id();
}

// The event of the same voice ending at t / starting at t (principal).
std::optional<id::Ev> neighbour(const Score& s, Bars& bars, const Place& p, bool before) {
    const model::BarMap& bm = bars.of(p.flow);
    const Rational t = before ? p.onset : add(p.onset, p.length);
    if (before) {
        if (t.sign() <= 0) return std::nullopt;
        for (const id::Ev& e : id::voice_items(s, bm, p.timeline, id::bar_index(bm, t, true), p.voice_number).events)
            if (e.id.is_valid() && add(e.start, e.length) == t) return e;
        return std::nullopt;
    }
    if (t >= bm.length()) return std::nullopt;
    return id::event_at(s, bm, p.timeline, p.voice_number, t);
}

NoteData plain_copy(const NoteData& n) {
    NoteData x = n;
    x.attachments.clear();
    x.tie_target = Id();
    x.laissez_vibrer = false;
    x.tie_from_elsewhere = false;
    return x;
}

} // namespace

Out grace_kind(const CommandContext& c) {
    return guarded_out([&]() -> Out {
        Bars bars;
        bars.reset(c.snapshot);
        const std::string k = param(c, "kind");
        if (k != "acciaccatura" && k != "appoggiatura") return Fail(precondition());
        const auto groups = target_groups(c.snapshot, bars, c.selection);
        if (groups.empty()) return Fail(precondition(Reason::no_target));
        Score cur = c.snapshot;
        std::vector<Primitive> prims;
        for (Id g : groups)
            push_set(cur, prims, g, model::Property::grace_kind, k == "appoggiatura" ? model::GraceKind::appoggiatura : model::GraceKind::acciaccatura);
        return proposal(c, std::move(prims), c.selection, "grace-kind");
    });
}

Out grace_value(const CommandContext& c) {
    return guarded_out([&]() -> Out {
        Bars bars;
        bars.reset(c.snapshot);
        auto b = base_of(param(c, "value"));
        std::int64_t dots = 0;
        if (!param(c, "dots").empty() && !param_int(c, "dots", dots)) return Fail(precondition());
        if (!b || dots < 0 || dots > 4) return Fail(precondition());
        const auto chords = target_chords(c.snapshot, bars, c.selection);
        if (chords.empty()) return Fail(precondition(Reason::no_target));
        Score cur = c.snapshot;
        std::vector<Primitive> prims;
        for (Id x : chords) push_set(cur, prims, x, model::Property::event_value, model::NoteValue{*b, dots});
        return proposal(c, std::move(prims), c.selection, "grace-value");
    });
}

Out grace_playback(const CommandContext& c) {
    return guarded_out([&]() -> Out {
        Bars bars;
        bars.reset(c.snapshot);
        const std::string v = param(c, "placement", "auto");
        model::GracePlayback pb;
        if (v == "auto") pb = model::GracePlayback::automatic;
        else if (v == "onBeat") pb = model::GracePlayback::on_beat;
        else if (v == "beforeBeat") pb = model::GracePlayback::before_beat;
        else return Fail(precondition());
        const auto groups = target_groups(c.snapshot, bars, c.selection);
        if (groups.empty()) return Fail(precondition(Reason::no_target));
        Score cur = c.snapshot;
        std::vector<Primitive> prims;
        for (Id g : groups) push_set(cur, prims, g, model::Property::grace_playback, pb);
        return proposal(c, std::move(prims), c.selection, "grace-playback");
    });
}

Out grace_delete(const CommandContext& c) {
    return guarded_out([&]() -> Out {
        Bars bars;
        bars.reset(c.snapshot);
        const Score& s = c.snapshot;
        Score cur = s;
        std::vector<Primitive> prims;
        bool any = false;
        // Named grace chords one by one; named principals lose their groups.
        for (Id ev : selected_events(s, bars, c.selection)) {
            if (is_grace_event(s, ev)) {
                if (!cur.find(ev)) continue;
                any = true;
                const Id g = cur.find(ev)->parent;
                if (cur.children(g, Slot::grace_events).size() <= 1) push_delete(cur, prims, g);
                else push_delete(cur, prims, ev);
                continue;
            }
            for (Id g : std::vector<Id>(s.children(ev, Slot::event_grace_groups).begin(), s.children(ev, Slot::event_grace_groups).end())) {
                any = true;
                if (cur.find(g)) push_delete(cur, prims, g);
            }
        }
        if (!any) return Fail(precondition(Reason::no_target));
        return proposal(c, std::move(prims), Selection{}, "delete-grace-notes");
    });
}

Out grace_side(const CommandContext& c) {
    return guarded_out([&]() -> Out {
        const Score& s = c.snapshot;
        Bars bars;
        bars.reset(s);
        const auto groups = target_groups(s, bars, c.selection);
        if (groups.empty()) return Fail(precondition(Reason::no_target));
        Score cur = s;
        std::vector<Primitive> prims;
        for (Id g : groups) {
            const auto* gd = rd::data_of<GraceGroupData>(cur, g);
            if (!gd) continue;
            const Id principal = cur.find(g)->parent;
            Bars b2;
            b2.reset(cur);
            auto p = place_of(cur, b2, principal);
            if (!p) continue;
            // A before group goes after the previous event; an after group
            // before the next one, when that event is a chord of the same
            // voice without a group on that side (R-091).
            const bool before = gd->position == GracePosition::before;
            auto other = neighbour(cur, b2, *p, before);
            const auto* od = other && other->id.is_valid() && !other->tremolo ? rd::data_of<EventData>(cur, other->id) : nullptr;
            const GracePosition to = before ? GracePosition::after : GracePosition::before;
            if (!od || od->variant != EventVariant::chord || group_at(cur, other->id, to).is_valid())
                return Fail(located(precondition(Reason::no_target), cur, p->flow, p->staff, p->onset));
            auto mv = model::make_move(cur, g, other->id, Slot::event_grace_groups, od->grace_groups.size());
            if (!mv) throw rd::ArithmeticError{mv.error().code()};
            push(cur, std::move(mv).value(), prims);
            push_set(cur, prims, g, model::Property::grace_position, to);
        }
        return proposal(c, std::move(prims), c.selection, "move-grace-notes");
    });
}

Out grace_make_real(const CommandContext& c) {
    return guarded_out([&]() -> Out {
        const Score& s = c.snapshot;
        Bars bars;
        bars.reset(s);
        std::vector<Id> graces;
        for (Id ev : selected_events(s, bars, c.selection))
            if (is_grace_event(s, ev)) graces.push_back(ev);
        if (graces.size() != 1) return Fail(precondition(Reason::no_target));
        const Id grace = graces.front();
        const Id group = s.find(grace)->parent;
        const auto* gd = rd::data_of<GraceGroupData>(s, group);
        const Id principal = s.find(group)->parent;
        const auto* ge = rd::data_of<EventData>(s, grace);
        const auto* pe = rd::data_of<EventData>(s, principal);
        auto pp = place_of(s, bars, principal);
        if (!gd || !ge || !pe || !pp || ge->variant != EventVariant::chord) return Fail(precondition(Reason::no_target));
        // [confirm] SPEC-021-R-091: the time is taken from a principal
        // chord's start, so the grace chord must be in its group before.
        if (gd->position != GracePosition::before || pe->variant != EventVariant::chord || rd::data_of<model::TremoloData>(s, pp->container))
            return Fail(located(precondition(Reason::no_target), s, pp->flow, pp->staff, pp->onset));
        auto typed = core::NotatedValue::make(ge->value.base, static_cast<int>(ge->value.dots));
        if (!typed) return Fail(precondition(Reason::not_notatable));
        const Rational g = typed->plain_duration();
        auto chain = chain_of(s, principal);
        // [confirm] R-091: a principal tied from the note before has no
        // attack of its own to take the time from; refused.
        if (chain.front() != principal) return Fail(located(precondition(Reason::no_target), s, pp->flow, pp->staff, pp->onset));
        if (std::any_of(chain.begin(), chain.end(), [&](Id x) { return s.find(x)->parent != s.find(principal)->parent; })) chain = {principal};
        Rational len;
        const model::BarMap& bm = bars.of(pp->flow);
        for (Id x : chain) len = add(len, rd::item_length(s, x, bm.duration_of(pp->bar_index)));
        const Rational local_len = pp->container == pp->voice ? len : len; // container time either way
        if (local_len <= g) return Fail(located(precondition(Reason::not_notatable), s, pp->flow, pp->staff, pp->onset));
        std::vector<NoteData> notes;
        for (Id n : ge->notes) notes.push_back(plain_copy(s.find(n)->get<NoteData>()));
        const rhythm::Options o = rhythm::Options::from_preferences(c.preferences);
        Score cur = s;
        std::vector<Primitive> prims;
        if (cur.children(group, Slot::grace_events).size() <= 1) push_delete(cur, prims, group);
        else push_delete(cur, prims, grace);
        const Rational on = pp->local_onset;
        auto replace = [&](std::vector<Segment>& segs) {
            std::vector<Segment> out;
            for (Segment& seg : segs) {
                if (seg.events.empty() || seg.events.front() != chain.front() || seg.kind != SegmentKind::sound) {
                    seg.keep = seg.keep || !seg.absent;
                    out.push_back(std::move(seg));
                    continue;
                }
                Segment a = free_segment(SegmentKind::sound, on, g);
                a.notes = notes;
                a.typed = *typed;
                Segment b = free_segment(SegmentKind::sound, add(on, g), sub(seg.length, g));
                b.events = seg.events;
                out.push_back(std::move(a));
                out.push_back(std::move(b));
            }
            segs = std::move(out);
        };
        if (pp->container == pp->voice) {
            Bars b2;
            b2.reset(cur);
            const model::BarMap& bm2 = b2.of(pp->flow);
            auto stream = stream_for(cur, bm2, rhythm::VoiceRef{pp->flow, pp->staff, pp->voice_number}, pp->bar_index, on, add(on, len));
            if (!stream) return Fail(stream.error());
            replace(stream->segments);
            std::vector<VoicePlan> plans{VoicePlan{pp->flow, pp->staff, pp->voice_number, stream->first_bar, stream->last_bar, std::move(stream->segments)}};
            write_plans(cur, bm2, plans, o, prims);
        } else {
            const auto* td = rd::data_of<model::TupletData>(cur, pp->container);
            const Rational content = times(rd::checked(model::plain_duration(td->unit)), td->actual);
            std::vector<Segment> stream;
            rd::append_items(cur, td->items, Rational(), content, stream);
            rd::mark_fixed(cur, stream);
            replace(stream);
            Bars b2;
            b2.reset(cur);
            rewrite_container(cur, b2, pp->container, std::move(stream), o, prims);
        }
        return proposal(c, std::move(prims), input::select_single(principal), "make-grace-note-real");
    });
}

Out make_grace(const CommandContext& c) {
    return guarded_out([&]() -> Out {
        const Score& s = c.snapshot;
        Bars bars;
        bars.reset(s);
        const auto events = selected_events(s, bars, c.selection);
        if (events.size() != 1) return Fail(precondition(Reason::no_target));
        const Id ev = events.front();
        const auto* ed = rd::data_of<EventData>(s, ev);
        auto p = place_of(s, bars, ev);
        if (!ed || !p || p->grace || ed->variant != EventVariant::chord) return Fail(precondition(Reason::no_target));
        // [confirm] SPEC-021-R-091 "Make note grace": an event of a voice (not
        // inside a tuplet) whose previous event is in the same voice.
        if (p->container != p->voice) return Fail(located(precondition(Reason::splits_atomic), s, p->flow, p->staff, p->onset));
        const model::BarMap& bm = bars.of(p->flow);
        auto prev = neighbour(s, bars, *p, true);
        if (!prev || !prev->id.is_valid() || prev->tremolo || !prev->tuplets.empty())
            return Fail(located(precondition(Reason::no_target), s, p->flow, p->staff, p->onset));
        const auto chain = chain_of(s, ev);
        Rational chain_end = p->onset;
        for (Id x : chain) {
            auto px = place_of(s, bars, x);
            if (!px) rd::broken();
            chain_end = add(px->onset, px->length);
        }
        // The next sounding event after the event's chain.
        Id next;
        for (std::size_t bi = id::bar_index(bm, p->onset); bi < bm.size() && !next.is_valid(); ++bi)
            for (const id::Ev& e : id::voice_items(s, bm, p->timeline, bi, p->voice_number).events) {
                if (!e.id.is_valid() || e.start < chain_end || e.tremolo) continue;
                const auto* nd = rd::data_of<EventData>(s, e.id);
                if (nd && nd->variant == EventVariant::chord) {
                    next = e.id;
                    break;
                }
            }
        if (!next.is_valid()) return Fail(located(precondition(Reason::no_target), s, p->flow, p->staff, p->onset));
        const auto* pd = rd::data_of<EventData>(s, prev->id);
        std::vector<Id> pchain = pd->variant == EventVariant::chord ? chain_of(s, prev->id) : std::vector<Id>{prev->id};
        if (std::any_of(pchain.begin(), pchain.end(), [&](Id x) { return s.find(x)->parent != s.find(prev->id)->parent; })) pchain = {prev->id};
        auto pf = place_of(s, bars, pchain.front());
        if (!pf || pf->container != pf->voice) return Fail(located(precondition(Reason::splits_atomic), s, p->flow, p->staff, p->onset));
        const Preferences prefs = Preferences::from_preferences(c.preferences);
        const rhythm::Options o = rhythm::Options::from_preferences(c.preferences);
        // The previous event takes the time (overwrite semantics).
        Segment written = free_segment(pd->variant == EventVariant::chord ? SegmentKind::sound
                                       : pd->variant == EventVariant::rest ? SegmentKind::rest
                                                                           : SegmentKind::space,
                                       pf->onset, sub(add(p->onset, p->length), pf->onset));
        written.events = pchain;
        auto stream = stream_for(s, bm, rhythm::VoiceRef{p->flow, p->staff, p->voice_number}, pf->bar_index, pf->onset, add(p->onset, p->length));
        if (!stream) return Fail(stream.error());
        auto dur_at = [&](Rational at) { return bm.duration_of(id::bar_index(bm, at)); };
        const SegmentKind fill = p->voice_number == 1 || !prefs.input.secondary_fill_spaces ? SegmentKind::rest : SegmentKind::space;
        auto segs = overwrite(s, stream->segments, dur_at, pf->onset, add(p->onset, p->length), {written}, fill);
        if (!segs) return Fail(located(segs.error(), s, p->flow, p->staff, p->onset));
        Score cur = s;
        std::vector<Primitive> prims;
        std::vector<VoicePlan> plans{VoicePlan{p->flow, p->staff, p->voice_number, stream->first_bar, stream->last_bar, std::move(segs).value()}};
        write_plans(cur, bm, plans, o, prims);
        if (!rd::data_of<EventData>(cur, next)) rd::broken();
        // The grace chord, before the next sounding event (fresh IDs).
        rd::IdSource ids{cur.allocator().next_value(), 0};
        const Id existing = group_at(cur, next, GracePosition::before);
        const Id group = existing.is_valid() ? existing : ids.take();
        const Id chord = ids.take();
        EventData ge;
        ge.variant = EventVariant::chord;
        ge.value = ed->value;
        Subtree chord_tree{Object{chord, group, Slot::grace_events, ge}};
        for (Id n : ed->notes) {
            const Id fresh = ids.take();
            std::get<EventData>(chord_tree.front().data).notes.push_back(fresh);
            chord_tree.push_back(Object{fresh, chord, Slot::event_notes, plain_copy(s.find(n)->get<NoteData>())});
        }
        push(cur, model::AllocateIdsPrimitive{ids.used}, prims);
        if (existing.is_valid()) {
            push(cur, model::CreatePrimitive{group, Slot::grace_events, cur.children(group, Slot::grace_events).size(), chord_tree}, prims);
        } else {
            GraceGroupData gd;
            gd.position = GracePosition::before;
            gd.kind = model::GraceKind::acciaccatura; // [confirm] R-091 names no kind
            gd.events = {chord};
            Subtree tree{Object{group, next, Slot::event_grace_groups, gd}};
            tree.insert(tree.end(), chord_tree.begin(), chord_tree.end());
            push(cur, model::CreatePrimitive{next, Slot::event_grace_groups, cur.children(next, Slot::event_grace_groups).size(), tree}, prims);
        }
        return proposal(c, std::move(prims), input::select_single(chord), "make-grace-note");
    });
}

} // namespace jubelle::editing::edit::detail
